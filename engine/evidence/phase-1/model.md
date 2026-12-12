---
title: Controlled spherical material histories
status: implemented-laboratory
created: 2026-09-10
schema: planet.history.v1
model: material-strips.v1
---

# Controlled spherical material histories

This phase compiles five prescribed crust-history experiments. It checks whether material can move, form, disappear and change thickness without losing its recorded history. It is an open material-strip laboratory, not a global planet generator. Boundary motion, subduction polarity, breakup and the shortening limit are authored inputs. No terrain, force balance, thermal evolution or visual fidelity is established.

The dependency-free public C++20 API is `planet/history.hpp`. The existing `planet/core.hpp` configuration smoke interface remains available. The CLI adds:

```sh
planet-core compile --scenario spreading --seed 1847 --steps 20 --dt-myr 0.5 --cells 16
```

The scenario, seed, step count, output interval and cell count are exposed by the CLI. All physical parameters below are explicit fields of `StripRecipe` in the C++ API and appear in every JSON recipe. Invalid requests produce no result on stdout, a diagnostic on stderr and exit status 2.

## Geometry, coordinates and units

A strip occupies latitude `[-phi,+phi]` and an unwrapped local longitude interval `[lambda0,lambda1]` on a sphere of radius `R`. Its exact surface area follows by integrating the spherical area element `R² cos(latitude) d(latitude) d(longitude)`:

```text
A = 2 R² sin(phi) (lambda1 - lambda0)
```

For `R=1000 m`, `phi=pi/6` and a longitude width of `0.2 rad`, the area is `200000 m²`. An additional width of `0.01 rad` adds `10000 m²`. These values are independent analytic test cases. A strip is a patch with prescribed east–west boundaries; there is no closed global mesh or resolved polar topology.

The fixed right-handed Cartesian frame has `+z` at the north pole. A seed chooses a rigid longitude orientation by `FNV1a(seed) modulo 1000000`, scaled to `[0,2pi)`. It does not choose stochastic geological structure. Snapshot longitude intervals are local; `recipe.frame_longitude_rad` rotates their embedding. `centroid_unit` is the unit direction to a strip's equatorial midpoint, not the material's three-dimensional centre of mass. Consumers can reconstruct the four latitude/longitude corners from the interval and `half_latitude_rad`.

Rigid plate motion is an Euler pole rotation about `+z`, using the right-hand axis-angle formula:

```text
R(axis,theta) p = p cos(theta) + (axis × p) sin(theta)
                 + axis (axis · p) (1 - cos(theta))
```

