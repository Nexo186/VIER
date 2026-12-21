// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// Phase 13 additions (export metrics: frames/fps/real-time/encoder/compositor/CPU/working set/GPU util, --export-seconds/--encoder/--rate-control/--force-cpu): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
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
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

using namespace vier;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {
double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

#ifdef _WIN32
struct NvmlUtilization { unsigned int gpu; unsigned int memory; };
using NvmlInitFn = int (*)();
using NvmlShutdownFn = int (*)();
using NvmlDeviceGetCountFn = int (*)(unsigned int*);
using NvmlDeviceGetHandleFn = int (*)(unsigned int, void**);
using NvmlDeviceGetUtilFn = int (*)(void*, NvmlUtilization*);

// Samples average GPU utilization over the export via the NVIDIA management
// library (nvml.dll ships with the driver). Reports n/a when unavailable.
struct GpuUtilSampler {
    std::atomic<bool> stop{false};
    std::atomic<double> sum{0.0};
    std::atomic<int> samples{0};
    std::thread thread;
    HMODULE nvml = nullptr;

    void start() {
        nvml = LoadLibraryA("nvml.dll");
        if (!nvml) return;
        auto init = reinterpret_cast<NvmlInitFn>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlInit_v2")));
        auto count =
            reinterpret_cast<NvmlDeviceGetCountFn>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetCount_v2")));
        auto handle = reinterpret_cast<NvmlDeviceGetHandleFn>(
            reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetHandleByIndex_v2")));
        auto util = reinterpret_cast<NvmlDeviceGetUtilFn>(
            reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlDeviceGetUtilizationRates")));
        if (!init || !count || !handle || !util || init() != 0) return;
        unsigned int n = 0;
        if (count(&n) != 0 || n == 0) return;
        void* dev = nullptr;
        if (handle(0, &dev) != 0) return;
        thread = std::thread([this, dev, util]() {
            while (!stop.load()) {
                NvmlUtilization u{0, 0};
                if (util(dev, &u) == 0) {
                    sum += static_cast<double>(u.gpu);
                    samples.fetch_add(1);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        });
        shutdown_ = reinterpret_cast<NvmlShutdownFn>(reinterpret_cast<void*>(GetProcAddress(nvml, "nvmlShutdown")));
    }
    NvmlShutdownFn shutdown_ = nullptr;
    void finish() {
        stop = true;
        if (thread.joinable()) thread.join();
        if (shutdown_) shutdown_();
        if (nvml) FreeLibrary(nvml);
        nvml = nullptr;
        shutdown_ = nullptr;
    }
};
#endif

struct Options {
    int width = 1920;
    int height = 1080;
    int layers = 3;
    int frames = 30;
    int scrubs = 30;
    bool doExport = true;
    double exportSeconds = 1.0;
    std::string encoder = "auto";
    std::string rateControl = "auto";
    bool forceCpu = false;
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
        else if (a == "--export-seconds") opt.exportSeconds = i + 1 < argc ? std::atof(argv[++i]) : 1.0;
        else if (a == "--encoder") opt.encoder = i + 1 < argc ? argv[++i] : "auto";
        else if (a == "--rate-control") opt.rateControl = i + 1 < argc ? argv[++i] : "auto";
        else if (a == "--force-cpu") opt.forceCpu = true;
        else if (a == "--help" || a == "-h") {
            std::printf("usage: vier_bench [--width N] [--height N] [--layers N] [--frames N] [--scrubs N]\n"
                        "                  [--no-export] [--export-seconds N] [--encoder NAME] [--force-cpu]\n"
                        "                  [--rate-control auto|vbr|cbr|cq]\n");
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
        double durSec = std::max(0.1, opt.exportSeconds);
        std::printf("\n## Export (%.1f s of %dx%d %dfps, %d layers, youtube_1080p preset, encoder=%s, compositor=%s)\n\n",
                    durSec, opt.width, opt.height, static_cast<int>(seq->fps.num), opt.layers, opt.encoder.c_str(),
                    opt.forceCpu ? "cpu" : "gpu");
        fs::path out = fs::temp_directory_path() / "vier_bench_export.mp4";
        ExportJob job;
        job.id = "bench";
        job.name = "bench";
        job.outputPath = out.string();
        job.presetId = "youtube_1080p";
        job.sequenceId = seq->id;
        job.rangeStartUs = 0;
        job.rangeEndUs = secondsToUs(durSec);
        job.encoder = opt.encoder;
        job.rateControl = opt.rateControl;
        job.forceCpuCompositor = opt.forceCpu;
        AudioProvider audioProvider = [](const MediaAsset&, Us, Us, int, int) { return std::nullopt; };
        ExportService service;
#ifdef _WIN32
        FILETIME ftCreate{}, ftExit{}, kt0{}, ut0{}, kt1{}, ut1{};
        GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &kt0, &ut0);
        GpuUtilSampler gpuSampler;
        gpuSampler.start();
#endif
        auto t0 = Clock::now();
        ExportResult r = service.exportSequence(project, job, provider, audioProvider);
        double secs = msSince(t0) / 1000.0;
#ifdef _WIN32
        GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &kt1, &ut1);
        gpuSampler.finish();
        auto fileSec = [](const FILETIME& a, const FILETIME& b) {
            ULARGE_INTEGER ua, ub;
            ua.LowPart = a.dwLowDateTime; ua.HighPart = a.dwHighDateTime;
            ub.LowPart = b.dwLowDateTime; ub.HighPart = b.dwHighDateTime;
            return static_cast<double>(ub.QuadPart - ua.QuadPart) * 1e-7;
        };
        double userSec = fileSec(ut0, ut1), kernelSec = fileSec(kt0, kt1);
        PROCESS_MEMORY_COUNTERS pmc{};
        pmc.cb = sizeof(pmc);
        GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
#endif
        if (r.success) {
            double fps = secs > 0 ? static_cast<double>(r.framesWritten) / secs : 0.0;
            double realtime = secs > 0 ? durSec / secs : 0.0;
            std::printf("| Metric | Value |\n|---|---|\n");
            std::printf("| Elapsed | %.3f s |\n", secs);
            std::printf("| Frames | %d |\n", r.framesWritten);
            std::printf("| Export fps | %.2f |\n", fps);
            std::printf("| Real-time speed | %.2fx |\n", realtime);
            std::printf("| Video encoder | %s |\n", r.encoderUsed.empty() ? "(none)" : r.encoderUsed.c_str());
            std::printf("| Compositor | %s |\n", r.compositorUsed.c_str());
            std::printf("| Duration / output | %.1f s -> %s |\n", durSec, out.string().c_str());
#ifdef _WIN32
            std::printf("| CPU usage (process avg) | %.2f cores of %u (user %.2fs + kernel %.2fs over %.2fs wall) |\n",
                        secs > 0 ? (userSec + kernelSec) / secs : 0.0, std::thread::hardware_concurrency(),
                        userSec, kernelSec, secs);
            std::printf("| Peak working set | %.1f MB |\n",
                        static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0));
            int gpuSamples = gpuSampler.samples.load();
            if (gpuSamples > 0)
                std::printf("| GPU utilization (NVML avg) | %.1f%% over %d samples |\n",
                            gpuSampler.sum.load() / gpuSamples, gpuSamples);
            else
                std::printf("| GPU utilization | n/a (NVML unavailable) |\n");
#endif
            if (!r.warning.empty()) std::printf("| Warning | %s |\n", r.warning.c_str());
        } else {
            std::printf("Export failed: %s\n", r.error.c_str());
            return 1;
        }
        std::error_code ec;
        fs::remove(out, ec);
    }
    return 0;
}
