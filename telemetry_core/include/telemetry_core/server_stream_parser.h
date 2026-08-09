#ifndef TELEMETRY_CORE_SERVER_STREAM_PARSER_H
#define TELEMETRY_CORE_SERVER_STREAM_PARSER_H

#include "telemetry_core/server_protocol.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace telemetry {

struct ServerParserStatistics {
    std::size_t accepted_messages = 0;
    std::size_t dropped_bytes = 0;
    std::size_t checksum_errors = 0;
    std::size_t invalid_messages = 0;
};

class ServerStreamParser {
public:
    std::vector<ServerDecodeResult> push(const std::uint8_t* data,
                                         std::size_t size);

    std::size_t buffered_bytes() const noexcept;

    const ServerParserStatistics& statistics() const noexcept;

    void reset() noexcept;

private:
    std::vector<std::uint8_t> buffer_;
    ServerParserStatistics statistics_{};
};

} // namespace telemetry

#endif // TELEMETRY_CORE_SERVER_STREAM_PARSER_H
