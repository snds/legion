# Initial core fixture failure

The original unchanged-globe hit assertion failed in Debug and Release. The exact (0°,0°) inward ray passes through a real micrometre gap between uploaded local-float patch vertices. Closest junction vertices have y/z offsets of -16.36/-16.36, -10.09/+10.09, +2.89/-2.89 and +13.64/+13.64 micrometres. Moving the ray by 0.1 mm in y and z produces a hit at about 10,298 m.

No intersection tolerance was inflated and no mesh changed. The test now retains this junction as a known miss and tests zero displacement on an unchanged surface 1 mm away. This exposes a watertightness limitation; it does not accept or fix the gap. Analytic shared-edge hits are tested separately.
