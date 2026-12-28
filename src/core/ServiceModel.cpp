#include "ServiceModel.h"

#include "DBusRows.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QFileInfo>
#include <QSet>

#include <algorithm>
#include <memory>

// systemd 262 exposes MainPID/MemoryCurrent/ExecMainStartTimestamp on the
// Service interface and FragmentPath on Unit. GetAll answers with an untyped a{sv}
// inside a variant: reading reply().arguments().first() yields a raw QDBusArgument
// whose toMap() is silently empty, so the reply is demarshalled as QVariantMap (6.12:
// 371 properties vs 0).
static QVariantMap replyToMap(const QDBusPendingCall &call) {
    const QDBusPendingReply<QVariantMap> rep = call;
    return rep.isValid() ? rep.value() : QVariantMap();
}


static int stateRank(const QString &active) {
    if (active == QLatin1String("active")) return 0;
    if (active == QLatin1String("reloading")) return 1;
    if (active == QLatin1String("activating") || active == QLatin1String("deactivating")) return 2;
    if (active == QLatin1String("inactive")) return 3;
    return 4; // failed
}

// Stopping these would take the desktop, the network or the session down.
static const QStringList criticalHints = {
    QStringLiteral("NetworkManager"), QStringLiteral("systemd-logind"),
    QStringLiteral("systemd-"), QStringLiteral("dbus"), QStringLiteral("polkit"),
    QStringLiteral("sddm"), QStringLiteral("gdm"), QStringLiteral("plasma"),
    QStringLiteral("sshd"), QStringLiteral("firewalld"), QStringLiteral("udev"),
    QStringLiteral("ModemManager"), QStringLiteral("display-manager"),
};

static QDBusConnection busFor(const QString &scope) {
    return scope == QLatin1String("system") ? QDBusConnection::systemBus()
                                            : QDBusConnection::sessionBus();
}

ServiceModel::ServiceModel(QObject *parent) : QAbstractListModel(parent) {
    connect(&timer_, &QTimer::timeout, this, &ServiceModel::refresh);
}

QHash<int, QByteArray> ServiceModel::roleNames() const {
    return {
        {NameRole, "name"},           {DescriptionRole, "description"}, {LoadRole, "load"},
        {ActiveRole, "active"},       {SubRole, "sub"},                 {UnitFileRole, "unitFile"},
        {ObjectPathRole, "objectPath"}, {PidRole, "pid"},               {MemoryRole, "memory"},
        {UptimeRole, "uptimeSec"},    {FragmentRole, "fragment"},       {TypeRole, "unitType"},
        {StateKeyRole, "stateKey"},
    };
}

int ServiceModel::src(int viewIndex) const {
    return viewIndex >= 0 && viewIndex < view_.size() ? view_.at(viewIndex) : -1;
}

QVariant ServiceModel::data(const QModelIndex &index, int role) const {
    const int s = src(index.row());
    if (s < 0) return {};
    const Unit &u = units_.at(s);
    switch (role) {
    case Qt::DisplayRole: return u.name;   // drives ListView.filterPattern
    case NameRole: return u.name;
    case DescriptionRole: return u.description;
    case LoadRole: return u.load;
    case ActiveRole: return u.active;
    case SubRole: return u.sub;
    case UnitFileRole: return u.unitFile;
    case ObjectPathRole: return u.objectPath;
    case PidRole: return u.pid;
    case MemoryRole: return u.memory;
    case UptimeRole: return u.startedUs > 0 ? (QDateTime::currentMSecsSinceEpoch() * 1000 - u.startedUs) / 1000000
                                            : -1;
    case FragmentRole: return u.fragment;
    case TypeRole: return u.type;
    case StateKeyRole: return u.active;
    }
    return {};
}

// --- view --------------------------------------------------------------------
void ServiceModel::rebuildView() {
    view_.clear();
    srcToView_.clear();
    view_.reserve(units_.size());
    const QString t = filterText_.toLower();

    for (int i = 0; i < units_.size(); ++i) {
        const Unit &u = units_.at(i);
        if (stateFilter_ == QLatin1String("active") && u.active != QLatin1String("active")
            && u.active != QLatin1String("reloading"))
            continue;
        if (stateFilter_ == QLatin1String("inactive") && (u.active == QLatin1String("active")
            || u.active == QLatin1String("reloading") || u.active == QLatin1String("failed")))
            continue;
        if (stateFilter_ == QLatin1String("failed") && u.active != QLatin1String("failed")) continue;
        if (!t.isEmpty() && !u.name.toLower().contains(t) && !u.description.toLower().contains(t))
            continue;
        srcToView_.insert(i, view_.size());
        view_.append(i);
    }
    sortView();
    srcToView_.clear();
    for (int v = 0; v < view_.size(); ++v) srcToView_.insert(view_.at(v), v);
}

