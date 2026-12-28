#include "SettingsController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRect>
#include <QStandardPaths>
#include <QTextStream>

// The "start on login" switch mirrors the real XDG autostart file so the
// Autostart page and the Settings page can never disagree.
static QString loginDesktopPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/autostart/com.mrbrodacz.TaskManager.desktop");
}

// Chart palette defaults mirror Theme.qml so the settings page can offer
// "restore colour" without hard-coding the same hex twice.
static const QVariantMap kDefaultChartColors = {
    {QStringLiteral("cpu"),  QStringLiteral("#FF7800")},
    {QStringLiteral("mem"),  QStringLiteral("#3D8BFF")},
    {QStringLiteral("swap"), QStringLiteral("#7FA6E8")},
    {QStringLiteral("gpu"),  QStringLiteral("#A855F7")},
    {QStringLiteral("vram"), QStringLiteral("#C89BFF")},
    {QStringLiteral("disk"), QStringLiteral("#14B8A6")},
    {QStringLiteral("eth"),  QStringLiteral("#22C55E")},
    {QStringLiteral("wifi"), QStringLiteral("#22D3EE")},
    {QStringLiteral("temp"), QStringLiteral("#F97316")},
};

SettingsController::SettingsController(QObject *parent)
    : QObject(parent),
      settings_(QSettings::IniFormat, QSettings::UserScope,
                QStringLiteral("MrBrodacz"), QStringLiteral("TaskManager")) {
    load();
}

