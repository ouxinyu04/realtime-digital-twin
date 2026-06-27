#ifndef UPPER_MONITOR_ALARM_CENTER_H
#define UPPER_MONITOR_ALARM_CENTER_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>

class DeviceStatusMonitor;
class TelemetryStatsCollector;
class TelemetryViewModel;

struct AlarmThresholds {
    float lowBatteryWarnPercent = 20.0F;
    float lowBatteryCriticalPercent = 10.0F;
    double crcWarnRatePercent = 5.0;
    double crcCriticalRatePercent = 20.0;
    int queueWarnLength = 10;
    int queueCriticalLength = 50;
};

struct AlarmSnapshot {
    bool clientConnected = false;
    bool deviceOnline = false;
    bool telemetryReceived = false;
    int lastPacketAgeMs = -1;
    float batteryLevel = 100.0F;
    double crcErrorRatePercent = 0.0;
    int queueLength = 0;
};

struct AlarmRecord {
    QString level;
    QString code;
    QString message;
    bool active = false;
    qint64 timestampMs = 0;
};

class AlarmCenter : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList activeAlarms READ activeAlarms NOTIFY activeAlarmsChanged)
    Q_PROPERTY(int activeAlarmCount READ activeAlarmCount NOTIFY activeAlarmsChanged)

public:
    explicit AlarmCenter(QObject* parent = nullptr);

    QVariantList activeAlarms() const;
    int activeAlarmCount() const;

    void bind(DeviceStatusMonitor* statusMonitor,
              TelemetryStatsCollector* statsCollector,
              TelemetryViewModel* telemetry);
    void setThresholds(const AlarmThresholds& thresholds);

    static QVector<AlarmRecord> evaluate(const AlarmSnapshot& snapshot,
                                         const AlarmThresholds& thresholds,
                                         qint64 timestampMs);

signals:
    void activeAlarmsChanged();

public slots:
    void updateFromSources();

private:
    static QVariantList toVariantList(const QVector<AlarmRecord>& alarms);

    DeviceStatusMonitor* statusMonitor_;
    TelemetryStatsCollector* statsCollector_;
    TelemetryViewModel* telemetry_;
    AlarmThresholds thresholds_;
    QVariantList activeAlarms_;
};

#endif // UPPER_MONITOR_ALARM_CENTER_H
