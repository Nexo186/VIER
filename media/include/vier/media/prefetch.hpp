// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame_cache.hpp"
#include "vier/media/media.hpp"
#include "vier/media/thread_pool.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace vier {

// Decodes frames ahead of the playhead on a small worker pool and fills the
// FrameCache, so playback/scrubbing reads cached frames instead of blocking
// on a decoder. The ring is bounded: when more than capacity() requests are
// outstanding the oldest still-queued request is dropped. Requests already
// running are not cancelled mid-decode; their results are discarded when the
// generation changed (clear/seek). All methods are thread-safe.
class PrefetchRing {
public:
    PrefetchRing(IDecoder& decoder, FrameCache& cache, std::size_t capacity = 12,
                 unsigned threads = 2);
    ~PrefetchRing();
    PrefetchRing(const PrefetchRing&) = delete;
    PrefetchRing& operator=(const PrefetchRing&) = delete;

    // Schedules a decode unless the frame is cached or already in flight.
    // Returns true when a new request was queued.
    bool prefetch(const MediaAsset& asset, Us sourceUs, int widthHint = 0, int heightHint = 0);
    // Schedules frames covering [startUs,endUs) at stepUs (typically one
    // frame duration). Returns the number queued.
    std::size_t prefetchRange(const MediaAsset& asset, Us startUs, Us endUs, Us stepUs,
                             int widthHint = 0, int heightHint = 0);
    // Drops queued work and discards results from older generations.
    void clear();

    std::size_t pending() const;   // requests still queued/running
    std::size_t completed() const; // results stored in the cache
    std::size_t dropped() const;   // stale/cancelled results discarded
    std::size_t capacity() const { return capacity_; }

private:
    struct Request {
        MediaAsset asset;
        Us sourceUs = 0;
        int widthHint = 0;
        int heightHint = 0;
        std::uint64_t generation = 0;
        std::string key;
        std::shared_ptr<std::atomic<bool>> cancelled;
    };

    IDecoder& decoder_;
    FrameCache& cache_;
    ThreadPool pool_;
    const std::size_t capacity_;

    mutable std::mutex mutex_;
    std::condition_variable idleCv_;
    std::deque<Request> queue_;
    std::set<std::string> inFlight_;
    std::uint64_t generation_ = 0;
    std::size_t submitted_ = 0;
    std::size_t completed_ = 0;
    std::size_t dropped_ = 0;
    bool stopping_ = false;
};

} // namespace vier
