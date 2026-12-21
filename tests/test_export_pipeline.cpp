// Generated with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
// Phase 13 tests: export renderer (GPU compositor + PBO ring vs CPU
// reference), hardware encoder selection/fallback and the multithreaded
// export pipeline (cancel, pause, fallback, stress).
#include "harness.hpp"

#include "../export/src/render_backend.hpp"
#include "vier/core/timeline.hpp"
#include "vier/export/exporter.hpp"
#include "vier/export/hardware_encoders.hpp"
#include "vier/export/presets.hpp"
#include "vier/media/media.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace vier;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& name) {
        path = fs::temp_directory_path() / name;
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

struct FrameDiff {
    bool sizeMatch = false;
    int maxDiff = 0;
    double meanDiff = 0.0;
};

FrameDiff diffFrames(const Frame& a, const Frame& b) {
    FrameDiff d;
    d.sizeMatch = a.width == b.width && a.height == b.height;
    if (!d.sizeMatch) return d;
    long long sum = 0;
    long long n = 0;
    for (std::size_t i = 0; i < a.rgba.size(); ++i) {
        int diff = std::abs(static_cast<int>(a.rgba[i]) - static_cast<int>(b.rgba[i]));
        if (diff > d.maxDiff) d.maxDiff = diff;
        sum += diff;
        ++n;
    }
    d.meanDiff = n > 0 ? static_cast<double>(sum) / static_cast<double>(n) : 0.0;
    return d;
}

void checkGolden(const Frame& gpu, const Frame& cpu, const std::string& what) {
    FrameDiff d = diffFrames(gpu, cpu);
    std::printf("  [golden] %s: size=%s max=%d mean=%.3f\n", what.c_str(),
                d.sizeMatch ? "ok" : "MISMATCH", d.maxDiff, d.meanDiff);
    CHECK(d.sizeMatch);
    if (!d.sizeMatch) return;
    CHECK(d.maxDiff <= 4);
    CHECK(d.meanDiff <= 1.0);
}

double avgChannel(const Frame& f, int ch) {
    double sum = 0.0;
    std::size_t n = 0;
    for (std::size_t i = static_cast<std::size_t>(ch); i < f.rgba.size(); i += 4) {
        sum += f.rgba[i];
        ++n;
    }
    return n ? sum / static_cast<double>(n) : 0.0;
}

Project makeSmallProject(Us clipDur, Rational fps = Rational{30, 1}) {
    Project p = Project::createDefault("P");
    Sequence* seq = p.activeSequence();
    seq->width = 96;
    seq->height = 64;
    seq->fps = fps;
    MediaAsset img;
    img.id = p.newId("asset");
    img.kind = MediaKind::Image;
    img.path = "still.ppm";
    img.width = 96;
    img.height = 64;
    p.assets.push_back(img);
    MediaAsset aud;
    aud.id = p.newId("asset");
    aud.kind = MediaKind::Audio;
    aud.path = "tone.wav";
    p.assets.push_back(aud);
    timeline::addClip(*seq, seq->tracks[0].id, img.id, 0, 0, clipDur, p);
    timeline::addClip(*seq, seq->tracks[2].id, aud.id, 0, 0, clipDur, p);
    return p;
}

