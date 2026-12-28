#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

template <class T> class QFutureWatcher;

// Installed-game / game-tool inventory (docs/EXPANSION_PLAN.md mockup 01,
// §5.1, §5.3 class E). It owns the *static* side of the gaming section — what
// is installed and how it is configured — and never touches /proc: running
// games and their PIDs come from GameMonitor (Monitor.games), which owns the
// single /proc cmdline walk. §5.1 forbids this model from re-reading /proc.
//
// Sources (all read-only, verified on this host, §3):
//  * Steam libraryfolders.vdf -> library paths; appmanifest_*.acf -> installed
//    games (appid, name, size, installdir). The .acf is parsed (not the vdf
//    apps map) because this Steam build lists appids only in .acf reliably.
//  * steamapps/common "Proton - *" folders -> available Proton runtimes.
//  * ~/.config/MangoHud/*.conf -> per-game overlay presets that exist.
//  * QStandardPaths::findExecutable for the lutris/mangohud/obs binaries.
// Everything absent is reported as absent (empty list / false) — never faked.
//
// The whole filesystem walk runs on a QtConcurrent thread (mirrors
// ProcessModel::scan); the model object stays on the GUI thread and only the
// finished() lambda mutates members and emits, so no QObject crosses threads.
class GameSuiteModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList installed READ installed NOTIFY installedChanged)
    Q_PROPERTY(QStringList protonVersions READ protonVersions NOTIFY installedChanged)
    Q_PROPERTY(QString steamPath READ steamPath NOTIFY installedChanged)
    Q_PROPERTY(bool steamDetected READ steamDetected NOTIFY installedChanged)
    Q_PROPERTY(bool lutrisDetected READ lutrisDetected NOTIFY installedChanged)
    Q_PROPERTY(bool mangohudInstalled READ mangohudInstalled NOTIFY installedChanged)
    Q_PROPERTY(bool mangohudConfigured READ mangohudConfigured NOTIFY installedChanged)
    Q_PROPERTY(bool obsInstalled READ obsInstalled NOTIFY installedChanged)
    Q_PROPERTY(int gameCount READ gameCount NOTIFY installedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit GameSuiteModel(QObject *parent = nullptr);
    ~GameSuiteModel() override;

    QVariantList installed() const { return installed_; }
    QStringList protonVersions() const { return protonVersions_; }
    QString steamPath() const { return steamPath_; }
    bool steamDetected() const { return steamDetected_; }
    bool lutrisDetected() const { return lutrisDetected_; }
    bool mangohudInstalled() const { return mangohudInstalled_; }
    bool mangohudConfigured() const { return mangohudConfigured_; }
    bool obsInstalled() const { return obsInstalled_; }
    int gameCount() const { return installed_.size(); }
    bool busy() const { return busy_; }

public slots:
    // Kick a background inventory scan. Re-entrant calls while one is running
    // are ignored (§5.2 re-entrancy guard).
    void refresh();

signals:
    void installedChanged();
    void busyChanged();

private:
    struct Result {
        QVariantList games;
        QStringList proton;
        QString steamPath;
        bool steam = false, lutris = false, mangohud = false, mangohudCfg = false, obs = false;
    };
    // Runs on a QtConcurrent thread — local/copied state only.
    static Result scan();

    void setBusy(bool b);

    QVariantList installed_;
    QStringList protonVersions_;
    QString steamPath_;
    bool steamDetected_ = false;
    bool lutrisDetected_ = false;
    bool mangohudInstalled_ = false;
    bool mangohudConfigured_ = false;
    bool obsInstalled_ = false;
    bool busy_ = false;

    QFutureWatcher<Result> *watcher_ = nullptr;
};
