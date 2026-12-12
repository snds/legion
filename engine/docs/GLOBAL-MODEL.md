---
title: Coarse spherical material transport laboratory
status: implemented-laboratory
created: 2026-09-10
schema: planet.global.v1
model: spherical-fv.v1
---

# Coarse spherical material transport laboratory

This phase connects material history across a complete sphere. Four prescribed plates carry persistent crust identities through a fixed triangular grid. Their differing motions create overlapping or underfilled material columns; supported boundary rules and explicitly identified unresolved deformation reconcile those columns. A native globe can display the resulting plate domains, ages and thicknesses.

This remains a kinematic numerical laboratory. The grid is conforming, but material interfaces are mixed and diffuse. There is no force balance, self-consistent mantle flow, inferred plate creation, sharp-interface reconstruction, terrain or visual-fidelity claim. The four plate identities and their Euler poles remain fixed during each run. A changing dominant plate label is transported occupancy crossing a fixed grid edge, not a newly reconstructed polygon or a new tectonic plate.

## Running and inspecting it

```sh
planet-core compile-global --recipe mixed --seed 1847 --subdivisions 1 --steps 20 --dt-myr 1
```

The existing smoke and strip-history interfaces remain supported. The new public C++20 API is `planet/global.hpp`. The exact native integration and field names are in [GLOBAL-CONTRACT.md](GLOBAL-CONTRACT.md).

`mixed` uses four distinct authored Euler vectors, two initially continental regions and two initially oceanic regions. `static` sets every rate to zero. `rigid` gives every plate the same vector and tests conservative transport without geological events. A seed rotates the initial region seeds and all prescribed motion vectors about the north-pole axis; it does not paint a final coastline. Every physical and numerical input, including the resolved plate vectors and polarity matrix, appears in the fingerprinted recipe.

The mixed fixture intentionally uses observable motion over 20 Myr: unrotated plate vectors in radians/Myr are `(0,0,0.025)`, `(0,-0.024,0)`, `(0.020,0,-0.016)` and `(-0.024,0.009,0)`. These are authored mechanism-demonstration values, not fitted Earth plate motions. Initial regions are assigned once by nearest angular distance to four tetrahedral seeds. Subsequent ownership comes only from transported material fractions.

The first executed default run changed seven of the 80 dominant cell owners and produced supported opening, recycling, continental extension and compression. Those observations describe this fixture only. Saved independent and native evidence is maintained separately under `evidence/phase-2/`.

## Closed mesh and exact geometry

Start with an outward-oriented icosahedron. Each subdivision replaces a face with four triangles, inserts one normalized midpoint per shared edge, and reuses that vertex for both incident faces. Levels 0, 1 and 2 contain 20, 80 and 320 cells. There are no independently stitched seams: every undirected edge has exactly two incident cells with opposite directed orientations. The mesh has Euler characteristic `V-E+F=2`.

Vertices are unit directions in a right-handed planet-centred Cartesian frame. For an outward triangle with vertices `a,b,c`, its solid angle and area are:

```text
Omega_cell = 2 atan2(a · (b × c), 1 + a·b + b·c + c·a)
A_cell = R² Omega_cell
```

Total cell area is `4 pi R²` within floating-point error. Unit tests use the independent Girard spherical-excess formula and verify counts, winding, shared incidence, edge reversal and full-sphere area. The renderer's midpoint direction is `normalize(a+b+c)`; it is not an exact area centroid.

The exact area-mean unit position used to initialize the diagnostic tracer is instead:

```text
mu_cell = [sum over oriented edges theta_edge normalize(a × b)] / (2 Omega_cell)
```

This vector need not have unit length. It is the surface integral of position divided by cell area, not a normalized rendering position.

## Material transport under its own Euler field

A parcel or source cohort retains an immutable `birth_plate_id`. Its Euler velocity is always taken from that plate, even inside a cell whose dominant owner is another plate. Minority material never adopts the majority's pole.

