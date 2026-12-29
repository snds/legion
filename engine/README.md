# Planet Compiler

[Living roadmap and full checklist](roadmap.html) · [Editable source](docs/ROADMAP.md)

An independent C++20 material-history compiler and Unreal Engine 5.8 host. A coarse spherical model transports persistent crust identities under four prescribed plate motions, records source/sink and deformation events, and displays saved epochs on a native diagnostic globe. A conditioned regional catchment is tied to an exact global epoch and cell. Its terrain hierarchy selects different levels of detail and publishes one shared display/collision revision. The five earlier strip experiments remain available: spreading, subduction, collision, transform and rift.

The [global model](docs/GLOBAL-MODEL.md) states its equations, assumptions and measured limitations. Interfaces mix across fixed cells; the four plate identities and motions stay prescribed. This laboratory does not establish geological realism, terrain or visual fidelity. The earlier [evidence board](evidence/phase-1/proofboard.html) and [strip model](docs/MODEL.md) preserve the first phase as historical evidence.

## Planetary-scale test globe

The new [true-scale landmark fixture](evidence/phase-6/README.md) renders a complete 6,371 km-radius sphere with continents, ridges, rolling surface references and a crater island. Its native camera presets travel from orbit to 500 m above the surface. The [phase-six review page](evidence/phase-6/proofboard.html) contains actual captures and measured limits. This initial scale milestone does not yet establish continuous-flight performance, collision or streaming.

## Open and develop

Open this folder as its own project in Codex or your editor. Keep Unreal open while using its MCP tools. In Codex, trust this project when prompted so its project-local `.codex/config.toml` can load. The MCP configuration belongs to this repository. Keep implementation here and preserve the separate Legion browser experiment.

From this folder:

```sh
python3 scripts/doctor.py
cmake --preset release
cmake --build --preset release
ctest --preset release
scripts/build-unreal.sh
scripts/launch-unreal.sh
```

The doctor checks the selected engine, Xcode, Metal compilers, official MCP plugins and portable build tools. It returns a failure when a prerequisite is missing. Build and launch scripts make the same checks and accept `--dry-run`. They select Xcode only for their own process; they do not change the system’s developer-tools selection.

The Unreal project is `unreal/PlanetCompilerHost/PlanetCompilerHost.uproject`. Its startup log and `PlanetCompiler.HostStatus` command identify the loaded host and asynchronous compiler tools. The first editor launch may take time to compile shaders. The adapter runs `build/core-release/planet-core`, so build Release before requesting an editor compilation.

