#include "upper_monitor/TelemetryHistoryStore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QVariantMap>
#include <QUuid>
#include <QDebug>

namespace {

constexpr int kMillisecondsPerMinute = 60 * 1000;
constexpr int kSummaryWindows[] = {1, 5, 10};

} // namespace

TelemetryHistoryStore::TelemetryHistoryStore(QObject* parent)
    : QObject(parent),
      connectionName_(QStringLiteral("telemetry_history_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces))),
      initialized_(false)
{
}

TelemetryHistoryStore::~TelemetryHistoryStore()
{
    if (database_.isValid()) {
        database_.close();
    }

    database_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_);
}

bool TelemetryHistoryStore::initialize(const QString& databasePath)
{
    QFileInfo info(databasePath);
    QDir dir(info.absolutePath());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        qWarning() << "create telemetry history directory failed:" << info.absolutePath();
        return false;
    }

    database_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    database_.setDatabaseName(QDir::cleanPath(databasePath));

    if (!database_.open()) {
        qWarning() << "open telemetry history database failed:" << database_.lastError().text();
        return false;
    }

    initialized_ = createTables();
    if (initialized_) {
        refreshStatsSummaries();
    }
    return initialized_;
}

QVariantList TelemetryHistoryStore::statsSummaries() const
{
    return statsSummaries_;
}

QVector<TelemetryStatsSummary> TelemetryHistoryStore::queryStatsSummaries(qint64 nowMs) const
{
    QVector<TelemetryStatsSummary> summaries;
    summaries.reserve(3);

    if (!initialized_) {
        return summaries;
    }

    for (int windowMinutes : kSummaryWindows) {
        TelemetryStatsSummary summary;
        summary.windowMinutes = windowMinutes;

        QSqlQuery query(database_);
        query.prepare(QStringLiteral(
            "SELECT AVG(throughput_fps), AVG(error_rate_percent), "
            "AVG(crc_error_rate_percent), MAX(max_queue_length), COUNT(*) "
            "FROM telemetry_stats "
            "WHERE timestamp_ms >= ? AND timestamp_ms <= ?"));
        query.addBindValue(nowMs - static_cast<qint64>(windowMinutes) * kMillisecondsPerMinute);
        query.addBindValue(nowMs);

        if (query.exec() && query.next()) {
            const int sampleCount = query.value(4).toInt();
            summary.valid = sampleCount > 0;
            if (summary.valid) {
                summary.avgPacketsPerSecond = query.value(0).toDouble();
                summary.avgErrorRatePercent = query.value(1).toDouble();
                summary.avgCrcErrorRatePercent = query.value(2).toDouble();
                summary.maxQueueLength = query.value(3).toInt();
            }
        } else {
            qWarning() << "query telemetry stats summary failed:" << query.lastError().text();
        }

        summaries.push_back(summary);
    }

    return summaries;
}

void TelemetryHistoryStore::onPacketReceived(const agv_protocol::AgvPacket& packet)
{
    if (!initialized_) {
        return;
    }

    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "INSERT INTO telemetry_history "
        "(timestamp_ms, device_id, pos_x, pos_y, yaw, battery_level, wheel_fl, wheel_fr, wheel_rl, wheel_rr) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    query.addBindValue(static_cast<int>(packet.device_id));
    query.addBindValue(packet.pos_x);
    query.addBindValue(packet.pos_y);
    query.addBindValue(packet.yaw);
    query.addBindValue(packet.battery_level);
    query.addBindValue(packet.wheel_speeds[0]);
    query.addBindValue(packet.wheel_speeds[1]);
    query.addBindValue(packet.wheel_speeds[2]);
    query.addBindValue(packet.wheel_speeds[3]);

    if (!query.exec()) {
        qWarning() << "insert telemetry history failed:" << query.lastError().text();
    }
}

void TelemetryHistoryStore::onStatsUpdated(double throughputFps,
                                           double errorRatePercent,
                                           double crcErrorRatePercent,
                                           int queueLength,
                                           int maxQueueLength,
                                           double averageQueueLength,
                                           qulonglong resyncCount)
{
    if (!initialized_) {
        return;
    }

    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "INSERT INTO telemetry_stats "
        "(timestamp_ms, throughput_fps, error_rate_percent, crc_error_rate_percent, "
        "queue_length, max_queue_length, average_queue_length, resync_count) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    query.addBindValue(throughputFps);
    query.addBindValue(errorRatePercent);
    query.addBindValue(crcErrorRatePercent);
    query.addBindValue(queueLength);
    query.addBindValue(maxQueueLength);
    query.addBindValue(averageQueueLength);
    query.addBindValue(QVariant::fromValue(static_cast<qlonglong>(resyncCount)));

    if (!query.exec()) {
        qWarning() << "insert telemetry stats failed:" << query.lastError().text();
        return;
    }

    refreshStatsSummaries();
}

bool TelemetryHistoryStore::createTables()
{
    QSqlQuery query(database_);
    const bool historyOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS telemetry_history ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "timestamp_ms INTEGER NOT NULL,"
        "device_id INTEGER NOT NULL,"
        "pos_x REAL NOT NULL,"
        "pos_y REAL NOT NULL,"
        "yaw REAL NOT NULL,"
        "battery_level REAL NOT NULL,"
        "wheel_fl REAL NOT NULL,"
        "wheel_fr REAL NOT NULL,"
        "wheel_rl REAL NOT NULL,"
        "wheel_rr REAL NOT NULL"
        ")"));

    if (!historyOk) {
        qWarning() << "create telemetry history table failed:" << query.lastError().text();
        return false;
    }

    const bool statsOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS telemetry_stats ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "timestamp_ms INTEGER NOT NULL,"
        "throughput_fps REAL NOT NULL,"
        "error_rate_percent REAL NOT NULL,"
        "crc_error_rate_percent REAL NOT NULL,"
        "queue_length INTEGER NOT NULL,"
        "max_queue_length INTEGER NOT NULL,"
        "average_queue_length REAL NOT NULL,"
        "resync_count INTEGER NOT NULL"
        ")"));

    if (!statsOk) {
        qWarning() << "create telemetry stats table failed:" << query.lastError().text();
    }

    return statsOk;
}

void TelemetryHistoryStore::refreshStatsSummaries()
{
    statsSummaries_ = toVariantList(queryStatsSummaries(QDateTime::currentMSecsSinceEpoch()));
    emit statsSummariesChanged();
}

QVariantList TelemetryHistoryStore::toVariantList(const QVector<TelemetryStatsSummary>& summaries)
{
    QVariantList values;
    values.reserve(summaries.size());

    for (const TelemetryStatsSummary& summary : summaries) {
        QVariantMap item;
        item.insert(QStringLiteral("windowMinutes"), summary.windowMinutes);
        item.insert(QStringLiteral("avgPacketsPerSecond"), summary.avgPacketsPerSecond);
        item.insert(QStringLiteral("avgErrorRatePercent"), summary.avgErrorRatePercent);
        item.insert(QStringLiteral("avgCrcErrorRatePercent"), summary.avgCrcErrorRatePercent);
        item.insert(QStringLiteral("maxQueueLength"), summary.maxQueueLength);
        item.insert(QStringLiteral("valid"), summary.valid);
        values.push_back(item);
    }

    return values;
}
