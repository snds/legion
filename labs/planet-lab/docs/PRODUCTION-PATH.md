# From Planet Lab to a defensible planetary generator

**Status: proposed engineering plan. These systems are not implemented by this document.**

The next substantial advance is a causal world-building pipeline feeding a streamed terrain hierarchy. More texture noise will not produce drainage, geological history or credible ground-scale landscapes. The browser remains useful as the review surface; the world data should remain portable to a native renderer.

All work can continue inside this isolated experiment or a separately created project. This plan requires no deletion, replacement or integration of active Legion code.

## What the current experiment establishes

The implemented model has seeded spherical plates, signed relative boundary motion, relief kernels, a separate continental field, cooling-age bathymetry, climate proxies and clustered settlement emission. It has a common macro-height source, procedural surface detail, a weather field and a continuous spherical camera. The limitations and numeric tests are described in [GEOLOGY.md](GEOLOGY.md).

Those mechanisms do not yet establish the requested geological or visual fidelity. The surface still lacks eroded landforms, drainage, resolved near-field geometry and convincing materials. The current atmosphere and cloud renderer remain an experiment. A height-dependent camera clearance does not by itself establish landscape quality.

The [current high-quality report](../evidence/revision-2/report.json) uses 1920 × 1080 on an Apple M3 Max with 30 GPU cores. It reports p95 frame intervals of 21.3 ms for night and 17.9 ms for surface, above the 16.7 ms target. Earlier balanced measurements were around 9–10 ms at 1632 × 918. Current measurements and their exact provenance are in [BUDGET.md](BUDGET.md). Lower internal resolution does not establish full-HD performance or visual parity; short rolling windows and recording overhead also prevent a worst-case guarantee. Production decisions require complete timestamped runs across representative hardware.

## 1. Separate the world compiler from the renderer

Build the geological history, drainage and settlement geography outside the frame loop. A practical first implementation is a deterministic native/Wasm core with a browser-worker wrapper and command-line fixtures. The rendering engine consumes versioned outputs; it does not decide what the planet's geology is.

Use three clocks: geological time for construction, simulated seconds for weather and rotation, and real seconds for interaction. Rendering a frame must never advance geological history. Preview generation may show the existing fast approximation while construction runs, but it must label that preview and switch complete world versions atomically.

The following contracts are proposed replacements for using an RGBA texture as the scientific database. Rendering atlases remain derived products.

| Contract | Required contents and invariants |
|---|---|
| Planet definition | Schema and generator versions, seed, radius in metres, gravity, rotation period, obliquity, solar forcing, atmospheric assumptions, ocean volume or an explicitly authored sea level. Every generated product carries this definition's content hash. |
| Geological state | Cell/element IDs, spherical position and area, plate ID, crust type, thickness, density assumptions, formation time, sediment thickness and strain/uplift history. Store prescribed Euler poles separately from inferred material properties. |
| Boundary state | Neighbour IDs, tangent normal, relative opening/shear, boundary mechanism, material flux and event history. Retain the provenance of each reconstructed ridge, trench and collision belt. |
| Terrain tile | Planet hash, geological epoch, cube face, level and integer tile coordinates; height datum, quantization scale, min/max bounds, geometric error, shared borders, drainage/material channels and parent residual relationship. |
| Hydrology | Catchment IDs, downstream connectivity, lakes/outlets, discharge, sediment flux and coastal boundary conditions. Tile borders carry incoming and outgoing fluxes. |
| Weather frame | Simulation time, pressure, temperature, horizontal wind, vapour, liquid/ice water and precipitation in declared units. Include vertical coordinates and solver version. Cloud coverage is a derived rendering field. |
| Settlement graph | Population, access to water, regional assumptions, land use, transport nodes/routes and emission parameters. Record the distinction between population and emitted light. |