## Portable compiler core

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
build/core-debug/planet-core --seed hello --radius-m 6371000
build/core-debug/planet-core compile --scenario spreading --seed 1847 --steps 20 --dt-myr 0.5 --cells 16
build/core-debug/planet-core compile-global --recipe mixed --seed 1847 --subdivisions 1 --steps 20 --dt-myr 1
build/core-debug/planet-core compile-catchment --case mountain-coast --global-recipe mixed --seed 1847 --epoch 20 --source-cell auto --resolution 32 --steps 20 --dt-years 250
```

Use `release` instead of `dev` for the optimized build and its tests. The original seed/radius smoke interface remains available. The `compile` command emits a complete JSON history with schema `planet.history.v1`, model `material-strips.v1`, the exact recipe, parcel catalog, snapshots, events and separate area/volume ledgers. The seed selects a rigid orientation; it does not invent geological structure. See [core/README.md](core/README.md) for the portable API.

Compilation accepts 1–128 steps, 2–64 initial cells and a finite output interval of 0.001–5 Myr, with total duration at most 100 Myr. Invalid CLI requests exit with status 2 and write diagnostics to stderr. The model contract describes the physical input bounds, formation-age intervals and reproducibility limits.

The separate `compile-global` command emits `planet.global.v1`. Choose `mixed`, `static` or common-rotation `rigid`; subdivisions 0–2 give 20, 80 or 320 spherical cells. Global histories permit 1–32 steps at 0.001–1 Myr, limited to 7000 cell/snapshot records and 16 MiB output. Every material cohort retains its own birth plate's motion, volume and local formation-time moment. Supported and unresolved occupancy corrections have distinct ledgers. See the [global interface contract](docs/GLOBAL-CONTRACT.md).

The regional `compile-catchment` command emits `planet.catchment.v1`. Its `plane`, `closed-basin`, `lake-spill` and `mountain-coast` cases record drainage, finite lake storage, bedrock incision, sediment movement and separate water/solid ledgers. Initial relief and process coefficients are explicit conditioning inputs; parent crust thickness is provenance rather than a calibrated elevation law. The [regional contract](docs/REGION-CONTRACT.md) defines the tangent frame, fixed triangles, query rules and input limits. Phase-three numerical, native integration and control checks pass. Human visual acceptance remains separate.

`compile-terrain --source PATH --selection mixed` consumes one immutable regional snapshot in the [terrain source format](docs/TERRAIN-CONTRACT.md). It emits `planet-terrain-v1`: a bounded quadtree with coarse, mixed, finest or error-limited selections, explicit shared-edge stitches, stable identities and measured vertical error. An optional pin disk forces finest detail within its footprint. The hierarchy approximates the original triangles; it adds no new physical detail. A 64-quad source over 32 kilometres still has 500-metre sample spacing. [The core guide](core/README.md) describes extraction, serialization and separate source/emitted-surface queries.

The phase-five addition, `compile-terrain-view --source PATH --view PATH`, selects a partition for an explicit perspective view and pixel-error policy. It includes upload quantization in a conservative projected correspondence bound. The [view contract](docs/VIEW-CONTRACT.md) defines the transfer, hysteresis and unresolved near-plane cases. Geometry identity depends on the source and selected partition, so camera motion alone does not require new geometry.

## Unreal MCP

This host enables Epic’s experimental MCP/toolset plugins and its procedural mesh component. The launch script starts MCP at `http://127.0.0.1:8765/mcp`; keep the listener local. The `PlanetCompilerHost.PlanetCompilerTools` toolset exposes `StartCompile`, `StartGlobalCompile`, `StartRegionCompile`, `GetCompileStatus`, `GetCompileResult` and `CancelCompile`.

Editor calls return short responses. Process launch, output collection, result validation and global/regional render preparation run on a background worker invoking the standalone Release compiler. One job runs at a time; its completed JSON is read in pages of at most 32768 characters. The worker enforces a 30-second deadline with bounded termination grace, an 8 MiB strip / 16 MiB global or regional stdout cap and a 64 KiB diagnostic cap. See the [Unreal host guide](unreal/PlanetCompilerHost/README.md) for arguments, lifecycle and transport details.

After a global job completes, use `ShowGlobe`; `ScrubGlobe`, `GetGlobeStatus` and `ClearGlobe` operate on its exact display identity. Select the transient globe in Unreal's Outliner to use Snapshot Index, plate/age/thickness Mode, playback, Focus Globe and Reset History. The 10-metre display radius is an explicit inspection scale. No collision, map or material asset is created. An accepted new compile clears the preceding globe.

`StartRegionCompile` takes the current completed global job, exact parent snapshot and an explicit cell or automatic continental anchor. It captures the full parent recipe before replacing that job. `ShowRegion`, `ScrubRegion`, `GetRegionStatus`, `QueryRegionSurface` and `ClearRegion` use exact job/display identities. The native patch uses 100 centimetres per source metre, with its separate inspection placement and source frame reported. Elevation, drainage and sediment modes inspect recorded states. Ground queries use the exported triangles; physics collision is disabled.

The separate `PlanetCompilerHost.PlanetTerrainTools` toolset takes that completed regional job through `StartTerrainBuild`, then `ShowTerrain`. Preparation runs on a worker; one asynchronous Chaos cook prepares the same quantized triangles used for display. The previous complete revision stays visible and queryable until its replacement can publish rendering, collision and query identity together. Use `GetTerrainStatus` to observe publication, `QueryTerrainSurface` for the uploaded surface, and `TraceTerrainSurface` for an actual engine collision hit. Details offers elevation, detail and error colors plus explicit Focus Terrain. The 2-centimetre verification gate compares collision with displayed geometry; approximation error relative to the finest source is a separate quantity.

