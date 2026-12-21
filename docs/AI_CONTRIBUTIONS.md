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

## 2026-12-21 — DeepSeek V4.1 Flash 1214 Free (provider: opencode), role: senior C++ engineer agent

**Task:** Implement Phase 13 of VIER on Windows (13A CI fixes, 13B GPU
compositing in export, 13C hardware encoder selection, 13D multithreaded
export pipeline, 13E GUI fixes/preferences + installer). Local development
Windows-only; Linux/sanitizer checks in GitHub Actions.

**Files changed:** `.github/workflows/ci.yml`, `CMakeLists.txt`,
`bench/main.cpp`, `docs/PERFORMANCE.md`, `docs/GUI_TEST_PLAN.md`,
`export/include/vier/export/exporter.hpp`, `export/src/exporter.cpp`,
`export/src/presets.cpp`, `export/src/ffmpeg_encoder.cpp`,
`export/include/vier/export/hardware_encoders.hpp` (new),
`export/src/hardware_encoders.cpp` (new), `export/src/render_backend.hpp`
(new), `export/src/render_backend.cpp` (new),
`render/include/vier/render/gpu_compositor.hpp`,
`render/src/gl_context.hpp`, `render/src/gpu_compositor.cpp`,
`tests/harness.hpp`, `tests/test_gui.cpp`, `tests/test_export_pipeline.cpp`
(new), `ui/include/vier/ui/dialogs.hpp`, `ui/src/dialogs.cpp`,
`ui/src/main_window.cpp`, `README.md`, this log.

**13A — CI fixes:**
- MSVC fixes: `_CRT_SECURE_NO_WARNINGS` / `/utf-8` / parameter shadowing
  (`e76c748`), a portable GL header shim for MSVC without
  `<GL/glext.h>` (`ba746c6`), WGL extension tokens gated on
  `__has_include` (`86f2433`), and removal of a shadowing local in
  `avi_writer.cpp` (MSVC C4458, `346e8bd`).
- `.github/workflows/ci.yml`: the Linux ASan/UBSan/TSan jobs now install
  FFmpeg dev packages and configure `-DVIER_USE_FFMPEG=ON`, so the
  export-pipeline tests run under sanitizers; `windows-msvc`,
  `windows-msvc-asan` and `linux-clang` keep FFmpeg off for the
  no-FFmpeg path. `vier_all` ctest timeout raised 120 s -> 600 s for
  sanitizer runs (existing integration test encodes a 1080p MP4).

**13B — GPU compositing in export:**
- `render/src/gpu_compositor.cpp` / `gpu_compositor.hpp`: persistent
  texture/FBO pool (`ensurePool`), 3-slot PBO ring (`glMapBufferRange` /
  `glUnmapBuffer` added to the loader), pipelined API
  (`beginPipelined` / `submitLayersPipelined` / `submitPipelined` /
  `collectPipelined` / `pendingPipelined` / `endPipelined`) preserving
  FIFO order including CPU-fallback frames, and an output-FBO hazard fix
  (blend the final composite into `outTex[slot]` before starting the
  readback from `outFbo[slot]`).
- `export/src/render_backend.{hpp,cpp}`: `ExportRenderer` wrapping
  `GpuCompositor` with CPU fallback, logging the backend
  (`gpu (<renderer>, <version>)`, `cpu (forced by export options)`,
  `cpu (forced by project preference export_force_cpu)`,
  `cpu (GPU compositor unavailable: ...)`). Wired into `ExportService`
  and `exportWithFfmpeg`; `ExportJob::forceCpuCompositor` and the
  `export_force_cpu` project preference select the CPU path.
- Golden test compares a full export with GPU compositing against the CPU
  compositor across blend/mask/transform/effects/title/transition/subtitle
  (skips cleanly without an OpenGL 4.5 context).

