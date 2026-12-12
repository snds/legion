# Uploaded seam checkpoint

The native shared-border experiment passes its numerical checks. Read [findings](proofboard.html), [machine findings](findings.json), and the [contract](../../../docs/INTENT-PHASE6-SEAMS.md). Earlier transition measurements remain unchanged in `../transitions/`.

- `flight/`: five 20-second routes, 411 transition samples, exact native shared-position audits.
- `reuse/identity.json`: 384 actual components retained unchanged, zero uploads/retirements.
- `discrete/`: seven original PNGs and 53 passing lifecycle checks.
- `checks/`: executed core/native build logs and evidence corruption checks.

Largest near-camera upload rounding error in eight core fixtures: 3.24 mm; global: 0.113 m. This is not terrain approximation error. Cadence is render-thread callbacks, not GPU presentation. Geometric seams, GPU raster continuity, smooth detail transitions and collision are distinct questions. Only exact shared upload coordinates and the documented sparse rays are established here.

Original edge, corner and crater-low captures were inspected by the implementer. Faceting and band aliasing remain; no independent or continuous visual acceptance. Historical side-tab accent is absent in the current proofboard template; nothing was suppressed.
