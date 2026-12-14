# Planet Compiler Unreal host

An Unreal Engine 5.8 editor adapter for the portable material-history laboratory. It starts the standalone compiler outside the game thread and returns validated JSON through local MCP. Completed global and regional histories have transient diagnostic views. A separate terrain view builds a bounded hierarchy from one regional snapshot and publishes matching display/collision geometry. The five strip cases remain available: spreading, subduction, collision, transform and rift.

The project is separate from Legion and enables Epic’s experimental `ModelContextProtocol`, `AllToolsets`, `ToolsetRegistry` and `ProceduralMeshComponent` plugins. From the repository root, build the portable Release executable and start the editor through the project scripts:

```sh
python3 scripts/doctor.py
cmake --preset release
cmake --build --preset release
ctest --preset release
scripts/build-unreal.sh
scripts/launch-unreal.sh
```

The scripts select Xcode for their own process and bind MCP to `127.0.0.1:8765`. Keep that binding local. On startup, the Output Log contains `PlanetCompilerHost ready: bounded portable compiler tools, transient global-history globe and regional catchment inspection.` The read-only console command `PlanetCompiler.HostStatus` repeats the host scope.

## Build scope

The `PlanetCompilerHostEditor` target is the supported development target. The module is declared `Editor` with `PostEngineInit` loading so the editor toolset subsystem exists before registration. This ordering was required by live startup verification. A Game target remains in the scaffold, but no cooked application or project planet map is implemented.

The phase-five host links `build/core-release/libplanet_core.a` for cheap selection and evaluation against an immutable view catalog. Its private worker still invokes the fixed repository executable `build/core-release/planet-core` for complete compilation; algorithms and deterministic tests remain in [the portable core](../../core/README.md). The build script rebuilds the Release library and CLI before Unreal. `PLANET_CORE_ROOT` is a build-only override for an isolated core worktree; it does not provide an MCP executable override. Process launch, pipe reads, source/catalog preparation, complete result validation and geometry preparation occur outside the game thread. The adapter exposes no executable, shell command or output-path override through MCP.

## World Engine detail shader

The `PlanetCompilerShaders` runtime module loads at `PostConfigInit`, maps `/PlanetCore` to `engine/core/shaders`, and declares `FDetailTileCS` (`/PlanetCore/DetailTile.usf`). `PlanetDetailGpu::RunTiles` uploads packed tile frames and per-vertex inputs through RDG, dispatches 8 × 8 groups per tile, and reads the heights back. The console command `PlanetCompiler.DetailGpuCheck` bakes the core's detail fixture, runs it on the editor's GPU, checks it against the double reference (strict: the C++ float mirror to 0.1 mm from level 16; loose: reference limits only, for compilers that contract float maths), times a 4,096-tile batch, and writes `Saved/PlanetDetailGpuCheck.json`. It changes no planet.

## Lit terrain spike (experiment)

`PlanetCompiler.LitTerrainSpike <master.lwm> [level=11] [tiles=12] [lat lon] [sun elevation=5] [options]` builds a patch of World Engine terrain (lat -999 picks the strongest mountain belt) as ray-traceable dynamic meshes, under Unreal's own Sky Atmosphere, sky light, volumetric clouds and a sun with the Sun's 0.53° disc and ray-traced shadows. It hides the open level's own sky, sun, fog and landscape while it runs and writes `Saved/PlanetLitTerrainSpike.json`. Nothing is saved to the level. Options: `near` (eye just above the summit), `sunyaw=<deg>` (direction the sunlight travels, relative to the view; default 150), `shadowmap` (shadow maps instead of ray tracing: the light's own setting overrides `r.RayTracing.Shadows`), `probe` (3 km pillar), `eyedrop=<m>`, and `levelsun`, `plainspawn`, `noatmosun`, `nosky`, `noskylight`, `nocloud` for bisection, and `region=<height.f64>` (with `regionspacing=<m>`, default 53) to add an eroded region from `planet-erode`, centred on the patch. Set `r.RayTracing.NonBlockingPipelineCreation 0` before comparing, or the editor may draw the non-ray-traced fallback while its ray-tracing shaders compile.

## Compiler tool contract

The registered toolset is `PlanetCompilerHost.PlanetCompilerTools`. Tool argument names follow the MCP schema:

