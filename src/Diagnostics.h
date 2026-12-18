// Llama Slate: log file, crash capture, no Windows pop-ups.
#pragma once

#include <QString>

namespace Diagnostics
{
    // Call once, right after the QGuiApplication exists. Opens <exe folder>\logs\llamaslate_<day>.log
    // (self-test: logs\selftest\selftest_<time>.log), routes Qt and QML messages into it, turns off
    // Windows error dialogs and writes a minidump + log line if the app crashes.
    void    Install(bool selftest);

    void    Log(const QString& line);
    QString LogFolder();
    QString LogFile();
    int     WarningCount();
}