Finite rotations about Euler poles are the standard spherical plate-kinematic representation. This model uses their instantaneous velocity `v(r)=omega × (R r)` with angular velocity measured in radians/Myr. It does not use forward-Euler coordinate updates to move mesh vertices. [GPlates finite rotations](https://www.gplates.org/docs/pygplates/generated/pygplates.finiterotation), [GPlates velocity calculation](https://www.gplates.org/docs/pygplates/generated/pygplates.calculate_velocities).

For a shared edge directed `a→b` in the outward orientation of its left triangle, the exact integrated outward area flux of plate `k` is:

```text
q_edge,k = R² omega_k · (b - a)       [m²/Myr]
```

Positive flux leaves the left cell; negative flux leaves the right cell. This integral uses the whole great-circle edge. Midpoint velocity times edge length would give a different answer. For the quarter-circle edge `(1,0,0)→(0,1,0)` and `omega=(0,w,0)`, the answer is exactly `R² w`.

Every cohort allocation stores occupied area `A`, column volume `V` and the volume-weighted formation-time moment `B`. On each edge, the upwind donor transfers the same fraction of all three:

```text
fraction = |q_edge,birth_plate| dt / A_donor_cell
receiver += fraction × donor_old
 donor   -= fraction × donor_old
```

All edge updates read the old state and credit/debit a separate next state. Thus a receiver credit is paired with exactly one donor debit. Summing flux around a cell for a common Euler vector telescopes to zero because the directed endpoint differences sum to zero. Static and common-rotation runs create no geological events; small arithmetic corrections have their own ledger.

This is first-order donor-cell finite-volume advection. It preserves positive allocations with the stated outgoing bound, but it diffuses sharp interfaces. Conservation is necessary and does not establish transport accuracy. The numerical method follows the finite-volume conservation-law approach illustrated by LeVeque's accompanying executable examples; it does not depend on Clawpack. [Finite-volume examples](https://www.clawpack.org/gallery/gallery/gallery_fvmbook.html).

## Time stepping and actual error checks

The outgoing donor fraction summed over all cell edges and maximized over birth plates is at most 0.25 in every internal substep. A requested output interval is split uniformly when needed to respect this bound. Up to 2048 internal substeps are allowed for a complete run. Rates and geometry are fixed, so this bound is calculated before history allocation. Work that exceeds it fails visibly.

Each snapshot exposes the transport-stage global area, volume and formation-time moment before and after its last substep, together with maximum transport residuals across all substeps. It also exposes total pre-repair deficits and excesses and the largest relative cell defect. These measurements separate transport conservation from the later occupancy correction.

A passive scalar provides a non-algebraic accuracy check:

```text
f(p,0) = 0.5 + 0.25 a·p
exact cell mean at time t = 0.5 + 0.25 Rot(omega t)a · mu_cell
```

Each initial cell has its own cohort with the exact initial cell-mean tracer value. Advection transports its area-weighted contribution; new oceanic cohorts use 0.5. The exact rotating formula applies to the common-rotation reference case. Geological source/sink/deformation runs do not obey passive-scalar conservation because those operations change occupied material area.

The executable C++ tests compare the exact formula against levels 0/1/2 at the same 4 Myr duration with output intervals 1/0.5/0.25 Myr. Measured area-weighted absolute error decreased from approximately `0.00594` to `0.00397` to `0.00267`. Maximum errors were approximately `0.0115`, `0.0103` and `0.00708`. The tests also check tracer mass and its maximum principle. These are finite-resolution error measurements, not an assertion that coarse boundary shapes are accurate geological reconstructions. Independent executable verification can apply the same oracle without linking the implementation.

An additional test explicitly reconstructs two donor-cell transport updates for every initial continental identity using its own pole. It checks volume and formation-time moments in every final cell. This catches a minority-plate pole error that a global conservation check alone could miss.

## Boundary support and authored polarity

The displayed boundary map lists shared mesh edges whose adjacent dominant owners differ. It is a diagnostic map of a mixed material field. Supported interactions use complete pre-transport plate fractions instead of only those dominant labels.

For a shared edge from cell `i` to `j` and plate pair `(a,b)`:

```text
D = f_i,a f_j,b - f_i,b f_j,a
J = sign(D) (q_edge,b - q_edge,a)
```

A nonzero fraction contrast supplies oriented pair support. Positive `J` permits opening; negative `J` permits convergence. A boundary-rate tolerance rejects imperceptibly small relative rates. Activity is weighted by `|D*J|`; a local operation names the strongest eligible supporting edge/pair. The same edge support is attached to both incident cells because transport can create a defect downwind.

Pair support establishes eligibility; it does not cap a correction by that pair's integrated flux over the substep. The correction magnitude comes from the complete cell occupancy defect and available material or thinning capacity. Consequently, the event's supporting edge identifies an authored permitted mechanism, not a quantitatively resolved share of the boundary's total motion.

Event records retain the edge ID, participating plates, fraction contrast, raw relative integrated flux and its oriented sign. Their physical deltas can therefore be checked against actual eligibility. A pure interior and an identical uniform mixture have zero contrast. A common Euler field has zero relative flux even at a plate-label interface.

The symmetric `pair_polarity` recipe matrix specifies which plate may lose oceanic material in convergence. `-1` authorizes no removal. The defaults remove the initially oceanic participant against a continental one; in the oceanic pair the authored losing plate is 3. Only oceanic cohorts carrying the authorized losing tag may be removed. Continental material is never silently recycled. The rule is authored kinematic polarity, not a force- or density-derived subduction decision.

Polarity is fixed for the run. New oceanic cohorts can inherit an initially continental flank's birth plate, but the current policy cannot recycle those cohorts: validation permits losing tags only for initially oceanic plates. Supporting such later recycling would require an explicit policy extension. Unsupported overfill remains visible through deformation or the unresolved correction ledger.

## Reconcile occupied columns without hiding failure

After conservative transport, a cell can have more or less material area than its fixed spherical footprint. A positive discrepancy is underfill; a negative discrepancy is overfill.

1. In overfilled cells, remove only oceanic allocations permitted by an incident convergent pair and the polarity matrix. Remove area, volume and formation-time moment in the same proportion. Then compress supported continental area at fixed volume and formation-time moment.
2. In underfilled cells, extend supported continental area at fixed volume up to the declared thinning limit. Any remaining gap may form oceanic material only with eligible opening support, assigned to a participating flank's birth plate.
3. A material-sized discrepancy that remains after supported operations rescales surviving area at fixed volume as `unresolved_extension` or `unresolved_compression`. These events are explicitly not established geological mechanisms. Signed and absolute unresolved area are recorded per output interval and cumulatively.
4. A discrepancy at or below the declared `1e-12` relative cell-area tolerance is separately recorded as roundoff area correction. It creates no crust and emits no geological event. Its signed and absolute totals remain inspectable.

No nonzero allocation is silently deleted. Sparse JSON omits only exactly zero allocations. Extreme or nonfinite thickness, negative material, an empty correction inventory, excessive work or output overflow causes visible failure. Floating-point underflow remains a limitation of double-precision arithmetic, rather than a deliberate material-pruning threshold.

Column volume is `V=A*h`, with fixed density per material type. Supported and unresolved deformation change `A` and `h` while retaining `V` and the local formation-time moment. They are a thin-column bookkeeping model, not a calculation of elastic strain, rheology, isostasy, shell volume or mountain relief.

The default `max_thickness_m=10,000,000` is a deliberately broad numerical guard. It is not a plausible crustal thickness, a rheological compression limit or an accepted terrain elevation. The computed thickness field must be interpreted within this bookkeeping scope; later physical surface modeling requires an independently justified constitutive model.

The default continental stretch threshold is 1.25 relative to the initial continental thickness. `continental_breakup` means a **local thinning-limit encounter by incoming continental fractions**, after a material-sized supported extension. It may recur as additional continental material arrives. It does not count global rifts, create a plate ID, split a polygon or establish a new plate topology. Encounters whose extension/capacity is at or below the cell-area roundoff tolerance do not emit breakup markers; their small material operations are still retained in the ledgers.

The first reviewed default run had no unresolved corrections. Separate tests deliberately remove recycling authorization, and separately make motion smaller than the support-rate threshold, to verify that unsupported compression/extension stays visible and does not become a false geological source or sink. A zero unresolved total in one fixture is not proof that all recipes close physically.

## Provenance and formation ages

Initial identities are per initial cell, not overwritten when material migrates. Source cohorts are grouped by birth plate and output interval to bound their count. The catalog retains immutable identity, material, density, formation range, created reference area/volume and the creation-weighted mean date.

The catalog's mean date alone is insufficient when one source cohort forms at different places/times. Every cell/cohort allocation also retains `B=sum(volume × birth_time)`, transported and removed proportionally with its volume. Its local mean birth time is `B/V`; the cell's mean age is `time - sum(B)/sum(V)`. Thus a source cohort can have different local ages while retaining one identity.

Within an internal substep, deficit production is represented at first order. Continental extension consumes the initial fraction of its underfill interval; source formation starts after that fraction and uses the remaining interval's mean time. The source cohort's reference date is weighted by actual created volume, with the minimum start and maximum end dates retained. This is a declared within-step approximation, not an exact continuous geological chronology.

Global birth-moment ledgers include initial, created, removed and present moments and residuals. Deformation has zero birth-moment change. Prefix runs expose the detailed allocation state at earlier output times, allowing independent checks without serializing the dense mixture for every snapshot.

## Ledgers, serialization and limits

Every snapshot reports:

```text
present_area = initial_area + created_area - removed_area
               + supported_deformation_area + unresolved_area + roundoff_area
present_volume = initial_volume + created_volume - removed_volume
present_birth_moment = initial_birth_moment + created_birth_moment - removed_birth_moment
```

Area and volume are separate quantities. The closed sphere has fixed total occupied area after correction; global crust volume can change through the explicit external reservoir. Fixed material densities imply mass follows volume for each material, but whole-Earth mass conservation is not claimed.

`planet.global.v1` results carry `spherical-fv.v1`, the complete canonical recipe and an FNV-1a 64-bit reproducibility fingerprint. FNV is noncryptographic and not collision-free. JSON uses classic locale and 17 significant digits. Repeated same-recipe runs are checked on the same build/host; cross-platform bitwise numerical identity is not asserted.

Bounds are levels 0–2, 1–32 output steps, interval 0.001–1 Myr, and at most 7000 cell/snapshot records. Level 2 therefore permits at most 20 steps. The CLI seed is 1–256 printable ASCII bytes. The global stdout cap is 16 MiB including its newline; output is assembled and bounded before anything is published. The separate strip history retains its 8 MiB cap.

Each snapshot retains cell summaries, diagnostic dominant boundaries and global cohort totals. The final epoch additionally includes all nonzero cell/cohort allocations as explicitly labeled tuples. A source catalog has at most four new entries per output interval in addition to the initial cells. This bounds memory and transport without discarding small fractions. Maximum-dimension executable fixtures exercise actual serialization size, not only an estimated cost.

Meaningful changes require both Debug and Release tests, independent executable checks including planted corruptions, and native validation against the exact schema. Earlier phase-one evidence stays historical. Diagnostic globe inspection and human acceptance remain separate from these numerical checks.
