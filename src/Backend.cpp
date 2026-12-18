// Llama Slate: everything the window shows, read once a second, plus the control actions.
#include "Backend.h"

#include "ConfigReader.h"
#include "Diagnostics.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

#include <windows.h>

namespace
{
    const int HISTORY = 300;             // samples kept for the graphs (5 minutes at 1 s)
    const int STALL_SECONDS = 60;        // busy without a new token this long = "possibly stuck"

    // Defaults for this PC's setup. Paths use environment variables, never a user folder.
    const QJsonObject DEFAULTS {
        { "routerUrl",    "http://127.0.0.1:22440" },
        { "embedUrl",     "http://127.0.0.1:22441" },
        { "routerExe",    "Tony_Shared_LlamaCpp.exe" },
        { "embedExe",     "Tony_Shared_LlamaEmbed.exe" },
        { "routerLog",    "D:\\AI\\Tools\\llama.cpp-b13382\\tony\\logs\\router.log" },
        { "presetsFile",  "D:\\AI\\Tools\\llama.cpp-b13382\\tony\\models.ini" },
        { "startScript",  "D:\\AI\\Tools\\llama.cpp-b13382\\tony\\Start-LlamaCpp.ps1" },
        { "hermesConfig", "%LOCALAPPDATA%\\hermes\\config.yaml" },
        { "hindsightEnv", "%USERPROFILE%\\.hindsight\\profiles\\hermes.env" },
        { "swLog",        "D:\\Developer\\Server-Watcher\\logs\\server-watcher.log" },
        { "theme",        "orange" },
        { "look",         "dark" },
        { "onTop",        false },
        { "slotNames",    QJsonArray { "Tony", "Hindsight" } },   // who uses slot 0, 1, ...
    };

    void Push(QList<double>& list, double v)
    {
        list.append(v);
        while(list.size() > HISTORY)
            list.removeFirst();
    }

    QVariantList ToList(const QList<double>& l)
    {
        QVariantList out;
        out.reserve(l.size());
        for(double d : l)
            out.append(d);
        return out;
    }

    qint64 NowMs() { return QDateTime::currentMSecsSinceEpoch(); }

    const QRegularExpression RX_LIVE("print_timing: id\\s+(\\d+) \\| task (\\d+) \\| n_gen =\\s*(\\d+), tg =\\s*([\\d.]+) t/s, tg_3s =\\s*([\\d.]+) t/s");
    const QRegularExpression RX_PROMPT("print_timing: id\\s+(\\d+) \\| task (\\d+) \\| prompt eval time =\\s*([\\d.]+) ms /\\s*(\\d+) tokens.*?([\\d.]+) tokens per second");
    const QRegularExpression RX_EVAL("print_timing: id\\s+(\\d+) \\| task (\\d+) \\|\\s+eval time =\\s*([\\d.]+) ms /\\s*(\\d+) tokens.*?([\\d.]+) tokens per second");
}

Backend::Backend(QObject* parent) : QObject(parent)
{
    clock.start();
    for(int i = 0; i < HISTORY; i++)
    {
        h_tps0 << 0; h_tps1 << 0; h_gpuLoad << 0; h_vram << 0; h_cpu << 0;
    }
    LoadSettings();
    net.setTransferTimeout(1500);
    timer.setInterval(1000);
    connect(&timer, &QTimer::timeout, this, &Backend::Poll);
    timer.start();
    if(!gpuMon.Available())
        Diagnostics::Log("GPU readings unavailable: " + gpuMon.Error());
    QTimer::singleShot(0, this, &Backend::Poll);
}

// ---------------------------------------------------------------- settings

