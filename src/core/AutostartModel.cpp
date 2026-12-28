#include "AutostartModel.h"
#include "DBusRows.h"
#include "Parsers.h"
#include "Sysfs.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QIcon>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>

#include <algorithm>
#include <memory>

static const QStringList wantedKeys = {
    QStringLiteral("Name"), QStringLiteral("GenericName"), QStringLiteral("Exec"),
    QStringLiteral("Comment"), QStringLiteral("Icon"), QStringLiteral("Hidden"),
    QStringLiteral("X-GNOME-Autostart-enabled"), QStringLiteral("NoDisplay"),
};

static QString userAutostartDir() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/autostart");
}

// Theme name → a source string Kirigami.Icon can load. Absolute paths become
// file URLs; unknown names are left empty so the delegate picks its fallback.
static QString resolveIcon(const QString &iconKey, const QString &exec, const QString &file) {
    auto usable = [](const QString &name) {
        return !name.isEmpty() && QIcon::fromTheme(name).isNull() == false;
    };
    if (!iconKey.isEmpty()) {
        if (iconKey.startsWith(QLatin1Char('/')))
            return QFile::exists(iconKey) ? QUrl::fromLocalFile(iconKey).toString() : QString();
        if (usable(iconKey)) return iconKey;
    }
    const QString execBase = QFileInfo(exec.section(QLatin1Char(' '), 0, 0)).fileName();
    if (!execBase.isEmpty() && usable(execBase)) return execBase;
    const QString fileBase = QFileInfo(file).completeBaseName();
    if (!fileBase.isEmpty() && usable(fileBase)) return fileBase;
    return iconKey; // last resort: the raw key (Kirigami shows the fallback icon)
}

AutostartModel::AutostartModel(QObject *parent) : QAbstractListModel(parent) { reload(); }

QHash<int, QByteArray> AutostartModel::roleNames() const {
    return {
        {NameRole, "name"},       {ExecRole, "exec"},         {CommentRole, "comment"},
        {IconRole, "icon"},       {PathRole, "path"},         {EnabledRole, "autostartEnabled"},
        {SourceRole, "source"},   {DeletableRole, "deletable"}, {EditableRole, "editable"},
        {UnitRole, "unit"},       {KindRole, "kind"},         {GenericRole, "genericName"},
    };
}

QVariant AutostartModel::data(const QModelIndex &index, int role) const {
    const int s = src(index.row());
    if (s < 0) return {};
    const Entry &e = entries_.at(s);
    switch (role) {
    case Qt::DisplayRole: return e.name;
    case NameRole: return e.name;
    case ExecRole: return e.exec;
    case CommentRole: return e.comment;
    case IconRole: return e.icon;
    case PathRole: return e.path;
    case EnabledRole: return e.enabled;
    case SourceRole: return e.source;
    case DeletableRole: return e.deletable;
    case EditableRole: return e.editable;
    case UnitRole: return e.unit;
    case KindRole: return e.kind;
    case GenericRole: return e.generic;
    }
    return {};
}

int AutostartModel::src(int viewIndex) const {
    return viewIndex >= 0 && viewIndex < view_.size() ? view_.at(viewIndex) : -1;
}

QString AutostartModel::sourceAt(int viewIndex) const {
    const int s = src(viewIndex);
    return s < 0 ? QString() : entries_.at(s).source;
}

bool AutostartModel::isSystemdEntry(int index) { return sourceAt(index) == QLatin1String("systemd"); }

QString AutostartModel::entryDetails(int index) {
    const int s = src(index);
    if (s < 0) return {};
    return entries_.at(s).path;
}

