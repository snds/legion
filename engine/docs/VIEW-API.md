# Portable view API

The frozen wire format is `VIEW-CONTRACT.md`. The public declarations are in
`core/include/planet/terrain_view.hpp`; the static CMake target is `planet_core`
(`libplanet_core.a`, C++20, exceptions enabled, standard library only).

1. Call `prepare_terrain_view_catalog(source)` off-thread once. It validates and
   copies the source, computes the complete hierarchy and quantization catalog,
   and returns a copyable `TerrainViewCatalog` with private const shared storage.
2. Fill `TerrainViewRequest{catalog.source_id(), view, policy}`. Camera axes are in
   source coordinates, with right cross up = minus forward. Previous leaf keys
   are the actual committed source-qualified partition, or empty cold history.
3. `select_terrain_view(catalog, request)` returns `TerrainViewDecision` containing
   `plan_id`, `geometry_revision_id`, and `selection` with canonical `leaf_keys`.
   `evaluate_terrain_view(catalog, request, committed_keys)` evaluates the current
   geometry without selecting a replacement. Both operations inspect at most 341
   catalog tiles and validate only the small view/history/partition inputs. They
   do not recompute overlays, copy/serialize source heights or build triangles.
4. Compare geometry identities before accepting heavy work. Equal geometry can
   adopt view metadata without recooking. `terrain_view_request_text` produces the
   fixed view transfer for `planet-core compile-terrain-view --source P --view V`.
5. Off-thread `build_terrain_view` returns a full `TerrainViewPlan`. The plan's
   nested `terrain` is a partition-mode `TerrainMesh`. `terrain_view_plan_json`
   reconstructs all public mutable fields before serialization. Native code can
   validate an external result by comparison with this canonical JSON off-thread.

`TerrainViewEvaluation` and `TerrainViewBound` field names mirror the frozen JSON
appendix. Nullable bounds use `std::optional<double>`; the only reason strings are
`finite`, `behind_near`, and `near_intersection`. `terrain_view_evaluation_json`
re-evaluates the supplied evaluation's partition before serializing it; it never
changes that partition. `project_terrain_point` returns ideal pixel coordinates
or null at/before near. All invalid requests and mutated serializable results
throw `std::invalid_argument`. Changed floating-point rounding mode is invalid.
Moved-from catalog handles also reject access with `std::invalid_argument`;
ordinary copies keep sharing the validated immutable allocation.

Do not use a public mutable result as a validation token. The catalog handle is
the sole privately validated immutable input for repeated native observation.
Keep current evaluation, desired decision and accepted/pending plan distinct.
