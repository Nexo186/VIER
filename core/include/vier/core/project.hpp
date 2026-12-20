// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/keyframe.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace vier {

enum class MediaKind { Unknown, Video, Audio, Image, ImageSequence, Subtitle, Title };
enum class TrackKind { Video, Audio, Subtitle };
enum class BlendMode {
    Normal, Multiply, Screen, Overlay, SoftLight, HardLight,
    Darken, Lighten, Difference, Addition, Exclusion, Hue, Saturation, Color, Luminosity
};

struct MediaAsset {
    std::string id;
    std::string path;          // filesystem path (folder for image sequences)
    std::string name;
    std::string folder;        // bin folder, "" = root
    MediaKind kind = MediaKind::Unknown;
    Us durationUs = 0;
    int width = 0;
    int height = 0;
    Rational fps{30, 1};
    int sampleRate = 0;
    int channels = 0;
    std::string proxyPath;
    std::string thumbnailPath;
};

struct EffectInstance {
    std::string type; // e.g. "blur", "chroma_key", "lut", "color_grade"
    bool enabled = true;
    std::map<std::string, double> params;       // static numeric params
    std::map<std::string, std::string> paramsStr; // e.g. lut path, blend
    std::map<std::string, KeyframeTrack> keyframes; // animated params

    double param(const std::string& name, Us localUs, double fallback) const {
        auto it = keyframes.find(name);
        if (it != keyframes.end() && !it->second.empty()) return it->second.eval(localUs);
        auto pit = params.find(name);
        if (pit != params.end()) return pit->second;
        return fallback;
    }
};

struct Mask {
    enum class Shape { None, Rectangle, Ellipse, Polygon };
    Shape shape = Shape::None;
    double x = 0.25, y = 0.25, w = 0.5, h = 0.5; // normalized to frame
    double feather = 0.05;                        // normalized falloff
    bool inverted = false;
    double opacity = 1.0;
    std::vector<std::pair<double, double>> points; // polygon, normalized
    std::map<std::string, KeyframeTrack> keyframes; // animated "x","y","w","h","feather"
    double evalParam(const std::string& name, double fallback, Us localUs) const {
        auto it = keyframes.find(name);
        if (it != keyframes.end() && !it->second.empty()) return it->second.eval(localUs);
        return fallback;
    }
};

struct Clip {
    std::string id;
    std::string name;
    std::string assetId;       // media asset, or empty for generated title/shape
    std::string nestedSequenceId; // compound/nested sequence source (takes precedence)
    std::string trackId;
    Us startUs = 0;            // timeline start
    Us sourceInUs = 0;         // source start (in source time)
    Us durationUs = 0;         // timeline duration
    double speed = 1.0;        // source seconds per timeline second; negative handled by reverse
    bool reverse = false;
    bool freeze = false;       // freeze frame at freezeSourceUs
    Us freezeSourceUs = 0;
    double opacity = 1.0;
    BlendMode blend = BlendMode::Normal;
    std::map<std::string, KeyframeTrack> params; // "transform.x", "transform.scale", "opacity", ...
    std::vector<EffectInstance> effects;
    Mask mask;
    Us fadeInUs = 0;
    Us fadeOutUs = 0;
    // Multicam: group id + per-angle asset map ("0" -> assetId).
    std::string multicamGroupId;
    int multicamAngle = 0;
    std::map<std::string, std::string> multicamAssets;
    // Audio (also used on audio clips).
    double gainDb = 0.0;
    double pan = 0.0; // -1..1