Phase five adds explicit **Start Following / Stop Following** controls for an existing complete terrain display, with matching `StartTerrainTracking`, status, log and stop tools. Following observes one bound perspective editor viewport, selects detail from its actual render submissions and preserves the previous complete surface while work is pending. Status evaluates that committed surface against the latest observed camera; a requested pixel target is not a guarantee during replacement. See the [following runbook](docs/TERRAIN-FOLLOWING.md) for setup, readiness and saved evidence. The bounded phase-five evidence is complete; human visual acceptance and the broader production gates remain pending.

Verify the running server into a fresh folder, preserving all recorded evidence:

```sh
planet_run_dir="$(mktemp -d /tmp/planet-native-checks.XXXXXX)"
python3 scripts/probe-mcp.py --output "$planet_run_dir/discovery.json"
python3 scripts/verify-native-tests.py --output "$planet_run_dir/native-tests.json"
python3 scripts/verify-mcp-compiler.py --output "$planet_run_dir/mcp-strip.json"
python3 scripts/verify-global-mcp.py --output "$planet_run_dir/mcp-global.json"
python3 scripts/verify-region-mcp.py --output "$planet_run_dir/mcp-region.json" --capture
python3 scripts/verify-terrain-mcp.py --output "$planet_run_dir/terrain" --capture
```

The discovery probe initializes a real session and calls `list_toolsets`. The compiler verifiers compare reconstructed editor results byte for byte with the standalone executable. Run them serially when no other compiler client is active. Run native tests in a clean editor with no diagnostic globe, region or terrain, before the compiler verifiers. Close the clean editor before rebuilding and relaunch afterward: hot reload can retain older test registrations. The terrain verifier creates its own regional source, records actual engine traces and leaves a final diagnostic terrain revision. Its output directory must not already exist. The historical setup probe preserves UE 5.8.2’s blank server-name/version metadata rather than substituting an inferred value.

## Selected tools

- Unreal Engine 5.8.2, installed through Epic Games Launcher.
- Xcode 26.1.1 (build 17B100), 27.2, or 27.3, with the Metal Toolchain component (`xcodebuild -downloadComponent MetalToolchain`).
- Apple Metal Toolchain component.
- CMake and Ninja for the portable C++20 core.

Default engine location is `/Users/Shared/Epic Games/UE_5.8`. Default Xcode location is `/Applications/Xcode_26.1.1.app`. Override them with `PLANET_UE_ROOT` and `PLANET_XCODE_APP` (or `PLANET_DEVELOPER_DIR`). Select compatible versions intentionally; the doctor accepts UE 5.8 with the verified Xcode 26.1.1, 27.2, or 27.3.

## Executed verification

Phase-five native automation passes [28/28 tests in 12.57 seconds](evidence/phase-5/native-tests-camera-path-final.json) after a clean restart with the final camera-path guards. The [final live run](evidence/phase-5/native-live-camera-path-final/report.json) passes 5,729 checks over 230 actual render submissions, a completed 56-pose path, 41 publications and 3,328 real collision probes. The [independent audit](evidence/phase-5/native-live-camera-path-final-audit-v2.json) reconstructs all submissions and reports a maximum collision/display disagreement of about 0.0000053 m, below the separate 0.02 m gate. Actual Slate Start/Stop, FOV/aspect restoration and PIE cancellation pass, and an independent reviewer inspected all 26 original-resolution captures including twelve ordered motion frames. The retained failed projection run, crash, redraw/timing attempts and overly strict first audit remain preserved. Human visual acceptance, continuous smoothness, photographic fidelity and production performance remain pending.

Phase-four results, recorded on 2026-09-12:

| Layer | Result | Evidence |
|---|---|---|
| Portable Debug and Release | 9/9 suites in each configuration | [Debug](evidence/phase-4/core-debug.xml), [Release](evidence/phase-4/core-release.xml) |
| Independent terrain checks | 105/105 in each; 22 planted corruptions detected and 21,900 independent geometry probes | [Debug](evidence/phase-4/independent-debug/report.json), [Release](evidence/phase-4/independent-release/report.json) |
| Actual portable queries | 1,120 source and 1,120 emitted-surface queries in each configuration, including strict triangle interiors | [Independent review](evidence/phase-4/independent-review.md) |
| Earlier model regressions | Regional 112/112, global 78/78 and strip 65/65 in each configuration | [Evidence index](evidence/phase-4/README.md) |
| Final native automation | 24/24 tests in 11.40 s after an incremental 9.56 s build and clean editor restart | [Native results](evidence/phase-4/native-tests.json) |
| Final live terrain/collision | 1,837/1,837 checks; 12 byte-equal outputs and 13,200 actual collision probes, 12,992 distinct | [Final native run](evidence/phase-4/native-final/report.json) |
| Native controls and pixels | Eight actual control checks; 12 independently inspected original-resolution captures | [Controls](evidence/phase-4/ui-controls.json), [Image review](evidence/phase-4/ui-review.json) |

