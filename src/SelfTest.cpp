// Llama Slate self-test: runs the real app against FakeLlama and checks what it shows and does.
#include "SelfTest.h"

#include "Backend.h"
#include "Diagnostics.h"
#include "FakeLlama.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

namespace
{
    void WriteFile(const QString& path, const QString& text)
    {
        QFile f(path);
        f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
        f.write(text.toUtf8());
    }
}

SelfTest::SelfTest(Backend* b, QQmlApplicationEngine* e, QObject* parent) : QObject(parent), backend(b), engine(e) {}

bool SelfTest::Prepare()
{
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    sandbox = Diagnostics::LogFolder() + "/selftest/sandbox_" + stamp;
    shots   = Diagnostics::LogFolder() + "/selftest/shots_" + stamp;
    QDir().mkpath(sandbox);
    QDir().mkpath(shots);
    marker  = sandbox + "/start-script-ran.txt";

    // Pretend presets, Hermes and Hindsight files that agree with each other
    WriteFile(sandbox + "/models.ini",
              "; test presets\n[*]\nflash-attn = on\ncache-type-k = q8_0\n\n"
              "; ---- the test main model: two slots\n[qwen4-test-q4]\nalias = qwen4-test:q4\nmodel = D:\\Models\\Qwen4-Test-Q4.gguf\n"
              "ctx-size = 368640\nparallel = 2\nkv-unified = false\nspec-type = none\ntemp = 1\n\n"
              "[qwen4-test-iq3]\nalias = qwen4-test:iq3\nmodel = D:\\Models\\Qwen4-Test-IQ3.gguf\nctx-size = 368640\nparallel = 2\n\n"
              "[small-test-9b]\nmodel = C:\\nowhere\\sha256-0123456789abcdef0123\nctx-size = 65536\n");
    WriteFile(sandbox + "/config.yaml",
              "model:\n  default: \"qwen4-test-q4\"   # comment\nagent:\n  reasoning_effort: \"low\"\n  reasoning_overrides:\n"
              "    \"qwen4-test-q4\": \"low\"\nproviders:\n  llama-cpp-local:\n    extra_body:\n      id_slot: 0\n    models:\n"
              "      qwen4-test-q4:\n        context_length: 184320\n      other:9b: {}\nauxiliary:\n  compression:\n    reasoning_effort: none\n");
    WriteFile(sandbox + "/hermes.env",
              "# test\nHINDSIGHT_API_LLM_PROVIDER=openai\nHINDSIGHT_API_LLM_MODEL=qwen4-test-q4\nHINDSIGHT_API_LLM_EXTRA_BODY={\"id_slot\":1}\n"
              "HINDSIGHT_API_LLM_TIMEOUT=300\nHINDSIGHT_API_RETAIN_LLM_REASONING_EFFORT=none\n");
    // The start script only leaves a marker: the self-test never starts real servers
    WriteFile(sandbox + "/Start-Test.ps1", QString("Set-Content -LiteralPath '%1' -Value 'ran'\n").arg(QDir::toNativeSeparators(marker)));

    fake = new FakeLlama(sandbox + "/router.log", this);
    if(!fake->Start())
    {
        Diagnostics::Log("SELF-TEST FAIL: fake servers could not listen");
        return false;
    }
    backend->setOverrides(QJsonObject {
        { "routerUrl",    QString("http://127.0.0.1:%1").arg(fake->RouterPort()) },
        { "embedUrl",     QString("http://127.0.0.1:%1").arg(fake->EmbedPort()) },
        { "routerExe",    "LlamaSlateSelftestNoSuchRouter.exe" },     // Stop must find nothing real to end
        { "embedExe",     "LlamaSlateSelftestNoSuchEmbed.exe" },
        { "routerLog",    sandbox + "/router.log" },
        { "presetsFile",  sandbox + "/models.ini" },
        { "startScript",  sandbox + "/Start-Test.ps1" },
        { "hermesConfig", sandbox + "/config.yaml" },
        { "hindsightEnv", sandbox + "/hermes.env" },
        { "swLog",        sandbox + "/server-watcher.log" },
    });
    Diagnostics::Log(QString("SELF-TEST: fake router :%1, fake embedder :%2, sandbox %3")
                         .arg(fake->RouterPort()).arg(fake->EmbedPort()).arg(QDir::toNativeSeparators(sandbox)));
    return true;
}

