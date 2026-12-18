// Llama Slate: GPU readings straight from the NVIDIA driver (nvml.dll, loaded at run time).
// Read-only. Nothing is installed; if the DLL or a reading is missing, that value is just absent.
#pragma once

#include <QString>
#include <QVariantMap>

class GpuMonitor
{
public:
    GpuMonitor();
    ~GpuMonitor();

    // ok, name, vramUsedMB, vramTotalMB, load, memLoad, tempC, powerW, powerLimitW, fan, clockCore, clockMem
    QVariantMap Read();
    bool        Available() const { return device != nullptr; }
    QString     Error() const     { return error; }

private:
    void*   lib    = nullptr;
    void*   device = nullptr;
    QString error;
    QString name;
};
