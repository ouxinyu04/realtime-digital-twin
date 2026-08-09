#include "upper_monitor/ViewerClient.h"

ViewerClient::ViewerClient(QObject* parent) : QObject(parent) {
    connect(&socket_, &QTcpSocket::connected, this, &ViewerClient::connectedChanged);
    connect(&socket_, &QTcpSocket::disconnected, this, [this] { resetParser(); emit connectedChanged(); });
    connect(&socket_, &QTcpSocket::readyRead, this, &ViewerClient::readMessages);
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(socket_.errorString());
    });
}

bool ViewerClient::connected() const { return socket_.state() == QAbstractSocket::ConnectedState; }

void ViewerClient::connectToServer(const QString& host, quint16 port) {
    parser_.reset(); socket_.connectToHost(host, port);
}

void ViewerClient::readMessages() {
    const QByteArray bytes = socket_.readAll();
    const auto results = parser_.push(reinterpret_cast<const std::uint8_t*>(bytes.constData()),
                                      static_cast<std::size_t>(bytes.size()));
    for (const auto& result : results) {
        switch (result.message.type) {
        case telemetry::ServerMessageType::RobotOnline: emit robotOnline(result.message.robot_id); break;
        case telemetry::ServerMessageType::TelemetryUpdate: emit telemetryUpdated(result.message.telemetry); break;
        case telemetry::ServerMessageType::RobotOffline: emit robotOffline(result.message.robot_id); break;
        }
    }
}

void ViewerClient::resetParser() { parser_.reset(); }
