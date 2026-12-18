// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// FFmpeg-backed encoder: libavformat mux + libavcodec encode (libx264 /
// native h264 where available, prores_ks, dnxhr, libvpx-vp9, gif encoder),
// libswscale pixel conversion, libswresample audio resampling.
#include "vier/export/exporter.hpp"

#include "vier/audio/mixer.hpp"
#include "vier/render/compositor.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/frame.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cmath>
#include <cstring>

namespace vier {
namespace {

struct EncodedStream {
    AVStream* stream = nullptr;
    AVCodecContext* ctx = nullptr;
    int index = -1;
   virtual ~EncodedStream() = default;
};

bool writePacket(AVFormatContext* fmt, AVPacket* pkt, const AVRational& streamTb, int streamIndex) {
    pkt->stream_index = streamIndex;
    av_packet_rescale_ts(pkt, streamTb, fmt->streams[streamIndex]->time_base);
    pkt->pos = -1;
    return av_interleaved_write_frame(fmt, pkt) >= 0;
}

const AVCodec* findVideoCodec(const ExportPreset& preset) {
    if (preset.videoCodec == "h264" || preset.videoCodec == "hevc") {
        if (const AVCodec* c = avcodec_find_encoder_by_name("libx264")) return c;
        return avcodec_find_encoder(AV_CODEC_ID_H264);
    }
    if (preset.videoCodec == "hevc") {
        if (const AVCodec* c = avcodec_find_encoder_by_name("libx265")) return c;
        return avcodec_find_encoder(AV_CODEC_ID_HEVC);
    }
    if (preset.videoCodec == "prores") return avcodec_find_encoder_by_name("prores_ks");
    if (preset.videoCodec == "dnxhr") return avcodec_find_encoder_by_name("dnxhd");
    if (preset.videoCodec == "vp9") {
        if (const AVCodec* c = avcodec_find_encoder_by_name("libvpx-vp9")) return c;
        return avcodec_find_encoder(AV_CODEC_ID_VP9);
    }
    if (preset.videoCodec == "gif") return avcodec_find_encoder(AV_CODEC_ID_GIF);
    return avcodec_find_encoder(AV_CODEC_ID_H264);
}

int selectPixelFormat(const AVCodec* codec, bool isProres) {
    if (isProres) return AV_PIX_FMT_YUV422P10LE;
    if (codec && codec->id == AV_CODEC_ID_GIF) return AV_PIX_FMT_RGB8;
    return AV_PIX_FMT_YUV420P;
}

} // namespace

ExportResult exportWithFfmpeg(const Project& project, const Sequence& sequence, const ExportPreset& preset,
                              Us startUs, Us endUs, const std::string& outputPath,
                              const FrameProvider& frameProvider, const AudioProvider& audioProvider,
                              const ExportProgressFn& progress) {
    ExportResult result;
    result.outputPath = outputPath;
    Rational fps = preset.fps.valid() ? preset.fps : sequence.fps;
    int outW = preset.width > 0 ? preset.width : sequence.width;
    int outH = preset.height > 0 ? preset.height : sequence.height;
    if (preset.id == "gif") {
        outW = preset.width > 0 ? preset.width : 640;
        if (preset.height <= 0) outH = std::max(2, static_cast<int>(outW * sequence.height / std::max(1, sequence.width)));
        // Force even dimensions for yuv codecs (gif rgb tolerates odd, harmless).
        outW -= outW % 2;
        outH -= outH % 2;
    }
    bool hasVideo = preset.videoCodec != "none";
    bool hasAudio = preset.audioCodec != "none" && preset.container != "gif";

    AVFormatContext* fmt = nullptr;
    if (avformat_alloc_output_context2(&fmt, nullptr, nullptr, outputPath.c_str()) < 0 || !fmt) {
        result.error = "FFmpeg: cannot allocate output context for " + outputPath;
        return result;
    }
    struct FmtGuard { AVFormatContext* c; ~FmtGuard() { if (c) avformat_free_context(c); } } fmtGuard{fmt};

    AVRational fpsR{static_cast<int>(fps.num), static_cast<int>(fps.den)};
    EncodedStream video;
    if (hasVideo) {
        const AVCodec* codec = findVideoCodec(preset);
        if (!codec) { result.error = "FFmpeg: no encoder found for codec " + preset.videoCodec; return result; }
        video.ctx = avcodec_alloc_context3(codec);
        video.ctx->width = outW;
        video.ctx->height = outH;
        video.ctx->time_base = av_inv_q(fpsR);
        video.ctx->framerate = fpsR;
        video.ctx->gop_size = 12;
        video.ctx->pix_fmt = static_cast<AVPixelFormat>(selectPixelFormat(codec, preset.videoCodec == "prores"));
        if (preset.videoCodec == "dnxhr") {
            video.ctx->pix_fmt = AV_PIX_FMT_YUV422P10LE;
            av_opt_set(video.ctx->priv_data, "profile", "dnxhr_hq", 0);
        }
        if (preset.videoBitrateKbps > 0) video.ctx->bit_rate = static_cast<std::int64_t>(preset.videoBitrateKbps) * 1000;
        if (codec->id == AV_CODEC_ID_H264 || codec->id == AV_CODEC_ID_HEVC ||
            codec->id == AV_CODEC_ID_VP9) {
            if (video.ctx->bit_rate == 0) video.ctx->bit_rate = 8'000'000;
            video.ctx->max_b_frames = 2;
        }
        if (avcodec_open2(video.ctx, codec, nullptr) < 0) { result.error = "FFmpeg: failed to open video encoder"; return result; }
        video.stream = avformat_new_stream(fmt, codec);
        video.stream->time_base = video.ctx->time_base;
        video.index = static_cast<int>(video.stream->index);
        avcodec_parameters_from_context(video.stream->codecpar, video.ctx);
    }

    EncodedStream audio;
    if (hasAudio) {
        const AVCodec* acodec = nullptr;
        if (preset.audioCodec == "aac") acodec = avcodec_find_encoder_by_name("aac");
        else if (preset.audioCodec == "mp3") acodec = avcodec_find_encoder_by_name("libmp3lame");
        else if (preset.audioCodec == "opus") acodec = avcodec_find_encoder_by_name("libopus");
        else acodec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
        if (!acodec) acodec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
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
        if (avcodec_open2(audio.ctx, acodec, nullptr) < 0) { result.error = "FFmpeg: failed to open audio encoder"; return result; }
        audio.stream = avformat_new_stream(fmt, acodec);
        audio.stream->time_base = audio.ctx->time_base;
        audio.index = static_cast<int>(audio.stream->index);
        avcodec_parameters_from_context(audio.stream->codecpar, audio.ctx);
    }

    if (avio_open(&fmt->pb, outputPath.c_str(), AVIO_FLAG_WRITE) < 0) {
        result.error = "FFmpeg: cannot open output file " + outputPath;
        return result;
    }
    if (avformat_write_header(fmt, nullptr) < 0) {
        result.error = "FFmpeg: failed to write header";
        avio_close(fmt->pb);
        return result;
    }

    Compositor compositor;
    Mixer mixer;
    AudioBuffer mix;
    if (hasAudio) {
        MixSettings ms;
        ms.sampleRate = 48000;
        ms.channels = 2;
        mix = mixer.renderRange(project, sequence, startUs, endUs, audioProvider, ms);
    }

    Us frameDur = framesToUs(1, fps);
    int total = static_cast<int>((endUs - startUs) / std::max<Us>(1, frameDur));
    AVPacket* pkt = av_packet_alloc();
    int written = 0;
    bool ok = true;

    auto drainVideo = [&](bool flush) -> bool {
        (void)flush;
        while (true) {
            int rc = avcodec_receive_packet(video.ctx, pkt);
            if (rc == AVERROR(EAGAIN) || rc == AVERROR_EOF) return true;
            if (rc < 0) { result.error = "FFmpeg: video receive_packet failed rc=" + std::to_string(rc); return false; }
            if (!writePacket(fmt, pkt, video.ctx->time_base, video.index)) {
                result.error = "FFmpeg: video mux write failed (dts=" + std::to_string(pkt->dts) + ")";
                return false;
            }
        }
    };

    SwsContext* sws = nullptr;
    if (hasVideo) {
        sws = sws_getContext(outW, outH, AV_PIX_FMT_RGBA, outW, outH,
                             video.ctx->pix_fmt, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!sws) { result.error = "FFmpeg: swscale context failed"; ok = false; }
    }

    // Audio encoder + resampler are set up before the frame loop so audio
    // packets are muxed interleaved with video packets (required for
    // well-formed MP4/MOV timestamps).
    SwrContext* swr = nullptr;
    AVChannelLayout inLayout;
    av_channel_layout_default(&inLayout, 2);
    auto drainAudio = [&]() -> bool {
        while (true) {
            int rc = avcodec_receive_packet(audio.ctx, pkt);
            if (rc == AVERROR(EAGAIN) || rc == AVERROR_EOF) return true;
            if (rc < 0) { result.error = "FFmpeg: audio receive_packet failed rc=" + std::to_string(rc); return false; }
            if (!writePacket(fmt, pkt, audio.ctx->time_base, audio.index)) {
                result.error = "FFmpeg: audio mux write failed (dts=" + std::to_string(pkt->dts) + ")";
                return false;
            }
        }
    };
    // Native AAC/MP3 encoders require fixed frame sizes, so incoming slices
    // (one per video frame) are buffered and emitted in encoder-sized chunks.
    const int audioChunkFrames = hasAudio ? std::max(1, audio.ctx->frame_size) : 1024;
    std::vector<float> pendingAudio;
    std::int64_t audioPtsNext = 0;
    auto sendAudioChunk = [&](const float* stereo, int nFrames, std::int64_t pts) -> bool {
        AVFrame* af = av_frame_alloc();
        af->format = audio.ctx->sample_fmt;
        af->nb_samples = nFrames;
        af->sample_rate = 48000;
        av_channel_layout_copy(&af->ch_layout, &audio.ctx->ch_layout);
        av_frame_get_buffer(af, 0);
        std::uint8_t* dstPlanes[8] = {af->data[0], af->data[1], af->data[2], af->data[3], af->data[4], af->data[5], af->data[6], af->data[7]};
        const std::uint8_t* srcPlanes[1] = {reinterpret_cast<const std::uint8_t*>(stereo)};
        int converted = swr_convert(swr, dstPlanes, nFrames, srcPlanes, nFrames);
        af->nb_samples = converted;
        af->pts = pts;
        int src = avcodec_send_frame(audio.ctx, af);
        av_frame_free(&af);
        if (src < 0) { result.error = "FFmpeg: audio send_frame failed rc=" + std::to_string(src); return false; }
        return drainAudio();
    };
    auto encodeAudioSlice = [&](int baseFrame, int nSamples) -> bool {
        if (!hasAudio || nSamples <= 0) return true;
        (void)baseFrame;
        pendingAudio.insert(pendingAudio.end(),
                            mix.samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(baseFrame) * 2),
                            mix.samples.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(baseFrame + nSamples) * 2));
        while (static_cast<int>(pendingAudio.size() / 2) >= audioChunkFrames) {
            if (!sendAudioChunk(pendingAudio.data(), audioChunkFrames, audioPtsNext)) return false;
            audioPtsNext += audioChunkFrames;
            pendingAudio.erase(pendingAudio.begin(), pendingAudio.begin() + static_cast<std::ptrdiff_t>(audioChunkFrames) * 2);
        }
        return true;
    };
    auto flushAudioPending = [&]() -> bool {
        int pendingFrames = static_cast<int>(pendingAudio.size() / 2);
        if (pendingFrames <= 0) return true;
        // Pad the final partial chunk with silence to the encoder frame size.
        std::vector<float> padded = pendingAudio;
        padded.resize(static_cast<std::size_t>(audioChunkFrames) * 2, 0.0f);
        pendingAudio.clear();
        return sendAudioChunk(padded.data(), audioChunkFrames, audioPtsNext);
    };
    if (hasAudio) {
        if (swr_alloc_set_opts2(&swr, &audio.ctx->ch_layout, audio.ctx->sample_fmt, 48000,
                                &inLayout, AV_SAMPLE_FMT_FLT, 48000, 0, nullptr) < 0 ||
            swr_init(swr) < 0) {
            result.error = "FFmpeg: audio resampler failed";
            ok = false;
        }
    }

    if (!hasVideo && hasAudio) {
        for (int base = 0; base < mix.frameCount() && ok; base += 1024) {
            int n = std::min(1024, mix.frameCount() - base);
            if (!encodeAudioSlice(base, n)) { ok = false; result.error = "FFmpeg: audio encode failed"; }
        }
        written = mix.frameCount();
    }

    for (int i = 0; ok && hasVideo && i < total; ++i) {
        Us t = startUs + frameDur * i;
        Frame f = compositor.render(project, sequence, t, frameProvider, outW, outH);
        AVFrame* vf = av_frame_alloc();
        vf->format = video.ctx->pix_fmt;
        vf->width = outW;
        vf->height = outH;
        if (av_frame_get_buffer(vf, 0) < 0) { av_frame_free(&vf); ok = false; break; }
        if (av_frame_make_writable(vf) < 0) { av_frame_free(&vf); ok = false; break; }
        AVFrame* rgba = av_frame_alloc();
        rgba->format = AV_PIX_FMT_RGBA;
        rgba->width = outW;
        rgba->height = outH;
        av_frame_get_buffer(rgba, 0);
        for (int y = 0; y < outH; ++y)
            std::memcpy(rgba->data[0] + static_cast<std::size_t>(y) * rgba->linesize[0],
                        f.rgba.data() + static_cast<std::size_t>(y) * outW * 4,
                        static_cast<std::size_t>(outW) * 4);
        sws_scale(sws, rgba->data, rgba->linesize, 0, outH, vf->data, vf->linesize);
        av_frame_free(&rgba);
        vf->pts = i;
        if (avcodec_send_frame(video.ctx, vf) < 0) { av_frame_free(&vf); ok = false; break; }
        av_frame_free(&vf);
        if (!drainVideo(false)) { ok = false; break; }
        ++written;
        if (progress && total > 0) progress(static_cast<double>(i + 1) / total);
        if (hasAudio && ok) {
            int samplesPerFrame = static_cast<int>(48000.0 * frameDur / 1000000.0 + 0.5);
            int base = i * samplesPerFrame;
            int n = std::min(samplesPerFrame, std::max(0, mix.frameCount() - base));
            if (!encodeAudioSlice(base, n)) { ok = false; result.error = "FFmpeg: audio encode failed"; break; }
        }
    }
    if (ok && hasVideo) {
        avcodec_send_frame(video.ctx, nullptr);
        drainVideo(true);
    }
    if (sws) sws_freeContext(sws);

    // Flush remaining audio (rounding tail) and the audio encoder.
    if (ok && hasAudio && mix.frameCount() > 0) {
        int samplesPerFrame = static_cast<int>(48000.0 * frameDur / 1000000.0 + 0.5);
        int covered = hasVideo ? total * samplesPerFrame : mix.frameCount();
        for (int base = covered; base < mix.frameCount() && ok; base += 1024) {
            int n = std::min(1024, mix.frameCount() - base);
            if (!encodeAudioSlice(base, n)) { ok = false; result.error = "FFmpeg: audio encode failed"; }
        }
        if (ok && !flushAudioPending()) ok = false;
        if (ok) {
            avcodec_send_frame(audio.ctx, nullptr);
            if (!drainAudio() && result.error.find("flush") == std::string::npos) {
                ok = false;
                if (result.error.empty()) result.error = "FFmpeg: audio flush failed";
            }
        }
    }
    if (swr) swr_free(&swr);
    av_channel_layout_uninit(&inLayout);

    av_packet_free(&pkt);
    if (ok) {
        av_write_trailer(fmt);
        result.success = true;
        result.framesWritten = written;
    } else if (result.error.empty()) {
        result.error = "FFmpeg encode failed (see log)";
    }
    if (video.ctx) avcodec_free_context(&video.ctx);
    if (audio.ctx) avcodec_free_context(&audio.ctx);
    avio_close(fmt->pb);
    fmt->pb = nullptr;
    return result;
}

} // namespace vier
