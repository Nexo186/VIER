// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 additions (ExportControl::resetErrorForRetry, ExportQueue::shutdown cancel of paused jobs): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
#include "vier/export/exporter.hpp"

#include "vier/audio/mixer.hpp"
#include "vier/export/avi_writer.hpp"
#include "vier/media/wav.hpp"
#include "vier/render/compositor.hpp"
#include "vier/core/logger.hpp"

#include "render_backend.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace vier {

// ---------------------------------------------------------------- ExportControl
void ExportControl::requestCancel() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        cancelled.store(true);
    }
    cv.notify_all();
}

void ExportControl::setPaused(bool p) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        paused.store(p);
    }
    cv.notify_all();
}

void ExportControl::abort() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        aborted.store(true);
    }
    cv.notify_all();
}

bool ExportControl::gate(std::unique_lock<std::mutex>& lk) {
    cv.wait(lk, [this] { return !paused.load() || cancelled.load() || aborted.load(); });
    return !cancelled.load() && !aborted.load();
}

void ExportControl::setError(const std::string& msg) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!hasError_) {
            error_ = msg;
            hasError_ = true;
        }
        aborted.store(true);
    }
    cv.notify_all();
}

void ExportControl::resetErrorForRetry() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (cancelled.load()) return;
        aborted.store(false);
        hasError_ = false;
        error_.clear();
    }
    cv.notify_all();
}

std::string ExportControl::error() const {
    std::lock_guard<std::mutex> lock(mutex);
    return error_;
}

bool ExportControl::hasError() const {
    std::lock_guard<std::mutex> lock(mutex);
    return hasError_;
}
namespace {

std::optional<Us> rangeStart(const ExportJob& job, const Sequence& seq) {
    if (job.rangeStartUs) return job.rangeStartUs;
    if (seq.inPoint) return seq.inPoint;
    return Us{0};
}
std::optional<Us> rangeEnd(const ExportJob& job, const Sequence& seq) {
    if (job.rangeEndUs) return job.rangeEndUs;
    if (seq.outPoint) return seq.outPoint;
    return seq.durationUs();
}

void ensureParentDir(const std::string& path) {
    std::error_code ec;
    fs::path p(path);
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
}

} // namespace

