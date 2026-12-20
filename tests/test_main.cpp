// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "harness.hpp"

#include <cmath>
#include <cstdlib>

#ifdef _MSC_VER
#include <crtdbg.h>
#endif

int main() {
#ifdef _MSC_VER
    // Application Verifier is not required: VIER_DEBUG_HEAP=1 turns on the
    // MSVC debug heap with leak checking and heap validation for this run.
    if (std::getenv("VIER_DEBUG_HEAP")) {
        _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF | _CRTDBG_CHECK_ALWAYS_DF);
    }
#endif
    return harness::runAll();
}