| Tool | Arguments | Result |
|---|---|---|
| `StartCompile` | `scenario="spreading"`, `seed="1847"`, `steps=20`, `dtMyr=0.5`, `cells=16` | Starts one job and returns its `job_id` and state. |
| `StartGlobalCompile` | `recipe="mixed"`, `seed="1847"`, `subdivisions=1`, `steps=20`, `dtMyr=1` | Starts one prescribed spherical history; recipe is mixed, static or rigid. |
| `GetCompileStatus` | `jobId` | Returns state, elapsed runtime, result length and any failure. |
| `GetCompileResult` | `jobId`, `offset=0`, `maxChars=16384` | Returns one completed-result page with `data`, `next_offset` and `done`. |
| `CancelCompile` | `jobId` | Requests cancellation; poll status for worker acknowledgement. |

Use Epic’s `call_tool` discovery entry point after initializing an MCP session. For example, these are the parameters of a `tools/call` request:

```json
{
  "name": "call_tool",
  "arguments": {
    "toolset_name": "PlanetCompilerHost.PlanetCompilerTools",
    "tool_name": "StartCompile",
    "arguments": {"scenario": "rift", "seed": "1847", "steps": 20, "dtMyr": 0.5, "cells": 16}
  }
}
```

Epic’s tool registry returns the tool’s JSON string in `returnValue`; decode that string to read `ok`, `state` and `job_id`. Concatenate result `data` in offset order until `done` is true to reconstruct the original compiler JSON. Pages contain at most 32768 characters.

Only one job can run at a time. An accepted new start expires the previous job ID and result and clears both owned diagnostic displays. Invalid or busy starts preserve them. States are `running`, `completed`, `failed`, `timed_out` and `cancelled`. A failed, unfinished, cancelled or expired job never exposes history data. Cancelling a terminal job leaves its state and completed output intact.

For strip histories, the adapter accepts 1–128 steps, 2–64 initial cells, finite intervals of 0.001–5 Myr, and at most 100 Myr total duration. Its seeds allow 1–64 ASCII letters, digits, underscores or hyphens, a narrower transport contract than the standalone CLI. Each worker has a 30-second deadline, an 8 MiB strip / 16 MiB global/regional stdout cap and a 64 KiB stderr cap. On this Mac host, cancellation/timeout permits a short SIGTERM grace period, escalates to SIGKILL if needed, and avoids waiting indefinitely on a running process.

Global bounds are subdivisions 0–2 (20/80/320 cells), 1–32 output steps, finite intervals of 0.001–1 Myr, and at most 7000 cell snapshots. Start does not build a mesh. Only supported, correctly typed envelopes matching the requested recipe are published. The global validator checks mesh counts, unit directions, outward source winding, spherical areas, closed edge incidence, snapshot times, material references, boundary coverage and finite typed ledgers. This is an adapter contract, not a scientific acceptance test; the portable tests and independent executable checks establish measured numerical properties. See [the strip model](../../docs/MODEL.md) and [global integration contract](../../docs/GLOBAL-CONTRACT.md).

## Recorded global display

| Tool | Arguments | Result |
|---|---|---|
| `ShowGlobe` | `jobId`, `snapshotIndex=0`, `mode="plate"` | Creates or updates the owned globe from a completed global job. |
| `ScrubGlobe` | `displayId`, `snapshotIndex`, `mode` | Applies one cached recorded epoch and stops playback. |
| `GetGlobeStatus` | none | Reports native display identity, epoch, revision, counts, actual mesh color hash and diagnostics; `visible=false` when absent. |
| `ClearGlobe` | `displayId` | Removes only the exact owned display. |

Mode is `plate`, `age` or `thickness`. Show places a 1000 cm radius globe 4000 cm ahead of the active editor camera and preserves selection and camera position. Select its actor in the Outliner to use Details controls: Snapshot Index, Mode, Playback and playback rate, Focus Globe and Reset History. Playback cycles recorded snapshots at up to 10 frames per second; it never advances the compiler. A dedicated editor ticker schedules playback even when the editor throttles background viewports, without changing that throttle or registering a second actor tick. Age and thickness use a fixed scale across the complete history, reported in Details/status.

