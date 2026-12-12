# True-scale landmark globe — initial milestone

This fixture uses a 6,371,000 m reference radius with no inspection scale reduction. It is an authored synthetic surface, separate from the earlier geological-history and regional fixtures. It does not establish geological realism.

## Inspect it

Start Unreal with `scripts/launch-unreal.sh`. Through the local `PlanetCompilerHost.PlanetScaleTools` toolset, call `StartScaleGlobe`. Select **PlanetCompiler — true-scale landmark globe** in the Outliner. Its Details panel provides **Orbit**, **Approach Crater**, **Low Pass**, **Cross Face Edge**, and **Opposite Side**. **Follow Camera** controls adaptive rebuilding during manual viewport travel. The altitude measurement is above the reference sphere; preset and MCP travel altitudes are above the authored surface.

`TravelScaleGlobe` accepts latitude −90…90°, longitude −180…180°, and surface altitude 10…30,000,000 m. `GetScaleGlobeStatus` reports preparation, publication, counts and saturation. `StopScaleGlobe` removes the transient fixture and restores the prior camera and initially visible actors. A locked, orbit-mode, non-perspective or Play-session viewport cannot start travel. Do not run another camera driver concurrently. No map is saved by this fixture.

## Reference features

- Continental shapes and blue terrain basins identify broad regions. Blue is surface color; there is no separate ocean mesh.
- Ridges, rolling relief and deterministic color variation provide references across all six faces.
- An elevated north-pole island contains a crater with its rim 16 km from the centre. Dark bands mark 1, 5, 10, 25, 50 and 100 km radii. They can alias at coarse mesh resolution and are not screen-space precision rulers.
- **Approach Crater** is 40 km above the surface; **Low Pass** is 500 m above it. The camera changes position on the same full-size sphere.

## Evidence and limits

`native-scale.json` records seven discrete camera poses, original PNG hashes, camera locations and runtime measurements. `proofboard.html` displays those original captures. `checks/` retains executed build/test logs; `manifest.json` binds final source and artifacts. The earlier review folders preserve narrow-ring and featureless-basin findings, plus a stale native-library run. Their intermediate source builds were not separately frozen. The final native status exposes the linked core archive hash; the verifier compares it to the tested archive. Build rules now invalidate native compilation when that archive changes.

Portable checks independently count oriented triangle edges across the complete sphere, verify all six faces and deterministic partitions, and compare independently uploaded shared vertices. The native run checks actual camera direction/radius, bounded publication, PNG capture, camera restoration and stop/restart. These are tests of an initial fixture, not independent adversarial visual acceptance. Human review is pending.

The worker builds a complete replacement off the editor thread. At most one preparation and one replacement are active; up to four patch components are created per editor tick. All old patches stay visible until the complete replacement is ready. The final visibility swap and component teardown still happen on the editor thread. No measured per-frame budget is promised.

The near views saturate the 384-patch cap. Selection uses a distance heuristic, not phase five's certified pixel-error contract. Distant patch upload precision is poorer than near-camera precision. Camera cuts can show old coarse geometry until a replacement arrives. There is no collision, disk/network streaming, tile cache, geomorphing, or continuous-flight/frame-pacing acceptance yet. The native 10 m travel lower bound is an input bound, not a tested landing guarantee.

Next acceptance work: drive a continuous orbit-to-ground route and low flight across face edges/corners; record the committed geometry against each rendered camera, frame times and visible detail changes. Then address measured scheduling, precision and collision failures before claiming planetary camera-following acceptance.
