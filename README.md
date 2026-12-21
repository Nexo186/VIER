<!-- Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed -->

# VIER

A non-linear video editor written in **C++20**, built with **CMake**, using
**Qt 6 Widgets** for the GUI and **FFmpeg** (`libavformat` / `libavcodec` /
`libswscale` / `libswresample`) when available for decode/encode, with a
dependency-free software fallback pipeline (WAV / PPM / PNG / uncompressed
AVI) so the core libraries and CLI build and test anywhere.

Targets: **Windows, Linux, macOS** (Linux-first layout; developed and
verified here on Windows/MSYS2 UCRT64 with GCC 15 + Clang 21, Qt 6.10,
FFmpeg 8).

## Quick start

```sh
# Linux (Debian/Ubuntu): qt6-base-dev libavcodec-dev libavformat-dev libswscale-dev libswresample-dev ninja-build
# Windows (MSYS2 UCRT64): pacman -S mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-multimedia mingw-w64-ucrt-x86_64-ffmpeg ninja
./Build.sh            # or Build.bat on Windows
build/linux-release/vier_tests   # 63 tests (GPU/FFmpeg/HW cases skip with a reason when unavailable)
build/linux-release/vier sample ./demo
build/linux-release/vier export demo/sample.vier.json demo/movie.mp4 --preset youtube_1080p
build/linux-release/vier_bench   # CPU/GPU compositing, scrub and export benchmark
build/linux-release/vier_gui     # Qt GUI (only built when Qt6 is found)
```

CMake presets: `linux-debug`, `linux-release`, `windows-mingw-ucrt`,
`sanitizers`, `headless` (no Qt/FFmpeg needed). Optional dependencies are
auto-detected: without Qt you get the `vier` CLI only; without FFmpeg the
software WAV/PPM/PNG/AVI pipeline is used and compressed presets
(mp4/mov/webm/gif/mp3) fail with an explicit "install FFmpeg and rebuild"
message. A `vcpkg.json` manifest (qtbase, ffmpeg) is included for
vcpkg-based builds.

## What is implemented

- **Project/media**: New/open/save/autosave/crash recovery (atomic writes +
  `.autosave.json` prompts), media bin with folders/search/thumbnails,
  import of video/audio/images/image sequences/subtitles, proxy generation.
- **Timeline**: unlimited V/A/subtitle tracks; drag, trim, ripple, roll,
  slip, slide; razor/split; snapping; markers; in/out; zoom; multi-select;
  copy/paste/duplicate; ripple delete; lock/mute/solo/hide; nested
  sequences (depth-guarded); multicam angle switching; constant + keyframed
  speed ramps, reverse, freeze frame; unlimited undo/redo (snapshot commands).
- **Preview/playback**: J/K/L shuttle, frame stepping, loop, scrubbing,
  adaptive preview scale, safe margins, scopes (waveform/vectorscope/
  histogram rendered by the same code the tests exercise). Preview frames
  render on a worker thread (`PreviewWorker`) with an async decode prefetch
  ring, so the UI thread never blocks on decode or compositing; the GPU
  compositor (OpenGL 4.5) is used when available and the CPU compositor is
  the reference/fallback. Audio is the master clock when the Qt audio sink
  is active; otherwise a wall clock.
- **Effects/compositing**: transform (position/scale/rotation/anchor/crop),
  opacity, 15 blend modes, masks (rect/ellipse/polygon, feathered,
  inverted, keyframeable), chroma key, stabilization offsets + smoothing,
  blur/sharpen/glow, denoise, vignette, LUT (`.cube`, trilinear), effect
  registry/plugin API (`registerEffect`). The OpenGL 4.5 path ports
  transform, masks, all blend modes, transitions, the color grade and the
  chroma-key/brightness-contrast/saturation/vignette effects to GLSL; the
  CPU compositor stays the reference implementation.
- **Keyframes**: linear/hold/smoothstep/ease/bezier on clip, effect, mask
  and track parameters, with a curve editor widget in the inspector.