The source uses right-handed coordinates; the display maps `(x,y,z)` to native `(x,-y,z)`. It duplicates three vertices per cell and uses the engine's preloaded opaque unlit vertex-color material with identical explicit color conversion during create/update. The flat render triangles approximate spherical scientific cells. Opaque, depth-tested face ribbons follow the actor transform along each shared chord: cyan divergent, red convergent, yellow transform and gray stationary boundaries. They bypass the editor debug compositor, which otherwise displays hidden edges as dotted fragments. They represent differences in dominant ownership; mixed material fractions and unresolved/roundoff corrections remain visible in Details/status.

Display identity is tied to the exact completed job and recipe. Invalid indices, modes, stale IDs, non-global jobs and mutation during PIE are rejected. New accepted compilations, world cleanup and host shutdown clear ownership and remove the view's named realtime override. The actor and components are transient and editor-only, with no collision or saved map/material assets. The display is a coarse numerical diagnostic; it does not establish sharp geological interfaces, terrain, weather, collision or visual fidelity.

## Recorded regional catchment

`StartRegionCompile(parentJobId, parentSnapshotIndex, anchorCellId=-1, caseName="mountain-coast", resolution=32, widthM=32000, steps=20, dtYears=250)` captures the exact completed global parent's full recipe and chosen epoch before expiring that result. It replays that full global request on the bounded worker. Anchor `-1` selects the highest continental fraction, with ties resolved to the lowest cell ID. Cases are `mountain-coast`, `closed-basin`, `lake-spill` and `plane`; resolution is 16/32/64 **quads**, width 8000–64000 m, steps 1–32 and interval 0.001–250 years, with at most 40000 node snapshots. The same status, paging and cancellation tools apply. The 30-second deadline includes replay, validation and immutable render-buffer preparation.

| Tool | Arguments | Result |
|---|---|---|
| `ShowRegion` | `jobId`, `snapshotIndex=0`, `mode="elevation"` | Creates or updates the owned regional inspection patch. |
| `ScrubRegion` | `displayId`, `snapshotIndex`, `mode` | Applies a recorded epoch and stops playback. |
| `GetRegionStatus` | none | Reports source provenance/frame, inspection transform, actual mesh hashes/counts, color ranges, water/solid ledgers and lake diagnostics. |
| `QueryRegionSurface` | `displayId`, `eastM`, `northM` | Returns exact triangle ID, barycentric weights, source local/planet point, triangle normal and native world point. |
| `ClearRegion` | `displayId` | Clears only the exact owned transient patch. |

The native patch is a separate diagnostic placement at physical scale: source local `(east,north,up)` meters map to native `(100*east,-100*north,100*up)` centimeters. Its fixed inspection translation is `(0,0,10000000)` cm; show/scrub leave camera and selection unchanged, while explicit Focus Region immediately targets the ground bounds. Source planet position is `origin + east*x + north*y + up*z`; the reported source origin is the chosen parent cell at the source planet radius. Ground elevations use the local tangent-plane datum. Show does not provide orbit-to-ground continuity. Details exposes the recorded snapshot, elevation/drainage/sediment modes, playback rate, Play, Reset History and an explicit Focus Region action. The same editor ticker proven by the globe schedules regional playback.

The ground component uses the exported fixed diagonal triangles and actual recorded elevations. Height queries read those same native section vertices and indices, choose the lowest containing triangle ID on shared edges (barycentric tolerance `1e-10`), and apply the component's actual inspection transform. They reject points outside the square. No bilinear surface, vertical exaggeration, Chaos collision, streaming or traversal acceptance is implied. Default actor scale is one; user edits to the actor transform are exposed separately in status.

Elevation and sediment thickness use fixed linear history-wide color ranges; drainage uses a fixed `log1p` discharge range. Flow ribbons mark receiver connectivity, not physical channel width. Opaque lake water covers only fully wet triangles inside the declared lake mask; partial shoreline triangles are omitted. Coastal water clips actual triangles incident to the explicit ocean boundary against recorded sea level and stays inside the patch. Neither rendered water volume represents finite reservoir storage; that storage comes from the discrete lake ledger. Ground, water and flow components all use the preloaded unlit vertex-color material, ordinary depth testing and disabled collision.

Regional validation checks strict scalar types, parent provenance, the fixed grid/diagonals and nodal areas, finite native buffers, material-derived elevations, routing rank/edge descent, reservoir geometry and storage, physical inventory/ledger closure, and accepted/retried work budgets before publication. It is not an independent reimplementation of every scientific equation or recipe hash. The independent portable verifier and live paged-result comparison provide separate evidence. See [the regional contract](../../docs/REGION-CONTRACT.md).

