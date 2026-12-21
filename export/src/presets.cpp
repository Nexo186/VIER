// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 additions (youtube_1080p_hevc and youtube_1080p_av1 presets): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
#include "vier/export/presets.hpp"

namespace vier {

std::vector<ExportPreset> builtinPresets() {
    return {
        {"youtube_1080p", "YouTube 1080p", "mp4", "h264", "aac", 1920, 1080, Rational{30, 1}, 16000, 192, "H.264 + AAC, 16 Mbps"},
        {"youtube_1080p_hevc", "YouTube 1080p HEVC", "mp4", "hevc", "aac", 1920, 1080, Rational{30, 1}, 12000, 192, "H.265/HEVC + AAC, 12 Mbps (hardware when available)"},
        {"youtube_1080p_av1", "YouTube 1080p AV1", "mp4", "av1", "aac", 1920, 1080, Rational{30, 1}, 8000, 192, "AV1 + AAC, 8 Mbps (hardware when available)"},
        {"youtube_4k", "YouTube 4K", "mp4", "h264", "aac", 3840, 2160, Rational{30, 1}, 45000, 192, "H.264 + AAC, 45 Mbps"},
        {"vertical_9x16", "Social Vertical 9:16", "mp4", "h264", "aac", 1080, 1920, Rational{30, 1}, 12000, 128, "1080x1920 for Reels/Shorts/TikTok"},
        {"square_1x1", "Social Square 1:1", "mp4", "h264", "aac", 1080, 1080, Rational{30, 1}, 10000, 128, "1080x1080 square"},
        {"prores_422", "ProRes 422 (MOV)", "mov", "prores", "pcm", 0, 0, Rational{0, 1}, 0, 0, "Apple ProRes 422, PCM audio"},
        {"dnxhr_hq", "DNxHR HQ (MOV)", "mov", "dnxhr", "pcm", 0, 0, Rational{0, 1}, 0, 0, "Avid DNxHR HQ, PCM audio"},
        {"webm_vp9", "WebM VP9", "webm", "vp9", "opus", 1920, 1080, Rational{30, 1}, 8000, 128, "VP9 + Opus for the web"},
        {"gif", "GIF", "gif", "gif", "none", 640, 0, Rational{15, 1}, 0, 0, "480-640px GIF at 15 fps"},
        {"avi_raw", "AVI (uncompressed)", "avi", "raw", "pcm", 0, 0, Rational{0, 1}, 0, 0, "Lossless raw RGB + PCM (no FFmpeg needed)"},
        {"wav_audio", "Audio only (WAV)", "wav", "none", "pcm", 0, 0, Rational{0, 1}, 0, 0, "48 kHz stereo WAV mixdown"},
        {"mp3_audio", "Audio only (MP3)", "mp3", "none", "mp3", 0, 0, Rational{0, 1}, 0, 192, "192 kbps MP3 (requires FFmpeg)"},
        {"frames_ppm", "Frame sequence (PPM)", "frames", "raw", "none", 0, 0, Rational{0, 1}, 0, 0, "PPM image sequence to a folder"},
    };
}

std::optional<ExportPreset> presetById(const std::string& id) {
    for (const auto& p : builtinPresets())
        if (p.id == id) return p;
    return std::nullopt;
}

bool presetRequiresFfmpeg(const ExportPreset& preset) {
    return preset.container == "mp4" || preset.container == "mov" || preset.container == "webm" ||
           preset.container == "gif" || preset.container == "mp3" ||
           (preset.videoCodec != "raw" && preset.videoCodec != "none" && !preset.videoCodec.empty());
}

} // namespace vier