- **Transitions**: cut, dissolve, wipe (featherable), slide/push, zoom, dip.
- **Color**: exposure/brightness/contrast/saturation/hue, temperature/tint,
  lift/gamma/gain wheels, per-channel + luma curves, HSL selective,
  Rec.709 luma coefficients (Rec.2020 constants provided).
- **Text/graphics**: titles with fade/slide/zoom/typewriter presets, lower
  thirds, shapes (rect/ellipse/rounded/line), subtitles burned from
  SRT/VTT/ASS tracks; SRT↔VTT↔ASS conversion in core + CLI. Text is rendered
  with FreeType glyph rasterization and HarfBuzz shaping when those
  libraries are found (Arabic/RTL and other complex scripts shape
  correctly; font auto-detected or `VIER_FONT_PATH`), with the built-in
  bitmap font as fallback.
- **Audio**: per-clip/track gain/pan, keyframed volume, 3-band EQ
  (biquads), compressor, gate-based noise reduction, soft limiter, fades/
  crossfades (overlapping clips), waveform display, per-track + master
  meters, voice-over recording into WAV (Qt Multimedia input in the GUI;
  injectable source in tests).
- **Export**: presets (YouTube 1080p/4K, YouTube 1080p HEVC/AV1, vertical
  9:16, square, ProRes 422, DNxHR HQ, WebM VP9, GIF, raw AVI, WAV, MP3, PPM
  frame sequence), custom range, single-frame PNG/PPM export, threaded
  render queue with progress, cooperative pause/cancel. Export uses the GPU
  compositor with CPU fallback (also forceable per job or via the
  `export_force_cpu` project preference), a 4-stage render/video-encode/
  audio-mix/mux thread pipeline, hardware encoder detection (NVENC/QSV/AMF
  probed by actually opening and encoding test frames) with automatic
  selection, explicit encoder choice, VBR/CBR/CQ rate control, quality and
  bitrate overrides, and mid-job encoder fallback to the next candidate.
  Software fallback formats (WAV/AVI/PPM/PNG) need no FFmpeg.
- **Productivity**: customizable shortcuts (Preferences dialog, stored in
  the project file), workspace layouts (QSettings), preferences (snap,
  preview scale, cache size), localization-ready UI strings (`tr()`),
  documented effect-plugin API.

## Layout

`core/` project/timeline/undo/serialization/subtitles ·
`media/` decode/probe/cache/playback · `render/` compositor/effects/color/
scopes/text · `audio/` mixer/effects/clock/recorder · `export/` presets/
encoders/queue · `ui/` Qt widgets (no business logic) · `app/` headless CLI ·
`tests/` in-repo test harness + 63 test cases (1699 checks in the full build;
FFmpeg/hardware-specific cases report `skipped (reason)` when unavailable).

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for module contracts and
the documented standard-behavior decisions.

## Verification status (what was actually run)

- Full build (Qt 6.10 + FFmpeg 8.0, GCC 15, `-Wall -Wextra -Wpedantic`, no
  warnings): `vier` CLI, `vier_gui`, `vier_tests` all link.
- `vier_tests`: **63 passed, 0 failed, 0 skipped, 1699 checks** (full Qt+FFmpeg+GL build) — core math/JSON/
  keyframes, every timeline operation, serialization round-trip + v0
  migration, media probe/decode/cache/playback/subtitles, render
  blend/transform/effects/color/LUT/scopes/text/nested sequences,
  audio EQ/compressor/NR/mixer/keyframed gain/clock/recorder, export
  WAV/AVI/frames/PNG + background queue, and an end-to-end
  import→edit→undo→render→mix→serialize→export integration test.
