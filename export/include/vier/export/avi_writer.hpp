// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/audio_buffer.hpp"
#include "vier/media/frame.hpp"

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace vier {

// Uncompressed AVI (raw RGB24 DIB video + PCM16 audio) writer — playable in
// VLC/Windows Media Player without any codec packs. This is the software
// fallback when FFmpeg is unavailable; compressed formats (H.264, ProRes,
// DNxHR, GIF, ...) route to the FFmpeg encoder in ffmpeg_encoder.cpp.
class AviWriter {
public:
    bool open(const std::string& path, int width, int height, Rational fps,
              int audioSampleRate = 0, int audioChannels = 0);
    bool writeVideoFrame(const Frame& frame); // scaled to stream size if needed
    bool writeAudioChunk(const AudioBuffer& buffer); // interleaved after current video chunk
    bool finalize();
    bool isOpen() const { return file_.is_open(); }
    int framesWritten() const { return frameCount_; }
private:
    void writeU32At(std::streampos pos, std::uint32_t v);
    void writeU16At(std::streampos pos, std::uint16_t v);
    void writeTag(const char* tag) { file_.write(tag, 4); }
    std::ofstream file_;
    int width_ = 0, height_ = 0;
    Rational fps_{30, 1};
    int sampleRate_ = 0, channels_ = 0;
    int frameCount_ = 0;
    std::int64_t audioFrames_ = 0;
    std::streampos riffSizePos_, hdrlSizePos_, moviSizePos_, strhSizePosV_, strhSizePosA_;
    std::streampos avihTotalFramesPos_, avihTotalBytesPos_;
    std::streampos strhLengthPosV_, strhLengthPosA_;
    std::streampos moviStartPos_;
    struct IndexEntry { char id[4]; std::uint32_t flags; std::uint32_t offset; std::uint32_t size; };
    std::vector<IndexEntry> index_;
    bool audioStream_ = false;
};

} // namespace vier