Ground status signatures read actual native CPU section buffers. `color_hash` is FNV-1a64 over RGBA bytes. `vertex_hash` uses UTF-8 lines formatted `%.6f,%.6f,%.6f\n` in native centimeters; `triangle_hash` uses one unsigned decimal index per line, preserving source triangle order. Unreal performs its normal float GPU upload; queries use the same double CPU vertices submitted to that upload. `lake_water_triangle_count` and `coastal_water_triangle_count` distinguish the two documented water reconstructions.

## Regional terrain with shared collision

The separate registered toolset is `PlanetCompilerHost.PlanetTerrainTools`. Start from a completed regional job. Terrain preparation captures the selected snapshot and full regional provenance before starting its own worker; subsequent compiler jobs cannot change that captured source. It does not alter the hydrology history or add physical detail.

| Tool | Arguments | Result |
|---|---|---|
| `StartTerrainBuild` | `regionJobId`, `snapshotIndex=0`, `selection="mixed"`, `maxErrorM=10`, `pinEastM=0`, `pinNorthM=0`, `pinRadiusM=0` | Starts bounded external preparation from the exact cached snapshot. |
| `GetTerrainBuildStatus` | `jobId` | Reports preparation state, output length, elapsed time and failure. |
| `GetTerrainBuildResult` | `jobId`, `offset=0`, `maxChars=16384` | Pages completed terrain JSON, at most 32768 characters per page. |
| `CancelTerrainBuild` | `jobId` | Cancels preparation or suppresses publication of that job's pending cook. |
| `ShowTerrain` | `jobId`, `mode="elevation"` | Starts one collision cook; returns the display identity for status polling. |
| `GetTerrainStatus` | `displayId` | Reports active/pending identities, collision readiness, counts, transform, timings and source-error bounds. |
| `QueryTerrainSurface` | `displayId`, `eastM`, `northM` | Queries the active uploaded triangle surface and its original source reference. |
| `TraceTerrainSurface` | `displayId`, `eastM`, `northM` | Returns an actual engine collision hit/no-hit with display/collision revision identities. |
| `ProbeTerrainSurfaces` | `displayId`, `pointsJson` | Pairs actual queries and traces for 1–256 `[east,north]` coordinates; input at most 32768 characters. |
| `GetTerrainMesh` | `displayId`, `offset=0`, `maxChars=16384` | Pages actual uploaded geometry with active source/display/collision identity. |
| `ClearTerrain` | `displayId` | Invalidates publication and removes only the owned terrain display. |

Selections are `coarse`, `mixed`, `finest` and `error`. Error selection uses vertical metres against the original finest source; a positive pin disk forces intersecting leaves to finest detail. Resolution remains 16/32/64 source quads. A 32-kilometre patch at 64 quads still has 500-metre sample spacing. Explicit shared-edge stitches join mixed tiles; the hierarchy supplies no finer scientific landforms.

One preparation or collision cook is accepted at a time; busy requests are rejected instead of queued. The worker invokes the fixed Release compiler, enforces a 30-second deadline and 8 MiB output cap, validates all hierarchy masks and prepares immutable buffers off the game thread. `ShowTerrain` uses an owned `UBodySetup::CreatePhysicsMeshesAsync` cook. Rendering components keep their own collision disabled; a dedicated collision component cooks the same once-quantized float vertices and triangles. This avoids the stock procedural mesh editor path's synchronous cook.

The prior complete surface remains visible, queryable and collidable while a replacement cooks. Only a successful, current cook publishes the new render buffers, collision body and query identity together. A first pending show can have no active surface. Cancellation, clear, stale completion and world cleanup invalidate publication. A running Chaos cook is not guaranteed to stop immediately; its objects remain safely owned until completion, and the one-cook bound still applies. Poll `GetTerrainStatus` before assuming the requested revision is active.

Terrain placement is the fixed inspection translation `(0,0,10000000)` cm, with unit actor scale and source-to-native mapping `(100*east,-100*north,100*height)`. It is a separate planar inspection location, not the parent globe position. Queries and traces expose their actual component transforms. Unsupported actor or child-component translation, rotation, scale and absolute-transform edits reject; tiny unsupported edits are not silently accepted as agreement. Show/status/query/mode changes preserve the camera, selection and level dirty state; explicit Focus Terrain moves the camera.

