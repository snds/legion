# Phase 6 — publication-matched surface query

Status: scoped core and native query checks passed; physics collision remains unimplemented. Authorized by Sean's instruction to continue the roadmap until stopped or input is needed.

## Intent and boundary

Extend the planetary fixture's geometry inspection into a bounded surface-query interface needed by matching collision. Query the immutable committed uploaded-precision mesh, not the authored height function or pending replacement. Return the captured publication identity and whether it has become stale. This increment does not enable physics, promise character support or accept smooth transitions.

## First later-breaker

A correct triangle hit can become incorrect for the currently displayed terrain after publication. Never silently present a captured old hit as current. Queries pin one mesh and carry its publication; they do not block new publications. Stop must join the single query worker before releasing actor state.

## Sequence and gates

1. Add a single-mesh core ray-query API reusing the tested nearest-triangle intersection, with identical finite-input and count bounds. Check analytic planes, misses, normalized directions, exact junctions, invalid inputs and planetary translations.
2. Add StartScaleSurfaceQuery / GetScaleSurfaceQueryResult. One in-flight job and one retained result per globe; no heavy intersection on the editor thread. Latitude [-90,90], longitude [-180,180], both finite. Radial query starts 20 km above the reference sphere and reaches 80 km below it. Outside coverage is a miss, never a synthetic height fallback.
3. Result includes unique query ID, captured/current publication, stale flag, direction/origin, elapsed worker time, hit distance/position and triangle witness. No collision-ready flag. Invalid input and unavailable geometry return explicit errors; running result stays bounded.
4. Rebuild native core linkage. Independently verify returned plane/triangle witnesses, published identities and stale status after travel. Exercise ordinary poses, cube edge/corner/poles, invalid requests, unchanged repeat, query during pending replacement and stop/restart. Preserve earlier seam evidence.
5. Update the living roadmap and canonical handoff. Keep the combined collision/query checkbox open until matching physics and readiness are established. Independent visual acceptance stays separate.

## Executed checkpoint — 2026-09-27

Debug/Release each pass 13/13 suites; native build passed in 17.05 s. Six location cases and 17 native checks pass. Pending geometry and a running query before stop were both observed. Retrieving an older result after publication correctly reports stale; stop/restart clears query state. Independent replay validates eight witnesses and rejects fifteen corrupted records.

Largest worker duration among six location samples: 0.301 ms; longest measured MCP call: 357.759 ms. The Mac was locked during the native query run; these are not foreground flight or performance acceptance. Busy rejection was not forced in the native test. Source has one query future and a retained result; heavy ray intersection runs on the worker. Collision remains unavailable.

Linked core archive: `18bd21753ddd4a95dff1f207727807154a5d8fdb16bcb48de6c218b92c688a23`. Evidence: `evidence/phase-6/surface-query/`. The earlier seam checkpoint remains historical. Next contract: [matching planetary collision](INTENT-PHASE6-COLLISION.md).
