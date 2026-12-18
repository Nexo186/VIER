// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// FFmpeg-backed decoder: demux via libavformat, decode via libavcodec
// (hardware decoders D3D11VA/VAAPI/VideoToolbox/CUDA via AVCodecConfig
// hw configs when the platform offers them, software fallback otherwise),
// pixel conversion via libswscale, audio resampling via libswresample.
#include "vier/media/media.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/dict.h>
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace vier {
namespace {

struct Session {
    AVFormatContext* fmt = nullptr;
    AVCodecContext* videoCtx = nullptr;
    AVCodecContext* audioCtx = nullptr;
    int videoIndex = -1;
    int audioIndex = -1;
    AVHWDeviceContext* hwDevice = nullptr;
    ~Session() { close(); }
    void close() {
        if (videoCtx) avcodec_free_context(&videoCtx);
        if (audioCtx) avcodec_free_context(&audioCtx);
        if (hwDevice) av_buffer_unref(reinterpret_cast<AVBufferRef**>(&hwDevice));
        if (fmt) avformat_close_input(&fmt);
        videoCtx = nullptr;
        audioCtx = nullptr;
        fmt = nullptr;
        hwDevice = nullptr;
        videoIndex = audioIndex = -1;
    }
};

std::mutex& sessionMutex() { static std::mutex m; return m; }
std::unordered_map<std::string, Session*>& sessions() { static std::unordered_map<std::string, Session*> s; return s; }

bool tryHardwareDecode(const AVCodec* codec, AVCodecContext* ctx) {
    // Pick the first hardware config the platform supports.
    for (int i = 0;; ++i) {
        const AVCodecHWConfig* cfg = avcodec_get_hw_config(codec, i);
        if (!cfg) break;
        if (!(cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX)) continue;
        AVBufferRef* dev = nullptr;
        if (av_hwdevice_ctx_create(&dev, cfg->device_type, nullptr, nullptr, 0) >= 0 && dev) {
            ctx->hw_device_ctx = av_buffer_ref(dev);
            av_buffer_unref(&dev);
            return ctx->hw_device_ctx != nullptr;
        }
    }
    return false;
}

Session* openSessionLocked(const std::string& path) {
    auto& map = sessions();
    auto it = map.find(path);
    if (it != map.end()) return it->second;
    auto* s = new Session();
    if (avformat_open_input(&s->fmt, path.c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(s->fmt, nullptr) < 0) {
        delete s;
        return nullptr;
    }
    for (unsigned i = 0; i < s->fmt->nb_streams; ++i) {
        AVStream* st = s->fmt->streams[i];
        const AVCodec* codec = avcodec_find_decoder(st->codecpar->codec_id);
        if (!codec) continue;
        if (!s->videoCtx && st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            s->videoCtx = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(s->videoCtx, st->codecpar);
            tryHardwareDecode(codec, s->videoCtx);
            if (avcodec_open2(s->videoCtx, codec, nullptr) >= 0) s->videoIndex = static_cast<int>(i);
            else { avcodec_free_context(&s->videoCtx); }
        } else if (!s->audioCtx && st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            s->audioCtx = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(s->audioCtx, st->codecpar);
            if (avcodec_open2(s->audioCtx, codec, nullptr) >= 0) s->audioIndex = static_cast<int>(i);
            else { avcodec_free_context(&s->audioCtx); }
        }
    }
    map[path] = s;
    return s;
}

bool isFfmpegPath(const std::string& path) {
    auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* exts[] = {".mp4", ".mov", ".mkv", ".webm", ".avi", ".m4v", ".mxf", ".mpg", ".mpeg",
                                 ".wmv", ".ts", ".m2ts", ".mp3", ".aac", ".ogg", ".flac", ".m4a", ".opus",
                                 ".aiff", ".gif", ".png", ".jpg", ".jpeg", ".bmp", ".webp"};
    for (const char* e : exts) if (ext == e) return true;
    return false;
}

} // namespace

std::optional<MediaAsset> probeWithFfmpeg(const std::string& path) {
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) < 0) return std::nullopt;
    struct Guard { AVFormatContext*& c; ~Guard() { if (c) avformat_close_input(&c); } } guard{fmt};
    if (avformat_find_stream_info(fmt, nullptr) < 0) return std::nullopt;
    MediaAsset asset;
    asset.path = path;
    auto slash = path.find_last_of("/\\");
    asset.name = slash == std::string::npos ? path : path.substr(slash + 1);
    if (fmt->duration != AV_NOPTS_VALUE)
        asset.durationUs = static_cast<Us>(fmt->duration * 1000000LL / AV_TIME_BASE);
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        AVStream* st = fmt->streams[i];
        if (st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && asset.kind == MediaKind::Unknown) {
            asset.kind = MediaKind::Video;
            asset.width = st->codecpar->width;
            asset.height = st->codecpar->height;
            AVRational r = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate;
            if (r.num > 0 && r.den > 0) asset.fps = Rational{r.num, r.den};
        } else if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && asset.kind == MediaKind::Unknown) {
            asset.kind = MediaKind::Audio;
        }
        if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && asset.sampleRate == 0) {
            asset.sampleRate = st->codecpar->sample_rate;
            asset.channels = st->codecpar->ch_layout.nb_channels;
        }
    }
    if (asset.kind == MediaKind::Unknown) return std::nullopt;
    return asset;
}

