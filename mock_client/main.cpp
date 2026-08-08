#include "telemetry_core/wire_protocol.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

volatile std::sig_atomic_t g_stop_requested = 0;

void handle_stop_signal(int)
{
    g_stop_requested = 1;
}

constexpr const char* kDefaultHost = "127.0.0.1";
constexpr std::uint16_t kDefaultPort = 9000;
constexpr std::uint8_t kDefaultDeviceId = 1;
constexpr int kLoopIntervalMs = 50;
constexpr float kWheelRadiusMeters = 0.05F;
constexpr float kHalfLengthMeters = 0.11593F;
constexpr float kHalfWidthMeters = 0.15511F;

enum class SendMode {
    Normal,
    Sticky,
    Half,
    Error,
    Mixed
};

#ifdef _WIN32
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

class SocketRuntime {
public:
    SocketRuntime()
    {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            throw std::runtime_error("WSAStartup failed");
        }
#endif
    }

    ~SocketRuntime()
    {
#ifdef _WIN32
        WSACleanup();
#endif
    }

    SocketRuntime(const SocketRuntime&) = delete;
    SocketRuntime& operator=(const SocketRuntime&) = delete;
};

class TcpClient {
public:
    TcpClient(const std::string& host, std::uint16_t port)
        : socket_(::socket(AF_INET, SOCK_STREAM, 0))
    {
        if (socket_ == kInvalidSocket) {
            throw std::runtime_error("create socket failed");
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);

        if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
            close_socket();
            throw std::runtime_error("invalid IPv4 address");
        }

        if (::connect(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            close_socket();
            throw std::runtime_error("connect failed");
        }
    }

    ~TcpClient()
    {
        close_socket();
    }

    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;

    void send_all(const void* data, std::size_t size)
    {
        const auto* bytes = static_cast<const char*>(data);
        std::size_t sent_total = 0;

        while (sent_total < size) {
            const int sent = ::send(socket_,
                                    bytes + sent_total,
                                    static_cast<int>(size - sent_total),
                                    0);
            if (sent <= 0) {
                throw std::runtime_error("send failed");
            }

            sent_total += static_cast<std::size_t>(sent);
        }
    }

private:
    void close_socket()
    {
        if (socket_ == kInvalidSocket) {
            return;
        }

#ifdef _WIN32
        closesocket(socket_);
#else
        close(socket_);
#endif
        socket_ = kInvalidSocket;
    }

    SocketHandle socket_;
};

std::uint16_t parse_port(const char* text)
{
    const int value = std::stoi(text);
    if (value <= 0 || value > 65535) {
        throw std::out_of_range("port out of range");
    }

    return static_cast<std::uint16_t>(value);
}

std::uint8_t parse_device_id(const char* text)
{
    const int value = std::stoi(text);
    if (value < 0 || value > 255) {
        throw std::out_of_range("device id out of range");
    }

    return static_cast<std::uint8_t>(value);
}

SendMode parse_send_mode(const char* text)
{
    const std::string value(text);
    if (value == "normal") {
        return SendMode::Normal;
    }
    if (value == "sticky") {
        return SendMode::Sticky;
    }
    if (value == "half") {
        return SendMode::Half;
    }
    if (value == "error") {
        return SendMode::Error;
    }
    if (value == "mixed") {
        return SendMode::Mixed;
    }

    throw std::invalid_argument("send mode must be normal, sticky, half, error, or mixed");
}

std::uint64_t current_timestamp_ms()
{
    const auto now =
        std::chrono::system_clock::now().time_since_epoch();

    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            now).count());
}

telemetry::TelemetryData make_mock_telemetry(
    std::uint8_t device_id,
    std::uint32_t sequence,
    std::uint64_t timestamp_ms,
    float t)
{
    telemetry::TelemetryData data{};
    data.robot_id = device_id;
    data.sequence = sequence;
    data.timestamp_ms = timestamp_ms;
    data.x = std::cos(t) * 10.0F;
    data.y = std::sin(t) * 10.0F;
    data.heading_degrees =
        std::fmod(t * 30.0F, 360.0F);
    data.battery_percent =
        80.0F + std::sin(t * 0.2F) * 10.0F;
    data.status = telemetry::RobotStatus::Running;

    const float vx = -std::sin(t) * 10.0F;
    const float vy = std::cos(t) * 10.0F;
    const float omega =
        30.0F * 3.1415926F / 180.0F;

    const float rotation_term =
        (kHalfLengthMeters + kHalfWidthMeters) * omega;

    data.wheel_speeds = {
        (vx - vy - rotation_term) / kWheelRadiusMeters,
        (vx + vy + rotation_term) / kWheelRadiusMeters,
        (vx + vy - rotation_term) / kWheelRadiusMeters,
        (vx - vy + rotation_term) / kWheelRadiusMeters
    };

    return data;
}

