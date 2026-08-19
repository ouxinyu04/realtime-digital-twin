#pragma once

#include "robot_telemetry_interfaces/msg/robot_telemetry.hpp"
#include "telemetry_core/telemetry_data.h"

namespace telemetry_ros2_gateway {

inline robot_telemetry_interfaces::msg::RobotTelemetry to_ros_message(
    const telemetry::TelemetryData& source) {
    robot_telemetry_interfaces::msg::RobotTelemetry message;
    message.robot_id = source.robot_id;
    message.sequence = source.sequence;
    message.timestamp_ms = source.timestamp_ms;
    message.x = source.x;
    message.y = source.y;
    message.heading_degrees = source.heading_degrees;
    message.wheel_speeds = source.wheel_speeds;
    message.battery_percent = source.battery_percent;
    message.status = static_cast<std::uint8_t>(source.status);
    return message;
}

}  // namespace telemetry_ros2_gateway
