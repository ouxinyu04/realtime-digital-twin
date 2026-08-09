#ifndef UPPER_MONITOR_CONFIG_MANAGER_H
#define UPPER_MONITOR_CONFIG_MANAGER_H

#include "upper_monitor/AlarmCenter.h"

#include <QString>
#include <QtGlobal>

struct AppConfig {
    QString viewerHost = QStringLiteral("192.168.115.139");
    quint16 viewerPort = 9200;
    QString bindAddress = QStringLiteral("0.0.0.0");
    quint16 listenPort = 9000;
    int heartbeatTimeoutMs = 1500;
    QString logDirectory = QStringLiteral("logs");
    QString telemetryDatabasePath = QStringLiteral("data/telemetry_history.db");
    AlarmThresholds alarmThresholds;
};

class ConfigManager {
public:
    static AppConfig load();
    static AppConfig loadFromPath(const QString& configPath);

private:
    static QString resolveConfigPath();
    static bool writeDefaultConfig(const QString& configPath, const AppConfig& config);

    ConfigManager() = delete;
};

#endif // UPPER_MONITOR_CONFIG_MANAGER_H
