#pragma once

#include <QFileInfo>
#include <QObject>
#include <QSettings>
#include <QVariantMap>

// Persisted UI/behaviour settings (QSettings org MrBrodacz / TaskManager).
// Every value is written through immediately so a crash never loses config.
class SettingsController : public QObject {
    Q_OBJECT

    // --- appearance ---
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString accentColor READ accentColor WRITE setAccentColor NOTIFY accentChanged)
    Q_PROPERTY(bool sidebarCollapsed READ sidebarCollapsed WRITE setSidebarCollapsed NOTIFY sidebarChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled WRITE setAnimationsEnabled NOTIFY animationsChanged)
    Q_PROPERTY(int uiScale READ uiScale WRITE setUiScale NOTIFY uiScaleChanged)

    // --- monitoring ---
    Q_PROPERTY(int refreshMs READ refreshMs WRITE setRefreshMs NOTIFY refreshMsChanged)
    Q_PROPERTY(int historySeconds READ historySeconds WRITE setHistorySeconds NOTIFY historySecondsChanged)
    Q_PROPERTY(QString temperatureUnit READ temperatureUnit WRITE setTemperatureUnit NOTIFY temperatureUnitChanged)
    Q_PROPERTY(bool lowResourceMode READ lowResourceMode WRITE setLowResourceMode NOTIFY lowResourceChanged)
    Q_PROPERTY(bool persistHistory READ persistHistory WRITE setPersistHistory NOTIFY persistHistoryChanged)
    Q_PROPERTY(QVariantMap chartColors READ chartColors NOTIFY chartColorsChanged)

    // --- notifications ---
    Q_PROPERTY(bool notifyCpuTemp READ notifyCpuTemp WRITE setNotifyCpuTemp NOTIFY notifyChanged)
    Q_PROPERTY(int cpuTempThreshold READ cpuTempThreshold WRITE setCpuTempThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyGpuTemp READ notifyGpuTemp WRITE setNotifyGpuTemp NOTIFY notifyChanged)
    Q_PROPERTY(int gpuTempThreshold READ gpuTempThreshold WRITE setGpuTempThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyCpuUsage READ notifyCpuUsage WRITE setNotifyCpuUsage NOTIFY notifyChanged)
    Q_PROPERTY(int cpuUsageThreshold READ cpuUsageThreshold WRITE setCpuUsageThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyGpuUsage READ notifyGpuUsage WRITE setNotifyGpuUsage NOTIFY notifyChanged)
    Q_PROPERTY(int gpuUsageThreshold READ gpuUsageThreshold WRITE setGpuUsageThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyRamUsage READ notifyRamUsage WRITE setNotifyRamUsage NOTIFY notifyChanged)
    Q_PROPERTY(int ramUsageThreshold READ ramUsageThreshold WRITE setRamUsageThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyVramUsage READ notifyVramUsage WRITE setNotifyVramUsage NOTIFY notifyChanged)
    Q_PROPERTY(int vramUsageThreshold READ vramUsageThreshold WRITE setVramUsageThreshold NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyDiskSpace READ notifyDiskSpace WRITE setNotifyDiskSpace NOTIFY notifyChanged)
    Q_PROPERTY(int diskFreeThreshold READ diskFreeThreshold WRITE setDiskFreeThreshold NOTIFY notifyChanged)
    Q_PROPERTY(int notifyCooldownSec READ notifyCooldownSec WRITE setNotifyCooldownSec NOTIFY notifyChanged)

    // --- application behaviour ---
    Q_PROPERTY(bool minimizeToTray READ minimizeToTray WRITE setMinimizeToTray NOTIFY trayChanged)
    Q_PROPERTY(bool startOnLogin READ startOnLogin WRITE setStartOnLogin NOTIFY startOnLoginChanged)
    Q_PROPERTY(bool rememberLastPage READ rememberLastPage WRITE setRememberLastPage NOTIFY behaviourChanged)
    Q_PROPERTY(bool rememberGeometry READ rememberGeometry WRITE setRememberGeometry NOTIFY behaviourChanged)
    Q_PROPERTY(bool startMinimized READ startMinimized WRITE setStartMinimized NOTIFY behaviourChanged)
    Q_PROPERTY(int lastPage READ lastPage WRITE setLastPage NOTIFY lastPageChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)

    // --- expansion keys (docs/EXPANSION_PLAN.md §5.8) -----------------------
    // Defaults only in this stage; the Zaawansowane editor UI is owned by a
    // later stage. Every key still round-trips through QSettings so the store
    // and future pages read a single source of truth.
    Q_PROPERTY(bool historyEnabled READ historyEnabled WRITE setHistoryEnabled NOTIFY historyChanged)
    Q_PROPERTY(int historyRetentionHours READ historyRetentionHours WRITE setHistoryRetentionHours NOTIFY historyChanged)
    Q_PROPERTY(int historySampleSeconds READ historySampleSeconds WRITE setHistorySampleSeconds NOTIFY historyChanged)
    Q_PROPERTY(int historyMaxMb READ historyMaxMb WRITE setHistoryMaxMb NOTIFY historyChanged)
    Q_PROPERTY(QString historyExportDir READ historyExportDir WRITE setHistoryExportDir NOTIFY historyChanged)

    Q_PROPERTY(bool powerProfileEnabled READ powerProfileEnabled WRITE setPowerProfileEnabled NOTIFY powerChanged)
    Q_PROPERTY(bool powerGpuLimitEnabled READ powerGpuLimitEnabled WRITE setPowerGpuLimitEnabled NOTIFY powerChanged)
    Q_PROPERTY(QString powerActiveProfile READ powerActiveProfile WRITE setPowerActiveProfile NOTIFY powerChanged)
    Q_PROPERTY(int powerGpuLimitWatt READ powerGpuLimitWatt WRITE setPowerGpuLimitWatt NOTIFY powerChanged)
    Q_PROPERTY(int powerGpuPowerOriginal READ powerGpuPowerOriginal WRITE setPowerGpuPowerOriginal NOTIFY powerChanged)
    Q_PROPERTY(bool powerPendingRestore READ powerPendingRestore WRITE setPowerPendingRestore NOTIFY powerChanged)

    Q_PROPERTY(bool securityShowOtherUsers READ securityShowOtherUsers WRITE setSecurityShowOtherUsers NOTIFY securityChanged)
    Q_PROPERTY(int securityRefreshMinutes READ securityRefreshMinutes WRITE setSecurityRefreshMinutes NOTIFY securityChanged)
    Q_PROPERTY(bool packagesShowFlatpak READ packagesShowFlatpak WRITE setPackagesShowFlatpak NOTIFY packagesChanged)
    Q_PROPERTY(int packagesRefreshHours READ packagesRefreshHours WRITE setPackagesRefreshHours NOTIFY packagesChanged)
    Q_PROPERTY(bool connectionsHideLoopback READ connectionsHideLoopback WRITE setConnectionsHideLoopback NOTIFY connectionsChanged)
    Q_PROPERTY(int connectionsRefreshSeconds READ connectionsRefreshSeconds WRITE setConnectionsRefreshSeconds NOTIFY connectionsChanged)
    Q_PROPERTY(bool diagnosticsAutoRun READ diagnosticsAutoRun WRITE setDiagnosticsAutoRun NOTIFY diagnosticsChanged)
    Q_PROPERTY(int diagnosticsLastRunEpoch READ diagnosticsLastRunEpoch WRITE setDiagnosticsLastRunEpoch NOTIFY diagnosticsChanged)
    Q_PROPERTY(QString diskUsageScanRoot READ diskUsageScanRoot WRITE setDiskUsageScanRoot NOTIFY diskUsageChanged)
    Q_PROPERTY(int diskUsageMaxDepth READ diskUsageMaxDepth WRITE setDiskUsageMaxDepth NOTIFY diskUsageChanged)
    Q_PROPERTY(QString gamesMangohudPreset READ gamesMangohudPreset WRITE setGamesMangohudPreset NOTIFY gamesChanged)
    Q_PROPERTY(bool gamesAutoDetectSteam READ gamesAutoDetectSteam WRITE setGamesAutoDetectSteam NOTIFY gamesChanged)
    Q_PROPERTY(bool gamesMangohudLogging READ gamesMangohudLogging WRITE setGamesMangohudLogging NOTIFY gamesChanged)
    Q_PROPERTY(QString profilesActive READ profilesActive WRITE setProfilesActive NOTIFY profilesChanged)
    Q_PROPERTY(bool profilesAutoSwitchOnGame READ profilesAutoSwitchOnGame WRITE setProfilesAutoSwitchOnGame NOTIFY profilesChanged)
    Q_PROPERTY(QVariant layoutDesktopWidgets READ layoutDesktopWidgets WRITE setLayoutDesktopWidgets NOTIFY layoutChanged)
    Q_PROPERTY(bool layoutEditMode READ layoutEditMode WRITE setLayoutEditMode NOTIFY layoutChanged)
    Q_PROPERTY(int layoutSavedAt READ layoutSavedAt WRITE setLayoutSavedAt NOTIFY layoutChanged)
    Q_PROPERTY(bool miniMonitorEnabled READ miniMonitorEnabled WRITE setMiniMonitorEnabled NOTIFY miniMonitorChanged)
    Q_PROPERTY(qreal miniMonitorOpacity READ miniMonitorOpacity WRITE setMiniMonitorOpacity NOTIFY miniMonitorChanged)
    Q_PROPERTY(QString miniMonitorPosition READ miniMonitorPosition WRITE setMiniMonitorPosition NOTIFY miniMonitorChanged)
    Q_PROPERTY(QVariant miniMonitorItems READ miniMonitorItems WRITE setMiniMonitorItems NOTIFY miniMonitorChanged)
    Q_PROPERTY(bool backupEnabled READ backupEnabled WRITE setBackupEnabled NOTIFY backupChanged)
    Q_PROPERTY(int backupFrequencyHours READ backupFrequencyHours WRITE setBackupFrequencyHours NOTIFY backupChanged)
    Q_PROPERTY(int backupKeepCount READ backupKeepCount WRITE setBackupKeepCount NOTIFY backupChanged)
    Q_PROPERTY(QString backupDir READ backupDir WRITE setBackupDir NOTIFY backupChanged)
    Q_PROPERTY(int backupLastEpoch READ backupLastEpoch WRITE setBackupLastEpoch NOTIFY backupChanged)
    Q_PROPERTY(QVariant shortcutOverrides READ shortcutOverrides WRITE setShortcutOverrides NOTIFY shortcutsChanged)