- Phase 13 tests (in the 63 above): export renderer CPU/pipelined ordering
  and force-CPU preference; GPU-vs-CPU golden export across the compositor
  branch set (blend/mask/transform/effects/title/transition/subtitle); full
  9-encoder hardware probe (available on this machine: `h264_nvenc`,
  `hevc_nvenc`, `h264_qsv`, `hevc_qsv`; unavailable here: `av1_nvenc`, all
  AMF encoders, all AV1 hardware); lazy auto-selection, explicit choice,
  warning on unavailable choice, injected probe failure with fallback and
  recovery, software small-preset export, rate-control variants, injected
  mid-job encoder failure with fallback to the next candidate, cancel/pause
  and randomized delay/cancel stress, queue cancel/shutdown of a paused job.
  Hardware tests are recorded as `skipped (no device)` on machines without a
  matching encoder (CI runners have no GPU; `av1_nvenc`/AMF/AV1 hardware are
  not present on this dev machine either and were not run).
- Phase 13 export performance (`vier_bench`, 1920x1080 30 fps, 3 layers,
  `youtube_1080p`, Quadro P1000): 10 s export in 7.359 s = 40.77 fps /
  1.36x real time with GPU compositing + `h264_nvenc` (earlier repeat
  45.38 fps / 1.51x), vs 12.06 s per 1 s before Phase 13; 1 s export
  0.838 s (35.78 fps); `--encoder software` (libx264) 37.81 fps; forced CPU
  compositor 13.408 s for 1 s (2.24 fps). Full table in
  [docs/PERFORMANCE.md](docs/PERFORMANCE.md).
- FFmpeg exports verified with `ffprobe` on this machine: H.264+AAC MP4
  (YouTube preset), GIF, ProRes 422 + PCM MOV, MP3 audio-only.
- Headless configuration (Qt off, FFmpeg off) builds and passes 49 cases
  with 14 FFmpeg-dependent cases skipped (1479 checks); headless with
  FFmpeg on passes all 63 cases (1682 checks; 1699 in the GUI build), and
  the AVI/WAV software exports work there.
- GUI: launched offscreen (`QT_QPA_PLATFORM=offscreen`, `VIER_SMOKE=1`)
  with the sample project — starts, opens the project, exits 0. It was
  **not** visually inspected or interactively exercised in a desktop
  session during this session. `vier_gui_tests` (Qt Test, offscreen): 6
  widget cases pass - media-bin search filter, inspector opacity/blend
  edits, multicam angle switch + undo + angle assignment, the
  main-window proxy/GPU/multicam controls, the Export dialog options
  (encoder/rate-control/bitrate/quality/force-CPU packed into `ExportJob`,
  per-codec hardware list recomputed on preset change, Export button emits
  and accepts) and the Preferences CPU-compositor checkbox wired to
  `export_force_cpu`. See
  [docs/GUI_TEST_PLAN.md](docs/GUI_TEST_PLAN.md).
- Packaging: `cpack -G ZIP` and `cpack -G NSIS` produce
  `vier-0.1.0-Windows-AMD64.zip` (89.7 MB) and `.exe` (66.1 MB) on this
  machine (rebuilt 2026-12-21; the ZIP includes the full Qt runtime plus
  FFmpeg/HarfBuzz/FreeType/MinGW DLLs), with the Qt runtime deployed by
  `windeployqt`, extra runtime DLLs collected by
  `scripts/deploy-runtime.cmake`, and the designed icon. **Release vs
  smoke packaging split:** release packages ship only the desktop Qt
  platform plugin (`qwindows.dll`). Packaging runs that need the headless
  `offscreen` platform (smoke tests) opt in with
  `-DVIER_PACKAGE_OFFSCREEN_PLUGIN=ON`, which passes
  `--include-plugins qoffscreen` to `windeployqt` and adds `qoffscreen.dll`
  to a separate smoke/test package; this option defaults to `OFF` and is
  not enabled for the release installer/ZIP. Verified on this machine: the
  release NSIS installer silently installed into a temp directory had only
  `qwindows.dll` in `bin/platforms`, `vier.exe version` printed `VIER 0.1.0`
  and `vier_gui.exe` with `VIER_SMOKE=1` exited 0 under a Windows-only
  PATH; a smoke package built with the option `ON` shipped both plugins
  and its installed `vier_gui.exe` exited 0 with `QT_QPA_PLATFORM=offscreen`.
  It was not tried on a second, physically clean machine (clean-VM test:
  not run; checklist in `docs/GUI_TEST_PLAN.md`).
