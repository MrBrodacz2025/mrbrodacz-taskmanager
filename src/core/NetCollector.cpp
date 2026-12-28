#include "NetCollector.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDateTime>
#include <QDir>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QElapsedTimer>
#include <QNetworkInterface>

namespace {

// One Properties.Get per call — avoids GetAll demarshalling pitfalls.
QVariant nmProp(const QString &path, const QString &iface, const QString &name) {
    QDBusMessage req = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.NetworkManager"), path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    req.setArguments({iface, name});
    const QDBusMessage rep = QDBusConnection::systemBus().call(req, QDBus::NoBlock);
    if (rep.type() != QDBusMessage::ReplyMessage || rep.arguments().isEmpty())
        return {};
    return rep.arguments().first().value<QDBusVariant>().variant();
}

QList<QDBusObjectPath> nmPaths(const QVariant &v) {
    QList<QDBusObjectPath> out;
    if (!v.canConvert<QVariantList>()) return out;
    for (const QVariant &e : v.value<QVariantList>())
        if (e.canConvert<QDBusObjectPath>()) out.append(qvariant_cast<QDBusObjectPath>(e));
    return out;
}

QString nmSsid(const QByteArray &raw) {
    return raw.isEmpty() ? QString() : QString::fromUtf8(raw).trimmed();
}

// Best-effort Wi-Fi details over NetworkManager (no root). Empty when NM is
// absent or nothing is connected — the UI then honestly shows "—".
QVariantMap nmWifiInfo() {
    static QElapsedTimer ttl;
    static QVariantMap cache;
    if (ttl.isValid() && ttl.elapsed() < 5000) return cache; // refresh at most every 5 s
    ttl.start();

    QVariantMap out;
    const QString svc = QStringLiteral("org.freedesktop.NetworkManager");
    if (!QDBusConnection::systemBus().isConnected()) return cache = out;

    const auto acs = nmPaths(nmProp(QStringLiteral("/org/freedesktop/NetworkManager"),
                                    svc, QStringLiteral("ActiveConnections")));
    for (const QDBusObjectPath &ac : acs) {
        const QString active = svc + QStringLiteral(".Connection.Active");
        if (nmProp(ac.path(), active, QStringLiteral("Type")).toString()
                != QLatin1String("802-11-wireless"))
            continue;
        for (const QDBusObjectPath &dev : nmPaths(nmProp(ac.path(), active, QStringLiteral("Devices")))) {
            const QString ifaceName = nmProp(dev.path(), svc + QStringLiteral(".Device"),
                                             QStringLiteral("Interface")).toString();
            if (ifaceName.isEmpty()) continue;
            QVariantMap info;
            info[QStringLiteral("ssid")] = nmSsid(qvariant_cast<QByteArray>(
                nmProp(dev.path(), svc + QStringLiteral(".Device.Wireless"), QStringLiteral("SSID"))));
            const auto aps = nmPaths(nmProp(dev.path(), svc + QStringLiteral(".Device.Wireless"),
                                            QStringLiteral("AccessPoints")));
            if (!aps.isEmpty()) {
                const QString ap = aps.first().path();
                const QString apIface = svc + QStringLiteral(".AccessPoint");
                info[QStringLiteral("freqMhz")] = nmProp(ap, apIface, QStringLiteral("Frequency")).toUInt();
                info[QStringLiteral("strength")] = nmProp(ap, apIface, QStringLiteral("Strength")).toUInt();
            }
            out.insert(ifaceName, info);
        }
    }
    return cache = out;
}

QHash<QString, QString> ifaceIp4() {
    QHash<QString, QString> out;
    for (const auto &i : QNetworkInterface::allInterfaces()) {
        if (!i.flags().testFlag(QNetworkInterface::IsUp)
            || i.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const auto &e : i.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.ip().isLoopback()) {
                out.insert(i.name(), e.ip().toString());
                break;
            }
    }
    return out;
}

} // namespace

void NetCollector::setWindowSeconds(int s) {
    windowSeconds_ = qMax(5, s);
    rxHist_.setWindowMs(windowSeconds_ * 1000);
    txHist_.setWindowMs(windowSeconds_ * 1000);
    signalHist_.setWindowMs(windowSeconds_ * 1000);
    for (auto &h : ifHist_) { h.rx.setWindowMs(windowSeconds_ * 1000); h.tx.setWindowMs(windowSeconds_ * 1000); }
    emit historyChanged();
}