    Us endUs() const { return startUs + durationUs; }
    bool contains(Us t) const { return t >= startUs && t < startUs + durationUs; }
    // Speed at local time: keyframed "speed" track wins over the constant.
    double speedAt(Us localUs) const {
        auto it = params.find("speed");
        if (it != params.end() && !it->second.empty()) return std::max(0.0, it->second.eval(localUs));
        return speed;
    }
    bool hasSpeedRamp() const {
        auto it = params.find("speed");
        return it != params.end() && it->second.keys.size() >= 2;
    }
    // Integrated source microseconds for a local timeline span (speed ramp).
    Us integratedSourceUs(Us localUs) const {
        if (!hasSpeedRamp()) return secondsToUs(usToSeconds(localUs) * speed);
        const int steps = 64;
        double totalSec = usToSeconds(localUs);
        double sum = 0.0;
        for (int i = 0; i <= steps; ++i) {
            double frac = static_cast<double>(i) / steps;
            double w = (i == 0 || i == steps) ? 0.5 : 1.0;
            sum += w * speedAt(secondsToUs(frac * totalSec));
        }
        return secondsToUs(sum * totalSec / steps);
    }
    // Map a timeline time to source time, honoring speed / reverse / freeze.
    // Speed ramps (keyframed "speed") integrate; reverse playback uses the
    // constant-speed mirror (documented simplification).
    Us sourceTimeAt(Us timelineUs) const {
        if (freeze) return freezeSourceUs;
        Us local = timelineUs - startUs;
        double srcDurSec = usToSeconds(durationUs) * speed;
        double srcSec;
        if (reverse) {
            srcSec = usToSeconds(sourceInUs) + srcDurSec - usToSeconds(local) * speed;
        } else if (hasSpeedRamp()) {
            srcSec = usToSeconds(sourceInUs) + usToSeconds(integratedSourceUs(local));
        } else {
            srcSec = usToSeconds(sourceInUs) + usToSeconds(local) * speed;
        }
        if (srcSec < 0) srcSec = 0;
        return secondsToUs(srcSec);
    }
    Us sourceDurationUs() const {
        if (reverse) return secondsToUs(usToSeconds(durationUs) * speed);
        return integratedSourceUs(durationUs);
    }
    double param(const std::string& paramName, Us localUs, double fallback) const {
        auto it = params.find(paramName);
        if (it != params.end() && !it->second.empty()) return it->second.eval(localUs);
        if (paramName == "opacity") return opacity;
        if (paramName == "transform.x") return 0.0;
        if (paramName == "transform.y") return 0.0;
        if (paramName == "transform.scale") return 1.0;
        if (paramName == "transform.rotation") return 0.0;
        if (paramName == "transform.anchorX") return 0.5;
        if (paramName == "transform.anchorY") return 0.5;
        if (paramName == "crop.left") return 0.0;
        if (paramName == "crop.right") return 0.0;
        if (paramName == "crop.top") return 0.0;
        if (paramName == "crop.bottom") return 0.0;
        return fallback;
    }
    double envelopeAt(Us timelineUs) const { // fade in/out gain 0..1 (audio & opacity), timeline time
        double env = 1.0;
        Us local = timelineUs - startUs;
        if (fadeInUs > 0 && local < fadeInUs) env *= static_cast<double>(local) / static_cast<double>(fadeInUs);
        if (fadeOutUs > 0 && local > durationUs - fadeOutUs) {
            Us remain = durationUs - local;
            if (remain < fadeOutUs) env *= static_cast<double>(remain) / static_cast<double>(fadeOutUs);
        }
        return std::max(0.0, std::min(1.0, env));
    }
};

struct Track {
    std::string id;
    std::string name;
    TrackKind kind = TrackKind::Video;
    bool locked = false;
    bool muted = false;
    bool solo = false;
    bool hidden = false; // video tracks: eye toggle
    double gainDb = 0.0;
    double pan = 0.0;
    int heightPx = 0; // 0 = default by kind
    std::vector<EffectInstance> effects;
};

struct Transition {
    std::string id;
    std::string trackId;
    std::string outClipId;
    std::string inClipId;
    std::string type = "dissolve"; // cut|dissolve|wipe|slide|zoom|dip
    Us startUs = 0;
    Us durationUs = 0;
    std::map<std::string, double> params;
};

struct Marker {
    std::string id;
    std::string name;
    Us timeUs = 0;
    std::string color = "#e8c832";
};

struct Sequence {
    std::string id;
    std::string name;
    Rational fps{30, 1};
    int width = 1920;
    int height = 1080;
    std::vector<Track> tracks; // index 0 = bottom video track for compositing order within kind
    std::vector<Clip> clips;
    std::vector<Marker> markers;
    std::vector<Transition> transitions;
    std::optional<Us> inPoint;
    std::optional<Us> outPoint;
    Us playheadUs = 0;

    const Track* findTrack(const std::string& trackId) const {
        for (const auto& t : tracks) if (t.id == trackId) return &t;
        return nullptr;
    }
    Track* findTrack(const std::string& trackId) {
        for (auto& t : tracks) if (t.id == trackId) return &t;
        return nullptr;
    }
    const Clip* findClip(const std::string& clipId) const {
        for (const auto& c : clips) if (c.id == clipId) return &c;
        return nullptr;
    }
    Clip* findClip(const std::string& clipId) {
        for (auto& c : clips) if (c.id == clipId) return &c;
        return nullptr;
    }
    std::vector<const Clip*> clipsOnTrack(const std::string& trackId) const {
        std::vector<const Clip*> out;
        for (const auto& c : clips) if (c.trackId == trackId) out.push_back(&c);
        std::sort(out.begin(), out.end(), [](const Clip* a, const Clip* b) { return a->startUs < b->startUs; });
        return out;
    }
    const Clip* clipAt(const std::string& trackId, Us t) const {
        for (const auto& c : clips) if (c.trackId == trackId && c.contains(t)) return &c;
        return nullptr;
    }
    Us durationUs() const {
        Us end = 0;
        for (const auto& c : clips) end = std::max(end, c.endUs());
        return end;
    }
};

