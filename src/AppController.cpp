#include "AppController.h"

#include "core/Parsers.h"
#include "core/SettingsController.h"
#include "core/SystemMonitor.h"

#include <QDir>
#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QMenu>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>

#include "core/Sysfs.h"
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QTranslator>
#include <QtGlobal>

AppController::AppController(QQmlApplicationEngine *engine, SystemMonitor *monitor,
                             SettingsController *settings, QObject *parent)
    : QObject(parent), engine_(engine), monitor_(monitor), settings_(settings) {}

AppController::~AppController() = default;

// The factor Qt actually applied at startup, so the UI can point out a pending
// restart instead of echoing the stored value back.
int AppController::uiScale() const {
    bool ok = false;
    const double applied = qgetenv("QT_SCALE_FACTOR").toDouble(&ok);
    return ok && applied > 0.0 ? qRound(applied * 100.0) : settings_->uiScale();
}

bool AppController::startMinimized() const { return settings_->startMinimized() || startHiddenOverride_; }

QVariantMap AppController::savedGeometry() {
    const QRect r = settings_->restoreGeometry(QRect());
    if (!r.isValid() || r.isEmpty()) return {};
    return {{QStringLiteral("x"), r.x()}, {QStringLiteral("y"), r.y()},
            {QStringLiteral("width"), r.width()}, {QStringLiteral("height"), r.height()}};
}

void AppController::restartApplication() {
    const QString exe = QCoreApplication::applicationFilePath();
    if (exe.isEmpty()) return;
    QProcess::startDetached(exe, QCoreApplication::arguments().mid(1), QDir::currentPath());
    quit();
}

// Debounced so dragging the window does not hammer QSettings on every pixel.
void AppController::watchGeometry() {
    if (geometryTimer_) return;
    geometryTimer_ = new QTimer(this);
    geometryTimer_->setSingleShot(true);
    geometryTimer_->setInterval(1200);
    connect(geometryTimer_, &QTimer::timeout, this, [this]() {
        if (window_) settings_->saveGeometry(window_->geometry());
    });
    connect(settings_, &SettingsController::behaviourChanged, this, [this]() {
        if (window_) settings_->saveGeometry(window_->geometry());
    });
}

QString AppController::appVersion() const {
    return QStringLiteral(MTM_VERSION);
}

void AppController::registerWindow(QQuickWindow *window) {
    if (window == window_) return;
    window_ = window;

    const QRect restored = settings_->restoreGeometry(QRect());
    if (restored.isValid() && !restored.isEmpty()) {
        window_->setGeometry(restored);
    }
    watchGeometry();
    connect(window_, &QQuickWindow::widthChanged, this, [this]() { geometryTimer_->start(); });
    connect(window_, &QQuickWindow::heightChanged, this, [this]() { geometryTimer_->start(); });
    connect(window_, &QQuickWindow::xChanged, this, [this]() { geometryTimer_->start(); });
    connect(window_, &QQuickWindow::yChanged, this, [this]() { geometryTimer_->start(); });
    setupTray();
    if (settings_->startMinimized()) {
        window_->hide();
        hiddenToTray_ = true;
        emit visibilityChanged();
    }
}

void AppController::setupTray() {
    if (tray_ || !QSystemTrayIcon::isSystemTrayAvailable()) return;
    tray_ = new QSystemTrayIcon(QIcon::fromTheme(QStringLiteral("utilities-system-monitor")), this);
    tray_->setToolTip(QStringLiteral("MrBrodacz Task Manager"));
    auto *menu = new QMenu();
    menu->addAction(QIcon::fromTheme(QStringLiteral("view-visible")), tr("Show / Hide"),
                    this, &AppController::toggleFromTray);
    menu->addSeparator();
    menu->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), tr("Quit"),
                    this, &AppController::quit);
    tray_->setContextMenu(menu);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick)
            toggleFromTray();
    });
    tray_->show();
}

bool AppController::aboutToClose() {
    if (!settings_->minimizeToTray() || !tray_) return false;
    window_->hide();
    hiddenToTray_ = true;
    emit visibilityChanged();
    return true;
}

void AppController::toggleFromTray() {
    if (!window_) return;
    if (window_->isVisible() && !hiddenToTray_) {
        window_->hide();
        hiddenToTray_ = true;
    } else {
        window_->show();
        window_->raise();
        window_->requestActivate();
        hiddenToTray_ = false;
    }
    emit visibilityChanged();
}

