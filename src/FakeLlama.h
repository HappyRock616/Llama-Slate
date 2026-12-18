// Llama Slate self-test: a pretend llama.cpp router + embedder on free local ports, and a pretend
// router log, so the whole app runs end to end without touching the real servers.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

class QTcpServer;
class QTcpSocket;

class FakeLlama : public QObject
{
    Q_OBJECT
public:
    FakeLlama(const QString& logFile, QObject* parent = nullptr);
    bool    Start();
    quint16 RouterPort() const;
    quint16 EmbedPort() const;

    QString loaded = "qwen4-test-q4";       // "" = nothing loaded
    QString status = "loaded";              // loaded / loading
    int     unloadCalls = 0, loadCalls = 0;

private:
    void    Handle(QTcpSocket* s, bool router);
    QByteArray Answer(const QString& method, const QString& target, const QByteArray& body, bool router, int* code);
    void    Tick();

    QTcpServer*   router = nullptr;
    QTcpServer*   embed  = nullptr;
    QTimer        tick;
    QElapsedTimer clock;
    QString       logFile;
    qint64        task0 = 1000, task1 = 2000;
    qint64        decoded0 = 0, prompt1 = 0, decoded1 = 0;
};
