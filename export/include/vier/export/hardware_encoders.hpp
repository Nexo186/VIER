// Generated with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
#pragma once
#include <string>
#include <vector>

namespace vier {

enum class EncoderVendor { Software, Nvenc, Qsv, Amf };
const char* encoderVendorName(EncoderVendor v);

struct EncoderCapability {
    std::string encoderName; // FFmpeg encoder name, e.g. "h264_nvenc"
    std::string codec;       // "h264" | "hevc" | "av1"
    EncoderVendor vendor = EncoderVendor::Software;
    bool compiledIn = false; // the FFmpeg build contains this encoder
    bool available = false;  // opened and encoded a few test frames successfully
    std::string detail;      // "ok" or why it failed
};

// Probes the hardware encoders (h264/hevc/av1 x NVENC/QSV/AMF) by actually
// opening each one and encoding a few frames (presence in the FFmpeg build is
// not trusted). Results are cached; refresh=true forces a re-probe.
// On machines without a GPU the probes fail cleanly and available stays false.
std::vector<EncoderCapability> probeHardwareEncoders(bool refresh = false);

// Copy of the cached probe results (empty before the first probe).
std::vector<EncoderCapability> cachedEncoderCapabilities();

// True for FFmpeg hardware encoder names (suffix _nvenc/_qsv/_amf).
bool isHardwareEncoder(const std::string& encoderName);
bool isHardwareCodec(const std::string& videoCodec); // h264, hevc, av1

// Selection order: user choice, else the best available hardware encoder for
// the codec, else software. `candidates` is the ordered fallback list the
// exporter walks if an encoder fails mid-job (chosen first).
struct EncoderPlan {
    std::string requested;             // "auto" | "software" | encoder name
    std::string chosen;                // first encoder to try ("" if none)
    std::vector<std::string> candidates;
    bool chosenIsHardware = false;
    std::string warning;               // non-empty when the user choice was unavailable
};
EncoderPlan planVideoEncoder(const std::string& codec, const std::string& userChoice);

// ---- test seams ----
// Force a probe result to unavailable (simulates a driver/device failure).
void setEncoderProbeFailureForTest(const std::string& encoderName, bool fail);
// Simulate a mid-job encoder failure when sending frame `afterFrame` or later.
void setEncoderMidJobFailureForTest(const std::string& encoderName, int afterFrame);
void clearEncoderTestHooks();
bool encoderProbeFailureInjected(const std::string& encoderName);
bool encoderMidJobFailureInjected(const std::string& encoderName, int frameIndex);
void resetEncoderProbeCacheForTest();

} // namespace vier
