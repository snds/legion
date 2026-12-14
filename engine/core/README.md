# Portable compiler core

This dependency-free C++20 library and CLI provide controlled material histories, a coarse connected globe, conditioned regional catchments and a bounded terrain hierarchy over their saved surfaces. **No force-balanced geology, global hydrology, weather, settlement or production terrain-streaming solver is implemented.** Unreal headers and runtime libraries are not required.

Requirements: CMake 3.24 or newer, Ninja, and a C++20 compiler. Configure from the project root:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
./build/core-debug/planet-core --seed hello --radius-m 6371000
```

The `release` preset runs the same tests with optimization enabled. Tests remain active in release builds. The presets inherit the host compiler and architecture; they set no global platform flags. CMake writes compilation commands under the selected build directory.

Consumers link `planet::core` and include `planet/core.hpp`. The stable public namespace is `planet`. Configuration currently contains only a seed and radius in metres; this deliberately small type is not a complete planetary data contract. Validation rejects empty seeds, seeds over 256 bytes, embedded NUL bytes and radii that are non-finite or non-positive. Seed bytes are neither normalized nor interpreted as a locale-dependent number.

`seed_fingerprint` computes FNV-1a over the exact input bytes. It is useful for deterministic smoke tests, not cryptography, globally unique IDs, random-number generation or a substitute for generated geography. The CLI's successful configuration output is JSON containing the library version, radius, seed byte length and a 16-digit hexadecimal fingerprint. It omits the raw seed. Invalid command-line inputs write a diagnostic to stderr and exit with status 2.

`core-api` tests link the public library, verify fixed fingerprint vectors (including an unsigned high byte), and exercise configuration boundaries and non-finite radii. `core-cli` executes the actual CLI, parses its JSON and verifies invalid-input exit codes and diagnostics. No network, GPU, Unreal installation or third-party test framework is required.

The history API below has its own fixtures and versioned serialization contract. The standalone core remains independent of the engine host.

## Controlled history laboratory (0.2.0)

The separate `planet/history.hpp` API now provides five prescribed spherical material-strip experiments. Run `planet-core compile --scenario spreading --seed 1847 --steps 20 --dt-myr 0.5 --cells 16` to emit a complete versioned JSON history. The other cases are `subduction`, `collision`, `transform` and `rift`. See [the model contract](../docs/MODEL.md) for exact equations, default inputs, the material and area ledgers, age intervals, data schema and limits. This remains a controlled mechanism laboratory; no global geological or terrain solver is implemented.

Consumers can create a `StripRecipe`, call `planet::validate`, compile it with `planet::compile`, and serialize with `planet::history_json`. Compiler input validation also runs inside `compile`; callers cannot bypass it by omitting the optional preflight. The compile CLI requires printable ASCII seeds and preserves the original smoke interface's separate byte-oriented contract. The history API tests independently check finite rotations, spherical area, material volumes, event timing, signed boundary motion and timestep/cell refinement. CLI tests parse every scenario's emitted JSON and exercise invalid-request paths.

## Connected spherical laboratory (0.3.0)

`planet/global.hpp` adds a closed triangular sphere with persistent material mixtures transported under their own prescribed plate rotations. Run `planet-core compile-global --recipe mixed --seed 1847 --subdivisions 1 --steps 20 --dt-myr 1`. The `static` and `rigid` recipes provide no-motion and common-rotation references. See [the global model](../docs/GLOBAL-MODEL.md) and [integration contract](../docs/GLOBAL-CONTRACT.md) for the exact finite-volume scheme, explicit unresolved corrections, local age moments, measured tracer error and bounds. The diagnostic globe is a coarse material-history view, not a terrain or force-balanced geological model.

## Anchored regional laboratory (0.4.0)

`planet/catchment.hpp` adds conditioned mountain-to-coast, closed-basin, lake-spill and plane experiments tied to an exact global recipe/epoch/cell. `planet-core compile-catchment` emits physical terrain triangles, separate routing heights, finite lake storage and water/solid ledgers. The API also queries the exact exported ground triangles. See [the regional model](../docs/REGION-MODEL.md) and [shared contract](../docs/REGION-CONTRACT.md) for prescribed terrain/forcing, explicit reservoir limits, measured errors and bounds. This is a regional numerical laboratory, not calibrated geography or a streamed collision surface.

## Regional terrain hierarchy (0.5.0)

`planet/terrain.hpp` builds a deterministic quadtree from one immutable catchment snapshot. `extract_terrain_source(history, snapshot_index)` preserves its recipe identity, time, resolution, width and all source heights. `terrain_source_text(source)` emits the narrow `planet-terrain-source-v1` transfer format; `parse_terrain_source(text)` validates it. After saving that text as a file, run:

```sh
build/core-release/planet-core compile-terrain --source /path/to/snapshot.source --selection mixed
build/core-release/planet-core compile-terrain --source /path/to/snapshot.source --selection error --max-error-m 10 --pin-east-m 0 --pin-north-m 0 --pin-radius-m 1000
```

The CLI emits `planet-terrain-v1` JSON. It accepts `coarse`, `mixed`, `finest` and `error` selections. A positive pin radius forces intersecting tiles to finest detail in any preset. The error budget is vertical metres relative to the original finest triangle surface, not pixels or a geological accuracy claim. A zero pin radius disables pinning. Unknown, duplicate, malformed or out-of-range inputs fail with a diagnostic and no partial successful JSON. Input is capped at 512 KiB and output at 8 MiB.

For direct use, call `build_terrain(source, request)` and `terrain_mesh_json(mesh)`. Four-quad tiles form at most 341 hierarchy records and 256 selected leaves for a 64-quad source. Stable source-node IDs deduplicate vertices; explicit edge midpoint/fan stitches join mixed levels without skirts or displaced seam geometry. Parent residuals always refer to the canonical unstitched parent. Balancing rechecks error and pin predicates for every newly exposed child, because a child's approximation error can exceed its parent's.

Error measurement intersects emitted triangles with source triangles and evaluates every overlay vertex. Sampling source nodes alone can miss crossing-diagonal extrema: the retained fixture has a 1-metre node error but 1.5-metre actual error. `terrain_overlay_error` exposes the bounded overlay primitive for independent fixtures. See [the full terrain contract](../docs/TERRAIN-CONTRACT.md) for ordering, identity encoding, bounds and roundoff margin.

`query_terrain_source` returns the original surface. `query_terrain_surface` returns the emitted triangle/leaf, source-node IDs, barycentric weights, face normal and both source-reference height and approximation error. Shared edges choose the lowest canonical triangle index; outside/nonfinite queries reject without clamping. Public mesh structs are mutable, so serialization and emitted queries reconstruct and validate them before use. This makes the portable query a defensive reference interface, not a low-latency native query cache. The native host separately queries its validated uploaded buffers and traces real engine collision.

The hierarchy creates no new physical resolution: 64 quads across 32 kilometres mean 500-metre source spacing. Finest detail restores that source topology. It does not synthesize finer landforms, change water/solid histories or establish a whole-globe terrain surface. The separate native 2-centimetre collision/display gate is not the source approximation budget. Nine portable suites and independent terrain/source-query checks are indexed in [phase-four evidence](../evidence/phase-4/README.md); earlier phase results remain historical.

## World Engine W0: global plate history (spike)

`planet/tectonics.hpp` runs a seeded, kinematic plate-tectonic history on a spherical Fibonacci grid (40,000 cells by default, about 110 km apart on an Earth-sized planet). It follows the resampling approach of Cortial et al., "Procedural Tectonic Planets" (Eurographics 2019).

- Plates rotate about Euler poles. Where plates overlap, the denser crust subducts. Where continents collide, ranges rise and convergence stalls. Where plates separate, new crust of age 0 forms.
- Ocean depth follows Parsons & Sclater (1977).
- Large plates rift along noisy weak zones, and long collisions suture plates together.
- Slab pull (Forsyth & Uyeda 1975) steers plate motion at each reorganisation.
- Ocean floor older than 180 Myr starts new subduction zones (Stern 2004), so old ocean does not live forever.
- Continents survive collisions: terrane transfer, crustal thickening, and arc accretion keep the continental share near its target.
- `bake_surface` and `sample_surface` turn the cells into a continuous surface. The coast is the 0.5 contour of a smoothed land fraction, roughened with domain-warped fractal noise. The simulation grid is never shown directly.

```sh
./build/core-release/planet-tectonics --seed 1847 --duration-myr 1000 --out build/tectonics --frames 20
```

The tool writes equirectangular PPM debug globes (`elevation`, `plates` with boundary classes, `age`), elevation frames through time, and `summary.json`. With `--zoom-lat` and `--zoom-lon` it also writes 20 by 10 degree close-ups of the raw cells and the baked surface. `tectonics-api` checks:
- bucketed nearest lookup against brute force;
- determinism;
- young crust at divergent boundaries;
- mountain and trench extremes;
- the age-depth relation;
- surface continuity (jumps shrink with step size, so no stair-steps or seams) and land share.

This is a coarse kinematic history for later baking stages. It is not a force-balanced geodynamic model and has no material ledger yet.

## World Engine W1: layered master and detail pyramid (experiment)

`planet/world_master.hpp` turns a W0 history into a planet stored as separate layers on one cube-sphere vertex grid. Water, loose cover and ice sit on top of the bedrock and are never baked into it.

- **Layers:** bedrock, edit (for erosion later), cover thickness and kind, ice, liquid level and kind, wet mask, crust age, continental fraction, orogeny. File format `legion-world-master.v3` (`write_master` / `read_master`): fixed storage steps, neighbour prediction and deflate, about 16 MB for a 9.8 km master. v3 adds the detail inputs (land fraction, land and sea relief) and the detail seed and frequency; v1 and v2 files still read, but only v3 masters can drive `Detail`.
- **Seams:** points on face edges and corners share one integer lattice key on every face, so they sample identically.
- **Water:** the largest connected region below sea level is the ocean. A priority flood gives each vertex its spill level. Closed basins hold lakes as large as their catchment can feed.
- **Detail:** `Detail::surface_m(direction, level)` is `shape_height` (`planet/detail_shape.hpp`) evaluated from the master's own inputs at that level's octaves, plus the edit layer. It needs only the master file, never the tectonic history. Octaves telescope, so each level adds only finer detail. `continuous_level` and `MeshSampler::rendered_m` blend neighbouring levels, so a descent never pops.

```sh
./build/core-release/planet-world --seed 1847 --res 1024 --frames 120 --size 320 --out build/world
```

- **GPU path:** `shape_height_gpu` is the float32 arithmetic the shader will run. From level 16 down it rebases noise on tile centres; it takes inputs and returns heights relative to the tile centre; and it carries the coast noise's long octaves as a per-tile expansion. Worst error against the double reference: 5 cm at level 8 (1.2 km vertices), 0.1 mm and a 0.05% grade at level 20 (7 cm vertices).

- **Shader:** `core/shaders/DetailShape.ush` is the HLSL port of `shape_height_gpu`, and `DetailTileKernel.ush` evaluates any number of 33 × 33 tiles per dispatch. `planet-detail-fixture` writes 54 tiles at levels 0 to 20 (plus planted unrebased level-20 tiles) with their inputs and reference heights; `scripts/check-detail-shader.py` compiles the HLSL with glslang, runs it through wgpu (Vulkan, or Mesa lavapipe with no GPU), and holds it to the reference. On lavapipe the shader matches the C++ float mirror bit for bit from level 16, and a planted 1% slip in one warp factor fails the check. A second kernel, `DetailTileMasterCS`, samples the master itself (`gpu_master_inputs`, `sample_inputs_gpu`), so tiles need no per-vertex CPU work; the check runs both. ctest runs it when configured with `-DPLANET_SHADER_CHECK_PYTHON=<python with numpy and wgpu>`.

The tool writes `planet.lwm`, equirectangular layer maps, a blended descent and a planted hard-switch descent (`descent/`, `descent-hard-switch/`), and `summary.json` with bake time, size and pop scores. `world-master-api` checks lattice sharing, per-layer agreement across faces, ocean and lake rules, round-trip and determinism, continuity within and across faces, identical tile edges across a face edge, telescoping levels, pops, that tiles take no shape from the vertex grid, GPU float precision by level, and that a one-cell island's outline does not show the tectonic grid's hexagon. Each detector is shown catching a planted defect first.


## World Engine streaming: camera traversal simulator (experiment)

`planet/tile_stream.hpp` replays a camera path frame by frame through tile selection and a bounded tile cache, and reports what a renderer would show. It decides which tiles to generate; the GPU kernels above generate them.

- **Selection:** quadtree descent by `continuous_level` at each tile's nearest possible ground, with a horizon test and a 16:9 frustum. `HeightBounds::from_master` gives each level-6 tile its highest ground (plus a 300 m detail margin), so tiles behind the horizon are skipped and tall peaks beyond it are kept.
- **Scheduling:** a per-frame generation budget, coarse levels first, then nearest. Levels 0–2 are always resident, so no leaf is ever without a fallback. Look-ahead prefetch extrapolates the camera's motion and turn rate; an all-around ring one level coarser covers fast turns. LRU eviction never drops this frame's tiles.
- **Announced jumps:** a `JumpHint` (announce frame, arrival frame, destination camera) streams the destination's view and ring ahead of ordinary prefetch until arrival. Two seconds of notice lands with every height tile at its target level; one second lands one level short.
- **Measures:** per frame, leaves drawn, shortfall (levels between a leaf and the deepest resident ancestor shown in its place), share of height tiles at their target level (bare-ground mesh only; not textures, vegetation, clouds or lighting), holes, tiles generated and evicted, and CPU time.

```sh
./build/core-release/planet-stream --master build/world/planet.lwm --out build/stream
```

Paths: `descent` (3,000 km to 2 m), `low_flight` (300 m at 1 km/s), `rapid_turns` (50 m, 360°/s, reversing), `teleport` (unannounced jump to the far side; also run as `teleport_announced`, the same jump with a `JumpHint` two seconds ahead), `ground_walk` (1.8 m at 5 m/s). With a master, paths follow the local ground. `tile-stream-api` checks the quadtree, the horizon bound (a planted flat bound hides an 8 km peak 250 km away), budget, capacity and holes, and that each planted defect (no ring, no look-ahead, starved capacity, nearest-first order) is caught.

## Regional erosion (experiment)

`planet/erosion.hpp` shapes a mountain region over geological time so close-range relief has a real drainage network: rivers cut a branching valley tree (implicit stream power, Braun & Willett 2013, with slope-weighted random receivers so channels follow no grid direction), closed basins fill with gently sloping sediment, slopes diffuse and are capped at a critical angle over 16 neighbours (8 neighbours drew octagonal cones and star-shaped pinch points), hard and soft rock units stand up as massifs or wear into valleys, and shallow-ice glaciers (Glen's law plus sliding, on a 4× coarser grid) widen the main valleys into flat-floored troughs. `add_gullies` adds slope-steered gullies finer than the grid. Runs are identical on every platform (hashed randomness, index tie-breaks).

```sh
./build/core-release/planet-erode --out build/erode --size 1024 --spacing 53
```

Writes `height.f64`, `ice.f64`, `lake.f64`, `hillshade.pgm` and `stats.json`. In the glacial phase closed basins stay lakes (a water layer over the bedrock, `lake.f64`), and ice stops deepening a basin about 300 m below its spill level. A 54 km region at 53 m takes about 5 minutes on one CPU core; planets bake it on the GPU (Sean's decision, 2026-12-13).

**Two-scale bake.** A single region never grows main valleys: real ones drain whole ranges. `refine_region` refines one square of a coarsely eroded belt: the square starts from the belt surface (upsampled, plus fine noise), keeps the belt's uplift and edge heights, and receives the belt's rivers where they cross its edges (`Params::inflow_cells`, also in the GPU kernels). `planet-erode --size 512 --spacing 424 --belt 40000 --refine-cells 64 --refine-factor 8` erodes a 217 km belt and refines its central 27 km at 53 m (about 90 s on one CPU core); valleys then come several kilometres apart with flat sediment floors, as in the Alps (with `--lakes 0`), instead of about 1 km apart. `--refine2-steps 20 --refine2-diffusivity 0.04` adds a third level, the centre half again at 26.5 m with rivers only for 100 kyr: it grows branching gullies (a vqa field grain of 0.07, inside the 0.03–0.14 of the Alps and Himalaya DEMs), which replace the combed `add_gullies` pass. Settings that matched best so far: `--critical 34 --refine-steps 200 --lakes 0`. `add_gullies` is now off by default when refining (`--gullies 1` turns it back on).

**Glacial troughs from the belt.** `--belt-glacial-steps 30 --ela 1400` runs glaciers over the whole belt; `refine_region` then starts the region with the belt's ice (`Params::initial_ice_m`), so the main valleys arrive already widened. `--fill-slope 0.005` gives filled sediment floors a 0.5% downstream fall (real trough floors fall about 0.3–1%) at the region and gully levels only: at belt scale it lifts whole basins into a plateau. With `--critical 37 --refine2-diffusivity 0.03` the 26.5 m result has mean slope 25.4°, flat share 0.18, steep share 0.08 and HI 0.33 (Alps 25.4° / 0.17 / 0.19 / 0.65; Himalaya 28.1° / 0.16 / 0.28 / 0.33). `--critical 40` collapses the belt into a plateau (slope 9°). Still wrong by eye: hillslopes are smooth planar facets with radial creases instead of rough rock, the filled floors spread as lobes rather than one continuous trough, and the fixed edges show as flat strips. Snowlines below about 1,400 m run away into kilometres of ice.

**Why it looked wrong, and two candidates.** Slope histograms against the DEMs show the cause: ours split into dead-flat floors and one narrow 24–40° band, while the real ranges spread evenly from 0° to 55°. Most of the flat floors come from the region's own glaciation planing it (30 glacial steps: 35–46% flat; with glacial erosion off: 1%); the count is not monotonic (3, 8 and 15 steps: 1–3% flat). `--joints 0.6` adds hard rock ribs in the shared belt frame (strengthen only: the slope limit is a min-path transform, so weakening any cell lowers everything behind it and gave 40% flat basins), which brings the steep share to the real 19–28%. Height-based rock bedding was tried and dropped: near-flat beds read as contour terraces, steep beds as combed streaks. Candidates: (A) the recipe above (troughs as lobed flat floors), (B) the same plus `--critical 34 --joints 0.6 --glacial-steps 3`: relief 2,176 m, slope 29.7°, flat 0.03, steep 0.21, HI 0.59, densely branched valleys and no lobes, but no wide troughs. Sean picked B (2026-12-14), with troughs only in the main valleys: `--trunk-ice 250` lets only ice thicker than 250 m erode (smoothly from 125 m; also in `GlacierErodeCS`, checked by the shader script). With `--glacial-steps 15` it carves one continuous flat-floored trough through B's branching valleys (relief 1,397 m, slope 29.9°, flat 0.05, steep 0.18, HI 0.37); 20 steps and more spread the floors into lobes again, and trunk-only erosion with 30 steps made it worse (55–70% flat), so how long the close-up stays glaciated is the main control. Recipe: B plus `--trunk-ice 250 --glacial-steps 15`. Candidate A's statistics differ between Linux and the Mac (flat 0.18 against 0.29) while B's match exactly: the 30-step glaciation amplifies floating-point differences. Stats above use `--window 256` (the central quarter); without it the edges and their flat strips are counted.

**GPU port.** `Params::gpu_shaped` runs every stage as per-cell passes, the CPU mirror of the GPU bake: basin fill by Planchon–Darboux passes warm-started from cells already draining, drainage area by pointer doubling in integer counts, implicit incision as affine maps composed by pointer jumping (Jain et al. 2024), slope limit iterated to the same fixed point. It reproduces the reference terrain to rounding. `core/shaders/ErosionKernels.hlsl` holds the same kernels in float32 HLSL; `scripts/check-erosion-shader.py DUMP` runs them through glslang and wgpu (Mesa lavapipe in the cloud, Metal on a Mac) against a step dumped by `planet-erode --dump-step S --dump-dir DUMP`, stage by stage and chained, with a planted 1% erodibility slip that must fail; `--bake STEPS` times whole steps. Fill and slope limit run as 16 × 16 tiles relaxed in group memory (they only ever lower cells towards a unique fixed point, so in-place updates in any order are safe): a 1024² fill takes about 15 dispatches instead of about 800 one-cell passes. The glacier kernels (shallow ice, explicit steps sized by a GPU-side maximum) are checked the same way.

`erosion-api` checks determinism, drainage to base level, round slope limits (a planted 8-neighbour limit is caught as octagonal), that glaciers add flat valley floor against a planted river-only run, that gullies run down the slope without jumps, that the GPU-shaped kernels match the reference (planted 0.1% erodibility change caught), and that glacial lakes stay under about 300 m. This is a terrain-shaping experiment calibrated by eye and by slope statistics against public DEMs (reference only, never shipped); it is not a geology generator.
