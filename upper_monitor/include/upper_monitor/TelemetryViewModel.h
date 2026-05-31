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

public slots:
    void consumePackets();

signals:
    void telemetryChanged();

private:
    void applyPacket(const agv_protocol::AgvPacket& packet);

    float sceneX_;
    float sceneZ_;
    float yaw_;
    float batteryLevel_;
    float wheelRotations_[agv_protocol::kWheelCount];
    QTimer* timer_;
};

#endif // UPPER_MONITOR_TELEMETRY_VIEW_MODEL_H
