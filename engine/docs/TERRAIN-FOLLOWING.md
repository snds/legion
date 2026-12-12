# Follow the editor camera over one terrain patch

Phase-five usage notes, updated 2026-09-23. Native automation passes [28/28](../evidence/phase-5/native-tests-camera-path-final.json); the bounded live run, actual controls and exhaustive original-pixel review pass the fail-closed phase-five evidence gate. Human visual acceptance and broader production fidelity/performance remain pending. This feature changes detail over one existing regional source; the completed [phase-four collision results](../evidence/phase-4/README.md) retain their original scope.

## Start and stop

1. Build and launch through the repository scripts. Use a completed regional job to run `StartTerrainBuild`, wait for completion, then `ShowTerrain`. Wait until `GetTerrainStatus(displayId)` reports a complete active terrain and enabled collision.
2. Make the intended perspective level viewport current. Select the terrain actor and use **Start Following** in Details. It uses a 1.5-pixel target, 0.7 merge ratio and no finest-detail pin. Tracking Id and Following State show the session.
3. Move the camera normally. **Mode** selects elevation, detail or source-error colors; **Focus Terrain** explicitly frames the patch. The source-error color mode still depicts vertical source approximation, not the camera's pixel bound.
4. Use **Stop Following** to retain the current complete surface and cancel future publication. A pending collision cook may need to finish before another session or manual build can start. Clear Terrain also stops following and removes the owned display.

For a custom policy, call `StartTerrainTracking` in `PlanetCompilerHost.PlanetTerrainTools` with these arguments:

```json
{"displayId":"YOUR_DISPLAY_ID","maxErrorPx":1.5,"mergeRatio":0.7,"pinRadiusM":0}
```

The response contains `tracking_id`. Use it with `GetTerrainTrackingStatus`, `StopTerrainTracking` and `GetTerrainTrackingLog`. Target range is 0.01–64 pixels; merge ratio is 0.1–0.95. A positive pin radius, up to the source width in metres, forces finest tiles intersecting a disk centered at the observed camera's source east/north position. Zero disables the pin. Stop and explicitly start again to choose another policy; Details does not silently edit a running policy.

Starting captures the displayed immutable source and one stable viewport/world. Expiring the originating regional job does not change that source. Switching to another viewport does not rebind the session. Unsupported transforms/projections, loss of the bound viewport/world/actor, or entering PIE stop following and expose a reason.

## Read the current state

| Status | Meaning |
|---|---|
| `state` | `catalog` prepares immutable bounds; `following` can reuse or admit work; `preparing` and `cooking` retain the old surface; `stopped` exposes `stop_reason`. |
| `observed_sequence` / `view` / `raw_view` | Latest actual render submission, with camera basis, initialized pre-AA matrix, zero jitter and constrained output rectangle. |
| `accepted_sequence` / `accepted_plan_id` | Camera and plan admitted to the one preparation/cook pipeline. A later camera does not repeatedly cancel this work. |
| `desired_sequence` / `desired_plan_sequence` | Latest changed camera and the camera for which desired leaf keys were last planned; these can differ while work is pending. |
| `revision_id` / `collision_revision_id` | Actual committed display and cooked collision identities. `committed_leaf_keys` names the displayed partition. |
| `evaluation` | Error of that committed partition under the current observation; may be unavailable during catalog preparation. |
| `pending_operation` / `queue` | Current catalog/preparation/cook operation and bounded pending counts. Only one newest desired view is retained. |
| `ready` / `observation_fresh` | Freshness and readiness of the committed surface, rather than a promise about an uncommitted request. |

An unchanged source/partition reuses the actual display and collision revision. A changed partition is prepared and cooked in full, then published together. The previous surface stays visible, queryable and collidable while pending; it can exceed the requested target during camera approach or cuts. Latest explicit color changes survive publication.

`evaluation.bound_px` is a conservative geometric correspondence bound in pixels, including native float upload displacement. `within_budget` compares the committed surface with the target; `pin_satisfied` checks the finest-detail disk. A null bound means near-plane uncertainty, not zero error. `resolution_limited` reports an unmet selected finest tile. It does not mean that adding invented samples would be valid.

`ready=true` requires an observation no older than 500 ms, a supported transform, enabled valid collision with matching source/revision, an in-budget committed surface and satisfied pin. Read `observation_age_ms` separately from `last_publication_age_ms`. `over_budget_ms` covers consecutive evaluated unmet submissions with gaps no greater than 500 ms; it freezes while stopped/stale and restarts after a longer gap. Preparation, cook, application and catalog costs are separate elapsed fields, not GPU/frame timings.

If camera motion produces no new observation, the bound viewport may be throttled or awaiting a redraw. Following does not change realtime/background preferences or force a render. Setting a camera transform through an editor tool alone is not evidence that it rendered. A verification harness can explicitly request an actual viewport capture/draw and retain that fact. A stale observation correctly reports `ready=false`.

## Save a reviewable record

Call `GetTerrainTrackingLog(trackingId, offset=0, maxChars=16384)` once to freeze the current bounded log. Save `snapshot_id`, `snapshot_hash`, `snapshot_hash_algorithm` and `total_chars`. Continue with each `next_offset` until `done=true`, verifying the same snapshot identity/hash and concatenating `data` exactly. A new offset-zero call replaces the sole snapshot; do not interleave another reader's restart. Live rows may continue or be evicted without changing an already frozen snapshot. The log retains at most 256 rows plus `dropped_rows`; each snapshot is capped at 8 MiB and pages at 32768 characters.

For a completed preparation, read `last_completed_job_id` from tracking status, then retrieve that job's build status and paged result. Its own `plan_id` and `view_transfer` identify the accepted view; save them with the exact JSON bytes. One completed serialized view result is retained, so retrieve it before a newer completion replaces it. Compare the same immutable source and saved view transfer through `planet-core compile-terrain-view --source PATH --view PATH`; preserve the CLI's final newline. A newer desired camera is not the input for an older completed result.

Use `GetTerrainMesh` for actual uploaded geometry and `ProbeTerrainSurfaces` for up to 256 actual query/trace pairs. Record their own source/display/collision identities; screenshots alone cannot verify collision. Stop following first when a stable multi-page mesh export is needed. Preserve original-resolution before/pending/after captures and an ordered sequence for independent visual review.

The controller adds no physical samples, continuous geomorphing, global terrain or side-frustum culling. A 64-quad source across 32 kilometres still has 500-metre spacing. The mathematical pixel bound does not certify rasterization, temporal smoothness, photographic fidelity or sustained frame rate. Exact rules and acceptance evidence requirements live in [VIEW-CONTRACT.md](VIEW-CONTRACT.md), [RENDER.md](RENDER.md) and [BUDGET.md](BUDGET.md).
