#include "upper_monitor/RobotListModel.h"
#include "upper_monitor/ViewerClient.h"
#include "telemetry_core/server_protocol.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

class Stage10Tests : public QObject {
    Q_OBJECT
private:
    static telemetry::TelemetryData telemetryData(quint8 id, quint32 sequence) {
        telemetry::TelemetryData data{};
        data.robot_id = id; data.sequence = sequence;
        data.x = static_cast<float>(id); data.y = static_cast<float>(sequence);
        data.heading_degrees = 30.0F * id;
        data.wheel_speeds = {1.0F, 2.0F, 3.0F, 4.0F};
        data.battery_percent = 80.0F; data.status = telemetry::RobotStatus::Running;
        return data;
    }

    static QModelIndex findRobot(const RobotListModel& model, int id) {
        for (int row = 0; row < model.rowCount(); ++row) {
            const QModelIndex index = model.index(row);
            if (model.data(index, RobotListModel::RobotIdRole).toInt() == id) return index;
        }
        return {};
    }

private slots:
    void viewerClientConnectsToRemoteWhenConfigured() {
        const QString host = qEnvironmentVariable("STAGE11_VIEWER_HOST");
        if (host.isEmpty()) QSKIP("STAGE11_VIEWER_HOST is not set");
        ViewerClient client;
        QSignalSpy errors(&client, &ViewerClient::errorOccurred);
        client.connectToServer(host, 9200);
        QTRY_VERIFY_WITH_TIMEOUT(client.connected() || !errors.isEmpty(), 5000);
        if (!client.connected()) {
            QFAIL(qPrintable(errors.constFirst().constFirst().toString()));
        }
    }

    void modelKeepsThreeRobotsIndependent() {
        RobotListModel model;
        model.setRobotOnline(3); model.updateTelemetry(telemetryData(3, 300));
        model.setRobotOnline(1); model.updateTelemetry(telemetryData(1, 100));
        model.setRobotOnline(2); model.updateTelemetry(telemetryData(2, 200));
        QCOMPARE(model.rowCount(), 3);
        const auto robot2 = findRobot(model, 2);
        QVERIFY(robot2.isValid());
        QCOMPARE(model.data(robot2, RobotListModel::SequenceRole).toUInt(), 200U);
        model.setRobotOffline(2);
        QVERIFY(!model.data(robot2, RobotListModel::OnlineRole).toBool());
        QVERIFY(model.data(findRobot(model, 1), RobotListModel::OnlineRole).toBool());
        QVERIFY(model.data(findRobot(model, 3), RobotListModel::OnlineRole).toBool());
    }

    void viewerClientParsesThreeRobotStream() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        ViewerClient client;
        RobotListModel model;
        connect(&client, &ViewerClient::robotOnline, &model, &RobotListModel::setRobotOnline);
        connect(&client, &ViewerClient::telemetryUpdated, &model, &RobotListModel::updateTelemetry);
        connect(&client, &ViewerClient::robotOffline, &model, &RobotListModel::setRobotOffline);
        connect(&client, &ViewerClient::connectedChanged, &model,
                [&] { if (!client.connected()) model.setAllOffline(); });

        client.connectToServer(QStringLiteral("127.0.0.1"), server.serverPort());
        QVERIFY(server.waitForNewConnection(1000));
        QTcpSocket* peer = server.nextPendingConnection();
        QVERIFY(peer != nullptr);

        std::vector<std::uint8_t> stream;
        for (quint8 id : {1, 2, 3}) {
            const auto online = telemetry::encode_robot_online(id);
            const auto update = telemetry::encode_telemetry_update(telemetryData(id, id * 100U));
            stream.insert(stream.end(), online.begin(), online.end());
            stream.insert(stream.end(), update.begin(), update.end());
        }
        peer->write(reinterpret_cast<const char*>(stream.data()), static_cast<qint64>(stream.size()));
        peer->flush();
        QTRY_COMPARE(model.rowCount(), 3);
        QTRY_COMPARE(model.data(findRobot(model, 3), RobotListModel::SequenceRole).toUInt(), 300U);

        const auto offline = telemetry::encode_robot_offline(2);
        peer->write(reinterpret_cast<const char*>(offline.data()), static_cast<qint64>(offline.size()));
        peer->flush();
        QTRY_VERIFY(!model.data(findRobot(model, 2), RobotListModel::OnlineRole).toBool());
        QVERIFY(model.data(findRobot(model, 1), RobotListModel::OnlineRole).toBool());
        QVERIFY(model.data(findRobot(model, 3), RobotListModel::OnlineRole).toBool());
    }
};

QTEST_GUILESS_MAIN(Stage10Tests)
#include "Stage10Tests.moc"
