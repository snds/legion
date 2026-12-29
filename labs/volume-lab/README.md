# Volume Lab

One method for drawing any gas or dust object in Legion: work out the slow part once, save it as a small
3D grid, and draw that grid live from any angle. Built 2026-12-28. The Pillars of Creation are the first
object. Four others use the same baker, file, and shader.

| Object | What it proves |
|---|---|
| Pillars of Creation | A shape taken from a real model (NASA/STScI) |
| Planetary nebula | Gas lit from inside |
| Supernova remnant | Gas that glows by itself, with no star |
| Reflection nebula | Dust only, seen by starlight |
| Planet-forming disk | Something that is not a nebula: a dust disk with jets |

## Run it

From the repo root:

```
npm run volumes:bake      # about a minute; writes labs/volume-lab/public/volumes (not in git)
npm run volumes:dev       # opens on port 5185
npm run volumes:test
```

`npm run volumes:bake -- pillars --size 256` bakes one object at a finer grid.

## How it works

1. **Recipe** (`bake/recipes/`). A short file per object that answers one question: at this point, how much
   gas, how much dust, and does it glow on its own? It also lists the stars.
2. **Bake** (`bake/passes.mjs`). The same for every object. Each star's ultraviolet light is walked outward
   through the grid and spent on gas until it runs out. The place where it runs out glows. That is why the
   Pillars have bright rims: nobody painted them. Visible starlight is traced too, for dust.
3. **File** (`src/format.mjs`). A `.gvol` holds three emitters (hydrogen, oxygen, sulfur), dust, and a coarser
   grid of starlight. One byte per value. The emitters are not colors, so natural and Hubble-style color are a
   switch in the viewer, with no new bake. The file says what each of its channels means and which renderer draws
   it, so other kinds of volume fit the same format.
4. **Draw** (`src/runtime/`). One shader for every object. It jumps over empty space, takes longer steps when
   far away, and adds fine detail when close. The camera can go inside. Stars look up the dust in front of
   them, so gas dims and reddens them.

## Add an object

Write `bake/recipes/<name>.mjs`, add a line to `bake/recipes/index.mjs`, and bake. The renderer does not
change. For a shape from a mesh, run `bake/import-stl.mjs` first; see `shapes/`.

## Use it in a three.js scene

```ts
const gas = await GasVolume.load('volumes/pillars.gvol');
scene.add(gas.makeStars(stars));
pipeline.render(gas, background, foreground, camera, isMoving);
```

## Speed

Milliseconds per frame while the camera turns, 2880 x 1800, Apple M3 Max, 2026-12-28. 60 frames per second
allows 16.7 ms for the whole game, so treat these as the gas's share of it.

| Object | Medium (median) | Worst frame |
|---|---|---|
| Pillars | 7.4 | 10.2 |
| Pillars, camera inside the gas | 7.1 | 10.0 |
| Pillars, low / high quality | 4.1 / 11.0 | 4.7 / 13.6 |
| Planetary nebula | 8.9 | 9.6 |
| Supernova remnant | 7.7 | 8.8 |
| Reflection nebula | 11.1 | 12.3 |
| Planet-forming disk | 6.7 | 8.1 |
| Legion's current shells | 8.7 (first test) | 9.6 |

Only this one fast machine was measured. Stills of every object are in `docs/`.

## Limits

- **Known looks to fix.** The planetary nebula's knots still read as white tufts, the disk's center hole is
  lopsided at this grid size, and the largest stars look like flat discs.

- **Still gas.** Nothing drifts or evolves. That was the brief.
- **Not in the game yet.** The lab does not touch Legion's scene, its floating origin, or its LOD.
- **Two runtimes.** The web viewer here, and the Unreal importer in
  `engine/unreal/PlanetCompilerHost/Plugins/LegionVolumes`. Both read the same test files.
- **Simplified light.** Ultraviolet light travels in straight lines, and bounced light is an estimate.
- **Generated detail.** Only the Pillars' overall shape and depth order come from data. Their feet are extended
  downward and buried in a generated cloud bank, because the model's are closed and rounded.
- **Solid objects.** In the web viewer the gas does not test against scene depth, so a ship inside a cloud would
  draw in front of or behind all of it. In Unreal it does, and ships can be half hidden.

## Sources

- Pillars shape: NASA / STScI, Leah Hustak and Ralf Crawford,
  [3D model page](https://science.nasa.gov/3d-resources/pillars-of-creation/). Check STScI's terms before a
  commercial release.
- Depth order and the position of the star cluster: [ESO, MUSE study](https://eso.org/public/news/eso1518/).
- The idea of a baked volume with live filaments and per-star dimming came from studying Denys Bondartsov's
  nebula pages. No code or data from them is used here.

## In Unreal (2026-12-29)

The importer is `engine/unreal/PlanetCompilerHost/Plugins/LegionVolumes`. All five objects import in under a
second each, save, survive an editor restart, and draw.

![Unreal left, web viewer right](docs/unreal/importer/pillars-vs-web.jpg)
![The other four objects in Unreal](docs/unreal/importer/objects.jpg)
![A stand-in ship crossing the gas](docs/unreal/importer/pillars-ship.jpg)

Gas time is Unreal's translucency pass: M3 Max, 2880 x 1800, in the editor, ray tracing on, median of about 300
frames. Repeat runs differ by 2 to 3 ms. Half size is `r.SeparateTranslucencyScreenPercentage 50`, which
shrinks only the gas.

| View | Gas, full size | Gas, half size | Whole frame, half size |
|---|---|---|---|
| Pillars | 28.4 ms | 10.5 to 12.8 ms | 32 to 36 ms |
| Pillars with ship | 30.2 ms | 10.5 ms | 31.8 ms |
| Inside the Pillars | 60.9 ms | 14.7 ms | 37.1 ms |
| Planetary nebula | 35.5 ms | 18.0 ms | 41.1 ms |
| Supernova remnant | 59.1 ms | 15.5 ms | 37.7 ms |
| Reflection nebula | 53.6 ms | 22.5 ms | 45.3 ms |
| Planet-forming disk | 29.4 ms | 11.4 ms | 33.2 ms |

Half size loses fine detail and leaves a broken dark line, about one pixel high, on parts of a ship's edge:

![Ship's edge, full size and half size](docs/unreal/importer/ship-edge-100-vs-50.jpg)

Known faults:
- Inside the gas, fine stripes show in places (`docs/unreal/importer/inside.jpg`). The web viewer has them too.
- Dust dims what is behind it but does not redden it, because Unreal's blend takes one opacity value.
- The moving camera was checked in 30 stills, not in a live recording.
- Not tested: slower machines, a packaged build.

**Unreal's own Heterogeneous Volumes** can draw the same textures, and Unreal lights then light the gas. In an
earlier test with ray tracing off it took 12.8 ms, or 17.8 ms with the gas shading itself, against 29.9 ms for our
march at full size. It leaves out our fine detail and looks much softer
(`docs/unreal/6-heterogeneous-volume-dim-stars-and-lamp.jpg`). With ray tracing on, the editor froze
for about 20 minutes and was stopped.

**OpenVDB import** is compiled only for Windows and Linux in 5.8 (`SparseVolumeTexture.Build.cs`).
