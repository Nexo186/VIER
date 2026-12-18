// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/subtitles.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace vier {
namespace {

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}
std::vector<std::string> splitLines(const std::string& content) {
    std::vector<std::string> lines;
    std::istringstream in(content);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}
std::string stripTags(const std::string& s) {
    std::string out;
    bool inTag = false;
    for (char c : s) {
        if (c == '<') inTag = true;
        else if (c == '>') inTag = false;
        else if (!inTag) out += c;
    }
    return trim(out);
}
bool parseArrowLine(const std::string& line, Us& start, Us& end) {
    std::size_t arrow = line.find("-->");
    if (arrow == std::string::npos) return false;
    std::string a = trim(line.substr(0, arrow));
    std::string rest = trim(line.substr(arrow + 3));
    std::size_t sp = rest.find_first_of(" \t");
    std::string b = trim(sp == std::string::npos ? rest : rest.substr(0, sp));
    return parseSubtitleTime(a, start) && parseSubtitleTime(b, end);
}

} // namespace

bool parseSubtitleTime(const std::string& text, Us& outUs) {
    std::string t = trim(text);
    // Normalize comma to dot for sscanf simplicity.
    for (auto& c : t) if (c == ',') c = '.';
    int h = 0, m = 0, s = 0, ms = 0;
    if (std::sscanf(t.c_str(), "%d:%d:%d.%d", &h, &m, &s, &ms) == 4) {
        // millisecond field may have trailing digits; sscanf %d grabs them all,
        // rescale by digit count.
        std::size_t dot = t.find('.');
        int digits = 0;
        for (std::size_t i = dot + 1; i < t.size() && std::isdigit(static_cast<unsigned char>(t[i])); ++i) ++digits;
        while (digits > 3) { ms /= 10; --digits; }
        while (digits < 3) { ms *= 10; ++digits; }
        outUs = ((static_cast<Us>(h) * 3600 + static_cast<Us>(m) * 60 + s) * kUsPerSecond) + static_cast<Us>(ms) * 1000;
        return true;
    }
    if (std::sscanf(t.c_str(), "%d:%d.%d", &m, &s, &ms) == 3) {
        outUs = (static_cast<Us>(m) * 60 + s) * kUsPerSecond + static_cast<Us>(ms) * 1000;
        return true;
    }
    return false;
}

std::string formatSubtitleTime(Us us, char separator) {
    if (us < 0) us = 0;
    Us ms = us / 1000;
    int h = static_cast<int>(ms / 3600000);
    int m = static_cast<int>((ms / 60000) % 60);
    int s = static_cast<int>((ms / 1000) % 60);
    int milli = static_cast<int>(ms % 1000);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d%c%03d", h, m, s, separator, milli);
    return buf;
}

std::vector<SubtitleCue> parseSrt(const std::string& content) {
    std::vector<SubtitleCue> cues;
    auto lines = splitLines(content);
    std::size_t i = 0;
    while (i < lines.size()) {
        if (trim(lines[i]).empty()) { ++i; continue; }
        // Index line (optional-ish in SRT).
        ++i;
        if (i >= lines.size()) break;
        Us start = 0, end = 0;
        if (!parseArrowLine(lines[i], start, end)) { continue; }
        ++i;
        std::string text;
        while (i < lines.size() && !trim(lines[i]).empty()) {
            if (!text.empty()) text += '\n';
            text += lines[i];
            ++i;
        }
        cues.push_back(SubtitleCue{start, end, text});
    }
    std::sort(cues.begin(), cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) { return a.startUs < b.startUs; });
    return cues;
}

std::vector<SubtitleCue> parseVtt(const std::string& content) {
    std::vector<SubtitleCue> cues;
    auto lines = splitLines(content);
    std::size_t i = 0;
    if (!lines.empty() && lines[0].rfind("WEBVTT", 0) == 0) i = 1;
    while (i < lines.size()) {
        if (trim(lines[i]).empty()) { ++i; continue; }
        // Optional cue identifier line.
        Us start = 0, end = 0;
        if (!parseArrowLine(lines[i], start, end)) {
            ++i;
            if (i >= lines.size() || !parseArrowLine(lines[i], start, end)) continue;
        }
        ++i;
        std::string text;
        while (i < lines.size() && !trim(lines[i]).empty()) {
            if (!text.empty()) text += '\n';
            text += stripTags(lines[i]);
            ++i;
        }
        cues.push_back(SubtitleCue{start, end, text});
    }
    std::sort(cues.begin(), cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) { return a.startUs < b.startUs; });
    return cues;
}

