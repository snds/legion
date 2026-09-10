# Planet Lab

An independent, additive experiment in generating and traversing an Earth-scale planet. Its application, dependencies, local Git repository and launch ports are contained in this directory. It imports no Legion code and changes no Legion configuration.

**This is a working research prototype, not a solved physically accurate planet generator.** It implements the requested systems together, exposes the generated fields, and records where it fails the reference standard. In particular, its continents have no evolved geologic history, its weather is a reduced moisture model, and its surface lacks erosion and local assets.

## Open

Double-click `start.command` on macOS, or run:

```sh
cd planet-lab
npm ci
npm run dev
```

Open <http://127.0.0.1:5187>. A current browser with working WebGPU is required. Verification used headed Chromium on an Apple M3 Max; other browsers and GPUs are not certified. The app shows a useful error when WebGPU is unavailable. It uses no API keys or remote runtime assets.

Choose **Enter atmosphere** for a continuous 25-second descent. Drag to orbit or look, scroll to change altitude, and use W/A/S/D plus E/Q to move; Shift increases speed. Keys 1–5 select the five reference poses, H hides the interface, and ? shows help. Surface means 8 metres above the generated terrain; the main altitude readout is measured above sea level.

Change the seed to generate another world. Natural, Tectonics, Ocean depth and Climate inspect the same fields. Inhabited world controls settlement emission. Cloud visibility, sea level, sun angle and weather rate are live controls. Export saves the seed, parameters, plate metadata and measurements as JSON, not a full terrain asset package.

## What runs

| System | Implemented | Important boundary |
|---|---|---|
| Geology | Seeded spherical plates; Euler velocities; convergence, divergence and shear; uplift, trenches, arcs, ridges, shelves and cooling-depth proxy | Continental shape starts from independent noise. No plate-history integration, crust mass balance, erosion or drainage |
| Water | Sea level intersects the same height field; depth visualization; shallow-water absorption | Opaque ocean surface. No underwater insertion, waves, rivers or water cycle conservation |
| Weather | Fixed-step spherical moisture advection, ocean evaporation, terrain uplift, condensation and precipitation proxy | Prescribed winds, synthetic initial fronts/cyclones. No momentum/pressure solver or validated climate |
| Clouds | Ray integration through a spherical 3D density volume, extinction, approximate sun shadow and foreground atmospheric attenuation | Limited sample counts; no full multiple scattering or temporal reconstruction. Cloud morphology still fails the reference bar |
| Lightning | Brief localized emission evaluated inside convective cloud samples | Qualitative effect, without electrification physics; the current diagnostic shows a coarse cell-shaped glow and fails the lightning reference bar |
| Night lights | Habitable coastal/lowland metropolitan clusters, smaller settlements, clipped connections, day and water masks, cloud occlusion | Coarse atlas cannot resolve streets or buildings; no economic or transport simulation |
| Scale | 6,371 km radius, CPU double coordinates, camera-relative height math, one continuous scene from orbit to an 8 m clearance | Single height field cannot make caves/overhangs. Grazing terrain traversal is approximate; no streamed surface hierarchy |

The browser creates a 2048 × 1024 geological atlas in a worker. The two geology/population buffers occupy 40 MiB and have about 19.5 km spacing at the equator. Terrain relief and material detail below that are deterministic procedural additions, not geological reconstruction. The weather field is 256 × 128; the repeatable density noise volume is 64³. Memory figures exclude browser, transient generation arrays and render targets.

## Evidence and reproducibility

`evidence/revision-2/` is the current capture packet; `evidence/final/` preserves the preceding review. Each contains native 1920 × 1080 stills, an actual uninterrupted canvas recording of descent, browser checks, and timing reports. The numbered descent stills are sample indices, not exact timestamps; screenshot overhead makes their poses differ between runs. Images and video remain local and are ignored by Git; reports and scripts are retained. `docs/VISUAL-REVIEW.md` is the adversarial verdict, including failures. `docs/NORTHSTAR.md` identifies original high-resolution reference sources and which images were actually inspected.

```sh
npm test
npm run build
npx vgpu check src/planet.wgsl --require-validation
npm exec vite preview -- --host 127.0.0.1 --port 5188 --strictPort
# In another terminal, with the preview running:
PLANET_EVIDENCE_RUN=my-review node scripts/verify-browser.mjs
PLANET_EVIDENCE_RUN=my-review node scripts/benchmark.mjs
node scripts/check-lightning.mjs
```

The numeric suite has nine passing tests: analytical plate motion signs, deterministic fields, physical range and habitation invariants, seam sampling, camera clearance/basis, repeat noise and evolving bounded weather. These are implementation checks, not scientific validation. Seven integration checks passed, including seed regeneration, night-light removal, sampled descent clearance and mobile layout. Native shader validation returned no diagnostics. The automated browser scripts require the Playwright Chromium runtime (`npx playwright install chromium` if missing). Headless Chromium lost its WebGPU device on this machine; the scripts deliberately use a visible browser.

Performance must be read with internal resolution and quality. Balanced renders at 85% of viewport dimensions with 24 cloud samples; Performance uses 62% and 16 samples; High uses 100% and 40 samples. Pixel ratio is capped at 1.5. There is no automatic resolution adjustment or claimed universal 60 fps guarantee. See `docs/BUDGET.md` and the raw timing reports for measured results and limits.

## Where this leads

The evidence favors keeping the generator and numerical contracts independent of the renderer. Unreal is the recommended native production candidate for the requested visual ceiling, based on its documented large-world, atmosphere and volumetric-cloud infrastructure; no native port or engine-to-engine benchmark is included here. The geology and weather still require custom solvers in either engine.

Read `docs/ENGINE-DECISION.md` for the engine comparison, `docs/PRODUCTION-PATH.md` for the causal model and terrain-streaming path, and `docs/GEOLOGY.md` for exactly which physical relationships this prototype uses. The next work should address those measured and visible failures rather than adding more cosmetic planet presets.
