#include "protocol.h"
#include "telemetry_core/checksum.h"
#include "telemetry_core/wire_protocol.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

telemetry::TelemetryData make_telemetry()
{
    telemetry::TelemetryData data{};
    data.robot_id = 7;
    data.sequence = 0x12345678U;
    data.timestamp_ms = 0x0102030405060708ULL;
    data.x = 1.25F;
    data.y = -2.5F;
    data.heading_degrees = 90.0F;
    data.wheel_speeds = {10.0F, 20.0F, 30.0F, 40.0F};
    data.battery_percent = 78.5F;
    data.status = telemetry::RobotStatus::Running;
    return data;
}

} // namespace

TEST(ChecksumTest, CalculatesKnownXorValue)
{
    const std::uint8_t bytes[] = {
        0xAA,
        0xBB,
        0x01,
        0x20
    };

    EXPECT_EQ(telemetry::xor_checksum(bytes, sizeof(bytes)),
              static_cast<std::uint8_t>(0x30));
}

TEST(WireProtocolTest, V1EncodingMatchesLegacyFrame)
{
    const telemetry::TelemetryData data = make_telemetry();

    float wheel_speeds[agv_protocol::kWheelCount] = {};
    for (std::size_t i = 0;
         i < agv_protocol::kWheelCount;
         ++i) {
        wheel_speeds[i] = data.wheel_speeds[i];
    }

    const agv_protocol::AgvPacket legacy_packet =
        agv_protocol::make_packet(data.robot_id,
                                  data.x,
                                  data.y,
                                  data.heading_degrees,
                                  data.battery_percent,
                                  wheel_speeds);

    const auto* legacy_begin =
        reinterpret_cast<const std::uint8_t*>(&legacy_packet);

    const std::vector<std::uint8_t> legacy_bytes(
        legacy_begin,
        legacy_begin + sizeof(legacy_packet));

    const std::vector<std::uint8_t> encoded =
        telemetry::encode_v1(data);

    EXPECT_EQ(encoded.size(), telemetry::kV1FrameSize);
    EXPECT_EQ(encoded, legacy_bytes);
}

TEST(WireProtocolTest, V2RoundTripPreservesTelemetry)
{
    const telemetry::TelemetryData original = make_telemetry();
    const std::vector<std::uint8_t> frame =
        telemetry::encode_v2(original);

    ASSERT_EQ(frame.size(), telemetry::kV2FrameSize);

    const telemetry::DecodeResult result =
        telemetry::decode_frame(frame.data(), frame.size());

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.version, telemetry::ProtocolVersion::V2);
    EXPECT_EQ(result.frame_size, telemetry::kV2FrameSize);
    EXPECT_EQ(result.telemetry.robot_id, original.robot_id);
    EXPECT_EQ(result.telemetry.sequence, original.sequence);
    EXPECT_EQ(result.telemetry.timestamp_ms,
              original.timestamp_ms);
    EXPECT_FLOAT_EQ(result.telemetry.x, original.x);
    EXPECT_FLOAT_EQ(result.telemetry.y, original.y);
    EXPECT_FLOAT_EQ(result.telemetry.heading_degrees,
                    original.heading_degrees);
    EXPECT_FLOAT_EQ(result.telemetry.battery_percent,
                    original.battery_percent);
    EXPECT_EQ(result.telemetry.wheel_speeds,
              original.wheel_speeds);
    EXPECT_EQ(result.telemetry.status, original.status);
}

TEST(WireProtocolTest, RejectsChecksumError)
{
    std::vector<std::uint8_t> frame =
        telemetry::encode_v2(make_telemetry());

    frame.back() ^= 0xFFU;

    const telemetry::DecodeResult result =
        telemetry::decode_frame(frame.data(), frame.size());

    EXPECT_FALSE(result.ok());
    EXPECT_EQ(result.error,
              telemetry::DecodeError::ChecksumMismatch);
}
