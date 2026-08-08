#ifndef TELEMETRY_CORE_WIRE_PROTOCOL_H
#define TELEMETRY_CORE_WIRE_PROTOCOL_H

#include "telemetry_core/telemetry_data.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace telemetry {

constexpr std::uint8_t kFrameHeader1 = 0xAA;
constexpr std::uint8_t kFrameHeader2 = 0xBB;

constexpr std::size_t kFixedHeaderSize = 4;
constexpr std::size_t kChecksumSize = 1;

constexpr std::uint8_t kV1PayloadSize = 32;
constexpr std::uint8_t kV2PayloadSize = 45;

constexpr std::size_t kV1FrameSize =
    kFixedHeaderSize + kV1PayloadSize + kChecksumSize;

constexpr std::size_t kV2FrameSize =
    kFixedHeaderSize + kV2PayloadSize + kChecksumSize;

enum class ProtocolVersion {
    Unknown,
    V1,
    V2
};

enum class DecodeError {
    None,
    IncompleteFrame,
    InvalidHeader,
    UnsupportedPayloadSize,
    ChecksumMismatch,
    InvalidRobotStatus
};

struct DecodeResult {
    DecodeError error = DecodeError::IncompleteFrame;
    ProtocolVersion version = ProtocolVersion::Unknown;
    TelemetryData telemetry{};
    std::size_t frame_size = 0;

    bool ok() const noexcept
    {
        return error == DecodeError::None;
    }
};

std::vector<std::uint8_t> encode_v1(const TelemetryData& telemetry);

std::vector<std::uint8_t> encode_v2(const TelemetryData& telemetry);

DecodeResult decode_frame(const std::uint8_t* data,
                          std::size_t size) noexcept;

} // namespace telemetry

#endif // TELEMETRY_CORE_WIRE_PROTOCOL_H