public:
    explicit SettingsController(QObject *parent = nullptr);

    QString theme() const { return theme_; }
    QString accentColor() const { return accent_; }
    bool sidebarCollapsed() const { return sidebarCollapsed_; }
    bool animationsEnabled() const { return animations_; }
    int uiScale() const { return uiScale_; }

    int refreshMs() const { return refreshMs_; }
    int historySeconds() const { return historySeconds_; }
    QString temperatureUnit() const { return tempUnit_; }
    bool lowResourceMode() const { return lowResource_; }
    bool persistHistory() const { return persistHistory_; }
    QVariantMap chartColors() const { return colors_; }

    bool notifyCpuTemp() const { return notifyCpuTemp_; }
    int cpuTempThreshold() const { return cpuTempThreshold_; }
    bool notifyGpuTemp() const { return notifyGpuTemp_; }
    int gpuTempThreshold() const { return gpuTempThreshold_; }
    bool notifyCpuUsage() const { return notifyCpuUsage_; }
    int cpuUsageThreshold() const { return cpuUsageThreshold_; }
    bool notifyGpuUsage() const { return notifyGpuUsage_; }
    int gpuUsageThreshold() const { return gpuUsageThreshold_; }
    bool notifyRamUsage() const { return notifyRamUsage_; }
    int ramUsageThreshold() const { return ramUsageThreshold_; }
    bool notifyVramUsage() const { return notifyVramUsage_; }
    int vramUsageThreshold() const { return vramUsageThreshold_; }
    bool notifyDiskSpace() const { return notifyDiskSpace_; }
    int diskFreeThreshold() const { return diskFreeThreshold_; }
    int notifyCooldownSec() const { return notifyCooldown_; }

    bool minimizeToTray() const { return minimizeToTray_; }
    bool startOnLogin() const;
    bool rememberLastPage() const { return rememberLastPage_; }
    bool rememberGeometry() const { return rememberGeometry_; }
    bool startMinimized() const { return startMinimized_; }
    int lastPage() const { return lastPage_; }
    QString language() const { return language_; }

    // --- expansion key getters (§5.8) ---
    bool historyEnabled() const { return historyEnabled_; }
    int historyRetentionHours() const { return historyRetentionHours_; }
    int historySampleSeconds() const { return historySampleSeconds_; }
    int historyMaxMb() const { return historyMaxMb_; }
    QString historyExportDir() const { return historyExportDir_; }
    bool powerProfileEnabled() const { return powerProfileEnabled_; }
    bool powerGpuLimitEnabled() const { return powerGpuLimitEnabled_; }
    QString powerActiveProfile() const { return powerActiveProfile_; }
    int powerGpuLimitWatt() const { return powerGpuLimitWatt_; }
    int powerGpuPowerOriginal() const { return powerGpuPowerOriginal_; }
    bool powerPendingRestore() const { return powerPendingRestore_; }
    bool securityShowOtherUsers() const { return securityShowOtherUsers_; }
    int securityRefreshMinutes() const { return securityRefreshMinutes_; }
    bool packagesShowFlatpak() const { return packagesShowFlatpak_; }
    int packagesRefreshHours() const { return packagesRefreshHours_; }
    bool connectionsHideLoopback() const { return connectionsHideLoopback_; }
    int connectionsRefreshSeconds() const { return connectionsRefreshSeconds_; }
    bool diagnosticsAutoRun() const { return diagnosticsAutoRun_; }
    int diagnosticsLastRunEpoch() const { return diagnosticsLastRunEpoch_; }
    QString diskUsageScanRoot() const { return diskUsageScanRoot_; }
    int diskUsageMaxDepth() const { return diskUsageMaxDepth_; }
    QString gamesMangohudPreset() const { return gamesMangohudPreset_; }
    bool gamesAutoDetectSteam() const { return gamesAutoDetectSteam_; }
    bool gamesMangohudLogging() const { return gamesMangohudLogging_; }
    QString profilesActive() const { return profilesActive_; }
    bool profilesAutoSwitchOnGame() const { return profilesAutoSwitchOnGame_; }
    QVariant layoutDesktopWidgets() const { return layoutDesktopWidgets_; }
    bool layoutEditMode() const { return layoutEditMode_; }
    int layoutSavedAt() const { return layoutSavedAt_; }
    bool miniMonitorEnabled() const { return miniMonitorEnabled_; }
    qreal miniMonitorOpacity() const { return miniMonitorOpacity_; }
    QString miniMonitorPosition() const { return miniMonitorPosition_; }
    QVariant miniMonitorItems() const { return miniMonitorItems_; }
    bool backupEnabled() const { return backupEnabled_; }
    int backupFrequencyHours() const { return backupFrequencyHours_; }
    int backupKeepCount() const { return backupKeepCount_; }
    QString backupDir() const { return backupDir_; }
    int backupLastEpoch() const { return backupLastEpoch_; }
    QVariant shortcutOverrides() const { return shortcutOverrides_; }

    Q_INVOKABLE QString chartColor(const QString &key) const;
    QVariantMap historySnapshot() const;
    void storeHistorySnapshot(const QVariantMap &snap);
    Q_INVOKABLE void resetToDefaults();

    // window geometry (stored but not a live UI property)
    void saveGeometry(const QRect &r);
    QRect restoreGeometry(const QRect &fallback) const;

