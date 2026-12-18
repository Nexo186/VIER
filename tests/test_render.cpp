// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/timeline.hpp"
#include "vier/render/color.hpp"
#include "vier/render/compositor.hpp"
#include "vier/render/gpu_compositor.hpp"
#include "vier/render/lut.hpp"
#include "vier/render/scopes.hpp"
#include "vier/render/text.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace vier;
namespace fs = std::filesystem;

namespace {
double avgLuma(const Frame& f) {
    double sum = 0;
    int n = 0;
    for (int y = 0; y < f.height; ++y)
        for (int x = 0; x < f.width; ++x) {
            auto p = f.pixelF(x, y);
            sum += 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
            ++n;
        }
    return n ? sum / n : 0;
}

struct FrameDiff { bool sizeMatch = false; int maxDiff = 0; double meanDiff = 0.0; std::size_t maxIndex = 0; };

FrameDiff diffFrames(const Frame& a, const Frame& b) {
    FrameDiff d;
    d.sizeMatch = a.width == b.width && a.height == b.height;
    if (!d.sizeMatch) return d;
    long long sum = 0;
    long long n = 0;
    for (std::size_t i = 0; i < a.rgba.size(); ++i) {
        int diff = std::abs(static_cast<int>(a.rgba[i]) - static_cast<int>(b.rgba[i]));
        if (diff > d.maxDiff) { d.maxDiff = diff; d.maxIndex = i; }
        sum += diff;
        ++n;
    }
    d.meanDiff = n ? static_cast<double>(sum) / static_cast<double>(n) : 0.0;
    return d;
}

// Golden-image tolerance for GPU vs CPU (documented in docs/ARCHITECTURE.md):
// RGBA8 outputs differ only by float-vs-double rounding and GL linear
// filtering weights: max channel diff <= 4, mean channel diff <= 1.0.
void checkClose(const Frame& cpu, const Frame& gpu, const char* what) {
    FrameDiff d = diffFrames(cpu, gpu);
    std::printf("  [golden] %s: size=%s max=%d mean=%.3f\n", what, d.sizeMatch ? "ok" : "MISMATCH",
                d.maxDiff, d.meanDiff);
    if (d.sizeMatch && (d.maxDiff > 4 || d.meanDiff > 1.0)) {
        int px = static_cast<int>(d.maxIndex / 4) % cpu.width;
        int py = static_cast<int>(d.maxIndex / 4) / cpu.width;
        int ch = static_cast<int>(d.maxIndex % 4);
        std::printf("    worst pixel (%d,%d) ch%d cpu=%d gpu=%d\n", px, py, ch,
                    static_cast<int>(cpu.rgba[d.maxIndex]), static_cast<int>(gpu.rgba[d.maxIndex]));
    }
    CHECK(d.sizeMatch);
    if (!d.sizeMatch) return;
    CHECK(d.maxDiff <= 4);
    CHECK(d.meanDiff <= 1.0);
}

GpuLayer backgroundLayer(const Frame& bg) {
    GpuLayer l;
    l.frame = bg;
    return l;
}
} // namespace

TEST_CASE(render_blend_modes) {
    Frame dst = Frame::solid(4, 4, 128, 128, 128);
    Frame src = Frame::solid(4, 4, 255, 255, 255);
    Frame a = dst;
    blendFrame(a, src, BlendMode::Multiply, 1.0);
    CHECK_NEAR(a.pixelF(0, 0)[0], 128.0 / 255.0, 0.01);
    Frame b = dst;
    blendFrame(b, src, BlendMode::Screen, 1.0);
    CHECK_NEAR(b.pixelF(0, 0)[0], 1.0, 0.01);
    Frame c = Frame::solid(4, 4, 0, 0, 0);
    blendFrame(c, src, BlendMode::Addition, 1.0);
    CHECK_NEAR(c.pixelF(0, 0)[0], 1.0, 0.01);
    Frame d = dst;
    blendFrame(d, src, BlendMode::Normal, 0.5);
    CHECK_NEAR(d.pixelF(0, 0)[0], (128.0 / 255.0 + 1.0) / 2, 0.02);
}

