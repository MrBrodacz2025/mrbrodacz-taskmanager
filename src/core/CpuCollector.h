#pragma once

#include "Series.h"
#include "platform/PlatformTypes.h"
#include <QObject>
#include <QVariant>

namespace platform {
class ICpuSource;
}

class CpuCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(double usage READ usage NOTIFY usageChanged)
    Q_PROPERTY(QVariantList perCore READ perCore NOTIFY perCoreChanged)
    Q_PROPERTY(QVariantList perCoreHistory READ perCoreHistory NOTIFY perCoreChanged)
    Q_PROPERTY(QVariantList usageHistory READ usageHistory NOTIFY usageHistoryChanged)
    Q_PROPERTY(double load1 READ load1 NOTIFY loadChanged)
    Q_PROPERTY(double load5 READ load5 NOTIFY loadChanged)
    Q_PROPERTY(double load15 READ load15 NOTIFY loadChanged)
    Q_PROPERTY(double freqMhz READ freqMhz NOTIFY freqChanged)
    Q_PROPERTY(double maxFreqMhz READ maxFreqMhz NOTIFY freqChanged)
    Q_PROPERTY(int cores READ cores NOTIFY coresChanged)
    // Static facts: model, arch, physCores, threadsPerCore, l3Kib, baseMhz, virt
    Q_PROPERTY(QVariantMap details READ details CONSTANT)

public:
    // The source is owned by platform::Platform and may be null on an operating
    // system without a backend, which leaves every reading unpublished.
    explicit CpuCollector(platform::ICpuSource *source, QObject *parent = nullptr);

public:
    double usage() const { return usage_; }
    QVariantList perCore() const { return perCore_; }
    QVariantMap details() const { return details_; }

public slots:
    void refresh();
    void setWindowSeconds(int s);
    void seedHistory(const QVariantList &v, int stepMs) { history_.seed(v, stepMs); }
    QVariantList usageHistory() const { return history_.valuesList(); }
    // Public snapshot for cross-session history persistence.
    QVariantList persistedHistory() const { return history_.valuesList(); }

signals:
    void usageChanged();
    void perCoreChanged();
    void usageHistoryChanged();
    void loadChanged();
    void freqChanged();
    void coresChanged();

private:
    void collectDetails();
    QVariantList perCoreHistory() const {
        QVariantList out;
        // Wrap each Series explicitly: QVariantList::append(const QList&) would
        // CONCATENATE the inner values, flattening the list-of-lists the QML
        // per-thread Repeater binds to LineChartItem.series.
        for (const Series &s : coreHist_) out.append(QVariant(s.valuesList()));
        return out;
    }
    double load1() const { return load1_; }
    double load5() const { return load5_; }
    double load15() const { return load15_; }
    double freqMhz() const { return freqMhz_; }
    double maxFreqMhz() const { return maxFreqMhz_; }
    int cores() const { return cores_; }

    double usage_ = 0.0;
    QVariantList perCore_;
    Series history_;
    QVector<Series> coreHist_; // one sliding window per logical CPU
    int windowSeconds_ = 60;   // shared window for aggregate + per-core series
    double load1_ = 0, load5_ = 0, load15_ = 0, freqMhz_ = 0, maxFreqMhz_ = 0;
    int cores_ = 0;
    platform::ICpuSource *source_;
    platform::CpuTicks prevAggregate_;
    QVector<platform::CpuTicks> prevCore_; // index == logical CPU, as the source numbers them
    QVariantMap details_;
    bool first_ = true;
};
