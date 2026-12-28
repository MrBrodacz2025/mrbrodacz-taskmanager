#include "PowerProfileModel.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

namespace {
constexpr auto PPD_SERVICE = "org.freedesktop.UPower.PowerProfiles";
constexpr auto PPD_PATH    = "/org/freedesktop/UPower/PowerProfiles";
constexpr auto PPD_IFACE   = "org.freedesktop.UPower.PowerProfiles";

// Unwrap any QDBusVariant layers and read the a{sv} map (cf. ServiceModel).
QVariantMap propsToMap(const QVariant &v) {
    QVariant x = v;
    while (x.canConvert<QDBusVariant>()) x = x.value<QDBusVariant>().variant();
    return x.toMap();
}
} // namespace

PowerProfileModel::PowerProfileModel(QObject *parent) : QObject(parent) {}

void PowerProfileModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

void PowerProfileModel::refresh() {
    if (busy_) return; // never stack D-Bus round trips (§5.2 re-entrancy)
    const auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        serviceAvailable_ = false;
        lastError_ = QStringLiteral("System D-Bus unavailable");
        emit changed();
        return;
    }
    setBusy(true);
    QDBusInterface props(QString::fromLatin1(PPD_SERVICE), QString::fromLatin1(PPD_PATH),
                         QStringLiteral("org.freedesktop.DBus.Properties"), bus);
    auto *w = new QDBusPendingCallWatcher(
        props.asyncCall(QStringLiteral("GetAll"), QString::fromLatin1(PPD_IFACE)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        setBusy(false);
        if (w->isError()) {
            serviceAvailable_ = false;
            lastError_ = w->error().message();
            emit changed();
            w->deleteLater();
            return;
        }
        serviceAvailable_ = true;
        lastError_.clear();
        const QVariantMap m = propsToMap(w->reply().arguments().value(0));
        activeProfile_ = m.value(QStringLiteral("ActiveProfile")).toString();
        degradedReason_ = m.value(QStringLiteral("PerformanceDegraded")).toString();
        // Profiles is aa{sv}: each element {Profile:s, Driver:s}.
        QVariantList out;
        const QVariant rawProfiles = m.value(QStringLiteral("Profiles"));
        for (const QVariant &entry : rawProfiles.toList()) {
            const QVariantMap em = entry.toMap();
            const QString name = em.value(QStringLiteral("Profile")).toString();
            if (name.isEmpty()) continue;
            out.append(QVariantMap{{QStringLiteral("profile"), name},
                                   {QStringLiteral("driver"), em.value(QStringLiteral("Driver")).toString()}});
        }
        profiles_ = out;
        emit changed();
        w->deleteLater();
    });
}

QString PowerProfileModel::applyProfile(const QString &profile) {
    if (profile.isEmpty()) return QStringLiteral("No profile selected.");
    if (!serviceAvailable_) return QStringLiteral("Power Profiles daemon is not available.");
    if (profile == activeProfile_) return {}; // already active — nothing to do
    const auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return QStringLiteral("System D-Bus unavailable");

    setBusy(true);
    QDBusInterface ppd(QString::fromLatin1(PPD_SERVICE), QString::fromLatin1(PPD_PATH),
                       QString::fromLatin1(PPD_IFACE), bus);
    // HoldProfile(profile, reason, caller) -> u (hold fd/cookie).
    QDBusPendingReply<uint> reply = ppd.asyncCall(QStringLiteral("HoldProfile"),
        profile,
        QStringLiteral("Requested from Mr Brodacz Task Manager"),
        QStringLiteral("com.mrbrodacz.TaskManager"));
    auto *w = new QDBusPendingCallWatcher(reply, this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, profile] {
        setBusy(false);
        if (w->isError()) {
            lastError_ = w->error().message();
            emit operationFinished(false, QStringLiteral("Hold %1: %2").arg(profile, lastError_));
        } else {
            emit operationFinished(true, QStringLiteral("Profile set to %1").arg(profile));
            refresh();
        }
        w->deleteLater();
    });
    return {};
}
