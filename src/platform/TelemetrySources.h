// Capability interfaces the collectors consume. One interface per kind of answer,
// never one object with everything: a backend that has no way to measure something
// leaves the corresponding capability out of Platform::has() and returns nullptr
// from the accessor, so the caller has exactly one way to be absent.
//
// Methods run on the GUI thread at the refresh cadence (250 ms … 10 s), so an implementation
// may only do work that is cheap enough to do every tick. The one exception is the process
// table, which ProcessModel reads on a worker thread; that interface says so where it is declared.
#pragma once

#include "PlatformTypes.h"

namespace platform {

class ICpuSource {
public:
    virtual ~ICpuSource() = default;

    // false when no CPU accounting is available at all; the collector then keeps
    // its previous values rather than reporting an idle machine.
    virtual bool readLoad(CpuLoadSample &out) = 0;
    virtual bool readLoadAverage(LoadAverage &out) = 0;

    // One entry per logical CPU, index == cpu number. Entries may be nullopt when
    // the platform exposes no frequency information.
    virtual QVector<std::optional<CoreClocks>> readClocks() = 0;

    // Read once at startup; a backend caches what it has to walk a topology for.
    virtual CpuIdentity identity() = 0;
};

class IMemorySource {
public:
    virtual ~IMemorySource() = default;

    virtual bool readCounters(MemoryCounters &out) = 0;
    virtual CompressedSwap readCompressedSwap() = 0;
};

class IDiskSource {
public:
    virtual ~IDiskSource() = default;

    // Whole drives only. A backend that also returned partitions would make the
    // collector count the same byte twice, once for the partition and once for the
    // disk that holds it.
    virtual QVector<DiskCounters> readCounters() = 0;

    // Asked for every device on every tick, so the backend is the one that caches:
    // the model string, the rotational flag and the temperature node are not cheap
    // enough to re-walk at the refresh cadence.
    virtual DiskIdentity identity(const QString &name) = 0;

    // Bytes in use on the filesystem mounted there, nullopt when the path cannot be
    // asked — which the UI renders as "size unknown", never as an empty disk.
    virtual std::optional<quint64> usedBytesFor(const QString &mountPoint) = 0;

    // Mounted filesystems a person would recognise as storage, for the low-space warning.
    // Read-only volumes and the kinds that cannot fill up belong to the backend's filter,
    // not to the caller's threshold logic.
    virtual QVector<UserFilesystem> userFilesystems() = 0;
};

class INetSource {
public:
    virtual ~INetSource() = default;

    // Called at the refresh cadence, so the implementation is the place that decides
    // what may be stale: an interface list has to be current to notice a cable being
    // unplugged, while an SSID is fetched from a cached round to the network service
    // instead of at the same rate. An empty vector means the platform could not be
    // asked, which the collector treats as "keep the last sample", never as "no
    // traffic".
    virtual QVector<NetInterface> readInterfaces() = 0;
};

class ISensorSource {
public:
    virtual ~ISensorSource() = default;

    // Called at the refresh cadence. An implementation that has more than one place to
    // look (Linux has hwmon and, for boards that expose nothing there, thermal zones)
    // resolves that itself: the collector asks for temperatures, not for a fallback
    // order.
    virtual QVector<TemperatureReading> readTemperatures() = 0;
    virtual QVector<FanReading> readFans() = 0;
    virtual CpuPower readCpuPower() = 0;
};

class ISystemSource {
public:
    virtual ~ISystemSource() = default;

    virtual std::optional<qint64> uptimeSeconds() = 0;

    // Potentially the most expensive call in the layer — a full process table — so the
    // collector decides how often to ask. nullopt when the count cannot be had.
    virtual std::optional<int> runningProcesses() = 0;
};

class IGpuSource {
public:
    virtual ~IGpuSource() = default;

    // NVML's API is NVIDIA's own and identical on every OS the driver ships for, so the
    // call sequence stays in the collector; the only platform question is where the
    // library is. First entry is the plain soname, later ones are the paths a driver
    // installed outside the loader's search path ends up at. The collector also uses the
    // first entry to name the library in its "not found" message.
    virtual QStringList nvmlCandidates() = 0;

    // Adapters visible without NVML, asked every tick: a card can appear or disappear.
    // A backend that names devices through an external tool caches the name per slot,
    // because the tool is slow and the answer is not going to change.
    virtual QVector<GpuCard> probeCards() = 0;

