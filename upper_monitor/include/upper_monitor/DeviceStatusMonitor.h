#ifndef UPPER_MONITOR_DEVICE_STATUS_MONITOR_H
#define UPPER_MONITOR_DEVICE_STATUS_MONITOR_H

#include "protocol.h"

#include <QObject>

class QTimer;

class DeviceStatusMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool clientConnected READ clientConnected NOTIFY statusChanged)
    Q_PROPERTY(bool deviceOnline READ deviceOnline NOTIFY statusChanged)
    Q_PROPERTY(int lastPacketAgeMs READ lastPacketAgeMs NOTIFY statusChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)

public:
    explicit DeviceStatusMonitor(int heartbeatTimeoutMs, QObject* parent = nullptr);

    bool clientConnected() const;
    bool deviceOnline() const;
    int lastPacketAgeMs() const;
    QString statusText() const;

public slots:
    void onClientConnected(const QString& peer);
    void onClientDisconnected();
    void onPacketReceived();
    void onErrorOccurred(const QString& message);

signals:
    void statusChanged();

private slots:
    void refreshStatus();

private:
    bool updateDerivedState();

    bool clientConnected_;
    bool deviceOnline_;
    int lastPacketAgeMs_;
    int heartbeatTimeoutMs_;
    qint64 lastPacketTimestampMs_;
    QString lastPeer_;
    QString statusText_;
    QTimer* timer_;
};

#endif // UPPER_MONITOR_DEVICE_STATUS_MONITOR_H