// --- scanning ----------------------------------------------------------------
void AutostartModel::reload() {
    QVector<Entry> next;

    auto scan = [&](const QString &dir, const QString &source, bool writable) {
        for (const auto &file : QDir(dir).entryList({QStringLiteral("*.desktop")}, QDir::Files,
                                                    QDir::Name | QDir::IgnoreCase)) {
            const QString path = dir + QLatin1Char('/') + file;
            const auto keys = parsers::parseDesktopKeys(sysfs::read(path, 262144), wantedKeys);
            Entry e;
            e.name = keys.value(QStringLiteral("Name"), QFileInfo(file).completeBaseName());
            e.generic = keys.value(QStringLiteral("GenericName"));
            e.exec = keys.value(QStringLiteral("Exec"));
            e.comment = keys.value(QStringLiteral("Comment"));
            e.icon = resolveIcon(keys.value(QStringLiteral("Icon")), e.exec, file);
            e.path = path;
            e.source = source;
            e.kind = QStringLiteral("xdg");
            e.deletable = writable;
            e.editable = true;
            const bool hidden = keys.value(QStringLiteral("Hidden"))
                                    .compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
            const bool gnomeOff = keys.value(QStringLiteral("X-GNOME-Autostart-enabled"))
                                      .compare(QLatin1String("false"), Qt::CaseInsensitive) == 0;
            e.enabled = !hidden && !gnomeOff;
            next.append(e);
        }
    };

    // System entries first so user entries override them by file name.
    scan(QStringLiteral("/etc/xdg/autostart"), QStringLiteral("system"), false);
    const QString writableDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const auto &dir : QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation))
        if (dir != writableDir) scan(dir + QStringLiteral("/autostart"), QStringLiteral("system"), false);
    scan(userAutostartDir(), QStringLiteral("user"), true);

    QVector<Entry> merged;
    QHash<QString, int> posByName;
    for (const auto &e : next) {
        const QString file = QFileInfo(e.path).fileName();
        if (auto it = posByName.find(file); it != posByName.end())
            merged[it.value()] = e;
        else {
            posByName.insert(file, merged.size());
            merged.append(e);
        }
    }

    setBusy(true);
    beginResetModel();
    entries_ = merged;
    rebuildView();
    endResetModel();
    fetchUserUnits();
}

// Enabled user systemd units are autostart entries too (login.target wants).
void AutostartModel::fetchUserUnits() {
    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) { setBusy(false); return; }

    struct Join { int arrived = 0; QHash<QString, QString> states, descs; };
    auto join = std::make_shared<Join>();
    auto done = [this, join]() {
        if (++join->arrived < 2) return;
        setUnitStates(join->states, join->descs);
        setBusy(false);
    };

    QDBusInterface mgr(QStringLiteral("org.freedesktop.systemd1"),
                       QStringLiteral("/org/freedesktop/systemd1"),
                       QStringLiteral("org.freedesktop.systemd1.Manager"), bus);
    registerSystemdRowTypes();

    const QDBusPendingReply<QList<SystemdUnitFileRow>> filesReply =
        mgr.asyncCall(QStringLiteral("ListUnitFiles"));
    auto *filesWatcher = new QDBusPendingCallWatcher(filesReply, this);
    connect(filesWatcher, &QDBusPendingCallWatcher::finished, this,
            [filesWatcher, join, done, filesReply]() {
        if (!filesWatcher->isError()) {
            for (const auto &row : filesReply.value()) {
                const QString unit = QFileInfo(row.path).fileName();
                if (unit.endsWith(QLatin1String(".service"))
                    && (row.state == QLatin1String("enabled") || row.state == QLatin1String("enabled-runtime")))
                    join->states.insert(unit, row.state);
            }
        }
        done();
    });

    const QDBusPendingReply<QList<SystemdUnitRow>> unitsReply =
        mgr.asyncCall(QStringLiteral("ListUnits"));
    auto *unitsWatcher = new QDBusPendingCallWatcher(unitsReply, this);
    connect(unitsWatcher, &QDBusPendingCallWatcher::finished, this,
            [unitsWatcher, join, done, unitsReply]() {
        if (!unitsWatcher->isError()) {
            for (const auto &row : unitsReply.value())
                join->descs.insert(row.name, row.description);
        }
        done();
    });
}

