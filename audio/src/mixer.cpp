// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/audio/mixer.hpp"

#include "vier/audio/effects.hpp"

#include <algorithm>
#include <cmath>

namespace vier {
namespace {

double constantPowerPanGainL(double pan) {
    double angle = (std::max(-1.0, std::min(1.0, pan)) + 1.0) * 3.141592653589793 / 4.0;
    return std::cos(angle);
}
double constantPowerPanGainR(double pan) {
    double angle = (std::max(-1.0, std::min(1.0, pan)) + 1.0) * 3.141592653589793 / 4.0;
    return std::sin(angle);
}

void applyAudioEffectChain(AudioBuffer& buffer, const std::vector<EffectInstance>& effects, Us rangeStartLocal) {
    for (const auto& fx : effects) {
        if (!fx.enabled || !isAudioEffectType(fx.type)) continue;
        if (fx.type == "eq") applyEq(buffer, eqFromEffect(fx, rangeStartLocal));
        else if (fx.type == "compressor") applyCompressor(buffer, compressorFromEffect(fx, rangeStartLocal));
        else if (fx.type == "noise_reduction") applyNoiseReduction(buffer, fx.param("threshold_db", rangeStartLocal, -50.0), fx.param("strength", rangeStartLocal, 0.7));
        else if (fx.type == "limiter") applySoftLimiter(buffer, fx.param("ceiling", rangeStartLocal, 0.99));
        else if (fx.type == "gain") {
            double g = std::pow(10.0, fx.param("gain_db", rangeStartLocal, 0.0) / 20.0);
            for (float& s : buffer.samples) s = static_cast<float>(s * g);
        }
    }
}

} // namespace

AudioBuffer Mixer::renderRange(const Project& project, const Sequence& sequence, Us startUs, Us endUs,
                               const AudioProvider& provider, const MixSettings& settings) const {
    int sr = std::max(1, settings.sampleRate);
    int ch = std::max(1, settings.channels);
    int frames = static_cast<int>(std::max<Us>(0, endUs - startUs) == 0 ? 0 : (usToSeconds(endUs - startUs) * sr + 0.5));
    AudioBuffer mix = AudioBuffer::silence(sr, ch, frames);

    bool anySolo = false;
    for (const auto& t : sequence.tracks)
        if (t.kind == TrackKind::Audio && t.solo) anySolo = true;

    for (const auto& track : sequence.tracks) {
        if (track.kind != TrackKind::Audio) continue;
        if (track.muted) continue;
        if (anySolo && !track.solo) continue;
        if (track.locked) continue;
        AudioBuffer trackBuf = AudioBuffer::silence(sr, ch, frames);
        auto clips = sequence.clipsOnTrack(track.id);
        for (const Clip* clip : clips) {
            if (clip->endUs() <= startUs || clip->startUs >= endUs) continue;
            const MediaAsset* asset = !clip->assetId.empty() ? project.findAsset(clip->assetId) : nullptr;
            if (!asset) continue;
            // Source window overlapping the output range.
            Us overlapStart = std::max(startUs, clip->startUs);
            Us overlapEnd = std::min(endUs, clip->endUs());
            Us srcStart = clip->sourceTimeAt(overlapStart);
            Us srcEnd = clip->sourceTimeAt(overlapEnd);
            if (!clip->freeze) {
                // reverse playback walks source backwards; decode the span and flip.
                if (clip->reverse) std::swap(srcStart, srcEnd);
            }
            if (srcEnd < srcStart) std::swap(srcStart, srcEnd);
            // Speed: source span length for the overlap (decode then resample by speed in placement below).
            auto src = provider(*asset, srcStart, srcEnd, sr, 0);
            if (!src) continue;
            AudioBuffer decoded = *src;
            if (clip->reverse && !clip->freeze) {
                // Reverse samples in place.
                int fc = decoded.frameCount();
                for (int i = 0; i < fc / 2; ++i)
                    for (int c = 0; c < decoded.channels; ++c) {
                        float a = decoded.at(i, c), b = decoded.at(fc - 1 - i, c);
                        decoded.set(i, c, b);
                        decoded.set(fc - 1 - i, c, a);
                    }
            }
            if (settings.applyClipEffects) applyAudioEffectChain(decoded, clip->effects, overlapStart - clip->startUs);
            double clipGain = std::pow(10.0, clip->gainDb / 20.0);
            int outStartFrame = static_cast<int>(usToSeconds(overlapStart - startUs) * sr);
            int srcFrames = decoded.frameCount();
            for (int i = 0; i < srcFrames; ++i) {
                double timelinePos = static_cast<double>(i) / sr / std::max(0.01, clip->speed);
                Us tlTime = overlapStart + clip->startUs - clip->startUs + secondsToUs(timelinePos) + (overlapStart - clip->startUs) * 0;
                // Actual timeline instant of this output sample:
                Us sampleTl = overlapStart + secondsToUs(timelinePos);
                (void)tlTime;
                int outIdx = outStartFrame + static_cast<int>(timelinePos * sr);
                if (outIdx < 0 || outIdx >= frames) continue;
                double env = clip->envelopeAt(sampleTl);
                // Keyframed volume/gain/pan (local clip time).
                Us local = sampleTl - clip->startUs;
                double volDb = clip->param("volume_db", local, clip->gainDb);
                double gainHere = std::pow(10.0, volDb / 20.0) * clipGain / std::pow(10.0, clip->gainDb / 20.0);
                if (clip->params.count("volume_db") == 0) gainHere = std::pow(10.0, clip->gainDb / 20.0);
                double panHere = clip->param("pan", local, clip->pan);
                double gL = constantPowerPanGainL(panHere);
                double gR = constantPowerPanGainR(panHere);
                double mono = 0;
                for (int c = 0; c < decoded.channels; ++c) mono += decoded.at(i, c);
                mono /= std::max(1, decoded.channels);
                if (ch == 1) {
                    trackBuf.set(outIdx, 0, trackBuf.at(outIdx, 0) + static_cast<float>(mono * gainHere * env));
                } else {
                    double l = decoded.channels >= 1 ? decoded.at(i, 0) : mono;
                    double r = decoded.channels >= 2 ? decoded.at(i, 1) : mono;
                    if (decoded.channels == 1) { l = mono * gL * 1.414; r = mono * gR * 1.414; }
                    trackBuf.set(outIdx, 0, trackBuf.at(outIdx, 0) + static_cast<float>(l * gainHere * env));
                    trackBuf.set(outIdx, 1, trackBuf.at(outIdx, 1) + static_cast<float>(r * gainHere * env));
                }
            }
        }
        if (settings.applyTrackEffects) applyAudioEffectChain(trackBuf, track.effects, startUs);
        double trackGain = std::pow(10.0, track.gainDb / 20.0);
        double panGainsL = ch > 1 ? constantPowerPanGainL(track.pan) : 1.0;
        double panGainsR = ch > 1 ? constantPowerPanGainR(track.pan) : 1.0;
        for (int i = 0; i < frames; ++i) {
            for (int c = 0; c < ch; ++c) {
                double v = trackBuf.at(i, c) * trackGain;
                if (ch > 1) v *= (c == 0 ? panGainsL : panGainsR);
                mix.set(i, c, mix.at(i, c) + static_cast<float>(v));
            }
        }
    }
    applySoftLimiter(mix, 0.999);
    return mix;
}

std::map<std::string, MeterReading> Mixer::trackMeters(const Project& project, const Sequence& sequence, Us startUs, Us endUs,
                                                       const AudioProvider& provider, const MixSettings& settings) const {
    std::map<std::string, MeterReading> out;
    // Solo the sequence virtually per track by rendering with a filtered copy.
    for (const auto& track : sequence.tracks) {
        if (track.kind != TrackKind::Audio) continue;
        Sequence filtered = sequence;
        for (auto& t : filtered.tracks) {
            if (t.id == track.id) { t.muted = false; t.solo = true; }
            else if (t.kind == TrackKind::Audio) { t.muted = true; t.solo = false; }
        }
        AudioBuffer buf = renderRange(project, filtered, startUs, endUs, provider, settings);
        MeterReading m;
        m.peakLinear = buf.peak();
        m.rmsLinear = buf.rms();
        out[track.id] = m;
    }
    return out;
}

MeterReading Mixer::masterMeter(const AudioBuffer& buffer) const {
    MeterReading m;
    m.peakLinear = buffer.peak();
    m.rmsLinear = buffer.rms();
    return m;
}

} // namespace vier
