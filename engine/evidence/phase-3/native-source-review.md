# Independent phase 3 native source review

Reviewed on 2026-09-10 in `build/worktrees/region-unreal`. Scope: native lifecycle and request identity, ground/query geometry, bounded work, water overlays, malformed-result guards. This is a read-only source review plus independent clipping arithmetic on existing core JSON. I did not launch, control, build or test a live editor. Native automation and MCP execution evidence belongs to the integration run.

## Findings and resolution

1. **Negative physical coefficients accepted — resolved in source.** The original finite-only check admitted negative rainfall/process/material values. `PlanetRegionData.cpp:75–83` now rejects negative coefficients, invalid fractions, excessive rain/detachment, and zero discharge reference or change limit. A negative-rainfall fixture was added.
2. **Negative cumulative budgets could preserve closure — resolved in source.** For example, equal negative precipitation and ocean export passed the old residual check. Lines 211–233 now reject negative physical inventories and cumulative transfers while allowing signed residuals, and explicitly reject nonfinite derived sums/residuals. The added paired-negative-budget fixture targets this former false pass.
3. **Retry work omitted from cumulative limits — resolved in source.** Lines 214–218 now count accepted `internal_steps` plus `stability_limited_steps` against both the 4096 attempt cap and the 20 million node-work cap. The final `PlanetRegionTests.inc:85` regression sets the second snapshot retry count to 4096 while its accepted-step count remains 1; this reaches 4097 total attempts and must be rejected. The fixture is otherwise the valid plane output, so the assertion directly targets retry accounting. Source and assertion are verified; native execution remains part of the integration run.
4. **Coastal water had no triangles — resolved in source.** The former all-three-nodes-wet rule could not display ocean water because ocean nodes occupy only the outer boundary row. Lines 260–280 now clip the actual piecewise-linear ground triangles incident to explicit ocean nodes at sea level. The polygon stays inside its original triangle, uses native winding, excludes lake-mask triangles, and does not extend the patch. A real mountain-coast fixture now requires coastal triangles and checks winding/footprint.

Independent arithmetic replay of this clipping rule on saved core histories checked all 21 snapshots: mountain-coast has 96 initial and zero final coastal triangles; lake-spill has 48 at both endpoints; plane has zero. All generated triangles had expected source winding and remained within the patch. The final mountain-coast disappearance follows filling the fixed coastal nodes to sea level; it is not an offshore-ocean reconstruction.

## Other reviewed behavior

- The regional request retains the exact immutable parent recipe, selected epoch/cell, and source column metadata before the current job slot changes. Rejected requests preserve current displays; accepted replacements clear owned displays.
- Worker compilation and render-data preparation are bounded and off the editor game thread. Node-history records are capped at 40000; mesh dimensions, output size and simulated work are bounded. Procedural mesh section upload still occurs on the game thread and requires actual integration timing evidence.
- Ground rendering uses the recorded triangle topology and source-to-native metre/centimetre coordinate mapping. Surface query reads the current procedural ground vertex/index buffers, applies the explicit inspection transform, and chooses the first containing triangle at shared edges. No separate bilinear or routing-height surface is queried.
- Playback uses one editor ticker with a weak actor owner; destruction stops playback, removes its named realtime override, releases the ticker/data, and leaves unrelated actors alone. Stale display IDs and PIE are guarded. No new lifecycle blocker found.

## Remaining limits

- Native validation checks structure, identity fields, material/ledger consistency and meaningful coefficient constraints. It is not a second execution of the scientific model: it does not recompute the recipe hash or enforce every portable-core coefficient range. Independent numerical verification remains necessary.
- Lake water is the declared fully wet triangle visualization of a lumped nodal reservoir; its visual volume does not equal the reservoir budget in general. Coastal water is external-ocean clipping only on supported boundary triangles. Flow ribbons are connectivity diagnostics, not hydraulic width or channel geometry.
- This remains a separate planar inspection patch with no collision, traversal, stitched neighboring regions, or continuous orbit-to-ground surface. This review makes no runtime latency, screenshot fidelity, or all-tests-passed claim.

## Reviewed file provenance

Hashes identify the final source bytes reviewed after the focused retry-overflow assertion was added, before integration. These are not native test-execution results.

- `PlanetRegionData.cpp`: `127cf5912315addb0cab008a9fed8df4a54c4664e2e410e585f8664e95f7963d`
- `PlanetDiagnosticRegion.cpp`: `755b8cfd8a9439974a360eea10a0adff337ba4d4f992f23059e57d24da698396`
- `PlanetRegionTests.inc`: `0c5290f3055fe2009f5a17ba70b29323def517b2d6f2ec3ccc7b71b3d7fd6a7d`
- `PlanetCompilerTools.cpp`: `af9c4a1fb0fc2c936fcd1c6df81522de6baeb9522dbaf206b3528f359b15bd6f`
