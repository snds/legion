---
title: Anchored regional catchment laboratory
status: implemented-laboratory
created: 2026-09-10
schema: planet.catchment.v1
model: conditioned-drainage.v1
---

# Anchored regional catchment laboratory

The portable core now compiles four conditioned regional experiments: mountain-coast, closed-basin, lake-spill and plane. They connect a physical triangular surface, deterministic drainage, explicit lake water and conservative solid transfers. They are not calibrated landscapes, a global drainage solution, a groundwater model or a terrain-streaming/collision system. The native patch is an inspection placement; its connection to a parent planet is a recorded coordinate and provenance mapping, not completed orbit-to-ground traversal.

## Reproduce a region

```sh
planet-core compile-catchment --case mountain-coast --resolution 32 --steps 20 --dt-years 250
```

The default parent is the complete mixed global recipe, seed 1847, subdivision 1, 20 steps of 1 Myr; the selected epoch is index 20. An explicit source cell is accepted, or `auto` selects greatest continental fraction with lowest-ID tie breaking. Both routes serialize the same resolved integer and produce the same regional identity. CLI parent options reconstruct the full global history, not a prefix with a different recipe ID. The public `compile_catchment(GlobalHistory const&, CatchmentRecipe const&)` accepts an existing library history and never mutates it.

The global recipe, selected epoch, source cell/plate/dominant material identity, thickness and age are retained. Initialization limits the regional bedrock inventory to the smaller of the authored depth and inherited column thickness. Initial relief is prescribed independently: there is no hidden isostatic thickness-to-height formula. API callers supply library data, not an arbitrary JSON import; validation checks the selected parent identity, epoch, finite source properties and references. Continental fraction admits 1e-12 summation tolerance while preserving the exact inherited number; it is not clamped. Independent verification recompiles the parent to check its actual numerical contents.

The complete regional recipe includes all public coefficients, parent identity/content and resolved source fields. `fnv1a64` is a reproducibility checksum, not cryptographic authentication. JSON uses the classic locale and 17 significant digits. Same-build replay is deterministic; cross-platform bitwise identity is not asserted.

## Surface, areas and coordinates

For N quads per side, nodes are row-major on a square of width W, with normalized coordinates `u=i/N`, `v=j/N` and local `x=W(u-1/2)`, `y=W(v-1/2)`. Each quad exports `[a,b,d]` then `[a,d,c]`, counterclockwise in XY. Hydrologic neighbors are exactly these triangle edges, including only that chosen diagonal.

A node's fixed control area is one third of each incident **horizontal** triangle area. Therefore `sum(A_i*z_i)` equals the integral of the rendered piecewise-linear height over the planar footprint. Sloping triangle areas never replace those weights. Bedrock volume is `sum(A_i*(bedrock_z_i-base_z_i))`. Sediment has zero porosity and `ground_z_i=bedrock_z_i+sediment_solid_i/A_i`.

The frame origin is R times the selected global cell direction. Up is that unit direction; east is the normalized cross product of global Z with up, except within the declared near-pole branch (`abs(up.z)>=0.99`), where global X is the reference. North is up cross east. Planet coordinates are the affine sum of origin, east*x, north*y and up*z. Height zero is the local tangent plane, not radial sea level. The planar/radial offset bound uses the minimum bedrock-base elevation, so negative coastal ground and all subsequent allowed terrain are covered. Requests whose base reaches the planet centre fail.

`query_catchment_surface` finds the lowest exported triangle ID containing a query, with normalized barycentric tolerance 1e-10. It first rejects nonfinite coordinates and coordinates strictly beyond the domain. Height and normal come from that exact triangle; no bilinear substitute is used. Native rendering/query validation consumes the same vertex ordering and interpolation contract.

## Explicit initial fixtures

Let `r2=(u-lake_center_u)^2+(v-lake_center_v)^2`. Defaults use centre `(0.5,0.5)` and mask radius fraction 0.20. Every initial ground height below is reduced by the initial sediment thickness to obtain bedrock height; sediment volume is that thickness times control area. The base is bedrock minus `min(bedrock_inventory_m,parent_thickness_m)`.

