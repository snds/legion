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
   switch in the viewer, with no new bake.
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
- **Web only so far.** The file is plain bytes and the recipes have no engine code, so Unreal can use the same
  bakes, but no Unreal importer exists.
- **Simplified light.** Ultraviolet light travels in straight lines, and bounced light is an estimate.
- **Generated detail.** Only the Pillars' overall shape and depth order come from data. Their feet are extended
  downward and buried in a generated cloud bank, because the model's are closed and rounded.
- **Solid objects.** The gas does not yet test against scene depth, so a ship or planet inside a cloud would
  draw in front of or behind all of it.

## Sources

- Pillars shape: NASA / STScI, Leah Hustak and Ralf Crawford,
  [3D model page](https://science.nasa.gov/3d-resources/pillars-of-creation/). Check STScI's terms before a
  commercial release.
- Depth order and the position of the star cluster: [ESO, MUSE study](https://eso.org/public/news/eso1518/).
- The idea of a baked volume with live filaments and per-star dimming came from studying Denys Bondartsov's
  nebula pages. No code or data from them is used here.

## Unreal test (2026-12-29)

The same `.gvol` files draw in Legion's Unreal 5.8 project on an M3 Max. The console command is
`PlanetCompiler.GasVolumeSpike <file.gvol>` (options are in the header of `PlanetGasVolumeSpike.cpp`).
It is a test, not the importer: it saves no asset, and the file format is still open.

![Unreal left, web viewer right](docs/unreal/1-pillars-unreal-left-web-right.jpg)
![A stand-in ship crossing the gas](docs/unreal/2-ship-and-lamps.jpg)

Gas time is Unreal's translucency pass, 2880 x 1800, median of 302 frames, in the editor. The whole
frame was 24.0 ms with no gas, so whole-frame numbers here say little about a finished game.

| View | Gas, full resolution |
|---|---|
| Pillars | 28.5 ms (11.5 ms at 50% screen percentage) |
| Planet-forming disk | 27.2 ms |
| Supernova remnant | 58.7 ms |
| Camera inside the Pillars | 60.4 ms |

The web viewer's 7.4 ms draws the gas at half width and half height while moving, so compare it with 11.5, not 28.5.

**Unreal's own Heterogeneous Volumes** (option `hv`) can draw the same textures, and Unreal lights then light
the gas. It took 12.8 ms, or 17.8 ms with the gas shading itself, against 29.9 ms for our march in the same
setup. It leaves out our fine detail and looks much softer. With the project's ray tracing on, the editor
froze for about 20 minutes and was stopped; these runs had ray tracing off.

**OpenVDB import** is compiled only for Windows and Linux in 5.8 (`SparseVolumeTexture.Build.cs`).

Known faults:
- Inside the gas, a faint straight line crosses the picture (`docs/unreal/3-inside-the-gas.jpg`). Cause not found yet.
- Every object compiles its own shader, which can take over a minute. The importer should use material parameters.
- Dust dims what is behind it but does not redden it, because Unreal's blend takes one opacity value.
- Not tested: a moving camera, slower machines, a packaged build.

What the importer's format should allow, before it is fixed: name what each channel means in the header, and
make the light grid optional. Planet clouds need density and distance to the cloud's edge, and no baked
starlight, because their sun moves.
