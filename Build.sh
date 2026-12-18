#!/usr/bin/env bash
# Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
# VIER Linux/macOS build. Requires CMake 3.24+ and Ninja; Qt6/FFmpeg optional
# (auto-detected). See README for dependency install commands.
set -euo pipefail
cd "$(dirname "$0")"
BUILD_DIR="${BUILD_DIR:-build/linux-release}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
cmake --build "$BUILD_DIR" -j"$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
ctest --test-dir "$BUILD_DIR" --output-on-failure
