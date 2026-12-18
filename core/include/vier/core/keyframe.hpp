// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <vector>

namespace vier {

enum class Easing { Linear, Hold, Smoothstep, EaseIn, EaseOut, EaseInOut, Bezier };

struct Keyframe {
    Us timeUs = 0;      // relative to owning clip/track local time
    double value = 0.0;
    Easing easing = Easing::EaseInOut;
    // Cubic-bezier control points (normalized segment space), used when easing == Bezier.
    double inX = 0.33, inY = 0.0, outX = 0.67, outY = 1.0;
};

inline double applyEasing(double u, Easing easing, const Keyframe& from, const Keyframe& to) {
    if (u <= 0.0) return 0.0;
    if (u >= 1.0) return 1.0;
    switch (easing) {
        case Easing::Linear: return u;
        case Easing::Hold: return 0.0;
        case Easing::Smoothstep: return u * u * (3.0 - 2.0 * u);
        case Easing::EaseIn: return u * u;
        case Easing::EaseOut: return 1.0 - (1.0 - u) * (1.0 - u);
        case Easing::EaseInOut: return u < 0.5 ? 2.0 * u * u : 1.0 - std::pow(-2.0 * u + 2.0, 2.0) / 2.0;
        case Easing::Bezier: {
            // Segment bezier: P0=(0,0) P1=(from.out) P2=(to.in) P3=(1,1). Solve x(t)=u.
            double x1 = from.outX, y1 = from.outY, x2 = to.inX, y2 = to.inY;
            double lo = 0.0, hi = 1.0, t = u;
            for (int iter = 0; iter < 24; ++iter) {
                double mt = 1.0 - t;
                double x = 3.0 * mt * mt * t * x1 + 3.0 * mt * t * t * x2 + t * t * t;
                if (std::abs(x - u) < 1e-6) break;
                if (x < u) lo = t; else hi = t;
                t = 0.5 * (lo + hi);
            }
            double mt = 1.0 - t;
            return 3.0 * mt * mt * t * y1 + 3.0 * mt * t * t * y2 + t * t * t;
        }
    }
    return u;
}

struct KeyframeTrack {
    std::vector<Keyframe> keys;
    double defaultValue = 0.0;
    bool empty() const { return keys.empty(); }

    void sortKeys() { std::sort(keys.begin(), keys.end(), [](const Keyframe& a, const Keyframe& b) { return a.timeUs < b.timeUs; }); }

    // Insert or replace a keyframe at (nearly) the same time.
    void insert(Us timeUs, double value, Easing easing = Easing::EaseInOut) {
        for (auto& k : keys) {
            if (std::llabs(static_cast<long long>(k.timeUs - timeUs)) < 1000) { k.value = value; k.easing = easing; return; }
        }
        keys.push_back(Keyframe{timeUs, value, easing, 0.33, 0.0, 0.67, 1.0});
        sortKeys();
    }
    bool removeNear(Us timeUs, Us toleranceUs = 1000) {
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if (std::llabs(static_cast<long long>(keys[i].timeUs - timeUs)) <= toleranceUs) {
                keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }
    double eval(Us timeUs) const {
        if (keys.empty()) return defaultValue;
        if (timeUs <= keys.front().timeUs) return keys.front().value;
        if (timeUs >= keys.back().timeUs) return keys.back().value;
        for (std::size_t i = 1; i < keys.size(); ++i) {
            if (timeUs < keys[i].timeUs) {
                const Keyframe& a = keys[i - 1];
                const Keyframe& b = keys[i];
                if (b.timeUs == a.timeUs) return b.value;
                double u = static_cast<double>(timeUs - a.timeUs) / static_cast<double>(b.timeUs - a.timeUs);
                double e = applyEasing(u, a.easing, a, b);
                return a.value + (b.value - a.value) * e;
            }
        }
        return keys.back().value;
    }
    void shift(Us deltaUs) { for (auto& k : keys) k.timeUs += deltaUs; }
    // Mirror times inside [0,duration] (reverse playback), values kept.
    void mirror(Us durationUs) {
        for (auto& k : keys) k.timeUs = durationUs - k.timeUs;
        sortKeys();
    }
    void dropOutside(Us startUs, Us endUs) {
        keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const Keyframe& k) { return k.timeUs < startUs || k.timeUs > endUs; }), keys.end());
    }
};

struct ColorRgba {
    double r = 1, g = 1, b = 1, a = 1;
};
struct ColorKey {
    Us timeUs = 0;
    ColorRgba value;
    Easing easing = Easing::EaseInOut;
};
struct ColorTrack {
    std::vector<ColorKey> keys;
    ColorRgba defaultValue;
    void sortKeys() { std::sort(keys.begin(), keys.end(), [](const ColorKey& a, const ColorKey& b) { return a.timeUs < b.timeUs; }); }
    ColorRgba eval(Us timeUs) const {
        if (keys.empty()) return defaultValue;
        if (timeUs <= keys.front().timeUs) return keys.front().value;
        if (timeUs >= keys.back().timeUs) return keys.back().value;
        for (std::size_t i = 1; i < keys.size(); ++i) {
            if (timeUs < keys[i].timeUs) {
                const ColorKey& a = keys[i - 1];
                const ColorKey& b = keys[i];
                double u = b.timeUs == a.timeUs ? 1.0 : static_cast<double>(timeUs - a.timeUs) / static_cast<double>(b.timeUs - a.timeUs);
                Keyframe fa{a.timeUs, 0, a.easing}, fb{b.timeUs, 0, b.easing};
                double e = applyEasing(u, a.easing, fa, fb);
                auto mix = [&](double x, double y) { return x + (y - x) * e; };
                return ColorRgba{mix(a.value.r, b.value.r), mix(a.value.g, b.value.g), mix(a.value.b, b.value.b), mix(a.value.a, b.value.a)};
            }
        }
        return keys.back().value;
    }
};

} // namespace vier
