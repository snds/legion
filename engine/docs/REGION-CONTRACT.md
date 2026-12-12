# Regional catchment v1 — shared implementation contract

Frozen for the initial implementation wave on 2026-09-10 after independent core, hydrology and native reviews. Detailed coefficients, fixture formulas and measured limitations belong in `REGION-MODEL.md`; every actual coefficient is serialized in the complete recipe before compilation is identified as successful.

## Inputs, identities and bounds

Add `planet-core compile-catchment` and a portable `compile_catchment(const GlobalHistory&, const CatchmentRecipe&)` API. Keep the strip/global interfaces unchanged. Schema is `planet.catchment.v1`; model is `conditioned-drainage.v1`; regional fingerprint is `fnv1a64-` plus 16 lower-case hexadecimal digits. Hash all complete regional inputs and the exact parent recipe/epoch/cell. Full floating-point recipes, not display labels, identify data.

CLI options:

| Option | Values / default |
|---|---|
| `--case` | `mountain-coast`, `closed-basin`, `lake-spill`, `plane`; default mountain-coast |
| `--global-recipe`, `--seed` | Existing global presets; mixed / 1847 defaults |
| `--parent-subdivisions`, `--parent-steps`, `--parent-dt-myr` | Existing global limits; 1 / 20 / 1 defaults |
| `--epoch` | Exact parent snapshot index; default 20, rejected if absent from the requested history |
| `--source-cell` | Exact parent cell index, or `auto`; auto selects greatest continental fraction, then lowest cell ID |
| `--resolution` | 16, 32 or 64 quads per side; default 32 |
| `--width-m` | 8000–64000 metres; default 32000 |
| `--steps`, `--dt-years` | 1–32 output steps; 0.001–250 years per output interval; defaults 20 / 250 |
| `--rain-m-per-year`, `--erosion-m-per-year` | Optional nonnegative forcing overrides, rain at most 10 and detachment scale at most 1; omission selects the fully serialized case recipe |

There are `(resolution+1)^2` grid nodes and `2*resolution^2` ground triangles. Require `node_count*(steps+1)<=40000`, at most 4096 accepted/retried internal substeps and a declared bounded node-work budget. Complete JSON including newline is at most 16 MiB. Inherited global work obeys its existing limits and participates in the external worker's 30-second deadline. No partial JSON success, unbounded retry, hidden clipping or silent material deletion.

The CLI reconstructs the full requested parent history and selects its exact epoch. The parent recipe ID describes that full request, not a shortened prefix with a different recipe ID. API callers may supply existing histories; validate their selected source and reproduce provenance. Neither path mutates the parent.

## Coordinates and authoritative surface

Use a fixed metric XY grid centered at zero, from `-width_m/2` to `+width_m/2`. X is east, Y north and Z up in a right-handed local tangent frame. For quad corners a=(i,j), b=(i+1,j), c=(i,j+1), d=(i+1,j+1), export counterclockwise triangles `[a,b,d]`, `[a,d,c]`. Node order is row-major `j*(N+1)+i`.

Node control area is the sum of incident horizontal triangle areas divided by three. Thus `sum(area_i*z_i)` exactly integrates the piecewise-linear physical terrain height over the declared planar domain. Use these same areas for water/solid accounts. Hydrologic adjacency uses the authoritative triangle edges. Any deliberate alternative adjacency must be a contract revision, not an invisible implementation choice.

The source mapping is `P_planet = origin_planet_m + east_unit*x + north_unit*y + up_unit*z`. Origin is parent radius times the selected cell direction. Use a deterministic orthonormal tangent basis and export it. Height zero is the local tangent plane; it is not automatically radial sea-level altitude. State the maximum planar/radial offset bound over the domain. Surface queries return barycentric interpolation on the exact exported triangles; no bilinear replacement. Native display uses this same local geometry at 100 cm per source metre, with a separately recorded inspection placement and no vertical exaggeration. This is an inspectable planet-anchored patch, not evidence of continuous orbit-to-ground traversal.

## Numerical model

Regional relief, bedrock base, initial sediment, rainfall, boundary inflow, erodibility and transport coefficients are explicitly conditioned inputs. The parent supplies provenance and material metadata; no uncalibrated global thickness-to-height conversion is hidden in initialization.

Keep physical ground distinct from Priority-Flood's minimax routing elevation and deterministic rank. The routing surface establishes connectivity, never deposited soil. Ordinary receivers strictly descend `(routing_z, rank)`; validate the complete graph. All terminal paths reach an explicit ocean boundary or the one represented reservoir. Positive routing-fill depth outside a represented simple lake fails visibly. Closed boundaries are not flood seeds or export ports. Unsupported nested/unrepresented lakes are outside this first model.

