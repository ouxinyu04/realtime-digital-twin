#include "telemetry_core/server_stream_parser.h"

namespace telemetry {
namespace {

constexpr std::uint8_t kMagicLowByte =
    static_cast<std::uint8_t>(kServerMessageMagic & 0xFFU);
constexpr std::uint8_t kMagicHighByte =
    static_cast<std::uint8_t>((kServerMessageMagic >> 8U) & 0xFFU);

std::size_t find_magic(const std::vector<std::uint8_t>& buffer) {
    for (std::size_t index = 0; index + 1 < buffer.size(); ++index) {
        if (buffer[index] == kMagicLowByte &&
            buffer[index + 1] == kMagicHighByte) {
            return index;
        }
    }
    return buffer.size();
}

} // namespace

std::vector<ServerDecodeResult> ServerStreamParser::push(
    const std::uint8_t* data,
    std::size_t size) {
    std::vector<ServerDecodeResult> decoded_messages;

    if (data == nullptr && size > 0) {
        ++statistics_.invalid_messages;
        return decoded_messages;
    }
    if (size > 0) {
        buffer_.insert(buffer_.end(), data, data + size);
    }

    while (true) {
        if (buffer_.size() < 2) {
            break;
        }

        if (buffer_[0] != kMagicLowByte ||
            buffer_[1] != kMagicHighByte) {
            const std::size_t magic_offset = find_magic(buffer_);
            if (magic_offset < buffer_.size()) {
                statistics_.dropped_bytes += magic_offset;
                buffer_.erase(buffer_.begin(),
                              buffer_.begin() + magic_offset);
                continue;
            }

            const bool keep_last_byte = buffer_.back() == kMagicLowByte;
            const std::size_t keep_count = keep_last_byte ? 1U : 0U;
            statistics_.dropped_bytes += buffer_.size() - keep_count;
            if (keep_last_byte) {
                buffer_.assign(1, buffer_.back());
            } else {
                buffer_.clear();
            }
            break;
        }

        if (buffer_.size() < kServerMessageHeaderSize) {
            break;
        }

        ServerDecodeResult result =
            decode_server_message(buffer_.data(), buffer_.size());
        if (result.error == ServerDecodeError::IncompleteMessage) {
            break;
        }
        if (result.ok()) {
            decoded_messages.push_back(result);
            ++statistics_.accepted_messages;
            buffer_.erase(buffer_.begin(),
                          buffer_.begin() + result.message_size);
            continue;
        }

        ++statistics_.invalid_messages;
        if (result.error == ServerDecodeError::ChecksumMismatch) {
            ++statistics_.checksum_errors;
        }

        const bool discard_complete_message =
            result.error == ServerDecodeError::InvalidRobotStatus &&
            result.message_size > 0;
        const std::size_t discard_size =
            discard_complete_message ? result.message_size : 1U;
        statistics_.dropped_bytes += discard_size;
        buffer_.erase(buffer_.begin(),
                      buffer_.begin() + discard_size);
    }

    return decoded_messages;
}

std::size_t ServerStreamParser::buffered_bytes() const noexcept {
    return buffer_.size();
}

const ServerParserStatistics&
ServerStreamParser::statistics() const noexcept {
    return statistics_;
}

void ServerStreamParser::reset() noexcept {
    buffer_.clear();
    statistics_ = {};
}

} // namespace telemetry
