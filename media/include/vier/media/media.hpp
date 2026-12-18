// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"
#include "vier/media/audio_buffer.hpp"
#include "vier/media/frame.hpp"
#include "vier/media/frame_cache.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace vier {

struct Peak { float min = 0.0f; float max = 0.0f; };

// Decoder interface. Implementations: SoftwareDecoder (WAV / PPM / image
// sequences / subtitles — always available) and FFmpegDecoder (all common
// containers/codecs, hardware-accelerated where FFmpeg offers it).
class IDecoder {
public:
    virtual ~IDecoder() = default;
    virtual bool supports(const MediaAsset& asset) const = 0;
    virtual std::optional<Frame> decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint = 0, int heightHint = 0) = 0;
    // Decodes [startUs,endUs) of source audio, resampled to (rate,ch) if > 0.
    virtual std::optional<AudioBuffer> decodeAudio(const MediaAsset& asset, Us startUs, Us endUs,
                                                   int sampleRate = 0, int channels = 0) = 0;
    virtual std::optional<AudioBuffer> decodeAudioFull(const MediaAsset& asset) {
        return decodeAudio(asset, 0, asset.durationUs > 0 ? asset.durationUs : secondsToUs(3600));
    }
};

class SoftwareDecoder : public IDecoder {
public:
    bool supports(const MediaAsset& asset) const override;
    std::optional<Frame> decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) override;
    std::optional<AudioBuffer> decodeAudio(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels) override;
};

#ifdef VIER_HAS_FFMPEG
class FFmpegDecoder : public IDecoder {
public:
    bool supports(const MediaAsset& asset) const override;
    std::optional<Frame> decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) override;
    std::optional<AudioBuffer> decodeAudio(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels) override;
};
#endif

// Probes a file or folder (image sequence) into a MediaAsset (id left to caller).
MediaAsset probeAsset(const std::string& path);
// Lists numbered image files in a folder (frame_0001.ppm/png/... names we can decode).
std::vector<std::string> listImageSequenceFiles(const std::string& folderPath);
bool isImageSequenceFolder(const std::string& folderPath);

// Waveform peaks for display/meters: one Peak per bucket across the asset.
std::vector<Peak> computePeaks(const AudioBuffer& buffer, int buckets);
std::vector<Peak> waveformForAsset(const MediaAsset& asset, IDecoder& decoder, int buckets);
std::optional<Frame> generateThumbnail(const MediaAsset& asset, IDecoder& decoder, int width = 320, int height = 180);

// Proxy generation: downscaled still/video frames or resampled audio next to
// the original ("<name>.proxy..."). Returns the proxy path written.
std::optional<std::string> generateProxy(const MediaAsset& asset, IDecoder& decoder, double scale = 0.25);

// Proxy selection: Off never uses a proxy; On always uses one when the asset
// has one; Auto uses the proxy only during playback when the source is heavy
// (>= autoProxyMinPixels), which keeps scrubbing/export on full quality.
enum class ProxyPolicy { Off, On, Auto };

// Resolver used by compositor/mixer/exporter: asset+source-time -> Frame/Audio,
// honoring the proxy policy and going through the frame cache.
class AssetResolver {
public:
    AssetResolver(const Project& project, IDecoder& decoder, FrameCache* cache = nullptr,
                  ProxyPolicy proxyPolicy = ProxyPolicy::Off)
        : project_(project), decoder_(decoder), cache_(cache), proxyPolicy_(proxyPolicy) {}
    std::optional<Frame> frameAt(const MediaAsset& asset, Us sourceUs, int widthHint = 0, int heightHint = 0);
    std::optional<Frame> frameAt(const std::string& assetId, Us sourceUs, int widthHint = 0, int heightHint = 0);
    std::optional<AudioBuffer> audioRange(const MediaAsset& asset, Us startUs, Us endUs, int sampleRate, int channels);
    std::optional<AudioBuffer> audioRange(const std::string& assetId, Us startUs, Us endUs, int sampleRate, int channels);
    const Project& project() const { return project_; }
    void setUseProxy(bool v) { proxyPolicy_ = v ? ProxyPolicy::On : ProxyPolicy::Off; }
    void setProxyPolicy(ProxyPolicy p) { proxyPolicy_ = p; }
    ProxyPolicy proxyPolicy() const { return proxyPolicy_; }
    void setPlaybackActive(bool active) { playbackActive_ = active; }
    bool playbackActive() const { return playbackActive_; }
    void setAutoProxyMinPixels(int pixels) { autoProxyMinPixels_ = pixels; }
    // True when frameAt() would read the asset's proxy right now.
    bool shouldUseProxy(const MediaAsset& asset) const;
private:
    const Project& project_;
    IDecoder& decoder_;
    FrameCache* cache_;
    ProxyPolicy proxyPolicy_ = ProxyPolicy::Off;
    bool playbackActive_ = false;
    int autoProxyMinPixels_ = 1280 * 720;
};

using FrameProvider = std::function<std::optional<Frame>(const MediaAsset&, Us, int, int)>;
using AudioProvider = std::function<std::optional<AudioBuffer>(const MediaAsset&, Us, Us, int, int)>;

FrameProvider makeFrameProvider(AssetResolver& resolver);
AudioProvider makeAudioProvider(AssetResolver& resolver);

} // namespace vier