TEST_CASE(render_transform_and_effects) {
    Frame src = Frame::solid(64, 48, 255, 0, 0);
    TransformParams tp;
    Frame out = applyClipTransform(src, tp, 64, 48);
    CHECK_NEAR(out.pixelF(32, 24)[0], 1.0, 0.02);
    TransformParams moved = tp;
    moved.x = 0.25;
    Frame out2 = applyClipTransform(src, tp, 64, 48);
    (void)moved;
    Frame out3 = applyClipTransform(src, moved, 64, 48);
    CHECK(out2.pixelF(0, 24)[0] > 0.9);
    CHECK(out3.pixelF(4, 24)[0] < 0.1); // shifted right: left edge transparent
    CHECK(out3.pixelF(52, 24)[0] > 0.9);
    // Blur keeps a uniform frame uniform; sharpens/blur a checker reduces contrast.
    Frame check = Frame::checker(32, 32, 4);
    double before = 0;
    for (int y = 0; y < 32; ++y) before += std::abs(check.pixelF(y, 0)[0] - check.pixelF(y + 1 < 32 ? y + 1 : y, 0)[0]);
    effectBlur(check, 3.0);
    double after = 0;
    for (int y = 0; y < 31; ++y) after += std::abs(check.pixelF(y, 0)[0] - check.pixelF(y + 1, 0)[0]);
    CHECK(after < before);
    // Chroma key makes green transparent.
    Frame green = Frame::solid(8, 8, 0, 255, 0);
    effectChromaKey(green, 0, 1, 0, 0.3, 0.5);
    CHECK_NEAR(green.pixelF(4, 4)[3], 0.0, 0.01);
    // Registry has builtins.
    CHECK(effectRegistry().count("blur") == 1);
    CHECK(effectRegistry().count("chroma_key") == 1);
    CHECK(effectRegistry().count("lut") == 1);
}

TEST_CASE(render_color_and_lut) {
    Frame f = Frame::solid(16, 16, 128, 128, 128);
    ColorGrade g;
    g.exposureStops = 1.0;
    applyColorGrade(f, g);
    CHECK_NEAR(f.pixelF(8, 8)[0], 1.0, 0.02); // 0.5 * 2^1 clamped
    Frame red = Frame::solid(8, 8, 255, 0, 0);
    ColorGrade sat;
    sat.saturation = 0.0;
    applyColorGrade(red, sat);
    CHECK_NEAR(red.pixelF(4, 4)[0], red.pixelF(4, 4)[1], 0.02);
    // LUT: identity 2x2x2 cube.
    auto dir = fs::temp_directory_path() / "vier_lut_test";
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::string path = (dir / "identity.cube").string();
    {
        std::ofstream out(path);
        out << "TITLE \"identity\"\nLUT_3D_SIZE 2\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n";
        for (int b = 0; b < 2; ++b)
            for (int g2 = 0; g2 < 2; ++g2)
                for (int r = 0; r < 2; ++r) out << r << " " << g2 << " " << b << "\n";
    }
    auto lut = loadCubeLut(path);
    REQUIRE(lut.has_value());
    auto mid = lut->sample(0.5, 0.25, 0.75);
    CHECK_NEAR(mid[0], 0.5, 0.02);
    CHECK_NEAR(mid[1], 0.25, 0.02);
    CHECK_NEAR(mid[2], 0.75, 0.02);
    fs::remove_all(dir, ec);
    // Curves pass through control points.
    ToneCurve curve;
    curve.addPoint(0, 0);
    curve.addPoint(0.5, 0.25);
    curve.addPoint(1, 1);
    CHECK_NEAR(curve.eval(0.5), 0.25, 0.05);
}

