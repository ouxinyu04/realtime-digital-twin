#ifndef TELEMETRY_CORE_TELEMETRY_DATA_H
#define TELEMETRY_CORE_TELEMETRY_DATA_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace telemetry {

constexpr std::size_t kWheelCount = 4;

enum class RobotStatus : std::uint8_t {
    Idle = 0,
    Running = 1,
    Fault = 2
};

struct TelemetryData {
    std::uint8_t robot_id = 0;
    std::uint32_t sequence = 0;
    std::uint64_t timestamp_ms = 0;

    float x = 0.0F;
    float y = 0.0F;
    float heading_degrees = 0.0F;
    std::array<float, kWheelCount> wheel_speeds{};
    float battery_percent = 0.0F;

    RobotStatus status = RobotStatus::Idle;
};

} // namespace telemetry

#endif // TELEMETRY_CORE_TELEMETRY_DATA_H
