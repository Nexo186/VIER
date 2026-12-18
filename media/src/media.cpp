// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/media/media.hpp"

#include "vier/core/subtitles.hpp"
#include "vier/media/wav.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace vier {
namespace {

std::string lowerExt(const std::string& path) {
    auto pos = path.find_last_of('.');
    if (pos == std::string::npos) return "";
    std::string ext = path.substr(pos);
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}
std::string baseName(const std::string& path) {
    auto pos = path.find_last_of("/\\");
    return pos == std::string::npos ? path : path.substr(pos + 1);
}
bool hasKnownNumberSuffix(const std::string& name) {
    // digits directly before extension
    auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return false;
    int digits = 0;
    for (std::size_t i = dot; i > 0 && std::isdigit(static_cast<unsigned char>(name[i - 1])); --i) ++digits;
    return digits >= 3;
}

Frame loadImageFileSoftware(const std::string& path) {
    Frame f;
    if (readPpm(path, f)) return f;
    return Frame{};
}

} // namespace

#ifdef VIER_HAS_FFMPEG
std::optional<MediaAsset> probeWithFfmpeg(const std::string& path);
#endif

// ---------------------------------------------------------------- Frame I/O
Frame Frame::solid(int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    Frame f;
    f.width = std::max(0, w);
    f.height = std::max(0, h);
    f.rgba.assign(static_cast<std::size_t>(f.width) * f.height * 4, 0);
    for (std::size_t i = 0; i + 3 < f.rgba.size(); i += 4) {
        f.rgba[i] = r; f.rgba[i + 1] = g; f.rgba[i + 2] = b; f.rgba[i + 3] = a;
    }
    return f;
}
Frame Frame::gradient(int w, int h) {
    Frame f;
    f.width = std::max(0, w);
    f.height = std::max(0, h);
    f.rgba.assign(static_cast<std::size_t>(f.width) * f.height * 4, 255);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::size_t o = (static_cast<std::size_t>(y) * w + x) * 4;
            f.rgba[o] = static_cast<std::uint8_t>(w > 1 ? x * 255 / (w - 1) : 0);
            f.rgba[o + 1] = static_cast<std::uint8_t>(h > 1 ? y * 255 / (h - 1) : 0);
            f.rgba[o + 2] = 128;
            f.rgba[o + 3] = 255;
        }
    return f;
}
Frame Frame::checker(int w, int h, int cell) {
    Frame f = solid(w, h, 32, 32, 32);
    int c = std::max(1, cell);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            bool on = ((x / c) + (y / c)) % 2 == 0;
            f.setPixel(x, y, on ? std::array<std::uint8_t, 4>{96, 96, 96, 255} : std::array<std::uint8_t, 4>{48, 48, 48, 255});
        }
    return f;
}
Frame Frame::scaledTo(int newW, int newH) const {
    if (empty() || newW <= 0 || newH <= 0) return Frame{};
    if (newW == width && newH == height) return *this;
    Frame out;
    out.width = newW;
    out.height = newH;
    out.rgba.assign(static_cast<std::size_t>(newW) * newH * 4, 0);
    for (int y = 0; y < newH; ++y) {
        double srcY = (y + 0.5) * height / newH - 0.5;
        int y0 = std::max(0, static_cast<int>(std::floor(srcY)));
        int y1 = std::min(height - 1, y0 + 1);
        double fy = std::max(0.0, std::min(1.0, srcY - y0));
        for (int x = 0; x < newW; ++x) {
            double srcX = (x + 0.5) * width / newW - 0.5;
            int x0 = std::max(0, static_cast<int>(std::floor(srcX)));
            int x1 = std::min(width - 1, x0 + 1);
            double fx = std::max(0.0, std::min(1.0, srcX - x0));
            auto p00 = pixelF(x0, y0), p10 = pixelF(x1, y0), p01 = pixelF(x0, y1), p11 = pixelF(x1, y1);
            std::array<double, 4> r;
            for (int c = 0; c < 4; ++c) {
                double top = p00[c] + (p10[c] - p00[c]) * fx;
                double bot = p01[c] + (p11[c] - p01[c]) * fx;
                r[c] = top + (bot - top) * fy;
            }
            out.setPixelF(x, y, r);
        }
    }
    return out;
}
Frame Frame::cropped(int x, int y, int w, int h) const {
    if (empty() || w <= 0 || h <= 0) return Frame{};
    Frame out;
    out.width = w;
    out.height = h;
    out.rgba.assign(static_cast<std::size_t>(w) * h * 4, 0);
    for (int yy = 0; yy < h; ++yy)
        for (int xx = 0; xx < w; ++xx) out.setPixel(xx, yy, pixel(x + xx, y + yy));
    return out;
}