public slots:
    void setTheme(const QString &v);
    void setAccentColor(const QString &v);
    void setSidebarCollapsed(bool v);
    void setAnimationsEnabled(bool v);
    void setUiScale(int v);

    void setRefreshMs(int v);
    void setHistorySeconds(int v);
    void setTemperatureUnit(const QString &v);
    void setLowResourceMode(bool v);
    void setPersistHistory(bool v);
    void setChartColor(const QString &key, const QString &value);

    void setNotifyCpuTemp(bool v);
    void setCpuTempThreshold(int v);
    void setNotifyGpuTemp(bool v);
    void setGpuTempThreshold(int v);
    void setNotifyCpuUsage(bool v);
    void setCpuUsageThreshold(int v);
    void setNotifyGpuUsage(bool v);
    void setGpuUsageThreshold(int v);
    void setNotifyRamUsage(bool v);
    void setRamUsageThreshold(int v);
    void setNotifyVramUsage(bool v);
    void setVramUsageThreshold(int v);
    void setNotifyDiskSpace(bool v);
    void setDiskFreeThreshold(int v);
    void setNotifyCooldownSec(int v);

    void setMinimizeToTray(bool v);
    void setStartOnLogin(bool v);
    void setRememberLastPage(bool v);
    void setRememberGeometry(bool v);
    void setStartMinimized(bool v);
    void setLastPage(int v);
    void setLanguage(const QString &v);

    // --- expansion key setters (§5.8) ---
    void setHistoryEnabled(bool v);
    void setHistoryRetentionHours(int v);
    void setHistorySampleSeconds(int v);
    void setHistoryMaxMb(int v);
    void setHistoryExportDir(const QString &v);
    void setPowerProfileEnabled(bool v);
    void setPowerGpuLimitEnabled(bool v);
    void setPowerActiveProfile(const QString &v);
    void setPowerGpuLimitWatt(int v);
    void setPowerGpuPowerOriginal(int v);
    void setPowerPendingRestore(bool v);
    void setSecurityShowOtherUsers(bool v);
    void setSecurityRefreshMinutes(int v);
    void setPackagesShowFlatpak(bool v);
    void setPackagesRefreshHours(int v);
    void setConnectionsHideLoopback(bool v);
    void setConnectionsRefreshSeconds(int v);
    void setDiagnosticsAutoRun(bool v);
    void setDiagnosticsLastRunEpoch(int v);
    void setDiskUsageScanRoot(const QString &v);
    void setDiskUsageMaxDepth(int v);
    void setGamesMangohudPreset(const QString &v);
    void setGamesAutoDetectSteam(bool v);
    void setGamesMangohudLogging(bool v);
    void setProfilesActive(const QString &v);
    void setProfilesAutoSwitchOnGame(bool v);
    void setLayoutDesktopWidgets(const QVariant &v);
    void setLayoutEditMode(bool v);
    void setLayoutSavedAt(int v);
    void setMiniMonitorEnabled(bool v);
    void setMiniMonitorOpacity(qreal v);
    void setMiniMonitorPosition(const QString &v);
    void setMiniMonitorItems(const QVariant &v);
    void setBackupEnabled(bool v);
    void setBackupFrequencyHours(int v);
    void setBackupKeepCount(int v);
    void setBackupDir(const QString &v);
    void setBackupLastEpoch(int v);
    void setShortcutOverrides(const QVariant &v);