void SettingsController::load() {
    theme_    = settings_.value(QStringLiteral("theme"), QStringLiteral("dark")).toString();
    accent_   = settings_.value(QStringLiteral("accentColor"), QStringLiteral("#FF7800")).toString();
    sidebarCollapsed_ = settings_.value(QStringLiteral("sidebarCollapsed"), false).toBool();
    animations_       = settings_.value(QStringLiteral("animationsEnabled"), true).toBool();
    uiScale_          = settings_.value(QStringLiteral("uiScale"), 100).toInt();

    refreshMs_      = settings_.value(QStringLiteral("refreshMs"), 1000).toInt();
    historySeconds_ = settings_.value(QStringLiteral("historySeconds"), 60).toInt();
    tempUnit_       = settings_.value(QStringLiteral("temperatureUnit"), QStringLiteral("c")).toString();
    lowResource_    = settings_.value(QStringLiteral("lowResourceMode"), false).toBool();
    persistHistory_ = settings_.value(QStringLiteral("persistHistory"), true).toBool();
    colors_ = kDefaultChartColors;
    const QVariantMap stored = settings_.value(QStringLiteral("chartColors")).toMap();
    for (auto it = stored.constBegin(); it != stored.constEnd(); ++it)
        if (colors_.contains(it.key())) colors_[it.key()] = it.value().toString();

    notifyCpuTemp_      = settings_.value(QStringLiteral("notifyCpuTemp"), true).toBool();
    cpuTempThreshold_   = settings_.value(QStringLiteral("cpuTempThreshold"), 85).toInt();
    notifyGpuTemp_      = settings_.value(QStringLiteral("notifyGpuTemp"), true).toBool();
    gpuTempThreshold_   = settings_.value(QStringLiteral("gpuTempThreshold"), 83).toInt();
    notifyCpuUsage_     = settings_.value(QStringLiteral("notifyCpuUsage"), false).toBool();
    cpuUsageThreshold_  = settings_.value(QStringLiteral("cpuUsageThreshold"), 90).toInt();
    notifyGpuUsage_     = settings_.value(QStringLiteral("notifyGpuUsage"), false).toBool();
    gpuUsageThreshold_  = settings_.value(QStringLiteral("gpuUsageThreshold"), 90).toInt();
    notifyRamUsage_     = settings_.value(QStringLiteral("notifyRamUsage"), false).toBool();
    ramUsageThreshold_  = settings_.value(QStringLiteral("ramUsageThreshold"), 90).toInt();
    notifyVramUsage_    = settings_.value(QStringLiteral("notifyVramUsage"), false).toBool();
    vramUsageThreshold_ = settings_.value(QStringLiteral("vramUsageThreshold"), 90).toInt();
    notifyDiskSpace_    = settings_.value(QStringLiteral("notifyDiskSpace"), true).toBool();
    diskFreeThreshold_  = settings_.value(QStringLiteral("diskFreeThreshold"), 10).toInt();
    notifyCooldown_     = settings_.value(QStringLiteral("notifyCooldownSec"), 120).toInt();

    minimizeToTray_    = settings_.value(QStringLiteral("minimizeToTray"), true).toBool();
    rememberLastPage_  = settings_.value(QStringLiteral("rememberLastPage"), true).toBool();
    rememberGeometry_  = settings_.value(QStringLiteral("rememberGeometry"), true).toBool();
    startMinimized_    = settings_.value(QStringLiteral("startMinimized"), false).toBool();
    lastPage_          = settings_.value(QStringLiteral("lastPage"), 0).toInt();
    language_          = settings_.value(QStringLiteral("language"), QStringLiteral("system")).toString();

    // --- expansion keys (§5.8) — grouped under prefixes in the INI ---
    historyEnabled_         = settings_.value(QStringLiteral("history/enabled"), true).toBool();
    historyRetentionHours_  = settings_.value(QStringLiteral("history/retentionHours"), 24).toInt();
    historySampleSeconds_   = settings_.value(QStringLiteral("history/sampleSeconds"), 5).toInt();
    historyMaxMb_           = settings_.value(QStringLiteral("history/maxMb"), 200).toInt();
    historyExportDir_       = settings_.value(QStringLiteral("history/exportDir")).toString();

    powerProfileEnabled_    = settings_.value(QStringLiteral("power/profileEnabled"), false).toBool();
    powerGpuLimitEnabled_   = settings_.value(QStringLiteral("power/gpuLimitEnabled"), false).toBool();
    powerActiveProfile_     = settings_.value(QStringLiteral("power/activeProfile")).toString();
    powerGpuLimitWatt_      = settings_.value(QStringLiteral("power/gpuLimitWatt"), 0).toInt();
    powerGpuPowerOriginal_  = settings_.value(QStringLiteral("power/gpuPowerOriginal"), 0).toInt();
    powerPendingRestore_    = settings_.value(QStringLiteral("power/pendingRestore"), false).toBool();

    securityShowOtherUsers_ = settings_.value(QStringLiteral("security/showOtherUsers"), false).toBool();
    securityRefreshMinutes_ = settings_.value(QStringLiteral("security/refreshMinutes"), 60).toInt();
    packagesShowFlatpak_    = settings_.value(QStringLiteral("packages/showFlatpak"), true).toBool();
    packagesRefreshHours_   = settings_.value(QStringLiteral("packages/refreshHours"), 10).toInt();
    connectionsHideLoopback_ = settings_.value(QStringLiteral("connections/hideLoopback"), true).toBool();
    connectionsRefreshSeconds_ = settings_.value(QStringLiteral("connections/refreshSeconds"), 3).toInt();
    diagnosticsAutoRun_     = settings_.value(QStringLiteral("diagnostics/autoRunOnStart"), false).toBool();
    diagnosticsLastRunEpoch_ = settings_.value(QStringLiteral("diagnostics/lastRunEpoch"), 0).toInt();
    diskUsageScanRoot_      = settings_.value(QStringLiteral("diskusage/scanRoot")).toString();
    diskUsageMaxDepth_      = settings_.value(QStringLiteral("diskusage/maxDepth"), 0).toInt();
    gamesMangohudPreset_    = settings_.value(QStringLiteral("games/mangohudPreset")).toString();
    gamesAutoDetectSteam_   = settings_.value(QStringLiteral("games/autoDetectSteam"), true).toBool();
    gamesMangohudLogging_   = settings_.value(QStringLiteral("games/mangohudLogging"), false).toBool();
    profilesActive_         = settings_.value(QStringLiteral("profiles/active")).toString();
    profilesAutoSwitchOnGame_ = settings_.value(QStringLiteral("profiles/autoSwitchOnGame"), false).toBool();
    layoutDesktopWidgets_   = settings_.value(QStringLiteral("layout/desktopWidgets"));
    layoutEditMode_         = settings_.value(QStringLiteral("layout/editMode"), false).toBool();
    layoutSavedAt_          = settings_.value(QStringLiteral("layout/savedAt"), 0).toInt();
    miniMonitorEnabled_     = settings_.value(QStringLiteral("miniMonitor/enabled"), false).toBool();
    miniMonitorOpacity_     = settings_.value(QStringLiteral("miniMonitor/opacity"), 0.95).toReal();
    miniMonitorPosition_    = settings_.value(QStringLiteral("miniMonitor/position")).toString();
    miniMonitorItems_       = settings_.value(QStringLiteral("miniMonitor/items"));
    backupEnabled_          = settings_.value(QStringLiteral("backup/enabled"), false).toBool();
    backupFrequencyHours_   = settings_.value(QStringLiteral("backup/frequencyHours"), 24).toInt();
    backupKeepCount_        = settings_.value(QStringLiteral("backup/keepCount"), 10).toInt();
    backupDir_              = settings_.value(QStringLiteral("backup/dir")).toString();
    backupLastEpoch_        = settings_.value(QStringLiteral("backup/lastEpoch"), 0).toInt();
    shortcutOverrides_      = settings_.value(QStringLiteral("shortcuts/overrides"));
}

