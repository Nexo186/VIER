// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// Deterministic mutation harness for the media importers (the fuzz target in
// fuzz/ covers the same entry points under libFuzzer + ASan in CI).
#include "harness.hpp"

#include "vier/media/media.hpp"
#include "vier/media/wav.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace vier;
namespace fs = std::filesystem;

namespace {
struct Rng {
    std::uint32_t state;
    explicit Rng(std::uint32_t s) : state(s ? s : 1u) {}
    std::uint32_t next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    int range(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<std::uint32_t>(n)); }
};

std::string readBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void mutate(std::string& s, Rng& rng) {
    if (s.empty()) { s.push_back(static_cast<char>(rng.range(256))); return; }
    switch (rng.range(4)) {
        case 0: s[static_cast<std::size_t>(rng.range(static_cast<int>(s.size())))] = static_cast<char>(rng.range(256)); break;
        case 1: s.insert(s.begin() + rng.range(static_cast<int>(s.size())), static_cast<char>(rng.range(256))); break;
        case 2: s.erase(s.begin() + rng.range(static_cast<int>(s.size()))); break;
        default: s.resize(static_cast<std::size_t>(rng.range(static_cast<int>(s.size())))); break;
    }
}
} // namespace

TEST_CASE(fuzz_importer_mutation_harness) {
    auto dir = fs::temp_directory_path() / "vier_fuzz_import";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    std::string ppmPath = (dir / "input.ppm").string();
    std::string wavPath = (dir / "input.wav").string();
    REQUIRE(writePpm(Frame::gradient(32, 24), ppmPath));
    {
        AudioBuffer tone;
        tone.sampleRate = 8000;
        tone.channels = 2;
        tone.samples.assign(1600, 0.25f);
        REQUIRE(writeWav(wavPath, tone));
    }
    const std::string ppmBase = readBytes(ppmPath);
    const std::string wavBase = readBytes(wavPath);
    Rng rng(0xC0FFEEu);
    int iterations = 0;
    for (int i = 0; i < 300; ++i) {
        bool useWav = (i & 1) != 0;
        std::string data = useWav ? wavBase : ppmBase;
        int mutations = 1 + rng.range(5);
        for (int m = 0; m < mutations; ++m) mutate(data, rng);
        std::string path = useWav ? wavPath : ppmPath;
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write(data.data(), static_cast<std::streamsize>(data.size()));
        }
        bool threw = false;
        try {
            MediaAsset asset = probeAsset(path);
            SoftwareDecoder dec;
            (void)dec.decodeFrame(asset, 0, 16, 16);
            (void)dec.decodeAudio(asset, 0, secondsToUs(0.1), 8000, 2);
            if (useWav) (void)readWav(path);
        } catch (...) {
            threw = true;
        }
        CHECK(!threw);
        ++iterations;
    }
    CHECK_EQ(iterations, 300);
    fs::remove_all(dir, ec);
}
