// Generated with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
// Internal export renderer: routes export through the same GpuCompositor as
// the preview, with automatic CPU fallback when GL initialization fails or
// the project preference / job option forces CPU. Exposes a pipelined
// submit/collect interface backed by the GPU compositor's triple-buffered
// PBO readback.
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"
#include "vier/render/compositor.hpp"
#include "vier/render/gpu_compositor.hpp"

#include <deque>
#include <memory>
#include <string>

namespace vier {

class ExportRenderer {
public:
    ExportRenderer(const Project& project, bool forceCpu);
    bool gpuActive() const { return gpu_ != nullptr; }
    // "gpu (<renderer>)" or "cpu (<reason>)"
    const std::string& backendName() const { return backendName_; }

    // Synchronous render (software frame/AVI paths, single-frame export).
    Frame render(const Sequence& sequence, Us timeUs, const FrameProvider& provider, int w, int h);

    // Pipelined render (FFmpeg export): in GPU mode the readback runs
    // asynchronously through the PBO ring; in CPU mode frames are produced
    // immediately and queued.
    void beginPipelined();
    void submitPipelined(const Sequence& sequence, Us timeUs, const FrameProvider& provider, int w, int h);
    bool collectPipelined(Frame& out);
    int pendingPipelined() const;
    void endPipelined();

private:
    const Project& project_;
    std::unique_ptr<GpuCompositor> gpu_;
    Compositor cpu_;
    std::string backendName_;
    std::deque<Frame> cpuQueue_; // CPU-mode pipelined frames
};

// True when the project preference "export_force_cpu" asks for the CPU path.
bool projectForcesCpuExport(const Project& project);

} // namespace vier