- Measured export speed (dev machine, Release): before Phase 13 a 1 s
  1080p H.264+AAC export took ~12.06 s (CPU compositor bottleneck); after
  Phase 13 (GPU compositor + hardware encoder + thread pipeline) 1 s takes
  0.838 s and a 10 s export averages 7.359 s (40.77 fps, 1.36x real time).
  See `docs/PERFORMANCE.md`.
- Sanitizers: the `sanitizers` preset compiles all translation units with
  Clang `-fsanitize=address,undefined`, but the link step cannot complete
  on this Windows/MSYS2 toolchain (no `libclang_rt.asan` for the MinGW
  target ships in MSYS2's compiler-rt; GCC's `libasan` is likewise absent).
  MSVC presets (`windows-msvc`, `windows-msvc-asan`) and UBSan/TSan presets
  exist; MSVC is not installed on this machine, so MSVC and sanitizer runs
  happen only in the GitHub Actions CI workflow. **Not run locally.**
- CI: GitHub Actions run `50875734203` on commit `6821825` passed all 7
  jobs — Windows MSVC, Windows MSVC ASan, Linux GCC (Qt + FFmpeg), Linux
  Clang (no FFmpeg), Linux ASan+UBSan (Qt + FFmpeg), Linux UBSan (Qt +
  FFmpeg), Linux TSan (Qt + FFmpeg).
- Hardening (local): three randomized threading stress tests (frame cache,
  prefetch ring with random clears, thread pool), a 600-input mutation
  harness for the project loader, and a crash-recovery test pass as part
  of the 63-case suite. Application Verifier is not available here;
  `VIER_DEBUG_HEAP=1` enables the MSVC debug heap with leak checking when
  built with MSVC.
- GPU compositor: golden-image tests against the CPU reference pass on this
  machine (NVIDIA Quadro P1000, OpenGL 4.5) within the documented tolerance
  (max channel diff ≤ 4): transform 1, mask 1, all 15 blend modes 0,
  color grade 1, ported effects ≤ 1, transitions ≤ 1 (zoom at a
  non-degenerate progress), full project render 1. The GL path skips
  cleanly on machines without an OpenGL 4.5 context.
- `vier_bench` (1920×1080, 3 layers, Quadro P1000): GPU 22.5 ms/frame
  (44.5 fps), CPU 415 ms/frame (2.4 fps); scrub p95 23.8 ms GPU vs 428 ms
  CPU; export 10 s in 7.359 s (40.77 fps, 1.36x real time) with GPU
  compositing + `h264_nvenc`, 1 s in 0.838 s; forced CPU compositor 13.4 s
  per 1 s. Full table in [docs/PERFORMANCE.md](docs/PERFORMANCE.md).

## Known limitations

- **Performance is measured, not guaranteed**: see
  [docs/PERFORMANCE.md](docs/PERFORMANCE.md). The GPU compositor reaches
  44.5 fps at 1080p with 3 layers in the compositor-only benchmark and
  export reaches 40.77 fps / 1.36x real time with 3 layers (Quadro P1000);
  the CPU compositor reference is ~2.4 fps and limits export to ~2.2 fps
  (13.4 s per 1 s) when selected. Export hardware coverage on this machine
  is NVENC and QSV H.264/HEVC; AMF/AV1 hardware encoders and other GPUs
  were not available to test.
- GUI interaction paths (mouse drags on the timeline, dialogs, recording)
  are compile-verified and smoke-launched, but not manually tested in an
  interactive desktop session; treat GUI polish/bugfix iterations as needed.
- Software text renderer: FreeType + HarfBuzz are used when found at build
  time (shaped Latin/Arabic/RTL text); without them, or without a usable
  font, it falls back to the built-in 5×7 bitmap font (Latin uppercase
  glyphs; lowercase maps to uppercase).
- Without FFmpeg at build time, video is limited to the software formats
  (WAV/PPM/PNG/uncompressed AVI); compressed presets error out by design.
