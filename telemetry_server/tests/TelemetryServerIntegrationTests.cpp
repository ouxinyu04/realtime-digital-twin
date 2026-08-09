#include "telemetry_core/wire_protocol.h"

#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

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

    int get() const noexcept {
        return fd_;
    }

    int release() noexcept {
        return std::exchange(fd_, -1);
    }

    void reset(int fd = -1) noexcept {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        fd_ = fd;
    }

private:
    int fd_{-1};
};

std::uint16_t reserve_port() {
    UniqueFd socket_fd(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0));
    if (socket_fd.get() < 0) {
        throw std::runtime_error("socket failed");
    }

    const int reuse_address = 1;
    if (::setsockopt(socket_fd.get(),
                     SOL_SOCKET,
                     SO_REUSEADDR,
                     &reuse_address,
                     sizeof(reuse_address)) < 0) {
        throw std::runtime_error("setsockopt failed");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;

    if (::bind(socket_fd.get(),
               reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) < 0) {
        throw std::runtime_error("bind failed");
    }

    socklen_t address_length = sizeof(address);
    if (::getsockname(socket_fd.get(),
                      reinterpret_cast<sockaddr*>(&address),
                      &address_length) < 0) {
        throw std::runtime_error("getsockname failed");
    }

    return ntohs(address.sin_port);
}

UniqueFd connect_to_server(std::uint16_t port) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        UniqueFd socket_fd(
            ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0));
        if (socket_fd.get() < 0) {
            throw std::runtime_error("socket failed");
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(port);

        if (::connect(socket_fd.get(),
                      reinterpret_cast<const sockaddr*>(&address),
                      sizeof(address)) == 0) {
            return socket_fd;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    throw std::runtime_error("server did not accept connections");
}

telemetry::TelemetryData make_telemetry(std::uint8_t robot_id,
                                        std::uint32_t sequence) {
    telemetry::TelemetryData data{};
    data.robot_id = robot_id;
    data.sequence = sequence;
    data.timestamp_ms = sequence * 10U;
    data.x = static_cast<float>(robot_id);
    data.y = static_cast<float>(sequence);
    data.heading_degrees = 90.0F;
    data.wheel_speeds = {1.0F, 2.0F, 3.0F, 4.0F};
    data.battery_percent = 80.0F;
    data.status = telemetry::RobotStatus::Running;
    return data;
}

void send_bytes(int socket_fd,
                const std::uint8_t* data,
                std::size_t size) {
    std::size_t sent = 0;
    while (sent < size) {
        const ssize_t result =
            ::send(socket_fd, data + sent, size - sent, MSG_NOSIGNAL);
        if (result > 0) {
            sent += static_cast<std::size_t>(result);
            continue;
        }
        if (result < 0 && errno == EINTR) {
            continue;
        }
        throw std::runtime_error("send failed");
    }
}

void send_frame(int socket_fd,
                std::uint8_t robot_id,
                std::uint32_t sequence) {
    const auto frame =
        telemetry::encode_v2(make_telemetry(robot_id, sequence));
    send_bytes(socket_fd, frame.data(), frame.size());
}

bool wait_for_peer_close(int socket_fd) {
    pollfd descriptor{};
    descriptor.fd = socket_fd;
    descriptor.events = POLLIN | POLLHUP;

    const int ready = ::poll(&descriptor, 1, 1000);
    if (ready <= 0) {
        return false;
    }

    std::uint8_t byte = 0;
    return ::recv(socket_fd, &byte, sizeof(byte), 0) == 0;
}

bool can_bind_port(std::uint16_t port) {
    UniqueFd socket_fd(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0));
    if (socket_fd.get() < 0) {
        return false;
    }

    const int reuse_address = 1;
    if (::setsockopt(socket_fd.get(),
                     SOL_SOCKET,
                     SO_REUSEADDR,
                     &reuse_address,
                     sizeof(reuse_address)) < 0) {
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);

    return ::bind(socket_fd.get(),
                  reinterpret_cast<const sockaddr*>(&address),
                  sizeof(address)) == 0;
}

