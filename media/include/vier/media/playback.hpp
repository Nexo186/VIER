// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/frame.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace vier {

// Playback transport with J/K/L shuttle. The audio clock is the master when
// an external audio position provider is installed (real playback feeds it
// from the audio device sample counter); otherwise a steady wall clock
// drives the playhead. tick() is deterministic under an injected clock,
// which is how the unit tests drive it without sleeping.
class PlaybackEngine {
public:
    using ClockFn = std::function<Us()>;                 // monotonic "now" in microseconds
    using FrameFn = std::function<std::optional<Frame>(Us)>; // timeline time -> frame
    using AudioPositionFn = std::function<std::optional<Us>()>; // master audio clock

    PlaybackEngine() = default;
    ~PlaybackEngine() { stopThread(); }
    PlaybackEngine(const PlaybackEngine&) = delete;
    PlaybackEngine& operator=(const PlaybackEngine&) = delete;

    void setClock(ClockFn fn) { clock_ = std::move(fn); }
    void setFrameProvider(FrameFn fn) { frameFn_ = std::move(fn); }
    void setAudioPositionProvider(AudioPositionFn fn) { audioPosFn_ = std::move(fn); }
    void setRange(Us startUs, Us endUs) { rangeStart_ = startUs; rangeEnd_ = endUs; }
    void setLoop(bool loop) { loop_ = loop; }
    bool loop() const { return loop_; }
    void setDuration(Us durationUs) { duration_ = durationUs; }

    void play(double rate = 1.0);
    void pause();
    void shuttleReverse(); // J: step rate down (0 -> -1 -> -2 -> -4 ...)
    void shuttleStop();    // K
    void shuttleForward(); // L: step rate up
    void seek(Us timeUs);
    void stepFrame(int frames, Rational fps);
    void scrubTo(Us timeUs) { seek(timeUs); }

    // Advances state to "now" and returns the position to render.
    Us tick();
    Us positionUs() const { return position_.load(); }
    double rate() const { return rate_.load(); }
    bool playing() const { return playing_.load(); }

    // UI convenience: render current frame via provider (never blocks long;
    // provider is expected to hit the frame cache / async prefetch).
    std::optional<Frame> currentFrame();

    // Background thread mode (real-time preview). tick() stays public for tests.
    void startThread();
    void stopThread();
    void setOnFrame(std::function<void(Us)> cb) { onFrame_ = std::move(cb); }

private:
    Us nowUs() const { return clock_ ? clock_() : 0; }
    void anchorAt(Us pos) {
        anchorPos_ = pos;
        anchorClockUs_ = nowUs();
        audioAnchorUs_.reset();
    }
    ClockFn clock_;
    FrameFn frameFn_;
    AudioPositionFn audioPosFn_;
    std::function<void(Us)> onFrame_;

    std::atomic<Us> position_{0};
    std::atomic<double> rate_{0.0};
    std::atomic<bool> playing_{false};
    Us rangeStart_ = 0;
    Us rangeEnd_ = 0; // 0 = sequence end / duration_
    Us duration_ = 0;
    bool loop_ = false;

    Us anchorPos_ = 0;
    Us anchorClockUs_ = 0;
    std::optional<Us> audioAnchorUs_;

    std::thread thread_;
    std::atomic<bool> threadRun_{false};
};

} // namespace vier
