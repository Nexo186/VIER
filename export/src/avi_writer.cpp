// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/export/avi_writer.hpp"

#include <algorithm>
#include <cstring>

namespace vier {
namespace {
void putU32(std::ofstream& f, std::uint32_t v) {
    unsigned char b[4] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8),
                          static_cast<unsigned char>(v >> 16), static_cast<unsigned char>(v >> 24)};
    f.write(reinterpret_cast<char*>(b), 4);
}
void putU16(std::ofstream& f, std::uint16_t v) {
    unsigned char b[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8)};
    f.write(reinterpret_cast<char*>(b), 2);
}
void putU32Zero(std::ofstream& f) {
    unsigned char b[4] = {0, 0, 0, 0};
    f.write(reinterpret_cast<char*>(b), 4);
}
} // namespace

void AviWriter::writeU32At(std::streampos pos, std::uint32_t v) {
    std::streampos cur = file_.tellp();
    file_.seekp(pos);
    putU32(file_, v);
    file_.seekp(cur);
}
void AviWriter::writeU16At(std::streampos pos, std::uint16_t v) {
    std::streampos cur = file_.tellp();
    file_.seekp(pos);
    putU16(file_, v);
    file_.seekp(cur);
}

bool AviWriter::open(const std::string& path, int width, int height, Rational fps,
                     int audioSampleRate, int audioChannels) {
    if (width <= 0 || height <= 0) return false;
    width_ = width;
    height_ = height;
    fps_ = fps.valid() ? fps : Rational{30, 1};
    sampleRate_ = audioSampleRate;
    channels_ = audioChannels;
    audioStream_ = sampleRate_ > 0 && channels_ > 0;
    file_.open(path, std::ios::binary | std::ios::trunc);
    if (!file_) return false;

    auto putTag = [&](const char* tag) { file_.write(tag, 4); };

    // RIFF header (size patched at finalize).
    putTag("RIFF");
    riffSizePos_ = file_.tellp();
    putU32Zero(file_);
    putTag("AVI ");

    // LIST hdrl
    putTag("LIST");
    hdrlSizePos_ = file_.tellp();
    putU32Zero(file_);
    putTag("hdrl");

    // avih (56 bytes)
    putTag("avih");
    putU32(file_, 56);
    putU32(file_, static_cast<std::uint32_t>(1000000 / fps_.toDouble())); // dwMicroSecPerFrame
    // dwMaxBytesPerSec placeholder patched later (pos next).
    std::streampos maxBytesPos = file_.tellp();
    putU32Zero(file_);
    putU32(file_, 0); // dwPaddingGranularity
    putU32(file_, 0x10); // dwFlags: AVIF_HASINDEX
    avihTotalFramesPos_ = file_.tellp();
    putU32Zero(file_); // dwTotalFrames patched later
    putU32(file_, 0); // dwInitialFrames
    putU32(file_, audioStream_ ? 2 : 1); // dwStreams
    putU32(file_, static_cast<std::uint32_t>(width * height * 3)); // dwSuggestedBufferSize
    putU32(file_, static_cast<std::uint32_t>(width));
    putU32(file_, static_cast<std::uint32_t>(height));
    for (int i = 0; i < 4; ++i) putU32Zero(file_); // dwReserved
    avihTotalBytesPos_ = maxBytesPos;

    // Video stream list.
    std::streampos videoStrlListPos = file_.tellp();
    putTag("LIST");
    std::streampos videoStrlSizePos = file_.tellp();
    putU32Zero(file_);
    putTag("strl");
    // strh (64 bytes)
    putTag("strh");
    putU32(file_, 64);
    putTag("vids");
    putTag("DIB ");
    putU32Zero(file_);  // dwFlags
    putU32(file_, 0);   // dwPriority/wLanguage combined-ish (kept zero)
    putU32(file_, 0); // dwInitialFrames
    putU32(file_, static_cast<std::uint32_t>(fps_.den)); // dwScale
    putU32(file_, static_cast<std::uint32_t>(fps_.num)); // dwRate
    putU32(file_, 0); // dwStart
    strhLengthPosV_ = file_.tellp();
    putU32Zero(file_); // dwLength patched
    putU32(file_, static_cast<std::uint32_t>(width * height * 3)); // dwSuggestedBufferSize
    putU32(file_, 0xffffffffu); // dwQuality -1
    putU32(file_, static_cast<std::uint32_t>(width * height * 3)); // dwSampleSize
    putU16(file_, 0); putU16(file_, 0); // rcFrame left/top
    putU16(file_, static_cast<std::uint16_t>(width)); putU16(file_, static_cast<std::uint16_t>(height));
    // strf BITMAPINFOHEADER (40 bytes)
    putTag("strf");
    putU32(file_, 40);
    putU32(file_, 40); // biSize
    putU32(file_, static_cast<std::uint32_t>(width));
    putU32(file_, static_cast<std::uint32_t>(height)); // positive = bottom-up DIB
    putU16(file_, 1);
    putU16(file_, 24);
    putU32(file_, 0); // BI_RGB
    putU32(file_, static_cast<std::uint32_t>(width * height * 3));
    for (int i = 0; i < 4; ++i) putU32Zero(file_);
    std::streampos videoStrlEnd = file_.tellp();
    writeU32At(videoStrlSizePos, static_cast<std::uint32_t>(videoStrlEnd - videoStrlListPos - 8));
    (void)strhSizePosV_;

    std::streampos strhSizePosA_{};
    if (audioStream_) {
        std::streampos audioStrlListPos = file_.tellp();
        putTag("LIST");
        std::streampos audioStrlSizePos = file_.tellp();
        putU32Zero(file_);
        putTag("strl");
        putTag("strh");
        putU32(file_, 64);
        putTag("auds");
        putTag("pcm ");
        putU32Zero(file_);
        putU32Zero(file_);
        putU32(file_, 0); // dwInitialFrames
        putU32(file_, static_cast<std::uint32_t>(channels_ * 2)); // dwScale blocks
        putU32(file_, static_cast<std::uint32_t>(sampleRate_)); // dwRate
        putU32(file_, 0);
        strhLengthPosA_ = file_.tellp();
        putU32Zero(file_);
        putU32(file_, static_cast<std::uint32_t>(sampleRate_ * channels_ * 2));
        putU32(file_, 0xffffffffu);
        putU32(file_, static_cast<std::uint32_t>(channels_ * 2));
        putU16(file_, 0); putU16(file_, 0); putU16(file_, 0); putU16(file_, 0);
        // strf WAVEFORMATEX (18 bytes)
        putTag("strf");
        putU32(file_, 18);
        putU16(file_, 1); // PCM
        putU16(file_, static_cast<std::uint16_t>(channels_));
        putU32(file_, static_cast<std::uint32_t>(sampleRate_));
        putU32(file_, static_cast<std::uint32_t>(sampleRate_ * channels_ * 2));
        putU16(file_, static_cast<std::uint16_t>(channels_ * 2));
        putU16(file_, 16);
        putU16(file_, 0);
        std::streampos audioStrlEnd = file_.tellp();
        writeU32At(audioStrlSizePos, static_cast<std::uint32_t>(audioStrlEnd - audioStrlListPos - 8));
        strhSizePosA_ = audioStrlSizePos;
        (void)strhSizePosA_;
        (void)strhSizePosA_;
    }

    std::streampos hdrlEnd = file_.tellp();
    writeU32At(hdrlSizePos_, static_cast<std::uint32_t>(hdrlEnd - hdrlSizePos_ - 4));

    // LIST movi
    putTag("LIST");
    moviSizePos_ = file_.tellp();
    putU32Zero(file_);
    moviStartPos_ = file_.tellp();
    putTag("movi");
    return static_cast<bool>(file_);
}

