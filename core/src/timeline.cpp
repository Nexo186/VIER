// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/timeline.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace vier::timeline {
namespace {

Clip* mutableClip(Sequence& seq, const std::string& id) { return seq.findClip(id); }

void rebaseKeyframes(Clip& c, Us removedHeadUs) {
    for (auto& kv : c.params) {
        for (auto& k : kv.second.keys) k.timeUs -= removedHeadUs;
        kv.second.dropOutside(0, c.durationUs);
        kv.second.sortKeys();
    }
    for (auto& fx : c.effects)
        for (auto& kv : fx.keyframes) {
            for (auto& k : kv.second.keys) k.timeUs -= removedHeadUs;
            kv.second.dropOutside(0, c.durationUs);
            kv.second.sortKeys();
        }
    for (auto& kv : c.mask.keyframes) {
        for (auto& k : kv.second.keys) k.timeUs -= removedHeadUs;
        kv.second.dropOutside(0, c.durationUs);
        kv.second.sortKeys();
    }
}

void scaleKeyframesForSpeed(Clip& c, double oldSpeed, double newSpeed) {
    if (oldSpeed == 0 || newSpeed == 0 || oldSpeed == newSpeed) return;
    double ratio = oldSpeed / newSpeed; // timeline durations scale inversely with speed
    auto scaleTrack = [&](KeyframeTrack& t) {
        for (auto& k : t.keys) k.timeUs = secondsToUs(usToSeconds(k.timeUs) * ratio);
        t.sortKeys();
    };
    for (auto& kv : c.params) scaleTrack(kv.second);
    for (auto& fx : c.effects)
        for (auto& kv : fx.keyframes) scaleTrack(kv.second);
    for (auto& kv : c.mask.keyframes) scaleTrack(kv.second);
}

Clip* neighborAfter(Sequence& seq, const Clip& c) {
    Clip* best = nullptr;
    for (auto& o : seq.clips)
        if (o.trackId == c.trackId && o.id != c.id && o.startUs >= c.endUs() - 1 && (!best || o.startUs < best->startUs)) best = &o;
    return best;
}
Clip* neighborBefore(Sequence& seq, const Clip& c) {
    Clip* best = nullptr;
    for (auto& o : seq.clips)
        if (o.trackId == c.trackId && o.id != c.id && o.endUs() <= c.startUs + 1 && (!best || o.endUs() > best->endUs())) best = &o;
    return best;
}

} // namespace

std::string addClip(Sequence& seq, const std::string& trackId, const std::string& assetId,
                    Us timelineStartUs, Us sourceInUs, Us durationUs, Project& projectForIds) {
    if (durationUs <= 0) return "";
    if (!seq.findTrack(trackId)) return "";
    Clip c;
    c.id = projectForIds.newId("clip");
    c.name = assetId;
    c.assetId = assetId;
    c.trackId = trackId;
    c.startUs = std::max<Us>(0, timelineStartUs);
    c.sourceInUs = std::max<Us>(0, sourceInUs);
    c.durationUs = durationUs;
    seq.clips.push_back(std::move(c));
    return seq.clips.back().id;
}

bool removeClip(Sequence& seq, const std::string& clipId) {
    for (auto it = seq.clips.begin(); it != seq.clips.end(); ++it) {
        if (it->id == clipId) { seq.clips.erase(it); return true; }
    }
    // Transitions referencing the clip go with it.
    seq.transitions.erase(std::remove_if(seq.transitions.begin(), seq.transitions.end(),
                                         [&](const Transition& t) { return t.outClipId == clipId || t.inClipId == clipId; }),
                          seq.transitions.end());
    return false;
}

std::string splitClip(Sequence& seq, const std::string& clipId, Us atTimelineUs, Project& projectForIds) {
    Clip* c = mutableClip(seq, clipId);
    if (!c) return "";
    if (atTimelineUs <= c->startUs || atTimelineUs >= c->endUs()) return "";
    Us leftDur = atTimelineUs - c->startUs;
    Clip right = *c;
    right.id = projectForIds.newId("clip");
    right.name = c->name + " (2)";
    right.startUs = atTimelineUs;
    right.durationUs = c->durationUs - leftDur;
    right.sourceInUs = c->sourceTimeAt(atTimelineUs);
    if (c->freeze) right.sourceInUs = c->freezeSourceUs;
    // Re-base right-half keyframes to the new clip's local time origin.
    rebaseKeyframes(right, leftDur);
    // Fade handling: right half loses fade-in, left half loses fade-out.
    right.fadeInUs = 0;
    c->durationUs = leftDur;
    c->fadeOutUs = 0;
    if (c->freeze) { /* frozen source spans the whole clip; keep */ }
    seq.clips.push_back(std::move(right));
    return seq.clips.back().id;
}

