// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// VIER headless CLI: the same core/media/render/audio/export libraries that
// drive the Qt GUI, usable from scripts and CI. The GUI binary (vier_gui)
// shares these libraries; this entry point never links Qt.
#include "vier/audio/mixer.hpp"
#include "vier/core/logger.hpp"
#include "vier/core/serialization.hpp"
#include "vier/core/subtitles.hpp"
#include "vier/core/timeline.hpp"
#include "vier/export/exporter.hpp"
#include "vier/media/auto_decoder.hpp"
#include "vier/media/frame_cache.hpp"
#include "vier/media/media.hpp"
#include "vier/media/wav.hpp"
#include "vier/render/compositor.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace vier;

namespace {

struct Context {
    Project project;
    AutoDecoder decoder;
    FrameCache cache{64ull * 1024 * 1024};
    std::optional<AssetResolver> resolver;
    void bind() { resolver.emplace(project, decoder, &cache); }
};

std::map<std::string, std::string> parseOptions(const std::vector<std::string>& args, std::size_t from) {
    std::map<std::string, std::string> opts;
    for (std::size_t i = from; i < args.size(); ++i) {
        if (args[i].rfind("--", 0) == 0 && i + 1 < args.size() && args[i + 1].rfind("--", 0) != 0) {
            std::string key = args[i];
            opts[key] = args[i + 1];
            ++i;
        } else if (args[i].rfind("--", 0) == 0) {
            opts[args[i]] = "true";
        }
    }
    return opts;
}
std::string optOr(const std::map<std::string, std::string>& o, const char* key, const std::string& fallback = "") {
    auto it = o.find(key);
    return it == o.end() ? fallback : it->second;
}
bool loadProjectInto(Context& ctx, const std::string& path) {
    std::string err;
    auto p = loadProjectFromFile(path, &err);
    if (!p) { std::fprintf(stderr, "error: %s\n", err.c_str()); return false; }
    ctx.project = std::move(*p);
    ctx.bind();
    return true;
}
bool saveProjectOf(Context& ctx, const std::string& path) {
    std::string err;
    if (!saveProjectToFile(ctx.project, path, &err)) { std::fprintf(stderr, "error: %s\n", err.c_str()); return false; }
    ctx.project.path = path;
    ctx.bind();
    return true;
}

int cmdNew(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::fprintf(stderr, "usage: vier new <project.vier.json> [--name N]\n"); return 2; }
    auto opts = parseOptions(args, 3);
    Context ctx;
    ctx.project = Project::createDefault(optOr(opts, "--name", "Untitled"));
    ctx.bind();
    return saveProjectOf(ctx, args[2]) ? 0 : 1;
}

int cmdProbe(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::fprintf(stderr, "usage: vier probe <media...>\n"); return 2; }
    for (std::size_t i = 2; i < args.size(); ++i) {
        MediaAsset a = probeAsset(args[i]);
        std::printf("%s  kind=%s duration=%.3fs size=%dx%d fps=%.3f sr=%d ch=%d\n",
                    args[i].c_str(), mediaKindName(a.kind), usToSeconds(a.durationUs),
                    a.width, a.height, a.fps.toDouble(), a.sampleRate, a.channels);
    }
    return 0;
}

int cmdImport(const std::vector<std::string>& args) {
    if (args.size() < 4) { std::fprintf(stderr, "usage: vier import <project> <media...>\n"); return 2; }
    Context ctx;
    if (!loadProjectInto(ctx, args[2])) return 1;
    for (std::size_t i = 3; i < args.size(); ++i) {
        MediaAsset a = probeAsset(args[i]);
        a.id = ctx.project.newId("asset");
        if (a.name.empty()) a.name = args[i];
        ctx.project.assets.push_back(a);
        std::printf("imported %s (%s)\n", a.id.c_str(), a.name.c_str());
    }
    return saveProjectOf(ctx, args[2]) ? 0 : 1;
}

