#include "upper_monitor/AlarmCenter.h"
#include "upper_monitor/ConfigManager.h"
#include "upper_monitor/DeviceStatusMonitor.h"
#include "upper_monitor/Logger.h"
#include "upper_monitor/RobotListModel.h"
#include "upper_monitor/TcpReceiver.h"
#include "upper_monitor/TelemetryHistoryStore.h"
#include "upper_monitor/TelemetryStatsCollector.h"
#include "upper_monitor/TelemetryViewModel.h"
#include "upper_monitor/ViewerClient.h"

#include <QDebug>
#include <QGuiApplication>
#include <QHostAddress>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("upper_monitor"));

    const AppConfig config = ConfigManager::load();
    if (!Logger::initialize(config.logDirectory)) {
        qWarning() << "logger initialize failed, fallback to console output only";
    }

    TcpReceiver receiver;
    ViewerClient viewerClient;
    RobotListModel robotModel;
    TelemetryViewModel telemetry;
    DeviceStatusMonitor statusMonitor(config.heartbeatTimeoutMs);
    TelemetryStatsCollector statsCollector(&receiver);
    AlarmCenter alarmCenter;
    TelemetryHistoryStore historyStore;
    if (!historyStore.initialize(config.telemetryDatabasePath)) {
        qWarning() << "telemetry history store disabled";
    }

    QObject::connect(&receiver, &TcpReceiver::clientConnected, [](const QString& peer) {
        qInfo() << "client connected:" << peer;
    });
    QObject::connect(&receiver, &TcpReceiver::clientDisconnected, []() {
        qInfo() << "client disconnected";
    });
    QObject::connect(&receiver, &TcpReceiver::errorOccurred, [](const QString& message) {
        qWarning() << "tcp error:" << message;
    });
    QObject::connect(&receiver, &TcpReceiver::clientConnected, &statusMonitor, &DeviceStatusMonitor::onClientConnected);
    QObject::connect(&receiver, &TcpReceiver::clientDisconnected, &statusMonitor, &DeviceStatusMonitor::onClientDisconnected);
    QObject::connect(&receiver, &TcpReceiver::packetReceived, &statusMonitor, &DeviceStatusMonitor::onPacketReceived);
    QObject::connect(&receiver, &TcpReceiver::packetReceived, &historyStore, &TelemetryHistoryStore::onPacketReceived);
    QObject::connect(&receiver, &TcpReceiver::errorOccurred, &statusMonitor, &DeviceStatusMonitor::onErrorOccurred);
    QObject::connect(&statsCollector, &TelemetryStatsCollector::statsUpdated, &historyStore, &TelemetryHistoryStore::onStatsUpdated);
    QObject::connect(&statusMonitor, &DeviceStatusMonitor::statusChanged, [&telemetry, &statusMonitor]() {
        telemetry.setConnectionStatus(statusMonitor.statusText());
    });
    telemetry.setConnectionStatus(statusMonitor.statusText());
    alarmCenter.setThresholds(config.alarmThresholds);
    alarmCenter.bind(&statusMonitor, &statsCollector, &telemetry);

    QObject::connect(&viewerClient, &ViewerClient::robotOnline,
                     &robotModel, &RobotListModel::setRobotOnline);
    QObject::connect(&viewerClient, &ViewerClient::telemetryUpdated,
                     &robotModel, &RobotListModel::updateTelemetry);
    QObject::connect(&viewerClient, &ViewerClient::robotOffline,
                     &robotModel, &RobotListModel::setRobotOffline);
    QObject::connect(&viewerClient, &ViewerClient::connectedChanged,
                     &robotModel,
                     [&viewerClient, &robotModel]() {
        if (!viewerClient.connected()) robotModel.setAllOffline();
    });
    viewerClient.connectToServer(config.viewerHost, config.viewerPort);
    qInfo() << "upper monitor connecting to" << config.viewerHost << ":" << config.viewerPort;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("telemetry", &telemetry);
    engine.rootContext()->setContextProperty("viewerClient", &viewerClient);
    engine.rootContext()->setContextProperty("robotModel", &robotModel);
    engine.rootContext()->setContextProperty("statusMonitor", &statusMonitor);
    engine.rootContext()->setContextProperty("networkStats", &receiver);
    engine.rootContext()->setContextProperty("telemetryStats", &statsCollector);
    engine.rootContext()->setContextProperty("alarmCenter", &alarmCenter);
    engine.rootContext()->setContextProperty("telemetryHistory", &historyStore);
    engine.rootContext()->setContextProperty("logCenter", Logger::logCenter());
    engine.load(QUrl(QStringLiteral("qrc:/UpperMonitor/qml/RobotScene.qml")));
    if (engine.rootObjects().isEmpty()) {
        Logger::shutdown();
        return 1;
    }

    const int exitCode = app.exec();
    Logger::shutdown();
    return exitCode;
}
