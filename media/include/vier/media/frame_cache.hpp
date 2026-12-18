// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <cstdint>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace vier {

// Thread-safe LRU frame cache keyed by (asset, source-time-bucket, size).
// The UI/playback thread reads while decoder workers fill it; the mutex is
// held only for map operations, never during decode.
class FrameCache {
public:
    struct Stats { std::size_t hits = 0, misses = 0, evictions = 0, entries = 0; std::size_t bytes = 0; };

    explicit FrameCache(std::size_t capacityBytes = 256ull * 1024 * 1024) : capacity_(capacityBytes) {}

    static std::string makeKey(const std::string& assetId, Us sourceUs, int widthHint, int heightHint);
    std::optional<Frame> get(const std::string& key);
    void put(const std::string& key, Frame frame);
    void clear();
    void setCapacityBytes(std::size_t bytes);
    Stats stats() const;
private:
    struct Entry { std::string key; Frame frame; std::size_t bytes = 0; };
    mutable std::mutex mutex_;
    std::list<Entry> lru_; // front = most recently used
    std::unordered_map<std::string, std::list<Entry>::iterator> index_;
    std::size_t capacity_ = 0;
    std::size_t bytes_ = 0;
    mutable std::size_t hits_ = 0, misses_ = 0, evictions_ = 0;
};

} // namespace vier
