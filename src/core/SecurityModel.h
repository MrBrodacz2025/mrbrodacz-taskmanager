#pragma once

#include <QObject>
#include <QString>

// Read-only system-security posture for mockup 04 (docs/EXPANSION_PLAN.md §3,
// §4, §5.7). It reports the *state* of SELinux, the host firewall and UEFI
// Secure Boot and links to the official KDE tool — it never enables or disables
// a protection (explicit owner rule: the app does not turn security off).
//
// Sources verified on this host:
//  * SELinux mode  → /sys/fs/selinux/enforce (1/0) + getenforce fallback.
//  * firewalld     → `systemctl is-active firewalld` + `firewall-cmd --get-state`.
//  * Secure Boot   → EFI variable SecureBoot (last byte) under efivars; unknown
//                    when the machine is BIOS/bootless or the var is unreadable.
// Cheap probes are read on a QtConcurrent worker so the GUI thread never blocks.
class SecurityModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString selinux READ selinux NOTIFY postureChanged)
    Q_PROPERTY(bool selinuxKnown READ selinuxKnown NOTIFY postureChanged)
    Q_PROPERTY(QString firewallState READ firewallState NOTIFY postureChanged)
    Q_PROPERTY(QString firewallZone READ firewallZone NOTIFY postureChanged)
    Q_PROPERTY(bool firewallKnown READ firewallKnown NOTIFY postureChanged)
    Q_PROPERTY(QString secureBoot READ secureBoot NOTIFY postureChanged)
    Q_PROPERTY(bool secureBootKnown READ secureBootKnown NOTIFY postureChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY postureChanged)

public:
    explicit SecurityModel(QObject *parent = nullptr);

    QString selinux() const { return selinux_; }
    bool selinuxKnown() const { return selinuxKnown_; }
    QString firewallState() const { return firewall_; }
    QString firewallZone() const { return firewallZone_; }
    bool firewallKnown() const { return firewallKnown_; }
    QString secureBoot() const { return secureBoot_; }
    bool secureBootKnown() const { return secureBootKnown_; }
    bool busy() const { return busy_; }
    QString lastError() const { return lastError_; }

public slots:
    void refresh();
    // Opens the official KDE security settings (real, non-privileged launch).
    Q_INVOKABLE void openSystemSettings();

signals:
    void postureChanged();
    void busyChanged();

private:
    struct Posture {
        QString selinux, firewall, firewallZone, secureBoot, error;
        bool selinuxKnown = false, firewallKnown = false, secureBootKnown = false;
    };
    static Posture probe(); // worker
    void setBusy(bool b);

    QString selinux_, firewall_, firewallZone_, secureBoot_, lastError_;
    bool selinuxKnown_ = false, firewallKnown_ = false, secureBootKnown_ = false;
    bool busy_ = false;
};
