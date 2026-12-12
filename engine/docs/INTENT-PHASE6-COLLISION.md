# Phase 6 — matching planetary collision

Status: scoped query-only collision implementation and native verification passed. Contact dynamics, character support and continuous visual acceptance remain open.

Authorization: continue milestone A under Sean's standing instruction. This builds on the publication-tagged surface-query interface and exact shared upload coordinates. Keep the synthetic reference globe, historical evidence and Legion unchanged.

## Outcome

The displayed planetary partition and its collision geometry refer to the same uploaded triangles and publication. A cold or failed preparation must report collision unavailable; it must not claim readiness from the authored height function. Preserve old complete render/collision data while preparing a replacement. Stale queries remain explicit.

## First later-breaker: editor cooking

Installed Unreal 5.8 `ProceduralMeshComponent.cpp:1039` enables asynchronous cooking only when `World->IsGameWorld() && bUseAsyncCooking`. This fixture runs in an editor world, so setting the flag alone would cook synchronously on the game thread. Do not use that path for terrain collision generation or modify the installed engine.

`UBodySetup::CreatePhysicsMeshesAsync` supports explicit asynchronous cooking with game-thread start/completion. Prototype a repository-local component/owner around that API. Inspect and test cancellation and object lifetime: `AbortPhysicsMeshAsyncCreation` abandons a helper while its worker may still finish. A failed or late callback must not publish data, access destroyed state or free a still-used body.

## Ordered work and acceptance

1. Prototype one bounded tile cook in the editor. Copy only bounded geometry on the game thread; perform heavy cooking asynchronously. Use the actual float-uploaded positions and native triangle winding. Preserve source/publication fingerprints. Reject invalid or failed results.
2. Keep at most four tile cooks in flight and a single replacement partition. Track queued/running/ready/failed counts and cooking CPU/wall timings. Cap all retained render/collision resources. Define cancellation ownership before enabling repeated replacement.
3. Stage collision disabled and hidden. Publish the complete matching render/collision partition together on the game thread after all required cooks succeed. Unchanged components can retain their existing collision only when the exact geometry reuse comparison passes. A timeout/failure retains the old complete partition and exposes the error.
4. Independently compare native physics traces with the portable surface-query witnesses at the equator, cube edges/corners, poles and opposite hemisphere. Use trace range and hit-normal checks to reject a far-side substitute. Compare actual physics hit positions, not only body presence. Test misses and oblique rays as well as vertical probes.
5. Exercise cold start, unchanged reuse, changed seams, rapid reversals, publication during a query, stop while queued/cooking, repeated stop/start and editor/PIE guards. Verify no late publication and no query claiming a stale collision version is current.
6. Re-run foreground native flights and gather actual cooking/upload/publication/cadence measurements. Retain failures; the previous timing outlier remains historical. Keep whole-globe physics, character support, contact dynamics and continuous visual acceptance distinct from scoped query-only collision evidence.
7. Update the same living roadmap and canonical handoff. Check the combined collision/query item only after matching physics is measured; milestone A also still requires smooth detail transitions and sustained visual/performance review.

## Pending review conditions

The Mac was locked during the prior surface-query checkpoint. It is available again for this collision increment. Preserve that older run as background evidence; new foreground flights are recorded separately.

## Initial implementation details under test

A repository-local procedural component invokes explicit asynchronous body cooking. A rooted body and always-run completion callback retain a cancelled cook safely; cancellation is logical, so it continues occupying one of four global slots until cleanup. No engine abort is used because that path suppresses the completion callback. Pending new components stay collision-disabled. All replacement tiles must finish before render/collision publication; failure or a 120-second deadline retains the old partition and pauses following.

The first native comparison uses current radial queries at the declared six poses. Acceptance tolerance is 2 cm between core and native physics hits near the prepared camera, and 1 m for the captured coarse far-region query during replacement. These compare two intersection implementations on matching uploaded triangles, not authored-surface accuracy. Oblique rays, misses, cooked-body audits, injected failures and foreground flights have now passed in the final evidence below.


Native query extension: `TiltDegrees` defaults to zero and accepts finite [-180,180]. The direction rotates from inward radial toward a deterministic tangent; the 100 km ray remains bounded. +35° is the oblique hit fixture; 180° is the deliberate outward miss. The result reports the requested tilt. Current results include actual native body traces; stale results omit a misleading current-physics comparison. A one-shot `InjectScaleCollisionFailure` tool deliberately fails the next new tile cook only when the globe is idle; it supports the failure gallery and is not an automatic recovery policy.

## Executed checkpoint

Final native build passed in 10.59 seconds; portable archive remains `18bd21753ddd4a95dff1f207727807154a5d8fdb16bcb48de6c218b92c688a23` from the preceding 13/13 Debug/Release checkpoint. No new core build is claimed. `evidence/phase-6/collision/verified-native/collision.json` records 34 passed checks, 18 radial/oblique/outward cases, actual component and world traces, cooked triangle counts, body reuse, failed-cook retention/recovery, explicit flight abort and three stop/start cycles. A controlled real pending cook survives stop only for cleanup; the discard counter advances and running jobs return to zero. Reused physics creation counts remain unchanged. The separate discrete run passes 53 checks.

Five 20-second foreground routes at 2027×1090 average 111.501 render callbacks/s; maximum interval 28.120 ms. All 394 replacement probes finish, zero skips and zero sampled hit/miss changes. This is not GPU presentation FPS or a causal comparison of collision overhead. The largest along-ray changes remain 4258.743 m on descent, 0.568 m at the edge, 4.153 m at the corner and 223.673 m at the pole. Continuous transitions remain unaccepted.

Retained failure: `final-native/` rejected cold start because new components still had an empty initial physics state. The correction recreates state once for new bodies, preserving reused bodies. No tolerance was relaxed. Final evidence is `verified-native/`, `reuse/`, `discrete/` and `flight/`. Nineteen query/physics comparisons replay and eleven corruptions are rejected. Cooking-start CPU is measured on the game thread; summed cook wall durations overlap and are not worker CPU. Global job cap is four, including cancelled cooks awaiting cleanup. Module shutdown drains callbacks before unloading code; ordinary stop does not wait for cook completion.

The complete matching partition is published within a game-thread operation. This is not a claim of atomic cross-thread contact continuity. World traces ignore the pre-existing actors hidden by the synthetic fixture. Triangle counts and sampled witnesses do not establish an independent bijection for all native physics triangles.
