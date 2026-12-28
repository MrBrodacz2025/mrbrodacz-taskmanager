// Capability interfaces the collectors consume. One interface per kind of answer,
// never one object with everything: a backend that has no way to measure something
// leaves the corresponding capability out of Platform::has() and returns nullptr
// from the accessor, so the caller has exactly one way to be absent.
//
// All methods run on the GUI thread at the refresh cadence (250 ms … 10 s), so an
// implementation may only do work that is cheap enough to do every tick. Anything
// slower belongs in the collector's own async path, not behind this interface.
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

} // namespace platform
