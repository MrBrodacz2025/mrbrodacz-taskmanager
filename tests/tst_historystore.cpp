// Unit tests for the SQLite long-history store (docs/EXPANSION_PLAN.md §5.6):
// schema creation, NULL-vs-0 round-trip, tiered retention/prune, size-cap cap.
// The store is pointed at a temp file so these never touch the user's history.db.
#include "core/HistoryStore.h"

#include <QtTest>

#include <QDateTime>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariantMap>

class TestHistoryStore : public QObject {
    Q_OBJECT

private:
    // Build a store bound to a fresh temp DB. The caller keeps the returned
    // QTemporaryDir alive for the duration of the test. Assertions happen in the
    // slots (QVERIFY would be invalid inside this value-returning helper).
    static HistoryStore *makeStore(QTemporaryDir &dir) {
        auto *s = new HistoryStore;
        s->setDatabasePath(dir.filePath(QStringLiteral("history.db")));
        s->setEnabled(true); // constructor default is enabled; open() runs lazily
        return s;
    }

    static QVariantMap sample(double cpu, double gpu) {
        QVariantMap m;
        m.insert(HistoryStore::kCpu, cpu);
        m.insert(HistoryStore::kGpu, gpu); // negative == unavailable -> NULL
        return m;
    }

    // All twelve metrics present -> a full ~130-byte row, used to overflow the cap.
    static QVariantMap sampleFull(int i) {
        QVariantMap m;
        m.insert(HistoryStore::kCpu, 20.0 + (i % 50));
        m.insert(HistoryStore::kMem, 40.0 + (i % 40));
        m.insert(HistoryStore::kSwap, 5.0 + (i % 10));
        m.insert(HistoryStore::kGpu, 10.0 + (i % 80));
        m.insert(HistoryStore::kVram, 20.0 + (i % 60));
        m.insert(HistoryStore::kNetRx, 100.0 + i);
        m.insert(HistoryStore::kNetTx, 50.0 + i);
        m.insert(HistoryStore::kDiskRead, 1000.0 + i);
        m.insert(HistoryStore::kDiskWrite, 800.0 + i);
        m.insert(HistoryStore::kCpuTemp, 40.0 + (i % 40));
        m.insert(HistoryStore::kGpuTemp, 35.0 + (i % 45));
        m.insert(HistoryStore::kGpuWatt, 20.0 + (i % 150));
        return m;
    }

    // Read a single scalar from the store's file on an independent connection.
    static QVariant readScalar(const QString &path, const QString &sql) {
        const QString name = QStringLiteral("tst_%1").arg(QDateTime::currentMSecsSinceEpoch());
        QVariant out;
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
            db.setDatabaseName(path);
            if (db.open()) {
                QSqlQuery q(db);
                if (q.exec(sql) && q.next()) out = q.value(0);
            }
            // db + q must be destroyed before removeDatabase or Qt warns.
        }
        QSqlDatabase::removeDatabase(name);
        return out;
    }

