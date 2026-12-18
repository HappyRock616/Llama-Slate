// Llama Slate self-test: a pretend llama.cpp router + embedder and a pretend router log.
#include "FakeLlama.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

namespace
{
    const int PROMPT1 = 24000;   // Hindsight's pretend prompt
}

FakeLlama::FakeLlama(const QString& log, QObject* parent) : QObject(parent), logFile(log)
{
    tick.setInterval(250);
    connect(&tick, &QTimer::timeout, this, &FakeLlama::Tick);
}

bool FakeLlama::Start()
{
    router = new QTcpServer(this);
    embed  = new QTcpServer(this);
    if(!router->listen(QHostAddress::LocalHost, 0) || !embed->listen(QHostAddress::LocalHost, 0))
        return false;
    connect(router, &QTcpServer::newConnection, this, [this]() { while(auto* s = router->nextPendingConnection()) Handle(s, true); });
    connect(embed,  &QTcpServer::newConnection, this, [this]() { while(auto* s = embed->nextPendingConnection())  Handle(s, false); });
    QFile f(logFile);
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    // An older finished task, as the app sees in a real log when it starts
    f.write("[100] 1.00.000.000 I slot print_timing: id  0 | task 900 | prompt eval time =     823.74 ms /   545 tokens (    1.51 ms per token,   661.62 tokens per second)\n"
            "[100] 1.00.000.001 I slot print_timing: id  0 | task 900 |        eval time =    3375.32 ms /   183 tokens (   18.55 ms per token,    53.92 tokens per second)\n");
    clock.start();
    tick.start();
    return true;
}

quint16 FakeLlama::RouterPort() const { return router ? router->serverPort() : 0; }
quint16 FakeLlama::EmbedPort() const  { return embed ? embed->serverPort() : 0; }

void FakeLlama::Tick()
{
    // Slot 0 writes ~55 tokens/s; slot 1 reads a long prompt, then writes, then starts over
    if(loaded.isEmpty() || status != "loaded")
        return;
    decoded0 += 14;
    if(prompt1 < PROMPT1) prompt1 = qMin<qint64>(PROMPT1, prompt1 + 400);
    else decoded1 += 9;
    QFile f(logFile);
    if(!f.open(QIODevice::WriteOnly | QIODevice::Append))
        return;
    if(decoded0 % 140 == 0)
        f.write(QString("[100] 2.00.000.000 I slot print_timing: id  0 | task %1 | n_gen = %2, tg = 54.10 t/s, tg_3s = 55.30 t/s\n")
                    .arg(task0).arg(decoded0).toUtf8());
    if(decoded1 >= 300)
    {
        f.write(QString("[100] 3.00.000.000 I slot print_timing: id  1 | task %1 | prompt eval time =   16000.00 ms / %2 tokens (    0.66 ms per token,  1500.00 tokens per second)\n"
                        "[100] 3.00.000.001 I slot print_timing: id  1 | task %1 |        eval time =    8333.00 ms /   300 tokens (   27.77 ms per token,    36.00 tokens per second)\n")
                    .arg(task1).arg(PROMPT1).toUtf8());
        task1++;
        prompt1 = 0;
        decoded1 = 0;
    }
}

void FakeLlama::Handle(QTcpSocket* s, bool isRouter)
{
    connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
    connect(s, &QTcpSocket::readyRead, this, [this, s, isRouter]() {
        QByteArray buf = s->property("buf").toByteArray() + s->readAll();
        const int end = buf.indexOf("\r\n\r\n");
        if(end < 0) { s->setProperty("buf", buf); return; }
        const QList<QByteArray> head = buf.left(end).split('\n');
        int length = 0;
        for(const QByteArray& h : head)
            if(h.toLower().startsWith("content-length:"))
                length = h.mid(15).trimmed().toInt();
        if(buf.size() < end + 4 + length) { s->setProperty("buf", buf); return; }
        const QList<QByteArray> first = head.first().trimmed().split(' ');
        const QByteArray body = buf.mid(end + 4, length);
        int code = 200;
        const QByteArray out = Answer(QString::fromLatin1(first.value(0)), QString::fromLatin1(first.value(1)), body, isRouter, &code);
        s->write("HTTP/1.1 " + QByteArray::number(code) + (code == 200 ? " OK" : " Error") +
                 "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                 QByteArray::number(out.size()) + "\r\n\r\n" + out);
        s->disconnectFromHost();
    });
}

QByteArray FakeLlama::Answer(const QString& method, const QString& target, const QByteArray& body, bool isRouter, int* code)
{
    const QUrl url("http://x" + target);
    const QString p = url.path();
    auto json = [](const QJsonValue& v) { return v.isArray() ? QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact)
                                                              : QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact); };
    if(!isRouter)
    {
        if(p == "/health") return json(QJsonObject { { "status", "ok" } });
        if(p == "/slots")  return json(QJsonArray { QJsonObject { { "id", 0 }, { "is_processing", false } },
                                                    QJsonObject { { "id", 1 }, { "is_processing", true } } });
        *code = 404;
        return "{}";
    }
    if(p == "/health")
        return json(QJsonObject { { "status", "ok" } });
    if(p == "/models")
    {
        QJsonArray data;
        for(const QString& id : { QString("qwen4-test-q4"), QString("qwen4-test-iq3"), QString("small-test-9b") })
        {
            const bool on = id == loaded;
            QJsonObject st { { "value", on ? status : "unloaded" } };
            if(on)
                st["args"] = QJsonArray { "llama-server.exe", "--ctx-size", "368640", "--parallel", "2", "--kv-unified", "false" };
            data.append(QJsonObject { { "id", id }, { "aliases", QJsonArray { QString(id).replace("-test-", "-test:") } },
                                      { "status", st } });
        }
        return json(QJsonObject { { "data", data } });
    }
    if(p == "/props")
        return json(QJsonObject { { "model_path", "D:\\Models\\Qwen4-Test-Q4.gguf" }, { "model_ftype", "Q4_K - Medium" },
                                  { "total_slots", 2 }, { "modalities", QJsonObject { { "vision", true } } },
                                  { "default_generation_settings", QJsonObject { { "n_ctx", 184320 } } } });
    if(p == "/slots")
    {
        const bool reading = prompt1 < PROMPT1;
        return json(QJsonArray {
            QJsonObject { { "id", 0 }, { "n_ctx", 184320 }, { "is_processing", true }, { "id_task", task0 },
                          { "n_prompt_tokens", 105777 }, { "n_prompt_tokens_processed", 451 },
                          { "next_token", QJsonArray { QJsonObject { { "n_decoded", decoded0 } } } } },
            QJsonObject { { "id", 1 }, { "n_ctx", 184320 }, { "is_processing", true }, { "id_task", task1 },
                          { "n_prompt_tokens", PROMPT1 }, { "n_prompt_tokens_processed", prompt1 },
                          { "next_token", QJsonArray { QJsonObject { { "n_decoded", reading ? 0 : decoded1 } } } } } });
    }
    if(method == "POST" && p == "/models/unload")
    {
        unloadCalls++;
        loaded.clear();
        return json(QJsonObject { { "success", true } });
    }
    if(method == "POST" && p == "/models/load")
    {
        loadCalls++;
        loaded = QJsonDocument::fromJson(body).object()["model"].toString();
        status = "loading";
        QTimer::singleShot(1500, this, [this]() { status = "loaded"; decoded0 = 0; task0++; });
        return json(QJsonObject { { "success", true } });
    }
    *code = 404;
    return "{}";
}
