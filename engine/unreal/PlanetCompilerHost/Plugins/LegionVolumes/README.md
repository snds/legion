# Legion Volumes

Imports baked volumes into Unreal and draws them. The files come from `labs/volume-lab`
(`npm run volumes:bake`), and the format is described at the top of `labs/volume-lab/src/format.mjs`.

## Use it
1. Drag a `.gvol` file into the Content Browser. You get one asset that holds its textures and its material.
2. Drag that asset into a level. The actor has size, palette, brightness, and dust thickness.
3. After baking again, right-click the asset and choose Reimport.

`LegionVolumes.Preview <asset path> ship` in the console shows an asset without saving anything, with a
stand-in ship crossing it. All options are listed at the top of `LegionVolumePreview.cpp`.

The first import makes one shared material. Its shader compiles the first time a volume is drawn, which took
about 4 seconds on an M3 Max. Later imports reuse it.

**Speed:** `r.SeparateTranslucencyScreenPercentage 50` draws only the gas at half size and cuts its cost by about
half to three quarters. Numbers and pictures are in `labs/volume-lab/README.md`.

## Add something new
The importer has two slots. They meet at one plain description of a volume: named grids, whose channels
say what they mean.

| You have | Add | Example |
|---|---|---|
| A new way to draw, such as a technique from the browser | A **look** (`ILegionVolumeLook`), and let its baker write `.gvol` with its own `renderer` name | `BakedGasLook.cpp` |
| A new file type | A **reader** (`ILegionVolumeReader`) | `GvolReader.cpp` |

Register either from any editor module's startup:

```cpp
LegionVolumes::RegisterLook(MakeShared<FMyLook>());
```

A file whose renderer has no look still imports. Its textures are there for any other material, and the
import log says which look is missing. Planet clouds work this way today, on purpose: how they are drawn is
still being chosen.

**Limits**
- A look draws inside a box. Something that is not a box, such as Unreal's planet-wide cloud layer, can use
  the imported textures but needs its own actor.
- Volumes of a few hundred cells a side are fine. Nothing here streams, so much larger ones would need more work.
- Grids are stored at full size only. Smaller copies for far views are not made yet, and planet clouds will want them.

## Check it
`npm run volumes:test` checks the web side. In Unreal, run the automation tests named `LegionVolumes`. Both
read the same small files in `Tests/`, so the two readers cannot drift apart unnoticed.
