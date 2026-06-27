#include "upper_monitor/VideoEncoder.h"

#include <cstddef>

namespace {

constexpr std::uint8_t kH264NalHeader = 0x65;
constexpr std::uint8_t kH265NalHeader = 0x26;
constexpr std::uint8_t kInterFrameMarker = 0x41;
constexpr std::uint8_t kCompressionStride = 4;

std::uint8_t codecHeader(VideoCodec codec, bool keyFrame)
{
    if (!keyFrame) {
        return kInterFrameMarker;
    }

    return codec == VideoCodec::H265 ? kH265NalHeader : kH264NalHeader;
}

} // namespace

VideoEncoder::VideoEncoder(VideoCodec codec, std::uint32_t keyFrameInterval)
    : codec_(codec),
      keyFrameInterval_(keyFrameInterval == 0 ? 1 : keyFrameInterval),
      encodedFrameCount_(0)
{
}

EncodedVideoPacket VideoEncoder::encode(const CameraFrame& frame)
{
    EncodedVideoPacket packet{};
    packet.sequence = encodedFrameCount_;
    packet.frameId = frame.frameId;
    packet.timestampMs = frame.timestampMs;
    packet.width = frame.width;
    packet.height = frame.height;
    packet.codec = codec_;
    packet.keyFrame = shouldEmitKeyFrame(frame);
    packet.payload.reserve((frame.pixels.size() / kCompressionStride) + 8);

    // 面试考点: 这里模拟 H264/H265 的 NAL 结构边界, 不引入播放和真实编解码依赖.
    packet.payload.push_back(0x00);
    packet.payload.push_back(0x00);
    packet.payload.push_back(0x00);
    packet.payload.push_back(0x01);
    packet.payload.push_back(codecHeader(codec_, packet.keyFrame));

    for (std::size_t i = 0; i < frame.pixels.size(); i += kCompressionStride) {
        packet.payload.push_back(frame.pixels[i]);
    }

    ++encodedFrameCount_;
    return packet;
}

CameraFrame VideoEncoder::decode(const EncodedVideoPacket& packet) const
{
    CameraFrame frame{};
    frame.frameId = packet.frameId;
    frame.timestampMs = packet.timestampMs;
    frame.width = packet.width;
    frame.height = packet.height;
    frame.keyFrameHint = packet.keyFrame;

    if (packet.payload.size() <= 5) {
        return frame;
    }

    const std::size_t sourceBytes = packet.payload.size() - 5;
    frame.pixels.reserve(sourceBytes * kCompressionStride);
    for (std::size_t i = 5; i < packet.payload.size(); ++i) {
        frame.pixels.insert(frame.pixels.end(), kCompressionStride, packet.payload[i]);
    }

    const std::size_t expectedSize = static_cast<std::size_t>(frame.width) * frame.height * 3;
    if (expectedSize > 0 && frame.pixels.size() > expectedSize) {
        frame.pixels.resize(expectedSize);
    }

    return frame;
}

VideoCodec VideoEncoder::codec() const
{
    return codec_;
}

void VideoEncoder::setCodec(VideoCodec codec)
{
    codec_ = codec;
}

bool VideoEncoder::shouldEmitKeyFrame(const CameraFrame& frame) const
{
    return frame.keyFrameHint || encodedFrameCount_ % keyFrameInterval_ == 0;
}
