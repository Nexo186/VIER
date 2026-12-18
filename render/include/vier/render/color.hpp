// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <utility>
#include <vector>

namespace vier {

// One-dimensional tone curve: list of (input,output) control points in 0..1.
struct ToneCurve {
    std::vector<std::pair<double, double>> points; // sorted by input on eval
    double eval(double x) const;
    void addPoint(double in, double out);
    bool empty() const { return points.empty(); }
};

struct ChannelCurves {
    ToneCurve red, green, blue, luminance;
};

// Color grade (DaVinci-style lift/gamma/gain wheels + basic corrections).
// Order: temp/tint -> exposure/brightness/contrast -> saturation/hue ->
// lift/gamma/gain -> per-channel curves -> HSL selective hue shift.
struct ColorGrade {
    double exposureStops = 0.0;   // +/- EV
    double brightness = 0.0;      // -1..1 added
    double contrast = 1.0;        // multiplier around 0.5 pivoted
    double saturation = 1.0;
    double hueDegrees = 0.0;
    double temperature = 0.0;     // -1 (cool) .. 1 (warm)
    double tint = 0.0;            // -1 (green) .. 1 (magenta)
    double lift[3] = {0.0, 0.0, 0.0};
    double gamma[3] = {1.0, 1.0, 1.0};
    double gain[3] = {1.0, 1.0, 1.0};
    // HSL selective: hue range center (deg), width (deg), saturation multiplier.
    double hslHueCenter = 0.0;
    double hslHueWidth = 60.0;
    double hslHueSaturation = 1.0;
    ChannelCurves curves;
    double strength = 1.0; // blend graded vs original
};

void applyColorGrade(Frame& frame, const ColorGrade& grade);

// Rec.709 luma coefficients (the default pipeline; Rec.2020 kept for reference).
inline constexpr double kRec709R = 0.2126, kRec709G = 0.7152, kRec709B = 0.0722;
inline constexpr double kRec2020R = 0.2627, kRec2020G = 0.6780, kRec2020B = 0.0593;

std::array<double, 3> rgbToHsl(double r, double g, double b);
std::array<double, 3> hslToRgb(double h, double s, double l); // h in degrees

} // namespace vier
