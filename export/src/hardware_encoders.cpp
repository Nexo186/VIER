// Generated with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
// Hardware encoder probing and selection. Probing opens each candidate FFmpeg
// encoder and encodes a few real frames; a name existing in the FFmpeg build
// is not treated as availability.
#include "vier/export/hardware_encoders.hpp"

#include "vier/core/logger.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <map>
#include <mutex>

#ifdef VIER_HAS_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/pixdesc.h>
#include <libavutil/pixfmt.h>
}
#endif

namespace vier {
namespace {

struct HwDef {
    const char* name;
    const char* codec;
    EncoderVendor vendor;
};

// Preference order inside a codec: NVENC, then QSV, then AMF.
const HwDef kHwDefs[] = {
    {"h264_nvenc", "h264", EncoderVendor::Nvenc},
    {"hevc_nvenc", "hevc", EncoderVendor::Nvenc},
    {"av1_nvenc", "av1", EncoderVendor::Nvenc},
    {"h264_qsv", "h264", EncoderVendor::Qsv},
    {"hevc_qsv", "hevc", EncoderVendor::Qsv},
    {"av1_qsv", "av1", EncoderVendor::Qsv},
    {"h264_amf", "h264", EncoderVendor::Amf},
    {"hevc_amf", "hevc", EncoderVendor::Amf},
    {"av1_amf", "av1", EncoderVendor::Amf},
};

#ifdef VIER_HAS_FFMPEG
const char* const kSoftwareNamesH264[] = {"libx264"};
const char* const kSoftwareNamesHevc[] = {"libx265"};
const char* const kSoftwareNamesAv1[] = {"libsvtav1", "libaom-av1", "librav1e"};
#endif

std::mutex g_mutex;
// Per-encoder probe result cache. Encoders are probed lazily: auto selection
// stops at the first available hardware encoder for the requested codec
// (avoiding slow probes of unrelated vendors/codecs), while
// probeHardwareEncoders() fills the whole table for the UI.
std::map<std::string, EncoderCapability> g_caps;
std::map<std::string, bool> g_probeFailOverride;
std::map<std::string, int> g_midJobFailAfter;

#ifdef VIER_HAS_FFMPEG

void fillTestFrame(AVFrame* f) {
    const int w = f->width, h = f->height;
    const AVPixelFormat pf = static_cast<AVPixelFormat>(f->format);
    // Only the 4:2:0 layouts used for h264/hevc/av1 probes need explicit sizes.
    int yRows = h, uvRows = (h + 1) / 2;
    if (f->data[0] && f->linesize[0] > 0)
        for (int y = 0; y < yRows; ++y) std::memset(f->data[0] + static_cast<std::size_t>(y) * f->linesize[0], 0x80, static_cast<std::size_t>(w));
    if (pf == AV_PIX_FMT_NV12 || pf == AV_PIX_FMT_NV21) {
        if (f->data[1] && f->linesize[1] > 0)
            for (int y = 0; y < uvRows; ++y) std::memset(f->data[1] + static_cast<std::size_t>(y) * f->linesize[1], 0x80, static_cast<std::size_t>(w));
        return;
    }
    for (int plane = 1; plane < 3; ++plane) {
        if (!f->data[plane] || f->linesize[plane] <= 0) continue;
        const int pw = (w + 1) / 2;
        for (int y = 0; y < uvRows; ++y) std::memset(f->data[plane] + static_cast<std::size_t>(y) * f->linesize[plane], 0x80, static_cast<std::size_t>(pw));
    }
}

std::string avErrString(int rc) {
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(rc, buf, sizeof(buf));
    return std::string(buf);
}

// Opens the encoder and encodes four test frames; succeeds only if at least
// one packet comes out. The pixel format is chosen by trying the formats the
// hardware encoders accept in turn (avoids the deprecated AVCodec::pix_fmts).
bool probeEncoder(const AVCodec* codec, std::string& detail) {
    AVCodecContext* ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        detail = "avcodec_alloc_context3 failed";
        return false;
    }
    ctx->width = 640;
    ctx->height = 360;
    ctx->time_base = AVRational{1, 30};
    ctx->framerate = AVRational{30, 1};
    ctx->bit_rate = 2'000'000;
    ctx->gop_size = 12;
    ctx->max_b_frames = 0;
    std::string openErr;
    bool opened = false;
    for (AVPixelFormat pf : {AV_PIX_FMT_NV12, AV_PIX_FMT_YUV420P, AV_PIX_FMT_YUVJ420P}) {
        ctx->pix_fmt = pf;
        int rc = avcodec_open2(ctx, codec, nullptr);
        if (rc == 0) { opened = true; break; }
        openErr = "open failed: " + avErrString(rc);
    }
    int rc = opened ? 0 : -1;
    if (!opened) {
        detail = openErr;
        avcodec_free_context(&ctx);
        return false;
    }
    AVFrame* frame = av_frame_alloc();
    frame->format = ctx->pix_fmt;
    frame->width = ctx->width;
    frame->height = ctx->height;
    int packets = 0;
    bool ok = true;
    if (av_frame_get_buffer(frame, 32) < 0) {
        detail = "test frame allocation failed";
        ok = false;
    }
    auto drain = [&]() -> bool {
        AVPacket* pkt = av_packet_alloc();
        bool drainedOk = true;
        while (true) {
            int r = avcodec_receive_packet(ctx, pkt);
            if (r == 0) {
                ++packets;
                av_packet_unref(pkt);
            } else if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                break;
            } else {
                detail = "receive_packet failed: " + avErrString(r);
                drainedOk = false;
                break;
            }
        }
        av_packet_free(&pkt);
        return drainedOk;
    };
    for (int i = 0; ok && i < 4; ++i) {
        if (av_frame_make_writable(frame) < 0) {
            detail = "test frame not writable";
            ok = false;
            break;
        }
        fillTestFrame(frame);
        frame->pts = i;
        rc = avcodec_send_frame(ctx, frame);
        if (rc < 0) {
            detail = "send_frame failed: " + avErrString(rc);
            ok = false;
            break;
        }
        if (!drain()) ok = false;
    }
    if (ok && packets == 0) {
        if (avcodec_send_frame(ctx, nullptr) >= 0) drain();
    }
    if (ok && packets == 0) {
        detail = "encoder produced no packets";
        ok = false;
    }
    if (ok) detail = "ok";
    av_frame_free(&frame);
    avcodec_free_context(&ctx);
    return ok;
}

