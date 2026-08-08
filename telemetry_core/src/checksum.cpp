#include "telemetry_core/checksum.h"

namespace telemetry {

std::uint8_t xor_checksum(const std::uint8_t* data,
                          std::size_t size) noexcept
{
    std::uint8_t checksum = 0;

    for (std::size_t i = 0; i < size; ++i) {
        checksum ^= data[i];
    }

    return checksum;
}

} // namespace telemetry