void SelfTest::Check(bool ok, const QString& what)
{
    if(!ok) failures++;
    report << QString("%1  %2").arg(ok ? "PASS" : "FAIL", what);
    Diagnostics::Log(QString("SELF-TEST %1: %2").arg(ok ? "PASS" : "FAIL", what));
}

void SelfTest::Shot(const QString& name)
{
    if(!window) return;
    const QString file = shots + "/" + name + ".png";
    Check(window->grabWindow().save(file), "screenshot " + name);
}

void SelfTest::Ui(const QString& cmd, const QVariant& arg)
{
    if(!window) return;
    QVariant ret;
    QMetaObject::invokeMethod(window, "selfTest", Q_RETURN_ARG(QVariant, ret), Q_ARG(QVariant, cmd), Q_ARG(QVariant, arg));
}

void SelfTest::After(int ms, std::function<void()> next)
{
    QTimer::singleShot(ms, this, next);
}

void SelfTest::Run()
{
    window = engine->rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(engine->rootObjects().first());
    Check(window != nullptr, "main window loaded");
    if(!window) { Finish(); return; }

    After(6000, [this]() {
        Check(backend->routerUp(), "router answers");
        Check(backend->embedUp(), "embedder answers");
        const QVariantMap m = backend->model();
        Check(m["id"] == "qwen4-test-q4" && m["status"] == "loaded", "loaded model shown: " + m["id"].toString());
        Check(m["file"] == "Qwen4-Test-Q4.gguf" && m["slots"] == 2 && m["ctxPerSlot"] == 184320, "model details (file, 2 slots, 184K each)");
        const QVariantList slotRows = backend->slotList();
        Check(slotRows.size() == 2, QString("two slots listed (%1)").arg(slotRows.size()));
        if(slotRows.size() == 2)
        {
            const QVariantMap s0 = slotRows[0].toMap(), s1 = slotRows[1].toMap();
            Check(s0["who"] == "Tony" && s0["phase"] == "writing" && s0["rate"].toDouble() > 20,
                  QString("slot 0 Tony writing at %1 t/s").arg(s0["rate"].toDouble(), 0, 'f', 1));
            Check(s1["who"] == "Hindsight" && s1["busy"].toBool(), "slot 1 Hindsight busy (" + s1["phase"].toString() + ")");
            Check(qAbs(s0["lastPromptTps"].toDouble() - 661.62) < 0.01 && s0["lastGenTokens"] == 183,
                  "last finished task read from the log (661.6 t/s prompt, 183 tokens)");
        }
        const QVariantList tps = backend->history()["tps0"].toList();
        Check(tps.size() >= 5 && tps.last().toDouble() > 0, QString("graph history filling (%1 samples)").arg(tps.size()));
        const QVariantMap g = backend->gpu();
        Check(g["ok"].toBool() && g["vramTotalMB"].toDouble() > 1000, "GPU read from the NVIDIA driver: " + g["name"].toString());
        Check(backend->presets().size() == 4 && backend->presets().first().toMap()["loaded"].toBool(), "presets read, loaded one first");
        int warn = 0;
        for(const QVariant& r : backend->crossCheck())
            if(r.toMap()["state"] == "warn") { warn++; Diagnostics::Log("cross-check warn: " + r.toMap()["label"].toString()); }
        Check(warn == 0, QString("llama.cpp / Hermes / Hindsight agree (%1 warnings)").arg(warn));
        Check(!backend->busyWarning().isEmpty(), "busy warning: " + backend->busyWarning());
        Shot("01_dashboard_dark_orange");
        Ui("scroll", true);
        QCoreApplication::processEvents();
        Shot("01b_dashboard_lower");
        Ui("scroll", false);

        Ui("settings", true);
        After(600, [this]() {
            Shot("02_settings_presets");
            Ui("settingsTab", 1);
            After(400, [this]() {
                Shot("03_settings_tony_hindsight");
                Ui("settingsTab", 2);
                After(400, [this]() {
                    Shot("04_settings_panel");
                    Ui("settings", false);
                    Ui("look", "light");
                    After(600, [this]() {
                        Shot("05_dashboard_light");
                        Ui("look", "dark");
                        Ui("theme", "turquoise");
                        After(600, [this]() {
                            Shot("06_dashboard_turquoise");
                            Ui("theme", "orange");
                            Ui("confirm", "restart");
                            After(500, [this]() {
                                Shot("07_confirm_restart");
                                Ui("confirm", "");
                                // Unload through the same call the button makes
                                backend->unloadModel();
                                After(2500, [this]() {
                                    Check(fake->unloadCalls == 1 && backend->model().isEmpty(), "Unload: router told, panel shows no model");
                                    Shot("08_no_model");
                                    backend->loadModel("qwen4-test-iq3");
                                    After(4000, [this]() {
                                        Check(fake->loadCalls == 1 && backend->model()["id"] == "qwen4-test-iq3" &&
                                              backend->model()["status"] == "loaded", "Load: the picked model is loaded");
                                        backend->stopServers("all");
                                        Check(backend->actionText() == "Nothing was running" && backend->actionKind() == "ok",
                                              "Stop: only the named exes are ended (none in the test)");
                                        backend->startServers();
                                        After(8000, [this]() {
                                            Check(QFile::exists(marker), "Start: the start script ran (hidden, detached)");
                                            Check(backend->actionKind() == "ok", "Start: reports running");
                                            QFile sw(sandbox + "/server-watcher.log");
                                            Check(sw.open(QIODevice::ReadOnly) && sw.readAll().contains("start requested"),
                                                  "Server-Watcher record written");
                                            Shot("09_after_actions");
                                            Finish();
                                        });
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
    });
}

void SelfTest::Snapshot()
{
    window = engine->rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(engine->rootObjects().first());
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    shots = Diagnostics::LogFolder() + "/selftest/real_" + stamp;
    QDir().mkpath(shots);
    After(7000, [this]() {
        const QVariantMap m = backend->model();
        Diagnostics::Log(QString("REAL: router %1, embedder %2, model %3 (%4), slots %5, gpu %6")
                             .arg(backend->routerUp()).arg(backend->embedUp()).arg(m["id"].toString(), m["status"].toString())
                             .arg(backend->slotList().size()).arg(backend->gpu()["name"].toString()));
        for(const QVariant& s : backend->slotList())
            Diagnostics::Log("REAL slot: " + QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(s.toMap())).toJson(QJsonDocument::Compact)));
        Diagnostics::Log("REAL procs: " + QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(backend->procs())).toJson(QJsonDocument::Compact)));
        for(const QVariant& r : backend->crossCheck())
        {
            const QVariantMap x = r.toMap();
            Diagnostics::Log(QString("REAL check [%1] %2 = %3 (%4) %5").arg(x["group"].toString(), x["label"].toString(), x["value"].toString(),
                                                                     x["state"].toString(), x["note"].toString()));
        }
        Diagnostics::Log(QString("REAL presets: %1").arg(backend->presets().size()));
        Shot("real_01_dashboard");
        Ui("scroll", true);
        QCoreApplication::processEvents();
        Shot("real_02_lower");
        Ui("scroll", false);
        Ui("settings", true);
        After(600, [this]() {
            Shot("real_03_models");
            Ui("settingsTab", 1);
            After(400, [this]() {
                Shot("real_04_tony_hindsight");
                Diagnostics::Log(QString("REAL snapshot done, %1 warnings").arg(Diagnostics::WarningCount()));
                QCoreApplication::exit(Diagnostics::WarningCount() == 0 && failures == 0 ? 0 : 2);
            });
        });
    });
}

void SelfTest::Finish()
{
    const int warnings = Diagnostics::WarningCount();
    Check(warnings == 0, QString("no Qt/QML warnings (%1)").arg(warnings));
    Diagnostics::Log("SELF-TEST SUMMARY\n" + report.join("\n"));
    Diagnostics::Log(QString("SELF-TEST %1: %2 failures, screenshots in %3")
                         .arg(failures == 0 ? "PASSED" : "FAILED").arg(failures).arg(QDir::toNativeSeparators(shots)));
    QCoreApplication::exit(failures == 0 ? 0 : 2);
}
