---
type: plan
description: Legion World Engine — time-stepped tectonic planet generator; Unreal is the main engine; why TropoPlate is not ported
created: 2026-12-12
status: proposed
---

# Legion World Engine — plan pointer

_Claude · Claude Code cloud session (Legion project thread) · 2026-12-12_

Full plan (Claude Doc, with roadmap diagram): https://claude.ai/artifact/PHEYNvuiVFfPGmFmyn5iFX

## Engine decision (Sean, 2026-12-11, decision card)
- **Unreal is Legion's main engine.** The web is reached through Unreal's Pixel Streaming: the game runs on a cloud GPU and streams to the browser, which costs one GPU per concurrent viewer.
- The World Engine is built in PlanetCompiler's portable C++20 core (`~/Projects/PlanetCompiler`, Unreal 5.8.2 host). That repo has no remote yet, so it is at risk of data loss.
- Legion's TypeScript code was about 43k lines at the decision: about 30k rendering, which Unreal's built-in features largely replace, and about 7k gameplay (ECS, AI, pathfinding, UI, saves), which gets rewritten.

## TropoPlate decision
- Sean asked to use REA (`rea-agents`) to build a macOS version of TropoPlate (v0.1.2 alpha, Linux) and extend it for Legion.
- TropoPlate is a closed-source Unity IL2CPP app. Its EULA section 2 forbids decompiling, extracting or converting its code and data, redistributing it, and building a competing product. There is no exception for learning, so the port was declined. Do not decompile it or reuse its code, data, or assets.
- Sean's own TropoPlate worlds, screenshots, and exports are his (EULA section 4) and may serve as art reference.
- Mac routes: ask the author for a macOS build, or run it on a PC Sean owns. A Linux VM on Apple Silicon won't work, because the app needs x86_64 and Vulkan.

## Plan in brief
The generator is original and built from published methods (Cortial et al., "Procedural Tectonic Planets", Eurographics 2019). It seeds from the planet's physical record, runs a tectonic history on a ~40k-cell sphere, then circulation climate, then erosion over time, and bakes the result into planet masters.

Storage and streaming:
- A stored master per planet, at about 10 km per pixel and about 10 MB.
- A shared library of landform patches.
- Close-up detail tiles generated on the GPU from the master.
- The look set at render time: chlorophyll colour, air colour from the gas mix, and scattered plants, trees and cities.
- System prefetch hides the bake inside interstellar travel time.

| Phase | Scope | Gate |
|---|---|---|
| W0 | Tectonic history spike, debug globes | Earth-like seed reads as real continents |
| W1 | Primary generator for rocky, ocean and desert worlds | `vqa prove` against Earth reference plates |
| W2 | Circulation climate, cross-face and glacial erosion | Rain shadows and drainage visible from orbit |
| W3 | Craters, new `metallic` type, Mars-like stagnation, lava resurfacing | Mercury, Mars and Io references |
| W4 | Icy-shell type, circulation-driven giant bands and storms | Europa and Jupiter references |

## Open decisions
- Add `metallic` and an icy-surface type; rename the giant `ice` type to `ice-giant`.
- Bake time budget.
- Whether to contact TropoPlate's author about a macOS build.
- How to port Legion to Unreal: in what order, and what happens to the Pages demo meanwhile.
