// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/media/frame_cache.hpp"

#include <algorithm>

namespace vier {

std::string FrameCache::makeKey(const std::string& assetId, Us sourceUs, int widthHint, int heightHint) {
    return assetId + "@" + std::to_string(static_cast<std::int64_t>(sourceUs)) + "#" +
           std::to_string(widthHint) + "x" + std::to_string(heightHint);
}

std::optional<Frame> FrameCache::get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) { ++misses_; return std::nullopt; }
    ++hits_;
    // Move to front (most recently used).
    lru_.splice(lru_.begin(), lru_, it->second);
    return it->second->frame;
}

void FrameCache::put(const std::string& key, Frame frame) {
    std::size_t bytes = frame.byteSize();
    std::lock_guard<std::mutex> lock(mutex_);
    auto existing = index_.find(key);
    if (existing != index_.end()) {
        bytes_ -= existing->second->bytes;
        lru_.erase(existing->second);
        index_.erase(existing);
    }
    if (capacity_ > 0 && bytes > capacity_) return; // single frame larger than cache: don't store
    Entry e;
    e.key = key;
    e.bytes = bytes;
    e.frame = std::move(frame);
    lru_.push_front(std::move(e));
    index_[key] = lru_.begin();
    bytes_ += bytes;
    while (capacity_ > 0 && bytes_ > capacity_ && !lru_.empty()) {
        Entry& back = lru_.back();
        index_.erase(back.key);
        bytes_ -= back.bytes;
        lru_.pop_back();
        ++evictions_;
    }
}

void FrameCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    lru_.clear();
    index_.clear();
    bytes_ = 0;
}

void FrameCache::setCapacityBytes(std::size_t bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    capacity_ = bytes;
    while (capacity_ > 0 && bytes_ > capacity_ && !lru_.empty()) {
        Entry& back = lru_.back();
        index_.erase(back.key);
        bytes_ -= back.bytes;
        lru_.pop_back();
        ++evictions_;
    }
}

FrameCache::Stats FrameCache::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    Stats s;
    s.hits = hits_; s.misses = misses_; s.evictions = evictions_;
    s.entries = index_.size();
    s.bytes = bytes_;
    return s;
}

} // namespace vier
