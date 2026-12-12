# Performance contract and measured result

Target: warmed p95 frame interval ≤16.7 ms on the review device. **Balanced passed the five fixed-pose measurements, but a descent window reached 17.9 ms. High missed the target in two poses. Sustained 60 fps is not established.**

Current source: revision 2 terrain correction. Apple M3 Max, 30 GPU cores; headed Chromium 151.0.7922.34 using Metal/WebGPU. Viewport 1920 × 1080, device pixel ratio 1. High integrates 40 cloud samples at **1920 × 1080**; Balanced integrates 24 samples at **1632 × 918**. GPU durations are timestamp-query measurements, separate from browser frame intervals.

| Pose | High frame p95, ms | High GPU p95, ms | Balanced frame p95, ms | Balanced GPU p95, ms |
|---|---:|---:|---:|---:|
| Orbit | 9.7 | 7.6 | 9.2 | 5.6 |
| Limb | 9.9 | 5.1 | 9.1 | 5.7 |
| Night | 21.3 | 21.6 | 8.8 | 8.3 |
| Weather | 10.0 | 4.8 | 9.1 | 6.1 |
| Surface | 17.9 | 18.9 | 9.0 | 6.0 |

Balanced's actual 25-second animated insertion was sampled once per second without recording or screenshots. Its rolling frame p95 windows ranged from **9.0–17.9 ms**. Those overlapping windows are not a single full-run percentile. The high-quality video capture's final 600-frame window reported **20.7 ms p95**; encoding and screenshots add overhead. Never compare that number directly to the recording-free benchmark as a controlled optimization result.

Method: high still poses warm for 1.5 s, then sample 3.5 s with a screenshot at the end. Balanced/Performance warm for 2 s, then sample 4 s with no captures. Metrics retain up to 600 samples. Frame intervals of one second or longer are omitted by the prototype counter, so it cannot establish worst-stall or cold-start behavior. The desktop's other workloads, thermal state and power state were not controlled. There are no repeated-trial confidence intervals, cross-GPU results or proven mobile GPU budget. The mobile check tests layout only.

Raw evidence: [current pose/integration report](../evidence/revision-2/report.json), [current practical-quality benchmark](../evidence/revision-2/performance.json). Earlier packets are preserved under `evidence/final/`; differing runtime conditions mean between-run changes cannot be assigned entirely to the renderer correction. Native shader validation returned no diagnostics in [the recorded validator output](../evidence/shader-validation-revision-2.json).

The production worker generated seed 1847's 2048 × 1024 macro atlas in about 1.99 s. Returned geology and population buffers total 40 MiB. This excludes temporary generation arrays, the browser and GPU allocations. Regeneration is asynchronous and the prior planet remains resident until replacement.

## Work allocation and remaining bottlenecks

Geography is built off the main thread once per seed. Maps stay on the GPU; weather advances independently at a lower rate. Terrain search, atmosphere and cloud samples have explicit limits. The practical quality settings trade resolution and sample count for time; there is no hidden adaptive resolution or fixed FPS cap.

The full-screen terrain search uses a seven-iteration bracket refinement after a detected crossing, but its expanding search is not conservative at grazing angles. It can miss narrow terrain features and cannot represent overhangs. A bounded hierarchical terrain renderer with shared collision data is the production path, not a larger ray-iteration number.

The initial allocation (terrain 4 ms, clouds 6 ms, atmosphere/composition 2 ms, browser/UI 3 ms) was an estimate. Current GPU instrumentation measures the combined planet pass, not those components independently. Do not present the initial allocations as measured costs. Per-pass profiling, complete timestamp export, cold traversal, cache pressure and representative GPUs remain required before a production decision.
