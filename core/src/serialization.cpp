// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/serialization.hpp"

#include "vier/core/json.hpp"
#include "vier/core/logger.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace vier {
namespace {

const char* easingName(Easing e) {
    switch (e) {
        case Easing::Linear: return "linear";
        case Easing::Hold: return "hold";
        case Easing::Smoothstep: return "smoothstep";
        case Easing::EaseIn: return "ease_in";
        case Easing::EaseOut: return "ease_out";
        case Easing::EaseInOut: return "ease_in_out";
        case Easing::Bezier: return "bezier";
    }
    return "linear";
}
Easing easingFromName(const std::string& n) {
    if (n == "hold") return Easing::Hold;
    if (n == "smoothstep") return Easing::Smoothstep;
    if (n == "ease_in") return Easing::EaseIn;
    if (n == "ease_out") return Easing::EaseOut;
    if (n == "bezier") return Easing::Bezier;
    if (n == "ease_in_out") return Easing::EaseInOut;
    return Easing::Linear;
}

Json trackToJson(const KeyframeTrack& t) {
    Json o = Json::object();
    o.set("default", Json(t.defaultValue));
    Json arr = Json::array();
    for (const auto& k : t.keys) {
        Json ko = Json::object();
        ko.set("t", Json(static_cast<std::int64_t>(k.timeUs)));
        ko.set("v", Json(k.value));
        ko.set("easing", Json(easingName(k.easing)));
        ko.set("inX", Json(k.inX)); ko.set("inY", Json(k.inY));
        ko.set("outX", Json(k.outX)); ko.set("outY", Json(k.outY));
        arr.push(std::move(ko));
    }
    o.set("keys", std::move(arr));
    return o;
}
KeyframeTrack trackFromJson(const Json& j) {
    KeyframeTrack t;
    if (const Json* d = j.find("default")) t.defaultValue = d->asDouble();
    if (const Json* keys = j.find("keys")) {
        for (const auto& ko : keys->asArray()) {
            Keyframe k;
            if (const Json* v = ko.find("t")) k.timeUs = static_cast<Us>(v->asInt());
            if (const Json* v = ko.find("v")) k.value = v->asDouble();
            if (const Json* v = ko.find("easing")) k.easing = easingFromName(v->asString());
            if (const Json* v = ko.find("inX")) k.inX = v->asDouble(k.inX);
            if (const Json* v = ko.find("inY")) k.inY = v->asDouble(k.inY);
            if (const Json* v = ko.find("outX")) k.outX = v->asDouble(k.outX);
            if (const Json* v = ko.find("outY")) k.outY = v->asDouble(k.outY);
            t.keys.push_back(k);
        }
    }
    t.sortKeys();
    return t;
}
Json trackMapToJson(const std::map<std::string, KeyframeTrack>& m) {
    Json o = Json::object();
    for (const auto& kv : m) o.set(kv.first, trackToJson(kv.second));
    return o;
}
std::map<std::string, KeyframeTrack> trackMapFromJson(const Json& j) {
    std::map<std::string, KeyframeTrack> m;
    if (!j.isObject()) return m;
    for (const auto& kv : j.asObject()) m[kv.first] = trackFromJson(kv.second);
    return m;
}

Json effectToJson(const EffectInstance& fx) {
    Json o = Json::object();
    o.set("type", Json(fx.type));
    o.set("enabled", Json(fx.enabled));
    Json p = Json::object();
    for (const auto& kv : fx.params) p.set(kv.first, Json(kv.second));
    o.set("params", std::move(p));
    Json ps = Json::object();
    for (const auto& kv : fx.paramsStr) ps.set(kv.first, Json(kv.second));
    o.set("params_str", std::move(ps));
    o.set("keyframes", trackMapToJson(fx.keyframes));
    return o;
}
EffectInstance effectFromJson(const Json& j) {
    EffectInstance fx;
    if (const Json* v = j.find("type")) fx.type = v->asString();
    if (const Json* v = j.find("enabled")) fx.enabled = v->asBool(true);
    if (const Json* p = j.find("params"))
        for (const auto& kv : p->asObject()) fx.params[kv.first] = kv.second.asDouble();
    if (const Json* p = j.find("params_str"))
        for (const auto& kv : p->asObject()) fx.paramsStr[kv.first] = kv.second.asString();
    if (const Json* p = j.find("keyframes")) fx.keyframes = trackMapFromJson(*p);
    return fx;
}

Json effectsToJson(const std::vector<EffectInstance>& fx) {
    Json a = Json::array();
    for (const auto& f : fx) a.push(effectToJson(f));
    return a;
}
std::vector<EffectInstance> effectsFromJson(const Json& j) {
    std::vector<EffectInstance> out;
    for (const auto& e : j.asArray()) out.push_back(effectFromJson(e));
    return out;
}

std::int64_t getInt(const Json& j, const char* key, std::int64_t fallback = 0) {
    const Json* v = j.find(key);
    return v ? v->asInt(fallback) : fallback;
}
double getDouble(const Json& j, const char* key, double fallback = 0.0) {
    const Json* v = j.find(key);
    return v ? v->asDouble(fallback) : fallback;
}
std::string getString(const Json& j, const char* key) {
    const Json* v = j.find(key);
    return v ? v->asString() : std::string{};
}
bool getBool(const Json& j, const char* key, bool fallback = false) {
    const Json* v = j.find(key);
    return v ? v->asBool(fallback) : fallback;
}

Json clipToJson(const Clip& c) {
    Json o = Json::object();
    o.set("id", Json(c.id));
    o.set("name", Json(c.name));
    o.set("asset_id", Json(c.assetId));
    o.set("nested_sequence_id", Json(c.nestedSequenceId));
    o.set("track_id", Json(c.trackId));
    o.set("start_us", Json(static_cast<std::int64_t>(c.startUs)));
    o.set("source_in_us", Json(static_cast<std::int64_t>(c.sourceInUs)));
    o.set("duration_us", Json(static_cast<std::int64_t>(c.durationUs)));
    o.set("speed", Json(c.speed));
    o.set("reverse", Json(c.reverse));
    o.set("freeze", Json(c.freeze));
    o.set("freeze_source_us", Json(static_cast<std::int64_t>(c.freezeSourceUs)));
    o.set("opacity", Json(c.opacity));
    o.set("blend", Json(blendModeName(c.blend)));
    o.set("params", trackMapToJson(c.params));
    o.set("effects", effectsToJson(c.effects));
    Json mask = Json::object();
    const char* shapeName = "none";
    switch (c.mask.shape) {
        case Mask::Shape::Rectangle: shapeName = "rectangle"; break;
        case Mask::Shape::Ellipse: shapeName = "ellipse"; break;
        case Mask::Shape::Polygon: shapeName = "polygon"; break;
        case Mask::Shape::None: shapeName = "none"; break;
    }
    mask.set("shape", Json(shapeName));
    mask.set("x", Json(c.mask.x)); mask.set("y", Json(c.mask.y));
    mask.set("w", Json(c.mask.w)); mask.set("h", Json(c.mask.h));
    mask.set("feather", Json(c.mask.feather));
    mask.set("inverted", Json(c.mask.inverted));
    mask.set("opacity", Json(c.mask.opacity));
    Json pts = Json::array();
    for (const auto& p : c.mask.points) {
        Json pt = Json::array();
        pt.push(Json(p.first)); pt.push(Json(p.second));
        pts.push(std::move(pt));
    }
    mask.set("points", std::move(pts));
    mask.set("keyframes", trackMapToJson(c.mask.keyframes));
    o.set("mask", std::move(mask));
    o.set("fade_in_us", Json(static_cast<std::int64_t>(c.fadeInUs)));
    o.set("fade_out_us", Json(static_cast<std::int64_t>(c.fadeOutUs)));
    o.set("multicam_group", Json(c.multicamGroupId));
    o.set("multicam_angle", Json(c.multicamAngle));
    Json mc = Json::object();
    for (const auto& kv : c.multicamAssets) mc.set(kv.first, Json(kv.second));
    o.set("multicam_assets", std::move(mc));
    o.set("gain_db", Json(c.gainDb));
    o.set("pan", Json(c.pan));
    return o;
}

Clip clipFromJson(const Json& j) {
    Clip c;
    c.id = getString(j, "id");
    c.name = getString(j, "name");
    c.assetId = getString(j, "asset_id");
    c.nestedSequenceId = getString(j, "nested_sequence_id");
    c.trackId = getString(j, "track_id");
    c.startUs = static_cast<Us>(getInt(j, "start_us"));
    c.sourceInUs = static_cast<Us>(getInt(j, "source_in_us"));
    c.durationUs = static_cast<Us>(getInt(j, "duration_us"));
    c.speed = getDouble(j, "speed", 1.0);
    c.reverse = getBool(j, "reverse");
    c.freeze = getBool(j, "freeze");
    c.freezeSourceUs = static_cast<Us>(getInt(j, "freeze_source_us"));
    c.opacity = getDouble(j, "opacity", 1.0);
    c.blend = blendModeFromName(getString(j, "blend"));
    if (const Json* v = j.find("params")) c.params = trackMapFromJson(*v);
    if (const Json* v = j.find("effects")) c.effects = effectsFromJson(*v);
    if (const Json* m = j.find("mask")) {
        std::string shape = getString(*m, "shape");
        if (shape == "rectangle") c.mask.shape = Mask::Shape::Rectangle;
        else if (shape == "ellipse") c.mask.shape = Mask::Shape::Ellipse;
        else if (shape == "polygon") c.mask.shape = Mask::Shape::Polygon;
        c.mask.x = getDouble(*m, "x", c.mask.x);
        c.mask.y = getDouble(*m, "y", c.mask.y);
        c.mask.w = getDouble(*m, "w", c.mask.w);
        c.mask.h = getDouble(*m, "h", c.mask.h);
        c.mask.feather = getDouble(*m, "feather", c.mask.feather);
        c.mask.inverted = getBool(*m, "inverted");
        c.mask.opacity = getDouble(*m, "opacity", 1.0);
        if (const Json* pts = m->find("points"))
            for (const auto& pt : pts->asArray())
                if (pt.asArray().size() >= 2) c.mask.points.emplace_back(pt.asArray()[0].asDouble(), pt.asArray()[1].asDouble());
        if (const Json* v = m->find("keyframes")) c.mask.keyframes = trackMapFromJson(*v);
    }
    c.fadeInUs = static_cast<Us>(getInt(j, "fade_in_us"));
    c.fadeOutUs = static_cast<Us>(getInt(j, "fade_out_us"));
    c.multicamGroupId = getString(j, "multicam_group");
    c.multicamAngle = static_cast<int>(getInt(j, "multicam_angle"));
    if (const Json* mc = j.find("multicam_assets"))
        for (const auto& kv : mc->asObject()) c.multicamAssets[kv.first] = kv.second.asString();
    c.gainDb = getDouble(j, "gain_db");
    c.pan = getDouble(j, "pan");
    return c;
}

} // namespace

