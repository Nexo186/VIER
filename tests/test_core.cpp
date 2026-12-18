// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include "vier/core/json.hpp"
#include "vier/core/keyframe.hpp"
#include "vier/core/time.hpp"

using namespace vier;

TEST_CASE(core_time_math) {
    CHECK_NEAR(framesToUs(30, Rational{30, 1}), 1000000, 1);
    CHECK_EQ(usToFrames(1000000, Rational{30, 1}), 30);
    CHECK_EQ(usToFrames(500000, Rational{60, 1}), 30);
    CHECK_EQ(formatTimecode(3723456000LL, Rational{30, 1}).substr(0, 8), "01:02:03");
    Us parsed = 0;
    REQUIRE(parseTimecode("00:01:02:15", Rational{30, 1}, parsed));
    CHECK_EQ(parsed, framesToUs(60 * 30 + 2 * 30 + 15, Rational{30, 1}));
    CHECK_EQ(formatDurationUs(65000000).substr(0, 5), "01:05");
}

TEST_CASE(core_json_roundtrip) {
    Json root = Json::object();
    root.set("name", Json("VIER \"test\" \\ path"));
    root.set("count", Json(std::int64_t{42}));
    root.set("rate", Json(29.97));
    root.set("on", Json(true));
    Json arr = Json::array();
    arr.push(Json(1));
    arr.push(Json("two"));
    root.set("items", std::move(arr));
    std::string text = stringifyJson(root);
    auto parsed = parseJson(text);
    REQUIRE(parsed.has_value());
    CHECK_EQ(parsed->find("name")->asString(), "VIER \"test\" \\ path");
    CHECK_EQ(parsed->find("count")->asInt(), 42);
    CHECK_NEAR(parsed->find("rate")->asDouble(), 29.97, 1e-9);
    CHECK(parsed->find("on")->asBool());
    CHECK_EQ(parsed->find("items")->asArray().size(), 2u);
    auto bad = parseJson("{not json");
    CHECK(!bad.has_value());
}

TEST_CASE(core_keyframe_easing) {
    KeyframeTrack t;
    t.defaultValue = 5.0;
    CHECK_NEAR(t.eval(0), 5.0, 1e-9);
    t.insert(0, 0.0, Easing::Linear);
    t.insert(1000000, 100.0, Easing::Linear);
    CHECK_NEAR(t.eval(0), 0.0, 1e-9);
    CHECK_NEAR(t.eval(500000), 50.0, 1e-9);
    CHECK_NEAR(t.eval(2000000), 100.0, 1e-9);

    KeyframeTrack smooth;
    smooth.insert(0, 0.0, Easing::Smoothstep);
    smooth.insert(1000000, 100.0, Easing::Smoothstep);
    double mid = smooth.eval(500000);
    CHECK_NEAR(mid, 50.0, 1e-6); // symmetric easing passes through midpoint

    KeyframeTrack hold;
    hold.insert(0, 1.0, Easing::Hold);
    hold.insert(1000000, 2.0, Easing::Hold);
    CHECK_NEAR(hold.eval(999999), 1.0, 1e-9);
    CHECK_NEAR(hold.eval(1000000), 2.0, 1e-9);

    KeyframeTrack bez;
    bez.keys.push_back(Keyframe{0, 0.0, Easing::Bezier, 0.1, 0.0, 0.7, 1.0});
    bez.keys.push_back(Keyframe{1000000, 100.0, Easing::Bezier, 0.1, 0.0, 0.7, 1.0});
    bez.sortKeys();
    double bmid = bez.eval(500000);
    CHECK(bmid > 20.0 && bmid < 80.0);

    KeyframeTrack mirrored;
    mirrored.insert(200000, 3.0, Easing::Linear);
    mirrored.mirror(1000000);
    CHECK_EQ(mirrored.keys.front().timeUs, 800000);
}
