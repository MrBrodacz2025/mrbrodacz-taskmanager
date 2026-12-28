#pragma once

#include "Series.h"
#include "platform/PlatformTypes.h"
#include <QObject>
#include <QVariant>

namespace platform {
class IMemorySource;
}

class MemCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(quint64 total READ total NOTIFY statsChanged)
    Q_PROPERTY(quint64 used READ used NOTIFY statsChanged)
    Q_PROPERTY(quint64 available READ available NOTIFY statsChanged)
    Q_PROPERTY(quint64 cached READ cached NOTIFY statsChanged)
    Q_PROPERTY(quint64 buffers READ buffers NOTIFY statsChanged)
    Q_PROPERTY(quint64 shared READ shared NOTIFY statsChanged)
    Q_PROPERTY(quint64 zramTotal READ zramTotal NOTIFY statsChanged)
    Q_PROPERTY(quint64 zramUsed READ zramUsed NOTIFY statsChanged)
    Q_PROPERTY(double usagePercent READ usagePercent NOTIFY statsChanged)
    Q_PROPERTY(QVariantList usageHistory READ usageHistory NOTIFY historyChanged)
    Q_PROPERTY(quint64 swapTotal READ swapTotal NOTIFY statsChanged)
    Q_PROPERTY(quint64 swapUsed READ swapUsed NOTIFY statsChanged)
    Q_PROPERTY(double swapPercent READ swapPercent NOTIFY statsChanged)
    Q_PROPERTY(QVariantList swapHistory READ swapHistory NOTIFY historyChanged)

public:
    // Owned by platform::Platform; null on an operating system without a backend.
    explicit MemCollector(platform::IMemorySource *source, QObject *parent = nullptr)
        : QObject(parent), source_(source) {}
    double usagePercent() const { return usagePct_; }

public slots:
    void refresh();
    void setWindowSeconds(int s);
    void seedHistory(const QVariantList &v, int stepMs) { hist_.seed(v, stepMs); }
    QVariantList usageHistory() const { return hist_.valuesList(); }
    // Public snapshot for cross-session history persistence.
    QVariantList persistedHistory() const { return hist_.valuesList(); }

signals:
    void statsChanged();
    void historyChanged();

private:
    quint64 total() const { return total_; }
    quint64 used() const { return used_; }
    quint64 available() const { return available_; }
    quint64 cached() const { return cached_; }
    quint64 buffers() const { return buffers_; }
    quint64 shared() const { return shared_; }
    quint64 zramTotal() const { return zramTotal_; }
    quint64 zramUsed() const { return zramUsed_; }
    quint64 swapTotal() const { return swapTotal_; }
    quint64 swapUsed() const { return swapUsed_; }
    double swapPercent() const { return swapPct_; }
    QVariantList swapHistory() const { return swapHist_.valuesList(); }

    quint64 total_ = 0, used_ = 0, available_ = 0, cached_ = 0;
    quint64 buffers_ = 0, shared_ = 0, zramTotal_ = 0, zramUsed_ = 0;
    quint64 swapTotal_ = 0, swapUsed_ = 0;
    double usagePct_ = 0, swapPct_ = 0;
    platform::IMemorySource *source_;
    Series hist_, swapHist_;
};