Use SI units in these contracts, explicit datum conversions at the renderer boundary, and categorical arrays for IDs. Do not interpolate plate IDs or encode their classification in a floating-point fractional digit. CPU and GPU versions of derived fields must have recorded tolerances; do not promise byte-identical floating-point simulation across arbitrary GPUs.

## 2. Generate a geological history before adding fine terrain

Start with a coarse spherical crust mesh, for example about 100,000 cells, and a deliberately small collection of initial continental fragments. The initial state and prescribed plate motions are model inputs. Generate the final continents by advecting and modifying that material rather than thresholding a new final-time noise field.

Advance positions through Euler rotations with a timestep bounded by motion relative to cell size. Insert young oceanic material at divergent margins, advect crust age with its material, account for subducted material, and update continental thickness under compression and extension. Resolve overlap/gap handling as topology operations with an area and material ledger. Recompute affected boundaries after a split, collision or plate reassignment; an attractive boundary map is insufficient if neighbouring velocities are incompatible.

Derive the broad elevation field from declared crustal thickness, density and thermal assumptions, with a stated isostatic approximation. Young oceanic material cools as it ages; continental thickening creates potential highlands. Add trench, flexural and volcanic-arc profiles only where the recorded margin mechanism supports them. Parameterize unresolved processes and expose their coefficients in the world recipe.

This first production model can remain **kinematic reconstruction with material accounting**. Prescribed Euler poles and simplified rheology do not become mantle-convection physics because they run for many timesteps. A force-balanced plate model would be a separate research phase. The honest near-term objective is defensible causal relationships and inspectable history, followed by specialist geological review.

Use controlled fixtures before random worlds: a spreading ocean basin, ocean–continent subduction, continent–continent collision, a transform margin and continental breakup. Inspect age bands, crust thickness, topographic cross sections and flux ledgers through time. Halve timesteps and refine the mesh to reveal numerical artifacts. Compare Earth-like cases to evidence without forcing every inhabited world to Earth's land fraction or exact height histogram.

## 3. Make drainage and erosion responsible for regional landforms

Build a global catchment graph from the broad height field. Explicitly distinguish closed basins from accidental numerical sinks. Resolve lake spill elevations and ocean outlets, accumulate discharge, and preserve watershed connectivity when a region is refined. An independently eroded tile cannot know the upstream water and sediment entering it.

Refine selected catchments first, with fixed neighbouring boundary conditions. Couple a documented rainfall field to stream incision, hillslope transport, sediment deposition and lake/coastal filling. A starting incision law can be `E = K A^m S^n`, where drainage area `A`, slope `S`, coefficients and units are explicit. This is a model choice requiring calibration, not a universal truth. Integrate it with stability limits and track eroded versus deposited/exported volume.

Iterate climate, uplift and erosion over geological snapshots at an affordable resolution. Derive ridgelines, valleys, alluvial fans, floodplains, deltas and lithology-dependent materials from those fields. Add bounded small-scale residuals after drainage is established. Residual detail must not silently reverse a river, create a dam or move an outlet between tiles.

Deliver one convincing mountain-to-coast catchment first, including a river entering shallow water. It must be reachable through the same planetary coordinates and retain the same landmarks from orbit to ground. It is a validation region, not a substituted landing scene. Arbitrary unrefined regions must remain traversable with their actual lower-detail status visible.

## 4. Replace global fine-detail traversal with a terrain hierarchy

Use six cube faces projected to the sphere, with quadtree tiles and a canonical face/edge orientation table. Each child stores additional height information relative to its parent. Shared edge samples must have a single deterministic owner so independently generated neighbours produce identical borders.

Select tiles using projected geometric error, not altitude alone. Begin with a target near 1–1.5 pixels, constrain adjacent tiles to one level of difference, and use explicit edge stitching plus gradual parent-to-child transitions. Skirts may hide distant gaps temporarily; they do not repair collision or water seams. Keep a coarse whole-planet representation resident while nearby tiles stream.