const AVCodec* findSoftwareCodec(const std::string& codec, std::string* nameOut = nullptr) {
    const char* const* names = nullptr;
    std::size_t count = 0;
    AVCodecID id = AV_CODEC_ID_H264;
    if (codec == "h264") {
        names = kSoftwareNamesH264; count = 1; id = AV_CODEC_ID_H264;
    } else if (codec == "hevc") {
        names = kSoftwareNamesHevc; count = 1; id = AV_CODEC_ID_HEVC;
    } else if (codec == "av1") {
        names = kSoftwareNamesAv1; count = 3; id = AV_CODEC_ID_AV1;
    } else {
        return nullptr;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const AVCodec* c = avcodec_find_encoder_by_name(names[i]);
        if (c) {
            if (nameOut) *nameOut = names[i];
            return c;
        }
    }
    const AVCodec* native = avcodec_find_encoder(id);
    if (native) {
        if (nameOut) *nameOut = native->name ? native->name : "";
        return native;
    }
    return nullptr;
}

EncoderCapability buildCapability(const HwDef& def) {
    EncoderCapability cap;
    cap.encoderName = def.name;
    cap.codec = def.codec;
    cap.vendor = def.vendor;
#ifdef VIER_HAS_FFMPEG
    const AVCodec* codec = avcodec_find_encoder_by_name(def.name);
    cap.compiledIn = codec != nullptr;
    bool injected = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto inj = g_probeFailOverride.find(def.name);
        injected = inj != g_probeFailOverride.end() && inj->second;
    }
    if (!cap.compiledIn) {
        cap.detail = "not present in this FFmpeg build";
    } else if (injected) {
        cap.available = false;
        cap.detail = "failure injected by test";
    } else {
        std::string detail;
        cap.available = probeEncoder(codec, detail);
        cap.detail = detail;
    }
