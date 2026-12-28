// Linux answers the capability interfaces from /proc and /sys. The classes live in
// namespace platform next to the interfaces they implement rather than in a nested
// `linux` namespace, because `linux` is a predefined macro on this toolchain and
// would not compile as an identifier.
#pragma once

#include "platform/TelemetrySources.h"

#include <QHash>

namespace platform {

class LinuxCpuSource : public ICpuSource {
public:
    bool readLoad(CpuLoadSample &out) override;
    bool readLoadAverage(LoadAverage &out) override;
    QVector<std::optional<CoreClocks>> readClocks() override;
    CpuIdentity identity() override;

private:
    CpuIdentity cachedIdentity_;
    bool identityRead_ = false;
};

class LinuxMemorySource : public IMemorySource {
public:
    bool readCounters(MemoryCounters &out) override;
    CompressedSwap readCompressedSwap() override;
};

class LinuxDiskSource : public IDiskSource {
public:
    QVector<DiskCounters> readCounters() override;
    DiskIdentity identity(const QString &name) override;
    std::optional<quint64> usedBytesFor(const QString &mountPoint) override;

private:
    DiskIdentity readIdentity(const QString &name);

    // Mirrors the collector's old meta_ cache: a drive's model, size and mount list
    // are read the first time it appears and never again.
    QHash<QString, DiskIdentity> identities_;
};

class LinuxNetSource : public INetSource {
public:
    QVector<NetInterface> readInterfaces() override;
};

class LinuxSensorSource : public ISensorSource {
public:
    QVector<TemperatureReading> readTemperatures() override;
    QVector<FanReading> readFans() override;
    CpuPower readCpuPower() override;
};

class LinuxSystemSource : public ISystemSource {
public:
    std::optional<qint64> uptimeSeconds() override;
    std::optional<int> runningProcesses() override;
};

} // namespace platform