bool slipClip(Sequence& seq, const std::string& clipId, Us deltaSourceUs, Us sourceDurationUs) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || c->freeze) return false;
    Us in = c->sourceInUs + deltaSourceUs;
    if (in < 0) in = 0;
    if (sourceDurationUs > 0) {
        Us srcDur = c->sourceDurationUs();
        if (in + srcDur > sourceDurationUs) in = sourceDurationUs - srcDur;
        if (in < 0) in = 0;
    }
    c->sourceInUs = in;
    return true;
}

bool slideClip(Sequence& seq, const std::string& clipId, Us deltaUs, Us sourceDurationUs) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || deltaUs == 0) return false;
    Clip* before = neighborBefore(seq, *c);
    Clip* after = neighborAfter(seq, *c);
    Us newStart = c->startUs + deltaUs;
    if (newStart < 0) return false;
    if (before && newStart < before->endUs()) deltaUs = before->endUs() - c->startUs, newStart = c->startUs + deltaUs;
    if (after && newStart + c->durationUs > after->startUs) {
        deltaUs = after->startUs - c->durationUs - c->startUs;
        newStart = c->startUs + deltaUs;
        if (before && newStart < before->endUs()) return false;
    }
    if (deltaUs == 0) return false;
    // Neighbors absorb/extend their source media to fill the vacated space.
    if (before) {
        Us nd = (newStart - before->startUs);
        if (before->endUs() != newStart) {
            if (sourceDurationUs > 0 && !before->freeze) {
                // Clamp by before clip's own source length estimate via its sourceIn+dur.
                Us maxEnd = before->sourceInUs + before->sourceDurationUs() + deltaUs;
                if (deltaUs > 0 && maxEnd > sourceDurationUs) return false;
            }
            before->durationUs = nd;
        }
    }
    if (after) {
        Us oldAfterStart = after->startUs;
        after->startUs = newStart + c->durationUs;
        Us moved = after->startUs - oldAfterStart;
        after->sourceInUs = std::max<Us>(0, after->sourceInUs + secondsToUs(usToSeconds(moved) * after->speed) * (after->reverse ? -1 : 1));
        after->durationUs = std::max<Us>(0, after->durationUs - moved);
        if (after->durationUs == 0) { std::string aid = after->id; removeClip(seq, aid); }
    }
    c->startUs = newStart;
    return true;
}

bool rollEdit(Sequence& seq, const std::string& clipId, Us deltaUs, Us sourceDurationUs) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || deltaUs == 0) return false;
    Clip* next = neighborAfter(seq, *c);
    if (!next) return false;
    // Roll: c tail and next head move together; edit point must stay contiguous.
    Us boundary = c->endUs();
    Us newBoundary = boundary + deltaUs;
    if (newBoundary <= c->startUs + 1 || newBoundary >= next->endUs() - 1) return false;
    Us aNewDur = newBoundary - c->startUs;
    Us bNewDur = next->endUs() - newBoundary;
    if (sourceDurationUs > 0 && !c->freeze) {
        Us aSrcEnd = c->sourceInUs + secondsToUs(usToSeconds(aNewDur) * c->speed);
        if (deltaUs > 0 && aSrcEnd > sourceDurationUs) return false;
    }
    c->durationUs = aNewDur;
    Us bOldStart = next->startUs;
    next->startUs = newBoundary;
    next->durationUs = bNewDur;
    Us moved = newBoundary - bOldStart;
    if (!next->freeze) {
        Us srcMoved = secondsToUs(usToSeconds(moved) * next->speed);
        next->sourceInUs = std::max<Us>(0, next->sourceInUs + (next->reverse ? -srcMoved : srcMoved));
    }
    return true;
}

