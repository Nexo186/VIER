// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace vier {

// Shaped text engine: FreeType rasterization + HarfBuzz shaping when the
// build found both libraries and a usable font (Latin, Arabic/RTL, etc.).
// Otherwise the built-in 5x7 bitmap font is used and these report "bitmap".
struct ShapedGlyph {
    std::uint32_t glyphId = 0;
    double xAdvance = 0.0;
    double xOffset = 0.0;
    double yOffset = 0.0;
};
bool shapedTextAvailable();
std::string textBackendName();            // "freetype+harfbuzz" or "bitmap"
void setTextFont(const std::string& path); // override; empty = auto-detect
std::string textFontPath();
std::vector<ShapedGlyph> shapeText(const std::string& utf8, int pixelSize);
int shapedTextWidthPx(const std::string& utf8, int pixelSize);
int shapedTextHeightPx(int pixelSize);
void drawShapedText(Frame& frame, const std::string& utf8, int x, int y, int pixelSize,
                    std::array<std::uint8_t, 4> color, bool centered = false);

// Built-in 5x7 bitmap font (Latin uppercase/digits/common punctuation;
// lowercase maps to uppercase glyphs) used when shaped text is unavailable.
int textWidthPx(const std::string& text, int scale);
int textHeightPx(int scale);
void drawText(Frame& frame, const std::string& text, int x, int y, int scale,
              std::array<std::uint8_t, 4> color, bool centered = false);
void drawTextWrapped(Frame& frame, const std::string& text, int x, int y, int maxWidthPx, int scale,
                     std::array<std::uint8_t, 4> color);

enum class ShapeKind { Rectangle, Ellipse, Line, RoundedRectangle };
void drawShape(Frame& frame, ShapeKind kind, int x0, int y0, int x1, int y1,
               std::array<std::uint8_t, 4> fill, bool filled = true, int thickness = 2);

// Animated title presets. progress 0..1 over the clip's title animation.
void drawAnimatedTitle(Frame& frame, const std::string& text, const std::string& preset,
                       double progress, int scale, std::array<std::uint8_t, 4> color,
                       bool lowerThird = false);
void drawLowerThird(Frame& frame, const std::string& headline, const std::string& subline,
                    double progress, int scale, std::array<std::uint8_t, 4> color);

} // namespace vier
