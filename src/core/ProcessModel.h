#pragma once

#include <QAbstractListModel>
#include <QVariant>
#include <QElapsedTimer>
#include <QHash>
#include <QVector>

#include <mutex>

template <class T> class QFutureWatcher;
namespace platform { class IProcessSource; }

// Live process list built from the platform's process table. Collection runs on the sampler
// thread; view filtering/sorting for the process table lives here because the Qt 6.10+ QML
// SortFilterProxyModel cannot express multi-role text search.
class ProcessModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged) // rows after filter
    Q_PROPERTY(int total READ total NOTIFY countChanged)    // all rows
    Q_PROPERTY(QString sortRole READ sortRole WRITE setSortRole NOTIFY countChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY countChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY countChanged)
    Q_PROPERTY(QString userFilter READ userFilter WRITE setUserFilter NOTIFY countChanged)
    Q_PROPERTY(QString kindFilter READ kindFilter WRITE setKindFilter NOTIFY countChanged)

public:
    enum Roles {
        PidRole = Qt::UserRole + 1, CommRole, NameRole, ExeRole, CmdlineRole,
        UserRole, UidRole, CpuRole, MemPercentRole, RssRole, VszRole,
        StateRole, NiceRole, ThreadsRole, PpidRole,
        IoReadRole, IoWriteRole, IoReadTotalRole, IoWriteTotalRole,
        GpuMemRole, AffinityRole, StartedRole, GroupRole, IoAvailableRole,
    };

    struct Row {
        int pid = 0, ppid = 0, uid = 0, nice = 0, threads = 0;
        QString comm, name, exe, cmdline, user, group, affinity;
        char state = '?';
        double cpu = 0.0, memPercent = 0.0;
        qint64 rss = 0, vsz = 0;
        double ioRead = std::nan(""), ioWrite = std::nan("");
        quint64 ioReadTotal = 0, ioWriteTotal = 0;
        double gpuMemMb = std::nan("");
        bool ioAvailable = false;
        quint64 cpuTicks = 0;
        qint64 startedMs = 0;
    };

    // The source is borrowed from platform::Platform and may be null, in which case the
    // table stays empty and every control operation reports that it is unavailable.
    explicit ProcessModel(platform::IProcessSource *source, QObject *parent = nullptr);

    int rowCount(const QModelIndex & = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QVector<Row> &rows() const { return rows_; }
    int total() const;
    QString sortRole() const;
    bool sortDescending() const;
    QString filterText() const;
    QString userFilter() const;
    QString kindFilter() const;

public slots:
    void refresh();
    void setGpuProcessUsage(const QVariantMap &usage);

    // Control operations — return empty string on success, error message otherwise.
    Q_INVOKABLE QString terminate(int pid, bool force);
    Q_INVOKABLE QString setPriority(int pid, int niceValue);
    Q_INVOKABLE QString setAffinity(int pid, const QString &cpuList); // e.g. "0-7,12"
    Q_INVOKABLE QVariantMap details(int pid) const;
    Q_INVOKABLE QVariantList groupedSummary() const;
    Q_INVOKABLE QVariantList processesOfGroup(const QString &group) const;

    void setSortRole(const QString &role);
    void setSortDescending(bool desc);
    void setFilterText(const QString &text);
    void setUserFilter(const QString &user);
    void setKindFilter(const QString &kind);

signals:
    void countChanged();

private:
    struct ScanResult {
        QVector<Row> rows;
        QHash<int, Row> prev;      // snapshot for the next cycle's deltas
        quint64 totalTicks = 0;
    };
    // Reading the whole table runs on a QtConcurrent thread; the model itself stays
    // on the GUI thread so QML bindings may connect to its notify signals.
    static ScanResult scan(platform::IProcessSource *source, QHash<int, Row> prev,
                           quint64 prevTotalTicks, double ioElapsed);
    void applyScan(const ScanResult &res);

    void recomputeView(const QVector<Row> &src, QVector<int> &out) const;
    bool rowVisible(const Row &r) const;
    void applyViewLocked();

    QVector<Row> rows_;
    platform::IProcessSource *source_;
    QVector<int> view_;                    // rows_ indices in display order
    mutable std::recursive_mutex mutex_; // views may re-enter rowCount/data on signal
    QString sortRole_ = QStringLiteral("cpu");
    bool sortDescending_ = true;
    QString filterText_, userFilter_, kindFilter_;
    QHash<int, Row> prevRows_;       // previous snapshot, for CPU%/IO deltas
    QElapsedTimer ioTimer_;
    QFutureWatcher<ScanResult> *scanWatcher_ = nullptr;
    quint64 prevTotalTicks_ = 0;
};
