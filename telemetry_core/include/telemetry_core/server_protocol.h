#ifndef TELEMETRY_CORE_SERVER_PROTOCOL_H
#define TELEMETRY_CORE_SERVER_PROTOCOL_H

#include "telemetry_core/telemetry_data.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace telemetry {

constexpr std::uint16_t kServerMessageMagic = 0xCAFE;
constexpr std::uint8_t kServerProtocolVersion = 1;
constexpr std::size_t kServerMessageHeaderSize = 6;
constexpr std::size_t kServerMessageChecksumSize = 1;
constexpr std::uint16_t kRobotStateBodySize = 1;
constexpr std::uint16_t kTelemetryUpdateBodySize = 46;

enum class ServerMessageType : std::uint8_t {
    RobotOnline = 1,
    TelemetryUpdate = 2,
    RobotOffline = 3
};

enum class ServerDecodeError {
    None,
    IncompleteMessage,
    InvalidMagic,
    UnsupportedVersion,
    UnsupportedMessageType,
    InvalidBodyLength,
    ChecksumMismatch,
    InvalidRobotStatus
};

struct ServerMessage {
    ServerMessageType type = ServerMessageType::RobotOnline;
    std::uint8_t robot_id = 0;
    TelemetryData telemetry{};
};

struct ServerDecodeResult {
    ServerDecodeError error = ServerDecodeError::IncompleteMessage;
    ServerMessage message{};
    std::size_t message_size = 0;

    bool ok() const noexcept {
        return error == ServerDecodeError::None;
    }
};

std::vector<std::uint8_t> encode_robot_online(std::uint8_t robot_id);

std::vector<std::uint8_t> encode_telemetry_update(
    const TelemetryData& telemetry);

std::vector<std::uint8_t> encode_robot_offline(std::uint8_t robot_id);

ServerDecodeResult decode_server_message(const std::uint8_t* data,
                                         std::size_t size) noexcept;

} // namespace telemetry

#endif // TELEMETRY_CORE_SERVER_PROTOCOL_H