void NetCollector::refresh() {
    const auto data = sysfs::read(QStringLiteral("/proc/net/dev"));
    if (data.isEmpty()) return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double elapsedS = std::max(0.05, double(timer_.restart()) / 1000.0);

    quint64 totRx = 0, totTx = 0;
    QVariantList ifs;
    QSet<QString> seen;
    bool wifi = false, eth = false, sigPushed = false;
    const QHash<QString, QString> ip4s = ifaceIp4();

    for (const auto &raw : data.split('\n')) {
        const auto n = parsers::parseNetDevLine(QByteArrayView(raw));
        if (!n || n->name == QLatin1String("lo")) continue;
        seen.insert(n->name);

        const Prev p = prev_.value(n->name, {n->rxBytes, n->txBytes});
        const double rx = n->rxBytes >= p.rx ? double(n->rxBytes - p.rx) / elapsedS : 0.0;
        const double tx = n->txBytes >= p.tx ? double(n->txBytes - p.tx) / elapsedS : 0.0;
        prev_.insert(n->name, {n->rxBytes, n->txBytes});
        totRx += quint64(rx);
        totTx += quint64(tx);

        const QString sys = QStringLiteral("/sys/class/net/") + n->name + QLatin1Char('/');
        const bool isWifi = QDir(sys + QStringLiteral("wireless")).exists() ||
                            QFile::exists(sys + QStringLiteral("phy80211"));
        const QString state = sysfs::readText(sys + QStringLiteral("operstate"));
        const double speed = sysfs::readNumber(sys + QStringLiteral("speed")).value_or(-1);

        QVariantMap m;
        m[QStringLiteral("name")] = n->name;
        m[QStringLiteral("rxRate")] = rx;
        m[QStringLiteral("txRate")] = tx;
        m[QStringLiteral("state")] = state;
        m[QStringLiteral("up")] = state == QLatin1String("up");
        m[QStringLiteral("wifi")] = isWifi;
        m[QStringLiteral("speedMbps")] = speed;
        m[QStringLiteral("rxTotal")] = n->rxBytes;
        m[QStringLiteral("txTotal")] = n->txBytes;
        m[QStringLiteral("ip4")] = ip4s.value(n->name);
        // Legacy link quality from /proc/net/wireless ("wlan0  65  -47  40")
        if (isWifi) {
            const QVariantMap nm = nmWifiInfo().value(n->name).toMap();
            if (!nm.isEmpty()) {
                m[QStringLiteral("ssid")] = nm.value(QStringLiteral("ssid"));
                if (nm.contains(QStringLiteral("freqMhz"))) m[QStringLiteral("freqMhz")] = nm.value(QStringLiteral("freqMhz"));
                if (nm.contains(QStringLiteral("strength"))) m[QStringLiteral("strength")] = nm.value(QStringLiteral("strength"));
            }
            static const QString wireless = QStringLiteral("/proc/net/wireless");
            for (const auto &l : sysfs::lines(sysfs::read(wireless))) {
                if (l.startsWith(n->name)) {
                    const auto f = l.simplified().split(QLatin1Char(' '));
                    if (f.size() >= 3) {
                        auto num = [](QString s) { s.remove(QLatin1Char('.')); return s.toInt(); };
                        m[QStringLiteral("linkQuality")] = num(f.at(1));
                        m[QStringLiteral("signalDbm")] = num(f.at(2));
                    }
                    break;
                }
            }
        }
        ifs.append(m);
        auto &h = ifHist_[n->name];
        h.rx.setWindowMs(windowSeconds_ * 1000);
        h.tx.setWindowMs(windowSeconds_ * 1000);
        h.rx.push(nowMs, rx / 1024.0); // KiB/s
        h.tx.push(nowMs, tx / 1024.0);
        if (isWifi) {
            wifi = true;
            const double st = m.contains(QStringLiteral("strength"))
                ? m.value(QStringLiteral("strength")).toDouble()
                : m.value(QStringLiteral("linkQuality"), -1.0).toDouble();
            if (st >= 0) { signalHist_.push(nowMs, st); sigPushed = true; }
        }
        if (!isWifi && speed > 0) eth = true;
        if (!isWifi && !eth && state == QLatin1String("up")) eth = true;
    }

    rxRate_ = double(totRx);
    txRate_ = double(totTx);
    emit rateChanged();
    interfaces_ = ifs;
    if (wifi != hasWifi_ || eth != hasEth_) { hasWifi_ = wifi; hasEth_ = eth; }
    emit interfacesChanged();

    rxHist_.push(nowMs, rxRate_ / 1024.0); // KiB/s
    txHist_.push(nowMs, txRate_ / 1024.0);
    if (wifi && !sigPushed) signalHist_.push(nowMs, 0.0);
    emit historyChanged();

    for (auto it = prev_.begin(); it != prev_.end();)
        if (!seen.contains(it.key())) it = prev_.erase(it); else ++it;
    for (auto it = ifHist_.begin(); it != ifHist_.end();)
        if (!seen.contains(it.key())) it = ifHist_.erase(it); else ++it;
}
