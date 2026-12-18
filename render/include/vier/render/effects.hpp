// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/frame.hpp"

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace vier {

// Effect plugin API: an effect transforms a frame in place. Params are read
// through EffectInstance::param (keyframes win over static values), so any
// parameter can be animated. Custom effects register here; the UI lists the
// registry. Documented in docs/ARCHITECTURE.md ("Plugin interface").
using EffectFn = std::function<void(Frame&, const EffectInstance&, Us localUs)>;
std::map<std::string, EffectFn>& effectRegistry();
void registerEffect(const std::string& name, EffectFn fn);
void applyEffects(Frame& frame, const std::vector<EffectInstance>& effects, Us localUs);

// Individual operations (also used directly by tests/tools).
void effectBlur(Frame& frame, double radiusPx);
void effectSharpen(Frame& frame, double amount);
void effectGlow(Frame& frame, double radiusPx, double intensity);
void effectChromaKey(Frame& frame, double kr, double kg, double kb, double tolerance, double spillSuppression);
void effectBrightnessContrast(Frame& frame, double brightness, double contrast);
void effectSaturation(Frame& frame, double saturation, double hueDegrees = 0.0);
void effectVignette(Frame& frame, double strength);
void effectDenoise(Frame& frame, double strength);

// Stabilization: given per-frame measured translations, return smoothed
// corrections (smoothed path minus original path) to apply as offsets.
std::vector<std::pair<double, double>> stabilizationOffsets(
    const std::vector<std::pair<double, double>>& measuredTranslations, int smoothingWindow);

} // namespace vier
