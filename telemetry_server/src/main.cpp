#include "telemetry_server/telemetry_server.h"

#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

std::uint16_t parse_port(const char* text) {
    std::size_t parsed_length = 0;
    const unsigned long value = std::stoul(text, &parsed_length);

    if (text[parsed_length] != '\0' || value == 0 || value > 65535) {
        throw std::invalid_argument("port must be between 1 and 65535");
    }

    return static_cast<std::uint16_t>(value);
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc > 3) {
            std::cerr << "Usage: telemetry_server [robot_port] [viewer_port]\n";
            return 1;
        }

        const std::uint16_t robot_port =
            argc >= 2 ? parse_port(argv[1]) : 9100;
        const std::uint16_t viewer_port =
            argc >= 3 ? parse_port(argv[2]) : 9200;

        if (robot_port == viewer_port) {
            throw std::invalid_argument(
                "robot and viewer ports must be different");
        }

        telemetry_server::install_signal_handlers();
        telemetry_server::TelemetryServer server(robot_port, viewer_port);
        server.run();
    } catch (const std::exception& error) {
        std::cerr << "Telemetry server error: "
                  << error.what() << '\n';
        return 1;
    }

    return 0;
}
