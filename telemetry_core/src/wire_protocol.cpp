#include "telemetry_core/wire_protocol.h"

#include "telemetry_core/checksum.h"

#include <cstring>
#include <limits>

namespace telemetry {
namespace {

static_assert(sizeof(float) == sizeof(std::uint32_t),
              "Protocol requires 32-bit float");

static_assert(std::numeric_limits<float>::is_iec559,
              "Protocol requires IEEE-754 float");

void append_u32_le(std::vector<std::uint8_t>& output,
                   std::uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8) {
        output.push_back(
            static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_u64_le(std::vector<std::uint8_t>& output,
                   std::uint64_t value)
{
    for (int shift = 0; shift < 64; shift += 8) {
        output.push_back(
            static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

void append_float_le(std::vector<std::uint8_t>& output,
                     float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    append_u32_le(output, bits);
}

std::vector<std::uint8_t> begin_frame(
    const TelemetryData& telemetry,
    std::uint8_t payload_size,
    std::size_t frame_size)
{
    std::vector<std::uint8_t> frame;
    frame.reserve(frame_size);

    frame.push_back(kFrameHeader1);
    frame.push_back(kFrameHeader2);
    frame.push_back(telemetry.robot_id);
    frame.push_back(payload_size);

    return frame;
}

void append_v1_payload(std::vector<std::uint8_t>& frame,
                       const TelemetryData& telemetry)
{
    append_float_le(frame, telemetry.x);
    append_float_le(frame, telemetry.y);
    append_float_le(frame, telemetry.heading_degrees);
    append_float_le(frame, telemetry.battery_percent);

    for (float wheel_speed : telemetry.wheel_speeds) {
        append_float_le(frame, wheel_speed);
    }
}

void append_checksum(std::vector<std::uint8_t>& frame)
{
    frame.push_back(xor_checksum(frame.data(), frame.size()));
}

std::uint32_t read_u32_le(const std::uint8_t* data,
                          std::size_t& offset)
{
    std::uint32_t value = 0;

    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(data[offset++])
                 << shift;
    }

    return value;
}

std::uint64_t read_u64_le(const std::uint8_t* data,
                          std::size_t& offset)
{
    std::uint64_t value = 0;

    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(data[offset++])
                 << shift;
    }

    return value;
}

float read_float_le(const std::uint8_t* data,
                    std::size_t& offset)
{
    const std::uint32_t bits = read_u32_le(data, offset);
    float value = 0.0F;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool decode_robot_status(std::uint8_t raw_status,
                         RobotStatus& status)
{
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

} // namespace

std::vector<std::uint8_t> encode_v1(
    const TelemetryData& telemetry)
{
    auto frame = begin_frame(telemetry,
                             kV1PayloadSize,
                             kV1FrameSize);

    append_v1_payload(frame, telemetry);
    append_checksum(frame);

    return frame;
}

std::vector<std::uint8_t> encode_v2(
    const TelemetryData& telemetry)
{
    auto frame = begin_frame(telemetry,
                             kV2PayloadSize,
                             kV2FrameSize);

    append_v1_payload(frame, telemetry);
    append_u32_le(frame, telemetry.sequence);
    append_u64_le(frame, telemetry.timestamp_ms);
    frame.push_back(static_cast<std::uint8_t>(telemetry.status));
    append_checksum(frame);

    return frame;
}

DecodeResult decode_frame(const std::uint8_t* data,
                          std::size_t size) noexcept
{
    DecodeResult result{};

    if (data == nullptr || size < kFixedHeaderSize) {
        result.error = DecodeError::IncompleteFrame;
        return result;
    }

    if (data[0] != kFrameHeader1 || data[1] != kFrameHeader2) {
        result.error = DecodeError::InvalidHeader;
        return result;
    }

    const std::uint8_t payload_size = data[3];

    if (payload_size == kV1PayloadSize) {
        result.version = ProtocolVersion::V1;
        result.frame_size = kV1FrameSize;
    } else if (payload_size == kV2PayloadSize) {
        result.version = ProtocolVersion::V2;
        result.frame_size = kV2FrameSize;
    } else {
        result.error = DecodeError::UnsupportedPayloadSize;
        return result;
    }

    if (size < result.frame_size) {
        result.error = DecodeError::IncompleteFrame;
        return result;
    }

    const std::uint8_t expected_checksum =
        xor_checksum(data, result.frame_size - kChecksumSize);

    const std::uint8_t received_checksum =
        data[result.frame_size - kChecksumSize];

    if (expected_checksum != received_checksum) {
        result.error = DecodeError::ChecksumMismatch;
        return result;
    }

    result.telemetry.robot_id = data[2];

    std::size_t offset = kFixedHeaderSize;
    result.telemetry.x = read_float_le(data, offset);
    result.telemetry.y = read_float_le(data, offset);
    result.telemetry.heading_degrees =
        read_float_le(data, offset);
    result.telemetry.battery_percent =
        read_float_le(data, offset);

    for (float& wheel_speed : result.telemetry.wheel_speeds) {
        wheel_speed = read_float_le(data, offset);
    }

    if (result.version == ProtocolVersion::V2) {
        result.telemetry.sequence = read_u32_le(data, offset);
        result.telemetry.timestamp_ms = read_u64_le(data, offset);

        if (!decode_robot_status(data[offset],
                                 result.telemetry.status)) {
            result.error = DecodeError::InvalidRobotStatus;
            return result;
        }
    }

    result.error = DecodeError::None;
    return result;
}

} // namespace telemetry
