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
build/linux-release/vier_tests   # 47 tests (GPU/text cases skip when unavailable)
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
- **Export**: presets (YouTube 1080p/4K, vertical 9:16, square, ProRes 422,
  DNxHR HQ, WebM VP9, GIF, raw AVI, WAV, MP3, PPM frame sequence), custom
  range, single-frame PNG/PPM export, threaded render queue with progress.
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
`tests/` in-repo test harness + 47 test cases (1414 checks in the full build).

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for module contracts and
the documented standard-behavior decisions.

## Verification status (what was actually run)

- Full build (Qt 6.10 + FFmpeg 8.0, GCC 15, `-Wall -Wextra -Wpedantic`, no
  warnings): `vier` CLI, `vier_gui`, `vier_tests` all link.
- `vier_tests`: **47 passed, 0 failed, 1414 checks** (full Qt+FFmpeg+GL build) — core math/JSON/
  keyframes, every timeline operation, serialization round-trip + v0
  migration, media probe/decode/cache/playback/subtitles, render
  blend/transform/effects/color/LUT/scopes/text/nested sequences,
  audio EQ/compressor/NR/mixer/keyframed gain/clock/recorder, export
  WAV/AVI/frames/PNG + background queue, and an end-to-end
  import→edit→undo→render→mix→serialize→export integration test.
- FFmpeg exports verified with `ffprobe` on this machine: H.264+AAC MP4
  (YouTube preset), GIF, ProRes 422 + PCM MOV, MP3 audio-only.
- Headless configuration (Qt off, FFmpeg off) builds and passes the same
  suite (1398 checks; FFmpeg- and font-specific checks compile out or skip),
  and the AVI/WAV software exports work there.
- GUI: launched offscreen (`QT_QPA_PLATFORM=offscreen`, `VIER_SMOKE=1`)
  with the sample project — starts, opens the project, exits 0. It was
  **not** visually inspected or interactively exercised in a desktop
  session during this session. `vier_gui_tests` (Qt Test, offscreen): 4
  widget cases pass — media-bin search filter, inspector opacity/blend
  edits, multicam angle switch + undo + angle assignment, and the
  main-window proxy/GPU/multicam controls. See
  [docs/GUI_TEST_PLAN.md](docs/GUI_TEST_PLAN.md).
- Packaging: `cpack -G ZIP` and `cpack -G NSIS` produce
  `vier-0.1.0-Windows-AMD64.zip` (28 MB) and `.exe` (66 MB) on this machine,
  with the Qt runtime deployed by `windeployqt`, FFmpeg/HarfBuzz/FreeType/
  MinGW runtime DLLs collected by `scripts/deploy-runtime.cmake`, and the
  designed icon. The NSIS installer was silently installed into a temp
  directory and the installed `vier_gui.exe` launched with a
  Windows-only PATH (exit 0); `vier.exe version` works there too. It was
  not tried on a second, physically clean machine.
- Measured export speed (dev machine, Release): a 1 s 1080p H.264+AAC
  export from the 320×180 sample source took ~13 s — the CPU compositor
  is the bottleneck (see Known limitations).
- Sanitizers: the `sanitizers` preset compiles all translation units with
  Clang `-fsanitize=address,undefined`, but the link step cannot complete
  on this Windows/MSYS2 toolchain (no `libclang_rt.asan` for the MinGW
  target ships in MSYS2's compiler-rt; GCC's `libasan` is likewise absent).
  MSVC presets (`windows-msvc`, `windows-msvc-asan`) and UBSan/TSan presets
  exist; MSVC is not installed on this machine, so the ASan run happened
  only in the CI workflow (not executed in this session). **Not run
  locally.**
- Hardening (local): three randomized threading stress tests (frame cache,
  prefetch ring with random clears, thread pool), a 600-input mutation
  harness for the project loader, and a crash-recovery test pass as part
  of the 47-case suite. Application Verifier is not available here;
  `VIER_DEBUG_HEAP=1` enables the MSVC debug heap with leak checking when
  built with MSVC.
- GPU compositor: golden-image tests against the CPU reference pass on this
  machine (NVIDIA Quadro P1000, OpenGL 4.5) within the documented tolerance
  (max channel diff ≤ 4): transform 1, mask 1, all 15 blend modes 0,
  color grade 1, ported effects ≤ 1, transitions ≤ 1 (zoom at a
  non-degenerate progress), full project render 1. The GL path skips
  cleanly on machines without an OpenGL 4.5 context.
