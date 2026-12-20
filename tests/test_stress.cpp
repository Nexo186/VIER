// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// Randomized threading stress: frame cache, prefetch ring and thread pool.
#include "harness.hpp"

#include "vier/media/frame_cache.hpp"
#include "vier/media/prefetch.hpp"
#include "vier/media/thread_pool.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace vier;

namespace {
struct Rng {
    std::uint32_t state;
    explicit Rng(std::uint32_t seed) : state(seed ? seed : 1u) {}
    std::uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    int range(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<std::uint32_t>(n)); }
    void jitterMicros(int maxUs) {
        if (maxUs > 0) std::this_thread::sleep_for(std::chrono::microseconds(range(maxUs)));
    }
};

struct JitterDecoder : IDecoder {
    std::atomic<int> decodes{0};
    bool supports(const MediaAsset&) const override { return true; }
    std::optional<Frame> decodeFrame(const MediaAsset&, Us sourceUs, int w, int h) override {
        ++decodes;
        std::this_thread::sleep_for(std::chrono::microseconds(200 + static_cast<int>(sourceUs % 500)));
        return Frame::solid(w > 0 ? w : 4, h > 0 ? h : 4,
                            static_cast<std::uint8_t>(sourceUs % 255), 32, 64);
    }
    std::optional<AudioBuffer> decodeAudio(const MediaAsset&, Us, Us, int, int) override { return std::nullopt; }
};
} // namespace

TEST_CASE(stress_frame_cache_concurrent) {
    FrameCache cache(4ull * 1024 * 1024);
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&cache, t] {
            Rng rng(0x9e3779b9u ^ static_cast<std::uint32_t>(t * 2654435761u));
            for (int i = 0; i < 300; ++i) {
                int k = rng.range(48);
                std::string key = FrameCache::makeKey("asset" + std::to_string(k % 5), k * 1000, 8, 8);
                if ((i & 1) == 0)
                    cache.put(key, Frame::solid(8, 8, static_cast<std::uint8_t>(k), 10, 20));
                else
                    (void)cache.get(key);
                rng.jitterMicros(100);
            }
        });
    }
    for (auto& th : threads) th.join();
    auto stats = cache.stats();
    CHECK(stats.entries > 0);
    CHECK(stats.bytes <= 4ull * 1024 * 1024);
    CHECK(stats.hits + stats.misses > 0);
}

TEST_CASE(stress_prefetch_ring_concurrent) {
    JitterDecoder decoder;
    FrameCache cache(8ull * 1024 * 1024);
    {
        PrefetchRing ring(decoder, cache, 8, 4);
        std::vector<std::thread> threads;
        for (int t = 0; t < 6; ++t) {
            threads.emplace_back([&ring, t] {
                Rng rng(0x1234567u + static_cast<std::uint32_t>(t) * 7919u);
                MediaAsset asset;
                asset.id = "stress";
                asset.kind = MediaKind::Video;
                for (int i = 0; i < 120; ++i) {
                    Us at = static_cast<Us>(rng.range(2000)) * 1000;
                    ring.prefetch(asset, at, 8, 8);
                    if (rng.range(20) == 0) ring.clear();
                    rng.jitterMicros(60);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Bounded ring: pending never exceeds capacity.
        CHECK(ring.pending() <= ring.capacity());
        ring.clear();
    } // destructor waits for every submitted decode
    CHECK(decoder.decodes.load() > 0);
}

TEST_CASE(stress_thread_pool) {
    ThreadPool pool(6);
    std::atomic<int> ran{0};
    constexpr int kTasks = 600;
    for (int i = 0; i < kTasks; ++i) {
        pool.submit([&ran, i] {
            if (i % 7 == 0) std::this_thread::sleep_for(std::chrono::microseconds(50));
            ++ran;
        });
    }
    pool.shutdown();
    CHECK_EQ(ran.load(), kTasks);
    CHECK_EQ(pool.pending(), 0u);
}
