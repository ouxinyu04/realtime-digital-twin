#pragma once

#include "telemetry_core/stream_parser.h"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>

#include <unistd.h>

namespace telemetry_server {

void install_signal_handlers();

class UniqueFd {
public:
    UniqueFd() noexcept = default;

    explicit UniqueFd(int fd) noexcept
        : fd_(fd) {
    }

    ~UniqueFd() {
        reset();
    }

    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;

    UniqueFd(UniqueFd&& other) noexcept
        : fd_(other.release()) {
    }

    UniqueFd& operator=(UniqueFd&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] int get() const noexcept {
        return fd_;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return fd_ >= 0;
    }

    [[nodiscard]] int release() noexcept {
        return std::exchange(fd_, -1);
    }

    void reset(int fd = -1) noexcept {
        if (fd_ >= 0 && fd_ != fd) {
            ::close(fd_);
        }
        fd_ = fd;
    }

private:
// 面试考点: 使用 RAII 保证文件描述符在异常路径和提前返回时仍被释放。
    int fd_{-1};
};

struct ClientConnection {
    UniqueFd socket_fd;
    telemetry::StreamParser parser;
    std::optional<std::uint8_t> robot_id;
};

struct RobotState {
    telemetry::TelemetryData telemetry;
    bool online{false};
};


class TelemetryServer {
public:
    explicit TelemetryServer(std::uint16_t port);

    void run();

private:
    void accept_clients();
    void close_client(int client_fd);
    void create_listen_socket();
    void create_epoll();
    void handle_client_event(int client_fd, std::uint32_t events);
    void receive_client_data(int client_fd);

    std::unordered_map<std::uint8_t, RobotState> latest_states_;
    std::unordered_map<int, ClientConnection> clients_;
    std::uint16_t port_;
    UniqueFd epoll_fd_;
    UniqueFd listen_fd_;
};

}  // namespace telemetry_server