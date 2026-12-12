# Procedural Universe — parallel workstreams & session prompts

Authored 2026-07-11. Turns the procedural-universe plans into **independent, simultaneous
workstreams** with paste-ready session prompts. Plans referenced live in the Legion repo `docs/` (and
mirrored in this workspace folder): `procedural-worlds-plan.md`, `stellar-phenomena-plan.md`,
`procedural-star-research.md`, `procedural-planet-research.md`, `black-hole-simulation-research.md`,
`nebula-simulation-research.md`.

## Why these four split cleanly
Each core workstream is a **new, self-contained module directory** — zero source-file overlap. The
only shared file is `src/main.ts` (the loop / tier wiring), and each stream touches it once, in a
distinct region, as its final integration commit → trivial rebase.

| # | Workstream | New dir | Tier | Depends on |
|---|---|---|---|---|
| WS-1 | Procedural **star** | `src/render/star/` | system | generated star record (see Step 0) |
| WS-2 | Procedural **planet** globe + atmosphere | `src/render/planet/` | system | generated planet record (see Step 0) |
| WS-3 | **Black hole** (correct GR) | `src/render/blackhole/` | galaxy set-piece | none (standalone) |
| WS-4 | **Nebula** rendering primitive | `src/render/nebula/` | galaxy | none (standalone) |
| WS-5 *(optional)* | Galaxy **spiral-arm + emission** polish | *edits existing* `catalog-systems.ts` / `galaxy-sim.ts` | galaxy | none, but touches core galaxy files |

WS-3 and WS-4 are fully standalone — start them anytime. WS-1/WS-2 read the generated system record;
do **Step 0** first so they don't both edit the same record type.

## Step 0 — 15-minute shared prep (merge to `main` before branching WS-1/WS-2)
One tiny data commit so the two system-tier streams never touch the same file:
- Audit the generated/curated system record (`src/data/curated-systems.ts`, the generative model, and
  `resolveSystem`) for the physical fields the renderers need. Add any missing:
  - **Star:** `spectralType`, `massSolar`, `ageGyr` (→ derive `tempK`, `radiusSolar`, `luminositySolar`
    via L∝M³·⁵ if not stored), `activity` (0–1 from type/age/rotation).
  - **Planet:** `type` (rocky/gas/ice/ocean/lava/desert), `massEarth`, `radiusEarth`, `insolation`,
    `hasRings`, `isGasGiant`, plus a stable per-body `seed`.
- Pure data + types, no rendering. One PR, merged to `main`. WS-1 and WS-2 then branch from it.

## Segmentation: git worktrees (run all sessions at once)
Use **`git worktree`** — one isolated working copy per stream from the same clone, each on its own
branch. Four Claude sessions can then run simultaneously without touching each other's files.

```bash
cd ~/Projects/Legion
git checkout main && git pull
# after Step 0 is merged:
git worktree add ../legion-star      -b feat/worlds-star
git worktree add ../legion-planet    -b feat/worlds-planet
git worktree add ../legion-blackhole -b feat/phenomena-blackhole
git worktree add ../legion-nebula    -b feat/phenomena-nebula
```
Open each session with its worktree as the working directory. Each opens its **own PR**, rebased on
`main`, merged independently (owner-merged, per the project flow). When done:
`git worktree remove ../legion-star` etc.

**Discipline that keeps them non-overlapping:**
- Confine each stream to its **new `src/render/<x>/` dir + its own tests**. Touch `main.ts` only for
  the single integration hook, as the **last commit**, in a clearly delimited region.
- **Dev-server ports:** each worktree that previews simultaneously needs a distinct port
  (`npm run dev -- --port 5173/5174/5175/5176`) so previews don't collide.
- **Merge order:** land whichever is ready; rebase the others on `main` before merging. main.ts hunks
  are adjacent-line adds → trivial conflicts at worst.
- **WS-5** edits core galaxy files — run it alone or sequence it against any other galaxy work; it does
  not share files with WS-1..4 but will conflict with a second galaxy-touching stream.

