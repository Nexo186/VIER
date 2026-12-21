// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 changes (hardware encoder selection + fallback, GPU-compositor
// export, multithreaded bounded-queue pipeline): Generated with
// DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
//
// FFmpeg-backed exporter:
//   render thread (caller) -> rendered frames queue -> video encode thread
//   audio mix+encode thread
//   mux thread (interleaves video/audio packets by timestamp)
// All queues are bounded; every stage cooperates with ExportControl
// (cancel / pause / error) and the pipeline records the first error.
#include "vier/export/exporter.hpp"

#include "vier/audio/mixer.hpp"
#include "vier/core/logger.hpp"
#include "vier/export/hardware_encoders.hpp"

#include "render_backend.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace vier {
namespace {

std::string avErrString(int rc) {
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(rc, buf, sizeof(buf));
    return std::string(buf);
}

// Blocks while the shared control is paused. Returns false when cancelled or
// aborted.
bool waitWhilePaused(ExportControl& ctrl) {
    std::unique_lock<std::mutex> lk(ctrl.mutex);
    return ctrl.gate(lk);
}

// Bounded FIFO queue with cooperative pause/cancel/abort support. All waits
// time out briefly so pause toggles and aborts are noticed promptly without
// needing cross-object condition variable notification.
template <typename T>
class BoundedQueue {
public:
    BoundedQueue(std::size_t capacity, ExportControl& ctrl) : cap_(capacity), ctrl_(ctrl) {}

    bool push(T item) {
        std::unique_lock<std::mutex> lk(mutex_);
        while (!ctrl_.stopping() && !closed_ && (ctrl_.isPaused() || q_.size() >= cap_))
            cv_.wait_for(lk, std::chrono::milliseconds(5));
        if (ctrl_.stopping() || closed_) return false;
        q_.push_back(std::move(item));
        cv_.notify_all();
        return true;
    }

    bool pop(T& out) {
        std::unique_lock<std::mutex> lk(mutex_);
        while (!ctrl_.stopping() && (ctrl_.isPaused() || (q_.empty() && !closed_)))
            cv_.wait_for(lk, std::chrono::milliseconds(5));
        if (ctrl_.stopping() || q_.empty()) return false;
        out = std::move(q_.front());
        q_.pop_front();
        cv_.notify_all();
        return true;
    }

    bool tryPop(T& out) {
        std::lock_guard<std::mutex> lk(mutex_);
        if (q_.empty()) return false;
        out = std::move(q_.front());
        q_.pop_front();
        return true;
    }

    void close() {
        {
            std::lock_guard<std::mutex> lk(mutex_);
            closed_ = true;
        }
        cv_.notify_all();
    }

    bool closed() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return closed_;
    }

private:
    std::size_t cap_;
    ExportControl& ctrl_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<T> q_;
    bool closed_ = false;
};

struct RenderedItem {
    Frame frame;
    int index = 0;
};

struct PacketItem {
    AVPacket* pkt = nullptr;
    std::int64_t orderTs = 0; // dts (or pts) scaled to microseconds
    PacketItem() = default;
    PacketItem(AVPacket* p, std::int64_t ts) : pkt(p), orderTs(ts) {}
    ~PacketItem() {
        if (pkt) av_packet_free(&pkt);
    }
    PacketItem(PacketItem&& o) noexcept : pkt(o.pkt), orderTs(o.orderTs) { o.pkt = nullptr; }
    PacketItem& operator=(PacketItem&& o) noexcept {
        if (this != &o) {
            if (pkt) av_packet_free(&pkt);
            pkt = o.pkt;
            orderTs = o.orderTs;
            o.pkt = nullptr;
        }
        return *this;
    }
    PacketItem(const PacketItem&) = delete;
    PacketItem& operator=(const PacketItem&) = delete;
};

struct EncodedStream {
    AVStream* stream = nullptr;
    AVCodecContext* ctx = nullptr;
    int index = -1;
};

// Picks the FFmpeg software encoder for codecs without a hardware path.
std::string softwareEncoderForPreset(const ExportPreset& preset) {
    if (preset.videoCodec == "prores") {
        if (avcodec_find_encoder_by_name("prores_ks")) return "prores_ks";
    } else if (preset.videoCodec == "dnxhr") {
        if (avcodec_find_encoder_by_name("dnxhd")) return "dnxhd";
    } else if (preset.videoCodec == "vp9") {
        if (avcodec_find_encoder_by_name("libvpx-vp9")) return "libvpx-vp9";
        if (const AVCodec* c = avcodec_find_encoder(AV_CODEC_ID_VP9)) return c->name ? c->name : "";
    } else if (preset.videoCodec == "gif") {
        if (const AVCodec* c = avcodec_find_encoder(AV_CODEC_ID_GIF)) return c->name ? c->name : "";
    }
    return {};
}

