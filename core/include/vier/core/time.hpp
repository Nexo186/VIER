// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include <cstdint>
#include <string>

namespace vier {

// Canonical timeline time: microseconds. Frame-accurate editors store
// frame numbers against a sequence frame rate; conversions live here so
// clips from sources with different frame rates can share one timeline.
using Us = std::int64_t;
inline constexpr Us kUsPerSecond = 1000000;

struct Rational {
    std::int64_t num = 0;
    std::int64_t den = 1;
    double toDouble() const { return den == 0 ? 0.0 : static_cast<double>(num) / static_cast<double>(den); }
    bool valid() const { return den > 0 && num > 0; }
    bool operator==(const Rational& o) const { return num == o.num && den == o.den; }
};

inline Us secondsToUs(double s) { return static_cast<Us>(s * static_cast<double>(kUsPerSecond) + (s >= 0 ? 0.5 : -0.5)); }
inline double usToSeconds(Us us) { return static_cast<double>(us) / static_cast<double>(kUsPerSecond); }

inline Us framesToUs(std::int64_t frames, Rational fps) {
    if (!fps.valid()) return frames * 33333;
    // Round to nearest so frame<->us conversions are stable inverses.
    return static_cast<Us>((frames * kUsPerSecond * fps.den + fps.num / 2) / fps.num);
}
inline std::int64_t usToFrames(Us us, Rational fps) {
    if (!fps.valid()) return us / 33333;
    return (us * fps.num + (kUsPerSecond * fps.den) / 2) / (kUsPerSecond * fps.den);
}
inline Us snapToFrame(Us us, Rational fps) { return framesToUs(usToFrames(us, fps), fps); }

// "HH:MM:SS:FF" (drop-frame not used; documented standard choice).
std::string formatTimecode(Us us, Rational fps);
bool parseTimecode(const std::string& text, Rational fps, Us& outUs);
// "MM:SS.mmm" and "78:12.345" style used by subtitle files is in subtitles.hpp.
std::string formatDurationUs(Us us);

} // namespace vier
