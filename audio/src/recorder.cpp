// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/audio/recorder.hpp"

#include "vier/media/wav.hpp"

namespace vier {

bool VoiceOverRecorder::recordChunk() {
    if (!recording_ || !source_) return false;
    auto chunk = source_();
    if (!chunk) return false;
    if (captured_.frameCount() == 0) {
        captured_ = *chunk;
    } else {
        if (chunk->sampleRate != captured_.sampleRate) captured_ = captured_.resampledTo(chunk->sampleRate);
        captured_.samples.insert(captured_.samples.end(), chunk->samples.begin(), chunk->samples.end());
    }
    return true;
}

bool VoiceOverRecorder::saveWav(const std::string& path) const {
    if (captured_.frameCount() == 0) return false;
    return writeWav(path, captured_);
}

} // namespace vier
