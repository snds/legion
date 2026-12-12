# Global history v1 — integration contract

Agreed 2026-09-10 before the independent core/Unreal implementation wave. The detailed scientific model and measured limitations belong in `GLOBAL-MODEL.md` when implemented.

## Entry point and bounds

`planet-core compile-global --recipe mixed|static|rigid --seed TEXT --subdivisions N --steps N --dt-myr NUMBER`

Defaults: mixed, seed 1847, subdivisions 1 (80 triangular cells), 20 output steps, 1 Myr interval. Four authored plates; seed rigidly orients their initialized network and motion vectors. Static sets all angular velocities to zero; rigid uses one common angular velocity; mixed uses the recipe's distinct prescribed poles/rates.

Bounds: subdivisions 0–2 (20/80/320 cells); steps 1–32; interval 0.001–1 Myr; cell count × (steps+1) ≤ 7000; at most 2048 internal CFL substeps, maximum outgoing donor fraction 0.25. Printable ASCII CLI seed 1–256 bytes; editor seed stays 1–64 letters/digits/underscore/hyphen. Global stdout, including newline, is at most 16 MiB. The existing strip contract and its 8 MiB limit remain supported. Invalid, unsupported or over-budget work fails visibly with no partial successful result and no silent packet deletion.

## JSON shape

Top-level fields: `schema_version: planet.global.v1`, `model_version: spherical-fv.v1`, `recipe_id: fnv1a64-` plus 16 lowercase hex digits, `recipe`, `scope`, `mesh`, `plates`, `packets`, `snapshots`, `events`, `final_allocations`. The complete physical and numerical recipe participates in identity. Coordinates are planet-centered right-handed Cartesian unit directions; time is Myr and elapsed seconds, lengths m, area m², volume m³, angular velocity radians/Myr. Allocation tuple meanings must be declared in output.

`mesh`: `vertices_unit: [[x,y,z]]`, `faces: [[v0,v1,v2]]`, `cell_area_m2: [number]`, `cell_centroid_unit: [[x,y,z]]`, `edges: [{id, vertices:[a,b], left_cell, right_cell, arc_length_m}]`. Cell ID equals the face index; each face is outward oriented. Edges follow the left face's orientation. Geometry remains fixed for the history.

`plates`: `[{id, name, omega_rad_per_myr:[x,y,z], initial_material}]`, where material is continental or oceanic. Full seeds, rates, materials, densities, thicknesses, initial ages, source/breakup rules and subduction-polarity table also appear in the recipe. No seeded final-time coastline field.

`packets`: immutable catalog `[{id, birth_plate_id, material, birth_start_myr, birth_end_myr, birth_time_myr, density_kg_m3, reference_area_m2, reference_volume_m3, tracer_value}]`. Initial identities are per initial cell. Source cohorts group by originating plate and output interval; allocation-local volume-weighted birth moments preserve local age variation within those cohorts. New crust uses diagnostic tracer value 0.5; initial passive tracer is the exact cell mean of 0.5 + 0.25 a·p for the recipe's unit tracer axis.

Each `snapshots` row has `index`, `time_myr`, `elapsed_seconds`, `cells`, `boundaries`, `packet_totals`, `ledger`, `diagnostics`.

