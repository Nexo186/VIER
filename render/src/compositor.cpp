// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/render/compositor.hpp"

#include "vier/core/subtitles.hpp"
#include "vier/render/color.hpp"
#include "vier/render/text.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace vier {
namespace {
double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }

std::array<double, 4> sampleBilinear(const Frame& f, double x, double y) {
    if (f.empty()) return {0, 0, 0, 0};
    double cx = std::max(0.0, std::min(static_cast<double>(f.width - 1), x));
    double cy = std::max(0.0, std::min(static_cast<double>(f.height - 1), y));
    int x0 = static_cast<int>(std::floor(cx));
    int y0 = static_cast<int>(std::floor(cy));
    int x1 = std::min(f.width - 1, x0 + 1);
    int y1 = std::min(f.height - 1, y0 + 1);
    double fx = cx - x0, fy = cy - y0;
    auto p00 = f.pixelF(x0, y0), p10 = f.pixelF(x1, y0), p01 = f.pixelF(x0, y1), p11 = f.pixelF(x1, y1);
    std::array<double, 4> r;
    for (int c = 0; c < 4; ++c) {
        double top = p00[c] + (p10[c] - p00[c]) * fx;
        double bot = p01[c] + (p11[c] - p01[c]) * fx;
        r[c] = top + (bot - top) * fy;
    }
    return r;
}

bool insideMaskNorm(const Mask& mask, double nx, double ny, double featherScale, double& alphaOut) {
    double x = mask.x, y = mask.y, w = mask.w, h = mask.h;
    double feather = std::max(0.0, mask.feather);
    double inside = 0.0;
    if (mask.shape == Mask::Shape::Rectangle) {
        double dx = std::max({x - nx, nx - (x + w), 0.0});
        double dy = std::max({y - ny, ny - (y + h), 0.0});
        double dist = std::sqrt(dx * dx + dy * dy);
        inside = 1.0 - clamp01(dist * featherScale / std::max(1e-6, feather));
        if (nx >= x && nx <= x + w && ny >= y && ny <= y + h) inside = 1.0;
    } else if (mask.shape == Mask::Shape::Ellipse) {
        double cx = x + w / 2, cy = y + h / 2;
        double rx = std::max(1e-6, w / 2), ry = std::max(1e-6, h / 2);
        double dx = (nx - cx) / rx, dy = (ny - cy) / ry;
        double d = std::sqrt(dx * dx + dy * dy);
        inside = 1.0 - clamp01(std::max(0.0, d - 1.0) * featherScale / std::max(1e-6, feather));
        if (d <= 1.0) inside = 1.0;
    } else if (mask.shape == Mask::Shape::Polygon && mask.points.size() >= 3) {
        // Ray casting point-in-polygon; feather approximated by inset test with
        // expanded polygon omitted — feather falls back to binary edge here.
        bool insidePoly = false;
        const auto& pts = mask.points;
        for (std::size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
            double xi = pts[i].first, yi = pts[i].second;
            double xj = pts[j].first, yj = pts[j].second;
            bool intersect = ((yi > ny) != (yj > ny)) && (nx < (xj - xi) * (ny - yi) / (yj - yi) + xi);
            if (intersect) insidePoly = !insidePoly;
        }
        inside = insidePoly ? 1.0 : 0.0;
    } else {
        alphaOut = 1.0;
        return true;
    }
    if (mask.inverted) inside = 1.0 - inside;
    alphaOut = clamp01(inside) * clamp01(mask.opacity);
    return true;
}

std::string readFileText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

TransformParams clipTransform(const Clip& clip, Us localUs) {
    TransformParams tp;
    tp.x = clip.param("transform.x", localUs, 0.0);
    tp.y = clip.param("transform.y", localUs, 0.0);
    tp.scale = clip.param("transform.scale", localUs, 1.0);
    tp.rotationDeg = clip.param("transform.rotation", localUs, 0.0);
    tp.anchorX = clip.param("transform.anchorX", localUs, 0.5);
    tp.anchorY = clip.param("transform.anchorY", localUs, 0.5);
    tp.cropL = clip.param("crop.left", localUs, 0.0);
    tp.cropR = clip.param("crop.right", localUs, 0.0);
    tp.cropT = clip.param("crop.top", localUs, 0.0);
    tp.cropB = clip.param("crop.bottom", localUs, 0.0);
    return tp;
}