struct Project {
    static constexpr int kSchemaVersion = 1;
    static constexpr int kCurrentSchemaVersion = 1;

    std::string name = "Untitled";
    std::string path; // last saved filesystem path (empty = unsaved)
    int schemaVersion = kSchemaVersion;
    std::vector<MediaAsset> assets;
    std::vector<Sequence> sequences;
    std::string activeSequenceId;
    std::map<std::string, std::string> preferences; // stringly-typed settings
    std::map<std::string, std::string> shortcuts;   // action id -> QKeySequence text / portable text
    std::int64_t nextId = 1;

    std::string newId(const std::string& prefix) {
        return prefix + "-" + std::to_string(nextId++);
    }
    const MediaAsset* findAsset(const std::string& id) const {
        for (const auto& a : assets) if (a.id == id) return &a;
        return nullptr;
    }
    MediaAsset* findAsset(const std::string& id) {
        for (auto& a : assets) if (a.id == id) return &a;
        return nullptr;
    }
    Sequence* activeSequence() {
        for (auto& s : sequences) if (s.id == activeSequenceId) return &s;
        return sequences.empty() ? nullptr : &sequences.front();
    }
    const Sequence* activeSequence() const {
        for (const auto& s : sequences) if (s.id == activeSequenceId) return &s;
        return sequences.empty() ? nullptr : &sequences.front();
    }
    Sequence* findSequence(const std::string& id) {
        for (auto& s : sequences) if (s.id == id) return &s;
        return nullptr;
    }
    const Sequence* findSequence(const std::string& id) const {
        for (const auto& s : sequences) if (s.id == id) return &s;
        return nullptr;
    }
    // Standard starter project: V2,V1,A1,A2 (video bottom-to-top order in tracks[]).
    static Project createDefault(const std::string& name = "Untitled");
};

inline const char* blendModeName(BlendMode m) {
    switch (m) {
        case BlendMode::Normal: return "normal";
        case BlendMode::Multiply: return "multiply";
        case BlendMode::Screen: return "screen";
        case BlendMode::Overlay: return "overlay";
        case BlendMode::SoftLight: return "soft_light";
        case BlendMode::HardLight: return "hard_light";
        case BlendMode::Darken: return "darken";
        case BlendMode::Lighten: return "lighten";
        case BlendMode::Difference: return "difference";
        case BlendMode::Addition: return "addition";
        case BlendMode::Exclusion: return "exclusion";
        case BlendMode::Hue: return "hue";
        case BlendMode::Saturation: return "saturation";
        case BlendMode::Color: return "color";
        case BlendMode::Luminosity: return "luminosity";
    }
    return "normal";
}
inline BlendMode blendModeFromName(const std::string& name) {
    static const std::map<std::string, BlendMode> table = {
        {"normal", BlendMode::Normal}, {"multiply", BlendMode::Multiply}, {"screen", BlendMode::Screen},
        {"overlay", BlendMode::Overlay}, {"soft_light", BlendMode::SoftLight}, {"hard_light", BlendMode::HardLight},
        {"darken", BlendMode::Darken}, {"lighten", BlendMode::Lighten}, {"difference", BlendMode::Difference},
        {"addition", BlendMode::Addition}, {"exclusion", BlendMode::Exclusion}, {"hue", BlendMode::Hue},
        {"saturation", BlendMode::Saturation}, {"color", BlendMode::Color}, {"luminosity", BlendMode::Luminosity}};
    auto it = table.find(name);
    return it == table.end() ? BlendMode::Normal : it->second;
}
inline const char* trackKindName(TrackKind k) {
    switch (k) {
        case TrackKind::Video: return "video";
        case TrackKind::Audio: return "audio";
        case TrackKind::Subtitle: return "subtitle";
    }
    return "video";
}
inline TrackKind trackKindFromName(const std::string& name) {
    if (name == "audio") return TrackKind::Audio;
    if (name == "subtitle") return TrackKind::Subtitle;
    return TrackKind::Video;
}
inline const char* mediaKindName(MediaKind k) {
    switch (k) {
        case MediaKind::Video: return "video";
        case MediaKind::Audio: return "audio";
        case MediaKind::Image: return "image";
        case MediaKind::ImageSequence: return "image_sequence";
        case MediaKind::Subtitle: return "subtitle";
        case MediaKind::Title: return "title";
        case MediaKind::Unknown: return "unknown";
    }
    return "unknown";
}
inline MediaKind mediaKindFromName(const std::string& name) {
    if (name == "video") return MediaKind::Video;
    if (name == "audio") return MediaKind::Audio;
    if (name == "image") return MediaKind::Image;
    if (name == "image_sequence") return MediaKind::ImageSequence;
    if (name == "subtitle") return MediaKind::Subtitle;
    if (name == "title") return MediaKind::Title;
    return MediaKind::Unknown;
}

} // namespace vier
