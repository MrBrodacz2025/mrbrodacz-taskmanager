#include "HistoryQueryModel.h"
#include "HistoryStore.h"

#include <QDateTime>
#include <QHash>

HistoryQueryModel::HistoryQueryModel(QObject *parent) : QAbstractListModel(parent) {}

QHash<int, QByteArray> HistoryQueryModel::roleNames() const {
    return {
        {TsRole, "ts"},
        {CpuAvgRole, "cpuAvg"}, {CpuMaxRole, "cpuMax"}, {CpuMinRole, "cpuMin"},
        {MemAvgRole, "memAvg"}, {MemMaxRole, "memMax"}, {MemMinRole, "memMin"},
        {GpuAvgRole, "gpuAvg"}, {GpuMaxRole, "gpuMax"}, {GpuMinRole, "gpuMin"},
        {NetAvgRole, "netAvg"}, {NetMaxRole, "netMax"}, {NetMinRole, "netMin"},
        {RowsRole, "samples"},
    };
}

QVariant HistoryQueryModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size()) return {};
    const QVariantMap &m = rows_.at(index.row());
    switch (role) {
    case TsRole: return m.value(QStringLiteral("ts"));
    case CpuAvgRole: return m.value(QStringLiteral("cpu_avg"));
    case CpuMaxRole: return m.value(QStringLiteral("cpu_max"));
    case CpuMinRole: return m.value(QStringLiteral("cpu_min"));
    case MemAvgRole: return m.value(QStringLiteral("mem_avg"));
    case MemMaxRole: return m.value(QStringLiteral("mem_max"));
    case MemMinRole: return m.value(QStringLiteral("mem_min"));
    case GpuAvgRole: return m.value(QStringLiteral("gpu_avg"));
    case GpuMaxRole: return m.value(QStringLiteral("gpu_max"));
    case GpuMinRole: return m.value(QStringLiteral("gpu_min"));
    case NetAvgRole: return m.value(QStringLiteral("net_avg"));
    case NetMaxRole: return m.value(QStringLiteral("net_max"));
    case NetMinRole: return m.value(QStringLiteral("net_min"));
    case RowsRole: return m.value(QStringLiteral("rows"));
    }
    return {};
}

void HistoryQueryModel::setRangeHours(int h) {
    h = (h == 1 || h == 24 || h == 168) ? h : 1;
    if (h == rangeHours_ && !customRange_) return;
    rangeHours_ = h;
    customRange_ = false;
    emit rangeChanged();
    reload();
}

void HistoryQueryModel::setFromMs(qint64 ms) {
    if (ms == fromMs_) return;
    fromMs_ = ms;
    customRange_ = true;
    emit rangeChanged();
    reload();
}

void HistoryQueryModel::setToMs(qint64 ms) {
    if (ms == toMs_) return;
    toMs_ = ms;
    customRange_ = true;
    emit rangeChanged();
    reload();
}

void HistoryQueryModel::setBucketSeconds(int s) {
    s = qBound(5, s, 3600);
    if (s == bucketSeconds_) return;
    bucketSeconds_ = s;
    emit rangeChanged();
    reload();
}

void HistoryQueryModel::setCustomRange(bool v) {
    if (v == customRange_) return;
    customRange_ = v;
    emit rangeChanged();
    reload();
}

void HistoryQueryModel::reload() {
    if (!store_) {
        beginResetModel();
        rows_.clear();
        endResetModel();
        emit countChanged();
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    qint64 from = fromMs_, to = toMs_;
    if (!customRange_ || from <= 0 || to <= 0) {
        to = now;
        from = now - qint64(rangeHours_) * 3600LL * 1000LL;
    }
    const QVariantList buckets = store_->queryBuckets(from, to, bucketSeconds_);
    beginResetModel();
    rows_.clear();
    rows_.reserve(buckets.size());
    for (const QVariant &v : buckets) rows_.append(v.toMap());
    endResetModel();
    emit countChanged();
}

void HistoryQueryModel::refresh() { reload(); }

QVariantList HistoryQueryModel::avgSeries(const QString &metric) const {
    static const QHash<QString, QString> key{
        {QStringLiteral("cpu"), QStringLiteral("cpu_avg")},
        {QStringLiteral("mem"), QStringLiteral("mem_avg")},
        {QStringLiteral("gpu"), QStringLiteral("gpu_avg")},
        {QStringLiteral("net"), QStringLiteral("net_avg")},
    };
    const QString k = key.value(metric);
    QVariantList out;
    if (k.isEmpty()) return out;
    for (const QVariantMap &m : rows_) out.append(m.value(k)); // NULL stays invalid
    return out;
}
