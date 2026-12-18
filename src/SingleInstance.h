// Llama Slate: one copy at a time; starting it again brings the running window to the front.
#pragma once

#include <functional>

class QObject;

namespace SingleInstance
{
    bool AnotherIsRunning();                                       // true = told the running copy to show itself
    void ListenForShow(QObject* owner, std::function<void()> show);
}