## Shared constraints (put in every prompt)
- **Determinism:** everything regenerates identically from its seed (`(sector, index)` / per-body seed).
- **Frame discipline:** ride the float64 store + per-frame floating origin (`Broker`); no absolute-WU
  positions baked into buffers.
- **LOD is mandatory:** hard size+brightness falloff on pull-back (the lesson from the catalogue-ball
  and sector-grid fixes) — never a fixed-size body that piles up at distance.
- **Verify in the browser** via the preview tools; **typecheck + vitest green** before the PR.
- **Follow the workspace load protocol** and the Legion PR flow (branch → PR → owner rebase-merge; do
  NOT self-merge).

---

# The prompts (paste each verbatim into a new session, run from its worktree)

Each is self-contained. Every session auto-loads the workspace + Legion context; still, read the named
docs first. All follow the Legion flow: branch → verify in browser → tsc + vitest green → PR, **never
self-merge**.

## Step 0 — Data prep (do FIRST; merge to main before WS-1/WS-2 branch)
```
Legion — Step 0 of the procedural-worlds effort. Extend the generated body records with the physical
fields the star and planet renderers will read, so the two rendering workstreams never edit the same
data file. This is a PURE DATA change — no rendering. Branch feat/worlds-data-prep from main.

Read first: docs/procedural-worlds-plan.md (Step 0 + Decision 5), docs/procedural-star-research.md
sections 2 and 5, docs/procedural-planet-research.md sections 1 and 8.

1. Audit where a system's star and planets are defined/resolved: src/data/curated-systems.ts, the
   deterministic generative system model, resolveSystem(), and src/render/system-loader.ts. List what
   physical fields already exist vs. are missing. Keep REAL catalog/curated data authoritative — only
   fill generated bodies.
2. STAR record — ensure these exist (add + derive deterministically from the system seed): spectralType
   (O/B/A/F/G/K/M), massSolar, ageGyr, and derived tempK, radiusSolar, luminositySolar (L ≈ M^3.5;
   R from the §2 class table or M^0.8; T from L = 4πR²σT⁴ — keep color/size/brightness consistent),
   activity ∈ [0,1] from type+age. Where a real star already has BV/absMag, derive tempK from that
   instead of overwriting.
3. PLANET record — ensure: type (rocky/gas/ice/ocean/lava/desert), massEarth, radiusEarth, insolation,
   isGasGiant, hasRings, and a stable per-body seed. Derive type from existing mass/radius/insolation
   where present; generate deterministically otherwise.
4. Add vitest cases asserting the fields exist and are deterministic (same seed → identical values) for
   a generated system, and that real catalog stars keep their real type/color.

Do NOT change any rendering. tsc + vitest green. Open a PR (do not self-merge). This must land on main
before feat/worlds-star and feat/worlds-planet are branched.
```

## WS-1 — Procedural Star  (worktree ../legion-star, branch feat/worlds-star)
```
Legion — implement the procedural STAR, procedural-worlds-plan.md phases S1–S2. Requires Step 0
(feat/worlds-data-prep) merged to main; branch feat/worlds-star from main. Work ONLY in a new
src/render/star/ module + its tests, plus ONE integration hook in main.ts added as your final commit.
Do not touch other render modules.

Read first: docs/procedural-star-research.md and docs/procedural-worlds-plan.md (S1/S2).

Goal: render the active system's star from its physical record (Step 0 fields) at system-zoom, correct
for its type — replacing/augmenting the current system-tier star mesh (see src/render/system-loader.ts
and the local tier `layers.local`, which is scaled by SYSTEM_TIER_SCALE).

S1:
- One uniform-driven ShaderMaterial on a sphere. Base color from T_eff via three's
  ColorUtils.setKelvin(color, tempK) — do NOT hand-bake a color LUT. Read tempK/radiusSolar/
  luminositySolar from the star record. Do not over-saturate (G looks white, M orange, no green stars).
- Surface: animated fBm + domain-warp plasma flow; limb-darkening Fresnel; granulation amplitude gated
  by type (≈0 for O/B smooth photospheres, high for M); starspots scaled by `activity`.
- HDR + UnrealBloomPass with bloom intensity ∝ luminosity. Correct distance LOD: the star shrinks AND
  dims to a clean point-of-light on pull-back — no fixed-size pile-up (the catalogue-ball lesson).
S2:
- Activity-gated flares/prominences: polar-coordinate sine flares + billboarded limb eruptions,
  frequent on young M-dwarfs, rare on quiet dwarfs and O/B.

Uniforms to expose: uTempK, uRadius, uLuminosity, uGranulationAmp, uSpotCoverage, uActivity, uRotation,
uDifferential, uTime. Ride the system-tier scale + floating origin (Broker). Deterministic from the
star seed. Verify in the browser at system zoom across several star types (drive a few systems); tsc +
vitest green; open a PR (do not self-merge).
```

