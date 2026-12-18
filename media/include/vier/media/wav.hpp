// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/audio_buffer.hpp"

#include <optional>
#include <string>

namespace vier {

struct WavHeaderInfo {
    int sampleRate = 0;
    int channels = 0;
    int bitsPerSample = 0;
    Us durationUs = 0;
};

std::optional<WavHeaderInfo> probeWav(const std::string& path);
std::optional<AudioBuffer> readWav(const std::string& path);
bool writeWav(const std::string& path, const AudioBuffer& buffer);

} // namespace vier
