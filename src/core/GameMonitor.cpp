#include "GameMonitor.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

// Heuristics — a process counts as a game (or game-layer component) when:
//  * its environ has SteamAppId / STEAM_APPID / SteamGameId, or
//  * it runs from a steamapps/common/... path, or
//  * it is a Wine/Proton loader carrying a WINEPREFIX with a game, or
//  * it is Lutris / Gamescope.
// Nothing is shown for processes we cannot classify.
void GameMonitor::refresh() {
    QVariantList games;
    QVariantMap pidByName;
    bool steam = false, mango = false, obs = false;
    static const QRegularExpression fpsRe(QStringLiteral("FPS=([\\d.]+)"));
    static const QRegularExpression ftRe(QStringLiteral("[Ff]rame time=([\\d.]+)"));
    static const QRegularExpression vramRe(QStringLiteral("VRAM ([\\d.]+)/([\\d.]+)MB"));
    static const QRegularExpression gpuStatRe(QStringLiteral("GPU ([\\d.]+)%"));

    QDir proc(QStringLiteral("/proc"));
    for (const auto &entry : proc.entryList(QDir::Dirs)) {
        if (!entry.front().isDigit()) continue;
        const int pid = entry.toInt();
        if (pid <= 0) continue;
        const QString base = proc.filePath(entry);
        const auto st = parsers::parsePidStat(sysfs::read(base + QStringLiteral("/stat")));
        if (!st) continue;
        const QString exe = QFileInfo(base + QStringLiteral("/exe")).symLinkTarget();
        const QString exeBase = exe.section(QLatin1Char('/'), -1);

        // OBS detection is independent of the game-classification filter below.
        if (exeBase == QLatin1String("obs64") || exeBase == QLatin1String("obs") ||
            exeBase == QLatin1String("obs-studio"))
            obs = true;

        QVariantMap envVars;
        const QByteArray envRaw = sysfs::read(base + QStringLiteral("/environ"), 32768);
        if (!envRaw.isEmpty()) {
            const auto envHash = parsers::parseEnviron(envRaw);
            for (auto it = envHash.cbegin(); it != envHash.cend(); ++it)
                envVars.insert(it.key(), it.value());
        }

        const bool isSteam = exeBase == QLatin1String("steam") || exeBase == QLatin1String("steamrt") ||
                             exe.contains(QLatin1String("/steam/")) || exe.contains(QLatin1String(".local/share/Steam"));
        if (isSteam) steam = true;

        const bool hasAppId = envVars.contains(QStringLiteral("SteamAppId")) ||
                              envVars.contains(QStringLiteral("SteamGameId")) ||
                              envVars.contains(QStringLiteral("STEAM_APPID"));
        const bool inSteamLib = exe.contains(QLatin1String("steamapps/common/")) ||
                                envVars.value(QStringLiteral("STEAM_COMPAT_DATA_PATH")).toString().contains(QLatin1String("steamapps"));
        const bool isWine = exeBase.contains(QLatin1String("wine"), Qt::CaseInsensitive) && exeBase != QLatin1String("wineserver");
        const bool isLutris = exeBase == QLatin1String("lutris") || envVars.contains(QStringLiteral("LUTRIS_GAME_UUID"));
        const bool isGamescope = exeBase == QLatin1String("gamescope");

        if (!hasAppId && !inSteamLib && !isLutris && !isGamescope && !(isWine && !exe.isEmpty()))
            continue;
        if (isSteam) continue; // the client itself is listed under Processes, not as a game

        QVariantMap g;
        g[QStringLiteral("pid")] = pid;
        QString engine = QStringLiteral("Native");
        if (isGamescope) engine = QStringLiteral("Gamescope");
        if (envVars.contains(QStringLiteral("PROTON_PATH")) || envVars.contains(QStringLiteral("PROTON_HOME")) ||
            envVars.value(QStringLiteral("STEAM_COMPAT_DATA_PATH")).toString().size() > 0) engine = QStringLiteral("Proton/Wine");
        else if (isWine) engine = QStringLiteral("Wine");
        if (isLutris) engine = engine == QLatin1String("Native") ? QStringLiteral("Lutris") : QStringLiteral("Lutris (%1)").arg(engine.toLower());

        QString label = envVars.value(QStringLiteral("STEAM_GAME")).toString();
        if (label.isEmpty()) label = exeBase;
        if (isLutris && exeBase == QLatin1String("lutris")) label = QStringLiteral("Lutris");
        g[QStringLiteral("name")] = label;
        g[QStringLiteral("engine")] = engine;
        g[QStringLiteral("exe")] = exe;

        // MangoHud is active for this process when the launcher exported the
        // MANGOHUD env var (with or without a value) — the overlay's own switch.
        const bool hudOn = envVars.contains(QStringLiteral("MANGOHUD")) ||
                           envVars.value(QStringLiteral("MANGOHUD")).toString() == QLatin1String("1");
        g[QStringLiteral("mangohud")] = hudOn;

        // MangoHud overlay log: /tmp/mango-hud/<pid>/stats.log
        const QString hud = QStringLiteral("/tmp/mango-hud/%1/stats.log").arg(pid);
        if (QFile::exists(hud)) {
            mango = true;
            g[QStringLiteral("mangohud")] = true;
            QFile f(hud);
            if (f.open(QIODevice::ReadOnly)) {
                const auto all = f.readAll();
                const auto lines = all.split('\n');
                for (int i = lines.size() - 1; i >= 0; --i) {
                    const QString line = QString::fromUtf8(lines.at(i));
                    if (const auto m = fpsRe.match(line); m.hasMatch()) {
                        g[QStringLiteral("fps")] = m.captured(1).toDouble();
                        if (const auto t = ftRe.match(line); t.hasMatch())
                            g[QStringLiteral("frametimeMs")] = t.captured(1).toDouble();
                        if (const auto v = vramRe.match(line); v.hasMatch()) {
                            g[QStringLiteral("vramUsedMb")] = v.captured(1).toDouble();
                            g[QStringLiteral("vramTotalMb")] = v.captured(2).toDouble();
                        }
                        if (const auto u = gpuStatRe.match(line); u.hasMatch())
                            g[QStringLiteral("gpuUtil")] = u.captured(1).toDouble();
                        break;
                    }
                }
            }
        }

        // Append only once every field (incl. FPS from the log) is populated:
        // QVariantMap is copy-on-write, so mutating g after append is lost.
        games.append(g);
        if (!label.isEmpty() && !pidByName.contains(label)) pidByName.insert(label, pid);
    }

    games_ = games;
    pidByName_ = pidByName;
    steamRunning_ = steam;
    mangohudSeen_ = mango;
    obsRunning_ = obs;
    emit gamesChanged();
}
