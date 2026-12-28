#include "HistoryStore.h"
#include "HistoryQueryModel.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

const QString HistoryStore::kCpu = QStringLiteral("cpu");
const QString HistoryStore::kMem = QStringLiteral("mem");
const QString HistoryStore::kSwap = QStringLiteral("swap");
const QString HistoryStore::kGpu = QStringLiteral("gpu");
const QString HistoryStore::kVram = QStringLiteral("vram");
const QString HistoryStore::kNetRx = QStringLiteral("net_rx");
const QString HistoryStore::kNetTx = QStringLiteral("net_tx");
const QString HistoryStore::kDiskRead = QStringLiteral("disk_read");
const QString HistoryStore::kDiskWrite = QStringLiteral("disk_write");
const QString HistoryStore::kCpuTemp = QStringLiteral("cpu_temp");
const QString HistoryStore::kGpuTemp = QStringLiteral("gpu_temp");
const QString HistoryStore::kGpuWatt = QStringLiteral("gpu_watt");

namespace {

// A metric is "unavailable" when the provider gave no value or the collector's
// negative absent-sentinel. It is stored as SQL NULL — never 0.
QVariant toRealOrNull(const QVariant &v) {
    if (!v.isValid() || v.isNull()) return {};
    bool ok = false;
    const double d = v.toDouble(&ok);
    if (!ok || d < 0.0) return {};
    return d;
}

// Total throughput for the rollup's single `net` series: rx+tx of whatever is
// present; NULL only when both directions are absent.
QString netExpr() {
    return QStringLiteral(
        "CASE WHEN net_rx IS NULL AND net_tx IS NULL THEN NULL "
        "ELSE COALESCE(net_rx,0)+COALESCE(net_tx,0) END");
}

} // namespace

HistoryStore::HistoryStore(QObject *parent)
    : QObject(parent),
      connName_(QStringLiteral("mtm_history_%1")
                    .arg(reinterpret_cast<quintptr>(this), 0, 16)) {
    dbPath_ = defaultDatabasePath();
    query_ = new HistoryQueryModel(this);
    query_->setStore(this);
}

HistoryStore::~HistoryStore() {
    if (!pending_.isEmpty() && available_)
        flush();
    close();
}

QString HistoryStore::defaultDatabasePath() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.local/share");
    // Match the config identity (org MrBrodacz / app TaskManager).
    return base + QStringLiteral("/MrBrodacz/TaskManager/history.db");
}

void HistoryStore::setEnabled(bool on) {
    if (enabled_ == on) return;
    enabled_ = on;
    emit enabledChanged();
    if (on) open();
}

void HistoryStore::setSampleSeconds(int s) {
    sampleSeconds_ = qBound(1, s, 300);
}

void HistoryStore::setRetentionHours(int h) {
    retentionHours_ = (h == 1 || h == 24 || h == 168) ? h : 24;
    if (available_) flush();
}

void HistoryStore::setMaxMb(int mb) {
    maxMb_ = qBound(1, mb, 8192); // product bound (20–2048) is enforced in SettingsController
}

void HistoryStore::setDatabasePath(const QString &path) {
    if (opened_ || path.isEmpty()) return; // relocation only before first open
    dbPath_ = path;
}

void HistoryStore::setFlushIntervalMs(int ms) {
    flushIntervalMs_ = qBound(1000, ms, 120000);
}

void HistoryStore::setProvider(std::function<QVariantMap()> provider) {
    provider_ = std::move(provider);
}

