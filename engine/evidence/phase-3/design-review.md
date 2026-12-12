Phase 3 independent scientific review proposal — 2026-09-10

Status: proposed contract and verification requirements; no implementation or oracle acceptance. Read-only context: `Legion/planet-lab/docs/PRODUCTION-PATH.md` lines 49–57 and 91–103, plus `PlanetCompiler/docs/GLOBAL-MODEL.md`. This proposal narrows the production plan to one inspectable regional experiment.

Use a bounded metric catchment with authored runoff, external water/sediment ports, one explicit simple lake and spill, and a terminal closed-basin variant. Coordinate with the causal-core proposal: preserve actual ground separately from Priority-Flood routing elevations; reject unrepresented or nested depressions; split the step when the lake first fills. A full depression hierarchy, flood-wave solver, calibrated landscape evolution, and global terrain hierarchy remain separate work.

Phase 2 supplies provenance, a planetary anchor and a chosen epoch. It does not supply defensible elevations: its crustal thickness and 10,000,000 m guard are bookkeeping quantities. Regional relief must identify its conditioned or authored formula, inputs, datum and coefficients. A planetary anchor alone does not prove an orbit-to-ground terrain hierarchy. Freeze uplift for the first hydrologic experiment; any later uplift must have its own geometry and material accounting.

Primary-source grounding

