// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/commands.hpp"
#include "vier/core/timeline.hpp"

using namespace vier;

namespace {
struct Fixture {
    Project project = Project::createDefault("T");
    Sequence* seq = nullptr;
    std::string v1, a1;
    Fixture() {
        seq = project.activeSequence();
        for (auto& t : seq->tracks) {
            if (t.name == "V1") v1 = t.id;
            if (t.name == "A1") a1 = t.id;
        }
        MediaAsset a;
        a.id = project.newId("asset");
        a.kind = MediaKind::Video;
        a.durationUs = secondsToUs(20.0);
        project.assets.push_back(a);
    }
    std::string addAt(Us start, Us dur) {
        return timeline::addClip(*seq, v1, project.assets.front().id, start, 0, dur, project);
    }
};
constexpr Us S = 1000000;
} // namespace

TEST_CASE(timeline_add_and_split) {
    Fixture f;
    std::string id = f.addAt(0, 10 * S);
    REQUIRE(!id.empty());
    std::string right = timeline::splitClip(*f.seq, id, 4 * S, f.project);
    REQUIRE(!right.empty());
    CHECK_EQ(f.seq->clips.size(), 2u);
    const Clip* left = f.seq->findClip(id);
    const Clip* r = f.seq->findClip(right);
    REQUIRE(left && r);
    CHECK_EQ(left->durationUs, 4 * S);
    CHECK_EQ(r->startUs, 4 * S);
    CHECK_EQ(r->durationUs, 6 * S);
    CHECK_EQ(r->sourceInUs, 4 * S);
    // Split outside bounds fails.
    CHECK(timeline::splitClip(*f.seq, id, 100 * S, f.project).empty());
}

TEST_CASE(timeline_trim_modes) {
    Fixture f;
    std::string a = f.addAt(0, 5 * S);
    std::string b = f.addAt(5 * S, 5 * S);
    // Overwrite trim tail shorter.
    REQUIRE(timeline::trimClip(*f.seq, a, timeline::TrimEdge::Tail, -1 * S, timeline::TrimMode::Overwrite));
    CHECK_EQ(f.seq->findClip(a)->durationUs, 4 * S);
    // Slip changes source only.
    REQUIRE(timeline::slipClip(*f.seq, b, 2 * S, secondsToUs(20)));
    CHECK_EQ(f.seq->findClip(b)->startUs, 5 * S);
    CHECK_EQ(f.seq->findClip(b)->sourceInUs, 2 * S);
    // Roll at a/b boundary: a grows, b shrinks, boundary moves.
    // a now ends at 4s, gap to 5s; add roll requires contiguous neighbor after (b starts 5s, a ends 4s => neighborAfter finds b since start >= end-1).
    REQUIRE(timeline::rollEdit(*f.seq, a, 1 * S, secondsToUs(20)));
    CHECK_NEAR(usToSeconds(f.seq->findClip(a)->endUs()), 5.0, 1e-6);
}

TEST_CASE(timeline_ripple_delete_and_shift) {
    Fixture f;
    std::string a = f.addAt(0, 2 * S);
    std::string b = f.addAt(2 * S, 2 * S);
    std::string c = f.addAt(4 * S, 2 * S);
    (void)c;
    REQUIRE(timeline::rippleDelete(*f.seq, b));
    CHECK_EQ(f.seq->findClip(c)->startUs, 2 * S);
    CHECK_EQ(f.seq->findClip(a)->startUs, 0);
}

TEST_CASE(timeline_ripple_trim_tail) {
    Fixture f;
    std::string a = f.addAt(0, 5 * S);
    std::string b = f.addAt(5 * S, 5 * S);
    REQUIRE(timeline::trimClip(*f.seq, a, timeline::TrimEdge::Tail, -2 * S, timeline::TrimMode::Ripple));
    CHECK_EQ(f.seq->findClip(a)->durationUs, 3 * S);
    CHECK_EQ(f.seq->findClip(b)->startUs, 3 * S);
}

TEST_CASE(timeline_snap_move_copy_paste) {
    Fixture f;
    std::string a = f.addAt(0, 2 * S);
    std::string b = f.addAt(10 * S, 2 * S);
    f.seq->playheadUs = 20 * S;
    Us snapped = timeline::snappedTime(*f.seq, 20 * S + 100000, b, 200000);
    CHECK_EQ(snapped, 20 * S);
    REQUIRE(timeline::moveClip(*f.seq, b, 30 * S));
    CHECK_EQ(f.seq->findClip(b)->startUs, 30 * S);
    auto copies = timeline::copyClips(*f.seq, {a, b});
    REQUIRE_EQ(copies.size(), 2u);
    auto pasted = timeline::pasteClips(*f.seq, copies, 100 * S, f.project);
    CHECK_EQ(pasted.size(), 2u);
    CHECK_EQ(f.seq->clips.size(), 4u);
}

