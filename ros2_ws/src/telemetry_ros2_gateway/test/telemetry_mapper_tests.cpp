#include "telemetry_ros2_gateway/telemetry_mapper.h"

#include <gtest/gtest.h>

TEST(TelemetryMapperTest, PreservesRawProtocolValues) {
    telemetry::TelemetryData source{};
    source.robot_id = 3;
    source.sequence = 42;
    source.timestamp_ms = 987654;
    source.x = 1.5F;
    source.y = -2.5F;
    source.heading_degrees = 90.0F;
    source.wheel_speeds = {1.0F, 2.0F, 3.0F, 4.0F};
    source.battery_percent = 77.5F;
    source.status = telemetry::RobotStatus::Running;

    const auto result = telemetry_ros2_gateway::to_ros_message(source);

    EXPECT_EQ(result.robot_id, source.robot_id);
    EXPECT_EQ(result.sequence, source.sequence);
    EXPECT_EQ(result.timestamp_ms, source.timestamp_ms);
    EXPECT_FLOAT_EQ(result.x, source.x);
    EXPECT_FLOAT_EQ(result.y, source.y);
    EXPECT_FLOAT_EQ(result.heading_degrees, source.heading_degrees);
    EXPECT_EQ(result.wheel_speeds, source.wheel_speeds);
    EXPECT_FLOAT_EQ(result.battery_percent, source.battery_percent);
    EXPECT_EQ(result.status, static_cast<std::uint8_t>(source.status));
}
