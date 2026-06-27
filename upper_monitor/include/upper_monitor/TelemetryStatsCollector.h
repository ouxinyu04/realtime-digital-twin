#ifndef UPPER_MONITOR_TELEMETRY_STATS_COLLECTOR_H
#define UPPER_MONITOR_TELEMETRY_STATS_COLLECTOR_H

#include <QObject>

class QTimer;
class TcpReceiver;

class TelemetryStatsCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(double throughputFps READ throughputFps NOTIFY statsUpdated)
    Q_PROPERTY(double errorRatePercent READ errorRatePercent NOTIFY statsUpdated)
    Q_PROPERTY(double crcErrorRatePercent READ crcErrorRatePercent NOTIFY statsUpdated)
    Q_PROPERTY(int queueLength READ queueLength NOTIFY statsUpdated)
    Q_PROPERTY(int maxQueueLength READ maxQueueLength NOTIFY statsUpdated)
    Q_PROPERTY(double averageQueueLength READ averageQueueLength NOTIFY statsUpdated)
    Q_PROPERTY(qulonglong resyncCount READ resyncCount NOTIFY statsUpdated)
    Q_PROPERTY(int statsUpdateIntervalMs READ statsUpdateIntervalMs NOTIFY statsUpdated)

public:
    explicit TelemetryStatsCollector(const TcpReceiver* receiver, QObject* parent = nullptr);

    double throughputFps() const;
    double errorRatePercent() const;
    double crcErrorRatePercent() const;
    int queueLength() const;
    int maxQueueLength() const;
    double averageQueueLength() const;
    qulonglong resyncCount() const;
    int statsUpdateIntervalMs() const;

    static int calculateIntervalMs(qint64 nowMs, qint64 lastMs)
    {
        const qint64 elapsedMs = nowMs - lastMs;
        return elapsedMs > 0 ? static_cast<int>(elapsedMs) : 0;
    }

signals:
    void statsUpdated(double throughputFps,
                      double errorRatePercent,
                      double crcErrorRatePercent,
                      int queueLength,
                      int maxQueueLength,
                      double averageQueueLength,
                      qulonglong resyncCount);

private slots:
    void updateStats();

private:
    const TcpReceiver* receiver_;
    QTimer* timer_;
    qint64 lastTimestampMs_;
    qulonglong lastReceivedFrameCount_;
    qulonglong lastDroppedFrameCount_;
    qulonglong lastCrcErrorCount_;
    double throughputFps_;
    double errorRatePercent_;
    double crcErrorRatePercent_;
    int queueLength_;
    int maxQueueLength_;
    double queueLengthSum_;
    int queueSampleCount_;
    qulonglong resyncCount_;
    int statsUpdateIntervalMs_;
    int logSampleCount_;
};

#endif // UPPER_MONITOR_TELEMETRY_STATS_COLLECTOR_H
