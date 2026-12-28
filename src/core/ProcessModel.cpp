#include "ProcessModel.h"

#include "platform/TelemetrySources.h"

#include <QCollator>
#include <QDateTime>
#include <QFutureWatcher>
#include <QSet>
#include <QtConcurrent>
#include <cmath>

ProcessModel::ProcessModel(platform::IProcessSource *source, QObject *parent)
    : QAbstractListModel(parent), source_(source) {
    ioTimer_.start();
}

QHash<int, QByteArray> ProcessModel::roleNames() const {
    return {
        {PidRole, "pid"}, {CommRole, "comm"}, {NameRole, "name"}, {ExeRole, "exe"},
        {CmdlineRole, "cmdline"}, {UserRole, "user"}, {UidRole, "uid"}, {CpuRole, "cpu"},
        {MemPercentRole, "memPercent"}, {RssRole, "rss"}, {VszRole, "vsz"}, {StateRole, "state"},
        {NiceRole, "nice"}, {ThreadsRole, "threads"}, {PpidRole, "ppid"},
        {IoReadRole, "ioRead"}, {IoWriteRole, "ioWrite"}, {IoReadTotalRole, "ioReadTotal"},
        {IoWriteTotalRole, "ioWriteTotal"}, {GpuMemRole, "gpuMemMb"}, {AffinityRole, "affinity"},
        {StartedRole, "started"}, {GroupRole, "group"}, {IoAvailableRole, "ioAvailable"},
    };
}

QVariant ProcessModel::data(const QModelIndex &index, int role) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!index.isValid() || index.row() >= view_.size()) return {};
    const Row &r = rows_.at(view_.at(index.row()));
    switch (role) {
    case PidRole: return r.pid;
    case CommRole: return r.comm;
    case NameRole: return r.name;
    case ExeRole: return r.exe;
    case CmdlineRole: return r.cmdline;
    case UserRole: return r.user;
    case UidRole: return r.uid;
    case CpuRole: return r.cpu;
    case MemPercentRole: return r.memPercent;
    case RssRole: return qint64(r.rss);
    case VszRole: return qint64(r.vsz);
    case StateRole: return QString(QChar(r.state));
    case NiceRole: return r.nice;
    case ThreadsRole: return r.threads;
    case PpidRole: return r.ppid;
    case IoReadRole: return r.ioRead;
    case IoWriteRole: return r.ioWrite;
    case IoReadTotalRole: return quint64(r.ioReadTotal);
    case IoWriteTotalRole: return quint64(r.ioWriteTotal);
    case GpuMemRole: return r.gpuMemMb;
    case AffinityRole: return r.affinity;
    case StartedRole: return r.startedMs;
    case GroupRole: return r.group;
    case IoAvailableRole: return r.ioAvailable;
    }
    return {};
}

void ProcessModel::refresh() {
    if (scanWatcher_) return; // one scan at a time; ticks are skipped while busy
    scanWatcher_ = new QFutureWatcher<ScanResult>(this);
    connect(scanWatcher_, &QFutureWatcher<ScanResult>::finished, this, [this] {
        applyScan(scanWatcher_->result());
        scanWatcher_->deleteLater();
        scanWatcher_ = nullptr;
    });
    const double ioElapsed = std::max(0.05, double(ioTimer_.restart()) / 1000.0);
    scanWatcher_->setFuture(QtConcurrent::run(&ProcessModel::scan, source_, prevRows_,
                                              prevTotalTicks_, ioElapsed));
}