bool AviWriter::writeVideoFrame(const Frame& frame) {
    if (!isOpen()) return false;
    Frame f = frame;
    if (f.width != width_ || f.height != height_) f = f.scaledTo(width_, height_);
    if (f.empty()) return false;
    std::streampos chunkPos = file_.tellp();
    // Index offset relative to the 'movi' fourcc position.
    std::uint32_t relOffset = static_cast<std::uint32_t>(chunkPos - moviStartPos_ + 4);
    IndexEntry e{};
    std::memcpy(e.id, "00db", 4);
    e.flags = 0x10; // AVIIF_KEYFRAME
    e.offset = relOffset;
    std::uint32_t rowBytes = static_cast<std::uint32_t>(width_) * 3;
    if (rowBytes % 4) rowBytes += 4 - (rowBytes % 4);
    e.size = rowBytes * static_cast<std::uint32_t>(height_);
    index_.push_back(e);

    writeTag("00db");
    putU32(file_, e.size);
    std::vector<unsigned char> row(rowBytes);
    for (int y = height_ - 1; y >= 0; --y) { // DIB bottom-up, BGR
        for (int x = 0; x < width_; ++x) {
            auto p = f.pixel(x, y);
            row[static_cast<std::size_t>(x) * 3] = p[2];
            row[static_cast<std::size_t>(x) * 3 + 1] = p[1];
            row[static_cast<std::size_t>(x) * 3 + 2] = p[0];
        }
        for (std::uint32_t x = static_cast<std::uint32_t>(width_) * 3; x < rowBytes; ++x) row[x] = 0;
        file_.write(reinterpret_cast<char*>(row.data()), rowBytes);
    }
    ++frameCount_;
    return static_cast<bool>(file_);
}

