#pragma once

#include <QHash>
#include <QObject>

class SystemMonitor;
class SettingsController;

// Desktop notifications for the per-subsystem thresholds, rate-limited per
// category through org.freedesktop.Notifications (KDE Plasma's native server).
class Notifier : public QObject {
    Q_OBJECT

public:
    Notifier(SystemMonitor *monitor, SettingsController *settings, QObject *parent = nullptr);

    // Delivers one notification with the live readings so the user can confirm
    // the Plasma notification path works. Returns "" on success.
    Q_INVOKABLE QString testNotify();

private slots:
    void evaluate();

private:
    void notify(const QString &tag, const QString &title, const QString &body, int urgency);
    static void send(const QString &title, const QString &body, int urgency);
    void evaluateDisk();

    SystemMonitor *monitor_;
    SettingsController *settings_;
    QHash<QString, qint64> lastSentMs_;
    qint64 lastDiskCheckMs_ = 0;
};