int cmdInfo(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::fprintf(stderr, "usage: vier info <project>\n"); return 2; }
    Context ctx;
    if (!loadProjectInto(ctx, args[2])) return 1;
    const Sequence* seq = ctx.project.activeSequence();
    std::printf("project: %s\nassets: %zu\nsequences: %zu\n", ctx.project.name.c_str(),
                ctx.project.assets.size(), ctx.project.sequences.size());
    if (seq) {
        std::printf("active: %s %dx%d @ %.3ffps duration=%.3fs tracks=%zu clips=%zu markers=%zu\n",
                    seq->name.c_str(), seq->width, seq->height, seq->fps.toDouble(),
                    usToSeconds(seq->durationUs()), seq->tracks.size(), seq->clips.size(), seq->markers.size());
    }
    for (const auto& a : ctx.project.assets)
        std::printf("  asset %s %s %s %.3fs\n", a.id.c_str(), mediaKindName(a.kind), a.name.c_str(), usToSeconds(a.durationUs));
    return 0;
}

const Track* findTrackByName(const Sequence& seq, const std::string& nameOrIdOrKind) {
    for (const auto& t : seq.tracks) if (t.id == nameOrIdOrKind || t.name == nameOrIdOrKind) return &t;
    // Accept "V1"/"A1"-style kind prefix: first track of that kind.
    if (!nameOrIdOrKind.empty()) {
        TrackKind k = nameOrIdOrKind[0] == 'A' ? TrackKind::Audio : TrackKind::Video;
        for (const auto& t : seq.tracks) if (t.kind == k) return &t;
    }
    return seq.tracks.empty() ? nullptr : &seq.tracks.front();
}

int cmdAddClip(const std::vector<std::string>& args) {
    if (args.size() < 5) { std::fprintf(stderr, "usage: vier add-clip <project> <assetId> <track> --at <sec> --dur <sec> [--in <sec>] [--speed <x>]\n"); return 2; }
    auto opts = parseOptions(args, 5);
    Context ctx;
    if (!loadProjectInto(ctx, args[2])) return 1;
    Sequence* seq = ctx.project.activeSequence();
    const MediaAsset* asset = ctx.project.findAsset(args[3]);
    if (!seq || !asset) { std::fprintf(stderr, "error: unknown asset %s\n", args[3].c_str()); return 1; }
    const Track* track = findTrackByName(*seq, args[4]);
    if (!track) { std::fprintf(stderr, "error: no track %s\n", args[4].c_str()); return 1; }
    double at = std::stod(optOr(opts, "--at", "0"));
    double dur = asset->durationUs > 0 ? usToSeconds(asset->durationUs) : 5.0;
    if (opts.count("--dur")) dur = std::stod(opts["--dur"]);
    double inS = opts.count("--in") ? std::stod(opts["--in"]) : 0.0;
    std::string trackId = track->id;
    std::string clipId = timeline::addClip(*seq, trackId, asset->id, secondsToUs(at), secondsToUs(inS), secondsToUs(dur), ctx.project);
    if (clipId.empty()) { std::fprintf(stderr, "error: failed to add clip\n"); return 1; }
    if (opts.count("--speed")) timeline::setClipSpeed(*seq, clipId, std::stod(opts["--speed"]));
    std::printf("clip %s\n", clipId.c_str());
    return saveProjectOf(ctx, args[2]) ? 0 : 1;
}

int cmdRenderFrame(const std::vector<std::string>& args) {
    if (args.size() < 4) { std::fprintf(stderr, "usage: vier render-frame <project> <out.ppm> [--time <sec>] [--width N --height N]\n"); return 2; }
    auto opts = parseOptions(args, 4);
    Context ctx;
    if (!loadProjectInto(ctx, args[2])) return 1;
    const Sequence* seq = ctx.project.activeSequence();
    if (!seq) return 1;
    double t = opts.count("--time") ? std::stod(opts["--time"]) : 0.0;
    int w = opts.count("--width") ? std::stoi(opts["--width"]) : seq->width;
    int h = opts.count("--height") ? std::stoi(opts["--height"]) : seq->height;
    Compositor comp;
    Frame f = comp.render(ctx.project, *seq, secondsToUs(t), makeFrameProvider(*ctx.resolver), w, h);
    if (!writePpm(f, args[3])) { std::fprintf(stderr, "error: cannot write %s\n", args[3].c_str()); return 1; }
    std::printf("wrote %s (%dx%d)\n", args[3].c_str(), f.width, f.height);
    return 0;
}

