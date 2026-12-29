# Cloud compare

A test for one decision: should Legion's planet clouds use shapes baked from
[Cloud Lab](https://github.com/lovisdotio/cloud-lab), or the clouds Unreal ships with?

Both run in Unreal's own Volumetric Cloud system with the same sky, sun, ground, camera, and quality
settings. Only the cloud material changes, so the pictures and frame times compare the shapes alone.

```
git clone https://github.com/lovisdotio/cloud-lab /tmp/cloud-lab
node labs/cloud-compare/bake.mjs /tmp/cloud-lab /tmp/clouds     # about 8 seconds, no GPU
```

Then, in Legion's Unreal project:

```
PlanetCompiler.CloudCompare lab=/tmp/clouds/cumulonimbus.cloud alt=0.1 pitch=12
PlanetCompiler.CloudCompare own=/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst alt=0.1 pitch=12
```

Options are listed at the top of `PlanetCloudCompareSpike.cpp`. The shader is `engine/core/shaders/CloudShape.ush`.

## Result, 2026-12-29

The baked shapes look better in most close views and cost less in 11 of 12 views, with one tie. Neither side is
ready for orbit. Sean has not picked an approach yet.

GPU milliseconds for all cloud passes, 2880x1800, M3 Max, Unreal 5.8.4, median of 300 frames:

| View | Baked shapes | Unreal built-in |
|---|---:|---:|
| Storm tower, ground | 5.2 | 8.7 |
| Storm tower, beside | 8.5 | 8.4 |
| Storm tower, above | 5.0 | 9.6 |
| Storm tower, orbit | 7.2 | 15.3 |
| Low deck, ground | 19.2 | 26.8 |
| Low deck, inside | 17.9 | 21.9 |
| Low deck, above | 18.1 | 28.7 |
| Low deck, orbit | 32.5 | 48.3 |
| Thin ice cloud, ground | 9.4 | 17.7 |
| Thin ice cloud, beside | 8.3 | 23.3 |
| Thin ice cloud, above | 8.0 | 29.2 |
| Thin ice cloud, orbit | 14.9 | 33.3 |

In the storm and ice views Unreal's clouds cover much more sky, which explains part of their cost. The low deck is
the fairest comparison.

- **Baked shapes:** real storm silhouette, separate puffs, curved ice streaks. The inside of the deck is flat, grainy
  fog. The deck's mirrored tiles and the rows of ice clouds show from orbit.
- **Unreal built-in:** best inside the deck. Its storm reads as extruded walls and repeats from orbit.
- **Both:** grain on the storms, a bright band at eye level, and cloud shadows that streak or cut off from orbit.
- The cheap pre-check (`CloudShapeGate`) made the storm slower in the one view tested: 7.8 ms with it, 6.5 without.
- Stills only. Shimmer and flight were not tested.

Pictures: `docs/unreal` (both approaches) and `docs/web` (Cloud Lab's own renderer, same cameras). Exact commands,
cameras, and the storm's extra setup are in `docs/unreal/results.json`.

The bake repeats Cloud Lab's own shader on the CPU. Checked on 2026-12-29 against the volume the shader
builds: no cell differs by more than 1 of 255, for all three families at seed 18.

Shapes, noise, motion, and edge detail come from Cloud Lab by Lovis Odin, used under the MIT license
(`LICENSE-cloud-lab.txt`). Keep that notice with any copy.
