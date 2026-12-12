---
title: True-scale landmark globe
status: active
profile: personal-solo
approval: Sean requested the next planetary-scale stage with surface reference details.
---

# True-scale landmark globe

## Contract

1. Render a complete spherical test surface with a 6,371,000 m reference radius and one source metre per 100 Unreal centimetres. Report radius, altitude and the committed mesh separately from requested detail.
2. Keep recognizable, deterministic reference features attached to the sphere: broad continents and ocean basins, ridges, a crater, and metric rings around the landing site. These are authored test fixtures, not geological simulation results.
3. Preserve a complete surface across all six cube faces. Neighbouring cells use identical boundary samples and triangulate inserted edge samples; no skirts disguise cracks.
4. Refine near the camera with bounded work and finite detail. Retain the old committed surface while preparing a replacement. Report saturation, preparation and publication costs rather than implying that the pixel target is always met.
5. Keep high-precision planet positions separate from patch-local float vertices. Test orbit, descent, face edges, cube corners, poles and opposite-side relocation. Never scale the planet down for inspection.
6. Provide native controls and original captures with visible landmarks. Review real near-ground precision and transitions; still images cannot establish continuous smoothness.
7. Preserve all earlier evidence. Record measured collision coverage and performance with their limits. A global synthetic source does not establish disk/network streaming, realistic geology or a production frame budget.

## Implementation order

Portable deterministic spherical fixture and conforming adaptive mesh; precision/topology and adversarial tests; bounded native worker and view controls; live captures and measurements; evidence board and canonical handoff.

## First later-breaker

Planet-size coordinates cast directly to float lose near-ground detail. Patch origins and the camera remain double precision; only patch-relative positions cross the float upload boundary. A shared seam must also remain coincident after those independent patch uploads.

## Status

The initial full-size landmark fixture is implemented. Discrete native poses, portable topology/precision checks and stop/restart evidence are recorded in `evidence/phase-6/`. Continuous flight, transitions under load, collision, fidelity and frame-time acceptance remain open; this is not final planetary readiness. Phase-five evidence is a historical checkpoint and must not be regenerated to represent this source.

## Continuous-flight measurement increment (authorized 2026-09-26)

Sean asked for average FPS and to continue next steps. The discrete-pose run did not measure FPS. Add bounded automatic stationary/descent/edge/corner/pole routes, and measure bound-viewport render-thread callback cadence with raw timestamps and frame identities. Report average `(N-1)/(last-first)`, nearest-rank p95/p99/max frame intervals, viewport size, camera and committed-geometry positions. GPU presentation and display scan-out remain unmeasured. Preserve initial evidence; write flight results separately. No screenshot requests may drive the measured interval. A missing/short/truncated recording is a failed measurement, never a zero-FPS success.

## Resident patch reuse and scheduling measurements (authorized 2026-09-27)

Sean directed continuing through the living roadmap. This increment addresses step 1: preserve the complete committed globe while reusing only byte-equivalent geometric inputs from resident patches. Tile identity alone is insufficient: neighbour stitching can change topology. Compare origin, indices and every vertex position, normal, color and boundary key on the worker. Upload at most four new components per tick; reused components do not consume that upload quota. Publish the complete partition atomically and destroy only components absent from the replacement. This adds resident render-component reuse, not persistent tile streaming or cached compiler generation.

Record request, worker start/end, upload start and publication times, wall versus game-thread upload costs, created/reused/retired component counts and camera age/distance. Preserve baseline flights; rerun the same five routes into a new evidence folder. Accept reuse only if unchanged partition geometry retains component identities, changed seams are not reused, counts/bounds hold, and actual native topology matches compiled geometry. Report any frame-cadence regression and keep continuous visual, collision and production acceptance open.

## Sampled transition measurement (authorized 2026-09-27)

Sean requested continuing the roadmap. Before accepting continuous transitions or adding collision, measure potential geometric changes when a complete partition is published. Freeze the last actually submitted perspective camera and a 9×5 NDC ray grid; compare the old and new uploaded-precision triangle surfaces along the same rays on a bounded worker. Record publication identities, camera/frame/time, hit/miss changes, distances, maximum sampled displacement and a triangle witness for the maximum. This is a sparse geometric diagnostic, not a rendered pixel difference, whole-screen bound, collision test or continuous visual acceptance. Shading, normals and material pops are outside its verdict.

Enable the probe explicitly for diagnostic flights; at most one probe worker is in flight in addition to the geometry worker. Every publication is recorded as sampled or skipped with a reason. Keep prior flight evidence unchanged and label instrumented cadence as such. Analytic triangle/plane, nearest-hit, shared-edge, translated-origin, unchanged-mesh and invalid-input tests establish the ray query; saved evidence recomputes maxima and witness intersections. A missing or erroneous probe must not become a zero-jump pass. Read the findings before choosing a transition policy.

Measured checkpoint: Debug/Release pass 13 suites and Unreal build passed. After preserving the short corner, locked warmup and two zero-observation post-unlock failures, a fresh globe lifecycle restored recording. All five final routes validate: 477 measured replacements, zero skipped probes, 110.85 instrumented callbacks/s, longest callback interval 25.40 ms. Eighteen planted corruptions and all four retained failed recordings are rejected. Exact junction rays expose micrometre upload gaps; descent again alternates between near entry and far-side exit. Edge/corner/pole largest sampled ray-distance changes are 0.397/2.636/221.270 m; these are not vertical terrain-height changes. Native observer interruption cause remains unisolated. Follow INTENT-PHASE6-SEAMS.md next. No collision or continuous visual acceptance advances.
