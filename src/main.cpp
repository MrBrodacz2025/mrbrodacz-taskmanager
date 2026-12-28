#include "AppController.h"
#include "core/AutostartModel.h"
#include "core/JournalModel.h"
#include "core/Notifier.h"
#include "core/ServiceModel.h"
#include "core/SettingsController.h"
#include "core/SystemMonitor.h"
#include "core/HistoryStore.h"
#include "core/GameSuiteModel.h"
#include "core/PackageModel.h"
#include "core/SecurityModel.h"
#include "core/PowerProfileModel.h"
#include "core/PolkitRunner.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QLocale>
#include <QPalette>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QStyleHints>
#include <QStyle>
#include <QTimer>
#include <QTranslator>

// Default-styled controls (combo boxes, spin boxes, menus, tooltips) inherit
// the application palette; without this they render light inside the dark UI.
static void applyAppPalette(QApplication &app, bool dark, const QColor &accent) {
    if (!dark) { app.setPalette(QPalette()); return; }
    QPalette p;
    const QColor win(QStringLiteral("#181C23")), base(QStringLiteral("#11141A")),
               alt(QStringLiteral("#1F242D")), text(QStringLiteral("#F1F4F8")),
               dim(QStringLiteral("#9298A3"));
    p.setColor(QPalette::Window, win);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, alt);
    p.setColor(QPalette::ToolTipBase, alt);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, win);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, QColor(QStringLiteral("#FF5A5A")));
    p.setColor(QPalette::Link, accent);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, dim);
    p.setColor(QPalette::Disabled, QPalette::Text, dim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, dim);
    app.setPalette(p);
}

// UI scale is baked into QT_SCALE_FACTOR before Qt reads it, so a change needs
// one restart — the Settings page offers "Restart now" for that.
static int storedUiScale() {
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty()) base = qEnvironmentVariable("HOME") + QStringLiteral("/.config");
    QSettings ini(base + QStringLiteral("/MrBrodacz/TaskManager.ini"), QSettings::IniFormat);
    return qBound(75, ini.value(QStringLiteral("uiScale"), 100).toInt(), 200);
}

