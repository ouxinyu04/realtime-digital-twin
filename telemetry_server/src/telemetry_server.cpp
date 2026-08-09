#include "telemetry_server/telemetry_server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/epoll.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <iostream>
#include <system_error>

namespace telemetry_server {

namespace {

[[noreturn]] void throw_system_error(const char* operation) {
    throw std::system_error(errno, std::generic_category(), operation);
}

volatile std::sig_atomic_t g_stop_requested = 0;

void handle_stop_signal(int) {
    g_stop_requested = 1;
}

}  // namespace

void install_signal_handlers() {
    struct sigaction action {};
    action.sa_handler = handle_stop_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (::sigaction(SIGINT, &action, nullptr) < 0) {
        throw_system_error("sigaction SIGINT");
    }

    if (::sigaction(SIGTERM, &action, nullptr) < 0) {
        throw_system_error("sigaction SIGTERM");
    }
}

TelemetryServer::TelemetryServer(std::uint16_t port)
    : port_(port) {
    create_listen_socket();
    create_epoll();
}

void TelemetryServer::run() {
    std::cout << "Telemetry server listening on port "
              << port_ << '\n';

    std::array<epoll_event, 16> events{};

    while (g_stop_requested == 0) {
        const int ready_count =
            ::epoll_wait(epoll_fd_.get(),
                         events.data(),
                         static_cast<int>(events.size()),
                         -1);

        if (ready_count < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw_system_error("epoll_wait");
        }

        for (int index = 0; index < ready_count; ++index) {
            const int event_fd = events[index].data.fd;

            if (event_fd == listen_fd_.get()) {
                accept_clients();
            } else {
                handle_client_event(event_fd, events[index].events);
            }
        }
    }

    clients_.clear();
    std::cout << "Telemetry server stopped\n";
}

void TelemetryServer::create_listen_socket() {
    UniqueFd socket_fd(::socket(AF_INET, SOCK_STREAM, 0));
    if (!socket_fd) {
        throw_system_error("socket");
    }

    const int reuse_address = 1;
    if (::setsockopt(socket_fd.get(),
                     SOL_SOCKET,
                     SO_REUSEADDR,
                     &reuse_address,
                     sizeof(reuse_address)) < 0) {
        throw_system_error("setsockopt");
    }

    const int current_flags = ::fcntl(socket_fd.get(), F_GETFL, 0);
    if (current_flags < 0) {
        throw_system_error("fcntl F_GETFL");
    }

    if (::fcntl(socket_fd.get(),
                F_SETFL,
                current_flags | O_NONBLOCK) < 0) {
        throw_system_error("fcntl F_SETFL");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port_);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (::bind(socket_fd.get(),
               reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) < 0) {
        throw_system_error("bind");
    }

    if (::listen(socket_fd.get(), SOMAXCONN) < 0) {
        throw_system_error("listen");
    }

    listen_fd_ = std::move(socket_fd);
}

void TelemetryServer::create_epoll() {
    UniqueFd epoll_fd(::epoll_create1(EPOLL_CLOEXEC));
    if (!epoll_fd) {
        throw_system_error("epoll_create1");
    }

    epoll_event event{};
    event.events = EPOLLIN;
    event.data.fd = listen_fd_.get();

    if (::epoll_ctl(epoll_fd.get(),
                    EPOLL_CTL_ADD,
                    listen_fd_.get(),
                    &event) < 0) {
        throw_system_error("epoll_ctl listen socket");
    }

    epoll_fd_ = std::move(epoll_fd);
}

void TelemetryServer::accept_clients() {
    while (true) {
        sockaddr_in client_address{};
        socklen_t address_length = sizeof(client_address);

        const int client_fd =
            ::accept4(listen_fd_.get(),
                      reinterpret_cast<sockaddr*>(&client_address),
                      &address_length,
                      SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            if (errno == EINTR) {
                continue;
            }
            throw_system_error("accept4");
        }

        UniqueFd client_socket(client_fd);

        epoll_event event{};
        event.events = EPOLLIN | EPOLLRDHUP;
        event.data.fd = client_fd;

        if (::epoll_ctl(epoll_fd_.get(),
                        EPOLL_CTL_ADD,
                        client_fd,
                        &event) < 0) {
            std::cerr << "Failed to register client fd "
                      << client_fd << '\n';
            continue;
        }

        char address_text[INET_ADDRSTRLEN]{};
        const char* address =
            ::inet_ntop(AF_INET,
                        &client_address.sin_addr,
                        address_text,
                        sizeof(address_text));

        clients_.emplace(
            client_fd,
            ClientConnection{std::move(client_socket), {}, std::nullopt});

        std::cout << "Client connected: "
                  << (address != nullptr ? address : "unknown")
                  << ':' << ntohs(client_address.sin_port)
                  << ", fd=" << client_fd << '\n';
    }
}

void TelemetryServer::handle_client_event(int client_fd,
                                          std::uint32_t events) {
    if ((events & EPOLLIN) != 0U) {
        receive_client_data(client_fd);
    }

    if (clients_.find(client_fd) == clients_.end()) {
        return;
    }

    if ((events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0U) {
        close_client(client_fd);
    }
}

void TelemetryServer::receive_client_data(int client_fd) {
    auto client = clients_.find(client_fd);
    if (client == clients_.end()) {
        return;
    }

    std::array<std::uint8_t, 4096> buffer{};

    while (true) {
        const ssize_t received =
            ::recv(client_fd, buffer.data(), buffer.size(), 0);

        if (received > 0) {
            const auto results =
                client->second.parser.push(
                    buffer.data(),
                    static_cast<std::size_t>(received));

            for (const auto& result : results) {
                if (!result.ok()) {
                    continue;
                }

                const auto& data = result.telemetry;

                if (!client->second.robot_id.has_value()) {
                    const auto state = latest_states_.find(data.robot_id);
                    if (state != latest_states_.end() &&
                        state->second.online) {
                        std::cerr << "Rejected duplicate robot "
                                  << static_cast<int>(data.robot_id)
                                  << ", fd=" << client_fd << '\n';
                        close_client(client_fd);
                        return;
                    }

                    client->second.robot_id = data.robot_id;
                    std::cout << "Robot "
                              << static_cast<int>(data.robot_id)
                              << " online" << std::endl;
                } else if (client->second.robot_id.value() !=
                           data.robot_id) {
                    std::cerr << "Rejected robot ID change: fd="
                              << client_fd << ", expected="
                              << static_cast<int>(
                                     client->second.robot_id.value())
                              << ", received="
                              << static_cast<int>(data.robot_id)
                              << '\n';
                    close_client(client_fd);
                    return;
                }

                latest_states_[data.robot_id] = RobotState{data, true};

                std::cout << "Robot " << static_cast<int>(data.robot_id)
                          << " sequence=" << data.sequence
                          << " position=(" << data.x
                          << ", " << data.y << ')'
                          << " battery=" << data.battery_percent
                          << " status=" << static_cast<int>(data.status)
                          << std::endl;
            }
            continue;
        }

        if (received == 0) {
            close_client(client_fd);
            return;
        }

        if (errno == EINTR) {
            continue;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return;
        }

        std::cerr << "recv failed for fd " << client_fd
                  << ": " << std::strerror(errno) << '\n';
        close_client(client_fd);
        return;
    }
}

void TelemetryServer::close_client(int client_fd) {
    const auto client = clients_.find(client_fd);
    if (client == clients_.end()) {
        return;
    }

    if (::epoll_ctl(epoll_fd_.get(),
                    EPOLL_CTL_DEL,
                    client_fd,
                    nullptr) < 0 &&
        errno != ENOENT) {
        std::cerr << "epoll_ctl delete failed for fd "
                  << client_fd << ": "
                  << std::strerror(errno) << '\n';
    }

    if (client->second.robot_id.has_value()) {
        const std::uint8_t robot_id = client->second.robot_id.value();
        const auto state = latest_states_.find(robot_id);
        if (state != latest_states_.end()) {
            state->second.online = false;
        }

        std::cout << "Robot "
                  << static_cast<int>(robot_id)
                  << " offline" << std::endl;
    }

    clients_.erase(client);
    std::cout << "Client disconnected: fd="
              << client_fd << '\n';
}

}  // namespace telemetry_server