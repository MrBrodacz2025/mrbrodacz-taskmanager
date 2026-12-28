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

} // namespace platform