FrameProvider gradientProvider(const std::string& imgId, int delayMs = 0) {
    return [imgId, delayMs](const MediaAsset& a, Us, int w, int h) -> std::optional<Frame> {
        if (delayMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
        if (a.id == imgId) return Frame::gradient(w, h);
        return std::nullopt;
    };
}

AudioProvider silentAudioProvider() {
    return [](const MediaAsset&, Us startUs, Us endUs, int sampleRate, int channels) -> std::optional<AudioBuffer> {
        if (endUs <= startUs) return std::nullopt;
        AudioBuffer b;
        b.sampleRate = sampleRate;
        b.channels = channels;
        std::size_t frames = static_cast<std::size_t>(usToSeconds(endUs - startUs) * sampleRate);
        b.samples.assign(frames * static_cast<std::size_t>(std::max(1, channels)), 0.05f);
        return b;
    };
}

#ifdef VIER_HAS_FFMPEG
ExportPreset smallPreset(const std::string& codec = "h264") {
    ExportPreset p;
    p.id = "test_small";
    p.name = "Test small";
    p.container = "mp4";
    p.videoCodec = codec;
    p.audioCodec = "aac";
    p.width = 96;
    p.height = 64;
    p.fps = Rational{30, 1};
    p.videoBitrateKbps = 2000;
    p.audioBitrateKbps = 128;
    return p;
}

const EncoderCapability* findCap(const std::vector<EncoderCapability>& caps, const std::string& name) {
    for (const auto& c : caps)
        if (c.encoderName == name) return &c;
    return nullptr;
}

std::string firstAvailableH264(const std::vector<EncoderCapability>& caps) {
    for (const char* n : {"h264_nvenc", "h264_qsv", "h264_amf"}) {
        const EncoderCapability* c = findCap(caps, n);
        if (c && c->available) return n;
    }
    return {};
}
#endif

// Golden scene: gradient background + color-graded/blended/masked/transformed
// layer with ported effects, a generated title layer (CPU interop effect), a
// second clip with a dissolve transition, and a subtitle clip. Exercises every
// branch of the GPU compositor and its CPU fallback in one export.
struct GoldenFixture {
    TempDir dir{"vier_export_golden_test"};
    Project p;
    std::string bgId, fgId;
    FrameProvider provider;

    GoldenFixture() : p(Project::createDefault("Golden")) {
        fs::path srt = dir.path / "subs.srt";
        {
            std::ofstream out(srt);
            out << "1\n00:00:00,000 --> 00:00:02,000\nVIER EXPORT\n";
        }
        Sequence* seq = p.activeSequence();
        seq->width = 96;
        seq->height = 72;
        seq->fps = Rational{10, 1};
        MediaAsset bg;
        bg.id = p.newId("asset");
        bg.kind = MediaKind::Image;
        bg.path = (dir.path / "bg.ppm").string();
        p.assets.push_back(bg);
        MediaAsset fg;
        fg.id = p.newId("asset");
        fg.kind = MediaKind::Image;
        fg.path = (dir.path / "fg.ppm").string();
        p.assets.push_back(fg);
        MediaAsset sub;
        sub.id = p.newId("asset");
        sub.kind = MediaKind::Subtitle;
        sub.path = srt.string();
        p.assets.push_back(sub);
        bgId = bg.id;
        fgId = fg.id;
        std::string v1 = seq->tracks[0].id;
        std::string v2 = seq->tracks[1].id;
        std::string cc = seq->tracks[4].id;
        timeline::addClip(*seq, v1, bgId, 0, 0, secondsToUs(2), p);
        std::string c2 = timeline::addClip(*seq, v2, fgId, 0, 0, secondsToUs(1), p);
        std::string c2b = timeline::addClip(*seq, v2, fgId, secondsToUs(1), 0, secondsToUs(1), p);
        if (Clip* fgClip = seq->findClip(c2)) {
            fgClip->blend = BlendMode::Multiply;
            fgClip->opacity = 0.85;
            fgClip->mask.shape = Mask::Shape::Rectangle;
            fgClip->mask.x = 0.1;
            fgClip->mask.y = 0.1;
            fgClip->mask.w = 0.8;
            fgClip->mask.h = 0.8;
            fgClip->mask.feather = 0.08;
            fgClip->params["transform.scale"].insert(0, 0.9, Easing::Linear);
            fgClip->params["transform.rotation"].insert(0, 6.0, Easing::Linear);
            EffectInstance bc;
            bc.type = "brightness_contrast";
            bc.params["brightness"] = 0.05;
            bc.params["contrast"] = 1.1;
            EffectInstance sat;
            sat.type = "saturation";
            sat.params["amount"] = 1.2;
            sat.params["hue"] = 12.0;
            EffectInstance vig;
            vig.type = "vignette";
            vig.params["strength"] = 0.3;
            fgClip->effects = {bc, sat, vig};
        }
        if (!c2.empty() && !c2b.empty()) {
            timeline::addTransition(*seq, v2, c2, c2b, "dissolve", secondsToUs(1.0), secondsToUs(0.4), p);
        }
        std::string v3 = timeline::addTrack(*seq, TrackKind::Video, "V3", p);
        std::string c3 = timeline::addClip(*seq, v3, "", 0, 0, secondsToUs(2), p);
        if (Clip* titleClip = seq->findClip(c3)) {
            EffectInstance title;
            title.type = "title";
            title.paramsStr["text"] = "VIER";
            title.paramsStr["preset"] = "fade";
            title.params["progress"] = 1.0;
            title.params["font_scale"] = 2.0;
            titleClip->effects.push_back(title);
        }
        // Subtitle clip only on the tail so the GPU path is used before it.
        timeline::addClip(*seq, cc, sub.id, secondsToUs(1.5), 0, secondsToUs(0.5), p);
        provider = [this](const MediaAsset& a, Us, int w, int h) -> std::optional<Frame> {
            if (a.id == bgId) return Frame::gradient(w, h);
            if (a.id == fgId) return Frame::solid(w, h, 220, 100, 60, 255);
            return std::nullopt;
        };
    }
};

} // namespace