ExportResult ExportService::exportSequence(const Project& project, const ExportJob& job,
                                           const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                                           const ExportProgressFn& progress) const {
    ExportResult result;
    result.outputPath = job.outputPath;
    const Sequence* seq = job.sequenceId.empty() ? project.activeSequence() : project.findSequence(job.sequenceId);
    if (!seq) { result.error = "sequence not found: " + job.sequenceId; return result; }
    auto preset = presetById(job.presetId);
    if (!preset) { result.error = "unknown export preset: " + job.presetId; return result; }

    Us startUs = *rangeStart(job, *seq);
    Us endUs = *rangeEnd(job, *seq);
    if (endUs <= startUs) endUs = seq->durationUs();
    if (endUs <= startUs) { result.error = "empty export range"; return result; }
    result.renderedDurationUs = endUs - startUs;

    // Export goes through the same GPU compositor as the preview (with
    // automatic CPU fallback when GL init fails or the job/project forces CPU).
    ExportRenderer renderer(project, job.forceCpuCompositor);
    result.compositorUsed = renderer.backendName();

    if (preset->container == "wav") {
        MixSettings ms;
        ms.sampleRate = 48000;
        ms.channels = 2;
        Mixer mixer;
        AudioBuffer mix = mixer.renderRange(project, *seq, startUs, endUs, audioProvider, ms);
        ensureParentDir(job.outputPath);
        if (!writeWav(job.outputPath, mix)) { result.error = "failed to write WAV: " + job.outputPath; return result; }
        result.success = true;
        result.framesWritten = mix.frameCount();
        if (progress) progress(1.0);
        return result;
    }

    if (preset->container == "frames") {
        std::error_code ec;
        fs::create_directories(job.outputPath, ec);
        Rational fps = preset->fps.valid() ? preset->fps : seq->fps;
        int outW = preset->width > 0 ? preset->width : seq->width;
        int outH = preset->height > 0 ? preset->height : seq->height;
        Us frameDur = framesToUs(1, fps);
        int total = static_cast<int>((endUs - startUs) / std::max<Us>(1, frameDur));
        int written = 0;
        for (int i = 0; i < total; ++i) {
            Us t = startUs + frameDur * i;
            Frame f = renderer.render(*seq, t, frameProvider, outW, outH);
            char name[64];
            std::snprintf(name, sizeof(name), "/frame_%05d.ppm", i + 1);
            if (!writePpm(f, job.outputPath + name)) break;
            ++written;
            if (progress && total > 0) progress(static_cast<double>(i + 1) / total);
        }
        result.framesWritten = written;
        result.success = written > 0;
        if (!result.success) result.error = "failed to write frame sequence";
        return result;
    }

    if (presetRequiresFfmpeg(*preset)) {
#ifdef VIER_HAS_FFMPEG
        ExportResult r = exportWithFfmpeg(project, *seq, *preset, startUs, endUs, job.outputPath,
                                          frameProvider, audioProvider, progress, job);
        r.compositorUsed = result.compositorUsed;
        r.renderedDurationUs = result.renderedDurationUs;
        return r;
#else
        result.error = "preset '" + preset->id + "' requires FFmpeg (libavformat/libavcodec), which was not found at build time. "
                       "Install FFmpeg (pacman mingw-w64-ucrt-x86_64-ffmpeg, vcpkg install ffmpeg, or apt libavcodec-dev) and rebuild, "
                       "or use the WAV/AVI/frame-sequence presets.";
        return result;
#endif
    }

    if (preset->container == "avi") {
        Rational fps = preset->fps.valid() ? preset->fps : seq->fps;
        int outW = preset->width > 0 ? preset->width : seq->width;
        int outH = preset->height > 0 ? preset->height : seq->height;
        // GIF preset has height 0 (preserve aspect); AVI path unaffected.
        ensureParentDir(job.outputPath);
        AviWriter writer;
        if (!writer.open(job.outputPath, outW, outH, fps, 48000, 2)) {
            result.error = "failed to open AVI: " + job.outputPath;
            return result;
        }
        MixSettings ms;
        ms.sampleRate = 48000;
        ms.channels = 2;
        Mixer mixer;
        AudioBuffer mix = mixer.renderRange(project, *seq, startUs, endUs, audioProvider, ms);
        Us frameDur = framesToUs(1, fps);
        int total = static_cast<int>((endUs - startUs) / std::max<Us>(1, frameDur));
        int audioCursorFrame = 0;
        int written = 0;
        for (int i = 0; i < total; ++i) {
            Us t = startUs + frameDur * i;
            Frame f = renderer.render(*seq, t, frameProvider, outW, outH);
            if (!writer.writeVideoFrame(f)) break;
            ++written;
            // Interleave this frame's audio slice.
            int sliceFrames = static_cast<int>(usToSeconds(frameDur) * 48000 + 0.5);
            AudioBuffer slice;
            slice.sampleRate = 48000;
            slice.channels = 2;
            slice.samples.reserve(static_cast<std::size_t>(sliceFrames) * 2);
            for (int k = 0; k < sliceFrames; ++k) {
                int idx = audioCursorFrame + k;
                slice.samples.push_back(mix.at(idx, 0));
                slice.samples.push_back(mix.at(idx, 1));
            }
            audioCursorFrame += sliceFrames;
            writer.writeAudioChunk(slice);
            if (progress && total > 0) progress(static_cast<double>(i + 1) / total);
        }
        if (!writer.finalize()) { result.error = "failed to finalize AVI"; return result; }
        result.framesWritten = written;
        result.success = written > 0;
        if (!result.success) result.error = "no frames rendered";
        return result;
    }

    result.error = "unsupported export container: " + preset->container;
    return result;
}