- FFmpeg hardware decode (D3D11VA/VAAPI/VideoToolbox/CUDA) is attempted via
  codec HW configs with software fallback. Hardware *encoding* selection
  (Phase 13C) probes nine FFmpeg encoders (H.264/HEVC/AV1 x NVENC/QSV/AMF)
  by opening and encoding test frames, prefers the first available per
  codec, supports explicit choices and mid-job fallback; on this machine
  `h264_nvenc`, `hevc_nvenc`, `h264_qsv`, `hevc_qsv` passed the probe
  (open + test-frame encode); end-to-end export was exercised with
  `h264_nvenc` (benchmark and pipeline tests), `h264_qsv` (mid-job fallback
  test) and `libx264` (software benchmark/tests), while `hevc_nvenc` and
  `hevc_qsv` were probe-only (HEVC export not run). `av1_nvenc` and all
  AMF/AV1 encoders are unavailable here and recorded as not run.
  Rate-control mapping (VBR/CBR/CQ) is tested with the software encoder;
  hardware rate-control variants on other drivers were not exhaustively
  validated.
- Proxy media is a downscaled still frame per asset (`generateProxy` writes
  a PPM thumbnail or resampled WAV), not a full-motion proxy; it is used
  automatically for heavy sources during playback (toggle in the transport
  bar, "Force Proxies" in the View menu).
- Speed ramps use trapezoidal integration (64 steps) and are ignored under
  reverse playback (documented simplification). Ripple operations affect
  the edited track (and, for `rippleShiftAllTracks`, optionally all tracks
  via API; the UI uses same-track ripple, matching common NLE behavior).
- The NSIS installer was verified by silent install + launch on this machine
  with a restricted PATH, not on a second clean Windows machine (clean-VM
  install test: **not run**, no clean VM). The CI workflow (MSVC, Linux
  GCC/Clang, ASan/UBSan/TSan, Linux sanitizers with FFmpeg) is executed on
  GitHub Actions; a clean-install manual checklist is in
  `docs/GUI_TEST_PLAN.md`, and CI run results are recorded in the Phase 13
  entry of `docs/AI_CONTRIBUTIONS.md`.
- Phase 13E (GUI bug fixes from a manual walkthrough of
  `docs/GUI_TEST_PLAN.md`) is pending user-provided failures; only the
  Phase 13 export/preferences controls themselves are covered by widget
  tests.
- Curve-editor drags mutate keyframes live without discrete undo steps.
- Stabilization is offset-based (measured/smoothed translations), not
  feature-tracked optical stabilization.

## Roadmap

Status key: ✅ done and verified · 🚧 implemented, verification pending ·
⬜ not started. Ends-of-phase AI disclosure checks (README table +
`docs/AI_CONTRIBUTIONS.md`) are part of every phase below.

### Completed phases

- [x] ✅ **Phase 1 — Skeleton:** CMake modular targets + presets, logging,
  test harness, Qt window with dockable panels.
- [x] ✅ **Phase 2 — Media pipeline:** import/probe (software + FFmpeg),
  decode, frame cache, thumbnails, waveforms, proxies.
- [x] ✅ **Phase 3 — Timeline model + UI:** drag/trim/ripple/roll/slip/slide,
  razor, snapping, markers, multi-select, copy/paste, ripple delete,
  lock/mute/solo, nested sequences, multicam data model, speed ramp/
  reverse/freeze, unlimited undo/redo.
- [x] ✅ **Phase 4 — Playback:** JKL shuttle, frame stepping, loop,
  scrubbing, adaptive preview resolution, safe margins, scopes; audio is
  master clock when the Qt audio sink is active.
- [x] ✅ **Phase 5 — Effects/compositing:** transform, opacity, blend modes,
  masks (animated), chroma key, stabilization offsets, blur/sharpen/glow,
  LUT, bezier keyframes + curve editor, transitions.
- [x] ✅ **Phase 6 — Color/text:** wheels/HSL/curves/LUT pipeline, scopes,
  titles/lower-thirds, shapes, SRT/VTT/ASS subtitle conversion + burn-in.