The final run retains 12 uploaded meshes and 12 native captures across coarse, mixed, finest, error-limited and pinned selections. Its largest measured collision/display disagreement is approximately `1.758e-6` m; actual world positions separately pass the 0.02 m gate. Actual mode controls preserve the published mesh and collision body; explicit focus updates the camera while queries and collision remain aligned. Independent pixel review found no visible internal openings in the final images. Static captures do not establish subpixel closure or absence of temporal popping. The earlier [1,825-check run](evidence/phase-4/native-run/report.json) remains preserved before the final transform guard and explicit world-position checks. See [phase-four evidence](evidence/phase-4/README.md) for execution details and retained failures. Human visual acceptance remains pending.

Historical phase-three results, recorded on 2026-09-10 and 2026-09-12:

| Layer | Result | Evidence |
|---|---|---|
| Portable Debug and Release | 7/7 suites in each configuration | [Debug](evidence/phase-3/core-debug.xml), [Release](evidence/phase-3/core-release.xml) |
| Independent regional checks | 112/112 in each; all 24 planted corruptions detected | [Debug](evidence/phase-3/independent-debug/report.json), [Release](evidence/phase-3/independent-release/report.json) |
| Global and strip regressions | 78/78 global and 65/65 strip checks in each configuration | [Global Debug](evidence/phase-3/global-regression-debug/report.json), [Global Release](evidence/phase-3/global-regression-release/report.json), [Strip Debug](evidence/phase-3/strip-regression-debug/report.json), [Strip Release](evidence/phase-3/strip-regression-release/report.json) |
| Native editor rebuilt on 2026-09-12 | 17/17 tests, including scheduled regional playback and immediate focus | [Native results](evidence/phase-3/native-tests.json) |
| Live regional integration | 1,771/1,771 checks; five byte-equal histories and 90 triangle-based surface queries | [Regional results](evidence/phase-3/mcp-region.json) |
| Native inspection | Eight actual control checks; 11 inspected captures covering epochs, modes and viewpoints | [Controls](evidence/phase-3/ui-playback-review.json), [Image review](evidence/phase-3/ui-review.json) |
| Live global and strip regressions | Three global and five strip histories match standalone output byte for byte | [Global](evidence/phase-3/mcp-global-regression.json), [Strip](evidence/phase-3/mcp-strip-regression.json) |

The first regional integration run passed its data checks, but its images showed the wrong scene. The [preserved run](evidence/phase-3/initial-view-targeting-failure/mcp-region.json) and [review](evidence/phase-3/review.md) record that failure and the correction to inspection placement and camera focus. Replacement captures show the compiler patch. Independent review caught two cropped corners in the top view; its replacement uses a 20% wider view, with the original retained. Playback, stopping, resetting Snapshot Index and selecting both data modes were exercised through Unreal's actual controls without dirtying the level.

The [phase-three evidence index](evidence/phase-3/README.md) distinguishes executed checks and retained limits. Jagged lake shorelines reflect the fully wet triangle approximation; pastel colors, thin drainage lines and subtle terrain change at the wide view remain diagnostic limitations. Background clouds are engine content. These checks do not establish photographic or geological fidelity, production performance or human visual acceptance.

Phase-two results, recorded on 2026-09-10:

