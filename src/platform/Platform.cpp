#include "Platform.h"

#if defined(Q_OS_LINUX)
#include "linux/LinuxSources.h"
#endif

#include <QtGlobal>

namespace platform {

Platform::Platform() {
#if defined(Q_OS_LINUX)
    osId_ = QStringLiteral("linux");
    cpu_ = std::make_unique<LinuxCpuSource>();
    memory_ = std::make_unique<LinuxMemorySource>();
    disk_ = std::make_unique<LinuxDiskSource>();
    net_ = std::make_unique<LinuxNetSource>();
    sensor_ = std::make_unique<LinuxSensorSource>();
    system_ = std::make_unique<LinuxSystemSource>();
    gpu_ = std::make_unique<LinuxGpuSource>();
    process_ = std::make_unique<LinuxProcessSource>();
    notification_ = std::make_unique<LinuxNotificationSource>();
    elevation_ = std::make_unique<LinuxElevationSource>();
    service_ = std::make_unique<LinuxServiceSource>();
#else
    // No backend for this operating system. The collectors keep their unavailable
    // state, so the application still starts and says so on screen.
    osId_.clear();
#endif
}

Platform::~Platform() = default;

const Platform &Platform::get() {
    static const Platform instance;
    return instance;
}

bool Platform::has(Capability capability) const {
    switch (capability) {
    case CpuTelemetry: return cpu_ != nullptr;
    case MemoryTelemetry: return memory_ != nullptr;
    case DiskTelemetry: return disk_ != nullptr;
    case NetworkTelemetry: return net_ != nullptr;
    case SensorTelemetry: return sensor_ != nullptr;
    case SystemTelemetry: return system_ != nullptr;
    case GpuTelemetry: return gpu_ != nullptr;
    case ProcessTelemetry: return process_ != nullptr;
    case NotificationDelivery: return notification_ != nullptr;
    case PrivilegedExecution: return elevation_ != nullptr;
    case ServiceManagement: return service_ != nullptr;
    }
    return false;
}

} // namespace platform