bool FFmpegDecoder::supports(const MediaAsset& asset) const { return isFfmpegPath(asset.path); }

std::optional<Frame> FFmpegDecoder::decodeFrame(const MediaAsset& asset, Us sourceUs, int widthHint, int heightHint) {
    std::lock_guard<std::mutex> lock(sessionMutex());
    Session* s = openSessionLocked(asset.path);
    if (!s || !s->videoCtx || s->videoIndex < 0) return std::nullopt;
    AVStream* vst = s->fmt->streams[static_cast<unsigned>(s->videoIndex)];
    std::int64_t targetTs = av_rescale_q(static_cast<std::int64_t>(sourceUs),
                                         AVRational{1, 1000000}, vst->time_base);
    avformat_seek_file(s->fmt, s->videoIndex, INT64_MIN, targetTs, targetTs, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(s->videoCtx);

    AVFrame* frame = av_frame_alloc();
    AVPacket* pkt = av_packet_alloc();
    std::optional<Frame> result;
    AVFrame* best = nullptr;
    std::int64_t bestPts = INT64_MIN;
    bool got = false;
    while (!got && av_read_frame(s->fmt, pkt) >= 0) {
        if (pkt->stream_index != s->videoIndex) { av_packet_unref(pkt); continue; }
        if (avcodec_send_packet(s->videoCtx, pkt) < 0) { av_packet_unref(pkt); continue; }
        av_packet_unref(pkt);
        while (avcodec_receive_frame(s->videoCtx, frame) == 0) {
            std::int64_t pts = frame->pts != AV_NOPTS_VALUE ? frame->pts : frame->pkt_dts;
            if (pts == AV_NOPTS_VALUE || pts <= targetTs) {
                if (pts >= bestPts) {
                    if (best) av_frame_unref(best); else best = av_frame_alloc();
                    av_frame_ref(best, frame);
                    bestPts = pts;
                }
            }
            if (pts != AV_NOPTS_VALUE && pts >= targetTs) got = true;
            av_frame_unref(frame);
            if (got) break;
        }
    }
    AVFrame* use = best ? best : nullptr;
    if (use) {
        // Hardware frames must be transferred to system memory first.
        AVFrame* swFrame = av_frame_alloc();
        AVFrame* srcFrame = use;
        if (use->format != AV_PIX_FMT_NONE && av_pix_fmt_desc_get(static_cast<AVPixelFormat>(use->format)) &&
            (av_pix_fmt_desc_get(static_cast<AVPixelFormat>(use->format))->flags & AV_PIX_FMT_FLAG_HWACCEL)) {
            if (av_hwframe_transfer_data(swFrame, use, 0) >= 0) srcFrame = swFrame;
        }
        int outW = widthHint > 0 ? widthHint : srcFrame->width;
        int outH = heightHint > 0 ? heightHint : srcFrame->height;
        AVFrame* rgba = av_frame_alloc();
        rgba->format = AV_PIX_FMT_RGBA;
        rgba->width = outW;
        rgba->height = outH;
        av_frame_get_buffer(rgba, 0);
        SwsContext* sws = sws_getContext(srcFrame->width, srcFrame->height,
                                         static_cast<AVPixelFormat>(srcFrame->format),
                                         outW, outH, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (sws) {
            sws_scale(sws, srcFrame->data, srcFrame->linesize, 0, srcFrame->height, rgba->data, rgba->linesize);
            sws_freeContext(sws);
            Frame out;
            out.width = outW;
            out.height = outH;
            out.rgba.assign(static_cast<std::size_t>(outW) * static_cast<std::size_t>(outH) * 4, 0);
            for (int y = 0; y < outH; ++y)
                std::memcpy(out.rgba.data() + static_cast<std::size_t>(y) * outW * 4,
                            rgba->data[0] + static_cast<std::size_t>(y) * rgba->linesize[0],
                            static_cast<std::size_t>(outW) * 4);
            result = std::move(out);
        }
        av_frame_free(&swFrame);
        av_frame_free(&rgba);
        av_frame_free(&best);
    }
    av_frame_free(&frame);
    av_packet_free(&pkt);
    return result;
}

std::optional<AudioBuffer> FFmpegDecoder::decodeAudio(const MediaAsset& asset, Us startUs, Us endUs,
                                                      int sampleRate, int channels) {
    std::lock_guard<std::mutex> lock(sessionMutex());
    Session* s = openSessionLocked(asset.path);
    if (!s || !s->audioCtx || s->audioIndex < 0) return std::nullopt;
    AVStream* ast = s->fmt->streams[static_cast<unsigned>(s->audioIndex)];
    std::int64_t startTs = av_rescale_q(static_cast<std::int64_t>(std::max<Us>(0, startUs)), AVRational{1, 1000000}, ast->time_base);
    std::int64_t endTs = av_rescale_q(static_cast<std::int64_t>(endUs), AVRational{1, 1000000}, ast->time_base);
    avformat_seek_file(s->fmt, s->audioIndex, INT64_MIN, startTs, startTs, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(s->audioCtx);

    int outRate = sampleRate > 0 ? sampleRate : s->audioCtx->sample_rate;
    int outCh = channels > 0 ? channels : s->audioCtx->ch_layout.nb_channels;
    SwrContext* swr = nullptr;
    AVChannelLayout outLayout;
    av_channel_layout_default(&outLayout, outCh);
    if (swr_alloc_set_opts2(&swr, &outLayout, AV_SAMPLE_FMT_FLT, outRate,
                            &s->audioCtx->ch_layout, s->audioCtx->sample_fmt, s->audioCtx->sample_rate, 0, nullptr) < 0 ||
        swr_init(swr) < 0) {
        if (swr) swr_free(&swr);
        av_channel_layout_uninit(&outLayout);
        return std::nullopt;
    }

    AudioBuffer out;
    out.sampleRate = outRate;
    out.channels = outCh;
    AVFrame* frame = av_frame_alloc();
    AVPacket* pkt = av_packet_alloc();
    bool done = false;
    while (!done && av_read_frame(s->fmt, pkt) >= 0) {
        if (pkt->stream_index != s->audioIndex) { av_packet_unref(pkt); continue; }
        std::int64_t pts = pkt->pts;
        if (pts != AV_NOPTS_VALUE && pts > endTs) { av_packet_unref(pkt); break; }
        if (avcodec_send_packet(s->audioCtx, pkt) < 0) { av_packet_unref(pkt); continue; }
        av_packet_unref(pkt);
        while (avcodec_receive_frame(s->audioCtx, frame) == 0) {
            std::int64_t fpts = frame->pts;
            std::int64_t fstart = fpts != AV_NOPTS_VALUE ? fpts : startTs;
            int nbSamples = frame->nb_samples;
            int maxOut = static_cast<int>(av_rescale_q(static_cast<std::int64_t>(nbSamples) + 1024,
                                                       AVRational{1, 1}, AVRational{1, 1}));
            (void)maxOut;
            int capacity = nbSamples + 1024;
            std::vector<std::uint8_t> buffer(static_cast<std::size_t>(capacity) * outCh * sizeof(float));
            std::uint8_t* planes[8] = {buffer.data(), nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
            if (outCh == 1) {
                // swr writes packed for FLT.
            }
            int converted = swr_convert(swr, planes, capacity, const_cast<const std::uint8_t**>(frame->data), nbSamples);
            if (converted > 0) {
                // Keep only the intersection with [startTs,endTs].
                int frameRate = s->audioCtx->sample_rate;
                double frameStartSec = static_cast<double>(fstart) * av_q2d(ast->time_base);
                double sliceStartSec = usToSeconds(startUs);
                double sliceEndSec = usToSeconds(endUs);
                auto* floats = reinterpret_cast<float*>(buffer.data());
                for (int i = 0; i < converted; ++i) {
                    double t = frameStartSec + static_cast<double>(i) / frameRate;
                    if (t < sliceStartSec || t >= sliceEndSec) {
                        // Pad leading silence so offsets line up when the
                        // first decoded frame starts before the slice.
                        if (t < sliceStartSec) {
                            for (int c = 0; c < outCh; ++c) out.samples.push_back(0.0f);
                        }
                        continue;
                    }
                    for (int c = 0; c < outCh; ++c) out.samples.push_back(floats[static_cast<std::size_t>(i) * outCh + c]);
                }
            }
            av_frame_unref(frame);
            if (fpts != AV_NOPTS_VALUE && fpts > endTs) done = true;
        }
    }
    av_frame_free(&frame);
    av_packet_free(&pkt);
    swr_free(&swr);
    av_channel_layout_uninit(&outLayout);
    return out;
}

} // namespace vier