- `vier_bench` (1920×1080, 3 layers, Quadro P1000): GPU 31.6 ms/frame
  (31.7 fps), CPU 383 ms/frame (2.6 fps); scrub p95 34.4 ms GPU vs 387 ms
  CPU; export of 1 s 1080p H.264+AAC took 12.06 s. Full table in
  [docs/PERFORMANCE.md](docs/PERFORMANCE.md).

## Known limitations

- **Performance is measured, not guaranteed**: see
  [docs/PERFORMANCE.md](docs/PERFORMANCE.md). The GPU compositor reaches
  31.7 fps at 1080p with 3 layers (p95 34.4 ms) on a Quadro P1000; the CPU
  reference is ~2.6 fps. Export still uses the CPU compositor (~12 s per
  1 s of 1080p).
- GUI interaction paths (mouse drags on the timeline, dialogs, recording)
  are compile-verified and smoke-launched, but not manually tested in an
  interactive desktop session; treat GUI polish/bugfix iterations as needed.
- Software text renderer: FreeType + HarfBuzz are used when found at build
  time (shaped Latin/Arabic/RTL text); without them, or without a usable
  font, it falls back to the built-in 5×7 bitmap font (Latin uppercase
  glyphs; lowercase maps to uppercase).
- Without FFmpeg at build time, video is limited to the software formats
  (WAV/PPM/PNG/uncompressed AVI); compressed presets error out by design.
- FFmpeg hardware decode (D3D11VA/VAAPI/VideoToolbox/CUDA/NVENC) is
  attempted via codec HW configs with software fallback, but only software
  decode/encode paths were exercised on this machine (no suitable GPU
  workload was run). NVENC encoder selection is not implemented; encoding
  uses libx264/native encoders.
- Proxy media is a downscaled still frame per asset (`generateProxy` writes
  a PPM thumbnail or resampled WAV), not a full-motion proxy; it is used
  automatically for heavy sources during playback (toggle in the transport
  bar, "Force Proxies" in the View menu).
- Speed ramps use trapezoidal integration (64 steps) and are ignored under
  reverse playback (documented simplification). Ripple operations affect
  the edited track (and, for `rippleShiftAllTracks`, optionally all tracks
  via API; the UI uses same-track ripple, matching common NLE behavior).
- The NSIS installer was verified by silent install + launch on this machine
  with a restricted PATH, not on a second clean Windows machine. The CI
  workflow (MSVC, Linux GCC/Clang, ASan/UBSan/TSan) is written but was not
  executed in this session.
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
- [x] ✅ **Phase 12 — Hardening and packaging:** MSVC/clang-cl presets,
  sanitizer/UBSan/TSan presets + CI workflow, threading stress tests,
  mutation fuzzing harness + libFuzzer target, crash-recovery test, CPack
  ZIP + NSIS installer with runtime deployment and designed icon.

### Next (v0.2+)

- [ ] 🚧 **Interactive GUI QA pass** — manual desktop session over every
  workflow (timeline drags, dialogs, recording); currently only
  compile-verified + offscreen smoke-launched.
- [ ] 🚧 **Sanitizer CI run on Linux** — ASan/UBSan preset compiles here
  but cannot link on this Windows/MSYS2 toolchain; run on Linux GCC/Clang.
- [x] ✅ **GPU compositor** — OpenGL 4.5 path behind the render interface
  with GLSL transform/mask/blend/transition/color/effect ports, CPU
  reference fallback and golden-image tests; measured 31.7 fps at 1080p
  with 3 layers (see `docs/PERFORMANCE.md`).
- [x] ✅ **Benchmark harness** — `vier_bench` measures CPU/GPU compositing,
  scrub latency, warm/cold decode and a full 1080p export; results in
  `docs/PERFORMANCE.md`.
- [ ] ⬜ **Hardware encode selection** — NVENC (and VAAPI/VideoToolbox)
  encoder paths alongside libx264; HW decode is attempted with software
  fallback but untested on real GPUs.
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
| SubQ Savant 1.4 Free | opencode | Senior C++ engineer agent (this session) | 2026-12-18, Phases 10–12 | GPU compositor behind the render interface with GLSL ports of transform/blend/mask/transition/color/effects and CPU fallback; async decode prefetch ring; automatic proxy selection during playback; benchmark executable + `docs/PERFORMANCE.md`; multicam panel and proxy toggle; FreeType/HarfBuzz text rendering with Arabic/RTL shaping; `docs/GUI_TEST_PLAN.md` + QTest automation; MSVC/clang-cl presets, sanitizer/threading/fuzz/crash-recovery tests; GitHub Actions CI; CPack ZIP + NSIS installer, app icon, packaging docs | not yet reviewed |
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
