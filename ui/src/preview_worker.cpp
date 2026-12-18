// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "vier/ui/preview_worker.hpp"

#include "vier/render/compositor.hpp"
#include "vier/render/gpu_compositor.hpp"

#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace vier {

PreviewWorker::PreviewWorker(IDecoder& decoder, FrameCache& cache, Deliver deliver)
    : decoder_(decoder), cache_(cache), deliver_(std::move(deliver)),
      thread_([this] { loop(); }) {}

PreviewWorker::~PreviewWorker() { stop(); }

std::uint64_t PreviewWorker::submit(Project project, std::string sequenceId, Us timeUs, int outW, int outH,
                                    bool useGpu, bool playing) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto job = std::make_unique<Job>();
    job->project = std::move(project);
    job->sequenceId = std::move(sequenceId);
    job->timeUs = timeUs;
    job->outW = outW;
    job->outH = outH;
    job->useGpu = useGpu;
    job->playing = playing;
    job->id = nextId_++;
    if (pending_) ++dropped_; // replaced before it started
    pending_ = std::move(job);
    cv_.notify_one();
    return nextId_ - 1;
}

void PreviewWorker::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        run_ = false;
        pending_.reset();
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

PreviewWorker::Stats PreviewWorker::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    Stats s;
    s.rendered = rendered_;
    s.dropped = dropped_;
    s.gpu = gpuOk_;
    s.gpuRenderer = gpuRenderer_;
    return s;
}

void PreviewWorker::loop() {
    std::unique_ptr<GpuCompositor> gpu;
    bool gpuTried = false;
    while (true) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return !run_ || pending_ != nullptr; });
            if (!run_) return;
            job = std::move(*pending_);
            pending_.reset();
        }
        Sequence* seq = job.project.findSequence(job.sequenceId);
        if (!seq) continue;
        if (job.useGpu && !gpuTried) {
            gpuTried = true;
            gpu = std::make_unique<GpuCompositor>();
            std::string err;
            if (!gpu->initialize(&err)) {
                gpu.reset();
            } else {
                std::lock_guard<std::mutex> lock(mutex_);
                gpuOk_ = true;
                gpuRenderer_ = gpu->info().renderer;
            }
        }
        AssetResolver resolver(job.project, decoder_, &cache_, ProxyPolicy::Auto);
        resolver.setPlaybackActive(job.playing);
        FrameProvider provider = makeFrameProvider(resolver);
        Frame frame;
        if (gpu) frame = gpu->render(job.project, *seq, job.timeUs, provider, job.outW, job.outH);
        else frame = Compositor().render(job.project, *seq, job.timeUs, provider, job.outW, job.outH);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++rendered_;
        }
        if (deliver_) deliver_(job.id, std::move(frame));
    }
}

} // namespace vier
