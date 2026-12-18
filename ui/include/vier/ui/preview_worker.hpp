// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"
#include "vier/media/frame_cache.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace vier {

// Renders preview frames off the UI thread. The worker owns its own GPU
// compositor (an OpenGL context is thread-bound) and a snapshot of the
// project for each job, so the UI can keep editing while a frame renders.
// deliver() runs on the worker thread; callers marshal to their own thread.
class PreviewWorker {
public:
    using Deliver = std::function<void(std::uint64_t jobId, Frame frame)>;

    PreviewWorker(IDecoder& decoder, FrameCache& cache, Deliver deliver);
    ~PreviewWorker();
    PreviewWorker(const PreviewWorker&) = delete;
    PreviewWorker& operator=(const PreviewWorker&) = delete;

    // Queues a render; older not-yet-started jobs are replaced (latest wins).
    // Returns the job id passed to deliver().
    std::uint64_t submit(Project project, std::string sequenceId, Us timeUs, int outW, int outH,
                        bool useGpu, bool playing);
    void stop();

    struct Stats { std::uint64_t rendered = 0, dropped = 0; bool gpu = false; std::string gpuRenderer; };
    Stats stats() const;

private:
    void loop();
    struct Job {
        Project project;
        std::string sequenceId;
        Us timeUs = 0;
        int outW = 0, outH = 0;
        bool useGpu = false;
        bool playing = false;
        std::uint64_t id = 0;
    };
    IDecoder& decoder_;
    FrameCache& cache_;
    Deliver deliver_;
    std::thread thread_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::unique_ptr<Job> pending_;
    std::uint64_t nextId_ = 1;
    std::uint64_t rendered_ = 0;
    std::uint64_t dropped_ = 0;
    bool run_ = true;
    bool gpuOk_ = false;
    std::string gpuRenderer_;
};

} // namespace vier
