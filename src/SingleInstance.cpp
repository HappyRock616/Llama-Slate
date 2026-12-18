// Llama Slate: one copy at a time; starting it again brings the running window to the front.
#include "SingleInstance.h"

#include <QObject>
#include <QtGlobal>
#include <QWinEventNotifier>
#include <windows.h>

namespace
{
    const wchar_t* MUTEX_NAME = L"Local\\LlamaSlate.Instance";
    const wchar_t* EVENT_NAME = L"Local\\LlamaSlate.ShowWindow";
    HANDLE         show_event = nullptr;
}

bool SingleInstance::AnotherIsRunning()
{
    if(qEnvironmentVariableIntValue("LLAMASLATE_SELFTEST") == 1 || qEnvironmentVariableIntValue("LLAMASLATE_SNAPSHOT") == 1)
        return false;                                   // the self-test runs beside a real copy

    HANDLE mutex = CreateMutexW(nullptr, FALSE, MUTEX_NAME);
    if(mutex == nullptr || GetLastError() != ERROR_ALREADY_EXISTS)
    {
        show_event = CreateEventW(nullptr, FALSE, FALSE, EVENT_NAME);
        return false;                                   // keep the mutex open for the life of the app
    }
    CloseHandle(mutex);
    if(HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, EVENT_NAME))
    {
        AllowSetForegroundWindow(ASFW_ANY);
        SetEvent(ev);
        CloseHandle(ev);
    }
    return true;
}

void SingleInstance::ListenForShow(QObject* owner, std::function<void()> show)
{
    if(!show_event)
        return;
    auto* notifier = new QWinEventNotifier(show_event, owner);
    QObject::connect(notifier, &QWinEventNotifier::activated, owner, [show](HANDLE) { show(); });
}