#else
    cap.detail = "FFmpeg support was not compiled in";
#endif
    return cap;
}

EncoderCapability probeOneCached(const HwDef& def, bool refresh) {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!refresh) {
            auto it = g_caps.find(def.name);
            if (it != g_caps.end()) return it->second;
        }
    }
    EncoderCapability cap = buildCapability(def);
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_caps[def.name] = cap;
    }
    return cap;
}

#else // !VIER_HAS_FFMPEG

EncoderCapability probeOneCached(const HwDef& def, bool refresh) {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!refresh) {
            auto it = g_caps.find(def.name);
            if (it != g_caps.end()) return it->second;
        }
    }
    EncoderCapability cap;
    cap.encoderName = def.name;
    cap.codec = def.codec;
    cap.vendor = def.vendor;
    cap.compiledIn = false;
    cap.available = false;
    cap.detail = "FFmpeg support was not compiled in";
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_caps[def.name] = cap;
    }
    return cap;
}

#endif // VIER_HAS_FFMPEG

} // namespace

const char* encoderVendorName(EncoderVendor v) {
    switch (v) {
        case EncoderVendor::Software: return "software";
        case EncoderVendor::Nvenc: return "NVENC";
        case EncoderVendor::Qsv: return "QSV";
        case EncoderVendor::Amf: return "AMF";
    }
    return "unknown";
}

bool isHardwareEncoder(const std::string& encoderName) {
    for (const auto& def : kHwDefs)
        if (encoderName == def.name) return true;
    return false;
}

bool isHardwareCodec(const std::string& videoCodec) {
    return videoCodec == "h264" || videoCodec == "hevc" || videoCodec == "av1";
}

std::vector<EncoderCapability> probeHardwareEncoders(bool refresh) {
    if (refresh) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_caps.clear();
    }
    std::vector<EncoderCapability> caps;
    for (const auto& def : kHwDefs) caps.push_back(probeOneCached(def, false));
    return caps;
}

std::vector<EncoderCapability> cachedEncoderCapabilities() {
    std::vector<EncoderCapability> caps;
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const auto& def : kHwDefs) {
        auto it = g_caps.find(def.name);
        if (it != g_caps.end()) caps.push_back(it->second);
    }
    return caps;
}