signals:
    void themeChanged();
    void accentChanged();
    void sidebarChanged();
    void animationsChanged();
    void uiScaleChanged();
    void refreshMsChanged();
    void historySecondsChanged();
    void temperatureUnitChanged();
    void lowResourceChanged();
    void persistHistoryChanged();
    void chartColorsChanged();
    void notifyChanged();
    void trayChanged();
    void startOnLoginChanged();
    void behaviourChanged();
    void lastPageChanged();
    void languageChanged();

    // --- expansion key signals (§5.8) ---
    void historyChanged();
    void powerChanged();
    void securityChanged();
    void packagesChanged();
    void connectionsChanged();
    void diagnosticsChanged();
    void diskUsageChanged();
    void gamesChanged();
    void profilesChanged();
    void layoutChanged();
    void miniMonitorChanged();
    void backupChanged();
    void shortcutsChanged();

private:
    void load();

    QSettings settings_;
    QString theme_, accent_, tempUnit_, language_;
    QVariantMap colors_;
    int uiScale_ = 100, refreshMs_ = 1000, historySeconds_ = 60;
    int cpuTempThreshold_ = 85, gpuTempThreshold_ = 83;
    int cpuUsageThreshold_ = 90, gpuUsageThreshold_ = 90;
    int ramUsageThreshold_ = 90, vramUsageThreshold_ = 90, diskFreeThreshold_ = 10;
    int notifyCooldown_ = 120, lastPage_ = 0;
    bool sidebarCollapsed_ = false, animations_ = true, lowResource_ = false;
    bool persistHistory_ = true;
    bool notifyCpuTemp_ = true, notifyGpuTemp_ = true;
    bool notifyCpuUsage_ = false, notifyGpuUsage_ = false;
    bool notifyRamUsage_ = false, notifyVramUsage_ = false, notifyDiskSpace_ = true;
    bool minimizeToTray_ = true;
    bool rememberLastPage_ = true, rememberGeometry_ = true, startMinimized_ = false;

    // --- expansion key members (§5.8) ---
    bool historyEnabled_ = true;
    int historyRetentionHours_ = 24;
    int historySampleSeconds_ = 5;
    int historyMaxMb_ = 200;
    QString historyExportDir_;
    bool powerProfileEnabled_ = false, powerGpuLimitEnabled_ = false, powerPendingRestore_ = false;
    QString powerActiveProfile_;
    int powerGpuLimitWatt_ = 0, powerGpuPowerOriginal_ = 0;
    bool securityShowOtherUsers_ = false;
    int securityRefreshMinutes_ = 60;
    bool packagesShowFlatpak_ = true;
    int packagesRefreshHours_ = 10;
    bool connectionsHideLoopback_ = true;
    int connectionsRefreshSeconds_ = 3;
    bool diagnosticsAutoRun_ = false;
    int diagnosticsLastRunEpoch_ = 0;
    QString diskUsageScanRoot_;
    int diskUsageMaxDepth_ = 0;
    QString gamesMangohudPreset_;
    bool gamesAutoDetectSteam_ = true, gamesMangohudLogging_ = false;
    QString profilesActive_;
    bool profilesAutoSwitchOnGame_ = false;
    QVariant layoutDesktopWidgets_;
    bool layoutEditMode_ = false;
    int layoutSavedAt_ = 0;
    bool miniMonitorEnabled_ = false;
    qreal miniMonitorOpacity_ = 0.95;
    QString miniMonitorPosition_;
    QVariant miniMonitorItems_;
    bool backupEnabled_ = false;
    int backupFrequencyHours_ = 24, backupKeepCount_ = 10, backupLastEpoch_ = 0;
    QString backupDir_;
    QVariant shortcutOverrides_;
};
