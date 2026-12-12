# PlanetCompiler measurement and workload limits

Updated 2026-09-12. Review machine: Apple M3 Max, macOS, Unreal 5.8.2. Companion: [RENDER.md](RENDER.md).

## Runtime targets

The broader production target remains at least 60 fps at actual 1920×1080, without a project-imposed low frame cap. There is no measured production GPU budget or weakest-supported-hardware claim for this editor scaffold. Browser compositor budget estimates do not transfer to this native host.

Phase four adds one bounded hierarchy/collision revision over an existing regional patch. It does not add lighting, weather, streaming or post passes. No production GPU pass timings have been measured. Record preparation, collision cook, publication, query/trace duration and MCP latency separately from frame/GPU time; a fast request is not proof of responsive rendering.

Phase five adds explicit camera following over that same finite source. It has no new render passes or physical samples. Its bounded live and measured-readiness acceptance is complete; none of the observations below predicts production frame cadence.

## Enforced resource bounds

| Terrain operation | Bound | Release behavior |
|---|---|---|
| Source transfer | 16/32/64 quads; 8–64 km width; 512 KiB source text | Reject invalid or oversized input before publication |
| Hierarchy | Four-quad tiles; at most 341 hierarchy records, 256 leaves, 4225 source vertices and 8192 finest triangles | Explicit finite selection; no unbounded refinement |
| Preparation worker | One job; 30-second deadline; 8 MiB stdout; bounded diagnostics and cancellation | Failed work exposes no partial successful result |
| Terrain result and uploaded-mesh paging | At most 32768 characters per page | Identity-aware completed/active results only |
| Collision | One owned asynchronous cook; no pending queue | Reject busy replacement; preserve the old complete surface |
| Publication | Cached bounded mesh upload and collision registration on game thread | Publish display/collision/query identity together after a current valid cook |
| Query/trace batch | 1–256 coordinate pairs; at most 32768 input characters | Reject malformed/outside/stale/unsupported-transform input |
| Collision/display agreement | At most 0.02 m against the actual uploaded surface, including world-space hit positions | No pass inferred from cook completion alone |
| Source approximation | Requested vertical metres plus declared numerical margin for error selection | Refine newly exposed children and preserve any finest-detail pin |

Cancellation suppresses a pending collision publication; it does not guarantee immediate preemption of an already running Chaos cook. Native memory peaks, full scene frame time and production streaming stress remain unmeasured. Source approximation and collision/display disagreement are different errors: the 2 cm agreement gate does not make a coarse tile 2 cm accurate to the finest source.

## Camera-following bounds

| Operation | Bound and reporting |
|---|---|
| View ownership | One existing complete terrain/source and one bound perspective level viewport/world; no automatic rebinding |
| Observation | Actual render submissions only; 64–8192 pixels per output dimension; supported unjittered projection and default numeric profile |
| Planning | Immutable catalog prepared once off-thread; at most 341 tile bounds per cheap selection/evaluation; admissions at least 200 ms apart |
| Pending work | One preparation or one cook, plus only the newest desired camera descriptor; newer views do not repeatedly cancel accepted work |
| Pixel policy | Target 0.01–64 px, merge ratio 0.1–0.95, optional finest pin radius 0–source width; no extra samples or side-frustum culling |
| Fresh readiness | Latest observed view at most 500 ms old, supported transform, valid matching collision, committed bound within target and pin satisfied |
| Telemetry | At most 256 submission rows plus dropped count; one frozen log snapshot at most 8 MiB; pages at most 32768 characters |
| Completed output | One retained completed view-plan JSON at most 8 MiB with its own job/plan/accepted-view identity; no cooked-revision history |

The 200 ms admission interval is an upper limit of five accepted planning opportunities per second, not a promised update rate. A background viewport may submit no new views; the controller never forces a draw or changes editor throttling. Pending compilation and an unpreemptible cook can add latency. Same-partition observations reuse the actual active revision and do not initiate a cook.

`prepare_ms`, `cook_ms`, `apply_ms` and `catalog_ms` are separate elapsed observations. Cook time includes completion scheduling rather than measuring only Chaos CPU work. `last_publication_age_ms` and `observation_age_ms` distinguish old geometry from old camera evidence. `over_budget_ms` counts consecutive evaluated unmet submissions only when each observation gap is at most 500 ms; it freezes on stop/staleness and restarts after a longer gap. It is not inferred continuous screen-visible time.

The reported pixel bound measures geometric correspondence under the recorded pinhole projection, including float upload error. It is not a rasterization or temporal-image difference. While an older partition is active, its actual bound can exceed the requested target. A near-plane intersection is explicitly unavailable; even finest detail may remain unresolved or exceed the quantization floor. Preserve these cases as unmet instead of silently treating finest as ready. The exact definitions are in [VIEW-CONTRACT.md](VIEW-CONTRACT.md).

## Historical phase-three bounds