| Fixture | Initial ground | Rain / detachment scale (m/year) |
|---|---|---|
| mountain-coast | `-20 + 1000*(1-u) + 6000*(v-0.5)^2*(1-u)` | 0.8 / 0.15 |
| plane | `plane_slope*W*(1-u)`, slope 0.02 | 0.8 / 0 |
| closed-basin | `lake_floor + relief*r2`, floor 0, relief 1000 | 0.0001 / 0 |
| lake-spill | mountain-coast outside the mask; `100+50*r2/0.20^2` inside | 0.01 / 0.001 |

These rainfall and erosion values are authored mechanism fixtures, not fitted climates or erosion rates. The closed case uses low positive rainfall so its default 5000-year run remains within the represented reservoir; the spill case fills within its default run. Case presets are resolved before user overrides. All unused coefficients are still included in identity, so changing an input never disappears from the recipe.

Mountain-coast starts with 1 m of sediment; the other cases start with none. Bedrock inventory defaults to 1000 m. The right edge is the explicit ocean port for all but closed-basin; the other exterior edges are closed to external exchange but may receive specified inlet ports. Ocean receiving ground starts below zero for the mountain/lake fixtures. A fixed coastal receiving footprint retains at most 75% of incoming solids and never rises above sea level: remaining incoming volume is explicitly exported. Plane retention is zero. This is not a coastal-current, shoreline-migration or delta-progradation model.

A reservoir mask is the sampled disk. Its fixed validity/spill height is the lowest initial non-mask node adjacent to it, with lowest-ID ties. All such adjacent rim nodes are protected: they convey water and solids but do not erode or deposit. This explicit authored-rim condition preserves the represented basin and saddle; it is not natural dam mechanics. Closed-basin uses that height only as its finite mask-validity ceiling, not as an outlet.

## Routing does not manufacture ground or water

Priority-Flood computes the minimax routing height using a priority queue ordered by height and node ID. Open cases seed only ocean nodes; closed-basin seeds every reservoir node as a terminal. Pop order gives a unique rank. An ordinary receiver must strictly descend `(routing_height,rank)`; among eligible neighbors, the greatest physical downhill slope wins, followed by lowest ID. Reservoir nodes use receiver -2; explicit ocean nodes use -1. The virtual lake has a separate potential spill edge. A topological sort includes this virtual edge and rejects any return to the same lake.

