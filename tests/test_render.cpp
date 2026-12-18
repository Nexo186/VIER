// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/timeline.hpp"
#include "vier/render/color.hpp"
#include "vier/render/compositor.hpp"
#include "vier/render/lut.hpp"
#include "vier/render/scopes.hpp"
#include "vier/render/text.hpp"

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
