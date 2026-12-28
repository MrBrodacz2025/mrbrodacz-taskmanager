#include "CpuCollector.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDir>
#include <QDateTime>
#include <QThread>
#include <QSysInfo>

CpuCollector::CpuCollector(QObject *parent) : QObject(parent) {
    cores_ = int(QThread::idealThreadCount());
    if (cores_ <= 0) cores_ = 1;
    collectDetails();
}

void CpuCollector::collectDetails() {
    QVariantMap d;
    d.insert(QStringLiteral("arch"), QSysInfo::currentCpuArchitecture());

    QString model, flags;
    for (const auto &line : sysfs::lines(sysfs::read(QStringLiteral("/proc/cpuinfo")))) {
        if (model.isEmpty() && line.startsWith(QStringLiteral("model name")))
            model = line.section(QLatin1Char(':'), 1).trimmed();
        if (flags.isEmpty() && line.startsWith(QStringLiteral("flags")))
            flags = line;
        if (!model.isEmpty() && !flags.isEmpty()) break;
    }
    d.insert(QStringLiteral("model"), model);
    d.insert(QStringLiteral("virt"),
             flags.contains(QStringLiteral(" vmx ")) || flags.contains(QStringLiteral(" svm ")));

    // SMT threads per core from cpu0 sibling list ("0,8" or "0-7")
    const QString sib = sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/topology/thread_siblings_list"));
    int perCore = 0;
    for (const QString &part : sib.split(QLatin1Char(','))) {
        const auto r = part.split(QLatin1Char('-'));
        perCore += r.size() == 2 ? r.at(1).toInt() - r.at(0).toInt() + 1 : 1;
    }
    if (perCore < 1) perCore = 1;
    d.insert(QStringLiteral("threadsPerCore"), perCore);
    d.insert(QStringLiteral("physCores"), cores_ / perCore);

    QString l3 = sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/cache/index3/size"));
    bool ok = false;
    int kib = 0;
    if (l3.endsWith(QLatin1Char('K'))) kib = l3.chopped(1).toInt(&ok);
    else if (l3.endsWith(QLatin1Char('M'))) kib = l3.chopped(1).toInt(&ok) * 1024;
    if (ok && kib > 0) d.insert(QStringLiteral("l3Kib"), kib);

    const double baseKhz = sysfs::readNumber(QStringLiteral("/sys/devices/system/cpu/cpu0/cpufreq/base_frequency")).value_or(0);
    if (baseKhz > 0) d.insert(QStringLiteral("baseMhz"), baseKhz / 1000.0);

    details_ = d;
}

void CpuCollector::setWindowSeconds(int s) {
    windowSeconds_ = qMax(5, s);
    history_.setWindowMs(windowSeconds_ * 1000);
    for (Series &c : coreHist_) c.setWindowMs(s * 1000);
    emit usageHistoryChanged();
}

void CpuCollector::refresh() {
    const auto stat = sysfs::read(QStringLiteral("/proc/stat"));
    if (stat.isEmpty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    double totalBusy = 0, totalAll = 0;
    QVariantList perCore;
    int coreCount = 0;

    for (const auto &line : stat.split('\n')) {
        const auto t = parsers::parseCpuLine(QByteArrayView(line));
        if (!t) continue;
        const QString key = QString::fromLatin1(line.mid(3, line.indexOf(' ') - 3));
        const bool isAggregate = key.isEmpty();
        const quint64 busy = t->busy(), all = t->total();

        double pct = 0.0;
        if (!first_) {
            const quint64 dB = busy - prevBusy_.value(key, busy);
            const quint64 dA = all - prevTotal_.value(key, all);
            pct = dA > 0 ? 100.0 * double(dB) / double(dA) : 0.0;
        }
        prevBusy_.insert(key, busy);
        prevTotal_.insert(key, all);

        if (isAggregate) {
            totalBusy = pct;
        } else {
            perCore.append(pct);
            ++coreCount;
        }
    }

    if (first_) {
        first_ = false;
        return; // no baseline yet — report nothing fabricated
    }

    if (coreHist_.size() < coreCount)
        coreHist_.resize(coreCount);
    const int winMs = windowSeconds_ * 1000;
    for (int i = 0; i < coreCount; ++i) {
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

    const auto la = parsers::parseLoadAvg(QByteArrayView(sysfs::read(QStringLiteral("/proc/loadavg"))));
    if (la && (la->l1 != load1_ || la->l5 != load5_ || la->l15 != load15_)) {
        load1_ = la->l1; load5_ = la->l5; load15_ = la->l15;
        emit loadChanged();
    }

    // Average current scaling frequency across cores (skips offline CPUs).
    // sysfs reports kHz — convert to MHz.
    double sum = 0; int n = 0, maxSum = 0, maxN = 0;
    const QDir cpuDir(QStringLiteral("/sys/devices/system/cpu"));
    for (const auto &d : cpuDir.entryList({QStringLiteral("cpu[0-9]*"), QStringLiteral("cpu[0-9][0-9]*")}, QDir::Dirs)) {
        const QString base = cpuDir.filePath(d) + QStringLiteral("/cpufreq/");
        if (const auto cur = sysfs::readNumber(base + QStringLiteral("scaling_cur_freq"))) {
            sum += *cur / 1000.0; ++n;
        } else if (const auto cur = sysfs::readNumber(base + QStringLiteral("cpuinfo_cur_freq"))) {
            sum += *cur / 1000.0; ++n;
        }
        if (const auto mx = sysfs::readNumber(base + QStringLiteral("cpuinfo_max_freq"))) {
            maxSum += int(*mx / 1000.0); ++maxN;
        }
    }
    if (n > 0 && qAbs(sum / n - freqMhz_) > 1.0) {
        freqMhz_ = sum / n;
        if (maxN > 0) maxFreqMhz_ = double(maxSum) / maxN;
        emit freqChanged();
    }
}
