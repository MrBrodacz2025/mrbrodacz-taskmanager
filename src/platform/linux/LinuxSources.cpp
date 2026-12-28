#include "LinuxSources.h"

#include "core/Parsers.h"
#include "core/Sysfs.h"

#include <QDir>
#include <QHash>

namespace platform {

bool LinuxCpuSource::readLoad(CpuLoadSample &out) {
    const QByteArray stat = sysfs::read(QStringLiteral("/proc/stat"));
    if (stat.isEmpty()) return false;

    bool haveAggregate = false;
    for (const QByteArray &line : stat.split('\n')) {
        const auto t = parsers::parseCpuLine(QByteArrayView(line));
        if (!t) continue;
        // "cpu  …" is the aggregate, "cpuN …" is logical CPU N. The index comes out
        // of the name so a backend that numbers differently still fills the vector.
        const QString key = QString::fromLatin1(line.mid(3, line.indexOf(' ') - 3));
        if (key.isEmpty()) {
            out.aggregate = *t;
            haveAggregate = true;
            continue;
        }
        bool ok = false;
        const int index = key.toInt(&ok);
        if (!ok || index < 0) continue;
        if (out.cores.size() <= index) out.cores.resize(index + 1);
        out.cores[index] = *t;
    }
    return haveAggregate;
}

bool LinuxCpuSource::readLoadAverage(LoadAverage &out) {
    const auto la = parsers::parseLoadAvg(QByteArrayView(sysfs::read(QStringLiteral("/proc/loadavg"))));
    if (!la) return false;
    out.l1 = la->l1;
    out.l5 = la->l5;
    out.l15 = la->l15;
    return true;
}

QVector<std::optional<CoreClocks>> LinuxCpuSource::readClocks() {
    const QDir cpuDir(QStringLiteral("/sys/devices/system/cpu"));
    QVector<std::optional<CoreClocks>> clocks;
    for (const QString &name : cpuDir.entryList({QStringLiteral("cpu[0-9]*"),
                                                 QStringLiteral("cpu[0-9][0-9]*")},
                                                QDir::Dirs)) {
        bool ok = false;
        const int index = name.mid(3).toInt(&ok);
        if (!ok || index < 0) continue;
        if (clocks.size() <= index) clocks.resize(index + 1);

        const QString base = cpuDir.filePath(name) + QStringLiteral("/cpufreq/");
        CoreClocks clocksForCore;
        // scaling_cur_freq is what the scheduler is allowed to use; some drivers only
        // ever publish cpuinfo_cur_freq, which is the measured value.
        if (const auto khz = sysfs::readNumber(base + QStringLiteral("scaling_cur_freq")))
            clocksForCore.currentMHz = *khz / 1000.0;
        else if (const auto khz = sysfs::readNumber(base + QStringLiteral("cpuinfo_cur_freq")))
            clocksForCore.currentMHz = *khz / 1000.0;
        if (const auto khz = sysfs::readNumber(base + QStringLiteral("cpuinfo_max_freq")))
            clocksForCore.maxMHz = *khz / 1000.0;
        clocks[index] = clocksForCore;
    }
    return clocks;
}

CpuIdentity LinuxCpuSource::identity() {
    if (identityRead_) return cachedIdentity_;
    identityRead_ = true;

    QString flags;
    for (const auto &line : sysfs::lines(sysfs::read(QStringLiteral("/proc/cpuinfo")))) {
        if (cachedIdentity_.model.isEmpty() && line.startsWith(QStringLiteral("model name")))
            cachedIdentity_.model = line.section(QLatin1Char(':'), 1).trimmed();
        if (flags.isEmpty() && line.startsWith(QStringLiteral("flags"))) flags = line;
        if (!cachedIdentity_.model.isEmpty() && !flags.isEmpty()) break;
    }
    cachedIdentity_.virtualization =
        flags.contains(QStringLiteral(" vmx ")) || flags.contains(QStringLiteral(" svm "));

    // SMT threads per core from cpu0's sibling list, which arrives as "0,8" or "0-7".
    const QString siblings =
        sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/topology/thread_siblings_list"));
    int perCore = 0;
    for (const QString &part : siblings.split(QLatin1Char(','))) {
        const auto range = part.split(QLatin1Char('-'));
        perCore += range.size() == 2 ? range.at(1).toInt() - range.at(0).toInt() + 1 : 1;
    }
    cachedIdentity_.threadsPerCore = perCore < 1 ? 1 : perCore;

    const QString l3 =
        sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/cache/index3/size"));
    bool ok = false;
    int kib = 0;
    if (l3.endsWith(QLatin1Char('K'))) kib = l3.chopped(1).toInt(&ok);
    else if (l3.endsWith(QLatin1Char('M'))) kib = l3.chopped(1).toInt(&ok) * 1024;
    if (ok && kib > 0) cachedIdentity_.l3KiB = kib;

    cachedIdentity_.baseMHz =
        sysfs::readNumber(QStringLiteral("/sys/devices/system/cpu/cpu0/cpufreq/base_frequency"))
            .value_or(0) /
        1000.0;

    return cachedIdentity_;
}

bool LinuxMemorySource::readCounters(MemoryCounters &out) {
    const auto info = parsers::parseMeminfo(sysfs::read(QStringLiteral("/proc/meminfo")));
    if (info.isEmpty()) return false;

    auto pick = [&info](const QString &key) -> std::optional<quint64> {
        const auto it = info.constFind(key);
        return it == info.constEnd() ? std::nullopt : std::optional<quint64>(*it);
    };

    out.total = pick(QStringLiteral("MemTotal"));
    out.available = pick(QStringLiteral("MemAvailable"));
    // Page cache only counts when the kernel separates it from reclaimable slab.
    if (info.contains(QStringLiteral("Cached")) || info.contains(QStringLiteral("SReclaimable")))
        out.cached = info.value(QStringLiteral("Cached")) + info.value(QStringLiteral("SReclaimable"));
    out.buffers = pick(QStringLiteral("Buffers"));
    out.shared = pick(QStringLiteral("Shmem"));
    out.swapTotal = pick(QStringLiteral("SwapTotal"));
    out.swapFree = pick(QStringLiteral("SwapFree"));
    return out.total.has_value();
}

CompressedSwap LinuxMemorySource::readCompressedSwap() {
    CompressedSwap swap;
    const quint64 total = sysfs::readText(QStringLiteral("/sys/block/zram0/disksize")).toULongLong();
    if (total == 0) return swap;

    swap.present = true;
    swap.totalBytes = total;
    // mm_stat: orig_data_size compr_data_size same_merged mem_used_total …
    const auto columns =
        sysfs::readText(QStringLiteral("/sys/block/zram0/mm_stat")).simplified().split(QLatin1Char(' '));
    if (columns.size() >= 4) swap.usedBytes = columns.at(3).toULongLong();
    return swap;
}

} // namespace platform
