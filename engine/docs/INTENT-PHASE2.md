---
title: Connected spherical crust history and native diagnostic globe
status: complete
created: 2026-09-10
profile: personal-solo
northstar: ../../Legion/planet-lab/docs/PRODUCTION-PATH.md
approval: approved 2026-09-10 by Sean — Go ahead with the proposed connected planet phase
---

# Connected spherical history

## Outcome and authorization

Sean approved the next phase: turn the five isolated experiments into a connected coarse spherical model, let prescribed plate motions and material/boundary mechanisms interact, and display the evolving compiler output on a diagnostic globe in Unreal. All implementation stays in PlanetCompiler. Legion and its browser experiment are read-only references. Phase-one code remains supported; its recorded evidence stays historical.

This phase establishes a conservative kinematic mixture model and an inspectable native globe. It does not establish force-balanced plate dynamics, a sharp-interface geological reconstruction, terrain, collision, weather, photographic fidelity or production traversal performance.

## Fidelity / acceptance checklist

- [x] C1 — A conforming oriented spherical mesh covers 4πR² with two incident cells per shared edge, no duplicate triangles, and Euler characteristic 2. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C2 — Persistent material provenance, volume and formation ages move under their own prescribed Euler fields through conservative shared fluxes; zero/common-rotation and independent tracer/refinement checks quantify numerical error. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C3 — Opening, subduction with authored polarity, continental compression and breakup have explicit eligibility and source/sink/deformation records. Per-cell occupancy and global budgets close; unsupported corrections fail visibly or are explicitly classified and measured. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C4 — Recipes, mesh, histories, boundaries and events are versioned and reproducible. Invalid inputs, excessive work and output overflow fail within declared limits. Planted corruptions demonstrate independent detection. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C5 — Unreal compiles the real global recipe outside its game thread, validates and prepares render data before publication, and provides bounded show/scrub/status/clear operations tied to exact result identities. Phase-one controls still work. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C6 — A transient diagnostic globe displays actual compiler cells and boundaries with plate, material-age and thickness inspection, first/middle/final snapshots, and user-accessible editor controls. Native captures and lifecycle checks verify visible geometry, changing data and safe ownership. -- measure: python3 scripts/check-phase2-evidence.py
- [x] C7 — Independent science/code review, Debug/Release checks, native build/load, live integration, diagnostic captures, limits and an updated handoff are recorded. Human visual acceptance stays explicit. -- measure: python3 scripts/check-phase2-evidence.py

## Model and integration decisions

Use a fixed subdivided icosahedral mesh on a sphere. Each material cohort retains immutable birth identity, formation interval and originating plate. A cell may hold multiple cohort fractions. Material transport uses the exact integral of each cohort's own plate Euler velocity through a shared great-circle edge, with one upwind donor and identical receiver credit. A global CFL bound limits substeps; no tiny material fraction may be silently pruned.

For outward-oriented triangle edge a→b, integrated outward area flux is R² ω·(b−a), with unit endpoints, angular velocity in radians/Myr, and flux in m²/Myr. A common Euler field telescopes to zero cell divergence. Model closure uses explicitly supported relative plate activity and authored polarity. Roundoff correction is separately bounded and recorded; algebraic closure alone is not scientific validation.

The diagnostic boundary map uses dominant plate ownership on the fixed mesh. It must disclose unresolved mixed interfaces and numerical diffusion. Material parcels continue to carry their own motion/provenance when dominant cell ownership changes. The model contract and exact output schema will be frozen with both implementors before their code wave.

Add a separate global CLI entry point without replacing the strip-history contract. Reuse the bounded external compiler worker and latest-job lifecycle. Parse and validate global render data on that worker; the game thread only applies a bounded cached snapshot. The native view is an editor-only transient actor using a fixed procedural mesh and vertex colors. It has no collision. Display scale is explicit, and no project map or material asset is saved. Preserve editor-owned content and dirty state.

## Task graph

| id | role | skill / specialist | isolation | depends_on | status | evidence |
|---|---|---|---|---|---|---|
| T0 | coordinator | intent-coordination; science-foundations | root checkout | - | verified | approved next-phase brief; this spec |
| R1 | verifier | independent numerical/scientific design | read-only | T0 | verified | per-plate flux, mixed interface eligibility, unresolved correction and tracer oracle |
| G1 | implementor | core-1337; numerical methods | worktree | T0 | verified | e801aa3; Debug/Release5/5; own-pole and explicit unresolved fixtures |
| U1 | implementor | native Unreal rendering and lifecycle | worktree | T0 | verified | 342ecc7,39071e7,797e48f; clean editor native12/12; live UI8/8; inspected6captures |
| V1 | verifier | independent executable evidence | read-only source; separate evidence directory | G1 | verified | independent-debug/release78/78,13planted defects, tracer and packet oracles |
| E1 | coordinator | integration and diagnostic evidence | root checkout | G1,U1,V1 | verified | global MCP534, strip MCP59, final captures and actual Details controls, source/evidence gate and canonical handoff |

## Execution waves and risks

1. Settle the scientific closure and output contract; independent reviewers critique both transport and native APIs.
2. Core and Unreal implementations proceed in separate worktrees against the same schema. Root prepares independent verification and presentation/integration.
3. Integrate, run independent Debug/Release evidence and native regressions, inspect the visible globe and correct findings, then commit and update the canonical handoff.

Risks: fixed-mesh closure can look like geology while only repairing occupancy; minority fractions can inherit the wrong motion; pruning can hide loss; global material interfaces can diffuse; floating-point residuals can mint false crust; cached native views can outlive their result identity; winding/color conversion can make a valid mesh invisible. Each requires explicit measurements or negative fixtures. Preserve the original high-resolution reference and adversarial visual gates for later production rendering.

## Working set and evidence

New evidence belongs under `evidence/phase-2/`; do not rewrite phase-one measurements as current results. The canonical project baton is `workspace/07-projects/13-legion/docs/planet-lab-independent/SESSION-STATE.md`. Keep this spec current at wave boundaries. Human approval of the diagnostic presentation is separate from executed engineering checks.

## Changelog

- 2026-09-10 — Codex / Codex desktop / personal Mac: accepted Sean's Go ahead; began independent scientific and native-rendering design reviews before implementation.

- 2026-09-10 — Shared interface frozen in GLOBAL-CONTRACT.md. Core and Unreal waves dispatched in distinct codex/ worktrees. The optional runner hardcodes an incompatible prefix/sibling path, so native Git provides the same isolation after the approval gate.

- 2026-09-10 — Core and native commits integrated. Independent review fixed subresolution breakup markers and strengthened evidence gates. First native capture exposed editor debug-line compositing; replaced it with opaque ribbons and an explicitly unlit native material. Clean editor native tests pass11/11; final image/control review is in progress.

- 2026-09-10 — Clean native12/12, global MCP534 and strip MCP59 passed. Real Details UI starts/advances/stops playback, resets epoch and switches age/thickness while the level stays clean. All6final captures inspected. The earlier black first capture is preserved as a nonreproduced first-use anomaly; no cause or readiness guarantee is claimed. Evidence gate and handoff close the engineering scope; human visual acceptance remains pending.
