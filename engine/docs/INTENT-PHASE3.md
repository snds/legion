---
title: Anchored regional drainage and conservative surface evolution
status: complete
created: 2026-09-10
profile: personal-solo
northstar: ../../Legion/planet-lab/docs/PRODUCTION-PATH.md
approval: approved continuation 2026-09-10 by Sean — Continue from the completed connected-globe phase
---

# A connected validation catchment

## Outcome and authorization

Sean instructed continuing after the completed phase-two globe. The next bounded outcome is a mountain-to-coast regional surface experiment, anchored to an exact global recipe, epoch and cell, with connected runoff, explicit lake/outlet behavior, conservative erosion/deposition and native inspection. Implementation remains entirely in PlanetCompiler. Legion is a read-only reference. Previous executable interfaces remain supported and their recorded evidence remains historical.

The global model has no accepted physical elevation law. Regional initial relief, rainfall and process coefficients are therefore declared conditioning inputs. Parent crust properties and coordinates are retained as provenance; they do not retroactively validate an isostatic or tectonic height reconstruction. This phase does not claim a whole-planet drainage network, nested lake hydrodynamics, calibrated landforms, a terrain streaming hierarchy, shared production collision, weather or orbit-to-ground fidelity.

## Fidelity / acceptance checklist

- [x] C1 — Regional identity names the full parent recipe, exact epoch/cell, inherited column properties and a declared metric/spherical coordinate mapping. Replay is deterministic; changing region or parent inputs changes identity. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C2 — Every drainage path ends at an explicit lake or coastal outlet, with no unexplained cycles, sink removal or open-edge leakage. Routing elevation remains separate from physical ground and solid volume. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C3 — Rain, optional incoming boundary water, explicit lake storage and exported water close independently. A lake retains inflow before filling and spills only after capacity is reached; unsupported reservoir geometry fails visibly. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C4 — Bedrock incision, mobile sediment, deposition and export have separate local and global solid-volume accounts. Source/sink identities, available material and signed slope constraints hold. Analytic/limiting and refinement studies characterize error. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C5 — Versioned regional output and shared triangle-based surface queries are bounded and independently validated. Invalid inputs, excessive work and planted corruptions fail without partial success. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C6 — Unreal runs regional generation/validation outside the game thread and displays cached ground, drainage/water and sediment information with bounded identity-aware controls. Native snapshots and actual controls are inspected without dirtying user assets. -- measure: python3 scripts/check-phase3-evidence.py
- [x] C7 — Independent numerical and native reviews, Debug/Release regressions, native build/load, live byte-equality checks, captures, limitations and the canonical handoff are recorded. Human visual acceptance stays separate. -- measure: python3 scripts/check-phase3-evidence.py

## Decisions before implementation

Use a bounded metric grid and an explicit parent tangent frame. Keep geological epoch and regional elapsed years separate from wall-clock playback. Use deterministic depression-aware routing, explicit simple-reservoir fill/spill and conservative sediment transport. A regional surface may be conditioned; it must never be presented as an already resolved part of the coarse parent globe. Exact equations, input bounds and JSON fields will be frozen in `REGION-CONTRACT.md` before independent implementation waves start.

Rendering consumes recorded data. One localized, uniformly scaled diagnostic patch is acceptable with its mapping and inspection placement disclosed; a substituted landing scene is not evidence of continuous planetary traversal. No visual noise is added after drainage to manufacture landform credibility. The portable height-query triangulation must match the rendered ground triangles; production collision and multilevel stitching remain a later phase.

## Task graph

| id | role | skill / specialist | isolation | depends_on | status | evidence |
|---|---|---|---|---|---|---|
| T0 | coordinator | science-foundations; intent-coordination | root checkout | - | verified | Continue authorization; this spec; prior handoff |
| R1 | verifier | independent hydrology/sediment numerical review | read-only source | T0 | verified | frozen REGION-CONTRACT.md; evidence/phase-3/design-review.md |
| G1 | implementor | core-1337; sci-numerical-methods | build/worktrees/region-core | R1 | verified | f0bf700; Debug/Release 7/7 portable suites |
| U1 | implementor | Unreal native geometry and lifecycle | build/worktrees/region-unreal | R1 | verified | 234d8e8, a112e1c; 17/17 native tests |
| V1 | verifier | independent executable oracle | read-only source; own evidence | R1,G1 | verified | Debug/Release 112/112; 24 planted corruptions each; independent-review.md |
| E1 | coordinator | native integration and evidence | root checkout | G1,U1,V1 | verified | evidence/phase-3/phase-report.json; 1771 live checks, 90 queries, 8 controls, 11 inspected captures; canonical handoff |

## Pre-mortem

The chief numerical risks are counting depression-fill height as deposited soil, routing water through an empty lake, hiding closed-edge leakage, creating sediment by clipping, allowing transport to travel uphill, and mistaking algebraic ledger closure for an accurate landscape. Independently recompute receiver paths, physical volumes, reservoir hypsometry and interval balances from actual output. Test analytic planes, dry/zero-process cases, closed basins and fill/spill transitions; halve time steps and refine the mesh.

The native risks are stale result identities, mixed metres/centimetres, a triangle-query mismatch, water or lines visible through terrain, first-use material readiness and confusing engine starter terrain with compiler output. Preserve failed captures, inspect native geometry from above and obliquely, exercise first/middle/final history and all data modes, and keep diagnostic quality distinct from the original photographic northstars.

## Working set and handoff

Phase-three source and artifacts remain under this repository, with new evidence under `evidence/phase-3/`. The shared baton is `workspace/07-projects/13-legion/docs/planet-lab-independent/SESSION-STATE.md`. Preserve the completed phase-two checkpoint `29744d6`, its retained failures and all Legion work.

## Changelog

- 2026-09-10 — Codex / Codex desktop / personal Mac: accepted Continue as authorization for the next bounded regional experiment. Dispatched independent scientific, native and verification design reviews before implementation.

- 2026-09-10 — Contract revisions b93edcd, 0b71713 and bc772e5 include explicit routing ranks, finite lake storage, typed units and exact shared-edge triangle query rules. Approval gate passed; core and native waves began in separate region worktrees.

- 2026-09-12 — Corrected immediate native focus and above-scene inspection placement after preserving 11 wrong-scene captures. All numerical/native/live checks, actual controls and independent image review pass within the bounded diagnostic contract. Human acceptance and original production fidelity gates remain open. Canonical handoff updated; no phase-four work authorized by this completion.
