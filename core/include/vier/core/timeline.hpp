// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"

#include <string>
#include <vector>

namespace vier::timeline {

enum class TrimEdge { Head, Tail };
enum class TrimMode { Overwrite, Ripple, Roll, Slip, Slide };

// --- clip add/remove -------------------------------------------------------
std::string addClip(Sequence& seq, const std::string& trackId, const std::string& assetId,
                    Us timelineStartUs, Us sourceInUs, Us durationUs, Project& projectForIds);
bool removeClip(Sequence& seq, const std::string& clipId);
bool insertClipOverwrite(Sequence& seq, const std::string& clipId /*template*/, Us atUs); // helper used by paste

// --- split / razor ---------------------------------------------------------
// Splits at timeline time; returns the new (right-hand) clip id, or empty on failure.
// Keyframes/effects on the right half are re-based to the new clip's local time.
std::string splitClip(Sequence& seq, const std::string& clipId, Us atTimelineUs, Project& projectForIds);

// --- trim family ------------------------------------------------------------
// deltaUs signed: positive grows the clip. sourceDurationUs limits Slip/trim
// (pass 0 = unknown media, no source bound except >=0 sourceIn).
bool trimClip(Sequence& seq, const std::string& clipId, TrimEdge edge, Us deltaUs, TrimMode mode,
              Us sourceDurationUs = 0, Rational fps = Rational{30, 1});
bool rollEdit(Sequence& seq, const std::string& clipId, Us deltaUs, Us sourceDurationUs = 0); // clip's tail vs next head
bool slipClip(Sequence& seq, const std::string& clipId, Us deltaSourceUs, Us sourceDurationUs = 0);
bool slideClip(Sequence& seq, const std::string& clipId, Us deltaUs, Us sourceDurationUs = 0);

// --- move / snap ------------------------------------------------------------
Us snappedTime(const Sequence& seq, Us candidateUs, const std::string& excludeClipId, Us thresholdUs);
bool moveClip(Sequence& seq, const std::string& clipId, Us newStartUs);

// --- ripple delete / shift --------------------------------------------------
bool rippleDelete(Sequence& seq, const std::string& clipId);
void rippleShift(Sequence& seq, const std::string& trackId, Us fromUs, Us deltaUs);
void rippleShiftAllTracks(Sequence& seq, Us fromUs, Us deltaUs);

// --- copy / paste -----------------------------------------------------------
std::vector<Clip> copyClips(const Sequence& seq, const std::vector<std::string>& clipIds);
std::vector<std::string> pasteClips(Sequence& seq, const std::vector<Clip>& clips, Us dropTimeUs, Project& projectForIds);

// --- speed / reverse / freeze ----------------------------------------------
bool setClipSpeed(Sequence& seq, const std::string& clipId, double speed);
bool setClipReverse(Sequence& seq, const std::string& clipId, bool reverse);
bool freezeFrameAt(Sequence& seq, const std::string& clipId, Us timelineUs);

// --- multicam ---------------------------------------------------------------
bool switchMulticamAngle(Sequence& seq, const std::string& clipId, int angle, const std::string& assetId);

// --- markers / tracks / transitions ----------------------------------------
std::string addMarker(Sequence& seq, Us timeUs, const std::string& name, Project& projectForIds);
bool removeMarker(Sequence& seq, const std::string& markerId);
std::string addTrack(Sequence& seq, TrackKind kind, const std::string& name, Project& projectForIds);
bool removeTrack(Sequence& seq, const std::string& trackId);
std::string addTransition(Sequence& seq, const std::string& trackId, const std::string& outClipId,
                          const std::string& inClipId, const std::string& type, Us startUs, Us durationUs,
                          Project& projectForIds);
bool removeTransition(Sequence& seq, const std::string& transitionId);

// Utilities
bool overlapsAny(const Sequence& seq, const std::string& trackId, Us startUs, Us endUs, const std::string& exclId);
Us clampStart(const Sequence& seq, const std::string& trackId, Us candidate, Us duration, const std::string& exclId);

} // namespace vier::timeline