bool writePpm(const Frame& frame, const std::string& path) {
    if (frame.empty()) return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "P6\n%d %d\n255\n", frame.width, frame.height);
    out.write(hdr, static_cast<std::streamsize>(std::strlen(hdr)));
    std::vector<unsigned char> row(static_cast<std::size_t>(frame.width) * 3);
    for (int y = 0; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixel(x, y);
            row[static_cast<std::size_t>(x) * 3] = p[0];
            row[static_cast<std::size_t>(x) * 3 + 1] = p[1];
            row[static_cast<std::size_t>(x) * 3 + 2] = p[2];
        }
        out.write(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(row.size()));
    }
    out.flush();
    return static_cast<bool>(out);
}

bool readPpm(const std::string& path, Frame& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    auto readToken = [&]() -> std::string {
        std::string tok;
        int c;
        // skip whitespace/comments
        while ((c = in.get()) != EOF) {
            if (c == '#') { while ((c = in.get()) != EOF && c != '\n') {} if (c == EOF) break; continue; }
            if (!std::isspace(static_cast<unsigned char>(c))) { tok += static_cast<char>(c); break; }
        }
        while ((c = in.get()) != EOF && !std::isspace(static_cast<unsigned char>(c))) tok += static_cast<char>(c);
        return tok;
    };
    if (readToken() != "P6") return false;
    int w = std::atoi(readToken().c_str());
    int h = std::atoi(readToken().c_str());
    int maxv = std::atoi(readToken().c_str());
    if (w <= 0 || h <= 0 || maxv <= 0 || maxv > 255) return false;
    out.width = w;
    out.height = h;
    out.rgba.assign(static_cast<std::size_t>(w) * h * 4, 255);
    std::vector<unsigned char> data(static_cast<std::size_t>(w) * h * 3);
    in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (in.gcount() != static_cast<std::streamsize>(data.size())) return false;
    double scale = 255.0 / maxv;
    for (std::size_t i = 0; i < static_cast<std::size_t>(w) * h; ++i) {
        out.rgba[i * 4] = static_cast<std::uint8_t>(data[i * 3] * scale);
        out.rgba[i * 4 + 1] = static_cast<std::uint8_t>(data[i * 3 + 1] * scale);
        out.rgba[i * 4 + 2] = static_cast<std::uint8_t>(data[i * 3 + 2] * scale);
        out.rgba[i * 4 + 3] = 255;
    }
    return true;
}