void Backend::LoadSettings()
{
    QString dir = qEnvironmentVariable("LLAMASLATE_CONFIG_DIR");
    if(dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Llama Slate";   // %LOCALAPPDATA%
    QDir().mkpath(dir);
    m_settingsFile = dir + "/settings.json";
    QFile f(m_settingsFile);
    if(f.open(QIODevice::ReadOnly))
        m_settings = QJsonDocument::fromJson(f.readAll()).object();
}

void Backend::SaveSettings()
{
    // Write a new file, then swap it in, so a crash never leaves half a settings file
    const QString tmp = m_settingsFile + ".new";
    QFile f(tmp);
    if(!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(m_settings).toJson());
    f.close();
    MoveFileExW((const wchar_t*)QDir::toNativeSeparators(tmp).utf16(),
                (const wchar_t*)QDir::toNativeSeparators(m_settingsFile).utf16(), MOVEFILE_REPLACE_EXISTING);
}

QVariant Backend::setting(const QString& key, const QVariant& fallback) const
{
    if(m_overrides.contains(key)) return m_overrides.value(key).toVariant();
    if(m_settings.contains(key))  return m_settings.value(key).toVariant();
    if(DEFAULTS.contains(key))    return DEFAULTS.value(key).toVariant();
    return fallback;
}

void Backend::setSetting(const QString& key, const QVariant& value)
{
    if(m_settings.value(key).toVariant() == value)
        return;
    m_settings[key] = QJsonValue::fromVariant(value);
    SaveSettings();
}

QString Backend::path(const QString& key) const
{
    QString p = setting(key).toString();
    static const QRegularExpression var("%([A-Za-z_]+)%");
    QRegularExpressionMatch m;
    while((m = var.match(p)).hasMatch())
        p.replace(m.captured(0), qEnvironmentVariable(m.captured(1).toUtf8()));
    return QDir::cleanPath(p);
}

void Backend::setOverrides(const QJsonObject& o)
{
    m_overrides = o;
    logOffset = -1;
    track.clear();
}

// ---------------------------------------------------------------- polling

void Backend::Poll()
{
    PollRouter();
    PollEmbed();
    ReadLog(logOffset < 0);
    m_gpu   = gpuMon.Read();
    m_procs = procMon.Read(setting("routerExe").toString(), setting("embedExe").toString());

    const QVariantMap r = m_procs["router"].toMap();
    if(r["up"].toBool() && r.contains("startedMs"))
    {
        const qint64 s = (NowMs() - r["startedMs"].toLongLong()) / 1000;
        m_uptime = s >= 86400 ? QString("%1 d %2 h").arg(s / 86400).arg(s % 86400 / 3600)
                 : s >= 3600  ? QString("%1 h %2 min").arg(s / 3600).arg(s % 3600 / 60)
                 : s >= 60    ? QString("%1 min").arg(s / 60) : QString("%1 s").arg(s);
    }
    else
        m_uptime.clear();
    Sample();
    m_samples++;
    emit changed();
}

void Backend::PollRouter()
{
    if(m_routerPending)
        return;
    m_routerPending = true;
    const QString base = setting("routerUrl").toString();
    QNetworkReply* rep = net.get(QNetworkRequest(QUrl(base + "/models")));
    connect(rep, &QNetworkReply::finished, this, [this, rep, base]() {
        rep->deleteLater();
        m_routerPending = false;
        const bool was = m_routerUp;
        if(rep->error() != QNetworkReply::NoError)
        {
            m_routerUp = false;
            m_model.clear();
            m_slots.clear();
            if(was) Diagnostics::Log("router stopped answering: " + rep->errorString());
            return;
        }
        m_routerUp = true;
        if(!was) Diagnostics::Log("router is answering at " + base);

        QVariantList models;
        QVariantMap loaded;
        for(const QJsonValue& v : QJsonDocument::fromJson(rep->readAll()).object()["data"].toArray())
        {
            const QJsonObject o = v.toObject();
            const QJsonObject st = o["status"].toObject();
            QStringList aliases;
            for(const QJsonValue& a : o["aliases"].toArray())
                aliases << a.toString();
            QVariantMap m { { "id", o["id"].toString() }, { "alias", aliases.join(", ") },
                            { "status", st["value"].toString() } };
            models.append(m);
            if(st["value"].toString() != "unloaded" && loaded.isEmpty())
            {
                loaded = m;
                QStringList args;
                for(const QJsonValue& a : st["args"].toArray())
                    args << a.toString();
                m_loadedArgs = args;
            }
        }
        std::sort(models.begin(), models.end(), [](const QVariant& a, const QVariant& b) {
            return a.toMap()["id"].toString() < b.toMap()["id"].toString(); });
        m_models = models;

        const QString id = loaded["id"].toString();
        if(id != m_model["id"].toString())
            Diagnostics::Log(id.isEmpty() ? "no model loaded" : QString("model %1: %2").arg(id, loaded["status"].toString()));
        if(id.isEmpty())
        {
            m_model.clear();
            m_slots.clear();
            m_loadedArgs.clear();
            return;
        }
        // Model details once per model (file, quant, slots, context, vision)
        if(m_propsFor != id && loaded["status"] == "loaded")
        {
            QNetworkReply* pr = net.get(QNetworkRequest(QUrl(base + "/props?model=" + QUrl::toPercentEncoding(id))));
            connect(pr, &QNetworkReply::finished, this, [this, pr, id]() {
                pr->deleteLater();
                if(pr->error() != QNetworkReply::NoError) return;
                const QJsonObject o = QJsonDocument::fromJson(pr->readAll()).object();
                m_props = { { "file", QFileInfo(o["model_path"].toString()).fileName() },
                            { "quant", o["model_ftype"].toString() },
                            { "slots", o["total_slots"].toInt() },
                            { "ctxPerSlot", o["default_generation_settings"].toObject()["n_ctx"].toInt() },
                            { "vision", o["modalities"].toObject()["vision"].toBool() } };
                m_propsFor = id;
            });
        }
        QVariantMap model = loaded;
        if(m_propsFor == id)
            for(auto it = m_props.cbegin(); it != m_props.cend(); ++it)
                model[it.key()] = it.value();
        m_model = model;

        if(loaded["status"] != "loaded")
        {
            m_slots.clear();
            return;
        }
        QNetworkReply* sr = net.get(QNetworkRequest(QUrl(base + "/slots?model=" + QUrl::toPercentEncoding(id))));
        connect(sr, &QNetworkReply::finished, this, [this, sr]() {
            sr->deleteLater();
            if(sr->error() != QNetworkReply::NoError) return;
            const qint64 now = clock.elapsed();
            const QVariantList names = setting("slotNames").toList();
            QVariantList list;
            for(const QJsonValue& v : QJsonDocument::fromJson(sr->readAll()).array())
            {
                const QJsonObject o = v.toObject();
                const int sid = o["id"].toInt();
                const bool busy = o["is_processing"].toBool();
                const qint64 task = o["id_task"].toVariant().toLongLong();
                const qint64 nPrompt = o["n_prompt_tokens"].toVariant().toLongLong();
                const qint64 done = o["n_prompt_tokens_processed"].toVariant().toLongLong();
                const qint64 decoded = o["next_token"].toArray().first().toObject()["n_decoded"].toVariant().toLongLong();
                const qint64 nCtx = o["n_ctx"].toVariant().toLongLong();

                SlotTrack& t = track[sid];
                if(t.task != task)
                {
                    t.task = task; t.decoded = decoded; t.prompt = done; t.atMs = now; t.changedMs = now;
                    t.rate = 0; t.promptRate = 0;
                }
                const double dt = (now - t.atMs) / 1000.0;
                if(dt > 0.2)
                {
                    const double r  = qMax(0.0, (decoded - t.decoded) / dt);
                    const double pr = qMax(0.0, (done - t.prompt) / dt);
                    t.rate       = busy ? (t.rate > 0 ? 0.5 * t.rate + 0.5 * r : r) : 0;
                    t.promptRate = busy ? (t.promptRate > 0 ? 0.5 * t.promptRate + 0.5 * pr : pr) : 0;
                    if(decoded != t.decoded || done != t.prompt)
                        t.changedMs = now;
                    t.decoded = decoded; t.prompt = done; t.atMs = now;
                }
                if(!busy)
                    t.changedMs = now;
                // The log's 3-second average is steadier than our own count, when it's fresh
                double rate = t.rate;
                if(busy && t.logAtMs > 0 && now - t.logAtMs < 4000 && t.logTps > 0)
                    rate = t.logTps;

                const QString phase = !busy ? "idle" : decoded == 0 ? "reading" : "writing";
                const int quiet = int((now - t.changedMs) / 1000);
                const qint64 last = t.lastAtMs > 0 ? (NowMs() - t.lastAtMs) / 1000 : -1;
                list.append(QVariantMap {
                    { "id", sid },
                    { "who", sid < names.size() && !names[sid].toString().isEmpty() ? names[sid].toString() : QString("Slot %1").arg(sid) },
                    { "busy", busy }, { "phase", phase },
                    { "rate", busy && phase == "writing" ? rate : 0.0 },
                    { "promptRate", busy && phase == "reading" ? t.promptRate : 0.0 },
                    { "promptTotal", nPrompt }, { "promptDone", done }, { "decoded", decoded },
                    { "ctx", nCtx }, { "ctxUsed", nPrompt + decoded },
                    { "stalled", busy && quiet >= STALL_SECONDS }, { "quiet", quiet },
                    { "lastPromptTps", t.lastPromptTps }, { "lastPromptTokens", t.lastPromptTokens },
                    { "lastGenTps", t.lastGenTps }, { "lastGenTokens", t.lastGenTokens },
                    { "lastAgo", last },
                });
                if(busy && quiet == STALL_SECONDS)
                    Diagnostics::Log(QString("slot %1 busy with no new tokens for %2 s").arg(sid).arg(quiet));
            }
            std::sort(list.begin(), list.end(), [](const QVariant& a, const QVariant& b) {
                return a.toMap()["id"].toInt() < b.toMap()["id"].toInt(); });
            m_slots = list;
        });
    });
}

void Backend::PollEmbed()
{
    if(m_embedPending)
        return;
    m_embedPending = true;
    const QString base = setting("embedUrl").toString();
    QNetworkReply* rep = net.get(QNetworkRequest(QUrl(base + "/slots")));
    connect(rep, &QNetworkReply::finished, this, [this, rep]() {
        rep->deleteLater();
        m_embedPending = false;
        const bool was = m_embedUp;
        m_embedUp = rep->error() == QNetworkReply::NoError;
        if(was != m_embedUp)
            Diagnostics::Log(m_embedUp ? "embedder is answering" : "embedder stopped answering: " + rep->errorString());
        bool busy = false;
        int nSlots = 0;
        if(m_embedUp)
            for(const QJsonValue& v : QJsonDocument::fromJson(rep->readAll()).array())
            {
                nSlots++;
                busy = busy || v.toObject()["is_processing"].toBool();
            }
        m_embed = { { "up", m_embedUp }, { "busy", busy }, { "slots", nSlots } };
    });
}

void Backend::ReadLog(bool initial)
{
    const QString p = path("routerLog");
    if(p != logPath)
    {
        logPath = p;
        logOffset = -1;
        initial = true;
    }
    QFile f(p);
    if(!f.open(QIODevice::ReadOnly))
        return;
    const qint64 size = f.size();
    if(logOffset < 0 || size < logOffset)
        logOffset = qMax<qint64>(0, size - 256 * 1024);     // first look: the last 256 KB
    if(size == logOffset)
        return;
    f.seek(logOffset);
    QByteArray data = f.read(qMin<qint64>(size - logOffset, 4 * 1024 * 1024));
    const int lastNl = data.lastIndexOf('\n');
    if(lastNl < 0)
        return;
    data.truncate(lastNl + 1);
    logOffset += data.size();
    const qint64 now = clock.elapsed();
    const qint64 wall = NowMs();
    for(const QByteArray& raw : data.split('\n'))
    {
        if(!raw.contains("print_timing"))
            continue;
        const QString line = QString::fromUtf8(raw);
        QRegularExpressionMatch m;
        if((m = RX_LIVE.match(line)).hasMatch())
        {
            if(initial) continue;                            // old progress lines say nothing about now
            SlotTrack& t = track[m.captured(1).toInt()];
            t.logTps = m.captured(5).toDouble();
            t.logAtMs = now;
        }
        else if((m = RX_PROMPT.match(line)).hasMatch())
        {
            SlotTrack& t = track[m.captured(1).toInt()];
            t.lastPromptTokens = m.captured(4).toLongLong();
            t.lastPromptTps = m.captured(5).toDouble();
            t.lastAtMs = initial ? 0 : wall;
        }
        else if((m = RX_EVAL.match(line)).hasMatch())
        {
            SlotTrack& t = track[m.captured(1).toInt()];
            t.lastGenTokens = m.captured(4).toLongLong();
            t.lastGenTps = m.captured(5).toDouble();
            t.lastAtMs = initial ? 0 : wall;
        }
    }
}

void Backend::Sample()
{
    double t0 = 0, t1 = 0;
    for(const QVariant& v : m_slots)
    {
        const QVariantMap s = v.toMap();
        if(s["id"].toInt() == 0) t0 = s["rate"].toDouble();
        if(s["id"].toInt() == 1) t1 = s["rate"].toDouble();
    }
    Push(h_tps0, t0);
    Push(h_tps1, t1);
    Push(h_gpuLoad, m_gpu["load"].toDouble());
    const double total = m_gpu["vramTotalMB"].toDouble();
    Push(h_vram, total > 0 ? 100.0 * m_gpu["vramUsedMB"].toDouble() / total : 0);
    Push(h_cpu, m_procs["model"].toMap()["cpu"].toDouble());
}

QVariantMap Backend::history() const
{
    return { { "tps0", ToList(h_tps0) }, { "tps1", ToList(h_tps1) }, { "gpuLoad", ToList(h_gpuLoad) },
             { "vram", ToList(h_vram) }, { "cpu", ToList(h_cpu) } };
}

// ---------------------------------------------------------------- settings screen

QVariantList Backend::presets()
{
    QString err;
    QVariantList p = ConfigReader::ReadPresets(path("presetsFile"), &err);
    if(!err.isEmpty())
        Diagnostics::Log("presets: " + err);
    // The loaded model first, then the global defaults, then the rest in file order
    const QString id = m_model["id"].toString();
    QVariantList out, rest;
    for(const QVariant& v : p)
    {
        QVariantMap s = v.toMap();
        s["loaded"] = !id.isEmpty() && s["name"].toString() == id;
        if(s["loaded"].toBool()) out.prepend(s);
        else if(s["global"].toBool()) out.append(s);
        else rest.append(s);
    }
    return out + rest;
}

QVariantList Backend::crossCheck()
{
    return ConfigReader::CrossCheck(ConfigReader::ReadPresets(path("presetsFile")), m_model["id"].toString(),
                                    path("hermesConfig"), path("hindsightEnv"));
}

QVariantMap Backend::files()
{
    QVariantMap out;
    for(const QString& k : { "presetsFile", "routerLog", "startScript", "hermesConfig", "hindsightEnv" })
        out[k] = QDir::toNativeSeparators(path(k));
    out["routerUrl"] = setting("routerUrl");
    out["embedUrl"]  = setting("embedUrl");
    out["settings"]  = QDir::toNativeSeparators(m_settingsFile);
    out["log"]       = QDir::toNativeSeparators(Diagnostics::LogFile());
    return out;
}

// ---------------------------------------------------------------- controls

void Backend::SetAction(const QString& text, const QString& kind, bool working)
{
    m_actionText = text;
    m_actionKind = kind;
    m_working = working;
    if(!text.isEmpty())
        Diagnostics::Log("action: " + text);
    emit actionChanged();
    // A finished, successful action fades after 12 s; problems stay until the next action
    if(!working && kind == "ok")
        QTimer::singleShot(12000, this, [this, text]() {
            if(m_actionText == text && !m_working)
            {
                m_actionText.clear();
                m_actionKind.clear();
                emit actionChanged();
            }
        });
}

void Backend::SwLog(const QString& line)
{
    // Server-Watcher keeps the start/stop record for every shared server
    QFile f(path("swLog"));
    if(f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        f.write((QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss") + " [llama-slate] " + line + "\n").toUtf8());
}

QString Backend::busyWarning() const
{
    QStringList busy;
    for(const QVariant& v : m_slots)
    {
        const QVariantMap s = v.toMap();
        if(s["busy"].toBool())
            busy << QString("%1 (slot %2) is %3").arg(s["who"].toString()).arg(s["id"].toInt())
                        .arg(s["phase"] == "reading" ? "reading a prompt" : "writing a reply");
    }
    if(m_embed["busy"].toBool())
        busy << "the embedder is working for Hindsight";
    return busy.join("; ");
}

void Backend::Post(const QString& p, const QJsonObject& body, const QString& done)
{
    QNetworkRequest req(QUrl(setting("routerUrl").toString() + p));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(10000);
    QNetworkReply* rep = net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(rep, &QNetworkReply::finished, this, [this, rep, done]() {
        rep->deleteLater();
        if(rep->error() == QNetworkReply::NoError)
            SetAction(done, "ok", false);
        else
            SetAction("Failed: " + rep->errorString() + " " + QString::fromUtf8(rep->readAll()).left(200), "bad", false);
        Poll();
    });
}

void Backend::unloadModel()
{
    const QString id = m_model["id"].toString();
    if(id.isEmpty())
    {
        SetAction("No model is loaded", "warn", false);
        return;
    }
    SetAction("Unloading " + id + "…", "", true);
    Post("/models/unload", { { "model", id } }, "Unloaded " + id + ". The next request loads it again.");
}

void Backend::loadModel(const QString& id)
{
    if(id.isEmpty())
        return;
    SetAction("Loading " + id + "… (the first load can take a minute)", "", true);
    Post("/models/load", { { "model", id } }, "Load of " + id + " requested");
}

void Backend::stopServers(const QString& which)
{
    QStringList exes;
    if(which == "all" || which == "router") exes << setting("routerExe").toString();
    if(which == "all" || which == "embed")  exes << setting("embedExe").toString();
    SetAction("Stopping " + exes.join(" and ") + "…", "", true);
    const QStringList ended = procMon.Stop(exes);
    for(const QString& e : ended)
    {
        Diagnostics::Log("stop: " + e);
        SwLog("stopped by the user: " + e);
    }
    SetAction(ended.isEmpty() ? "Nothing was running" : QString("Stopped: %1").arg(ended.join(", ")),
              ended.join(" ").contains("FAILED") || ended.join(" ").contains("could not") ? "bad" : "ok", false);
    Poll();
}

void Backend::startServers()
{
    const QString script = path("startScript");
    if(!QFileInfo::exists(script))
    {
        SetAction("Start script not found: " + QDir::toNativeSeparators(script), "bad", false);
        return;
    }
    SetAction("Starting llama.cpp…", "", true);
    // The script starts the servers through WMI (Server-Watcher), so they don't belong to this
    // window and keep running when it closes. It leaves servers that already run alone.
    QProcess p;
    p.setProgram("powershell.exe");
    p.setArguments({ "-NoProfile", "-ExecutionPolicy", "Bypass", "-WindowStyle", "Hidden", "-File", QDir::toNativeSeparators(script) });
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
    qint64 pid = 0;
    if(!p.startDetached(&pid))
    {
        SetAction("Could not run the start script: " + p.errorString(), "bad", false);
        return;
    }
    Diagnostics::Log(QString("start script running, pid %1").arg(pid));
    SwLog("start requested by the user (" + QDir::toNativeSeparators(script) + ")");
    WaitForStart(60);
}

void Backend::WaitForStart(int tries)
{
    if(m_routerUp && m_embedUp)
    {
        SetAction("llama.cpp is running. The model loads with the next request.", "ok", false);
        return;
    }
    if(tries <= 0)
    {
        SetAction(QString("Still not answering after 60 s (router %1, embedder %2). See the Server-Watcher log.")
                      .arg(m_routerUp ? "up" : "down", m_embedUp ? "up" : "down"), "bad", false);
        return;
    }
    QTimer::singleShot(1000, this, [this, tries]() { WaitForStart(tries - 1); });
}

void Backend::restartServers(const QString& which)
{
    stopServers(which);
    QStringList exes;
    if(which == "all" || which == "router") exes << setting("routerExe").toString();
    if(which == "all" || which == "embed")  exes << setting("embedExe").toString();
    // Wait until the old processes are gone (ports free), then start
    auto wait = std::make_shared<std::function<void(int)>>();
    *wait = [this, exes, wait](int left) {
        if(procMon.AnyRunning(exes) && left > 0)
        {
            QTimer::singleShot(250, this, [wait, left]() { (*wait)(left - 1); });
            return;
        }
        startServers();
    };
    (*wait)(40);
}

void Backend::openWebPage()
{
    QDesktopServices::openUrl(QUrl(setting("routerUrl").toString() + "/"));
}

void Backend::openLogFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(Diagnostics::LogFolder()));
}
