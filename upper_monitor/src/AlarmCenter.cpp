#include "upper_monitor/AlarmCenter.h"

#include "upper_monitor/DeviceStatusMonitor.h"
#include "upper_monitor/TelemetryStatsCollector.h"
#include "upper_monitor/TelemetryViewModel.h"

#include <QDateTime>
#include <QVariantMap>

AlarmCenter::AlarmCenter(QObject* parent)
    : QObject(parent),
      statusMonitor_(nullptr),
      statsCollector_(nullptr),
      telemetry_(nullptr)
{
}

QVariantList AlarmCenter::activeAlarms() const
{
    return activeAlarms_;
}

int AlarmCenter::activeAlarmCount() const
{
    return activeAlarms_.size();
}

void AlarmCenter::bind(DeviceStatusMonitor* statusMonitor,
                       TelemetryStatsCollector* statsCollector,
                       TelemetryViewModel* telemetry)
{
    statusMonitor_ = statusMonitor;
    statsCollector_ = statsCollector;
    telemetry_ = telemetry;

    if (statusMonitor_ != nullptr) {
        connect(statusMonitor_, &DeviceStatusMonitor::statusChanged, this, &AlarmCenter::updateFromSources);
    }
    if (statsCollector_ != nullptr) {
        connect(statsCollector_, &TelemetryStatsCollector::statsUpdated, this, &AlarmCenter::updateFromSources);
    }
    if (telemetry_ != nullptr) {
        connect(telemetry_, &TelemetryViewModel::telemetryChanged, this, &AlarmCenter::updateFromSources);
    }

    updateFromSources();
}

void AlarmCenter::setThresholds(const AlarmThresholds& thresholds)
{
    thresholds_ = thresholds;
    updateFromSources();
}

void AlarmCenter::updateFromSources()
{
    AlarmSnapshot snapshot;
    if (statusMonitor_ != nullptr) {
        snapshot.clientConnected = statusMonitor_->clientConnected();
        snapshot.deviceOnline = statusMonitor_->deviceOnline();
        snapshot.lastPacketAgeMs = statusMonitor_->lastPacketAgeMs();
        snapshot.telemetryReceived = snapshot.lastPacketAgeMs >= 0;
    }
    if (statsCollector_ != nullptr) {
        snapshot.crcErrorRatePercent = statsCollector_->crcErrorRatePercent();
        snapshot.queueLength = statsCollector_->queueLength();
    }
    if (telemetry_ != nullptr) {
        snapshot.batteryLevel = telemetry_->batteryLevel();
    }

    const QVector<AlarmRecord> alarms = evaluate(
        snapshot,
        thresholds_,
        QDateTime::currentMSecsSinceEpoch());
    activeAlarms_ = toVariantList(alarms);
    emit activeAlarmsChanged();
}

QVariantList AlarmCenter::toVariantList(const QVector<AlarmRecord>& alarms)
{
    QVariantList values;
    values.reserve(alarms.size());

    for (const AlarmRecord& alarm : alarms) {
        QVariantMap item;
        item.insert(QStringLiteral("level"), alarm.level);
        item.insert(QStringLiteral("code"), alarm.code);
        item.insert(QStringLiteral("message"), alarm.message);
        item.insert(QStringLiteral("active"), alarm.active);
        item.insert(QStringLiteral("timestamp"), alarm.timestampMs);
        values.push_back(item);
    }

    return values;
}
