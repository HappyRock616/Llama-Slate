// Llama Slate: CPU and RAM of the llama.cpp processes only (found by exe name), plus stopping them.
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QElapsedTimer>

class ProcMonitor
{
public:
    struct Proc { quint32 pid = 0; quint32 parent = 0; QString exe; };

    // routerExe / embedExe like "Tony_Shared_LlamaCpp.exe". The router's children (one per loaded
    // model) carry the router's exe name.
    // Returns router{up,pid,cpu,ramMB,startedMs}, model{up,pid,cpu,ramMB}, embed{...}
    QVariantMap Read(const QString& routerExe, const QString& embedExe);

    // Ends every process with one of these exe names, children first. Returns what was ended.
    QStringList Stop(const QStringList& exes);
    bool        AnyRunning(const QStringList& exes);

private:
    QList<Proc> List();
    QVariantMap Stats(quint32 pid);

    struct CpuSample { quint64 cpu100ns = 0; qint64 wallMs = 0; };
    QHash<quint32, CpuSample> last;
    QElapsedTimer             clock;
};
