#include "MemCollector.h"

#include "platform/TelemetrySources.h"

#include <QDateTime>

void MemCollector::setWindowSeconds(int s) {
    hist_.setWindowMs(s * 1000);
    swapHist_.setWindowMs(s * 1000);
    emit historyChanged();
}

void MemCollector::refresh() {
    if (!source_) return;

    platform::MemoryCounters c;
    if (!source_->readCounters(c) || !c.total) return;

    total_ = *c.total;
    available_ = c.available.value_or(0);
    cached_ = c.cached.value_or(0);
    buffers_ = c.buffers.value_or(0);
    shared_ = c.shared.value_or(0);

    // Compressed swap is a device, not a counter: absent means no such device exists.
    const platform::CompressedSwap zram = source_->readCompressedSwap();
    zramTotal_ = zram.totalBytes;
    zramUsed_ = zram.usedBytes;

    used_ = total_ > available_ ? total_ - available_ : 0;
    usagePct_ = total_ ? 100.0 * double(used_) / double(total_) : 0.0;

    swapTotal_ = c.swapTotal.value_or(0);
    const quint64 swapFree = c.swapFree.value_or(0);
    swapUsed_ = swapTotal_ > swapFree ? swapTotal_ - swapFree : 0;
    swapPct_ = swapTotal_ ? 100.0 * double(swapUsed_) / double(swapTotal_) : 0.0;

    emit statsChanged();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    hist_.push(now, usagePct_);
    swapHist_.push(now, swapPct_);
    emit historyChanged();
}