ExportResult ExportService::exportFrame(const Project& project, const std::string& sequenceId, Us timeUs,
                                        const std::string& outputPath, const FrameProvider& frameProvider) const {
    ExportResult result;
    result.outputPath = outputPath;
    const Sequence* seq = sequenceId.empty() ? project.activeSequence() : project.findSequence(sequenceId);
    if (!seq) { result.error = "sequence not found"; return result; }
    ExportRenderer renderer(project, false);
    result.compositorUsed = renderer.backendName();
    Frame f = renderer.render(*seq, timeUs, frameProvider, seq->width, seq->height);
    ensureParentDir(outputPath);
    bool isPng = outputPath.size() >= 4 && outputPath.compare(outputPath.size() - 4, 4, ".png") == 0;
    bool written = isPng ? writePng(f, outputPath) : writePpm(f, outputPath);
    if (!written) { result.error = "failed to write frame: " + outputPath; return result; }
    result.success = true;
    result.framesWritten = 1;
    return result;
}

// ---------------------------------------------------------------- ExportQueue
void ExportQueue::start(Project project, ProviderFactory factory) {
    project_ = std::move(project);
    factory_ = std::move(factory);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = false;
    }
    if (worker_.joinable()) worker_.join();
    worker_ = std::thread([this] { workerLoop(); });
}

void ExportQueue::submit(ExportJob job) {
    if (!job.control) job.control = std::make_shared<ExportControl>();
    QueuedJob q;
    q.job = std::move(job);
    q.state = ExportJobState::Queued;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.push(std::move(q));
    }
    cv_.notify_one();
}

bool ExportQueue::cancel(const std::string& jobId) {
    std::shared_ptr<ExportControl> running;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<QueuedJob> kept;
        while (!pending_.empty()) {
            QueuedJob q = std::move(const_cast<QueuedJob&>(pending_.front()));
            pending_.pop();
            if (q.job.id == jobId && !found) {
                q.state = ExportJobState::Cancelled;
                finished_.push_back(std::move(q));
                found = true;
            } else {
                kept.push(std::move(q));
            }
        }
        pending_ = std::move(kept);
        // A running job is cancelled cooperatively through its control block.
        for (auto& q : finished_) {
            if (q.job.id == jobId && q.state == ExportJobState::Running && q.job.control) {
                running = q.job.control;
                found = true;
            }
        }
    }
    if (running) running->requestCancel();
    return found;
}

bool ExportQueue::pause(const std::string& jobId, bool paused) {
    std::shared_ptr<ExportControl> running;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& q : finished_) {
            if (q.job.id == jobId && q.state == ExportJobState::Running && q.job.control) {
                running = q.job.control;
                break;
            }
        }
    }
    if (!running) return false;
    running->setPaused(paused);
    return true;
}

std::vector<QueuedJob> ExportQueue::jobs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<QueuedJob> out = finished_;
    std::queue<QueuedJob> copy = pending_;
    while (!copy.empty()) { out.push_back(copy.front()); copy.pop(); }
    return out;
}

void ExportQueue::shutdown() {
    std::vector<std::shared_ptr<ExportControl>> running;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        // Cancel a running job so a paused pipeline cannot block the join.
        for (const auto& q : finished_)
            if (q.state == ExportJobState::Running && q.job.control) running.push_back(q.job.control);
    }
    for (auto& c : running) c->requestCancel();
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void ExportQueue::workerLoop() {
    while (true) {
        QueuedJob current;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stopping_ || !pending_.empty(); });
            if (stopping_ && pending_.empty()) return;
            if (pending_.empty()) continue;
            current = std::move(const_cast<QueuedJob&>(pending_.front()));
            pending_.pop();
            current.state = ExportJobState::Running;
            finished_.push_back(current);
            current = finished_.back();
        }
        FrameProvider fp;
        AudioProvider ap;
        if (factory_) factory_(project_, fp, ap);
        ExportService service;
        auto progress = [this, id = current.job.id](double p) {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& q : finished_) if (q.job.id == id) q.progress = p;
        };
        ExportResult res = service.exportSequence(project_, current.job, fp, ap, progress);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& q : finished_) {
                if (q.job.id == current.job.id) {
                    q.result = res;
                    q.progress = res.success ? 1.0 : q.progress;
                    q.state = res.cancelled ? ExportJobState::Cancelled
                                            : (res.success ? ExportJobState::Done : ExportJobState::Failed);
                }
            }
        }
    }
}

} // namespace vier
