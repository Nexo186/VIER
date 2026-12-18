// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/media/playback.hpp"

#include <algorithm>
#include <cmath>
#include <thread>

namespace vier {
namespace {
Us clampRange(Us v, Us lo, Us hi) {
    if (hi > lo && v > hi) return hi;
    return std::max(lo, v);
}
}

void PlaybackEngine::play(double rate) {
    anchorAt(position_.load());
    rate_.store(rate);
    playing_.store(rate != 0.0);
    audioAnchorUs_.reset();
}
void PlaybackEngine::pause() {
    (void)tick();
    playing_.store(false);
    rate_.store(0.0);
}
void PlaybackEngine::shuttleReverse() {
    double r = rate_.load();
    double next = 0.0;
    if (r >= 0) next = -1.0;
    else if (r > -2.0) next = -2.0;
    else if (r > -4.0) next = -4.0;
    else next = -8.0;
    // Anchor at current ticked position before changing rate.
    (void)tick();
    anchorAt(position_.load());
    rate_.store(next);
    playing_.store(true);
    audioAnchorUs_.reset();
}
void PlaybackEngine::shuttleStop() { pause(); }
void PlaybackEngine::shuttleForward() {
    double r = rate_.load();
    double next = 1.0;
    if (r >= 1.0 && r < 2.0) next = 2.0;
    else if (r >= 2.0 && r < 4.0) next = 4.0;
    else if (r >= 4.0) next = 8.0;
    (void)tick();
    anchorAt(position_.load());
    rate_.store(next);
    playing_.store(true);
    audioAnchorUs_.reset();
}
void PlaybackEngine::seek(Us timeUs) {
    Us hi = rangeEnd_ > rangeStart_ ? rangeEnd_ : (duration_ > 0 ? duration_ : timeUs);
    position_.store(clampRange(timeUs, rangeStart_, hi));
    anchorAt(position_.load());
}
void PlaybackEngine::stepFrame(int frames, Rational fps) {
    pause();
    seek(position_.load() + framesToUs(frames, fps.valid() ? fps : Rational{30, 1}));
}

Us PlaybackEngine::tick() {
    if (!playing_.load() || rate_.load() == 0.0) return position_.load();
    Us end = rangeEnd_ > rangeStart_ ? rangeEnd_ : duration_;
    // Audio-master mode: when an audio clock provider exists, the playhead
    // follows the audio device position (signed rate handled by direction).
    if (audioPosFn_) {
        if (auto apos = audioPosFn_()) {
            if (!audioAnchorUs_) {
                audioAnchorUs_ = *apos;
                anchorAt(position_.load());
            }
            double deltaSec = usToSeconds(*apos - *audioAnchorUs_);
            Us next = anchorPos_ + secondsToUs(deltaSec * rate_.load());
            if (rate_.load() > 0 && end > rangeStart_ && next >= end) {
                if (loop_) { next = rangeStart_ + (next - end); audioAnchorUs_ = *apos - secondsToUs(usToSeconds(next - rangeStart_) / rate_.load()); }
                else { next = end; playing_.store(false); rate_.store(0.0); }
            } else if (rate_.load() < 0 && next <= rangeStart_) {
                if (loop_) { next = end - (rangeStart_ - next); }
                else { next = rangeStart_; playing_.store(false); rate_.store(0.0); }
            }
            position_.store(std::max<Us>(rangeStart_, next));
            return position_.load();
        }
    }
    Us now = nowUs();
    Us elapsed = now >= anchorClockUs_ ? now - anchorClockUs_ : 0;
    Us next = anchorPos_ + secondsToUs(usToSeconds(elapsed) * rate_.load());
    if (rate_.load() > 0 && end > rangeStart_ && next >= end) {
        if (loop_) next = rangeStart_ + (next - end);
        else { next = end; playing_.store(false); rate_.store(0.0); }
    } else if (rate_.load() < 0 && next <= rangeStart_) {
        if (loop_ && end > rangeStart_) next = end - (rangeStart_ - next);
        else { next = rangeStart_; playing_.store(false); rate_.store(0.0); }
    }
    if (next < rangeStart_) next = rangeStart_;
    position_.store(next);
    return next;
}

std::optional<Frame> PlaybackEngine::currentFrame() {
    if (!frameFn_) return std::nullopt;
    return frameFn_(tick());
}

void PlaybackEngine::startThread() {
    stopThread();
    threadRun_.store(true);
    thread_ = std::thread([this] {
        // Default real clock if caller didn't inject one and no audio master.
        if (!clock_) {
            clock_ = [] {
                static auto t0 = std::chrono::steady_clock::now();
                return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
            };
            anchorClockUs_ = nowUs();
        }
        while (threadRun_.load()) {
            Us pos = tick();
            if (onFrame_) onFrame_(pos);
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    });
}
void PlaybackEngine::stopThread() {
    threadRun_.store(false);
    if (thread_.joinable()) thread_.join();
}

} // namespace vier
