#include "upper_monitor/TelemetryStatsCollector.h"
#include "upper_monitor/TelemetryViewModel.h"

#include <QTest>

class PerformanceMetricsTests : public QObject {
    Q_OBJECT

private slots:
    void statsUpdateIntervalCalculation();
    void packetConsumeIntervalCalculation();
};

void PerformanceMetricsTests::statsUpdateIntervalCalculation()
{
    QCOMPARE(TelemetryStatsCollector::calculateIntervalMs(1500, 1000), 500);
    QCOMPARE(TelemetryStatsCollector::calculateIntervalMs(1000, 1000), 0);
    QCOMPARE(TelemetryStatsCollector::calculateIntervalMs(900, 1000), 0);
}

void PerformanceMetricsTests::packetConsumeIntervalCalculation()
{
    QCOMPARE(TelemetryViewModel::calculateIntervalMs(1016, 1000), 16);
    QCOMPARE(TelemetryViewModel::calculateIntervalMs(1000, 1000), 0);
    QCOMPARE(TelemetryViewModel::calculateIntervalMs(900, 1000), 0);
}

QTEST_MAIN(PerformanceMetricsTests)

#include "PerformanceMetricsTests.moc"