class ServerProcess {
public:
    explicit ServerProcess(std::uint16_t port)
        : port_(port) {
        int output_pipe[2]{};
        if (::pipe2(output_pipe, O_CLOEXEC) < 0) {
            throw std::runtime_error("pipe2 failed");
        }

        output_fd_.reset(output_pipe[0]);
        UniqueFd write_fd(output_pipe[1]);

        const int flags = ::fcntl(output_fd_.get(), F_GETFL, 0);
        if (flags < 0 ||
            ::fcntl(output_fd_.get(), F_SETFL, flags | O_NONBLOCK) < 0) {
            throw std::runtime_error("fcntl failed");
        }

        pid_ = ::fork();
        if (pid_ < 0) {
            throw std::runtime_error("fork failed");
        }

        if (pid_ == 0) {
            if (::dup2(write_fd.get(), STDOUT_FILENO) < 0 ||
                ::dup2(write_fd.get(), STDERR_FILENO) < 0) {
                _exit(126);
            }

            const std::string port_text = std::to_string(port_);
            ::execl(TELEMETRY_SERVER_PATH,
                    TELEMETRY_SERVER_PATH,
                    port_text.c_str(),
                    static_cast<char*>(nullptr));
            _exit(127);
        }

        write_fd.reset();
    }

    ~ServerProcess() {
        stop();
    }

    ServerProcess(const ServerProcess&) = delete;
    ServerProcess& operator=(const ServerProcess&) = delete;

    bool wait_for_log(const std::string& text) {
        for (int attempt = 0; attempt < 200; ++attempt) {
            read_available_output();
            if (output_.find(text) != std::string::npos) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    }

    int stop() {
        if (pid_ <= 0) {
            return exit_status_;
        }

        ::kill(pid_, SIGTERM);
        while (::waitpid(pid_, &exit_status_, 0) < 0 && errno == EINTR) {
        }
        pid_ = -1;
        read_available_output();
        return exit_status_;
    }

private:
    void read_available_output() {
        std::array<char, 4096> buffer{};
        while (true) {
            const ssize_t count =
                ::read(output_fd_.get(), buffer.data(), buffer.size());
            if (count > 0) {
                output_.append(buffer.data(),
                               static_cast<std::size_t>(count));
                continue;
            }
            if (count < 0 && errno == EINTR) {
                continue;
            }
            return;
        }
    }

    std::uint16_t port_;
    pid_t pid_{-1};
    int exit_status_{-1};
    UniqueFd output_fd_;
    std::string output_;
};

TEST(TelemetryServerIntegrationTest,
     ManagesThreeRobotsAndClosesClientsOnShutdown) {
    const std::uint16_t port = reserve_port();
    ServerProcess server(port);

    auto robot1 = connect_to_server(port);
    auto robot2 = connect_to_server(port);
    auto robot3 = connect_to_server(port);

    send_frame(robot1.get(), 1, 100);
    send_frame(robot2.get(), 2, 200);
    send_frame(robot3.get(), 3, 300);

    ASSERT_TRUE(server.wait_for_log("Robot 1 sequence=100"));
    ASSERT_TRUE(server.wait_for_log("Robot 2 sequence=200"));
    ASSERT_TRUE(server.wait_for_log("Robot 3 sequence=300"));

    auto duplicate = connect_to_server(port);
    send_frame(duplicate.get(), 1, 999);
    ASSERT_TRUE(server.wait_for_log("Rejected duplicate robot 1"));
    EXPECT_TRUE(wait_for_peer_close(duplicate.get()));

    send_frame(robot1.get(), 1, 101);
    ASSERT_TRUE(server.wait_for_log("Robot 1 sequence=101"));

    const auto partial_frame = telemetry::encode_v2(make_telemetry(2, 201));
    send_bytes(robot2.get(), partial_frame.data(), partial_frame.size() / 2);
    robot2.reset();
    ASSERT_TRUE(server.wait_for_log("Robot 2 offline"));

    send_frame(robot1.get(), 1, 102);
    send_frame(robot3.get(), 3, 301);
    ASSERT_TRUE(server.wait_for_log("Robot 1 sequence=102"));
    ASSERT_TRUE(server.wait_for_log("Robot 3 sequence=301"));

    robot2 = connect_to_server(port);
    send_frame(robot2.get(), 2, 202);
    ASSERT_TRUE(server.wait_for_log("Robot 2 sequence=202"));

    send_frame(robot3.get(), 4, 400);
    ASSERT_TRUE(server.wait_for_log("Rejected robot ID change"));
    ASSERT_TRUE(server.wait_for_log("Robot 3 offline"));
    EXPECT_TRUE(wait_for_peer_close(robot3.get()));

    robot3 = connect_to_server(port);
    send_frame(robot3.get(), 3, 302);
    ASSERT_TRUE(server.wait_for_log("Robot 3 sequence=302"));

    const int status = server.stop();
    EXPECT_TRUE(WIFEXITED(status));
    EXPECT_EQ(WEXITSTATUS(status), 0);
    EXPECT_TRUE(wait_for_peer_close(robot1.get()));
    EXPECT_TRUE(wait_for_peer_close(robot2.get()));
    EXPECT_TRUE(wait_for_peer_close(robot3.get()));
    EXPECT_TRUE(can_bind_port(port));
}

}  // namespace
