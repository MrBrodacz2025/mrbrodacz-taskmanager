#include "Notifier.h"

#include "SettingsController.h"
#include "core/CpuCollector.h"
#include "core/GpuCollector.h"
#include "core/MemCollector.h"
#include "core/SensorsCollector.h"
#include "core/SystemMonitor.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDateTime>
#include <QStorageInfo>

// Thresholds are stored in °C; the message follows the display unit.
static QString fmtTemp(SettingsController *s, double celsius) {
    if (s->temperatureUnit() == QLatin1String("f"))
        return QStringLiteral("%1 °F").arg(celsius * 9.0 / 5.0 + 32.0, 0, 'f', 1);
    return QStringLiteral("%1 °C").arg(celsius, 0, 'f', 1);
}

Notifier::Notifier(SystemMonitor *monitor, SettingsController *settings, QObject *parent)
    : QObject(parent), monitor_(monitor), settings_(settings) {
    connect(monitor_, &SystemMonitor::ticked, this, &Notifier::evaluate);
}

// One notification per category, never more often than the configured cooldown.
void Notifier::notify(const QString &tag, const QString &title, const QString &body, int urgency) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 cooldownMs = qint64(settings_->notifyCooldownSec()) * 1000;
    if (now - lastSentMs_.value(tag, 0) < cooldownMs) return;
    lastSentMs_.insert(tag, now);
    send(title, body, urgency);
}

void Notifier::send(const QString &title, const QString &body, int urgency) {
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    msg.setArguments({QStringLiteral("MrBrodacz Task Manager"), quint32(0),
                      QStringLiteral("utilities-system-monitor"), title, body, QStringList(),
                      QVariantMap{{QStringLiteral("urgency"), urgency},
                                  {QStringLiteral("desktop-entry"), QStringLiteral("com.mrbrodacz.TaskManager")}},
                      8000});
    QDBusConnection::sessionBus().send(msg);
}

// Live values only — the test message doubles as proof the thresholds would fire.
QString Notifier::testNotify() {
    const double cpu = monitor_->cpu()->usage();
    const double mem = monitor_->mem()->usagePercent();
    const double cpuTemp = monitor_->sensors()->cpuTemp();
    QString body = tr("CPU %1 %").arg(cpu < 0 ? QStringLiteral("—") : QString::number(cpu, 'f', 0));
    if (cpuTemp > 0.0)
        body += QStringLiteral(", ") + fmtTemp(settings_, cpuTemp);
    body += QStringLiteral(", ") + tr("RAM %1 %").arg(mem, 0, 'f', 0);

    QDBusInterface server(QStringLiteral("org.freedesktop.Notifications"),
                          QStringLiteral("/org/freedesktop/Notifications"),
                          QStringLiteral("org.freedesktop.Notifications"),
                          QDBusConnection::sessionBus());
    if (!server.isValid())
        return tr("No notification server is running on this session.");
    send(tr("Test notification"), body, 0);
    return QString();
}

void Notifier::evaluate() {
    const double cpu = monitor_->cpu()->usage();
    const double mem = monitor_->mem()->usagePercent();
    const double cpuTemp = monitor_->sensors()->cpuTemp();
    auto *gpu = monitor_->gpu();

    if (settings_->notifyCpuTemp() && cpuTemp >= settings_->cpuTempThreshold())
        notify(QStringLiteral("cpu-temp"), tr("High CPU temperature"),
               tr("%1 is above the %2 °C limit.")
                   .arg(fmtTemp(settings_, cpuTemp), QString::number(settings_->cpuTempThreshold())), 2);

    if (settings_->notifyGpuTemp() && gpu->temperature() >= settings_->gpuTempThreshold())
        notify(QStringLiteral("gpu-temp"), tr("High GPU temperature"),
               tr("%1 is above the %2 °C limit.")
                   .arg(fmtTemp(settings_, gpu->temperature()), QString::number(settings_->gpuTempThreshold())), 2);

    if (settings_->notifyCpuUsage() && cpu >= settings_->cpuUsageThreshold())
        notify(QStringLiteral("cpu-use"), tr("High CPU usage"),
               tr("CPU at %1 % (limit %2 %).")
                   .arg(cpu, 0, 'f', 0).arg(settings_->cpuUsageThreshold()), 1);

    if (settings_->notifyGpuUsage() && gpu->utilization() >= settings_->gpuUsageThreshold())
        notify(QStringLiteral("gpu-use"), tr("High GPU usage"),
               tr("GPU at %1 % (limit %2 %).")
                   .arg(gpu->utilization(), 0, 'f', 0).arg(settings_->gpuUsageThreshold()), 1);

    if (settings_->notifyRamUsage() && mem >= settings_->ramUsageThreshold())
        notify(QStringLiteral("ram-use"), tr("High memory usage"),
               tr("RAM at %1 % (limit %2 %).")
                   .arg(mem, 0, 'f', 0).arg(settings_->ramUsageThreshold()), 1);

    if (settings_->notifyVramUsage() && gpu->vramTotal() > 0) {
        const double vram = 100.0 * gpu->vramUsed() / gpu->vramTotal();
        if (vram >= settings_->vramUsageThreshold())
            notify(QStringLiteral("vram-use"), tr("High video memory usage"),
                   tr("VRAM at %1 % (limit %2 %).")
                       .arg(vram, 0, 'f', 0).arg(settings_->vramUsageThreshold()), 1);
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (settings_->notifyDiskSpace() && now - lastDiskCheckMs_ > 30'000) {
        lastDiskCheckMs_ = now;
        evaluateDisk();
    }
}

// Only real user-visible filesystems: no squash images, no tmpfs of the OS.
void Notifier::evaluateDisk() {
    const int threshold = settings_->diskFreeThreshold();
    for (const auto &fs : QStorageInfo::mountedVolumes()) {
        if (!fs.isValid() || fs.isReadOnly() || fs.bytesTotal() <= 0) continue;
        const QString type = QString::fromUtf8(fs.fileSystemType());
        if (type == QLatin1String("squashfs") || type == QLatin1String("tmpfs")
            || type == QLatin1String("devtmpfs") || type == QLatin1String("overlay"))
            continue;
        const QString path = fs.rootPath();
        if (!path.startsWith(QLatin1Char('/')) || path.contains(QLatin1String("/snap/"))) continue;
        const double freePct = 100.0 * double(fs.bytesAvailable()) / double(fs.bytesTotal());
        if (freePct >= threshold) continue;
        const qint64 freeGiB = fs.bytesAvailable() / (1024LL * 1024 * 1024);
        notify(QStringLiteral("disk-") + path, tr("Low disk space"),
               tr("%1 has %2 % free (%3 GiB), under the %4 % limit.")
                   .arg(path).arg(freePct, 0, 'f', 1).arg(freeGiB).arg(threshold), 2);
    }
}
