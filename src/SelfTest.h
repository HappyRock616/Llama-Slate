// Llama Slate self-test: runs the real app against FakeLlama, presses every button through the
// same code the window uses, saves screenshots and exits 0 (pass) or 2 (failures / warnings).
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariant>
#include <functional>

class Backend;
class FakeLlama;
class QQmlApplicationEngine;
class QQuickWindow;

class SelfTest : public QObject
{
    Q_OBJECT
public:
    SelfTest(Backend* backend, QQmlApplicationEngine* engine, QObject* parent = nullptr);
    bool Prepare();      // before the window loads: sandbox files, fake servers, overrides
    void Run();          // after the window loads
    void Snapshot();     // real data, read only: screenshots of every screen, then exit

private:
    void Check(bool ok, const QString& what);
    void Shot(const QString& name);
    void Ui(const QString& cmd, const QVariant& arg = QVariant());
    void After(int ms, std::function<void()> next);
    void Finish();

    Backend*               backend;
    QQmlApplicationEngine* engine;
    FakeLlama*             fake = nullptr;
    QQuickWindow*          window = nullptr;
    QString                sandbox, shots, marker;
    int                    failures = 0;
    QStringList            report;
};