// Runs on a QtConcurrent thread — only local/copied state may be touched.
ProcessModel::ScanResult ProcessModel::scan(platform::IProcessSource *source,
                                           QHash<int, Row> prev, quint64 prevTotalTicks,
                                           double ioElapsed) {
    ScanResult res;
    if (!source) return res; // no process accounting here: an empty table, not a fake one

    const platform::ProcessTableSample sample = source->readTable();
    const quint64 totalTicks = sample.totalCpuTicks;
    const quint64 dTotal = prevTotalTicks ? (totalTicks > prevTotalTicks ? totalTicks - prevTotalTicks : 1) : 0;

    // The units come with the table so a counter read against a reloaded kernel cannot be
    // divided by the frequency it was not counted at.
    const double hz = sample.ticksPerSecond > 0 ? double(sample.ticksPerSecond) : 100.0;
    const qint64 pageKb = sample.pageSizeKb > 0 ? sample.pageSizeKb : 4;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    QVector<Row> next;
    next.reserve(sample.processes.size());
    for (const auto &p : sample.processes) {
        Row r;
        r.pid = p.pid;
        r.ppid = p.ppid;
        r.uid = p.uid;
        r.user = p.user;
        r.nice = p.nice;
        r.threads = p.threads;
        r.comm = p.comm;
        r.name = p.comm;
        r.state = p.state;
        r.rss = p.rssPages * pageKb * 1024;
        r.vsz = p.vsizeBytes;
        r.cpuTicks = p.cpuTicks;
        r.affinity = p.affinity;
        r.startedMs = qint64(nowMs - (sample.uptimeSeconds - double(p.startTimeTicks) / hz) * 1000.0);
        r.memPercent = sample.memoryTotalKb ? 100.0 * double(r.rss / 1024) / double(sample.memoryTotalKb) : 0.0;

        // A process whose executable cannot be read is a kernel thread; the table groups by
        // the executable's file name and falls back to the task name when there is none.
        r.exe = p.exe.isEmpty() ? QStringLiteral("[kernel]") : p.exe;
        const QString exeBase = r.exe.section(QLatin1Char('/'), -1);
        r.group = exeBase.isEmpty() ? r.comm : exeBase;
        r.cmdline = p.cmdline;

        if (dTotal && prev.contains(p.pid)) {
            const quint64 prevTicks = prev.value(p.pid).cpuTicks;
            r.cpu = p.cpuTicks >= prevTicks
                        ? 100.0 * double(p.cpuTicks - prevTicks) / double(dTotal) : 0.0;
        } else {
            r.cpu = 0.0; // first sighting: no baseline, don't invent one
        }

        if (p.ioAvailable) {
            r.ioAvailable = true;
            r.ioReadTotal = p.ioReadTotal;
            r.ioWriteTotal = p.ioWriteTotal;
            if (prev.contains(p.pid) && ioElapsed > 0.05) {
                const auto &last = prev.value(p.pid);
                r.ioRead = std::max(0.0, double(r.ioReadTotal - last.ioReadTotal) / ioElapsed);
                r.ioWrite = std::max(0.0, double(r.ioWriteTotal - last.ioWriteTotal) / ioElapsed);
            } else {
                r.ioRead = 0; r.ioWrite = 0;
            }
        }

        // carry GPU memory from the previous cycle across the async gap
        if (prev.contains(p.pid)) r.gpuMemMb = prev.value(p.pid).gpuMemMb;
        next.append(std::move(r));
    }

    res.prev.reserve(next.size());
    for (const auto &r : next) res.prev.insert(r.pid, r);
    res.totalTicks = totalTicks;
    res.rows = std::move(next);
    return res;
}

void ProcessModel::applyScan(const ScanResult &res) {
    QVector<Row> next = res.rows;

    bool sameSet = rows_.size() == next.size();
    if (sameSet) {
        QSet<int> oldPids;
        for (const Row &r : rows_) oldPids.insert(r.pid);
        for (const Row &r : next)
            if (!oldPids.contains(r.pid)) { sameSet = false; break; }
    }

    prevRows_ = res.prev;
    prevTotalTicks_ = res.totalTicks;

    std::lock_guard<std::recursive_mutex> lock(mutex_);
    QVector<int> newView;
    recomputeView(next, newView);

    if (sameSet && !rows_.isEmpty()) {
        QVector<int> oldPids, newPids;
        oldPids.reserve(view_.size());
        for (int ri : view_) oldPids.append(rows_.at(ri).pid);
        newPids.reserve(newView.size());
        for (int ri : newView) newPids.append(next.at(ri).pid);

        if (oldPids == newPids) { // order unchanged: cheap content update
            rows_ = std::move(next);
            emit dataChanged(index(0), index(view_.size() - 1),
                             {CpuRole, MemPercentRole, RssRole, IoReadRole, IoWriteRole,
                              IoReadTotalRole, IoWriteTotalRole, StateRole, ThreadsRole});
        } else if (oldPids.size() == newPids.size()) { // pure reorder: keep scroll
            layoutAboutToBeChanged();
            rows_ = std::move(next);
            view_ = std::move(newView);
            layoutChanged();
        } else {
            beginResetModel();
            rows_ = std::move(next);
            view_ = std::move(newView);
            endResetModel();
            emit countChanged();
        }
        return;
    }
    beginResetModel();
    rows_ = std::move(next);
    view_ = std::move(newView);
    endResetModel();
    emit countChanged();
}