    // Driver version from wherever the platform records it when NVML is unusable — the
    // case of a loaded kernel module whose userspace NVML does not match it.
    virtual std::optional<QString> nvidiaDriverVersion() = 0;
};

// The process table is the widest platform dependency in the app: where the counters live,
// how an account id becomes a name, whether a task can be pinned to cores, and which call
// ends a process. This interface covers one read or one action on a pid; grouping, sorting,
// per-second rates and every label the table shows stay in ProcessModel.
class IProcessSource {
public:
    virtual ~IProcessSource() = default;

    // The most expensive call in the layer: one pass over every live process. ProcessModel
    // dispatches it to a QtConcurrent thread while the GUI thread keeps answering QML, so
    // an implementation must be re-entrant and must not cache between calls.
    virtual ProcessTableSample readTable() = 0;

    // Actions return the empty string on success and the message to show the user otherwise.
    // The wording names the platform's own mechanism because that is what the user can act
    // on from a shell.
    virtual QString terminate(int pid, bool force) = 0;
    virtual QString setPriority(int pid, int niceValue) = 0;
    virtual QString setAffinity(int pid, const QString &cpuList) = 0;

    // Extras for the detail drawer: "cwd", "status", "cgroup", "fdCount" and "environ" (itself
    // a map of the variables the platform could read). An empty map means the process is gone.
    // Which variables are worth showing is the model's decision, so the backend hands over
    // everything it can see and names nothing.
    virtual QVariantMap readExtras(int pid) = 0;
};

// The desktop's notification mechanism, whatever it is. The caller decides what to say and
// how urgent it is; the app id, the icon name and the timeout are the platform's own identity
// and belong to the backend.
class INotificationSource {
public:
    virtual ~INotificationSource() = default;

    // Would anything actually display this? The settings page's test button answers with a
    // reason instead of posting into nowhere.
    virtual bool serverPresent() = 0;

    virtual void post(const Notification &note) = 0;
};

// Running something as another user is the one place the app cannot act on its own, so every
// part of that question that differs between systems lives here: which program turns a
// command into a password prompt, which commands may be passed through it, and what to tell
// the person when nothing answered. Deciding *when* to ask, and reporting the outcome, stays
// in PolkitRunner. A platform with no backend returns nothing and no privileged control
// appears anywhere in the UI.
class IElevationSource {
public:
    virtual ~IElevationSource() = default;

    // The privileged operations this platform offers, allow-lists included.
    virtual QVector<PrivilegedAction> defaultActions() = 0;

    // Resolved on each launch rather than cached: a launcher installed after startup
    // should work without restarting the application.
    virtual ElevationLauncher launcher() = 0;
};

// The list of system services and what can be done to them. The manager answers slowly enough
// that a table of several hundred units must not block the GUI thread, so every read here is
// asynchronous: the reply is delivered on the asking thread and never after `owner` is
// destroyed, which lets a model pass itself. Whether a reply arrived is shown by the callback
// running at all — a manager that cannot be reached reports it through ServiceListing::error.
class IServiceSource {
public:
    virtual ~IServiceSource() = default;

    using ListingReady = std::function<void(const ServiceListing &)>;
    // nullopt when the unit answered nothing at all, which the table leaves at "—" rather
    // than rewriting as a stopped service.
    using CountersReady = std::function<void(std::optional<ServiceCounters>)>;
    using UnitInfoReady = std::function<void(std::optional<ServiceUnitInfo>)>;
    // `message` is the whole line for the operation log. Naming the manager's own calls in it
    // is deliberate: it is what a person can paste into a shell to reproduce the failure.
    using ActionReady = std::function<void(bool ok, const QString &message)>;

    // `scope` is the model's word ("system" or "user"); which bus or API that is stays here.
    virtual void requestListing(QObject *owner, const QString &scope, const ListingReady &) = 0;
    virtual void requestCounters(QObject *owner, const QString &scope, const QString &objectPath,
                                 const CountersReady &) = 0;
    virtual void requestUnitInfo(QObject *owner, const QString &scope, const QString &objectPath,
                                 const UnitInfoReady &) = 0;
    virtual void runAction(QObject *owner, const QString &scope, UnitAction action,
                           const QString &unitName, const ActionReady &) = 0;

    // Unit-name fragments whose service must not be stopped quietly: the ones that would take
    // the desktop, the network or this session down with them.
    virtual QStringList criticalUnitHints() = 0;
};

} // namespace platform
