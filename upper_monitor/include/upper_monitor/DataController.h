#ifndef UPPER_MONITOR_DATA_CONTROLLER_H
#define UPPER_MONITOR_DATA_CONTROLLER_H

#include "protocol.h"
#include "upper_monitor/SafeQueue.h"

#include <cstddef>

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

private:
    DataController() = default;
    ~DataController() = default;

    // 面试考点: Producer-Consumer 模型, 网络层只负责生产数据, UI 层后续从队列消费数据.
    SafeQueue<agv_protocol::AgvPacket> packetQueue_;
};

#endif // UPPER_MONITOR_DATA_CONTROLLER_H