| Operation | Required bound | Release behavior |
|---|---|---|
| Standalone compilation | Existing external-process deadline and bounded termination grace | Fail with diagnostics; never publish a partial successful region |
| Regional grid/history | Contract-limited grid, saved node records and internal work | Reject excessive requests before work |
| Result transport | At most 16 MiB output; existing bounded pages and diagnostics | Reject overflow; no truncation presented as success |
| Native surface application | Cached bounded vertices/triangles; no compilation, parsing or physics cooking | Measure actual apply time and preserve previous state on validation failure |
| Native height queries | Bounded batch against the same cached triangles | Reject out-of-domain/stale requests explicitly |
| Playback | Recorded snapshots only through the editor scheduler | Stops during PIE or invalid ownership; no compiler advancement |

## Evidence provenance

The historical [phase-two report](../evidence/phase-2/phase-report.json) records a longest global MCP request of about 1.67 seconds on this machine, 12 passing native tests and inspected diagnostic captures. That number is request latency for those calls, not a frame time or regional prediction.

Phase-four measurements remain under `evidence/phase-4/`; phase-five measurements belong under `evidence/phase-5/`, and reruns use fresh folders. Capture compilation duration, serialization bytes, selected counts, native cook/application/query/trace cost and full request timings. Following additionally records actual calibrated views, committed/accepted/desired identities, unmet observations, publication lag and bounded queue counts. Report cold/first-use observations separately and retain failures. If a bound fails, reduce the declared input envelope or fix the implementation before acceptance; do not silently lower capture resolution or omit required fields.

## Phase-five observations

The final clean editor run passed 28 native tests in 12.57 seconds. The live fixture retained 230 actual render submissions, 41 publications and 3,328 collision probes across 13 geometry cases. Independent reconstruction found a maximum collision/display disagreement of `5.2621216e-6` m. The controller retained at most one preparation/cook operation plus one desired descriptor, and the completed rapid path submitted all 56 requested poses. The saved submission sequence contains 53 unmet views, 41 pending views and 22 resolution-limited views; the maximum retained consecutive unmet duration was 0 ms under the contracted sampling definition.

Observed preparation reached about 332.44 ms, cook about 2.71 ms, apply about 0.113 ms and catalog construction about 17.97 ms in the retained statuses. These are sampled fixture intervals with editor scheduling, not CPU-only costs, GPU frame times or a production latency guarantee. The twelve motion stills are spaced roughly 2.67–3.34 seconds apart and cannot establish continuous smoothness or the absence of popping.

The historical final regional probe records five completed workers at 42–405 ms, including the 64-quad/8-step case at about 405 ms. The longest sampled compiler/display MCP call is 30.86 ms. All 1,771 checks pass, with 90 exact triangle queries and five byte-equal histories. These measurements describe that run on this Mac, exclude image-capture/editor-UI tool time, and establish neither sustained frame rate nor cold-start latency. The phase-three native build took 10.55 s and its 17-test run took 7.13 s. Full timings and cached apply durations remain in [the historical live record](../evidence/phase-3/mcp-region.json).

## Phase-four observations

One bounded adversarial 64-quad input, with heights near ±20 kilometres, took approximately 29–43 ms across coarse, mixed, finest and error selections. Outputs ranged from 322,151 to 844,001 bytes; the finest case emitted 4225 vertices and 8192 triangles. Its coarse source error was about 34 kilometres. These [fixture observations](../evidence/phase-4/core-cost-observations.json) are neither representative mountain-case timings nor a measured worst case or native frame time. The public portable query rebuilds/validates mutable mesh inputs; an earlier Debug 160-pair query fixture took about 23.3 seconds including build/serialization. Native interaction uses validated cached buffers instead.

The final incremental native build completed three compile/link actions in 9.56 seconds. After a clean editor restart, 24 automation tests passed in 11.40 seconds on 2026-09-12. The [final live run](../evidence/phase-4/native-final/report.json) passes 1,837 checks with 13,200 actual engine probes, 12,992 distinct, across 12 cases. Maximum collision/display disagreement is `1.7578162e-6` m in source space and `1.7578155e-6` m in world space; both are below the separate 0.02 m gate.

Across those 12 cases, native preparation took 30.45–164.43 ms, worker elapsed time was 50.49–228.54 ms, and publication application took 0.0847–0.2904 ms. Recorded cook elapsed time was 323.48–331.08 ms. That cook interval includes asynchronous completion/editor scheduling and is not a CPU-only Chaos measurement. The earlier run's shorter cook observations do not replace this final interval. Request round trips also include editor scheduling; the longest terrain-tool round trip was about 359 ms, while viewport capture reached about 1.69 s. None of these quantities is a frame time, sustained latency guarantee or production performance acceptance.

Eight actual control checks and independent inspection of all 12 original-resolution images pass. Mode changes preserve the committed mesh/collision body and trigger no new publication; a real post-focus query/trace has zero recorded world-position difference. These sampled interactions do not measure continuous motion or frame cadence. The earlier `native-run/` evidence remains preserved separately from `native-final/`; no earlier result is silently attributed to the final transform-guard source. Human acceptance remains pending.

Full multi-seed cold/warm traversal, GPU/frame timestamps, memory peaks and sustained streaming/collision stress remain future production gates described by the read-only [broader plan](../../Legion/planet-lab/docs/PRODUCTION-PATH.md).
