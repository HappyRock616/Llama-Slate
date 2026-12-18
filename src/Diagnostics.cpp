// Llama Slate: log file, crash capture, no Windows pop-ups.
#include "Diagnostics.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <atomic>
#include <cstdlib>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#endif

namespace
{
    QMutex           log_mutex;
    QFile            log_file;
    QString          log_folder;
    std::atomic<int> warning_count { 0 };
#ifdef _WIN32
    HANDLE           crash_log = INVALID_HANDLE_VALUE;
    wchar_t          dump_path[MAX_PATH] = L"";
#endif

    void Write(const QString& line)
    {
        QMutexLocker lock(&log_mutex);
        if(!log_file.isOpen())
            return;
        const QString text = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz") + "  " + line + "\n";
        log_file.write(text.toUtf8());
        log_file.flush();
    }

    void QtHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
    {
        const char* kind = "debug";
        switch(type)
        {
            case QtDebugMsg:    kind = "debug";   break;
            case QtInfoMsg:     kind = "info";    break;
            case QtWarningMsg:  kind = "WARNING"; warning_count++; break;
            case QtCriticalMsg: kind = "ERROR";   warning_count++; break;
            case QtFatalMsg:    kind = "FATAL";   warning_count++; break;
        }
        QString where;
        if(ctx.file)
            where = QString(" (%1:%2)").arg(QString::fromUtf8(ctx.file)).arg(ctx.line);
        Write(QString("[qt %1] %2%3").arg(kind, msg, where));
    }

    void TerminateHandler()
    {
        Write("FATAL: std::terminate called (uncaught C++ exception)");
        std::_Exit(3);
    }

#ifdef _WIN32
    LONG WINAPI CrashFilter(EXCEPTION_POINTERS* info)
    {
        char line[200];
        const int n = snprintf(line, sizeof(line), "\r\nFATAL: crash, exception 0x%08lX at %p; minidump next to the log\r\n",
                               info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
        if(crash_log != INVALID_HANDLE_VALUE && n > 0)
        {
            DWORD written = 0;
            WriteFile(crash_log, line, (DWORD)n, &written, nullptr);
        }
        HANDLE dump = CreateFileW(dump_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if(dump != INVALID_HANDLE_VALUE)
        {
            MINIDUMP_EXCEPTION_INFORMATION m;
            m.ThreadId          = GetCurrentThreadId();
            m.ExceptionPointers = info;
            m.ClientPointers    = FALSE;
            MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, MiniDumpNormal, &m, nullptr, nullptr);
            CloseHandle(dump);
        }
        return EXCEPTION_EXECUTE_HANDLER;   // end quietly: no Windows error box
    }
#endif
}

namespace Diagnostics
{
    void Install(bool selftest)
    {
        log_folder = QCoreApplication::applicationDirPath() + "/logs";
        const QString stamp = QDateTime::currentDateTime().toString(selftest ? "yyyyMMdd_HHmmss" : "yyyyMMdd");
        const QString folder = selftest ? log_folder + "/selftest" : log_folder;
        QDir().mkpath(folder);
        log_file.setFileName(folder + (selftest ? "/selftest_" : "/llamaslate_") + stamp + ".log");
        log_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);

        qInstallMessageHandler(QtHandler);
        std::set_terminate(TerminateHandler);

#ifdef _WIN32
        // No "program has stopped working", "DLL not found" or "insert disk" boxes
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        const QString dump = QDir::toNativeSeparators(folder + "/llamaslate_crash_" +
                                                      QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".dmp");
        dump.toWCharArray(dump_path);
        dump_path[dump.size()] = 0;
        crash_log = CreateFileW((const wchar_t*)QDir::toNativeSeparators(log_file.fileName()).utf16(), FILE_APPEND_DATA,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        SetUnhandledExceptionFilter(CrashFilter);
#endif
        Write(QString("---- Llama Slate %1 started (pid %2)%3").arg(QCoreApplication::applicationVersion())
                  .arg(QCoreApplication::applicationPid()).arg(selftest ? ", SELF-TEST" : ""));
    }

    void Log(const QString& line)   { Write(line); }
    QString LogFolder()             { return log_folder; }
    QString LogFile()               { return log_file.fileName(); }
    int WarningCount()              { return warning_count; }
}
