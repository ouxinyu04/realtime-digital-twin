#ifndef TELEMETRY_CORE_CHECKSUM_H
#define TELEMETRY_CORE_CHECKSUM_H

#include <cstddef>
#include <cstdint>

namespace telemetry {

std::uint8_t xor_checksum(const std::uint8_t* data,
                          std::size_t size) noexcept;

} // namespace telemetry

#endif // TELEMETRY_CORE_CHECKSUM_H
