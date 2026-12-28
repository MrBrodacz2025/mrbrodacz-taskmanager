#pragma once

#include <QHash>
#include <QObject>

class SystemMonitor;
class SettingsController;
namespace platform { class IDiskSource; class INotificationSource; }

// Desktop notifications for the per-subsystem thresholds, rate-limited per category.
// The thresholds, the wording and the cooldown are decided here; how a notification is
// delivered, and which mounted filesystems can meaningfully run out of space, come from
// the platform, which this class asks for itself — it is not on the collector path.
class Notifier : public QObject {
    Q_OBJECT

public:
    Notifier(SystemMonitor *monitor, SettingsController *settings, QObject *parent = nullptr);

    // Delivers one notification with the live readings so the user can confirm the
    // desktop's notification path works. Returns "" on success.
    Q_INVOKABLE QString testNotify();

private slots:
    void evaluate();

private:
    void notify(const QString &tag, const QString &title, const QString &body, int urgency);
    void evaluateDisk();

    SystemMonitor *monitor_;
    SettingsController *settings_;
    // Null when the platform has no backend for the capability; notifications are then
    // dropped and the disk warning has nothing to check.
    platform::INotificationSource *notifications_;
    platform::IDiskSource *disk_;
    QHash<QString, qint64> lastSentMs_;
    qint64 lastDiskCheckMs_ = 0;
};