TEST_CASE(render_scopes_and_text) {
    Frame f = Frame::solid(32, 32, 200, 40, 40);
    Scopes scopes = computeScopes(f);
    CHECK_EQ(scopes.histR[200], 32 * 32);
    CHECK_EQ(scopes.histG[40], 32 * 32);
    Frame img = renderScopeImage(scopes, "histogram", 256, 128);
    CHECK(!img.empty());
    Frame wimg = renderScopeImage(scopes, "waveform", 128, 128);
    CHECK(!wimg.empty());
    Frame vimg = renderScopeImage(scopes, "vectorscope", 128, 128);
    CHECK(!vimg.empty());

    Frame canvas = Frame::solid(120, 40, 0, 0, 0);
    drawText(canvas, "HELLO", 10, 10, 2, {255, 255, 255, 255});
    CHECK(avgLuma(canvas) > 0.02);
    drawShape(canvas, ShapeKind::Ellipse, 0, 0, 50, 30, {255, 0, 0, 255}, true, 1);
    CHECK(canvas.pixel(25, 15)[0] > 200);
}

TEST_CASE(render_nested_sequence_and_stabilization) {
    // Stabilization offsets: a jitter spike is pulled toward the smoothed path.
    std::vector<std::pair<double, double>> measured = {{0, 0}, {0, 0}, {10, 0}, {0, 0}, {0, 0}};
    auto offsets = stabilizationOffsets(measured, 1);
    CHECK(offsets[2].first < -3.0); // spike at index 2 gets corrected back
    CHECK_NEAR(offsets[0].first, 0.0, 0.01);

    // Nested sequence: inner sequence rendered into an outer clip.
    Project inner = Project::createDefault("Inner");
    Sequence* iseq = inner.activeSequence();
    iseq->width = 32;
    iseq->height = 24;
    MediaAsset ia;
    ia.id = inner.newId("asset");
    ia.kind = MediaKind::Video;
    inner.assets.push_back(ia);
    timeline::addClip(*iseq, iseq->tracks[0].id, ia.id, 0, 0, secondsToUs(2), inner);

    Project outer = Project::createDefault("Outer");
    outer.sequences.front().width = 32;
    outer.sequences.front().height = 24;
    outer.assets.push_back(ia); // assets are project-level; nested clips resolve here
    iseq->id = "seq-inner"; // avoid collision with outer's own seq-1
    outer.sequences.push_back(*iseq);
    std::string innerSeqId = iseq->id;
    Sequence* oseq = outer.activeSequence(); // re-fetched: push_back may reallocate
    std::string clipId = timeline::addClip(*oseq, oseq->tracks[0].id, "", 0, 0, secondsToUs(2), outer);
    Clip* clip = oseq->findClip(clipId);
    REQUIRE(clip != nullptr);
    clip->nestedSequenceId = innerSeqId;
    FrameProvider provider = [&](const MediaAsset&, Us, int w, int h) { return Frame::solid(w, h, 0, 200, 0); };
    Compositor comp;
    Frame out = comp.render(outer, *oseq, secondsToUs(1), provider, 32, 24);
    CHECK(out.pixelF(16, 12)[1] > 0.5); // green from the nested clip
}

