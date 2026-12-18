// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/export/presets.hpp"
#include "vier/media/media.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace vier {

struct ExportJob {
    std::string id;
    std::string name;
    std::string outputPath;
    std::string presetId;
    std::string sequenceId; // empty = active sequence
    std::optional<Us> rangeStartUs;
    std::optional<Us> rangeEndUs;
};

struct ExportResult {
    bool success = false;
    std::string outputPath;
    std::string error;
    std::string warning;
    int framesWritten = 0;
    Us renderedDurationUs = 0;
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
                              const ExportProgressFn& progress);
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
    bool cancel(const std::string& jobId);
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
