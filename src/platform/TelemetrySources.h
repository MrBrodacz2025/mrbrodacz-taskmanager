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

} // namespace platform
