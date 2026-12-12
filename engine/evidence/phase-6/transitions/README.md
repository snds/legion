# Sampled transition diagnostic — five-route baseline complete

[Review the findings](proofboard.html). All five final 20-second routes passed at 2027 × 1090: 477 measured replacements, zero skipped probes, 110.85 instrumented render callbacks/s, longest interval 25.40 ms. These are not GPU presentation FPS or continuous visual acceptance. Source and native core remain those tested in 13 Debug/Release suites and the successful native build.

The probe compares old/new uploaded-precision triangles along 45 view rays on one additional bounded worker. Enable it with StartScaleFlight(..., measureTransitions=true). Independent plane/edge witness checks replay all five routes and reject 18 planted corruptions. Actual native component geometry matches core output after each route. Witness replay does not prove nearest-hit selection over every triangle.

Descent's largest witness alternates between far-side exit and near-side entry: its 12,644 km ray-distance delta is not terrain displacement. The separate four-patch junction case exposes micrometre uploaded gaps. Edge/corner/pole largest sampled ray-distance changes are 0.397/2.636/221.270 m, not vertical height changes or whole-screen bounds. Material and shading transitions remain unmeasured. Earlier cadence evidence, including the 45 ms outlier, remains unchanged. The lower current average is not an isolated measurement of probe overhead.

## Preserved failures and recovery

- attempt-1: valid stationary/descent/edge, then rejected corner covering only 17.6 of 20 seconds; pole not run.
- locked-attempt: rejected warmup timeout; Mac lock subsequently confirmed.
- occluded-attempt and raised-attempt: completed state but zero submitted views/callbacks after unlock; rejected.
- reset-preflight: fresh owned globe lifecycle restored a valid five-second stationary recording. The harness now stops/recreates its own globe at the start. This does not isolate the native observer failure's cause.
- startup-failure and initial-failure: initial connection refusal and the original junction-ray fixture failure, with explanation and reproductions.

All four invalid recording files are regression inputs and remain rejected. Root route files and summary.json are the completed baseline; do not overwrite them. New runs must use another output folder. checkpoint-incomplete-manifest.json preserves the earlier checkpoint's hashes; its source/page paths describe historical versions.

## Reproduce the evidence checks

```
python3 scripts/test-scale-transition-evidence.py
python3 scripts/build-scale-transition-report.py
```

The fresh full run is retained in flight-final.log. manifest.json binds the final evidence and source/binary versions. Next implementation contract: [watertight uploaded seams](../../../docs/INTENT-PHASE6-SEAMS.md). Collision remains subsequent. The living roadmap records progress without accepting the full traversal milestone.