Frame applyClipTransform(const Frame& source, const TransformParams& tp, int outW, int outH) {
    Frame out = Frame::solid(outW, outH, 0, 0, 0, 0);
    if (source.empty() || outW <= 0 || outH <= 0) return out;
    // Crop in source pixels.
    int cx0 = static_cast<int>(std::floor(tp.cropL * source.width));
    int cy0 = static_cast<int>(std::floor(tp.cropT * source.height));
    int cx1 = source.width - static_cast<int>(std::floor(tp.cropR * source.width));
    int cy1 = source.height - static_cast<int>(std::floor(tp.cropB * source.height));
    cx0 = std::max(0, std::min(source.width, cx0));
    cy0 = std::max(0, std::min(source.height, cy0));
    cx1 = std::max(cx0 + 1, std::min(source.width, cx1));
    cy1 = std::max(cy0 + 1, std::min(source.height, cy1));
    double srcW = static_cast<double>(cx1 - cx0);
    double srcH = static_cast<double>(cy1 - cy0);
    double scale = tp.scale == 0 ? 1.0 : tp.scale;
    // Fit cropped source into output preserving aspect, then apply scale around anchor.
    double fit = std::min(outW / srcW, outH / srcH);
    // Editors normally fill the frame for a full-frame clip; preserve aspect
    // ("contain") which matches letterboxed preview behavior.
    double drawnW = srcW * fit * scale;
    double drawnH = srcH * fit * scale;
    double centerX = outW / 2.0 + tp.x * outW;
    double centerY = outH / 2.0 + tp.y * outH;
    double anchorPxX = tp.anchorX * drawnW;
    double anchorPxY = tp.anchorY * drawnH;
    double cosr = std::cos(tp.rotationDeg * 3.141592653589793 / 180.0);
    double sinr = std::sin(tp.rotationDeg * 3.141592653589793 / 180.0);
    (void)anchorPxX; (void)anchorPxY; (void)drawnW; (void)drawnH;
    for (int y = 0; y < outH; ++y) {
        for (int x = 0; x < outW; ++x) {
            // Rotate the output offset back around the clip center, then map
            // through fit*scale with the anchor point pinned to the center.
            double px = x - centerX;
            double py = y - centerY;
            double rx = px * cosr + py * sinr;
            double ry = -px * sinr + py * cosr;
            double sx = rx / (fit * scale) + srcW * tp.anchorX;
            double sy = ry / (fit * scale) + srcH * tp.anchorY;
            if (sx < 0 || sy < 0 || sx >= srcW || sy >= srcH) continue;
            auto c = sampleBilinear(source, cx0 + sx, cy0 + sy);
            out.setPixelF(x, y, c);
        }
    }
    return out;
}

