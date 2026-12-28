#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

// Detects running games (Steam/Proton/Wine/Lutris/Gamescope) from /proc
// metadata and pulls FPS/frametime from MangoHud stats logs when available.
class GameMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)
    Q_PROPERTY(bool anyGameRunning READ anyGameRunning NOTIFY gamesChanged)
    Q_PROPERTY(bool steamRunning READ steamRunning NOTIFY gamesChanged)
    Q_PROPERTY(bool mangohudSeen READ mangohudSeen NOTIFY gamesChanged)
    Q_PROPERTY(bool obsRunning READ obsRunning NOTIFY gamesChanged)
    // Reverse lookup for the gaming page: game name -> pid, so QML can join the
    // static GameSuiteModel inventory with the live /proc process list (§5.1).
    Q_PROPERTY(QVariantMap pidByName READ pidByName NOTIFY gamesChanged)

public:
    explicit GameMonitor(QObject *parent = nullptr) : QObject(parent) {}

public slots:
    void refresh();

signals:
    void gamesChanged();

private:
    QVariantList games() const { return games_; }
    bool anyGameRunning() const { return !games_.isEmpty(); }
    bool steamRunning() const { return steamRunning_; }
    bool mangohudSeen() const { return mangohudSeen_; }
    bool obsRunning() const { return obsRunning_; }
    QVariantMap pidByName() const { return pidByName_; }

    QVariantList games_;
    QVariantMap pidByName_;
    bool steamRunning_ = false;
    bool mangohudSeen_ = false;
    bool obsRunning_ = false;
};