- [x] ✅ **Phase 7 — Audio:** mixer (gain/pan/keyframed volume), EQ,
  compressor, noise reduction, fades/crossfades, meters, voice-over.
- [x] ✅ **Phase 8 — Export:** presets (YouTube/social/ProRes/DNxHR/GIF/…),
  software WAV/AVI/PPM/PNG paths, FFmpeg encode, background queue, frame
  export.
- [x] ✅ **Phase 9 — Polish (v0.1.0):** crash recovery/autosave, customizable
  shortcuts, workspaces, preferences, CPack packaging, GitHub release.
- [x] ✅ **Phase 10 — GPU compositing and performance:** OpenGL 4.5
  compositor (CPU reference fallback), golden-image tests, async decode
  prefetch ring, automatic proxies, off-thread preview worker,
  `vier_bench` + `docs/PERFORMANCE.md`.
- [x] ✅ **Phase 11 — GUI completeness and QA:** multicam panel, proxy
  toggle, FreeType/HarfBuzz shaped text (Arabic/RTL), Qt Test widget suite,
  `docs/GUI_TEST_PLAN.md` (interactive cases honestly marked not run).
- [x] ✅ **Phase 12 - Hardening and packaging:** MSVC/clang-cl presets,
  sanitizer/UBSan/TSan presets + CI workflow, threading stress tests,
  mutation fuzzing harness + libFuzzer target, crash-recovery test, CPack
  ZIP + NSIS installer with runtime deployment and designed icon.
- [x] ✅ **Phase 13A-13D - Export performance and hardware encoding:**
  CI fixes for MSVC/Linux; pooled GPU compositor with pipelined PBO ring
  used by export (`render_backend`); hardware encoder probing/selection/
  fallback (NVENC/QSV/AMF, H.264/HEVC/AV1) + rate control + GUI options +
  `export_force_cpu` preference; 4-stage multithreaded export pipeline with
  cancel/pause/stress tests and encoder retry; `vier_bench` export metrics.
  1080p30/3-layer export target met at 40.77 fps (1.36x real time) with
  GPU compositing + `h264_nvenc`. Phase 13E (GUI fixes from interactive
  walkthrough) is tracked below as pending user failures.

### Next (v0.2+)

- [ ] 🚧 **Interactive GUI QA pass (Phase 13E)** — manual desktop session
  over every workflow (timeline drags, dialogs, recording) and fix the
  failures reported by the user; currently only compile-verified +
  offscreen smoke-launched, with the export/preferences controls covered
  by Qt widget tests.
- [ ] 🚧 **Clean-VM installer test** — run the rebuilt NSIS installer on a
  fresh Windows VM; not run in Phase 13 (no clean VM available here).
- [ ] 🚧 **Hardware coverage beyond NVENC/QSV H.264/HEVC** — AMF and AV1
  hardware encoders were unavailable on the dev machine and could not be
  exercised (recorded as not run).
- [x] ✅ **GPU compositor** — OpenGL 4.5 path behind the render interface
  with GLSL transform/mask/blend/transition/color/effect ports, CPU
  reference fallback and golden-image tests; measured 31.7 fps at 1080p
  with 3 layers (see `docs/PERFORMANCE.md`).
- [x] ✅ **Benchmark harness** — `vier_bench` measures CPU/GPU compositing,
  scrub latency, warm/cold decode and a full 1080p export; results in
  `docs/PERFORMANCE.md`.
- [x] ✅ **Hardware encode selection (Phase 13C)** - NVENC/QSV/AMF
  H.264/HEVC/AV1 probe by real test encode, automatic/explicit selection,
  mid-job fallback, rate-control mapping; `h264_nvenc`/`h264_qsv` H.264
  export and all four NVENC/QSV H.264/HEVC probes verified on the dev
  machine (HEVC export itself not run), AMF and AV1 hardware unavailable
  (not run).
- [ ] ⬜ **GUI gaps** — curve-editor undo steps, feature-tracked
  stabilization.
- [ ] ⬜ **Cross-platform CI + releases** — Linux/macOS builds and signed
  Windows/Linux releases.
