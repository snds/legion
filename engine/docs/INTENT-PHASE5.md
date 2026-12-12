---
title: Camera-driven regional terrain with measured readiness
status: approved
created: 2026-09-12
profile: personal-solo
northstar: ../../Legion/planet-lab/docs/PRODUCTION-PATH.md
approval: approved continuation — Sean instructed Continue after the completed phase-four checkpoint; bounded camera-driven continuation disclosed before writing. This approves execution, not human visual acceptance.
---

# Camera-driven regional terrain

## Outcome

Moving the native editor camera selects a deterministic, balanced regional terrain partition using a conservative geometric correspondence error measured in output pixels. Account for the actual float upload. Keep the current complete display and collision while a replacement is prepared. Observe the real view about to render, distinguish requested detail from committed readiness, and preserve bounded progress during rapid camera changes. All implementation stays in PlanetCompiler; Legion remains read-only.

## Fidelity / acceptance checklist

- [x] C1 — The portable perspective bound includes vertical approximation and X/Y/Z upload quantization, handles the near plane explicitly, and bounds independently projected corresponding points, including off-axis and half-ULP traps. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C2 — Camera selection, source-qualified hysteresis and pinning are deterministic; balanced partitions remain complete and stitched, newly exposed children reapply predicates, and equal partitions share geometry identity across different views. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C3 — The native controller observes the bound viewport's actual perspective render submission, records constrained output pixels and no-AA projection, and measures the currently committed uploaded surface rather than assuming the desired plan is ready. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C4 — One preparation/cook operation and one coalesced desired view remain bounded. Rapid movement cannot starve publication; unchanged partitions do not recook. Stop, world/viewport loss, PIE, invalid transforms and stale sessions cannot publish. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C5 — At least 100 actual render submissions across approach/reversal/rapid-cut paths retain source/display/collision identities and current-view error. At least ten geometry publications and 2000 real collision probes across replacements pass the 2 cm displayed-surface gate; unmet intervals are reported. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C6 — Debug/Release regressions, an independent preimplementation oracle with planted errors, native lifecycle tests, actual Start/Stop controls, original-pixel views and an ordered motion sequence are retained and independently reviewed. -- measure: python3 scripts/check-phase5-evidence.py
- [x] C7 — Source/evidence hashes, costs, failures and the canonical handoff describe the executed bounded result. Human visual acceptance, photographic fidelity and production performance remain open. -- measure: python3 scripts/check-phase5-evidence.py

## Decisions and limits

`VIEW-CONTRACT.md` is the frozen numerical/interface contract. This increment adds camera-driven partition selection and observed readiness to the existing immutable regional source. It does not add physical source detail, cube faces, tile I/O or an LRU cache, continuous geomorphing, prediction, whole-planet traversal, shading, weather or a frame-rate guarantee. Discrete geometry changes may pop. Pixel bounds describe ideal pinhole projection of the actual uploaded CPU triangle correspondence; they do not bound lighting, GPU rasterization or temporal image error.

The first later-breaker is treating a desired camera plan as the surface currently submitted while an older revision remains active. Other risks are cancellation starvation, understated off-axis perspective error, ignoring XY float upload, nonmonotone child bounds, unstable geometry identities and an older pending request restoring a mode the user subsequently changed.

## Task graph

| id | role | skill / specialist | isolation | depends_on | status | evidence |
|---|---|---|---|---|---|---|
| T0 | coordinator | intent-coordination; plan-ahead | root checkout | - | verified | Continue authorization; scope and VIEW-CONTRACT.md |
| R1 | verifier | sci-linear-algebra; native render/lifetime review | read-only source | T0 | verified | evidence/phase-5/design-review.md |
| G5 | implementor | core-1337; sci-numerical-methods | build/worktrees/view-core | R1 | verified | portable planner, CLI and contract fixtures; Debug/Release 11/11 |
| U5 | implementor | native view observer and bounded async controller | build/worktrees/view-unreal | R1 | verified | final native source review; 28/28 native tests; live camera path |
| V5 | verifier | independent projection/partition executable oracle | build/worktrees/view-oracle | R1 | verified | frozen oracle; 91/91 in each build; 17 planted defects detected |
| E5 | coordinator | integration and independent evidence review | root checkout | G5,U5,V5 | verified | phase report, actual controls, 26-image review and canonical handoff |

## Executed result

The final bounded live run retained 230 actual render submissions, including a completed 56-pose camera path, 41 geometry publications and 3,328 real collision probes across 13 cases. All collision hits remained within the separate 0.02 m displayed-surface gate; the largest independently reconstructed disagreement was about 0.0000053 m. Debug and Release each passed 11 portable tests plus 91 independent view checks, 17 planted defects and the four preserved model-regression families. A clean final editor run passed all 28 native tests.

Actual Slate interactions exercised Start Following, Stop Following, FOV and aspect changes with restoration, and PIE cancellation. An independent reviewer inspected all 26 original 2027×1090 PNGs and all twelve ordered motion frames. The images show no obvious missing tile or interior crack at their diagnostic scale, but they do not resolve fine LOD topology or certify continuous motion. Every screenshot was captured while the saved status was stale or resolution-limited rather than actively pending; actual pending-work evidence comes from the retained submission rows. Human acceptance, photographic/geological fidelity, whole-globe traversal, GPU presentation and production performance remain open.

## Waves and evidence

Record approval and pass the runner gate/ready before writers start. Use repository-contained `codex/` worktrees. Replace the runner’s sibling-directory / `intent/` defaults with these required local paths and record the actual isolation receipt. V5 freezes the independent oracle from the contract before reading new implementation. Root integrates source and serializes all live editor calls. A clean editor restart precedes native tests. Preserve unsuccessful runs in distinct directories. Independent reviewers inspect the final source and actual image/sequence bytes, not merely implementor summaries.

## Working set / open decisions

No user input is required for this bounded continuation. Preserve phase-four checkpoint `e9593d3`, all older evidence and all Legion work. The canonical baton is workspace `07-projects/13-legion/docs/planet-lab-independent/SESSION-STATE.md`. The source remains a regional diagnostic with at most 500 m spacing in the default 32 km/N64 example.

## Changelog

- 2026-09-12 — Codex / Codex desktop / personal Mac: Sean's Continue authorizes the next bounded native increment. Independent read-only review established the perspective/quantization bound and actual render-submission observation point before implementation.
- 2026-09-23 — Codex / Codex desktop / personal Mac: phase-five bounded acceptance closed after fail-closed evidence checking, independent source and original-pixel review, actual Slate controls and a clean final editor shutdown. Broader visual and production gates remain open.
