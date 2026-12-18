// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <algorithm>
#include <vector>

namespace vier {

struct AudioBuffer {
    int sampleRate = 48000;
    int channels = 2;
    std::vector<float> samples; // interleaved

    int frameCount() const { return channels > 0 ? static_cast<int>(samples.size() / static_cast<std::size_t>(channels)) : 0; }
    Us durationUs() const { return sampleRate > 0 ? secondsToUs(static_cast<double>(frameCount()) / sampleRate) : 0; }
    float at(int frame, int channel) const {
        if (frame < 0 || channel < 0 || channel >= channels) return 0.0f;
        std::size_t idx = static_cast<std::size_t>(frame) * channels + channel;
        return idx < samples.size() ? samples[idx] : 0.0f;
    }
    void set(int frame, int channel, float v) {
        if (frame < 0 || channel < 0 || channel >= channels) return;
        std::size_t idx = static_cast<std::size_t>(frame) * channels + channel;
        if (idx >= samples.size()) samples.resize(idx + 1, 0.0f);
        samples[idx] = v;
    }
    static AudioBuffer silence(int sampleRate, int channels, int frames) {
        AudioBuffer b;
        b.sampleRate = sampleRate;
        b.channels = channels;
        b.samples.assign(static_cast<std::size_t>(std::max(0, frames)) * std::max(1, channels), 0.0f);
        return b;
    }
    // Linear-interpolation resample to another sample rate (mono-mix aware).
    AudioBuffer resampledTo(int newRate) const;
    AudioBuffer remixedTo(int newChannels) const;
    float peak() const;
    double rms() const;
};

} // namespace vier