void ServiceModel::sortView() {
    const bool asc = sortAscending_;
    const QString key = sortKey_;
    const auto &units = units_;
    std::stable_sort(view_.begin(), view_.end(), [&](int a, int b) {
        const Unit &x = units.at(a);
        const Unit &y = units.at(b);
        int cmp = 0;
        if (key == QLatin1String("status")) cmp = stateRank(x.active) - stateRank(y.active);
        else if (key == QLatin1String("autostart")) cmp = x.unitFile.compare(y.unitFile, Qt::CaseInsensitive);
        else if (key == QLatin1String("pid")) cmp = int(x.pid - y.pid);
        else if (key == QLatin1String("memory")) cmp = int(x.memory - y.memory);
        if (cmp == 0) cmp = x.name.compare(y.name, Qt::CaseInsensitive);
        return asc ? cmp < 0 : cmp > 0;
    });
}

void ServiceModel::applyCounts() {
    int on = 0, off = 0, bad = 0;
    for (int i : view_) {
        const QString &a = units_.at(i).active;
        if (a == QLatin1String("active") || a == QLatin1String("reloading")) ++on;
        else if (a == QLatin1String("failed")) ++bad;
        else ++off;
    }
    activeCount_ = on;
    inactiveCount_ = off;
    failedCount_ = bad;
    emit countChanged();
}

void ServiceModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

#define RESET_VIEW()                                                           \
    beginResetModel();                                                         \
    rebuildView();                                                             \
    applyCounts();                                                             \
    endResetModel()

void ServiceModel::setFilterText(const QString &t) {
    if (filterText_ == t) return;
    filterText_ = t;
    RESET_VIEW();
    emit filtersChanged();
}

void ServiceModel::setStateFilter(const QString &s) {
    if (stateFilter_ == s) return;
    stateFilter_ = s;
    RESET_VIEW();
    emit filtersChanged();
}

void ServiceModel::setSortKey(const QString &k) {
    if (sortKey_ == k) return;
    sortKey_ = k;
    RESET_VIEW();
    emit sortChanged();
}

void ServiceModel::setSortAscending(bool a) {
    if (sortAscending_ == a) return;
    sortAscending_ = a;
    RESET_VIEW();
    emit sortChanged();
}

void ServiceModel::setScope(const QString &s) {
    if (scope_ == s) return;
    scope_ = s;
    details_.clear();
    emit detailsChanged();
    emit scopeChanged();
    refresh();
}

void ServiceModel::setAutoRefreshMs(int ms) {
    autoRefreshMs_ = qMax(0, ms);
    timer_.stop();
    if (autoRefreshMs_ > 0) {
        timer_.setInterval(autoRefreshMs_);
        timer_.start();
    }
    emit autoRefreshMsChanged();
}

// --- listing -----------------------------------------------------------------
// systemd garbage-collects a service as soon as nothing references it, and
// ListUnits only answers with loaded units. Without this a service stopped from
// the page would disappear from the table and could never be started again.
void ServiceModel::appendMissingServices(QVector<Unit> &next, const QSet<QString> &present,
                                         const QHash<QString, QString> &fileStates) {
    for (auto it = remembered_.constBegin(); it != remembered_.constEnd(); ++it) {
        if (present.contains(it.key())) continue;
        Unit u = it.value();
        u.active = QStringLiteral("inactive");
        u.sub = QStringLiteral("dead");
        u.load.clear();
        u.objectPath.clear();
        u.pid = 0;
        u.memory = -1;
        u.startedUs = 0;
        u.unitFile = fileStates.value(u.name);
        next.append(u);
    }
    // Installed and enabled, but never loaded in this session.
    for (auto it = fileStates.constBegin(); it != fileStates.constEnd(); ++it) {
        const QString &st = it.value();
        if (st != QLatin1String("enabled") && st != QLatin1String("enabled-runtime")) continue;
        if (!it.key().endsWith(QLatin1String(".service"))) continue;
        if (it.key().contains(QLatin1Char('@'))) continue;   // template needs an instance
        if (present.contains(it.key()) || remembered_.contains(it.key())) continue;
        Unit u;
        u.name = it.key();
        u.type = QStringLiteral("service");
        u.active = QStringLiteral("inactive");
        u.sub = QStringLiteral("dead");
        u.unitFile = st;
        next.append(u);
    }
}

