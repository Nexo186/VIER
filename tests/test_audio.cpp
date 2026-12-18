// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/audio/clock.hpp"
#include "vier/core/timeline.hpp"
#include "vier/audio/effects.hpp"
#include "vier/audio/mixer.hpp"
#include "vier/audio/recorder.hpp"
#include "vier/media/wav.hpp"

#include <filesystem>

using namespace vier;
namespace fs = std::filesystem;

namespace {
AudioBuffer makeToneBuffer(double seconds, double freq = 440.0, float amp = 0.5f, int sr = 48000) {
    AudioBuffer b;
    b.sampleRate = sr;
    b.channels = 2;
    int frames = static_cast<int>(seconds * sr);
    b.samples.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
    for (int i = 0; i < frames; ++i) {
        float v = static_cast<float>(amp * std::sin(2 * 3.141592653589793 * freq * i / sr));
        b.set(i, 0, v);
        b.set(i, 1, v);
    }
    return b;
}
struct RenderFixture {
    Project project = Project::createDefault("A");
    std::string assetId;
    SoftwareDecoder decoder;
    RenderFixture() {
        MediaAsset a;
        a.id = project.newId("asset");
        a.kind = MediaKind::Audio;
        a.sampleRate = 48000;
        a.channels = 2;
        a.durationUs = secondsToUs(4.0);
        assetId = a.id;
        project.assets.push_back(a);
    }
    AudioProvider provider() {
        return [this](const MediaAsset&, Us s, Us e, int sr, int ch) {
            // SoftwareDecoder would read a file; instead synthesize the tone here.
            (void)s; (void)e; (void)sr; (void)ch;
            AudioBuffer tone = makeToneBuffer(6.0);
            int from = static_cast<int>(usToSeconds(s) * 48000);
            int to = static_cast<int>(usToSeconds(e) * 48000);
            from = std::max(0, std::min(from, tone.frameCount()));
            to = std::max(from, std::min(to, tone.frameCount()));
            AudioBuffer slice;
            slice.sampleRate = 48000;
            slice.channels = 2;
            slice.samples.assign(tone.samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(from) * 2),
                                 tone.samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(to) * 2));
            return slice;
        };
    }
};
} // namespace

TEST_CASE(audio_eq_compressor_nr) {
    AudioBuffer low = makeToneBuffer(0.5, 100.0);
    double before = low.rms();
    EqSettings eq;
    eq.bands.push_back(EqBand{EqBand::Type::Peaking, 100.0, 12.0, 1.0});
    applyEq(low, eq);
    CHECK(low.rms() > before * 1.3);

    AudioBuffer loud = makeToneBuffer(0.5, 440.0, 0.95f);
    CompressorSettings comp;
    comp.thresholdDb = -20.0;
    comp.ratio = 8.0;
    applyCompressor(loud, comp);
    CHECK(loud.peak() < 0.95f);
    CHECK(loud.peak() > 0.2f);

    // Noise reduction suppresses quiet hiss strongly, keeps loud tone.
    AudioBuffer hiss;
    hiss.sampleRate = 48000;
    hiss.channels = 1;
    hiss.samples.assign(48000, 0.01f);
    double hissBefore = hiss.rms();
    applyNoiseReduction(hiss, -40.0, 0.9);
    CHECK(hiss.rms() < hissBefore * 0.5);
    AudioBuffer tone = makeToneBuffer(0.5, 440.0, 0.8f);
    double toneBefore = tone.rms();
    applyNoiseReduction(tone, -40.0, 0.9);
    CHECK(tone.rms() > toneBefore * 0.7);
}

