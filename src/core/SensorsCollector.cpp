#include "SensorsCollector.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>

#include <algorithm>

void SensorsCollector::refresh() {
    QVariantList sensors, fans;
    double cpuTemp = -1;

    if (sensor_) {
        for (const auto &t : sensor_->readTemperatures()) {
            auto &ex = extrema_[t.id];
            if (!ex.seen) { ex.min = ex.max = t.valueC; ex.seen = true; }
            else { ex.min = std::min(ex.min, t.valueC); ex.max = std::max(ex.max, t.valueC); }
            sensors.append(QVariantMap{
                {QStringLiteral("id"), t.id},
                {QStringLiteral("chip"), t.chip},
                {QStringLiteral("label"), t.label},
                {QStringLiteral("value"), t.valueC},
                {QStringLiteral("unit"), QStringLiteral("°C")},
                {QStringLiteral("min"), ex.min},
                {QStringLiteral("max"), ex.max},
                {QStringLiteral("kind"), t.kind},
            });
            if (t.kind == QLatin1String("cpu")) cpuTemp = std::max(cpuTemp, t.valueC);
        }

        for (const auto &f : sensor_->readFans()) {
            auto &ex = extrema_[f.id];
            if (!ex.seen) { ex.min = ex.max = f.rpm; ex.seen = true; }
            else { ex.min = std::min(ex.min, f.rpm); ex.max = std::max(ex.max, f.rpm); }
            fans.append(QVariantMap{
                {QStringLiteral("id"), f.id},
                {QStringLiteral("label"), f.label},
                {QStringLiteral("chip"), f.chip},
                {QStringLiteral("rpm"), f.rpm},
                {QStringLiteral("unit"), QStringLiteral("RPM")},
                {QStringLiteral("min"), ex.min},
                {QStringLiteral("max"), ex.max},
            });
        }
    }

    cpuTemp_ = cpuTemp;
    if (cpuTemp_ >= 0) tempHist_.push(QDateTime::currentMSecsSinceEpoch(), cpuTemp_);
    else tempHist_.trim(QDateTime::currentMSecsSinceEpoch());
    sensors_ = sensors;
    fans_ = fans;
    emit sensorsChanged();

    // Classify why CPU package power is missing so the UI shows the right §4 fallback:
    // a meter that exists but will not open is a permissions problem, and neither case
    // is a 0 W reading.
    const platform::CpuPower power = sensor_ ? sensor_->readCpuPower() : platform::CpuPower{};
    powerWatts_ = power.watts ? *power.watts : -1;
    if (power.watts)                powerAbsentReason_.clear();
    else if (power.meterPresent && !power.meterReadable) powerAbsentReason_ = QStringLiteral("root");
    else                            powerAbsentReason_ = QStringLiteral("none");

    if (system_) {
        uptime_ = system_->uptimeSeconds().value_or(0);
        // A full process table is the most expensive call in the layer, so it is taken
        // every fifth tick; the number moves far slower than the refresh rate anyway.
        static int counter = 0;
        if (++counter % 5 == 1) procCount_ = system_->runningProcesses().value_or(0);
    }
    emit uptimeChanged();
}
