#ifndef ROBOTIC_USER_INTERFACE_PROTOCOL_H
#define ROBOTIC_USER_INTERFACE_PROTOCOL_H

#include <cstddef>
#include <cstdint>

namespace agv_protocol {

constexpr std::uint8_t kHeader1 = 0xAA;
constexpr std::uint8_t kHeader2 = 0xBB;
constexpr std::uint8_t kWheelCount = 4;
constexpr std::uint8_t kPayloadLength = 16 + kWheelCount * sizeof(float);
constexpr std::size_t kPacketSize = 2 + 1 + 1 + kPayloadLength + 1;

#pragma pack(push, 1)
// 面试考点: pack 保证二进制协议不受结构体内存对齐填充影响, 扩展 wheel_speeds 后仍按 1 字节对齐计算 sizeof.
struct AgvPacket {
    std::uint8_t header1;
    std::uint8_t header2;
    std::uint8_t device_id;
    std::uint8_t data_length;
    float pos_x;
    float pos_y;
    float yaw;
    float battery_level;
    float wheel_speeds[kWheelCount];
    std::uint8_t crc8;
};
#pragma pack(pop)

static_assert(sizeof(AgvPacket) == kPacketSize, "AgvPacket size mismatch");

inline std::uint8_t calculate_crc8(const AgvPacket& packet)
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(&packet);
    std::uint8_t crc = 0;

    for (std::size_t i = 0; i < sizeof(AgvPacket) - 1; ++i) {
        crc ^= bytes[i];
    }

    return crc;
}

inline AgvPacket make_packet(std::uint8_t device_id,
                             float pos_x,
                             float pos_y,
                             float yaw,
                             float battery_level,
                             const float (&wheel_speeds)[kWheelCount])
{
    AgvPacket packet{};
    packet.header1 = kHeader1;
    packet.header2 = kHeader2;
    packet.device_id = device_id;
    packet.data_length = kPayloadLength;
    packet.pos_x = pos_x;
    packet.pos_y = pos_y;
    packet.yaw = yaw;
    packet.battery_level = battery_level;
    for (std::size_t i = 0; i < kWheelCount; ++i) {
        packet.wheel_speeds[i] = wheel_speeds[i];
    }
    packet.crc8 = calculate_crc8(packet);
    return packet;
}

} // namespace agv_protocol

#endif // ROBOTIC_USER_INTERFACE_PROTOCOL_H
