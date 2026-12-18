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
  and a built-in bitmap-font text/shape renderer.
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
- Playback can run on its own thread (`PlaybackEngine::startThread`) or be
  ticked by a UI timer (GUI default); the audio sink's processed time can
  become the master clock.
- Export runs on the `ExportQueue` worker thread; progress flows back via
  callbacks. Known wart: the queue's resolver factory rebinds a shared
  resolver from the worker thread (documented in code; not TSan-clean).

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
- The software text renderer uses a 5×7 bitmap font; lowercase maps to
  uppercase glyphs. Titles support fade/slide/zoom/typewriter presets and
  a lower-third bar.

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
| 9 | Polish: profiling, recovery, shortcuts, preferences, packaging | Recovery/shortcuts/prefs/CPack/AppImage script done; profiling = test-suite timing only; sanitizer run blocked on this toolchain (see README) |

## Performance notes

No formal benchmark harness ships yet. Observed on the development machine
(Windows, MSYS2): the 34-test suite (265 checks, including a 0.5 s 1080p
H.264+AAC encode) passes via CTest in ~4.4 s (Release). A 1 s 1080p
export from the 320×180 sample source took ~13 s (Release) — the CPU
compositor (per-pixel bilinear transform, box-blur passes, plus source
resampling in the decoder) dominates. Frame rendering is
O(pixels × layers) CPU work; preview scaling (Preferences → preview
scale) is the latency lever for interactive playback. There is headroom
for a GPU compositor (the preview already uploads finished frames to an
OpenGL texture). A `VIER_SMOKE=1` offscreen GUI launch is available for CI.
