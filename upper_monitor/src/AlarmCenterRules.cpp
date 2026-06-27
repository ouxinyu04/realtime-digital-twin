#include "upper_monitor/AlarmCenter.h"

namespace {

AlarmRecord makeAlarm(const QString& level,
                      const QString& code,
                      const QString& message,
                      qint64 timestampMs)
{
    AlarmRecord alarm;
    alarm.level = level;
    alarm.code = code;
    alarm.message = message;
    alarm.active = true;
    alarm.timestampMs = timestampMs;
    return alarm;
}

QString batteryMessage(float batteryLevel)
{
    return QStringLiteral("电量过低: %1%").arg(batteryLevel, 0, 'f', 1);
}

} // namespace

QVector<AlarmRecord> AlarmCenter::evaluate(const AlarmSnapshot& snapshot,
                                           const AlarmThresholds& thresholds,
                                           qint64 timestampMs)
{
    QVector<AlarmRecord> alarms;

    if (!snapshot.clientConnected) {
        alarms.push_back(makeAlarm(QStringLiteral("CRITICAL"),
                                   QStringLiteral("DEVICE_DISCONNECTED"),
                                   QStringLiteral("设备连接断开"),
                                   timestampMs));
    } else if (!snapshot.deviceOnline && snapshot.lastPacketAgeMs >= 0) {
        alarms.push_back(makeAlarm(QStringLiteral("CRITICAL"),
                                   QStringLiteral("HEARTBEAT_TIMEOUT"),
                                   QStringLiteral("心跳超时"),
                                   timestampMs));
    }

    if (snapshot.telemetryReceived
        && snapshot.batteryLevel <= thresholds.lowBatteryWarnPercent) {
        const QString level = snapshot.batteryLevel <= thresholds.lowBatteryCriticalPercent
            ? QStringLiteral("CRITICAL")
            : QStringLiteral("WARN");
        alarms.push_back(makeAlarm(level,
                                   QStringLiteral("LOW_BATTERY"),
                                   batteryMessage(snapshot.batteryLevel),
                                   timestampMs));
    }

    if (snapshot.crcErrorRatePercent >= thresholds.crcWarnRatePercent) {
        const QString level = snapshot.crcErrorRatePercent >= thresholds.crcCriticalRatePercent
            ? QStringLiteral("CRITICAL")
            : QStringLiteral("WARN");
        alarms.push_back(makeAlarm(level,
                                   QStringLiteral("CRC_ERROR_RATE_HIGH"),
                                   QStringLiteral("CRC错误率过高"),
                                   timestampMs));
    }

    if (snapshot.queueLength >= thresholds.queueWarnLength) {
        const QString level = snapshot.queueLength >= thresholds.queueCriticalLength
            ? QStringLiteral("CRITICAL")
            : QStringLiteral("WARN");
        alarms.push_back(makeAlarm(level,
                                   QStringLiteral("QUEUE_BACKLOG"),
                                   QStringLiteral("队列积压"),
                                   timestampMs));
    }

    return alarms;
}
