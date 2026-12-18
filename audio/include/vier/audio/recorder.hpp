// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/audio_buffer.hpp"

#include <functional>
#include <optional>
#include <string>

namespace vier {

// Voice-over recorder. The *source* is injected (Qt Multimedia / miniaudio
// in the GUI, a fake source in tests), so recording logic (chunking, WAV
// write) is fully testable headlessly.
class VoiceOverRecorder {
public:
    using SourceFn = std::function<std::optional<AudioBuffer>()>; // next chunk
    explicit VoiceOverRecorder(SourceFn source) : source_(std::move(source)) {}
    void setSource(SourceFn source) { source_ = std::move(source); }
    bool recordChunk(); // pulls one chunk from the source
    bool isRecording() const { return recording_; }
    void start() { recording_ = true; }
    void stop() { recording_ = false; }
    const AudioBuffer& captured() const { return captured_; }
    void clear() { captured_ = AudioBuffer{}; recording_ = false; }
    bool saveWav(const std::string& path) const;
private:
    SourceFn source_;
    AudioBuffer captured_;
    bool recording_ = false;
};

} // namespace vier