A positive fill depth outside the represented mask, beyond the declared metre tolerance, fails. Filled routing height is never copied to bedrock or counted as sediment. This implementation follows the minimax depression-routing principle described by Barnes and colleagues; its physical surface and finite lake storage are separate data. [Priority-Flood](https://rbarnes.org/sci/2014_depressions.pdf).

`drainage_area_m2` is potential contributing area, including the open lake's potential downstream contribution even before filling. It does not imply actual discharge through an empty lake. Snapshot discharge and sediment flux are means of actual node transfers during the preceding output interval; snapshot zero reports zero flux.

## Water storage and fill events

Rain supplies horizontal area times rainfall rate. The land runoff fraction defaults to 1; its complement is recorded as infiltration export rather than silently lost. Lake-mask and ocean-port rainfall enters fully. Prescribed water/solid inlet rates name exact nodes in the recipe. Channels have zero storage and no travel time: runoff is quasi-steady within a frozen-ground subinterval. There is no evaporation or groundwater exchange model.

The sole lake stores finite water using the lumped capacity

```text
C(h) = sum over lake nodes A_i * max(h - physical_ground_i, 0).
```

Sorting bed elevations gives a piecewise-linear inverse for lake level. This is an exact calculation of the discrete reservoir model, not exact integration of a water plane clipped against the rendered triangles. The two geometries have a measurable refinement error. Sea visualization depth belongs to an external reservoir and is excluded from finite storage.

Before each morphology substep, the compiler calculates time to capacity from actual inflow and remaining storage. It shortens the substep to that event. Until capacity is reached, outflow is zero; subsequent incoming water spills through the explicit downstream edge. Closed-basin retains inflow and fails if its declared mask would be overtopped. Formation, overflow and sediment-displacement events retain regional seconds and volumes.

After lake deposition, bed capacity is recomputed while retaining the same water volume. Any excess is displaced through the spill path and appears separately in diagnostics/events; it also contributes once to ocean export. That end-of-substep displacement does not trigger a second incision pass. This is a first-order hydrology/morphology split: filling on frozen ground is exact, while coupled evolution and displacement timing require timestep refinement. No nonlinear incision is calculated from the whole output interval's average discharge.

## Solid transfer and erosion

For a land reach, raw physical slope is `S=max((ground_i-ground_receiver)/distance,0)`. Detachment has solid-equivalent speed

```text
E = K * (Q/Qref)^m * S^n                 [m/s]
Qs_capacity = c_transport * Q * S       [solid m3/s]
```

Defaults are Qref=1 m3/s, m=0.5, n=1 and c_transport=0.02. K is the serialized annual detachment scale converted using exactly 31,557,600 seconds/year. Zero physical slope or zero water gives no incision, regardless of routing rank.

Solid fluxes are processed upstream to downstream. Incoming volume above capacity deposits. Unused capacity permits at most `E*A*dt` detachment, reentraining available loose sediment first and then bedrock above its base. Available stock and transport capacity are explicit limits, not unreported material deletion. A finite bedrock exhaustion event is recorded. The lake traps incoming solids and distributes them uniformly by area over its currently wet lumped nodes. Zero porosity avoids omitted pore-water storage during lake displacement.

This model uses separate bedrock and sediment stores and conserves their transfers. It is much simpler than SPACE, which is a scientific reference for explicit sediment conservation rather than the implemented algorithm. There is no calibrated cover law, channel-width model, hillslope diffusion, weathering, landslide or ocean sediment transport. [SPACE 1.0](https://gmd.copernicus.org/articles/10/4577/2017/).

## Step acceptance, ledgers and measurements

An attempted substep may change ground by at most 5 m and at most 20% of a positive receiver drop, counting both endpoint changes. Unstable attempts are discarded and retried at half their duration; drainage is rebuilt before acceptance. No physical depression-filling repair is performed. Accepted and rejected attempts both consume the work budget.

Water closure is initial storage + precipitation + boundary input - infiltration export - ocean export - present storage. Solid closure is initial bedrock + initial sediment + boundary input - export - present bedrock - present sediment. Eroded, reentrained and deposited quantities are internal transfers and are excluded from the external closure equation. Accumulations use extended precision where practical; the default residual bound is 2e-12 times the corresponding total inventory/input scale. Residuals are reported, not reset to zero. Rounding-correction fields remain zero because no material correction is applied.

The initial executed 32-cell mountain fixture eroded approximately 2.33e9 m3 of bedrock, deposited 1.10e9 m3 and exported 1.99e9 m3 over 5000 years; reentrained initial cover accounts for the remaining transferred solid. These are fixture measurements, not natural-rate claims. Independent reports and actual native captures remain separate acceptance evidence.

API tests include the exact four-bin lake-capacity example, physical triangle/volume/query checks, finite stock exhaustion and all four presets. A constant-Q, n=1 reach with a fixed downstream level has exponential incision; timestep halving reduced absolute height error from 0.09885 m to 0.04905 m. For a paraboloid bowl with analytical continuum capacity, 16/32/64 grids reduced capacity error from about 1.165e7 to 1.787e6 to 2.148e5 m3. These checks measure real error, not only ledger closure.

Bounds are 16/32/64 quads, 1–32 output intervals, 0.001–250 years/interval, widths 8–64 km, 40,000 saved node records, 4096 accepted/retried internal attempts and 20 million attempted node updates. JSON is assembled and checked before publication and must fit 16 MiB including newline. A maximum-record 64-cell/8-step mountain fixture produced 5,442,311 bytes of JSON. Extreme physical inputs may still fail the explicit topology, lake-validity or work bounds. Neither a smaller output nor a passed numerical fixture establishes photographic fidelity or production terrain performance.
