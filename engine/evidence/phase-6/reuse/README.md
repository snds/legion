# Resident render-component reuse — 2026-09-27

This is a scoped milestone A increment, not planetary acceptance. Exact worker-side geometry comparison permits reuse of an already resident native patch. Tile identity alone is insufficient because neighbour stitching can change indices. The comparison includes origin, every vertex position/normal/color/boundary key, and triangle indices. At most four fresh components upload per tick. Old components stay visible until the complete target partition is ready; only retired components are destroyed.

One request, worker start/end, upload start and publication timestamp are recorded per replacement. Upload wall time and CPU time are distinct; publication CPU time is separate. Submitted camera rows include the age of the camera used to prepare committed geometry. That age grows on a stationary view even while its geometry remains correct. Upload timings cover game-thread component creation and submission across ticks; they do not measure GPU transfer completion. There is no collision preparation yet.

## Executed checks

Core Debug and Release pass 12/12 suites, including exact reorder reuse and rejection of seven geometry mutations. Native build succeeded in 17.22 seconds. The native identity run retains all 384 real component IDs with zero new uploads or retirements. All five flight-end audits compare native positions, normals and triangles with committed compiler geometry; they pass with bounded registered component counts. Seven real flight records independently recompute; ten planted scheduling corruptions are rejected. The earlier twelve frame-evidence corruption checks still pass.

The first discrete lifecycle run failed because it began with the already-active flight globe and recorded that camera as the original editor view. The unchanged native Stop behavior correctly restored its own earlier saved view. The exact failing harness, report and originals remain in discrete/. A clean-lifecycle precondition fixes the harness, and discrete-final/ passes 53/53 checks, including stopping during preparation and restoring the original view. No native restore code was changed for that failure.

## Observations and limits

The same five 20-second routes at 2027 × 1090 measure 119.76 callbacks/s, versus 119.30 in the earlier run. These are render-thread callback timestamps, not GPU completion or presentation. Edge/corner/pole camera-to-preparation distances improved from 5.56/7.26/6.01 km to 1.06/0.97/2.22 km. These are scheduling diagnostics, not certified geometric/pixel errors. Timings were sequential, not a randomized hardware benchmark.

The worst interval regressed from 32.56 to 45.00 ms on the edge route. Two retained edge repeats reached 15.90 and 15.71 ms and did not reproduce it; the original outlier remains unresolved. Do not replace the primary result with the repeats. The longest measured edge publication CPU time was under 1 ms, and accumulated upload CPU per replacement was under 4.35 ms, which does not establish the cause of the render-thread stall.

The implementer inspected the original final crater-low, face-edge and cube-corner PNGs: recognizable synthetic terrain remains, with visible coarse faceting and marking aliasing. No continuous motion or independent adversarial visual acceptance is claimed.

Worker geometry is still regenerated. Compiler-side caching, predictive scheduling, certified curved-surface pixel error, geomorphing, collision and production streaming remain open. Next investigate long-frame tails and continuous transitions before accepting milestone A.

## Reproduction

Use the normal build/launch scripts. Run scripts/verify-scale-reuse-mcp.py for the native identity check; it refuses to overwrite identity.json. Run scripts/verify-scale-flight-mcp.py --output NEW_FOLDER for all routes, or add --routes edge for a focused repeat. Run scripts/verify-scale-globe-mcp.py --output NEW_FOLDER for the separate discrete checks. These tools refuse existing reports: preserve the previous evidence first. Recompute saved measurements using scripts/test-scale-reuse-evidence.py. Rebuild this report using scripts/build-scale-reuse-report.py.

The baseline in ../flight/ and the earlier phase-six manifest remain historical snapshots. This increment has a separate manifest binding its final implementation, verifier sources, core archive, native binary and artifacts.
