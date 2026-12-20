// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// libFuzzer target: project loader + subtitle parsers.
// Build with -DVIER_BUILD_FUZZERS=ON using Clang (clang-cl on Windows).
#include "vier/core/serialization.hpp"
#include "vier/core/subtitles.hpp"
#include "vier/media/media.hpp"
#include "vier/media/wav.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size == 0 || size > (1u << 20)) return 0;
    std::string input(reinterpret_cast<const char*>(data), size);
    (void)vier::projectFromJson(input);
    (void)vier::parseSrt(input);
    (void)vier::parseVtt(input);
    (void)vier::parseAss(input);

    // Importer entry points: write the input to a temp file and let the
    // probe/decoder/WAV reader handle it; they must reject garbage cleanly.
    auto path = std::filesystem::temp_directory_path() / "vier_fuzz_input.bin";
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(input.data(), static_cast<std::streamsize>(input.size()));
    }
    vier::MediaAsset asset = vier::probeAsset(path.string());
    vier::SoftwareDecoder decoder;
    (void)decoder.decodeFrame(asset, 0, 16, 16);
    (void)decoder.decodeAudio(asset, 0, vier::secondsToUs(0.05), 8000, 2);
    (void)vier::readWav(path.string());
    std::error_code ec;
    std::filesystem::remove(path, ec);
    return 0;
}
