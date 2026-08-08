#include "telemetry_core/stream_parser.h"

namespace telemetry {
namespace {

std::size_t find_header(
    const std::vector<std::uint8_t>& buffer)
{
    for (std::size_t i = 0; i + 1 < buffer.size(); ++i) {
        if (buffer[i] == kFrameHeader1
            && buffer[i + 1] == kFrameHeader2) {
            return i;
        }
    }

    return buffer.size();
}

std::size_t frame_size_for_payload(
    std::uint8_t payload_size) noexcept
{
    if (payload_size == kV1PayloadSize) {
        return kV1FrameSize;
    }

    if (payload_size == kV2PayloadSize) {
        return kV2FrameSize;
    }

    return 0;
}

} // namespace

std::vector<DecodeResult> StreamParser::push(
    const std::uint8_t* data,
    std::size_t size)
{
    std::vector<DecodeResult> decoded_frames;

    if (data == nullptr && size > 0) {
        ++statistics_.invalid_frames;
        return decoded_frames;
    }

    if (size > 0) {
        buffer_.insert(buffer_.end(), data, data + size);
    }

    while (true) {
        if (buffer_.size() < 2) {
            break;
        }

        if (buffer_[0] != kFrameHeader1
            || buffer_[1] != kFrameHeader2) {
            const std::size_t header_offset =
                find_header(buffer_);

            if (header_offset < buffer_.size()) {
                statistics_.dropped_bytes += header_offset;
                buffer_.erase(buffer_.begin(),
                              buffer_.begin() + header_offset);
                continue;
            }

            const bool keep_last_byte =
                buffer_.back() == kFrameHeader1;

            const std::size_t keep_count =
                keep_last_byte ? 1U : 0U;

            statistics_.dropped_bytes +=
                buffer_.size() - keep_count;

            if (keep_last_byte) {
                const std::uint8_t last_byte = buffer_.back();
                buffer_.assign(1, last_byte);
            } else {
                buffer_.clear();
            }

            break;
        }

        if (buffer_.size() < kFixedHeaderSize) {
            break;
        }

        const std::size_t frame_size =
            frame_size_for_payload(buffer_[3]);

        if (frame_size == 0) {
            ++statistics_.invalid_frames;
            ++statistics_.dropped_bytes;
            buffer_.erase(buffer_.begin());
            continue;
        }

        if (buffer_.size() < frame_size) {
            break;
        }

        DecodeResult result =
            decode_frame(buffer_.data(), frame_size);

        if (result.ok()) {
            decoded_frames.push_back(result);
            ++statistics_.accepted_frames;
            buffer_.erase(buffer_.begin(),
                          buffer_.begin() + frame_size);
            continue;
        }

        ++statistics_.invalid_frames;

        if (result.error == DecodeError::ChecksumMismatch) {
            ++statistics_.checksum_errors;
            ++statistics_.dropped_bytes;
            buffer_.erase(buffer_.begin());
            continue;
        }

        statistics_.dropped_bytes += frame_size;
        buffer_.erase(buffer_.begin(),
                      buffer_.begin() + frame_size);
    }

    return decoded_frames;
}

std::size_t StreamParser::buffered_bytes() const noexcept
{
    return buffer_.size();
}

const ParserStatistics&
StreamParser::statistics() const noexcept
{
    return statistics_;
}

void StreamParser::reset() noexcept
{
    buffer_.clear();
    statistics_ = {};
}

} // namespace telemetry
