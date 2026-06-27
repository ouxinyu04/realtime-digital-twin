#ifndef UPPER_MONITOR_DATA_CONTROLLER_H
#define UPPER_MONITOR_DATA_CONTROLLER_H

#include "protocol.h"
#include "upper_monitor/SafeQueue.h"
#include "upper_monitor/VideoEncoder.h"

#include <cstddef>
#include <mutex>

class DataController {
public:
    static DataController& instance();

    DataController(const DataController&) = delete;
    DataController& operator=(const DataController&) = delete;

    void pushPacket(const agv_protocol::AgvPacket& packet);
    bool tryPopPacket(agv_protocol::AgvPacket& packet);
    agv_protocol::AgvPacket waitAndPopPacket();
    std::size_t pendingPacketCount() const;
    void clearPackets();
    void enqueueCameraFrame(const CameraFrame& frame);
    bool tryPopVideoPacket(EncodedVideoPacket& packet);
    std::size_t pendingVideoPacketCount() const;
    void clearVideoPackets();

private:
    DataController() = default;
    ~DataController() = default;

    // 面试考点: Producer-Consumer 模型, 网络层只负责生产数据, UI 层后续从队列消费数据.
    SafeQueue<agv_protocol::AgvPacket> packetQueue_;
    std::mutex videoEncoderMutex_;
    VideoEncoder videoEncoder_;
    SafeQueue<EncodedVideoPacket> networkVideoSendQueue_;
};

#endif // UPPER_MONITOR_DATA_CONTROLLER_H
