// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace vier {

// Built-in 5x7 bitmap font (Latin uppercase/digits/common punctuation;
// lowercase maps to uppercase glyphs — a documented limitation of the
// software text renderer; the Qt UI uses QPainter text for full fidelity).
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
