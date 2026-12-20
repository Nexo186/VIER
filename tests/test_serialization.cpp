// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/serialization.hpp"
#include "vier/core/timeline.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace vier;
namespace fs = std::filesystem;

TEST_CASE(serialization_roundtrip) {
    Project p = Project::createDefault("RoundTrip");
    Sequence* seq = p.activeSequence();
    MediaAsset asset;
    asset.id = p.newId("asset");
    asset.path = "/media/clip.mp4";
    asset.name = "clip.mp4";
    asset.kind = MediaKind::Video;
    asset.durationUs = secondsToUs(12.5);
    asset.width = 1920;
    asset.height = 1080;
    p.assets.push_back(asset);
    std::string trackId = seq->tracks.front().id;
    std::string assetId = asset.id;
    std::string clipId = timeline::addClip(*seq, trackId, assetId, secondsToUs(1.0), secondsToUs(2.0), secondsToUs(3.0), p);
    Clip* clip = seq->findClip(clipId);
    REQUIRE(clip != nullptr);
    clip->speed = 1.5;
    clip->blend = BlendMode::Multiply;
    clip->params["transform.x"].insert(0, -0.2, Easing::Bezier);
    clip->params["transform.x"].insert(secondsToUs(3), 0.2, Easing::Linear);
    EffectInstance fx;
    fx.type = "blur";
    fx.params["radius"] = 3.25;
    fx.paramsStr["path"] = "/luts/film.cube";
    fx.keyframes["radius"].insert(0, 2.0, Easing::Linear);
    clip->effects.push_back(fx);
    clip->mask.shape = Mask::Shape::Ellipse;
    clip->mask.feather = 0.12;
    clip->fadeInUs = 250000;
    timeline::addMarker(*seq, secondsToUs(1.5), "Mark", p);
    seq->inPoint = secondsToUs(0.5);
    seq->outPoint = secondsToUs(4.0);

    std::string text = projectToJson(p);
    std::string err;
    auto loaded = projectFromJson(text, &err);
    REQUIRE(loaded.has_value());
    CHECK_EQ(loaded->name, "RoundTrip");
    REQUIRE_EQ(loaded->assets.size(), 1u);
    CHECK_EQ(loaded->assets.front().durationUs, secondsToUs(12.5));
    const Sequence* lseq = loaded->activeSequence();
    REQUIRE(lseq != nullptr);
    REQUIRE_EQ(lseq->clips.size(), 1u);
    const Clip& lc = lseq->clips.front();
    CHECK_NEAR(lc.speed, 1.5, 1e-12);
    CHECK(lc.blend == BlendMode::Multiply);
    CHECK_EQ(lc.effects.size(), 1u);
    CHECK_NEAR(lc.effects.front().params.at("radius"), 3.25, 1e-12);
    CHECK_EQ(lc.effects.front().paramsStr.at("path"), "/luts/film.cube");
    CHECK(lc.params.count("transform.x") == 1);
    CHECK_NEAR(lc.params.at("transform.x").eval(secondsToUs(3)), 0.2, 1e-9);
    CHECK(lc.mask.shape == Mask::Shape::Ellipse);
    CHECK_EQ(lc.fadeInUs, 250000);
    CHECK_EQ(lseq->markers.size(), 1u);
    REQUIRE(lseq->inPoint.has_value());
    CHECK_EQ(*lseq->inPoint, secondsToUs(0.5));
}

TEST_CASE(serialization_file_and_autosave) {
    auto dir = fs::temp_directory_path() / "vier_ser_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    Project p = Project::createDefault("FileTest");
    std::string path = (dir / "proj.vier.json").string();
    std::string err;
    REQUIRE(saveProjectToFile(p, path, &err));
    auto loaded = loadProjectFromFile(path, &err);
    REQUIRE(loaded.has_value());
    CHECK_EQ(loaded->name, "FileTest");
    CHECK_EQ(loaded->path, path);
    // Autosave roundtrip.
    REQUIRE(saveAutosave(p, path));
    auto recovered = loadAutosave(path, &err);
    REQUIRE(recovered.has_value());
    CHECK_EQ(recovered->name, "FileTest");
    // Missing file errors cleanly.
    auto missing = loadProjectFromFile((dir / "nope.json").string(), &err);
    CHECK(!missing.has_value());
    CHECK(!err.empty());
    fs::remove_all(dir, ec);
}