TEST_CASE(export_renderer_cpu_pipeline_order_and_force) {
    Project p = makeSmallProject(secondsToUs(1), Rational{10, 1});
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;

    p.preferences["export_force_cpu"] = "1";
    CHECK(projectForcesCpuExport(p));
    {
        ExportRenderer r(p, false);
        CHECK(!r.gpuActive());
        CHECK(r.backendName().find("cpu (forced by project preference export_force_cpu)") == 0);
    }
    p.preferences["export_force_cpu"] = "0";
    CHECK(!projectForcesCpuExport(p));
    p.preferences.erase("export_force_cpu");

    ExportRenderer r(p, true);
    CHECK(!r.gpuActive());
    CHECK(r.backendName().find("cpu (forced by export options)") == 0);

    FrameProvider prov = [imgId](const MediaAsset& a, Us srcUs, int w, int h) -> std::optional<Frame> {
        if (a.id != imgId) return std::nullopt;
        int idx = static_cast<int>(srcUs / 100000);
        return Frame::solid(w, h, static_cast<std::uint8_t>(40 + idx * 40), 90, 140, 255);
    };
    Frame sync0 = r.render(*seq, 0, prov, 96, 64);
    CHECK_NEAR(avgChannel(sync0, 0), 40.0, 1.5);

    r.beginPipelined();
    const int N = 5;
    for (int i = 0; i < N; ++i)
        r.submitPipelined(*seq, static_cast<Us>(i) * 100000, prov, 96, 64);
    CHECK_EQ(r.pendingPipelined(), N);
    for (int i = 0; i < N; ++i) {
        Frame f;
        CHECK(r.collectPipelined(f));
        CHECK_EQ(f.width, 96);
        CHECK_EQ(f.height, 64);
        CHECK_NEAR(avgChannel(f, 0), 40.0 + i * 40.0, 1.5);
        CHECK_NEAR(avgChannel(f, 1), 90.0, 1.5);
    }
    Frame none;
    CHECK(!r.collectPipelined(none));
    r.endPipelined();
    CHECK_EQ(r.pendingPipelined(), 0);
}

TEST_CASE(export_gpu_matches_cpu_golden) {
    GoldenFixture g;
    Sequence* seq = g.p.activeSequence();
    ExportRenderer gpu(g.p, false);
    if (!gpu.gpuActive()) SKIP("no device (OpenGL compositor unavailable: " + gpu.backendName() + ")");
    ExportRenderer cpu(g.p, true);
    CHECK(cpu.backendName().find("cpu (forced") == 0);

    // Synchronous render covers the plain GPU path, a transition (GPU falls
    // back to CPU for the frame) and subtitle burn-in (also CPU fallback).
    const std::array<Us, 4> syncTimes = {secondsToUs(0.2), secondsToUs(0.5), secondsToUs(1.15), secondsToUs(1.7)};
    for (Us t : syncTimes) {
        Frame gf = gpu.render(*seq, t, g.provider, 96, 72);
        Frame cf = cpu.render(*seq, t, g.provider, 96, 72);
        char label[64];
        std::snprintf(label, sizeof(label), "sync t=%.2fs", usToSeconds(t));
        checkGolden(gf, cf, label);
    }

    // Pipelined render: bursts larger than the 3-slot PBO ring must keep the
    // frames in submission order and must not let a later frame overwrite an
    // in-flight readback (output textures are ring-per-slot).
    const std::array<Us, 8> pipeTimes = {0,           secondsToUs(0.1), secondsToUs(0.2),
                                         secondsToUs(0.3), secondsToUs(1.15), secondsToUs(1.3),
                                         secondsToUs(1.7), secondsToUs(0.9)};
    gpu.beginPipelined();
    for (int i = 0; i < 4; ++i) gpu.submitPipelined(*seq, pipeTimes[static_cast<std::size_t>(i)], g.provider, 96, 72);
    for (int i = 0; i < 4; ++i) {
        Frame out;
        CHECK(gpu.collectPipelined(out));
        char label[64];
        std::snprintf(label, sizeof(label), "pipelined#%d t=%.2fs", i, usToSeconds(pipeTimes[static_cast<std::size_t>(i)]));
        checkGolden(out, cpu.render(*seq, pipeTimes[static_cast<std::size_t>(i)], g.provider, 96, 72), label);
    }
    for (int i = 4; i < 8; ++i) gpu.submitPipelined(*seq, pipeTimes[static_cast<std::size_t>(i)], g.provider, 96, 72);
    for (int i = 4; i < 8; ++i) {
        Frame out;
        CHECK(gpu.collectPipelined(out));
        char label[64];
        std::snprintf(label, sizeof(label), "pipelined#%d t=%.2fs", i, usToSeconds(pipeTimes[static_cast<std::size_t>(i)]));
        checkGolden(out, cpu.render(*seq, pipeTimes[static_cast<std::size_t>(i)], g.provider, 96, 72), label);
    }
    gpu.endPipelined();
    CHECK_EQ(gpu.pendingPipelined(), 0);
}

#ifdef VIER_HAS_FFMPEG

TEST_CASE(export_encoder_probe_capabilities) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    CHECK_EQ(caps.size(), std::size_t{9});
    int available = 0;
    std::string summary;
    for (const auto& c : caps) {
        CHECK(!c.encoderName.empty());
        CHECK(isHardwareEncoder(c.encoderName));
        CHECK(isHardwareCodec(c.codec));
        CHECK(c.vendor != EncoderVendor::Software);
        if (c.compiledIn) {
            if (c.available) {
                ++available;
                CHECK_EQ(c.detail, std::string("ok"));
            } else {
                CHECK(!c.detail.empty());
                CHECK(c.detail != "ok");
            }
        } else {
            CHECK(!c.available);
        }
        summary += " " + c.encoderName + "=" +
                   (c.available ? std::string("ok")
                                : (c.compiledIn ? "unavailable: " + c.detail : std::string("not-compiled")));
    }
    std::printf("  [probe]%s\n", summary.c_str());
    std::printf("  [probe] %d of %zu hardware encoders available on this machine\n", available, caps.size());
    auto cached = cachedEncoderCapabilities();
    CHECK_EQ(cached.size(), caps.size());
    CHECK(!isHardwareCodec("prores"));
    CHECK(!isHardwareCodec("vp9"));
    CHECK(!isHardwareEncoder("libx264"));
    CHECK(isHardwareEncoder("hevc_qsv"));
    CHECK(isHardwareEncoder("av1_amf"));
}

