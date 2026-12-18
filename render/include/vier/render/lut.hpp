// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <optional>
#include <string>
#include <vector>

namespace vier {

// IRIDAS .cube LUT (LUT_3D_SIZE), trilinear interpolation, domain remap.
struct Lut3D {
    int size = 0;
    double domainMin[3] = {0, 0, 0};
    double domainMax[3] = {1, 1, 1};
    std::vector<std::array<double, 3>> values; // size^3, R fastest? .cube order: R varies fastest in file lines
    bool empty() const { return size <= 0 || values.empty(); }
    std::array<double, 3> sample(double r, double g, double b) const;
    void apply(Frame& frame, double intensity = 1.0) const;
};

std::optional<Lut3D> loadCubeLut(const std::string& path);
const Lut3D* cachedCubeLut(const std::string& path); // process-lifetime cache

} // namespace vier
