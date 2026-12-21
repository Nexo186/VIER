// Generated with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
#include "render_backend.hpp"

#include "vier/core/logger.hpp"

#include <algorithm>

namespace vier {

bool projectForcesCpuExport(const Project& project) {
    auto it = project.preferences.find("export_force_cpu");
    if (it == project.preferences.end()) return false;
    std::string v = it->second;
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return v == "1" || v == "true" || v == "on" || v == "yes";
}

ExportRenderer::ExportRenderer(const Project& project, bool forceCpu) : project_(project) {
    if (forceCpu || projectForcesCpuExport(project)) {
        backendName_ = forceCpu ? "cpu (forced by export options)" : "cpu (forced by project preference export_force_cpu)";
        VIER_LOG_INFO("export", "Compositor: " + backendName_);
        return;
    }
    auto gpu = std::make_unique<GpuCompositor>();
    std::string err;
    if (gpu->initialize(&err) && gpu->available()) {
        backendName_ = "gpu (" + gpu->info().renderer + ", " + gpu->info().version + ")";
        gpu_ = std::move(gpu);
        VIER_LOG_INFO("export", "Compositor: " + backendName_);
    } else {
        backendName_ = "cpu (GPU compositor unavailable: " + (err.empty() ? "GL init failed" : err) + ")";
        VIER_LOG_WARN("export", "Compositor: " + backendName_ + " - falling back to CPU");
    }
}

Frame ExportRenderer::render(const Sequence& sequence, Us timeUs, const FrameProvider& provider, int w, int h) {
    if (gpu_) return gpu_->render(project_, sequence, timeUs, provider, w, h);
    return cpu_.render(project_, sequence, timeUs, provider, w, h);
}

void ExportRenderer::beginPipelined() {
    cpuQueue_.clear();
    if (gpu_) gpu_->beginPipelined();
}

void ExportRenderer::submitPipelined(const Sequence& sequence, Us timeUs, const FrameProvider& provider, int w, int h) {
    if (gpu_) {
        gpu_->submitPipelined(project_, sequence, timeUs, provider, w, h);
        return;
    }
    cpuQueue_.push_back(cpu_.render(project_, sequence, timeUs, provider, w, h));
}

bool ExportRenderer::collectPipelined(Frame& out) {
    if (gpu_) return gpu_->collectPipelined(out);
    if (cpuQueue_.empty()) return false;
    out = std::move(cpuQueue_.front());
    cpuQueue_.pop_front();
    return true;
}

int ExportRenderer::pendingPipelined() const {
    if (gpu_) return gpu_->pendingPipelined();
    return static_cast<int>(cpuQueue_.size());
}

void ExportRenderer::endPipelined() {
    if (gpu_) gpu_->endPipelined();
    cpuQueue_.clear();
}

} // namespace vier
