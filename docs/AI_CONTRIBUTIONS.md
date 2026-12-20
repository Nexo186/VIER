<!-- Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed -->

# AI Contributions Log

Chronological log of AI sessions touching this repository. The README's
"AI Disclosure" table is the summary; this file is the detail. Entries are
append-only: later models add their own entries and never edit prior ones.

## 2026-12-18 — Muse Ember 1.1 Free (provider: opencode), role: senior C++ engineer agent

**Task:** Build the complete VIER non-linear video editor from the project
specification (C++20, CMake, Qt 6, FFmpeg), working autonomously in phases.

**Environment decisions:**
- Workspace `D:\VIER` initially held only empty placeholder files
  (`CMakeLists.txt`, `main.cpp`, `Build.bat`, `Build.sh`, `.gitignore`).
- Neither Qt nor FFmpeg was installed; Git/CMake/Ninja/MinGW GCC were.
  Installed Qt 6.10 + FFmpeg 8.0.1 + Qt6 Multimedia into MSYS2 UCRT64 via
  pacman (background install while core code was written).
- Primary toolchain for verification: MSYS2 UCRT64 GCC 15.2 (full build),
  plus Clang 21 for a sanitizer compile check.

**Files changed (all of them; everything below was created this session):**
- Build: `CMakeLists.txt` (modular targets, temp-warning-free
  `-Wall -Wextra -Wpedantic`, optional Qt/FFmpeg auto-detection, sanitizer
  option, install + CPack), `CMakePresets.json`, `vcpkg.json`,
  `Build.bat`, `Build.sh`, `.gitignore`, `scripts/package-appimage.sh`.
- `core/`: time/JSON/logger headers+impls, keyframes with bezier easing,
  project model, timeline operations, undo commands, JSON serialization,
  subtitles.
- `media/`: Frame/AudioBuffer, WAV + PPM + PNG codecs, software decoder,
  FFmpeg decoder (HW-config attempt + software fallback), probe, frame
  cache, playback transport, thread pool, auto decoder, resolver.
- `render/`: compositor (transform/blend/mask/transitions/nested),
  effects registry + builtins, color pipeline, LUT, scopes, bitmap-font
  text/shapes.
- `audio/`: mixer, EQ/compressor/gate-NR/limiter, sync clock, recorder.
- `export/`: presets, AVI writer, FFmpeg encoder, export service + queue.
- `ui/`: Qt main window, timeline widget, OpenGL preview, media bin,
  inspector + curve editor, color panel, mixer panel, scopes, export/
  preferences/about dialogs, GUI entry point.
- `app/main_cli.cpp`: headless CLI (`new/probe/import/info/add-clip/
  render-frame/export/presets/subtitles/waveform/sample/version`).
- `tests/`: original in-repo harness (`harness.hpp`) + suites for core,
  timeline, serialization, media, render, audio, export, integration.
- Docs: `README.md`, this file, `docs/ARCHITECTURE.md`, `ASSETS.md`,
  `THIRD_PARTY.md`.

**Commits (all with `AI-Model: Muse Ember 1.1 Free` /
`AI-Assisted: yes` trailers):**
1. `feat: core/media/render/audio/export libraries, CLI, and test suite (phases 1-8 headless)`
2. `feat: Qt6 GUI - main window, timeline, GL preview, panels, dialogs (phases 1,4,9)`
3. `feat: PNG frame export, keyframed speed ramps, nested/stabilization tests`
4. `docs+packaging: README/AI disclosure, architecture, CPack ZIP with Qt deployment, AppImage script (phase 9)`

**Key decisions made (also in docs/ARCHITECTURE.md):**
- CPU software compositor as the always-available renderer; Qt preview
  uploads composited frames to a GL texture. GPU compositing deferred.
- Software fallback formats (WAV/PPM/PNG/uncompressed AVI) implemented
  first-class so the project builds/tests with no Qt/FFmpeg.
- Undo via per-sequence snapshot commands (simple, correct for all ops).
- Audio is master clock when the Qt sink runs; otherwise wall clock.
- Subtitle/timecode formats follow SRT/VTT/ASS standards; ASS export uses
  a regenerated default style.
- AUTOMOC requires headers in target sources (learned at link time);
  FFmpeg encoder packets must set `stream_index` explicitly and AAC
  requires fixed-size frames (both found via real encode failures and fixed).

**Verification performed:**
- Full Qt+FFmpeg build: clean, no warnings.
- Tests: 34 cases / 265 checks pass (full), 260 checks pass (headless
  no-Qt/no-FFmpeg build).
- Real FFmpeg encodes probed with ffprobe: H.264+AAC MP4, GIF,
  ProRes 422 + PCM MOV, MP3.
- GUI offscreen smoke launch (`QT_QPA_PLATFORM=offscreen`, `VIER_SMOKE=1`)
  with the sample project: exit 0.