bool AviWriter::writeAudioChunk(const AudioBuffer& buffer) {
    if (!isOpen() || !audioStream_ || buffer.frameCount() == 0) return true;
    AudioBuffer buf = buffer;
    if (buf.sampleRate != sampleRate_) buf = buf.resampledTo(sampleRate_);
    if (buf.channels != channels_) buf = buf.remixedTo(channels_);
    std::streampos chunkPos = file_.tellp();
    std::uint32_t relOffset = static_cast<std::uint32_t>(chunkPos - moviStartPos_ + 4);
    std::uint32_t dataBytes = static_cast<std::uint32_t>(buf.samples.size() * 2);
    IndexEntry e{};
    std::memcpy(e.id, "01wb", 4);
    e.flags = 0;
    e.offset = relOffset;
    e.size = dataBytes;
    index_.push_back(e);
    writeTag("01wb");
    putU32(file_, dataBytes);
    for (float s : buf.samples) {
        float c = std::max(-1.0f, std::min(1.0f, s));
        putU16(file_, static_cast<std::uint16_t>(static_cast<std::int16_t>(c * 32767.0f)));
    }
    if (dataBytes % 2) { unsigned char z = 0; file_.write(reinterpret_cast<char*>(&z), 1); }
    audioFrames_ += buf.frameCount();
    return static_cast<bool>(file_);
}

bool AviWriter::finalize() {
    if (!isOpen()) return false;
    std::streampos moviEnd = file_.tellp();
    // idx1
    writeTag("idx1");
    putU32(file_, static_cast<std::uint32_t>(index_.size() * 16));
    for (const auto& e : index_) {
        file_.write(e.id, 4);
        putU32(file_, e.flags);
        putU32(file_, e.offset);
        putU32(file_, e.size);
    }
    std::streampos fileEnd = file_.tellp();
    // Patch sizes.
    writeU32At(riffSizePos_, static_cast<std::uint32_t>(static_cast<std::int64_t>(fileEnd) - 8));
    writeU32At(moviSizePos_, static_cast<std::uint32_t>(moviEnd - moviSizePos_ - 4));
    writeU32At(avihTotalFramesPos_, static_cast<std::uint32_t>(frameCount_));
    writeU32At(avihTotalBytesPos_, static_cast<std::uint32_t>(std::min<std::int64_t>(0xffffffffLL, static_cast<std::int64_t>(fileEnd))));
    writeU32At(strhLengthPosV_, static_cast<std::uint32_t>(frameCount_));
    if (audioStream_) writeU32At(strhLengthPosA_, static_cast<std::uint32_t>(audioFrames_));
    file_.flush();
    file_.close();
    return true;
}

} // namespace vier
