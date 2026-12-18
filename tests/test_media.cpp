// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/subtitles.hpp"
#include "vier/media/auto_decoder.hpp"
#include "vier/media/frame_cache.hpp"
#include "vier/media/playback.hpp"
#include "vier/media/wav.hpp"

#include <filesystem>
#include <fstream>

using namespace vier;
namespace fs = std::filesystem;

namespace {
fs::path makeTempDir(const char* name) {
    auto dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}
AudioBuffer makeTone(int seconds = 1, int sr = 48000) {
    AudioBuffer b;
    b.sampleRate = sr;
    b.channels = 2;
    b.samples.assign(static_cast<std::size_t>(seconds * sr) * 2, 0.0f);
    for (int i = 0; i < seconds * sr; ++i) {
        float v = static_cast<float>(0.5 * std::sin(2 * 3.141592653589793 * 440.0 * i / sr));
        b.set(i, 0, v);
        b.set(i, 1, v);
    }
    return b;
}
} // namespace

TEST_CASE(media_wav_probe_decode_peaks) {
    auto dir = makeTempDir("vier_media_wav");
    std::string path = (dir / "tone.wav").string();
    REQUIRE(writeWav(path, makeTone(1)));
    MediaAsset asset = probeAsset(path);
    CHECK(asset.kind == MediaKind::Audio);
    CHECK_EQ(asset.sampleRate, 48000);
    CHECK_NEAR(usToSeconds(asset.durationUs), 1.0, 0.01);
    SoftwareDecoder dec;
    auto slice = dec.decodeAudio(asset, 0, secondsToUs(0.5), 48000, 2);
    REQUIRE(slice.has_value());
    CHECK_NEAR(usToSeconds(slice->durationUs()), 0.5, 0.01);
    CHECK(slice->peak() > 0.4);
    auto peaks = waveformForAsset(asset, dec, 10);
    CHECK_EQ(peaks.size(), 10u);
    CHECK(peaks.front().max > 0.4);
    fs::remove_all(dir);
}

TEST_CASE(media_ppm_and_image_sequence) {
    auto dir = makeTempDir("vier_media_img");
    auto seqDir = dir / "frames";
    fs::create_directories(seqDir);
    for (int i = 0; i < 5; ++i) {
        Frame f = Frame::solid(32, 24, static_cast<std::uint8_t>(i * 40), 100, 50);
        char name[32];
        std::snprintf(name, sizeof(name), "frame_%04d.ppm", i + 1);
        REQUIRE(writePpm(f, (seqDir / name).string()));
    }
    MediaAsset asset = probeAsset(seqDir.string());
    CHECK(asset.kind == MediaKind::ImageSequence);
    CHECK_EQ(asset.width, 32);
    SoftwareDecoder dec;
    auto f3 = dec.decodeFrame(asset, framesToUs(2, asset.fps), 0, 0);
    REQUIRE(f3.has_value());
    CHECK_EQ(f3->pixel(0, 0)[0], 80); // third frame (index 2)
    auto thumb = generateThumbnail(asset, dec, 16, 12);
    REQUIRE(thumb.has_value());
    CHECK_EQ(thumb->width, 16);
    auto proxy = generateProxy(asset, dec, 0.25);
    REQUIRE(proxy.has_value());
    CHECK(fs::exists(*proxy));
    fs::remove_all(dir);
}

TEST_CASE(media_frame_cache_lru) {
    FrameCache cache(3 * 16 * 16 * 4);
    auto key = [&](int i) { return FrameCache::makeKey("a", i * 1000000, 16, 16); };
    cache.put(key(0), Frame::solid(16, 16, 255, 0, 0));
    cache.put(key(1), Frame::solid(16, 16, 0, 255, 0));
    cache.put(key(2), Frame::solid(16, 16, 0, 0, 255));
    CHECK(cache.get(key(0)).has_value());
    cache.put(key(3), Frame::solid(16, 16, 9, 9, 9));
    // key(1) was least recently used after the get(key0) touch sequence? LRU: order 3,0,2 -> 1 evicted.
    CHECK(!cache.get(key(1)).has_value());
    CHECK(cache.get(key(0)).has_value());
    auto stats = cache.stats();
    CHECK(stats.entries <= 3);
    CHECK(stats.hits >= 2);
    CHECK(stats.misses >= 1);
}

TEST_CASE(media_playback_transport) {
    Us fakeNow = 0;
    PlaybackEngine engine;
    engine.setClock([&] { return fakeNow; });
    engine.setRange(0, secondsToUs(10));
    engine.setDuration(secondsToUs(10));
    engine.seek(0);
    engine.play(1.0);
    fakeNow += secondsToUs(2);
    CHECK_NEAR(usToSeconds(engine.tick()), 2.0, 0.02);
    engine.shuttleForward();
    CHECK_NEAR(engine.rate(), 2.0, 1e-9);
    fakeNow += secondsToUs(1);
    CHECK_NEAR(usToSeconds(engine.tick()), 4.0, 0.1);
    engine.shuttleReverse();
    CHECK(engine.rate() < 0);
    engine.shuttleStop();
    CHECK(!engine.playing());
    engine.stepFrame(1, Rational{30, 1});
    Us before = engine.positionUs();
    engine.stepFrame(1, Rational{30, 1});
    CHECK_EQ(engine.positionUs() - before, framesToUs(1, Rational{30, 1}));
    // Loop.
    engine.setLoop(true);
    engine.seek(secondsToUs(9));
    engine.play(1.0);
    fakeNow += secondsToUs(2);
    Us pos = engine.tick();
    CHECK(pos < secondsToUs(2));
}

TEST_CASE(media_subtitles_convert) {
    const char* srt =
        "1\n00:00:01,000 --> 00:00:02,500\nHello world\n\n"
        "2\n00:00:03,000 --> 00:00:04,000\nSecond line\n";
    auto cues = parseSrt(srt);
    REQUIRE_EQ(cues.size(), 2u);
    CHECK_EQ(cues[0].startUs, secondsToUs(1.0));
    CHECK_EQ(cues[0].endUs, secondsToUs(2.5));
    std::string vtt = writeVtt(cues);
    CHECK(vtt.rfind("WEBVTT", 0) == 0);
    auto cues2 = parseVtt(vtt);
    REQUIRE_EQ(cues2.size(), 2u);
    CHECK_EQ(cues2[1].text, "Second line");
    std::string ass = writeAss(cues);
    auto cues3 = parseAss(ass);
    REQUIRE_EQ(cues3.size(), 2u);
    CHECK_EQ(cues3[0].text, "Hello world");
    CHECK_EQ(cues3[0].startUs, secondsToUs(1.0));
    std::string srt2 = writeSrt(cues2);
    CHECK(srt2.find("00:00:03,000") != std::string::npos);
}