Land runoff is quasi-steady with zero channel storage. Rainfall times horizontal node area supplies water; prescribed inflow ports are explicit. One simple reservoir uses discrete hypsometry `C(h)=sum_lake A_i*max(h-ground_i,0)`, with a piecewise-linear inversion. Below spill capacity it retains water and sends no downstream discharge. Split the frozen-ground filling calculation at the capacity event, retaining inflow before filling and exporting only overflow afterward. A terminal closed reservoir has no spill; exceeding its declared mask validity fails. Morphology is operator-split: after deposition, preserve stored water, recompute capacity/level and send only displaced excess through the explicit spill. Record this displacement separately. This is a lumped storage model, not a shallow-water solver or generic nested-lake system.

Use zero sediment porosity for this version. Ground is `bedrock_z + sediment_solid_m3/node_area_m2`; deposit volume and displaced surface water then have unambiguous meaning without an omitted pore-water account.

On a land reach, use physical downhill slope `S=max((ground_i-ground_receiver)/distance,0)`. A normalized-discharge detachment law has solid-equivalent speed `E=K*(Q/Qref)^m*S^n`; K is metres per second and Qref is cubic metres per second. Transport capacity is `Qs_capacity=c_transport*Q*S`, in solid cubic metres per second, with dimensionless c_transport. Excess incoming solids deposit; unused capacity permits at most `E*A*dt` removal, reentraining available sediment before bedrock above its declared base. Lakes trap arriving solids. Coastal receiving nodes retain a declared bounded fraction below sea level and export the rest. Cumulative internal erosion/deposition transfers are separate from external solid input/output.

Use actual interval/subinterval water fluxes consistently. If morphology uses interval-mean discharge, serialize and document that first-order approximation; do not call nonlinear erosion during a filling interval exact. Bound actual ground change relative to positive receiver drops and rebuild drainage after accepted morphology. Shorten/retry unstable steps; fail at the work limit rather than repair physical ground silently. Retain rounding diagnostics separately. The final model document must describe the actual integrator and all acceptance tolerances.

## Canonical JSON

Root: `{schema_version,model_version,recipe_id,recipe,global_source,scope,units,frame,grid,snapshots,events}`. `recipe` is an object with required keys `case_name`, `resolution`, `width_m`, `steps`, `dt_years`, plus every actual forcing/geometry/process coefficient and selected parent source. `scope` is a string. `units` is an object with `length:"m"`, `area:"m2"`, `volume:"m3"`, `discharge:"m3/s"`, `elapsed_time:"s"`, `regional_time:"years"`, `seconds_per_year:31557600`, and string descriptions `flux_semantics` and `diagnostic_semantics`. This year length matches the existing global convention.

`global_source`: `{recipe_id,schema_version,model_version,recipe,epoch_index,time_myr,elapsed_seconds,cell_id,plate_id,dominant_packet_id,continental_fraction,thickness_m,mean_age_myr}`. Include the full exact global recipe.

`frame`: `{origin_planet_m:[x,y,z],east_unit:[x,y,z],north_unit:[x,y,z],up_unit:[x,y,z],height_datum:"local tangent plane",planar_radial_offset_bound_m}`.

`grid`: `{resolution,node_count,positions_xy_m:[[x,y]],triangles:[[a,b,c]],node_area_m2:[],base_z_m:[],boundary_type:[],authored_lake_mask:[],sea_level_m}`. Boundary strings are `interior`, `closed`, `ocean`. Arrays are in canonical node order; the lake mask contains booleans. Metadata may add named input ports but cannot omit any above field.

Every snapshot has `{index,elapsed_seconds,time_years,bedrock_z_m:[],sediment_solid_m3:[],ground_z_m:[],routing_z_m:[],routing_rank:[],receiver_id:[],drainage_area_m2:[],discharge_m3_s:[],sediment_flux_m3_s:[],lake_id:[],water_depth_m:[],lake,water_ledger,solid_ledger,diagnostics}`. Export the integer routing rank so the strict receiver ordering can be independently audited.

Receiver values are a nonnegative node index, -1 for explicit ocean export, or -2 for the sole reservoir. Lake-mask nodes terminate at the virtual reservoir; the lake's conditional spill edge is distinct. Lake IDs are 0 for the mask and -1 otherwise. `lake` is null if no reservoir exists, otherwise `{id,level_m,stored_water_m3,capacity_to_spill_m3,spill_z_m,spill_receiver_id,is_closed}`. Its spill receiver is a nonnegative downstream node or -1; `is_closed` distinguishes no outflow from direct ocean export. Validate the virtual reservoir edge as well as nodal receivers, and prohibit routing back into its own lake. `water_depth_m` depicts explicit lake/sea depth, not assumed channel-water depth.

`water_ledger`: `{initial_storage_m3,precipitation_m3,boundary_inflow_m3,infiltration_export_m3,ocean_export_m3,present_storage_m3,residual_m3}`. Inputs/exports are cumulative since regional time zero; current snapshot discharge is a declared instantaneous or interval-mean diagnostic, never a substitute for interval volume. Finite storage includes the represented lake only; sea visualization depth belongs to the external ocean reservoir and must not be summed into stored water. Initial depth/storage is an input, not free water minted during routing.

