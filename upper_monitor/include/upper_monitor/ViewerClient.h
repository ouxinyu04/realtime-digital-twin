#ifndef UPPER_MONITOR_VIEWER_CLIENT_H
#define UPPER_MONITOR_VIEWER_CLIENT_H

#include "telemetry_core/server_stream_parser.h"
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

class ViewerClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
public:
    explicit ViewerClient(QObject* parent = nullptr);
    ~ViewerClient() override;
    bool connected() const;
    void connectToServer(const QString& host, quint16 port);

signals:
    void connectedChanged();
    void robotOnline(quint8 robotId);
    void telemetryUpdated(const telemetry::TelemetryData& telemetry);
    void robotOffline(quint8 robotId);
    void errorOccurred(const QString& message);

private slots:
    void readMessages();
    void resetParser();

private:
    void scheduleReconnect();
    QTcpSocket socket_;
    QTimer reconnectTimer_;
    telemetry::ServerStreamParser parser_;
    QString host_;
    quint16 port_{0};
};

#endif
