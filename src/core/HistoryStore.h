#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVector>

#include <functional>

class HistoryQueryModel;

// Long-history persistence (docs/EXPANSION_PLAN.md §5.6). The single writer of
// the local performance history, stored in SQLite via Qt6::Sql / QSQLITE.
//
// Contract:
//  - Path ~/.local/share/MrBrodacz/TaskManager/history.db (same identity as the
//    INI config). If the DB cannot be opened persistence is disabled and the
//    state is exposed — the app never crashes and never fabricates rows.
//  - One raw sample per `sampleSeconds` (default 5 s), written batched in a
//    single transaction per flush, never per tick.
//  - NULL means "unavailable", never 0. A metric the collector reports as
//    absent (negative sentinel / invalid QVariant) is stored as SQL NULL.
//  - Tiered retention: 1 h raw -> 24 h 1-minute rollup -> 7 d 10-minute rollup.
//    A prune pass runs on every flush.
//  - Size cap (Settings.historyMaxMb) enforced via PRAGMA page_size*page_count.
class HistoryStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY availableChanged)
    Q_PROPERTY(QString databasePath READ databasePath NOTIFY availableChanged)
    Q_PROPERTY(qint64 rowCount READ rowCount NOTIFY statsChanged)
    Q_PROPERTY(qint64 sizeBytes READ sizeBytes NOTIFY statsChanged)
    Q_PROPERTY(HistoryQueryModel *query READ query CONSTANT)

public:
    explicit HistoryStore(QObject *parent = nullptr);
    ~HistoryStore() override;

    // Sample-map keys (double values; an invalid QVariant / negative sentinel
    // from a collector is recorded as SQL NULL).
    static const QString kCpu;      // %
    static const QString kMem;      // %
    static const QString kSwap;     // %
    static const QString kGpu;      // %
    static const QString kVram;     // %
    static const QString kNetRx;    // KiB/s
    static const QString kNetTx;    // KiB/s
    static const QString kDiskRead; // KiB/s
    static const QString kDiskWrite;// KiB/s
    static const QString kCpuTemp;  // degC
    static const QString kGpuTemp;  // degC
    static const QString kGpuWatt;  // W

    bool available() const { return available_; }
    bool enabled() const { return enabled_; }
    QString lastError() const { return lastError_; }
    QString databasePath() const { return dbPath_; }
    qint64 rowCount() const { return rowCount_; }
    qint64 sizeBytes() const { return sizeBytes_; }
    HistoryQueryModel *query() const { return query_; }

    void setEnabled(bool on);
    void setSampleSeconds(int s);
    void setRetentionHours(int h);   // 1 | 24 | 168 — raw-retention horizon
    void setMaxMb(int mb);
    void setFlushIntervalMs(int ms);
    // Relocate the DB file. Only honoured before the first open() (tests point it
    // at a temp path so they never touch the user's real history.db).
    void setDatabasePath(const QString &path);

    // The collector-side provider SystemMonitor installs so HistoryStore can
    // subscribe to the existing tick without knowing the collector types.
    void setProvider(std::function<QVariantMap()> provider);

    // Default on-disk location (~/.local/share/MrBrodacz/TaskManager/history.db).
    static QString defaultDatabasePath();

    // Opens (or reopens) the database. Idempotent. Returns the new available().
    Q_INVOKABLE bool open();
    void close();

    // Throttled entry point: records at most one row per sampleSeconds.
    Q_INVOKABLE void record(qint64 tsMs, const QVariantMap &values);
    // Unthrottled raw insert (used by the retention tests and by record()).
    void addPendingRow(qint64 tsMs, const QVariantMap &values);
    // Writes pending rows in one transaction, then prunes + enforces the cap.
    Q_INVOKABLE void flush();
    // Bucketed ranged read (1 h / 24 h / 7 d / custom). Returns one map per
    // bucket: {ts, cpu_avg,cpu_min,cpu_max, mem_*, gpu_*, net_*} (NULL -> absent).
    Q_INVOKABLE QVariantList queryBuckets(qint64 fromMs, qint64 toMs, int bucketSeconds);

public slots:
    // Driven by SystemMonitor::ticked: samples on the configured cadence and
    // flushes on the configured interval. No-op when unavailable/disabled.
    void onTick();

signals:
    void availableChanged();
    void enabledChanged();
    void statsChanged();

private:
    bool ensureSchema();
    void prune();
    void enforceSizeCap();
    void refreshStats();
    qint64 dbBytes() const;

    QString dbPath_;
    QString connName_;
    QString lastError_;
    bool available_ = false;
    bool enabled_ = true;
    bool opened_ = false;

    int sampleSeconds_ = 5;
    int retentionHours_ = 24;
    int maxMb_ = 200;
    int flushIntervalMs_ = 10000;

    qint64 lastSampleMs_ = 0;
    qint64 lastFlushMs_ = 0;
    qint64 rowCount_ = 0;
    qint64 sizeBytes_ = 0;

    struct Pending { qint64 ts; QVariantMap values; };
    QVector<Pending> pending_;

    std::function<QVariantMap()> provider_;
    HistoryQueryModel *query_ = nullptr;
};
