#include "SensorsCollector.h"
#include "Sysfs.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

static QString humanLabel(const QString &hwmonName, const QString &labelFile, const QString &type) {
    QString base = labelFile;
    if (base.isEmpty()) {
        if (hwmonName == QLatin1String("k10temp")) base = type == QLatin1String("Tctl") ? QStringLiteral("CPU (Tctl)") : QStringLiteral("CPU (%1)").arg(type);
        else if (hwmonName == QLatin1String("coretemp")) base = QStringLiteral("CPU %1").arg(type);
        else if (hwmonName == QLatin1String("nvme")) base = QStringLiteral("NVMe");
        else if (hwmonName == QLatin1String("amdgpu") || hwmonName == QLatin1String("radeon")) base = QStringLiteral("GPU (%1)").arg(type.isEmpty() ? QStringLiteral("edge") : type);
        else if (hwmonName == QLatin1String("nvidia")) base = QStringLiteral("GPU");
        else base = hwmonName.isEmpty() ? type : QStringLiteral("%1 %2").arg(hwmonName, type);
    }
    return base;
}

static QString sensorKind(const QString &hwmonName) {
    if (hwmonName == QLatin1String("k10temp") || hwmonName == QLatin1String("coretemp") ||
        hwmonName == QLatin1String("zenpower")) return QStringLiteral("cpu");
    if (hwmonName == QLatin1String("nvidia") || hwmonName == QLatin1String("amdgpu") ||
        hwmonName == QLatin1String("radeon") || hwmonName == QLatin1String("i915") ||
        hwmonName == QLatin1String("xe")) return QStringLiteral("gpu");
    if (hwmonName == QLatin1String("nvme")) return QStringLiteral("drive");
    if (hwmonName.contains(QLatin1String("80211")) || hwmonName.contains(QLatin1String("phy")) ||
        hwmonName == QLatin1String("mt7921_phy0")) return QStringLiteral("wifi");
    if (hwmonName.startsWith(QLatin1String("r8169")) || hwmonName.startsWith(QLatin1String("ixgbe")) ||
        hwmonName.startsWith(QLatin1String("igc"))) return QStringLiteral("nic");
    return QStringLiteral("motherboard");
}