int cmdExport(const std::vector<std::string>& args) {
    if (args.size() < 4) { std::fprintf(stderr, "usage: vier export <project> <out> --preset <id> [--start <sec> --end <sec>]\n"); return 2; }
    auto opts = parseOptions(args, 4);
    std::string preset = optOr(opts, "--preset", "youtube_1080p");
    Context ctx;
    if (!loadProjectInto(ctx, args[2])) return 1;
    ExportJob job;
    job.id = "cli-export";
    job.outputPath = args[3];
    job.presetId = preset;
    if (opts.count("--start")) job.rangeStartUs = secondsToUs(std::stod(opts["--start"]));
    if (opts.count("--end")) job.rangeEndUs = secondsToUs(std::stod(opts["--end"]));
    ExportService svc;
    auto res = svc.exportSequence(ctx.project, job, makeFrameProvider(*ctx.resolver), makeAudioProvider(*ctx.resolver),
                                  [](double p) { std::fprintf(stderr, "\rprogress %.0f%%", p * 100); });
    std::fprintf(stderr, "\n");
    if (!res.success) { std::fprintf(stderr, "export failed: %s\n", res.error.c_str()); return 1; }
    std::printf("exported %s (%d frames)\n", res.outputPath.c_str(), res.framesWritten);
    (void)0;
    return 0;
}

int cmdPresets(const std::vector<std::string>&) {
    for (const auto& p : builtinPresets())
        std::printf("%-16s %-28s %s %s\n", p.id.c_str(), p.name.c_str(), p.container.c_str(), p.description.c_str());
    return 0;
}

int cmdSubtitles(const std::vector<std::string>& args) {
    if (args.size() < 4) { std::fprintf(stderr, "usage: vier subtitles <in.srt|vtt|ass> <out.srt|vtt|ass>\n"); return 2; }
    auto content = readWholeFile(args[2]);
    if (!content) { std::fprintf(stderr, "cannot read %s\n", args[2].c_str()); return 1; }
    auto cues = parseSubtitles(args[2], *content);
    std::string out;
    if (args[3].size() >= 4 && args[3].compare(args[3].size() - 4, 4, ".vtt") == 0) out = writeVtt(cues);
    else if (args[3].size() >= 4 && args[3].compare(args[3].size() - 4, 4, ".ass") == 0) out = writeAss(cues);
    else out = writeSrt(cues);
    std::string err;
    atomicWriteFile(args[3], out, &err);
    std::printf("converted %zu cues\n", cues.size());
    return out.empty() ? 1 : 0;
}

int cmdWaveform(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::fprintf(stderr, "usage: vier waveform <audio-file> [--buckets N]\n"); return 2; }
    auto opts = parseOptions(args, 3);
    int buckets = opts.count("--buckets") ? std::stoi(opts["--buckets"]) : 64;
    MediaAsset a = probeAsset(args[2]);
    AutoDecoder dec;
    auto peaks = waveformForAsset(a, dec, buckets);
    for (std::size_t i = 0; i < peaks.size(); ++i)
        std::printf("%zu %.4f %.4f\n", i, peaks[i].min, peaks[i].max);
    return peaks.empty() && a.kind != MediaKind::Audio ? 1 : 0;
}

