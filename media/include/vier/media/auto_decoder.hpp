// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/media.hpp"

namespace vier {

// Tries FFmpeg first (when built in), then the software decoder.
class AutoDecoder : public IDecoder {
public:
    bool supports(const MediaAsset& asset) const override;
    std::optional<Frame> decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) override;
    std::optional<AudioBuffer> decodeAudio(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels) override;
private:
    SoftwareDecoder software_;
#ifdef VIER_HAS_FFMPEG
    FFmpegDecoder ffmpeg_;
#endif
};

} // namespace vier
