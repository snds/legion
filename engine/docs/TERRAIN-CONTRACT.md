# Regional terrain hierarchy contract — version 1

Status: frozen for the phase-four implementation wave, 2026-09-12. Changes require an explicit coordinator record and notice to all workers. The source remains the phase-three piecewise-linear surface. Units below are source metres unless stated otherwise.

## Source and bounds

`TerrainSource` contains `region_recipe_id`, `snapshot_index`, `time_years`, `resolution`, `width_m`, and row-major `ground_z_m`. Resolution is 16, 32 or 64 quads; width is 8000..64000 m; snapshot index 0..32 and time 0..8000 years. Heights are finite in [-20000,20000] m. The ID matches `fnv1a64-` plus 16 lowercase hexadecimal digits. There are exactly (N+1)^2 heights. Source coordinates are x=(i/N-0.5)*width, y=(j/N-0.5)*width. Source node ID is j*(N+1)+i. Every original cell uses [a,b,d], [a,d,c], with a southwest, b southeast, c northwest, d northeast; positive XY area.

Public C++ API lives in `planet/terrain.hpp` and accepts this source directly, plus a helper extracting it from `CatchmentHistory` without modifying the history. It offers build, emitted-surface query, source-surface query, JSON serialization and source text serialization. Concrete C++ names may be chosen by the implementor and documented in the header; JSON and CLI names below are fixed.

CLI: `planet-core compile-terrain --source PATH [--selection coarse|mixed|finest|error] [--max-error-m NUMBER] [--pin-east-m NUMBER] [--pin-north-m NUMBER] [--pin-radius-m NUMBER]`. Defaults: mixed, 10 m, 0, 0, 0. Unknown/duplicate/missing options, incomplete numbers, nonfinite values and invalid source files fail with nonzero exit and no partial JSON. Maximum input is 512 KiB and output 8 MiB. No external dependency is needed to read the deliberately narrow source transfer format:

```
planet-terrain-source-v1
fnv1a64-0123456789abcdef
SNAPSHOT_INDEX TIME_YEARS RESOLUTION WIDTH_M
HEIGHT_0 HEIGHT_1 ... HEIGHT_LAST
```

Whitespace separates numbers; exactly the required count and no trailing non-whitespace token are accepted. Source text and JSON write double values with round-trip precision. File bytes are an implementation transfer format, not a replacement scientific recipe. The enclosing native job retains the full original region provenance and checks every transferred height against its validated cache.

Canonical hash encoding clarification (before implementation): `g17(v)` is classic-locale general decimal formatting with 17 significant digits, no padding, and zero (including negative zero) written `0`. Canonical source text is the magic plus newline, ID plus newline, then `snapshot_index time_years resolution width_m` plus newline with single spaces, then each height on its own newline. Integers are ordinary unsigned decimal; real values use g17. Source ID hashes those UTF-8 bytes. Revision ID hashes, in this exact order, each followed by newline: source ID, topology version, selection, g17(max_error_m), g17(pin_east_m), g17(pin_north_m), g17(pin_radius_m). This fixes cross-language identity reconstruction without treating FNV as cryptographic proof.

## Hierarchy and parent relation

Every logical tile contains 4×4 regular quads. A tile key is `L<level>-X<x>-Y<y>`, with root L0-X0-Y0 and level increasing toward detail. At level L its finest-grid span is N/2^L and step is span/4. Maximum level log2(N/4), at most 341 hierarchy records and 256 selected leaves. Canonical ordering is (level,y,x); cells are row-major, polygons counterclockwise. Hierarchy records cover every possible tile.

Each record contains 25 canonical lattice source-node IDs and 25 `parent_residual_m` values. At root residuals are zero. Otherwise residual = exact source height minus the canonical unstitched parent's triangle interpolation at that node. This relationship never depends on current neighbor detail or stitch state. Tile ID is locally unique; full identity is source content ID + tile key + topology version. Hashes are deterministic FNV-1a64 identifiers, explicitly not cryptographic attestations; evidence uses SHA-256.

## Selection

`coarse` selects root; `finest` selects all maximum-level tiles. `mixed` splits the root, then recursively splits only the child containing the southwest domain corner to maximum level, before balance. `error` recursively splits a tile if its conservative maximum over all valid stitch-mask errors exceeds `max_error_m`. This bound need not be monotonic; recurse based on each tile's own bound, not an assumed parent relationship. Max error input is finite 0..40000 m.

A positive `pin_radius_m` (at most width) forces every leaf whose closed square intersects the closed source-space disk `(pin_east_m,pin_north_m,radius)` to maximum level. Pin center must lie inside the domain even when radius is zero. A zero radius disables pinning. Pin refinement applies to every selection preset; request fields remain part of revision identity even if they do not change selected triangles. Balance edge-adjacent leaves by splitting their coarser neighbor until their level difference is at most one. Point-only adjacency does not require balance. Refinement is deterministic and bounded by the finest hierarchy.

