// Linux answers the capability interfaces from /proc and /sys. The classes live in
// namespace platform next to the interfaces they implement rather than in a nested
// `linux` namespace, because `linux` is a predefined macro on this toolchain and
// would not compile as an identifier.
#pragma once

#include "platform/TelemetrySources.h"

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

} // namespace platform
