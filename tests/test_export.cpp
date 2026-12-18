// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/timeline.hpp"
#include "vier/export/exporter.hpp"
#include "vier/media/auto_decoder.hpp"
#include "vier/media/frame_cache.hpp"
#include "vier/media/wav.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace vier;
namespace fs = std::filesystem;

namespace {
struct ExportFixture {
    fs::path dir;
    Project project = Project::createDefault("E");
    AutoDecoder decoder;
    FrameCache cache;
    std::optional<AssetResolver> resolver;
    ExportFixture() {
        dir = fs::temp_directory_path() / "vier_export_test";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        // tone.wav
        AudioBuffer tone;
        tone.sampleRate = 48000;
        tone.channels = 2;
        tone.samples.assign(48000u * 2 * 2, 0.0f);
        for (int i = 0; i < 48000 * 2; ++i) {
            float v = static_cast<float>(0.4 * std::sin(2 * 3.141592653589793 * 330.0 * i / 48000.0));
            tone.set(i, 0, v);
            tone.set(i, 1, v);
        }
        std::string wavPath = (dir / "tone.wav").string();
        writeWav(wavPath, tone);
        Sequence* seq = project.activeSequence();
        seq->width = 64;
        seq->height = 48;
        seq->fps = Rational{10, 1};
        MediaAsset vid;
        vid.id = project.newId("asset");
        vid.kind = MediaKind::Image;
        vid.path = (dir / "still.ppm").string();
        vid.width = 64;
        vid.height = 48;
        writePpm(Frame::gradient(64, 48), vid.path);
        project.assets.push_back(vid);
        MediaAsset aud = probeAsset(wavPath);
        aud.id = project.newId("asset");
        project.assets.push_back(aud);
        std::string v1 = seq->tracks[0].id;
        std::string a1 = seq->tracks[2].id;
        std::string vidId = vid.id;
        std::string audId = aud.id;
        timeline::addClip(*seq, v1, vidId, 0, 0, secondsToUs(1), project);
        timeline::addClip(*seq, a1, audId, 0, 0, secondsToUs(1), project);
        resolver.emplace(project, decoder, &cache);
    }
    ~ExportFixture() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};
bool fileStartsWith(const std::string& path, const char* magic, std::size_t len) {
    std::ifstream in(path, std::ios::binary);
    std::string buf(len, '\0');
    in.read(buf.data(), static_cast<std::streamsize>(len));
    return buf == std::string(magic, len);
}
} // namespace

TEST_CASE(export_presets_exist) {
    CHECK(presetById("youtube_1080p").has_value());
    CHECK(presetById("prores_422").has_value());
    CHECK(presetById("gif").has_value());
    CHECK(presetById("wav_audio").has_value());
    auto p = presetById("vertical_9x16");
    REQUIRE(p.has_value());
    CHECK_EQ(p->width, 1080);
    CHECK_EQ(p->height, 1920);
}

TEST_CASE(export_wav_and_avi_and_frames) {
    ExportFixture f;
    ExportService svc;
    ExportJob wav;
    wav.id = "w";
    wav.outputPath = (f.dir / "out.wav").string();
    wav.presetId = "wav_audio";
    auto rw = svc.exportSequence(f.project, wav, makeFrameProvider(*f.resolver), makeAudioProvider(*f.resolver));
    CHECK(rw.success);
    auto info = probeWav(wav.outputPath);
    REQUIRE(info.has_value());
    CHECK_EQ(info->sampleRate, 48000);

    ExportJob avi;
    avi.id = "a";
    avi.outputPath = (f.dir / "out.avi").string();
    avi.presetId = "avi_raw";
    double lastProgress = 0;
    auto ra = svc.exportSequence(f.project, avi, makeFrameProvider(*f.resolver), makeAudioProvider(*f.resolver),
                                 [&](double p) { lastProgress = p; });
    CHECK(ra.success);
    CHECK(ra.framesWritten >= 8);
    CHECK(fileStartsWith(avi.outputPath, "RIFF", 4));
    CHECK(lastProgress > 0.9);

    ExportJob frames;
    frames.id = "f";
    frames.outputPath = (f.dir / "frames").string();
    frames.presetId = "frames_ppm";
    auto rf = svc.exportSequence(f.project, frames, makeFrameProvider(*f.resolver), makeAudioProvider(*f.resolver));
    CHECK(rf.success);
    CHECK(fs::exists(f.dir / "frames" / "frame_00001.ppm"));
    CHECK(fs::exists(f.dir / "frames" / "frame_00005.ppm"));

    // Single frame export.
    auto single = svc.exportFrame(f.project, "", secondsToUs(0.5), (f.dir / "poster.ppm").string(), makeFrameProvider(*f.resolver));
    CHECK(single.success);
    CHECK(fileStartsWith((f.dir / "poster.ppm").string(), "P6", 2));
    auto png = svc.exportFrame(f.project, "", secondsToUs(0.5), (f.dir / "poster.png").string(), makeFrameProvider(*f.resolver));
    CHECK(png.success);
    // PNG magic bytes 89 50 4E 47.
    {
        std::ifstream in((f.dir / "poster.png").string(), std::ios::binary);
        unsigned char sig[4] = {};
        in.read(reinterpret_cast<char*>(sig), 4);
        CHECK(sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G');
    }
#ifdef VIER_HAS_FFMPEG
    // The stored-block PNG must decode in FFmpeg (probe sees the image size).
    {
        MediaAsset probed = probeAsset((f.dir / "poster.png").string());
        CHECK_EQ(probed.width, 64);
        CHECK_EQ(probed.height, 48);
    }
#endif
}

TEST_CASE(export_queue_runs_background) {
    ExportFixture f;
    ExportQueue queue;
    // The factory binds a resolver to the queue's project copy. The resolver
    // must outlive each job call; keep one alive in a holder keyed here by
    // rebinding whenever the project differs (single-threaded submit path).
    struct Holder {
        AutoDecoder decoder;
        std::unique_ptr<AssetResolver> resolver;
        const Project* boundFor = nullptr;
    };
    auto holder = std::make_shared<Holder>();
    queue.start(f.project, [holder](const Project& proj, FrameProvider& fp, AudioProvider& ap) {
        if (holder->boundFor != &proj) {
            holder->resolver = std::make_unique<AssetResolver>(proj, holder->decoder);
            holder->boundFor = &proj;
        }
        fp = makeFrameProvider(*holder->resolver);
        ap = makeAudioProvider(*holder->resolver);
    });
    ExportJob job;
    job.id = "q1";
    job.outputPath = (f.dir / "queued.wav").string();
    job.presetId = "wav_audio";
    queue.submit(job);
    bool done = false;
    for (int i = 0; i < 100 && !done; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        for (const auto& q : queue.jobs())
            if (q.job.id == "q1" && (q.state == ExportJobState::Done || q.state == ExportJobState::Failed)) done = true;
    }
    queue.shutdown();
    CHECK(done);
    CHECK(fs::exists(f.dir / "queued.wav"));
}
