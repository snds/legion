---
title: First causal compiler phase — material history laboratory
status: verified
created: 2026-09-10
profile: personal-solo
northstar: ../../Legion/planet-lab/docs/PRODUCTION-PATH.md
approval: approved 2026-09-10 by Sean — execute-from-handoff instruction
---

# First causal compiler phase

## Outcome

PlanetCompiler will compile five controlled crust-history cases into versioned, inspectable data, expose bounded asynchronous start/status/result operations through the local Unreal MCP, and provide a visual evidence board backed by real executable checks. This is the first mechanism laboratory, not a global planet generator. All implementation remains in this repository; Legion is read-only reference material.

## Northstar and authorization

Sean instructed: “Resume any work that the handoff implied or directed.” The canonical handoff's next action is the first causal compiler phase with meaningful scientific validation and a thin Unreal adapter. The preceding production plan calls for versioned contracts and controlled spreading, subduction, collision, transform and breakup fixtures before random worlds. This instruction authorizes execution of that brief; no new approval gate is introduced.

## Fidelity / acceptance checklist

- [x] C1 — The same complete recipe produces the same history on the same build; the recipe and result identify their schema/model versions and exact inputs. -- measure: python3 scripts/check-phase1-evidence.py
- [x] C2 — Five controlled cases record material creation, removal, deformation and age; rigid motion preserves spherical positions and deformation explicitly conserves surviving material volume. -- measure: python3 scripts/check-phase1-evidence.py
- [x] C3 — Invalid, nonfinite and excessive work requests fail visibly; timestep/refinement comparisons and planted defects expose erroneous outputs. -- measure: python3 scripts/check-phase1-evidence.py
- [x] C4 — Unreal starts the actual standalone compiler outside its game thread, reports bounded status, exposes only completed versioned results and handles failure, cancellation, stale IDs and concurrent starts. -- measure: python3 scripts/check-phase1-evidence.py
- [x] C5 — Sean can inspect case histories and verification evidence in one local page with a failure gallery and explicit limits. -- measure: python3 scripts/check-phase1-evidence.py
- [x] C6 — Debug/Release builds and tests, native editor build/load, independent review and updated handoff are recorded. -- measure: python3 scripts/check-phase1-evidence.py

## Model boundary and pre-mortem

Use one-dimensional open material strips embedded on a sphere. Euler rotations prescribe rigid motion; a separately declared deformation zone changes area and thickness at conserved volume. Occupied surface area and crust volume have separate ledgers. Ridge creation and prescribed subduction exchange material with an external reservoir. Breakup threshold and subduction polarity are inputs. No closed global tessellation, self-consistent topology, force-balanced mantle dynamics, drainage, erosion, weather, terrain renderer, collision surface or visual fidelity is claimed. Keep the original high-resolution reference and adversarial visual gates intact for those later phases.

Risks and detectors: sign mistakes → analytic velocity cases; created/lost material → independent summed budgets; fake age history → cohort birth-time checks; unsafe time/size → bounded input checks; deformation mistaken for rigid rotation → independent area/volume tests; frozen editor → external process plus short calls; stale result → job IDs and validation; decorative evidence → real CLI output and planted corruption.

## Integration contract

The existing `planet-core` smoke interface remains available. Add `planet-core compile --scenario spreading|subduction|collision|transform|rift --seed TEXT --steps N --dt-myr NUMBER` producing one JSON result on stdout, diagnostics on stderr, exit 2 for invalid requests. Defaults: seed 1847, 20 steps, 0.5 Myr. Optional bounded resolution `--cells N`. The full recipe, snapshots, parcels, events and material ledger are inspectable. Result scope states the model boundary. The Unreal adapter invokes this executable from the repository's Release build, takes only typed bounded parameters, and never takes arbitrary commands or output paths.

## Task graph

| id | role | skill / specialist | isolation | depends_on | status | evidence |
|---|---|---|---|---|---|---|
| T0 | coordinator | intent-coordination | root checkout | - | verified | this spec; execute-from-handoff authorization |
| R1 | verifier | science-foundations; primary-source geological review | read-only | T0 | verified | docs/MODEL.md; evidence/phase-1/review.md |
| T1 | implementor | core-1337; science-foundations; numerical methods | isolated core worktree | T0 | verified | core version 0.2.0; Debug/Release 3/3; integrated isolated-core commits |
| T2 | implementor | native Unreal toolset adapter | root checkout only | T0 | verified | native-tests.json 9/9; mcp-compiler.json 59 checks |
| V1 | verifier | independent executable checks | read-only source; separate temporary evidence directory | T1 | verified | independent Debug/Release reports: 65/65 each, 8 planted defects caught |
| T3 | coordinator | evidence presentation | root checkout only | T1,V1 | verified | evidence/phase-1/proofboard.html; ui-review.json; human acceptance pending |

## Waves

1. R1 research, isolated T1 core implementation, and root T2 adapter may run in parallel against the interface above.
2. Integrate T1, execute V1 and native build/live calls, correct defects.
3. Generate the evidence board from final actual outputs, inspect it, update canonical handoff, and commit the personal-solo work. Human review of the board is left explicit.

## Evidence

Executed evidence goes under `evidence/phase-1/`; preserve setup-report.json as historical setup evidence. Model assumptions and equations go in `docs/MODEL.md`. The portable-core tests and independent oracle cover different failure modes. Source hashes identify reviewed inputs. Raw owning-system results support the status claims. `scripts/check-phase1-evidence.py` checks the recorded results and source/evidence hashes; it does not rerun the compiler or replace the native and independent checks. Human acceptance remains pending.

## Open decisions / blocked-on

The implemented laboratory and its verification are complete. Unreal is running with the compiler toolset on 127.0.0.1:8765. Human inspection of the evidence page remains pending. The next model phase is explicit coarse global topology and interacting material/boundary events, followed by drainage and a shared terrain/collision hierarchy. Preserve the later high-resolution reference and adversarial visual gates.

## Changelog

- 2026-09-10 — Codex / Codex desktop / personal Mac: resumed the authorized handoff; specified the bounded first phase, its independent evidence, and isolated ownership.
- 2026-09-10 — Completed and independently verified the laboratory, native process adapter, live five-case integration and interactive evidence page. Corrected process lifecycle, envelope typing, evidence hashing and keyboard/chart issues found during review. Canonical handoff updated; human visual acceptance remains pending.
