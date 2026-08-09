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

TelemetryServer::TelemetryServer(std::uint16_t robot_port,
                                 std::uint16_t viewer_port)
    : robot_port_(robot_port),
      viewer_port_(viewer_port),
      listen_fd_(create_listen_socket(robot_port)),
      viewer_listen_fd_(create_listen_socket(viewer_port)) {
    create_epoll();
}

void TelemetryServer::run() {
    std::cout << "Telemetry server listening: robots="
              << robot_port_ << ", viewer=" << viewer_port_ << '\n';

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
            } else if (event_fd == viewer_listen_fd_.get()) {
                accept_viewer();
            } else if (viewer_.has_value() &&
                       event_fd == viewer_->socket_fd.get()) {
                handle_viewer_event(events[index].events);
            } else {
                handle_client_event(event_fd, events[index].events);
            }
        }
    }

    clients_.clear();
    viewer_.reset();
    std::cout << "Telemetry server stopped\n";
}

UniqueFd TelemetryServer::create_listen_socket(std::uint16_t port) {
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
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (::bind(socket_fd.get(),
               reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) < 0) {
        throw_system_error("bind");
    }

    if (::listen(socket_fd.get(), SOMAXCONN) < 0) {
        throw_system_error("listen");
    }

    return socket_fd;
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

    event.data.fd = viewer_listen_fd_.get();
    if (::epoll_ctl(epoll_fd.get(),
                    EPOLL_CTL_ADD,
                    viewer_listen_fd_.get(),
                    &event) < 0) {
        throw_system_error("epoll_ctl viewer listen socket");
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

void TelemetryServer::accept_viewer() {
    while (true) {
        const int viewer_fd =
            ::accept4(viewer_listen_fd_.get(),
                      nullptr,
                      nullptr,
                      SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (viewer_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            if (errno == EINTR) {
                continue;
            }
            throw_system_error("accept4 viewer");
        }

        UniqueFd viewer_socket(viewer_fd);
        if (viewer_.has_value()) {
            std::cerr << "Rejected additional viewer: fd="
                      << viewer_fd << '\n';
            continue;
        }

        epoll_event event{};
        event.events = EPOLLIN | EPOLLRDHUP;
        event.data.fd = viewer_fd;
        if (::epoll_ctl(epoll_fd_.get(),
                        EPOLL_CTL_ADD,
                        viewer_fd,
                        &event) < 0) {
            std::cerr << "Failed to register viewer fd "
                      << viewer_fd << '\n';
            continue;
        }

        viewer_.emplace(
            ViewerConnection{std::move(viewer_socket), {}, 0});
        std::cout << "Viewer connected: fd=" << viewer_fd << '\n';

        for (const auto& entry : latest_states_) {
            if (!entry.second.online) {
                continue;
            }
            enqueue_viewer_message(
                telemetry::encode_robot_online(entry.first));
            enqueue_viewer_message(
                telemetry::encode_telemetry_update(
                    entry.second.telemetry));
        }
    }
}

void TelemetryServer::handle_viewer_event(std::uint32_t events) {
    if ((events & EPOLLIN) != 0U) {
        receive_viewer_data();
    }
    if (!viewer_.has_value()) {
        return;
    }

    if ((events & EPOLLOUT) != 0U) {
        flush_viewer();
    }
    if (!viewer_.has_value()) {
        return;
    }

    if ((events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0U) {
        close_viewer();
    }
}

void TelemetryServer::receive_viewer_data() {
    if (!viewer_.has_value()) {
        return;
    }

    std::uint8_t byte = 0;
    while (true) {
        const ssize_t received =
            ::recv(viewer_->socket_fd.get(), &byte, sizeof(byte), 0);
        if (received > 0) {
            std::cerr << "Viewer sent unexpected data\n";
            close_viewer();
            return;
        }
        if (received == 0) {
            close_viewer();
            return;
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return;
        }
        close_viewer();
        return;
    }
}

void TelemetryServer::enqueue_viewer_message(
    const std::vector<std::uint8_t>& message) {
    if (!viewer_.has_value()) {
        return;
    }

    viewer_->send_buffer.insert(viewer_->send_buffer.end(),
                                message.begin(),
                                message.end());
    flush_viewer();
}

void TelemetryServer::flush_viewer() {
    if (!viewer_.has_value()) {
        return;
    }

    auto& connection = viewer_.value();
    while (connection.bytes_sent < connection.send_buffer.size()) {
        const std::size_t remaining =
            connection.send_buffer.size() - connection.bytes_sent;
        const ssize_t sent =
            ::send(connection.socket_fd.get(),
                   connection.send_buffer.data() + connection.bytes_sent,
                   remaining,
                   MSG_NOSIGNAL);

        if (sent > 0) {
            connection.bytes_sent += static_cast<std::size_t>(sent);
            continue;
        }
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (!update_viewer_events(true)) {
                close_viewer();
            }
            return;
        }

        close_viewer();
        return;
    }

    connection.send_buffer.clear();
    connection.bytes_sent = 0;
    if (!update_viewer_events(false)) {
        close_viewer();
    }
}

bool TelemetryServer::update_viewer_events(bool enable_write) {
    if (!viewer_.has_value()) {
        return false;
    }

    epoll_event event{};
    event.events = EPOLLIN | EPOLLRDHUP;
    if (enable_write) {
        event.events |= EPOLLOUT;
    }
    event.data.fd = viewer_->socket_fd.get();

    return ::epoll_ctl(epoll_fd_.get(),
                       EPOLL_CTL_MOD,
                       viewer_->socket_fd.get(),
                       &event) == 0;
}

void TelemetryServer::close_viewer() {
    if (!viewer_.has_value()) {
        return;
    }

    const int viewer_fd = viewer_->socket_fd.get();
    if (::epoll_ctl(epoll_fd_.get(),
                    EPOLL_CTL_DEL,
                    viewer_fd,
                    nullptr) < 0 &&
        errno != ENOENT) {
        std::cerr << "epoll_ctl delete viewer failed: "
                  << std::strerror(errno) << '\n';
    }

    viewer_.reset();
    std::cout << "Viewer disconnected: fd=" << viewer_fd << '\n';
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
                    enqueue_viewer_message(
                        telemetry::encode_robot_online(data.robot_id));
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
                enqueue_viewer_message(
                    telemetry::encode_telemetry_update(data));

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
        if (state != latest_states_.end() && state->second.online) {
            state->second.online = false;
            enqueue_viewer_message(
                telemetry::encode_robot_offline(robot_id));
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
