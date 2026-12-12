Phase 2 evidence records a conservative, prescribed-motion spherical mixture laboratory and its Unreal diagnostic display. The portable numerical checks, clean-restart native checks, and live editor controls pass their recorded checks. All six current viewport captures are readable. Human visual acceptance remains ungranted. This evidence does not establish geological realism, terrain generation, or visual fidelity.

The [independent review](review.md) explains the measurements, corrected findings, and open runtime observations. The governing model and interface are [GLOBAL-MODEL.md](../../docs/GLOBAL-MODEL.md) and [GLOBAL-CONTRACT.md](../../docs/GLOBAL-CONTRACT.md).

| Evidence | Recorded result | What it supports |
|---|---|---|
| [Independent Debug report](independent-debug/report.json), [Release report](independent-release/report.json) | 78/78 in each configuration | Spherical mesh geometry, material and formation-moment accounting, actual intermediate allocations, own-plate transport, deterministic recipes, refinement, 13 planted corruptions, and 23 invalid requests. |
| [Core Debug tests](core-debug.xml), [Release tests](core-release.xml) | 5/5 suites in each configuration | Portable C++ and CLI contracts, including custom public-API fixtures for explicitly unresolved repair. |
| [Strip Debug regression](strip-regression-debug/report.json), [Release regression](strip-regression-release/report.json) | 65/65 in each configuration | The five phase-1 strip experiments still satisfy their bounded analytic model. |
| [Unreal tests](native-tests.json) | 12/12 after a clean restart | Process containment, typed geometry, display lifecycle, and `PlanetCompiler.Global.ScheduledPlayback`. The latter observes actual editor scheduling and stopped-state stability with actor ticks disabled. |
| [Global MCP probe](mcp-global.json) | 534/534 recorded checks after a clean restart | Bounded requests, paged histories, equality with standalone output, explicit display changes, and scene-state checks. These checks are not 534 independent physical experiments. |
| [Strip MCP regression](mcp-strip-regression.json) | 59/59 recorded checks | Existing strip compilation remains available through Unreal. |
| [Hot-reload diagnostic](native-tests-hotreload-diagnostic.json), [log](hotreload-review.log) | Earlier 10/11 run retained | The public-API fixture refused its idle-host precondition. Source review and duplicate-registration logs traced the run to a retained older test bound to shutdown module state. |
| [Live editor control review](ui-playback-review.json) | 8/8 recorded checks | Actual checkbox start/advance/stop, snapshot reset, stable stopped state, age/thickness menu selection, and a clean level package. No manual actor tick was used. |
| [Playback diagnostic](playback-initial-diagnostic.json) | Earlier playback property changed; snapshot did not advance | Retained failure that prompted the scheduler correction. Current scheduled-playback and live checkbox observations pass. |

The independent primary fixture uses seed `oracle-global-1847`, with 80 cells and 20 Myr of evolution. Its recipe ID is `fnv1a64-5d9520e1bb4e9346`. The [Unreal mixed history](unreal-mixed.json) uses default seed `1847`, recipe `fnv1a64-82ff565005efbbd3`. The two seeds give different coarse initial placements and event counts; their measurements must not be combined.

The independent tracer comparison at 5 Myr measures area-weighted L1 errors of 0.00745677, 0.00467817, and 0.00299338 on 20, 80, and 320 cells. Mesh and timestep are refined together at approximately matched CFL. A separate fixed-mesh timestep study gives a successive-solution difference ratio of 0.4960. Both studies expose the finite-volume method's numerical diffusion; neither is a geological convergence result or a full-rotation benchmark.

The primary mixed fixture has a 10.79% area-weighted minority-provenance fraction at 20 Myr. Its unresolved correction is zero for these prescribed inputs. This does not remove the unresolved fallback from the model: nonzero fallback is exercised separately through portable C++ public-API tests. Source/sink volume, supported deformation, unresolved deformation, and roundoff retain separate accounting.

All six current images were independently inspected after the clean-restart recapture:

| Capture | Observation |
|---|---|
| [Initial plate view](globe-plate-initial.png) | Readable plate colors and shared-edge ribbons in the current capture. |
| [Middle plate view](globe-plate-middle.png), [final plate view](globe-plate-final.png) | Readable plate colors and shared-edge ribbons; the displayed dominant boundaries change between epochs. |
| [Final age view](globe-age-final.png) | Readable diagnostic cell colors. The screenshot alone does not supply numerical age values. |
| [Final thickness view](globe-thickness-final.png), [opposite view](globe-thickness-opposite.png) | Readable cell colors from two sides of the globe. Thickness is represented by color, not terrain relief. |
| [Earlier native review](initial-native-review/) | Preserved predecessor captures and reports, including discontinuous debug-line overlays. These are historical diagnostics, not the current ribbon implementation. |
| [Before the scheduler correction](pre-scheduler-review/) | Preserves the previous six captures and MCP report, including the [black initial plate capture](pre-scheduler-review/globe-plate-initial.png). |

The black first-capture anomaly did not recur in the clean-restart sequence. Its cause remains unconfirmed; the capture probe and source rendering logic were unchanged for the recapture. Shader readiness is plausible, but this result neither proves a causal fix nor guarantees every first-use capture.

Playback now runs through `FTickableEditorObject` with actor ticks disabled. Automated and live observations demonstrate advancement and stopping on this editor session; they do not establish exact playback cadence or a frame-rate guarantee. The live review ends at 20 Myr in plate mode with playback stopped and the level package clean.

**Caption for all viewport captures:** The background landscape and sky are Unreal engine content. PlanetCompiler contributes the coarse colored diagnostic globe and its overlays. The background terrain was not generated by the compiler. These captures provide no terrain, geological, or visual-fidelity acceptance.

The report files identify their compiler, oracle, and source hashes. Each planted corruption is a deliberately modified saved history, and its `corrupted_output_sha256` identifies the actual named file bytes. Failed and superseded observations remain in this folder so a later pass cannot erase how the result was obtained.
