#include "PackageModel.h"

#include <QtConcurrent>
#include <QFutureWatcher>
#include <QProcess>
#include <QDateTime>
#include <QSet>
#include <QRegularExpression>
#include <QStringList>

// ── role plumbing ───────────────────────────────────────────────────────────
QHash<int, QByteArray> PackageModel::roleNames() const {
    return {
        {NameRole, "name"},         {VersionRole, "version"},   {ArchRole, "arch"},
        {SummaryRole, "summary"},   {SizeRole, "sizeKb"},       {OriginRole, "origin"},
        {InstallEpochRole, "installEpoch"}, {SecurityRole, "security"},
    };
}

QVariant PackageModel::data(const QModelIndex &index, int role) const {
    const int s = src(index.row());
    if (s < 0) return {};
    const Package &p = all_.at(s);
    switch (role) {
    case Qt::DisplayRole: return p.name;
    case NameRole: return p.name;
    case VersionRole: return p.version;
    case ArchRole: return p.arch;
    case SummaryRole: return p.summary;
    case SizeRole: return p.sizeKb;
    case OriginRole: return p.origin;
    case InstallEpochRole: return p.installEpoch;
    case SecurityRole: return p.security;
    }
    return {};
}

// ── construction ────────────────────────────────────────────────────────────
PackageModel::PackageModel(QObject *parent) : QAbstractListModel(parent) {
    scanWatcher_ = new QFutureWatcher<ScanResult>(this);
    connect(scanWatcher_, &QFutureWatcher<ScanResult>::finished, this, [this] {
        const ScanResult r = scanWatcher_->result();
        beginResetModel();
        all_ = r.packages;
        flatpakCount_ = r.flatpak;
        totalInstalled_ = all_.size();
        lastError_ = r.error;
        rebuildView();
        endResetModel();
        setBusy(false);
        emit countChanged();
    });
    advisoryWatcher_ = new QFutureWatcher<QStringList>(this);
    connect(advisoryWatcher_, &QFutureWatcher<QStringList>::finished, this, [this] {
        const QStringList adv = advisoryWatcher_->result();
        QSet<QString> names(adv.cbegin(), adv.cend());
        int flagged = 0;
        for (auto &p : all_)
            if (names.contains(p.name)) { p.security = true; ++flagged; }
        securityUpdates_ = adv.size();
        lastCheck_ = QDateTime::currentSecsSinceEpoch();
        setCheckingUpdates(false);
        beginResetModel();
        rebuildView();
        endResetModel();
        emit countChanged();
    });
}

PackageModel::~PackageModel() {
    if (scanWatcher_ && scanWatcher_->isRunning()) scanWatcher_->cancel();
    if (advisoryWatcher_ && advisoryWatcher_->isRunning()) advisoryWatcher_->cancel();
}

void PackageModel::setBusy(bool b) { if (busy_ != b) { busy_ = b; emit busyChanged(); } }
void PackageModel::setCheckingUpdates(bool b) { if (checkBusy_ != b) { checkBusy_ = b; emit checkingUpdatesChanged(); } }

// ── async inventory (worker thread — no QObject member writes, no signals) ───
PackageModel::ScanResult PackageModel::scan() {
    ScanResult r;

    QProcess rpm;
    rpm.start(QStringLiteral("rpm"), {QStringLiteral("-qa"), QStringLiteral("--qf"),
        QStringLiteral("%{NAME}\t%{VERSION}-%{RELEASE}\t%{ARCH}\t%{SIZE}\t%{INSTALLTIME}\t%{SUMMARY}\n")});
    if (rpm.waitForStarted(4000) && rpm.waitForFinished(30000)) {
        const auto lines = QString::fromUtf8(rpm.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const auto f = line.split(QLatin1Char('\t'));
            if (f.size() < 5 || f.at(0).isEmpty()) continue;
            Package p;
            p.name = f.at(0);
            p.version = f.value(1);
            p.arch = f.value(2);
            p.sizeKb = f.value(3).toLongLong() / 1024;      // rpm SIZE is bytes
            p.installEpoch = f.value(4).toLongLong();
            p.summary = f.value(5);
            p.origin = QStringLiteral("rpm");
            r.packages.append(p);
        }
    } else {
        r.error = QStringLiteral("rpm query failed");
    }

    QProcess fp;
    fp.start(QStringLiteral("flatpak"), {QStringLiteral("list"), QStringLiteral("--app"),
        QStringLiteral("--columns=name,application,version,size")});
    if (fp.waitForStarted(4000) && fp.waitForFinished(15000)) {
        const auto lines = QString::fromUtf8(fp.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const auto f = line.split(QLatin1Char('\t'));
            if (f.size() < 2 || f.at(1).isEmpty()) continue;
            Package p;
            p.name = f.at(1);                 // application id
            p.summary = f.at(0);              // human name
            p.version = f.value(2);
            p.sizeKb = 0;                      // flatpak size column is text ("621,9 MB") — leave unset
            p.origin = QStringLiteral("flatpak");
            p.installEpoch = 0;
            r.packages.append(p);
            ++r.flatpak;
        }
    }
    return r;
}

