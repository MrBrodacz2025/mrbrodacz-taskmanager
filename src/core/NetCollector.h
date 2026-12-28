#pragma once

#include "Series.h"
#include <QElapsedTimer>
#include <QObject>
#include <QVariant>

namespace platform { class INetSource; }

class NetCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(double rxRate READ rxRate NOTIFY rateChanged)
    Q_PROPERTY(double txRate READ txRate NOTIFY rateChanged)
    Q_PROPERTY(QVariantList interfaces READ interfaces NOTIFY interfacesChanged)
    // name -> { "rx": [KiB/s...], "tx": [KiB/s...] } sliding windows
    Q_PROPERTY(QVariantMap interfaceHistory READ interfaceHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList rxHistory READ rxHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList txHistory READ txHistory NOTIFY historyChanged)
    // Wi-Fi link strength (0..100 %) sliding window
    Q_PROPERTY(QVariantList signalHistory READ signalHistory NOTIFY historyChanged)
    Q_PROPERTY(bool hasWifi READ hasWifi NOTIFY interfacesChanged)
    Q_PROPERTY(bool hasEthernet READ hasEthernet NOTIFY interfacesChanged)

public:
    // The source is borrowed: platform::Platform owns it for the life of the process.
    // nullptr means the running system has no network backend, and then no interface is
    // ever published — not an idle link.
    explicit NetCollector(platform::INetSource *source, QObject *parent = nullptr)
        : QObject(parent), source_(source) { timer_.start(); }

public slots:
    void refresh();
    void setWindowSeconds(int s);

signals:
    void rateChanged();
    void interfacesChanged();
    void historyChanged();

private:
    double rxRate() const { return rxRate_; }
    double txRate() const { return txRate_; }
    QVariantList interfaces() const { return interfaces_; }
    QVariantMap interfaceHistory() const {
        QVariantMap out;
        for (auto it = ifHist_.constBegin(); it != ifHist_.constEnd(); ++it)
            out.insert(it.key(), QVariantMap{{QStringLiteral("rx"), it->rx.valuesList()},
                                             {QStringLiteral("tx"), it->tx.valuesList()}});
        return out;
    }
    QVariantList rxHistory() const { return rxHist_.valuesList(); }
    QVariantList txHistory() const { return txHist_.valuesList(); }
    QVariantList signalHistory() const { return signalHist_.valuesList(); }
    bool hasWifi() const { return hasWifi_; }
    bool hasEthernet() const { return hasEth_; }

    struct Prev { quint64 rx, tx; };
    struct IfHist { Series rx, tx; };
    platform::INetSource *source_;
    QHash<QString, Prev> prev_;
    QHash<QString, IfHist> ifHist_;
    int windowSeconds_ = 60;
    QElapsedTimer timer_;
    double rxRate_ = 0, txRate_ = 0;
    QVariantList interfaces_;
    Series rxHist_, txHist_, signalHist_;
    bool hasWifi_ = false, hasEth_ = false;
};
