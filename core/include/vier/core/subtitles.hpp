// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <string>
#include <vector>

namespace vier {

struct SubtitleCue {
    Us startUs = 0;
    Us endUs = 0;
    std::string text;
};

std::vector<SubtitleCue> parseSrt(const std::string& content);
std::vector<SubtitleCue> parseVtt(const std::string& content);
std::vector<SubtitleCue> parseAss(const std::string& content);
std::vector<SubtitleCue> parseSubtitles(const std::string& path, const std::string& content);
std::string writeSrt(const std::vector<SubtitleCue>& cues);
std::string writeVtt(const std::vector<SubtitleCue>& cues);
std::string writeAss(const std::vector<SubtitleCue>& cues);
// "HH:MM:SS.mmm" / "HH:MM:SS,mmm" and MM:SS.mmm forms.
bool parseSubtitleTime(const std::string& text, Us& outUs);
std::string formatSubtitleTime(Us us, char separator); // ',' for SRT, '.' for VTT

} // namespace vier
