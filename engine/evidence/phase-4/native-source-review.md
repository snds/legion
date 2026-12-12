# Independent native terrain source review

No remaining source-level blocker was identified in native commit `e4f0d5e24bcc8c1b3fb39a6c2b2485a5a28e3545`, integrated as `8a9faa90dbf7e090e36f0b210a179db6d5b93cb9`. Six findings are resolved in source. The final coordinator native run passed **24/24**, including the collision-child transform regression and a real collision hit after restoring the component. This review does not claim completion of the full collision-probe or visual gates.

Reviewed on 2026-09-12 by **Codex / terrain_core / Codex desktop / personal Mac**. The reviewer implemented the portable core but did not author the native implementation. The native owner applied every fix. This review used read-only source and retained result inspection, with no builds, editor calls or implementation edits. The companion [JSON receipt](native-source-review.json) pins all ten reviewed native source files to matching bytes in the owner and integration commits.

## Review history and limits

The initial review covered native `3d1221930d3b82564eca4453e94f01ee4e219ba7`, integrated as `b6fc8ae23d2f4ff5068f3c2e933ddaa447138251`, and resolved N1–N3 below. Its exact [Markdown](prior-runs/initial-native-source-review.md) and [JSON](prior-runs/initial-native-source-review.json) are preserved. That source-only review missed two defects subsequently exposed by execution: declared root placement was rejected and worker readiness markers resolved from the wrong directory.

The [initial native result](initial-native-18-of-24/native-tests.json) passed 18/24, failing the terrain collision lifecycle and all five terrain worker tests. The [initial live result](initial-live/report.json) passed 297/298 preliminary checks before publication failed at the declared `[0,0,10000000]` cm pose. It ran **zero actual probes**; the preliminary successes are not collision evidence.

Native `ce2e46292060a057b3e04dabf22699012e4845ca`, integrated as `75e8c066d6554e168378a36442789467851c0639`, fixed those two runtime causes. Its [retained native result](prior-runs/native-before-child-guard/native-tests.json), checked at `2026-09-12T18:17:01.560583+00:00`, reports **24/24**, no failures or skips, in **11.7000 seconds**. The reviewer independently read the result, including successful terrain contract, real collision lifecycle and five worker tests. Follow-up source inspection then found N6: that normal-pose result did not exercise subtle or absolute child-transform divergence. The final reviewed commit fixes N6 and adds the targeted regression described below.

The final [native result](native-tests.json), with receipt timestamp `2026-09-12T18:25:32.535720+00:00`, reports **24/24** in **11.4009 seconds**. Every test entry is Success with no errors or warnings. The reviewer independently read that result and the [saved editor log](native-tests-editor.log), which records successful terrain worker, collision lifecycle and contract completion at lines 2197–2242. The JSON receipt pins both files. This closes the native automation gate for the reviewed source, including N6; the full world-coordinate probe run remains outside this review’s completed claim.

## Scope and method

Compared the native implementation with [the frozen terrain contract](../../docs/TERRAIN-CONTRACT.md). Inspected the regional cache bridge, external worker and byte/deadline bounds, canonical hashes and source validation, hierarchy/selection reconstruction, triangle preparation, uploaded-buffer query path, real engine traces, cook/component ownership, publication, cancellation, clear, world cleanup and module shutdown.

Installed Unreal 5.8 source was used to check async physics-cook completion, body registration and tracing, procedural-mesh collision handling, bounded Mac pipe reads, transform-comparison tolerances and absolute component transforms. These checks support the source analysis; they do not substitute for executing runtime gates.

## Resolved findings

### N1 — Unused hierarchy error bounds were trusted (P2)

Exact overlay reconstruction originally covered only selected leaves and their active masks. A mutation that sets an otherwise flat root's unused `mask_error_m[1]` and `max_error_m` to 1 while its active mask remains zero would pass the old inspected checks. Mandatory metadata could therefore be forged under the same source/request identity and influence selection. The pre-fix native path was not executed by the reviewer.

The validator now reconstructs all sixteen masks for every coarse tile before selection and retains interruption checks. See [PlanetTerrainData.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainData.cpp), lines 153–160, and the planted unused-mask rejection in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 50. Fixed in the initial reviewed native commit; the containing terrain contract test passes in the retained earlier and final 24/24 results.

### N2 — Query and trace omitted the actual transform (P2)

Individual query and trace responses lacked the required `inspection_transform`. Query now reports the ground component transform; trace reports the actual collision component transform. See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 166 and 181. Presence checks are in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 96. Fixed in the initial reviewed native commit; the containing collision lifecycle test passes in the retained earlier and final 24/24 results.

### N3 — Trace identities could conceal a stale collision record (P2)

