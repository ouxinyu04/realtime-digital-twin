#include "upper_monitor/DataController.h"

DataController& DataController::instance()
{
    static DataController controller;
    return controller;
}

void DataController::pushPacket(const agv_protocol::AgvPacket& packet)
{
    packetQueue_.push(packet);
}

bool DataController::tryPopPacket(agv_protocol::AgvPacket& packet)
{
    return packetQueue_.tryPop(packet);
}

agv_protocol::AgvPacket DataController::waitAndPopPacket()
{
    return packetQueue_.waitAndPop();
}

std::size_t DataController::pendingPacketCount() const
{
    return packetQueue_.size();
}

void DataController::clearPackets()
{
    packetQueue_.clear();
}