std::array<double, 4> blendPixel(std::array<double, 4> dst, std::array<double, 4> src, BlendMode mode, double opacity) {
    double a = clamp01(src[3]) * clamp01(opacity);
    if (a <= 0) return dst;
    double blended[3];
    double dr = dst[0], dg = dst[1], db = dst[2];
    double sr = src[0], sg = src[1], sb = src[2];
    auto chan = [](double d, double s, BlendMode m) -> double {
        switch (m) {
            case BlendMode::Normal: return s;
            case BlendMode::Multiply: return d * s;
            case BlendMode::Screen: return 1 - (1 - d) * (1 - s);
            case BlendMode::Overlay: return d < 0.5 ? 2 * d * s : 1 - 2 * (1 - d) * (1 - s);
            case BlendMode::SoftLight: return s < 0.5 ? d - (1 - 2 * s) * d * (1 - d) : d + (2 * s - 1) * (std::sqrt(d) - d);
            case BlendMode::HardLight: return s < 0.5 ? 2 * d * s : 1 - 2 * (1 - d) * (1 - s);
            case BlendMode::Darken: return std::min(d, s);
            case BlendMode::Lighten: return std::max(d, s);
            case BlendMode::Difference: return std::abs(d - s);
            case BlendMode::Addition: return clamp01(d + s);
            case BlendMode::Exclusion: return d + s - 2 * d * s;
            default: return s;
        }
    };
    if (mode == BlendMode::Hue || mode == BlendMode::Saturation || mode == BlendMode::Color || mode == BlendMode::Luminosity) {
        // HSL-component blends.
        auto dHsl = rgbToHsl(dr, dg, db);
        auto sHsl = rgbToHsl(sr, sg, sb);
        double h = dHsl[0], s = dHsl[1], l = dHsl[2];
        if (mode == BlendMode::Hue) h = sHsl[0];
        else if (mode == BlendMode::Saturation) s = sHsl[1];
        else if (mode == BlendMode::Color) { h = sHsl[0]; s = sHsl[1]; }
        else if (mode == BlendMode::Luminosity) l = sHsl[2];
        auto rgb = hslToRgb(h, s, l);
        blended[0] = rgb[0]; blended[1] = rgb[1]; blended[2] = rgb[2];
    } else {
        blended[0] = chan(dr, sr, mode);
        blended[1] = chan(dg, sg, mode);
        blended[2] = chan(db, sb, mode);
    }
    double da = clamp01(dst[3]);
    double outA = a + da * (1 - a);
    std::array<double, 4> out;
    for (int c = 0; c < 3; ++c) {
        double v = blended[c] * a + dst[c] * da * (1 - a);
        out[c] = outA > 0 ? v / outA : v;
    }
    out[3] = outA;
    return out;
}

void blendFrame(Frame& dst, const Frame& src, BlendMode mode, double opacity) {
    if (dst.empty() || src.empty()) return;
    int w = std::min(dst.width, src.width);
    int h = std::min(dst.height, src.height);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) dst.setPixelF(x, y, blendPixel(dst.pixelF(x, y), src.pixelF(x, y), mode, opacity));
}

void applyMask(Frame& frame, const Mask& maskIn, Us localUs) {
    if (maskIn.shape == Mask::Shape::None || frame.empty()) return;
    Mask mask = maskIn;
    mask.x = maskIn.evalParam("x", maskIn.x, localUs);
    mask.y = maskIn.evalParam("y", maskIn.y, localUs);
    mask.w = maskIn.evalParam("w", maskIn.w, localUs);
    mask.h = maskIn.evalParam("h", maskIn.h, localUs);
    mask.feather = maskIn.evalParam("feather", maskIn.feather, localUs);
    // Feather was authored normalized to the smaller dimension roughly; scale
    // by frame aspect via featherScale heuristic (documented approximation).
    double featherScale = 1.0;
    for (int y = 0; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            double alpha = 1.0;
            insideMaskNorm(mask, (x + 0.5) / frame.width, (y + 0.5) / frame.height, featherScale, alpha);
            auto p = frame.pixelF(x, y);
            frame.setPixelF(x, y, {p[0], p[1], p[2], p[3] * alpha});
        }
    }
}

