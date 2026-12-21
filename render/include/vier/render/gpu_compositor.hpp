// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// Phase 13 additions (pipelined submit/collect, pooled resources): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"
#include "vier/render/color.hpp"
#include "vier/render/compositor.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vier {

// One compositing layer for GpuCompositor::composite. The frame is RGBA8 at
// source resolution; the GPU applies transform, mask, grade, ported effects
// and blend mode.
struct GpuLayer {
    Frame frame;
    TransformParams transform;
    Mask mask;
    Us localUs = 0; // evaluates mask keyframes
    BlendMode blend = BlendMode::Normal;
    double opacity = 1.0;
    bool hasGrade = false;
    ColorGrade grade;
    std::vector<EffectInstance> effects; // ported subset runs on GPU
};

struct GpuInfo {
    bool available = false;
    std::string renderer;
    std::string version;
    std::string error;
};

// OpenGL 4.5 compositor behind the same render contract as the CPU
// Compositor (which stays the reference implementation and fallback).
// Creates a hidden offscreen 4.5 core context (WGL on Windows, EGL on Linux);
// renders to FBOs and reads the result back as a Frame, so callers do not
// need their own GL context. All GL work happens on the calling thread.
class GpuCompositor {
public:
    GpuCompositor();
    ~GpuCompositor();
    GpuCompositor(const GpuCompositor&) = delete;
    GpuCompositor& operator=(const GpuCompositor&) = delete;

    bool initialize(std::string* error = nullptr);
    bool available() const;
    GpuInfo info() const;

    // Layer-level primitive (also the golden-image test surface): composites
    // layers bottom-to-top with GPU transform, mask, color grade, the ported
    // effects and all 15 blend modes.
    Frame composite(const std::vector<GpuLayer>& layers, int outW, int outH);

    // Transition primitive: mixes incoming over base exactly like
    // applyTransition() (cut/dissolve/wipe/slide/zoom/dip).
    Frame transition(const Frame& base, const Frame& incoming, const std::string& type,
                     double progress, const std::map<std::string, double>& params);

    // Same contract as Compositor::render. Uses the GPU layer pipeline;
    // falls back to the CPU compositor for unsupported constructs (nested
    // sequences, transitions, subtitle burn-in, unported effects) and when
    // GL is unavailable.
    Frame render(const Project& project, const Sequence& sequence, Us timeUs,
                 const FrameProvider& provider, int outW = 0, int outH = 0);

    // Pipelined rendering for export: composites into the persistent FBO
    // pool and starts an asynchronous GPU->CPU readback through a
    // triple-buffered pixel buffer object ring. Frames are returned strictly
    // in submission order by collectPipelined() (CPU-fallback frames are
    // queued as ready frames and returned in the same order). Call
    // beginPipelined() before a stream, collect after each submit, and
    // endPipelined() after the last collect.
    void beginPipelined();
    void submitPipelined(const Project& project, const Sequence& sequence, Us timeUs,
                         const FrameProvider& provider, int outW, int outH);
    void submitLayersPipelined(const std::vector<GpuLayer>& layers, int outW, int outH);
    bool collectPipelined(Frame& out); // true when `out` was filled
    int pendingPipelined() const;
    void endPipelined();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// GLSL sources, exposed so tests can validate them with glslangValidator
// without needing a GL context.
const char* gpuVertexShaderSource();
const char* gpuLayerShaderSource();
const char* gpuPostShaderSource();
const char* gpuBlendShaderSource();
const char* gpuTransitionShaderSource();

} // namespace vier
