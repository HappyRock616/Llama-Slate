// Llama Slate: a small always-at-hand control panel for the local llama.cpp servers.
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>

#include "Backend.h"
#include "Diagnostics.h"
#include "LineGraph.h"
#include "SelfTest.h"
#include "SingleInstance.h"

int main(int argc, char* argv[])
{
    const bool selftest = qEnvironmentVariableIntValue("LLAMASLATE_SELFTEST") == 1;
    const bool snapshot = qEnvironmentVariableIntValue("LLAMASLATE_SNAPSHOT") == 1;   // real data, read only
    if(SingleInstance::AnotherIsRunning())
        return 0;                                    // the running copy comes to the front instead

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("Llama Slate");
    QGuiApplication::setApplicationDisplayName("Llama Slate");
    QGuiApplication::setApplicationVersion("0.1.0");
    QGuiApplication::setWindowIcon(QIcon(":/qt/qml/LlamaSlate/icon.svg"));
    Diagnostics::Install(selftest || snapshot);
    QQuickStyle::setStyle("Basic");

    Backend backend;
    qmlRegisterSingletonInstance("LlamaSlate", 1, 0, "Backend", &backend);
    qmlRegisterType<LineGraph>("LlamaSlate", 1, 0, "LineGraph");

    QQmlApplicationEngine engine;
    SelfTest test(&backend, &engine);
    if(selftest && !test.Prepare())
        return 2;

    engine.load(QUrl("qrc:/qt/qml/LlamaSlate/Main.qml"));
    if(engine.rootObjects().isEmpty())
    {
        Diagnostics::Log("FATAL: the window did not load (see the QML errors above)");
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    SingleInstance::ListenForShow(&app, [window]() {
        if(!window) return;
        window->show();
        window->raise();
        window->requestActivate();
    });

    if(selftest)
        test.Run();
    else if(snapshot)
        test.Snapshot();
    const int code = app.exec();
    Diagnostics::Log(QString("---- Llama Slate ended (code %1)").arg(code));
    return code;
}