void AutostartModel::setUnitStates(const QHash<QString, QString> &states,
                                   const QHash<QString, QString> &descriptions) {
    unitStates_ = states;
    unitDescriptions_ = descriptions;

    QSet<QString> covered;
    for (const auto &e : entries_) {
        covered.insert(QFileInfo(e.path).fileName());
        if (!e.unit.isEmpty()) covered.insert(e.unit);
    }
    // drop stale systemd rows, then rebuild from the current enabled set
    QVector<Entry> kept;
    for (const auto &e : entries_)
        if (e.source != QLatin1String("systemd")) kept.append(e);

    for (auto it = unitStates_.constBegin(); it != unitStates_.constEnd(); ++it) {
        const QString unit = it.key();
        if (covered.contains(unit)) continue;   // a desktop entry already represents it
        Entry e;
        e.name = unit;
        e.unit = unit;
        e.kind = QStringLiteral("systemd");
        e.source = QStringLiteral("systemd");
        e.comment = unitDescriptions_.value(unit);
        e.path = QStringLiteral("systemd user unit");
        e.enabled = true;
        e.editable = false;
        e.deletable = false;
        e.icon = resolveIcon(QFileInfo(unit).completeBaseName(), QString(), unit);
        kept.append(e);
    }

    beginResetModel();
    entries_ = kept;
    rebuildView();
    endResetModel();
}

// --- view (filter + sort + counts) -------------------------------------------
void AutostartModel::rebuildView() {
    view_.clear();
    view_.reserve(entries_.size());
    const QString t = filterText_.toLower();

    for (int i = 0; i < entries_.size(); ++i) {
        const Entry &e = entries_.at(i);
        if (!sourceFilter_.isEmpty() && sourceFilter_ != QLatin1String("all") && e.source != sourceFilter_)
            continue;
        if (statusFilter_ == QLatin1String("enabled") && !e.enabled) continue;
        if (statusFilter_ == QLatin1String("disabled") && e.enabled) continue;
        if (!t.isEmpty() && !e.name.toLower().contains(t) && !e.exec.toLower().contains(t)
            && !e.comment.toLower().contains(t) && !e.unit.toLower().contains(t))
            continue;
        view_.append(i);
    }
    sortView();
    applyCounts();
}

void AutostartModel::sortView() {
    const bool asc = sortAscending_;
    const QString key = sortKey_;
    const auto &entries = entries_;
    std::stable_sort(view_.begin(), view_.end(), [&](int a, int b) {
        const Entry &x = entries.at(a);
        const Entry &y = entries.at(b);
        int cmp = 0;
        if (key == QLatin1String("source"))
            cmp = x.source.compare(y.source, Qt::CaseInsensitive);
        else if (key == QLatin1String("status"))
            cmp = int(x.enabled) - int(y.enabled);
        else if (key == QLatin1String("path"))
            cmp = x.path.compare(y.path, Qt::CaseInsensitive);
        if (cmp == 0) cmp = x.name.compare(y.name, Qt::CaseInsensitive);
        return asc ? cmp < 0 : cmp > 0;
    });
}

void AutostartModel::applyCounts() {
    int on = 0;
    for (int i : view_)
        if (entries_.at(i).enabled) ++on;
    const bool changed = on != enabledCount_ || (view_.size() - on) != disabledCount_;
    enabledCount_ = on;
    disabledCount_ = view_.size() - on;
    if (changed) emit countChanged();
}

void AutostartModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

void AutostartModel::setFilterText(const QString &t) {
    if (filterText_ == t) return;
    filterText_ = t;
    beginResetModel();
    rebuildView();
    endResetModel();
    emit filtersChanged();
}

void AutostartModel::setSourceFilter(const QString &s) {
    if (sourceFilter_ == s) return;
    sourceFilter_ = s;
    beginResetModel();
    rebuildView();
    endResetModel();
    emit filtersChanged();
}

void AutostartModel::setStatusFilter(const QString &s) {
    if (statusFilter_ == s) return;
    statusFilter_ = s;
    beginResetModel();
    rebuildView();
    endResetModel();
    emit filtersChanged();
}

void AutostartModel::setSortKey(const QString &k) {
    if (sortKey_ == k) return;
    sortKey_ = k;
    beginResetModel();
    rebuildView();
    endResetModel();
    emit sortChanged();
}

void AutostartModel::setSortAscending(bool a) {
    if (sortAscending_ == a) return;
    sortAscending_ = a;
    beginResetModel();
    rebuildView();
    endResetModel();
    emit sortChanged();
}

