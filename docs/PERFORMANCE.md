# VIER Performance

Measured with `vier_bench` (see `bench/main.cpp`). Numbers are from one
machine and one run; treat them as orders of magnitude, not guarantees.
The CPU compositor is the reference implementation, the GPU compositor is
the OpenGL 4.5 path in `render/src/gpu_compositor.cpp`.

## Hardware

- CPU: Intel64 Family 6 Model 158 Stepping 13, GenuineIntel, 12 logical cores
- GPU: NVIDIA Quadro P1000, OpenGL 4.5.0 (NVIDIA 573.71)
- OS: Windows, MSYS2 UCRT64 toolchain (GCC 15.2), Release build
- Resolution: 1920x1080

## Compositing (1920x1080, 3 video layers, 30 frames)

| Renderer | mean ms/frame | fps | p50 | p95 | max |
|---|---|---|---|---|---|
| CPU | 383.40 | 2.6 | 375.32 | 412.82 | 448.62 |
| GPU | 31.57 | 31.7 | 31.54 | 34.41 | 36.94 |

The GPU path meets 1080p30 with 3 layers on average (31.7 fps); p95 frame
time is 34.4 ms (~29 fps), so occasional frames miss the 33.3 ms budget.
The CPU path is ~12x slower and is the fallback/reference, not a real-time
renderer.

## Scrub latency (random seeks, 30 samples)

| Path | p50 ms | p95 ms | max ms |
|---|---|---|---|
| CPU compositor | 378.18 | 387.19 | 391.64 |
| GPU compositor | 31.78 | 34.42 | 48.29 |
| Decode + prefetch (warm cache) | 2.27 | 3.60 | 3.60 |
| Decode (cold, one 1080p PPM) | 18.02 | - | 18.02 |

Scrubbing through the GPU compositor is under the 100 ms target
(p95 34.4 ms). Warm-cache frame lookup through the `PrefetchRing` +
`FrameCache` is ~2-4 ms, so the remaining scrub cost is compositing, not
decode.

## Export (1 s of 1920x1080 30 fps, `youtube_1080p` preset)

12.06 s for 1 s of video (12.06x real time), 30 frames, H.264 + AAC MP4.

This is comparable to the earlier Phase 9 measurement of ~13 s per 1 s of
1080p. Export still uses the CPU compositor (`ExportService`), so the
compositor dominates; switching the export worker to `GpuCompositor` is the
obvious next step (the GPU path renders the same frame ~12x faster).

## Notes

- The GPU compositor renders offscreen, reads the frame back to RGBA8 and
  hands it to the existing preview/export interfaces. Readback is included
  in the numbers above.
- Golden-image tests compare GPU output with the CPU reference within a
  documented tolerance (max channel diff <= 4, mean <= 1.0); the observed
  differences are 0-1 for the covered cases.
- Reproduce: `build/win-full/vier_bench.exe` (add `--no-export` to skip the
  encode).
