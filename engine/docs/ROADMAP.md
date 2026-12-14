# Planet Compiler · Living roadmap

Updated: 2026-09-28 · Current milestone: A — Reliable planetary traversal · Status: In progress

The destination is one reproducible compiler that produces a coherent, inspectable planet, and preserves that same world from orbit to ground. Today we have bounded scientific and rendering experiments, not an accepted generative geology system.

## Current focus

Current work: prepare continuity checks for camera movement during surface preparation and staging. The native host now measures nearby surface change at the actual camera for every published transition state. A controlled 1.5 km camera move changes the nearby triangle set; all 61 recorded states match full per-triangle replay at their recorded camera positions. The fixed-camera control also matches.

Native query CPU averages 0.039 ms with the fixed camera and 0.027 ms with the moving camera; maxima are 0.065 and 0.061 ms. Each prepared state owns 7.51 MB of index storage. Both runs represent all 61 states in 239 renderer callbacks, averaging 118.52 and 118.20 callbacks/second. These are not GPU/display FPS or an isolated performance comparison. All 25 linked-core suites, 18 planted measurement errors, automatic recovery with 26 planted errors and 53 ordinary globe checks pass. [Inspect current-camera evidence](../evidence/phase-6/morph/proofboard.html#current-camera).

This remains an opt-in diagnostic with a 120-second limit. Camera movement during staged handover still rejects that candidate. Next: prepare a validated starting/retirement continuity index, compare its current-view results with the full geometry/color assessment, then use it at native handover. Automatic camera-driven detail selection and a visual transition policy remain separate steps. The distant route's 29.05 m nearby step is still unaccepted.

The portable query matches full per-triangle bounds/counts at all 29 tested camera positions. Its larger 172,160-triangle fixture uses 10.44 MB; 1,000 queries at the most demanding sampled position take 38.51 ms total. Maximum-size, tangent, crossing-triangle, malformed-input and immutable-storage checks pass in Debug and Release. The first grouping overestimated movement by 28.59 m and is preserved separately. [Inspect portable query evidence](../evidence/phase-6/morph/proofboard.html#step-field).

Opt-in automatic recovery also passes same-request identity, newest-waiting selection, one retirement attempt per source version, rejection without busy retries and cancellation. Source version 73 retires once to 74 before the retained request publishes versions 75–135. [Inspect automatic recovery](../evidence/phase-6/morph/proofboard.html#automatic-recovery).

Previous explicit recovery checkpoint: Native completed-endpoint retirement now replaces the accumulated 573-region surface with its compact 384-patch form, then accepts a previously rejected distant destination in 663 regions. The compact replacement receives exactly one new surface version; the preceding 61 transition records remain intact. Failed cooking, rejected handover, camera movement and three cancellation phases preserve the lifecycle contract.

Retirement takes 478 ms to prepare and 1.604 seconds to stage, with 5.51 ms old-component cleanup. Maximum measured change is 6.93 cm globally, 0.028 mm near the fixed camera and half a color byte. All 56,976 native vertices/colors and four world-collision witnesses pass. The resumed distant transition completes 61 states in 2.013 seconds, but its largest nearby step is **29.05 m**. This demonstrates capacity recovery, not acceptable smooth travel. The distant detail selection visibly coarsens the still-fixed camera's surroundings.

Twenty-seven planted evidence errors are rejected. The queued-request regression, all 24 linked-core suites and 53 ordinary globe checks pass. Original retained/compact/resumed endpoint captures are available; sparse stills do not establish continuous motion. [Inspect native compact recovery and its limits](../evidence/phase-6/morph/proofboard.html#compact-native). Next: one bounded automatic retirement/retry after a completed-source capacity rejection, preserving the waiting request identity. Moving-camera detail priority and transition-speed policy remain open.

Previous waiting-request checkpoint: Native playback now keeps one admitted request and only the newest waiting destination. In the three-destination test, request 1 finishes, request 2 is discarded, and request 3 prepares the newest location. The pending, admitted and compiled destination coordinates agree. Its 681 regions fit the unchanged 768-region cap; peak coexistence is 1,254 components. A newer request also recovers after an admitted cook fails, preserving the old source until replacement is ready.

The larger transition takes 1.187 seconds to prepare, 2.856 seconds to stage and 2.022 seconds to play. All 61 states pass native position/color comparisons and 244 collision witnesses. They appear in 114 renderer callbacks, averaging 56.02 callbacks/second; this is not GPU/display FPS or a controlled comparison with earlier runs. Starting change is bounded by 1.74 cm globally, zero near the fixed camera and half a color byte. The largest nearby per-step bound is 24.98 cm; no smoothness threshold is accepted by this diagnostic.

Queued cancellation, three invalid inputs, a real 120-second expiry and 53 ordinary globe lifecycle checks pass. Twenty-four planted evidence errors are rejected. [Inspect native waiting-request evidence](../evidence/phase-6/morph/proofboard.html#queued). The destination API selects terrain without moving the camera; live moving-camera continuity and visual acceptance remain open.

Compact endpoint recovery now has a tested portable API. It preserves the original 56,976 float vertices, 99,600 oriented triangles and varying color bytes across 384 patches. The accumulated 573-region surface rejects the distant destination at capacity; the compact surface admits it in 663 regions within the unchanged cap. Cancellation, bad inputs, altered winding and capacity rejection return no partial geometry. All 24 suites pass in Debug and Release. [Inspect compact representation checks](../evidence/phase-6/morph/proofboard.html#compact-api). The later native checkpoint above adds publication and failure recovery. No checklist acceptance advances.

Previous repeated-request checkpoint: Two successive native handovers now preserve the actual displayed surface and use session-wide publication versions. Request 1 starts from version 12 and publishes versions 13–24; request 2 starts from version 24 and publishes versions 25–85. The second handover retains 85,109 vertices/colors with zero starting change. It completes 61 states in 2.004 seconds with matching query-only collision, at most two ready states and peak coexistence of 1,146 components.

The final evidence records distinct request, attempt, transition and source identities. All 61 states are represented in 226 renderer callbacks (112.95 callbacks/second); this is not GPU/display FPS or an isolated performance comparison. Twenty-nine planted errors are rejected, and all 53 ordinary globe lifecycle checks pass again. Both requests target the same controlled destination; this does not establish arbitrary live camera scheduling. [Inspect repeated-request evidence](../evidence/phase-6/morph/proofboard.html#repeated).

At that checkpoint, waiting-request admission was still next; the newer result above implements it for the fixed-camera diagnostic. Continuous visual acceptance remains open.

Previous changed-layout checkpoint: The native test now changes to a different mesh layout while keeping the old complete surface visible and queryable. It prepares a 573-region destination beside the retained 477-region surface, then plays 61 complete states with matching query-only collision. Peak coexistence is 1,050 components, below the separate 1,536-component staging cap; the correspondence limit remains 768 regions per batch.

The final run takes 1.093 seconds to prepare, 2.418 seconds to stage, and 2.010 seconds to play. The longest publication interval is 44.89 ms. All 61 states appear in 198 viewport renderer callbacks, averaging 99.00 callbacks/second. These are short editor measurements, not GPU/display FPS. The old surface stays in place during preparation/staging; the measured delay is still substantial. Starting continuity is bounded by 3.47 cm globally, zero near the fixed camera and half a color byte. Every native position/color comparison and 244 world-collision witnesses pass.

Cancellation passes during staging, activation and playback. Failed cooking, rejected handover and camera movement before publication keep the old surface. Twenty-two planted evidence errors are rejected; the earlier reversal and 53 globe lifecycle checks pass again. [Inspect staged handover and its original captures](../evidence/phase-6/morph/proofboard.html#staged). Sixteen images come from a separate run slowed by capture to 5.102 seconds; renderer callbacks represent 50 of 61 states. Coarse faceting remains, and stills cannot establish temporal smoothness.

At this earlier staging checkpoint, repeated requests were still next; the new result above closes that controlled test. This remains a controlled, fixed-camera third-destination test. Arbitrary live camera requests and continuous visual acceptance remain open; ordinary globe traversal still uses discrete replacements. No smoothing acceptance checkbox advances.

The preceding exact-layout reversal also passes: 714 ms preparation and 61 reverse states in 2.016 seconds, with 60.00 renderer callbacks/second. Earlier temporal-step measurements remain preserved separately: 29.91 state updates/second, maximum publication interval 40.84 ms, and 118.97 renderer callbacks/second. These are separate short runs, not isolated performance comparisons. Native per-step bounds match the portable pole sequence: at most 11.2 cm on conservatively selected nearby triangles and 5.82 m globally. The staged fixture reaches 15.04 cm nearby per step, and abrupt orbit/ground fixtures reach 31.7 m, so a two-second diagnostic cannot define a universal transition policy.

Verified foundations: two exact correspondence fixtures and eight full-size globe cases preserve both endpoint surfaces. Preparation took 0.43–1.07 seconds in the recorded standalone runs, with peak process memory up to 224 MB. Forty intermediate float samples preserve exact shared coordinates; maximum rounding was 0.135 mm near the captured target and 6.93 cm globally. Seven ground destinations have nearby witnesses; orbital ascent does not. Forty full-size display-color samples and an exact small reference also pass. At that earlier checkpoint, all 23 portable core suites passed in Debug and Release and the editor linked that tested archive. Retargeting has another 70 planetary float/color samples plus an independent exact reference. The edge and opposite-side third-destination failures preserve the displayed snapshot; they do not establish smooth recovery. Original native captures show the authored surface and landmark bands; faceting remains and sparse images do not establish temporal smoothness.

Compiled color preparation now matches 488 planetary reference samples byte-for-byte. Paired standalone means fall from 7.9 to 1.1 ms at the pole and 10.5 to 1.6 ms for opposite travel. Compiled upload layouts also match 488 planetary float/topology samples. In the new paired runs, combined geometry/color preparation falls from 17.5/20.0 ms to 4.5/6.0 ms (pole/opposite), before physics/publication. Both plans now run in the native diagnostic. Five shared states average 2.69 ms geometry, 1.05 ms colors and 13.51 ms physics preparation; native comparison and lifecycle checks pass.

[Inspect the ordered native captures and playback measurements](../evidence/phase-6/morph/proofboard.html#native-playback). The initial candidate had a brighter opening; a two-second hold on the starting surface removes that opening change in the new inspected captures. Capture overhead is measured separately. Preparation/cooking/playback cancellation restores the camera and removes the owned surface. No smoothing acceptance checkbox advances from this limited fixed-camera test.

Native collision gate: stock vertex refitting failed because its outer physics bounds stayed stale. The repository-local replacement prepares complete collision shapes on a worker and passes all 2,385 pole-region checks, short rays, bounded result pages and cancellation. Hidden replacement work sums to 3.63–3.94 ms per full state; these are not live frame timings. The editor runs the new diagnostic build, while ordinary globe traversal still uses complete discrete replacements. [Interactive transition example and measurements](../evidence/phase-6/morph/proofboard.html) · [Transition contract](INTENT-PHASE6-MORPH.md).

Latest collision increment: 34 native checks and 53 pose/lifecycle checks pass. Six locations include radial hits, angled hits and outward misses, compared with actual world-scene physics. Unchanged repeat terrain retains all 384 components and their physics bodies. A failed replacement preserves the old complete surface; stopping with a real cook pending discards its result and releases its slot. At most four asynchronous cooks run together.

Five foreground 20-second flights at 2027 × 1090 averaged **111.50 render callbacks/second**, with a longest interval of **28.12 ms**. All 394 sampled replacements completed without skipped probes or hit/miss changes. These are not GPU presentation FPS or isolated collision overhead. Cooking start CPU and overlapping job wall times are recorded; worker cooking CPU remains unmeasured. Query-only collision is tested; character support and contact dynamics remain unaccepted.

The failed cold-start candidate is preserved alongside its correction: new bodies require initial physics-state recreation, while reused bodies retain their state. Nineteen physics/query comparisons replay and eleven planted corruptions are rejected. Those flight results belong to the preserved collision baseline. The current diagnostic build separately passes renewed 34 collision and 53 pose/lifecycle checks. Milestone A remains in progress.

[Collision findings and failure gallery](../evidence/phase-6/collision/proofboard.html) · [Collision contract](INTENT-PHASE6-COLLISION.md) · [Earlier surface-query findings](../evidence/phase-6/surface-query/proofboard.html)

Previous seam increment: shared border vertices now reconstruct to exactly identical native centimetre positions after float upload. All five native audits pass; the original four-patch junction ray now hits without changing intersection tolerances. Eight core poses plus minimum/maximum detail fixtures pass; maximum near-camera upload rounding error was 3.24 mm, global 0.113 m. These are upload errors, not terrain approximation bounds.

Five new 20-second flights at 2027 × 1090 averaged 119.62 render callbacks/second, with a longest interval of 21.36 ms. Across 411 measured replacements, no probes were skipped and no hit/miss changes occurred. The prior planet-sized near/far-side change was not observed. Remaining largest along-ray changes were 4,909.13 m during orbital descent, 0.232 m at the face edge, 3.999 m at the corner and 104.882 m at the pole. These are not vertical terrain jumps or visual acceptance.

All 13 portable suites pass in Debug and Release; native build and 53 lifecycle checks pass. A repeated pose retained all 384 components without uploads or retirements. Independent evidence checks reject 18 ray-record corruptions, 11 seam-audit corruptions/omissions, and the four preserved earlier invalid recordings. Implementer inspection of edge, corner and crater originals found continued faceting/marking aliasing; stills do not accept continuous motion or GPU raster seam behavior. Milestone A remains in progress.

[Shared-border findings and evidence](../evidence/phase-6/seams/proofboard.html) · [Preserved transition baseline and failures](../evidence/phase-6/transitions/proofboard.html) · [Seam contract](INTENT-PHASE6-SEAMS.md)

Previous completed increment: resident render-component reuse and scheduling telemetry are implemented. A repeat pose retained all 384 actual components with zero uploads or retirements. Five 20-second flights averaged 119.8 render callbacks/second at 2027 × 1090, versus 119.3 before. Maximum camera-to-preparation gaps fell from 5.56 to 1.06 km at the edge, 7.26 to 0.97 km at the corner, and 6.01 to 2.22 km at the pole. These gaps are not certified geometric error.

An unresolved outlier remains: the longest frame interval rose from 32.6 to 45.0 ms. Two edge repeats peaked at 15.90 and 15.71 ms; they did not reproduce or erase it. These measurements are render-thread cadence, not GPU presentation FPS or production acceptance. Continuous visual transitions remain open; the later collision checkpoint above supersedes the collision gap.

The globe's continents, ridges and crater remain authored references, not outputs of the geological model. Worker geometry is still regenerated; this increment reuses unchanged native render components. Changed seams force fresh components.

[Reuse comparison and evidence](../evidence/phase-6/reuse/proofboard.html) · [Baseline flights](../evidence/phase-6/flight/proofboard.html) · [Original northstar](NORTHSTAR.md) · [Editable roadmap](ROADMAP.md)

## How to read this roadmap

Checked means a scoped task or experiment has been implemented and tested within its recorded scope. Unchecked means remaining work. A checked experiment does not imply production acceptance. Status is maintained with the project evidence, not by ticking boxes in this page. No percentage is shown because these tasks differ greatly in size and uncertainty.

This is the proposed overall roadmap. Individual implementation contracts and acceptance criteria are frozen before each substantial increment. Scientific, visual, performance and human-review acceptance remain separate.

## Established foundations

- [x] Portable C++20 core, with Unreal as its rendering and editor host.
- [x] Controlled spreading, subduction, collision, transform and rifting experiments.
- [x] Coarse spherical material transport with recorded histories and accounting.
- [x] A conditioned regional catchment with erosion, sediment, drainage and finite lakes.
- [x] Regional terrain hierarchy, surface queries and matching rendering/collision experiments.
- [x] Camera-driven regional detail selection.
- [x] An Earth-radius synthetic globe with recognizable surface landmarks.
- [x] Five short continuous-flight measurements averaging 119.3 render callbacks/second.

Evidence: [Phase 1](../evidence/phase-1/proofboard.html), [Phase 2](../evidence/phase-2/phase-report.json), [Phase 3](../evidence/phase-3/phase-report.json), [Phase 4](../evidence/phase-4/phase-report.json), [Phase 5](../evidence/phase-5/phase-report.json), [Phase 6](../evidence/phase-6/README.md). Numerical completion is not photographic, geological or whole-planet acceptance.

## Delivery sequence

A — Reliable planetary traversal. Smooth exploration of the landmark globe, with measured terrain readiness and matching collision. In progress; primarily step 1.

B — First causal generated world. Different seeds produce different broad worlds with inspectable geological histories. Planned; steps 2–4.

C — Complete landing region. One generated watershed, coastline and landscape remains consistent from orbit to ground. Planned; steps 5–6, supported by initial streaming and materials work.

D — Planet-wide exploration. New regions compile and stream within bounded resources. Planned; step 7.

E — Complete planetary presentation. Atmosphere, weather, water, materials and optional inhabited geography work together. Planned; steps 8–9.

F — Validated compiler release. Reproducible generation, usable tools, documented limits and independent acceptance. Planned; steps 10–11. Tooling and validation grow throughout, not only at the end.

Recommended order: finish A, then prioritize B and C before expanding visual effects. Estimate calendar time milestone by milestone after contracts are frozen. The largest uncertainties are plate topology, geological calibration, connected erosion and detailed-terrain cost.

## 1. Finish planetary traversal and terrain readiness

Status: In progress · Milestone A

- [ ] Measure all preparation, upload, collision preparation and publication stages. Worker, upload, publication and cooking-start CPU timings are recorded, with overlapping cook wall durations. Worker cooking CPU and GPU timing remain open.
- [x] Record how old displayed terrain is relative to the current camera. Evidence: reuse flight records.
- [x] Reuse unchanged native render components instead of re-uploading the entire selected surface. Actual identity retention and changed-geometry rejection pass; compiler-side geometry caching remains open in step 7.
- [ ] Prioritize nearby terrain and anticipated descent paths; discard obsolete requests.
- [ ] Extend regional projected-error selection to the curved planet, including precision and near-horizon cases.
- [x] Preserve shared uploaded positions across cube faces, corners and mixed detail levels. Exact native-coordinate audits and junction-ray regression pass in the [seam experiment](../evidence/phase-6/seams/proofboard.html); GPU raster and continuous visual acceptance remain open.
- [ ] Introduce smooth detail transitions without changing underlying terrain identity.
- [x] Bring matching collision and surface queries to the planetary fixture. Publication-tagged queries and matching query-only native physics pass the [collision experiment](../evidence/phase-6/collision/proofboard.html). Character support and contact dynamics remain outside this scope.
- [ ] Test rapid turns, reversals, teleports, orbit-to-ground descents and repeated boundary crossings.
- [ ] Measure sustained CPU/GPU timings, memory and visible motion, not just averages or spaced screenshots.

Exit gate: traverse the full-size globe with a complete surface, stable landmarks, matching collision and measurable detail shortfalls.

## 2. Define the complete recipe and compiler pipeline

Status: Planned · Milestone B

- [ ] Define a versioned recipe: seed, radius, gravity assumptions, rotation, obliquity, solar forcing, atmosphere, water inventory, geological starting state and model parameters.
- [ ] Separate geological time, weather simulation time and real interaction time.
- [ ] Establish stable identities for material, plates, catchments, tiles, epochs and products.
- [ ] Specify units, coordinates, height datum, supported ranges and uncertainty.
- [ ] Build a dependency graph so changes rebuild only affected products.
- [ ] Support incremental compilation, progress, cancellation, restart and checkpoint recovery.
- [ ] Package outputs with provenance, model versions, checksums and diagnostics.
- [ ] Define reproducibility guarantees within and across supported platforms.
- [ ] Distinguish unavailable, invalid, unfinished and legitimately empty results.

Exit gate: a saved recipe rebuilds the same world within declared tolerances; every output is traceable to its inputs.

## 3. Generate geological histories

Status: In progress · Milestone B · World Engine W0 spike (`planet/tectonics.hpp`, 2026-12-12)

- [x] Generate varied initial continental fragments, oceanic material and plate configurations from a seed.
- [ ] Expand spherical transport beyond demonstration meshes.
- [ ] Preserve crust identity, formation age, thickness, composition assumptions and deformation history.
- [ ] Handle opening, convergence, shear, subduction, thickening and extension consistently.
- [x] Implement explicit plate splitting, merging, breakup and boundary-change rules.
- [ ] Resolve gaps and overlaps without silently inventing or discarding material.
- [ ] Track exchanges with external reservoirs in inspectable ledgers.
- [ ] Record why each major ridge, trench, collision belt or basin exists.
- [ ] Test timestep and spatial-resolution sensitivity.
- [ ] Review diverse histories, including adversarial and degenerate cases.

Exit gate: seeds produce materially different, causally explainable histories, not rotated versions of one fixture. The first target is kinematic geology with material accounting; force-balanced mantle/plate simulation is a separate research program.

## 4. Derive the broad planetary surface

Status: In progress · Milestone B · World Engine W1 layered master (`planet/world_master.hpp`, 2026-12-12)

- [ ] Derive broad elevation from declared thickness, density, thermal and isostatic assumptions.
- [ ] Relate ocean-floor depth to formation age and cooling assumptions.
- [ ] Place trenches, arcs, rifts and mountain belts only where supported by recorded processes.
- [x] Determine oceans from a water inventory or explicitly authored sea level. W1 uses an authored sea level: the largest connected region below it is the ocean; other closed basins hold lakes sized by catchment (`world-master-api`).
- [ ] Identify coastlines, shelves, inland basins and major drainage divides.
- [ ] Preserve meaningful relationships between geology, elevation and materials.
- [ ] Expose artist controls as recorded constraints or model parameters.
- [ ] Validate distributions and cross-sections across multiple worlds.

Exit gate: broad terrain has an inspectable relationship to its history; mountains and basins have reasons beyond noise samples.

## 5. Connect drainage, climate forcing and erosion

Status: Planned · Milestone C

- [ ] Build drainage across the sphere, including face boundaries.
- [ ] Distinguish real closed basins from numerical artifacts.
- [ ] Model lake storage, spill elevations, downstream connections and ocean outlets.
- [ ] Provide a first climate/rainfall model to drive runoff.
- [ ] Transfer incoming water and sediment consistently between regions.
- [ ] Refine catchments while preserving upstream/downstream relationships.
- [ ] Couple uplift, incision, hillslope transport, deposition and sediment availability.
- [ ] Develop floodplains, fans, coastal deposition and deltas within explicitly supported models.
- [ ] Ensure fine detail cannot accidentally dam rivers or move outlets.
- [ ] Test water/sediment accounting, stability and resolution sensitivity.

Exit gate: a mountain-to-coast watershed works end to end, including a river entering the sea, and remains connected to its surroundings.

## 6. Build the complete orbit-to-ground world slice

Status: Planned · Milestone C

- [ ] Select a region from an actual generated planetary history.
- [ ] Compile terrain, drainage, materials, water and collision through production interfaces.
- [ ] Preserve the same coast, mountain range, river and landing site across viewing distances.
- [ ] Add geometric detail where silhouettes and physical clearance require it.
- [ ] Separate cosmetic shading detail from physical surface detail.
- [ ] Keep surrounding lower-detail terrain traversable.
- [ ] Save, close, reopen and reproduce the region from its recipe.
- [ ] Inspect continuous descent and ground movement at original resolution.

Exit gate: a compelling landing region is genuinely part of the generated planet, with no substituted landing scene.

## 7. Scale compilation, storage and streaming

Status: Planned · Milestone D

- [ ] Store a coarse global representation and progressively finer regional products.
- [ ] Define tile formats, compression, error bounds and parent/child relationships.
- [ ] Give shared boundary samples deterministic ownership.
- [ ] Implement bounded CPU, GPU and disk caches, including compiler-side generated geometry reuse.
- [ ] Prefetch travel corridors and pin nearby collision-critical tiles.
- [ ] Retain valid coarse parents whenever finer data is unavailable.
- [ ] Separate generation, loading, decoding, upload and publication queues.
- [ ] Handle cold starts, interrupted builds, corrupt files and version mismatches.
- [ ] Verify that visitation order does not change resulting terrain.
- [ ] Run long traversals through unseen regions under memory pressure.

Exit gate: exploration has predictable resource use and valid fallbacks without needing everything cached. Maximum-detail whole-planet residency is not the architecture.

## 8. Build atmosphere and weather

Status: Planned · Milestone E

- [ ] Establish a climate baseline: temperature, moisture, circulation, elevation effects and seasons.
- [ ] Evolve bounded weather fields with documented approximations.
- [ ] Track water exchanges among atmosphere, precipitation, surface and oceans.
- [ ] Separate broad circulation from unresolved local convection.
- [ ] Derive distinct low-cloud, frontal, ice-cloud and convective regimes.
- [ ] Render atmosphere, cloud shadows and volumetric clouds with consistent lighting.
- [ ] Support cloud entry, night, horizon and surface views.
- [ ] Tie lightning to declared storm conditions and render its light within cloud volumes.
- [ ] Test temporal reconstruction for trails, ghosting, flicker and disocclusion.
- [ ] Budget weather simulation, atmosphere, clouds and shadows independently.

Exit gate: explainable weather behavior and convincing motion across viewing scales, within a measured budget.

## 9. Add surface appearance and optional inhabited worlds

Status: Planned · Milestone E

- [ ] Derive materials from lithology, sediment, slope, moisture and climate.
- [ ] Add coherent shorelines, rivers, lake surfaces, snow, ice and wetness.
- [ ] Prevent texture repetition and detail swimming across scale changes.
- [ ] Add rocks and vegetation where supported by the world model and scope.
- [ ] For inhabited worlds, generate settlements from explicit population/access assumptions.
- [ ] Connect settlements through transport networks.
- [ ] Derive night lighting from settlement structure rather than arbitrary bright noise.
- [ ] Keep ecological and settlement assumptions distinguishable from geological outputs.

Exit gate: surface and night-side detail support the geography. Inhabited-world systems remain separable from the natural-planet compiler.

## 10. Make the compiler usable as a product

Status: Planned; developed throughout · Milestone F

- [ ] Provide recipe editing, seed selection, presets and parameter explanations.
- [ ] Clearly expose preview versus final compile quality.
- [ ] Show progress, reliable estimates where possible, cancellation and recovery.
- [ ] Provide diagnostic history, drainage, material, uncertainty and readiness views.
- [ ] Let a selected feature expose its provenance.
- [ ] Compare seeds, epochs and parameter changes.
- [ ] Provide portable exports and a documented native-host interface.
- [ ] Package repeatable installation and an example project.
- [ ] Keep heavy compilation outside the editor interaction thread.
- [ ] Enable ordinary review without terminal commands or reading code.

Exit gate: a coherent workflow to create, inspect, save, reopen and explore a planet.

## 11. Complete acceptance

Status: Ongoing gates; final integration planned · Milestone F

- [ ] Scientific: accounting, units, limiting cases, convergence, uncertainty and specialist review.
- [ ] Generative: diverse seeds/parameters produce coherent worlds without hand-fixing each result.
- [ ] Geometric: seams, precision, queries and collision remain consistent.
- [ ] Visual: original-resolution comparison with preserved references, including continuous motion.
- [ ] Performance: CPU/GPU timing, p95/p99 stalls, memory peaks, cold/warm loading, compile time and sustained traversal.
- [ ] Reliability: cancellation, corrupt inputs, interrupted compiles, missing tiles, invalidation and version migration.
- [ ] Independent review: adversarial evaluation separate from the implementing author.
- [ ] Human review: evidence board with inspectable successes, demonstrated failures and explicit limitations.

Exit gate: a reproducible release candidate with stated capabilities and supported operating limits. Passing a numerical test does not pass the visual gate, and a beautiful image does not validate a scientific model.

## Update policy and change log

Owner: the active PlanetCompiler workstream. Update this source after each meaningful implementation or review checkpoint, and whenever scope, acceptance or blockers change. Record the date, affected step, evidence and next action. Mark work complete only within the evidence's scope; record human acceptance separately. Rebuild the review page with scripts/build-roadmap.py. Keep the same source and page paths so bookmarks remain useful. Updates happen as part of project work, not through a background monitor.

2026-12-12 — World Engine W0 spike (Claude, cloud session): `planet/tectonics.hpp` runs a global kinematic plate history on a 40,000-cell spherical Fibonacci grid. Plates rotate about Euler poles and are resampled each step (Cortial et al. 2019). Overlaps subduct the denser crust, continent-continent overlaps raise ranges and stall convergence, gaps make age-0 ridge crust, ocean depth follows Parsons & Sclater (1977), and slab pull drives reorganisations. Rifting, suturing and arc accretion run throughout. 1,000 Myr at 5 Myr steps takes 5.5 to 8 s single-threaded; `tectonics-api` passes (bucket nearest equals brute force, determinism, young crust at ridges, ranges above 1 km, Parsons-Sclater depth); all 26 suites pass. Two step-3 items marked tested. Known gaps: some oceanic crust survives 1,100 Myr without subducting, collision shortening loses continental area that accretion only partly restores, and outlines carry 110 km resampling stair-steps. No material ledger yet. Next: an ocean-age limit through subduction initiation, then baking to cube-face masters.

2026-12-12 — World Engine W0 gaps closed (Claude, cloud session). Old ocean floor now founders: every 60 Myr the plate with the most crust older than 180 Myr starts a new subduction zone (Stern 2004), which cut the oldest ocean from about 1,100 Myr to 435 to 675 Myr across three seeds (Earth is about 200 Myr, so this stays a tuning target). Collisions keep land: plates grow around whole continents, collisions damp relative motion and transfer terranes, crust thickens into adjacent ocean, and arcs accrete against a continental budget, so the continental share holds at 0.36 to 0.37 for a 0.35 target. The 110 km stair-steps are gone from sampled output: `bake_surface` smooths a land fraction whose 0.5 contour is the coast and fills land and sea relief across it, and `sample_surface` adds a domain-warped fractal coastline and abyssal hills. A new `tectonics-api` check walks the surface at 1/64 and 1/1024 of a cell and requires jumps to shrink with step size (no seams). The tool writes `zoom-cells`, `zoom-baked` and `zoom-smooth-only` close-ups. 1,000 Myr takes 10 to 11 s single-threaded; all 26 suites pass. Remaining: ocean age above Earth's, small interior lake pocks, runtime, no material ledger. Next: bake to cube-face masters with geomorphing LOD (W1).

2026-09-28 — Opt-in automatic capacity recovery preserves request identity, retries once from the new compact version and lets newer waiting demand win. Failed recovery does not spin or repeat on the same source version; 26 planted errors, explicit regression and 53 globe checks pass. Next: efficient current-camera bounds before live movement.

2026-09-28 — Native compact retirement and distant recovery pass: 573 → 384 → 663 regions, one new compact version, retained prior transition records, failures and three cancellation phases. Twenty-seven planted errors rejected; queued regression, 24 linked-core suites and 53 globe checks pass. Resumed distant near-step bound of 29.05 m remains unsuitable as a smooth-travel policy.

2026-09-28 — Exact compact endpoint API preserves original float positions, oriented triangles and color bytes; all 24 portable suites pass in both configurations. A distant route recovers within the same capacity limit. Native retirement publication is next.

2026-09-28 — Native latest-waiting admission passes with three distinct destinations: request 1 completes, request 2 is superseded, and request 3 prepares the newest coordinates. Failed-active recovery, queued cancellation, invalid inputs and real expiry pass; 24 planted errors rejected and 53 globe checks pass. Compact endpoint capacity recovery is next.

2026-09-28 — Two successive native handovers preserve session-wide source versions and distinct request/attempt identities. Second request starts at version 24 and completes version 85, with zero starting geometry/color change, 61 states and 244 collision witnesses. Twenty-nine planted errors rejected; 53 globe lifecycle checks pass. Latest-waiting admission and endpoint retirement remain next.

2026-09-28 — Changed-layout native handover now stages 573 regions beside the retained 477, then publishes 61 states. Three cancellation phases, camera-change rejection, failed cooking and rejected handover pass; 22 planted errors rejected. Existing reversal and 53 globe checks pass. Peak coexistence 1,050 components; separate 16-image capture run does not establish continuous motion. Next: monotonic publication versions and repeated native requests.

2026-09-28 — Controlled native reversal now publishes 61 complete states after an exact starting-buffer gate. Cancellation and rejected handover preserve lifecycle guarantees; 14 planted errors rejected, 23 linked-core suites and 53 globe checks pass. Separate ten-image sequence preserves capture overhead and incomplete renderer-state coverage. Layout-changing staging and general live scheduling remain next; no acceptance checkbox changed.

2026-09-27 — Portable transition correspondence tested: 14 suites in both configurations, two exact reference fixtures, eight planetary cases, closed-surface and endpoint checks, and eight rejected corruptions. Compact source-coordinate storage reduced the pole test process peak from 387 MB to 166 MB. Interactive preflight added; intermediate native uploads and live smoothing remain unimplemented, so no checklist item changed.

2026-09-27 — Matching query-only planetary collision tested: 34 native checks, 53 lifecycle checks, retained bodies, failure recovery and pending-cook cleanup. Five foreground flights average 111.50 callbacks/s; longest interval 28.12 ms. Marked the scoped collision/query experiment tested. Preserved the rejected cold-start candidate. Smooth transitions and milestone A acceptance remain open.

2026-09-27 — Publication-tagged surface queries implemented and verified: 17 native checks, eight witness replays and 15 rejected corruptions. Captured versions remain explicit after replacement; stop/restart clears state. Matching collision requires explicit asynchronous editor cooking. No additional checklist item checked; foreground verification awaits Mac unlock.

2026-09-27 — Shared uploaded seams implemented and tested: exact native positions, 411 transition probes without hit/miss changes, 119.62 callbacks/s, 53 lifecycle checks and unchanged component reuse. Marked the scoped shared-border experiment tested. Surface queries/collision and smooth detail transitions remain next; milestone A is not accepted.

2026-09-27 — Completed the five-route transition baseline after a fresh globe lifecycle: 477 sampled replacements, no skips, 110.85 callbacks/s and 25.40 ms longest interval. Preserved four failed recordings; independent replay rejects them and 18 planted corruptions. Prepared the seam implementation contract. Seam closure, continuous visual acceptance and collision remain open.

2026-09-27 — Transition diagnostic implemented; native measurement remains incomplete pending Mac unlock. Retained the short corner recording and warmup failure. Three routes and 224 sampled replacements expose seam leakage; portable tests preserve the initial junction miss. Next: finish the remaining evidence, then prioritize watertight uploaded seams before collision. No additional checklist item checked.

2026-09-27 — Milestone A increment: added timing/age telemetry and exact resident component reuse; marked those two scoped tasks tested. Debug/Release pass 12/12 suites, seven flight records recompute, ten scheduling corruptions are rejected and the final lifecycle run passes 53 checks. Retained the 45 ms outlier and the corrected lifecycle-harness failure. Continuous transitions, collision and milestone A acceptance remain open.

2026-09-27 — Created the living roadmap from the full eleven-step plan. Recorded milestone A as in progress, the eight established experiments and the remaining production gates. No implementation status was advanced by creating this artifact.

Open delivery issue: project changes remain uncommitted because the ownership guard still classifies this no-remote repository as unknown. The pending human-terminal ownership command is recorded in the canonical handoff. This does not change technical acceptance status.

2026-09-27 — Portable intermediate float uploads verified: 40 samples, seven ground destinations with nearby witnesses, 15 core suites per configuration and 11 rejected evidence corruptions. Maximum 672 transient regions. Running editor remains the verified collision build; native deformation and smoothing stay open.

2026-09-27 — Native refit gate caught a full-size world-query miss and reproduced stale physics bounds with short analytical rays. Failed candidates retained. A separate host shutdown bug was fixed and clean shutdown verified. The replacement collision approach is under test; no smooth-motion acceptance.

2026-09-27 — Prepared native collision shapes pass the previously failing short rays and five full-size pole states, with exact native upload positions checked internally. Paged evidence, worker/component cancellation and camera preservation pass; nine planted evidence errors are rejected. Visible shading, retargeting and continuous presentation remain next.

2026-09-27 — Portable display-color continuity passes 16 suites in both configurations, forty planetary samples, an exact fractional reference, patch-boundary preservation and seven rejected evidence corruptions. Native shader appearance remains unverified. Retargeting from the actual displayed intermediate is next.

2026-09-27 — Portable retargeting from actual float geometry passes 17 suites per configuration, an independent exact reference, eight reversals and six third destinations. Two third destinations exceed the fixed region budget safely; their displayed snapshots remain reusable. Native publication and smooth capacity recovery remain open.

2026-09-27 — Combined hidden Unreal retarget diagnostic passes 354,185 actual color-byte comparisons, 2,385 planetary collision comparisons, 25 short-ray comparisons and cancellation. Ordinary collision/lifecycle regressions pass 34/53 checks. Next: measured endpoint retirement and bounded latest-request scheduling before visible smoothing.

2026-09-27 — Endpoint retirement passes 18 core suites, eight planetary endpoint assessments, three exact-reference cases and eight planted-error rejections. Both over-budget third destinations recover in the portable sequence after finishing and retiring into the compact endpoint, assessed at the latest camera. Whole-triangle near bounds catch the no-near-vertices counterexample. Native retirement remains next.

2026-09-27 — Hidden native endpoint retirement passes 2,769 collision comparisons and 411,145 actual color-byte comparisons. Failed cooking preserves the old complete surface; immediate pending-cook cancellation cleans both batches. Swap validation/filter changes take 2.70 ms, cleanup 5.42 ms; these are not live frame timings. Renewed 34 collision and 53 lifecycle checks pass. Continuous scheduling/presentation remains open.

2026-09-27 — Compiled color fields pass 19 suites and 488 byte-exact planetary comparisons. Paired standalone color costs fall to 1.1/1.6 ms; no native/GPU performance claim. Next: cache the fixed upload layout while preserving dynamic rounding and exact reference outputs.

2026-09-27 — Compiled upload layouts pass 20 suites, 488 exact float/topology/precision comparisons, dynamic-quantum and midpoint-fold cases. Paired combined preparation falls to 4.5/6.0 ms; physics/publication/GPU remain outside those figures. Next: native integration, per-state physics timings and bounded visible playback.

2026-09-27 — Both compiled plans pass native retarget/retirement checks and renewed 34/53 regressions. Bounded fixed-camera playback publishes 61 complete states in 2.011 seconds, longest interval 41.91 ms, with all 244 world witnesses and position/color comparisons passing. Queue capacity, deliberate preparation starvation, cancellation and camera restoration pass. Ordered original captures are available in the same review artifact. Next: associate renderer frames with published states, then live camera/request scheduling and retarget integration.

2026-09-27 — Native renderer association passes: all 61 states represented in 232 callbacks, 115.07 callbacks/s, longest interval 13.53 ms. Deliberate worker starvation also represents all 61 states; 53 globe lifecycle checks pass afterward. These are renderer callbacks, not GPU/display FPS. Next measure per-step triangle-field displacement before camera-driven scheduling.

2026-09-27 — Surface-step bounds pass 21 core suites, a separate Fraction fixture/interior replay and 480 planetary steps at two endpoint cameras. Native per-state bounds match all sixty portable pole steps and the actual editor camera; renderer association, cancellation, delayed preparation and 53 ordinary lifecycle checks pass. Next: camera-driven interruption, source/request identity and bounded latest-request retention.

2026-09-27 — Portable request admission passes 22 suites: one active attempt, one latest waiting request, pinned source version, distinct retry identities and retained failed demand. Ten thousand coalesced requests do not starve admitted work. This gate is not yet connected to native interruption; the editor remains the verified 21-suite playback build. Next retain actual displayed snapshots and test controlled native interruption before general camera scheduling.

2026-09-27 — Native interruption preflight retains all 70,837 displayed vertices/colors and four collision witnesses while preparing a reversal in 736 ms. Deliberately rejected preparation preserves the same source. Cancellation, 22 linked core suites, full-playback regression and 53 globe lifecycle checks pass. The candidate is not published yet; initial continuity assessment and staged matching collision are next.

2026-09-27 — Starting-surface continuity passes 23 core suites and the native interruption worker. The controlled reversal has zero measured geometry/color change across 123,792 triangles; a deliberately moved large near-crossing triangle is correctly rejected. Next stage matching collision and assess the current view before replacement publication.

2026-12-12 — World Engine W1 layered master and detail pyramid (Claude, cloud session): `planet/world_master.hpp` bakes a W0 history into separate cube-sphere layers (bedrock, an edit layer for later stages, loose cover, ice, liquid level with a wet mask, crust age, continental fraction, orogeny) and reads and writes them as `legion-world-master.v1`. Shared face edges and corners use one integer lattice key, so every layer and every detail tile agrees exactly across faces. Oceans are the largest region below sea level; a priority flood gives spill levels, and closed basins hold lakes sized by their catchment (1.1% of vertices for seed 1847). Detail tiles at levels 0 to 20 share one addressing scheme. Each level is the analytic surface at that level's octaves plus the edit layer, with telescoping octaves, so coarse shapes never change while zooming. A continuous level blends adjacent levels. Adversarial checks each catch a planted defect first: nearest-texel stair-steps, hard level switches (pop score 0.90 against 0.07 blended over a 3,000 km to 300 m descent), and grid-rebuilt shores. The rendered descent first showed beads along the coast, one per master vertex, from rebuilding shapes on the master grid and from a noisy cover layer; both are fixed. `vqa motion` scored the planted hard-switch descent the same as the blended one, so pops are judged by the engine's own probe score. At 1,024 per face (9.8 km), the bake takes 8.5 s on 4 threads and writes 240 MB of float32 layers, unquantised and uncompressed. Not done: quantisation and compression, GPU tiles, the Unreal host, climate-driven lakes and sand, close-range relief (the landform library), and human visual acceptance. This is a tested experiment, not production.

2026-12-12 — World Engine master compression (Claude, cloud session): `legion-world-master.v2` stores each layer at a fixed step (bedrock 1 m, water level 0.1 m, cover 0.5 m, crust age 1 Myr, orogeny 10 m, masks 1/255). Each vertex is predicted from its left, upper and upper-left neighbours, and the residuals are split into byte planes and deflated. The bake snaps values to these steps, so a write and read returns exactly the baked master; v1 files still read. Seed 1847 at 1,024 per face (9.8 km) drops from 240 MB to 11.1 MB and reads in 0.69 s. Vertices beyond reach of any water body now store sea level, which costs nothing. Bedrock is about half the file. All 27 suites pass.

2026-12-12 — World Engine GPU-ready detail (Claude, cloud session): detail is now generated from the master alone. Format `legion-world-master.v3` stores three smooth inputs (land fraction, land relief, sea relief) and the detail seed and frequency; `planet/detail_shape.hpp` turns them into height at any level with a 32-bit integer hash noise that a shader can reproduce bit for bit. `shape_height_gpu` is the float32 mirror the shader port will transliterate: from level 16 it rebases noise on tile centres, works in heights relative to the tile centre, and carries the coast noise's long octaves as a per-tile expansion. Its worst error against the double reference is 5 cm at level 8 (1.2 km vertices) and 0.1 mm with a 0.05% grade at level 20 (7 cm vertices); a planted unrebased path shows 2× to 20× worse. The rendered descent showed small islands as hexagons, the tectonic cell outline; the coast noise now moves shores by about half a cell, and a new check measures the six-fold harmonic of island outlines (bare grid 283, earlier noise 13, now 2.5, island area kept). The master grows to 16 MB at 1,024 per face. All 27 suites pass. Not done: the shader itself, the Unreal host build, close-range relief (the landform library) and the small inland lakes.

2026-12-12 — World Engine detail shader (Claude, cloud session): `core/shaders/DetailShape.ush` ports `shape_height_gpu` to HLSL, with a tile kernel that evaluates any number of 33 × 33 tiles per dispatch. The tile frame is packed as 4-byte scalars (`GpuTileFrame` / `FDetailTile`, 1,944 bytes) so DXC, SPIR-V and Metal lay it out the same. A new fixture (`planet-detail-fixture`, ctest `detail-fixture`) samples 54 tiles at levels 0 to 20 from a small master; `scripts/check-detail-shader.py` compiles the HLSL with glslang and runs it on Vulkan (Mesa lavapipe in the cloud). Against the double reference: worst height 3.9 cm at level 4 (78 km vertices), 0.3 mm and a 0.06% grade at level 20; planted unrebased level-20 tiles show a 6% grade and are caught. From level 16 the shader matches the C++ float mirror bit for bit, and a planted 1% slip in one warp factor fails. The Unreal host gains a `PlanetCompilerShaders` module (`FDetailTileCS`, RDG dispatch and readback) and `PlanetCompiler.DetailGpuCheck`, which runs the same fixture on the editor's GPU and times 4,096 tiles. Not yet built or run in Unreal: that needs the Mac. Inputs are still sampled on the CPU per vertex; master sampling on the GPU comes next.

2026-12-12 — Detail shader verified on Metal (Claude via Remote Control on Voyager-2, UE 5.8, Xcode 27.2 with the Metal Toolchain component): the host builds after a missing include (PR 198), `FDetailTileCS` compiles in 0.24 s, and `PlanetCompiler.DetailGpuCheck` passes against the double reference at every level (level 20: 0.25 mm, a 0.06% grade; planted unrebased tiles caught at 5.8%). The strict C++-mirror bar is missed only at level 20 (0.12 mm against 0.1 mm), as expected from Metal's float reordering. 4,096 tiles (4.5 million vertices) take 15.7 ms from submit to GPU idle, 3.8 µs per tile. The doctor now accepts Xcode 27.2 as well as 26.1.1.

2026-12-12 — Detail shader samples the master (Claude, cloud session): a second kernel, `DetailTileMasterCS`, reads the master's four detail inputs from one buffer and does the Catmull-Rom sampling itself, so a tile needs no per-vertex CPU work. Each tile carries its centre's inputs and its texel position split into an integer texel and a float fraction, so vertex positions stay exact in float at level 20; a new check shows a planted absolute float texel coordinate stair-stepping the inputs (17× the anchored error on a 64-per-face master, 16× more at 1,024). On lavapipe the kernel meets the reference limits at every level (level 20: 0.16 mm, a 0.07% grade) and matches its C++ float mirror bit for bit from level 16. `PlanetCompiler.DetailGpuCheck` now runs and times both kernels. Not yet run on Metal.

2026-12-12 — Master-sampling kernel verified on Metal (Claude via Remote Control on Voyager-2, UE 5.8, Xcode 27.2): `DetailTileMasterCS` passes the reference limits at every level; 4,096 tiles take 12.8 ms (3.1 µs a tile), against 14.6 ms for the inputs kernel. The strict mirror check misses only at level 20 by 0.12 mm against a 0.1 mm limit, from Metal's float reordering, as before. 28 of 28 suites pass on the Mac (PR 200).

2026-12-12 — Camera traversal and streaming simulator (Claude, cloud session; step 7, simulated, no GPU or disk yet): `planet/tile_stream.hpp` and `planet-stream` run five adversarial camera paths over a res-1,024 master with per-tile height bounds. At 256 tiles a frame and 24,576 resident tiles (about 107 MB of heights), descent, ground walk and 1 km/s low flight keep 100% of drawn height tiles at their target level (bare-ground mesh only: no textures, vegetation, clouds or lighting are modelled); 360°/s turns hold 99.6% and are never more than one level short (which geomorphing blends). An unannounced teleport to the far side starts 10 levels short and recovers to 99% in 54 frames (0.9 s). Drawn tiles are 3,800 to 9,600 a frame. Fast flight and turns use the whole budget (about 0.8 ms of Metal GPU time a frame at the measured 3.1 µs a tile). Selection takes 0.9 to 1.9 ms of one CPU core a frame, so it belongs on a worker thread. `tile-stream-api` passes, including four planted defects; 30 of 30 suites pass. Found and fixed during the run: cameras inside the terrain shell measured distance to the shell's top (detail capped near level 13 while walking), the first all-around ring was missing on arrival, and look-ahead read the true future path instead of predicting it. Next: a destination hint for scripted jumps, then time real GPU batches along these paths in Unreal.

2026-12-12 — Announced jumps and an honest metric name (Claude, cloud session; step 7, simulated). The streaming share metric is renamed "height tiles at target level" (`at_target`): it covers the bare-ground height mesh only, not textures, vegetation, clouds or lighting, so it is not "full detail" (Sean's definition: terrain with trees, mountains, volumetric clouds and a ray-traced sun). `JumpHint` preloads a scripted jump's destination view and ring. On the res-1,024 master the far-side jump lands 10 levels short with no notice, 5 with half a second, 1 (blended) with one second, and 0 with two seconds, without starving the view before the jump. `tile-stream-api` adds the announced-jump checks, with planted no-hint and wrong-destination cases; 30 of 30 suites pass. Next: per-layer residency (ground, vegetation, clouds, water) and the Unreal traversal test measured against full detail once those layers exist.

2026-12-12 — Mountain landform and the first lit terrain in Unreal (Claude, cloud session plus Voyager-2; experiment, not accepted by a human). `mountain_height` gives master mountain belts close-range relief (about 2.3 km mean relief and 25° mean slope per patch at 106 m spacing, compared by hillshade with public DEM tiles of the Alps and Himalaya, used as reference only). `PlanetCompiler.LitTerrainSpike` draws a 16 × 16 tile patch at level 12 on Metal under Unreal's Sky Atmosphere, volumetric clouds, Lumen with hardware ray tracing and a 0.53° sun with ray-traced shadows: 4.4 km peaks, no seams or stair-steps in the surface colour. Ridges cast sharp ray-traced shadows; shadow maps draw the same shapes with stair-stepped edges. Ray-traced shadows cost about 1.5 ms (denoiser) against about 2.3 ms for shadow maps at the same view; the whole frame is 25–28 ms at a 71% render scale, led by post-processing, clouds, deferred lighting and TSR. Lessons: a directional light's yaw is the way its light travels (the first views put every shadow out of frame); the light's own ray-traced shadow setting overrides `r.RayTracing.Shadows`; the editor shows a non-ray-traced fallback until its ray-tracing shaders compile. Open: near ridges read too soft and rounded; mountains are CPU only; no vegetation or weather-driven clouds yet, so this is not full detail.

2026-12-14 — Two-scale erosion and faster GPU fill (Claude, cloud session; experiment, not accepted by a human). Metal on Voyager-2 (M3 Max): all GPU checks pass; with fill and slope limit relaxed in 16 x 16 tiles, a 1024² river step takes 116 ms (CPU 344 ms) and a glacial step 647 ms (CPU 2,080 ms). First Unreal shots of an eroded region are on PR 203 (older region file, coarse mesh): real ridges and gullies, but combed parallel gully stripes, stair-stepped shadow edges and faceted foreground. Against public DEMs at 13.6 km, single regions lacked main valleys (valleys ~1 km apart vs ~5 km); `refine_region` now refines a square of a coarsely eroded belt with the belt's inflowing rivers, and valley spacing matches by eye. Open: slopes too steep and planar (32° mean, 30% over 40°), the gully pass, GPU glacier speed, Unreal dispatch.

2026-12-13 — Erosion kernels on the GPU (Claude, cloud session; experiment, not accepted by a human). Sean chose to erode each planet's mountain belts on the GPU during interstellar travel. Every erosion stage now has a per-cell form (`Params::gpu_shaped`): iterative basin fill, drainage area by pointer doubling, incision by pointer jumping on affine maps, iterative slope limit; the reference switched to the same single-path routing (erodibility recalibrated to 1.4e-5) and the two agree to 1e-13 m (`erosion-api`). `core/shaders/ErosionKernels.hlsl` runs them in float32; on Mesa lavapipe every stage is within 0.4 mm of the double mirror, receivers and drainage counts are identical, and a planted 1% erodibility slip shows as 1.5 m (`scripts/check-erosion-shader.py`). Passes per step on a 256² region: fill ~120–130, area 8, incision 8–12, slope limit ~20–30. The flat "pasted" blobs were glacier-dug basins filled with sediment; they are now lakes on a separate water layer, capped near 300 m deep. Open: GPU glacier, Metal timing, a central ice-cap basin that still makes one star-shaped lake, main-valley hierarchy.

2026-12-13 — Mountains from erosion, not noise (Claude, cloud session; experiment, not accepted by a human). Sean judged the noise-and-gully mountains of the previous entry unlike the real Alps and Himalaya: no valley hierarchy, no flat glacial floors, star-shaped pinch points. They are removed. `planet/erosion.hpp` replaces them with a regional erosion model: rivers (implicit stream power with random slope-weighted receivers), sediment-filled basins, diffusion and a 16-neighbour slope limit, Voronoi rock units, and shallow-ice glaciers, plus fine slope-steered gullies. On a 54 km region at 53 m, over a 13.6 km window, the prototype measured 26° mean slope, 15% flat valley floor, 16% of slopes above 40° and a hypsometric integral of 0.30, against 25–28°, 16–17%, 19–28% and 0.33–0.65 for public DEM tiles of the Alps and Himalaya (reference only); the engine run measures 22°, 22%, 11% and 0.40. Images: `/mnt/project-files/world-engine/erosion-proto/progress-3*.png`. `erosion-api` passes, with planted octagonal-limit and river-only cases. One region costs about 6 minutes of one CPU core, so per-planet use needs a GPU port (decision pending with Sean). The Unreal spike takes the region with `region=<height.f64>`.
