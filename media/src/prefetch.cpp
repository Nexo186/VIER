// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "vier/media/prefetch.hpp"

#include <utility>

namespace vier {

PrefetchRing::PrefetchRing(IDecoder& decoder, FrameCache& cache, std::size_t capacity, unsigned threads)
    : decoder_(decoder), cache_(cache), pool_(threads == 0 ? 2u : threads),
      capacity_(capacity == 0 ? 1 : capacity) {}

PrefetchRing::~PrefetchRing() {
    {
        std::unique_lock<std::mutex> lock(mutex_);
        stopping_ = true;
        for (auto& req : queue_) req.cancelled->store(true);
        queue_.clear();
        inFlight_.clear();
        // Submitted tasks (running or still queued inside the pool) hold a
        // reference to this ring; wait for every one of them to finish.
        idleCv_.wait(lock, [this] { return submitted_ == 0; });
    }
    pool_.shutdown();
}

bool PrefetchRing::prefetch(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) {
    const std::string key = FrameCache::makeKey(asset.id, sourceUs, widthHint, heightHint);
    if (cache_.get(key)) return false; // already decoded
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_ || inFlight_.count(key)) return false; // dedupe
    while (queue_.size() >= capacity_ && !queue_.empty()) {
        Request& oldest = queue_.front();
        oldest.cancelled->store(true);
        inFlight_.erase(FrameCache::makeKey(oldest.asset.id, oldest.sourceUs, oldest.widthHint, oldest.heightHint));
        queue_.pop_front();
    }
    if (queue_.size() >= capacity_) return false;

    Request req;
    req.asset = asset;
    req.sourceUs = sourceUs;
    req.widthHint = widthHint;
    req.heightHint = heightHint;
    req.generation = generation_;
    req.key = key;
    req.cancelled = std::make_shared<std::atomic<bool>>(false);
    inFlight_.insert(key);
    queue_.push_back(req);
    ++submitted_;

    pool_.submit([this, key, req] {
        if (!req.cancelled->load()) {
            auto frame = decoder_.decodeFrame(req.asset, req.sourceUs, req.widthHint, req.heightHint);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (req.cancelled->load() || req.generation != generation_) {
                    ++dropped_;
                } else if (frame) {
                    cache_.put(key, std::move(*frame));
                    ++completed_;
                }
            }
        } else {
            std::lock_guard<std::mutex> lock(mutex_);
            ++dropped_;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = queue_.begin(); it != queue_.end(); ++it)
            if (it->key == key) { queue_.erase(it); break; }
        --submitted_;
        if (submitted_ == 0) idleCv_.notify_all();
    });
    return true;
}

std::size_t PrefetchRing::prefetchRange(const MediaAsset& asset, Us startUs, Us endUs, Us stepUs,
                                       int widthHint, int heightHint) {
    if (stepUs <= 0 || endUs <= startUs) return 0;
    std::size_t queued = 0;
    for (Us t = startUs; t < endUs; t += stepUs)
        if (prefetch(asset, t, widthHint, heightHint)) ++queued;
    return queued;
}

void PrefetchRing::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    ++generation_;
    for (auto& req : queue_) req.cancelled->store(true);
    queue_.clear();
    inFlight_.clear();
}

std::size_t PrefetchRing::pending() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}
std::size_t PrefetchRing::completed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return completed_;
}
std::size_t PrefetchRing::dropped() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
}

} // namespace vier
