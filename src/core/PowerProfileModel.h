#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

// Power-profile selector for mockup 03 (docs/EXPANSION_PLAN.md §3, §5.7). Talks
// to tuned-ppd / power-profiles-daemon over the SYSTEM bus
// (org.freedesktop.UPower.PowerProfiles @ /org/freedesktop/UPower/PowerProfiles),
// verified on this host:
//   ActiveProfile        s        "power-saver" | "balanced" | "performance"
//   PerformanceDegraded  s        non-empty when the perf profile is capped
//   Profiles             aa{sv}   [{"Profile":…, "Driver":…}, …]
//   HoldProfile(sss) → u / ReleaseProfile(u) / ProfileReleased(u)
// The interface has NO writable "Profile" property, so switching a profile is
// done through HoldProfile — the only supported mechanism. Holding is a benign,
// user-requested power preference; polkit may prompt for it on the system bus.
// The GPU power-limit side lives on GpuCollector (Monitor.gpu), not duplicated
// here. All calls are asynchronous so the GUI thread never blocks on D-Bus.
class PowerProfileModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY changed)
    Q_PROPERTY(QString activeProfile READ activeProfile NOTIFY changed)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)   // {profile, driver}
    Q_PROPERTY(bool degraded READ degraded NOTIFY changed)
    Q_PROPERTY(QString degradedReason READ degradedReason NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)

public:
    explicit PowerProfileModel(QObject *parent = nullptr);

    bool serviceAvailable() const { return serviceAvailable_; }
    QString activeProfile() const { return activeProfile_; }
    QVariantList profiles() const { return profiles_; }
    bool degraded() const { return !degradedReason_.isEmpty(); }
    QString degradedReason() const { return degradedReason_; }
    bool busy() const { return busy_; }
    QString lastError() const { return lastError_; }

public slots:
    void refresh();
    // Applies a profile by holding it (the PPD switch). Returns an error string
    // (empty == call launched); completion arrives via operationFinished().
    Q_INVOKABLE QString applyProfile(const QString &profile);

signals:
    void changed();
    void busyChanged();
    void operationFinished(bool ok, const QString &message);

private:
    void setBusy(bool b);

    QString activeProfile_, degradedReason_, lastError_;
    QVariantList profiles_;
    bool serviceAvailable_ = false;
    bool busy_ = false;
};