Balance follow-up clarification: every newly exposed child is checked against the error and pin predicates before it becomes a leaf; repeat balance and refinement to a fixed point. A child's error can exceed its parent's, so a balancing split cannot bypass the error budget. Independent regression: N32 source is zero except node (6,6)=+1 and (5,6)=-1, budget 1.1 m, pin center (1000,-10000) m/radius 1 m. Root and southwest level-one errors are 1 m; balancing exposes level-two L2-X0-Y0 with actual mask-zero error 1.5 m. That child must refine. Initial 90-check oracle runs did not exercise this case and remain preserved as limited initial evidence.

## Explicit stitching

For each leaf, mask bits 1=south, 2=east, 4=north, 8=west indicate an edge adjacent to finer leaves. Ordinary cells keep [a,b,d], [a,d,c]. If a boundary cell touches a marked edge, insert that edge's source midpoint in the ordered boundary polygon and fan from its source-grid center. The center and edge midpoints exist because stitched cells have step at least two. A cell touching two marked edges has both midpoints in the same fan. Finest cells can only have mask 0. No skirt, duplicate coincident seam strip, bilinear height, invented vertex or arbitrary normal displacement is allowed.

Deduplicate selected vertices globally by source node ID; order them ascending. All internal edges have exactly two triangle incidents with opposite directed traversal. Exterior edges belong only to the patch perimeter. No T-junction or overlapping triangle interior is allowed. Positive triangle areas sum to width². Each tile's triangle range is contiguous; selected tiles use canonical hierarchy ordering. Report actual topology counts and masks.

## Error definition and measurement

Approximation error is max absolute vertical height difference between an emitted piecewise-linear tile and the original finest triangles over the tile's XY footprint. Intersect emitted/source triangles in integer grid coordinates, evaluate the difference at every overlay polygon vertex, and take the maximum. The difference is affine on each intersection polygon, so this includes its extrema. A test using only original grid nodes is inadequate.

Store `mask_error_m[16]` for every coarse tile; finest entries are zero. Invalid finest masks are never selected. Each value is a conservative bound with explicit roundoff margin `error_margin_m = 1e-8 + 1e-12*max(abs(source heights))`; a geometrically exact surface may report zero if equality is established, otherwise retain the margin. `max_error_m` on a tile is max(mask_error_m). Selected error is its actual mask value. Error selection must satisfy requested error plus the explicit margin; exact zero budget resolves to the original topology when needed. Report global selected error as the maximum selected tile value.

Required trap: on a 3×3 source grid with row-major heights [-1,0,0,-1,1,-1,0,-1,0], a center fan to the four outer corners differs by at most 1 at all source nodes but by 1.5 at (0.5,1.5). The overlay primitive must detect 1.5. Also test planes, omitted spikes and alternating saddles. Public test utilities may expose the overlay primitive independently of the production N bounds.

## JSON output

The envelope is an object with these mandatory fields (additional diagnostics may be added):

- `schema_version`: `planet-terrain-v1`; `topology_version`: `regional-quadtree-stitch-v1`; `core_version`.
- `source_id`: FNV of canonical complete source text; `revision_id`: FNV of source ID, topology version and the complete selection request serialized deterministically. Both use the `fnv1a64-` prefix.
- `scope`: `bounded regional source approximation; no added physical detail`.
- `source`: all `TerrainSource` fields above, including complete original `ground_z_m` for independent reconstruction.
- `request`: `selection`, `max_error_m`, `pin_east_m`, `pin_north_m`, `pin_radius_m`.
- `error_margin_m`, `max_error_m` (actual selected bound), `max_level`.
- `hierarchy`: objects with `key`, `level`, `x`, `y`, `span`, `step`, `parent_key` (empty string for root), `node_ids` (25), `parent_residual_m` (25), `mask_error_m` (16), `max_error_m`.
- `vertices`: objects with `node_id`, `grid` [i,j], `position_m` [east,north,height].
- `triangles`: arrays [vertexIndex0,vertexIndex1,vertexIndex2].
- `triangle_tiles`: one selected-leaf index per triangle.
- `leaves`: objects with `key`, `level`, `x`, `y`, `span`, `step`, `edge_mask`, `first_triangle`, `triangle_count`, `error_m`.

Exact native field types and bounds are checked before publication. JSON is deterministic, finite and newline-terminated by the CLI. Native output bytes must equal a direct invocation for the same source/request. Source/history immutability is separately checked.

## Query semantics

