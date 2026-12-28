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
    QVector<UserFilesystem> userFilesystems() override;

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

class LinuxGpuSource : public IGpuSource {
public:
    QStringList nvmlCandidates() override;
    QVector<GpuCard> probeCards() override;
    std::optional<QString> nvidiaDriverVersion() override;

private:
    QString slotName(const QString &slot);

    // lspci is a subprocess; the product name of a PCI slot does not change while the
    // system is up, so it is looked up once per slot.
    QHash<QString, QString> slotNames_;
};

class LinuxProcessSource : public IProcessSource {
public:
    ProcessTableSample readTable() override;
    QString terminate(int pid, bool force) override;
    QString setPriority(int pid, int niceValue) override;
    QString setAffinity(int pid, const QString &cpuList) override;
    QVariantMap readExtras(int pid) override;
};

class LinuxNotificationSource : public INotificationSource {
public:
    bool serverPresent() override;
    void post(const Notification &note) override;
};

class LinuxElevationSource : public IElevationSource {
public:
    QVector<PrivilegedAction> defaultActions() override;
    ElevationLauncher launcher() override;
};

class LinuxServiceSource : public IServiceSource {
public:
    void requestListing(QObject *owner, const QString &scope, const ListingReady &) override;
    void requestCounters(QObject *owner, const QString &scope, const QString &objectPath,
                         const CountersReady &) override;
    void requestUnitInfo(QObject *owner, const QString &scope, const QString &objectPath,
                         const UnitInfoReady &) override;
    void runAction(QObject *owner, const QString &scope, UnitAction action,
                   const QString &unitName, const ActionReady &) override;
    QStringList criticalUnitHints() override;
};

} // namespace platform