void ServiceModel::refresh() {
    if (busy_) return;   // never stack D-Bus round trips
    const auto bus = busFor(scope_);
    if (!bus.isConnected()) {
        lastError_ = QStringLiteral("D-Bus %1 bus unavailable").arg(scope_);
        emit operationFinished(false, lastError_);
        return;
    }
    setBusy(true);

    registerSystemdRowTypes();
    QDBusInterface mgr(QStringLiteral("org.freedesktop.systemd1"),
                       QStringLiteral("/org/freedesktop/systemd1"),
                       QStringLiteral("org.freedesktop.systemd1.Manager"), bus);
    const QDBusPendingReply<QList<SystemdUnitRow>> listReply = mgr.asyncCall(QStringLiteral("ListUnits"));
    const QDBusPendingReply<QList<SystemdUnitFileRow>> filesReply = mgr.asyncCall(QStringLiteral("ListUnitFiles"));
    auto *listWatcher = new QDBusPendingCallWatcher(listReply, this);
    auto *filesWatcher = new QDBusPendingCallWatcher(filesReply, this);

    struct JoinCtx { int arrived = 0; QString scope; QList<SystemdUnitRow> units; };
    auto state = std::make_shared<QHash<QString, QString>>();
    auto ctx = std::make_shared<JoinCtx>();
    ctx->scope = scope_;
    auto apply = [this, state, ctx]() {
        if (++ctx->arrived < 2) return;
        QVector<Unit> next;
        next.reserve(ctx->units.size());
        QSet<QString> present;
        for (const auto &row : ctx->units) {
            Unit u;
            u.name = row.name;
            u.description = row.description;
            u.load = row.load;
            u.active = row.active;
            u.sub = row.sub;
            u.objectPath = row.objectPath.path();
            u.type = QFileInfo(u.name).suffix();
            u.unitFile = state->value(QFileInfo(u.name).fileName());
            next.append(u);
            if (u.type == QLatin1String("service")) {
                present.insert(u.name);
                remembered_.insert(u.name, u);
            }
        }
        if (ctx->scope != scope_) remembered_.clear();
        appendMissingServices(next, present, *state);
        std::sort(next.begin(), next.end(), [](const Unit &a, const Unit &b) { return a.name < b.name; });
        beginResetModel();
        units_ = next;
        details_.clear();
        rebuildView();
        applyCounts();
        endResetModel();
        emit detailsChanged();
        setBusy(false);
        enrich();
    };

    connect(listWatcher, &QDBusPendingCallWatcher::finished, this,
            [this, apply, listWatcher, listReply, ctx]() {
        if (listWatcher->isError()) {
            lastError_ = listWatcher->error().message();
            emit operationFinished(false, lastError_);
            setBusy(false);
            return;
        }
        ctx->units = listReply.value();
        apply();
    });
    connect(filesWatcher, &QDBusPendingCallWatcher::finished, this,
            [apply, state, filesWatcher, filesReply]() {
        if (!filesWatcher->isError()) {
            for (const auto &row : filesReply.value())
                state->insert(QFileInfo(row.path).fileName(), row.state);
        }
        apply(); // unit-file info is optional — the join must not stall on it
    });
}

// Fetch MainPID / MemoryCurrent / start time for running services, a few at a
// time, and push each row as it lands so the table fills progressively.
void ServiceModel::enrich() {
    pending_.clear();
    for (int i = 0; i < units_.size(); ++i) {
        const Unit &u = units_.at(i);
        if (!u.name.endsWith(QLatin1String(".service"))) continue;
        const bool running = u.active == QLatin1String("active") || u.active == QLatin1String("reloading");
        if (running || u.sub == QLatin1String("exited")) pending_.append(i);
    }
    enrichCursor_ = 0;
    enrichNext();
}

