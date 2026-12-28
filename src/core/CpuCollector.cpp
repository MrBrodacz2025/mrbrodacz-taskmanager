#include "CpuCollector.h"

#include "platform/Platform.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>
#include <QSysInfo>
#include <QThread>

CpuCollector::CpuCollector(platform::ICpuSource *source, QObject *parent)
    : QObject(parent), source_(source) {
    cores_ = int(QThread::idealThreadCount());
    if (cores_ <= 0) cores_ = 1;
    collectDetails();
}

void CpuCollector::collectDetails() {
    QVariantMap d;
    d.insert(QStringLiteral("arch"), QSysInfo::currentCpuArchitecture());

    if (source_) {
        const platform::CpuIdentity id = source_->identity();
        d.insert(QStringLiteral("model"), id.model);
        d.insert(QStringLiteral("virt"), id.virtualization);
        const int perCore = id.threadsPerCore < 1 ? 1 : id.threadsPerCore;
        d.insert(QStringLiteral("threadsPerCore"), perCore);
        d.insert(QStringLiteral("physCores"), cores_ / perCore);
        if (id.l3KiB > 0) d.insert(QStringLiteral("l3Kib"), id.l3KiB);
        if (id.baseMHz > 0) d.insert(QStringLiteral("baseMhz"), id.baseMHz);
    }

    details_ = d;
}

void CpuCollector::setWindowSeconds(int s) {
    windowSeconds_ = qMax(5, s);
    history_.setWindowMs(windowSeconds_ * 1000);
    for (Series &c : coreHist_) c.setWindowMs(s * 1000);
    emit usageHistoryChanged();
}

void CpuCollector::refresh() {
    if (!source_) return;

    platform::CpuLoadSample sample;
    if (!source_->readLoad(sample)) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // Percentages are always a difference between two reads of the same counter;
    // a counter the OS never moved reports 0, an absent baseline reports nothing.
    auto delta = [](const platform::CpuTicks &cur, const platform::CpuTicks &prev) {
        const quint64 busy = cur.busy() - prev.busy();
        const quint64 all = cur.total() - prev.total();
        return all > 0 ? 100.0 * double(busy) / double(all) : 0.0;
    };

    if (first_) {
        first_ = false;
        prevAggregate_ = sample.aggregate;
        prevCore_ = sample.cores;
        return; // no baseline yet — report nothing fabricated
    }

    const double totalBusy = delta(sample.aggregate, prevAggregate_);
    QVariantList perCore;
    for (int i = 0; i < sample.cores.size(); ++i)
        perCore.append(delta(sample.cores.at(i), i < prevCore_.size() ? prevCore_.at(i)
                                                                     : platform::CpuTicks()));
    prevAggregate_ = sample.aggregate;
    prevCore_ = sample.cores;

    if (coreHist_.size() < perCore.size())
        coreHist_.resize(perCore.size());
    const int winMs = windowSeconds_ * 1000;
    for (int i = 0; i < perCore.size(); ++i) {
        coreHist_[i].setWindowMs(winMs);
        coreHist_[i].push(now, perCore.at(i).toDouble());
    }

    usage_ = totalBusy;
    emit usageChanged();
    if (!perCore.isEmpty() && perCore.size() != perCore_.size()) {
        cores_ = perCore.size();
        emit coresChanged();
    }
    perCore_ = perCore;
    emit perCoreChanged();
    history_.push(now, usage_);
    emit usageHistoryChanged();

    platform::LoadAverage la;
    if (source_->readLoadAverage(la) &&
        (la.l1 != load1_ || la.l5 != load5_ || la.l15 != load15_)) {
        load1_ = la.l1; load5_ = la.l5; load15_ = la.l15;
        emit loadChanged();
    }

    // Average current frequency across the cores that report one, skipping offline
    // CPUs; the maximum is truncated per core before averaging, as the previous
    // sysfs walk did, so a 4597 MHz part does not publish 4597.4.
    double sum = 0; int n = 0, maxSum = 0, maxN = 0;
    for (const auto &clocks : source_->readClocks()) {
        if (!clocks) continue;
        if (clocks->currentMHz) { sum += *clocks->currentMHz; ++n; }
        if (clocks->maxMHz) { maxSum += int(*clocks->maxMHz); ++maxN; }
    }
    if (n > 0 && qAbs(sum / n - freqMhz_) > 1.0) {
        freqMhz_ = sum / n;
        if (maxN > 0) maxFreqMhz_ = double(maxSum) / maxN;
        emit freqChanged();
    }
}
