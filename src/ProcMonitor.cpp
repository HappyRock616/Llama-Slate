// Llama Slate: CPU and RAM of the llama.cpp processes only (found by exe name), plus stopping them.
#include "ProcMonitor.h"

#include <QDateTime>
#include <algorithm>
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

QList<ProcMonitor::Proc> ProcMonitor::List()
{
    QList<Proc> out;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if(snap == INVALID_HANDLE_VALUE)
        return out;
    PROCESSENTRY32W e {};
    e.dwSize = sizeof(e);
    for(BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e))
        out.append({ e.th32ProcessID, e.th32ParentProcessID, QString::fromWCharArray(e.szExeFile) });
    CloseHandle(snap);
    return out;
}

QVariantMap ProcMonitor::Stats(quint32 pid)
{
    QVariantMap m;
    m["up"]  = true;
    m["pid"] = pid;
    if(!clock.isValid())
        clock.start();
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if(!h)
        return m;
    FILETIME created, exited, kernel, user;
    if(GetProcessTimes(h, &created, &exited, &kernel, &user))
    {
        const quint64 cpu = (quint64(kernel.dwHighDateTime) << 32 | kernel.dwLowDateTime) +
                            (quint64(user.dwHighDateTime) << 32 | user.dwLowDateTime);
        const qint64 now = clock.elapsed();
        if(last.contains(pid))
        {
            const CpuSample s = last[pid];
            const qint64 dt = now - s.wallMs;
            SYSTEM_INFO si;
            GetSystemInfo(&si);
            if(dt > 0)
                m["cpu"] = qBound(0.0, double(cpu - s.cpu100ns) / 10000.0 / double(dt) / si.dwNumberOfProcessors * 100.0, 100.0);
        }
        last[pid] = { cpu, now };
        const quint64 ft = quint64(created.dwHighDateTime) << 32 | created.dwLowDateTime;
        m["startedMs"] = qint64((ft - 116444736000000000ULL) / 10000ULL);   // FILETIME -> Unix ms
    }
    PROCESS_MEMORY_COUNTERS_EX pmc {};
    if(GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
    {
        m["ramMB"]     = double(pmc.PrivateUsage) / (1024.0 * 1024.0);
        m["workingMB"] = double(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
    CloseHandle(h);
    return m;
}

QVariantMap ProcMonitor::Read(const QString& routerExe, const QString& embedExe)
{
    const QList<Proc> all = List();
    QList<Proc> router, embed;
    for(const Proc& p : all)
    {
        if(p.exe.compare(routerExe, Qt::CaseInsensitive) == 0) router.append(p);
        else if(p.exe.compare(embedExe, Qt::CaseInsensitive) == 0) embed.append(p);
    }
    QVariantMap out;
    QVariantMap none { { "up", false } };
    out["router"] = none;
    out["model"]  = none;
    out["embed"]  = none;

    // The router is the copy whose parent is not another router copy; its children run the models
    for(const Proc& p : router)
    {
        bool child = false;
        for(const Proc& q : router)
            if(q.pid == p.parent) child = true;
        if(!child)
            out["router"] = Stats(p.pid);
        else
            out["model"] = Stats(p.pid);
    }
    if(!embed.isEmpty())
        out["embed"] = Stats(embed.first().pid);

    // Forget CPU samples of processes that are gone
    QHash<quint32, CpuSample> keep;
    for(const Proc& p : router + embed)
        if(last.contains(p.pid)) keep[p.pid] = last[p.pid];
    last = keep;
    return out;
}

bool ProcMonitor::AnyRunning(const QStringList& exes)
{
    for(const Proc& p : List())
        for(const QString& e : exes)
            if(p.exe.compare(e, Qt::CaseInsensitive) == 0)
                return true;
    return false;
}

QStringList ProcMonitor::Stop(const QStringList& exes)
{
    QStringList ended;
    QList<Proc> targets;
    for(const Proc& p : List())
        for(const QString& e : exes)
            if(p.exe.compare(e, Qt::CaseInsensitive) == 0)
                targets.append(p);

    // Children (model processes) before their router, so nothing is left orphaned holding VRAM
    auto isParent = [&](const Proc& p) {
        for(const Proc& q : targets)
            if(q.parent == p.pid) return true;
        return false;
    };
    std::stable_sort(targets.begin(), targets.end(), [&](const Proc& a, const Proc& b) { return !isParent(a) && isParent(b); });

    for(const Proc& p : targets)
    {
        HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, p.pid);
        if(!h)
        {
            ended << QString("%1 pid %2: could not open (%3)").arg(p.exe).arg(p.pid).arg(GetLastError());
            continue;
        }
        const bool ok = TerminateProcess(h, 0);
        if(ok)
            WaitForSingleObject(h, 5000);
        CloseHandle(h);
        ended << QString("%1 pid %2: %3").arg(p.exe).arg(p.pid).arg(ok ? "ended" : "FAILED to end");
    }
    return ended;
}