**13C — Hardware encoder selection:**
- `export/include/vier/export/hardware_encoders.hpp`,
  `export/src/hardware_encoders.cpp`: lazy per-encoder cache for nine
  FFmpeg encoders (H.264/HEVC/AV1 x NVENC/QSV/AMF); probe opens the
  encoder and encodes test frames. `planVideoEncoder(codec, userChoice)`
  maps non-hardware codecs to software encoders, supports `auto`,
  `software`, and explicit names, prefers NVENC -> QSV -> AMF, keeps the
  remaining hardware encoders as lazy fallback candidates, and returns a
  warning when a requested encoder is unavailable or for another codec.
  Test seams: injected probe failure, injected mid-job failure, cache
  reset.
- `export/src/ffmpeg_encoder.cpp`: opens the selected encoder, applies
  rate control (`auto` -> VBR for hardware, CQ for software; explicit
  `vbr`/`cbr`/`cq`, bitrate and quality overrides), retries the next
  candidate on a mid-job failure with a warning, and prefers
  `AV_PIX_FMT_RGBA` for NVENC/AMF so RGBA frames bypass CPU swscale.
- `export/src/presets.cpp`: added `youtube_1080p_hevc` and
  `youtube_1080p_av1` presets.
- GUI: Export dialog lists probed encoders (available `name (VENDOR)` or
  "none (software encoding will be used)"), offers Auto / Software only /
  matching hardware encoders for the selected preset's codec, plus rate
  control, bitrate and quality overrides; the list refreshes on preset
  change and preserves a still-valid selection.

**13D — Multithreaded export pipeline:**
- `export/src/ffmpeg_encoder.cpp`: render thread (pipelined
  `ExportRenderer`, up to 3 pending frames) -> bounded render queue ->
  video encode thread (own `SwsContext`) -> bounded packet queue (24) ->
  mux thread (`av_interleaved_write_frame`), plus a parallel audio
  mix+encode thread (`Mixer::renderRange` in its own thread, own
  `SwrContext`, queue 64). Bounded queues poll pause/cancel/abort every
  5 ms. Partial output is removed on cancel/failure; retries share one
  `ExportRenderer`. Thread joins are guarded by `joinable()` (fixes
  `std::terminate` for audio-only jobs).
- `export/include/vier/export/exporter.hpp`,
  `export/src/exporter.cpp`: `ExportControl::resetErrorForRetry()` so a
  failed hardware encoder does not abort the next candidate;
  `ExportQueue::shutdown()` cancels paused running jobs before joining.
- `bench/main.cpp`: `--export-seconds`, `--encoder`, `--rate-control`,
  `--force-cpu`; markdown metric table with elapsed, frames, export fps,
  real-time speed, encoder, compositor, duration, CPU usage, peak working
  set and NVML GPU utilization.

**13E — GUI:**
- `ui/include/vier/ui/dialogs.hpp`, `ui/src/dialogs.cpp`: Export dialog
  options with object names and accessors, `buildJob()` packing encoder,
  rate control, bitrate, quality and force-CPU; Export button now calls
  `accept()` and emits `exportRequested` (previously the dialog never
  proceeded in `startExport`). Preferences gains "Use CPU compositor for
  exports (disable GPU)" writing `export_force_cpu`.
- `ui/src/main_window.cpp`: `startExport()` uses `dlg.buildJob()`, applies
  the explicit in/out range (or 0..sequence duration), and seeds the
  preset dialog from `export_force_cpu`.
- Manual bug-fix walkthrough of `docs/GUI_TEST_PLAN.md`: **not run** (no
  interactive desktop session); awaiting user-reported failures. The new
  controls are covered by QTest widget tests.

**Tests (local, Windows MSYS2 UCRT64 GCC 15.2, Qt 6.10, FFmpeg 8, Release):**
- `vier_tests`: **63 passed, 0 failed, 0 skipped, 1699 checks** (includes
  16 new cases in `tests/test_export_pipeline.cpp`: CPU pipelined order /
  force-CPU, GPU-vs-CPU golden export, full 9-encoder probe structure,
  lazy plan/software/auto selection, unavailable/cross-codec/bogus
  warnings, probe failure injection + recovery, small software export
  incl. project `export_force_cpu` path, mid-job software failure partial
  removal, mid-job hardware failure fallback `h264_nvenc -> h264_qsv`,
  rate control cq/cbr/vbr, cancel partial removal, pause/resume, injected
  delay + randomized cancel stress, queue cancel/shutdown of a paused job).
  Hardware-specific cases would report `skipped (reason)` without a
  device; on this machine they ran.
