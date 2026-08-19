#include "rclcpp/rclcpp.hpp"
#include "telemetry_ros2_gateway/telemetry_gateway_node.h"

#include <memory>

int main(int argc, char* argv[]) {
    rclcpp::init(argc, argv);
    rclcpp::spin(
        std::make_shared<telemetry_ros2_gateway::TelemetryGatewayNode>());
    rclcpp::shutdown();
    return 0;
}