void ServiceModel::enrichNext() {
    static constexpr int kConcurrency = 8;
    int inflight = 0;
    while (enrichCursor_ < pending_.size() && inflight < kConcurrency) {
        const int s = pending_.at(enrichCursor_++);
        if (s >= units_.size()) continue;
        const QString path = units_.at(s).objectPath;
        if (path.isEmpty()) continue;
        QDBusInterface props(QStringLiteral("org.freedesktop.systemd1"), path,
                             QStringLiteral("org.freedesktop.DBus.Properties"), busFor(scope_));
        auto *w = new QDBusPendingCallWatcher(
            props.asyncCall(QStringLiteral("GetAll"), QStringLiteral("org.freedesktop.systemd1.Service")), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, s, path]() {
            if (!w->isError() && s < units_.size() && units_.at(s).objectPath == path) {
                const QVariantMap m = replyToMap(*w);
                Unit &u = units_[s];
                u.pid = m.value(QStringLiteral("MainPID")).toULongLong();
                const qint64 mem = qint64(m.value(QStringLiteral("MemoryCurrent")).toULongLong());
                u.memory = (mem > 0 && mem < (1LL << 60)) ? mem : -1;
                u.startedUs = qint64(m.value(QStringLiteral("ExecMainStartTimestamp")).toULongLong());
                if (const int v = srcToView_.value(s, -1); v >= 0)
                    emit dataChanged(index(v), index(v), {PidRole, MemoryRole, UptimeRole});
                // The details panel is a snapshot taken at selection time; without this
                // a unit selected before enrichment keeps showing "—" for PID and memory.
                if (details_.value(QStringLiteral("name")).toString() == u.name) {
                    details_.insert(QStringLiteral("pid"), u.pid);
                    details_.insert(QStringLiteral("memory"), u.memory);
                    details_.insert(QStringLiteral("uptimeSec"), u.startedUs > 0
                                       ? (QDateTime::currentMSecsSinceEpoch() * 1000 - u.startedUs) / 1000000
                                       : -1);
                    emit detailsChanged();
                }
            }
            w->deleteLater();
            enrichNext();
        });
        ++inflight;
    }
}

// --- actions -----------------------------------------------------------------
void ServiceModel::op(const QString &method, int index, const QVariantList &extra) {
    const int s = src(index);
    if (s < 0) return;
    const QString name = units_.at(s).name;
    setBusy(true);

    QVariantList callArgs;
    callArgs << name;
    for (const auto &a : extra) callArgs << a;
    // StartUnit, StopUnit, RestartUnit and TryRestartUnit are all (name, mode);
    // omitting the mode makes systemd reject the call with "Invalid arguments 's'".
    if (method.endsWith(QLatin1String("Unit")))
        callArgs << QStringLiteral("replace");

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"), QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"), method);
    msg.setArguments(callArgs);

    auto *watcher = new QDBusPendingCallWatcher(busFor(scope_).asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, name, method]() {
        setBusy(false);
        if (watcher->isError()) {
            lastError_ = watcher->error().message();
            emit operationFinished(false, QStringLiteral("%1 %2: %3").arg(method, name, lastError_));
        } else {
            emit operationFinished(true, QStringLiteral("%1 %2").arg(method, name));
            refresh();
        }
    });
}

QString ServiceModel::start(int i)   { op(QStringLiteral("StartUnit"), i); return {}; }
QString ServiceModel::stop(int i)    { op(QStringLiteral("StopUnit"), i); return {}; }
QString ServiceModel::restart(int i) { op(QStringLiteral("RestartUnit"), i); return {}; }

// EnableUnitFiles(as,b,b) / DisableUnitFiles(as,b) take an *array* of units.
QString ServiceModel::enable(int i) {
    const int s = src(i);
    if (s < 0) return QStringLiteral("Invalid row");
    const QString name = units_.at(s).name;
    setBusy(true);
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"), QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"), QStringLiteral("EnableUnitFiles"));
    msg.setArguments({QStringList{name}, false, true});
    auto *w = new QDBusPendingCallWatcher(busFor(scope_).asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, name]() {
        setBusy(false);
        if (w->isError()) {
            lastError_ = w->error().message();
            emit operationFinished(false, QStringLiteral("EnableUnitFiles %1: %2").arg(name, lastError_));
        } else {
            emit operationFinished(true, QStringLiteral("Enabled %1").arg(name));
            refresh();
        }
    });
    return {};
}

QString ServiceModel::disable(int i) {
    const int s = src(i);
    if (s < 0) return QStringLiteral("Invalid row");
    const QString name = units_.at(s).name;
    setBusy(true);
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"), QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"), QStringLiteral("DisableUnitFiles"));
    msg.setArguments({QStringList{name}, false});
    auto *w = new QDBusPendingCallWatcher(busFor(scope_).asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, name]() {
        setBusy(false);
        if (w->isError()) {
            lastError_ = w->error().message();
            emit operationFinished(false, QStringLiteral("DisableUnitFiles %1: %2").arg(name, lastError_));
        } else {
            emit operationFinished(true, QStringLiteral("Disabled %1").arg(name));
            refresh();
        }
    });
    return {};
}