TEST_CASE(audio_mixer_gain_pan_mute_solo) {
    RenderFixture f;
    Sequence* seq = f.project.activeSequence();
    std::string a1 = seq->tracks[2].id; // A1
    timeline::addClip(*seq, a1, f.assetId, 0, 0, secondsToUs(2), f.project);
    Mixer mixer;
    AudioBuffer mix = mixer.renderRange(f.project, *seq, 0, secondsToUs(2), f.provider());
    CHECK(mix.peak() > 0.3f);
    CHECK_EQ(mix.frameCount(), 96000);
    // Muted track -> silence.
    seq->findTrack(a1)->muted = true;
    AudioBuffer muted = mixer.renderRange(f.project, *seq, 0, secondsToUs(2), f.provider());
    CHECK(muted.peak() < 1e-4f);
    seq->findTrack(a1)->muted = false;
    // Pan hard right lowers left channel relative to right for mono-ish source handling:
    // our tone is stereo identical; clip pan affects mono decode path. Use track pan.
    seq->findTrack(a1)->pan = 1.0;
    AudioBuffer panned = mixer.renderRange(f.project, *seq, 0, secondsToUs(1), f.provider());
    double peakL = 0, peakR = 0;
    for (int i = 0; i < panned.frameCount(); ++i) {
        peakL = std::max(peakL, std::abs(static_cast<double>(panned.at(i, 0))));
        peakR = std::max(peakR, std::abs(static_cast<double>(panned.at(i, 1))));
    }
    CHECK(peakL < peakR * 0.5);
    seq->findTrack(a1)->pan = 0.0;
    // Track meters + master meter.
    auto meters = mixer.trackMeters(f.project, *seq, 0, secondsToUs(1), f.provider());
    CHECK(meters.count(a1) == 1);
    CHECK(meters[a1].peakLinear > 0.2);
}

TEST_CASE(audio_keyframed_volume_and_fades) {
    RenderFixture f;
    Sequence* seq = f.project.activeSequence();
    std::string a1 = seq->tracks[2].id;
    seq->width = 0; // silence unused warnings patterns
    std::string clipId = timeline::addClip(*seq, a1, f.assetId, 0, 0, secondsToUs(2), f.project);
    Clip* clip = seq->findClip(clipId);
    REQUIRE(clip != nullptr);
    clip->params["volume_db"].insert(0, -60.0, Easing::Linear);
    clip->params["volume_db"].insert(secondsToUs(2), 0.0, Easing::Linear);
    Mixer mixer;
    AudioBuffer early = mixer.renderRange(f.project, *seq, 0, secondsToUs(0.2), f.provider());
    AudioBuffer late = mixer.renderRange(f.project, *seq, secondsToUs(1.8), secondsToUs(2), f.provider());
    CHECK(late.rms() > early.rms() * 3);
    // Fade out reaches silence at clip end.
    clip->params.clear();
    clip->fadeOutUs = secondsToUs(1);
    AudioBuffer endMix = mixer.renderRange(f.project, *seq, secondsToUs(1.95), secondsToUs(2), f.provider());
    AudioBuffer midMix = mixer.renderRange(f.project, *seq, secondsToUs(0.2), secondsToUs(0.4), f.provider());
    CHECK(endMix.rms() < midMix.rms() * 0.3);
}

TEST_CASE(audio_clock_and_recorder) {
    SyncClock clock(48000);
    clock.advanceSamples(48000);
    CHECK_NEAR(usToSeconds(clock.positionUs()), 1.0, 1e-9);
    clock.seekUs(secondsToUs(5));
    CHECK_NEAR(usToSeconds(clock.positionUs()), 5.0, 1e-9);

    int chunkIndex = 0;
    VoiceOverRecorder recorder([&]() -> std::optional<AudioBuffer> {
        if (chunkIndex++ >= 2) return std::nullopt;
        return makeToneBuffer(0.1, 220.0, 0.4f);
    });
    recorder.start();
    CHECK(recorder.recordChunk());
    CHECK(recorder.recordChunk());
    CHECK(recorder.captured().frameCount() == 9600);
    auto dir = fs::temp_directory_path() / "vier_rec_test";
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::string path = (dir / "vo.wav").string();
    REQUIRE(recorder.saveWav(path));
    auto info = probeWav(path);
    REQUIRE(info.has_value());
    CHECK_EQ(info->sampleRate, 48000);
    fs::remove_all(dir, ec);
}