void send_half_frame(
    TcpClient& client,
    const std::vector<std::uint8_t>& frame)
{
    const std::size_t first_part_size = frame.size() / 2;

    client.send_all(frame.data(), first_part_size);
    std::this_thread::sleep_for(
        std::chrono::milliseconds(10));

    client.send_all(frame.data() + first_part_size,
                    frame.size() - first_part_size);
}

void send_error_frame(
    TcpClient& client,
    std::vector<std::uint8_t> frame)
{
    frame.back() ^= 0xFFU;
    client.send_all(frame.data(), frame.size());
}

std::uint32_t send_frame_by_mode(
    TcpClient& client,
    const std::vector<std::uint8_t>& frame,
    const std::vector<std::uint8_t>& next_frame,
    SendMode mode,
    std::uint32_t sequence)
{
    if (mode == SendMode::Mixed) {
        switch (sequence % 4U) {
        case 0:
            mode = SendMode::Sticky;
            break;

        case 1:
            mode = SendMode::Half;
            break;

        case 2:
            mode = SendMode::Error;
            break;

        default:
            mode = SendMode::Normal;
            break;
        }
    }

    switch (mode) {
    case SendMode::Normal:
        client.send_all(frame.data(), frame.size());
        return 1;

    case SendMode::Sticky:
        client.send_all(frame.data(), frame.size());
        client.send_all(next_frame.data(), next_frame.size());
        return 2;

    case SendMode::Half:
        send_half_frame(client, frame);
        return 1;

    case SendMode::Error:
        send_error_frame(client, frame);
        return 1;

    case SendMode::Mixed:
        break;
    }

    throw std::logic_error("unreachable send mode");
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        std::signal(SIGINT, handle_stop_signal);
        std::signal(SIGTERM, handle_stop_signal);

        const std::string host = argc > 1 ? argv[1] : kDefaultHost;
        const std::uint16_t port = argc > 2 ? parse_port(argv[2]) : kDefaultPort;
        const std::uint8_t device_id = argc > 3 ? parse_device_id(argv[3]) : kDefaultDeviceId;
        const SendMode sendMode = argc > 4 ? parse_send_mode(argv[4]) : SendMode::Normal;

        SocketRuntime runtime;
        TcpClient client(host, port);

        std::cout << "Mock client connected to " << host << ':' << port << '\n';

        float t = 0.0F;
        std::uint32_t sequence = 0;
        while (!g_stop_requested) {
            // 面试考点: 麦克纳姆轮逆运动学把底盘速度(vx, vy, omega)映射到四个轮子的角速度.
            // 面试考点: 这里保持数据生成在 C++ 侧完成, QML 只绑定最终属性, 避免把业务数据逻辑放进界面层.
            const std::uint64_t timestamp_ms =
    current_timestamp_ms();

const telemetry::TelemetryData data =
    make_mock_telemetry(device_id,
                        sequence,
                        timestamp_ms,
                        t);

const telemetry::TelemetryData next_data =
    make_mock_telemetry(device_id,
                        sequence + 1U,
                        timestamp_ms + kLoopIntervalMs,
                        t + 0.05F);

const std::vector<std::uint8_t> frame =
    telemetry::encode_v2(data);

const std::vector<std::uint8_t> next_frame =
    telemetry::encode_v2(next_data);

const std::uint32_t sent_frame_count =
    send_frame_by_mode(client,
                       frame,
                       next_frame,
                       sendMode,
                       sequence);

std::this_thread::sleep_for(
    std::chrono::milliseconds(kLoopIntervalMs));

sequence += sent_frame_count;
t += 0.05F * static_cast<float>(sent_frame_count);
        }
        std::cout << "Robot simulator stopped\n";
    } catch (const std::exception& ex) {
        std::cerr << "Mock client error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