std::string projectToJson(const Project& project) {
    Json root = Json::object();
    root.set("app", Json("VIER"));
    root.set("schema_version", Json(project.schemaVersion));
    root.set("name", Json(project.name));
    root.set("next_id", Json(project.nextId));
    root.set("active_sequence_id", Json(project.activeSequenceId));

    Json prefs = Json::object();
    for (const auto& kv : project.preferences) prefs.set(kv.first, Json(kv.second));
    root.set("preferences", std::move(prefs));
    Json shortcuts = Json::object();
    for (const auto& kv : project.shortcuts) shortcuts.set(kv.first, Json(kv.second));
    root.set("shortcuts", std::move(shortcuts));

    Json assets = Json::array();
    for (const auto& a : project.assets) {
        Json ao = Json::object();
        ao.set("id", Json(a.id));
        ao.set("path", Json(a.path));
        ao.set("name", Json(a.name));
        ao.set("folder", Json(a.folder));
        ao.set("kind", Json(mediaKindName(a.kind)));
        ao.set("duration_us", Json(static_cast<std::int64_t>(a.durationUs)));
        ao.set("width", Json(a.width));
        ao.set("height", Json(a.height));
        Json fps = Json::object();
        fps.set("num", Json(a.fps.num)); fps.set("den", Json(a.fps.den));
        ao.set("fps", std::move(fps));
        ao.set("sample_rate", Json(a.sampleRate));
        ao.set("channels", Json(a.channels));
        ao.set("proxy_path", Json(a.proxyPath));
        ao.set("thumbnail_path", Json(a.thumbnailPath));
        assets.push(std::move(ao));
    }
    root.set("assets", std::move(assets));

    Json seqs = Json::array();
    for (const auto& seq : project.sequences) {
        Json so = Json::object();
        so.set("id", Json(seq.id));
        so.set("name", Json(seq.name));
        Json fps = Json::object();
        fps.set("num", Json(seq.fps.num)); fps.set("den", Json(seq.fps.den));
        so.set("fps", std::move(fps));
        so.set("width", Json(seq.width));
        so.set("height", Json(seq.height));
        so.set("playhead_us", Json(static_cast<std::int64_t>(seq.playheadUs)));
        if (seq.inPoint) so.set("in_point_us", Json(static_cast<std::int64_t>(*seq.inPoint)));
        if (seq.outPoint) so.set("out_point_us", Json(static_cast<std::int64_t>(*seq.outPoint)));

        Json tracks = Json::array();
        for (const auto& t : seq.tracks) {
            Json to = Json::object();
            to.set("id", Json(t.id));
            to.set("name", Json(t.name));
            to.set("kind", Json(trackKindName(t.kind)));
            to.set("locked", Json(t.locked));
            to.set("muted", Json(t.muted));
            to.set("solo", Json(t.solo));
            to.set("hidden", Json(t.hidden));
            to.set("gain_db", Json(t.gainDb));
            to.set("pan", Json(t.pan));
            to.set("height_px", Json(t.heightPx));
            to.set("effects", effectsToJson(t.effects));
            tracks.push(std::move(to));
        }
        so.set("tracks", std::move(tracks));

        Json clips = Json::array();
        for (const auto& c : seq.clips) clips.push(clipToJson(c));
        so.set("clips", std::move(clips));

        Json markers = Json::array();
        for (const auto& m : seq.markers) {
            Json mo = Json::object();
            mo.set("id", Json(m.id)); mo.set("name", Json(m.name));
            mo.set("time_us", Json(static_cast<std::int64_t>(m.timeUs)));
            mo.set("color", Json(m.color));
            markers.push(std::move(mo));
        }
        so.set("markers", std::move(markers));

        Json transitions = Json::array();
        for (const auto& t : seq.transitions) {
            Json to = Json::object();
            to.set("id", Json(t.id)); to.set("track_id", Json(t.trackId));
            to.set("out_clip_id", Json(t.outClipId)); to.set("in_clip_id", Json(t.inClipId));
            to.set("type", Json(t.type));
            to.set("start_us", Json(static_cast<std::int64_t>(t.startUs)));
            to.set("duration_us", Json(static_cast<std::int64_t>(t.durationUs)));
            Json p = Json::object();
            for (const auto& kv : t.params) p.set(kv.first, Json(kv.second));
            to.set("params", std::move(p));
            transitions.push(std::move(to));
        }
        so.set("transitions", std::move(transitions));
        seqs.push(std::move(so));
    }
    root.set("sequences", std::move(seqs));
    return stringifyJson(root, 2) + "\n";
}