TEST_CASE(serialization_v0_migration_and_newer_rejected) {
    const char* v0 = R"({"app":"VIER","name":"Old","sequences":[]})";
    auto migrated = projectFromJson(v0);
    REQUIRE(migrated.has_value());
    CHECK_EQ(migrated->name, "Old");
    CHECK(!migrated->sequences.empty()); // defaulted
    const char* future = R"({"schema_version":999,"name":"Future","sequences":[]})";
    std::string err;
    auto rejected = projectFromJson(future, &err);
    CHECK(!rejected.has_value());
    CHECK(err.find("newer") != std::string::npos);
}

TEST_CASE(serialization_crash_recovery) {
    auto dir = fs::temp_directory_path() / "vier_crash_recovery";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    Project p = Project::createDefault("BeforeCrash");
    std::string path = (dir / "work.vier.json").string();
    std::string err;
    REQUIRE(saveProjectToFile(p, path, &err));
    // Unsaved edits are autosaved; simulate a crash by never saving again.
    p.name = "RecoveredAfterCrash";
    Sequence* seq = p.activeSequence();
    MediaAsset a;
    a.id = p.newId("asset");
    a.kind = MediaKind::Video;
    p.assets.push_back(a);
    timeline::addClip(*seq, seq->tracks[0].id, a.id, 0, 0, secondsToUs(2), p);
    REQUIRE(saveAutosave(p, path));
    // A fresh process opens the saved project and is offered the autosave.
    auto saved = loadProjectFromFile(path, &err);
    REQUIRE(saved.has_value());
    CHECK_EQ(saved->name, std::string("BeforeCrash"));
    auto recovered = loadAutosave(path, &err);
    REQUIRE(recovered.has_value());
    CHECK_EQ(recovered->name, std::string("RecoveredAfterCrash"));
    REQUIRE(recovered->activeSequence() != nullptr);
    CHECK_EQ(recovered->activeSequence()->clips.size(), 1u);
    // A corrupted autosave is rejected cleanly, not by crashing.
    {
        std::ofstream out(autosavePathFor(path), std::ios::trunc);
        out << "{ this is not json";
    }
    auto bad = loadAutosave(path, &err);
    CHECK(!bad.has_value());
    CHECK(!err.empty());
    fs::remove_all(dir, ec);
}

TEST_CASE(serialization_project_loader_mutation_harness) {
    struct Rng {
        std::uint32_t state;
        explicit Rng(std::uint32_t s) : state(s ? s : 1u) {}
        std::uint32_t next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
        int range(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<std::uint32_t>(n)); }
    };
    Project p = Project::createDefault("MutationBase");
    Sequence* seq = p.activeSequence();
    MediaAsset a;
    a.id = p.newId("asset");
    a.kind = MediaKind::Video;
    a.path = "clip.mp4";
    a.width = 640;
    a.height = 360;
    p.assets.push_back(a);
    std::string clipId = timeline::addClip(*seq, seq->tracks[0].id, a.id, 0, 0, secondsToUs(2), p);
    Clip* clip = seq->findClip(clipId);
    REQUIRE(clip != nullptr);
    clip->effects.push_back(EffectInstance{"blur", true, {{"radius", 4.0}}, {}, {}});
    clip->mask.shape = Mask::Shape::Rectangle;
    const std::string base = projectToJson(p);

    Rng rng(0x51ED270Bu);
    int accepted = 0, rejected = 0;
    for (int iter = 0; iter < 600; ++iter) {
        std::string s = base;
        int mutations = 1 + rng.range(6);
        for (int m = 0; m < mutations && !s.empty(); ++m) {
            switch (rng.range(5)) {
                case 0: s[static_cast<std::size_t>(rng.range(static_cast<int>(s.size())))] = static_cast<char>(rng.range(256)); break;
                case 1: s.insert(s.begin() + rng.range(static_cast<int>(s.size())), static_cast<char>(rng.range(256))); break;
                case 2: s.erase(s.begin() + rng.range(static_cast<int>(s.size()))); break;
                case 3: s.resize(static_cast<std::size_t>(rng.range(static_cast<int>(s.size())))); break;
                default: {
                    std::size_t at = static_cast<std::size_t>(rng.range(static_cast<int>(s.size())));
                    std::size_t len = std::min<std::size_t>(static_cast<std::size_t>(rng.range(24)), s.size() - at);
                    s.insert(at, s.substr(at, len));
                    break;
                }
            }
        }
        std::string err;
        bool threw = false;
        try {
            auto loaded = projectFromJson(s, &err);
            if (loaded) {
                ++accepted;
                CHECK(loaded->schemaVersion <= Project::kCurrentSchemaVersion);
                CHECK(!loaded->sequences.empty());
            } else {
                ++rejected;
            }
        } catch (...) {
            threw = true;
        }
        CHECK(!threw);
    }
    CHECK_EQ(accepted + rejected, 600);
    CHECK(rejected > 0);
}
