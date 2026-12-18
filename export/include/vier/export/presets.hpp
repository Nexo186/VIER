// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/time.hpp"

#include <optional>
#include <string>
#include <vector>

namespace vier {

struct ExportPreset {
    std::string id;
    std::string name;
    std::string container; // mp4|mov|webm|avi|wav|gif|frames|ppm
    std::string videoCodec; // h264|hevc|prores|dnxhr|vp9|gif|raw|none
    std::string audioCodec; // aac|pcm|mp3|opus|none
    int width = 0;          // 0 = sequence size
    int height = 0;
    Rational fps{0, 1};     // invalid = sequence fps
    int videoBitrateKbps = 0;
    int audioBitrateKbps = 128;
    std::string description;
};

std::vector<ExportPreset> builtinPresets();
std::optional<ExportPreset> presetById(const std::string& id);
bool presetRequiresFfmpeg(const ExportPreset& preset);

} // namespace vier