TEST_CASE(timeline_speed_reverse_freeze) {
    Fixture f;
    std::string a = f.addAt(0, 4 * S);
    Clip* c = f.seq->findClip(a);
    c->params["opacity"].insert(0, 0.0, Easing::Linear);
    c->params["opacity"].insert(2 * S, 1.0, Easing::Linear);
    REQUIRE(timeline::setClipSpeed(*f.seq, a, 2.0));
    CHECK_EQ(f.seq->findClip(a)->durationUs, 2 * S);
    REQUIRE(timeline::setClipReverse(*f.seq, a, true));
    // Speed-scaled keys were at 0s and 1s; mirroring in the 2s duration puts them at 2s and 1s.
    auto& track = f.seq->findClip(a)->params["opacity"];
    CHECK_EQ(track.keys.front().timeUs, 1 * S);
    CHECK_EQ(track.keys.back().timeUs, 2 * S);
    REQUIRE(timeline::freezeFrameAt(*f.seq, a, 1 * S));
    CHECK(f.seq->findClip(a)->freeze);
    CHECK_EQ(f.seq->findClip(a)->sourceTimeAt(1 * S), f.seq->findClip(a)->freezeSourceUs);
}

TEST_CASE(timeline_multicam_and_markers) {
    Fixture f;
    std::string a = f.addAt(0, 5 * S);
    REQUIRE(timeline::switchMulticamAngle(*f.seq, a, 1, "asset-cam2"));
    CHECK_EQ(f.seq->findClip(a)->multicamAngle, 1);
    CHECK_EQ(f.seq->findClip(a)->assetId, "asset-cam2");
    std::string marker = timeline::addMarker(*f.seq, 3 * S, "Intro", f.project);
    CHECK(!marker.empty());
    CHECK(timeline::removeMarker(*f.seq, marker));
    std::string track = timeline::addTrack(*f.seq, TrackKind::Audio, "A3", f.project);
    CHECK(!track.empty());
    CHECK(timeline::removeTrack(*f.seq, track));
    // Transition between abutting clips.
    std::string b = f.addAt(5 * S, 5 * S);
    std::string tr = timeline::addTransition(*f.seq, f.v1, a, b, "dissolve", 4500000, 1000000, f.project);
    CHECK(!tr.empty());
    CHECK(timeline::removeTransition(*f.seq, tr));
}

TEST_CASE(timeline_speed_ramp) {
    Fixture f;
    std::string a = f.addAt(0, 4 * S);
    Clip* c = f.seq->findClip(a);
    REQUIRE(c != nullptr);
    c->params["speed"].insert(0, 1.0, Easing::Linear);
    c->params["speed"].insert(4 * S, 3.0, Easing::Linear);
    // Average speed over the ramp is 2x, so 4s of timeline consumes 8s of source.
    CHECK_NEAR(usToSeconds(c->sourceDurationUs()), 8.0, 0.05);
    CHECK_NEAR(usToSeconds(c->sourceTimeAt(4 * S)), 8.0, 0.05);
    CHECK(c->sourceTimeAt(2 * S) > 2 * S); // accelerating: past the constant-speed point mid-clip
}

TEST_CASE(timeline_undo_redo_snapshot) {
    Fixture f;
    History history;
    Sequence before = *f.seq;
    std::string a = f.addAt(0, 5 * S);
    Sequence after = *f.seq;
    history.pushExecuted(std::make_unique<SequenceSnapshotCommand>(f.project, f.seq->id, "add clip", before, after));
    CHECK_EQ(f.seq->clips.size(), 1u);
    REQUIRE(history.undo());
    CHECK_EQ(f.seq->clips.size(), 0u);
    REQUIRE(history.redo());
    CHECK_EQ(f.seq->clips.size(), 1u);
    REQUIRE(f.seq->findClip(a) != nullptr);
    // Lambda command.
    bool flag = false;
    history.execute(std::make_unique<LambdaCommand>("flag", [&] { flag = true; }, [&] { flag = false; }));
    CHECK(flag);
    REQUIRE(history.undo());
    CHECK(!flag);
}