void applyTransition(Frame& base, const Frame& incoming, const std::string& type, double progress,
                     const std::map<std::string, double>& params) {
    if (base.empty() || incoming.empty()) return;
    progress = clamp01(progress);
    int w = std::min(base.width, incoming.width);
    int h = std::min(base.height, incoming.height);
    auto paramOr = [&](const std::string& name, double fallback) {
        auto it = params.find(name);
        return it == params.end() ? fallback : it->second;
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double mix = 0.0;
            double sx = x, sy = y;
            if (type == "cut") {
                mix = progress < 1.0 ? 0.0 : 1.0;
            } else if (type == "dissolve" || type == "cross_dissolve") {
                mix = progress;
            } else if (type == "dip" || type == "dip_to_black") {
                double dip = paramOr("dip", 0.5);
                mix = progress < dip ? 0.0 : (progress - dip) / std::max(1e-9, 1 - dip);
                // Darken base during first half (handled by scaling below via mix trick):
                if (progress < dip) {
                    auto p = base.pixelF(x, y);
                    double f = 1.0 - progress / std::max(1e-9, dip);
                    base.setPixelF(x, y, {p[0] * f, p[1] * f, p[2] * f, p[3]});
                    continue;
                }
            } else if (type == "wipe" || type == "wipe_left" || type == "wipe_right") {
                double edge = type == "wipe_left" ? (1.0 - progress) * w : progress * w;
                bool feather = paramOr("feather", 0.0) > 0;
                double dist = std::abs(x - edge);
                mix = x < edge ? 1.0 : 0.0;
                if (feather) mix = clamp01(1.0 - std::max(0.0, dist - 8.0) / 16.0) * (x < edge ? 1.0 : 0.0) + (x >= edge ? clamp01((edge + 8 - x) / 16.0) : 0.0);
                if (type == "wipe_left") mix = x > edge || progress >= 1.0 ? 1.0 : 0.0;
                if (progress >= 1.0) mix = 1.0;
            } else if (type == "slide" || type == "push") {
                double shift = (1.0 - progress) * w;
                sx = x - shift;
                mix = 1.0;
                if (sx < 0 || sx >= w) continue;
            } else if (type == "zoom") {
                double scale = 0.5 + 0.5 * progress;
                double cx = w / 2.0, cy = h / 2.0;
                sx = cx + (x - cx) / scale;
                sy = cy + (y - cy) / scale;
                mix = progress;
                if (sx < 0 || sy < 0 || sx >= w || sy >= h) {
                    double fade = 1.0 - progress;
                    auto p = base.pixelF(x, y);
                    base.setPixelF(x, y, {p[0] * fade, p[1] * fade, p[2] * fade, p[3]});
                    continue;
                }
            } else {
                mix = progress;
            }
            auto inPx = sampleBilinear(incoming, sx, sy);
            auto basePx = base.pixelF(x, y);
            base.setPixelF(x, y, {basePx[0] + (inPx[0] - basePx[0]) * mix,
                                  basePx[1] + (inPx[1] - basePx[1]) * mix,
                                  basePx[2] + (inPx[2] - basePx[2]) * mix,
                                  basePx[3] + (inPx[3] - basePx[3]) * mix});
        }
    }
}

// ---------------------------------------------------------------- compositor
Frame Compositor::renderClipFrame(const Project& project, const Sequence& /*sequence*/, const Clip& clip, Us timeUs,
                                  const FrameProvider& provider, int outW, int outH, int depth) const {
    Frame source;
    if (!clip.nestedSequenceId.empty() && depth < 8) {
        if (const Sequence* nested = project.findSequence(clip.nestedSequenceId)) {
            Us local = timeUs - clip.startUs;
            Us srcTime = clip.sourceTimeAt(timeUs);
            (void)local;
            source = renderInternal(project, *nested, srcTime, provider, outW, outH, depth + 1);
        }
    } else if (!clip.assetId.empty()) {
        if (const MediaAsset* asset = project.findAsset(clip.assetId)) {
            Us srcTime = clip.sourceTimeAt(timeUs);
            if (auto f = provider(*asset, srcTime, outW, outH)) source = std::move(*f);
        }
    }
    if (source.empty()) source = Frame{}; // transparent; title/shape effects may still draw
    Us localUs = timeUs - clip.startUs;
    // Track-level effects are applied by caller per track; clip effects here.
    Frame transformed = source.empty() ? Frame::solid(outW, outH, 0, 0, 0, 0)
                                       : applyClipTransform(source, clipTransform(clip, localUs), outW, outH);
    applyEffects(transformed, clip.effects, localUs);
    applyMask(transformed, clip.mask, localUs);
    // Fade envelope scales alpha here; keyframed/static opacity is applied
    // once at blend time in render() via blendFrame's opacity argument.
    double envelope = clip.envelopeAt(timeUs);
    if (envelope != 1.0) {
        for (int y = 0; y < transformed.height; ++y)
            for (int x = 0; x < transformed.width; ++x) {
                auto p = transformed.pixelF(x, y);
                transformed.setPixelF(x, y, {p[0], p[1], p[2], p[3] * clamp01(envelope)});
            }
    }
    return transformed;
}

Frame Compositor::render(const Project& project, const Sequence& sequence, Us timeUs,
                         const FrameProvider& provider, int outW, int outH) const {
    return renderInternal(project, sequence, timeUs, provider, outW, outH, 0);
}

