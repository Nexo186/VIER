// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// VIER benchmark: CPU vs GPU compositing, scrub latency and export speed.
#include "vier/core/project.hpp"
#include "vier/core/timeline.hpp"
#include "vier/export/exporter.hpp"
#include "vier/media/frame_cache.hpp"
#include "vier/media/media.hpp"
#include "vier/media/prefetch.hpp"
#include "vier/render/compositor.hpp"
#include "vier/render/gpu_compositor.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace vier;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {
double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

struct Options {
    int width = 1920;
    int height = 1080;
    int layers = 3;
    int frames = 30;
    int scrubs = 30;
    bool doExport = true;
};

struct Stats { double p50 = 0, p95 = 0, max = 0, mean = 0; };
Stats statsOf(std::vector<double> v) {
    Stats s;
    if (v.empty()) return s;
    std::sort(v.begin(), v.end());
    double sum = 0;
    for (double x : v) sum += x;
    s.mean = sum / static_cast<double>(v.size());
    s.p50 = v[v.size() / 2];
    s.p95 = v[std::min(v.size() - 1, static_cast<std::size_t>(v.size() * 0.95))];
    s.max = v.back();
    return s;
}

std::uint32_t xorshift(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void printHardware() {
    std::printf("## Hardware\n\n");
    const char* cpu = std::getenv("PROCESSOR_IDENTIFIER");
    const char* ncpu = std::getenv("NUMBER_OF_PROCESSORS");
    std::printf("- CPU: %s\n", cpu ? cpu : "unknown");
    std::printf("- Logical cores: %u%s\n", std::thread::hardware_concurrency(),
                ncpu ? (std::string(" (NUMBER_OF_PROCESSORS=") + ncpu + ")").c_str() : "");
    std::printf("- OS: %s\n", 
#ifdef _WIN32
        "Windows"
#else
        "non-Windows"
#endif
    );
}
} // namespace

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](int def) { return i + 1 < argc ? std::atoi(argv[++i]) : def; };
        if (a == "--width") opt.width = next(opt.width);
        else if (a == "--height") opt.height = next(opt.height);
        else if (a == "--layers") opt.layers = next(opt.layers);
        else if (a == "--frames") opt.frames = next(opt.frames);
        else if (a == "--scrubs") opt.scrubs = next(opt.scrubs);
        else if (a == "--no-export") opt.doExport = false;
        else if (a == "--help" || a == "-h") {
            std::printf("usage: vier_bench [--width N] [--height N] [--layers N] [--frames N] [--scrubs N] [--no-export]\n");
            return 0;
        }
    }
    printHardware();

    Project project = Project::createDefault("Bench");
    Sequence* seq = project.activeSequence();
    seq->width = opt.width;
    seq->height = opt.height;
    seq->fps = Rational{30, 1};

    MediaAsset asset;
    asset.id = project.newId("asset");
    asset.name = "synthetic";
    asset.kind = MediaKind::Video;
    asset.width = opt.width;
    asset.height = opt.height;
    asset.fps = seq->fps;
    asset.durationUs = secondsToUs(60);
    project.assets.push_back(asset);

    std::vector<std::string> videoTracks;
    for (const auto& t : seq->tracks)
        if (t.kind == TrackKind::Video) videoTracks.push_back(t.id);
    while (static_cast<int>(videoTracks.size()) < opt.layers)
        videoTracks.push_back(timeline::addTrack(*seq, TrackKind::Video, "V" + std::to_string(videoTracks.size() + 1), project));
    for (int i = 0; i < opt.layers; ++i)
        timeline::addClip(*seq, videoTracks[static_cast<std::size_t>(i) % videoTracks.size()], asset.id,
                          0, 0, secondsToUs(60), project);

    Frame source = Frame::gradient(opt.width, opt.height);
    FrameProvider provider = [&](const MediaAsset&, Us, int w, int h) {
        if (w == opt.width && h == opt.height) return source;
        return Frame::gradient(std::max(1, w), std::max(1, h));
    };

    std::printf("\n## Compositing (%dx%d, %d layer%s, %d frames)\n\n", opt.width, opt.height,
                opt.layers, opt.layers == 1 ? "" : "s", opt.frames);
    Compositor cpu;
    std::vector<double> cpuTimes;
    for (int i = 0; i < opt.frames; ++i) {
        auto t0 = Clock::now();
        Frame f = cpu.render(project, *seq, framesToUs(i, seq->fps), provider, opt.width, opt.height);
        cpuTimes.push_back(msSince(t0));
        if (f.empty()) { std::printf("CPU render failed\n"); return 1; }
    }
    Stats cs = statsOf(cpuTimes);
    std::printf("| Renderer | mean ms/frame | fps | p50 | p95 | max |\n|---|---|---|---|---|---|\n");
    std::printf("| CPU | %.2f | %.1f | %.2f | %.2f | %.2f |\n", cs.mean, 1000.0 / cs.mean, cs.p50, cs.p95, cs.max);

    GpuCompositor gpu;
    std::string gpuError;
    bool gpuOk = gpu.initialize(&gpuError);
    std::vector<double> gpuTimes;
    if (gpuOk && gpu.available()) {
        std::printf("\nGPU: %s / %s\n\n", gpu.info().renderer.c_str(), gpu.info().version.c_str());
        for (int i = 0; i < opt.frames; ++i) {
            auto t0 = Clock::now();
            Frame f = gpu.render(project, *seq, framesToUs(i, seq->fps), provider, opt.width, opt.height);
            gpuTimes.push_back(msSince(t0));
            if (f.empty()) { std::printf("GPU render failed\n"); return 1; }
        }
        Stats gs = statsOf(gpuTimes);
        std::printf("| GPU | %.2f | %.1f | %.2f | %.2f | %.2f |\n", gs.mean, 1000.0 / gs.mean, gs.p50, gs.p95, gs.max);
    } else {
        std::printf("\nGPU compositor unavailable: %s\n", gpuError.c_str());
    }

    // Scrub latency: random seeks over a 60 s timeline (compositor only; the
    // provider is an in-memory frame, so this isolates render latency).
    std::printf("\n## Scrub latency (random seeks, %d samples)\n\n", opt.scrubs);
    std::uint32_t rng = 0x12345678u;
    std::vector<double> cpuScrub;
    for (int i = 0; i < opt.scrubs; ++i) {
        Us t = static_cast<Us>(xorshift(rng)) % secondsToUs(60);
        auto t0 = Clock::now();
        (void)cpu.render(project, *seq, t, provider, opt.width, opt.height);
        cpuScrub.push_back(msSince(t0));
    }
    Stats css = statsOf(cpuScrub);
    std::printf("| Path | p50 ms | p95 ms | max ms |\n|---|---|---|---|\n");
    std::printf("| CPU compositor | %.2f | %.2f | %.2f |\n", css.p50, css.p95, css.max);
    if (gpuOk) {
        std::vector<double> gpuScrub;
        for (int i = 0; i < opt.scrubs; ++i) {
            Us t = static_cast<Us>(xorshift(rng)) % secondsToUs(60);
            auto t0 = Clock::now();
            (void)gpu.render(project, *seq, t, provider, opt.width, opt.height);
            gpuScrub.push_back(msSince(t0));
        }
        Stats gss = statsOf(gpuScrub);
        std::printf("| GPU compositor | %.2f | %.2f | %.2f |\n", gss.p50, gss.p95, gss.max);
    }

    // Decode/prefetch path: a real 1080p PPM on disk, warm cache.
    {
        fs::path dir = fs::temp_directory_path() / "vier_bench";
        std::error_code ec;
        fs::create_directories(dir, ec);
        std::string ppm = (dir / "frame.ppm").string();
        if (writePpm(Frame::gradient(opt.width, opt.height), ppm)) {
            MediaAsset disk = probeAsset(ppm);
            disk.id = project.newId("asset");
            SoftwareDecoder dec;
            FrameCache cache(256ull * 1024 * 1024);
            PrefetchRing ring(dec, cache, 16, 4);
            AssetResolver resolver(project, dec, &cache, ProxyPolicy::Off);
            Us step = framesToUs(1, seq->fps);
            ring.prefetchRange(disk, 0, step * 12, step, opt.width, opt.height);
            for (int i = 0; i < 1000 && ring.pending() > 0; ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            std::vector<double> warm;
            for (int i = 0; i < 12; ++i) {
                auto t0 = Clock::now();
                (void)resolver.frameAt(disk, step * i, opt.width, opt.height);
                warm.push_back(msSince(t0));
            }
            Stats ws = statsOf(warm);
            auto t0 = Clock::now();
            cache.clear();
            (void)resolver.frameAt(disk, step * 40, opt.width, opt.height);
            double cold = msSince(t0);
            std::printf("| Decode + prefetch (warm cache) | %.2f | %.2f | %.2f |\n", ws.p50, ws.p95, ws.max);
            std::printf("| Decode (cold, one 1080p PPM) | %.2f | - | %.2f |\n", cold, cold);
        }
        fs::remove_all(dir, ec);
    }

    if (opt.doExport) {
        std::printf("\n## Export (1 s of %dx%d %dfps, youtube_1080p preset)\n\n", opt.width, opt.height, static_cast<int>(seq->fps.num));
        fs::path out = fs::temp_directory_path() / "vier_bench_export.mp4";
        ExportJob job;
        job.id = "bench";
        job.name = "bench";
        job.outputPath = out.string();
        job.presetId = "youtube_1080p";
        job.sequenceId = seq->id;
        job.rangeStartUs = 0;
        job.rangeEndUs = secondsToUs(1);
        AudioProvider audioProvider = [](const MediaAsset&, Us, Us, int, int) { return std::nullopt; };
        ExportService service;
        auto t0 = Clock::now();
        ExportResult r = service.exportSequence(project, job, provider, audioProvider);
        double secs = msSince(t0) / 1000.0;
        if (r.success) {
            std::printf("Export: %.2f s for 1 s of video (%.2fx real time), %d frames -> %s\n", secs, secs,
                        r.framesWritten, out.string().c_str());
        } else {
            std::printf("Export failed: %s\n", r.error.c_str());
        }
        std::error_code ec;
        fs::remove(out, ec);
    }
    return 0;
}
