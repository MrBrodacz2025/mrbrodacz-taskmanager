#pragma once

#include <QObject>
#include <QVariant>
#include <QHash>

#include "Series.h"

namespace platform { class ISensorSource; class ISystemSource; }

// Temperature, fan, CPU-power, uptime and process-count panel. All sources are optional —
// a missing sensor is reported as absent, never faked. Where the numbers come from is a
// platform::ISensorSource / ISystemSource decision; this class only keeps the min/max
// history per sensor id and publishes the maps QML binds to.
class SensorsCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sensors READ sensors NOTIFY sensorsChanged)
    Q_PROPERTY(QVariantList fans READ fans NOTIFY sensorsChanged)
    Q_PROPERTY(double cpuTemp READ cpuTemp NOTIFY sensorsChanged)
    Q_PROPERTY(QVariantList tempHistory READ tempHistory NOTIFY sensorsChanged)
    Q_PROPERTY(double powerWatts READ powerWatts NOTIFY sensorsChanged)
    // Why CPU package power is unavailable ("" when readable). Distinguishes the
    // §4 row-16 root-only case from "no driver exposes a meter" so the UI can
    // show the exact fallback text instead of a fabricated 0 W.
    Q_PROPERTY(QString powerAbsentReason READ powerAbsentReason NOTIFY sensorsChanged)
    Q_PROPERTY(qint64 uptimeSeconds READ uptimeSeconds NOTIFY uptimeChanged)
    Q_PROPERTY(int processCount READ processCount NOTIFY uptimeChanged)

public:
    // Both sources are borrowed from platform::Platform; either may be null, in which
    // case the panel keeps reporting itself unavailable.
    explicit SensorsCollector(platform::ISensorSource *sensor, platform::ISystemSource *system,
                              QObject *parent = nullptr)
        : QObject(parent), sensor_(sensor), system_(system) {}
    double cpuTemp() const { return cpuTemp_; }

public slots:
    void refresh();
    void setWindowSeconds(int s) { tempHist_.setWindowMs(qMax(5, s) * 1000); }

signals:
    void sensorsChanged();
    void uptimeChanged();

private:
    QVariantList sensors() const { return sensors_; }
    QVariantList fans() const { return fans_; }
    double powerWatts() const { return powerWatts_; }
    QString powerAbsentReason() const { return powerAbsentReason_; }
    qint64 uptimeSeconds() const { return uptime_; }
    int processCount() const { return procCount_; }
    QVariantList tempHistory() const { return tempHist_.valuesList(); }

    QVariantList sensors_, fans_;
    platform::ISensorSource *sensor_;
    platform::ISystemSource *system_;
    Series tempHist_;
    double cpuTemp_ = -1, powerWatts_ = -1;
    QString powerAbsentReason_;
    // id → (min,max) tracked since start for the mockup-02 sensor table.
    struct Extrema { double min = 0, max = 0; bool seen = false; };
    QHash<QString, Extrema> extrema_;
    qint64 uptime_ = 0;
    int procCount_ = 0;
};