// --- mutations ---------------------------------------------------------------
QString AutostartModel::writeUserOverride(const Entry &e, const QString &newName,
                                          const QString &newExec, const QString &newComment,
                                          const QString &newIcon) const {
    QDir().mkpath(userAutostartDir());
    const QString path = userAutostartDir() + QLatin1Char('/') + QFileInfo(e.path).fileName();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QStringLiteral("Cannot write %1").arg(path);
    QTextStream ts(&f);
    ts << "[Desktop Entry]\nType=Application\nName=" << newName << "\n";
    if (!newComment.isEmpty()) ts << "Comment=" << newComment << "\n";
    if (!newIcon.isEmpty())    ts << "Icon=" << newIcon << "\n";
    ts << "Exec=" << newExec << "\n";
    if (!e.enabled) ts << "Hidden=true\n";
    f.close();
    return {};
}

QString AutostartModel::setEnabled(int index, bool enabled) {
    const int s = src(index);
    if (s < 0) return QStringLiteral("Invalid row");
    const Entry e = entries_.at(s);

    if (e.source == QLatin1String("systemd")) {
        QDBusInterface mgr(QStringLiteral("org.freedesktop.systemd1"),
                           QStringLiteral("/org/freedesktop/systemd1"),
                           QStringLiteral("org.freedesktop.systemd1.Manager"),
                           QDBusConnection::sessionBus());
        QVariantList args;
        QString method;
        if (enabled) {
            method = QStringLiteral("EnableUnitFiles");
            args << QStringList{e.unit} << false << true;
        } else {
            method = QStringLiteral("DisableUnitFiles");
            args << QStringList{e.unit} << false;
        }
        auto *watcher = new QDBusPendingCallWatcher(mgr.asyncCall(method, args), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, e, enabled]() {
            setBusy(false);
            if (watcher->isError()) {
                lastError_ = watcher->error().message();
                emit operationFinished(false, QStringLiteral("%1: %2").arg(e.unit, lastError_));
                reload();
            } else {
                emit operationFinished(true, enabled ? QStringLiteral("%1 enabled").arg(e.unit)
                                                     : QStringLiteral("%1 disabled").arg(e.unit));
                reload();
            }
        });
        setBusy(true);
        return {};
    }

    if (e.source != QLatin1String("user")) {
        // System entry: toggle through a user-side override file, never the system file.
        const QString override = userAutostartDir() + QLatin1Char('/') + QFileInfo(e.path).fileName();
        if (enabled) {
            if (QFile::exists(override) && !QFile::remove(override))
                return QStringLiteral("Cannot remove override %1").arg(override);
        } else {
            QDir().mkpath(userAutostartDir());
            QFile f(override);
            if (!f.open(QIODevice::WriteOnly))
                return QStringLiteral("Cannot write override %1").arg(override);
            QTextStream ts(&f);
            ts << "[Desktop Entry]\nName=" << e.name << "\nExec=" << e.exec << "\nHidden=true\n";
            f.close();
        }
        reload();
        return {};
    }

    QFile f(e.path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("Cannot read %1").arg(e.path);
    const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    f.close();

    QStringList out;
    bool rewrote = false;
    for (const auto &l : lines) {
        if (l.startsWith(QLatin1String("Hidden="))) {
            if (!enabled) { out << QStringLiteral("Hidden=false"); rewrote = true; }
            continue;
        }
        if (l.startsWith(QLatin1String("X-GNOME-Autostart-enabled="))) {
            if (enabled) {
                out << QStringLiteral("X-GNOME-Autostart-enabled=true");
                rewrote = true;
            }
            continue;
        }
        out << l;
    }
    if (!rewrote) {
        const QString line = enabled ? QStringLiteral("Hidden=false") : QStringLiteral("Hidden=true");
        const int at = out.indexOf(QStringLiteral("[Desktop Entry]"));
        if (at >= 0) out.insert(at + 1, line);
        else out.prepend(QStringLiteral("[Desktop Entry]\n") + line);
    }

    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QStringLiteral("Cannot write %1").arg(e.path);
    f.write(out.join(QLatin1Char('\n')).toUtf8());
    f.close();
    reload();
    return {};
}

