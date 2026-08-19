#pragma once

#include "rclcpp/rclcpp.hpp"
#include "robot_telemetry_interfaces/msg/robot_online_status.hpp"
#include "robot_telemetry_interfaces/msg/robot_telemetry.hpp"
#include "robot_telemetry_interfaces/srv/get_robot_state.hpp"
#include "telemetry_core/server_stream_parser.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace telemetry_ros2_gateway {

class TelemetryGatewayNode final : public rclcpp::Node {
public:
    TelemetryGatewayNode();
    ~TelemetryGatewayNode() override;

private:
    struct CachedRobotState {
        robot_telemetry_interfaces::msg::RobotTelemetry telemetry;
        bool online{false};
    };

    int connect_to_server() const;
    void close_socket();
    void handle_message(const telemetry::ServerMessage& message);
    void mark_all_offline();
    void network_loop();
    void publish_online(std::uint8_t robot_id, bool online);
    void query_state(
        const std::shared_ptr<
            robot_telemetry_interfaces::srv::GetRobotState::Request> request,
        std::shared_ptr<
            robot_telemetry_interfaces::srv::GetRobotState::Response> response);

    std::string server_host_;
    std::uint16_t server_port_{9200};
    std::chrono::milliseconds reconnect_delay_{1000};

    rclcpp::Publisher<
        robot_telemetry_interfaces::msg::RobotTelemetry>::SharedPtr
        telemetry_publisher_;
    rclcpp::Publisher<
        robot_telemetry_interfaces::msg::RobotOnlineStatus>::SharedPtr
        online_publisher_;
    rclcpp::Service<
        robot_telemetry_interfaces::srv::GetRobotState>::SharedPtr
        state_service_;

    mutable std::mutex states_mutex_;
    std::unordered_map<std::uint8_t, CachedRobotState> states_;
    telemetry::ServerStreamParser parser_;

    std::atomic<bool> stopping_{false};
    std::atomic<int> socket_fd_{-1};
    std::thread network_thread_;
};

}  // namespace telemetry_ros2_gateway
