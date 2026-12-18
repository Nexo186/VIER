// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/lut.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace vier {

std::array<double, 3> Lut3D::sample(double r, double g, double b) const {
    if (empty()) return {r, g, b};
    auto axis = [&](double v, int c) {
        double t = (v - domainMin[c]) / std::max(1e-9, domainMax[c] - domainMin[c]);
        t = std::max(0.0, std::min(1.0, t)) * (size - 1);
        int lo = static_cast<int>(std::floor(t));
        return std::pair<int, double>(lo, t - lo);
    };
    auto [r0, fr] = axis(r, 0);
    auto [g0, fg] = axis(g, 1);
    auto [b0, fb] = axis(b, 2);
    int r1 = std::min(size - 1, r0 + 1), g1 = std::min(size - 1, g0 + 1), b1 = std::min(size - 1, b0 + 1);
    // .cube file order: red varies fastest, then green, then blue.
    auto at = [&](int rr, int gg, int bb) -> std::array<double, 3> {
        std::size_t idx = (static_cast<std::size_t>(bb) * size + gg) * size + rr;
        return idx < values.size() ? values[idx] : std::array<double, 3>{r, g, b};
    };
    std::array<double, 3> result{0, 0, 0};
    for (int c = 0; c < 3; ++c) {
        double v000 = at(r0, g0, b0)[c], v100 = at(r1, g0, b0)[c];
        double v010 = at(r0, g1, b0)[c], v110 = at(r1, g1, b0)[c];
        double v001 = at(r0, g0, b1)[c], v101 = at(r1, g0, b1)[c];
        double v011 = at(r0, g1, b1)[c], v111 = at(r1, g1, b1)[c];
        double v00 = v000 + (v100 - v000) * fr;
        double v01 = v010 + (v110 - v010) * fr;
        double v10 = v001 + (v101 - v001) * fr;
        double v11 = v011 + (v111 - v011) * fr;
        double v0 = v00 + (v01 - v00) * fg;
        double v1 = v10 + (v11 - v10) * fg;
        result[c] = v0 + (v1 - v0) * fb;
    }
    return result;
}

void Lut3D::apply(Frame& frame, double intensity) const {
    if (empty() || intensity == 0) return;
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            auto px = frame.pixelF(x, y);
            auto graded = sample(px[0], px[1], px[2]);
            frame.setPixelF(x, y, {px[0] + (graded[0] - px[0]) * intensity,
                                   px[1] + (graded[1] - px[1]) * intensity,
                                   px[2] + (graded[2] - px[2]) * intensity,
                                   px[3]});
        }
}

std::optional<Lut3D> loadCubeLut(const std::string& path) {
    std::ifstream in(path);
    if (!in) return std::nullopt;
    Lut3D lut;
    std::string line;
    std::vector<std::array<double, 3>> values;
    while (std::getline(in, line)) {
        std::istringstream ss(line);
        std::string tok;
        if (!(ss >> tok)) continue;
        if (tok == "LUT_3D_SIZE") {
            ss >> lut.size;
        } else if (tok == "DOMAIN_MIN") {
            ss >> lut.domainMin[0] >> lut.domainMin[1] >> lut.domainMin[2];
        } else if (tok == "DOMAIN_MAX") {
            ss >> lut.domainMax[0] >> lut.domainMax[1] >> lut.domainMax[2];
        } else {
            // Data line: three floats.
            try {
                double r = std::stod(tok);
                double g, b;
                if (ss >> g >> b) values.push_back({r, g, b});
            } catch (...) {
                // TITLE and other keywords fall here; ignore.
            }
        }
    }
    if (lut.size <= 0) return std::nullopt;
    std::size_t expected = static_cast<std::size_t>(lut.size) * lut.size * lut.size;
    if (values.size() < expected) return std::nullopt;
    values.resize(expected);
    lut.values = std::move(values);
    return lut;
}

const Lut3D* cachedCubeLut(const std::string& path) {
    static std::unordered_map<std::string, Lut3D> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return &it->second;
    auto loaded = loadCubeLut(path);
    if (!loaded) return nullptr;
    auto inserted = cache.emplace(path, std::move(*loaded));
    return &inserted.first->second;
}

} // namespace vier
