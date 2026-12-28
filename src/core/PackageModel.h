#pragma once

#include <QAbstractListModel>
#include <QVariantList>

template <class T> class QFutureWatcher;

// Installed-software inventory (docs/EXPANSION_PLAN.md mockup 06, §5.2, §5.3
// class E/F). Sources actually available on this host (§3):
//  * `rpm -qa --queryformat …`  → 2817 packages (name/version/arch/size/summary)
//  * `flatpak list --app …`     → user flatpak apps
//  * `dnf advisory list --security` (dnf5 syntax) → pending security updates.
// The inventory is class E (≈10 min + manual refresh) and the security advisory
// pass is class F (network, ≈60 min + manual only) — both run on a single
// QtConcurrent worker via the ProcessModel pattern, never on the GUI thread and
// never on a start-up timer.
//
// Filtering/sorting stay in C++ through a view_ index array (ServiceModel.h:104
// pattern) — the project deliberately avoids QML SortFilterProxyModel, which
// broke under Qt 6.10/6.12. Removal is NOT executed here: `checkRemoval()` only
// runs the read-only reverse-dependency query and the page routes an accepted
// removal through PolkitRunner, so this model never escalates privileges itself.
class PackageModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int totalInstalled READ totalInstalled NOTIFY countChanged)
    Q_PROPERTY(int flatpakCount READ flatpakCount NOTIFY countChanged)
    Q_PROPERTY(int securityUpdates READ securityUpdates NOTIFY countChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool checkingUpdates READ checkingUpdates NOTIFY checkingUpdatesChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filtersChanged)
    Q_PROPERTY(QString origin READ origin WRITE setOrigin NOTIFY filtersChanged) // all|rpm|flatpak
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending WRITE setSortAscending NOTIFY sortChanged)
    Q_PROPERTY(qint64 lastCheckEpoch READ lastCheckEpoch NOTIFY countChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY countChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1, VersionRole, ArchRole, SummaryRole,
        SizeRole, OriginRole, InstallEpochRole, SecurityRole
    };

    explicit PackageModel(QObject *parent = nullptr);
    ~PackageModel() override;

    int rowCount(const QModelIndex & = {}) const override { return view_.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int totalInstalled() const { return totalInstalled_; }
    int flatpakCount() const { return flatpakCount_; }
    int securityUpdates() const { return securityUpdates_; }
    bool busy() const { return busy_; }
    bool checkingUpdates() const { return checkBusy_; }
    QString filterText() const { return filterText_; }
    QString origin() const { return origin_; }
    QString sortKey() const { return sortKey_; }
    bool sortAscending() const { return sortAscending_; }
    qint64 lastCheckEpoch() const { return lastCheck_; }
    QString lastError() const { return lastError_; }

public slots:
    void refresh();               // rpm + flatpak inventory (async)
    void checkUpdates();          // dnf security advisories (async, manual)
    void setFilterText(const QString &t);
    void setOrigin(const QString &o);
    void setSortKey(const QString &k);
    void setSortAscending(bool a);

    Q_INVOKABLE QString nameAt(int viewIndex) const;
    Q_INVOKABLE QVariantMap detailsAt(int viewIndex) const;
    // Read-only reverse-dependency probe before a removal is offered.
    Q_INVOKABLE void checkRemoval(const QString &packageName);
    // Packages that would satisfy the search term (exact-first) for the dialog.
    Q_INVOKABLE int rowCount2() const { return view_.size(); }

signals:
    void countChanged();
    void busyChanged();
    void checkingUpdatesChanged();
    void filtersChanged();
    void sortChanged();
    // ok=false on query failure; `dependents` is the whatrequires list (capped).
    void removalChecked(const QString &name, bool ok, int dependentCount, const QStringList &dependents);

private:
    struct Package {
        QString name, version, arch, summary, origin; // origin: "rpm" | "flatpak"
        qint64 sizeKb = 0;
        qint64 installEpoch = 0;
        bool security = false;
    };
    struct ScanResult {
        QVector<Package> packages;
        int flatpak = 0;
        QString error;
    };

    static ScanResult scan();                 // worker: rpm + flatpak
    static QStringList securityAdvisoryPkgs(); // worker: dnf advisory (may be empty)

    void setBusy(bool b);
    void setCheckingUpdates(bool b);
    int src(int viewIndex) const { return view_.at(viewIndex); }
    void rebuildView();

    QVector<Package> all_;
    QVector<int> view_;
    QString filterText_, origin_ = QStringLiteral("all"), sortKey_ = QStringLiteral("name");
    bool sortAscending_ = true;
    int totalInstalled_ = 0, flatpakCount_ = 0, securityUpdates_ = 0;
    bool busy_ = false, checkBusy_ = false;
    qint64 lastCheck_ = 0;
    QString lastError_;
    QFutureWatcher<ScanResult> *scanWatcher_ = nullptr;
    QFutureWatcher<QStringList> *advisoryWatcher_ = nullptr;
};
