<!-- Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed -->

# Third-party components

VIER itself has no license file yet. The components below are linked or
used at build/run time; each remains under its own license. AI-written code
in this repository was written from the public APIs/documentation of these
libraries and does not copy code from them.

| Component | Used for | License (summary) | Notes |
|---|---|---|---|
| Qt 6 (QtWidgets, QtOpenGLWidgets, QtMultimedia) | GUI, GL preview, audio devices | LGPL-3.0-or-later / GPL-3.0 (dual licensing; LGPL terms chosen for this application) | Linked dynamically on all supported platforms. |
| FFmpeg (libavformat, libavcodec, libavutil, libswscale, libswresample) | Decode/encode/mux when found at build time | LGPL-2.1-or-later for the core libraries; some optional components (e.g. libx264 for H.264 encoding, libmp3lame) are GPL and must be handled accordingly by distributions | VIER links system FFmpeg dynamically and does not vendor it. Builds that enable GPL components must comply with the GPL for the combined work. The software fallback pipeline needs no FFmpeg. |
| MSYS2 UCRT64 packages (Qt/FFmpeg/CMake/Ninja toolchains on Windows) | Development/packaging environment only | Per-package licenses | Not redistributed by this repository; used to build the binaries. Packages produced by the install step do bundle the runtime DLLs they link against. |
| FreeType 2 | Glyph rasterization for shaped text (optional, auto-detected) | FreeType License (BSD-style) or GPL-2.0 (dual) | Linked dynamically when found; bitmap-font fallback without it. |
| HarfBuzz | Complex-script shaping (Arabic/RTL etc.; optional, auto-detected) | Old MIT style license | Linked dynamically when found. |
| NSIS | Windows installer generation (build/packaging only) | zlib/libpng license | Invoked by CPack when `makensis` is available; not linked into VIER. |
| Pillow (Python) | `scripts/make-icon.py` icon generation (development only) | MIT-CMU | Not shipped; only the generated PNG/ICO are committed. |
| Mesa 3D (llvmpipe) | Optional local OpenGL driver for headless GPU tests | MIT | Not redistributed; used only when present in the developer's PATH. |
| CMake (build system), Ninja (generator) | Build only | BSD-3-Clause / MIT-style | Not linked into VIER. |
| vcpkg manifest (`vcpkg.json`) | Optional dependency provisioning | Microsoft vcpkg license | Lists `qtbase` and `ffmpeg` ports; nothing vendored. |

Test framework: the test harness in `tests/harness.hpp` is original code
written for this project (no Catch2/GoogleTest dependency despite the
spec allowing them), so there is no test-framework license to track.

When adding dependencies, add a row here with the component, purpose,
license, and linking model. Do not vendor code whose license is
incompatible with the rest of the project.
