#include "ServiceModel.h"

#include "platform/Platform.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>
#include <QFileInfo>
#include <QSet>

#include <algorithm>
#include <optional>

static int stateRank(const QString &active) {
    if (active == QLatin1String("active")) return 0;
    if (active == QLatin1String("reloading")) return 1;
    if (active == QLatin1String("activating") || active == QLatin1String("deactivating")) return 2;
    if (active == QLatin1String("inactive")) return 3;
    return 4; // failed
}

ServiceModel::ServiceModel(QObject *parent) : QAbstractListModel(parent) {
    services_ = platform::Platform::get().service();
    // Which unit must not be stopped quietly is the manager's list, read once.
    if (services_) criticalHints_ = services_->criticalUnitHints();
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
// A manager garbage-collects a service as soon as nothing references it, and its unit list
// only answers with loaded units. Without this a service stopped from the page would disappear
// from the table and could never be started again.
void ServiceModel::appendMissingServices(QVector<Unit> &next, const QSet<QString> &present,
                                         const platform::ServiceListing &listing) {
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
        u.unitFile = listing.fileStates.value(u.name);
        next.append(u);
    }
    // Installed and enabled, but never loaded in this session. Which unit files count as
    // boot-startable services is the manager's answer, not a comparison made here.
    for (const auto &candidate : listing.bootCandidates) {
        if (present.contains(candidate.name) || remembered_.contains(candidate.name)) continue;
        Unit u;
        u.name = candidate.name;
        u.type = QStringLiteral("service");
        u.active = QStringLiteral("inactive");
        u.sub = QStringLiteral("dead");
        u.unitFile = candidate.state;
        next.append(u);
    }
}

void ServiceModel::refresh() {
    if (busy_) return;   // never stack round trips
    if (!services_) {
        lastError_ = QStringLiteral("Service management is unavailable on this platform.");
        emit operationFinished(false, lastError_);
        return;
    }
    setBusy(true);

    const QString scope = scope_;
    services_->requestListing(this, scope, [this, scope](const platform::ServiceListing &listing) {
        if (!listing.error.isEmpty()) {
            lastError_ = listing.error;
            emit operationFinished(false, lastError_);
            setBusy(false);
            return;
        }
        QVector<Unit> next;
        next.reserve(listing.units.size());
        QSet<QString> present;
        for (const auto &row : listing.units) {
            Unit u;
            u.name = row.name;
            u.description = row.description;
            u.load = row.loadState;
            u.active = row.activeState;
            u.sub = row.subState;
            u.objectPath = row.objectPath;
            u.type = QFileInfo(u.name).suffix();
            u.unitFile = listing.fileStates.value(QFileInfo(u.name).fileName());
            next.append(u);
            if (u.type == QLatin1String("service")) {
                present.insert(u.name);
                remembered_.insert(u.name, u);
            }
        }
        if (scope != scope_) remembered_.clear();
        appendMissingServices(next, present, listing);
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
        services_->requestCounters(this, scope_, path,
                                   [this, s, path](std::optional<platform::ServiceCounters> counters) {
            if (counters && s < units_.size() && units_.at(s).objectPath == path) {
                Unit &u = units_[s];
                u.pid = counters->pid;
                u.memory = counters->memoryBytes;
                u.startedUs = counters->startedUs;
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
            enrichNext();
        });
        ++inflight;
    }
}

// --- actions -----------------------------------------------------------------
// The manager's call, its arguments and the line that describes the outcome all belong to it;
// this only guards the row, shows the busy state, and refreshes once the work is reported.
bool ServiceModel::dispatch(platform::UnitAction action, int index) {
    const int s = src(index);
    if (s < 0) return false;
    if (!services_) {
        lastError_ = QStringLiteral("Service management is unavailable on this platform.");
        emit operationFinished(false, lastError_);
        return false;
    }
    const QString name = units_.at(s).name;
    setBusy(true);
    services_->runAction(this, scope_, action, name, [this](bool ok, const QString &message) {
        setBusy(false);
        if (!ok) lastError_ = message;
        emit operationFinished(ok, message);
        if (ok) refresh();
    });
    return true;
}

// start/stop/restart answer through operationFinished and have nothing to say about a bad row;
// enable/disable are called from dialogs that display the returned string.
QString ServiceModel::start(int i)    { dispatch(platform::UnitAction::Start, i); return {}; }
QString ServiceModel::stop(int i)     { dispatch(platform::UnitAction::Stop, i); return {}; }
QString ServiceModel::restart(int i)  { dispatch(platform::UnitAction::Restart, i); return {}; }
QString ServiceModel::enable(int i)   { return dispatch(platform::UnitAction::Enable, i) ? QString() : QStringLiteral("Invalid row"); }
QString ServiceModel::disable(int i)  { return dispatch(platform::UnitAction::Disable, i) ? QString() : QStringLiteral("Invalid row"); }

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

    if (u.objectPath.isEmpty() || !services_) return;
    services_->requestUnitInfo(this, scope_, u.objectPath,
                               [this, name = u.name](std::optional<platform::ServiceUnitInfo> info) {
        if (info && details_.value(QStringLiteral("name")).toString() == name) {
            details_.insert(QStringLiteral("fragment"), info->fragment);
            details_.insert(QStringLiteral("load"), info->loadState);
            details_.insert(QStringLiteral("followed"), info->following);
            if (info->unitFileState)
                details_.insert(QStringLiteral("unitFile"), *info->unitFileState);
            emit detailsChanged();
        }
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
    return std::any_of(criticalHints_.cbegin(), criticalHints_.cend(),
                       [&name](const QString &hint) { return name.contains(hint, Qt::CaseInsensitive); });
}

QString ServiceModel::nameAt(int index) const {
    const int s = src(index);
    return s < 0 ? QString() : units_.at(s).name;
}
