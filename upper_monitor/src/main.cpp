#include "upper_monitor/TcpReceiver.h"

#include "upper_monitor/TelemetryViewModel.h"

#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    TcpReceiver receiver;
    TelemetryViewModel telemetry;

    QObject::connect(&receiver, &TcpReceiver::clientConnected, [](const QString& peer) {
        qInfo() << "client connected:" << peer;
    });
    QObject::connect(&receiver, &TcpReceiver::clientDisconnected, []() {
        qInfo() << "client disconnected";
    });
    QObject::connect(&receiver, &TcpReceiver::errorOccurred, [](const QString& message) {
        qWarning() << "tcp error:" << message;
    });

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("telemetry", &telemetry);
    engine.loadFromModule("UpperMonitor", "RobotScene");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    constexpr quint16 kListenPort = 9000;
    if (!receiver.startListen(kListenPort)) {
        return 1;
    }

    qInfo() << "upper monitor listening on port" << kListenPort;
    return app.exec();
}