int main(int argc, char *argv[]) {
    bool startHidden = false;
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], "--tray") == 0) startHidden = true;
    const int scale = storedUiScale();
    if (scale != 100) qputenv("QT_SCALE_FACTOR", QByteArray::number(scale / 100.0, 'f', 3));

    QApplication app(argc, argv);
    // The app carries its own theme (dark/light/system toggle) independent of the
    // desktop style, so the neutral Basic style + the palette below is used for
    // all Controls; the org.kde.desktop style would follow the system scheme and
    // render light combos/dialogs inside the dark UI.
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QCoreApplication::setOrganizationName(QStringLiteral("MrBrodacz"));
    QCoreApplication::setApplicationName(QStringLiteral("TaskManager"));
    QCoreApplication::setApplicationVersion(QStringLiteral(MTM_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("com.mrbrodacz.TaskManager"));

    auto *settings = new SettingsController(&app);

    auto themeDark = [settings, &app] {
        const QString mode = settings->theme();
        if (mode == QLatin1String("dark")) return true;
        if (mode == QLatin1String("light")) return false;
        return app.styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    };
    applyAppPalette(app, themeDark(), QColor(settings->accentColor()));
    QObject::connect(settings, &SettingsController::themeChanged, &app,
                     [&app, themeDark, settings] { applyAppPalette(app, themeDark(), QColor(settings->accentColor())); });
    QObject::connect(settings, &SettingsController::accentChanged, &app,
                     [&app, themeDark, settings] { applyAppPalette(app, themeDark(), QColor(settings->accentColor())); });

    // --- translations (built only when qt6-linguist was present) -------------
    // Catalogs are discovered, never listed: dropping i18n/mrbrodacz-taskmanager_xx.ts
    // into the tree is enough for the language to appear in Settings. English is the
    // source language, so it needs no catalog and a missing one can never fail startup.
    static const QStringList catalogDirs = {
        QStringLiteral(":/i18n"),
        QStringLiteral(":/qt/translations"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/i18n"),
        QStringLiteral("/usr/share/mrbrodacz-taskmanager/i18n"),
    };
    static const QString catalogBase = QStringLiteral("mrbrodacz-taskmanager_");

    QStringList available;
    for (const auto &dir : catalogDirs) {
        QDirIterator it(dir, {catalogBase + QStringLiteral("??.qm")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString code = it.next().right(5).chopped(3); // "…_pl.qm" → "pl"
            if (!available.contains(code)) available.append(code);
        }
    }
    QStringList languages;
    languages << QStringLiteral("en") << available;
    languages.removeDuplicates();
    languages.sort();

    auto *translator = new QTranslator(&app);
    auto loadCatalog = [translator](const QString &code) {
        if (code == QLatin1String("en")) return false;
        const QString file = catalogBase + code + QStringLiteral(".qm");
        for (const auto &dir : catalogDirs)
            if (translator->load(QDir(dir).filePath(file))) return true;
        return false;
    };
    auto resolveLanguage = [languages](const QString &wanted) {
        if (wanted != QLatin1String("system")) return wanted;
        const QString sys = QLocale::system().name().left(2).toLower();
        return languages.contains(sys) ? sys : QStringLiteral("en");
    };

    const QString startupLang = resolveLanguage(settings->language());
    if (loadCatalog(startupLang))
        app.installTranslator(translator);
    else if (startupLang != QLatin1String("en"))
        qInfo("No catalog for \"%s\" — UI stays English", qPrintable(startupLang));

    auto *monitor = new SystemMonitor(&app);
    // Low-resource mode never samples faster than once every 2 s.
    const int effRefresh = settings->lowResourceMode()
        ? qMax(settings->refreshMs(), 2000) : settings->refreshMs();
    monitor->setRefreshMs(effRefresh);
    monitor->setHistorySeconds(settings->historySeconds());
    if (settings->persistHistory()) monitor->seedHistory(settings->historySnapshot());
    // Long-history SQLite store (§5.6/§5.8), additive to the live ring above.
    monitor->configureHistory(settings->historyEnabled(), settings->historySampleSeconds(),
                              settings->historyRetentionHours(), settings->historyMaxMb());
    auto *notifier = new Notifier(monitor, settings, &app);

    auto *autostart = new AutostartModel(&app);
    auto *services = new ServiceModel(&app);
    auto *journal = new JournalModel(&app);
    // Stage-2 section models (§5.1/§5.2). None are on the ticked collector path:
    // they run their own QtConcurrent/D-Bus work and refresh on demand, so the
    // monitor cadence is untouched. PolkitRunner backs the privileged GPU power
    // limit write (§5.7); it is owned by the app and shared, never duplicated.
    auto *polkit = new PolkitRunner(&app);
    monitor->gpu()->setPolkit(polkit);
    auto *gameSuite = new GameSuiteModel(&app);
    auto *packages = new PackageModel(&app);
    auto *security = new SecurityModel(&app);
    auto *powerProfile = new PowerProfileModel(&app);

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QApplication::quit);
    auto *controller = new AppController(&engine, monitor, settings, &app);
    controller->setLanguages(languages);
    engine.rootContext()->setContextProperty(QStringLiteral("App"), controller);
    engine.rootContext()->setContextProperty(QStringLiteral("Settings"), settings);
    engine.rootContext()->setContextProperty(QStringLiteral("Monitor"), monitor);
    engine.rootContext()->setContextProperty(QStringLiteral("Autostart"), autostart);
    engine.rootContext()->setContextProperty(QStringLiteral("Services"), services);
    engine.rootContext()->setContextProperty(QStringLiteral("Journal"), journal);
    engine.rootContext()->setContextProperty(QStringLiteral("Alerts"), notifier);
    engine.rootContext()->setContextProperty(QStringLiteral("History"), monitor->history());
    engine.rootContext()->setContextProperty(QStringLiteral("Polkit"), polkit);
    engine.rootContext()->setContextProperty(QStringLiteral("GameSuite"), gameSuite);
    engine.rootContext()->setContextProperty(QStringLiteral("Packages"), packages);
    engine.rootContext()->setContextProperty(QStringLiteral("Security"), security);
    engine.rootContext()->setContextProperty(QStringLiteral("Power"), powerProfile);

    QObject::connect(settings, &SettingsController::refreshMsChanged, monitor,
                     [monitor, settings] {
        monitor->setRefreshMs(settings->lowResourceMode()
                                  ? qMax(settings->refreshMs(), 2000) : settings->refreshMs());
    });
    QObject::connect(settings, &SettingsController::lowResourceChanged, monitor,
                     [monitor, settings] {
        monitor->setRefreshMs(settings->lowResourceMode()
                                  ? qMax(settings->refreshMs(), 2000) : settings->refreshMs());
    });
    QObject::connect(settings, &SettingsController::historySecondsChanged, monitor,
                     [monitor, settings] { monitor->setHistorySeconds(settings->historySeconds()); });
    QObject::connect(settings, &SettingsController::historyChanged, monitor,
                     [monitor, settings] {
        monitor->configureHistory(settings->historyEnabled(), settings->historySampleSeconds(),
                                  settings->historyRetentionHours(), settings->historyMaxMb());
    });
    QObject::connect(settings, &SettingsController::languageChanged, controller,
                     [controller, settings, &app, translator, loadCatalog, resolveLanguage]() {
        // switching language: swap catalog then rebuild the QML tree
        app.removeTranslator(translator);
        if (loadCatalog(resolveLanguage(settings->language())))
            app.installTranslator(translator);
        controller->applyLanguage();
    });

    // Resolve the compiled QML entry point (resource layout depends on Qt version).
    static const QStringList qmlPaths = {
        QStringLiteral("qrc:/qt/qml/org/mrbrodacz/taskmanager/Main.qml"),
        QStringLiteral("qrc:/qt/qml/org/mrbrodacz/taskmanager/src/qml/Main.qml"),
    };
    QUrl sourceUrl;
    QObject *root = nullptr;
    QString loadError;
    for (const auto &p : qmlPaths) {
        QQmlComponent comp(&engine);
        comp.loadUrl(QUrl(p));
        if (comp.isError()) { loadError = comp.errorString(); continue; }
        root = comp.create();
        if (root) { sourceUrl = QUrl(p); break; }
    }
    if (!root) {
        qWarning("Failed to load QML main component: %s", qUtf8Printable(loadError));
        return -1;
    }
    controller->setSourceUrl(sourceUrl);
    if (auto *win = qobject_cast<QQuickWindow *>(root))
        controller->registerWindow(win);

    controller->setStartHidden(startHidden);
    monitor->start();
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [settings, monitor] {
        if (settings->persistHistory()) settings->storeHistorySnapshot(monitor->historySnapshot());
    });
    // Kirigami re-applies the system color scheme during QML init; assert the
    // app palette once more right before the event loop starts and again on the
    // first idle pass (the color-scheme load is asynchronous).
    applyAppPalette(app, themeDark(), QColor(settings->accentColor()));
    QTimer::singleShot(0, &app, [&app, themeDark, settings] {
        applyAppPalette(app, themeDark(), QColor(settings->accentColor()));
    });
    return app.exec();
}
