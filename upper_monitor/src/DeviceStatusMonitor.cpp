#include "upper_monitor/DeviceStatusMonitor.h"

#include <QDateTime>
#include <QTimer>

namespace {

constexpr int kStatusRefreshMs = 200;

} // namespace

DeviceStatusMonitor::DeviceStatusMonitor(int heartbeatTimeoutMs, QObject* parent)
    : QObject(parent),
      clientConnected_(false),
      deviceOnline_(false),
      lastPacketAgeMs_(-1),
      heartbeatTimeoutMs_(heartbeatTimeoutMs),
      lastPacketTimestampMs_(-1),
      statusText_(QStringLiteral("等待连接")),
      timer_(new QTimer(this))
{
    connect(timer_, &QTimer::timeout, this, &DeviceStatusMonitor::refreshStatus);
    timer_->start(kStatusRefreshMs);
}

bool DeviceStatusMonitor::clientConnected() const
{
    return clientConnected_;
}

bool DeviceStatusMonitor::deviceOnline() const
{
    return deviceOnline_;
}

int DeviceStatusMonitor::lastPacketAgeMs() const
{
    return lastPacketAgeMs_;
}

QString DeviceStatusMonitor::statusText() const
{
    return statusText_;
}

void DeviceStatusMonitor::onClientConnected(const QString& peer)
{
    clientConnected_ = true;
    lastPeer_ = peer;
    refreshStatus();
}

void DeviceStatusMonitor::onClientDisconnected()
{
    clientConnected_ = false;
    deviceOnline_ = false;
    lastPacketAgeMs_ = -1;
    lastPacketTimestampMs_ = -1;
    statusText_ = QStringLiteral("连接已断开");
    emit statusChanged();
}

void DeviceStatusMonitor::onPacketReceived()
{
    lastPacketTimestampMs_ = QDateTime::currentMSecsSinceEpoch();
    refreshStatus();
}

void DeviceStatusMonitor::onErrorOccurred(const QString& message)
{
    Q_UNUSED(message)

    refreshStatus();
}

void DeviceStatusMonitor::refreshStatus()
{
    if (!updateDerivedState()) {
        return;
    }

    emit statusChanged();
}

bool DeviceStatusMonitor::updateDerivedState()
{
    const bool previousConnected = clientConnected_;
    const bool previousOnline = deviceOnline_;
    const int previousAge = lastPacketAgeMs_;
    const QString previousText = statusText_;

    if (!clientConnected_) {
        deviceOnline_ = false;
        lastPacketAgeMs_ = -1;
        if (statusText_.isEmpty() || statusText_ == QStringLiteral("在线") || statusText_ == QStringLiteral("超时")) {
            statusText_ = QStringLiteral("等待连接");
        }
    } else if (lastPacketTimestampMs_ < 0) {
        deviceOnline_ = false;
        lastPacketAgeMs_ = -1;
        statusText_ = QStringLiteral("已连接，等待首包");
        if (!lastPeer_.isEmpty()) {
            statusText_.append(QStringLiteral(" (%1)").arg(lastPeer_));
        }
    } else {
        lastPacketAgeMs_ = static_cast<int>(QDateTime::currentMSecsSinceEpoch() - lastPacketTimestampMs_);
        deviceOnline_ = lastPacketAgeMs_ <= heartbeatTimeoutMs_;
        statusText_ = deviceOnline_ ? QStringLiteral("在线") : QStringLiteral("超时");
    }

    return previousConnected != clientConnected_
        || previousOnline != deviceOnline_
        || previousAge != lastPacketAgeMs_
        || previousText != statusText_;
}