- [Barnes, Lehman and Mulla, Priority-Flood (2014)](https://rbarnes.org/sci/2014_depressions.pdf) computes a depression-filled DEM and can work on general connectivity. That routing result is a preprocessing field, not a simulation of finite available water. For this model, retain `ground_elevation_m`, `routing_elevation_m` and tie-breaking rank separately. Never manufacture sediment or water by copying a filled routing elevation into the ground.
- [Barnes, Callaghan and Wickert, Fill–Spill–Merge (2021)](https://esurf.copernicus.org/articles/9/105/2021/esurf-9-105-2021.html) explicitly distinguishes empty, partially filled and overflowing depressions and derives water level from stored volume and hypsometry. Its generic nested hierarchy exceeds the proposed single-reservoir scope. A single authored mask is acceptable only when validation proves the supported topology, including connected sublevel sets and a valid spill path.
- [Shobe, Tucker and Barnhart, SPACE (2017)](https://gmd.copernicus.org/articles/10/4577/2017/gmd-10-4577-2017.pdf) provides the relevant conservation distinction: sediment on the bed, sediment in transport, and bedrock are separate inventories; porosity affects deposited thickness. The proposed small model should borrow these accounting principles without claiming to implement SPACE or its calibrated behavior.
- [Landlab's stream-power component](https://landlab.readthedocs.io/en/latest/generated/api/landlab.components.stream_power.stream_power.html) distinguishes drainage area from actual water discharge; rainfall-dependent erosion must use the intended quantity. [Landlab's linear diffusion component](https://landlab.readthedocs.io/en/latest/generated/api/landlab.components.diffusion.diffusion.html) documents internal subdivision for its diffusion stability condition. These are useful reference contracts, not substitute numerical oracles.

Minimum state and equations

Use fixed horizontal/projected XY areas, not areas of sloping 3-D triangles. For the proposed nodal terrain with fixed triangle diagonals, `A_i = sum(projected incident triangle area)/3`. Then `sum(A_i*z_i)` equals the volume integral beneath the piecewise-linear ground over its planar footprint. Export the actual weights and triangle connectivity; boundary/corner weights depend on the chosen diagonal.

On the routing graph, with runoff `r_i` in m/s and explicit upstream ports in m³/s:

```text
Q_i = r_i*A_i + sum(Q_upstream) + Q_external_in,i
S_i = max((z_i - z_receiver)/link_length_m, 0)
```

Use actual ground for incision slope. An artificial slope added to drain a flat must not erode it. A lake collapses to a reservoir node: incoming discharge is stored until it can spill. Quasi-steady land routing has no resolved travel time or channel-water storage; say so explicitly rather than presenting it as transient overland-flow physics. Rain on lake nodes must be counted exactly once.

The lake's declared lumped storage is:

```text
C(h) = sum_lake A_i * max(h - z_i, 0)
C_spill = C(h_spill)
W_new = W_old + rain_volume + external_inflow_volume - outlet_volume - explicit_losses
```

This is exact for the discrete storage model, not the exact volume clipped between a level water plane and rendered sloping triangles. The difference is a spatial approximation to measure under refinement. Reconstruct a level water surface and avoid implying visual clipped volume equals lumped storage.

For constant net supply `q>0`, fixed bed and `W<C_spill`, split at `t_fill=(C_spill-W)/q`. Water that arrives before filling cannot appear downstream. Nonlinear erosion evaluated using an interval-mean discharge does not generally equal erosion before and after this event. Recompute capacity after lake-bed deposition and record resulting water displacement and overflow separately. A closed lake must stop visibly if water exceeds its supported mask/rim; do not silently invent an outlet or discard overflow.

Use one sediment grain density and explicit porosity initially. Keep bedrock erosion, deposited sediment, and any suspended storage separate:

```text
deposited_height_change = deposited_solid_volume / ((1-porosity)*A_i)
bedrock_height_change = -eroded_rock_solid_volume / A_i
bed_sediment_initial + suspended_initial + rock_eroded + boundary_sediment_in
    = bed_sediment_present + suspended_present + boundary_sediment_out
```

Re-entrainment and deposition are internal transfers, not new sediment. Lake deposits are a subset of the bed inventory, not an additional copy of it. If sediment transits a reach instantaneously, report zero resolved suspended storage. Perfect lake trapping is an admissible declared first approximation, not a calibrated settling law. Bound erosion by available sediment/erodible rock and publish every limiter activation.

For the first coupled lake case, recommend zero deposit porosity. With porous deposits, a surface-capacity decrease does not by itself determine water exported: some water can enter new pores. Either include pore-water storage/exchange in the water balance, or explicitly adopt an impermeable-deposit/surface-water-only approximation. Do not quietly claim total liquid conservation while omitting that choice. The dry-deposition fixture can test nonzero porosity independently.

For a small incision test, a dimensionally explicit law is `E = E_ref*(Q/Q_ref)^m*(S/S_ref)^n`, with `E_ref` in m/s. Its parameters remain uncalibrated. Incision volume is `A_i*E*dt`. A capacity rule must separately define sediment discharge units and credit any untransported material to a deposit. Do not use cell count as catchment area or silently exchange years, Myr and seconds.

Independent fixtures required before the coupled demonstration

| Fixture | Independent expected result / defect it catches |
|---|---|
| Dry catchment and flat ground | With zero input, zero initial water, and creep disabled, no discharge, incision, invented lake water, or sediment export. A routing rank on a flat cannot create a physical erosion slope. |
| Inclined plane to an explicit outlet | Outlet water volume equals `r*domain_area*duration + external_inflow`. Per-link accumulation is independently summed over the graph. Check metric diagonal lengths if D8 is used; graph links are not shared finite-volume faces. |
| Small spill geometry | Independently calculate the minimum over outlet paths of their maximum ground elevation, using exhaustive paths or a minimax matrix algorithm on a tiny grid. Do not copy the implementation's priority queue. Preserve raw ground byte-for-byte during routing-only checks. |
| Partially filled lake | Four connected unit-area lake cells with ground `[0,1,1,2]` and spill 3 have capacity 8 m³. Water volumes 1, 4 and 5 give levels 1, 2 and 2.25. At constant supply 2 m³/s from empty, filling occurs at 4 s; at 5 s storage is 8 and export is 2. Test just below/at/above the threshold and different timestep partitions. |
| Terminal lake and unsupported topology | A closed basin retains all supplied water while supported. Overflow beyond the authored rim fails visibly. Two disconnected low pockets inside one mask, nested basins, an uphill spill receiver, or an undeclared interior pit must fail instead of being implicitly merged or drained. |
| Sediment budget and porosity | With no erosion and sediment input exceeding an authored fixed transport capacity, the difference deposits exactly. Repeat at two porosities: deposited solid volume is unchanged while bulk thickness scales as `1/(1-phi)`. Export never exceeds available input plus actual erosion. |
| Incision accuracy | For one erodible node above a fixed outlet, constant Q, `n=1`, and unlimited sediment transport, `u=z-z_out` obeys `u(t)=u(0)*exp(-alpha*t)`, where `alpha=E_ref*(Q/Q_ref)^m/(L*S_ref)`. Sediment export equals `A*(u(0)-u(t))`. Compare numerical error under timestep refinement. |
| Lake-bed displacement | At full storage and zero deposit porosity, deposit a known solid volume while the wetted footprint stays fixed. Capacity decreases by that volume and the same water volume spills. With initially spare capacity, distinguish displaced water from newly admitted rainfall. Nonzero porosity requires the separately declared pore-water treatment. |
| Region split | Cut a monotone catchment into two regions. Feed the first region's recorded water and sediment boundary integrals into the second. Combined output must match the unsplit reference within declared numerical tolerance, with no duplicated rainfall, missing upstream area or reset sediment. |

Optional separate hillslope fixture: with ample mobile sediment and zero runoff, use linear diffusion on a closed rectangle. `z=z0+a*cos(pi*x/L)*cos(pi*y/L)` decays by `exp(-2*kappa*(pi/L)^2*t)`. Compare exact cell averages, preserve solid volume, and require nonnegative inventories. For explicit Cartesian diffusion, `dt <= 1/[2*kappa*(1/dx²+1/dy²)]`. This fixture should precede coupling creep to channels; it is not required to call the first river/lake laboratory complete.

Refinement, identity and adversarial evidence

Keep the physical footprint, forcing integral, inlet/outlet locations and basin identity fixed across resolution. For a continuum lake check, a V-shaped bed `z=a*abs(x)` extruded across width `L_y` has `V(h)=L_y*h²/a` below the rim. Compare lumped capacity/level and, separately, rendered clipped-triangle volume against this formula as spacing halves. On a coupled changing network, report topology changes and limiter use; do not require pointwise identical river paths or claim conservation alone proves convergence.

Required output identity: schema/model versions, complete coefficients/units, regional origin and basis, source global recipe hash/epoch/cell anchor, surface-conditioning version, projected areas, terrain connectivity, hydrologic node IDs, catchment/lake/outlet IDs, and external port definitions. Use stable coordinate/lineage IDs and authored outlet identities; changing resolution creates mapped child IDs, not a promise of unchanged cell IDs. Tie handling must be deterministic under neighbor/container order permutations without altering physical elevations.

Each snapshot should expose water rain/in/out/storage/loss/residual and sediment erosion/deposition/in/out/bed/suspended/residual, plus per-port integrated fluxes, lake level/capacity, actual source/receiver links, substeps, events, limiter counts and separate numerical corrections. Record the largest local residual, not only a global sum that can cancel errors. Planted defects should include an uphill/cyclic receiver, false spill level, early lake outflow, missing inlet, duplicated rainfall, porosity omission, invented sediment, wrong units, mismatched regional ID and corrupted boundary sign. Reject nonfinite inputs, invalid masks, zero/negative areas, unsupported topology, excessive work and output overflow without publishing partial success.

Recommend conservation tolerances tied to floating-point accumulation and physical scales, substantially tighter than the production plan's preliminary 0.5% water / 1% sediment allowances for these small fixtures. Set them before implementation evidence is assessed. Numerical accuracy, documented physical assumptions, native terrain/collision agreement, and reference-image acceptance remain separate gates.
