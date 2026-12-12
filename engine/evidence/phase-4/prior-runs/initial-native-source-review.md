# Independent native terrain source review

No remaining source-level blocker was identified after three findings were fixed. This is a source review; native execution and visual acceptance remain pending at this checkpoint.

Reviewed on 2026-09-12 by **Codex / terrain_core / Codex desktop / personal Mac**. The reviewer implemented the portable core but did not author the native code. The native owner applied the fixes; the reviewer inspected the updated source. No builds, editor calls or implementation edits were performed during this review.

The reviewed native commit is `3d1221930d3b82564eca4453e94f01ee4e219ba7`, integrated in the root checkout as `b6fc8ae23d2f4ff5068f3c2e933ddaa447138251`. Root source bytes were rechecked while writing this record and still match that integration. The companion [JSON receipt](native-source-review.json) records SHA-256 hashes for all ten changed native files.

## Scope and method

Compared the native source with [the frozen terrain contract](../../docs/TERRAIN-CONTRACT.md). Inspected the regional cache bridge, external worker and byte/deadline bounds, canonical hashes and source validation, hierarchy/selection reconstruction, triangle preparation, uploaded-buffer query path, actual engine trace path, cook/component ownership, publication, cancellation, clear, world cleanup and module shutdown.

Installed Unreal 5.8 source was used to check the behavior of `UBodySetup::CreatePhysicsMeshesAsync`, its game-thread completion, `UPrimitiveComponent` body registration and traces, the procedural mesh component's collision-data handling, and the Mac pipe reader's bounded 32 KiB reads. These checks support the source analysis; they do not substitute for executing the native tests.

## Fixed findings

### N1 — Unused hierarchy error bounds were trusted (P2)

Before the fix, exact overlays were recomputed only for each selected leaf's active mask. Unused hierarchy masks and their maximum could be forged while retaining the same source/request identity. A concrete mutation sets an otherwise flat root's `mask_error_m[1]` and `max_error_m` to 1 while its selected mask 0 remains zero. This corrupted mandatory metadata would pass the old checks by source inspection; error selection could also consume the forged bound. The reviewer did not execute that pre-fix native path.

The final validator reconstructs all sixteen masks of every coarse hierarchy tile before selecting leaves, preserves interruption checks, and reuses the verified results for selected geometry. See [PlanetTerrainData.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainData.cpp), lines 153–160. The planted unused-mask rejection fixture is in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 50.

**Disposition:** fixed and verified by source inspection. Native execution of the fixture remains a coordinator gate.

### N2 — Query and trace results omitted the actual transform (P2)

Status and mesh responses carried the inspection transform, but individual query and trace responses did not satisfy the frozen response requirement. The final query now reports the ground component transform, and the final trace reports the collision component transform. Unsupported transform edits remain rejected.

See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 150 and 165. Presence checks for both responses are in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 95.

**Disposition:** fixed and verified by source inspection. Native execution of the checks remains a coordinator gate.

### N3 — Trace identities could conceal a stale collision record (P2)

Both trace revision fields originally came from the collision record. They therefore did not separately report the displayed revision and could conceal a stale display/collision relationship. The coordinator settled the final field semantics: `revision_id` identifies the active display, `collision_revision_id` identifies the actual cooked record, and `source_id` comes from the cooked data. A missing/stale record or source mismatch is rejected before the engine trace runs.

See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 160–165. The planted stale-record rejection and explicit diagnosis fixture is in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 96.

**Disposition:** fixed and verified by source inspection. Native execution of the fixture remains a coordinator gate.

## Other reviewed behavior

The pending cook has an actor-independent strong UObject owner; its body setup remains referenced through completion. An active collision component retains the successful cook record. Clear and world cleanup invalidate the actor generation and cancel pending publication; completion cannot republish through a destroyed or obsolete actor. One preparation/cook is accepted at a time. Preparation, JSON validation and buffer construction run on a worker using captured immutable data. Ordinary tool calls do not wait for the cook. Shutdown drains the owned completion rather than claiming hard preemption.

The native selection reconstruction reapplies selection predicates when balance introduces children, including the nonmonotone error case. Emitted vertices are quantized once for both render and collision data. Queries read the actual procedural-mesh CPU section; traces call the owned collision component's real `LineTraceComponent`. Rendering remains collision-disabled, and body registration is checked before publication. The source review identified no further actionable defect in these paths.

## Runtime gates still open at this checkpoint

1. Run the coordinator build and the complete expected **24 native automation tests**, retaining actual results.
2. Run at least **10,000 independent native probes** against real collision and actual uploaded float triangles across selections, snapshots, seams, corners, diagonals and negative ground. Report misses and maximum/percentile disagreement against the **0.02 m** gate.
3. Exercise cancellation, deadlines, output limits, stale jobs, source expiration, replacement, pending-cook cancellation, clear, world cleanup and shutdown. Verify preservation of the previous complete revision and editor state.
4. Exercise actual Details controls and independently review original-resolution coarse/mixed/finest, seam/corner, pin and before/after replacement captures.
5. Complete the evidence hashes, retained failure records, evidence checker and canonical handoff.

Source inspection does not establish real collision accuracy, runtime lifecycle safety, absence of visual seams or frame-time performance. Discrete topology changes, no continuous geomorphing, no cube-face traversal, no streaming/cache stress and no new physical detail remain declared limits. Original photographic fidelity and production traversal acceptance remain open.