TEST_CASE(render_compositor_layers_transitions_masks) {
    Project p = Project::createDefault("R");
    Sequence* seq = p.activeSequence();
    seq->width = 64;
    seq->height = 48;
    std::string v1 = seq->tracks[0].id;
    std::string v2 = seq->tracks[1].id;
    MediaAsset a1;
    a1.id = p.newId("asset");
    a1.kind = MediaKind::Video;
    p.assets.push_back(a1);
    MediaAsset a2;
    a2.id = p.newId("asset");
    a2.kind = MediaKind::Video;
    p.assets.push_back(a2);
    std::string c1 = timeline::addClip(*seq, v1, a1.id, 0, 0, secondsToUs(4), p);
    std::string c2 = timeline::addClip(*seq, v2, a2.id, 0, 0, secondsToUs(4), p);
    int call = 0;
    FrameProvider provider = [&](const MediaAsset& asset, Us, int w, int h) {
        ++call;
        if (asset.id == a1.id) return Frame::solid(w, h, 255, 0, 0);
        return Frame::solid(w, h, 0, 0, 255, 128);
    };
    Compositor comp;
    Frame out = comp.render(p, *seq, secondsToUs(1), provider, 64, 48);
    // Blue 50% over red => purple-ish.
    CHECK(out.pixelF(32, 24)[2] > 0.3);
    CHECK(out.pixelF(32, 24)[0] > 0.3);
    // Mask on the top clip halves coverage.
    Clip* top = seq->findClip(c2);
    REQUIRE(top != nullptr);
    top->mask.shape = Mask::Shape::Rectangle;
    top->mask.x = 0.5;
    top->mask.w = 0.5;
    top->mask.feather = 0.0;
    Frame masked = comp.render(p, *seq, secondsToUs(1), provider, 64, 48);
    CHECK(masked.pixelF(8, 24)[2] < 0.1); // left side outside mask: still red
    CHECK(masked.pixelF(48, 24)[2] > 0.3);
    // Fade envelope dims at the very end.
    top->fadeOutUs = secondsToUs(1);
    Frame faded = comp.render(p, *seq, secondsToUs(3.9), provider, 64, 48);
    Frame loo = comp.render(p, *seq, secondsToUs(1), provider, 64, 48);
    CHECK(std::abs(faded.pixelF(48, 24)[2] - loo.pixelF(48, 24)[2]) > 0.05);
    (void)c1;
    // Transition midpoint blends halfway.
    Frame base = Frame::solid(8, 8, 255, 0, 0);
    Frame incoming = Frame::solid(8, 8, 0, 0, 255);
    applyTransition(base, incoming, "dissolve", 0.5, {});
    CHECK_NEAR(base.pixelF(4, 4)[0], 0.5, 0.02);
    CHECK_NEAR(base.pixelF(4, 4)[2], 0.5, 0.02);
    // Title effect draws.
    Frame title = Frame::solid(160, 60, 0, 0, 0);
    EffectInstance fx;
    fx.type = "title";
    fx.paramsStr["text"] = "HELLO";
    applyEffects(title, {fx}, 500000); // mid-animation (progress 0.5)
    CHECK(avgLuma(title) > 0.01);
}

TEST_CASE(render_gpu_golden_transform_mask_blend) {
    GpuCompositor gpu;
    std::string err;
    if (!gpu.initialize(&err)) {
        std::printf("  [skip] GPU compositor unavailable: %s\n", err.c_str());
        return;
    }
    CHECK(gpu.available());
    CHECK(!gpu.info().renderer.empty());

    const int W = 96, H = 72;
    Frame bg = Frame::solid(W, H, 20, 40, 60, 255);
    Frame src = Frame::checker(64, 48, 8);
    TransformParams tp;
    tp.x = 0.13; tp.y = -0.07; tp.scale = 0.83; tp.rotationDeg = 9.0;
    tp.anchorX = 0.4; tp.anchorY = 0.6;
    tp.cropL = 0.05; tp.cropR = 0.08; tp.cropT = 0.03; tp.cropB = 0.06;

    // Transform + normal blend.
    Frame cpu = bg;
    blendFrame(cpu, applyClipTransform(src, tp, W, H), BlendMode::Normal, 1.0);
    GpuLayer layer;
    layer.frame = src;
    layer.transform = tp;
    Frame gpuOut = gpu.composite({backgroundLayer(bg), layer}, W, H);
    checkClose(cpu, gpuOut, "transform");

    // Every blend mode at 70% opacity.
    for (int m = 0; m <= 14; ++m) {
        BlendMode mode = static_cast<BlendMode>(m);
        Frame src2 = Frame::solid(W, H, 200, 120, 60, 160);
        Frame cpu2 = bg;
        blendFrame(cpu2, src2, mode, 0.7);
        GpuLayer l2;
        l2.frame = src2;
        l2.blend = mode;
        l2.opacity = 0.7;
        Frame gpu2 = gpu.composite({backgroundLayer(bg), l2}, W, H);
        checkClose(cpu2, gpu2, blendModeName(mode));
    }

    // Mask (ellipse with feather) after transform.
    GpuLayer masked;
    masked.frame = src;
    masked.transform = tp;
    masked.mask.shape = Mask::Shape::Ellipse;
    masked.mask.x = 0.2; masked.mask.y = 0.15; masked.mask.w = 0.6; masked.mask.h = 0.5;
    masked.mask.feather = 0.1;
    Frame cpuMasked = bg;
    Frame cpuLayer = applyClipTransform(src, tp, W, H);
    applyMask(cpuLayer, masked.mask, 0);
    blendFrame(cpuMasked, cpuLayer, BlendMode::Normal, 1.0);
    Frame gpuMasked = gpu.composite({backgroundLayer(bg), masked}, W, H);
    checkClose(cpuMasked, gpuMasked, "mask");
}