QString AutostartModel::add(const QString &name, const QString &exec, const QString &comment,
                            const QString &icon) {
    if (name.trimmed().isEmpty() || exec.trimmed().isEmpty())
        return QStringLiteral("Name and command are required.");
    QDir().mkpath(userAutostartDir());
    QString file = QFileInfo(name.trimmed()).completeBaseName().toLower();
    file.replace(QLatin1Char(' '), QLatin1Char('-'));
    file.replace(QRegularExpression(QStringLiteral("[^a-z0-9._-]")), QString());
    if (file.isEmpty()) file = QStringLiteral("entry");
    const QString path = userAutostartDir() + QLatin1Char('/') + file + QStringLiteral(".desktop");

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QStringLiteral("Cannot write %1").arg(path);
    QTextStream ts(&f);
    ts << "[Desktop Entry]\nType=Application\nName=" << name.trimmed() << "\n";
    if (!comment.trimmed().isEmpty()) ts << "Comment=" << comment.trimmed() << "\n";
    if (!icon.trimmed().isEmpty())    ts << "Icon=" << icon.trimmed() << "\n";
    ts << "Exec=" << exec.trimmed() << "\nTerminal=false\nX-GNOME-Autostart-enabled=true\n";
    f.close();
    reload();
    return {};
}

QString AutostartModel::updateEntry(int index, const QString &name, const QString &exec,
                                    const QString &comment, const QString &icon) {
    const int s = src(index);
    if (s < 0) return QStringLiteral("Invalid row");
    const Entry e = entries_.at(s);
    if (e.source == QLatin1String("systemd"))
        return QStringLiteral("systemd units are edited with systemctl, not here.");
    if (name.trimmed().isEmpty() || exec.trimmed().isEmpty())
        return QStringLiteral("Name and command are required.");

    if (e.source != QLatin1String("user"))
        return writeUserOverride(e, name.trimmed(), exec.trimmed(), comment.trimmed(), icon.trimmed());

    QFile f(e.path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("Cannot read %1").arg(e.path);
    const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    f.close();

    static const QStringList replaceable = {QStringLiteral("Name"), QStringLiteral("Exec"),
                                            QStringLiteral("Comment"), QStringLiteral("Icon")};
    const QHash<QString, QString> values = {
        {QStringLiteral("Name"), name.trimmed()},
        {QStringLiteral("Exec"), exec.trimmed()},
        {QStringLiteral("Comment"), comment.trimmed()},
        {QStringLiteral("Icon"), icon.trimmed()},
    };
    QStringList out;
    QSet<QString> written;
    bool inSection = false;
    for (const auto &l : lines) {
        if (l.trimmed() == QLatin1String("[Desktop Entry]")) { inSection = true; out << l; continue; }
        if (inSection && l.startsWith(QLatin1Char('['))) inSection = false;
        bool replaced = false;
        if (inSection) {
            for (const auto &k : replaceable) {
                if (l.startsWith(k + QLatin1Char('='))) {
                    if (!values.value(k).isEmpty()) { out << k + QLatin1Char('=') + values.value(k); written.insert(k); }
                    replaced = true;   // empty value → key removed
                    break;
                }
            }
        }
        if (!replaced) out << l;
    }
    if (inSection) {
        for (const auto &k : replaceable)
            if (!written.contains(k) && !values.value(k).isEmpty()) out << k + QLatin1Char('=') + values.value(k);
    }

    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QStringLiteral("Cannot write %1").arg(e.path);
    f.write(out.join(QLatin1Char('\n')).toUtf8());
    f.close();
    reload();
    return {};
}

QString AutostartModel::remove(int index) {
    const int s = src(index);
    if (s < 0) return QStringLiteral("Invalid row");
    const Entry e = entries_.at(s);
    if (!e.deletable) return QStringLiteral("Only entries in ~/.config/autostart can be deleted.");
    if (!QFile::remove(e.path)) return QStringLiteral("Delete failed: %1").arg(e.path);
    reload();
    return {};
}
