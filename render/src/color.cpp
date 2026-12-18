// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/color.hpp"

#include <algorithm>
#include <cmath>

namespace vier {
namespace {
double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }
double smoothstep(double x) { x = clamp01(x); return x * x * (3 - 2 * x); }
}

double ToneCurve::eval(double x) const {
    if (points.empty()) return x;
    auto pts = points;
    std::sort(pts.begin(), pts.end());
    if (x <= pts.front().first) return pts.front().second;
    if (x >= pts.back().first) return pts.back().second;
    for (std::size_t i = 1; i < pts.size(); ++i) {
        if (x <= pts[i].first) {
            double x0 = pts[i - 1].first, y0 = pts[i - 1].second;
            double x1 = pts[i].first, y1 = pts[i].second;
            if (x1 == x0) return y1;
            double u = (x - x0) / (x1 - x0);
            // Catmull-Rom-ish smoothing via smoothstep blend for a curve feel.
            double s = u * u * (3 - 2 * u);
            return y0 + (y1 - y0) * s;
        }
    }
    return pts.back().second;
}
void ToneCurve::addPoint(double in, double out) {
    points.emplace_back(clamp01(in), clamp01(out));
    std::sort(points.begin(), points.end());
}

std::array<double, 3> rgbToHsl(double r, double g, double b) {
    double mx = std::max({r, g, b}), mn = std::min({r, g, b});
    double l = (mx + mn) / 2.0;
    double d = mx - mn;
    if (d == 0) return {0, 0, l};
    double s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
    double h = 0;
    if (mx == r) h = 60 * std::fmod((g - b) / d, 6.0);
    else if (mx == g) h = 60 * ((b - r) / d + 2);
    else h = 60 * ((r - g) / d + 4);
    if (h < 0) h += 360;
    return {h, s, l};
}
std::array<double, 3> hslToRgb(double hDeg, double s, double l) {
    double h = std::fmod(hDeg, 360.0);
    if (h < 0) h += 360;
    double c = (1 - std::abs(2 * l - 1)) * s;
    double x = c * (1 - std::abs(std::fmod(h / 60.0, 2.0) - 1));
    double m = l - c / 2;
    double r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    return {r + m, g + m, b + m};
}

void applyColorGrade(Frame& frame, const ColorGrade& grade) {
    if (frame.empty() || grade.strength == 0.0) return;
    double exposureMul = std::pow(2.0, grade.exposureStops);
    for (int y = 0; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            auto px = frame.pixelF(x, y);
            double orig[3] = {px[0], px[1], px[2]};
            double r = px[0], g = px[1], b = px[2];
            // Temperature / tint (white-balance style channel gains).
            r *= 1.0 + 0.18 * grade.temperature;
            b *= 1.0 - 0.18 * grade.temperature;
            g *= 1.0 - 0.06 * grade.tint;
            r *= 1.0 + 0.08 * grade.tint;
            b *= 1.0 + 0.08 * grade.tint;
            // Exposure, lift, gamma, gain (wheels).
            double in[3] = {clamp01(r), clamp01(g), clamp01(b)};
            double out[3];
            for (int c = 0; c < 3; ++c) {
                double v = in[c] * exposureMul;
                v = v + grade.lift[c];
                double gam = grade.gamma[c] == 0 ? 1.0 : grade.gamma[c];
                v = std::pow(clamp01(v), 1.0 / gam);
                v *= grade.gain[c];
                out[c] = v;
            }
            r = out[0]; g = out[1]; b = out[2];
            // Brightness / contrast (pivot 0.5).
            r = (r - 0.5) * grade.contrast + 0.5 + grade.brightness;
            g = (g - 0.5) * grade.contrast + 0.5 + grade.brightness;
            b = (b - 0.5) * grade.contrast + 0.5 + grade.brightness;
            // Hue rotate + saturation in HSL.
            {
                auto hsl = rgbToHsl(clamp01(r), clamp01(g), clamp01(b));
                hsl[0] += grade.hueDegrees;
                hsl[1] = clamp01(hsl[1] * grade.saturation);
                auto rgb = hslToRgb(hsl[0], hsl[1], hsl[2]);
                r = rgb[0]; g = rgb[1]; b = rgb[2];
            }
            // HSL selective saturation by hue proximity.
            if (grade.hslHueSaturation != 1.0 && grade.hslHueWidth > 0) {
                auto hsl = rgbToHsl(clamp01(r), clamp01(g), clamp01(b));
                double dh = std::abs(std::fmod(hsl[0] - grade.hslHueCenter + 540.0, 360.0) - 180.0);
                double w = smoothstep(1.0 - dh / grade.hslHueWidth);
                hsl[1] = clamp01(hsl[1] * (1.0 + (grade.hslHueSaturation - 1.0) * w));
                auto rgb = hslToRgb(hsl[0], hsl[1], hsl[2]);
                r = rgb[0]; g = rgb[1]; b = rgb[2];
            }
            // Curves.
            r = grade.curves.red.empty() ? r : grade.curves.red.eval(clamp01(r));
            g = grade.curves.green.empty() ? g : grade.curves.green.eval(clamp01(g));
            b = grade.curves.blue.empty() ? b : grade.curves.blue.eval(clamp01(b));
            if (!grade.curves.luminance.empty()) {
                double luma = kRec709R * r + kRec709G * g + kRec709B * b;
                double newLuma = grade.curves.luminance.eval(clamp01(luma));
                double delta = newLuma - luma;
                r += delta; g += delta; b += delta;
            }
            double s = grade.strength;
            frame.setPixelF(x, y, {clamp01(orig[0] + (clamp01(r) - orig[0]) * s),
                                   clamp01(orig[1] + (clamp01(g) - orig[1]) * s),
                                   clamp01(orig[2] + (clamp01(b) - orig[2]) * s),
                                   px[3]});
        }
    }
}

} // namespace vier
