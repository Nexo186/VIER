<!-- Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed -->

# VIER Architecture

## Module layout and dependencies

```
app (vier CLI) ─┐
ui  (vier_gui) ─┤
                ▼
core ◀── media ◀── render
  ▲        ▲          ▲
  └────────┴── audio ─┴── export
```

- **core** (`vier_core`): no third-party deps. Time (microsecond timeline,
  frame↔µs rounding-stable conversions), a small ordered JSON value/parser/
  writer, logging, the project model (`Project`/`Sequence`/`Track`/`Clip`/
  `EffectInstance`/`Mask`/`Transition`/`Marker`/`MediaAsset`), keyframe
  tracks (linear/hold/smoothstep/ease/bezier, color tracks), timeline edit
  operations, undo (`History` + snapshot/lambda commands), versioned JSON
  serialization (atomic save, autosave/crash-recovery helpers), and
  subtitle parse/write (SRT/VTT/ASS).
- **media** (`vier_media`): `Frame` (RGBA8) and `AudioBuffer` interchange
  types, WAV read/write (PCM16/24/32/float), PPM + minimal PNG codecs,
  `IDecoder` implementations — `SoftwareDecoder` (WAV/PPM/image sequences)
  and `FFmpegDecoder` (libavformat/libavcodec/libswscale/libswresample;
  hardware decode attempted via `AVCodecHWConfig`, software fallback) —
  plus asset probing, an LRU thread-safe `FrameCache`, waveform peaks,
  thumbnails, proxy generation, an `AssetResolver`, a `ThreadPool`, and the
  `PlaybackEngine` transport (J/K/L, loop, scrub, audio-master mode).
- **render** (`vier_render`): CPU compositor (transform → effects → mask →
  blend, transitions, nested sequences depth-guarded at 8, subtitle burn-in),
  effect registry/plugin API, color pipeline (grade, curves, HSL, wheels),
  `.cube` LUTs, scopes (histogram/vectorscope/waveform + image rendering),
  a text/shape renderer (FreeType raster + HarfBuzz shaping when available,
  built-in bitmap font fallback), and the OpenGL 4.5
  `GpuCompositor` (offscreen WGL/EGL context; GLSL ports of transform, mask,
  blend, transitions, grade and a subset of effects; CPU compositor remains
  the reference and fallback).
- **audio** (`vier_audio`): range mixer honoring mute/solo/lock, per-clip
  and per-track gain/pan (keyframeable), fades/crossfades, 3-band biquad EQ,
  compressor, gate noise reduction, soft limiter, meters, sample-count
  `SyncClock` (audio-master), and a source-injectable voice-over recorder.
- **export** (`vier_export`): presets, a from-scratch uncompressed AVI
  writer (software fallback), the FFmpeg encoder (libx264/native H.264,
  ProRes, DNxHR, VP9, GIF, AAC/MP3/Opus/PCM; audio buffered into
  encoder-sized frames and muxed interleaved with video), single-frame
  PPM/PNG export, and a single-worker background `ExportQueue` with
  progress callbacks. The UI thread never renders exports.
- **ui** (`vier_ui`, Qt 6 Widgets): no business logic — it binds the
  libraries above to widgets. Preview is a `QOpenGLWidget` (shader-program
  textured quad with a QPainter fallback for software GL).
- **app**: `vier` headless CLI sharing the same libraries as the GUI.

## Threading model

- Decoder/proxy/thumbnail work is designed for the `ThreadPool` and the
  mutex-guarded `FrameCache` (lock held only for map operations).
  `PrefetchRing` decodes ahead of the playhead on its own bounded worker
  pool and fills the cache; stale results are discarded by generation.
- The GUI renders preview frames on the `PreviewWorker` thread (it owns its
  OpenGL context and a project snapshot per job, latest request wins), so
  the UI thread never blocks on decode or compositing. The CPU compositor
  remains available synchronously for tests, CLI and fallback.
- Playback can run on its own thread (`PlaybackEngine::startThread`) or be
  ticked by a UI timer (GUI default); the audio sink's processed time can
  become the master clock.
- Export runs on the `ExportQueue` worker thread; progress flows back via
  callbacks. The queue's provider factory creates a resolver owned by the
  provider callbacks bound to the queue's project copy, so nothing shared
  with the UI is rebound from the worker thread.

## Project format

JSON, `schema_version: 1` (v0 files without a version field migrate with
current-schema defaults; newer versions are rejected). All times are
integer microseconds; ids are `prefix-N` strings with a persisted
high-water `next_id`. Saves are atomic (temp file + rename; on Windows a
remove-then-rename window applies). Autosaves live at
`<project>.autosave.json` and are offered for recovery on open.

## Documented behavior decisions (Premiere/DaVinci/Kdenlive conventions)

- Timeline time is microseconds; frame conversions round to nearest.
- Ripple trim/delete shifts following clips **on the same track** (the UI
  default); `rippleShiftAllTracks` exists for all-track ripples.