int cmdSample(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::fprintf(stderr, "usage: vier sample <directory>\n"); return 2; }
    std::error_code ec;
    fs::create_directories(args[2], ec);
    // Procedural tone + gradient frames so the sample works with no external media.
    AudioBuffer tone;
    tone.sampleRate = 48000;
    tone.channels = 2;
    int frames = 48000 * 2;
    tone.samples.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
    for (int i = 0; i < frames; ++i) {
        float v = static_cast<float>(0.5 * std::sin(2 * 3.141592653589793 * 440.0 * i / 48000.0));
        tone.set(i, 0, v);
        tone.set(i, 1, v);
    }
    std::string wavPath = args[2] + "/tone.wav";
    if (!writeWav(wavPath, tone)) return 1;
    // Image sequence 60 frames 320x180 moving gradient block.
    std::string seqDir = args[2] + "/frames";
    fs::create_directories(seqDir, ec);
    for (int i = 0; i < 60; ++i) {
        Frame f = Frame::gradient(320, 180);
        for (int y = 40; y < 140; ++y)
            for (int x = i * 3; x < i * 3 + 30 && x < 320; ++x) f.setPixel(x, y, {240, 120, 40, 255});
        char name[32];
        std::snprintf(name, sizeof(name), "/frame_%04d.ppm", i + 1);
        writePpm(f, seqDir + name);
    }
    Context ctx;
    ctx.project = Project::createDefault("Sample");
    ctx.bind();
    Sequence* seq = ctx.project.activeSequence();
    MediaAsset vid = probeAsset(seqDir);
    vid.id = ctx.project.newId("asset");
    vid.name = "Sample frames";
    ctx.project.assets.push_back(vid);
    MediaAsset aud = probeAsset(wavPath);
    aud.id = ctx.project.newId("asset");
    aud.name = "Tone 440Hz";
    ctx.project.assets.push_back(aud);
    const Track* vTrack = findTrackByName(*seq, "V1");
    const Track* aTrack = findTrackByName(*seq, "A1");
    std::string vId = vTrack->id;
    std::string aId = aTrack->id;
    std::string vidAsset = vid.id;
    std::string audAsset = aud.id;
    std::string clipId = timeline::addClip(*seq, vId, vidAsset, 0, 0, secondsToUs(2.0), ctx.project);
    Clip* clip = seq->findClip(clipId);
    if (clip) {
        EffectInstance fx;
        fx.type = "blur";
        fx.params["radius"] = 1.5;
        clip->effects.push_back(fx);
        clip->params["opacity"].defaultValue = 1.0;
        clip->params["opacity"].insert(0, 1.0);
        clip->params["opacity"].insert(secondsToUs(2.0), 0.6);
    }
    timeline::addClip(*seq, aId, audAsset, 0, 0, secondsToUs(2.0), ctx.project);
    std::string projPath = args[2] + "/sample.vier.json";
    if (!saveProjectOf(ctx, projPath)) return 1;
    std::printf("sample project: %s\n", projPath.c_str());
    return 0;
}

void printHelp() {
    std::printf(
        "VIER %s — non-linear video editor (headless CLI)\n\n"
        "Commands:\n"
        "  new <project.vier.json> [--name N]\n"
        "  probe <media...>\n"
        "  import <project> <media...>\n"
        "  info <project>\n"
        "  add-clip <project> <assetId> <track> --at <sec> --dur <sec> [--in <sec>] [--speed <x>]\n"
        "  render-frame <project> <out.ppm> [--time <sec>] [--width N --height N]\n"
        "  export <project> <out> --preset <id> [--start <sec> --end <sec>]\n"
        "  presets\n"
        "  subtitles <in.srt|vtt|ass> <out.srt|vtt|ass>\n"
        "  waveform <audio> [--buckets N]\n"
        "  sample <directory>   create a self-contained sample project\n"
        "  version\n\n"
        "The Qt GUI is the separate vier_gui binary (built when Qt6 is available).\n",
        "0.1.0");
}

} // namespace

int main(int argc, char** argv) {
    Logger::instance().setLevel(LogLevel::Warn);
    std::vector<std::string> args(argv, argv + argc);
    if (args.size() < 2) { printHelp(); return 0; }
    const std::string& cmd = args[1];
    if (cmd == "help" || cmd == "--help" || cmd == "-h") { printHelp(); return 0; }
    if (cmd == "version" || cmd == "--version") { std::printf("VIER 0.1.0\n"); return 0; }
    if (cmd == "new") return cmdNew(args);
    if (cmd == "probe") return cmdProbe(args);
    if (cmd == "import") return cmdImport(args);
    if (cmd == "info") return cmdInfo(args);
    if (cmd == "add-clip") return cmdAddClip(args);
    if (cmd == "render-frame") return cmdRenderFrame(args);
    if (cmd == "export") return cmdExport(args);
    if (cmd == "presets") return cmdPresets(args);
    if (cmd == "subtitles") return cmdSubtitles(args);
    if (cmd == "waveform") return cmdWaveform(args);
    if (cmd == "sample") return cmdSample(args);
    std::fprintf(stderr, "unknown command: %s\n", cmd.c_str());
    printHelp();
    return 2;
}