- Sanitizers: CMake preset added; all TUs compile with Clang
  `-fsanitize=address,undefined`, but linking fails on this Windows/MSYS2
  toolchain (no ASan runtime for the MinGW target in MSYS2's compiler-rt;
  GCC `libasan` also absent). Sanitizer *run* not completed here.

**Known limitations introduced/accepted:** see README "Known limitations"
(CPU compositor performance unverified, GUI not interactively tested,
bitmap-font text, no NVENC selection, multicam/proxy GUI gaps, export
queue resolver TSan wart, curve-drag undo granularity).

**Human review status:** not yet reviewed (no human reviewer recorded).

## Phase-end AI disclosure confirmation — 2026-12-18 (follow-up)

At the user's request, the README "AI Disclosure" table and this log were
re-checked against the commit history at the end of the work:

- README "AI Disclosure" table: present, one row for this model
  (Muse Ember 1.1 Free, opencode, Phases 1–9, `not yet reviewed`), with
  all six required columns. Current.
- This log: one entry for this model/session covering task, files changed,
  decisions, verification, and known limitations. Current (commit list
  corrected to name commit 4's actual subject).
- Honest note: the disclosure files themselves were created in the final
  Phase 9 commit (`09905fc`) rather than being updated at every earlier
  phase boundary, because they did not exist until then; their contents
  cover Phases 1–9 retroactively. From this point on, each phase must
  update both files (row/entry as applicable) before its commit is made,
  and the phase report must explicitly confirm they are current.
- Commits verified: `62f1af5` (Phases 1–8 headless), `ca97176` (GUI —
  Phases 1/4/9), `4848be2` (PNG/speed-ramp/nested polish), `09905fc`
  (Phase 9 docs/packaging).

## 2026-12-18 — Muse Ember 1.1 Free (provider: opencode), GitHub publication

**Task:** Push the repository to GitHub as a public repo with a checklist
roadmap in the README.

**Files changed:** `README.md` (new "Roadmap" checklist section: completed
Phases 1–9 checked with verification status, v0.2+ items unchecked —
interactive GUI QA, Linux sanitizer CI, GPU compositor, benchmarks,
hardware encode, GUI gaps, cross-platform CI/releases, icon), this log
(this entry). No code changes.

**AI disclosure check (phase-end rule):** README AI Disclosure table
already contains this model's row (Phases 1–9, not yet reviewed) — no new
row needed for the same model continuing; this log entry records the
session. Both confirmed current before the commit.

**Decisions:** repo created public as `muhammodnader-design/VIER` per user
choice; branch `master` pushed as `main`.

**Verification:** docs-only change; no code rebuilt. Push verified by
`git ls-remote` / `gh repo view` after pushing.

**Human review status:** not yet reviewed.

## 2026-12-18 — SubQ Savant 1.4 Free (provider: opencode), role: senior C++ engineer agent

**Task:** Continue VIER with Phases 10–12 (GPU compositing/performance,
GUI completeness/QA, hardening/packaging) on Windows, following the
platform rules (Windows-only local development; Linux-only checks in CI).

**Files changed:** (filled in with the phase commits below) `CMakeLists.txt`,
`CMakePresets.json`, `media/` prefetch ring + proxy policy, `render/` GPU
compositor shaders + FreeType/HarfBuzz text, `ui/` multicam panel + proxy
toggle + GUI tests, `bench/` benchmark executable, `tests/` stress/fuzz/
recovery cases, `.github/workflows/ci.yml`, packaging/icon assets,
`README.md`, `docs/ARCHITECTURE.md`, `docs/PERFORMANCE.md`,
`docs/GUI_TEST_PLAN.md`, `THIRD_PARTY.md`, `ASSETS.md`, this log.

**Phase 10 (GPU compositing and performance):**
- `render/include/vier/render/gpu_compositor.hpp`,
  `render/src/gpu_compositor.cpp`, `render/src/gl_context.hpp`,
  `render/src/gl_context_win32.cpp`, `render/src/gl_context_egl.cpp`:
  offscreen OpenGL 4.5 core context (WGL on Windows, EGL on Linux, previous
  context saved/restored) and a GPU compositor with GLSL ports of clip
  transform, rect/ellipse/polygon masks with feather/invert, all 15 blend
  modes, cut/dissolve/wipe/slide/zoom/dip transitions, the color grade and
  the brightness-contrast/saturation/vignette/chroma-key effects. Effects
  without a GLSL port are applied on the CPU between GPU passes; CPU
  compositor remains the reference and automatic fallback.
- `media/include/vier/media/prefetch.hpp`, `media/src/prefetch.cpp`:
  bounded async decode ring on a worker pool filling the FrameCache, dedupe,
  generation-based cancellation; `AssetResolver` gained a `ProxyPolicy`
  (Off/On/Auto) that selects proxies automatically for heavy video sources
  during playback.
- `ui/`: `PreviewWorker` (preview render on a worker thread with its own GL
  context and a project snapshot per job, latest request wins), proxy toggle
  in the transport bar, GPU compositing toggle in the View menu.
- `bench/main.cpp`: `vier_bench` measuring CPU/GPU compositing, scrub
  latency, warm/cold decode and a 1080p export; `docs/PERFORMANCE.md`.
- `tests/test_render.cpp`: golden-image tests comparing GPU output against
  the CPU reference (max channel diff ≤ 4, mean ≤ 1.0); `tests/test_media.cpp`:
  prefetch-ring and proxy-policy tests.

**Verification (Phase 10):** full MSYS2 GCC 15.2 + Qt 6.10 + FFmpeg 8 build;
47 test cases / 1414 checks pass including GPU golden images on an NVIDIA
Quadro P1000 (OpenGL 4.5); `vier_bench` measured 31.7 fps GPU vs 2.6 fps
CPU at 1080p × 3 layers, scrub p95 34.4 ms; GUI offscreen smoke launch
exits 0.

**Phase 11 (GUI completeness and QA):**
- `ui/include/vier/ui/panels.hpp`, `ui/src/panels.cpp`: `MulticamWidget`
  (angle list + switch with undo, bin-asset assignment to an angle) and
  inspector object names for test automation.
- `ui/include/vier/ui/main_window.hpp`, `ui/src/main_window.cpp`: multicam
  dock, proxy toggle in the transport bar + force-proxy action, GPU
  compositing action, `PreviewWorker` wiring.
- `ui/include/vier/ui/preview_worker.hpp`, `ui/src/preview_worker.cpp`:
  off-thread preview rendering (own GL context, project snapshot per job).
- `render/include/vier/render/text.hpp`, `render/src/text.cpp`,
  `render/src/text_freetype.cpp`: FreeType rasterization + HarfBuzz shaping
  (Arabic/RTL), exposed as `shapeText`/`drawShapedText`; the bitmap font is
  the fallback. `CMakeLists.txt` detects FreeType/HarfBuzz.
- `tests/test_gui.cpp` (Qt Test widget suite) and `docs/GUI_TEST_PLAN.md`.

**Verification (Phase 11):** 4 Qt widget cases pass offscreen (bin search,
inspector edits, multicam switch/undo/assign, main-window controls); shaped
text test passes with `freetype+harfbuzz` using Segoe UI (Arabic lam-alef
shaping and centered RTL run); GUI smoke launch exits 0. Interactive GUI
cases are documented as not run in `docs/GUI_TEST_PLAN.md`.

**Phase 12 (hardening and packaging):**
- `CMakeLists.txt`: `VIER_UBSAN`/`VIER_TSAN`, MSVC `/fsanitize=address`,
  libFuzzer option, Windows RC icon, NSIS settings, runtime deployment.
- `CMakePresets.json`: `windows-msvc`, `windows-msvc-asan`,
  `windows-clang-cl`, `linux-ubsan`, `linux-tsan`.
- `tests/test_stress.cpp` (frame cache/prefetch/thread-pool stress with
  randomized delays), `tests/test_serialization.cpp` (crash recovery and a
  600-input project-loader mutation harness), `tests/test_main.cpp`
  (`VIER_DEBUG_HEAP=1` MSVC debug heap), `fuzz/fuzz_project_loader.cpp`.
- `.github/workflows/ci.yml`: Windows MSVC + MSVC ASan, Linux GCC/Clang,
  Linux ASan/UBSan/TSan with sanitizer-log artifacts.
- `packaging/vier.rc.in`, `scripts/deploy-runtime.cmake`,
  `scripts/make-icon.py`, `assets/vier-icon.png`, `assets/vier.ico`;
  removed `scripts/package-appimage.sh`.
- `ui/src/main_window.cpp`: export factory now gives the worker its own
  resolver instead of rebinding the UI's shared one (TSan wart fixed).

**Verification (Phase 12):** full build 47 cases / 1414 checks pass;
headless 47 / 1398; Qt widget suite 6 passed (4 cases). CPack produced a
28 MB ZIP and a 66 MB NSIS installer; the NSIS installer was silently
installed into a temp directory and the installed GUI launched with a
Windows-only PATH (exit 0), and `vier.exe version` works from the install.
ASan/UBSan/TSan were **not run locally**: MSVC is not installed and the
MSYS2 UCRT64 toolchain ships no ASan runtime. Application Verifier is not
available. The CI workflow is written but was not executed in this session.

**Commits:** see the phase commits below (every commit carries
`AI-Model: SubQ Savant 1.4 Free` / `AI-Assisted: yes` trailers).

**Human review status:** not yet reviewed.