bool isRateControlCodec(AVCodecID id) {
    return id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_HEVC || id == AV_CODEC_ID_AV1 || id == AV_CODEC_ID_VP9;
}

// Maps the generic rate-control request ("cq"/"vbr"/"cbr") and quality /
// bitrate onto the encoder family's FFmpeg options.
void applyRateControl(AVCodecContext* ctx, const AVCodec* codec, const std::string& encoderName,
                      const ExportPreset& preset, const ExportJob& job) {
    if (!codec || !isRateControlCodec(codec->id)) {
        if (preset.videoBitrateKbps > 0) ctx->bit_rate = static_cast<std::int64_t>(preset.videoBitrateKbps) * 1000;
        return;
    }
    const bool hw = isHardwareEncoder(encoderName);
    std::string rc = job.rateControl;
    if (rc.empty() || rc == "auto") rc = hw ? "vbr" : "cq";
    const int quality = job.quality >= 0 ? job.quality : 23;
    std::int64_t bitrate = job.bitrateKbps > 0
                               ? static_cast<std::int64_t>(job.bitrateKbps) * 1000
                               : static_cast<std::int64_t>(preset.videoBitrateKbps) * 1000;
    if (bitrate <= 0) bitrate = 8'000'000;
    const std::string qStr = std::to_string(quality);

    const bool nvenc = encoderName.find("_nvenc") != std::string::npos;
    const bool qsv = encoderName.find("_qsv") != std::string::npos;
    const bool amf = encoderName.find("_amf") != std::string::npos;
    const bool x26x = encoderName == "libx264" || encoderName == "libx265";
    const bool vpx = encoderName == "libvpx-vp9";
    const bool aomLike = encoderName == "libaom-av1" || encoderName == "libsvtav1" || encoderName == "librav1e";

    auto vbrFields = [&](std::int64_t maxMulNum, std::int64_t maxMulDen) {
        ctx->bit_rate = bitrate;
        ctx->rc_max_rate = bitrate * maxMulNum / maxMulDen;
        ctx->rc_buffer_size = bitrate * 2;
    };
    auto cbrFields = [&]() {
        ctx->bit_rate = bitrate;
        ctx->rc_min_rate = bitrate;
        ctx->rc_max_rate = bitrate;
        ctx->rc_buffer_size = bitrate;
    };

    if (nvenc) {
        if (rc == "cq") {
            av_opt_set(ctx, "rc", "constqp", AV_OPT_SEARCH_CHILDREN);
            av_opt_set(ctx, "qp", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
            ctx->bit_rate = bitrate;
        } else if (rc == "cbr") {
            av_opt_set(ctx, "rc", "cbr", AV_OPT_SEARCH_CHILDREN);
            cbrFields();
            av_opt_set(ctx, "cq", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
        } else {
            av_opt_set(ctx, "rc", "vbr", AV_OPT_SEARCH_CHILDREN);
            vbrFields(3, 2);
            av_opt_set(ctx, "cq", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
        }
    } else if (qsv) {
        if (rc == "cq") {
            ctx->bit_rate = 0;
            ctx->global_quality = quality;
            av_opt_set(ctx, "global_quality", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
        } else if (rc == "cbr") {
            cbrFields();
            ctx->rc_buffer_size = bitrate * 2;
        } else {
            vbrFields(3, 2);
        }
    } else if (amf) {
        if (rc == "cq") {
            av_opt_set(ctx, "rc", "cqp", AV_OPT_SEARCH_CHILDREN);
            av_opt_set(ctx, "qp_i", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
            av_opt_set(ctx, "qp_p", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
            av_opt_set(ctx, "qp_b", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
            ctx->bit_rate = bitrate;
        } else if (rc == "cbr") {
            av_opt_set(ctx, "rc", "cbr", AV_OPT_SEARCH_CHILDREN);
            cbrFields();
        } else {
            av_opt_set(ctx, "rc", "vbr_peak", AV_OPT_SEARCH_CHILDREN);
            vbrFields(3, 2);
        }
    } else if (x26x) {
        if (rc == "cq") {
            ctx->bit_rate = 0;
            ctx->rc_max_rate = 0;
            av_opt_set(ctx, "crf", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
        } else if (rc == "cbr") {
            cbrFields();
            if (encoderName == "libx264") av_opt_set(ctx, "x264-params", "nal-hrd=cbr", AV_OPT_SEARCH_CHILDREN);
        } else {
            vbrFields(3, 2);
        }
    } else if (vpx) {
        if (rc == "cq") {
            ctx->bit_rate = 0;
            av_opt_set(ctx, "crf", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
            av_opt_set(ctx, "b", "0", AV_OPT_SEARCH_CHILDREN);
        } else if (rc == "cbr") {
            cbrFields();
            av_opt_set(ctx, "end-usage", "cbr", AV_OPT_SEARCH_CHILDREN);
        } else {
            vbrFields(3, 2);
        }
    } else if (aomLike) {
        if (rc == "cq") {
            ctx->bit_rate = 0;
            av_opt_set(ctx, "crf", qStr.c_str(), AV_OPT_SEARCH_CHILDREN);
        } else if (rc == "cbr") {
            cbrFields();
            av_opt_set(ctx, "rc", "cbr", AV_OPT_SEARCH_CHILDREN);
        } else {
            vbrFields(3, 2);
            av_opt_set(ctx, "rc", "vbr", AV_OPT_SEARCH_CHILDREN);
        }
    } else {
        // Unknown software encoder: bitrate based rate control.
        if (rc == "cq") {
            ctx->global_quality = quality;
            ctx->bit_rate = bitrate;
        } else if (rc == "cbr") {
            cbrFields();
        } else {
            vbrFields(3, 2);
        }
    }
}

// Opens the video encoder, trying the hardware-friendly NV12 and the planar
// YUV420P pixel formats (the first that opens successfully wins).
bool openVideoEncoder(const AVCodec* codec, const std::string& encoderName, int outW, int outH,
                      const AVRational& fpsR, const ExportPreset& preset, const ExportJob& job,
                      AVCodecContext** outCtx, std::string& error) {
    std::vector<AVPixelFormat> fmts;
    if (preset.videoCodec == "prores" || preset.videoCodec == "dnxhr") {
        fmts = {AV_PIX_FMT_YUV422P10LE};
    } else if (codec->id == AV_CODEC_ID_GIF) {
        fmts = {AV_PIX_FMT_RGB8};
    } else if (isHardwareEncoder(encoderName) &&
               (encoderName.find("_qsv") != std::string::npos)) {
        fmts = {AV_PIX_FMT_NV12, AV_PIX_FMT_YUV420P};
    } else if (isHardwareEncoder(encoderName)) {
        // NVENC and AMF convert RGBA to YUV on the GPU themselves, avoiding a
        // CPU swscale pass per frame; fall back to YUV420P/NV12 if needed.
        fmts = {AV_PIX_FMT_RGBA, AV_PIX_FMT_YUV420P, AV_PIX_FMT_NV12};
    } else {
        fmts = {AV_PIX_FMT_YUV420P};
    }

    std::string lastErr;
    for (AVPixelFormat pf : fmts) {
        AVCodecContext* ctx = avcodec_alloc_context3(codec);
        if (!ctx) {
            error = "avcodec_alloc_context3 failed";
            return false;
        }
        ctx->width = outW;
        ctx->height = outH;
        ctx->time_base = av_inv_q(fpsR);
        ctx->framerate = fpsR;
        ctx->gop_size = 12;
        ctx->pix_fmt = pf;
        ctx->max_b_frames = isHardwareEncoder(encoderName) ? 0 : 2;
        if (preset.videoCodec == "dnxhr") {
            av_opt_set(ctx->priv_data, "profile", "dnxhr_hq", 0);
        }
        applyRateControl(ctx, codec, encoderName, preset, job);
        int rc = avcodec_open2(ctx, codec, nullptr);
        if (rc == 0) {
            *outCtx = ctx;
            return true;
        }
        lastErr = avErrString(rc);
        avcodec_free_context(&ctx);
    }
    error = "failed to open encoder " + encoderName + ": " + lastErr;
    return false;
}

struct AttemptOutcome {
    bool ok = false;
    bool cancelled = false;
    bool encoderFailure = false;
    std::string error;
    int framesWritten = 0;
};

// Runs one full encode attempt with the given encoder name. On return all
// worker threads have been joined and FFmpeg resources released.
AttemptOutcome runAttempt(const Project& project, const Sequence& sequence, const ExportPreset& preset,
                          Us startUs, Us endUs, const std::string& outputPath,
                          const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                          const ExportProgressFn& progress, const ExportJob& job,
                          const std::string& encoderName, ExportRenderer& renderer, ExportControl& ctrl) {
    AttemptOutcome outcome;
    Rational fps = preset.fps.valid() ? preset.fps : sequence.fps;
    int outW = preset.width > 0 ? preset.width : sequence.width;
    int outH = preset.height > 0 ? preset.height : sequence.height;
    if (preset.id == "gif") {
        outW = preset.width > 0 ? preset.width : 640;
        if (preset.height <= 0) outH = std::max(2, static_cast<int>(outW * sequence.height / std::max(1, sequence.width)));
        outW -= outW % 2;
        outH -= outH % 2;
    }
    const bool hasVideo = preset.videoCodec != "none";
    const bool hasAudio = preset.audioCodec != "none" && preset.container != "gif";

    AVFormatContext* fmt = nullptr;
    EncodedStream video, audio;
    AVPacket* tmpPacket = nullptr;
    std::atomic<bool> encoderFailedFlag{false};
    std::atomic<int> videoFrames{0};
    std::atomic<int> audioFrames{0};

    auto cleanup = [&]() {
        if (tmpPacket) av_packet_free(&tmpPacket);
        if (video.ctx) avcodec_free_context(&video.ctx);
        if (audio.ctx) avcodec_free_context(&audio.ctx);
        if (fmt) {
            if (fmt->pb) avio_closep(&fmt->pb);
            avformat_free_context(fmt);
            fmt = nullptr;
        }
    };

    auto failEncoder = [&](const std::string& msg) {
        if (ctrl.hasError() || ctrl.isCancelled()) return false;
        encoderFailedFlag.store(true);
        ctrl.setError(msg + " [encoder " + encoderName + "]");
        return false;
    };

    if (avformat_alloc_output_context2(&fmt, nullptr, nullptr, outputPath.c_str()) < 0 || !fmt) {
        outcome.error = "FFmpeg: cannot allocate output context for " + outputPath;
        cleanup();
        return outcome;
    }
    AVRational fpsR{static_cast<int>(fps.num), static_cast<int>(fps.den)};

    if (hasVideo) {
        const AVCodec* codec = avcodec_find_encoder_by_name(encoderName.c_str());
        if (!codec) {
            outcome.error = "FFmpeg: no encoder named " + encoderName + " for codec " + preset.videoCodec;
            outcome.encoderFailure = true;
            cleanup();
            return outcome;
        }
        std::string err;
        if (!openVideoEncoder(codec, encoderName, outW, outH, fpsR, preset, job, &video.ctx, err)) {
            outcome.error = "FFmpeg: " + err;
            outcome.encoderFailure = true;
            cleanup();
            return outcome;
        }
        video.stream = avformat_new_stream(fmt, codec);
        if (!video.stream) {
            outcome.error = "FFmpeg: failed to create video stream";
            cleanup();
            return outcome;
        }
        video.stream->time_base = video.ctx->time_base;
        video.index = static_cast<int>(video.stream->index);
        avcodec_parameters_from_context(video.stream->codecpar, video.ctx);
    }

    if (hasAudio) {
        const AVCodec* acodec = nullptr;
        if (preset.audioCodec == "aac") acodec = avcodec_find_encoder_by_name("aac");
        else if (preset.audioCodec == "mp3") acodec = avcodec_find_encoder_by_name("libmp3lame");
        else if (preset.audioCodec == "opus") acodec = avcodec_find_encoder_by_name("libopus");
        else acodec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
        if (!acodec) acodec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
        if (!acodec) {
            outcome.error = "FFmpeg: no audio encoder found";
            cleanup();
            return outcome;
        }
        audio.ctx = avcodec_alloc_context3(acodec);
        audio.ctx->sample_rate = 48000;
        av_channel_layout_default(&audio.ctx->ch_layout, 2);
        audio.ctx->sample_fmt = (acodec->id == AV_CODEC_ID_AAC) ? AV_SAMPLE_FMT_FLTP
                              : (acodec->id == AV_CODEC_ID_OPUS) ? AV_SAMPLE_FMT_FLT
                              : (acodec->id == AV_CODEC_ID_MP3) ? AV_SAMPLE_FMT_S16P
                              : AV_SAMPLE_FMT_S16;
        if (acodec->id == AV_CODEC_ID_AAC || acodec->id == AV_CODEC_ID_MP3 || acodec->id == AV_CODEC_ID_OPUS)
            audio.ctx->bit_rate = static_cast<std::int64_t>(std::max(32, preset.audioBitrateKbps)) * 1000;
        audio.ctx->time_base = AVRational{1, 48000};
        if (avcodec_open2(audio.ctx, acodec, nullptr) < 0) {
            outcome.error = "FFmpeg: failed to open audio encoder";
            cleanup();
            return outcome;
        }
        audio.stream = avformat_new_stream(fmt, acodec);
        if (!audio.stream) {
            outcome.error = "FFmpeg: failed to create audio stream";
            cleanup();
            return outcome;
        }
        audio.stream->time_base = audio.ctx->time_base;
        audio.index = static_cast<int>(audio.stream->index);
        avcodec_parameters_from_context(audio.stream->codecpar, audio.ctx);
    }

    if (avio_open(&fmt->pb, outputPath.c_str(), AVIO_FLAG_WRITE) < 0) {
        outcome.error = "FFmpeg: cannot open output file " + outputPath;
        cleanup();
        return outcome;
    }
    if (avformat_write_header(fmt, nullptr) < 0) {
        outcome.error = "FFmpeg: failed to write header";
        cleanup();
        return outcome;
    }

    Us frameDur = framesToUs(1, fps);
    const int total = hasVideo ? static_cast<int>((endUs - startUs) / std::max<Us>(1, frameDur)) : 0;

    BoundedQueue<RenderedItem> renderedQ(4, ctrl);
    BoundedQueue<PacketItem> videoQ(24, ctrl);
    BoundedQueue<PacketItem> audioQ(64, ctrl);

    // ---- video encode thread -------------------------------------------------
    std::thread videoThread;
    if (hasVideo) {
        videoThread = std::thread([&]() {
            AVCodecContext* vctx = video.ctx;
            const int vw = vctx->width, vh = vctx->height;
            tmpPacket = av_packet_alloc();
            SwsContext* sws = nullptr;
            if (vctx->pix_fmt != AV_PIX_FMT_RGBA) {
                sws = sws_getContext(outW, outH, AV_PIX_FMT_RGBA, outW, outH, vctx->pix_fmt, SWS_BILINEAR,
                                     nullptr, nullptr, nullptr);
                if (!sws) {
                    failEncoder("swscale context failed");
                    videoQ.close();
                    return;
                }
            }
            AVFrame* vf = av_frame_alloc();
            vf->format = vctx->pix_fmt;
            vf->width = vw;
            vf->height = vh;
            if (av_frame_get_buffer(vf, 32) < 0) {
                failEncoder("video frame allocation failed");
                sws_freeContext(sws);
                av_frame_free(&vf);
                videoQ.close();
                return;
            }
            auto drainVideo = [&]() -> bool {
                while (true) {
                    int rc = avcodec_receive_packet(vctx, tmpPacket);
                    if (rc == AVERROR(EAGAIN) || rc == AVERROR_EOF) return true;
                    if (rc < 0) return failEncoder("video receive_packet failed: " + avErrString(rc));
                    AVPacket* q = av_packet_alloc();
                    av_packet_move_ref(q, tmpPacket);
                    q->stream_index = video.index;
                    av_packet_rescale_ts(q, vctx->time_base, video.stream->time_base);
                    q->pos = -1;
                    std::int64_t ts = q->dts != AV_NOPTS_VALUE ? q->dts
                                                            : (q->pts != AV_NOPTS_VALUE ? q->pts : 0);
                    PacketItem item(q, av_rescale_q(ts, video.stream->time_base, AVRational{1, 1000000}));
                    if (!videoQ.push(std::move(item))) return false;
                }
            };
            RenderedItem item;
            while (renderedQ.pop(item)) {
                if (ctrl.stopping()) break;
                if (encoderMidJobFailureInjected(encoderName, item.index)) {
                    failEncoder("injected mid-job encoder failure at frame " + std::to_string(item.index));
                    break;
                }
                const Frame& f = item.frame;
                if (f.width != outW || f.height != outH ||
                    f.rgba.size() < static_cast<std::size_t>(outW) * outH * 4) {
                    failEncoder("rendered frame size mismatch");
                    break;
                }
                if (av_frame_make_writable(vf) < 0) {
                    failEncoder("video frame not writable");
                    break;
                }
                if (sws) {
                    const std::uint8_t* srcData[4] = {f.rgba.data(), nullptr, nullptr, nullptr};
                    int srcStride[4] = {outW * 4, 0, 0, 0};
                    sws_scale(sws, srcData, srcStride, 0, outH, vf->data, vf->linesize);
                } else {
                    for (int y = 0; y < outH; ++y)
                        std::memcpy(vf->data[0] + static_cast<std::size_t>(y) * vf->linesize[0],
                                    f.rgba.data() + static_cast<std::size_t>(y) * outW * 4,
                                    static_cast<std::size_t>(outW) * 4);
                }
                vf->pts = item.index;
                int rc = avcodec_send_frame(vctx, vf);
                if (rc < 0) {
                    failEncoder("video send_frame failed: " + avErrString(rc));
                    break;
                }
                if (!drainVideo()) break;
                videoFrames.fetch_add(1);
            }
            if (!ctrl.stopping()) {
                avcodec_send_frame(vctx, nullptr);
                drainVideo();
            }
            if (sws) sws_freeContext(sws);
            av_frame_free(&vf);
            videoQ.close();
        });
    } else {
        videoQ.close();
    }

    // ---- audio mix + encode thread -------------------------------------------
    std::thread audioThread;
    if (hasAudio) {
        audioThread = std::thread([&]() {
            Mixer mixer;
            MixSettings ms;
            ms.sampleRate = 48000;
            ms.channels = 2;
            AudioBuffer mix = mixer.renderRange(project, sequence, startUs, endUs, audioProvider, ms);
            audioFrames.store(mix.frameCount());
            if (ctrl.stopping()) {
                audioQ.close();
                return;
            }
            AVCodecContext* actx = audio.ctx;
            AVPacket* apkt = av_packet_alloc();
            AVChannelLayout inLayout;
            av_channel_layout_default(&inLayout, 2);
            SwrContext* swr = nullptr;
            bool resamplerOk =
                swr_alloc_set_opts2(&swr, &actx->ch_layout, actx->sample_fmt, 48000, &inLayout, AV_SAMPLE_FMT_FLT,
                                    48000, 0, nullptr) >= 0 &&
                swr_init(swr) >= 0;
            auto failAudio = [&](const std::string& msg) {
                if (ctrl.hasError() || ctrl.isCancelled()) return;
                ctrl.setError(msg);
            };
            auto drainAudio = [&]() -> bool {
                while (true) {
                    int rc = avcodec_receive_packet(actx, apkt);
                    if (rc == AVERROR(EAGAIN) || rc == AVERROR_EOF) return true;
                    if (rc < 0) {
                        failAudio("FFmpeg: audio receive_packet failed rc=" + std::to_string(rc));
                        return false;
                    }
                    AVPacket* q = av_packet_alloc();
                    av_packet_move_ref(q, apkt);
                    q->stream_index = audio.index;
                    av_packet_rescale_ts(q, actx->time_base, audio.stream->time_base);
                    q->pos = -1;
                    std::int64_t ts = q->dts != AV_NOPTS_VALUE ? q->dts
                                                            : (q->pts != AV_NOPTS_VALUE ? q->pts : 0);
                    PacketItem item(q, av_rescale_q(ts, audio.stream->time_base, AVRational{1, 1000000}));
                    if (!audioQ.push(std::move(item))) return false;
                }
            };
            auto sendChunk = [&](const float* stereo, int nFrames, std::int64_t pts) -> bool {
                AVFrame* af = av_frame_alloc();
                af->format = actx->sample_fmt;
                af->nb_samples = nFrames;
                af->sample_rate = 48000;
                av_channel_layout_copy(&af->ch_layout, &actx->ch_layout);
                if (av_frame_get_buffer(af, 0) < 0) {
                    av_frame_free(&af);
                    failAudio("FFmpeg: audio frame allocation failed");
                    return false;
                }
                std::uint8_t* dstPlanes[8] = {af->data[0], af->data[1], af->data[2], af->data[3],
                                              af->data[4], af->data[5], af->data[6], af->data[7]};
                const std::uint8_t* srcPlanes[1] = {reinterpret_cast<const std::uint8_t*>(stereo)};
                int converted = swr_convert(swr, dstPlanes, nFrames, srcPlanes, nFrames);
                af->nb_samples = converted;
                af->pts = pts;
                int src = avcodec_send_frame(actx, af);
                av_frame_free(&af);
                if (src < 0) {
                    failAudio("FFmpeg: audio send_frame failed rc=" + std::to_string(src));
                    return false;
                }
                return drainAudio();
            };
            if (!resamplerOk) {
                failAudio("FFmpeg: audio resampler failed");
            } else {
                const int fixedFrame = actx->frame_size;
                const int chunk = fixedFrame > 0 ? fixedFrame : 1024;
                std::int64_t audioPtsNext = 0;
                const int totalSamples = mix.frameCount();
                std::vector<float> slice;
                for (int base = 0; base < totalSamples && !ctrl.stopping(); base += chunk) {
                    int n = std::min(chunk, totalSamples - base);
                    int sendN = n;
                    slice.assign(mix.samples.begin() + static_cast<std::ptrdiff_t>(base) * 2,
                                 mix.samples.begin() + static_cast<std::ptrdiff_t>(base + n) * 2);
                    if (fixedFrame > 0 && n < chunk) {
                        slice.resize(static_cast<std::size_t>(chunk) * 2, 0.0f);
                        sendN = chunk;
                    }
                    if (!sendChunk(slice.data(), sendN, audioPtsNext)) break;
                    audioPtsNext += sendN;
                }
                if (!ctrl.stopping()) {
                    avcodec_send_frame(actx, nullptr);
                    drainAudio();
                }
            }
            if (swr) swr_free(&swr);
            av_channel_layout_uninit(&inLayout);
            av_packet_free(&apkt);
            audioQ.close();
        });
    } else {
        audioQ.close();
    }

    // ---- mux thread ----------------------------------------------------------
    auto writeMuxPacket = [&](PacketItem& item) -> bool {
        const int idx = item.pkt ? item.pkt->stream_index : -1;
        int rc = av_interleaved_write_frame(fmt, item.pkt);
        if (rc < 0) {
            if (!ctrl.hasError() && !ctrl.isCancelled())
                ctrl.setError("FFmpeg: mux write failed (stream " + std::to_string(idx) + "): " + avErrString(rc));
            return false;
        }
        return true;
    };
    std::thread muxThread([&]() {
        std::optional<PacketItem> pv, pa;
        while (!ctrl.stopping()) {
            if (hasVideo && !pv) {
                PacketItem t;
                if (videoQ.tryPop(t)) pv = std::move(t);
            }
            if (hasAudio && !pa) {
                PacketItem t;
                if (audioQ.tryPop(t)) pa = std::move(t);
            }
            if (!pv && !pa) {
                bool vDone = !hasVideo || videoQ.closed();
                bool aDone = !hasAudio || audioQ.closed();
                if (vDone && aDone) break;
                std::this_thread::sleep_for(std::chrono::microseconds(200));
                continue;
            }
            bool takeVideo;
            if (pv && pa) takeVideo = pv->orderTs <= pa->orderTs;
            else takeVideo = pv.has_value();
            PacketItem& chosen = takeVideo ? *pv : *pa;
            if (!writeMuxPacket(chosen)) break;
            if (takeVideo) pv.reset();
            else pa.reset();
        }
    });

    // ---- render/composite (calling thread) -----------------------------------
    if (hasVideo) {
        auto renderT0 = std::chrono::steady_clock::now();
        renderer.beginPipelined();
        int submitted = 0, collected = 0;
        auto pushRendered = [&](Frame&& f) -> bool {
            RenderedItem ri;
            ri.frame = std::move(f);
            ri.index = collected;
            if (!renderedQ.push(std::move(ri))) return false;
            ++collected;
            if (progress && total > 0)
                progress(std::min(1.0, static_cast<double>(collected) / static_cast<double>(total)));
            return true;
        };
        while ((submitted < total || renderer.pendingPipelined() > 0) && !ctrl.stopping()) {
            if (!waitWhilePaused(ctrl)) break;
            while (submitted < total && renderer.pendingPipelined() < 3 && !ctrl.stopping() && !ctrl.isPaused()) {
                renderer.submitPipelined(sequence, startUs + frameDur * submitted, frameProvider, outW, outH);
                ++submitted;
            }
            if (renderer.pendingPipelined() > 0) {
                Frame f;
                if (!renderer.collectPipelined(f)) break;
                if (!pushRendered(std::move(f))) break;
            }
        }
        renderer.endPipelined();
        renderedQ.close();
        double renderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - renderT0).count();
        VIER_LOG_DEBUG("export", "render thread time " + std::to_string(renderMs) + " ms for " + std::to_string(collected) + " frames");
    }

    if (videoThread.joinable()) videoThread.join();
    if (audioThread.joinable()) audioThread.join();
    if (muxThread.joinable()) muxThread.join();

    const bool stopping = ctrl.stopping();
    if (!stopping) {
        if (av_write_trailer(fmt) < 0) {
            if (!ctrl.hasError()) ctrl.setError("FFmpeg: failed to write trailer");
        }
    }

    outcome.cancelled = ctrl.isCancelled();
    outcome.encoderFailure = encoderFailedFlag.load();
    outcome.error = ctrl.error();
    outcome.ok = !ctrl.hasError() && !outcome.cancelled;
    if (outcome.ok) {
        if (progress) progress(1.0);
        outcome.framesWritten = hasVideo ? videoFrames.load() : audioFrames.load();
    }
    cleanup();
    return outcome;
}

} // namespace

ExportResult exportWithFfmpeg(const Project& project, const Sequence& sequence, const ExportPreset& preset,
                              Us startUs, Us endUs, const std::string& outputPath,
                              const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                              const ExportProgressFn& progress, const ExportJob& job) {
    ExportResult result;
    result.outputPath = outputPath;
    result.renderedDurationUs = endUs - startUs;

    auto localCtrl = job.control ? job.control : std::make_shared<ExportControl>();
    ExportControl& ctrl = *localCtrl;

    // ---- build encoder candidate list (13C) ---------------------------------
    std::vector<std::string> candidates;
    std::string planWarning;
    const bool hasVideo = preset.videoCodec != "none";
    if (hasVideo) {
        if (isHardwareCodec(preset.videoCodec)) {
            auto probeT0 = std::chrono::steady_clock::now();
            EncoderPlan plan = planVideoEncoder(preset.videoCodec, job.encoder);
            double probeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - probeT0).count();
            VIER_LOG_DEBUG("export", "encoder plan selected '" + plan.chosen + "' in " + std::to_string(probeMs) + " ms");
            candidates = plan.candidates;
            planWarning = plan.warning;
        } else {
            std::string name = softwareEncoderForPreset(preset);
            if (!name.empty()) candidates.push_back(name);
        }
        if (candidates.empty()) {
            result.error = "FFmpeg: no encoder found for codec " + preset.videoCodec;
            return result;
        }
    } else {
        candidates.push_back(std::string()); // audio-only: no video encoder
    }

    // One renderer (GPU compositor with CPU fallback) shared across retries.
    ExportRenderer renderer(project, job.forceCpuCompositor);
    result.compositorUsed = renderer.backendName();

    std::vector<std::string> failures;
    for (std::size_t ci = 0; ci < candidates.size(); ++ci) {
        const std::string& enc = candidates[ci];
        if (ci > 0 && !enc.empty())
            VIER_LOG_WARN("export", "Retrying export with encoder " + enc + " after " +
                                        (failures.empty() ? std::string("previous failure") : failures.back()));
        if (ci > 0) ctrl.resetErrorForRetry();
        if (ctrl.isCancelled()) {
            result.cancelled = true;
            result.error = "Export cancelled";
            std::error_code ec;
            std::filesystem::remove(outputPath, ec);
            return result;
        }
        AttemptOutcome outcome = runAttempt(project, sequence, preset, startUs, endUs, outputPath, frameProvider,
                                            audioProvider, progress, job, enc, renderer, ctrl);
        if (outcome.ok) {
            result.success = true;
            result.framesWritten = outcome.framesWritten;
            result.encoderUsed = hasVideo ? enc : "";
            if (!planWarning.empty()) {
                result.warning = planWarning;
                VIER_LOG_WARN("export", planWarning);
            }
            if (!failures.empty()) {
                std::string fb = "encoder fallback: " + failures.back() + " -> " + enc;
                result.warning = result.warning.empty() ? fb : result.warning + "; " + fb;
                VIER_LOG_WARN("export", fb);
            }
            VIER_LOG_INFO("export", std::string("Export finished: encoder=") +
                                        (result.encoderUsed.empty() ? "none (audio only)" : result.encoderUsed) +
                                        ", compositor=" + result.compositorUsed +
                                        ", frames=" + std::to_string(result.framesWritten));
            return result;
        }
        if (outcome.cancelled) {
            result.cancelled = true;
            result.error = "Export cancelled";
            std::error_code ec;
            std::filesystem::remove(outputPath, ec);
            VIER_LOG_INFO("export", "Export cancelled by user (partial file removed)");
            return result;
        }
        const std::string label = enc.empty() ? std::string("audio encoder") : enc;
        failures.push_back(label + ": " + outcome.error);
        if (job.encoder != "auto" && job.encoder != "software" && enc == job.encoder) {
            // A specifically requested encoder failed at runtime; keep going
            // with the automatic fallbacks but remember why.
            VIER_LOG_WARN("export", "Requested encoder " + enc + " failed: " + outcome.error);
        }
        result.error = outcome.error;
        const bool canRetry = outcome.encoderFailure && ci + 1 < candidates.size();
        if (!canRetry) break;
    }
    if (!failures.empty()) {
        std::string all;
        for (const auto& f : failures) all += (all.empty() ? "" : "; ") + f;
        result.error = all;
    }
    std::error_code ec;
    std::filesystem::remove(outputPath, ec);
    return result;
}

} // namespace vier