std::optional<Project> projectFromJson(const std::string& text, std::string* error) {
    auto parsed = parseJson(text, error);
    if (!parsed || !parsed->isObject()) {
        if (error && error->empty()) *error = "project file is not a JSON object";
        return std::nullopt;
    }
    const Json& root = *parsed;
    Project p;
    p.schemaVersion = static_cast<int>(getInt(root, "schema_version", Project::kSchemaVersion));
    if (p.schemaVersion > Project::kCurrentSchemaVersion) {
        if (error) *error = "project schema_version " + std::to_string(p.schemaVersion) + " is newer than supported " + std::to_string(Project::kCurrentSchemaVersion);
        return std::nullopt;
    }
    // Schema v0 (no version field) is migrated by the defaults below: missing
    // fields take current-schema defaults. This is the migration path.
    p.name = getString(root, "name");
    if (p.name.empty()) p.name = "Untitled";
    p.nextId = getInt(root, "next_id", 1);
    p.activeSequenceId = getString(root, "active_sequence_id");
    if (const Json* prefs = root.find("preferences"))
        for (const auto& kv : prefs->asObject()) p.preferences[kv.first] = kv.second.asString();
    if (const Json* sc = root.find("shortcuts"))
        for (const auto& kv : sc->asObject()) p.shortcuts[kv.first] = kv.second.asString();

    if (const Json* assets = root.find("assets")) {
        for (const auto& aj : assets->asArray()) {
            MediaAsset a;
            a.id = getString(aj, "id");
            a.path = getString(aj, "path");
            a.name = getString(aj, "name");
            a.folder = getString(aj, "folder");
            a.kind = mediaKindFromName(getString(aj, "kind"));
            a.durationUs = static_cast<Us>(getInt(aj, "duration_us"));
            a.width = static_cast<int>(getInt(aj, "width"));
            a.height = static_cast<int>(getInt(aj, "height"));
            if (const Json* fps = aj.find("fps")) {
                a.fps.num = getInt(*fps, "num", 30);
                a.fps.den = getInt(*fps, "den", 1);
            }
            a.sampleRate = static_cast<int>(getInt(aj, "sample_rate"));
            a.channels = static_cast<int>(getInt(aj, "channels"));
            a.proxyPath = getString(aj, "proxy_path");
            a.thumbnailPath = getString(aj, "thumbnail_path");
            p.assets.push_back(std::move(a));
        }
    }
    if (const Json* seqs = root.find("sequences")) {
        for (const auto& sj : seqs->asArray()) {
            Sequence seq;
            seq.id = getString(sj, "id");
            seq.name = getString(sj, "name");
            if (const Json* fps = sj.find("fps")) {
                seq.fps.num = getInt(*fps, "num", 30);
                seq.fps.den = getInt(*fps, "den", 1);
            }
            seq.width = static_cast<int>(getInt(sj, "width", 1920));
            seq.height = static_cast<int>(getInt(sj, "height", 1080));
            seq.playheadUs = static_cast<Us>(getInt(sj, "playhead_us"));
            if (const Json* v = sj.find("in_point_us")) seq.inPoint = static_cast<Us>(v->asInt());
            if (const Json* v = sj.find("out_point_us")) seq.outPoint = static_cast<Us>(v->asInt());
            if (const Json* tracks = sj.find("tracks")) {
                for (const auto& tj : tracks->asArray()) {
                    Track t;
                    t.id = getString(tj, "id");
                    t.name = getString(tj, "name");
                    t.kind = trackKindFromName(getString(tj, "kind"));
                    t.locked = getBool(tj, "locked");
                    t.muted = getBool(tj, "muted");
                    t.solo = getBool(tj, "solo");
                    t.hidden = getBool(tj, "hidden");
                    t.gainDb = getDouble(tj, "gain_db");
                    t.pan = getDouble(tj, "pan");
                    t.heightPx = static_cast<int>(getInt(tj, "height_px"));
                    if (const Json* v = tj.find("effects")) t.effects = effectsFromJson(*v);
                    seq.tracks.push_back(std::move(t));
                }
            }
            if (const Json* clips = sj.find("clips"))
                for (const auto& cj : clips->asArray()) seq.clips.push_back(clipFromJson(cj));
            if (const Json* markers = sj.find("markers")) {
                for (const auto& mj : markers->asArray()) {
                    Marker m;
                    m.id = getString(mj, "id"); m.name = getString(mj, "name");
                    m.timeUs = static_cast<Us>(getInt(mj, "time_us"));
                    m.color = getString(mj, "color");
                    if (m.color.empty()) m.color = "#e8c832";
                    seq.markers.push_back(std::move(m));
                }
            }
            if (const Json* transitions = sj.find("transitions")) {
                for (const auto& tj : transitions->asArray()) {
                    Transition t;
                    t.id = getString(tj, "id"); t.trackId = getString(tj, "track_id");
                    t.outClipId = getString(tj, "out_clip_id"); t.inClipId = getString(tj, "in_clip_id");
                    t.type = getString(tj, "type");
                    t.startUs = static_cast<Us>(getInt(tj, "start_us"));
                    t.durationUs = static_cast<Us>(getInt(tj, "duration_us"));
                    if (const Json* pp = tj.find("params"))
                        for (const auto& kv : pp->asObject()) t.params[kv.first] = kv.second.asDouble();
                    seq.transitions.push_back(std::move(t));
                }
            }
            p.sequences.push_back(std::move(seq));
        }
    }
    if (p.sequences.empty()) {
        Project def = Project::createDefault(p.name);
        p.sequences = std::move(def.sequences);
        p.activeSequenceId = p.sequences.front().id;
        // Preserve a high-water nextId so new ids never collide with loaded ones.
        p.nextId = std::max<std::int64_t>(p.nextId, def.nextId);
    }
    if (p.activeSequence() && p.activeSequence()->id != p.activeSequenceId) p.activeSequenceId = p.sequences.front().id;
    // Ensure nextId is past every numeric suffix already in use.
    auto bumpFrom = [&](const std::string& id) {
        std::size_t dash = id.rfind('-');
        if (dash != std::string::npos) {
            try {
                std::int64_t n = std::stoll(id.substr(dash + 1));
                if (n >= p.nextId) p.nextId = n + 1;
            } catch (...) {}
        }
    };
    for (const auto& a : p.assets) bumpFrom(a.id);
    for (const auto& s : p.sequences) {
        bumpFrom(s.id);
        for (const auto& t : s.tracks) bumpFrom(t.id);
        for (const auto& c : s.clips) bumpFrom(c.id);
    }
    return p;
}

