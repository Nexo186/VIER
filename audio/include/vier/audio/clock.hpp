// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <cstdint>

namespace vier {

// Audio-master sync clock: position is derived from the number of samples
// the audio device has consumed, so A/V sync cannot drift away from audio.
class SyncClock {
public:
    explicit SyncClock(int sampleRate = 48000) : sampleRate_(sampleRate > 0 ? sampleRate : 48000) {}
    void setSampleRate(int sr) { if (sr > 0) sampleRate_ = sr; }
    int sampleRate() const { return sampleRate_; }
    void seekUs(Us us) { samplesPlayed_ = static_cast<std::int64_t>(usToSeconds(us) * sampleRate_); }
    void advanceSamples(std::int64_t n) { samplesPlayed_ += n; if (samplesPlayed_ < 0) samplesPlayed_ = 0; }
    void reset() { samplesPlayed_ = 0; }
    std::int64_t samplesPlayed() const { return samplesPlayed_; }
    Us positionUs() const { return secondsToUs(static_cast<double>(samplesPlayed_) / sampleRate_); }
    double positionSeconds() const { return static_cast<double>(samplesPlayed_) / sampleRate_; }
    // Drift of a wall-clock shadow vs the audio master (for diagnostics).
    Us driftUs(Us wallClockUs) const { return wallClockUs - positionUs(); }
private:
    int sampleRate_ = 48000;
    std::int64_t samplesPlayed_ = 0;
};

} // namespace vier
