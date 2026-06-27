#ifndef UPPER_MONITOR_TELEMETRY_HISTORY_STORE_H
#define UPPER_MONITOR_TELEMETRY_HISTORY_STORE_H

#include "protocol.h"

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QVariantList>
#include <QVector>

struct TelemetryStatsSummary {
    int windowMinutes = 0;
    double avgPacketsPerSecond = 0.0;
    double avgErrorRatePercent = 0.0;
    double avgCrcErrorRatePercent = 0.0;
    int maxQueueLength = 0;
    bool valid = false;
};

class TelemetryHistoryStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList statsSummaries READ statsSummaries NOTIFY statsSummariesChanged)

public:
    explicit TelemetryHistoryStore(QObject* parent = nullptr);
    ~TelemetryHistoryStore() override;

    bool initialize(const QString& databasePath);
    QVariantList statsSummaries() const;
    QVector<TelemetryStatsSummary> queryStatsSummaries(qint64 nowMs) const;

public slots:
    void onPacketReceived(const agv_protocol::AgvPacket& packet);
    void onStatsUpdated(double throughputFps,
                        double errorRatePercent,
                        double crcErrorRatePercent,
                        int queueLength,
                        int maxQueueLength,
                        double averageQueueLength,
                        qulonglong resyncCount);

signals:
    void statsSummariesChanged();

private:
    bool createTables();
    void refreshStatsSummaries();
    static QVariantList toVariantList(const QVector<TelemetryStatsSummary>& summaries);

    QString connectionName_;
    QSqlDatabase database_;
    bool initialized_;
    QVariantList statsSummaries_;
};

#endif // UPPER_MONITOR_TELEMETRY_HISTORY_STORE_H
