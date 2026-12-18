// Llama Slate: GPU readings straight from the NVIDIA driver (nvml.dll, loaded at run time).
#include "GpuMonitor.h"

#include <windows.h>

namespace
{
    // The few NVML types and calls used here (stable C API since driver R450)
    typedef int nvmlReturn_t;
    typedef void* nvmlDevice_t;
    struct nvmlMemory_t      { unsigned long long total, free, used; };
    struct nvmlUtilization_t { unsigned int gpu, memory; };

    typedef nvmlReturn_t (*InitFn)();
    typedef nvmlReturn_t (*ShutdownFn)();
    typedef nvmlReturn_t (*HandleFn)(unsigned int, nvmlDevice_t*);
    typedef nvmlReturn_t (*NameFn)(nvmlDevice_t, char*, unsigned int);
    typedef nvmlReturn_t (*MemFn)(nvmlDevice_t, nvmlMemory_t*);
    typedef nvmlReturn_t (*UtilFn)(nvmlDevice_t, nvmlUtilization_t*);
    typedef nvmlReturn_t (*TempFn)(nvmlDevice_t, int, unsigned int*);
    typedef nvmlReturn_t (*UIntFn)(nvmlDevice_t, unsigned int*);
    typedef nvmlReturn_t (*ClockFn)(nvmlDevice_t, int, unsigned int*);

    template<typename T> T Fn(void* lib, const char* name)
    {
        return lib ? reinterpret_cast<T>(GetProcAddress((HMODULE)lib, name)) : nullptr;
    }
}

GpuMonitor::GpuMonitor()
{
    lib = LoadLibraryW(L"nvml.dll");            // System32 on current drivers
    if(!lib)
    {
        error = "nvml.dll not found (no NVIDIA driver?)";
        return;
    }
    auto init = Fn<InitFn>(lib, "nvmlInit_v2");
    auto get  = Fn<HandleFn>(lib, "nvmlDeviceGetHandleByIndex_v2");
    if(!init || !get || init() != 0)
    {
        error = "NVML did not start";
        return;
    }
    nvmlDevice_t d = nullptr;
    if(get(0, &d) != 0 || !d)
    {
        error = "no NVIDIA GPU found";
        return;
    }
    device = d;
    char buf[96] = {};
    if(auto nm = Fn<NameFn>(lib, "nvmlDeviceGetName"); nm && nm(d, buf, sizeof(buf)) == 0)
        name = QString::fromLatin1(buf);
}

GpuMonitor::~GpuMonitor()
{
    if(device)
        if(auto sd = Fn<ShutdownFn>(lib, "nvmlShutdown"))
            sd();
    if(lib)
        FreeLibrary((HMODULE)lib);
}

QVariantMap GpuMonitor::Read()
{
    QVariantMap g;
    g["ok"] = device != nullptr;
    if(!device)
    {
        g["error"] = error;
        return g;
    }
    nvmlDevice_t d = device;
    g["name"] = name;

    nvmlMemory_t mem {};
    if(auto f = Fn<MemFn>(lib, "nvmlDeviceGetMemoryInfo"); f && f(d, &mem) == 0)
    {
        g["vramUsedMB"]  = double(mem.used)  / (1024.0 * 1024.0);
        g["vramTotalMB"] = double(mem.total) / (1024.0 * 1024.0);
    }
    nvmlUtilization_t u {};
    if(auto f = Fn<UtilFn>(lib, "nvmlDeviceGetUtilizationRates"); f && f(d, &u) == 0)
    {
        g["load"]    = int(u.gpu);
        g["memLoad"] = int(u.memory);
    }
    unsigned int v = 0;
    if(auto f = Fn<TempFn>(lib, "nvmlDeviceGetTemperature"); f && f(d, 0 /*GPU*/, &v) == 0)
        g["tempC"] = int(v);
    if(auto f = Fn<UIntFn>(lib, "nvmlDeviceGetPowerUsage"); f && f(d, &v) == 0)
        g["powerW"] = v / 1000.0;
    if(auto f = Fn<UIntFn>(lib, "nvmlDeviceGetEnforcedPowerLimit"); f && f(d, &v) == 0)
        g["powerLimitW"] = v / 1000.0;
    if(auto f = Fn<UIntFn>(lib, "nvmlDeviceGetFanSpeed"); f && f(d, &v) == 0)
        g["fan"] = int(v);
    if(auto f = Fn<ClockFn>(lib, "nvmlDeviceGetClockInfo"); f)
    {
        if(f(d, 0 /*graphics*/, &v) == 0) g["clockCore"] = int(v);
        if(f(d, 2 /*memory*/,   &v) == 0) g["clockMem"]  = int(v);
    }
    return g;
}
