#include "upper_monitor/ConfigManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QString normalizePathFromConfig(const QString& configPath, const QString& rawPath)
{
    QFileInfo configInfo(configPath);
    if (QDir::isAbsolutePath(rawPath)) {
        return QDir::cleanPath(rawPath);
    }

    return QDir(configInfo.absolutePath()).filePath(rawPath);
}

AlarmThresholds parseAlarmThresholds(const QJsonObject& root, const AlarmThresholds& defaults)
{
    AlarmThresholds thresholds = defaults;
    const QJsonObject alarmObject = root.value(QStringLiteral("alarmThresholds")).toObject();
    thresholds.lowBatteryWarnPercent = static_cast<float>(
        alarmObject.value(QStringLiteral("lowBatteryWarnPercent")).toDouble(thresholds.lowBatteryWarnPercent));
    thresholds.lowBatteryCriticalPercent = static_cast<float>(
        alarmObject.value(QStringLiteral("lowBatteryCriticalPercent")).toDouble(thresholds.lowBatteryCriticalPercent));
    thresholds.crcWarnRatePercent =
        alarmObject.value(QStringLiteral("crcWarnRatePercent")).toDouble(thresholds.crcWarnRatePercent);
    thresholds.crcCriticalRatePercent =
        alarmObject.value(QStringLiteral("crcCriticalRatePercent")).toDouble(thresholds.crcCriticalRatePercent);
    thresholds.queueWarnLength =
        alarmObject.value(QStringLiteral("queueWarnLength")).toInt(thresholds.queueWarnLength);
    thresholds.queueCriticalLength =
        alarmObject.value(QStringLiteral("queueCriticalLength")).toInt(thresholds.queueCriticalLength);
    return thresholds;
}

QJsonObject alarmThresholdsToJson(const AlarmThresholds& thresholds)
{
    QJsonObject object;
    object.insert(QStringLiteral("lowBatteryWarnPercent"), thresholds.lowBatteryWarnPercent);
    object.insert(QStringLiteral("lowBatteryCriticalPercent"), thresholds.lowBatteryCriticalPercent);
    object.insert(QStringLiteral("crcWarnRatePercent"), thresholds.crcWarnRatePercent);
    object.insert(QStringLiteral("crcCriticalRatePercent"), thresholds.crcCriticalRatePercent);
    object.insert(QStringLiteral("queueWarnLength"), thresholds.queueWarnLength);
    object.insert(QStringLiteral("queueCriticalLength"), thresholds.queueCriticalLength);
    return object;
}

} // namespace

AppConfig ConfigManager::load()
{
    return loadFromPath(resolveConfigPath());
}

AppConfig ConfigManager::loadFromPath(const QString& configPath)
{
    AppConfig config;

    QFile file(configPath);
    if (!file.exists()) {
        writeDefaultConfig(configPath, config);
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return config;
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!document.isObject()) {
        return config;
    }

    const QJsonObject root = document.object();
    config.viewerHost = root.value(QStringLiteral("viewerHost")).toString(config.viewerHost);
    config.viewerPort = static_cast<quint16>(root.value(QStringLiteral("viewerPort")).toInt(config.viewerPort));
    config.bindAddress = root.value(QStringLiteral("bindAddress")).toString(config.bindAddress);
    config.listenPort = static_cast<quint16>(root.value(QStringLiteral("listenPort")).toInt(config.listenPort));
    config.heartbeatTimeoutMs = root.value(QStringLiteral("heartbeatTimeoutMs")).toInt(config.heartbeatTimeoutMs);
    config.logDirectory = normalizePathFromConfig(
        configPath,
        root.value(QStringLiteral("logDirectory")).toString(config.logDirectory));
    config.telemetryDatabasePath = normalizePathFromConfig(
        configPath,
        root.value(QStringLiteral("telemetryDatabasePath")).toString(config.telemetryDatabasePath));
    config.alarmThresholds = parseAlarmThresholds(root, config.alarmThresholds);
    return config;
}

QString ConfigManager::resolveConfigPath()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates{
        QDir(appDir).filePath(QStringLiteral("config/upper_monitor.json")),
        QDir(appDir).filePath(QStringLiteral("../config/upper_monitor.json")),
        QDir(appDir).filePath(QStringLiteral("../../config/upper_monitor.json")),
        QDir::current().filePath(QStringLiteral("config/upper_monitor.json")),
        QDir::current().filePath(QStringLiteral("upper_monitor.json"))
    };

    for (const QString& path : candidates) {
        if (QFile::exists(path)) {
            return QDir::cleanPath(path);
        }
    }

    return QDir(appDir).filePath(QStringLiteral("config/upper_monitor.json"));
}

bool ConfigManager::writeDefaultConfig(const QString& configPath, const AppConfig& config)
{
    QFileInfo info(configPath);
    QDir dir(info.absolutePath());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    QJsonObject root;
    root.insert(QStringLiteral("viewerHost"), config.viewerHost);
    root.insert(QStringLiteral("viewerPort"), static_cast<int>(config.viewerPort));
    root.insert(QStringLiteral("bindAddress"), config.bindAddress);
    root.insert(QStringLiteral("listenPort"), static_cast<int>(config.listenPort));
    root.insert(QStringLiteral("heartbeatTimeoutMs"), config.heartbeatTimeoutMs);
    root.insert(QStringLiteral("logDirectory"), config.logDirectory);
    root.insert(QStringLiteral("telemetryDatabasePath"), config.telemetryDatabasePath);
    root.insert(QStringLiteral("alarmThresholds"), alarmThresholdsToJson(config.alarmThresholds));

    QFile file(configPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}