bool trimClip(Sequence& seq, const std::string& clipId, TrimEdge edge, Us deltaUs, TrimMode mode,
              Us sourceDurationUs, Rational fps) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || deltaUs == 0) return false;
    const Us minDur = framesToUs(1, fps.valid() ? fps : seq.fps);
    if (mode == TrimMode::Slip) return slipClip(seq, clipId, deltaUs, sourceDurationUs);
    if (mode == TrimMode::Slide) return slideClip(seq, clipId, deltaUs, sourceDurationUs);
    if (mode == TrimMode::Roll) {
        // Roll applies at the tail (with next clip) or head (with previous clip).
        if (edge == TrimEdge::Tail) return rollEdit(seq, clipId, deltaUs, sourceDurationUs);
        Clip* prev = neighborBefore(seq, *c);
        if (!prev) return false;
        std::string prevId = prev->id;
        return rollEdit(seq, prevId, deltaUs, sourceDurationUs);
    }
    bool ripple = (mode == TrimMode::Ripple);
    if (edge == TrimEdge::Tail) {
        Us newDur = c->durationUs + deltaUs;
        if (newDur < minDur) newDur = minDur;
        if (sourceDurationUs > 0 && !c->freeze) {
            Us srcEnd = c->sourceInUs + secondsToUs(usToSeconds(newDur) * c->speed);
            if (srcEnd > sourceDurationUs) newDur = c->durationUs; // refuse growth past media end
            if (newDur == c->durationUs && deltaUs > 0) return false;
        }
        Us applied = newDur - c->durationUs;
        c->durationUs = newDur;
        if (ripple && applied != 0) rippleShift(seq, c->trackId, c->endUs() - applied + (applied > 0 ? applied : 0), 0); // no-op guard
        if (ripple && applied != 0) {
            // Shift everything after the (old) end on this track by the delta.
            Us pivot = c->endUs() - applied;
            for (auto& o : seq.clips)
                if (o.trackId == c->trackId && o.id != c->id && o.startUs >= pivot) o.startUs += applied;
        }
        return true;
    }
    // Head trim.
    Us newDur = c->durationUs - deltaUs;
    if (newDur < minDur) { deltaUs = c->durationUs - minDur; newDur = minDur; }
    Us newStart = c->startUs + deltaUs;
    if (newStart < 0) { newStart = 0; deltaUs = newStart - c->startUs; newDur = c->durationUs - deltaUs; }
    if (!c->freeze) {
        Us srcDelta = secondsToUs(usToSeconds(deltaUs) * c->speed);
        Us newIn = c->sourceInUs + (c->reverse ? -srcDelta : srcDelta);
        if (newIn < 0) { // cannot trim before source start
            Us adjust = c->reverse ? (c->sourceInUs + srcDelta) : -newIn;
            (void)adjust;
            if (!c->reverse) { deltaUs = -secondsToUs(usToSeconds(c->sourceInUs) / c->speed); newStart = c->startUs + deltaUs; newDur = c->durationUs - deltaUs; newIn = 0; }
            else newIn = 0;
        }
        if (sourceDurationUs > 0 && newIn + secondsToUs(usToSeconds(newDur) * c->speed) > sourceDurationUs && deltaUs < 0)
            return false;
        c->sourceInUs = std::max<Us>(0, newIn);
    }
    c->startUs = newStart;
    c->durationUs = newDur;
    if (ripple && deltaUs != 0) {
        // Head ripple: following clips on this track stay put relative to the
        // moved head gap closure is done by shifting clips after the old start.
        // Standard ripple-head moves the clip and everything after it.
        for (auto& o : seq.clips)
            if (o.trackId == c->trackId && o.id != c->id && o.startUs >= newStart) o.startUs += deltaUs;
        // The trimmed clip itself already moved by deltaUs; clips between old
        // start and new start none (contiguous by construction).
    }
    return true;
}

Us snappedTime(const Sequence& seq, Us candidateUs, const std::string& excludeClipId, Us thresholdUs) {
    if (thresholdUs <= 0) return candidateUs;
    Us best = candidateUs;
    std::int64_t bestDist = static_cast<std::int64_t>(thresholdUs) + 1;
    auto consider = [&](Us target) {
        std::int64_t d = std::llabs(static_cast<long long>(target - candidateUs));
        if (d < bestDist) { bestDist = d; best = target; }
    };
    consider(seq.playheadUs);
    for (const auto& m : seq.markers) consider(m.timeUs);
    if (seq.inPoint) consider(*seq.inPoint);
    if (seq.outPoint) consider(*seq.outPoint);
    for (const auto& c : seq.clips) {
        if (c.id == excludeClipId) continue;
        consider(c.startUs);
        consider(c.endUs());
    }
    return bestDist <= static_cast<std::int64_t>(thresholdUs) ? best : candidateUs;
}

