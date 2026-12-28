#include "MemCollector.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDateTime>

void MemCollector::setWindowSeconds(int s) {
    hist_.setWindowMs(s * 1000);
    swapHist_.setWindowMs(s * 1000);
    emit historyChanged();
}

void MemCollector::refresh() {
    const auto info = parsers::parseMeminfo(sysfs::read(QStringLiteral("/proc/meminfo")));
    if (info.isEmpty()) return;

    total_ = info.value(QStringLiteral("MemTotal"));
    available_ = info.value(QStringLiteral("MemAvailable"));
    cached_ = info.value(QStringLiteral("Cached")) + info.value(QStringLiteral("SReclaimable"));
    buffers_ = info.value(QStringLiteral("Buffers"));
    shared_ = info.value(QStringLiteral("Shmem"));

    // zram compressed-ram swap device, if present
    zramTotal_ = quint64(sysfs::readText(QStringLiteral("/sys/block/zram0/disksize")).toULongLong());
    zramUsed_ = 0;
    if (zramTotal_ > 0) {
        // mm_stat: orig_data_size compr_data_size same_merged mem_used_total ...
        const auto cols = sysfs::readText(QStringLiteral("/sys/block/zram0/mm_stat")).simplified().split(QLatin1Char(' '));
        if (cols.size() >= 4) zramUsed_ = cols.at(3).toULongLong();
    }
    used_ = total_ > available_ ? total_ - available_ : 0;
    usagePct_ = total_ ? 100.0 * double(used_) / double(total_) : 0.0;

    swapTotal_ = info.value(QStringLiteral("SwapTotal"));
    const quint64 swapFree = info.value(QStringLiteral("SwapFree"));
    swapUsed_ = swapTotal_ > swapFree ? swapTotal_ - swapFree : 0;
    swapPct_ = swapTotal_ ? 100.0 * double(swapUsed_) / double(swapTotal_) : 0.0;

    emit statsChanged();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    hist_.push(now, usagePct_);
    swapHist_.push(now, swapPct_);
    emit historyChanged();
}
