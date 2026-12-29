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

The bake repeats Cloud Lab's own shader on the CPU. Checked on 2026-12-29 against the volume the shader
builds: no cell differs by more than 1 of 255, for all three families at seed 18.

Shapes, noise, motion, and edge detail come from Cloud Lab by Lovis Odin, used under the MIT license
(`LICENSE-cloud-lab.txt`). Keep that notice with any copy.