## WS-2 — Procedural Planet Globe + Atmosphere  (worktree ../legion-planet, branch feat/worlds-planet)
```
Legion — implement procedural PLANET globes, procedural-worlds-plan.md phases P1–P2. Requires Step 0
merged to main; branch feat/worlds-planet from main. Work ONLY in a new src/render/planet/ module +
tests, plus ONE main.ts hook as your final commit. Do not touch other render modules or the star work.

Read first: docs/procedural-planet-research.md and docs/procedural-worlds-plan.md (P1/P2, Decision 5).

Goal: render a generated system's planets as globes at system-zoom, deterministic from each planet's
seed/record (Step 0 fields), in the system tier (`layers.local`, SYSTEM_TIER_SCALE).

P1:
- Cube-sphere quadtree terrain: fBm + ridged multifractal + domain warp displacement; color ramp by
  altitude × latitude × moisture; Sebastian-Lague-style screen-space water post-process. Reference the
  Lague / fqhd WebGL2 stack. Planet-type presets (rocky/gas/ice/ocean/lava/desert) as parameter sets
  over ONE material, chosen by planet.type.
- Distant fallback: an analytic ray-sphere fragment shader (single draw) for far planets; LOD hand-off
  dot → globe with size+brightness falloff (no fixed-size pile-up).
P2:
- Rayleigh/Mie atmosphere shell (wwwtyro/glsl-atmosphere or a Lague port); day/night terminator from
  the sun-direction dot; night-side emissive city-lights where NdotL < 0.
Gas giants & rings (Decision 5 — keep them potentially-interactable later, NOT just visuals):
- If isGasGiant: render vertical cloud-BAND structure with definable altitude layers (not an opaque
  sphere). If hasRings: a structured, samplable ring system (radius/density bands), not a flat sprite.

Ride the system-tier scale + floating origin. Deterministic. Verify in browser at system zoom across a
few planet types + a gas giant with rings; tsc + vitest green; PR (do not self-merge). Do NOT attempt
surface/descent — that is a later tier.
```

## WS-3 — Black Hole, correct GR  (worktree ../legion-blackhole, branch feat/phenomena-blackhole)
```
Legion — implement a physically-correct BLACK HOLE set-piece, stellar-phenomena-plan.md P6 (correct-GR
variant). No dependency on Step 0 — start anytime; branch feat/phenomena-blackhole from main. Work ONLY
in a new src/render/blackhole/ module + tests + a standalone test scene, plus ONE main.ts hook as your
final commit.

Read first: docs/black-hole-simulation-research.md — implement the MATH from it. This must be a real
geodesic renderer, NOT a screen-space distortion fake.

Build (Schwarzschild first):
- Per-pixel null-geodesic ray tracing: integrate the Binet equation d²u/dφ² = −u + (3/2)·r_s·u²
  (u = 1/r) with Leapfrog / Velocity-Verlet + adaptive Δφ. March only inside a bounding sphere
  (~20–30 r_s); outside it, spacetime is flat → sample the star cubemap. Cap ~100–300 steps + early-out
  on capture (u→horizon) or escape (u→0). Port oseiskar/black-hole (MIT) — its physics page is the
  spec. You get for free: real horizon at 2GM/c², photon ring at 3√3 M, gravitational lensing of the
  background and of the disk's far side.
- Thin accretion disk from r_ISCO = 6M: Novikov–Thorne T(r) → a precomputed Planck T→RGB ramp texture.
  Fold gravitational redshift + relativistic Doppler into one factor g per disk hit: color shifted by
  g, intensity × g³ (beaming → bright approaching side).
- Render to a half-res target + composite. Distance LOD → clean point of light.

Do NOT copy MisterPrada/singularity (no license) or the Bruno Simon / Scenes3D screen-space fakes; you
may reference Bruno's multi-pass architecture only. In the PR, note the WebGPU/TSL hybrid path (port the
geodesic into a wgslFn/TSL node) as a follow-up. Deterministic placement; ride the galactic tier +
floating origin (Broker.getResidual). Verify in browser (the standalone scene + one placed instance);
tsc + vitest green; PR (do not self-merge).
```

