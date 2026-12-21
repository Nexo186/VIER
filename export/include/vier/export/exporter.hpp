// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 additions (optional GPU compositor, hardware encoder selection,
// cooperative cancel/pause): Generated with DeepSeek V4.1 Flash 1214 Free;
// reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/export/presets.hpp"
#include "vier/media/media.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace vier {

// Cooperative cancel/pause handle shared between an export job and the code
// running it. Every pipeline stage and queue waits on this control's
// condition variable, so cancel/pause wake all stages promptly and cannot
// deadlock.
struct ExportControl {
    std::atomic<bool> cancelled{false};
    std::atomic<bool> paused{false};
    std::atomic<bool> aborted{false}; // set when a stage reports an error
    mutable std::mutex mutex;
    std::condition_variable cv;

    ExportControl() = default;
    ExportControl(const ExportControl&) = delete;
    ExportControl& operator=(const ExportControl&) = delete;

    void requestCancel();
    void setPaused(bool p);
    void abort();
    bool isCancelled() const { return cancelled.load(); }
    bool isPaused() const { return paused.load(); }
    bool isAborted() const { return aborted.load(); }
    bool stopping() const { return cancelled.load() || aborted.load(); }
    // Blocks (with `lk` held on `mutex`) while paused; returns false once
    // cancelled/aborted. Used by pipeline stages and bounded queues.
    bool gate(std::unique_lock<std::mutex>& lk);
    void setError(const std::string& msg); // records the first error and aborts
    // Clears the abort/error state left by a failed encoder attempt so the
    // exporter can retry with the next encoder. Never clears cancel/pause.
    void resetErrorForRetry();
    std::string error() const;
    bool hasError() const;

private:
    std::string error_;
    bool hasError_ = false;
};

struct ExportJob {
    std::string id;
    std::string name;
    std::string outputPath;
    std::string presetId;
    std::string sequenceId; // empty = active sequence
    std::optional<Us> rangeStartUs;
    std::optional<Us> rangeEndUs;

    // ---- Phase 13 export options ----
    // Bypass the GPU compositor for this job (the project preference
    // "export_force_cpu" = 1 does the same). The CPU compositor is always the
    // fallback when GL initialization fails.
    bool forceCpuCompositor = false;
    // Video encoder selection: "auto" (best available hardware, else
    // software), "software", or a specific FFmpeg encoder name such as
    // "h264_nvenc"/"hevc_qsv". Ignored by codecs that have no hardware path.
    std::string encoder = "auto";
    // Rate control: "auto", "vbr" (target bitrate), "cbr" (constant bitrate)
    // or "cq" (constant quality / CRF). Mapped per encoder family.
    std::string rateControl = "auto";
    int bitrateKbps = 0; // 0 = preset bitrate (or encoder default)
    int quality = -1;    // 0..51, lower is better (-1 = encoder default 23)
    // Optional cancel/pause handle; ExportQueue installs one automatically.
    std::shared_ptr<ExportControl> control;
};

struct ExportResult {
    bool success = false;
    bool cancelled = false;
    std::string outputPath;
    std::string error;
    std::string warning;
    int framesWritten = 0;
    Us renderedDurationUs = 0;
    std::string encoderUsed;     // FFmpeg video encoder that produced the file
    std::string compositorUsed;  // "gpu" or "cpu" (+ fallback reason)
};

using ExportProgressFn = std::function<void(double progress01)>; // 0..1

class ExportService {
public:
    ExportResult exportSequence(const Project& project, const ExportJob& job,
                                const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                                const ExportProgressFn& progress = {}) const;
    // Single-frame export (PNG via Qt/FFmpeg when available, PPM otherwise by extension).
    ExportResult exportFrame(const Project& project, const std::string& sequenceId, Us timeUs,
                             const std::string& outputPath, const FrameProvider& frameProvider) const;
};

#ifdef VIER_HAS_FFMPEG
ExportResult exportWithFfmpeg(const Project& project, const Sequence& sequence, const ExportPreset& preset,
                              Us startUs, Us endUs, const std::string& outputPath,
                              const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                              const ExportProgressFn& progress, const ExportJob& job);
#endif

enum class ExportJobState { Queued, Running, Done, Failed, Cancelled };

struct QueuedJob {
    ExportJob job;
    ExportJobState state = ExportJobState::Queued;
    double progress = 0.0;
    ExportResult result;
};

// Background render queue: jobs run sequentially on a worker thread so the
// UI never blocks. Provider callbacks must outlive the job (the GUI owns the
// resolver for the application lifetime).
class ExportQueue {
public:
    // The factory receives the queue's project copy: create an AssetResolver
    // bound to it (it must outlive the call, i.e. live in the caller's state
    // keyed by that project, or be created per-job and kept alive by the
    // factory's captured state).
    using ProviderFactory = std::function<void(const Project&, FrameProvider&, AudioProvider&)>;
    ExportQueue() = default;
    ~ExportQueue() { shutdown(); }
    ExportQueue(const ExportQueue&) = delete;
    ExportQueue& operator=(const ExportQueue&) = delete;

    void start(Project project, ProviderFactory factory);
    void submit(ExportJob job);
    // Cancels a queued job or asks the running job to stop (cooperatively).
    bool cancel(const std::string& jobId);
    // Pauses or resumes the running job.
    bool pause(const std::string& jobId, bool paused);
    std::vector<QueuedJob> jobs() const;
    void shutdown();
    bool running() const { return worker_.joinable(); }
private:
    void workerLoop();
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<QueuedJob> pending_;
    std::vector<QueuedJob> finished_;
    bool stopping_ = false;
    std::thread worker_;
    Project project_;
    ProviderFactory factory_;
};

} // namespace vier
