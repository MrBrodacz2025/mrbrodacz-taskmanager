// Entry point of the platform layer. A collector asks for a capability and either
// gets a source or gets nullptr; it never asks which operating system it is on.
//
// Adding a backend means adding one directory under src/platform/ and selecting it
// in Platform.cpp — no file in src/core/ changes. A platform that has no backend
// yet still builds and runs: every source is null, every collector keeps its
// "unavailable" state, and the UI shows the reason instead of invented numbers.
#pragma once

#include "TelemetrySources.h"

#include <QString>

#include <memory>

namespace platform {

class Platform {
public:
    // One bit per capability the layer can currently answer for. Grows as backends
    // gain coverage; a caller should ask for the source it needs, not for the bit.
    enum Capability {
        CpuTelemetry,
        MemoryTelemetry,
        DiskTelemetry,
        NetworkTelemetry,
        SensorTelemetry,
        SystemTelemetry,
        GpuTelemetry,
        ProcessTelemetry,
        NotificationDelivery,
        PrivilegedExecution,
        ServiceManagement,
    };

    // Created on first use and kept for the life of the process: the sources hold
    // per-CPU baselines that must survive a collector being rebuilt.
    static const Platform &get();

    bool has(Capability capability) const;

    // nullptr unless has() says the capability exists.
    ICpuSource *cpu() const { return cpu_.get(); }
    IMemorySource *memory() const { return memory_.get(); }
    IDiskSource *disk() const { return disk_.get(); }
    INetSource *net() const { return net_.get(); }
    ISensorSource *sensor() const { return sensor_.get(); }
    ISystemSource *system() const { return system_.get(); }
    IGpuSource *gpu() const { return gpu_.get(); }
    IProcessSource *process() const { return process_.get(); }
    INotificationSource *notification() const { return notification_.get(); }
    IElevationSource *elevation() const { return elevation_.get(); }
    IServiceSource *service() const { return service_.get(); }

    // "linux" today; the empty string means no backend was compiled in, which the
    // About page shows so a screenshot can never be mistaken for a real reading.
    QString osId() const { return osId_; }

    Platform(const Platform &) = delete;
    Platform &operator=(const Platform &) = delete;

private:
    Platform();
    ~Platform();

    std::unique_ptr<ICpuSource> cpu_;
    std::unique_ptr<IMemorySource> memory_;
    std::unique_ptr<IDiskSource> disk_;
    std::unique_ptr<INetSource> net_;
    std::unique_ptr<ISensorSource> sensor_;
    std::unique_ptr<ISystemSource> system_;
    std::unique_ptr<IGpuSource> gpu_;
    std::unique_ptr<IProcessSource> process_;
    std::unique_ptr<INotificationSource> notification_;
    std::unique_ptr<IElevationSource> elevation_;
    std::unique_ptr<IServiceSource> service_;
    QString osId_;
};

} // namespace platform
