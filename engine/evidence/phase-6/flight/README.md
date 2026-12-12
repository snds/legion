# Continuous planetary flights — 2026-09-26

Five 20-second native editor routes measured a weighted average of **119.30 render callbacks/second** at 2027 × 1090 on this Apple M3 Max. The descent averaged 119.57; edge 119.26; corner 118.89; pole 118.91; stationary 119.86. The longest callback interval was 32.56 ms.

These are bound-viewport render-thread post-view-family timestamps, not GPU completion or monitor presentation measurements. Each route warms up and waits for its initial terrain. No screenshots are requested in timed runs. Post-run read-only console queries found t.MaxFPS=0, r.VSync=0 and r.VSyncEditor=0; these values do not establish every possible editor/system pacing limit.

## Reproduce and review

Build with `scripts/build-unreal.sh`, launch with `scripts/launch-unreal.sh`, then run `python3 scripts/verify-scale-flight-mcp.py`. This replaces route records; preserve this evidence before another run. Replay without Unreal using `python3 scripts/test-scale-flight-evidence.py`. Five real reports pass; twelve deliberately corrupted reports fail. `StartScaleFlight` accepts stationary, descent, edge, corner or pole and a 5–60 second duration. `GetScaleFlightResult` returns the bounded recording. StopScaleGlobe terminates the diagnostic and restores the prior editor view.

All moving low routes end at 500 m above the authored surface. Descent starts 20,000 km above it; edge crosses longitude 45 degrees, corner crosses the cube corner, and pole crosses the north pole. Full raw timestamps, actual submitted camera samples, publication counters and committed preparation origins remain in each route JSON. The weighted average is sum(frame count minus one) divided by sum(last timestamp minus first timestamp).

`proofboard.html` shows interval peaks, metrics and a separate six-image descent. `visual-descent.json` retains original hashes; these captures were excluded from the FPS run. Implementer inspection of all six original images found the globe, island and crater identifiable throughout the sequence. Coarse faceting and marking aliasing remain. Four-second spacing cannot establish smooth transitions or absence of popping. This is not independent adversarial acceptance.

## Next measured issue

Low-flight routes replaced terrain 22 times in 20 seconds. The maximum distance between the current camera and the camera used to prepare committed terrain was 5.56 km at the face edge, 7.26 km at the corner and 6.01 km at the pole. During fast orbital descent it reached 2,556 km. This is a scheduling diagnostic, **not a certified geometric or pixel error**. Next instrument preparation/upload/publication age and assess visible detail transitions before changing the scheduling policy.

Collision, streaming, cache reuse, geomorphing, certified screen-space error, 10 m landings, other hardware and production performance remain unaccepted. The synthetic globe is not a geology generator. The earlier discrete-pose manifest is preserved unchanged; the separate flight manifest fingerprints this increment.
