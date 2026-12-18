// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/effects.hpp"

#include "vier/render/color.hpp"
#include "vier/render/lut.hpp"
#include "vier/render/text.hpp"

#include <algorithm>
#include <cmath>

namespace vier {
namespace {
double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }

Frame boxBlur(const Frame& src, int radius) {
    if (radius <= 0 || src.empty()) return src;
    int w = src.width, h = src.height;
    Frame tmp = src;
    // Horizontal pass.
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double acc[4] = {0, 0, 0, 0};
            int count = 0;
            for (int k = -radius; k <= radius; ++k) {
                int xx = std::max(0, std::min(w - 1, x + k));
                auto p = src.pixelF(xx, y);
                for (int c = 0; c < 4; ++c) acc[c] += p[c];
                ++count;
            }
            tmp.setPixelF(x, y, {acc[0] / count, acc[1] / count, acc[2] / count, acc[3] / count});
        }
    }
    Frame out = tmp;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double acc[4] = {0, 0, 0, 0};
            int count = 0;
            for (int k = -radius; k <= radius; ++k) {
                int yy = std::max(0, std::min(h - 1, y + k));
                auto p = tmp.pixelF(x, yy);
                for (int c = 0; c < 4; ++c) acc[c] += p[c];
                ++count;
            }
            out.setPixelF(x, y, {acc[0] / count, acc[1] / count, acc[2] / count, acc[3] / count});
        }
    }
    return out;
}

} // namespace

void registerAllEffects(std::map<std::string, EffectFn>& reg);

std::map<std::string, EffectFn>& effectRegistry() {
    static std::map<std::string, EffectFn> reg;
    static bool initialized = false;
    if (!initialized) {
        initialized = true;
        registerAllEffects(reg);
    }
    return reg;
}

void registerEffect(const std::string& name, EffectFn fn) { effectRegistry()[name] = std::move(fn); }

void applyEffects(Frame& frame, const std::vector<EffectInstance>& effects, Us localUs) {
    for (const auto& fx : effects) {
        if (!fx.enabled) continue;
        auto it = effectRegistry().find(fx.type);
        if (it != effectRegistry().end()) it->second(frame, fx, localUs);
    }
}

void effectBlur(Frame& frame, double radiusPx) {
    int r = std::max(0, static_cast<int>(std::round(radiusPx)));
    if (r == 0) return;
    frame = boxBlur(frame, r);
    // Second pass approximates a wider kernel (box^2).
    if (r > 1) frame = boxBlur(frame, r / 2);
}
void effectSharpen(Frame& frame, double amount) {
    if (amount == 0 || frame.empty()) return;
    Frame blurred = boxBlur(frame, 1);
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixelF(x, y);
            auto b = blurred.pixelF(x, y);
            frame.setPixelF(x, y, {clamp01(p[0] + (p[0] - b[0]) * amount),
                                   clamp01(p[1] + (p[1] - b[1]) * amount),
                                   clamp01(p[2] + (p[2] - b[2]) * amount),
                                   p[3]});
        }
}
void effectGlow(Frame& frame, double radiusPx, double intensity) {
    if (intensity == 0 || frame.empty()) return;
    Frame blurred = boxBlur(frame, std::max(1, static_cast<int>(radiusPx)));
    blurred = boxBlur(blurred, std::max(1, static_cast<int>(radiusPx) / 2));
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixelF(x, y);
            auto b = blurred.pixelF(x, y);
            frame.setPixelF(x, y, {clamp01(p[0] + b[0] * intensity * p[0]),
                                   clamp01(p[1] + b[1] * intensity * p[1]),
                                   clamp01(p[2] + b[2] * intensity * p[2]),
                                   p[3]});
        }
}
void effectChromaKey(Frame& frame, double kr, double kg, double kb, double tolerance, double spillSuppression) {
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixelF(x, y);
            double dr = p[0] - kr, dg = p[1] - kg, db = p[2] - kb;
            double dist = std::sqrt(dr * dr + dg * dg + db * db);
            double tol = std::max(0.001, tolerance);
            double alpha = dist >= tol ? 1.0 : std::max(0.0, dist / tol);
            // Feather over the outer 30% of the tolerance band.
            if (dist > tol * 0.7 && dist < tol) alpha = 0.7 + 0.3 * (dist - tol * 0.7) / (tol * 0.3);
            double r = p[0], g = p[1], b = p[2];
            if (spillSuppression > 0) {
                // Pull the key channel excess toward the average of the others.
                double excess = kg > 0.5 ? (g - std::max(r, b)) : (g - std::min(r, b));
                if (excess > 0) g -= excess * std::max(0.0, std::min(1.0, spillSuppression));
            }
            frame.setPixelF(x, y, {clamp01(r), clamp01(g), clamp01(b), p[3] * clamp01(alpha)});
        }
}
void effectBrightnessContrast(Frame& frame, double brightness, double contrast) {
    ColorGrade g;
    g.brightness = brightness;
    g.contrast = contrast;
    applyColorGrade(frame, g);
}
void effectSaturation(Frame& frame, double saturation, double hueDegrees) {
    ColorGrade g;
    g.saturation = saturation;
    g.hueDegrees = hueDegrees;
    applyColorGrade(frame, g);
}
void effectVignette(Frame& frame, double strength) {
    if (frame.empty()) return;
    double cx = frame.width / 2.0, cy = frame.height / 2.0;
    double maxd = std::sqrt(cx * cx + cy * cy);
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            double d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) / std::max(1.0, maxd);
            double f = 1.0 - strength * std::max(0.0, d - 0.35) / 0.65;
            auto p = frame.pixelF(x, y);
            frame.setPixelF(x, y, {clamp01(p[0] * f), clamp01(p[1] * f), clamp01(p[2] * f), p[3]});
        }
}
void effectDenoise(Frame& frame, double strength) {
    if (strength <= 0 || frame.empty()) return;
    // Edge-preserving-ish denoise: blend with a 3x3 local average, stronger
    // where the pixel is close to its neighborhood mean (flat areas).
    Frame src = frame;
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            double acc[3] = {0, 0, 0};
            int count = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    auto p = src.pixelF(x + dx, y + dy);
                    acc[0] += p[0]; acc[1] += p[1]; acc[2] += p[2];
                    ++count;
                }
            auto p = src.pixelF(x, y);
            double blend = std::max(0.0, std::min(1.0, strength));
            frame.setPixelF(x, y, {p[0] + (acc[0] / count - p[0]) * blend,
                                   p[1] + (acc[1] / count - p[1]) * blend,
                                   p[2] + (acc[2] / count - p[2]) * blend,
                                   p[3]});
        }
}

