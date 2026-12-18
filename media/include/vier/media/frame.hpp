// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace vier {

// 8-bit RGBA frame, row-major, top-left origin. This is the interchange
// format between decoders, the CPU compositor, scopes, and exporters.
// The Qt preview uploads it as a QImage/QOpenGL texture.
struct Frame {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba; // size = width*height*4

    bool empty() const { return width <= 0 || height <= 0 || rgba.size() < static_cast<std::size_t>(width) * height * 4; }
    std::size_t byteSize() const { return rgba.size(); }
    std::array<std::uint8_t, 4> pixel(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return {0, 0, 0, 0};
        std::size_t o = (static_cast<std::size_t>(y) * width + x) * 4;
        return {rgba[o], rgba[o + 1], rgba[o + 2], rgba[o + 3]};
    }
    void setPixel(int x, int y, std::array<std::uint8_t, 4> c) {
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        std::size_t o = (static_cast<std::size_t>(y) * width + x) * 4;
        rgba[o] = c[0]; rgba[o + 1] = c[1]; rgba[o + 2] = c[2]; rgba[o + 3] = c[3];
    }
    std::array<double, 4> pixelF(int x, int y) const {
        auto p = pixel(x, y);
        return {p[0] / 255.0, p[1] / 255.0, p[2] / 255.0, p[3] / 255.0};
    }
    void setPixelF(int x, int y, const std::array<double, 4>& c) {
        auto cl = [](double v) { return static_cast<std::uint8_t>(std::max(0.0, std::min(1.0, v)) * 255.0 + 0.5); };
        setPixel(x, y, {cl(c[0]), cl(c[1]), cl(c[2]), cl(c[3])});
    }
    static Frame solid(int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255);
    static Frame gradient(int w, int h);
    static Frame checker(int w, int h, int cell = 16);
    Frame scaledTo(int newW, int newH) const; // bilinear
    Frame cropped(int x, int y, int w, int h) const;
};

// PPM (P6 binary) image I/O: the dependency-free still-image format used by
// the software pipeline and by tests. Real formats go through FFmpeg/Qt.
bool writePpm(const Frame& frame, const std::string& path);
bool readPpm(const std::string& path, Frame& out);
// Minimal PNG writer (stored DEFLATE blocks — valid PNG, no zlib dependency).
bool writePng(const Frame& frame, const std::string& path);

} // namespace vier
