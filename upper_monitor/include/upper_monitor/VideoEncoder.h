#ifndef UPPER_MONITOR_VIDEO_ENCODER_H
#define UPPER_MONITOR_VIDEO_ENCODER_H

#include <cstdint>
#include <vector>

enum class VideoCodec {
    H264,
    H265
};

struct CameraFrame {
    std::uint32_t frameId = 0;
    std::int64_t timestampMs = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    bool keyFrameHint = false;
    std::vector<std::uint8_t> pixels;
};

struct EncodedVideoPacket {
    std::uint32_t sequence = 0;
    std::uint32_t frameId = 0;
    std::int64_t timestampMs = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    VideoCodec codec = VideoCodec::H264;
    bool keyFrame = false;
    std::vector<std::uint8_t> payload;
};

class VideoEncoder {
public:
    explicit VideoEncoder(VideoCodec codec = VideoCodec::H264, std::uint32_t keyFrameInterval = 30);

    EncodedVideoPacket encode(const CameraFrame& frame);
    CameraFrame decode(const EncodedVideoPacket& packet) const;

    VideoCodec codec() const;
    void setCodec(VideoCodec codec);

private:
    bool shouldEmitKeyFrame(const CameraFrame& frame) const;

    VideoCodec codec_;
    std::uint32_t keyFrameInterval_;
    std::uint32_t encodedFrameCount_;
};

#endif // UPPER_MONITOR_VIDEO_ENCODER_H