void AppController::quit() {
    if (tray_) tray_->hide();
    monitor_->stop();
    qApp->quit();
}

void AppController::applyLanguage() {
    // Rebuild the QML tree so every qsTr() binding re-evaluates.
    engine_->clearComponentCache();
    const auto old = engine_->rootObjects();
    if (sourceUrl_.isValid()) engine_->load(sourceUrl_);
    for (auto *obj : old) obj->deleteLater();
}

QString AppController::fmtBytes(qint64 bytes) const {
    return parsers::formatBytes(quint64(bytes), true, bytes >= (1 << 20) ? 1 : 0);
}

QString AppController::fmtRate(double bytesPerSec) const {
    return parsers::formatBytes(quint64(qMax(0.0, bytesPerSec)), true, 1) + QChar(0x00A0) + QStringLiteral("/s");
}

QString AppController::fmtDuration(qint64 seconds) const {
    if (seconds < 0) return QStringLiteral("—");
    const qint64 d = seconds / 86400, h = (seconds % 86400) / 3600, m = (seconds % 3600) / 60;
    if (d) return QStringLiteral("%1d %2h %3m").arg(d).arg(h).arg(m);
    if (h) return QStringLiteral("%1h %2m").arg(h).arg(m);
    return QStringLiteral("%1m %2s").arg(m).arg(seconds % 60);
}

QString AppController::fmtTemp(double celsius) const {
    if (celsius < 0) return QStringLiteral("—");
    if (settings_->temperatureUnit() == QLatin1String("f"))
        return QStringLiteral("%1 °F").arg(celsius * 9.0 / 5.0 + 32.0, 0, 'f', 1);
    return QStringLiteral("%1 °C").arg(celsius, 0, 'f', 1);
}

QString AppController::fmtNum(double v, int precision) const {
    if (std::isnan(v)) return QStringLiteral("—");
    return QLocale().toString(v, 'f', precision);
}

QString AppController::hostname() const { return QSysInfo::machineHostName(); }

QString AppController::prettyName() const {
    static QString cached;
    if (cached.isEmpty()) {
        QFile f(QStringLiteral("/etc/os-release"));
        if (f.open(QIODevice::ReadOnly)) {
            const auto keys = parsers::parseDesktopKeys(f.readAll(), {QStringLiteral("PRETTY_NAME")});
            cached = keys.value(QStringLiteral("PRETTY_NAME"), QSysInfo::productType());
        } else {
            cached = QSysInfo::productType();
        }
    }
    return cached;
}

QString AppController::dmiField(const QString &key) const {
    static const QRegularExpression safe(QStringLiteral("^[a-z_]+$"));
    if (!safe.match(key).hasMatch()) return {};
    return QString::fromUtf8(sysfs::read(QStringLiteral("/sys/class/dmi/id/") + key, 256).trimmed());
}

QString AppController::documentsPath() const {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QString AppController::copyToClipboard(const QString &text) const {
    auto *cb = QGuiApplication::clipboard();
    if (!cb) return tr("The clipboard is not available in this session.");
    cb->setText(text);
    return QString();
}

QString AppController::env(const QString &name) const {
    return qEnvironmentVariable(name.toUtf8().constData());
}

bool AppController::saveScreenshot(const QString &path) const {
    const QImage img = window_ ? window_->grabWindow() : QImage();
    const bool ok = !img.isNull() && img.save(path);
    qInfo("MTM_SHOT %s -> %s (%dx%d)", qPrintable(path), ok ? "saved" : "FAILED",
          img.width(), img.height());
    return ok;
}

QString AppController::cpuBrand() const {
    static QString cached;
    if (cached.isEmpty()) {
        for (const auto &l : sysfs::lines(sysfs::read(QStringLiteral("/proc/cpuinfo"), 32768))) {
            if (l.startsWith(QLatin1String("model name")))
                cached = l.section(QLatin1Char(':'), 2).trimmed();
        }
    }
    return cached;
}

// Native names come from the locale database, so a new catalog needs no UI change.
QString AppController::languageName(const QString &code) const {
    const QLocale loc(code);
    if (loc.language() == QLocale::C) return code.toUpper();
    return loc.nativeLanguageName();
}