TEST_CASE(export_encoder_lazy_plan_and_software_choice) {
    clearEncoderTestHooks();
    resetEncoderProbeCacheForTest();
    EncoderPlan autoPlan = planVideoEncoder("h264", "auto");
    CHECK(!autoPlan.candidates.empty());
    CHECK_EQ(autoPlan.chosen, autoPlan.candidates.front());
    CHECK(autoPlan.warning.empty());
    CHECK_EQ(autoPlan.chosenIsHardware, isHardwareEncoder(autoPlan.chosen));
    // Auto selection only probes H.264 encoders, stopping at the first
    // available hardware one (never probes all nine encoders).
    auto lazyCaps = cachedEncoderCapabilities();
    CHECK(lazyCaps.size() <= std::size_t{3});
    for (const auto& c : lazyCaps) CHECK_EQ(c.codec, std::string("h264"));
    if (autoPlan.chosenIsHardware) {
        CHECK(!isHardwareEncoder(autoPlan.candidates.back()));
        for (const auto& n : autoPlan.candidates) {
            if (!isHardwareEncoder(n)) CHECK(n.find("264") != std::string::npos);
        }
    }
    // "software" never probes hardware and never selects it.
    const std::size_t before = cachedEncoderCapabilities().size();
    EncoderPlan sw = planVideoEncoder("h264", "software");
    CHECK(!sw.chosen.empty());
    CHECK(!sw.chosenIsHardware);
    CHECK(!sw.candidates.empty());
    CHECK_EQ(sw.chosen, sw.candidates.front());
    for (const auto& n : sw.candidates) CHECK(!isHardwareEncoder(n));
    CHECK(sw.warning.empty());
    CHECK_EQ(cachedEncoderCapabilities().size(), before);
    // Codecs without a hardware path keep their software encoders.
    CHECK_EQ(planVideoEncoder("prores", "auto").chosen, std::string("prores_ks"));
    CHECK_EQ(planVideoEncoder("dnxhr", "auto").chosen, std::string("dnxhd"));
    CHECK_EQ(planVideoEncoder("vp9", "auto").chosen, std::string("libvpx-vp9"));
    CHECK_EQ(planVideoEncoder("gif", "auto").chosen, std::string("gif"));
    resetEncoderProbeCacheForTest();
}

TEST_CASE(export_encoder_auto_prefers_hardware) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    std::string expected = firstAvailableH264(caps);
    if (expected.empty()) SKIP("no device (no hardware H.264 encoder available)");
    EncoderPlan plan = planVideoEncoder("h264", "auto");
    CHECK_EQ(plan.chosen, expected);
    CHECK(plan.chosenIsHardware);
    CHECK_EQ(plan.candidates.front(), expected);
    CHECK(plan.warning.empty());
    CHECK(!plan.candidates.empty());
    CHECK(!isHardwareEncoder(plan.candidates.back()));
    EncoderPlan explicitPlan = planVideoEncoder("h264", expected);
    CHECK_EQ(explicitPlan.chosen, expected);
    CHECK_EQ(explicitPlan.candidates.front(), expected);
    CHECK(explicitPlan.chosenIsHardware);
    CHECK(explicitPlan.warning.empty());
    std::string hevcExpected;
    for (const char* n : {"hevc_nvenc", "hevc_qsv", "hevc_amf"}) {
        const EncoderCapability* c = findCap(caps, n);
        if (c && c->available) {
            hevcExpected = n;
            break;
        }
    }
    if (!hevcExpected.empty()) {
        EncoderPlan hp = planVideoEncoder("hevc", "auto");
        CHECK_EQ(hp.chosen, hevcExpected);
        CHECK(hp.chosenIsHardware);
    } else {
        EncoderPlan hp = planVideoEncoder("hevc", "auto");
        CHECK(!hp.chosenIsHardware);
        CHECK(!hp.candidates.empty());
    }
    std::printf("  [plan] h264 auto -> %s (requested %s)\n", plan.chosen.c_str(), expected.c_str());
}