- Roll/slip/slide follow standard semantics (roll moves a shared edit
  point; slip moves source only; slide moves a clip and absorbs the delta
  into neighbors' source windows).
- Solo logic: when any track of a kind is soloed, only soloed tracks of
  that kind render/sound. Locked tracks do not render in preview. Hidden
  video tracks are skipped.
- Fades act as crossfades when clips overlap; the fade envelope scales
  both audio gain and video alpha.
- Preview uses "contain" fit (letterbox) with the clip anchor pinned to
  frame center; rotation is around the anchor point.
- Transitions occupy their own `[start, start+duration)` window between
  the outgoing and incoming clips and are composited as a blend of both.
- Speed ramps integrate the keyframed speed curve (64-step trapezoid);
  reverse playback uses the constant-speed mirror.
- Subtitle cues burn in from subtitle tracks in the compositor; SRT/VTT/ASS
  conversion is lossless for cue times/text (ASS styling is regenerated
  with a default style on export).
- Text is rendered with FreeType + HarfBuzz when both are found at build
  time and a font is available (Latin, Arabic/RTL and other complex scripts
  shape correctly; font from `VIER_FONT_PATH` or platform defaults).
  Otherwise the software text renderer uses a 5×7 bitmap font; lowercase
  maps to uppercase glyphs. Titles support fade/slide/zoom/typewriter
  presets and a lower-third bar.

## Plugin interface (effects)

```cpp
#include "vier/render/effects.hpp"
// An effect transforms a Frame in place. Params are read through
// EffectInstance::param, so keyframed params animate automatically.
vier::registerEffect("my_effect", [](vier::Frame& f, const vier::EffectInstance& fx, vier::Us localUs) {
    double amount = fx.param("amount", localUs, 1.0);
    (void)amount; /* ...process f... */
});
```

Registered builtins: `blur`, `sharpen`, `glow`, `chroma_key`,
`brightness_contrast`, `saturation`, `vignette`, `denoise`, `lut`,
`color_grade`, `stabilize`, `title`, `shape`. Audio effects recognized by
the mixer: `eq`, `compressor`, `noise_reduction`, `limiter`, `gain`.

## Phase status

| Phase | Scope | Status |
|---|---|---|
| 1 | Skeleton, CMake/presets, Qt window + docks, logging, tests | Done (GUI launches offscreen; see README limits) |
| 2 | Media pipeline: import/decode/thumbnails/waveforms/cache | Done (software + FFmpeg; tests) |
| 3 | Timeline model + UI + undo | Done (tests for every op) |
| 4 | Playback engine, A/V sync, scrubbing, preview | Done (engine tested; GUI transport wired) |
| 5 | Effects, keyframes, transitions, compositing, masks | Done (compositor tests) |
| 6 | Color, scopes, text/graphics | Done (tests; font limitation noted) |
| 7 | Audio mixer and effects | Done (tests) |
| 8 | Export pipeline + render queue | Done (WAV/AVI/PPM/PNG + FFmpeg MP4/GIF/ProRes/MP3 probed) |
| 9 | Polish: profiling, recovery, shortcuts, preferences, packaging | Recovery/shortcuts/prefs/CPack done; profiling = test-suite timing only; sanitizer run blocked on this toolchain (see README) |
| 10 | GPU compositing and performance | OpenGL 4.5 compositor + golden tests, async prefetch ring, automatic proxies, `vier_bench` + PERFORMANCE.md (measured; see docs) |
| 11 | GUI completeness and QA | Multicam panel, proxy toggle, FreeType/HarfBuzz shaped text (Arabic/RTL), Qt Test widget suite, `docs/GUI_TEST_PLAN.md` (interactive cases documented as not run) |
| 12 | Hardening and packaging | MSVC/clang-cl presets, ASan/UBSan/TSan presets + GitHub Actions workflow, randomized stress tests, mutation harness + libFuzzer target, crash-recovery test, CPack ZIP + NSIS installer with runtime deployment and designed icon |

## Testing and CI

- `vier_tests` (in-repo harness) covers the libraries, including GPU golden
  images, randomized threading stress, project-loader mutation fuzzing and
  crash recovery.
- `vier_gui_tests` (Qt Test) covers the widgets offscreen; the manual cases
  are tracked in `docs/GUI_TEST_PLAN.md`.
- `vier_bench` produces the numbers in `docs/PERFORMANCE.md`.
- `fuzz/fuzz_project_loader.cpp` is a libFuzzer target for the project
  loader and subtitle parsers (`-DVIER_BUILD_FUZZERS=ON`, Clang).
- `.github/workflows/ci.yml` runs Windows MSVC, MSVC ASan, Linux GCC/Clang
  and Linux ASan/UBSan/TSan jobs and uploads sanitizer logs. Local ASan is
  blocked on the MSYS2 toolchain; MSVC presets are provided for developers
  who have it.

## Performance notes

`vier_bench` is the formal harness now; measured numbers live in
[docs/PERFORMANCE.md](PERFORMANCE.md). Summary from the development machine
(Windows, NVIDIA Quadro P1000, MSYS2 GCC 15.2, Release): 1080p with 3
layers renders at 31.7 fps on the GPU compositor (31.6 ms/frame, p95 34.4
ms) versus 2.6 fps on the CPU reference; scrub p95 is 34.4 ms (GPU) and
387 ms (CPU); warm-cache decode lookups are 2-4 ms. A 1 s 1080p H.264+AAC
export takes ~12 s (CPU compositor in the export path). The 34-test suite
(plus GPU golden tests) passes via CTest in a few seconds. Preview scaling
(Preferences → preview scale) remains the lever for weaker GPUs. A
`VIER_SMOKE=1` offscreen GUI launch is available for CI.

### GPU golden-image tolerance

`GpuCompositor` output is compared against the CPU reference in
`tests/test_render.cpp`: max channel difference ≤ 4 and mean channel
difference ≤ 1.0 on RGBA8. The tolerance covers float-vs-double math and
hardware linear-filter weights; observed differences are 0-1 for transform,
mask, all blend modes, color grade, ported effects and transitions. Tests
skip with a printed reason when no OpenGL 4.5 context can be created.