- `vier_gui_tests` (Qt Test, offscreen): 6 passed (4 existing + new
  `exportDialogPacksOptions`, `preferencesExportForceCpu`).
- Encoder availability on this machine: **4 of 9** available —
  `h264_nvenc`, `hevc_nvenc`, `h264_qsv`, `hevc_qsv`; unavailable:
  `av1_nvenc`, `av1_qsv`, `h264_amf`, `hevc_amf`, `av1_amf`.
  AMF and AV1 hardware encoders: **not run** (no device/driver here).
- Full probe of all 9 encoders takes ~2.3 s (GUI, once per process); lazy
  auto probe for H.264 selects `h264_nvenc` in 167 ms.
- Performance (`vier_bench`, 1920x1080 30 fps, 3 layers, `youtube_1080p`,
  Quadro P1000, 12 logical cores):
  - Before Phase 13: 12.06 s per 1 s of video (CPU compositor + libx264).
  - 10 s export, auto encoder + GPU compositor: **7.359 s, 300 frames,
    40.77 fps, 1.36x real time**, `h264_nvenc`, 2.20 cores, 351.8 MB peak
    working set, 37.6% GPU util (68 samples). Earlier repeat: 6.610 s,
    45.38 fps, 1.51x real time. Target (1080p30 with 3 layers) met.
  - 1 s export: 0.838 s, 30 frames, 35.78 fps, 1.19x real time.
  - 5 s export with `--encoder software` (libx264 + GPU compositor):
    3.968 s, 37.81 fps, 1.26x real time, 4.56 cores, 758.8 MB peak.
  - 1 s export with `--force-cpu`: 13.408 s, 30 frames, 2.24 fps, 0.07x
    real time (CPU compositor is the bottleneck).
  - Compositor-only: CPU 414.67 ms/frame (2.4 fps), GPU 22.49 ms/frame
    (44.5 fps); scrub p95 23.75 ms GPU vs 427.08 ms CPU.
- Clang 21 `-Wshadow` full build (FFmpeg on, headless, Release): builds
  with no new warnings (only pre-existing `text_freetype.cpp` unused
  function unnoticed by the normal build; the earlier `probeOneCached`
  non-FFmpeg compile error was fixed); its test binary passes 63 cases /
  1682 checks.
- Additional build matrix checks on this machine: headless MSYS2 GCC
  Debug with FFmpeg on: 63 passed / 1699 checks; headless MSYS2 GCC
  Release with FFmpeg off: 49 passed, 0 failed, 14 skipped (FFmpeg
  pipeline cases, reason "FFmpeg support not compiled in"), 1479 checks.
- Installer rebuild (2026-12-21): `cpack -G ZIP` produced
  `vier-0.1.0-Windows-AMD64.zip` (89,646,074 bytes) and `cpack -G NSIS`
  produced `vier-0.1.0-Windows-AMD64.exe` (66,082,667 bytes), both in
  `build/win-full/`; staged `vier.exe`/`vier_gui.exe` hashes match the
  fresh build. Release packages ship only `platforms/qwindows.dll`; the
  offscreen platform plugin is opt-in for smoke/test packaging via the
  CMake option `VIER_PACKAGE_OFFSCREEN_PLUGIN=ON` (default `OFF`, passes
  `--include-plugins qoffscreen` to `windeployqt`) and is not part of the
  release installer/ZIP. Verified:
  - Release NSIS silent install to a temp dir: `bin/platforms` contains
    only `qwindows.dll`; `vier.exe version` printed `VIER 0.1.0` (exit 0)
    with a Windows-only PATH; installed `vier_gui.exe` with `VIER_SMOKE=1`
    on the default `windows` platform exited 0.
  - Smoke package built in a separate build tree with
    `VIER_PACKAGE_OFFSCREEN_PLUGIN=ON` (ZIP + NSIS): `bin/platforms`
    contains `qoffscreen.dll` and `qwindows.dll`; silent install had
    `vier.exe version` = `VIER 0.1.0` and installed `vier_gui.exe` with
    `VIER_SMOKE=1` + `QT_QPA_PLATFORM=offscreen` exited 0.
  - An earlier smoke attempt on a package without `qoffscreen.dll` using
    `QT_QPA_PLATFORM=offscreen` produced the Qt dialog "no Qt platform
    plugin could be initialized ... available platform plugins are:
    windows"; that is why the opt-in smoke-package option exists.
  Clean-VM test still **not run**.

