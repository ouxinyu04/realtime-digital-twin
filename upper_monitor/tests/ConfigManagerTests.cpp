#include "upper_monitor/ConfigManager.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString writeConfig(QTemporaryDir& dir, const QByteArray& content)
{
    const QString path = dir.filePath(QStringLiteral("upper_monitor.json"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return QString();
    }

    file.write(content);
    file.close();
    return path;
}

} // namespace

class ConfigManagerTests : public QObject {
    Q_OBJECT

private slots:
    void missingAlarmThresholdsUseDefaults();
    void customAlarmThresholdsAreLoaded();
    void invalidAlarmThresholdsUseDefaults();
};

void ConfigManagerTests::missingAlarmThresholdsUseDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeConfig(dir, R"({
        "bindAddress": "127.0.0.1",
        "listenPort": 9000
    })");
    QVERIFY(!path.isEmpty());

    const AppConfig config = ConfigManager::loadFromPath(path);

    QCOMPARE(config.alarmThresholds.lowBatteryWarnPercent, 20.0F);
    QCOMPARE(config.alarmThresholds.lowBatteryCriticalPercent, 10.0F);
    QCOMPARE(config.alarmThresholds.crcWarnRatePercent, 5.0);
    QCOMPARE(config.alarmThresholds.crcCriticalRatePercent, 20.0);
    QCOMPARE(config.alarmThresholds.queueWarnLength, 10);
    QCOMPARE(config.alarmThresholds.queueCriticalLength, 50);
}

void ConfigManagerTests::customAlarmThresholdsAreLoaded()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeConfig(dir, R"({
        "alarmThresholds": {
            "lowBatteryWarnPercent": 35,
            "lowBatteryCriticalPercent": 12,
            "crcWarnRatePercent": 3,
            "crcCriticalRatePercent": 15,
            "queueWarnLength": 4,
            "queueCriticalLength": 9
        }
    })");
    QVERIFY(!path.isEmpty());

    const AppConfig config = ConfigManager::loadFromPath(path);

    QCOMPARE(config.alarmThresholds.lowBatteryWarnPercent, 35.0F);
    QCOMPARE(config.alarmThresholds.lowBatteryCriticalPercent, 12.0F);
    QCOMPARE(config.alarmThresholds.crcWarnRatePercent, 3.0);
    QCOMPARE(config.alarmThresholds.crcCriticalRatePercent, 15.0);
    QCOMPARE(config.alarmThresholds.queueWarnLength, 4);
    QCOMPARE(config.alarmThresholds.queueCriticalLength, 9);
}

void ConfigManagerTests::invalidAlarmThresholdsUseDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeConfig(dir, R"({
        "alarmThresholds": {
            "lowBatteryWarnPercent": "bad",
            "crcWarnRatePercent": "bad",
            "queueWarnLength": "bad"
        }
    })");
    QVERIFY(!path.isEmpty());

    const AppConfig config = ConfigManager::loadFromPath(path);

    QCOMPARE(config.alarmThresholds.lowBatteryWarnPercent, 20.0F);
    QCOMPARE(config.alarmThresholds.crcWarnRatePercent, 5.0);
    QCOMPARE(config.alarmThresholds.queueWarnLength, 10);
}

QTEST_MAIN(ConfigManagerTests)

#include "ConfigManagerTests.moc"