TEST_CASE(export_encoder_unavailable_request_warns) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    std::string unavailable;
    for (const auto& c : caps) {
        if (c.codec == "h264" && c.compiledIn && !c.available) {
            unavailable = c.encoderName;
            break;
        }
    }
    if (unavailable.empty()) {
        for (const auto& c : caps) {
            if (c.codec == "h264" && !c.available) {
                unavailable = c.encoderName;
                break;
            }
        }
    }
    if (unavailable.empty()) SKIP("no unavailable hardware H.264 encoder to request on this device");
    EncoderPlan plan = planVideoEncoder("h264", unavailable);
    CHECK(!plan.warning.empty());
    CHECK(plan.warning.find(unavailable) != std::string::npos);
    CHECK(plan.warning.find("unavailable") != std::string::npos);
    CHECK(plan.chosen != unavailable);
    CHECK(!plan.candidates.empty());
    CHECK_EQ(plan.chosen, plan.candidates.front());
    CHECK_EQ(plan.chosenIsHardware, isHardwareEncoder(plan.chosen));
    std::printf("  [plan] requested unavailable '%s' -> using '%s'\n", unavailable.c_str(), plan.chosen.c_str());
    std::printf("  [plan] warning: %s\n", plan.warning.c_str());
    // Requesting an encoder for the wrong codec is rejected with a warning.
    EncoderPlan cross = planVideoEncoder("hevc", "h264_nvenc");
    CHECK(!cross.warning.empty());
    CHECK(cross.chosen != "h264_nvenc");
    CHECK(!cross.candidates.empty());
    // Requesting a nonexistent encoder is rejected with a warning.
    EncoderPlan bogus = planVideoEncoder("h264", "h264_does_not_exist");
    CHECK(!bogus.warning.empty());
    CHECK(bogus.warning.find("h264_does_not_exist") != std::string::npos);
    CHECK(bogus.chosen != "h264_does_not_exist");
}

TEST_CASE(export_encoder_probe_failure_injection_falls_back) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    std::string hw = firstAvailableH264(caps);
    if (hw.empty()) SKIP("no device (no hardware H.264 encoder available)");
    std::string expectedNext;
    for (const char* n : {"h264_nvenc", "h264_qsv", "h264_amf"}) {
        if (hw == n) continue;
        const EncoderCapability* c = findCap(caps, n);
        if (c && c->available) {
            expectedNext = n;
            break;
        }
    }
    const std::string softwareFallback = planVideoEncoder("h264", "software").chosen;
    setEncoderProbeFailureForTest(hw, true);
    CHECK(encoderProbeFailureInjected(hw));
    EncoderPlan plan = planVideoEncoder("h264", "auto");
    CHECK(plan.chosen != hw);
    CHECK_EQ(plan.chosen, expectedNext.empty() ? softwareFallback : expectedNext);
    CHECK_EQ(plan.chosen, plan.candidates.front());
    CHECK(plan.warning.empty());
    CHECK(std::find(plan.candidates.begin(), plan.candidates.end(), hw) == plan.candidates.end());
    EncoderPlan explicitPlan = planVideoEncoder("h264", hw);
    CHECK(!explicitPlan.warning.empty());
    CHECK(explicitPlan.warning.find(hw) != std::string::npos);
    CHECK(explicitPlan.chosen != hw);
    CHECK_EQ(explicitPlan.chosen, plan.chosen);
    setEncoderProbeFailureForTest(hw, false);
    CHECK(!encoderProbeFailureInjected(hw));
    EncoderPlan restored = planVideoEncoder("h264", "auto");
    CHECK_EQ(restored.chosen, hw);
    clearEncoderTestHooks();
    std::printf("  [inject] %s probe failure -> auto chose %s\n", hw.c_str(), plan.chosen.c_str());
}

TEST_CASE(export_software_pipeline_succeeds) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_sw_test");
    Project p = makeSmallProject(secondsToUs(0.5));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = "software";
    job.forceCpuCompositor = true;
    std::string out = (dir.path / "sw.mp4").string();
    ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(0.4), out,
                                      gradientProvider(imgId), silentAudioProvider(), {}, job);
    CHECK(r.success);
    CHECK(!r.cancelled);
    CHECK_EQ(r.encoderUsed, std::string("libx264"));
    CHECK(r.compositorUsed.find("cpu (forced by export options)") == 0);
    CHECK_EQ(r.framesWritten, 12);
    CHECK(fs::exists(out));
    CHECK(fs::file_size(out) > 500);
    MediaAsset probed = probeAsset(out);
    CHECK_EQ(probed.width, 96);
    CHECK_EQ(probed.height, 64);

    // The project preference also forces the CPU compositor through the
    // service path (ExportService::exportSequence).
    Project pref = makeSmallProject(secondsToUs(0.5));
    pref.preferences["export_force_cpu"] = "1";
    Sequence* pseq = pref.activeSequence();
    std::string pimg = pseq->clips[0].assetId;
    ExportJob pjob;
    pjob.encoder = "software";
    pjob.outputPath = (dir.path / "pref.gif").string();
    pjob.presetId = "gif";
    pjob.rangeEndUs = secondsToUs(0.4);
    ExportService svc;
    ExportResult pr = svc.exportSequence(pref, pjob, gradientProvider(pimg), silentAudioProvider());
    CHECK(pr.success);
    CHECK(pr.compositorUsed.find("cpu (forced by project preference export_force_cpu)") == 0);
    CHECK(strcmp(pr.encoderUsed.c_str(), "gif") == 0);
    CHECK(fs::exists(pjob.outputPath));
}

