#include "upper_monitor/AlarmCenter.h"

#include <QTest>

namespace {

constexpr qint64 kTimestampMs = 1000;

AlarmSnapshot normalSnapshot()
{
    AlarmSnapshot snapshot;
    snapshot.clientConnected = true;
    snapshot.deviceOnline = true;
    snapshot.telemetryReceived = true;
    snapshot.lastPacketAgeMs = 50;
    snapshot.batteryLevel = 80.0F;
    snapshot.crcErrorRatePercent = 0.0;
    snapshot.queueLength = 0;
    return snapshot;
}

int alarmIndexByCode(const QVector<AlarmRecord>& alarms, const QString& code)
{
    for (int i = 0; i < alarms.size(); ++i) {
        if (alarms[i].code == code) {
            return i;
        }
    }

    return -1;
}

} // namespace

class AlarmCenterTests : public QObject {
    Q_OBJECT

private slots:
    void normalSnapshotHasNoActiveAlarms();
    void disconnectedAlarmHasHighestPriority();
    void heartbeatTimeoutCreatesCriticalAlarm();
    void lowBatteryCreatesWarnAndCriticalAlarm();
    void crcErrorRateCreatesWarnAlarm();
    void queueBacklogCreatesWarnAlarm();
    void customThresholdsOverrideDefaultBehavior();
};

void AlarmCenterTests::normalSnapshotHasNoActiveAlarms()
{
    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        normalSnapshot(),
        AlarmThresholds{},
        kTimestampMs);

    QCOMPARE(alarms.size(), 0);
}

void AlarmCenterTests::disconnectedAlarmHasHighestPriority()
{
    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.clientConnected = false;
    snapshot.deviceOnline = false;
    snapshot.batteryLevel = 5.0F;
    snapshot.crcErrorRatePercent = 30.0;
    snapshot.queueLength = 100;

    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        AlarmThresholds{},
        kTimestampMs);

    QVERIFY(!alarms.isEmpty());
    QCOMPARE(alarms.front().code, QStringLiteral("DEVICE_DISCONNECTED"));
    QCOMPARE(alarms.front().level, QStringLiteral("CRITICAL"));
    QVERIFY(alarms.front().active);
    QCOMPARE(alarms.front().timestampMs, kTimestampMs);
}

void AlarmCenterTests::heartbeatTimeoutCreatesCriticalAlarm()
{
    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.deviceOnline = false;
    snapshot.lastPacketAgeMs = 2000;

    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        AlarmThresholds{},
        kTimestampMs);
    const int index = alarmIndexByCode(alarms, QStringLiteral("HEARTBEAT_TIMEOUT"));

    QVERIFY(index >= 0);
    QCOMPARE(alarms[index].level, QStringLiteral("CRITICAL"));
}

void AlarmCenterTests::lowBatteryCreatesWarnAndCriticalAlarm()
{
    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.batteryLevel = 15.0F;

    QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        AlarmThresholds{},
        kTimestampMs);
    int index = alarmIndexByCode(alarms, QStringLiteral("LOW_BATTERY"));
    QVERIFY(index >= 0);
    QCOMPARE(alarms[index].level, QStringLiteral("WARN"));

    snapshot.batteryLevel = 5.0F;
    alarms = AlarmCenter::evaluate(snapshot, AlarmThresholds{}, kTimestampMs);
    index = alarmIndexByCode(alarms, QStringLiteral("LOW_BATTERY"));
    QVERIFY(index >= 0);
    QCOMPARE(alarms[index].level, QStringLiteral("CRITICAL"));
}

void AlarmCenterTests::crcErrorRateCreatesWarnAlarm()
{
    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.crcErrorRatePercent = 8.0;

    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        AlarmThresholds{},
        kTimestampMs);
    const int index = alarmIndexByCode(alarms, QStringLiteral("CRC_ERROR_RATE_HIGH"));

    QVERIFY(index >= 0);
    QCOMPARE(alarms[index].level, QStringLiteral("WARN"));
}

void AlarmCenterTests::queueBacklogCreatesWarnAlarm()
{
    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.queueLength = 12;

    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        AlarmThresholds{},
        kTimestampMs);
    const int index = alarmIndexByCode(alarms, QStringLiteral("QUEUE_BACKLOG"));

    QVERIFY(index >= 0);
    QCOMPARE(alarms[index].level, QStringLiteral("WARN"));
}

void AlarmCenterTests::customThresholdsOverrideDefaultBehavior()
{
    AlarmThresholds thresholds;
    thresholds.lowBatteryWarnPercent = 30.0F;
    thresholds.lowBatteryCriticalPercent = 25.0F;
    thresholds.crcWarnRatePercent = 2.0;
    thresholds.crcCriticalRatePercent = 4.0;
    thresholds.queueWarnLength = 3;
    thresholds.queueCriticalLength = 5;

    AlarmSnapshot snapshot = normalSnapshot();
    snapshot.batteryLevel = 27.0F;
    snapshot.crcErrorRatePercent = 3.0;
    snapshot.queueLength = 4;

    const QVector<AlarmRecord> alarms = AlarmCenter::evaluate(
        snapshot,
        thresholds,
        kTimestampMs);

    QCOMPARE(alarmIndexByCode(alarms, QStringLiteral("LOW_BATTERY")) >= 0, true);
    QCOMPARE(alarmIndexByCode(alarms, QStringLiteral("CRC_ERROR_RATE_HIGH")) >= 0, true);
    QCOMPARE(alarmIndexByCode(alarms, QStringLiteral("QUEUE_BACKLOG")) >= 0, true);
}

QTEST_MAIN(AlarmCenterTests)

#include "AlarmCenterTests.moc"