Details offers elevation, tile-detail and source-error colors. These modes recolor an already committed mesh and do not compile or cook from a property setter. Switching hierarchy selection or snapshot is an explicit new build/publication, with a discrete transition. `QueryTerrainSurface` reads actual uploaded buffers; `TraceTerrainSurface` calls the owned collision component's real vertical ray test. Its `revision_id` names the display and `collision_revision_id` names the cooked record. Source approximation error and the 0.02-metre collision/display tolerance remain separate. No whole-globe streaming, geomorphing, physics traversal or photographic acceptance follows from this diagnostic. See [the terrain contract](../../docs/TERRAIN-CONTRACT.md).

## Camera following

Phase five adds the following tools to `PlanetCompilerHost.PlanetTerrainTools`. Native automation passes 28/28, and the bounded live, control and sequence evidence passes the phase-five checker. The phase-four results below retain their original scope; human visual and production acceptance remain open.

| Tool | Arguments | Result |
|---|---|---|
| `StartTerrainTracking` | `displayId`, `maxErrorPx=1.5`, `mergeRatio=0.7`, `pinRadiusM=0` | Retains the displayed source and binds the current perspective level viewport; returns `tracking_id`. |
| `GetTerrainTrackingStatus` | `trackingId` | Reports observed/accepted/desired state, committed error/readiness, pending work, counters and timings. |
| `StopTerrainTracking` | `trackingId` | Stops observation-driven work and invalidates pending publication while preserving the complete terrain. |
| `GetTerrainTrackingLog` | `trackingId`, `offset=0`, `maxChars=16384` | Freezes a bounded log at offset zero and returns coherent pages with snapshot identity/hash. |

Start requires an existing complete supported terrain with active collision and a stable perspective viewport. Details exposes **Start Following**, **Stop Following**, Tracking Id and Following State. Those buttons use the default policy. Choose a custom policy through MCP on an explicit new start: target 0.01–64 px, merge ratio 0.1–0.95 and pin radius 0–source width in metres.

An actual view-family submission supplies the initialized pre-AA projection with zero temporal jitter, constrained pixel rectangle and source-converted camera basis. The controller never synthesizes a view from field of view, forces viewport draws or changes realtime/background throttle settings. The bound viewport remains fixed for the session. The source remains the originally displayed immutable snapshot even when its regional compiler job expires.

One preparation or cook may run with one coalesced newest camera request. A newer camera does not cancel an accepted same-session operation. A changed partition invokes `compile-terrain-view` and complete off-thread validation before shared render/collision publication; the same partition reuses the actual active identity, including a legacy preset revision. Manual build/replacement rejects while following owns the terrain pipeline. Clear stops following first. Stop, PIE, source/actor/world/viewport loss and unsupported projection/transform invalidate publication; an already running cook continues occupying its slot until drained.

Readiness refers to the actual committed surface under the latest observed view. It requires a fresh observation (at most 500 ms), a supported transform and valid collision with matching source/revision, an in-budget bound and satisfied pin. Pending work can leave the old surface over budget; near-plane intersection or the upload-error floor may leave finest detail unresolved. The latest explicit color choice survives publication. Stop preserves the current surface, and Focus Terrain remains an explicit camera action.

Use `last_completed_job_id` to retrieve a completed view-plan result through the existing build status/result tools; its own `plan_id` and `view_transfer` identify the accepted camera. Do not pair a completed output with a newer desired camera. Only one completed serialized view result is retained, not a mesh/cook history. Logs retain at most 256 rows and one frozen snapshot at most 8 MiB. The [following runbook](../../docs/TERRAIN-FOLLOWING.md) explains reading status, paging a stable log and diagnosing stale observations.

## Verification

UE 5.8.2 compiled and loaded the adapter with Xcode 26.1.1 on 2026-09-10. The live [MCP verification report](../../evidence/phase-1/mcp-compiler.json) records 59 passing checks and byte-for-byte equality between all five paged Unreal results and the standalone compiler. From the repository root:

