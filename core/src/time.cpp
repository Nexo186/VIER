// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/time.hpp"

#include <cstdio>
#include <cstdlib>

namespace vier {

std::string formatTimecode(Us us, Rational fps) {
    if (us < 0) us = 0;
    std::int64_t totalFrames = usToFrames(us, fps);
    std::int64_t fpsInt = fps.valid() ? (fps.num + fps.den - 1) / fps.den : 30;
    if (fpsInt <= 0) fpsInt = 30;
    std::int64_t f = totalFrames % fpsInt;
    std::int64_t s = (totalFrames / fpsInt) % 60;
    std::int64_t m = (totalFrames / (fpsInt * 60)) % 60;
    std::int64_t h = totalFrames / (fpsInt * 3600);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld:%02lld",
                  static_cast<long long>(h), static_cast<long long>(m),
                  static_cast<long long>(s), static_cast<long long>(f));
    return buf;
}

bool parseTimecode(const std::string& text, Rational fps, Us& outUs) {
    int h = 0, m = 0, s = 0, f = 0;
    if (std::sscanf(text.c_str(), "%d:%d:%d:%d", &h, &m, &s, &f) == 4) {
        std::int64_t fpsInt = fps.valid() ? (fps.num + fps.den - 1) / fps.den : 30;
        std::int64_t frames = ((static_cast<std::int64_t>(h) * 3600 + static_cast<std::int64_t>(m) * 60 + s) * fpsInt) + f;
        outUs = framesToUs(frames, fps);
        return true;
    }
    // Fallback: seconds as a plain number.
    char* end = nullptr;
    double sec = std::strtod(text.c_str(), &end);
    if (end && end != text.c_str()) { outUs = secondsToUs(sec); return true; }
    return false;
}

std::string formatDurationUs(Us us) {
    if (us < 0) us = 0;
    std::int64_t totalSec = us / kUsPerSecond;
    std::int64_t ms = (us % kUsPerSecond) / 1000;
    char buf[64];
    if (totalSec >= 3600) {
        std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld.%03lld",
                      static_cast<long long>(totalSec / 3600),
                      static_cast<long long>((totalSec / 60) % 60),
                      static_cast<long long>(totalSec % 60),
                      static_cast<long long>(ms));
    } else {
        std::snprintf(buf, sizeof(buf), "%02lld:%02lld.%03lld",
                      static_cast<long long>(totalSec / 60),
                      static_cast<long long>(totalSec % 60),
                      static_cast<long long>(ms));
    }
    return buf;
}

} // namespace vier