bool moveClip(Sequence& seq, const std::string& clipId, Us newStartUs) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || newStartUs < 0) return false;
    c->startUs = newStartUs;
    return true;
}

void rippleShift(Sequence& seq, const std::string& trackId, Us fromUs, Us deltaUs) {
    if (deltaUs == 0) return;
    for (auto& c : seq.clips)
        if (c.trackId == trackId && c.startUs >= fromUs) c.startUs += deltaUs;
}
void rippleShiftAllTracks(Sequence& seq, Us fromUs, Us deltaUs) {
    if (deltaUs == 0) return;
    for (auto& c : seq.clips)
        if (c.startUs >= fromUs) c.startUs += deltaUs;
    for (auto& m : seq.markers)
        if (m.timeUs >= fromUs) m.timeUs += deltaUs;
}

bool rippleDelete(Sequence& seq, const std::string& clipId) {
    Clip* c = mutableClip(seq, clipId);
    if (!c) return false;
    std::string trackId = c->trackId;
    Us start = c->startUs;
    Us dur = c->durationUs;
    if (!removeClip(seq, clipId)) return false;
    rippleShift(seq, trackId, start, -dur);
    return true;
}

std::vector<Clip> copyClips(const Sequence& seq, const std::vector<std::string>& clipIds) {
    std::vector<Clip> out;
    Us minStart = 0;
    bool first = true;
    for (const auto& id : clipIds) {
        const Clip* c = seq.findClip(id);
        if (!c) continue;
        if (first || c->startUs < minStart) minStart = c->startUs;
        first = false;
    }
    for (const auto& id : clipIds) {
        const Clip* c = seq.findClip(id);
        if (!c) continue;
        Clip copy = *c;
        copy.startUs -= minStart; // paste offsets relative to earliest copied clip
        out.push_back(std::move(copy));
    }
    return out;
}

std::vector<std::string> pasteClips(Sequence& seq, const std::vector<Clip>& clips, Us dropTimeUs, Project& projectForIds) {
    std::vector<std::string> ids;
    for (const auto& src : clips) {
        Clip c = src;
        c.id = projectForIds.newId("clip");
        c.startUs = dropTimeUs + src.startUs;
        if (!seq.findTrack(c.trackId)) continue;
        seq.clips.push_back(std::move(c));
        ids.push_back(seq.clips.back().id);
    }
    return ids;
}

bool setClipSpeed(Sequence& seq, const std::string& clipId, double speed) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || speed <= 0.0 || std::abs(speed) < 1e-9) return false;
    double oldSpeed = c->speed;
    Us newDur = secondsToUs(usToSeconds(c->durationUs) * oldSpeed / speed);
    if (newDur <= 0) return false;
    scaleKeyframesForSpeed(*c, oldSpeed, speed);
    c->durationUs = newDur;
    c->speed = speed;
    return true;
}

bool setClipReverse(Sequence& seq, const std::string& clipId, bool reverse) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || c->reverse == reverse) return false;
    c->reverse = reverse;
    for (auto& kv : c->params) kv.second.mirror(c->durationUs);
    for (auto& fx : c->effects)
        for (auto& kv : fx.keyframes) kv.second.mirror(c->durationUs);
    for (auto& kv : c->mask.keyframes) kv.second.mirror(c->durationUs);
    return true;
}

bool freezeFrameAt(Sequence& seq, const std::string& clipId, Us timelineUs) {
    Clip* c = mutableClip(seq, clipId);
    if (!c || !c->contains(timelineUs)) return false;
    c->freeze = true;
    c->freezeSourceUs = c->sourceTimeAt(timelineUs);
    return true;
}

bool switchMulticamAngle(Sequence& seq, const std::string& clipId, int angle, const std::string& assetId) {
    Clip* c = mutableClip(seq, clipId);
    if (!c) return false;
    c->multicamAngle = angle;
    if (!assetId.empty()) {
        if (c->multicamGroupId.empty()) c->multicamGroupId = "mc-" + c->id;
        c->multicamAssets[std::to_string(angle)] = assetId;
        c->assetId = assetId;
    } else {
        auto it = c->multicamAssets.find(std::to_string(angle));
        if (it != c->multicamAssets.end()) c->assetId = it->second;
        else if (angle == 0 && !c->multicamAssets.empty()) c->assetId = c->multicamAssets.begin()->second;
        else return false;
    }
    return true;
}