void SensorsCollector::refresh() {
    QVariantList sensors, fans;
    double cpuTemp = -1;

    const QDir hwmon(QStringLiteral("/sys/class/hwmon"));
    for (const auto &dir : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = hwmon.filePath(dir);
        const QString name = sysfs::readText(base + QStringLiteral("/name"));
        // Prefer /sys/class/hwmon/hwmonN/temp*_input; also handle thermal_zone fallback later.
        const QDir d(base);
        for (const auto &f : d.entryList({QStringLiteral("temp*_input")}, QDir::Files)) {
            const auto v = sysfs::readNumber(base + QLatin1Char('/') + f);
            if (!v) continue;
            const QString idx = QString(f).remove(QLatin1String("temp")).remove(QLatin1String("_input"));
            QString label = sysfs::readText(base + QStringLiteral("/temp") + idx + QStringLiteral("_label"));
            const QString id = QStringLiteral("%1/%2").arg(name, f);
            const double val = *v / 1000.0;
            auto &ex = extrema_[id];
            if (!ex.seen) { ex.min = ex.max = val; ex.seen = true; }
            else { ex.min = std::min(ex.min, val); ex.max = std::max(ex.max, val); }
            const QVariantMap s{
                {QStringLiteral("id"), id},
                {QStringLiteral("chip"), name},
                {QStringLiteral("label"), humanLabel(name, label, idx)},
                {QStringLiteral("value"), val},
                {QStringLiteral("unit"), QStringLiteral("°C")},
                {QStringLiteral("min"), ex.min},
                {QStringLiteral("max"), ex.max},
                {QStringLiteral("kind"), sensorKind(name)},
            };
            sensors.append(s);
            if (sensorKind(name) == QLatin1String("cpu"))
                cpuTemp = std::max(cpuTemp, val);
        }
        for (const auto &f : d.entryList({QStringLiteral("fan*_input")}, QDir::Files)) {
            const auto v = sysfs::readNumber(base + QLatin1Char('/') + f);
            if (!v || *v <= 0) continue;
            const QString idx = QString(f).remove(QLatin1String("fan")).remove(QLatin1String("_input"));
            const QString id = QStringLiteral("%1/%2").arg(name, f);
            auto &ex = extrema_[id];
            if (!ex.seen) { ex.min = ex.max = *v; ex.seen = true; }
            else { ex.min = std::min(ex.min, (double)*v); ex.max = std::max(ex.max, (double)*v); }
            fans.append(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("label"), QStringLiteral("Fan %1").arg(idx)},
                {QStringLiteral("chip"), name},
                {QStringLiteral("rpm"), *v},
                {QStringLiteral("unit"), QStringLiteral("RPM")},
                {QStringLiteral("min"), ex.min},
                {QStringLiteral("max"), ex.max},
            });
        }
    }

    // thermal_zone fallback for boards without hwmon exposure
    if (sensors.isEmpty()) {
        const QDir tz(QStringLiteral("/sys/class/thermal"));
        for (const auto &dir : tz.entryList({QStringLiteral("thermal_zone*")}, QDir::Dirs)) {
            const auto v = sysfs::readNumber(tz.filePath(dir) + QStringLiteral("/temp"));
            if (!v) continue;
            const QString type = sysfs::readText(tz.filePath(dir) + QStringLiteral("/type"));
            const double val = *v / 1000.0;
            auto &ex = extrema_[dir];
            if (!ex.seen) { ex.min = ex.max = val; ex.seen = true; }
            else { ex.min = std::min(ex.min, val); ex.max = std::max(ex.max, val); }
            sensors.append(QVariantMap{
                {QStringLiteral("id"), dir}, {QStringLiteral("chip"), type},
                {QStringLiteral("label"), type}, {QStringLiteral("value"), val},
                {QStringLiteral("unit"), QStringLiteral("°C")},
                {QStringLiteral("min"), ex.min}, {QStringLiteral("max"), ex.max},
                {QStringLiteral("kind"), type.contains(QLatin1String("cpu")) ? QStringLiteral("cpu") : QStringLiteral("motherboard")},
            });
            if (type.contains(QLatin1String("cpu"))) cpuTemp = std::max(cpuTemp, val);
        }
    }

    cpuTemp_ = cpuTemp;
    if (cpuTemp_ >= 0) tempHist_.push(QDateTime::currentMSecsSinceEpoch(), cpuTemp_);
    else tempHist_.trim(QDateTime::currentMSecsSinceEpoch());
    sensors_ = sensors;
    fans_ = fans;
    emit sensorsChanged();

    // CPU package power via RAPL when readable (often root-only → stays -1).
    double power = -1;
    bool meterExists = false;   // a powercap/energy node is present…
    bool meterReadable = false; // …and we could actually read it
    const QDir pc(QStringLiteral("/sys/class/powercap"));
    static QRegularExpression re(QStringLiteral("^intel-rapl:\\d$|^amd_energy\\d$|^package-\\d$"));
    for (const auto &dir : pc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!re.match(dir).hasMatch()) continue;
        const QString energyPath = pc.filePath(dir) + QStringLiteral("/energy_uj");
        if (QFileInfo::exists(energyPath)) {
            meterExists = true;
            QFile ef(energyPath);
            if (ef.open(QIODevice::ReadOnly)) meterReadable = true; // permission ok
        }
        const auto maxEnergy = sysfs::readNumber(pc.filePath(dir) + QStringLiteral("/max_energy_range_uj"));
        const auto prev = sysfs::readNumber(energyPath);
        Q_UNUSED(maxEnergy)
        if (prev) { // instantaneous watt meters
            const auto in = sysfs::readNumber(pc.filePath(dir) + QStringLiteral("/power_uw"));
            if (in) power = std::max(power, *in / 1e6);
        }
    }
    // k10temp shows power on some boards
    for (const auto &dir : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (sysfs::readText(hwmon.filePath(dir) + QStringLiteral("/name")) != QLatin1String("k10temp")) continue;
        if (const auto p = sysfs::readNumber(hwmon.filePath(dir) + QStringLiteral("/power1_average")))
            power = std::max(power, *p / 1000.0);
    }
    powerWatts_ = power;
    // Classify why CPU power is missing so the UI shows the right §4 fallback.
    if (power >= 0)       powerAbsentReason_.clear();
    else if (meterExists && !meterReadable) powerAbsentReason_ = QStringLiteral("root");
    else                  powerAbsentReason_ = QStringLiteral("none");

    const auto up = sysfs::read(QStringLiteral("/proc/uptime"));
    uptime_ = qint64(up.split(' ').value(0).toDouble());
    // /proc/stat "procs_running" + "procs_blocked" are cheap; full count from /proc dir entries
    static int counter = 0;
    if (++counter % 5 == 1) {
        QDir proc(QStringLiteral("/proc"));
        int n = 0;
        for (const auto &e : proc.entryList(QDir::Dirs))
            if (e.front().isDigit()) ++n;
        procCount_ = n;
    }
    emit uptimeChanged();
}
