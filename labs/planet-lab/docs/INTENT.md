# Planet Lab — independent planetary experiment

## Outcome
A self-contained browser application in `planet-lab/`, with its own package and launcher, generates seeded terrestrial worlds and lets Sean inspect geology, bathymetry, weather, night settlement patterns, volumetric clouds, embedded lightning, and continuous descent from orbit to ground. It imports no Legion application code. Existing files are outside the working set.

## Context profile
personal-solo, confirmed by Sean's independent/additive request and snds/legion remote. User brief authorizes implementation; the review surface is the running application.

## Northstar
NASA/ESA/JAXA original orbital imagery for physical cues; official SpaceEngine, Star Citizen and The Expanse sources for presentation and traversal. Source research is independently assigned. No real Earth color map may masquerade as generated geography.

## Fidelity / acceptance
1. Seed changes geography; repeated seed reproduces it (numeric test).
2. Plate motion classifies convergent/divergent/transform boundaries and controls elevation; geology is identified as a reduced model, not a validated geodynamic solver (numeric invariants + diagnostic view).
3. Sea level cuts the actual height field; water depth is sea level minus terrain (tests + bathymetry view).
4. Weather evolves over a sphere; clouds have thickness, extinction, sun lighting and embedded storm emission (motion capture + cloud toggles).
5. Inhabited lights follow habitable lowland/coastal population clusters and connections, disappear over water and in the day; uninhabited switch removes them (tests + night pose).
6. Same planet and same camera traverse orbital distances to surface clearance without scene substitution; altitude is in real kilometres/metres (camera samples + surface pose).
7. Report actual frame time and internal resolution. Target p95 <=16.7ms on this device, without claiming target until measured (browser measurement).
8. Native stills and sampled descent frames are critiqued against named high-resolution references; failed criteria remain visible (evidence report).

## Task graph / ownership
- R: coordinator/implementor — root; owns runtime, renderer, camera, integration, capture; no dependencies.
- G: implementor — geology agent; owns `src/world.js`, `src/world-worker.js`, `tests/world.test.js`; no dependencies.
- N: researcher/verifier — northstar_research; read-only source research, then `docs/NORTHSTAR.md` and engine recommendation if asked; no dependencies.
- U: implementor — UI agent; owns `index.html`, `src/style.css`, `src/ui.js`; consumes the interface below.
- V: verifier — independent agent after implementation; reads captures + sources and records remaining failures; depends R/G/U/N.

## Shared interface
World: `generateWorld({seed,width=1024,height=512,plateCount=18})` returns `{width,height,data:Float32Array,lights:Uint8Array,stats,plates,landing:{lat,lon}}`. Equirectangular pixels: x longitude -PI..PI, y latitude -PI/2..PI/2; direction `[cos(lat)*cos(lon),sin(lat),cos(lat)*sin(lon)]`. RGBA data = elevation in km, moisture 0..1, temperature Celsius, plate index + boundary class fraction (0.1 convergent, 0.2 divergent, 0.3 transform). RGBA light texture = emitted population RGB + alpha habitation intensity. Exports `sampleWorld(world,lat,lon)` and deterministic `makeRandom(seed)`.
UI: `setupUI({regenerate, setMode, setPose, setOption, descend, exportWorld})` returns `{update(metrics),setBusy(message),setWorld(stats),setError(message)}`. Modes `natural`, `plates`, `depth`, `climate`; poses `orbit`, `limb`, `night`, `weather`, `surface`; options `{clouds,inhabited,animate,quality,seaLevel,sunAngle,timeScale}` by `(key,value)`. UI may be openable/closable with H, contains reference/verification drawer. Root calls setupUI after loading.

## Waves
1. Source research + model + UI proceed independently while root builds renderer.
2. Integrate, numeric checks, first-paint, still and motion capture.
3. Independent critique, fix concrete failures, measure and document residual limits.

## Evidence
`evidence/` stores captured states, timing JSON, scientific test results and review. `docs/` states model approximations and engine decision. Runtime proof drawer reflects real diagnostic counters; perceptual criteria remain needs-review until seen.

## Open decisions
Browser WebGPU via vgpu selected provisionally for independent renderer, subject to compatibility and measurements. No external publishing or Legion integration in this task.

## Changelog
- 2026-09-09 — Codex / desktop / local Mac: isolated brief, bounded ownership and numeric/visual acceptance established.
