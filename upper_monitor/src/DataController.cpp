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

void DataController::enqueueCameraFrame(const CameraFrame& frame)
{
    std::lock_guard<std::mutex> lock(videoEncoderMutex_);
    networkVideoSendQueue_.push(videoEncoder_.encode(frame));
}

bool DataController::tryPopVideoPacket(EncodedVideoPacket& packet)
{
    return networkVideoSendQueue_.tryPop(packet);
}

std::size_t DataController::pendingVideoPacketCount() const
{
    return networkVideoSendQueue_.size();
}

void DataController::clearVideoPackets()
{
    networkVideoSendQueue_.clear();
}