QString SettingsController::chartColor(const QString &key) const {
    return colors_.value(key, kDefaultChartColors.value(key)).toString();
}

void SettingsController::resetToDefaults() {
    settings_.clear();
    colors_ = kDefaultChartColors;
    load();
    setStartOnLogin(false); // lives in ~/.config/autostart, not in QSettings
    emit themeChanged(); emit accentChanged(); emit sidebarChanged();
    emit animationsChanged(); emit uiScaleChanged(); emit refreshMsChanged();
    emit historySecondsChanged(); emit temperatureUnitChanged(); emit lowResourceChanged();
    emit persistHistoryChanged(); emit chartColorsChanged(); emit notifyChanged();
    emit trayChanged(); emit startOnLoginChanged(); emit behaviourChanged();
    emit lastPageChanged(); emit languageChanged();
    emit historyChanged(); emit powerChanged(); emit securityChanged();
    emit packagesChanged(); emit connectionsChanged(); emit diagnosticsChanged();
    emit diskUsageChanged(); emit gamesChanged(); emit profilesChanged();
    emit layoutChanged(); emit miniMonitorChanged(); emit backupChanged();
    emit shortcutsChanged();
}

void SettingsController::saveGeometry(const QRect &r) {
    if (!rememberGeometry_ || !r.isValid() || r.isEmpty()) return;
    settings_.setValue(QStringLiteral("winX"), r.x());
    settings_.setValue(QStringLiteral("winY"), r.y());
    settings_.setValue(QStringLiteral("winW"), r.width());
    settings_.setValue(QStringLiteral("winH"), r.height());
}

QRect SettingsController::restoreGeometry(const QRect &fallback) const {
    if (!rememberGeometry_) return fallback;
    const int x = settings_.value(QStringLiteral("winX"), -1).toInt();
    const int y = settings_.value(QStringLiteral("winY"), -1).toInt();
    const int w = settings_.value(QStringLiteral("winW"), 0).toInt();
    const int h = settings_.value(QStringLiteral("winH"), 0).toInt();
    if (x < 0 || y < 0 || w < 640 || h < 480) return fallback;
    return QRect(x, y, w, h);
}

// --- plain setters -----------------------------------------------------------
#define SETTER_S(NAME, MEMBER, KEY, SIGNAL, TYPE)                              \
    void SettingsController::NAME(TYPE v) {                                     \
        if (MEMBER == v) return;                                                \
        MEMBER = v;                                                             \
        settings_.setValue(KEY, v);                                             \
        emit SIGNAL;                                                            \
    }
#define SETTER_B(NAME, MEMBER, KEY, SIGNAL)                                    \
    void SettingsController::NAME(bool v) {                                     \
        if (MEMBER == v) return;                                                \
        MEMBER = v;                                                             \
        settings_.setValue(KEY, v);                                             \
        emit SIGNAL;                                                            \
    }

SETTER_S(setTheme, theme_, QStringLiteral("theme"), themeChanged(), const QString &)
SETTER_S(setAccentColor, accent_, QStringLiteral("accentColor"), accentChanged(), const QString &)
SETTER_S(setTemperatureUnit, tempUnit_, QStringLiteral("temperatureUnit"),
         temperatureUnitChanged(), const QString &)
SETTER_S(setLanguage, language_, QStringLiteral("language"), languageChanged(), const QString &)

SETTER_B(setSidebarCollapsed, sidebarCollapsed_, QStringLiteral("sidebarCollapsed"), sidebarChanged())
SETTER_B(setAnimationsEnabled, animations_, QStringLiteral("animationsEnabled"), animationsChanged())
SETTER_B(setLowResourceMode, lowResource_, QStringLiteral("lowResourceMode"), lowResourceChanged())
SETTER_B(setPersistHistory, persistHistory_, QStringLiteral("persistHistory"), persistHistoryChanged())
SETTER_B(setMinimizeToTray, minimizeToTray_, QStringLiteral("minimizeToTray"), trayChanged())
bool SettingsController::startOnLogin() const { return QFile::exists(loginDesktopPath()); }

