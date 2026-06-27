#include "upper_monitor/TelemetryHistoryStore.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <cmath>

namespace {

constexpr qint64 kNowMs = 1000000;

bool nearValue(double actual, double expected)
{
    return std::fabs(actual - expected) < 0.001;
}

class StatsWriter {
public:
    explicit StatsWriter(const QString& databasePath)
        : connectionName_(QStringLiteral("stats_writer_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
    {
        database_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
        database_.setDatabaseName(databasePath);
        opened_ = database_.open();
    }

    ~StatsWriter()
    {
        if (database_.isValid()) {
            database_.close();
        }

        database_ = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName_);
    }

    bool isOpen() const
    {
        return opened_;
    }

    bool insert(qint64 timestampMs,
                double throughputFps,
                double errorRatePercent,
                double crcErrorRatePercent,
                int maxQueueLength)
    {
        QSqlQuery query(database_);
        query.prepare(QStringLiteral(
            "INSERT INTO telemetry_stats "
            "(timestamp_ms, throughput_fps, error_rate_percent, crc_error_rate_percent, "
            "queue_length, max_queue_length, average_queue_length, resync_count) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
        query.addBindValue(timestampMs);
        query.addBindValue(throughputFps);
        query.addBindValue(errorRatePercent);
        query.addBindValue(crcErrorRatePercent);
        query.addBindValue(maxQueueLength);
        query.addBindValue(maxQueueLength);
        query.addBindValue(maxQueueLength);
        query.addBindValue(0);
        return query.exec();
    }

private:
    QString connectionName_;
    QSqlDatabase database_;
    bool opened_ = false;
};

} // namespace

class TelemetryHistoryStoreTests : public QObject {
    Q_OBJECT

private slots:
    void emptyStatsReturnInvalidWindows();
    void queryStatsSummariesUsesWindowedAggregates();
};

void TelemetryHistoryStoreTests::emptyStatsReturnInvalidWindows()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TelemetryHistoryStore store;
    QVERIFY(store.initialize(dir.filePath(QStringLiteral("telemetry_history.db"))));

    const QVector<TelemetryStatsSummary> summaries = store.queryStatsSummaries(kNowMs);

    QCOMPARE(summaries.size(), 3);
    QCOMPARE(summaries[0].windowMinutes, 1);
    QCOMPARE(summaries[1].windowMinutes, 5);
    QCOMPARE(summaries[2].windowMinutes, 10);
    QVERIFY(!summaries[0].valid);
    QVERIFY(!summaries[1].valid);
    QVERIFY(!summaries[2].valid);
}

void TelemetryHistoryStoreTests::queryStatsSummariesUsesWindowedAggregates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString databasePath = dir.filePath(QStringLiteral("telemetry_history.db"));

    TelemetryHistoryStore store;
    QVERIFY(store.initialize(databasePath));

    StatsWriter writer(databasePath);
    QVERIFY(writer.isOpen());
    QVERIFY(writer.insert(kNowMs - 10000, 20.0, 2.0, 1.0, 4));
    QVERIFY(writer.insert(kNowMs - 50000, 30.0, 4.0, 3.0, 6));
    QVERIFY(writer.insert(kNowMs - 120000, 10.0, 8.0, 4.0, 12));
    QVERIFY(writer.insert(kNowMs - 540000, 40.0, 10.0, 5.0, 20));
    QVERIFY(writer.insert(kNowMs - 700000, 100.0, 100.0, 100.0, 100));

    const QVector<TelemetryStatsSummary> summaries = store.queryStatsSummaries(kNowMs);

    QCOMPARE(summaries.size(), 3);
    QVERIFY(summaries[0].valid);
    QVERIFY(nearValue(summaries[0].avgPacketsPerSecond, 25.0));
    QVERIFY(nearValue(summaries[0].avgErrorRatePercent, 3.0));
    QVERIFY(nearValue(summaries[0].avgCrcErrorRatePercent, 2.0));
    QCOMPARE(summaries[0].maxQueueLength, 6);

    QVERIFY(summaries[1].valid);
    QVERIFY(nearValue(summaries[1].avgPacketsPerSecond, 20.0));
    QVERIFY(nearValue(summaries[1].avgErrorRatePercent, 14.0 / 3.0));
    QVERIFY(nearValue(summaries[1].avgCrcErrorRatePercent, 8.0 / 3.0));
    QCOMPARE(summaries[1].maxQueueLength, 12);

    QVERIFY(summaries[2].valid);
    QVERIFY(nearValue(summaries[2].avgPacketsPerSecond, 25.0));
    QVERIFY(nearValue(summaries[2].avgErrorRatePercent, 6.0));
    QVERIFY(nearValue(summaries[2].avgCrcErrorRatePercent, 3.25));
    QCOMPARE(summaries[2].maxQueueLength, 20);
}

QTEST_MAIN(TelemetryHistoryStoreTests)

#include "TelemetryHistoryStoreTests.moc"
