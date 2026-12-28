#pragma once

#include "Series.h"
#include "platform/PlatformTypes.h"
#include <QElapsedTimer>
#include <QObject>
#include <QVariant>

namespace platform {
class IDiskSource;
}

class DiskCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(double readRate READ readRate NOTIFY rateChanged)
    Q_PROPERTY(double writeRate READ writeRate NOTIFY rateChanged)
    Q_PROPERTY(double busyPercent READ busyPercent NOTIFY rateChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList readHistory READ readHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList writeHistory READ writeHistory NOTIFY historyChanged)
    // name -> { "r": [KiB/s...], "w": [KiB/s...] } sliding windows
    Q_PROPERTY(QVariantMap deviceHistory READ deviceHistory NOTIFY historyChanged)

public:
    // Owned by platform::Platform; null on an operating system without a backend.
    explicit DiskCollector(platform::IDiskSource *source, QObject *parent = nullptr)
        : QObject(parent), source_(source) { timer_.start(); }

public slots:
    void refresh();
    void setWindowSeconds(int s);

signals:
    void rateChanged();
    void devicesChanged();
    void historyChanged();

private:
    double readRate() const { return readRate_; }
    double writeRate() const { return writeRate_; }
    double busyPercent() const { return busyPct_; }
    QVariantList devices() const { return devices_; }
    QVariantList readHistory() const { return readHist_.valuesList(); }
    QVariantList writeHistory() const { return writeHist_.valuesList(); }
    QVariantMap deviceHistory() const {
        QVariantMap out;
        for (auto it = devHist_.constBegin(); it != devHist_.constEnd(); ++it)
            out.insert(it.key(), QVariantMap{{QStringLiteral("r"), it->r.valuesList()},
                                             {QStringLiteral("w"), it->w.valuesList()}});
        return out;
    }

    struct DevHist { Series r, w; };
    QHash<QString, DevHist> devHist_;
    int windowSeconds_ = 60;

    struct Prev { quint64 rSec, wSec, msBusy; };
    QHash<QString, Prev> prev_;
    platform::IDiskSource *source_;
    QElapsedTimer timer_;
    double readRate_ = 0, writeRate_ = 0, busyPct_ = 0;
    QVariantList devices_;
    Series readHist_, writeHist_;
};
