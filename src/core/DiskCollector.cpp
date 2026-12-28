#include "DiskCollector.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>
#include <QSet>

#include <algorithm>

void DiskCollector::setWindowSeconds(int s) {
    windowSeconds_ = qMax(5, s);
    readHist_.setWindowMs(windowSeconds_ * 1000);
    writeHist_.setWindowMs(windowSeconds_ * 1000);
    for (auto &h : devHist_) { h.r.setWindowMs(windowSeconds_ * 1000); h.w.setWindowMs(windowSeconds_ * 1000); }
    emit historyChanged();
}

void DiskCollector::refresh() {
    if (!source_) return;

    const QVector<platform::DiskCounters> counters = source_->readCounters();
    if (counters.isEmpty()) return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double elapsedS = std::max(0.05, double(timer_.restart()) / 1000.0);

    quint64 rDelta = 0, wDelta = 0;
    double maxBusy = 0;
    QVariantList devs;
    QSet<QString> seen;

    for (const auto &d : counters) {
        seen.insert(d.name);

        const Prev p = prev_.value(d.name, {d.readSectors, d.writeSectors, d.msBusy});
        const quint64 rB = (d.readSectors >= p.rSec ? d.readSectors - p.rSec : 0) * 512;
        const quint64 wB = (d.writeSectors >= p.wSec ? d.writeSectors - p.wSec : 0) * 512;
        const double busy = d.msBusy >= p.msBusy
            ? 100.0 * double(d.msBusy - p.msBusy) / (elapsedS * 1000.0) : 0.0;
        prev_.insert(d.name, {d.readSectors, d.writeSectors, d.msBusy});

        rDelta += rB;
        wDelta += wB;
        maxBusy = std::max(maxBusy, std::min(100.0, busy));

        const platform::DiskIdentity id = source_->identity(d.name);
        QVariantMap m;
        m[QStringLiteral("model")] = id.model;
        m[QStringLiteral("type")] = id.typeName;
        m[QStringLiteral("rotational")] = id.rotational;
        m[QStringLiteral("sizeBytes")] = id.sizeBytes;
        m[QStringLiteral("mounts")] = id.mounts;
        if (id.tempC) m[QStringLiteral("tempC")] = *id.tempC;

        m[QStringLiteral("name")] = d.name;
        m[QStringLiteral("readRate")] = double(rB) / elapsedS;
        m[QStringLiteral("writeRate")] = double(wB) / elapsedS;
        m[QStringLiteral("busy")] = std::min(100.0, busy);
        // Used capacity from the filesystems this disk hosts (absent when unmounted).
        quint64 used = 0;
        bool any = false;
        for (const QString &mp : id.mounts) {
            if (const auto u = source_->usedBytesFor(mp)) { used += *u; any = true; }
        }
        if (any) m[QStringLiteral("usedBytes")] = used;
        devs.append(m);

        auto &h = devHist_[d.name];
        h.r.setWindowMs(windowSeconds_ * 1000);
        h.w.setWindowMs(windowSeconds_ * 1000);
        h.r.push(nowMs, double(rB) / elapsedS / 1024.0); // KiB/s
        h.w.push(nowMs, double(wB) / elapsedS / 1024.0);
    }

    readRate_ = double(rDelta) / elapsedS;
    writeRate_ = double(wDelta) / elapsedS;
    busyPct_ = maxBusy;
    emit rateChanged();
    devices_ = devs;
    emit devicesChanged();

    readHist_.push(nowMs, readRate_ / (1024.0 * 1024.0)); // MiB/s
    writeHist_.push(nowMs, writeRate_ / (1024.0 * 1024.0));
    emit historyChanged();

    for (auto it = prev_.begin(); it != prev_.end();)
        if (!seen.contains(it.key())) it = prev_.erase(it); else ++it;
    for (auto it = devHist_.begin(); it != devHist_.end();)
        if (!seen.contains(it.key())) it = devHist_.erase(it); else ++it;
}
