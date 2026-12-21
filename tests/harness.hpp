// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 additions (SKIP(reason) with SkipException and skipped summary): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
#pragma once
#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace harness {
struct Case { const char* name; void (*fn)(); };
inline std::vector<Case>& registry() { static std::vector<Case> r; return r; }
inline int& failures() { static int f = 0; return f; }
inline int& checks() { static int c = 0; return c; }
inline bool& currentFailed() { static bool f = false; return f; }
struct Registrar { Registrar(const char* n, void (*f)()) { registry().push_back({n, f}); } };
struct SkipException { std::string reason; };
inline int& skipped() { static int s = 0; return s; }
inline void reportFail(const char* file, int line, const char* expr) {
    std::fprintf(stderr, "  FAIL %s:%d: %s\n", file, line, expr);
    currentFailed() = true;
    ++failures();
}
inline int runAll() {
    int passed = 0, failedCases = 0;
    for (const auto& c : registry()) {
        currentFailed() = false;
        int checksBefore = checks();
        try {
            c.fn();
        } catch (const SkipException& e) {
            ++skipped();
            std::fprintf(stdout, "[skip] %s - skipped (%s)\n", c.name, e.reason.c_str());
            continue;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "  EXCEPTION in %s: %s\n", c.name, e.what());
            currentFailed() = true;
            ++failures();
        } catch (...) {
            std::fprintf(stderr, "  UNKNOWN EXCEPTION in %s\n", c.name);
            currentFailed() = true;
            ++failures();
        }
        if (currentFailed()) {
            ++failedCases;
            std::fprintf(stderr, "[FAIL] %s (%d checks)\n", c.name, checks() - checksBefore);
        } else {
            ++passed;
            std::fprintf(stdout, "[ok] %s (%d checks)\n", c.name, checks() - checksBefore);
        }
    }
    std::fprintf(stdout, "\n%d passed, %d failed, %d skipped, %d checks total\n", passed, failedCases,
                 skipped(), checks());
    return failedCases == 0 ? 0 : 1;
}
} // namespace harness

// Marks the current test as skipped with a reason (e.g. no GPU / no hardware
// encoder on this machine). Skipped tests are reported explicitly.
#define SKIP(reason) throw harness::SkipException{std::string(reason)}

#define TEST_CASE(name) \
    static void name(); \
    static harness::Registrar registrar_##name(#name, &name); \
    static void name()

#define CHECK(expr) do { ++harness::checks(); if (!(expr)) harness::reportFail(__FILE__, __LINE__, #expr); } while (0)
#define REQUIRE(expr) do { ++harness::checks(); if (!(expr)) { harness::reportFail(__FILE__, __LINE__, #expr); return; } } while (0)
#define CHECK_EQ(a, b) CHECK((a) == (b))
#define REQUIRE_EQ(a, b) REQUIRE((a) == (b))
#define CHECK_NEAR(a, b, tol) do { ++harness::checks(); double _d = std::abs(static_cast<double>(a) - static_cast<double>(b)); if (_d > (tol)) harness::reportFail(__FILE__, __LINE__, #a " ~= " #b); } while (0)