**Installer note:** the ZIP grew from the earlier 28 MB entry because it
now includes the deployed Qt runtime and full FFmpeg DLL set (141 entries).

**MSVC CI fix (follow-up):** CI run `50863168347` for `6e8798b` passed all
5 Linux jobs (including the FFmpeg-enabled ASan+UBSan, UBSan and TSan
jobs) and failed both Windows MSVC jobs on `C4458` warnings-as-errors in
`render/src/gpu_compositor.cpp`: parameters `outTex`, `outFbo` in
`renderLayersToFbo` and `srcTex`, `outTex` in `runBlend` shadowed class
members. Fixed by renaming them to `resultTex`/`resultFbo` and
`srcLayerTex`/`targetTex`; rebuilt locally (MSYS2 GCC: 63 passed; Clang
`-Wshadow` headless build clean) and repackaged.

**CI:** run `50860049220` (commit `346e8bd`) — all 7 jobs succeeded
(Windows MSVC, Windows MSVC ASan, Linux GCC Qt+FFmpeg, Linux Clang,
Linux ASan+UBSan, Linux UBSan, Linux TSan). That run still had FFmpeg off
in the sanitizer jobs. Run `50863168347` (`6e8798b`) enabled FFmpeg in
the sanitizer jobs: the 5 Linux jobs succeeded (Linux GCC, Linux Clang,
ASan+UBSan, UBSan, TSan), while both Windows MSVC jobs failed on the
`C4458` shadowing warnings in `gpu_compositor.cpp`. Run `50874520505`
(`721febd`, after the C4458 rename) had the 5 Linux jobs succeed again
and both Windows MSVC jobs fail on `C4100` unreferenced parameter
`codec` in the non-FFmpeg branch of `planVideoEncoder`
(`hardware_encoders.cpp`), fixed in `6821825` (plus guard of unused
FFmpeg-only helpers in that file and `test_export_pipeline.cpp`).
**Run `50875734203` (commit `6821825`) — all 7 jobs succeeded:**
- Windows MSVC (headless): success (1m19s)
- Windows MSVC ASan (headless): success (1m22s)
- Linux GCC (Qt + FFmpeg): success (1m47s)
- Linux Clang (headless): success (59s)
- Linux ASan+UBSan (Qt + FFmpeg headless): success (2m31s)
- Linux UBSan (Qt + FFmpeg headless): success (2m20s)
- Linux TSan (Qt + FFmpeg headless): success (3m00s)

**Not run / not verified:**
- MSVC and sanitizer builds locally (MSVC not installed; MSYS2 has no
  sanitizer runtime) — run in GitHub Actions instead.
- AMF (`h264_amf`, `hevc_amf`, `av1_amf`) and AV1 hardware (`av1_nvenc`,
  `av1_qsv`) — no device/driver on this machine.
- `hevc_nvenc`/`hevc_qsv` end-to-end HEVC export — probe passed, but the
  benchmark/tests only exported H.264 with hardware encoders (not run).
- Clean-VM installer test — no clean Windows VM available; manual
  checklist added to `docs/GUI_TEST_PLAN.md`.
- Interactive desktop GUI walkthrough (13E bug fixes) — no interactive
  desktop session; pending user-reported failures.

**Commits:** see the Phase 13 commits on `main` (every commit carries
`AI-Model: DeepSeek V4.1 Flash 1214 Free` / `AI-Assisted: yes` trailers).

**Human review status:** not yet reviewed.