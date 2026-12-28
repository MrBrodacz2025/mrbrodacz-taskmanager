#include "SecurityModel.h"

#include <QtConcurrent>
#include <QFutureWatcher>
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QFileInfo>

SecurityModel::SecurityModel(QObject *parent) : QObject(parent) {}

void SecurityModel::refresh() {
    if (busy_) return; // re-entrancy guard (§5.2)
    setBusy(true);
    auto *w = new QFutureWatcher<Posture>(this);
    connect(w, &QFutureWatcher<Posture>::finished, this, [this, w] {
        const Posture p = w->result();
        selinux_ = p.selinux;
        selinuxKnown_ = p.selinuxKnown;
        firewall_ = p.firewall;
        firewallZone_ = p.firewallZone;
        firewallKnown_ = p.firewallKnown;
        secureBoot_ = p.secureBoot;
        secureBootKnown_ = p.secureBootKnown;
        lastError_ = p.error;
        setBusy(false);
        emit postureChanged();
        w->deleteLater();
    });
    w->setFuture(QtConcurrent::run(&SecurityModel::probe));
}

void SecurityModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

SecurityModel::Posture SecurityModel::probe() {
    Posture r;

    // SELinux ---------------------------------------------------------------
    QFile enf(QStringLiteral("/sys/fs/selinux/enforce"));
    if (enf.open(QIODevice::ReadOnly)) {
        const QByteArray v = enf.readAll().trimmed();
        r.selinuxKnown = true;
        r.selinux = v == "1" ? QStringLiteral("enforcing") : QStringLiteral("permissive");
    } else if (QFileInfo::exists(QStringLiteral("/sys/fs/selinux"))) {
        r.selinuxKnown = true;
        r.selinux = QStringLiteral("disabled");
    } else {
        QProcess g;
        g.start(QStringLiteral("getenforce"));
        if (g.waitForStarted(2000) && g.waitForFinished(3000)) {
            const QString out = QString::fromUtf8(g.readAllStandardOutput()).trimmed();
            if (!out.isEmpty()) { r.selinuxKnown = true; r.selinux = out.toLower(); }
        }
    }

    // Firewalld -------------------------------------------------------------
    QProcess active;
    active.start(QStringLiteral("systemctl"), {QStringLiteral("is-active"), QStringLiteral("firewalld")});
    if (active.waitForStarted(2000) && active.waitForFinished(4000)) {
        const QString out = QString::fromUtf8(active.readAllStandardOutput()).trimmed();
        if (!out.isEmpty() && out != QLatin1String("unknown") && out != QLatin1String("inactive")) {
            r.firewallKnown = true;
            r.firewall = out; // "active" | "activating" | "failed"
        } else if (out == QLatin1String("inactive")) {
            r.firewallKnown = true;
            r.firewall = QStringLiteral("inactive");
        }
    }
    QProcess zone;
    zone.start(QStringLiteral("firewall-cmd"), {QStringLiteral("--get-default-zone")});
    if (zone.waitForStarted(2000) && zone.waitForFinished(5000)) {
        const QString out = QString::fromUtf8(zone.readAllStandardOutput()).trimmed();
        if (!out.isEmpty()) r.firewallZone = out;
    }

    // UEFI Secure Boot ------------------------------------------------------
    const QDir efivars(QStringLiteral("/sys/firmware/efi/efivars"));
    bool sbKnown = false;
    for (const auto &f : efivars.entryList({QStringLiteral("SecureBoot-*")}, QDir::Files)) {
        QFile vf(efivars.filePath(f));
        if (vf.open(QIODevice::ReadOnly)) {
            const QByteArray data = vf.readAll();
            if (data.size() >= 5) { // 4-byte attributes + 1-byte value
                r.secureBoot = data.at(4) == 1 ? QStringLiteral("enabled") : QStringLiteral("disabled");
                sbKnown = true;
            }
        }
    }
    r.secureBootKnown = sbKnown;
    if (!sbKnown) r.secureBoot = QStringLiteral("unknown");

    if (!r.selinuxKnown && !r.firewallKnown && !r.secureBootKnown)
        r.error = QStringLiteral("No security subsystem responded");
    return r;
}

void SecurityModel::openSystemSettings() {
    // Real, non-privileged launch of the KDE control centre. Falls back silently
    // if the tool is absent (the button still reflects a genuine intent).
    if (!QProcess::startDetached(QStringLiteral("systemsettings"), {}))
        QProcess::startDetached(QStringLiteral("systemsettings6"), {});
}