- [ ] ⬜ **Branding polish** — expand the designed icon into a full visual
  identity (the current `assets/vier.ico` is a first designed pass).

## AI Disclosure

This software was built with AI assistance. The codebase, tests, and docs
were authored by an AI agent working from the project specification;
no human code review has been recorded yet.

| Model name and version | Provider | Role/agent name | Date or phase | What it did (specific files, modules, features, tests, docs) | Human review status |
|---|---|---|---|---|---|
| DeepSeek V4.1 Flash 1214 Free | opencode | Senior C++ engineer agent (this session) | 2026-12-21, Phase 13 | 13A MSVC/Linux CI fixes (`avi_writer.cpp` shadowing, WGL GL compat shim, FFmpeg-enabled Linux sanitizer jobs, ctest timeout); 13B export GPU compositing (`export/src/render_backend.*`, pooled `GpuCompositor` with 3-slot PBO ring and pipelined API) with CPU fallback + `export_force_cpu`; 13C lazy hardware encoder probe/selection/mid-job fallback/rate control (`export/src/hardware_encoders.*`), HEVC/AV1 presets; 13D 4-stage multithreaded export pipeline in `ffmpeg_encoder.cpp`, `ExportControl::resetErrorForRetry`, pause/cancel/shutdown fixes; extended `vier_bench` metrics table; Export dialog encoder/rate-control/bitrate/quality/force-CPU options and Preferences checkbox; `tests/test_export_pipeline.cpp` (16 cases) + 2 QTest widget cases; `docs/PERFORMANCE.md` before/after, README roadmap/disclosure, `docs/GUI_TEST_PLAN.md` checklist; installer rebuild | not yet reviewed |
| SubQ Savant 1.4 Free | opencode | Senior C++ engineer agent (this session) | 2026-12-18, Phases 10-12 | GPU compositor behind the render interface with GLSL ports of transform/blend/mask/transition/color/effects and CPU fallback; async decode prefetch ring; automatic proxy selection during playback; benchmark executable + `docs/PERFORMANCE.md`; multicam panel and proxy toggle; FreeType/HarfBuzz text rendering with Arabic/RTL shaping; `docs/GUI_TEST_PLAN.md` + QTest automation; MSVC/clang-cl presets, sanitizer/threading/fuzz/crash-recovery tests; GitHub Actions CI; CPack ZIP + NSIS installer, app icon, packaging docs | not yet reviewed |
| Muse Ember 1.1 Free | opencode | Senior C++ engineer agent (this session) | 2026-12-18, Phases 1–9 | Everything in the repository: CMake/presets/vcpkg manifest; `core/` (time, JSON, logger, project model, timeline ops, commands/undo, serialization, subtitles); `media/` (Frame/AudioBuffer, WAV, software + FFmpeg decoders, probe, cache, playback, waveforms/thumbnails/proxies); `render/` (compositor, effects registry, color, LUT, scopes, text font, transitions); `audio/` (mixer, EQ/compressor/NR/limiter, sync clock, recorder); `export/` (presets, AVI writer, FFmpeg encoder, queue); `ui/` (Qt main window, timeline widget, GL preview, panels, dialogs); `app/main_cli.cpp`; `tests/` (harness + 34 tests); `Build.bat`/`Build.sh`; `scripts/package-appimage.sh`; `README.md`, `docs/ARCHITECTURE.md`, `docs/AI_CONTRIBUTIONS.md`, `ASSETS.md`, `THIRD_PARTY.md` | not yet reviewed |

Full chronological log: [docs/AI_CONTRIBUTIONS.md](docs/AI_CONTRIBUTIONS.md).
AI-generated assets are listed in [ASSETS.md](ASSETS.md). Third-party
components and licenses are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
Every AI commit carries `AI-Model:` / `AI-Assisted: yes` trailers, and
AI-generated source files carry a `Generated with …; reviewed by: …` header.

## License

No license file has been added yet — see THIRD_PARTY.md for the licenses of
the bundled/linked third-party components (Qt, FFmpeg) which govern their
respective parts.