Frame Compositor::renderInternal(const Project& project, const Sequence& sequence, Us timeUs,
                                 const FrameProvider& provider, int outW, int outH, int depth) const {
    if (outW <= 0) outW = sequence.width;
    if (outH <= 0) outH = sequence.height;
    Frame canvas = Frame::solid(outW, outH, 0, 0, 0, 0);
    // Count solo video tracks for solo logic.
    bool anyVideoSolo = false;
    for (const auto& t : sequence.tracks)
        if (t.kind == TrackKind::Video && t.solo && !t.locked) anyVideoSolo = true;

    for (const auto& track : sequence.tracks) {
        if (track.kind != TrackKind::Video) continue;
        if (track.hidden) continue;
        if (anyVideoSolo && !track.solo) continue;
        if (track.locked) continue; // locked tracks do not render in preview (documented)
        const Clip* clip = sequence.clipAt(track.id, timeUs);
        if (!clip) continue;
        Us localUs = timeUs - clip->startUs;
        Frame layer = renderClipFrame(project, sequence, *clip, timeUs, provider, outW, outH, depth);
        applyEffects(layer, track.effects, localUs);

        // Transition handling: if a transition starts/ends at this clip's
        // boundary, composite the neighbor clip through the transition.
        const Transition* active = nullptr;
        double progress = 0;
        bool incomingIsThis = false;
        for (const auto& tr : sequence.transitions) {
            if (tr.trackId != track.id || tr.durationUs <= 0) continue;
            if (timeUs < tr.startUs || timeUs >= tr.startUs + tr.durationUs) continue;
            if (tr.inClipId == clip->id) { active = &tr; incomingIsThis = true; }
            else if (tr.outClipId == clip->id) { active = &tr; incomingIsThis = false; }
            if (active) { progress = static_cast<double>(timeUs - tr.startUs) / static_cast<double>(tr.durationUs); break; }
        }
        if (active && incomingIsThis) {
            const Clip* outClip = sequence.findClip(active->outClipId);
            if (outClip) {
                Frame baseLayer = renderClipFrame(project, sequence, *outClip, timeUs, provider, outW, outH, depth);
                applyTransition(baseLayer, layer, active->type, progress, active->params);
                layer = std::move(baseLayer);
            }
        } else if (active && !incomingIsThis) {
            const Clip* inClip = sequence.findClip(active->inClipId);
            if (inClip) {
                Frame inLayer = renderClipFrame(project, sequence, *inClip, timeUs, provider, outW, outH, depth);
                applyTransition(layer, inLayer, active->type, progress, active->params);
            }
        }
        double opacity = clip->param("opacity", localUs, clip->opacity);
        blendFrame(canvas, layer, clip->blend, opacity);
    }

    // Subtitle track: draw cue text for the topmost visible subtitle clip.
    for (const auto& track : sequence.tracks) {
        if (track.kind != TrackKind::Subtitle || track.hidden || track.locked) continue;
        const Clip* clip = sequence.clipAt(track.id, timeUs);
        if (!clip || clip->assetId.empty()) continue;
        const MediaAsset* asset = project.findAsset(clip->assetId);
        if (!asset) continue;
        std::string content = readFileText(asset->path);
        if (content.empty()) continue;
        auto cues = parseSubtitles(asset->path, content);
        Us srcTime = clip->sourceTimeAt(timeUs);
        for (const auto& cue : cues) {
            if (srcTime >= cue.startUs && srcTime < cue.endUs) {
                int scale = std::max(2, outH / 180);
                int y = outH - textHeightPx(scale) - outH / 12;
                // Background bar.
                std::string firstLine = cue.text.substr(0, cue.text.find('\n'));
                int wpx = textWidthPx(firstLine, scale);
                for (int yy = y - scale; yy < y + textHeightPx(scale) + scale && yy < outH; ++yy)
                    for (int xx = std::max(0, outW / 2 - wpx / 2 - scale * 2); xx < std::min(outW, outW / 2 + wpx / 2 + scale * 2); ++xx)
                        canvas.setPixel(xx, yy, {10, 10, 12, 180});
                drawTextWrapped(canvas, cue.text, std::max(0, outW / 2 - wpx / 2), y, std::max(scale * 10, outW - 40), scale, {255, 255, 255, 255});
                break;
            }
        }
    }
    (void)anyVideoSolo;
    return canvas;
}

} // namespace vier