- `cells`: `[{id, plate_id, dominant_packet_id, continental_fraction, thickness_m, mean_age_myr, volume_m3, mixed_fraction, tracer_fraction}]`, in cell order.
- `boundaries`: `[{edge_id, left_plate_id, right_plate_id, normal_rate_m_per_myr, shear_rate_m_per_myr, type}]`. Type is divergent, convergent, transform or stationary. These edges show adjacent dominant-owner differences; mixed fractions and active pair support represent the unresolved finite-width interface.
- `packet_totals`: `[{packet_id, area_m2, volume_m3, birth_moment_m3_myr, centroid_unit}]` for global provenance and transport inspection.
- `ledger`: SI initial/created/removed/present area and volume fields, area/volume residuals and `deformation_area_delta_m2`; plus `unresolved_area_delta_m2`, `unresolved_area_abs_m2`, `roundoff_area_delta_m2`, `roundoff_area_abs_m2`. Formation chronology has `initial_birth_moment_m3_myr`, `created_birth_moment_m3_myr`, `removed_birth_moment_m3_myr`, `present_birth_moment_m3_myr` and `birth_moment_residual_m3_myr`.
- `diagnostics`: `substeps`, `max_cfl`, `mixed_cell_count`, `mixed_area_fraction`, `pre_repair_deficit_m2`, `pre_repair_excess_m2`, `max_cell_pre_repair_area_fraction`, and the signed/absolute unresolved and roundoff correction fields above. `mixed_area_fraction` is the area-weighted minority plate fraction, not the fraction of cells containing any mixture. Transport has `transport_area_before_m2`, `transport_area_after_m2`, `transport_volume_before_m3`, `transport_volume_after_m3`, `transport_birth_moment_before_m3_myr`, `transport_birth_moment_after_m3_myr`, `max_transport_area_residual_m2`, `max_transport_volume_residual_m3` and `max_transport_birth_moment_residual_m3_myr`. Before/after totals describe the last internal substep; maxima cover all substeps in the output interval.

`events`: `[{kind, start_time_myr, end_time_myr, cell_id, plate_id, other_plate_id, packet_id, boundary_edges:[ids], area_delta_m2, volume_delta_m3, birth_moment_delta_m3_myr, support}]`. `packet_id` is the created cohort ID for source events, otherwise null. `support` is null for unresolved events, otherwise `{edge_id, plate_a, plate_b, fraction_contrast, relative_flux_m2_per_myr, oriented_relative_flux_m2_per_myr}`. Explicit kinds distinguish creation/removal, supported continental deformation, local thinning-limit encounters (`continental_breakup`) and unresolved extension/compression. Breakup markers do not create new plate IDs or count global rifts. No unresolved correction may be counted as a proven geological mechanism.

`final_allocations`: `[{cell_id, contents:[[packet_id, area_m2, volume_m3, birth_moment_m3_myr]]}]`. Detailed allocations are serialized for the final epoch; per-cell summary fields and global packet totals cover every recorded epoch. This avoids serializing dense mixtures for every frame while preserving the final inspectable material state. Prefix runs can independently audit intermediate allocation states.

## Native adapter and view

Add `StartGlobalCompile(Recipe="mixed", Seed="1847", Subdivisions=1, Steps=20, DtMyr=1)` to the existing toolset. Reuse status/result/cancel and the single latest-job slot. Global output parsing, validation and immutable render-data preparation run on the worker. Start/status calls do not build a mesh or parse large JSON on the game thread.

The renderer consumes only validated geometry and cached snapshot cells/boundaries. Add bounded `ShowGlobe(jobId, snapshotIndex, mode)`, `ScrubGlobe(displayId, snapshotIndex, mode)`, `GetGlobeStatus`, `ClearGlobe(displayId)` controls. Mode is plate, age or thickness. Tie each display to its exact job/recipe; clear the owned display when a new compilation starts so stale output cannot masquerade as current. Reject PIE, invalid indices/modes, stale IDs and non-global results. Clear/shutdown/world changes affect only the owned transient diagnostic actor and its viewport overrides.

Use a transient editor-only actor, procedural triangle colors and an emissive vertex-color material, with collision disabled. Duplicate render vertices per cell, retain outward winding and apply the same explicit linear color conversion on create/update. Boundary overlays must follow the actor's transform and remain depth-tested. Display scaling must be explicit in status/Details; this small inspection globe is not an Earth-scale terrain/collision renderer.

Provide native Details controls for snapshot/mode and playback of recorded snapshots, plus focus/reset where helpful. Playback changes the displayed recorded epoch; it never advances the compiler. Preserve existing editor content, dirty state, scene selection/camera ownership rules and all persistent map/material assets. Capture first/middle/final epochs, at least two views and data modes with recorded render revisions and camera state.
