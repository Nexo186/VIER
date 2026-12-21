# VIER GUI Test Plan

Scope: every user-facing workflow in the original specification. Results were
recorded on 2026-12-18 on Windows 11 (MSYS2 UCRT64, Qt 6.10.1, offscreen
platform), with Phase 13 updates on 2026-12-21. No interactive desktop
session was available to the AI agent, so mouse-driven cases are marked
**not run** with that reason; everything that could be automated is marked
**pass** with the test that covers it.

Automated suites:

- `vier_tests` - in-repo harness (core/media/render/audio/export model paths).
- `vier_gui_tests` - Qt Test widget suite (`tests/test_gui.cpp`, run with
  `QT_QPA_PLATFORM=offscreen`).
- `vier_bench` - performance numbers (`docs/PERFORMANCE.md`).
- GUI smoke launch - `QT_QPA_PLATFORM=offscreen VIER_SMOKE=1 vier_gui <project>`.

## Import and media bin

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 1 | Import a video file and show it in the bin | pass (model) | `media_wav_probe_decode_peaks`, `media_ppm_and_image_sequence`; file dialog itself not run |
| 2 | Import an image sequence folder | pass (model) | `media_ppm_and_image_sequence` |
| 3 | Import audio and draw its waveform | pass (model) | `media_wav_probe_decode_peaks` |
| 4 | Bin search filters by name | pass | `vier_gui_tests mediaBinFiltersBySearch` |
| 5 | Double-click a bin asset adds it to the timeline | not run | needs an interactive session; code path is compile-verified |
| 6 | Import failure (missing file) does not crash | pass (model) | `probeAsset` returns an Unknown asset, no throw |

## Timeline editing

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 7 | Drag a clip to another position | pass (model) | `timeline_snap_move_copy_paste`; mouse drag not run |
| 8 | Trim head/tail | pass (model) | `timeline_trim_modes` |
| 9 | Ripple trim/delete | pass (model) | `timeline_trim_modes`, `timeline_ripple_delete_and_shift`, `timeline_ripple_trim_tail` |
| 10 | Roll edit | pass (model) | `timeline_trim_modes` |
| 11 | Slip and slide | pass (model) | `timeline_trim_modes` |
| 12 | Razor/split at playhead | pass (model) | `timeline_add_and_split` |
| 13 | Snapping | pass (model) | `timeline_snap_move_copy_paste` |
| 14 | Multi-select, copy/paste/duplicate | pass (model) | `timeline_snap_move_copy_paste`, `timeline_undo_redo_snapshot` |
| 15 | Lock/mute/solo/hide tracks | pass (model) | `render_compositor_layers_transitions_masks` (solo/hidden skip) |
| 16 | Markers and in/out points | pass (model) | `timeline_multicam_and_markers` |
| 17 | Undo/redo after an edit | pass (model) | `timeline_undo_redo_snapshot` |
| 18 | Drag/trim with the mouse in the widget | not run | no interactive desktop session |

## Playback

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 19 | Play/pause and J/K/L shuttle | pass (engine) | `media_playback_transport`; transport buttons not clicked |
| 20 | Frame stepping | pass (engine) | `media_playback_transport` |
| 21 | Loop playback | pass (engine) | `media_playback_transport` |
| 22 | Scrub the playhead | pass (benchmark) | scrub p95 ~23.8–28.4 ms (GPU compositor, Phase 13 runs) in `docs/PERFORMANCE.md`; mouse scrub not run |
| 23 | UI stays responsive while previewing | pass (design + smoke) | `PreviewWorker` renders off the UI thread; offscreen smoke exits 0 |
| 24 | Audio is the master clock when the sink runs | not run | needs an audio device; engine path covered by `media_playback_transport` with an injected clock |

## Effects, keyframes, color

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 25 | Add blur/sharpen/glow/vignette/chroma key | pass (model) | `render_transform_and_effects`; inspector button test covers editing, not each effect |
| 26 | Add a color grade and change wheels/sliders | pass (model) | `render_color_and_lut`, GPU golden `color_grade` |
| 27 | LUT load and apply | pass (model) | `render_color_and_lut` |
| 28 | Keyframe opacity/scale and edit the curve | pass (model) | `core_keyframe_easing`; curve-editor mouse drag not run |
| 29 | Inspector edits opacity/blend of the selected clip | pass | `vier_gui_tests inspectorEditsSelectedClip` |
| 30 | Transition between two clips | pass (model) | `render_compositor_layers_transitions_masks`, GPU golden transitions |
| 31 | GPU and CPU give the same image | pass | GPU golden tests (tolerance documented in `docs/ARCHITECTURE.md`) |

## Multicam and proxies

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 32 | Multicam panel lists angles | pass | `vier_gui_tests multicamSwitchesAndAssignsAngles` |
| 33 | Switch angle (undoable) | pass | same test |
| 34 | Assign a bin asset to an angle | pass | same test |
| 35 | Proxy toggle changes resolver policy | pass (model) | `media_proxy_policy`; button wired in `main_window.cpp` |
| 36 | Playback actually reads proxy frames for a heavy source | not run | needs an interactive playback session; policy path is unit-tested |

## Text and graphics

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 37 | Title/lower-third animation presets | pass (model) | `render_compositor_layers_transitions_masks` (title effect) |
| 38 | Shaped Latin text | pass | `render_shaped_text_arabic_rtl` (FreeType + HarfBuzz) |
| 39 | Arabic/RTL shaping and centered layout | pass | same test (HarfBuzz shaping, lam-alef, RTL run centered) |
| 40 | Subtitle burn-in from SRT/VTT/ASS | pass (model) | `media_subtitles_convert`, compositor subtitle path |
| 41 | Shapes (rect/ellipse/line) | pass (model) | `render_scopes_and_text` |

