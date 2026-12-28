#include "DiskCollector.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDateTime>
#include <QDir>
#include <sys/statvfs.h>

static QString diskType(const QString &name) {
    if (name.startsWith(QStringLiteral("nvme"))) return QStringLiteral("NVMe");
    if (name.startsWith(QStringLiteral("mmcblk"))) return QStringLiteral("MMC");
    return QStringLiteral("SATA");
}

void DiskCollector::setWindowSeconds(int s) {
    windowSeconds_ = qMax(5, s);
    readHist_.setWindowMs(windowSeconds_ * 1000);
    writeHist_.setWindowMs(windowSeconds_ * 1000);
    for (auto &h : devHist_) { h.r.setWindowMs(windowSeconds_ * 1000); h.w.setWindowMs(windowSeconds_ * 1000); }
    emit historyChanged();
}

void DiskCollector::refresh() {
    const auto data = sysfs::read(QStringLiteral("/proc/diskstats"));
    if (data.isEmpty()) return;

    // Physical block devices only (entries present in /sys/block).
    const QDir sysBlock(QStringLiteral("/sys/block"));
    QSet<QString> physical;
    for (const auto &d : sysBlock.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        physical.insert(d);

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double elapsedS = std::max(0.05, double(timer_.restart()) / 1000.0);

    quint64 rDelta = 0, wDelta = 0;
    double maxBusy = 0;
    QVariantList devs;
    QSet<QString> seen;

    for (const auto &raw : data.split('\n')) {
        const auto d = parsers::parseDiskstatsLine(QByteArrayView(raw));
        if (!d || !physical.contains(d->name)) continue;
        seen.insert(d->name);

        const Prev p = prev_.value(d->name, {d->io.readSectors, d->io.writeSectors, d->io.msBusy});
        const quint64 rB = (d->io.readSectors >= p.rSec ? d->io.readSectors - p.rSec : 0) * 512;
        const quint64 wB = (d->io.writeSectors >= p.wSec ? d->io.writeSectors - p.wSec : 0) * 512;
        const double busy = d->io.msBusy >= p.msBusy
            ? 100.0 * double(d->io.msBusy - p.msBusy) / (elapsedS * 1000.0) : 0.0;
        prev_.insert(d->name, {d->io.readSectors, d->io.writeSectors, d->io.msBusy});

        rDelta += rB;
        wDelta += wB;
        maxBusy = std::max(maxBusy, std::min(100.0, busy));

        if (!meta_.contains(d->name)) {
            QVariantMap m;
            m[QStringLiteral("model")] = sysfs::readText(sysBlock.filePath(d->name) + QStringLiteral("/device/model"));
            m[QStringLiteral("type")] = diskType(d->name);
            m[QStringLiteral("rotational")] = sysfs::readText(sysBlock.filePath(d->name) + QStringLiteral("/queue/rotational")) == QStringLiteral("1");
            m[QStringLiteral("sizeBytes")] = quint64(sysfs::readText(sysBlock.filePath(d->name) + QStringLiteral("/size")).toULongLong()) * 512;
            QStringList mounts;
            for (const auto &l : sysfs::lines(sysfs::read(QStringLiteral("/proc/mounts")))) {
                const auto f = l.split(QLatin1Char(' '));
                if (f.size() >= 2 && f.at(0).startsWith(QStringLiteral("/dev/") + d->name))
                    mounts.append(f.at(1));
            }
            m[QStringLiteral("mounts")] = mounts;
            // Drive temperature via its hwmon node (NVMe; absent on most SATA disks)
            const QDir hw(sysBlock.filePath(d->name) + QStringLiteral("/hwmon"));
            for (const QString &hm : hw.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                bool ok = false;
                const int milli = sysfs::readText(hw.filePath(hm) + QStringLiteral("/temp1_input")).toInt(&ok);
                if (ok && milli > 0 && milli < 200000) { m[QStringLiteral("tempC")] = milli / 1000.0; break; }
            }
            meta_.insert(d->name, m);
        }
        QVariantMap m = meta_.value(d->name);
        m[QStringLiteral("name")] = d->name;
        m[QStringLiteral("readRate")] = double(rB) / elapsedS;
        m[QStringLiteral("writeRate")] = double(wB) / elapsedS;
        m[QStringLiteral("busy")] = std::min(100.0, busy);
        // Used capacity from the filesystems this disk hosts (0 when unmounted).
        quint64 used = 0;
        bool any = false;
        const QStringList mps = m.value(QStringLiteral("mounts")).toStringList();
        for (const QString &mp : mps) {
            struct statvfs st {};
            if (statvfs(mp.toLocal8Bit().constData(), &st) == 0 && st.f_blocks > 0) {
                used += (st.f_blocks - st.f_bfree) * quint64(st.f_frsize);
                any = true;
            }
        }
        if (any) m[QStringLiteral("usedBytes")] = used;
        devs.append(m);

        auto &h = devHist_[d->name];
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