Both trace revision fields originally came from the collision record, so the response did not separately identify the display. The coordinator settled `revision_id` as the active display identity, `collision_revision_id` as the actual cooked-record identity, and `source_id` as the cooked source. A missing/stale collision record or source mismatch is rejected before the engine trace runs.

See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 176–181, and the planted stale-record rejection in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), line 97. Fixed in the initial reviewed native commit; the containing collision lifecycle test passes in the retained earlier and final 24/24 results.

### N4 — Declared root placement was rejected (P1)

An unattached root stores the actor's world translation in its relative transform. Requiring root-relative identity rejected the normal inspection placement and prevented cooked terrain from publishing. The fix checks the root/child attachment relationship and declared actor pose, requiring relative identity only for the child. Separate cook, transform and editor-state diagnostics identify publication failures.

See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 88–112. The lifecycle test directly asserts initial placement support and proceeds to real collision in [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), lines 83–94. Fixed in `75e8c06`; verified by source inspection and the retained successful native collision lifecycle.

### N5 — Worker fixture marker used the wrong base directory (P2)

A possibly relative `ProjectSavedDir` marker was passed to a child launched from the repository root. The child resolved it elsewhere and failed before readiness, so five worker cases never reached their intended behavior. The fixture now constructs an absolute Saved path from the repository root, asserts it is absolute, and records each worker's terminal state and duration.

See [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), lines 154–162, and the child marker write in [adapter_child_fixture.py](../../tests/adapter_child_fixture.py), lines 32–37. Fixed in `75e8c06`; source inspection and the retained successful five worker cases support the correction.

### N6 — Collision child could diverge while the transform guard accepted it (P2)

At `75e8c06`, the relative-identity comparison used Unreal's default `1e-4` tolerance and did not verify the child's actual world pose. Scale `1.00005` passed that guard while permitting 0.8 m displacement at 16 km. An absolute-location flag could retain relative identity while collision was at world zero and displayed ground was at `1e7` cm. Installed engine source confirms both behaviors. The reviewer did not execute a pre-fix native mutation.

The final guard explicitly uses `1e-12` relative tolerance, rejects all three absolute-transform flags, and compares actual collision and ground world transforms with `1e-8` cm translation and `1e-12` rotation/scale tolerances. See [PlanetDiagnosticTerrain.cpp](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetDiagnosticTerrain.cpp), lines 88–103.

The regression alters the registered collision body with subtle scale and absolute location, confirms the mutations took effect, and requires guard, query and trace rejection. It also rejects absolute rotation/scale flags, restores the saved flags and relative pose, and checks another real hit within 0.02 m. See [PlanetTerrainTests.inc](../../unreal/PlanetCompilerHost/Source/PlanetCompilerHost/Private/PlanetTerrainTests.inc), lines 99–118. **Fixed in `8a9faa9`; the final native result reports Success for the collision lifecycle containing these checks, with completion corroborated by the editor log.** Normal-pose probe success cannot establish rejection of these transformed-child cases.

## Other reviewed behavior

Pending cooks have actor-independent strong UObject ownership, with body setup retained through completion; active collision retains the successful cook. Clear and world cleanup invalidate the actor generation and cancel pending publication. One preparation/cook is accepted at a time. Preparation, JSON validation and buffer construction use captured immutable data on a worker. Ordinary tool calls do not wait for cooking; shutdown drains owned completion rather than claiming hard preemption.

Selection reconstruction reapplies predicates when balance introduces children, including the nonmonotone error case. Vertices are quantized once for render and collision. Queries read the actual procedural-mesh CPU section; traces invoke the owned collision component's `LineTraceComponent`. Rendering remains collision-disabled, and body registration is checked before publication. No further actionable source defect was identified in these paths.

## Gates outside this review's completed claim

1. Independently review at least 10,000 real collision probes against actual uploaded float triangles, across selections, snapshots, seams, corners, diagonals and negative ground, including misses and maximum/percentile disagreement against the 0.02 m gate. The coordinator reported a normal-pose pass; this reviewer has not audited that report.
2. Complete separate live lifecycle evidence for stale jobs, source expiration, full replacement, world cleanup and shutdown, with editor-state preservation.
3. Exercise actual Details controls and independently review original-resolution coarse/mixed/finest, seam/corner, pin and before/after replacement captures.
4. Complete evidence hashes, retained failure records, the evidence checker and canonical handoff.

Source inspection and the retained native test result do not establish full collision accuracy, absence of visual seams or frame-time performance. No continuous geomorphing, cube-face traversal, streaming/cache stress, new physical detail or original photographic fidelity is claimed. Production traversal acceptance remains open.
