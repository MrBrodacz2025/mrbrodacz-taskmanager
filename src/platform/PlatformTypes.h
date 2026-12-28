// Value types shared by the collectors and the platform backends. They are the
// vocabulary of the abstraction: a backend converts whatever its OS offers into
// these structs, and a collector never learns where the number came from.
//
// Every field is optional-by-type. A platform that cannot report something leaves
// it nullopt, which is what makes the UI show "—" instead of a zero it never
// measured — the rule the whole application follows for unavailable data.
#pragma once

#include <QString>
#include <QtGlobal>
#include <QVector>

#include <optional>

namespace platform {

// CPU time in the kernel's own split. `total()` and `busy()` keep the Linux
// accounting rules (guest time is already inside user/nice, so it is subtracted
// again) because every collector computes percentages from them.
struct CpuTicks {
    quint64 user = 0, nice = 0, system = 0, idle = 0, iowait = 0,
            irq = 0, softirq = 0, steal = 0, guest = 0, guestNice = 0;

    quint64 total() const { return user + nice + system + idle + iowait + irq + softirq + steal; }
    quint64 busy() const { return total() - idle - iowait - guest - guestNice; }
};

// One instant of load: the aggregate plus one entry per logical CPU, indexed by
// the OS's own cpu number. `cores` stays empty on a platform that reports only a
// single figure, in which case the collector publishes no per-core rows at all.
struct CpuLoadSample {
    CpuTicks aggregate;
    QVector<CpuTicks> cores;
};

struct LoadAverage {
    double l1 = 0.0, l5 = 0.0, l15 = 0.0;
};

// Frequency of one logical CPU in MHz, nullopt when the OS hides it (a guest
// without cpufreq, or a platform with no such concept at all).
struct CoreClocks {
    std::optional<double> currentMHz;
    std::optional<double> maxMHz;
};

// Facts that do not change while the process runs, read once at startup.
struct CpuIdentity {
    QString model;
    int threadsPerCore = 0;
    int l3KiB = 0;
    double baseMHz = 0.0;
    bool virtualization = false;
};

// Memory in bytes. `available` is what the OS would give a new allocation without
// swapping, so `total - available` is the figure the UI shows as used; `cached`
// already includes whatever the OS counts as reclaimable.
struct MemoryCounters {
    std::optional<quint64> total;
    std::optional<quint64> available;
    std::optional<quint64> cached;
    std::optional<quint64> buffers;
    std::optional<quint64> shared;
    std::optional<quint64> swapTotal;
    std::optional<quint64> swapFree;
};

// Compressed swap in RAM (zram on Linux, a compressed page file elsewhere).
// `present` is false when there is no such device, which is different from a
// device that exists and holds nothing.
struct CompressedSwap {
    bool present = false;
    quint64 totalBytes = 0;
    quint64 usedBytes = 0;
};

} // namespace platform