bool ProcessModel::rowVisible(const Row &r) const {
    if (!kindFilter_.isEmpty()) {
        const bool kernel = r.exe.isEmpty() || r.exe == QLatin1String("[kernel]");
        if (kindFilter_ == QLatin1String("apps") && kernel) return false;
        if (kindFilter_ == QLatin1String("kernel") && !kernel) return false;
    }
    if (!userFilter_.isEmpty() && r.user != userFilter_) return false;
    if (!filterText_.isEmpty()) {
        const QString t = filterText_.toLower();
        if (!r.name.toLower().contains(t) && !r.user.toLower().contains(t)
            && !QString::number(r.pid).contains(t) && !r.cmdline.toLower().contains(t))
            return false;
    }
    return true;
}

static QString textRole(const ProcessModel::Row &r, const QString &role) {
    if (role == QLatin1String("name") || role == QLatin1String("comm")) return r.name;
    if (role == QLatin1String("user")) return r.user;
    if (role == QLatin1String("group")) return r.group;
    if (role == QLatin1String("state")) return QString(QChar(r.state));
    if (role == QLatin1String("exe")) return r.exe;
    if (role == QLatin1String("cmdline")) return r.cmdline;
    if (role == QLatin1String("affinity")) return r.affinity;
    return {};
}

void ProcessModel::recomputeView(const QVector<Row> &src, QVector<int> &out) const {
    out.clear();
    out.reserve(src.size());
    for (int i = 0; i < src.size(); ++i)
        if (rowVisible(src.at(i))) out.append(i);

    const QString role = sortRole_;
    const bool desc = sortDescending_;
    // NaN metrics always sort to the end regardless of direction
    auto nanLess = [desc](double a, double b) {
        const bool na = std::isnan(a), nb = std::isnan(b);
        if (na && nb) return false;
        if (na) return !desc;
        if (nb) return desc;
        return desc ? a > b : a < b;
    };
    std::stable_sort(out.begin(), out.end(), [&](int ia, int ib) {
        const Row &a = src.at(ia), &b = src.at(ib);
        if (role == QLatin1String("pid")) return desc ? a.pid > b.pid : a.pid < b.pid;
        if (role == QLatin1String("ppid")) return desc ? a.ppid > b.ppid : a.ppid < b.ppid;
        if (role == QLatin1String("uid")) return desc ? a.uid > b.uid : a.uid < b.uid;
        if (role == QLatin1String("nice")) return desc ? a.nice > b.nice : a.nice < b.nice;
        if (role == QLatin1String("threads")) return desc ? a.threads > b.threads : a.threads < b.threads;
        if (role == QLatin1String("cpu")) return nanLess(a.cpu, b.cpu);
        if (role == QLatin1String("memPercent")) return nanLess(a.memPercent, b.memPercent);
        if (role == QLatin1String("rss")) return desc ? a.rss > b.rss : a.rss < b.rss;
        if (role == QLatin1String("vsz")) return desc ? a.vsz > b.vsz : a.vsz < b.vsz;
        if (role == QLatin1String("started")) return desc ? a.startedMs > b.startedMs : a.startedMs < b.startedMs;
        if (role == QLatin1String("ioRead")) return nanLess(a.ioRead, b.ioRead);
        if (role == QLatin1String("ioWrite")) return nanLess(a.ioWrite, b.ioWrite);
        if (role == QLatin1String("ioReadTotal")) return desc ? a.ioReadTotal > b.ioReadTotal : a.ioReadTotal < b.ioReadTotal;
        if (role == QLatin1String("ioWriteTotal")) return desc ? a.ioWriteTotal > b.ioWriteTotal : a.ioWriteTotal < b.ioWriteTotal;
        if (role == QLatin1String("gpuMemMb")) return nanLess(a.gpuMemMb, b.gpuMemMb);
        const int cmp = QString::compare(textRole(a, role), textRole(b, role), Qt::CaseInsensitive);
        return desc ? cmp > 0 : cmp < 0;
    });
}