EncoderPlan planVideoEncoder(const std::string& codec, const std::string& userChoice) {
    EncoderPlan plan;
    plan.requested = userChoice.empty() ? "auto" : userChoice;
#ifndef VIER_HAS_FFMPEG
    (void)codec;
    plan.warning = "FFmpeg support was not compiled in";
    return plan;
#else
    // Codecs without a hardware path keep the preset's software encoder.
    if (!isHardwareCodec(codec)) {
        if (codec == "prores") plan.chosen = "prores_ks";
        else if (codec == "dnxhr") plan.chosen = "dnxhd";
        else if (codec == "vp9") plan.chosen = "libvpx-vp9";
        else if (codec == "gif") plan.chosen = "gif";
        else plan.chosen = codec;
        plan.candidates = {plan.chosen};
        return plan;
    }
    // Hardware encoders for this codec in preference order (NVENC -> QSV ->
    // AMF). Each is probed only when needed; auto selection stops probing
    // once an available hardware encoder is found.
    std::vector<const HwDef*> codecHw;
    for (const auto& def : kHwDefs) {
        if (codec != def.codec) continue;
        if (!avcodec_find_encoder_by_name(def.name)) continue;
        codecHw.push_back(&def);
    }
    std::vector<std::string> software;
    if (codec == "h264") {
        for (const char* n : kSoftwareNamesH264) if (avcodec_find_encoder_by_name(n)) software.push_back(n);
    } else if (codec == "hevc") {
        for (const char* n : kSoftwareNamesHevc) if (avcodec_find_encoder_by_name(n)) software.push_back(n);
    } else if (codec == "av1") {
        for (const char* n : kSoftwareNamesAv1) if (avcodec_find_encoder_by_name(n)) software.push_back(n);
    }
    std::string nativeName;
    if (findSoftwareCodec(codec, &nativeName) && !nativeName.empty() &&
        std::find(software.begin(), software.end(), nativeName) == software.end())
        software.push_back(nativeName);

    auto appendUnique = [](std::vector<std::string>& v, const std::string& s) {
        if (!s.empty() && std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
    };
    auto appendSoftware = [&]() {
        for (const auto& n : software) appendUnique(plan.candidates, n);
    };
    // Builds the automatic plan: first available hardware encoder (probing in
    // preference order), then remaining hardware encoders as lazy fallbacks,
    // then software encoders.
    auto buildAuto = [&]() {
        std::size_t found = codecHw.size();
        for (std::size_t i = 0; i < codecHw.size(); ++i) {
            EncoderCapability cap = probeOneCached(*codecHw[i], false);
            if (cap.available) {
                found = i;
                appendUnique(plan.candidates, cap.encoderName);
                break;
            }
        }
        // Encoders after the chosen one were not probed yet: keep them as lazy
        // fallbacks (an open failure at export time moves on to the next).
        // If no hardware encoder was available, none of them are candidates.
        if (found < codecHw.size())
            for (std::size_t j = found + 1; j < codecHw.size(); ++j) appendUnique(plan.candidates, codecHw[j]->name);
        appendSoftware();
        plan.chosen = plan.candidates.empty() ? "" : plan.candidates.front();
        plan.chosenIsHardware = !plan.chosen.empty() && isHardwareEncoder(plan.chosen);
    };

    const std::string choice = plan.requested;
    if (choice == "software") {
        appendSoftware();
        plan.chosen = plan.candidates.empty() ? "" : plan.candidates.front();
        plan.chosenIsHardware = false;
        return plan;
    }
    if (choice == "auto") {
        buildAuto();
        return plan;
    }

    // Specific encoder requested.
    const AVCodec* reqCodec = avcodec_find_encoder_by_name(choice.c_str());
    bool reqAvailable = reqCodec != nullptr;
    std::string reason;
    if (!reqCodec) {
        reason = "not present in this FFmpeg build";
    } else if (isHardwareEncoder(choice)) {
        const HwDef* def = nullptr;
        for (const auto& d : kHwDefs)
            if (choice == d.name) def = &d;
        if (!def || codec != def->codec) {
            reqAvailable = false;
            reason = "it does not encode " + codec;
        } else {
            EncoderCapability cap = probeOneCached(*def, false);
            if (cap.available) {
                reqAvailable = true;
            } else {
                reqAvailable = false;
                reason = cap.detail;
            }
        }
    }
    if (reqAvailable) {
        appendUnique(plan.candidates, choice);
        // Fallbacks: other hardware encoders for the codec, then software.
        for (const auto* def : codecHw) appendUnique(plan.candidates, def->name);
        appendSoftware();
        plan.chosen = choice;
        plan.chosenIsHardware = isHardwareEncoder(choice);
    } else {
        buildAuto();
        plan.warning = "requested encoder '" + choice + "' is unavailable (" + reason +
                       "); using " + (plan.chosen.empty() ? "nothing" : plan.chosen);
    }
    return plan;
#endif
}

void setEncoderProbeFailureForTest(const std::string& encoderName, bool fail) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (fail) g_probeFailOverride[encoderName] = true;
    else g_probeFailOverride.erase(encoderName);
    // Drop the cached result so the next probe reflects the injected state.
    g_caps.erase(encoderName);
}

void setEncoderMidJobFailureForTest(const std::string& encoderName, int afterFrame) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (afterFrame < 0) g_midJobFailAfter.erase(encoderName);
    else g_midJobFailAfter[encoderName] = afterFrame;
}

void clearEncoderTestHooks() {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const auto& kv : g_probeFailOverride) g_caps.erase(kv.first);
    g_probeFailOverride.clear();
    g_midJobFailAfter.clear();
}

bool encoderProbeFailureInjected(const std::string& encoderName) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_probeFailOverride.find(encoderName);
    return it != g_probeFailOverride.end() && it->second;
}

bool encoderMidJobFailureInjected(const std::string& encoderName, int frameIndex) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_midJobFailAfter.find(encoderName);
    return it != g_midJobFailAfter.end() && frameIndex >= it->second;
}

void resetEncoderProbeCacheForTest() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_caps.clear();
}

} // namespace vier