bool writePng(const Frame& frame, const std::string& path) {
    if (frame.empty()) return false;
    // CRC32 (PNG) + Adler32 (zlib) tables computed on the fly.
    static std::uint32_t crcTable[256];
    static bool crcReady = false;
    if (!crcReady) {
        for (std::uint32_t n = 0; n < 256; ++n) {
            std::uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            crcTable[n] = c;
        }
        crcReady = true;
    }
    auto crc32 = [&](const unsigned char* data, std::size_t len, std::uint32_t crc) {
        for (std::size_t i = 0; i < len; ++i) crc = crcTable[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
        return crc;
    };
    // Raw image data: filter byte 0 + RGBA per row.
    std::vector<unsigned char> raw;
    raw.reserve(static_cast<std::size_t>(frame.height) * (1 + static_cast<std::size_t>(frame.width) * 4));
    for (int y = 0; y < frame.height; ++y) {
        raw.push_back(0);
        for (int x = 0; x < frame.width; ++x) {
            auto p = frame.pixel(x, y);
            raw.push_back(p[0]);
            raw.push_back(p[1]);
            raw.push_back(p[2]);
            raw.push_back(p[3]);
        }
    }
    // zlib stream of stored (uncompressed) DEFLATE blocks.
    std::vector<unsigned char> idat;
    idat.push_back(0x78);
    idat.push_back(0x01);
    std::uint32_t adlerA = 1, adlerB = 0;
    std::size_t off = 0;
    while (true) {
        std::size_t chunk = std::min<std::size_t>(65535, raw.size() - off);
        bool last = off + chunk >= raw.size();
        idat.push_back(last ? 0x01 : 0x00);
        idat.push_back(static_cast<unsigned char>(chunk & 0xFF));
        idat.push_back(static_cast<unsigned char>((chunk >> 8) & 0xFF));
        std::size_t nlen = ~chunk & 0xFFFF;
        idat.push_back(static_cast<unsigned char>(nlen & 0xFF));
        idat.push_back(static_cast<unsigned char>((nlen >> 8) & 0xFF));
        idat.insert(idat.end(), raw.begin() + static_cast<std::ptrdiff_t>(off), raw.begin() + static_cast<std::ptrdiff_t>(off + chunk));
        off += chunk;
        if (last) break;
    }
    for (unsigned char b : raw) {
        adlerA = (adlerA + b) % 65521;
        adlerB = (adlerB + adlerA) % 65521;
    }
    std::uint32_t adler = (adlerB << 16) | adlerA;
    idat.push_back(static_cast<unsigned char>((adler >> 24) & 0xFF));
    idat.push_back(static_cast<unsigned char>((adler >> 16) & 0xFF));
    idat.push_back(static_cast<unsigned char>((adler >> 8) & 0xFF));
    idat.push_back(static_cast<unsigned char>(adler & 0xFF));

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    const unsigned char pngSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    out.write(reinterpret_cast<const char*>(pngSig), 8);
    auto writeChunk = [&](const char* type, const std::vector<unsigned char>& data) {
        std::uint32_t len = static_cast<std::uint32_t>(data.size());
        unsigned char lenBytes[4] = {static_cast<unsigned char>((len >> 24) & 0xFF), static_cast<unsigned char>((len >> 16) & 0xFF),
                                     static_cast<unsigned char>((len >> 8) & 0xFF), static_cast<unsigned char>(len & 0xFF)};
        out.write(reinterpret_cast<char*>(lenBytes), 4);
        out.write(type, 4);
        if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        std::uint32_t crc = 0xFFFFFFFFu;
        crc = crc32(reinterpret_cast<const unsigned char*>(type), 4, crc);
        if (!data.empty()) crc = crc32(data.data(), data.size(), crc);
        crc ^= 0xFFFFFFFFu;
        unsigned char crcBytes[4] = {static_cast<unsigned char>((crc >> 24) & 0xFF), static_cast<unsigned char>((crc >> 16) & 0xFF),
                                     static_cast<unsigned char>((crc >> 8) & 0xFF), static_cast<unsigned char>(crc & 0xFF)};
        out.write(reinterpret_cast<char*>(crcBytes), 4);
    };
    std::vector<unsigned char> ihdr;
    auto put32 = [&](std::uint32_t v) {
        ihdr.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
        ihdr.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
        ihdr.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
        ihdr.push_back(static_cast<unsigned char>(v & 0xFF));
    };
    put32(static_cast<std::uint32_t>(frame.width));
    put32(static_cast<std::uint32_t>(frame.height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(6); // color type RGBA
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    writeChunk("IHDR", ihdr);
    writeChunk("IDAT", idat);
    writeChunk("IEND", {});
    out.flush();
    return static_cast<bool>(out);
}

// ---------------------------------------------------------------- probing
std::vector<std::string> listImageSequenceFiles(const std::string& folderPath) {
    std::vector<std::string> files;
    std::error_code ec;
    if (!fs::is_directory(folderPath, ec)) return files;
    for (const auto& entry : fs::directory_iterator(folderPath, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::string p = entry.path().string();
        std::string ext = lowerExt(p);
        if ((ext == ".ppm" || ext == ".png" || ext == ".jpg" || ext == ".jpeg") && hasKnownNumberSuffix(baseName(p)))
            files.push_back(p);
    }
    std::sort(files.begin(), files.end());
    return files;
}
bool isImageSequenceFolder(const std::string& folderPath) { return listImageSequenceFiles(folderPath).size() >= 2; }

MediaAsset probeAsset(const std::string& path) {
    MediaAsset a;
    a.path = path;
    a.name = baseName(path);
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
        auto files = listImageSequenceFiles(path);
        a.kind = MediaKind::ImageSequence;
        a.name = baseName(path) + " (sequence)";
        if (!files.empty()) {
            a.fps = Rational{30, 1};
            a.durationUs = framesToUs(static_cast<std::int64_t>(files.size()), a.fps);
            Frame probe = loadImageFileSoftware(files.front());
            if (!probe.empty()) { a.width = probe.width; a.height = probe.height; }
        }
        return a;
    }
    std::string ext = lowerExt(path);
    if (ext == ".wav") {
        if (auto info = probeWav(path)) {
            a.kind = MediaKind::Audio;
            a.durationUs = info->durationUs;
            a.sampleRate = info->sampleRate;
            a.channels = info->channels;
            return a;
        }
        a.kind = MediaKind::Audio;
        return a;
    }
    if (ext == ".srt" || ext == ".vtt" || ext == ".ass" || ext == ".ssa") {
        a.kind = MediaKind::Subtitle;
        std::ifstream in(path, std::ios::binary);
        if (in) {
            std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auto cues = parseSubtitles(path, content);
            if (!cues.empty()) a.durationUs = cues.back().endUs;
        }
        return a;
    }
    if (ext == ".ppm") {
        Frame f;
        if (readPpm(path, f)) {
            a.kind = MediaKind::Image;
            a.width = f.width;
            a.height = f.height;
            a.durationUs = secondsToUs(5.0); // still-image default duration when placed; source frame itself is instantaneous
            return a;
        }
    }
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".webp") {
        a.kind = MediaKind::Image;
        a.durationUs = secondsToUs(5.0);
#ifdef VIER_HAS_FFMPEG
        if (auto probed = probeWithFfmpeg(path)) {
            a.width = probed->width;
            a.height = probed->height;
            a.fps = probed->fps;
        }
#endif
        return a;
    }
#ifdef VIER_HAS_FFMPEG
    if (auto probed = probeWithFfmpeg(path)) return *probed;
#endif
    // Extension-based classification (kind known, metadata filled by FFmpeg when present).
    if (ext == ".mp4" || ext == ".mov" || ext == ".mkv" || ext == ".webm" || ext == ".avi" || ext == ".m4v" ||
        ext == ".mxf" || ext == ".mpg" || ext == ".mpeg" || ext == ".wmv" || ext == ".ts" || ext == ".m2ts") {
        a.kind = MediaKind::Video;
        Frame probe = loadImageFileSoftware(path); // AVI from our exporter is handled via FFmpeg; raw AVI probe unsupported here
        (void)probe;
        return a;
    }
    if (ext == ".mp3" || ext == ".aac" || ext == ".ogg" || ext == ".flac" || ext == ".m4a" || ext == ".opus" || ext == ".aiff")
        a.kind = MediaKind::Audio;
    else if (path.empty()) a.kind = MediaKind::Unknown;
    return a;
}

std::vector<Peak> computePeaks(const AudioBuffer& buffer, int buckets) {
    std::vector<Peak> out;
    if (buckets <= 0 || buffer.frameCount() == 0) return out;
    out.assign(static_cast<std::size_t>(buckets), Peak{});
    int frames = buffer.frameCount();
    for (int b = 0; b < buckets; ++b) {
        int start = static_cast<int>(static_cast<std::int64_t>(b) * frames / buckets);
        int end = static_cast<int>(static_cast<std::int64_t>(b + 1) * frames / buckets);
        float mn = 0.0f, mx = 0.0f;
        for (int i = start; i < end; ++i) {
            for (int ch = 0; ch < buffer.channels; ++ch) {
                float v = buffer.at(i, ch);
                mn = std::min(mn, v);
                mx = std::max(mx, v);
            }
        }
        out[static_cast<std::size_t>(b)] = Peak{mn, mx};
    }
    return out;
}

std::vector<Peak> waveformForAsset(const MediaAsset& asset, IDecoder& decoder, int buckets) {
    if (auto buf = decoder.decodeAudioFull(asset)) return computePeaks(*buf, buckets);
    return {};
}

std::optional<Frame> generateThumbnail(const MediaAsset& asset, IDecoder& decoder, int width, int height) {
    Us at = asset.kind == MediaKind::Image ? 0 : std::min<Us>(asset.durationUs / 4, secondsToUs(2.0));
    auto f = decoder.decodeFrame(asset, at, width, height);
    if (!f || f->empty()) return std::nullopt;
    return f->scaledTo(width, height);
}

std::optional<std::string> generateProxy(const MediaAsset& asset, IDecoder& decoder, double scale) {
    std::string stem = asset.path + ".proxy";
    try {
        if (asset.kind == MediaKind::Audio) {
            auto buf = decoder.decodeAudioFull(asset);
            if (!buf) return std::nullopt;
            int rate = std::max(8000, static_cast<int>(buf->sampleRate * scale));
            AudioBuffer small = buf->resampledTo(rate);
            std::string out = stem + ".wav";
            if (writeWav(out, small)) return out;
            return std::nullopt;
        }
        auto thumb = generateThumbnail(asset, decoder,
                                       std::max(16, static_cast<int>(asset.width * scale)),
                                       std::max(16, static_cast<int>(asset.height * scale)));
        if (!thumb) {
            // Unknown dimensions: fall back to a small frame at t=0.
            auto f = decoder.decodeFrame(asset, 0);
            if (!f) return std::nullopt;
            thumb = f->scaledTo(std::max(16, static_cast<int>(f->width * scale)), std::max(16, static_cast<int>(f->height * scale)));
        }
        std::string out = stem + ".ppm";
        if (writePpm(*thumb, out)) return out;
    } catch (...) {
        return std::nullopt;
    }
    return std::nullopt;
}

// ---------------------------------------------------------------- software decoder
bool SoftwareDecoder::supports(const MediaAsset& asset) const {
    std::string ext = lowerExt(asset.path);
    return ext == ".wav" || ext == ".ppm" || ext == ".pgm" || asset.kind == MediaKind::ImageSequence ||
           asset.kind == MediaKind::Audio || asset.kind == MediaKind::Image;
}

std::optional<Frame> SoftwareDecoder::decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) {
    if (asset.kind == MediaKind::ImageSequence) {
        auto files = listImageSequenceFiles(asset.path);
        if (files.empty()) return std::nullopt;
        std::int64_t idx = usToFrames(sourceUs, asset.fps.valid() ? asset.fps : Rational{30, 1});
        idx = std::max<std::int64_t>(0, std::min<std::int64_t>(idx, static_cast<std::int64_t>(files.size()) - 1));
        Frame f = loadImageFileSoftware(files[static_cast<std::size_t>(idx)]);
        if (f.empty()) return std::nullopt;
        if (widthHint > 0 && heightHint > 0) f = f.scaledTo(widthHint, heightHint);
        return f;
    }
    Frame f = loadImageFileSoftware(asset.path);
    if (f.empty()) {
        // Generated fallback so title/checker clips without files still render deterministically.
        if (asset.kind == MediaKind::Title) return Frame::solid(widthHint > 0 ? widthHint : 640, heightHint > 0 ? heightHint : 360, 24, 24, 28);
        return std::nullopt;
    }
    if (widthHint > 0 && heightHint > 0 && (f.width != widthHint || f.height != heightHint)) f = f.scaledTo(widthHint, heightHint);
    return f;
}

std::optional<AudioBuffer> SoftwareDecoder::decodeAudio(const MediaAsset& asset, Us startUs, Us endUs,
                                                        int sampleRate, int channels) {
    auto full = readWav(asset.path);
    if (!full) {
        // Silence fallback for silent/generated assets keeps the mixer deterministic in tests/CLIs.
        if (asset.kind == MediaKind::Audio && asset.durationUs > 0 && asset.sampleRate > 0) {
            int sr = sampleRate > 0 ? sampleRate : asset.sampleRate;
            int ch = channels > 0 ? channels : std::max(1, asset.channels);
            int frames = static_cast<int>(usToSeconds(std::max<Us>(0, endUs - startUs)) * sr);
            return AudioBuffer::silence(sr, ch, frames);
        }
        return std::nullopt;
    }
    int sr = full->sampleRate;
    int from = static_cast<int>(usToSeconds(startUs) * sr);
    int to = static_cast<int>(usToSeconds(endUs) * sr);
    from = std::max(0, std::min(from, full->frameCount()));
    to = std::max(from, std::min(to, full->frameCount()));
    AudioBuffer slice;
    slice.sampleRate = sr;
    slice.channels = full->channels;
    slice.samples.assign(full->samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(from) * full->channels),
                         full->samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(to) * full->channels));
    if (sampleRate > 0 && sampleRate != sr) slice = slice.resampledTo(sampleRate);
    if (channels > 0 && channels != slice.channels) slice = slice.remixedTo(channels);
    return slice;
}

