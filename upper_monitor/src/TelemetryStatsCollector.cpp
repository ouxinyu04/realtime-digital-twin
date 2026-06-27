#include "upper_monitor/TelemetryStatsCollector.h"

#include "upper_monitor/DataController.h"
#include "upper_monitor/TcpReceiver.h"

#include <QDateTime>
#include <QDebug>
#include <QTimer>

namespace {

constexpr int kStatsIntervalMs = 1000;
constexpr int kLogIntervalSamples = 10;
constexpr double kPercent = 100.0;

} // namespace

TelemetryStatsCollector::TelemetryStatsCollector(const TcpReceiver* receiver, QObject* parent)
    : QObject(parent),
      receiver_(receiver),
      timer_(new QTimer(this)),
      lastTimestampMs_(QDateTime::currentMSecsSinceEpoch()),
      lastReceivedFrameCount_(receiver != nullptr ? receiver->receivedFrameCount() : 0),
      lastDroppedFrameCount_(receiver != nullptr ? receiver->droppedFrameCount() : 0),
      lastCrcErrorCount_(receiver != nullptr ? receiver->crcErrorCount() : 0),
      throughputFps_(0.0),
      errorRatePercent_(0.0),
      crcErrorRatePercent_(0.0),
      queueLength_(0),
      maxQueueLength_(0),
      queueLengthSum_(0.0),
      queueSampleCount_(0),
      resyncCount_(0),
      statsUpdateIntervalMs_(0),
      logSampleCount_(0)
{
    connect(timer_, &QTimer::timeout, this, &TelemetryStatsCollector::updateStats);
    timer_->start(kStatsIntervalMs);
}

double TelemetryStatsCollector::throughputFps() const
{
    return throughputFps_;
}

double TelemetryStatsCollector::errorRatePercent() const
{
    return errorRatePercent_;
}

double TelemetryStatsCollector::crcErrorRatePercent() const
{
    return crcErrorRatePercent_;
}

int TelemetryStatsCollector::queueLength() const
{
    return queueLength_;
}

int TelemetryStatsCollector::maxQueueLength() const
{
    return maxQueueLength_;
}

double TelemetryStatsCollector::averageQueueLength() const
{
    if (queueSampleCount_ == 0) {
        return 0.0;
    }

    return queueLengthSum_ / queueSampleCount_;
}

qulonglong TelemetryStatsCollector::resyncCount() const
{
    return resyncCount_;
}

int TelemetryStatsCollector::statsUpdateIntervalMs() const
{
    return statsUpdateIntervalMs_;
}

void TelemetryStatsCollector::updateStats()
{
    if (receiver_ == nullptr) {
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const int elapsedMs = calculateIntervalMs(nowMs, lastTimestampMs_);
    if (elapsedMs <= 0) {
        return;
    }
    statsUpdateIntervalMs_ = elapsedMs;

    const qulonglong received = receiver_->receivedFrameCount();
    const qulonglong dropped = receiver_->droppedFrameCount();
    const qulonglong crcErrors = receiver_->crcErrorCount();
    const qulonglong receivedDelta = received - lastReceivedFrameCount_;
    const qulonglong droppedDelta = dropped - lastDroppedFrameCount_;
    const qulonglong crcDelta = crcErrors - lastCrcErrorCount_;
    const qulonglong totalDelta = receivedDelta + droppedDelta;

    throughputFps_ = static_cast<double>(receivedDelta) * 1000.0 / static_cast<double>(elapsedMs);
    errorRatePercent_ = totalDelta == 0
        ? 0.0
        : static_cast<double>(droppedDelta) * kPercent / static_cast<double>(totalDelta);
    crcErrorRatePercent_ = totalDelta == 0
        ? 0.0
        : static_cast<double>(crcDelta) * kPercent / static_cast<double>(totalDelta);
    queueLength_ = static_cast<int>(DataController::instance().pendingPacketCount());
    if (queueLength_ > maxQueueLength_) {
        maxQueueLength_ = queueLength_;
    }
    queueLengthSum_ += queueLength_;
    ++queueSampleCount_;
    resyncCount_ = receiver_->resyncCount();

    lastTimestampMs_ = nowMs;
    lastReceivedFrameCount_ = received;
    lastDroppedFrameCount_ = dropped;
    lastCrcErrorCount_ = crcErrors;

    emit statsUpdated(throughputFps_,
                      errorRatePercent_,
                      crcErrorRatePercent_,
                      queueLength_,
                      maxQueueLength_,
                      averageQueueLength(),
                      resyncCount_);

    ++logSampleCount_;
    if (logSampleCount_ >= kLogIntervalSamples) {
        logSampleCount_ = 0;
        qInfo() << "telemetry stats"
                << "throughput_fps:" << throughputFps_
                << "error_rate_percent:" << errorRatePercent_
                << "crc_error_rate_percent:" << crcErrorRatePercent_
                << "queue_length:" << queueLength_
                << "max_queue_length:" << maxQueueLength_
                << "avg_queue_length:" << averageQueueLength()
                << "stats_update_interval_ms:" << statsUpdateIntervalMs_
                << "resync_count:" << resyncCount_;
    }
}
