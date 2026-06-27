#include "upper_monitor/TelemetryViewModel.h"

#include "upper_monitor/DataController.h"

#include <QDateTime>
#include <QTimer>

#include <cmath>

namespace {

constexpr int kUiRefreshMs = 16;
constexpr float kMetersToMillimeters = 1000.0F;
constexpr float kPacketPeriodSeconds = 0.05F;
constexpr float kRadiansToDegrees = 57.2957795F;

} // namespace

TelemetryViewModel::TelemetryViewModel(QObject* parent)
    : QObject(parent),
      sceneX_(0.0F),
      sceneZ_(0.0F),
      yaw_(0.0F),
      batteryLevel_(0.0F),
      wheelRotations_{0.0F, 0.0F, 0.0F, 0.0F},
      connectionStatus_(QStringLiteral("等待连接")),
      lastConsumeTimestampMs_(0),
      packetConsumeIntervalMs_(0),
      timer_(new QTimer(this))
{
    // 面试考点: 20Hz 网络数据先进入 SafeQueue 缓冲, UI 主线程用定时器批量取最新值, 避免 Qt::QueuedConnection 堆积时阻塞绘制.
    connect(timer_, &QTimer::timeout, this, &TelemetryViewModel::consumePackets);
    timer_->start(kUiRefreshMs);
}

float TelemetryViewModel::sceneX() const
{
    return sceneX_;
}

float TelemetryViewModel::sceneZ() const
{
    return sceneZ_;
}

float TelemetryViewModel::yaw() const
{
    return yaw_;
}

float TelemetryViewModel::batteryLevel() const
{
    return batteryLevel_;
}

float TelemetryViewModel::wheelFlRotation() const
{
    return wheelRotations_[0];
}

float TelemetryViewModel::wheelFrRotation() const
{
    return wheelRotations_[1];
}

float TelemetryViewModel::wheelRlRotation() const
{
    return wheelRotations_[2];
}

float TelemetryViewModel::wheelRrRotation() const
{
    return wheelRotations_[3];
}

int TelemetryViewModel::pendingPacketCount() const
{
    return static_cast<int>(DataController::instance().pendingPacketCount());
}

int TelemetryViewModel::packetConsumeIntervalMs() const
{
    return packetConsumeIntervalMs_;
}

QString TelemetryViewModel::connectionStatus() const
{
    return connectionStatus_;
}

void TelemetryViewModel::setConnectionStatus(const QString& connectionStatus)
{
    if (connectionStatus_ == connectionStatus) {
        return;
    }

    connectionStatus_ = connectionStatus;
    emit connectionStatusChanged();
}

void TelemetryViewModel::consumePackets()
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (lastConsumeTimestampMs_ > 0) {
        packetConsumeIntervalMs_ = calculateIntervalMs(nowMs, lastConsumeTimestampMs_);
    }
    lastConsumeTimestampMs_ = nowMs;

    agv_protocol::AgvPacket packet{};

    while (DataController::instance().tryPopPacket(packet)) {
        applyPacket(packet);
    }

    emit telemetryChanged();
}

void TelemetryViewModel::applyPacket(const agv_protocol::AgvPacket& packet)
{
    // 面试考点: QtQuick 3D 使用 Y-up 坐标系, 地面平面是 X-Z; 协议中的 pos_y 映射到 sceneZ, 符号取反用于保持屏幕前后方向一致.
    sceneX_ = packet.pos_x * kMetersToMillimeters;
    sceneZ_ = -packet.pos_y * kMetersToMillimeters;

    // 面试考点: 欧拉角绑定时只绑定 yaw 到 Y 轴旋转, pitch/roll 暂不参与, 避免把二维 AGV 位姿误解释为三维姿态.
    yaw_ = packet.yaw;
    batteryLevel_ = packet.battery_level;

    for (std::size_t i = 0; i < agv_protocol::kWheelCount; ++i) {
        // 面试考点: wheel_speeds 视为轮子角速度(rad/s), 每个 20Hz 数据周期积分成自转角度用于三维模型动画.
        wheelRotations_[i] += packet.wheel_speeds[i] * kPacketPeriodSeconds * kRadiansToDegrees;
        wheelRotations_[i] = std::fmod(wheelRotations_[i], 360.0F);
    }
}