std::vector<SubtitleCue> parseAss(const std::string& content) {
    std::vector<SubtitleCue> cues;
    auto lines = splitLines(content);
    // ASS times are H:MM:SS.cc (centiseconds) — parseSubtitleTime expects ms;
    // handled by converting via a dedicated parse below.
    auto parseAssTime = [](const std::string& text, Us& out) -> bool {
        std::string t = trim(text);
        int h = 0, m = 0, s = 0, cs = 0;
        if (std::sscanf(t.c_str(), "%d:%d:%d.%d", &h, &m, &s, &cs) != 4) return false;
        out = ((static_cast<Us>(h) * 3600 + static_cast<Us>(m) * 60 + s) * kUsPerSecond) + static_cast<Us>(cs) * 10000;
        return true;
    };
    for (const auto& line : lines) {
        if (line.rfind("Dialogue:", 0) != 0) continue;
        // Format: Dialogue: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text
        std::string rest = line.substr(9);
        std::vector<std::string> fields;
        std::size_t pos = 0;
        for (int f = 0; f < 9; ++f) {
            std::size_t comma = rest.find(',', pos);
            if (comma == std::string::npos) break;
            fields.push_back(trim(rest.substr(pos, comma - pos)));
            pos = comma + 1;
        }
        if (fields.size() < 3) continue;
        std::string text = rest.substr(pos);
        // Strip ASS override tags {...}.
        std::string cleaned;
        bool inTag = false;
        for (char c : text) {
            if (c == '{') inTag = true;
            else if (c == '}') inTag = false;
            else if (!inTag) cleaned += (c == '\\' ? '\n' : c);
        }
        Us start = 0, end = 0;
        if (!parseAssTime(fields[1], start) || !parseAssTime(fields[2], end)) continue;
        cues.push_back(SubtitleCue{start, end, trim(cleaned)});
    }
    std::sort(cues.begin(), cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) { return a.startUs < b.startUs; });
    return cues;
}

std::vector<SubtitleCue> parseSubtitles(const std::string& path, const std::string& content) {
    auto endsWith = [&](const char* suf) {
        std::string s(suf);
        return path.size() >= s.size() && path.compare(path.size() - s.size(), s.size(), s) == 0;
    };
    if (endsWith(".vtt")) return parseVtt(content);
    if (endsWith(".ass") || endsWith(".ssa")) return parseAss(content);
    return parseSrt(content);
}

std::string writeSrt(const std::vector<SubtitleCue>& cues) {
    std::string out;
    for (std::size_t i = 0; i < cues.size(); ++i) {
        out += std::to_string(i + 1) + "\n";
        out += formatSubtitleTime(cues[i].startUs, ',') + " --> " + formatSubtitleTime(cues[i].endUs, ',') + "\n";
        out += cues[i].text + "\n\n";
    }
    return out;
}
std::string writeVtt(const std::vector<SubtitleCue>& cues) {
    std::string out = "WEBVTT\n\n";
    for (const auto& c : cues) {
        out += formatSubtitleTime(c.startUs, '.') + " --> " + formatSubtitleTime(c.endUs, '.') + "\n";
        out += c.text + "\n\n";
    }
    return out;
}
std::string writeAss(const std::vector<SubtitleCue>& cues) {
    std::string out =
        "[Script Info]\nTitle: VIER Export\nScriptType: v4.00+\nPlayResX: 1920\nPlayResY: 1080\n\n"
        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour,"
        " Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow,"
        " Alignment, MarginL, MarginR, MarginV, Encoding\n"
        "Style: Default,Arial,48,&H00FFFFFF,&H0000FFFF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,2,10,10,10,1\n\n"
        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
    auto fmtAss = [](Us us) {
        // H:MM:SS.cc
        Us cs = us / 10000;
        int h = static_cast<int>(cs / 360000);
        int m = static_cast<int>((cs / 6000) % 60);
        int s = static_cast<int>((cs / 100) % 60);
        int c = static_cast<int>(cs % 100);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d:%02d.%02d", h, m, s, c);
        return std::string(buf);
    };
    for (const auto& cue : cues) {
        std::string text;
        for (char c : cue.text) text += (c == '\n' ? "\\N" : std::string(1, c));
        out += "Dialogue: 0," + fmtAss(cue.startUs) + "," + fmtAss(cue.endUs) + ",Default,,0,0,0,," + text + "\n";
    }
    return out;
}

} // namespace vier
