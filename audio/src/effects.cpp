// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/audio/effects.hpp"

#include <algorithm>
#include <cmath>

namespace vier {
namespace {

constexpr double kPi = 3.14159265358979323846;
double clampSample(double v) { return std::max(-1.0, std::min(1.0, v)); }

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double run(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x;
        y2 = y1; y1 = y;
        return y;
    }
};

Biquad makeBand(const EqBand& band, double sampleRate) {
    double A = std::pow(10.0, band.gainDb / 40.0);
    double w0 = 2.0 * kPi * band.frequencyHz / sampleRate;
    double alpha = std::sin(w0) / (2.0 * std::max(0.05, band.q));
    double cosw = std::cos(w0);
    Biquad f;
    double a0;
    if (band.type == EqBand::Type::Peaking) {
        f.b0 = 1 + alpha * A;
        f.b1 = -2 * cosw;
        f.b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        f.a1 = -2 * cosw;
        f.a2 = 1 - alpha / A;
    } else if (band.type == EqBand::Type::LowShelf) {
        double sq = 2 * std::sqrt(A) * alpha;
        f.b0 = A * ((A + 1) - (A - 1) * cosw + sq);
        f.b1 = 2 * A * ((A - 1) - (A + 1) * cosw);
        f.b2 = A * ((A + 1) - (A - 1) * cosw - sq);
        a0 = (A + 1) + (A - 1) * cosw + sq;
        f.a1 = -2 * ((A - 1) + (A + 1) * cosw);
        f.a2 = (A + 1) + (A - 1) * cosw - sq;
    } else {
        double sq = 2 * std::sqrt(A) * alpha;
        f.b0 = A * ((A + 1) + (A - 1) * cosw + sq);
        f.b1 = -2 * A * ((A - 1) + (A + 1) * cosw);
        f.b2 = A * ((A + 1) + (A - 1) * cosw - sq);
        a0 = (A + 1) - (A - 1) * cosw + sq;
        f.a1 = 2 * ((A - 1) - (A + 1) * cosw);
        f.a2 = (A + 1) - (A - 1) * cosw - sq;
    }
    f.b0 /= a0; f.b1 /= a0; f.b2 /= a0; f.a1 /= a0; f.a2 /= a0;
    return f;
}

} // namespace

void applyEq(AudioBuffer& buffer, const EqSettings& eq) {
    if (eq.bands.empty() || buffer.frameCount() == 0) return;
    std::vector<Biquad> filters;
    for (const auto& band : eq.bands) filters.push_back(makeBand(band, buffer.sampleRate));
    // One filter state per channel per band is approximated with linked
    // stereo state: process per-channel with fresh states per channel.
    int ch = std::max(1, buffer.channels);
    std::vector<std::vector<Biquad>> perChannel(ch);
    for (int c = 0; c < ch; ++c)
        for (const auto& band : eq.bands) perChannel[c].push_back(makeBand(band, buffer.sampleRate));
    for (int i = 0; i < buffer.frameCount(); ++i) {
        for (int c = 0; c < ch; ++c) {
            double v = buffer.at(i, c);
            for (auto& f : perChannel[c]) v = f.run(v);
            buffer.set(i, c, static_cast<float>(clampSample(v)));
        }
    }
}

void applyCompressor(AudioBuffer& buffer, const CompressorSettings& comp) {
    if (buffer.frameCount() == 0 || comp.ratio <= 1.0) return;
    double sr = buffer.sampleRate;
    double attackCoeff = std::exp(-1.0 / (std::max(0.1, comp.attackMs) * 0.001 * sr));
    double releaseCoeff = std::exp(-1.0 / (std::max(0.1, comp.releaseMs) * 0.001 * sr));
    double threshold = std::pow(10.0, comp.thresholdDb / 20.0);
    double makeup = std::pow(10.0, comp.makeupDb / 20.0);
    double envelope = 0.0;
    int ch = std::max(1, buffer.channels);
    for (int i = 0; i < buffer.frameCount(); ++i) {
        double peakIn = 0;
        for (int c = 0; c < ch; ++c) peakIn = std::max(peakIn, std::abs(static_cast<double>(buffer.at(i, c))));
        double coeff = peakIn > envelope ? attackCoeff : releaseCoeff;
        envelope = coeff * envelope + (1 - coeff) * peakIn;
        double gain = 1.0;
        if (envelope > threshold && envelope > 0) {
            double excessDb = 20 * std::log10(envelope / threshold);
            double reducedDb = excessDb / comp.ratio;
            gain = std::pow(10.0, -reducedDb / 20.0) * makeup;
        }
        for (int c = 0; c < ch; ++c) buffer.set(i, c, static_cast<float>(clampSample(buffer.at(i, c) * gain)));
    }
}

