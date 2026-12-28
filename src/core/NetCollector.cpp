#include "NetCollector.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>
#include <QHash>
#include <QNetworkInterface>
#include <QSet>

#include <algorithm>

namespace {

// Qt's own interface enumeration, so this stays on the platform-neutral side of the
// seam: it is the one place the address of a link is asked for.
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
    if (!source_) return;

    const QVector<platform::NetInterface> sampled = source_->readInterfaces();
    if (sampled.isEmpty()) return;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double elapsedS = std::max(0.05, double(timer_.restart()) / 1000.0);

    quint64 totRx = 0, totTx = 0;
    QVariantList ifs;
    QSet<QString> seen;
    bool wifi = false, eth = false, sigPushed = false;
    const QHash<QString, QString> ip4s = ifaceIp4();

    for (const auto &n : sampled) {
        seen.insert(n.name);

        const Prev p = prev_.value(n.name, {n.rxBytes, n.txBytes});
        const double rx = n.rxBytes >= p.rx ? double(n.rxBytes - p.rx) / elapsedS : 0.0;
        const double tx = n.txBytes >= p.tx ? double(n.txBytes - p.tx) / elapsedS : 0.0;
        prev_.insert(n.name, {n.rxBytes, n.txBytes});
        totRx += quint64(rx);
        totTx += quint64(tx);

        const bool isWifi = n.wireless;
        const QString state = n.state;
        const double speed = n.speedMbps.value_or(-1);

        QVariantMap m;
        m[QStringLiteral("name")] = n.name;
        m[QStringLiteral("rxRate")] = rx;
        m[QStringLiteral("txRate")] = tx;
        m[QStringLiteral("state")] = state;
        m[QStringLiteral("up")] = state == QLatin1String("up");
        m[QStringLiteral("wifi")] = isWifi;
        m[QStringLiteral("speedMbps")] = speed;
        m[QStringLiteral("rxTotal")] = n.rxBytes;
        m[QStringLiteral("txTotal")] = n.txBytes;
        m[QStringLiteral("ip4")] = ip4s.value(n.name);
        if (isWifi) {
            // Association comes from the platform's network service, link quality from
            // the kernel's legacy node; a backend that has neither leaves both out and
            // the page shows "—".
            if (const auto nm = n.association) {
                m[QStringLiteral("ssid")] = nm->ssid;
                if (nm->freqMhz) m[QStringLiteral("freqMhz")] = *nm->freqMhz;
                if (nm->strength) m[QStringLiteral("strength")] = *nm->strength;
            }
            if (n.linkQuality) m[QStringLiteral("linkQuality")] = *n.linkQuality;
            if (n.signalDbm) m[QStringLiteral("signalDbm")] = *n.signalDbm;

            wifi = true;
            const double st = m.contains(QStringLiteral("strength"))
                ? m.value(QStringLiteral("strength")).toDouble()
                : m.value(QStringLiteral("linkQuality"), -1.0).toDouble();
            if (st >= 0) { signalHist_.push(nowMs, st); sigPushed = true; }
        }
        ifs.append(m);
        auto &h = ifHist_[n.name];
        h.rx.setWindowMs(windowSeconds_ * 1000);
        h.tx.setWindowMs(windowSeconds_ * 1000);
        h.rx.push(nowMs, rx / 1024.0); // KiB/s
        h.tx.push(nowMs, tx / 1024.0);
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