## WS-4 — Nebula rendering primitive  (worktree ../legion-nebula, branch feat/phenomena-nebula)
```
Legion — implement the NEBULA rendering primitive, stellar-phenomena-plan.md P1. No dependency on Step
0 — start anytime; branch feat/phenomena-nebula from main. Work ONLY in a new src/render/nebula/ module
+ tests, plus ONE main.ts hook as your final commit.

Read first: docs/nebula-simulation-research.md (Salvatore Orlando's nested-shell method §1 + the §7
domain-warp/emission recipe).

Build a reusable primitive + one hand-placed test nebula in the galaxy tier:
- Nested iso-density SHELL meshes at graduated opacities (Orlando's technique) as the volume
  approximation — NOT full raymarching for the general case.
- Emission-color ramp in the shell fragment shader, physically motivated: [OIII] teal at the hot/dense
  core → H-alpha red across the broader ionized gas → dust as an absorption term. Kill banding + get
  filaments via domain warp (uv += vec2(fbm(p*3), fbm(p*3+5))*0.2) before sampling the density field;
  layered core glow via escalating pow(density, {2,5}) (the ecency recipe).
- One hand-authored test nebula placed at a real galPos, riding the galactic tier + floating origin
  (Broker.getResidual, like the physGalaxy disc), with zoom LOD (size+brightness falloff on pull-back —
  gate its presence by getGalaxyCrossfade(camDist) so it only shows near galaxy scale).
- Keep it a REUSABLE primitive: typed params (size, color mix, density seed, shell count). Later phases
  feed it the Edenhofer 3D dust map / WISE HII catalog — design the interface for that.

Deterministic. Verify in browser at galaxy tier; tsc + vitest green; PR (do not self-merge).
```

## WS-5 — Galaxy spiral-arm + emission polish (optional)  (branch feat/galaxy-arm-polish)
```
Legion — polish the EXISTING galaxy layer, nebula-simulation-research.md §7. This EDITS core galaxy
files (not a new module), so run it ALONE — do not run any other galaxy-touching stream in parallel.
Branch feat/galaxy-arm-polish from main.

Read first: docs/nebula-simulation-research.md §7.

1. Give the galactic-frame catalog particle layer (the galacticPoints representation in
   src/render/catalog-systems.ts) real logarithmic spiral-arm structure — deterministic per starId:
   r = pow(rand01(), 1.5) · rMax (core-density bias); θ = baseAngle + (i % arms)·(2π/arms) +
   (r/rMax)·W·π (W ≈ 3, arms 2–4); y thins outward: (rand−0.5)·r·0.2·(1 − r/rMax·0.6); small per-
   particle angular jitter for arm fuzz. Keep it consistent with the real galPos frame — this is an
   AESTHETIC redistribution of the survey/highlight particles, so guard it behind a flag if it would
   move real catalogued positions.
2. Add domain-warp + power-curve emission to the gas-shell fragment shader in
   src/render/galaxy-sim.ts to break banding and add filaments (same recipe as WS-4).

Verify in browser at arm/galaxy tier; tsc + vitest green; PR (do not self-merge).
```
