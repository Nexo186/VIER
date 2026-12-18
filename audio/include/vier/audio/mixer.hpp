// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"

#include <cmath>
#include <map>
#include <string>

namespace vier {

struct MeterReading {
    double peakLinear = 0.0;
    double rmsLinear = 0.0;
    double peakDb() const { return peakLinear > 0 ? 20.0 * std::log10(peakLinear) : -96.0; }
    double rmsDb() const { return rmsLinear > 0 ? 20.0 * std::log10(rmsLinear) : -96.0; }
};

struct MixSettings {
    int sampleRate = 48000;
    int channels = 2;
    bool applyTrackEffects = true;
    bool applyClipEffects = true;
};

class Mixer {
public:
    // Renders [startUs,endUs) of the sequence to interleaved float audio.
    // Audio-track solo/mute logic follows the DAW convention: if any track
    // is soloed, only soloed tracks sound.
    AudioBuffer renderRange(const Project& project, const Sequence& sequence, Us startUs, Us endUs,
                            const AudioProvider& provider, const MixSettings& settings = {}) const;
    // Per-track meters for the same range (for the mixer UI).
    std::map<std::string, MeterReading> trackMeters(const Project& project, const Sequence& sequence, Us startUs, Us endUs,
                                                    const AudioProvider& provider, const MixSettings& settings = {}) const;
    MeterReading masterMeter(const AudioBuffer& buffer) const;
};

inline double dbToLinear(double db) { return std::pow(10.0, db / 20.0); }
inline double linearToDb(double v) { return v > 0 ? 20.0 * std::log10(v) : -96.0; }

} // namespace vier
