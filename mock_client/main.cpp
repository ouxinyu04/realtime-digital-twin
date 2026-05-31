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

} // namespace

int main(int argc, char* argv[])
{
    try {
        const std::string host = argc > 1 ? argv[1] : kDefaultHost;
        const std::uint16_t port = argc > 2 ? parse_port(argv[2]) : kDefaultPort;
        const std::uint8_t device_id = argc > 3 ? parse_device_id(argv[3]) : kDefaultDeviceId;

        SocketRuntime runtime;
        TcpClient client(host, port);

        std::cout << "Mock client connected to " << host << ':' << port << '\n';

        float t = 0.0F;
        while (true) {
            const float pos_x = std::cos(t) * 10.0F;
            const float pos_y = std::sin(t) * 10.0F;
            const float yaw = std::fmod(t * 30.0F, 360.0F);
            const float battery = 80.0F + std::sin(t * 0.2F) * 10.0F;
            const float vx = -std::sin(t) * 10.0F;
            const float vy = std::cos(t) * 10.0F;
            const float omega = 30.0F * 3.1415926F / 180.0F;
            const float rotationTerm = (kHalfLengthMeters + kHalfWidthMeters) * omega;
            // 面试考点: 麦克纳姆轮逆运动学把底盘速度(vx, vy, omega)映射到四个轮子的角速度.
            // 面试考点: 这里保持数据生成在 C++ 侧完成, QML 只绑定最终属性, 避免把业务数据逻辑放进界面层.
            float wheel_speeds[agv_protocol::kWheelCount] = {
                (vx - vy - rotationTerm) / kWheelRadiusMeters,
                (vx + vy + rotationTerm) / kWheelRadiusMeters,
                (vx + vy - rotationTerm) / kWheelRadiusMeters,
                (vx - vy + rotationTerm) / kWheelRadiusMeters
            };

            const auto packet = agv_protocol::make_packet(device_id, pos_x, pos_y, yaw, battery, wheel_speeds);
            client.send_all(&packet, sizeof(packet));

            std::this_thread::sleep_for(std::chrono::milliseconds(kLoopIntervalMs));
            t += 0.05F;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Mock client error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
