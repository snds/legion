# Regional experiment review

Status: numerical checks, the rebuilt native host's 17/17 automation checks, 1,771/1,771 live regional checks and eight actual control checks pass. Eleven final native captures show the compiler patch and have been inspected. Human visual acceptance remains pending.

## Scope and review method

The accepted outcome is one conditioned regional catchment tied to a full global recipe, an exact epoch and a source cell. Initial relief, rainfall and process coefficients are explicit authored inputs. Regional heights are not inferred geological elevation. Fixed exported triangles define both the portable surface and native queries. Finite reservoir water is separate from routing fill; sediment is solid-equivalent material with zero porosity. Nested reservoirs, calibrated landforms, collision, streaming and continuous orbital landing are outside this contract.

Core and Unreal implementation use separate worktrees. An independent verifier reads actual executable output and independently reconstructs triangle areas, parent provenance, frame bounds, minimax routing, water storage and material budgets. Its public-API harness exercises nonzero boundary water/solid forcing and limiting cases unavailable through the narrow CLI. Saved corrupted outputs and actual invalid requests test failure detection. The root coordinator checks the live native output against standalone bytes and independently reconstructed ground-buffer signatures and surface queries.

## Findings and corrections

- The first tangent/radial discrepancy bound used zero local height and missed negative coastal terrain. It now uses a conservative lower radial bound based on the bedrock base.
- An inherited continental fraction at global epoch 3 was `1.0000000000000002`. Exact `[0,1]` validation incorrectly rejected the valid parent. Validation now accepts the global model's bounded rounding tolerance and retains the original metadata without clamping it.
- Native `routing_changed_nodes` was bounded by the number of nodes, although it accumulates changes across internal steps. The accumulated value is now bounded by the declared internal work.
- Initial native validation checked ledger types but did not reconstruct physical solid inventory, finite reservoir storage or closure. Direct malformed-result checks now cover those accounts, reservoir capacity and inland/ocean water depth.
- A second native review found that finite-only coefficient and ledger checks could accept negative forcing or balanced negative external accounts. It also identified omitted retry work in the accumulated-work guard. Explicit validity checks now cover both failures.
- The conservative fully-wet water mesh had no coastal triangles when only the final row of nodes was ocean. Coastal water now clips actual triangles incident to declared ocean nodes against the sea plane, staying inside the exported footprint. The lake display approximation remains explicitly labeled.

The integrated Debug and Release builds each pass 112/112 independent regional checks, including all 24 planted corruptions, plus 78/78 global and 65/65 strip regressions. All seven portable suites pass in both configurations.

The first independent run was 84/86. Its report file was subsequently overwritten; `initial-observed-diagnostics.json` is explicitly a reconstruction of the observed summary and diagnostics, not an original report or hash claim. The original intermediate 104/106 Debug directory is retained with its exact report hash. Its two failures came from oracle assumptions about land-only runoff and direct ocean rainfall; the corrected checks follow the already documented model semantics, with no core change. Final regional runs pass in both integrated configurations. Two parent seeds still fail the inherited global thickness guard before regional work; actual repeated rejections remain explicit limitations.

## Limits that remain by design

The fixed lake mask and protected initial spill rim permit a bounded single-reservoir problem. Water volume uses a lumped nodal hypsometry; a native mesh containing only fully wet triangles is a display approximation, not an exact geometric volume reconstruction. Quasi-steady channel runoff has no channel storage or free-surface dynamics. Frozen-ground event splitting and morphology updates have measured discretization error. Conservation alone does not establish physical calibration.

Native surface queries audit the CPU procedural-mesh buffers used for upload; Unreal normally converts local coordinates to floating point for GPU rendering. Query accuracy does not establish physics collision. Collision is disabled because this Unreal editor path cooks procedural collision synchronously. Full-resolution production frame/GPU performance, first-use readiness and the original visual-fidelity gates remain separate from the completed diagnostic capture/control inspection.

The inspected lake shoreline is jagged because partially wet triangles are omitted. Pastel scene exposure and thin drainage lines limit contrast, while small terrain changes remain subtle in the full 32-kilometre view. Engine clouds remain visible around the separate inspection patch. The captures establish a readable diagnostic of recorded data, not photographic landforms, geological realism, continuous planetary traversal or production performance.

The earlier proofboard side-accent finding was fixed during phase one, with no suppression. Its saved review remains in `evidence/phase-1/review.md`; phase three does not broaden that historical browser presentation work.

## Initial native execution

The first clean integrated editor run passed 16/17 tests. The regional scheduled-playback fixture still called the globe display API and tracked the globe actor, so it failed before creating a region. `native-tests-initial-16-of-17.json` retains the original failed run. The corrected fixture exercises the real regional scheduler and preserves the actual failure response if setup fails; production scheduling was not established by the initial run.

The corrected clean native run passed all 17 tests, including real editor-scheduled regional playback. That correction changed the private test fixture only; `before-focus-fix-native-tests.json` preserves the successful run and the earlier failure remains preserved separately. The live global regression passed 522 checks across three byte-equal histories; the strip regression passed 59 across five histories.

## Native view targeting correction

The first live regional run passed 1,753 data and interface checks, including five byte-equal histories and 90 triangle-based surface queries. Its 11 captures nevertheless showed engine starter terrain or sky instead of the compiler patch. Those numerical results did not establish visible rendering. The original report and all 11 images are retained together in `initial-view-targeting-failure/`.

The native focus path did not reliably move the reported editor camera to the region. Inspection placement also depended on the preceding viewport direction; the observed patch was placed roughly 19 kilometres below world zero. Source checkpoint `a112e1c` gives the transient region a deterministic inspection origin at `(0, 0, 10000000)` centimetres and sets the inspection camera immediately. This changes display placement and focusing only. The declared source frame, exported ground triangles, one-metre-to-100-centimetre mapping and absence of vertical exaggeration remain intact. The native fixture now checks focus behavior. On 2026-09-12 the fresh build completed in 10.55 seconds and all 17 native tests passed in 7.13 seconds.

The repeated live regional run passes 1,771/1,771 checks. Five complete histories match standalone compiler output byte for byte, including the 64-quad/eight-step case. Ninety probes independently check actual triangle identity, barycentric position and source/native mapping across cases and epochs. The 11 replacement captures show the compiler patch at initial, middle and final states, in elevation, drainage and sediment modes, and from close, top and opposite views. Independent inspection found the first top view cropped two corners. The replacement uses a 20% wider view; `top-framing-correction/` retains the original image and its capture metadata. Image inspection remains distinct from human acceptance.

Eight actual Slate control checks pass in `ui-playback-review.json`: the playback checkbox starts and stops recorded playback, the real editor scheduler advances revisions, Snapshot Index's Reset to Default returns to the first snapshot and stays stopped, and the Mode menu selects drainage and sediment. All sampled states keep the same display identity and leave the level package clean. `ui-review.json` binds the final capture review to exact image bytes and records the remaining diagnostic limitations.
