---
title: Bounded regional terrain hierarchy with shared collision
status: approved
created: 2026-09-12
profile: personal-solo
northstar: ../../Legion/planet-lab/docs/PRODUCTION-PATH.md
approval: approved continuation 2026-09-12 by Sean — Continue after the completed regional checkpoint; bounded next hierarchy step disclosed in this task
---

# Regional terrain at changing detail

## Outcome

Consume an immutable phase-three regional snapshot in a deterministic tile hierarchy. Coarse, mixed, finest and error-limited selections must cover the same patch without cracks. The native diagnostic publishes rendering, actual engine collision and surface-query identity together. Keep the prior complete surface while a replacement is prepared or cooked. Implementation stays in PlanetCompiler; Legion is a read-only northstar. This continuation authorizes the next bounded implementation, not human acceptance of previous or future visual fidelity.

## Fidelity / acceptance checklist

- [x] C1 — Stable tile/source identities, parent residuals, deterministic replay and exact finest topology preserve the original snapshot. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C2 — Balanced mixed selections have matching shared polylines, no missing/overlapping triangles, positive winding and complete domain coverage. Every stitch mask and corner combination is exercised. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C3 — Conservative vertical approximation bounds cover triangle intersections, including the crossing-diagonal counterexample; error-limited selection meets its declared world-space budget and any pinned area remains finest. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C4 — Source and committed-mesh queries remain distinct. At least 10,000 independently generated native probes compare actual engine collision and uploaded geometry within 2 cm across selections, snapshots and seams. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C5 — External preparation, one asynchronous collision cook, atomic publication, cancellation/stale rejection and cleanup preserve the prior valid revision and user editor state. Bounded costs are measured. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C6 — Debug/Release regressions, independent executable oracle with planted defects, native tests, live tools, actual controls and original-resolution seam/transition captures are retained and independently reviewed. -- measure: python3 scripts/check-phase4-evidence.py
- [x] C7 — Evidence hashes, limits and the canonical handoff describe the executed outcome; original photographic and production traversal acceptance remain open. -- measure: python3 scripts/check-phase4-evidence.py

## Decisions and limits

The frozen interface is `TERRAIN-CONTRACT.md`. Fixed four-quad tiles share integer source-grid samples; coarse edges explicitly include finer-neighbor midpoints. Exact triangle overlays measure vertical error. Selection uses metres of error, not a claimed pixel bound. A finite pin disk forces intersecting leaves to finest detail. Publish a whole merged mesh revision only after its owned asynchronous Chaos collision cook succeeds.

This phase adds no physical detail to the original 16/32/64-quad regional source. It does not implement cube faces, continuous geomorphing, automatic camera streaming, disk/GPU caches, global rebasing, weather or a production walkable world. Discrete topology changes may pop within the measured source-error envelope. The 2 cm gate compares collision with displayed geometry, not coarse geometry with the source. No sustained frame-rate or photographic claim follows from this diagnostic.

## Task graph

| id | role | skill / specialist | isolation | depends_on | status | evidence |
|---|---|---|---|---|---|---|
| T0 | coordinator | intent-coordination; planetary-terrain-lod | root checkout | - | verified | Continue authorization; this spec and TERRAIN-CONTRACT.md |
| R1 | verifier | numerical geometry and installed Unreal source review | read-only source | T0 | verified | evidence/phase-4/design-review.md |
| G4 | implementor | core-1337; sci-numerical-methods | build/worktrees/terrain-core | R1 | verified | portable source, contract fixtures and CLI |
| U4 | implementor | native geometry, async collision and lifecycle | build/worktrees/terrain-unreal | R1 | verified | native source, real collision and lifecycle tests |
| V4 | verifier | independent executable triangle oracle | build/worktrees/terrain-oracle | R1 | verified | frozen oracle source and planted corruptions |
| D4 | implementor | bounded phase documentation | build/worktrees/terrain-docs | G4,U4,V4 | verified | current guide, evidence summary and retained limits |
| E4 | coordinator | integration, live editor and evidence | root checkout | G4,U4,V4,D4 | verified | phase-four report, captures, independent reviews and handoff |

## Waves and evidence

After approval and readiness gates, G4, U4 and V4 work in separate Git worktrees. The runner's default sibling paths and `intent/` branch names are replaced by repository-contained paths and required `codex/` names; record actual isolation receipts. V4 writes its oracle from the contract, before reading implementation. Root integrates commits, exercises live tools serially, retains failures, and requests independent source/evidence review. A checklist stays unchecked until its evidence exists.

## Pre-mortem

The first later-breaker is a T-junction despite 2:1 level balance. Next are understated error at crossing diagonals, accidental bilinear queries, child residuals depending on a neighbor, and publishing new visual geometry with stale collision. Chaos cooking cannot necessarily be interrupted once running; cap one cook and reject busy replacements instead of accumulating workers. Its float geometry requires a measured tolerance and real traces. Keep the previous complete revision on failure, cancellation, stale callbacks, world cleanup or unavailable native state.

## Working set / open decisions

No design decision is awaiting user input. Source and evidence stay in this repository under new phase-four paths. The canonical baton is `workspace/07-projects/13-legion/docs/planet-lab-independent/SESSION-STATE.md`. Preserve `a0fe2ae`, all earlier evidence and all Legion work.

## Changelog

- 2026-09-12 — Codex / Codex desktop / personal Mac: Continue authorizes the bounded hierarchy phase. Independent geometry review identified the crossing-diagonal error trap; native review confirmed an owned editor async-cooking path without changing engine settings. Contract frozen before implementation.

- 2026-09-12 — Completed portable 9/9 Debug/Release, independent 105/105 each with 22 planted corruptions and stratified actual public queries, native 24/24, final live 1837/1837 with 13200 real collision probes (12992 distinct), eight actual Slate controls and independent review of all twelve final captures. Retained nonmonotone-balance correction, initial native placement/worker failures, earlier probe sampler runs and strict transform-guard review. Human visual and production acceptance remain pending.