void applyNoiseReduction(AudioBuffer& buffer, double thresholdDb, double strength) {
    if (strength <= 0 || buffer.frameCount() == 0) return;
    float threshold = static_cast<float>(std::pow(10.0, thresholdDb / 20.0));
    float s = static_cast<float>(std::max(0.0, std::min(1.0, strength)));
    int ch = std::max(1, buffer.channels);
    // Smoothed gate envelope so suppression doesn't chop speech transients.
    double envelope = 0.0;
    double coeff = 0.999;
    for (int i = 0; i < buffer.frameCount(); ++i) {
        double peakIn = 0;
        for (int c = 0; c < ch; ++c) peakIn = std::max(peakIn, std::abs(static_cast<double>(buffer.at(i, c))));
        envelope = coeff * envelope + (1 - coeff) * peakIn;
        double gate = envelope <= threshold ? (1.0 - s) : 1.0;
        // Partial reduction near threshold.
        if (envelope > threshold && envelope < threshold * 2) gate = 1.0 - s * (1.0 - (envelope - threshold) / threshold) * 0.5;
        for (int c = 0; c < ch; ++c) buffer.set(i, c, static_cast<float>(buffer.at(i, c) * gate));
    }
}

void applySoftLimiter(AudioBuffer& buffer, double ceiling) {
    double c = std::max(0.01, std::min(1.0, ceiling));
    for (float& s : buffer.samples) {
        double v = s;
        if (std::abs(v) > c) {
            double excess = (std::abs(v) - c);
            v = (v > 0 ? c : -c) + (v > 0 ? 1 : -1) * (excess / (1.0 + excess * 4.0)) * 0.1;
            if (std::abs(v) > 1.0) v = (v > 0 ? 1.0 : -1.0);
        }
        s = static_cast<float>(v);
    }
}

EqSettings eqFromEffect(const EffectInstance& fx, Us localUs) {
    EqSettings eq;
    // 3-band EQ effect: low/mid/high shelf+peak params.
    auto band = [&](const char* prefix, EqBand::Type type, double freq, double gainFallback) {
        std::string p(prefix);
        EqBand b;
        b.type = type;
        b.frequencyHz = fx.param(p + "_freq", localUs, freq);
        b.gainDb = fx.param(p + "_gain", localUs, gainFallback);
        b.q = fx.param(p + "_q", localUs, 1.0);
        if (b.gainDb != 0.0) eq.bands.push_back(b);
    };
    band("low", EqBand::Type::LowShelf, 120.0, 0.0);
    band("mid", EqBand::Type::Peaking, 1000.0, 0.0);
    band("high", EqBand::Type::HighShelf, 8000.0, 0.0);
    return eq;
}

CompressorSettings compressorFromEffect(const EffectInstance& fx, Us localUs) {
    CompressorSettings c;
    c.thresholdDb = fx.param("threshold_db", localUs, -18.0);
    c.ratio = fx.param("ratio", localUs, 4.0);
    c.attackMs = fx.param("attack_ms", localUs, 10.0);
    c.releaseMs = fx.param("release_ms", localUs, 120.0);
    c.makeupDb = fx.param("makeup_db", localUs, 0.0);
    return c;
}

bool isAudioEffectType(const std::string& type) {
    return type == "eq" || type == "compressor" || type == "noise_reduction" || type == "limiter" || type == "gain";
}

} // namespace vier
