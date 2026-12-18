// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/scopes.hpp"

#include "vier/render/color.hpp"

#include <algorithm>
#include <cmath>

namespace vier {

void computeHistogram(const Frame& frame, Scopes& out) {
    out.histR.fill(0); out.histG.fill(0); out.histB.fill(0); out.histLuma.fill(0);
    out.maxHist = 1;
    for (int y = 0; y < frame.height; ++y)
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixel(x, y);
            out.histR[p[0]]++;
            out.histG[p[1]]++;
            out.histB[p[2]]++;
            int luma = static_cast<int>(kRec709R * p[0] + kRec709G * p[1] + kRec709B * p[2] + 0.5);
            out.histLuma[std::min(255, std::max(0, luma))]++;
        }
    for (int i = 0; i < 256; ++i)
        out.maxHist = std::max({out.maxHist, out.histR[i], out.histG[i], out.histB[i], out.histLuma[i]});
}

Scopes computeScopes(const Frame& frame) {
    Scopes s;
    computeHistogram(frame, s);
    s.vectorscope.fill(0);
    s.waveform.assign(static_cast<std::size_t>(std::max(0, frame.width)), Scopes::ColumnRange{});
    for (int y = 0; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            auto pf = frame.pixelF(x, y);
            double u = pf[2] - pf[1]; // Cb-ish
            double v = pf[0] - pf[1]; // Cr-ish
            int vx = static_cast<int>((u * 0.5 + 0.5) * (Scopes::kVectorSize - 1) + 0.5);
            int vy = static_cast<int>((v * 0.5 + 0.5) * (Scopes::kVectorSize - 1) + 0.5);
            vx = std::max(0, std::min(Scopes::kVectorSize - 1, vx));
            vy = std::max(0, std::min(Scopes::kVectorSize - 1, vy));
            s.vectorscope[static_cast<std::size_t>(vy) * Scopes::kVectorSize + vx]++;
            double luma = kRec709R * pf[0] + kRec709G * pf[1] + kRec709B * pf[2];
            auto& col = s.waveform[static_cast<std::size_t>(x)];
            col.min = std::min(col.min, luma);
            col.max = std::max(col.max, luma);
        }
    }
    s.maxVector = 1;
    for (int v : s.vectorscope) s.maxVector = std::max(s.maxVector, v);
    return s;
}

Frame renderScopeImage(const Scopes& scopes, const std::string& type, int w, int h) {
    Frame f = Frame::solid(std::max(1, w), std::max(1, h), 16, 16, 20);
    if (type == "histogram") {
        double maxv = std::max(1, scopes.maxHist);
        for (int x = 0; x < std::min(w, 256); ++x) {
            int hr = static_cast<int>(scopes.histR[x] / maxv * h);
            int hg = static_cast<int>(scopes.histG[x] / maxv * h);
            int hb = static_cast<int>(scopes.histB[x] / maxv * h);
            int hl = static_cast<int>(scopes.histLuma[x] / maxv * h);
            for (int y = 0; y < h; ++y) {
                int fromBottom = h - 1 - y;
                std::array<std::uint8_t, 4> c{28, 28, 34, 255};
                if (fromBottom < hr) c = {200, 60, 60, 255};
                if (fromBottom < hg) c = {60, 200, 60, 255};
                if (fromBottom < hb) c = {60, 60, 220, 255};
                if (fromBottom < hl) c = {230, 230, 230, 255};
                f.setPixel(x, y, c);
            }
        }
    } else if (type == "vectorscope") {
        // P/S (magenta/green) axes crosshair + graticule circles approximated.
        int cx = w / 2, cy = h / 2;
        for (int x = 0; x < w; ++x) f.setPixel(x, cy, {70, 70, 80, 255});
        for (int y = 0; y < h; ++y) f.setPixel(cx, y, {70, 70, 80, 255});
        for (int i = 0; i < Scopes::kVectorSize; ++i) {
            for (int j = 0; j < Scopes::kVectorSize; ++j) {
                int count = scopes.vectorscope[static_cast<std::size_t>(j) * Scopes::kVectorSize + i];
                if (count == 0) continue;
                double heat = std::log1p(count) / std::log1p(scopes.maxVector);
                int px = i * w / Scopes::kVectorSize;
                int py = j * h / Scopes::kVectorSize;
                int bw = std::max(1, w / Scopes::kVectorSize);
                int bh = std::max(1, h / Scopes::kVectorSize);
                auto c = hslToRgb(210 - heat * 210, 0.85, 0.25 + heat * 0.4);
                for (int yy = py; yy < py + bh && yy < h; ++yy)
                    for (int xx = px; xx < px + bw && xx < w; ++xx)
                        f.setPixel(xx, yy, {static_cast<std::uint8_t>(c[0] * 255), static_cast<std::uint8_t>(c[1] * 255),
                                            static_cast<std::uint8_t>(c[2] * 255), 255});
            }
        }
    } else { // waveform
        if (!scopes.waveform.empty()) {
            for (int x = 0; x < w; ++x) {
                std::size_t srcX = static_cast<std::size_t>(x * static_cast<int>(scopes.waveform.size()) / std::max(1, w));
                const auto& col = scopes.waveform[std::min(srcX, scopes.waveform.size() - 1)];
                int yMax = static_cast<int>((1.0 - col.max) * (h - 1));
                int yMin = static_cast<int>((1.0 - col.min) * (h - 1));
                for (int y = yMax; y <= yMin && y < h; ++y) {
                    if (y < 0) continue;
                    f.setPixel(x, y, {180, 220, 255, 255});
                }
            }
        }
        // 0%/100% lines.
        for (int x = 0; x < w; ++x) { f.setPixel(x, 0, {90, 90, 100, 255}); f.setPixel(x, h - 1, {90, 90, 100, 255}); }
    }
    return f;
}

} // namespace vier