void SettingsController::setStartOnLogin(bool v) {
    const QString path = loginDesktopPath();
    if (v) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        QTextStream ts(&f);
        ts << "[Desktop Entry]\nType=Application\n"
           << "Name=MrBrodacz Task Manager\n"
           << "Comment=System monitor in the notification area\n"
           << "Exec=mrbrodacz-taskmanager --tray\n"
           << "Icon=com.mrbrodacz.TaskManager\n"
           << "Terminal=false\nX-GNOME-Autostart-enabled=true\nHidden=false\n";
        f.close();
    } else {
        if (QFile::exists(path) && !QFile::remove(path)) return;
    }
    emit startOnLoginChanged();
}
SETTER_B(setRememberLastPage, rememberLastPage_, QStringLiteral("rememberLastPage"), behaviourChanged())
SETTER_B(setRememberGeometry, rememberGeometry_, QStringLiteral("rememberGeometry"), behaviourChanged())
SETTER_B(setStartMinimized, startMinimized_, QStringLiteral("startMinimized"), behaviourChanged())

SETTER_B(setNotifyCpuTemp, notifyCpuTemp_, QStringLiteral("notifyCpuTemp"), notifyChanged())
SETTER_B(setNotifyGpuTemp, notifyGpuTemp_, QStringLiteral("notifyGpuTemp"), notifyChanged())
SETTER_B(setNotifyCpuUsage, notifyCpuUsage_, QStringLiteral("notifyCpuUsage"), notifyChanged())
SETTER_B(setNotifyGpuUsage, notifyGpuUsage_, QStringLiteral("notifyGpuUsage"), notifyChanged())
SETTER_B(setNotifyRamUsage, notifyRamUsage_, QStringLiteral("notifyRamUsage"), notifyChanged())
SETTER_B(setNotifyVramUsage, notifyVramUsage_, QStringLiteral("notifyVramUsage"), notifyChanged())
SETTER_B(setNotifyDiskSpace, notifyDiskSpace_, QStringLiteral("notifyDiskSpace"), notifyChanged())

// --- clamped numeric setters -------------------------------------------------
#define SETTER_CLAMP(NAME, MEMBER, KEY, SIGNAL, LO, HI)                        \
    void SettingsController::NAME(int v) {                                      \
        v = qBound(LO, v, HI);                                                  \
        if (MEMBER == v) return;                                                \
        MEMBER = v;                                                             \
        settings_.setValue(KEY, v);                                             \
        emit SIGNAL;                                                            \
    }

SETTER_CLAMP(setRefreshMs, refreshMs_, QStringLiteral("refreshMs"), refreshMsChanged(), 250, 10000)
SETTER_CLAMP(setHistorySeconds, historySeconds_, QStringLiteral("historySeconds"),
             historySecondsChanged(), 10, 600)
SETTER_CLAMP(setCpuTempThreshold, cpuTempThreshold_, QStringLiteral("cpuTempThreshold"),
             notifyChanged(), 40, 120)
SETTER_CLAMP(setGpuTempThreshold, gpuTempThreshold_, QStringLiteral("gpuTempThreshold"),
             notifyChanged(), 40, 120)
SETTER_CLAMP(setCpuUsageThreshold, cpuUsageThreshold_, QStringLiteral("cpuUsageThreshold"),
             notifyChanged(), 10, 100)
SETTER_CLAMP(setGpuUsageThreshold, gpuUsageThreshold_, QStringLiteral("gpuUsageThreshold"),
             notifyChanged(), 10, 100)
SETTER_CLAMP(setRamUsageThreshold, ramUsageThreshold_, QStringLiteral("ramUsageThreshold"),
             notifyChanged(), 10, 100)
SETTER_CLAMP(setVramUsageThreshold, vramUsageThreshold_, QStringLiteral("vramUsageThreshold"),
             notifyChanged(), 10, 100)
SETTER_CLAMP(setDiskFreeThreshold, diskFreeThreshold_, QStringLiteral("diskFreeThreshold"),
             notifyChanged(), 1, 90)
SETTER_CLAMP(setNotifyCooldownSec, notifyCooldown_, QStringLiteral("notifyCooldownSec"),
             notifyChanged(), 15, 3600)
