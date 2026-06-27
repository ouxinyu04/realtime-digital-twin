#include "protocol.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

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

agv_protocol::AgvPacket make_mock_packet(std::uint8_t device_id, float t)
{
    const float pos_x = std::cos(t) * 10.0F;
    const float pos_y = std::sin(t) * 10.0F;
    const float yaw = std::fmod(t * 30.0F, 360.0F);
    const float battery = 80.0F + std::sin(t * 0.2F) * 10.0F;
    const float vx = -std::sin(t) * 10.0F;
    const float vy = std::cos(t) * 10.0F;
    const float omega = 30.0F * 3.1415926F / 180.0F;
    const float rotationTerm = (kHalfLengthMeters + kHalfWidthMeters) * omega;
    // 面试考点: 麦克纳姆轮逆运动学把底盘速度映射到四个轮子的角速度.
    float wheel_speeds[agv_protocol::kWheelCount] = {
        (vx - vy - rotationTerm) / kWheelRadiusMeters,
        (vx + vy + rotationTerm) / kWheelRadiusMeters,
        (vx + vy - rotationTerm) / kWheelRadiusMeters,
        (vx - vy + rotationTerm) / kWheelRadiusMeters
    };

    return agv_protocol::make_packet(device_id, pos_x, pos_y, yaw, battery, wheel_speeds);
}

void send_half_packet(TcpClient& client, const agv_protocol::AgvPacket& packet)
{
    constexpr std::size_t kFirstPartSize = agv_protocol::kPacketSize / 2;
    const auto* bytes = reinterpret_cast<const char*>(&packet);
    client.send_all(bytes, kFirstPartSize);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    client.send_all(bytes + kFirstPartSize, agv_protocol::kPacketSize - kFirstPartSize);
}

void send_error_packet(TcpClient& client, agv_protocol::AgvPacket packet)
{
    packet.crc8 ^= 0xFF;
    client.send_all(&packet, sizeof(packet));
}

void send_packet_by_mode(TcpClient& client,
                         const agv_protocol::AgvPacket& packet,
                         const agv_protocol::AgvPacket& nextPacket,
                         SendMode mode,
                         std::uint64_t sequence)
{
    if (mode == SendMode::Mixed) {
        switch (sequence % 4) {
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
        client.send_all(&packet, sizeof(packet));
        break;
    case SendMode::Sticky:
        client.send_all(&packet, sizeof(packet));
        client.send_all(&nextPacket, sizeof(nextPacket));
        break;
    case SendMode::Half:
        send_half_packet(client, packet);
        break;
    case SendMode::Error:
        send_error_packet(client, packet);
        break;
    case SendMode::Mixed:
        break;
    }
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        const std::string host = argc > 1 ? argv[1] : kDefaultHost;
        const std::uint16_t port = argc > 2 ? parse_port(argv[2]) : kDefaultPort;
        const std::uint8_t device_id = argc > 3 ? parse_device_id(argv[3]) : kDefaultDeviceId;
        const SendMode sendMode = argc > 4 ? parse_send_mode(argv[4]) : SendMode::Normal;

        SocketRuntime runtime;
        TcpClient client(host, port);

        std::cout << "Mock client connected to " << host << ':' << port << '\n';

        float t = 0.0F;
        std::uint64_t sequence = 0;
        while (true) {
            // 面试考点: 麦克纳姆轮逆运动学把底盘速度(vx, vy, omega)映射到四个轮子的角速度.
            // 面试考点: 这里保持数据生成在 C++ 侧完成, QML 只绑定最终属性, 避免把业务数据逻辑放进界面层.
            const auto packet = make_mock_packet(device_id, t);
            const auto nextPacket = make_mock_packet(device_id, t + 0.025F);
            send_packet_by_mode(client, packet, nextPacket, sendMode, sequence);

            std::this_thread::sleep_for(std::chrono::milliseconds(kLoopIntervalMs));
            t += 0.05F;
            ++sequence;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Mock client error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