void ProcessModel::applyViewLocked() {
    QVector<int> nv;
    recomputeView(rows_, nv);
    const bool sizeChanged = nv.size() != view_.size();
    beginResetModel();
    view_ = std::move(nv);
    endResetModel();
    if (sizeChanged) emit countChanged();
    else emit dataChanged(index(0), index(view_.size() - 1), {});
}

int ProcessModel::rowCount(const QModelIndex &) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return view_.size();
}

int ProcessModel::total() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return rows_.size();
}

QString ProcessModel::sortRole() const { std::lock_guard<std::recursive_mutex> lock(mutex_); return sortRole_; }
bool ProcessModel::sortDescending() const { std::lock_guard<std::recursive_mutex> lock(mutex_); return sortDescending_; }
QString ProcessModel::filterText() const { std::lock_guard<std::recursive_mutex> lock(mutex_); return filterText_; }
QString ProcessModel::userFilter() const { std::lock_guard<std::recursive_mutex> lock(mutex_); return userFilter_; }
QString ProcessModel::kindFilter() const { std::lock_guard<std::recursive_mutex> lock(mutex_); return kindFilter_; }

void ProcessModel::setSortRole(const QString &role) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (sortRole_ == role) return;
    sortRole_ = role;
    applyViewLocked();
}
void ProcessModel::setSortDescending(bool desc) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (sortDescending_ == desc) return;
    sortDescending_ = desc;
    applyViewLocked();
}
void ProcessModel::setFilterText(const QString &text) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (filterText_ == text) return;
    filterText_ = text;
    applyViewLocked();
}
void ProcessModel::setUserFilter(const QString &user) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (userFilter_ == user) return;
    userFilter_ = user;
    applyViewLocked();
}
void ProcessModel::setKindFilter(const QString &kind) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (kindFilter_ == kind) return;
    kindFilter_ = kind;
    applyViewLocked();
}

void ProcessModel::setGpuProcessUsage(const QVariantMap &usage) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (auto &r : rows_) {
        const auto it = usage.constFind(QString::number(r.pid));
        r.gpuMemMb = it == usage.constEnd() ? std::nan("") : it->toMap().value(QStringLiteral("memKb")).toDouble() / 1024.0;
    }
    if (!view_.isEmpty())
        emit dataChanged(index(0), index(view_.size() - 1), {GpuMemRole});
}

// Control operations are one call into the platform each. The message a failure produces
// names that platform's mechanism, so it is written by the backend that owns it.
QString ProcessModel::terminate(int pid, bool force) {
    if (!source_) return QStringLiteral("Process control is unavailable on this platform.");
    return source_->terminate(pid, force);
}

QString ProcessModel::setPriority(int pid, int niceValue) {
    if (!source_) return QStringLiteral("Process control is unavailable on this platform.");
    return source_->setPriority(pid, niceValue);
}

QString ProcessModel::setAffinity(int pid, const QString &cpuList) {
    if (!source_) return QStringLiteral("Process control is unavailable on this platform.");
    return source_->setAffinity(pid, cpuList);
}