bool atomicWriteFile(const std::string& path, const std::string& content, std::string* error) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) { if (error) *error = "cannot open temp file " + tmp; return false; }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) { if (error) *error = "write failed for " + tmp; return false; }
    }
    // std::rename replaces atomically on POSIX; on Windows it fails if dest
    // exists, so remove first there (documented tiny non-atomic window).
#if defined(_WIN32)
    std::remove(path.c_str());
#endif
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        if (error) *error = "rename failed: " + tmp + " -> " + path;
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

std::optional<std::string> readWholeFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool saveProjectToFile(const Project& project, const std::string& path, std::string* error) {
    Project copy = project;
    copy.path = path;
    return atomicWriteFile(path, projectToJson(copy), error);
}

std::optional<Project> loadProjectFromFile(const std::string& path, std::string* error) {
    auto content = readWholeFile(path);
    if (!content) {
        if (error) *error = "cannot read " + path;
        return std::nullopt;
    }
    auto project = projectFromJson(*content, error);
    if (project) project->path = path;
    return project;
}

std::string autosavePathFor(const std::string& projectPath) {
    if (projectPath.empty()) return "Untitled.vier.autosave.json";
    return projectPath + ".autosave.json";
}

bool saveAutosave(const Project& project, const std::string& projectPath) {
    std::string err;
    return atomicWriteFile(autosavePathFor(projectPath), projectToJson(project), &err);
}

std::optional<Project> loadAutosave(const std::string& projectPath, std::string* error) {
    return loadProjectFromFile(autosavePathFor(projectPath), error);
}

} // namespace vier
