// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/audio_buffer.hpp"

namespace vier {

struct EqBand {
    enum class Type { LowShelf, Peaking, HighShelf };
    Type type = Type::Peaking;
    double frequencyHz = 1000.0;
    double gainDb = 0.0;
    double q = 1.0;
};
struct EqSettings {
    std::vector<EqBand> bands;
};
struct CompressorSettings {
    double thresholdDb = -18.0;
    double ratio = 4.0;
    double attackMs = 10.0;
    double releaseMs = 120.0;
    double makeupDb = 0.0;
};

void applyEq(AudioBuffer& buffer, const EqSettings& eq);
void applyCompressor(AudioBuffer& buffer, const CompressorSettings& comp);
// Gate-based noise reduction: suppresses low-level signal (hiss) between
// speech, with a smooth envelope. Documented as such (not spectral NR).
void applyNoiseReduction(AudioBuffer& buffer, double thresholdDb, double strength);
void applySoftLimiter(AudioBuffer& buffer, double ceiling = 0.99);

EqSettings eqFromEffect(const EffectInstance& fx, Us localUs);
CompressorSettings compressorFromEffect(const EffectInstance& fx, Us localUs);
bool isAudioEffectType(const std::string& type);

} // namespace vier
