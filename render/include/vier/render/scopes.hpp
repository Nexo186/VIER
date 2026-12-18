// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <array>
#include <string>
#include <vector>

namespace vier {

struct Scopes {
    std::array<int, 256> histR{}, histG{}, histB{}, histLuma{};
    int maxHist = 1;
    // Vectorscope: 64x64 bins over (Cb,Cr)-ish U/V plane.
    static constexpr int kVectorSize = 64;
    std::array<int, kVectorSize * kVectorSize> vectorscope{};
    int maxVector = 1;
    // Waveform: per-column luma min/max.
    struct ColumnRange { double min = 1.0, max = 0.0; };
    std::vector<ColumnRange> waveform;
};

Scopes computeScopes(const Frame& frame);
void computeHistogram(const Frame& frame, Scopes& out);

// Renders a scope into an RGBA image (for the scope widget / headless tests).
// type: "histogram" | "vectorscope" | "waveform"
Frame renderScopeImage(const Scopes& scopes, const std::string& type, int w = 256, int h = 256);

} // namespace vier