private slots:
    void schemaIsCreated() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        HistoryStore *store = makeStore(dir);
        QVERIFY(store->open());
        QVERIFY(store->available());

        const QSet<QString> want = {QStringLiteral("sample"), QStringLiteral("rollup"),
                                    QStringLiteral("meta")};
        QSet<QString> have;
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("tst_schema"));
            db.setDatabaseName(dir.filePath(QStringLiteral("history.db")));
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table'")));
            while (q.next()) have.insert(q.value(0).toString());
        } // db + q go out of scope before removal
        QSqlDatabase::removeDatabase(QStringLiteral("tst_schema"));

        QVERIFY2(have == want, qPrintable(QStringLiteral("tables: %1").arg(QStringList(have.values()).join(','))));

        // index required by §5.6 also present
        QCOMPARE(readScalar(dir.filePath(QStringLiteral("history.db")),
                            QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='index' AND name='ix_sample_ts'")).toInt(), 1);
        delete store;
    }

    void absentMetricIsStoredAsNullNotZero() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        HistoryStore *store = makeStore(dir);
        QVERIFY(store->open());
        QVERIFY(store->available());

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        store->addPendingRow(now, sample(50.0, -1.0)); // cpu present, gpu absent
        store->flush();

        const QString file = dir.filePath(QStringLiteral("history.db"));
        // Raw row keeps the distinction: cpu == 50, gpu IS NULL.
        QCOMPARE(readScalar(file, QStringLiteral("SELECT cpu FROM sample")).toDouble(), 50.0);
        QVERIFY(readScalar(file, QStringLiteral("SELECT gpu FROM sample")).isNull());
        QCOMPARE(readScalar(file, QStringLiteral("SELECT COUNT(*) FROM sample WHERE gpu IS NULL")).toInt(), 1);

        // The bucketed read surfaces the same NULL as an absent QVariant.
        const QVariantList buckets = store->queryBuckets(now - 60000, now + 1000, 60);
        QCOMPARE(buckets.size(), 1);
        const QVariantMap b = buckets.first().toMap();
        QCOMPARE(b.value(QStringLiteral("cpu_avg")).toDouble(), 50.0);
        QVERIFY(b.value(QStringLiteral("gpu_avg")).isNull());

        delete store;
    }

    void oldRawSamplesRollUpAndPrune() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        HistoryStore *store = makeStore(dir);
        QVERIFY(store->open());
        QVERIFY(store->available());

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        store->addPendingRow(now, sample(70.0, 10.0));                    // fresh -> stays raw
        store->addPendingRow(now - 2LL * 3600 * 1000, sample(30.0, 5.0)); // 2 h old -> rollup

        store->setRetentionHours(24);
        store->flush();

        const QString file = dir.filePath(QStringLiteral("history.db"));
        // The >1 h raw row was aggregated into a rollup and removed from `sample`.
        const qint64 oneHourAgoMs = now - 3600LL * 1000;
        QCOMPARE(readScalar(file, QStringLiteral("SELECT COUNT(*) FROM sample WHERE ts < %1").arg(oneHourAgoMs)).toInt(), 0);
        QCOMPARE(readScalar(file, QStringLiteral("SELECT COUNT(*) FROM sample")).toInt(), 1);
        QVERIFY(readScalar(file, QStringLiteral("SELECT COUNT(*) FROM rollup WHERE step=60")).toInt() >= 1);

        // A <=24 h span is served from the 1-minute rollups (step=60) and still
        // covers the pruned hour.
        const QVariantList wide = store->queryBuckets(now - 20LL * 3600 * 1000, now + 1000, 3600);
        QVERIFY2(!wide.isEmpty(), "expected a rollup bucket covering the pruned hour");

        delete store;
    }

    void sizeCapTrimsOldestData() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        HistoryStore *store = makeStore(dir);
        QVERIFY(store->open());
        QVERIFY(store->available());
        store->setMaxMb(1); // tiny cap so the rows below overflow it

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        constexpr int kRows = 20000;
        for (int i = 0; i < kRows; ++i) {
            // ~80 ms apart -> all ~26 min old, so prune keeps them raw and only the
            // size cap trims. Distinct ts per row (no PK collapse).
            const qint64 ts = now - qint64(kRows - i) * 80LL;
            store->addPendingRow(ts, sampleFull(i));
        }
        store->flush();

        const qint64 capBytes = 1LL * 1024 * 1024;
        // After VACUUM-backed trimming the file is back under (or near) the cap,
        // and strictly fewer rows remain than were inserted.
        QVERIFY2(store->sizeBytes() <= capBytes * 3 / 2,
                 qPrintable(QStringLiteral("sizeBytes=%1").arg(store->sizeBytes())));
        QVERIFY(store->rowCount() < kRows);
        QVERIFY(store->rowCount() > 0);

        delete store;
    }
};

QTEST_GUILESS_MAIN(TestHistoryStore)
#include "tst_historystore.moc"
