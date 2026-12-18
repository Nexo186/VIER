// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/media/auto_decoder.hpp"

namespace vier {

bool AutoDecoder::supports(const MediaAsset& asset) const {
    if (software_.supports(asset)) return true;
#ifdef VIER_HAS_FFMPEG
    return ffmpeg_.supports(asset);
#else
    return false;
#endif
}

std::optional<Frame> AutoDecoder::decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) {
#ifdef VIER_HAS_FFMPEG
    if (ffmpeg_.supports(asset)) {
        if (auto f = ffmpeg_.decodeFrame(asset, sourceUs, widthHint, heightHint)) return f;
    }
#endif
    return software_.decodeFrame(asset, sourceUs, widthHint, heightHint);
}

std::optional<AudioBuffer> AutoDecoder::decodeAudio(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels) {
#ifdef VIER_HAS_FFMPEG
    if (ffmpeg_.supports(asset)) {
        if (auto a = ffmpeg_.decodeAudio(asset, startUs, endUs, sampleRate, channels)) return a;
    }
#endif
    return software_.decodeAudio(asset, startUs, endUs, sampleRate, channels);
}

} // namespace vier
