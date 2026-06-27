#ifndef UPPER_MONITOR_TELEMETRY_VIEW_MODEL_H
#define UPPER_MONITOR_TELEMETRY_VIEW_MODEL_H

#include "protocol.h"

#include <QObject>

class QTimer;

class TelemetryViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(float sceneX READ sceneX NOTIFY telemetryChanged)
    Q_PROPERTY(float sceneZ READ sceneZ NOTIFY telemetryChanged)
    Q_PROPERTY(float yaw READ yaw NOTIFY telemetryChanged)
    Q_PROPERTY(float batteryLevel READ batteryLevel NOTIFY telemetryChanged)
    Q_PROPERTY(float wheelFlRotation READ wheelFlRotation NOTIFY telemetryChanged)
    Q_PROPERTY(float wheelFrRotation READ wheelFrRotation NOTIFY telemetryChanged)
    Q_PROPERTY(float wheelRlRotation READ wheelRlRotation NOTIFY telemetryChanged)
    Q_PROPERTY(float wheelRrRotation READ wheelRrRotation NOTIFY telemetryChanged)
    Q_PROPERTY(int pendingPacketCount READ pendingPacketCount NOTIFY telemetryChanged)
    Q_PROPERTY(int packetConsumeIntervalMs READ packetConsumeIntervalMs NOTIFY telemetryChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatus WRITE setConnectionStatus NOTIFY connectionStatusChanged)

public:
    explicit TelemetryViewModel(QObject* parent = nullptr);
    ~TelemetryViewModel() override = default;

    float sceneX() const;
    float sceneZ() const;
    float yaw() const;
    float batteryLevel() const;
    float wheelFlRotation() const;
    float wheelFrRotation() const;
    float wheelRlRotation() const;
    float wheelRrRotation() const;
    int pendingPacketCount() const;
    int packetConsumeIntervalMs() const;
    QString connectionStatus() const;
    void setConnectionStatus(const QString& connectionStatus);

    static int calculateIntervalMs(qint64 nowMs, qint64 lastMs)
    {
        const qint64 elapsedMs = nowMs - lastMs;
        return elapsedMs > 0 ? static_cast<int>(elapsedMs) : 0;
    }

public slots:
    void consumePackets();

signals:
    void telemetryChanged();
    void connectionStatusChanged();

private:
    void applyPacket(const agv_protocol::AgvPacket& packet);

    float sceneX_;
    float sceneZ_;
    float yaw_;
    float batteryLevel_;
    float wheelRotations_[agv_protocol::kWheelCount];
    QString connectionStatus_;
    qint64 lastConsumeTimestampMs_;
    int packetConsumeIntervalMs_;
    QTimer* timer_;
};

#endif // UPPER_MONITOR_TELEMETRY_VIEW_MODEL_H