TEST_CASE(export_midjob_software_failure_removes_partial) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_midjob_sw_test");
    Project p = makeSmallProject(secondsToUs(0.5));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = "software";
    job.forceCpuCompositor = true;
    std::string out = (dir.path / "fail.mp4").string();
    setEncoderMidJobFailureForTest("libx264", 2);
    CHECK(encoderMidJobFailureInjected("libx264", 2));
    ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(0.4), out,
                                      gradientProvider(imgId), silentAudioProvider(), {}, job);
    clearEncoderTestHooks();
    CHECK(!r.success);
    CHECK(!r.cancelled);
    CHECK(!r.error.empty());
    CHECK(r.encoderUsed.empty());
    CHECK(!fs::exists(out));
    std::printf("  [error] injected mid-job failure -> %s (partial removed)\n", r.error.c_str());
}

TEST_CASE(export_midjob_hardware_failure_falls_back_to_software) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    std::string hw = firstAvailableH264(caps);
    if (hw.empty()) SKIP("no device (no hardware H.264 encoder available)");
    // Fallback order after the chosen hardware encoder: the next available
    // hardware encoder (NVENC -> QSV -> AMF), else the software encoder.
    std::string expected;
    for (const char* n : {"h264_nvenc", "h264_qsv", "h264_amf"}) {
        if (hw == n) continue;
        const EncoderCapability* c = findCap(caps, n);
        if (c && c->available) {
            expected = n;
            break;
        }
    }
    if (expected.empty()) expected = "libx264";
    TempDir dir("vier_export_midjob_hw_test");
    Project p = makeSmallProject(secondsToUs(0.5));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = "auto";
    job.forceCpuCompositor = true;
    std::string out = (dir.path / "hwfb.mp4").string();
    setEncoderMidJobFailureForTest(hw, 2);
    ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(0.4), out,
                                      gradientProvider(imgId), silentAudioProvider(), {}, job);
    clearEncoderTestHooks();
    CHECK(r.success);
    CHECK_EQ(r.encoderUsed, expected);
    CHECK(r.encoderUsed != hw);
    CHECK(r.warning.find("encoder fallback") != std::string::npos);
    CHECK(r.warning.find("-> " + expected) != std::string::npos);
    CHECK_EQ(r.framesWritten, 12);
    CHECK(fs::exists(out));
    CHECK(fs::file_size(out) > 500);
    std::printf("  [fallback] %s mid-job failure -> %s; warning: %s\n", hw.c_str(),
                r.encoderUsed.c_str(), r.warning.c_str());
}

TEST_CASE(export_encoder_unavailable_request_export_warns) {
    clearEncoderTestHooks();
    auto caps = probeHardwareEncoders(false);
    std::string unavailable;
    for (const auto& c : caps) {
        if (c.codec == "h264" && !c.available) {
            unavailable = c.encoderName;
            break;
        }
    }
    if (unavailable.empty()) SKIP("no unavailable hardware H.264 encoder to request on this device");
    TempDir dir("vier_export_unavail_test");
    Project p = makeSmallProject(secondsToUs(0.5));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = unavailable;
    job.forceCpuCompositor = true;
    std::string out = (dir.path / "unavail.mp4").string();
    ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(0.2), out,
                                      gradientProvider(imgId), silentAudioProvider(), {}, job);
    CHECK(r.success);
    CHECK(r.encoderUsed != unavailable);
    CHECK(!r.encoderUsed.empty());
    CHECK(r.warning.find("unavailable") != std::string::npos);
    CHECK(r.warning.find(unavailable) != std::string::npos);
    CHECK(fs::exists(out));
    std::printf("  [warning] requested %s -> %s; warning: %s\n", unavailable.c_str(),
                r.encoderUsed.c_str(), r.warning.c_str());
}

TEST_CASE(export_rate_control_options) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_rc_test");
    Project p = makeSmallProject(secondsToUs(0.5));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    struct Case {
        const char* rc;
        int bitrate;
        int quality;
    };
    const Case cases[] = {{"cq", 0, 30}, {"cbr", 1500, -1}, {"vbr", 1500, -1}};
    for (const auto& c : cases) {
        ExportJob job;
        job.encoder = "software";
        job.forceCpuCompositor = true;
        job.rateControl = c.rc;
        job.bitrateKbps = c.bitrate;
        job.quality = c.quality;
        std::string out = (dir.path / (std::string("rc_") + c.rc + ".mp4")).string();
        ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(0.2), out,
                                          gradientProvider(imgId), silentAudioProvider(), {}, job);
        if (!r.success) std::printf("  [rate-control] %s failed: %s\n", c.rc, r.error.c_str());
        CHECK(r.success);
        CHECK_EQ(r.encoderUsed, std::string("libx264"));
        CHECK(fs::exists(out));
    }
}

TEST_CASE(export_pipeline_cancel_removes_partial) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_cancel_test");
    Project p = makeSmallProject(secondsToUs(2.0));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = "software";
    job.forceCpuCompositor = true;
    auto ctrl = std::make_shared<ExportControl>();
    job.control = ctrl;
    std::string out = (dir.path / "cancel.mp4").string();
    FrameProvider prov = gradientProvider(imgId, 5);
    ExportResult r;
    std::thread th([&] {
        r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(2.0), out, prov,
                             silentAudioProvider(), {}, job);
    });
    for (int i = 0; i < 200 && !ctrl->isCancelled(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if (i >= 3) ctrl->requestCancel();
    }
    th.join();
    CHECK(ctrl->isCancelled());
    CHECK(r.cancelled);
    CHECK(!r.success);
    CHECK(!fs::exists(out));
    std::printf("  [cancel] success=%d cancelled=%d error=%s\n", r.success ? 1 : 0, r.cancelled ? 1 : 0,
                r.error.c_str());
}