TEST_CASE(render_gpu_golden_grade_effects) {
    GpuCompositor gpu;
    std::string err;
    if (!gpu.initialize(&err)) {
        std::printf("  [skip] GPU compositor unavailable: %s\n", err.c_str());
        return;
    }
    const int W = 64, H = 48;
    Frame bg = Frame::solid(W, H, 10, 10, 10, 255);
    Frame src = Frame::gradient(64, 48);

    // Color grade.
    ColorGrade g;
    g.exposureStops = 0.4;
    g.contrast = 1.15;
    g.saturation = 0.7;
    g.hueDegrees = 12.0;
    g.temperature = 0.2;
    g.tint = -0.1;
    g.lift[0] = 0.02; g.gamma[1] = 0.9; g.gain[2] = 1.1;
    g.hslHueCenter = 30; g.hslHueWidth = 90; g.hslHueSaturation = 1.4;
    Frame cpu = bg;
    Frame cpuLayer = src;
    applyColorGrade(cpuLayer, g);
    blendFrame(cpu, cpuLayer, BlendMode::Normal, 1.0);
    GpuLayer layer;
    layer.frame = src;
    layer.hasGrade = true;
    layer.grade = g;
    checkClose(cpu, gpu.composite({backgroundLayer(bg), layer}, W, H), "color_grade");

    // Ported effects, each compared independently.
    struct FxCase { const char* name; EffectInstance fx; };
    std::vector<FxCase> cases;
    {
        EffectInstance fx; fx.type = "brightness_contrast"; fx.params["brightness"] = 0.1; fx.params["contrast"] = 1.2;
        cases.push_back({"brightness_contrast", fx});
    }
    {
        EffectInstance fx; fx.type = "saturation"; fx.params["amount"] = 1.6; fx.params["hue"] = 25;
        cases.push_back({"saturation", fx});
    }
    {
        EffectInstance fx; fx.type = "vignette"; fx.params["strength"] = 0.7;
        cases.push_back({"vignette", fx});
    }
    {
        EffectInstance fx; fx.type = "chroma_key"; fx.params["key_r"] = 0.0; fx.params["key_g"] = 0.8;
        fx.params["key_b"] = 0.2; fx.params["tolerance"] = 0.45; fx.params["spill"] = 0.6;
        cases.push_back({"chroma_key", fx});
    }
    for (const auto& c : cases) {
        Frame cpuFx = bg;
        Frame layerFx = src;
        applyEffects(layerFx, {c.fx}, 0);
        blendFrame(cpuFx, layerFx, BlendMode::Normal, 1.0);
        GpuLayer gl;
        gl.frame = src;
        gl.effects = {c.fx};
        checkClose(cpuFx, gpu.composite({backgroundLayer(bg), gl}, W, H), c.name);
    }
}

TEST_CASE(render_gpu_golden_transitions) {
    GpuCompositor gpu;
    std::string err;
    if (!gpu.initialize(&err)) {
        std::printf("  [skip] GPU compositor unavailable: %s\n", err.c_str());
        return;
    }
    Frame base = Frame::checker(80, 60, 10);
    Frame incoming = Frame::gradient(80, 60);
    for (const char* type : {"dissolve", "wipe", "wipe_left", "slide", "zoom", "dip"}) {
        Frame cpu = base;
        applyTransition(cpu, incoming, type, 0.43, {});
        Frame gpuOut = gpu.transition(base, incoming, type, 0.43, {});
        checkClose(cpu, gpuOut, type);
    }
}