```sh
planet_host_run="$(mktemp -d /tmp/planet-host-checks.XXXXXX)"
python3 scripts/verify-native-tests.py --output "$planet_host_run/native-tests.json"
python3 scripts/verify-mcp-compiler.py --output "$planet_host_run/mcp-strip.json"
python3 scripts/verify-terrain-mcp.py --output "$planet_host_run/terrain" --capture
```

Run the verifier when no other compiler client is active; it consumes the most-recent-job slot. The [native automation report](../../evidence/phase-1/native-tests.json) records 9/9 passing tests. To repeat them, use Unreal’s `AutomationTestToolset` → `RunTestsByFilter` with `filterExpression` set to `StartsWith:PlanetCompiler.Adapter`.

The automation cases exercise TERM-ignoring children, cancellation, deadlines, stdout/stderr overflow, malformed JSON, invalid scalar types, compiler exit failure and public busy/cancel/stale-ID behavior. Fixed Python fixtures call the same private worker; they cannot be selected through MCP. Test polling is latent and does not block the game thread. The saved run retains one engine `r.MotionVectorSimulation` render-thread warning.

The [setup report](../../evidence/setup-report.json) is preserved as historical setup evidence. The [interactive evidence board](../../evidence/phase-1/proofboard.html) describes the first controlled laboratory only. Phase-two global validation and native captures are tracked separately under `evidence/phase-2/`; phase-one reports do not certify later displays. Three additional native tests use the `StartsWith:PlanetCompiler.Global` filter: typed geometry corruption, actual display lifecycle, and latent playback advancement through the real editor scheduler. Run tests with no active job or existing owned display so user-owned inspection is preserved.

Historical regional additions use `StartsWith:PlanetCompiler.Region` for `Contract`, `DisplayAndQuery` and `ScheduledPlayback`; the last test waits for actual editor scheduling and never calls the actor tick manually. The adapter suite also includes regional TERM-ignoring cancellation and malformed-schema worker cases. The completed phase-three suite had 17 tests; its native results and visual evidence remain under `evidence/phase-3/`.

The phase-four suite contains 24 tests, including actual terrain cooking, publication, collision queries, transform guards and lifecycle rejection. The final incremental native build on 2026-09-12 completed three compile/link actions in 9.56 seconds; all 24 tests passed in 11.40 seconds after a clean editor restart. The [final live run](../../evidence/phase-4/native-final/report.json) passes 1,837 checks across 12 byte-equal outputs and 12 uploaded meshes, with 13,200 real engine probes, 12,992 distinct. Maximum measured collision/display disagreement is approximately `1.758e-6` m; explicit world-space positions pass the 0.02 m gate.

Eight [actual control checks](../../evidence/phase-4/ui-controls.json) pass: Detail, Error and Elevation mode choices preserve the committed mesh/collision body, leave the level clean without pending work, and explicit Focus Terrain immediately moves the camera while preserving the selected actor. A real query/trace after focus has zero recorded world-position difference. The editor ends outside PIE with no open assets and its temporary observer removed. All 12 final 2027×1090 captures pass [independent original-pixel inspection](../../evidence/phase-4/ui-review.json), with no visible internal openings. Always send reruns to new folders, and run native tests in a clean, idle editor before display-producing verifiers. Build success, collision consistency, static visual inspection and human acceptance remain separate evidence claims; human acceptance is pending.

Phase five adds `PlanetCompiler.Terrain.ViewContract`, `TrackingLog`, `FollowingLifecycle` and `CameraPathContract` to the preceding 24 native tests. They exercise projection acquisition and rejected profiles, coherent bounded paging, actual submissions through the real worker/cook lifecycle, camera cuts while the old surface is pending, reuse, cancellation, camera-path ownership/guards and owned-state cleanup. The final clean editor run passes [28/28 in 12.57 seconds](../../evidence/phase-5/native-tests-camera-path-final.json). The earlier failed projection run, fixture crash and superseded timing/audit attempts remain retained. The [final live record](../../evidence/phase-5/native-live-camera-path-final/report.json), actual controls and independent original-pixel review pass the bounded phase-five gate; follow the [phase-five acceptance contract](../../docs/INTENT-PHASE5.md) before making a broader visual or performance claim.

## Primary references

- [Epic: Unreal MCP](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)
- [Epic: Unreal Engine modules](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-modules)
- [Epic: build targets](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-build-tool-target-reference?lang=en-US)
