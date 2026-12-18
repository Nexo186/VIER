// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/project.hpp"

namespace vier {

Project Project::createDefault(const std::string& name) {
    Project p;
    p.name = name.empty() ? "Untitled" : name;
    Sequence seq;
    seq.id = p.newId("seq");
    seq.name = "Sequence 1";
    seq.fps = Rational{30, 1};
    seq.width = 1920;
    seq.height = 1080;
    // tracks[] order: video bottom (V1) to top, then audio, then subtitles.
    seq.tracks.push_back(Track{p.newId("track"), "V1", TrackKind::Video, false, false, false, false, 0.0, 0.0, 0, {}});
    seq.tracks.push_back(Track{p.newId("track"), "V2", TrackKind::Video, false, false, false, false, 0.0, 0.0, 0, {}});
    seq.tracks.push_back(Track{p.newId("track"), "A1", TrackKind::Audio, false, false, false, false, 0.0, 0.0, 0, {}});
    seq.tracks.push_back(Track{p.newId("track"), "A2", TrackKind::Audio, false, false, false, false, 0.0, 0.0, 0, {}});
    seq.tracks.push_back(Track{p.newId("track"), "CC1", TrackKind::Subtitle, false, false, false, false, 0.0, 0.0, 0, {}});
    p.sequences.push_back(std::move(seq));
    p.activeSequenceId = p.sequences.front().id;
    p.preferences["preview_scale"] = "1.0";
    p.preferences["snap_enabled"] = "true";
    p.preferences["snap_threshold_us"] = "150000";
    p.preferences["theme"] = "dark";
    p.shortcuts["play_pause"] = "Space";
    p.shortcuts["shuttle_reverse"] = "J";
    p.shortcuts["shuttle_stop"] = "K";
    p.shortcuts["shuttle_forward"] = "L";
    p.shortcuts["split"] = "Ctrl+K";
    p.shortcuts["undo"] = "Ctrl+Z";
    p.shortcuts["redo"] = "Ctrl+Shift+Z";
    p.shortcuts["save"] = "Ctrl+S";
    p.shortcuts["import"] = "Ctrl+I";
    p.shortcuts["export"] = "Ctrl+E";
    return p;
}

} // namespace vier
