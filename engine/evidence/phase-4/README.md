# Regional terrain hierarchy evidence

Phase four consumes one immutable regional snapshot and selects a bounded terrain hierarchy with explicit stitches. The native host prepares matching display and collision geometry, keeps the previous complete revision during replacement, and queries the committed uploaded surface. The [terrain contract](../../docs/TERRAIN-CONTRACT.md) and [intent](../../docs/INTENT-PHASE4.md) define the bounded outcome.

Portable verification, the final native 24-test run, 1,837/1,837 final live checks, eight actual control checks and independent original-resolution capture review pass. Human visual acceptance remains pending. The saved-record checker audits source and artifact hashes separately from executing the model or editor.

## Executed checks

| Layer | Result | Evidence |
|---|---|---|
| Portable Debug/Release | 9/9 suites in each configuration | [Debug](core-debug.xml), [Release](core-release.xml) |
| Independent terrain oracle | 105/105 checks in each; 22 planted corruptions detected; 21,900 independent geometric probes | [Debug](independent-debug/report.json), [Release](independent-release/report.json) |
| Actual portable library queries | 1,120 source and 1,120 emitted-surface queries per configuration, including non-node/interior points | [Independent review](independent-review.md) |
| Regional regressions | 112/112 checks and 24 detected corruptions in each configuration | [Debug](regional-debug/report.json), [Release](regional-release/report.json) |
| Global regressions | 78/78 checks and 13 detected corruptions in each configuration | [Debug](global-debug/report.json), [Release](global-release/report.json) |
| Strip regressions | 65/65 checks and eight detected corruptions in each configuration | [Debug](strip-debug/report.json), [Release](strip-release/report.json) |
| Final native build/tests | Incremental build, three actions, 9.56 s; clean-restarted editor passes 24/24 tests in 11.40 s | [Build](native-build.log), [Tests](native-tests.json), [Editor test log](native-tests-editor.log) |
| Final native integration | 1,837/1,837 checks; 12 byte-equal terrain outputs and 12 uploaded meshes | [Final run](native-final/report.json) |
| Actual engine collision | 13,200 probes, 12,992 distinct; maximum collision/display difference `1.758e-6` m | [Final per-case/probe index](native-final/report.json) |
| Actual native controls | 8/8 checks: all modes, unchanged mesh/collision publication, focus, post-focus trace and clean editor state | [Controls](ui-controls.json) |
| Independent native pixel review | 12/12 checks; all 12 original 2027×1090 captures inspected | [Review](ui-review.json), [Written review](ui-review.md) |

The final run covers mountain/coast and lake sources, several snapshots, all four selection presets, a finest-detail pin and the 64-quad source. All 13,200 engine probes hit and carry consistent source/display/collision identities. Retained per-probe records compare uploaded geometry with both source-local and actual world positions. Maximum source-space disagreement is `1.7578162e-6` m; maximum world-space disagreement is `1.7578155e-6` m. Twelve PNGs capture coarse/mixed/finest, detail/error views, seam/corner closeups, pinning and before/after replacement states. Independent original-pixel review found no visible internal holes, background-filled seams or detached strips; all overview/top corners remain visible. That is a static visual observation, not a subpixel topology or transition guarantee.

Actual Slate controls select Detail, Error and Elevation without changing the committed mesh or collision body. Focus Terrain immediately updates the camera while retaining actor selection; a subsequent real query/trace has zero recorded world-position difference. The level stays clean without a pending replacement, the editor remains outside PIE with no open assets, and the temporary observer is removed. These controls use the actual native properties rather than direct calls to substitute test state.

The earlier [native run](native-run/report.json) passed 1,825 checks with the same probe count before the final actor/child-component transform guards and explicit world-position validation. It remains evidence for its own source checkpoint, preserved separately from `native-final/`.

## What the evidence distinguishes

The independent Python oracle was frozen before new implementation access. [Its receipt](oracle-freeze/receipt.json), original oracle and original contract are retained together. The [independent review](independent-review.md) describes complete topology, parent-residual, all-mask error, identity, pin/balance and public-query checks. Its 22 planted corruptions include deliberately altered response records; those records test the verifier and are not claimed as real engine traces.

