#include "upper_monitor/ViewerClient.h"

#include <QNetworkProxy>

ViewerClient::ViewerClient(QObject* parent) : QObject(parent) {
    socket_.setProxy(QNetworkProxy::NoProxy);
    reconnectTimer_.setInterval(1000);
    reconnectTimer_.setSingleShot(true);
    connect(&reconnectTimer_, &QTimer::timeout, this, [this] {
        socket_.connectToHost(host_, port_);
    });
    connect(&socket_, &QTcpSocket::connected, this, [this] {
        reconnectTimer_.stop(); emit connectedChanged();
    });
    connect(&socket_, &QTcpSocket::disconnected, this, [this] {
        resetParser(); emit connectedChanged(); scheduleReconnect();
    });
    connect(&socket_, &QTcpSocket::readyRead, this, &ViewerClient::readMessages);
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(socket_.errorString()); scheduleReconnect();
    });
}

ViewerClient::~ViewerClient() {
    QObject::disconnect(&socket_, nullptr, this, nullptr);
    reconnectTimer_.stop();
    socket_.abort();
}

bool ViewerClient::connected() const { return socket_.state() == QAbstractSocket::ConnectedState; }

void ViewerClient::connectToServer(const QString& host, quint16 port) {
    host_ = host; port_ = port; parser_.reset(); socket_.connectToHost(host_, port_);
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

void ViewerClient::scheduleReconnect() {
    if (!host_.isEmpty() && port_ != 0 && !reconnectTimer_.isActive())
        reconnectTimer_.start();
}