`solid_ledger`: `{initial_bedrock_m3,initial_sediment_m3,boundary_inflow_m3,export_m3,present_bedrock_m3,present_sediment_m3,residual_m3,bedrock_eroded_m3,sediment_reentrained_m3,deposited_m3}`. Bedrock volume is measured above `base_z_m`; the last three fields are internal transfers excluded from external closure.

`diagnostics`: `{internal_steps,routing_changed_nodes,max_routing_raise_m,routing_fill_equivalent_m3,max_ground_change_m,lake_spill_m3,lake_displacement_spill_m3,stability_limited_steps,max_water_residual_m3,max_solid_residual_m3}`. Declare interval versus cumulative semantics in output units/recipe or the model document. Aggregate events are `{kind,start_elapsed_seconds,end_elapsed_seconds,node_id,water_m3,solid_m3}` with kinds `lake_filled`, `lake_spilled`, `lake_displacement_spill`, `material_exhausted` as applicable. Do not create one event per insignificant rounding adjustment.

## Native contract

Add `StartRegionCompile(parentJobId,parentSnapshotIndex,anchorCellId=-1,caseName="mountain-coast",resolution=32,widthM=32000,steps=20,dtYears=250)`. Accept only the current completed global job and a valid parent epoch/cell. Capture immutable parent recipe/epoch metadata before replacing the latest-job slot. The background worker replays that full global request through the fixed repository CLI, validates the regional output and prepares immutable geometry; no arbitrary paths or shell commands are exposed. An accepted new compile clears any owned global/region display. Rejected input preserves existing state.

Reuse `GetCompileStatus`, bounded `GetCompileResult` and `CancelCompile`. Add `ShowRegion(jobId,snapshotIndex,mode)`, `ScrubRegion(displayId,snapshotIndex,mode)`, `GetRegionStatus()`, `QueryRegionSurface(displayId,eastM,northM)` and `ClearRegion(displayId)`. Modes are `elevation`, `drainage`, `sediment`; recorded geometry remains physical in every mode. Reject PIE, stale IDs, non-regional results, invalid coordinates and excessive work. Status includes exact parent/region identity, epoch, triangle/vertex hashes, scalar/color limits, query/collision semantics, source/display transforms, apply cost and dirty state.

Use a transient editor-only patch with collision disabled. The installed engine synchronously cooks procedural collision in editor worlds even when `bUseAsyncCooking` is set; do not move that heavy work onto the game thread. Native and portable height inspection consume the same triangles. Record the triangle, barycentric weights, surface point and normal. At shared edges/diagonals choose the lowest exported triangle ID among containing triangles (normalized barycentric tolerance 1e-10); first reject coordinates strictly outside the domain and all nonfinite coordinates. Report source-local, source-planet and displayed-world coordinates with their units. The view is an inspection placement; the source mapping remains reversible and explicit.

Water-surface visualization must declare its reconstruction from nodal depths/one lake level and sea level. Prefer clipping ground triangles against a constant lake/sea plane within the authored region, or explicitly label a more conservative fully-wet-triangle approximation. Never equate displayed wet triangle volume with discrete lumped lake storage without a separate comparison. Flow ribbons are diagnostic connectivity/discharge marks, not physical channel widths; keep them attached and depth tested.

Use the proven editor ticker for recorded playback and native Details for snapshot/mode/play/reset/focus. Preserve camera/selection unless an explicit focus action is requested, preserve package dirty state, remove only owned actors/overrides and keep MCP on 127.0.0.1:8765.

## Required independent evidence

Inspect minimax spill heights via a separate graph formulation, receiver termination/cycles, planar rainfall/runoff, finite closed-lake retention and fill/spill, deposit displacement, material exhaustion, analytic incision limits and grid/time refinement. Check exact nodal area/triangle volume identities and the difference between lumped and continuum lake volume. Reconstruct local and cumulative water/solid accounts from actual output. Plant geometry, sign, receiver, storage, provenance and volume corruptions and prove detection. Native evidence includes byte-equal direct/paged histories, invalid/stale/busy lifecycle, exact geometry/query agreement, real controls and first/middle/final/multiple-view captures.

## Primary scientific references

- Barnes, Lehman and Mulla (2014), [Priority-Flood](https://rbarnes.org/sci/2014_depressions.pdf): deterministic depression-aware routing; physical ground is retained separately here.
- Shobe, Tucker and Barnhart (2017), [SPACE 1.0](https://gmd.copernicus.org/articles/10/4577/2017/): explicit sediment conservation motivates this simpler capacity/detachment fixture. This code is not SPACE.
- The independent design review is preserved in `evidence/phase-3/design-review.md`; its proposed tests become actual evidence only after execution.