TEST_CASE(render_shaped_text_arabic_rtl) {
    std::printf("  [text] backend=%s font=%s\n", textBackendName().c_str(), textFontPath().c_str());
    if (!shapedTextAvailable()) {
        std::printf("  [skip] shaped text unavailable (bitmap fallback)\n");
        return;
    }
    auto latin = shapeText("Hello", 32);
    CHECK_EQ(latin.size(), 5u);
    auto arabic = shapeText("لا", 32); // lam + alef: mandatory ligature in Arabic
    CHECK(!arabic.empty());
    CHECK(arabic.size() <= 2u);
    auto word = shapeText("مرحبا", 32);
    CHECK(!word.empty());
    double advance = 0;
    for (const auto& g : word) advance += g.xAdvance;
    CHECK(advance > 0.0);
    CHECK(shapedTextWidthPx("مرحبا", 32) > 0);
    CHECK(shapedTextHeightPx(32) > 0);

    Frame canvas = Frame::solid(240, 100, 0, 0, 0, 255);
    drawShapedText(canvas, "Hello", 10, 5, 30, {255, 255, 255, 255});
    int latinLit = 0;
    for (int y = 0; y < canvas.height; ++y)
        for (int x = 0; x < canvas.width; ++x)
            if (canvas.pixel(x, y)[0] > 16) ++latinLit;
    CHECK(latinLit > 30);

    Frame rtl = Frame::solid(240, 100, 0, 0, 0, 255);
    drawShapedText(rtl, "مرحبا", 120, 40, 32, {255, 255, 255, 255}, true);
    int minX = rtl.width, maxX = -1, rtlLit = 0;
    for (int y = 0; y < rtl.height; ++y)
        for (int x = 0; x < rtl.width; ++x)
            if (rtl.pixel(x, y)[0] > 16) { minX = std::min(minX, x); maxX = std::max(maxX, x); ++rtlLit; }
    CHECK(rtlLit > 30);
    CHECK(maxX > minX);
    if (maxX > minX) CHECK(std::abs((minX + maxX) / 2 - 120) <= 12); // centered RTL run
}

TEST_CASE(render_gpu_project_render_matches_cpu) {
    GpuCompositor gpu;
    std::string err;
    if (!gpu.initialize(&err)) {
        std::printf("  [skip] GPU compositor unavailable: %s\n", err.c_str());
        return;
    }
    Project p = Project::createDefault("G");
    Sequence* seq = p.activeSequence();
    seq->width = 64;
    seq->height = 48;
    MediaAsset a1; a1.id = p.newId("asset"); a1.kind = MediaKind::Video; p.assets.push_back(a1);
    MediaAsset a2; a2.id = p.newId("asset"); a2.kind = MediaKind::Video; p.assets.push_back(a2);
    timeline::addClip(*seq, seq->tracks[0].id, a1.id, 0, 0, secondsToUs(4), p);
    timeline::addClip(*seq, seq->tracks[1].id, a2.id, 0, 0, secondsToUs(4), p);
    Clip* top = seq->clips.empty() ? nullptr : &seq->clips.back();
    REQUIRE(top != nullptr);
    top->opacity = 0.6;
    top->blend = BlendMode::Screen;
    FrameProvider provider = [&](const MediaAsset& asset, Us, int w, int h) {
        if (asset.id == a1.id) return Frame::checker(w, h, 6);
        return Frame::gradient(w, h);
    };
    Compositor cpu;
    Frame expected = cpu.render(p, *seq, secondsToUs(1), provider, 64, 48);
    Frame actual = gpu.render(p, *seq, secondsToUs(1), provider, 64, 48);
    checkClose(expected, actual, "project render");
}
