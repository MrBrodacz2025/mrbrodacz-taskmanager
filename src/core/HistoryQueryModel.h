#pragma once

#include <QAbstractListModel>
#include <QVariantList>
#include <QVariantMap>

class HistoryStore;

// QML-facing bucketed reader over the history store (docs/EXPANSION_PLAN.md §5.6).
// Pages never run SQL themselves; they bind to this model. A range is either a
// preset (1 h / 24 h / 7 d) or a custom [fromMs, toMs]. Each row is one time
// bucket with min/max/avg for cpu / mem / gpu / net; absent metrics are
// QVariant() (never 0), so the UI can render a "gap" instead of a fake value.
class HistoryQueryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int rangeHours READ rangeHours WRITE setRangeHours NOTIFY rangeChanged)
    Q_PROPERTY(qint64 fromMs READ fromMs WRITE setFromMs NOTIFY rangeChanged)
    Q_PROPERTY(qint64 toMs READ toMs WRITE setToMs NOTIFY rangeChanged)
    Q_PROPERTY(int bucketSeconds READ bucketSeconds WRITE setBucketSeconds NOTIFY rangeChanged)
    Q_PROPERTY(bool customRange READ customRange WRITE setCustomRange NOTIFY rangeChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool hasData READ hasData NOTIFY countChanged)

public:
    enum Roles {
        TsRole = Qt::UserRole + 1,
        CpuAvgRole, CpuMaxRole, CpuMinRole,
        MemAvgRole, MemMaxRole, MemMinRole,
        GpuAvgRole, GpuMaxRole, GpuMinRole,
        NetAvgRole, NetMaxRole, NetMinRole,
        RowsRole,
    };

    explicit HistoryQueryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex & = {}) const override { return rows_.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int rangeHours() const { return rangeHours_; }
    qint64 fromMs() const { return fromMs_; }
    qint64 toMs() const { return toMs_; }
    int bucketSeconds() const { return bucketSeconds_; }
    bool customRange() const { return customRange_; }
    bool hasData() const { return !rows_.isEmpty(); }

    void setStore(HistoryStore *store) { store_ = store; }

public slots:
    void setRangeHours(int h);
    void setFromMs(qint64 ms);
    void setToMs(qint64 ms);
    void setBucketSeconds(int s);
    void setCustomRange(bool v);
    // Re-runs the ranged SELECT and republishes the bucket rows.
    Q_INVOKABLE void refresh();
    // Convenience for sparkline bindings: the avg series for one metric key
    // ("cpu" | "mem" | "gpu" | "net").
    Q_INVOKABLE QVariantList avgSeries(const QString &metric) const;

signals:
    void rangeChanged();
    void countChanged();

private:
    void reload();

    HistoryStore *store_ = nullptr;
    QVector<QVariantMap> rows_;
    int rangeHours_ = 1;
    int bucketSeconds_ = 60;
    qint64 fromMs_ = 0;
    qint64 toMs_ = 0;
    bool customRange_ = false;
};
