#include "telemetry_core/server_protocol.h"
#include "telemetry_core/server_stream_parser.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

telemetry::TelemetryData make_telemetry() {
    telemetry::TelemetryData data{};
    data.robot_id = 7;
    data.sequence = 0x12345678U;
    data.timestamp_ms = 0x0102030405060708ULL;
    data.x = 1.25F;
    data.y = -2.5F;
    data.heading_degrees = 180.0F;
    data.wheel_speeds = {1.0F, 2.0F, 3.0F, 4.0F};
    data.battery_percent = 76.5F;
    data.status = telemetry::RobotStatus::Running;
    return data;
}

void expect_telemetry_equal(const telemetry::TelemetryData& expected,
                            const telemetry::TelemetryData& actual) {
    EXPECT_EQ(actual.robot_id, expected.robot_id);
    EXPECT_EQ(actual.sequence, expected.sequence);
    EXPECT_EQ(actual.timestamp_ms, expected.timestamp_ms);
    EXPECT_FLOAT_EQ(actual.x, expected.x);
    EXPECT_FLOAT_EQ(actual.y, expected.y);
    EXPECT_FLOAT_EQ(actual.heading_degrees, expected.heading_degrees);
    EXPECT_EQ(actual.wheel_speeds, expected.wheel_speeds);
    EXPECT_FLOAT_EQ(actual.battery_percent, expected.battery_percent);
    EXPECT_EQ(actual.status, expected.status);
}

TEST(ServerProtocolTest, RobotOnlineRoundTrip) {
    const auto encoded = telemetry::encode_robot_online(3);

    ASSERT_EQ(encoded.size(), 8U);
    EXPECT_EQ(encoded[0], 0xFE);
    EXPECT_EQ(encoded[1], 0xCA);
    EXPECT_EQ(encoded[2], telemetry::kServerProtocolVersion);
    EXPECT_EQ(encoded[3], static_cast<std::uint8_t>(
                              telemetry::ServerMessageType::RobotOnline));
    EXPECT_EQ(encoded[4], 1U);
    EXPECT_EQ(encoded[5], 0U);

    const auto result =
        telemetry::decode_server_message(encoded.data(), encoded.size());
    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.message.type,
              telemetry::ServerMessageType::RobotOnline);
    EXPECT_EQ(result.message.robot_id, 3U);
}

TEST(ServerProtocolTest, TelemetryUpdateRoundTrip) {
    const auto expected = make_telemetry();
    const auto encoded = telemetry::encode_telemetry_update(expected);

    ASSERT_EQ(encoded.size(), 53U);
    EXPECT_EQ(encoded[4], 46U);
    EXPECT_EQ(encoded[5], 0U);
    EXPECT_EQ(encoded[7], 0x78U);
    EXPECT_EQ(encoded[8], 0x56U);
    EXPECT_EQ(encoded[9], 0x34U);
    EXPECT_EQ(encoded[10], 0x12U);

    const auto result =
        telemetry::decode_server_message(encoded.data(), encoded.size());
    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.message.type,
              telemetry::ServerMessageType::TelemetryUpdate);
    expect_telemetry_equal(expected, result.message.telemetry);
}

TEST(ServerProtocolTest, RobotOfflineRoundTrip) {
    const auto encoded = telemetry::encode_robot_offline(9);
    const auto result =
        telemetry::decode_server_message(encoded.data(), encoded.size());

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.message.type,
              telemetry::ServerMessageType::RobotOffline);
    EXPECT_EQ(result.message.robot_id, 9U);
}

TEST(ServerProtocolTest, RejectsChecksumError) {
    auto encoded = telemetry::encode_telemetry_update(make_telemetry());
    encoded.back() ^= 0xFFU;

    const auto result =
        telemetry::decode_server_message(encoded.data(), encoded.size());
    EXPECT_EQ(result.error, telemetry::ServerDecodeError::ChecksumMismatch);
}

TEST(ServerProtocolTest, RejectsInvalidBodyLength) {
    auto encoded = telemetry::encode_robot_online(3);
    encoded[4] = 2;

    const auto result =
        telemetry::decode_server_message(encoded.data(), encoded.size());
    EXPECT_EQ(result.error, telemetry::ServerDecodeError::InvalidBodyLength);
}

TEST(ServerStreamParserTest, KeepsHalfMessageUntilCompleted) {
    const auto encoded = telemetry::encode_telemetry_update(make_telemetry());
    telemetry::ServerStreamParser parser;

    const std::size_t split = encoded.size() / 2;
    EXPECT_TRUE(parser.push(encoded.data(), split).empty());
    EXPECT_EQ(parser.buffered_bytes(), split);

    const auto results =
        parser.push(encoded.data() + split, encoded.size() - split);
    ASSERT_EQ(results.size(), 1U);
    EXPECT_TRUE(results[0].ok());
    EXPECT_EQ(parser.buffered_bytes(), 0U);
}

TEST(ServerStreamParserTest, ParsesStickyMessages) {
    const auto online = telemetry::encode_robot_online(7);
    const auto offline = telemetry::encode_robot_offline(7);
    std::vector<std::uint8_t> bytes = online;
    bytes.insert(bytes.end(), offline.begin(), offline.end());

    telemetry::ServerStreamParser parser;
    const auto results = parser.push(bytes.data(), bytes.size());

    ASSERT_EQ(results.size(), 2U);
    EXPECT_EQ(results[0].message.type,
              telemetry::ServerMessageType::RobotOnline);
    EXPECT_EQ(results[1].message.type,
              telemetry::ServerMessageType::RobotOffline);
}

TEST(ServerStreamParserTest, ResynchronizesAfterNoise) {
    const auto encoded = telemetry::encode_robot_online(5);
    const std::vector<std::uint8_t> noise{0x00, 0xFE, 0x01, 0xCA};
    std::vector<std::uint8_t> bytes = noise;
    bytes.insert(bytes.end(), encoded.begin(), encoded.end());

    telemetry::ServerStreamParser parser;
    const auto results = parser.push(bytes.data(), bytes.size());

    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].message.robot_id, 5U);
    EXPECT_EQ(parser.statistics().dropped_bytes, noise.size());
}

TEST(ServerStreamParserTest, ParsesOnlineTelemetryOfflineSequence) {
    const auto online = telemetry::encode_robot_online(7);
    const auto update = telemetry::encode_telemetry_update(make_telemetry());
    const auto offline = telemetry::encode_robot_offline(7);

    std::vector<std::uint8_t> bytes;
    bytes.insert(bytes.end(), online.begin(), online.end());
    bytes.insert(bytes.end(), update.begin(), update.end());
    bytes.insert(bytes.end(), offline.begin(), offline.end());

    telemetry::ServerStreamParser parser;
    const auto results = parser.push(bytes.data(), bytes.size());

    ASSERT_EQ(results.size(), 3U);
    EXPECT_EQ(results[0].message.type,
              telemetry::ServerMessageType::RobotOnline);
    EXPECT_EQ(results[1].message.type,
              telemetry::ServerMessageType::TelemetryUpdate);
    EXPECT_EQ(results[2].message.type,
              telemetry::ServerMessageType::RobotOffline);
}

} // namespace