This is an exact finite rotation, not a forward-Euler time integration. The public rotation helper supports any unit axis; the controlled fixtures prescribe the north-pole axis. Tests check positive and negative quarter turns, an arbitrary-axis rotation, invariant pole points, composition and unit length. GPlates documents the same finite-rotation representation and its order-sensitive composition. [GPlates finite rotations](https://www.gplates.org/docs/pygplates/generated/pygplates.FiniteRotation.html), [GPlates velocity calculation](https://www.gplates.org/docs/pygplates/generated/pygplates.calculate_velocities.html).

Length, area, volume and density are in metres, square metres, cubic metres and kilograms per cubic metre. Time fields ending `_myr` use millions of Julian years; `elapsed_seconds` is physical simulated time, not runtime. One Julian year is 365.25 days, so one Myr is `31557600000000` seconds. Angles are radians. The input boundary speed is in centimetres/year:

```text
v_m_per_myr = boundary_speed_cm_per_yr × 10000
omega_rad_per_myr = v_m_per_myr / R
```

The default full relative rate is 5 cm/year, or 50000 m/Myr. Symmetric spreading uses half this angular rate on each flank. Rates are specified at the equator; surface east–west speed elsewhere in the swath is `v cos(latitude)`. The default half latitude is 0.04 rad and initial total longitude width is 0.15 rad at Earth radius 6371000 m.

## Five controlled mechanisms

| Case | Prescribed motion and material operation | What the experiment can establish |
|---|---|---|
| Spreading | Initial oceanic strips move away from longitude zero at opposite half rates. New oceanic material fills the opening at a fixed 7000 m thickness. | Relative opening produces the expected area and volume of new crust, with an inspectable formation interval. |
| Subduction | An initially oceanic strip occupies `[-initial_width,0]` and rotates east toward the stationary trench at longitude zero. Material crossing the trench is removed at its original thickness. | Prescribed oceanic removal, including a partly consumed parcel, closes the open material ledger. The overriding exterior is not represented. |
| Collision | Continental parcels contract symmetrically around longitude zero. Each parcel retains its material volume while its thickness increases. Shortening stops at an explicit prescribed minimum width fraction, default 0.25. | Area decreases and thickness increases with no source or sink. This does not establish collision forces or mountain geometry. |
| Transform | One complete continental strip rotates east relative to an implied stationary exterior across a latitudinal boundary. The boundary tangent is east and its normal is north. | Tangential relative transport preserves area and material volume. No two represented plates or resolved shear deformation is claimed. |
| Rift | Continental parcels stretch symmetrically at conserved volume. At an authored stretch factor, default 1.4, continental stretching ends; the two flanks move apart rigidly and new oceanic material fills the centre. | Continental material survives thinning and a prescribed breakup; oceanic formation begins only after the exact threshold time. |

Spreading, subduction and collision use a meridional boundary with an east–west normal. The transform fixture deliberately uses a different boundary direction: eastward motion is tangential at a latitudinal boundary. A single fixed boundary normal would misclassify those motions. Snapshot normal displacement/rate is positive for opening and negative for convergence; transform uses the signed shear fields instead. After subduction inventory exhaustion or the collision width limit, both displacement and the relevant rate stop changing. The source rate field itself remains an input in the recipe.

The boundary categories agree with the USGS descriptions of divergent, convergent and transform boundaries, but these experiments prescribe their mechanisms rather than discover them. [USGS boundary types](https://pubs.usgs.gov/gip/dynamic/understanding.html).

## Material and independent ledgers

A parcel has a fixed material type and density. Initial oceanic material has thickness 7000 m and density 2900 kg/m³; continental material uses 35000 m and 2800 kg/m³. These are explicit illustrative parameters, not calibrated regional estimates. Density does not change with age, depth, pressure or temperature. The model tracks a thin material column with volume `V=A*h`, not an exact thick spherical shell. At fixed density, mass is `density*V`.

Rigid motion preserves area and thickness. Continental deformation uses a declared width multiplier `s`, changes area to `s*A0` and thickness to `h0/s`, and retains `V0`. This is a uniform column-volume bookkeeping approximation. McKenzie's original uniform stretching model motivates thinning under extension; this implementation omits its thermal and subsidence calculation. Later research also documents the limits of uniform stretching models for continental breakup. [McKenzie 1978](https://www.sciencedirect.com/science/article/pii/0012821X78900717), [McKenzie model limitations](https://www.sciencedirect.com/science/article/pii/S0012821X14005950).

Occupied surface area and material volume have different ledgers:

```text
present_area = initial_area + created_area - removed_area + deformation_area_delta
present_volume = initial_volume + created_volume - removed_volume
```

Each snapshot reports every term and the residual between the summed surviving parcels and the expected balance. A collision can reduce occupied area while preserving material volume; area conservation is not asserted. Creation and subduction exchange material with an external reservoir; neither global crust nor whole-Earth mass conservation is asserted. Separate source/sink events record those exchanges. Deformation events carry a signed area change and zero volume change.

Initial formation times are negative: default oceanic material begins at -50 Myr and continental material at -1000 Myr. They remain immutable. New crust is continuously formed over an output interval, represented by a cohort on each flank. The parcel catalog records `birth_start_myr`, `birth_end_myr` and their area-weighted mean `birth_time_myr`. At snapshot time `t`, the mean age is `t-birth_time_myr`, and the actual age interval is `[t-birth_end_myr,t-birth_start_myr]`. The model does not label all new crust as born instantaneously at the end of a timestep. Changing output interval changes age binning; volume-weighted mean age remains invariant for these constant-rate fixtures.

## Exact transition times and error

The fixtures use analytic constant-rate trajectories evaluated at output times, so the timestep sets history sampling and creation-cohort width rather than numerical integration stability. The implementation solves transition times before evaluating geometry:

```text
subduction inventory exhaustion = initial_width / omega
collision width limit = initial_width * (1 - min_width_fraction) / omega
rift breakup = initial_width * (breakup_stretch - 1) / omega
```

A removal interval is split at each parcel's exact trench-crossing and exhaustion times. Rift deformation ends and oceanic creation begins at the exact breakup time even when it falls between output snapshots. Collision emits an explicit shortening-limit event and stops at that prescribed boundary. Snapshots remain at the requested `steps+1` output times; transition events retain their exact times. There is no silent overshoot correction, disappearance of negative inventory, or iteration with an unresolved crossing.

Calculations use IEEE-style double precision, classic-locale serialization and 17 significant digits. Unit tests compare aggregate observables at the same duration with the output interval halved and the material cell count doubled. They check analytic motion and area, independently recompute `A*h`, and compare source/sink event sums to the ledger. Relative residual tolerances scale to the physical quantity, generally `2e-12` in the test suite. These checks characterize bookkeeping and kinematic accuracy, not geological realism or cross-platform bitwise floating-point equivalence.

## Versioned output and bounds

Every result identifies `planet.history.v1` and `material-strips.v1`. The exact complete recipe includes all physical parameters, request fields, the fixed Euler axis, derived frame orientation, time conversion and the core library version. A canonical JSON serialization of that recipe is hashed as FNV-1a 64-bit and prefixed `fnv1a64-`. This is a reproducibility fingerprint, not a cryptographic identity or collision-free identifier. Same recipe and build produce the same JSON history. Different output resolutions are different recipes even when their aggregate physical results agree.

The top-level `parcels` array is an immutable catalog indexed by numeric `id`. Each snapshot's `parcels` array contains the surviving geometry and material state, referencing that catalog. The catalog retains fully subducted parcels, and snapshots omit their zero inventory. Event records include exact interval endpoints, signed area/volume change and the affected parcel ID when there is one. `scope` and `units` accompany every result.

Requests allow 1–128 steps, 2–64 initial cells and a finite interval of 0.001–5 Myr, with a maximum duration of 100 Myr. Compile seeds are 1–256 printable ASCII bytes; quotes and backslashes are escaped without changing their meaning. The older smoke interface retains its existing byte-oriented seed contract. The C++ API additionally rejects nonfinite and out-of-range physical fields, negative prescribed rates, and spreading/rift spans wider than pi radians. A serializer cap of 8 MiB bounds result transport. The maximum supported steps/cells case is exercised by the executable tests.

Tests are run with both Debug and Release builds. The root evidence runner performs a separate executable-level check against declared formulas and deliberately corrupted outputs. Their saved results belong under `evidence/phase-1/`; historical `evidence/setup-report.json` remains setup evidence only. No random-world or visual acceptance claim follows from passing this laboratory.
