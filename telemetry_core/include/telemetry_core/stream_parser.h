#ifndef TELEMETRY_CORE_STREAM_PARSER_H
#define TELEMETRY_CORE_STREAM_PARSER_H

#include "telemetry_core/wire_protocol.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace telemetry {

struct ParserStatistics {
    std::size_t accepted_frames = 0;
    std::size_t dropped_bytes = 0;
    std::size_t checksum_errors = 0;
    std::size_t invalid_frames = 0;
};

class StreamParser {
public:
    std::vector<DecodeResult> push(const std::uint8_t* data,
                                   std::size_t size);

    std::size_t buffered_bytes() const noexcept;

    const ParserStatistics& statistics() const noexcept;

    void reset() noexcept;

private:
    std::vector<std::uint8_t> buffer_;
    ParserStatistics statistics_{};
};

} // namespace telemetry

#endif // TELEMETRY_CORE_STREAM_PARSER_H
