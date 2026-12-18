// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/media/wav.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace vier {
namespace {

std::uint16_t u16le(const unsigned char* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t u32le(const unsigned char* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
void putU16(std::ofstream& out, std::uint16_t v) {
    unsigned char b[2] = {static_cast<unsigned char>(v & 0xFF), static_cast<unsigned char>((v >> 8) & 0xFF)};
    out.write(reinterpret_cast<char*>(b), 2);
}
void putU32(std::ofstream& out, std::uint32_t v) {
    unsigned char b[4] = {static_cast<unsigned char>(v & 0xFF), static_cast<unsigned char>((v >> 8) & 0xFF),
                          static_cast<unsigned char>((v >> 16) & 0xFF), static_cast<unsigned char>((v >> 24) & 0xFF)};
    out.write(reinterpret_cast<char*>(b), 4);
}

struct WavParsed {
    WavHeaderInfo info;
    std::vector<unsigned char> data;
    int audioFormat = 1;
};

std::optional<WavParsed> parseWavFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 44 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        return std::nullopt;
    WavParsed out;
    bool haveFmt = false;
    std::size_t i = 12;
    while (i + 8 <= bytes.size()) {
        const unsigned char* hdr = bytes.data() + i;
        std::uint32_t chunkSize = u32le(hdr + 4);
        std::size_t body = i + 8;
        if (std::memcmp(hdr, "fmt ", 4) == 0 && body + 16 <= bytes.size()) {
            out.audioFormat = u16le(bytes.data() + body);
            out.info.channels = u16le(bytes.data() + body + 2);
            out.info.sampleRate = static_cast<int>(u32le(bytes.data() + body + 4));
            out.info.bitsPerSample = u16le(bytes.data() + body + 14);
            haveFmt = true;
        } else if (std::memcmp(hdr, "data", 4) == 0) {
            std::size_t avail = bytes.size() - body;
            std::size_t take = std::min<std::size_t>(chunkSize, avail);
            out.data.assign(bytes.begin() + static_cast<std::ptrdiff_t>(body),
                            bytes.begin() + static_cast<std::ptrdiff_t>(body + take));
        }
        i = body + chunkSize + (chunkSize & 1u);
    }
    if (!haveFmt || out.info.sampleRate <= 0 || out.info.channels <= 0) return std::nullopt;
    int bytesPerFrame = out.info.channels * ((out.info.bitsPerSample + 7) / 8);
    if (bytesPerFrame <= 0) return std::nullopt;
    int frames = static_cast<int>(out.data.size() / static_cast<std::size_t>(bytesPerFrame));
    out.info.durationUs = out.info.sampleRate > 0 ? secondsToUs(static_cast<double>(frames) / out.info.sampleRate) : 0;
    return out;
}

} // namespace

AudioBuffer AudioBuffer::resampledTo(int newRate) const {
    if (newRate <= 0 || newRate == sampleRate || frameCount() == 0) return *this;
    AudioBuffer out;
    out.sampleRate = newRate;
    out.channels = channels;
    int newFrames = static_cast<int>(static_cast<double>(frameCount()) * newRate / sampleRate);
    out.samples.assign(static_cast<std::size_t>(newFrames) * channels, 0.0f);
    double ratio = static_cast<double>(sampleRate) / newRate;
    for (int i = 0; i < newFrames; ++i) {
        double srcPos = i * ratio;
        int s0 = static_cast<int>(srcPos);
        int s1 = std::min(frameCount() - 1, s0 + 1);
        double frac = srcPos - s0;
        for (int ch = 0; ch < channels; ++ch) {
            float a = at(s0, ch), b = at(s1, ch);
            out.set(i, ch, static_cast<float>(a + (b - a) * frac));
        }
    }
    return out;
}

AudioBuffer AudioBuffer::remixedTo(int newChannels) const {
    if (newChannels <= 0 || newChannels == channels) return *this;
    AudioBuffer out;
    out.sampleRate = sampleRate;
    out.channels = newChannels;
    int frames = frameCount();
    out.samples.assign(static_cast<std::size_t>(frames) * newChannels, 0.0f);
    for (int i = 0; i < frames; ++i) {
        float mono = 0.0f;
        for (int ch = 0; ch < channels; ++ch) mono += at(i, ch);
        mono /= static_cast<float>(std::max(1, channels));
        for (int ch = 0; ch < newChannels; ++ch) {
            float v = 0.0f;
            if (newChannels == 1) v = mono;
            else if (channels == 1) v = mono;
            else v = at(i, std::min(ch, channels - 1));
            out.set(i, ch, v);
        }
    }
    return out;
}

float AudioBuffer::peak() const {
    float p = 0.0f;
    for (float s : samples) p = std::max(p, std::abs(s));
    return p;
}
double AudioBuffer::rms() const {
    if (samples.empty()) return 0.0;
    double sum = 0.0;
    for (float s : samples) sum += static_cast<double>(s) * s;
    return std::sqrt(sum / static_cast<double>(samples.size()));
}

std::optional<WavHeaderInfo> probeWav(const std::string& path) {
    auto parsed = parseWavFile(path);
    if (!parsed) return std::nullopt;
    return parsed->info;
}

std::optional<AudioBuffer> readWav(const std::string& path) {
    auto parsed = parseWavFile(path);
    if (!parsed) return std::nullopt;
    AudioBuffer buf;
    buf.sampleRate = parsed->info.sampleRate;
    buf.channels = parsed->info.channels;
    int ch = std::max(1, buf.channels);
    int bytesPerSample = std::max(1, (parsed->info.bitsPerSample + 7) / 8);
    int frames = static_cast<int>(parsed->data.size() / static_cast<std::size_t>(ch * bytesPerSample));
    buf.samples.assign(static_cast<std::size_t>(frames) * ch, 0.0f);
    for (int i = 0; i < frames; ++i) {
        for (int c = 0; c < ch; ++c) {
            std::size_t off = (static_cast<std::size_t>(i) * ch + c) * bytesPerSample;
            float v = 0.0f;
            if (parsed->audioFormat == 3 && bytesPerSample == 4) { // IEEE float
                float f;
                std::memcpy(&f, parsed->data.data() + off, 4);
                v = f;
            } else if (bytesPerSample == 2) {
                std::int16_t s = static_cast<std::int16_t>(u16le(parsed->data.data() + off));
                v = s / 32768.0f;
            } else if (bytesPerSample == 1) {
                v = (static_cast<int>(parsed->data[off]) - 128) / 128.0f;
            } else if (bytesPerSample == 3) {
                std::int32_t s = parsed->data[off] | (parsed->data[off + 1] << 8) | (parsed->data[off + 2] << 16);
                if (s & 0x800000) s |= ~0xFFFFFF;
                v = s / 8388608.0f;
            } else if (bytesPerSample == 4) {
                std::int32_t s = static_cast<std::int32_t>(u32le(parsed->data.data() + off));
                v = s / 2147483648.0f;
            }
            buf.samples[static_cast<std::size_t>(i) * ch + c] = v;
        }
    }
    return buf;
}

bool writeWav(const std::string& path, const AudioBuffer& buffer) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    int ch = std::max(1, buffer.channels);
    std::uint32_t sr = static_cast<std::uint32_t>(std::max(1, buffer.sampleRate));
    std::uint32_t dataBytes = static_cast<std::uint32_t>(buffer.samples.size() * 2);
    out.write("RIFF", 4);
    putU32(out, 36 + dataBytes);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    putU32(out, 16);
    putU16(out, 1); // PCM
    putU16(out, static_cast<std::uint16_t>(ch));
    putU32(out, sr);
    putU32(out, sr * static_cast<std::uint32_t>(ch) * 2);
    putU16(out, static_cast<std::uint16_t>(ch * 2));
    putU16(out, 16);
    out.write("data", 4);
    putU32(out, dataBytes);
    for (float s : buffer.samples) {
        float c = std::max(-1.0f, std::min(1.0f, s));
        auto v = static_cast<std::int16_t>(c * 32767.0f);
        putU16(out, static_cast<std::uint16_t>(v));
    }
    out.flush();
    return static_cast<bool>(out);
}

} // namespace vier