Rasterized terrain tiles are the first proposed replacement for expensive full-screen fine-height ray traversal. Retain ray integration for participating media and use measured experiments to choose any near-field displacement technique. Metre-scale silhouette features need geometry or equivalent displacement; material normals alone cannot create a boulder, river bank or horizon.

Use global CPU float64 positions in metres. Subtract the camera or tile origin **before** conversion to GPU float32. Tile vertices must also be local. Preserve conservative tile bounds for culling and streaming. The precision approach follows the [engine decision's contract](ENGINE-DECISION.md#precision-contract).

Commit one terrain-tile version to both rendering and collision. Collision samples the same triangle geometry, interpolation and height residuals used for the visible near field. If CPU and GPU evaluate procedural detail, derive both evaluators from one mathematical specification and compare them against numerical fixtures. Detail affecting physical clearance must be included in both. Cosmetic normal detail should be explicitly classified as such.

Pin the finest required tiles around the camera and along its predicted trajectory. A missing tile may retain its coarser parent; it must never become empty space or a different terrain source. Prefetch descent corridors, cancel obsolete work, cap uploads and expose cache misses. Candidate initial caps are 256 MiB of GPU terrain storage and 512 MiB of CPU decoded tiles, to be measured rather than silently exceeded. Keep these separate from textures, cloud histories and other render targets.

## 5. Evolve weather fields; render the resulting cloud volumes

The current advection and condensation proxy is not a global circulation model. The next solver should evolve wind and pressure as well as moisture. A tractable first step is a layered rotating-sphere model with pressure gradients, Coriolis acceleration, thermal forcing and conservative moisture transport. Add parameterized vertical exchange and condensation. Select timesteps from the grid spacing and transport/wave speeds, and record its energy/water drift.

Start with a coarse global mesh and limited vertical layers. That can organize broad circulation and fronts; it will not resolve individual thunderstorms. Use regional refinement or declared convective parameterizations for smaller systems. Freeze identical solver frames when comparing renderers. A beautiful time-varying noise volume is not evidence that a weather model works.

Derive separate low-cloud, frontal/ice-cloud and convective regimes from the fields. Integrate their optical depth through actual volumes, using the same sunlight, planetary shadow and atmospheric extinction as the surface. Cloud light must traverse the air between its sample position and the camera. Keep illumination and exposure consistent across orbit, night, cloud entry and surface views.

Band-limit shape noise against the ray's pixel footprint. Add empty-space skipping, reduced-resolution integration, depth-aware reconstruction and temporal reuse only with disocclusion and motion tests. Budget atmosphere, cloud view integration and cloud shadow integration separately. Lightning events should depend on a declared convective/charge proxy and occur at positions within storm columns; their light must be attenuated by intervening cloud and air.

## 6. Generate inhabited geography from access and constraints

Place regional population around freshwater, farmable terrain, useful ports, resources and transport access. Include intentionally sparse regions through explicit world-history parameters. Use flood risk, steep slopes, deserts and ice as costs or constraints. Route connections through a land-cost field; sea and air routes are separate modes and must not turn into glowing roads across water.

Grow unequal settlements around these nodes, then derive urban area, lower-density outskirts, industrial sites and transport corridors. Calibrate emission morphology against the night references in [NORTHSTAR.md](NORTHSTAR.md), keeping population and lighting technology independent. State any radiometric calibration; otherwise call the output relative linear emission, not measured physical radiance. Apply daylight, clouds and atmosphere after emission is generated. An uninhabited setting must remove the entire settlement emission contribution.

## 7. Close explicit gates before expanding scope

These are proposed initial acceptance gates, not passed results. Keep raw evidence with the exact generator/render versions. Numerical conservation tolerances require a declared discretization and convergence study; the starting limits below can be revised before acceptance, with the reason recorded.

| Gate | Required evidence |
|---|---|
| Causal geology | All five mechanism fixtures pass signed-motion and event tests. Age follows material, new ridge crust starts at zero age, and no unaccounted material appears/disappears. Target unexplained material-ledger error below 0.1% per step and 0.5% over the fixture. Mesh/timestep refinement must reduce error. Independent geological review records residual model assumptions. |
| Drainage and erosion | Every drainage path reaches an explicit lake or outlet; no unexplained cycles or disconnected border flows. Water and sediment budgets close within declared tolerances, initially 0.5% and 1% respectively. Refined catchments preserve upstream/downstream connectivity. |
| Terrain and collision | Shared tile-edge heights agree to their quantization tolerance. At least 10,000 near-surface queries compare rendered geometry and collision within 2 cm. Cross face boundaries and change detail levels under motion with no holes, ground penetration or unaccounted clearance jump. |
| Scale and traversal | One uninterrupted orbit → cloud → surface → orbit recording retains a tracked landmark and reports sea-level altitude and local clearance. Include arbitrary uncurated landings, polar regions, coasts and tile corners. Track detail-transition landmark jumps; target less than one screen pixel at 1080p. |
| Weather and clouds | Advection fixtures preserve a transported field within stated error and do not produce negative water. A timed sequence demonstrates evolving winds/fronts and precipitation budgets. Native crops show distinct cloud regimes, no unresolved granular breakup and no persistent reconstruction trails during cloud entry or rapid view changes. |
| Inhabitation | No land-route emission over water, no emission for uninhabited worlds, and daylight suppression is tested. Native orbital crops show unequal cities, connected development and dark wilderness consistent with the declared geography. Verify cloud occlusion of lights and embedded lightning separately. |
| Visual standard | An independent reviewer receives original high-resolution reference crops and matching generated native crops under recorded exposure, altitude and lighting. Record pass/fail for each required cue: dark deep water, shallow-water transitions, restrained limb, cloud regimes, light geography and near/middle/far surface structure. Still images cannot close motion criteria. |
| Runtime | Five cold-cache and five warm-cache runs of a fixed 120-second traversal, across at least three seeds and three terrain types, at actual 1920 × 1080. Candidate targets: frame p95 ≤16.7 ms, p99 ≤25 ms and no unexplained post-startup stall over 50 ms. Record raw frame, GPU, upload, allocation and cache data; report reduced-resolution modes separately. |
| Generation and memory | Separate first-preview latency, completed coarse-history latency, regional refinement and tile readiness. Candidate targets on the declared review machine: preview ≤2 s and completed coarse history ≤60 s at the agreed resolution/history length. Publish actual memory peaks and failures; do not claim a fast approximation meets the completed-history target. |

Frame callbacks measure CPU scheduling, not guaranteed display presentation. Record GPU execution independently and check queued work so fast submissions cannot masquerade as a fast renderer. Compare identical content and camera paths before and after an optimization. Fix visual criteria before counting the performance of a simplified image as success.

## Delivery sequence and engine decision

The shortest useful sequence is: versioned data contracts and fixtures; causal coarse history; one hydrologically connected mountain/coast region; a bounded terrain hierarchy with shared collision; improved weather/volume integration; inhabited geography; then the complete evidence run. Regional detail and the weather renderer can proceed in parallel after the height/time contracts are stable.

Keep the compiler and validation assets portable. Follow [ENGINE-DECISION.md](ENGINE-DECISION.md): continue browser review while profiling the new hierarchy, and prototype the same region in Unreal if the required image and frame-time gates remain incompatible after bounded optimization. Use the same world data, poses and acceptance packet. Unreal's [large-world infrastructure](https://dev.epicgames.com/documentation/unreal-engine/large-world-coordinates-in-unreal-engine-5) and [volumetric clouds](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-component-in-unreal-engine) can supply rendering infrastructure; they do not supply the missing geology, weather solver or spherical terrain hierarchy.

The Expanse remains a cinematic composition reference. Star Citizen and SpaceEngine remain traversal and presentation references. Agency imagery supplies physical visual cues. None of those references, nor this prototype's passing software tests, substitutes for validating the proposed causal model.
