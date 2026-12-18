// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/text.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace vier {
namespace {
// 5x7 glyphs, rows top-to-bottom, '#' = pixel. Lowercase falls back to uppercase.
const std::map<char, std::array<const char*, 7>>& fontTable() {
    static const std::map<char, std::array<const char*, 7>> table = {
        {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
        {'C', {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
        {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
        {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
        {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
        {'G', {".####", "#....", "#....", "#..##", "#...#", "#...#", ".###."}},
        {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
        {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
        {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
        {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
        {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
        {'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
        {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
        {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
        {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
        {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
        {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
        {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
        {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
        {'X', {"#...#", ".#.#.", "..#..", "..#..", "..#..", ".#.#.", "#...#"}},
        {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
        {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
        {'0', {".###.", "#..##", "#.#.#", "##..#", "#...#", "#...#", ".###."}},
        {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
        {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
        {'3', {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
        {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
        {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
        {'6', {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."}},
        {'7', {"#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#.."}},
        {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
        {'9', {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."}},
        {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
        {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
        {',', {".....", ".....", ".....", ".....", ".##..", ".##..", ".#..."}},
        {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
        {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
        {'\'', {"..#..", "..#..", ".#...", ".....", ".....", ".....", "....."}},
        {'"', {".#.#.", ".#.#.", ".#.#.", ".....", ".....", ".....", "....."}},
        {':', {".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."}},
        {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
        {'_', {".....", ".....", ".....", ".....", ".....", ".....", "#####"}},
        {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
        {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
        {'/', {"....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...."}},
        {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
        {'=', {".....", ".....", "#####", ".....", "#####", ".....", "....."}},
        {'%', {"##..#", "##.#.", "....#", "...#.", "..#..", ".#.##", "#..##"}},
        {'&', {".#...", "#.#..", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"}},
        {'*', {".....", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "....."}},
        {'#', {".#.#.", ".#.#.", "#####", ".#.#.", "#####", ".#.#.", ".#.#."}},
        {'@', {".###.", "#...#", "#.###", "#.#.#", "#.###", "#....", ".####"}},
        {'<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
        {'>', {".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."}},
        {'[', {".####", ".#...", ".#...", ".#...", ".#...", ".#...", ".####"}},
        {']', {"####.", "...#.", "...#.", "...#.", "...#.", "...#.", "####."}},
        {'{', {"..##.", ".#...", ".#...", ".##..", ".#...", ".#...", "..##."}},
        {'}', {".##..", "...#.", "...#.", "..##.", "...#.", "...#.", ".##.."}},
        {'|', {"..#..", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
        {'\\', {"#....", ".#...", ".#...", "..#..", "...#.", "...#.", "....#"}},
        {'^', {"..#..", ".#.#.", "#...#", ".....", ".....", ".....", "....."}},
        {'~', {".....", ".....", ".##.#", "#..##", ".....", ".....", "....."}},
        {'`', {"..#..", "..#..", "...#.", ".....", ".....", ".....", "....."}},
        {';', {".....", ".##..", ".##..", ".....", ".##..", ".##..", ".#..."}},
    };
    return table;
}

const std::array<const char*, 7>& glyphFor(char c) {
    static const std::array<const char*, 7> box = {"#####", "#...#", "#...#", "#...#", "#...#", "#...#", "#####"};
    char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    auto& table = fontTable();
    auto it = table.find(up);
    if (it != table.end()) return it->second;
    return box;
}

} // namespace

int textWidthPx(const std::string& text, int scale) {
    scale = std::max(1, scale);
    if (shapedTextAvailable()) return shapedTextWidthPx(text, scale * 8);
    if (text.empty()) return 0;
    return static_cast<int>(text.size()) * 6 * scale - scale;
}
int textHeightPx(int scale) {
    if (shapedTextAvailable()) return shapedTextHeightPx(std::max(1, scale) * 8);
    return 7 * std::max(1, scale);
}

void drawText(Frame& frame, const std::string& text, int x, int y, int scale,
              std::array<std::uint8_t, 4> color, bool centered) {
    scale = std::max(1, scale);
    if (shapedTextAvailable()) {
        drawShapedText(frame, text, x, y, scale * 8, color, centered);
        return;
    }
    int startX = centered ? x - textWidthPx(text, scale) / 2 : x;
    int penX = startX;
    int penY = y;
    for (char ch : text) {
        if (ch == '\n') { penX = startX; penY += 9 * scale; continue; }
        const auto& glyph = glyphFor(ch);
        for (int gy = 0; gy < 7; ++gy)
            for (int gx = 0; gx < 5; ++gx) {
                if (glyph[gy][gx] != '#') continue;
                for (int sy = 0; sy < scale; ++sy)
                    for (int sx = 0; sx < scale; ++sx)
                        frame.setPixel(penX + gx * scale + sx, penY + gy * scale + sy, color);
            }
        penX += 6 * scale;
    }
}

void drawTextWrapped(Frame& frame, const std::string& text, int x, int y, int maxWidthPx, int scale,
                     std::array<std::uint8_t, 4> color) {
    std::istringstream in(text);
    std::string word, line;
    int penY = y;
    auto flush = [&]() {
        if (!line.empty()) { drawText(frame, line, x, penY, scale, color); penY += 9 * scale; line.clear(); }
    };
    while (in >> word) {
        std::string candidate = line.empty() ? word : line + " " + word;
        if (textWidthPx(candidate, scale) > maxWidthPx && !line.empty()) {
            flush();
            line = word;
        } else {
            line = candidate;
        }
    }
    flush();
}

void drawShape(Frame& frame, ShapeKind kind, int x0, int y0, int x1, int y1,
               std::array<std::uint8_t, 4> fill, bool filled, int thickness) {
    if (x1 < x0) std::swap(x0, x1);
    if (y1 < y0) std::swap(y0, y1);
    thickness = std::max(1, thickness);
    if (kind == ShapeKind::Ellipse || kind == ShapeKind::Rectangle || kind == ShapeKind::RoundedRectangle) {
        double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
        double rx = std::max(1.0, (x1 - x0) / 2.0), ry = std::max(1.0, (y1 - y0) / 2.0);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                bool inside = false;
                if (kind == ShapeKind::Ellipse) {
                    double dx = (x - cx) / rx, dy = (y - cy) / ry;
                    inside = dx * dx + dy * dy <= 1.0;
                } else {
                    inside = true;
                }
                if (!inside) continue;
                bool edge = x - x0 < thickness || x1 - x < thickness || y - y0 < thickness || y1 - y < thickness;
                if (filled || edge) frame.setPixel(x, y, fill);
            }
        return;
    }
    // Line (Bresenham).
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int x = x0, y = y0;
    while (true) {
        for (int ty = 0; ty < thickness; ++ty)
            for (int tx = 0; tx < thickness; ++tx) frame.setPixel(x + tx, y + ty, fill);
        if (x == x1 && y == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

void drawAnimatedTitle(Frame& frame, const std::string& text, const std::string& preset,
                       double progress, int scale, std::array<std::uint8_t, 4> color, bool lowerThird) {
    progress = std::max(0.0, std::min(1.0, progress));
    if (progress <= 0) return;
    std::string shown = text;
    int cx = frame.width / 2;
    int cy = lowerThird ? frame.height - frame.height / 5 : frame.height / 2 - textHeightPx(scale) / 2;
    int offsetY = 0;
    std::uint8_t alpha = color[3];
    if (preset == "typewriter") {
        std::size_t n = static_cast<std::size_t>(progress * static_cast<double>(text.size()));
        shown = text.substr(0, n);
    } else if (preset == "slide_up" || preset == "slide") {
        offsetY = static_cast<int>((1.0 - progress) * frame.height / 4);
    } else if (preset == "zoom") {
        // Approximate zoom by scaling only at preset steps (keeps integer bitmap font crisp).
        scale = std::max(1, static_cast<int>(scale * (0.5 + 0.5 * progress)));
    }
    // Fade the alpha for "fade"/"dissolve" presets.
    if (preset == "fade" || preset == "dissolve") alpha = static_cast<std::uint8_t>(color[3] * progress);
    if (lowerThird) {
        // Draw a translucent-ish bar behind lower-third text (solid color block).
        int barY = cy - scale * 2;
        int barH = textHeightPx(scale) + scale * 4;
        for (int y = barY; y < barY + barH; ++y)
            for (int x = 0; x < frame.width / 2 + textWidthPx(text, scale); ++x)
                frame.setPixel(x, y, {24, 24, 30, 200});
    }
    drawText(frame, shown, cx, cy + offsetY, scale, {color[0], color[1], color[2], alpha}, true);
}

void drawLowerThird(Frame& frame, const std::string& headline, const std::string& subline,
                    double progress, int scale, std::array<std::uint8_t, 4> color) {
    drawAnimatedTitle(frame, headline, "slide_up", progress, scale, color, true);
    if (!subline.empty()) {
        int y = frame.height - frame.height / 5 + textHeightPx(scale) + scale * 3;
        drawText(frame, subline, frame.width / 2, y, std::max(1, scale - 1), color, true);
    }
}

} // namespace vier