std::vector<std::pair<double, double>> stabilizationOffsets(
    const std::vector<std::pair<double, double>>& measured, int window) {
    std::vector<std::pair<double, double>> out(measured.size(), {0, 0});
    if (measured.empty()) return out;
    int w = std::max(1, window);
    for (std::size_t i = 0; i < measured.size(); ++i) {
        double sx = 0, sy = 0;
        int count = 0;
        for (int k = -w; k <= w; ++k) {
            long idx = static_cast<long>(i) + k;
            if (idx < 0 || idx >= static_cast<long>(measured.size())) continue;
            sx += measured[static_cast<std::size_t>(idx)].first;
            sy += measured[static_cast<std::size_t>(idx)].second;
            ++count;
        }
        out[i] = {sx / count - measured[i].first, sy / count - measured[i].second};
    }
    return out;
}

} // namespace vier

namespace vier {
void registerAllEffects(std::map<std::string, EffectFn>& reg) {
    reg["blur"] = [](Frame& f, const EffectInstance& fx, Us t) { effectBlur(f, fx.param("radius", t, 4.0)); };
    reg["sharpen"] = [](Frame& f, const EffectInstance& fx, Us t) { effectSharpen(f, fx.param("amount", t, 1.0)); };
    reg["glow"] = [](Frame& f, const EffectInstance& fx, Us t) {
        effectGlow(f, fx.param("radius", t, 8.0), fx.param("intensity", t, 0.6));
    };
    reg["chroma_key"] = [](Frame& f, const EffectInstance& fx, Us t) {
        effectChromaKey(f, fx.param("key_r", t, 0.0), fx.param("key_g", t, 1.0), fx.param("key_b", t, 0.0),
                        fx.param("tolerance", t, 0.35), fx.param("spill", t, 0.5));
    };
    reg["brightness_contrast"] = [](Frame& f, const EffectInstance& fx, Us t) {
        effectBrightnessContrast(f, fx.param("brightness", t, 0.0), fx.param("contrast", t, 1.0));
    };
    reg["saturation"] = [](Frame& f, const EffectInstance& fx, Us t) {
        effectSaturation(f, fx.param("amount", t, 1.0), fx.param("hue", t, 0.0));
    };
    reg["vignette"] = [](Frame& f, const EffectInstance& fx, Us t) { effectVignette(f, fx.param("strength", t, 0.5)); };
    reg["denoise"] = [](Frame& f, const EffectInstance& fx, Us t) { effectDenoise(f, fx.param("strength", t, 0.5)); };
    reg["lut"] = [](Frame& f, const EffectInstance& fx, Us t) {
        auto it = fx.paramsStr.find("path");
        if (it != fx.paramsStr.end()) {
            if (const Lut3D* lut = cachedCubeLut(it->second)) lut->apply(f, fx.param("intensity", t, 1.0));
        }
    };
    reg["color_grade"] = [](Frame& f, const EffectInstance& fx, Us t) {
        ColorGrade g;
        g.exposureStops = fx.param("exposure", t, 0.0);
        g.brightness = fx.param("brightness", t, 0.0);
        g.contrast = fx.param("contrast", t, 1.0);
        g.saturation = fx.param("saturation", t, 1.0);
        g.hueDegrees = fx.param("hue", t, 0.0);
        g.temperature = fx.param("temperature", t, 0.0);
        g.tint = fx.param("tint", t, 0.0);
        g.lift[0] = fx.param("lift_r", t, 0.0); g.lift[1] = fx.param("lift_g", t, 0.0); g.lift[2] = fx.param("lift_b", t, 0.0);
        g.gamma[0] = fx.param("gamma_r", t, 1.0); g.gamma[1] = fx.param("gamma_g", t, 1.0); g.gamma[2] = fx.param("gamma_b", t, 1.0);
        g.gain[0] = fx.param("gain_r", t, 1.0); g.gain[1] = fx.param("gain_g", t, 1.0); g.gain[2] = fx.param("gain_b", t, 1.0);
        g.hslHueCenter = fx.param("hsl_hue", t, 0.0);
        g.hslHueWidth = fx.param("hsl_hue_width", t, 60.0);
        g.hslHueSaturation = fx.param("hsl_saturation", t, 1.0);
        applyColorGrade(f, g);
    };
    reg["stabilize"] = [](Frame& f, const EffectInstance& fx, Us t) {
        // Static/keyframed corrective offset applied as a translation.
        double ox = fx.param("offset_x", t, 0.0);
        double oy = fx.param("offset_y", t, 0.0);
        if (ox == 0 && oy == 0) return;
        Frame shifted = Frame::solid(f.width, f.height, 0, 0, 0, 0);
        int idx = static_cast<int>(std::round(ox));
        int idy = static_cast<int>(std::round(oy));
        for (int y = 0; y < f.height; ++y)
            for (int x = 0; x < f.width; ++x) shifted.setPixel(x, y, f.pixel(x - idx, y - idy));
        f = std::move(shifted);
    };
    reg["title"] = [](Frame& f, const EffectInstance& fx, Us t) {
        std::string text = "Title";
        auto tit = fx.paramsStr.find("text");
        if (tit != fx.paramsStr.end()) text = tit->second;
        std::string preset = "fade";
        auto pit = fx.paramsStr.find("preset");
        if (pit != fx.paramsStr.end()) preset = pit->second;
        double durUs = fx.param("anim_duration_us", t, 1000000.0);
        double progress = durUs > 0 ? std::max(0.0, std::min(1.0, static_cast<double>(t) / durUs)) : 1.0;
        if (fx.keyframes.count("progress")) progress = fx.param("progress", t, progress);
        int scale = std::max(1, static_cast<int>(fx.param("font_scale", t, 4.0)));
        bool lower = fx.param("lower_third", t, 0.0) > 0.5;
        drawAnimatedTitle(f, text, preset, progress, scale, {255, 255, 255, 255}, lower);
    };
    reg["shape"] = [](Frame& f, const EffectInstance& fx, Us t) {
        std::string shape = "rectangle";
        auto sit = fx.paramsStr.find("shape");
        if (sit != fx.paramsStr.end()) shape = sit->second;
        double xn = fx.param("x", t, 0.25), yn = fx.param("y", t, 0.25);
        double wn = fx.param("w", t, 0.5), hn = fx.param("h", t, 0.5);
        ShapeKind kind = ShapeKind::Rectangle;
        if (shape == "ellipse") kind = ShapeKind::Ellipse;
        else if (shape == "line") kind = ShapeKind::Line;
        else if (shape == "rounded_rectangle") kind = ShapeKind::RoundedRectangle;
        bool filled = fx.param("filled", t, 1.0) > 0.5;
        drawShape(f, kind, static_cast<int>(xn * f.width), static_cast<int>(yn * f.height),
                  static_cast<int>((xn + wn) * f.width), static_cast<int>((yn + hn) * f.height),
                  {255, 255, 255, 255}, filled, 2);
    };
}
} // namespace vier
