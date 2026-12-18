// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "vier/render/text.hpp"

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

#if defined(VIER_HAS_FREETYPE) && defined(VIER_HAS_HARFBUZZ)
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>
#include <hb.h>
#endif

namespace vier {
namespace {

std::string envValue(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

std::vector<std::string> fontCandidates() {
    std::vector<std::string> out;
    std::string env = envValue("VIER_FONT_PATH");
    if (!env.empty()) out.push_back(env);
#ifdef _WIN32
    const char* winFonts = "C:/Windows/Fonts/";
    for (const char* name : {"segoeui.ttf", "arial.ttf", "arialuni.ttf", "tahoma.ttf", "Candarab.ttf"})
        out.push_back(std::string(winFonts) + name);
#else
    for (const char* p : {
             "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
             "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
             "/usr/share/fonts/opentype/noto/NotoSans-Regular.ttf",
             "/usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf",
             "/System/Library/Fonts/Supplemental/Arial.ttf"})
        out.push_back(p);
#endif
    return out;
}

#if defined(VIER_HAS_FREETYPE) && defined(VIER_HAS_HARFBUZZ)

struct Engine {
    std::mutex mutex;
    FT_Library library = nullptr;
    FT_Face face = nullptr;
    std::string fontPath;
    bool initTried = false;
    bool initOk = false;

    ~Engine() {
        if (face) FT_Done_Face(face);
        if (library) FT_Done_FreeType(library);
    }

    bool ensureLocked() {
        if (initTried) return initOk;
        initTried = true;
        if (FT_Init_FreeType(&library) != 0) return false;
        for (const auto& path : fontCandidates()) {
            if (FT_New_Face(library, path.c_str(), 0, &face) == 0) {
                fontPath = path;
                initOk = true;
                return true;
            }
        }
        return false;
    }

    bool setFontLocked(const std::string& path) {
        if (face) { FT_Done_Face(face); face = nullptr; }
        fontPath.clear();
        initOk = false;
        initTried = true;
        if (!library && FT_Init_FreeType(&library) != 0) return false;
        if (path.empty()) {
            for (const auto& candidate : fontCandidates()) {
                if (FT_New_Face(library, candidate.c_str(), 0, &face) == 0) {
                    fontPath = candidate;
                    initOk = true;
                    return true;
                }
            }
            return false;
        }
        if (FT_New_Face(library, path.c_str(), 0, &face) != 0) return false;
        fontPath = path;
        initOk = true;
        return true;
    }
};

Engine& engine() {
    static Engine e;
    return e;
}

struct LineShape {
    std::vector<ShapedGlyph> glyphs;
    double width = 0.0;
};

LineShape shapeLineLocked(Engine& e, const std::string& utf8, int pixelSize) {
    LineShape out;
    if (utf8.empty()) return out;
    FT_Set_Pixel_Sizes(e.face, 0, static_cast<FT_UInt>(std::max(1, pixelSize)));
    hb_font_t* font = hb_ft_font_create_referenced(e.face);
    hb_buffer_t* buf = hb_buffer_create();
    hb_buffer_add_utf8(buf, utf8.c_str(), static_cast<int>(utf8.size()), 0, -1);
    hb_buffer_guess_segment_properties(buf);
    hb_shape(font, buf, nullptr, 0);
    unsigned count = 0;
    hb_glyph_info_t* info = hb_buffer_get_glyph_infos(buf, &count);
    hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(buf, &count);
    out.glyphs.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        ShapedGlyph g;
        g.glyphId = info[i].codepoint;
        g.xAdvance = pos[i].x_advance / 64.0;
        g.xOffset = pos[i].x_offset / 64.0;
        g.yOffset = pos[i].y_offset / 64.0;
        out.width += g.xAdvance;
        out.glyphs.push_back(g);
    }
    hb_buffer_destroy(buf);
    hb_font_destroy(font);
    return out;
}

void blendCoverage(Frame& frame, int x, int y, const std::array<std::uint8_t, 4>& color, double coverage) {
    if (coverage <= 0.0) return;
    auto dst = frame.pixelF(x, y);
    double a = std::min(1.0, coverage) * (color[3] / 255.0);
    if (a <= 0.0) return;
    double outA = a + dst[3] * (1.0 - a);
    std::array<double, 4> out{0, 0, 0, outA};
    for (int c = 0; c < 3; ++c) {
        double src = color[static_cast<std::size_t>(c)] / 255.0;
        out[static_cast<std::size_t>(c)] = outA > 0.0 ? (src * a + dst[static_cast<std::size_t>(c)] * dst[3] * (1.0 - a)) / outA : src;
    }
    frame.setPixelF(x, y, out);
}

#endif // VIER_HAS_FREETYPE && VIER_HAS_HARFBUZZ

} // namespace

#if defined(VIER_HAS_FREETYPE) && defined(VIER_HAS_HARFBUZZ)

bool shapedTextAvailable() {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    return e.ensureLocked();
}

std::string textBackendName() { return shapedTextAvailable() ? "freetype+harfbuzz" : "bitmap"; }

void setTextFont(const std::string& path) {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    e.setFontLocked(path);
}

std::string textFontPath() {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    e.ensureLocked();
    return e.fontPath;
}

std::vector<ShapedGlyph> shapeText(const std::string& utf8, int pixelSize) {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    if (!e.ensureLocked()) return {};
    std::vector<ShapedGlyph> all;
    std::string line;
    auto flush = [&] {
        auto shaped = shapeLineLocked(e, line, pixelSize);
        all.insert(all.end(), shaped.glyphs.begin(), shaped.glyphs.end());
        line.clear();
    };
    for (char c : utf8) {
        if (c == '\n') flush();
        else line.push_back(c);
    }
    flush();
    return all;
}

int shapedTextWidthPx(const std::string& utf8, int pixelSize) {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    if (!e.ensureLocked()) return 0;
    double widest = 0.0;
    std::string line;
    auto flush = [&] {
        widest = std::max(widest, shapeLineLocked(e, line, pixelSize).width);
        line.clear();
    };
    for (char c : utf8) {
        if (c == '\n') flush();
        else line.push_back(c);
    }
    flush();
    return static_cast<int>(widest + 0.999);
}

int shapedTextHeightPx(int pixelSize) {
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    if (!e.ensureLocked()) return 0;
    FT_Set_Pixel_Sizes(e.face, 0, static_cast<FT_UInt>(std::max(1, pixelSize)));
    return static_cast<int>((e.face->size->metrics.ascender - e.face->size->metrics.descender) >> 6);
}

void drawShapedText(Frame& frame, const std::string& utf8, int x, int y, int pixelSize,
                    std::array<std::uint8_t, 4> color, bool centered) {
    if (frame.empty()) return;
    Engine& e = engine();
    std::lock_guard<std::mutex> lock(e.mutex);
    if (!e.ensureLocked()) return;
    FT_Set_Pixel_Sizes(e.face, 0, static_cast<FT_UInt>(std::max(1, pixelSize)));
    const int ascent = static_cast<int>(e.face->size->metrics.ascender >> 6);
    const int lineHeight = std::max(1, static_cast<int>((e.face->size->metrics.height) >> 6));

    std::vector<std::string> lines;
    std::string line;
    for (char c : utf8) {
        if (c == '\n') { lines.push_back(line); line.clear(); }
        else line.push_back(c);
    }
    lines.push_back(line);

    int baseline = y + ascent;
    for (const auto& textLine : lines) {
        LineShape shaped = shapeLineLocked(e, textLine, pixelSize);
        double penX = centered ? x - shaped.width / 2.0 : x;
        for (const auto& g : shaped.glyphs) {
            if (FT_Load_Glyph(e.face, g.glyphId, FT_LOAD_DEFAULT) == 0) {
                if (e.face->glyph->format != FT_GLYPH_FORMAT_BITMAP) FT_Render_Glyph(e.face->glyph, FT_RENDER_MODE_NORMAL);
                const FT_Bitmap& bm = e.face->glyph->bitmap;
                int gx = static_cast<int>(penX + g.xOffset) + e.face->glyph->bitmap_left;
                int gy = baseline - e.face->glyph->bitmap_top - static_cast<int>(g.yOffset);
                for (unsigned row = 0; row < bm.rows; ++row) {
                    for (unsigned col = 0; col < bm.width; ++col) {
                        std::uint8_t v = 0;
                        if (bm.pixel_mode == FT_PIXEL_MODE_GRAY)
                            v = bm.buffer[row * static_cast<unsigned>(std::abs(bm.pitch)) + col];
                        else if (bm.pixel_mode == FT_PIXEL_MODE_MONO)
                            v = (bm.buffer[row * static_cast<unsigned>(std::abs(bm.pitch)) + col / 8] & (0x80 >> (col % 8))) ? 255 : 0;
                        blendCoverage(frame, gx + static_cast<int>(col), gy + static_cast<int>(row), color, v / 255.0);
                    }
                }
            }
            penX += g.xAdvance;
        }
        baseline += lineHeight;
    }
}

#else // no FreeType/HarfBuzz

bool shapedTextAvailable() { return false; }
std::string textBackendName() { return "bitmap"; }
void setTextFont(const std::string&) {}
std::string textFontPath() { return {}; }
std::vector<ShapedGlyph> shapeText(const std::string&, int) { return {}; }
int shapedTextWidthPx(const std::string&, int) { return 0; }
int shapedTextHeightPx(int) { return 0; }
void drawShapedText(Frame&, const std::string&, int, int, int, std::array<std::uint8_t, 4>, bool) {}

#endif

} // namespace vier