bool HistoryStore::open() {
    if (opened_) return available_;
    opened_ = true;
    if (!enabled_) { available_ = false; return false; }

    if (!QDir().mkpath(QFileInfo(dbPath_).absolutePath())) {
        lastError_ = QStringLiteral("Cannot create history directory");
        available_ = false;
        emit availableChanged();
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName_);
    db.setDatabaseName(dbPath_);
    // Open lazily per use; keep the connection object cached by name.
    if (!db.open()) {
        lastError_ = db.lastError().text();
        qWarning("HistoryStore: SQLite open failed (%s) — persistence disabled",
                 qUtf8Printable(lastError_));
        QSqlDatabase::removeDatabase(connName_);
        available_ = false;
        emit availableChanged();
        return false;
    }

    QSqlQuery q(db);
    q.exec(QStringLiteral("PRAGMA journal_mode=DELETE"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    if (!ensureSchema()) {
        lastError_ = QStringLiteral("History schema creation failed");
        db.close();
        QSqlDatabase::removeDatabase(connName_);
        available_ = false;
        emit availableChanged();
        return false;
    }

    q.exec(QStringLiteral(
        "INSERT INTO meta(key,value) VALUES('schema_version','1') "
        "ON CONFLICT(key) DO UPDATE SET value='1'"));

    available_ = true;
    lastError_.clear();
    refreshStats();
    emit availableChanged();
    return true;
}

void HistoryStore::close() {
    if (QSqlDatabase::contains(connName_)) {
        {
            QSqlDatabase db = QSqlDatabase::database(connName_, /*open=*/false);
            if (db.isOpen()) db.close();
        }
        QSqlDatabase::removeDatabase(connName_);
    }
    opened_ = false;
    available_ = false;
}

bool HistoryStore::ensureSchema() {
    QSqlDatabase db = QSqlDatabase::database(connName_);
    QSqlQuery q(db);
    const char *ddl[] = {
        "CREATE TABLE IF NOT EXISTS sample("
        " ts INTEGER NOT NULL,"
        " cpu REAL, mem REAL, swap REAL, gpu REAL, vram REAL,"
        " net_rx REAL, net_tx REAL, disk_read REAL, disk_write REAL,"
        " cpu_temp REAL, gpu_temp REAL, gpu_watt REAL,"
        " PRIMARY KEY(ts))",
        "CREATE INDEX IF NOT EXISTS ix_sample_ts ON sample(ts)",
        // Two rollup granularities share one table, distinguished by `step`
        // (60 = 1-minute, 600 = 10-minute). Composite key keeps them separate.
        "CREATE TABLE IF NOT EXISTS rollup("
        " bucket INTEGER NOT NULL,"
        " step INTEGER NOT NULL DEFAULT 60,"
        " cpu_avg REAL, cpu_max REAL, cpu_min REAL,"
        " mem_avg REAL, mem_max REAL, mem_min REAL,"
        " gpu_avg REAL, gpu_max REAL, gpu_min REAL,"
        " net_avg REAL, net_max REAL, net_min REAL,"
        " rows INTEGER,"
        " PRIMARY KEY(bucket, step))",
        "CREATE TABLE IF NOT EXISTS meta(key TEXT PRIMARY KEY, value TEXT)",
    };
    for (const char *sql : ddl)
        if (!q.exec(QLatin1String(sql))) {
            lastError_ = q.lastError().text();
            qWarning("HistoryStore schema: %s", qUtf8Printable(lastError_));
            return false;
        }
    return true;
}

void HistoryStore::addPendingRow(qint64 tsMs, const QVariantMap &values) {
    Pending p;
    p.ts = tsMs;
    p.values = values;
    pending_.append(p);
}

void HistoryStore::record(qint64 tsMs, const QVariantMap &values) {
    if (!enabled_) return;
    if (!available_ && !open()) return;
    if (lastSampleMs_ && tsMs - lastSampleMs_ < sampleSeconds_ * 1000LL) return;
    lastSampleMs_ = tsMs;
    addPendingRow(tsMs, values);
}

void HistoryStore::onTick() {
    if (!enabled_) return;
    if (!available_ && !open()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!lastSampleMs_ || now - lastSampleMs_ >= sampleSeconds_ * 1000LL) {
        if (provider_) record(now, provider_());
    }
    if (!pending_.isEmpty() && (now - lastFlushMs_ >= flushIntervalMs_))
        flush();
}

void HistoryStore::flush() {
    if (!available_ || pending_.isEmpty()) return;
    QSqlDatabase db = QSqlDatabase::database(connName_);
    if (!db.transaction()) {
        lastError_ = db.lastError().text();
        return;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO sample"
        " (ts,cpu,mem,swap,gpu,vram,net_rx,net_tx,disk_read,disk_write,cpu_temp,gpu_temp,gpu_watt)"
        " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    for (const Pending &p : pending_) {
        q.bindValue(0, p.ts);
        q.bindValue(1, toRealOrNull(p.values.value(kCpu)));
        q.bindValue(2, toRealOrNull(p.values.value(kMem)));
        q.bindValue(3, toRealOrNull(p.values.value(kSwap)));
        q.bindValue(4, toRealOrNull(p.values.value(kGpu)));
        q.bindValue(5, toRealOrNull(p.values.value(kVram)));
        q.bindValue(6, toRealOrNull(p.values.value(kNetRx)));
        q.bindValue(7, toRealOrNull(p.values.value(kNetTx)));
        q.bindValue(8, toRealOrNull(p.values.value(kDiskRead)));
        q.bindValue(9, toRealOrNull(p.values.value(kDiskWrite)));
        q.bindValue(10, toRealOrNull(p.values.value(kCpuTemp)));
        q.bindValue(11, toRealOrNull(p.values.value(kGpuTemp)));
        q.bindValue(12, toRealOrNull(p.values.value(kGpuWatt)));
        if (!q.exec()) {
            lastError_ = q.lastError().text();
            db.rollback();
            return;
        }
    }
    if (!db.commit()) {
        lastError_ = db.lastError().text();
        db.rollback();
        return;
    }
    pending_.clear();
    lastFlushMs_ = QDateTime::currentMSecsSinceEpoch();

    QSqlQuery m(db);
    m.exec(QStringLiteral(
        "INSERT INTO meta(key,value) VALUES('last_flush',?)"
        " ON CONFLICT(key) DO UPDATE SET value=excluded.value")
        .replace(QStringLiteral("?"), QString::number(lastFlushMs_)));

    prune();
    enforceSizeCap();
    refreshStats();
    emit statsChanged();
}

void HistoryStore::prune() {
    if (!available_) return;
    QSqlDatabase db = QSqlDatabase::database(connName_);
    const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
    const qint64 rawCutoff = nowSec - 3600;              // keep 1 h raw
    const qint64 minCutoff = nowSec - 24 * 3600;         // keep 24 h of 1-min rollups
    const qint64 coarseCutoff = nowSec - qint64(retentionHours_) * 3600;

    db.transaction();
    QSqlQuery q(db);

    // 1) raw older than 1 h -> 1-minute rollup, then delete the raw rows.
    q.exec(QStringLiteral(
        "INSERT OR REPLACE INTO rollup"
        " (bucket,step,cpu_avg,cpu_max,cpu_min,mem_avg,mem_max,mem_min,"
        "  gpu_avg,gpu_max,gpu_min,net_avg,net_max,net_min,rows)"
        " SELECT ts/1000/60, 60,"
        "  AVG(cpu),MAX(cpu),MIN(cpu),"
        "  AVG(mem),MAX(mem),MIN(mem),"
        "  AVG(gpu),MAX(gpu),MIN(gpu),"
        "  AVG(%1),MAX(%1),MIN(%1),"
        "  COUNT(*)"
        " FROM sample WHERE ts/1000 < %2 GROUP BY ts/1000/60")
        .arg(netExpr()).arg(rawCutoff));
    q.exec(QStringLiteral("DELETE FROM sample WHERE ts/1000 < %1").arg(rawCutoff));

    // 2) 1-minute rollups older than 24 h -> 10-minute rollup, then delete them.
    q.exec(QStringLiteral(
        "INSERT OR REPLACE INTO rollup"
        " (bucket,step,cpu_avg,cpu_max,cpu_min,mem_avg,mem_max,mem_min,"
        "  gpu_avg,gpu_max,gpu_min,net_avg,net_max,net_min,rows)"
        " SELECT bucket/10, 600,"
        "  SUM(cpu_avg*rows)/SUM(rows),MAX(cpu_max),MIN(cpu_min),"
        "  SUM(mem_avg*rows)/SUM(rows),MAX(mem_max),MIN(mem_min),"
        "  SUM(gpu_avg*rows)/SUM(rows),MAX(gpu_max),MIN(gpu_min),"
        "  SUM(net_avg*rows)/SUM(rows),MAX(net_max),MIN(net_min),"
        "  SUM(rows)"
        " FROM rollup WHERE step=60 AND bucket*60 < %1 GROUP BY bucket/10")
        .arg(minCutoff));
    q.exec(QStringLiteral("DELETE FROM rollup WHERE step=60 AND bucket*60 < %1").arg(minCutoff));

    // 3) drop the coarsest tier beyond the user retention horizon.
    q.exec(QStringLiteral("DELETE FROM rollup WHERE step=600 AND bucket*600 < %1").arg(coarseCutoff));

    db.commit();
}

qint64 HistoryStore::dbBytes() const {
    QSqlDatabase db = QSqlDatabase::database(connName_);
    QSqlQuery q(db);
    int page_size = 0, page_count = 0;
    if (q.exec(QStringLiteral("PRAGMA page_size")) && q.next()) page_size = q.value(0).toInt();
    if (q.exec(QStringLiteral("PRAGMA page_count")) && q.next()) page_count = q.value(0).toInt();
    return static_cast<qint64>(page_size) * page_count;
}

void HistoryStore::enforceSizeCap() {
    if (!available_) return;
    const qint64 cap = static_cast<qint64>(maxMb_) * 1024 * 1024;
    qint64 bytes = dbBytes();
    if (bytes <= cap) return;

    QSqlDatabase db = QSqlDatabase::database(connName_);
    bool logged = false;
    // Tighten oldest-first until under the cap or nothing coarse remains. Each
    // pass drops the oldest fifth (by rowid) of the most granular populated tier,
    // then VACUUMs so page_count actually shrinks (a bare DELETE leaves the file
    // size unchanged and would make this loop never converge).
    for (int pass = 0; pass < 40 && bytes > cap; ++pass) {
        db.transaction();
        QSqlQuery q(db);
        bool removed = false;
        if (q.exec(QStringLiteral(
                "DELETE FROM sample WHERE rowid IN (SELECT rowid FROM sample ORDER BY ts ASC"
                " LIMIT (SELECT MAX(1, COUNT(*)/5) FROM sample))")) && q.numRowsAffected() > 0)
            removed = true;
        else if (q.exec(QStringLiteral(
                "DELETE FROM rollup WHERE step=60 AND rowid IN (SELECT rowid FROM rollup"
                " WHERE step=60 ORDER BY bucket ASC LIMIT (SELECT MAX(1, COUNT(*)/5) FROM rollup WHERE step=60))")))
            removed = q.numRowsAffected() > 0;
        else if (q.exec(QStringLiteral(
                "DELETE FROM rollup WHERE step=600 AND rowid IN (SELECT rowid FROM rollup"
                " WHERE step=600 ORDER BY bucket ASC LIMIT (SELECT MAX(1, COUNT(*)/5) FROM rollup WHERE step=600))")))
            removed = q.numRowsAffected() > 0;
        db.commit();

        if (!logged) {
            qInfo("HistoryStore: over %d MB cap (%lld bytes) — pruning oldest history",
                  maxMb_, static_cast<long long>(bytes));
            logged = true;
        }
        if (!removed) break;
        // DELETE frees pages inside the file but does not shrink it, so
        // page_count (and therefore dbBytes) would stay over the cap forever.
        // VACUUM (outside the transaction) reclaims them so the loop converges.
        QSqlQuery vac(db);
        vac.exec(QStringLiteral("VACUUM"));
        bytes = dbBytes();
    }
}

void HistoryStore::refreshStats() {
    if (!available_) { rowCount_ = 0; sizeBytes_ = 0; return; }
    QSqlDatabase db = QSqlDatabase::database(connName_);
    QSqlQuery q(db);
    qint64 total = 0;
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM sample")) && q.next()) total += q.value(0).toLongLong();
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM rollup")) && q.next()) total += q.value(0).toLongLong();
    rowCount_ = total;
    sizeBytes_ = dbBytes();
}

QVariantList HistoryStore::queryBuckets(qint64 fromMs, qint64 toMs, int bucketSeconds) {
    if (!available_ && !open()) return {};
    if (bucketSeconds <= 0) bucketSeconds = 60;
    QSqlDatabase db = QSqlDatabase::database(connName_);
    const qint64 spanSec = (toMs - fromMs) / 1000;

    // Pick the cheapest source that still covers the requested span:
    //  - span <= 1 h  -> raw sample
    //  - span <= 24 h -> 1-minute rollup
    //  - otherwise    -> 10-minute rollup
    QString sql;
    const qint64 b = bucketSeconds;
    if (spanSec <= 3600) {
        sql = QStringLiteral(
            "SELECT (ts/1000/%3)*%3*1000 AS ts,"
            " AVG(cpu) cpu_avg,MAX(cpu) cpu_max,MIN(cpu) cpu_min,"
            " AVG(mem) mem_avg,MAX(mem) mem_max,MIN(mem) mem_min,"
            " AVG(gpu) gpu_avg,MAX(gpu) gpu_max,MIN(gpu) gpu_min,"
            " AVG(%4) net_avg,MAX(%4) net_max,MIN(%4) net_min,"
            " COUNT(*) rows FROM sample WHERE ts BETWEEN %1 AND %2 GROUP BY ts/1000/%3 ORDER BY ts")
            .arg(fromMs).arg(toMs).arg(b).arg(netExpr());
    } else {
        const int step = spanSec <= 24 * 3600 ? 60 : 600;
        const qint64 bFrom = fromMs / 1000 / step, bTo = toMs / 1000 / step;
        const qint64 bBucket = qMax<qint64>(1, b / step);
        sql = QStringLiteral(
            "SELECT (bucket/%4)*%4*%5*1000 AS ts,"
            " SUM(cpu_avg*rows)/SUM(rows) cpu_avg,MAX(cpu_max) cpu_max,MIN(cpu_min) cpu_min,"
            " SUM(mem_avg*rows)/SUM(rows) mem_avg,MAX(mem_max) mem_max,MIN(mem_min) mem_min,"
            " SUM(gpu_avg*rows)/SUM(rows) gpu_avg,MAX(gpu_max) gpu_max,MIN(gpu_min) gpu_min,"
            " SUM(net_avg*rows)/SUM(rows) net_avg,MAX(net_max) net_max,MIN(net_min) net_min,"
            " SUM(rows) rows FROM rollup WHERE step=%3 AND bucket BETWEEN %1 AND %2"
            " GROUP BY bucket/%4 ORDER BY bucket")
            .arg(bFrom).arg(bTo).arg(step).arg(bBucket).arg(step);
    }

    QVariantList out;
    QSqlQuery q(db);
    if (!q.exec(sql)) {
        lastError_ = q.lastError().text();
        return out;
    }
    while (q.next()) {
        QVariantMap m;
        m.insert(QStringLiteral("ts"), q.value(0));
        m.insert(QStringLiteral("cpu_avg"), q.value(1));
        m.insert(QStringLiteral("cpu_max"), q.value(2));
        m.insert(QStringLiteral("cpu_min"), q.value(3));
        m.insert(QStringLiteral("mem_avg"), q.value(4));
        m.insert(QStringLiteral("mem_max"), q.value(5));
        m.insert(QStringLiteral("mem_min"), q.value(6));
        m.insert(QStringLiteral("gpu_avg"), q.value(7));
        m.insert(QStringLiteral("gpu_max"), q.value(8));
        m.insert(QStringLiteral("gpu_min"), q.value(9));
        m.insert(QStringLiteral("net_avg"), q.value(10));
        m.insert(QStringLiteral("net_max"), q.value(11));
        m.insert(QStringLiteral("net_min"), q.value(12));
        m.insert(QStringLiteral("rows"), q.value(13));
        out.append(m);
    }
    return out;
}