Portable source error measures vertical distance between the selected hierarchy triangles and the original finest source triangles. The separate 0.02-metre native gate compares actual engine collision with the uploaded float geometry, including world-space hit positions. A coarse approximation may have large source error while its collision faithfully follows that coarse surface. Native evidence retains uploaded buffers, real per-probe hit/query records and distinct source/display/collision identities.

The native source review is a separately scoped [review and receipt](native-source-review.md), not an execution certificate. It records corrections to all-mask validation, reported query/trace transforms and stale collision identity. Later native guard changes and their runtime results belong to the integration record.

## Preserved earlier observations

- [Initial 90-check Debug run](prior-runs/debug-initial-90/report.json): passed its original coverage but did not exercise nonmonotone error after a balancing split. The added fixture and selection correction are retained in `oracle-amendment-1/`.
- Earlier 105-check runs used vertex-first public-query sampling; [Debug](prior-runs/debug-vertex-first-105/report.json) and [Release](prior-runs/release-vertex-first-105/report.json) remain intact. `oracle-amendment-2/` records the corrected stratified sampler and explicit interior coverage assertions.
- `initial-native-18-of-24/` preserves the earlier failed native execution. [Initial live attempt](initial-live/report.json) preserves 297/298 passing checks and zero completed collision probes; it is not a collision pass.
- `native-run/` preserves the earlier complete native run before the final transform guard. Final results use a new `native-final/` directory.

No earlier report is overwritten or silently attributed to later source. [Portable cost observations](core-cost-observations.json) use a bounded adversarial 64-quad input near ±20-kilometre heights, not a representative mountain catchment; its coarse source error is about 34 kilometres. Native worker/cook/publication/request timings remain separate from GPU/frame performance.

## Limits and acceptance

This is a static regional diagnostic with discrete selection/snapshot replacement. It adds no geological process, hydrology, source samples or fine landforms. At resolution 64 over 32 kilometres, the source spacing is 500 metres. Finest selection restores that source topology. The hierarchy does not provide whole-globe or cube-face seams, continuous geomorphing, automatic camera streaming, cache stress, production rebasing or a walkable planetary world.

The single asynchronous cook is bounded, but cancellation does not promise to interrupt Chaos immediately; it prevents stale publication while retaining safe ownership. No sustained frame-rate, cold-start, memory-peak or photographic-fidelity acceptance is claimed. Original photographic references, motion review, production traversal and human visual acceptance remain separate gates.

Visual limits remain: interpolated diagnostic colors soften leaf/error boundaries, viewport-only frames have no numeric legend, and subtle relief changes do not prove absence of temporal popping. Closeups intentionally crop the outer footprint and must be read with complementary full views. The cyan basin is terrain color, not physical water. Clouds and horizon are engine background and visibly change between captures; exterior aliasing is retained. Exact source, selection, epoch and pin settings come from the capture metadata.

## Repeating checks safely

Build the current Debug and Release portable targets first. Send independent and native reruns to fresh directories, preserving this complete record:

```sh
planet_phase4_run="$(mktemp -d /tmp/planet-phase4-checks.XXXXXX)"
python3 scripts/verify_terrain.py --binary build/core-release/planet-core --output "$planet_phase4_run/independent-release"
python3 scripts/verify-native-tests.py --output "$planet_phase4_run/native-tests.json"
python3 scripts/verify-terrain-mcp.py --output "$planet_phase4_run/native" --capture
```

Run commands from the repository root. Native tests require a clean idle editor with no owned diagnostic displays and run before the live verifier. Use the project build/launch scripts after closing the clean editor; do not rely on hot reload. The live verifier runs serially against the repository's localhost MCP host and rejects an existing output directory. Its probes, bytes and captures do not grant human acceptance automatically. The final saved-record checker is `python3 scripts/check-phase4-evidence.py`; it does not rerun the editor or model.
