#pragma once

#include "platform/PlatformTypes.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QVariant>
#include <QVariantMap>
#include <QStringList>
#include <QVector>

namespace platform { class IServiceSource; }

// Service units, in the manager's own scopes ("system" and the user's own). Asking the system
// manager to start or stop a unit is where the desktop's authorization prompt appears, on the
// platforms that have one. The heavy per-unit numbers — process id, memory, start time — are
// fetched asynchronously for running services only, so a refresh stays cheap, and the service
// manager itself is spoken to through IServiceSource so nothing here names a bus.
//
// The class name and the state words it compares ("active", "failed") are the contract of that
// interface rather than of one manager; a backend for another service controller maps to them.
class ServiceModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString scope READ scope WRITE setScope NOTIFY scopeChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filtersChanged)
    Q_PROPERTY(QString stateFilter READ stateFilter WRITE setStateFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending WRITE setSortAscending NOTIFY sortChanged)
    Q_PROPERTY(int autoRefreshMs READ autoRefreshMs WRITE setAutoRefreshMs NOTIFY autoRefreshMsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY operationFinished)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countChanged)
    Q_PROPERTY(int inactiveCount READ inactiveCount NOTIFY countChanged)
    Q_PROPERTY(int failedCount READ failedCount NOTIFY countChanged)
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1, DescriptionRole, LoadRole, ActiveRole, SubRole,
        UnitFileRole, ObjectPathRole, PidRole, MemoryRole, UptimeRole,
        FragmentRole, TypeRole, StateKeyRole
    };

    explicit ServiceModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex & = {}) const override { return view_.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString scope() const { return scope_; }
    QString filterText() const { return filterText_; }
    QString stateFilter() const { return stateFilter_; }
    QString sortKey() const { return sortKey_; }
    bool sortAscending() const { return sortAscending_; }
    int autoRefreshMs() const { return autoRefreshMs_; }
    bool busy() const { return busy_; }
    QString lastError() const { return lastError_; }
    int activeCount() const { return activeCount_; }
    int inactiveCount() const { return inactiveCount_; }
    int failedCount() const { return failedCount_; }
    QVariantMap details() const { return details_; }

public slots:
    void setScope(const QString &s);
    void setFilterText(const QString &t);
    void setStateFilter(const QString &s);
    void setSortKey(const QString &k);
    void setSortAscending(bool a);
    void setAutoRefreshMs(int ms);
    void refresh();

    Q_INVOKABLE QString start(int index);
    Q_INVOKABLE QString stop(int index);
    Q_INVOKABLE QString restart(int index);
    Q_INVOKABLE QString enable(int index);
    Q_INVOKABLE QString disable(int index);
    Q_INVOKABLE void loadDetails(int index);
    Q_INVOKABLE QString unitDetails(int index);   // legacy text dump

    // UI guards: which actions make sense right now, and whether a stop needs a warning.
    Q_INVOKABLE bool canStart(int index) const;
    Q_INVOKABLE bool canStop(int index) const;
    Q_INVOKABLE bool isCritical(int index) const;
    Q_INVOKABLE QString nameAt(int index) const;

signals:
    void scopeChanged();
    void busyChanged();
    void operationFinished(bool ok, const QString &message);
    void countChanged();
    void filtersChanged();
    void sortChanged();
    void autoRefreshMsChanged();
    void detailsChanged();

private:
    struct Unit {
        QString name, description, load, active, sub, unitFile, objectPath, fragment, type;
        qint64 pid = 0;
        qint64 memory = -1;
        qint64 startedUs = 0;
    };

    int src(int viewIndex) const;
    void rebuildView();
    void applyCounts();
    void sortView();
    void setBusy(bool b);
    void enrich();
    void enrichNext();
    bool dispatch(platform::UnitAction action, int index);
    void appendMissingServices(QVector<Unit> &next, const QSet<QString> &present,
                               const platform::ServiceListing &listing);

    // Null only where the platform has no service manager; the table then reports the
    // unavailable state instead of an empty list of units.
    platform::IServiceSource *services_ = nullptr;
    QStringList criticalHints_;
    QVector<Unit> units_;
    QHash<QString, Unit> remembered_; // services seen in ListUnits this session
    QVector<int> view_;         // filtered + sorted indices into units_
    QHash<int, int> srcToView_; // source row → view row (for progressive updates)
    QVector<int> pending_;      // source rows still awaiting property fetch
    QTimer timer_;
    QVariantMap details_;
    QString filterText_, stateFilter_, sortKey_;
    QString scope_ = QStringLiteral("system");
    QString lastError_;
    int activeCount_ = 0, inactiveCount_ = 0, failedCount_ = 0;
    int enrichCursor_ = 0;
    int autoRefreshMs_ = 0;
    bool sortAscending_ = true;
    bool busy_ = false;
};