## Audio

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 42 | Per-clip/track gain, pan, fades | pass (model) | `audio_mixer_gain_pan_mute_solo` |
| 43 | EQ, compressor, noise reduction | pass (model) | `audio_eq_compressor_nr` |
| 44 | Meters | pass (model) | `audio_mixer_gain_pan_mute_solo`, mixer widget refresh |
| 45 | Voice-over recording | pass (model) | `audio_clock_and_recorder` (injectable source); real microphone input not run |

## Export

| # | Case | Result | Evidence / reason |
|---|---|---|---|
| 46 | Preset export H.264+AAC MP4 | pass | `vier_bench` exported 10 s 1080p H.264+AAC (3 layers) in 7.359 s = 40.77 fps / 1.36x real time with GPU compositing + `h264_nvenc`; 1 s in 0.838 s (before Phase 13: 12.06 s per 1 s) |
| 47 | GIF / ProRes / MP3 presets | not run (this pass) | verified with ffprobe in the Phase 9 session per `docs/AI_CONTRIBUTIONS.md`; preset mapping covered by unit tests, not re-encoded here in Phase 13 |
| 48 | Software WAV/AVI/PPM/PNG export without FFmpeg | pass | `export_wav_and_avi_and_frames`, headless build |
| 49 | Background export queue | pass | `export_queue_runs_background`; Phase 13 adds cancel / paused-shutdown cases in `test_export_pipeline.cpp` |
| 50 | Export dialog range/preset/path | pass (widget) | `vier_gui_tests exportDialogPacksOptions` — options packed into `ExportJob`; interactive file dialog not clicked |
| 51 | Export dialog encoder / rate-control / bitrate / quality / force-CPU | pass (widget) | `vier_gui_tests exportDialogPacksOptions`; encoder list refreshes per codec on preset change, unavailable encoders excluded, Export button emits `exportRequested` and accepts |
| 52 | Hardware encoder auto-selection / explicit choice / unavailable choice warning | pass | `test_export_pipeline.cpp` (`planVideoEncoder`, full probe on this machine: 4 of 9 available: `h264_nvenc`, `hevc_nvenc`, `h264_qsv`, `hevc_qsv`; AMF and AV1 hardware not run, no device) |
| 53 | Mid-job encoder failure fallback | pass | `test_export_pipeline.cpp`: injected failure on `h264_nvenc` falls back to `h264_qsv` with warning; software fallback path also tested |
| 54 | Pause / resume / cancel export and partial-output cleanup | pass | `test_export_pipeline.cpp`: pause/resume, cancel removes partial file, randomized delay/cancel stress |
| 55 | Preferences "Use CPU compositor for exports" (`export_force_cpu`) | pass (widget + engine) | `vier_gui_tests preferencesExportForceCpu`; project preference path covered in `test_export_pipeline.cpp` and `vier_bench --force-cpu` |
| 56 | GPU compositor export matches CPU reference | pass | golden export test in `test_export_pipeline.cpp` (skips with reason when no OpenGL 4.5 context); GPU path verified on Quadro P1000 |

## Known gaps found during this pass

- No interactive desktop testing was possible, so cases 5, 18, 24, 28
  (mouse), 36, 47 and the interactive parts of 50 remain **not run**. They
  are compile-verified and, where a model path exists, covered by the
  automated tests above.
- Phase 13E (fixing whatever a manual walkthrough uncovers) is pending
  user-reported failures; offscreen widget tests cover only the new export
  and preference controls.
- The offscreen Qt platform does not support `QOpenGLWidget`
  (`QOpenGLWidget is not supported on this platform`), so preview drawing
  itself was not exercised in the widget tests; the GPU compositor tests
  cover the render path independently.
- Proxy media is a generated still frame, not a full-motion proxy.
- AMF and AV1 hardware encoders, and any non-NVIDIA GPU, are not present
  on the dev machine and were not exercised.

## Phase 13 clean-install checklist (not run — no clean VM available)

Run this on a fresh Windows 10/11 VM that has never had Qt, MSYS2 or
FFmpeg installed:

1. Download `vier-0.1.0-Windows-AMD64.exe` (NSIS installer) and
   `vier-0.1.0-Windows-AMD64.zip`.
2. Record the VM's baseline: no `qmake`/`cmake`/`ffmpeg` on PATH, no
   `C:\msys64` or Qt directories.
3. Run the installer with default options; confirm it completes without
   warnings and creates the Start Menu shortcut.
4. Open a fresh `cmd.exe` with default system PATH and run
   `"%ProgramFiles%\VIER\vier.exe" version` — expect a version string
   and exit code 0 (proves MinGW/Qt/FFmpeg DLLs were deployed).
5. Launch `vier_gui.exe` from the Start Menu; confirm the window opens,
   the sample/demo project loads (File → Open), and the preview shows a
   frame.
6. Import a small MP4, place it on the timeline, and play; confirm video
   and audio.
7. Export with preset "YouTube 1080p" (Auto encoder checked in the
   export dialog). Confirm the progress bar moves, Cancel works, and the
   output MP4 plays in Windows Media Player.
8. Export again with "Use CPU compositor for exports" enabled in
   Preferences; confirm the export completes (slower).
9. Close the app, reopen it, and confirm it starts cleanly with no stale
   lock/recovery prompt.
10. Uninstall via Settings → Apps; confirm the install directory is gone
    and documents/projects created by the user are untouched.
