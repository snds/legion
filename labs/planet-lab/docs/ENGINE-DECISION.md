# Engine decision

**Use the isolated browser experiment to test the planetary model and rendering architecture. Unreal Engine is the strongest native alternative if this experiment cannot meet the visual and frame-time targets.** No engine choice by itself makes geology or weather physically accurate.

The browser supports immediate review of seeds, diagnostics and repeatable camera paths. This experiment uses WebGPU, keeps its own dependencies, and imports no Legion application code. This decision is provisional until a complete descent has been measured on the review device. A beautiful stationary globe does not establish performance or surface fidelity.

## Comparison

| Choice | What it supplies | What this generator must still supply |
|---|---|---|
| Custom WebGPU | Browser delivery; compute and rendering control; straightforward inspection of generated fields. | Planet surface hierarchy, camera-relative precision, atmosphere, cloud volume integration, weather, settlement geography, collision, level-of-detail transitions and memory budgets. |
| Unreal Engine | Large-world coordinate infrastructure, sky atmosphere, scalable volumetric clouds, mature native rendering and profiling tools. | The geological generator, weather evolution, spherical terrain hierarchy, settlement model, and an explicit strategy for streaming surface detail. Built-in clouds render a volume; they do not constitute a weather solver. |
| Godot | Open-source native engine; controllable rendering and extension surface; optional double-precision builds. | Substantial custom planet and cloud rendering. Double-precision support requires recompiling the editor and export templates, and some shader and particle paths retain precision limitations. |

Sources: [WebGPU specification](https://gpuweb.github.io/gpuweb/), [WGSL specification](https://gpuweb.github.io/gpuweb/wgsl/), [Unreal large-world coordinates](https://dev.epicgames.com/documentation/unreal-engine/large-world-coordinates-in-unreal-engine-5), [Unreal volumetric clouds](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-component-in-unreal-engine), [Godot large-world coordinates](https://docs.godotengine.org/en/stable/tutorials/physics/large_world_coordinates.html). Reviewed 2026-09-09.

## Precision contract

Keep physical positions in meters or kilometers with a declared planet radius. Maintain global positions in CPU double precision; subtract the camera or a nearby tile origin before converting to GPU floats. WGSL's concrete floating types are f32 and optional f16, so putting a whole solar system directly into shader float coordinates is not a reliable surface-scale design. Surface tiles must also use local coordinates: double-precision object placement does not repair enormous local vertex coordinates.

Separate surface clearance from altitude above sea level. The same seeded height field must determine the visible surface, water depth and camera collision. A camera flying down to a different patch or replacing the planet with a separate terrain scene does not satisfy continuous insertion.

## Performance contract

Measure a full orbit-to-surface-to-orbit path, including first visits to terrain. Record the GPU/device, browser, viewport, internal rendering resolution, quality controls, warm-up period, frame-time p50/p95/p99 and worst stall. The experimental target is p95 at or below 16.7 ms on the review device; it is a target until a capture establishes it.

Use a bounded terrain cache and prioritize visible tiles. Run geology on generation rather than every frame. Advance weather independently of rendering and allow a lower update frequency. Spend cloud samples where optical depth and screen coverage require them; lower-resolution volume integration and temporal reuse must be checked for ghosting during descent. These are engineering recommendations, not claims that every optimization already exists in the prototype.

## Native exit criteria

Move the rendering experiment to Unreal if measured cloud integration, atmospheric transitions, or surface detail cannot meet the agreed target after bounded profiling and correction. Preserve the seeded generator and its numeric tests as an engine-independent module. Use the same reference poses and failure criteria in either engine so a renderer switch cannot hide regressions.

Godot is a reasonable alternative when source control over the engine and a smaller native toolchain outweigh the extra rendering work. It is not currently the shortest route to the requested visual ceiling. This is an engineering inference from the documented capabilities, not a benchmark comparison.

## What the northstars establish

[Star Citizen's official Genesis presentation](https://www.youtube.com/watch?v=wYvPpQ25XGc) demonstrates the breadth of systems involved. [SpaceEngine](https://spaceengine.org/universe/landscapes) establishes seamless procedural traversal as a reference. [The Expanse's original VFX vendor](https://www.rsvfx.com/rsvfx-delivers-over-2000-cg-heavy-vfx-shots-over-epic-six-season-run-on-the-expanse-a-retrospective/) reports Maya assets rendered in Redshift: those images are a composition and fidelity reference, not a real-time cost target.

The physical and visual evidence contract is in [NORTHSTAR.md](NORTHSTAR.md). Neither attractive imagery nor a high frame rate alone substantiates tectonic or meteorological accuracy.

## Editor automation — verified 2026-09-09

Epic now supplies an official Experimental Unreal MCP plugin in UE 5.8. Its [release announcement](https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available) and [MCP documentation](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor) confirm Codex client configuration and extensible Python/C++ toolsets. Enable Unreal MCP and All Toolsets in an isolated project, start the server, then generate the Codex client configuration. No Unreal MCP is currently connected to this task; installation and toolchain compatibility have not been tested.

Recommended application: retain a portable C++ world compiler and use MCP for import, scene setup, parameter inspection and automated validation. Add focused tools to start generation, poll status, inspect physical fields and run fixed camera captures. Heavy generation should run in a worker or separate process because MCP tool invocations execute serially on the editor's game thread. These custom tools are proposed, not supplied planet-generation features. The MCP integration does not establish scientific correctness. Keep its unauthenticated endpoint local; version-pin the Experimental API.