Source queries retain phase-three triangle ownership and normals. Emitted queries return actual emitted triangle index, leaf key, source-node IDs, barycentric weights, position and face normal, plus revision/source identity and source-reference height/error. If a point lies on multiple faces, choose the lowest canonical triangle index using a declared 1e-10 grid-space barycentric tolerance. Reject nonfinite/outside queries without clamping. Finest queries equal original source geometry; face IDs need not use the phase-three global numbering because tile ordering differs.

The native actor maps source positions to (100*east, -100*north, 100*height) centimetres, with the same corrected triangle winding as phase three. Inspection translation is (0,0,10000000) cm, unit actor scale. Query and trace results disclose the actual transform and reject unsupported actor scale/rotation edits. Source-space preparation uses doubles; uploaded vertices and Chaos use float quantization. Real collision position must agree with the displayed float triangle surface within 0.02 m, not necessarily the finest source. Query actual uploaded CPU buffers rather than silently querying the input doubles.

## Native interface and publication

Use a separate terrain toolset/class to preserve all earlier tools. Expose bounded `StartTerrainBuild(regionJobId,snapshotIndex,selection,maxErrorM,pinEastM,pinNorthM,pinRadiusM)`, `GetTerrainBuildStatus(jobId)`, `GetTerrainBuildResult(jobId,offset,maxChars)`, `CancelTerrainBuild(jobId)`, `ShowTerrain(jobId,mode)`, `GetTerrainStatus(displayId)`, `QueryTerrainSurface(displayId,eastM,northM)`, `TraceTerrainSurface(displayId,eastM,northM)`, and `ClearTerrain(displayId)`. Names are fixed; return strings follow existing JSON result conventions. Paged result maxChars 32768. Supported modes: elevation, detail, error. Native Details offer these modes and explicit Focus Terrain; they do not initiate expensive work from a property setter.

Start captures the exact completed regional cache and serializes the selected source. An additive internal C++ bridge may expose the cache and provenance to the terrain toolset, never as a remotely callable UObject helper. A dedicated terrain worker launches the fixed Release executable, validates JSON and prepares all render/query buffers outside the game thread. One preparation job slot, 30-second deadline, 8 MiB output cap, identity-aware cancellation. Reject starts while an accepted preparation or collision cook is still active. Capture immutable inputs; workers never access UObjects or viewport pointers. Existing compiler jobs may proceed separately; terrain provenance stays captured.

Show creates or reuses one transient diagnostic actor and starts one owned `UBodySetup::CreatePhysicsMeshesAsync` cook on the game thread. Render PMCs have collision disabled. A narrow collision component implements `IInterface_CollisionDataProvider`; active and pending body setups have safe UObject lifetimes. Pending setup is never returned by GetBodySetup during registration. The old complete revision stays visible and queryable until the successful pending cook has valid triangle geometry. Publication updates rendering, body setup/physics state and query identity in one serialized game-thread operation. Failure, cancellation or stale callback cannot publish. A pending initial show may have no active geometry. Busy replacement is explicitly rejected; no background queue grows.

Trace uses the actor's actual collision component and a bounded vertical ray covering the patch's declared height range; return real hit/no-hit, world and source positions, face index where meaningful, active revision and collision revision. It is not a fabricated CPU surface response. Batched tooling may issue at most 256 actual traces in one bounded call if needed for 10,000-probe validation; retain per-probe data and timing. No timer, performance or physics claim may be inferred from a successful cook callback alone.

World cleanup, Clear, module shutdown and source/job expiration semantics are tested. Clear invalidates publication generation before destroying owned components. Finishing cooks cannot resurrect displays; retain pending objects safely until callback or engine-safe teardown. Ordinary show/status/query/mode changes preserve editor camera/selection and never dirty assets. Only explicit focus changes camera. Native geometry preparation/cook/application timings and peak counts are retained as observations, with no invented frame-budget pass.

## Acceptance and retained limits

An independently authored oracle validates the mathematical contract, masks, parent residuals, selected bounds and at least 10,000 distinct near-surface native probes over coarse/mixed/finest/error selections, several snapshots, seams/corners/diagonals and negative ground. Retain maximum/percentile native disagreement, real misses, actual uploaded geometry and collision revision IDs. Planted defects include a changed seam height, missing face, wrong winding, understated error, wrong source/snapshot, stale collision identity, wrong transform and bilinear substitution.

Capture coarse/mixed/finest plus seam/corner closeups, before/after replacement states and pinned detail. Inspect original pixels independently with full metadata. A screenshot cannot prove topological closure or collision correctness; numerical closure cannot prove visual absence of seams. Discrete transitions, no cube-face boundaries, no continuous camera selector/geomorphing, no cache/streaming stress, no new scientific resolution and no original photographic acceptance remain explicit.