SETTER_CLAMP(setLastPage, lastPage_, QStringLiteral("lastPage"), lastPageChanged(), 0, 40)

void SettingsController::setUiScale(int v) {
    v = qBound(75, v, 200);
    if (uiScale_ == v) return;
    uiScale_ = v;
    settings_.setValue(QStringLiteral("uiScale"), v);
    emit uiScaleChanged();
}

QVariantMap SettingsController::historySnapshot() const {
    QVariantMap out;
    out[QStringLiteral("cpu")] = settings_.value(QStringLiteral("history/cpu")).toList();
    out[QStringLiteral("mem")] = settings_.value(QStringLiteral("history/mem")).toList();
    out[QStringLiteral("gpu")] = settings_.value(QStringLiteral("history/gpu")).toList();
    out[QStringLiteral("stepMs")] = settings_.value(QStringLiteral("history/stepMs"), refreshMs_).toInt();
    return out;
}

void SettingsController::storeHistorySnapshot(const QVariantMap &snap) {
    if (!persistHistory_) return;
    settings_.setValue(QStringLiteral("history/cpu"), snap.value(QStringLiteral("cpu")));
    settings_.setValue(QStringLiteral("history/mem"), snap.value(QStringLiteral("mem")));
    settings_.setValue(QStringLiteral("history/gpu"), snap.value(QStringLiteral("gpu")));
    settings_.setValue(QStringLiteral("history/stepMs"), snap.value(QStringLiteral("stepMs")));
    settings_.sync();
}

void SettingsController::setChartColor(const QString &key, const QString &value) {
    if (!colors_.contains(key) || colors_.value(key).toString() == value) return;
    colors_[key] = value;
    settings_.setValue(QStringLiteral("chartColors/%1").arg(key), value);
    emit chartColorsChanged();
}

// --- expansion key setters (§5.8) -------------------------------------------
// Reuse the existing macro idiom; new macros cover int (unclamped), qreal and
// QVariant so every key still writes straight through to QSettings.
#define SET_I(NAME, MEMBER, KEY, SIGNAL)                                       \
    void SettingsController::NAME(int v) {                                     \
        if (MEMBER == v) return;                                               \
        MEMBER = v;                                                            \
        settings_.setValue(KEY, v);                                            \
        emit SIGNAL;                                                           \
    }
#define SET_R(NAME, MEMBER, KEY, SIGNAL)                                       \
    void SettingsController::NAME(qreal v) {                                   \
        if (qFuzzyCompare(MEMBER, v)) return;                                  \
        MEMBER = v;                                                            \
        settings_.setValue(KEY, v);                                            \
        emit SIGNAL;                                                           \
    }
#define SET_V(NAME, MEMBER, KEY, SIGNAL)                                       \
    void SettingsController::NAME(const QVariant &v) {                         \
        if (MEMBER == v) return;                                               \
        MEMBER = v;                                                            \
        settings_.setValue(KEY, v);                                            \
        emit SIGNAL;                                                           \
    }

SETTER_B(setHistoryEnabled, historyEnabled_, QStringLiteral("history/enabled"), historyChanged())
SETTER_CLAMP(setHistoryRetentionHours, historyRetentionHours_,
             QStringLiteral("history/retentionHours"), historyChanged(), 1, 168)
SETTER_CLAMP(setHistorySampleSeconds, historySampleSeconds_,
             QStringLiteral("history/sampleSeconds"), historyChanged(), 1, 300)
SETTER_CLAMP(setHistoryMaxMb, historyMaxMb_, QStringLiteral("history/maxMb"),
             historyChanged(), 20, 2048)
SETTER_S(setHistoryExportDir, historyExportDir_, QStringLiteral("history/exportDir"),
         historyChanged(), const QString &)

SETTER_B(setPowerProfileEnabled, powerProfileEnabled_, QStringLiteral("power/profileEnabled"), powerChanged())
SETTER_B(setPowerGpuLimitEnabled, powerGpuLimitEnabled_, QStringLiteral("power/gpuLimitEnabled"), powerChanged())
SETTER_S(setPowerActiveProfile, powerActiveProfile_, QStringLiteral("power/activeProfile"),
         powerChanged(), const QString &)