// --- details -----------------------------------------------------------------
void ServiceModel::loadDetails(int index) {
    const int s = src(index);
    if (s < 0) return;
    const Unit u = units_.at(s);
    QVariantMap d;
    d.insert(QStringLiteral("name"), u.name);
    d.insert(QStringLiteral("scope"), scope_);
    d.insert(QStringLiteral("type"), u.type);
    d.insert(QStringLiteral("description"), u.description);
    d.insert(QStringLiteral("active"), u.active);
    d.insert(QStringLiteral("sub"), u.sub);
    d.insert(QStringLiteral("load"), u.load);
    d.insert(QStringLiteral("unitFile"), u.unitFile);
    d.insert(QStringLiteral("fragment"), u.fragment);
    d.insert(QStringLiteral("pid"), u.pid);
    d.insert(QStringLiteral("memory"), u.memory);
    d.insert(QStringLiteral("uptimeSec"),
             u.startedUs > 0 ? (QDateTime::currentMSecsSinceEpoch() * 1000 - u.startedUs) / 1000000 : -1);
    d.insert(QStringLiteral("canStart"), canStart(index));
    d.insert(QStringLiteral("canStop"), canStop(index));
    d.insert(QStringLiteral("critical"), isCritical(index));
    details_ = d;
    emit detailsChanged();

    if (u.objectPath.isEmpty()) return;
    QDBusInterface props(QStringLiteral("org.freedesktop.systemd1"), u.objectPath,
                         QStringLiteral("org.freedesktop.DBus.Properties"), busFor(scope_));
    auto *w = new QDBusPendingCallWatcher(
        props.asyncCall(QStringLiteral("GetAll"), QStringLiteral("org.freedesktop.systemd1.Unit")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, name = u.name]() {
        if (!w->isError() && details_.value(QStringLiteral("name")).toString() == name) {
            const QVariantMap m = replyToMap(*w);
            details_.insert(QStringLiteral("fragment"), m.value(QStringLiteral("FragmentPath")).toString());
            details_.insert(QStringLiteral("load"), m.value(QStringLiteral("LoadState")).toString());
            details_.insert(QStringLiteral("followed"), m.value(QStringLiteral("Following")).toString());
            if (m.contains(QStringLiteral("UnitFileState")))
                details_.insert(QStringLiteral("unitFile"), m.value(QStringLiteral("UnitFileState")).toString());
            emit detailsChanged();
        }
        w->deleteLater();
    });
}

QString ServiceModel::unitDetails(int index) {
    const int s = src(index);
    if (s < 0) return {};
    const Unit &u = units_.at(s);
    QStringList out;
    out << QStringLiteral("Name=%1").arg(u.name);
    out << QStringLiteral("Description=%1").arg(u.description);
    out << QStringLiteral("LoadState=%1").arg(u.load);
    out << QStringLiteral("ActiveState=%1").arg(u.active);
    out << QStringLiteral("SubState=%1").arg(u.sub);
    out << QStringLiteral("UnitFileState=%1").arg(u.unitFile);
    out << QStringLiteral("FragmentPath=%1").arg(u.fragment);
    out << QStringLiteral("MainPID=%1").arg(u.pid);
    out << QStringLiteral("MemoryCurrent=%1").arg(u.memory);
    return out.join(QLatin1Char('\n'));
}

bool ServiceModel::canStart(int index) const {
    const int s = src(index);
    if (s < 0) return false;
    const Unit &u = units_.at(s);
    return u.load != QLatin1String("masked")
           && u.active != QLatin1String("active") && u.active != QLatin1String("reloading");
}

bool ServiceModel::canStop(int index) const {
    const int s = src(index);
    if (s < 0) return false;
    const Unit &u = units_.at(s);
    return u.active == QLatin1String("active") || u.active == QLatin1String("reloading");
}

bool ServiceModel::isCritical(int index) const {
    const int s = src(index);
    if (s < 0) return false;
    const QString name = units_.at(s).name;
    return std::any_of(criticalHints.cbegin(), criticalHints.cend(),
                       [&name](const QString &hint) { return name.contains(hint, Qt::CaseInsensitive); });
}

QString ServiceModel::nameAt(int index) const {
    const int s = src(index);
    return s < 0 ? QString() : units_.at(s).name;
}
