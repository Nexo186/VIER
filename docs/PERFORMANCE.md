# VIER Performance

Measured with `vier_bench` (see `bench/main.cpp`). Numbers are from one
machine (and a few repeated runs); treat them as orders of magnitude, not
guarantees. The CPU compositor is the reference implementation, the GPU
compositor is the OpenGL 4.5 path in `render/src/gpu_compositor.cpp`.

## Hardware

- CPU: Intel64 Family 6 Model 158 Stepping 13, GenuineIntel, 12 logical cores
- GPU: NVIDIA Quadro P1000, OpenGL 4.5.0 (NVIDIA 573.71)
- OS: Windows, MSYS2 UCRT64 toolchain (GCC 15.2), Release build
- Resolution: 1920x1080

## Compositing (1920x1080, 3 video layers, 30 frames)

| Renderer | mean ms/frame | fps | p50 | p95 | max |
|---|---|---|---|---|---|
| CPU | 414.67 | 2.4 | 404.16 | 481.93 | 515.28 |
| GPU | 22.49 | 44.5 | 22.81 | 31.18 | 32.40 |

The GPU path is well above 1080p30 with 3 layers in the compositor-only
benchmark. The CPU path is ~18x slower and remains the fallback/reference.
The GPU compositor is now also used by export (Phase 13B), so the export
numbers below include GPU compositing and readback.

## Scrub latency (random seeks, 30 samples)

| Path | p50 ms | p95 ms | max ms |
|---|---|---|---|
| CPU compositor | 410.41 | 427.08 | 429.62 |
| GPU compositor | 20.40 | 23.75 | 33.38 |
| Decode + prefetch (warm cache) | 2.85 | 3.75 | 3.75 |
| Decode (cold, one 1080p PPM) | 20.19 | - | 20.19 |

Scrubbing through the GPU compositor is under the 100 ms target
(p95 23.8 ms). Warm-cache frame lookup through the `PrefetchRing` +
`FrameCache` is ~3-5 ms, so the remaining scrub cost is compositing, not
decode.

## Export (1920x1080 30 fps, 3 layers, `youtube_1080p` preset)

### Before/after (Phase 13)

| Setup | Elapsed | Frames | Export fps | Real-time speed | Encoder | Compositor |
|---|---|---|---|---|---|---|
| Before Phase 13 (1 s, Phase 10/12) | 12.06 s | 30 | 2.49 | 0.08x | libx264 | CPU |
| Phase 13, 1 s (`--export-seconds 1`) | 0.838 s | 30 | 35.78 | 1.19x | h264_nvenc | GPU |
| Phase 13, 10 s (`--export-seconds 10`) | 7.359 s | 300 | 40.77 | 1.36x | h264_nvenc | GPU |

The 1 s row includes the first-time hardware-encoder probe overhead
(~167 ms measured for the lazy H.264 probe in `planVideoEncoder`; the full
9-encoder probe for the GUI takes ~2.3 s once per process). The 10 s run
amortizes it: **40.77 fps / 1.36x real time** (an earlier repeat on the same
machine measured 45.38 fps / 1.51x, 6.610 s), so the Phase 13D target of
**>= 30 fps at 1080p with 3 layers is met** (40.77-45.38 fps across runs).
Equivalently, seconds of wall time per second of video dropped from 12.06 s
to 0.74-0.84 s (~14-16x faster).

### Detailed measurements (this machine, fresh runs)

| Metric | 1 s auto | 10 s auto | 5 s software | 1 s `--force-cpu` |
|---|---|---|---|---|
| Elapsed | 0.838 s | 7.359 s | 3.968 s | 13.408 s |
| Frames | 30 | 300 | 150 | 30 |
| Export fps | 35.78 | 40.77 | 37.81 | 2.24 |
| Real-time speed | 1.19x | 1.36x | 1.26x | 0.07x |
| Video encoder | h264_nvenc | h264_nvenc | libx264 | h264_nvenc |
| Compositor | GPU | GPU | GPU | CPU (forced) |
| CPU usage (process avg) | 1.75 cores | 2.20 cores | 4.56 cores | 1.99 cores |
| Peak working set | 350.9 MB | 351.8 MB | 758.8 MB | 413.3 MB |
| GPU utilization (NVML avg) | 29.4% (8 samples) | 37.6% (68 samples) | 30.6% (36 samples) | 0.7% (122 samples) |

Notes on the four runs:

- **auto + GPU compositor** picks `h264_nvenc` (NVENC). The encoder probe is
  lazy: only `h264_nvenc` is opened/dated-test-encoded first; QSV/AMF are
  not probed unless needed or unless the GUI asks for the full table.
- **software encoder** (`--encoder software`) uses libx264 on the same GPU
  compositor and still exceeds 30 fps (37.81 fps), at the cost of ~2x the
  CPU cores and working set (x264 lookahead buffers).
- **`--force-cpu`** keeps the hardware encoder but forces the CPU
  compositor, which dominates (~13.4 s vs ~0.84 s for 1 s): the CPU
  compositor is ~18x slower than the GPU path and remains the bottleneck
  whenever it is selected (e.g. GL initialization failure). The old
  ~12.06 s per 1 s baseline is reproduced within run-to-run variance.
- At 40.77 fps the per-frame budget is 24.5 ms (30 fps needs 33.3 ms).
  GPU utilization is only ~38% and the process uses ~2.2 cores, so no
  single unit is saturated: the remaining cost is split between the
  single-threaded OpenGL submit/readback loop (3-deep PBO ring, one
  context) and NVENC feeding/muxing. Going substantially faster would
  need parallel GL contexts or avoiding the readback upload, which is not
  required for the 30 fps target.

## Notes

- The GPU compositor renders offscreen, reads the frame back to RGBA8 via a
  3-slot PBO ring and hands it to the existing preview/export interfaces.
  Readback is included in the numbers above. Export pipelines up to 3
  frames in flight and can hand `AV_PIX_FMT_RGBA` frames straight to NVENC
  (no CPU swscale pass).
- Export runs as a 4-stage thread pipeline (render thread -> bounded frame
  queue -> video encode thread -> bounded packet queue -> mux thread, with
  a parallel audio mix/encode thread), and retries the next encoder
  candidate on a mid-job hardware encoder failure.
- Golden-image tests compare GPU output with the CPU reference within a
  documented tolerance (max channel diff <= 4, mean <= 1.0); Phase 13 adds
  an end-to-end export golden test across the full compositor branch set.
- Reproduce: `build/win-full/vier_bench.exe [--export-seconds N]
  [--encoder auto|software|<ffmpeg name>] [--rate-control auto|vbr|cbr|cq]
  [--force-cpu]` (add `--no-export` to skip the encode). The export table
  prints elapsed, frames, fps, real-time speed, encoder, compositor, CPU
  usage, peak working set and GPU utilization (NVML if available).
- Hardware coverage on this machine: `h264_nvenc`, `hevc_nvenc`,
  `h264_qsv`, `hevc_qsv` passed the encoder probe (open + test-frame
  encode). End-to-end export was exercised with `h264_nvenc` (benchmark
  and export tests), `h264_qsv` (mid-job fallback test) and `libx264`
  (software encoder runs); `hevc_nvenc`/`hevc_qsv` end-to-end HEVC export
  was not run, and `av1_nvenc`, all AMF encoders and all AV1 hardware
  encoders are unavailable here and recorded as not run.