SET_I(setPowerGpuLimitWatt, powerGpuLimitWatt_, QStringLiteral("power/gpuLimitWatt"), powerChanged())
SET_I(setPowerGpuPowerOriginal, powerGpuPowerOriginal_, QStringLiteral("power/gpuPowerOriginal"), powerChanged())
SETTER_B(setPowerPendingRestore, powerPendingRestore_, QStringLiteral("power/pendingRestore"), powerChanged())

SETTER_B(setSecurityShowOtherUsers, securityShowOtherUsers_, QStringLiteral("security/showOtherUsers"), securityChanged())
SET_I(setSecurityRefreshMinutes, securityRefreshMinutes_, QStringLiteral("security/refreshMinutes"), securityChanged())
SETTER_B(setPackagesShowFlatpak, packagesShowFlatpak_, QStringLiteral("packages/showFlatpak"), packagesChanged())
SET_I(setPackagesRefreshHours, packagesRefreshHours_, QStringLiteral("packages/refreshHours"), packagesChanged())
SETTER_B(setConnectionsHideLoopback, connectionsHideLoopback_, QStringLiteral("connections/hideLoopback"), connectionsChanged())
SET_I(setConnectionsRefreshSeconds, connectionsRefreshSeconds_, QStringLiteral("connections/refreshSeconds"), connectionsChanged())
SETTER_B(setDiagnosticsAutoRun, diagnosticsAutoRun_, QStringLiteral("diagnostics/autoRunOnStart"), diagnosticsChanged())
SET_I(setDiagnosticsLastRunEpoch, diagnosticsLastRunEpoch_, QStringLiteral("diagnostics/lastRunEpoch"), diagnosticsChanged())
SETTER_S(setDiskUsageScanRoot, diskUsageScanRoot_, QStringLiteral("diskusage/scanRoot"),
         diskUsageChanged(), const QString &)
SET_I(setDiskUsageMaxDepth, diskUsageMaxDepth_, QStringLiteral("diskusage/maxDepth"), diskUsageChanged())
SETTER_S(setGamesMangohudPreset, gamesMangohudPreset_, QStringLiteral("games/mangohudPreset"),
         gamesChanged(), const QString &)
SETTER_B(setGamesAutoDetectSteam, gamesAutoDetectSteam_, QStringLiteral("games/autoDetectSteam"), gamesChanged())
SETTER_B(setGamesMangohudLogging, gamesMangohudLogging_, QStringLiteral("games/mangohudLogging"), gamesChanged())
SETTER_S(setProfilesActive, profilesActive_, QStringLiteral("profiles/active"),
         profilesChanged(), const QString &)
SETTER_B(setProfilesAutoSwitchOnGame, profilesAutoSwitchOnGame_, QStringLiteral("profiles/autoSwitchOnGame"), profilesChanged())
SET_V(setLayoutDesktopWidgets, layoutDesktopWidgets_, QStringLiteral("layout/desktopWidgets"), layoutChanged())
SETTER_B(setLayoutEditMode, layoutEditMode_, QStringLiteral("layout/editMode"), layoutChanged())
SET_I(setLayoutSavedAt, layoutSavedAt_, QStringLiteral("layout/savedAt"), layoutChanged())
SETTER_B(setMiniMonitorEnabled, miniMonitorEnabled_, QStringLiteral("miniMonitor/enabled"), miniMonitorChanged())
SET_R(setMiniMonitorOpacity, miniMonitorOpacity_, QStringLiteral("miniMonitor/opacity"), miniMonitorChanged())
SETTER_S(setMiniMonitorPosition, miniMonitorPosition_, QStringLiteral("miniMonitor/position"),
         miniMonitorChanged(), const QString &)
SET_V(setMiniMonitorItems, miniMonitorItems_, QStringLiteral("miniMonitor/items"), miniMonitorChanged())
SETTER_B(setBackupEnabled, backupEnabled_, QStringLiteral("backup/enabled"), backupChanged())
SET_I(setBackupFrequencyHours, backupFrequencyHours_, QStringLiteral("backup/frequencyHours"), backupChanged())
SET_I(setBackupKeepCount, backupKeepCount_, QStringLiteral("backup/keepCount"), backupChanged())
SETTER_S(setBackupDir, backupDir_, QStringLiteral("backup/dir"), backupChanged(), const QString &)
SET_I(setBackupLastEpoch, backupLastEpoch_, QStringLiteral("backup/lastEpoch"), backupChanged())
SET_V(setShortcutOverrides, shortcutOverrides_, QStringLiteral("shortcuts/overrides"), shortcutsChanged())
