#include "telemetry_core/stream_parser.h"
#include "telemetry_core/wire_protocol.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

telemetry::TelemetryData make_telemetry(
    std::uint8_t robot_id,
    std::uint32_t sequence)
{
    telemetry::TelemetryData data{};
    data.robot_id = robot_id;
    data.sequence = sequence;
    data.timestamp_ms = 1000U + sequence;
    data.x = static_cast<float>(robot_id);
    data.y = -static_cast<float>(robot_id);
    data.heading_degrees = 45.0F;
    data.wheel_speeds = {1.0F, 2.0F, 3.0F, 4.0F};
    data.battery_percent = 80.0F;
    data.status = telemetry::RobotStatus::Running;
    return data;
}

} // namespace

TEST(StreamParserTest, KeepsHalfFrameUntilCompleted)
{
    const std::vector<std::uint8_t> frame =
        telemetry::encode_v2(make_telemetry(1, 10));

    const std::size_t split = frame.size() / 2;
    telemetry::StreamParser parser;

    const auto first_results =
        parser.push(frame.data(), split);

    EXPECT_TRUE(first_results.empty());
    EXPECT_EQ(parser.buffered_bytes(), split);

    const auto second_results =
        parser.push(frame.data() + split,
                    frame.size() - split);

    ASSERT_EQ(second_results.size(), 1U);
    EXPECT_EQ(second_results[0].telemetry.robot_id, 1U);
    EXPECT_EQ(second_results[0].telemetry.sequence, 10U);
    EXPECT_EQ(parser.buffered_bytes(), 0U);
    EXPECT_EQ(parser.statistics().accepted_frames, 1U);
}

TEST(StreamParserTest, ParsesMultipleFramesFromOneInput)
{
    const std::vector<std::uint8_t> first =
        telemetry::encode_v1(make_telemetry(1, 0));

    const std::vector<std::uint8_t> second =
        telemetry::encode_v2(make_telemetry(2, 20));

    std::vector<std::uint8_t> combined;
    combined.reserve(first.size() + second.size());
    combined.insert(combined.end(),
                    first.begin(),
                    first.end());
    combined.insert(combined.end(),
                    second.begin(),
                    second.end());

    telemetry::StreamParser parser;
    const auto results =
        parser.push(combined.data(), combined.size());

    ASSERT_EQ(results.size(), 2U);
    EXPECT_EQ(results[0].version,
              telemetry::ProtocolVersion::V1);
    EXPECT_EQ(results[0].telemetry.robot_id, 1U);
    EXPECT_EQ(results[1].version,
              telemetry::ProtocolVersion::V2);
    EXPECT_EQ(results[1].telemetry.robot_id, 2U);
    EXPECT_EQ(results[1].telemetry.sequence, 20U);
    EXPECT_EQ(parser.buffered_bytes(), 0U);
    EXPECT_EQ(parser.statistics().accepted_frames, 2U);
}

TEST(StreamParserTest, ResynchronizesAfterChecksumError)
{
    std::vector<std::uint8_t> invalid =
        telemetry::encode_v2(make_telemetry(1, 10));

    invalid.back() ^= 0xFFU;

    const std::vector<std::uint8_t> valid =
        telemetry::encode_v2(make_telemetry(2, 20));

    std::vector<std::uint8_t> combined;
    combined.reserve(invalid.size() + valid.size());
    combined.insert(combined.end(),
                    invalid.begin(),
                    invalid.end());
    combined.insert(combined.end(),
                    valid.begin(),
                    valid.end());

    telemetry::StreamParser parser;
    const auto results =
        parser.push(combined.data(), combined.size());

    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].telemetry.robot_id, 2U);
    EXPECT_EQ(results[0].telemetry.sequence, 20U);
    EXPECT_EQ(parser.buffered_bytes(), 0U);
    EXPECT_EQ(parser.statistics().accepted_frames, 1U);
    EXPECT_EQ(parser.statistics().checksum_errors, 1U);
    EXPECT_EQ(parser.statistics().invalid_frames, 1U);
}