std::string addMarker(Sequence& seq, Us timeUs, const std::string& name, Project& projectForIds) {
    Marker m;
    m.id = projectForIds.newId("marker");
    m.name = name;
    m.timeUs = timeUs;
    seq.markers.push_back(std::move(m));
    return seq.markers.back().id;
}
bool removeMarker(Sequence& seq, const std::string& markerId) {
    auto before = seq.markers.size();
    seq.markers.erase(std::remove_if(seq.markers.begin(), seq.markers.end(), [&](const Marker& m) { return m.id == markerId; }), seq.markers.end());
    return seq.markers.size() != before;
}

std::string addTrack(Sequence& seq, TrackKind kind, const std::string& name, Project& projectForIds) {
    Track t;
    t.id = projectForIds.newId("track");
    t.name = name;
    t.kind = kind;
    // Keep video tracks before audio/subtitle in tracks[] order.
    std::size_t pos = seq.tracks.size();
    for (std::size_t i = 0; i < seq.tracks.size(); ++i) {
        if (kind == TrackKind::Video && seq.tracks[i].kind != TrackKind::Video) { pos = i; break; }
        if (kind == TrackKind::Audio && seq.tracks[i].kind == TrackKind::Subtitle) { pos = i; break; }
    }
    seq.tracks.insert(seq.tracks.begin() + static_cast<std::ptrdiff_t>(pos), std::move(t));
    return seq.tracks[pos].id;
}

bool removeTrack(Sequence& seq, const std::string& trackId) {
    auto it = std::find_if(seq.tracks.begin(), seq.tracks.end(), [&](const Track& t) { return t.id == trackId; });
    if (it == seq.tracks.end()) return false;
    seq.tracks.erase(it);
    seq.clips.erase(std::remove_if(seq.clips.begin(), seq.clips.end(), [&](const Clip& c) { return c.trackId == trackId; }), seq.clips.end());
    seq.transitions.erase(std::remove_if(seq.transitions.begin(), seq.transitions.end(), [&](const Transition& t) { return t.trackId == trackId; }), seq.transitions.end());
    return true;
}

std::string addTransition(Sequence& seq, const std::string& trackId, const std::string& outClipId,
                          const std::string& inClipId, const std::string& type, Us startUs, Us durationUs,
                          Project& projectForIds) {
    const Clip* a = seq.findClip(outClipId);
    const Clip* b = seq.findClip(inClipId);
    if (!a || !b || durationUs <= 0) return "";
    if (type == "cut") durationUs = 0; // cuts are represented as abutting clips; still record for completeness
    Transition t;
    t.id = projectForIds.newId("trans");
    t.trackId = trackId;
    t.outClipId = outClipId;
    t.inClipId = inClipId;
    t.type = type;
    t.startUs = startUs;
    t.durationUs = durationUs;
    seq.transitions.push_back(std::move(t));
    return seq.transitions.back().id;
}

bool removeTransition(Sequence& seq, const std::string& transitionId) {
    auto before = seq.transitions.size();
    seq.transitions.erase(std::remove_if(seq.transitions.begin(), seq.transitions.end(), [&](const Transition& t) { return t.id == transitionId; }), seq.transitions.end());
    return seq.transitions.size() != before;
}

bool overlapsAny(const Sequence& seq, const std::string& trackId, Us startUs, Us endUs, const std::string& exclId) {
    for (const auto& c : seq.clips)
        if (c.trackId == trackId && c.id != exclId && startUs < c.endUs() && endUs > c.startUs) return true;
    return false;
}

Us clampStart(const Sequence& seq, const std::string& trackId, Us candidate, Us duration, const std::string& exclId) {
    if (candidate < 0) candidate = 0;
    if (!overlapsAny(seq, trackId, candidate, candidate + duration, exclId)) return candidate;
    // Nudge right past the furthest overlapping clip end (simple deterministic rule).
    Us moved = candidate;
    bool again = true;
    int guard = 0;
    while (again && guard++ < 1000) {
        again = false;
        for (const auto& c : seq.clips) {
            if (c.trackId == trackId && c.id != exclId && moved < c.endUs() && moved + duration > c.startUs) {
                moved = c.endUs();
                again = true;
            }
        }
    }
    return moved;
}

} // namespace vier::timeline
