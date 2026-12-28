#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>

class QQmlApplicationEngine;
class QQuickWindow;
class QSystemTrayIcon;
class SettingsController;
class SystemMonitor;

// Application-level glue: tray icon, language switching (UI reload), and
// formatting helpers shared with QML so strings are never hand-rolled twice.
class QTimer;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool minimizedToTray READ minimizedToTray NOTIFY visibilityChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(QStringList languages READ languages CONSTANT)
    Q_PROPERTY(int uiScale READ uiScale NOTIFY uiScaleChanged)

public:
    AppController(QQmlApplicationEngine *engine, SystemMonitor *monitor,
                  SettingsController *settings, QObject *parent = nullptr);
    ~AppController() override;

    bool minimizedToTray() const { return hiddenToTray_; }
    QString appVersion() const;
    int uiScale() const;
    QStringList languages() const { return languages_; }
    void setLanguages(const QStringList &codes) { languages_ = codes; }

public slots:
    void registerWindow(QQuickWindow *window);
    void setSourceUrl(const QUrl &url) { sourceUrl_ = url; }
    Q_INVOKABLE void quit();
    Q_INVOKABLE bool aboutToClose();       // returns true → hide to tray instead
    Q_INVOKABLE void toggleFromTray();
    Q_INVOKABLE void applyLanguage();      // reloads the QML UI with new catalog
    Q_INVOKABLE QVariantMap savedGeometry();
    Q_INVOKABLE bool startMinimized() const;
    void setStartHidden(bool v) { startHiddenOverride_ = v; }
    Q_INVOKABLE void restartApplication();  // relaunches so UI scale takes effect

    // formatting helpers (locale aware)
    Q_INVOKABLE QString fmtBytes(qint64 bytes) const;
    Q_INVOKABLE QString fmtRate(double bytesPerSec) const;
    Q_INVOKABLE QString fmtDuration(qint64 seconds) const;
    Q_INVOKABLE QString fmtTemp(double celsius) const;
    Q_INVOKABLE QString fmtNum(double v, int precision) const;
    Q_INVOKABLE QString hostname() const;
    Q_INVOKABLE QString prettyName() const;
    Q_INVOKABLE QString dmiField(const QString &key) const; // board_name, product_name… (may be root-only)
    Q_INVOKABLE QString documentsPath() const;              // localized ~/Documents or home
    Q_INVOKABLE QString copyToClipboard(const QString &text) const; // "" on success
    Q_INVOKABLE QString env(const QString &name) const; // for dev/test flags only
    Q_INVOKABLE bool saveScreenshot(const QString &path) const; // dev/test aid
    Q_INVOKABLE QString cpuBrand() const;                   // /proc/cpuinfo vendor/model string
    Q_INVOKABLE QString languageName(const QString &code) const; // native name of a UI language

signals:
    void visibilityChanged();
    void uiScaleChanged();

private:
    void setupTray();
    void watchGeometry();

    QQmlApplicationEngine *engine_;
    SystemMonitor *monitor_;
    SettingsController *settings_;
    QQuickWindow *window_ = nullptr;
    QSystemTrayIcon *tray_ = nullptr;
    QUrl sourceUrl_;
    bool hiddenToTray_ = false;
    QTimer *geometryTimer_ = nullptr;
    bool startHiddenOverride_ = false;
    QStringList languages_;   // UI language codes with a compiled catalog (plus "en")
};
