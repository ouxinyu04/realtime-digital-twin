#include "telemetry_ros2_gateway/telemetry_gateway_node.h"

#include "telemetry_ros2_gateway/telemetry_mapper.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstring>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

namespace telemetry_ros2_gateway {

TelemetryGatewayNode::TelemetryGatewayNode()
    : Node("telemetry_gateway") {
    server_host_ = declare_parameter<std::string>("server_host", "127.0.0.1");
    const auto port = declare_parameter<int>("server_port", 9200);
    const auto reconnect_ms =
        declare_parameter<int>("reconnect_delay_ms", 1000);

    if (port < 1 || port > std::numeric_limits<std::uint16_t>::max()) {
        throw std::invalid_argument("server_port must be in range 1..65535");
    }
    if (reconnect_ms < 100) {
        throw std::invalid_argument("reconnect_delay_ms must be at least 100");
    }
    server_port_ = static_cast<std::uint16_t>(port);
    reconnect_delay_ = std::chrono::milliseconds(reconnect_ms);

    telemetry_publisher_ = create_publisher<
        robot_telemetry_interfaces::msg::RobotTelemetry>(
        "robot/telemetry", rclcpp::SensorDataQoS().keep_last(10));
    online_publisher_ = create_publisher<
        robot_telemetry_interfaces::msg::RobotOnlineStatus>(
        "robot/online_status",
        rclcpp::QoS(rclcpp::KeepLast(8)).reliable().transient_local());
    state_service_ = create_service<
        robot_telemetry_interfaces::srv::GetRobotState>(
        "robot/get_state",
        std::bind(&TelemetryGatewayNode::query_state,
                  this,
                  std::placeholders::_1,
                  std::placeholders::_2));

    network_thread_ = std::thread(&TelemetryGatewayNode::network_loop, this);
}

TelemetryGatewayNode::~TelemetryGatewayNode() {
    stopping_.store(true);
    close_socket();
    if (network_thread_.joinable()) {
        network_thread_.join();
    }
}

int TelemetryGatewayNode::connect_to_server() const {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* addresses = nullptr;
    const std::string port_text = std::to_string(server_port_);
    const int lookup = ::getaddrinfo(server_host_.c_str(),
                                     port_text.c_str(),
                                     &hints,
                                     &addresses);
    if (lookup != 0) {
        RCLCPP_WARN(get_logger(), "无法解析服务端地址: %s",
                    ::gai_strerror(lookup));
        return -1;
    }

    int connected_fd = -1;
    for (addrinfo* address = addresses;
         address != nullptr && connected_fd < 0;
         address = address->ai_next) {
        const int candidate = ::socket(address->ai_family,
                                       address->ai_socktype | SOCK_CLOEXEC,
                                       address->ai_protocol);
        if (candidate < 0) {
            continue;
        }

        const int flags = ::fcntl(candidate, F_GETFL, 0);
        if (flags < 0 ||
            ::fcntl(candidate, F_SETFL, flags | O_NONBLOCK) < 0) {
            ::close(candidate);
            continue;
        }

        const int result = ::connect(candidate,
                                     address->ai_addr,
                                     address->ai_addrlen);
        if (result == 0) {
            connected_fd = candidate;
            break;
        }
        if (errno != EINPROGRESS) {
            ::close(candidate);
            continue;
        }

        pollfd descriptor{};
        descriptor.fd = candidate;
        descriptor.events = POLLOUT;
        const int ready = ::poll(&descriptor, 1, 1000);
        int socket_error = 0;
        socklen_t error_size = sizeof(socket_error);
        if (ready > 0 &&
            ::getsockopt(candidate,
                         SOL_SOCKET,
                         SO_ERROR,
                         &socket_error,
                         &error_size) == 0 &&
            socket_error == 0) {
            connected_fd = candidate;
            break;
        }
        ::close(candidate);
    }

    ::freeaddrinfo(addresses);
    return connected_fd;
}

void TelemetryGatewayNode::close_socket() {
    const int fd = socket_fd_.exchange(-1);
    if (fd >= 0) {
        ::shutdown(fd, SHUT_RDWR);
        ::close(fd);
    }
}

void TelemetryGatewayNode::network_loop() {
    std::array<std::uint8_t, 4096> buffer{};

    while (!stopping_.load()) {
        const int fd = connect_to_server();
        if (fd < 0) {
            RCLCPP_WARN(get_logger(), "连接遥测服务失败，稍后重试");
            std::this_thread::sleep_for(reconnect_delay_);
            continue;
        }

        socket_fd_.store(fd);
        parser_.reset();
        RCLCPP_INFO(get_logger(), "已连接遥测服务 %s:%u",
                    server_host_.c_str(), server_port_);

        bool connected = true;
        while (connected && !stopping_.load()) {
            pollfd descriptor{};
            descriptor.fd = fd;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 100);
            if (ready < 0 && errno == EINTR) {
                continue;
            }
            if (ready < 0 ||
                (ready > 0 &&
                 (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0)) {
                connected = false;
                break;
            }
            if (ready == 0) {
                continue;
            }

            const ssize_t received =
                ::recv(fd, buffer.data(), buffer.size(), 0);
            if (received > 0) {
                const auto results = parser_.push(
                    buffer.data(), static_cast<std::size_t>(received));
                for (const auto& result : results) {
                    if (result.ok()) {
                        handle_message(result.message);
                    }
                }
                continue;
            }
            if (received < 0 && errno == EINTR) {
                continue;
            }
            if (received < 0 &&
                (errno == EAGAIN || errno == EWOULDBLOCK)) {
                continue;
            }
            connected = false;
        }

        close_socket();
        mark_all_offline();
        if (!stopping_.load()) {
            RCLCPP_WARN(get_logger(), "遥测服务连接断开，稍后重试");
            std::this_thread::sleep_for(reconnect_delay_);
        }
    }
}

void TelemetryGatewayNode::handle_message(
    const telemetry::ServerMessage& message) {
    if (message.type == telemetry::ServerMessageType::TelemetryUpdate) {
        auto ros_message = to_ros_message(message.telemetry);
        {
            std::lock_guard<std::mutex> lock(states_mutex_);
            auto& state = states_[message.telemetry.robot_id];
            state.telemetry = ros_message;
            state.online = true;
        }
        telemetry_publisher_->publish(ros_message);
        return;
    }

    const bool online =
        message.type == telemetry::ServerMessageType::RobotOnline;
    {
        std::lock_guard<std::mutex> lock(states_mutex_);
        states_[message.robot_id].online = online;
    }
    publish_online(message.robot_id, online);
}

void TelemetryGatewayNode::publish_online(std::uint8_t robot_id,
                                          bool online) {
    robot_telemetry_interfaces::msg::RobotOnlineStatus message;
    message.robot_id = robot_id;
    message.online = online;
    online_publisher_->publish(message);
}

void TelemetryGatewayNode::mark_all_offline() {
    std::vector<std::uint8_t> changed;
    {
        std::lock_guard<std::mutex> lock(states_mutex_);
        for (auto& entry : states_) {
            if (entry.second.online) {
                entry.second.online = false;
                changed.push_back(entry.first);
            }
        }
    }
    for (const auto robot_id : changed) {
        publish_online(robot_id, false);
    }
}

void TelemetryGatewayNode::query_state(
    const std::shared_ptr<
        robot_telemetry_interfaces::srv::GetRobotState::Request> request,
    std::shared_ptr<
        robot_telemetry_interfaces::srv::GetRobotState::Response> response) {
    std::lock_guard<std::mutex> lock(states_mutex_);
    const auto state = states_.find(request->robot_id);
    if (state == states_.end()) {
        response->found = false;
        response->online = false;
        return;
    }
    response->found = true;
    response->online = state->second.online;
    response->telemetry = state->second.telemetry;
}

}  // namespace telemetry_ros2_gateway