QStringList PackageModel::securityAdvisoryPkgs() {
    QStringList pkgs;
    QProcess dnf;
    // dnf5 syntax confirmed on this host (§3): `dnf advisory list --security`.
    dnf.start(QStringLiteral("dnf"), {QStringLiteral("advisory"), QStringLiteral("list"),
                                      QStringLiteral("--security")});
    if (!dnf.waitForStarted(4000) || !dnf.waitForFinished(120000)) return pkgs;
    const auto lines = QString::fromUtf8(dnf.readAllStandardOutput()).split(QLatin1Char('\n'));
    // Lines look like "<advisory-id> <severity> <pkgname-...> ...". Best-effort:
    // harvest tokens that contain a version dash. Failure yields empty (honest).
    for (const QString &line : lines) {
        for (const QString &tok : line.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            QRegularExpression re(QStringLiteral("^[A-Za-z0-9._+]+-[0-9][^-]*-[^-\\s]+$"));
            if (re.match(tok).hasMatch()) {
                QString n = tok;
                const int firstDash = n.indexOf(QLatin1Char('-'));
                if (firstDash > 0) n = n.left(firstDash); // strip -version-release
                if (!n.isEmpty() && !pkgs.contains(n)) pkgs << n;
            }
        }
    }
    return pkgs;
}

void PackageModel::refresh() {
    if (busy_ || (scanWatcher_ && scanWatcher_->isRunning())) return;
    setBusy(true);
    scanWatcher_->setFuture(QtConcurrent::run(&PackageModel::scan));
}

void PackageModel::checkUpdates() {
    if (checkBusy_ || (advisoryWatcher_ && advisoryWatcher_->isRunning())) return;
    if (all_.isEmpty()) return;                // need an inventory first
    setCheckingUpdates(true);
    advisoryWatcher_->setFuture(QtConcurrent::run(&PackageModel::securityAdvisoryPkgs));
}

// ── view (filter + sort in C++) ────────────────────────────────────────────
void PackageModel::rebuildView() {
    view_.clear();
    view_.reserve(all_.size());
    const QString t = filterText_.toLower();
    for (int i = 0; i < all_.size(); ++i) {
        const Package &p = all_.at(i);
        if (origin_ == QLatin1String("rpm") && p.origin != QLatin1String("rpm")) continue;
        if (origin_ == QLatin1String("flatpak") && p.origin != QLatin1String("flatpak")) continue;
        if (origin_ == QLatin1String("security") && !p.security) continue;
        if (!t.isEmpty() && !p.name.toLower().contains(t) && !p.summary.toLower().contains(t))
            continue;
        view_.append(i);
    }
    std::sort(view_.begin(), view_.end(), [this](int a, int b) {
        const Package &x = all_.at(a);
        const Package &y = all_.at(b);
        int cmp = 0;
        if (sortKey_ == QLatin1String("size")) cmp = x.sizeKb < y.sizeKb ? -1 : (x.sizeKb > y.sizeKb ? 1 : 0);
        else if (sortKey_ == QLatin1String("origin")) cmp = QString::compare(x.origin, y.origin);
        else cmp = QString::compare(x.name, y.name, Qt::CaseInsensitive);
        if (cmp == 0) cmp = QString::compare(x.name, y.name, Qt::CaseInsensitive);
        return sortAscending_ ? cmp < 0 : cmp > 0;
    });
}

void PackageModel::setFilterText(const QString &t) { if (filterText_ == t) return; filterText_ = t; beginResetModel(); rebuildView(); endResetModel(); emit filtersChanged(); emit countChanged(); }
void PackageModel::setOrigin(const QString &o) { if (origin_ == o) return; origin_ = o; beginResetModel(); rebuildView(); endResetModel(); emit filtersChanged(); emit countChanged(); }
void PackageModel::setSortKey(const QString &k) { if (sortKey_ == k) return; sortKey_ = k; beginResetModel(); rebuildView(); endResetModel(); emit sortChanged(); emit countChanged(); }
void PackageModel::setSortAscending(bool a) { if (sortAscending_ == a) return; sortAscending_ = a; beginResetModel(); rebuildView(); endResetModel(); emit sortChanged(); emit countChanged(); }

QString PackageModel::nameAt(int viewIndex) const {
    if (viewIndex < 0 || viewIndex >= view_.size()) return {};
    return all_.at(view_.at(viewIndex)).name;
}

QVariantMap PackageModel::detailsAt(int viewIndex) const {
    QVariantMap m;
    if (viewIndex < 0 || viewIndex >= view_.size()) return m;
    const Package &p = all_.at(view_.at(viewIndex));
    m[QStringLiteral("name")] = p.name;
    m[QStringLiteral("version")] = p.version;
    m[QStringLiteral("arch")] = p.arch;
    m[QStringLiteral("summary")] = p.summary;
    m[QStringLiteral("sizeKb")] = p.sizeKb;
    m[QStringLiteral("origin")] = p.origin;
    m[QStringLiteral("security")] = p.security;
    m[QStringLiteral("installEpoch")] = p.installEpoch;
    return m;
}

void PackageModel::checkRemoval(const QString &packageName) {
    if (packageName.isEmpty()) { emit removalChecked(packageName, false, 0, {}); return; }
    // Read-only reverse-dependency query on a worker; never mutates the model.
    const QString name = packageName;
    QtConcurrent::run([this, name] {
        QStringList deps;
        QProcess q;
        q.start(QStringLiteral("dnf"), {QStringLiteral("repoquery"), QStringLiteral("--whatrequires"),
                                        QStringLiteral("--quiet"), name});
        bool ok = q.waitForStarted(4000) && q.waitForFinished(60000);
        if (ok) {
            const auto lines = QString::fromUtf8(q.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &l : lines) {
                QString d = l.section(QLatin1Char('-'), 0, 0).trimmed();
                if (!d.isEmpty() && d != name && !deps.contains(d)) deps << d;
                if (deps.size() >= 200) break;
            }
        }
        // Marshal the signal back onto the GUI thread via a queued invocation.
        QMetaObject::invokeMethod(this, [this, name, ok, deps] {
            emit removalChecked(name, ok, deps.size(), deps);
        }, Qt::QueuedConnection);
    });
}
