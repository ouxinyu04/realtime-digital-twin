#include "telemetry_core/server_protocol.h"

#include "telemetry_core/checksum.h"

#include <cstring>
#include <limits>

namespace telemetry {
namespace {

static_assert(sizeof(float) == sizeof(std::uint32_t),
              "Protocol requires 32-bit float");
static_assert(std::numeric_limits<float>::is_iec559,
              "Protocol requires IEEE-754 float");

void append_u16_le(std::vector<std::uint8_t>& output,
                   std::uint16_t value) {
    output.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    output.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void append_u32_le(std::vector<std::uint8_t>& output,
                   std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        output.push_back(
            static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_u64_le(std::vector<std::uint8_t>& output,
                   std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        output.push_back(
            static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_float_le(std::vector<std::uint8_t>& output, float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    append_u32_le(output, bits);
}

std::vector<std::uint8_t> begin_message(ServerMessageType type,
                                        std::uint16_t body_length) {
    std::vector<std::uint8_t> message;
    message.reserve(kServerMessageHeaderSize + body_length +
                    kServerMessageChecksumSize);
    append_u16_le(message, kServerMessageMagic);
    message.push_back(kServerProtocolVersion);
    message.push_back(static_cast<std::uint8_t>(type));
    append_u16_le(message, body_length);
    return message;
}

void append_checksum(std::vector<std::uint8_t>& message) {
    message.push_back(xor_checksum(message.data(), message.size()));
}

std::uint16_t read_u16_le(const std::uint8_t* data,
                          std::size_t& offset) {
    const std::uint16_t value =
        static_cast<std::uint16_t>(data[offset]) |
        static_cast<std::uint16_t>(data[offset + 1]) << 8U;
    offset += 2;
    return value;
}

std::uint32_t read_u32_le(const std::uint8_t* data,
                          std::size_t& offset) {
    std::uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(data[offset++]) << shift;
    }
    return value;
}

std::uint64_t read_u64_le(const std::uint8_t* data,
                          std::size_t& offset) {
    std::uint64_t value = 0;
    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(data[offset++]) << shift;
    }
    return value;
}

float read_float_le(const std::uint8_t* data, std::size_t& offset) {
    const std::uint32_t bits = read_u32_le(data, offset);
    float value = 0.0F;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool decode_message_type(std::uint8_t raw_type,
                         ServerMessageType& type) {
    switch (raw_type) {
    case static_cast<std::uint8_t>(ServerMessageType::RobotOnline):
        type = ServerMessageType::RobotOnline;
        return true;
    case static_cast<std::uint8_t>(ServerMessageType::TelemetryUpdate):
        type = ServerMessageType::TelemetryUpdate;
        return true;
    case static_cast<std::uint8_t>(ServerMessageType::RobotOffline):
        type = ServerMessageType::RobotOffline;
        return true;
    default:
        return false;
    }
}

bool decode_robot_status(std::uint8_t raw_status,
                         RobotStatus& status) {
    switch (raw_status) {
    case static_cast<std::uint8_t>(RobotStatus::Idle):
        status = RobotStatus::Idle;
        return true;
    case static_cast<std::uint8_t>(RobotStatus::Running):
        status = RobotStatus::Running;
        return true;
    case static_cast<std::uint8_t>(RobotStatus::Fault):
        status = RobotStatus::Fault;
        return true;
    default:
        return false;
    }
}

std::uint16_t expected_body_length(ServerMessageType type) {
    return type == ServerMessageType::TelemetryUpdate
               ? kTelemetryUpdateBodySize
               : kRobotStateBodySize;
}

} // namespace

std::vector<std::uint8_t> encode_robot_online(std::uint8_t robot_id) {
    auto message = begin_message(ServerMessageType::RobotOnline,
                                 kRobotStateBodySize);
    message.push_back(robot_id);
    append_checksum(message);
    return message;
}

std::vector<std::uint8_t> encode_telemetry_update(
    const TelemetryData& telemetry) {
    auto message = begin_message(ServerMessageType::TelemetryUpdate,
                                 kTelemetryUpdateBodySize);
    message.push_back(telemetry.robot_id);
    append_u32_le(message, telemetry.sequence);
    append_u64_le(message, telemetry.timestamp_ms);
    append_float_le(message, telemetry.x);
    append_float_le(message, telemetry.y);
    append_float_le(message, telemetry.heading_degrees);
    for (float wheel_speed : telemetry.wheel_speeds) {
        append_float_le(message, wheel_speed);
    }
    append_float_le(message, telemetry.battery_percent);
    message.push_back(static_cast<std::uint8_t>(telemetry.status));
    append_checksum(message);
    return message;
}

std::vector<std::uint8_t> encode_robot_offline(std::uint8_t robot_id) {
    auto message = begin_message(ServerMessageType::RobotOffline,
                                 kRobotStateBodySize);
    message.push_back(robot_id);
    append_checksum(message);
    return message;
}

ServerDecodeResult decode_server_message(const std::uint8_t* data,
                                         std::size_t size) noexcept {
    ServerDecodeResult result{};
    if (data == nullptr || size < kServerMessageHeaderSize) {
        return result;
    }

    std::size_t offset = 0;
    if (read_u16_le(data, offset) != kServerMessageMagic) {
        result.error = ServerDecodeError::InvalidMagic;
        return result;
    }
    if (data[offset++] != kServerProtocolVersion) {
        result.error = ServerDecodeError::UnsupportedVersion;
        return result;
    }
    if (!decode_message_type(data[offset++], result.message.type)) {
        result.error = ServerDecodeError::UnsupportedMessageType;
        return result;
    }

    const std::uint16_t body_length = read_u16_le(data, offset);
    if (body_length != expected_body_length(result.message.type)) {
        result.error = ServerDecodeError::InvalidBodyLength;
        return result;
    }

    result.message_size = kServerMessageHeaderSize + body_length +
                          kServerMessageChecksumSize;
    if (size < result.message_size) {
        result.error = ServerDecodeError::IncompleteMessage;
        return result;
    }

    const std::uint8_t expected_checksum =
        xor_checksum(data, result.message_size - kServerMessageChecksumSize);
    if (expected_checksum != data[result.message_size - 1]) {
        result.error = ServerDecodeError::ChecksumMismatch;
        return result;
    }

    result.message.robot_id = data[offset++];
    result.message.telemetry.robot_id = result.message.robot_id;

    if (result.message.type == ServerMessageType::TelemetryUpdate) {
        auto& telemetry = result.message.telemetry;
        telemetry.sequence = read_u32_le(data, offset);
        telemetry.timestamp_ms = read_u64_le(data, offset);
        telemetry.x = read_float_le(data, offset);
        telemetry.y = read_float_le(data, offset);
        telemetry.heading_degrees = read_float_le(data, offset);
        for (float& wheel_speed : telemetry.wheel_speeds) {
            wheel_speed = read_float_le(data, offset);
        }
        telemetry.battery_percent = read_float_le(data, offset);
        if (!decode_robot_status(data[offset], telemetry.status)) {
            result.error = ServerDecodeError::InvalidRobotStatus;
            return result;
        }
    }

    result.error = ServerDecodeError::None;
    return result;
}

} // namespace telemetry
