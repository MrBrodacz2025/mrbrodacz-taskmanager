#include "GameSuiteModel.h"
#include "Sysfs.h"

#include <QtConcurrent>
#include <QFutureWatcher>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {

// Pull a handful of top-level string fields out of a Steam .acf/VDF block.
// Nested sections ("InstalledDepots" { … }) are ignored because we only ask for
// keys that are unique at the top level of an appmanifest.
QHash<QString, QString> vdfFields(const QString &text, const QStringList &wanted) {
    QHash<QString, QString> out;
    static const QRegularExpression re(QStringLiteral("\"([A-Za-z0-9_]+)\"\\s+\"([^\"]*)\""));
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString key = m.captured(1);
        if (wanted.contains(key) && !out.contains(key)) out.insert(key, m.captured(2));
    }
    return out;
}

// Every Steam library folder to scan: the well-known roots that exist plus the
// "path" entries declared in libraryfolders.vdf (extra internal/external libs).
QStringList steamLibraries(const QStringList &roots) {
    QStringList libs;
    for (const QString &r : roots) {
        if (!QFileInfo::exists(r)) continue;
        libs << r;
        const QString vdf = r + QStringLiteral("/config/libraryfolders.vdf");
        if (!QFileInfo::exists(vdf)) continue;
        static const QRegularExpression pathRe(QStringLiteral("\"path\"\\s+\"([^\"]*)\""));
        const QString text = QString::fromUtf8(sysfs::read(vdf));
        auto it = pathRe.globalMatch(text);
        while (it.hasNext()) {
            const QString p = it.next().captured(1);
            if (!p.isEmpty() && !libs.contains(p)) libs << p;
        }
    }
    libs.removeDuplicates();
    return libs;
}

} // namespace

GameSuiteModel::GameSuiteModel(QObject *parent) : QObject(parent) {
    watcher_ = new QFutureWatcher<Result>(this);
    connect(watcher_, &QFutureWatcher<Result>::finished, this, [this] {
        const Result r = watcher_->result();
        steamDetected_ = r.steam;
        lutrisDetected_ = r.lutris;
        mangohudInstalled_ = r.mangohud;
        mangohudConfigured_ = r.mangohudCfg;
        obsInstalled_ = r.obs;
        protonVersions_ = r.proton;
        steamPath_ = r.steamPath;
        installed_ = r.games;
        setBusy(false);
        emit installedChanged();
    });
}

GameSuiteModel::~GameSuiteModel() {
    if (watcher_ && watcher_->isRunning()) watcher_->cancel();
}

void GameSuiteModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

void GameSuiteModel::refresh() {
    if (busy_ || (watcher_ && watcher_->isRunning())) return; // §5.2 re-entrancy
    setBusy(true);
    watcher_->setFuture(QtConcurrent::run(&GameSuiteModel::scan));
}

GameSuiteModel::Result GameSuiteModel::scan() {
    Result res;
    const QString home = QDir::homePath();

    // --- tool binaries (PATH lookup, no /proc) ------------------------------
    res.mangohud = !QStandardPaths::findExecutable(QStringLiteral("mangohud")).isEmpty();
    res.obs = !QStandardPaths::findExecutable(QStringLiteral("obs")).isEmpty()
              || !QStandardPaths::findExecutable(QStringLiteral("obs64")).isEmpty()
              || QFileInfo::exists(home + QStringLiteral("/.config/obs-studio"));
    const bool lutrisCfg = QFileInfo::exists(home + QStringLiteral("/.local/share/lutris"));
    res.lutris = !QStandardPaths::findExecutable(QStringLiteral("lutris")).isEmpty() || lutrisCfg;

    // --- MangoHud per-game presets ------------------------------------------
    QStringList hudPresets; // lowercased basenames without extension
    const QDir hudDir(home + QStringLiteral("/.config/MangoHud"));
    if (hudDir.exists()) {
        for (const auto &f : hudDir.entryList({QStringLiteral("*.conf")}, QDir::Files)) {
            const QString base = QFileInfo(f).completeBaseName().toLower();
            if (base == QLatin1String("default") || base == QLatin1String("opengl")) continue;
            hudPresets << base;
        }
    }
    res.mangohudCfg = !hudPresets.isEmpty();

    // --- Steam libraries ----------------------------------------------------
    const QStringList roots = {
        home + QStringLiteral("/.steam/steam"),
        home + QStringLiteral("/.local/share/Steam"),
        home + QStringLiteral("/.steam/root"),
    };
    const QStringList libs = steamLibraries(roots);
    res.steam = !libs.isEmpty();
    if (!libs.isEmpty()) res.steamPath = libs.first();

    QStringList proton;
    for (const QString &lib : libs) {
        // Installed games from appmanifest_*.acf.
        const QDir apps(lib + QStringLiteral("/steamapps"));
        for (const auto &f : apps.entryList({QStringLiteral("appmanifest_*.acf")}, QDir::Files)) {
            const QString text = QString::fromUtf8(sysfs::read(apps.filePath(f)));
            const auto kv = vdfFields(text, {QStringLiteral("appid"), QStringLiteral("name"),
                                             QStringLiteral("installdir"), QStringLiteral("SizeOnDisk")});
            const QString name = kv.value(QStringLiteral("name"));
            if (name.isEmpty()) continue; // skip partial/empty manifests
            const QString appid = kv.value(QStringLiteral("appid"));
            QVariantMap g;
            g[QStringLiteral("appid")] = appid;
            g[QStringLiteral("name")] = name;
            g[QStringLiteral("installdir")] = kv.value(QStringLiteral("installdir"));
            g[QStringLiteral("sizeMb")] = kv.value(QStringLiteral("SizeOnDisk")).toLongLong() / (1024.0 * 1024.0);
            // Does a MangoHud preset exist for this game (by name or install dir)?
            const QString idir = kv.value(QStringLiteral("installdir")).toLower();
            bool preset = hudPresets.contains(name.toLower());
            if (!preset && !idir.isEmpty()) preset = hudPresets.contains(idir);
            g[QStringLiteral("mangohudPreset")] = preset;
            g[QStringLiteral("source")] = QStringLiteral("Steam");
            res.games.append(g);
        }
        // Proton runtimes live under steamapps/common as "Proton - …".
        const QDir common(lib + QStringLiteral("/steamapps/common"));
        for (const auto &d : common.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (d.startsWith(QLatin1String("Proton")) && !proton.contains(d)) proton << d;
    }
    // Sort the collected games alphabetically for a stable, dedup-friendly nav.
    QVariantList sorted = res.games;
    std::sort(sorted.begin(), sorted.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("name")).toString().compare(
                   b.toMap().value(QStringLiteral("name")).toString(), Qt::CaseInsensitive) < 0;
    });
    res.games = sorted;
    res.proton = proton;
    return res;
}