| Layer | Result | Evidence |
|---|---|---|
| Portable Debug and Release | 5/5 suites in each configuration | [Debug](evidence/phase-2/core-debug.xml), [Release](evidence/phase-2/core-release.xml) |
| Independent global checks | 78/78 in each; all 13 planted corruptions detected | [Debug](evidence/phase-2/independent-debug/report.json), [Release](evidence/phase-2/independent-release/report.json) |
| Preserved strip behavior | 65/65 independent checks in each configuration | [Debug](evidence/phase-2/strip-regression-debug/report.json), [Release](evidence/phase-2/strip-regression-release/report.json) |
| Native editor | 12/12 tests, including real scheduled playback | [Native results](evidence/phase-2/native-tests.json) |
| Live integration | Three global and five strip histories match standalone output byte for byte | [Global](evidence/phase-2/mcp-global.json), [Strip](evidence/phase-2/mcp-strip-regression.json) |

The [phase-two evidence index](evidence/phase-2/README.md) and [review](evidence/phase-2/review.md) distinguish executed checks, corrected failures and model limits. The diagnostic globe is deliberately coarse; numerical mixing, prescribed motions and local closure remain visible limitations. Human visual acceptance is separate.

Historical phase-one results, recorded on 2026-09-10:

| Layer | Result | Evidence |
|---|---|---|
| Portable Debug and Release tests | 3/3 suites pass in each configuration | [Debug](evidence/phase-1/core-debug.xml), [Release](evidence/phase-1/core-release.xml) |
| Independent executable checks | 65/65 pass in each configuration; all eight planted defects are detected | [Debug report](evidence/phase-1/independent-debug/report.json), [Release report](evidence/phase-1/independent-release/report.json) |
| Native editor adapter | 9/9 automation tests pass, including TERM-resistant children, output overflow, invalid contracts and busy/cancel behavior | [Native results](evidence/phase-1/native-tests.json) |
| Live MCP integration | 59 checks pass; all five paged histories match the standalone output byte for byte | [MCP results](evidence/phase-1/mcp-compiler.json) |

The native report retains an engine `r.MotionVectorSimulation` render-thread warning. The longest recorded MCP call was about 395 ms; this describes those requests on this machine, not a general performance guarantee. The [setup report](evidence/setup-report.json) remains historical installation/build evidence and is not rewritten as a phase-one result.

To repeat the independent checks with the current compiler, use another fresh folder:

```sh
planet_oracle_dir="$(mktemp -d /tmp/planet-independent-checks.XXXXXX)"
python3 scripts/verify_terrain.py --binary build/core-release/planet-core --output "$planet_oracle_dir/terrain-release"
python3 scripts/verify_catchment.py --compiler build/core-release/planet-core --output-directory "$planet_oracle_dir/regional-release"
python3 scripts/verify_phase1.py --compiler build/core-release/planet-core --output-directory "$planet_oracle_dir/strip-release"
python3 scripts/verify_global.py --compiler build/core-release/planet-core --output-directory "$planet_oracle_dir/global-release"
```

Use the Debug executable and separate `debug` output directories for Debug checks. Preserve every phase's recorded results; historical source-hash checkers intentionally detect later source changes. The board reads saved first-phase reports. Human review and broader visual acceptance gates remain separate from executable results.

## Next scope and limits

The connected globe supplies the exact parent identity for the regional surface experiment. Prescribed Euler motion, authored recycling polarity, heuristic local closure and conditioned regional relief remain assumptions. A local thinning-limit encounter does not create a new plate identity, and conserved budgets do not establish geological realism.

The current region supports one declared reservoir and fixed outlets. Its bounded hierarchy supports discrete selections and a shared display/collision surface. Phase-five camera following changes only the partition of that same finite source; publication remains discrete, with possible visible popping and readiness lag. Coarse source error can be many metres even when collision/display agreement is within 2 centimetres. Continuous geomorphing, nested hydrodynamics, whole-globe terrain, cube-face seams, weather, inhabited geography and orbit-to-surface traversal remain later work. There is no packaged walkable world; surrounding starter terrain and clouds are engine content. Preserve the original high-resolution NASA/ESA and space-simulation references, adversarial visual checks and measured performance budgets. Earlier visual failures in Legion’s independent `planet-lab` browser experiment remain relevant evidence.

## Primary references

- [Epic: Unreal MCP](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)
- [Epic: macOS requirements](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine?lang=en-US)
- [Apple: Xcode compatibility](https://developer.apple.com/xcode/system-requirements)
- [Apple: additional Xcode components](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components)
- [OpenAI: project configuration](https://developers.openai.com/codex/config-basic/)