QVariantMap ProcessModel::details(int pid) const {
    QVariantMap out;
    if (!source_) return out;
    const QVariantMap extras = source_->readExtras(pid); // empty == the process is gone
    if (extras.isEmpty()) return out;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_); // only guard the snapshot read, not the I/O
        for (const auto &r : rows_)
            if (r.pid == pid) {
            out.insert(QStringLiteral("pid"), r.pid);
            out.insert(QStringLiteral("name"), r.name);
            out.insert(QStringLiteral("exe"), r.exe);
            out.insert(QStringLiteral("cmdline"), r.cmdline);
            out.insert(QStringLiteral("user"), r.user);
            out.insert(QStringLiteral("state"), QString(QChar(r.state)));
            out.insert(QStringLiteral("ppid"), r.ppid);
            out.insert(QStringLiteral("nice"), r.nice);
            out.insert(QStringLiteral("threads"), r.threads);
            out.insert(QStringLiteral("cpu"), r.cpu);
            out.insert(QStringLiteral("memPercent"), r.memPercent);
            out.insert(QStringLiteral("rss"), quint64(r.rss));
            out.insert(QStringLiteral("vsz"), quint64(r.vsz));
            out.insert(QStringLiteral("affinity"), r.affinity);
                out.insert(QStringLiteral("started"), r.startedMs);
                break;
            }
    }
    out.insert(QStringLiteral("cwd"), extras.value(QStringLiteral("cwd")));
    out.insert(QStringLiteral("status"), extras.value(QStringLiteral("status")));
    out.insert(QStringLiteral("cgroup"), extras.value(QStringLiteral("cgroup")));
    out.insert(QStringLiteral("fdCount"), extras.value(QStringLiteral("fdCount")));
    const auto env = extras.value(QStringLiteral("environ")).toMap();
    QVariantMap envOut;
    // Only variables that explain how the process was launched — a game, a Wine prefix,
    // a session type. Everything else in an environment is the user's own.
    static const QStringList whitelist = {
        QStringLiteral("DISPLAY"), QStringLiteral("WAYLAND_DISPLAY"), QStringLiteral("XDG_SESSION_TYPE"),
        QStringLiteral("XDG_CURRENT_DESKTOP"), QStringLiteral("LANG"), QStringLiteral("MANGOHUD"),
        QStringLiteral("MANGOHUD_CONFIG"), QStringLiteral("STEAM_APPID"), QStringLiteral("SteamGameId"),
        QStringLiteral("SteamAppId"), QStringLiteral("WINEPREFIX"), QStringLiteral("WINELOADER"),
        QStringLiteral("PROTON_HOME"), QStringLiteral("PROTON_PATH"), QStringLiteral("LC_ALL"),
    };
    for (const auto &k : whitelist)
        if (env.contains(k)) envOut.insert(k, env.value(k));
    out.insert(QStringLiteral("environ"), envOut);
    return out;
}

QVariantList ProcessModel::groupedSummary() const {
    struct Agg { QString exe; int count = 0; double cpu = 0; qint64 rss = 0; QString user; };
    QHash<QString, Agg> agg;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (const auto &r : rows_) {
        const QString key = QStringLiteral("%1|%2").arg(r.group, r.user);
        auto &a = agg[key];
        if (a.exe.isEmpty()) { a.exe = r.group; a.user = r.user; }
        ++a.count;
        a.cpu += r.cpu;
        a.rss += r.rss;
    }
    QList<Agg> sorted;
    sorted.reserve(agg.size());
    for (const auto &a : agg) sorted.append(a);
    std::sort(sorted.begin(), sorted.end(), [](const Agg &l, const Agg &r) { return l.rss > r.rss; });
    QVariantList out;
    for (const auto &a : std::as_const(sorted))
        out.append(QVariantMap{{QStringLiteral("group"), a.exe}, {QStringLiteral("user"), a.user},
                               {QStringLiteral("count"), a.count}, {QStringLiteral("cpu"), a.cpu},
                               {QStringLiteral("rss"), quint64(a.rss)}});
    return out;
}

QVariantList ProcessModel::processesOfGroup(const QString &group) const {
    QVariantList out;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (const auto &r : rows_)
        if (r.group == group)
            out.append(QVariantMap{{QStringLiteral("pid"), r.pid}, {QStringLiteral("name"), r.name},
                                   {QStringLiteral("user"), r.user}, {QStringLiteral("cpu"), r.cpu},
                                   {QStringLiteral("rss"), quint64(r.rss)}, {QStringLiteral("state"), QString(QChar(r.state))}});
    return out;
}