TEST_CASE(export_pipeline_pause_and_resume) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_pause_test");
    Project p = makeSmallProject(secondsToUs(1.0));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    ExportJob job;
    job.encoder = "software";
    job.forceCpuCompositor = true;
    auto ctrl = std::make_shared<ExportControl>();
    job.control = ctrl;
    std::atomic<int> progressCalls{0};
    std::atomic<int> submitted{0};
    FrameProvider base = gradientProvider(imgId, 2);
    FrameProvider prov = [&](const MediaAsset& a, Us us, int w, int h) -> std::optional<Frame> {
        submitted.fetch_add(1);
        return base(a, us, w, h);
    };
    std::string out = (dir.path / "pause.mp4").string();
    ExportResult r;
    std::atomic<bool> finished{false};
    std::thread th([&] {
        r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(1.0), out, prov,
                             silentAudioProvider(), [&](double) { progressCalls.fetch_add(1); }, job);
        finished.store(true);
    });
    for (int i = 0; i < 800 && submitted.load() < 4 && !finished.load(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(submitted.load() >= 4);
    CHECK(!finished.load());
    ctrl->setPaused(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const int frozenProgress = progressCalls.load();
    const int frozenSubmitted = submitted.load();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    CHECK_EQ(progressCalls.load(), frozenProgress);
    CHECK_EQ(submitted.load(), frozenSubmitted);
    CHECK(!finished.load());
    ctrl->setPaused(false);
    th.join();
    CHECK(r.success);
    CHECK_EQ(r.framesWritten, 30);
    CHECK(fs::exists(out));
    std::printf("  [pause] paused at %d/%d rendered frames, resumed and finished %d frames\n",
                frozenProgress, frozenSubmitted, r.framesWritten);
}

TEST_CASE(export_pipeline_stress_delays_and_random_cancel) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_stress_test");
    Project p = makeSmallProject(secondsToUs(1.0));
    Sequence* seq = p.activeSequence();
    std::string imgId = seq->clips[0].assetId;
    struct Rng {
        std::uint32_t s;
        std::uint32_t next() {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return s;
        }
    };
    auto rng = std::make_shared<Rng>(Rng{0x13579bdfu});
    auto rngMutex = std::make_shared<std::mutex>();
    FrameProvider base = gradientProvider(imgId, 0);
    FrameProvider prov = [&, rng, rngMutex](const MediaAsset& a, Us us, int w, int h) -> std::optional<Frame> {
        int delay = 0;
        {
            std::lock_guard<std::mutex> lk(*rngMutex);
            delay = static_cast<int>(rng->next() % 4);
        }
        if (delay > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        return base(a, us, w, h);
    };
    AudioProvider ap = [rng, rngMutex](const MediaAsset& a, Us s, Us e, int sr, int ch) -> std::optional<AudioBuffer> {
        int delay = 0;
        {
            std::lock_guard<std::mutex> lk(*rngMutex);
            delay = static_cast<int>(rng->next() % 3);
        }
        if (delay > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        return silentAudioProvider()(a, s, e, sr, ch);
    };
    for (int run = 0; run < 3; ++run) {
        ExportJob job;
        job.encoder = "software";
        job.forceCpuCompositor = true;
        std::string out = (dir.path / ("stress_" + std::to_string(run) + ".mp4")).string();
        ExportResult r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(1.0), out, prov, ap, {},
                                          job);
        CHECK(r.success);
        CHECK_EQ(r.framesWritten, 30);
        CHECK(fs::exists(out));
        CHECK(fs::file_size(out) > 500);
    }
    for (int run = 0; run < 4; ++run) {
        ExportJob job;
        job.encoder = "software";
        job.forceCpuCompositor = true;
        auto ctrl = std::make_shared<ExportControl>();
        job.control = ctrl;
        std::string out = (dir.path / ("randcancel_" + std::to_string(run) + ".mp4")).string();
        ExportResult r;
        std::thread th([&] {
            r = exportWithFfmpeg(p, *seq, smallPreset("h264"), 0, secondsToUs(1.0), out, prov, ap, {}, job);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(5 + run * 12));
        ctrl->requestCancel();
        th.join();
        if (r.success) {
            CHECK(fs::exists(out));
            CHECK_EQ(r.framesWritten, 30);
        } else {
            CHECK(r.cancelled);
            CHECK(!fs::exists(out));
        }
        std::printf("  [stress] cancel run %d -> %s\n", run, r.success ? "completed before cancel" : "cancelled, no partial");
    }
}

TEST_CASE(export_queue_cancel_and_shutdown_paused) {
    clearEncoderTestHooks();
    TempDir dir("vier_export_queue_test");
    Project p = makeSmallProject(secondsToUs(1.0));
    std::string imgId = p.activeSequence()->clips[0].assetId;
    struct Latch {
        std::mutex m;
        std::condition_variable cv;
        bool entered = false;
        bool release = false;
        bool waitEntered(int ms) {
            std::unique_lock<std::mutex> lk(m);
            return cv.wait_for(lk, std::chrono::milliseconds(ms), [&] { return entered; });
        }
        void setEntered() {
            {
                std::lock_guard<std::mutex> lk(m);
                entered = true;
            }
            cv.notify_all();
        }
        void waitRelease() {
            std::unique_lock<std::mutex> lk(m);
            cv.wait(lk, [&] { return release; });
        }
        void releaseAll() {
            {
                std::lock_guard<std::mutex> lk(m);
                release = true;
            }
            cv.notify_all();
        }
    };
    auto makeFactory = [imgId](const std::shared_ptr<Latch>& latch) {
        return [imgId, latch](const Project&, FrameProvider& fp, AudioProvider& ap) {
            fp = [imgId, latch](const MediaAsset& a, Us, int w, int h) -> std::optional<Frame> {
                latch->setEntered();
                latch->waitRelease();
                if (a.id != imgId) return std::nullopt;
                return Frame::solid(w, h, 60, 80, 100, 255);
            };
            ap = [](const MediaAsset&, Us, Us, int, int) -> std::optional<AudioBuffer> { return std::nullopt; };
        };
    };
    auto waitState = [](ExportQueue& queue, const std::string& id) {
        ExportJobState state = ExportJobState::Queued;
        for (int i = 0; i < 1200; ++i) {
            bool terminal = false;
            for (const auto& q : queue.jobs()) {
                if (q.job.id != id) continue;
                state = q.state;
                terminal = state == ExportJobState::Done || state == ExportJobState::Failed ||
                           state == ExportJobState::Cancelled;
            }
            if (terminal) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return state;
    };

    // 1) Cancelling a running job stops it and removes the partial file.
    {
        auto latch = std::make_shared<Latch>();
        ExportQueue queue;
        queue.start(p, makeFactory(latch));
        ExportJob job;
        job.id = "cancel-me";
        job.presetId = "gif";
        job.outputPath = (dir.path / "q_cancel.gif").string();
        queue.submit(job);
        CHECK(latch->waitEntered(5000));
        CHECK(queue.cancel("cancel-me"));
        latch->releaseAll();
        CHECK(waitState(queue, "cancel-me") == ExportJobState::Cancelled);
        for (const auto& q : queue.jobs()) {
            if (q.job.id == "cancel-me") {
                CHECK(q.result.cancelled);
                CHECK(!q.result.success);
            }
        }
        CHECK(!fs::exists(job.outputPath));
        queue.shutdown();
    }
    // 2) Cancelling a queued job never runs it.
    {
        auto latch = std::make_shared<Latch>();
        ExportQueue queue;
        queue.start(p, makeFactory(latch));
        ExportJob first;
        first.id = "first";
        first.presetId = "gif";
        first.outputPath = (dir.path / "q_first.gif").string();
        ExportJob second;
        second.id = "second";
        second.presetId = "gif";
        second.outputPath = (dir.path / "q_second.gif").string();
        queue.submit(first);
        queue.submit(second);
        CHECK(latch->waitEntered(5000));
        CHECK(queue.cancel("second"));
        latch->releaseAll();
        CHECK(waitState(queue, "first") == ExportJobState::Done);
        CHECK(waitState(queue, "second") == ExportJobState::Cancelled);
        CHECK(fs::exists(first.outputPath));
        CHECK(!fs::exists(second.outputPath));
        queue.shutdown();
    }
    // 3) A paused job stays Running; shutting the queue down cancels it
    // cooperatively instead of hanging on the pause gate.
    {
        auto latch = std::make_shared<Latch>();
        ExportQueue queue;
        queue.start(p, makeFactory(latch));
        ExportJob job;
        job.id = "paused";
        job.presetId = "gif";
        job.outputPath = (dir.path / "q_paused.gif").string();
        queue.submit(job);
        CHECK(latch->waitEntered(5000));
        CHECK(queue.pause("paused", true));
        latch->releaseAll();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        bool running = false;
        for (const auto& q : queue.jobs())
            if (q.job.id == "paused") running = q.state == ExportJobState::Running;
        CHECK(running);
        queue.shutdown();
        CHECK(waitState(queue, "paused") == ExportJobState::Cancelled);
        CHECK(!fs::exists(job.outputPath));
    }
}

#else // !VIER_HAS_FFMPEG

TEST_CASE(export_encoder_probe_capabilities) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_encoder_lazy_plan_and_software_choice) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_encoder_auto_prefers_hardware) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_encoder_unavailable_request_warns) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_encoder_probe_failure_injection_falls_back) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_software_pipeline_succeeds) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_midjob_software_failure_removes_partial) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_midjob_hardware_failure_falls_back_to_software) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_encoder_unavailable_request_export_warns) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_rate_control_options) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_pipeline_cancel_removes_partial) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_pipeline_pause_and_resume) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_pipeline_stress_delays_and_random_cancel) { SKIP("FFmpeg support not compiled in"); }
TEST_CASE(export_queue_cancel_and_shutdown_paused) { SKIP("FFmpeg support not compiled in"); }

#endif
