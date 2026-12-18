// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"
#include "vier/render/effects.hpp"

#include <optional>
#include <string>

namespace vier {

struct TransformParams {
    double x = 0.0, y = 0.0;       // center offset, normalized to frame size
    double scale = 1.0;
    double rotationDeg = 0.0;
    double anchorX = 0.5, anchorY = 0.5;
    double cropL = 0.0, cropR = 0.0, cropT = 0.0, cropB = 0.0;
};

TransformParams clipTransform(const Clip& clip, Us localUs);

// Applies crop -> position/scale/rotation/anchor into a frame of (outW,outH).
// Transparent where the source does not cover.
Frame applyClipTransform(const Frame& source, const TransformParams& tp, int outW, int outH);

// Porter-Duff style blend of src over dst with a blend mode and opacity.
void blendFrame(Frame& dst, const Frame& src, BlendMode mode, double opacity);
void applyMask(Frame& frame, const Mask& mask, Us localUs);
std::array<double, 4> blendPixel(std::array<double, 4> dst, std::array<double, 4> src, BlendMode mode, double opacity);

// Transitions composite incoming over outgoing.
void applyTransition(Frame& base, const Frame& incoming, const std::string& type, double progress,
                     const std::map<std::string, double>& params);

class Compositor {
public:
    // Renders one timeline instant. Video tracks composite bottom-to-top
    // (tracks[] order). Hidden/muted-video-off tracks are skipped.
    // outW/outH <= 0 means sequence size.
    Frame render(const Project& project, const Sequence& sequence, Us timeUs,
                 const FrameProvider& provider, int outW = 0, int outH = 0) const;
private:
    Frame renderInternal(const Project& project, const Sequence& sequence, Us timeUs,
                         const FrameProvider& provider, int outW, int outH, int depth) const;
    Frame renderClipFrame(const Project& project, const Sequence& sequence, const Clip& clip, Us timeUs,
                          const FrameProvider& provider, int outW, int outH, int depth) const;
};

} // namespace vier