// ---------------------------------------------------------------- resolver
bool AssetResolver::shouldUseProxy(const MediaAsset& asset) const {
    if (asset.proxyPath.empty()) return false;
    switch (proxyPolicy_) {
        case ProxyPolicy::On: return true;
        case ProxyPolicy::Auto:
            if (!playbackActive_) return false;
            // "Heavy" source: a video above the configured pixel budget.
            return asset.kind == MediaKind::Video && asset.width > 0 && asset.height > 0 &&
                   static_cast<long long>(asset.width) * asset.height >= autoProxyMinPixels_;
        case ProxyPolicy::Off: break;
    }
    return false;
}

std::optional<Frame> AssetResolver::frameAt(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) {
    MediaAsset effective = asset;
    if (shouldUseProxy(asset)) {
        effective.path = asset.proxyPath;
        effective.kind = asset.kind == MediaKind::Audio ? MediaKind::Audio : MediaKind::Image;
    }
    std::string key;
    if (cache_) {
        key = FrameCache::makeKey(asset.id, sourceUs, widthHint, heightHint);
        if (auto hit = cache_->get(key)) return hit;
    }
    auto f = decoder_.decodeFrame(effective, sourceUs, widthHint, heightHint);
    if (f && cache_) cache_->put(key, *f);
    return f;
}
std::optional<Frame> AssetResolver::frameAt(const std::string& assetId, Us sourceUs, int widthHint, int heightHint) {
    const MediaAsset* a = project_.findAsset(assetId);
    if (!a) return std::nullopt;
    return frameAt(*a, sourceUs, widthHint, heightHint);
}
std::optional<AudioBuffer> AssetResolver::audioRange(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels) {
    MediaAsset effective = asset;
    if (shouldUseProxy(asset)) effective.path = asset.proxyPath;
    return decoder_.decodeAudio(effective, startUs, endUs, sampleRate, channels);
}
std::optional<AudioBuffer> AssetResolver::audioRange(const std::string& assetId, Us startUs, Us endUs, int sampleRate, int channels) {
    const MediaAsset* a = project_.findAsset(assetId);
    if (!a) return std::nullopt;
    return audioRange(*a, startUs, endUs, sampleRate, channels);
}

FrameProvider makeFrameProvider(AssetResolver& resolver) {
    return [&resolver](const MediaAsset& asset, Us sourceUs, int w, int h) { return resolver.frameAt(asset, sourceUs, w, h); };
}
AudioProvider makeAudioProvider(AssetResolver& resolver) {
    return [&resolver](const MediaAsset& asset, Us startUs, Us endUs, int sr, int ch) { return resolver.audioRange(asset, startUs, endUs, sr, ch); };
}

} // namespace vier
