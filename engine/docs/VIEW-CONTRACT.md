# Regional camera selection contract — version 1

Status: frozen before the phase-five implementation wave, 2026-09-12. Coordinator changes require a recorded amendment and notice to all workers. Phase-four `TERRAIN-CONTRACT.md` continues to own source samples, hierarchy, stitches, vertical error, native mapping and actual collision. This is an additive camera/partition contract.

## Source, numeric profile and view

Use the same immutable TerrainSource, source ID and 16/32/64-quad bounds. No added samples. C++ requires IEEE binary32 (`is_iec559`, sizeof(float)=4, digits=24), IEEE binary64, default FE_TONEAREST and no fast-math; reject a changed rounding mode. Native upload remains float32 centimetres with source mapping (100*east,-100*north,100*height). Source and camera inputs use metres.

A view contains `position_m[3]`, `right[3]`, `up[3]`, `forward[3]`, integer `viewport_width`, `viewport_height`, `focal_x_px`, `focal_y_px`, `principal_x_px`, `principal_y_px`, and `near_m`. Each position coordinate has magnitude at most 1e8 m. Basis vectors are finite, unit length and orthogonal to 1e-6, with right cross up = -forward to 1e-6. Preserve the supplied basis; do not silently normalize it. Width/height are 64..8192. Focals are 1..1e7 pixels. Principal coordinates are finite in [-16384,16384]. Near is 1e-4..1e4 m.

Camera-space q=(dot(right,p-position), dot(up,p-position), dot(forward,p-position)). Ideal pixel projection in the constrained output rectangle is (principal_x+focal_x*q.x/q.z, principal_y-focal_y*q.y/q.z). A point at/before the near plane is not assigned a finite visible correspondence. Principal-point offsets cancel from displacement bounds but remain in the view/plan identity and metadata.

Policy fields: `target_error_px` finite 0.01..64 (default 1.5), `merge_ratio` finite 0.1..0.95 (default 0.7), `pin_radius_m` finite 0..source width (default 0). Pin disk is centered at the camera's source east/north, including when that center lies outside the region; do not clamp it. Zero radius disables pinning. Positive radius forces every intersecting closed tile square to finest. No predicted trajectory in this version.

Previous selection is either empty (`previous_source_id` empty and no `previous_leaf_keys`) or a complete canonical balanced partition with exactly matching source ID. At most 256 unique keys, canonical (level,y,x) order. Reject a wrong source, missing coverage, overlap, duplicates, out-of-range keys, malformed spellings, unsorted keys or non-2:1 balance. There is no hidden process-global selection state in the portable API.

## Explicit partitions and identity

Extend TerrainRequest with a `partition` selection and canonical `leaf_keys`. This mode requires max_error_m, pin_east_m, pin_north_m and pin_radius_m all zero; those fields are not another selection policy. Other four modes require an empty leaf_keys list and retain their prior canonical encoding and output shape. Add `request.leaf_keys` only for partition JSON. Build validates coverage/balance before emitting existing stitches, vertices, triangle IDs and errors. Public mutable objects are never validation tokens.

For partition mode, geometry revision hashes exactly: source ID newline, topology version newline, `regional-partition-v1` newline, each canonical leaf key plus newline. Thus the same source and partition share geometry revision regardless of camera or hysteresis history. The four existing presets keep their old revision encoding. Geometry equality is not inferred solely from triangle count.

A separate plan ID hashes source ID newline, `regional-view-v1` newline, the canonical view transfer below (without its magic and source-ID line). FNV IDs remain non-cryptographic; evidence uses SHA-256. Serialization uses phase-four g17 and integer rules. Preserve previous source/keys in the plan ID because they affect hysteresis.

## Conservative projected correspondence bound

Precompute a catalog for every hierarchy tile from ALL finest-grid source nodes within its closed square, including possible stitch centers and edge midpoints. The source AABB is the tile's source XY square and minimum/maximum of every source height, never only its 25 coarse nodes. Piecewise-linear source and all selected source-node triangles stay inside it.

For each source axis j, compute the maximum absolute per-node upload displacement `abs(double(float32(100*p_j))/100-p_j)`. The sign reflection of north does not change the absolute error. Conservatively pad each maximum by `quant_pad_j = 1e-10 + 1e-12*max(1,max_abs_source_coordinate_j)` metres; call the resulting bound Q_j. These explicitly positive arithmetic pads are part of the bound, including geometrically exact fixtures. Expand the source AABB by Q on each side. A same-barycentric point's upload displacement is a convex combination of vertex displacements and is componentwise bounded by Q.

Transform the expanded box's eight corners to camera coordinates. Let `depth_pad_m = 1e-8 + 1e-12*max(1,abs(view.position_m components),abs(expanded source-box coordinates),abs(transformed corner coordinates))`. Let d=min corner depth minus depth_pad, D=max corner depth plus depth_pad.

If D < near_m, this tile is entirely behind the near plane and its visible error bound is 0 (`behind_near`). Equality is not hidden. If d <= near_m, return null with reason `near_intersection`; never serialize infinity or treat an unresolved finest tile as automatic success. No side-frustum or far-plane culling is performed. The full source footprint remains triangulated even when a tile is behind the view.

Otherwise, for each source axis j, define

    K_j = max over box corners c of hypot(
        focal_x * (right_j - forward_j * c.x/c.z),
        focal_y * (up_j - forward_j * c.y/c.z))

Pad each K_j by `1e-10*(1+max(focal_x,focal_y))*(1+max_corner(abs(c.x/c.z),abs(c.y/c.z)))`. Use the explicit outward-rounding order in the frozen field appendix below. Given conservative vertical error e, the bound is

    B = (Q_x*K_x + Q_y*K_y + (e+Q_z)*K_z) / d
    bound_px = nextafter(B*(1+1e-12)+1e-9, +infinity)

Use the tile's maximum over all stitch masks for selection and its actual selected mask for committed reporting. Report numerical pads and quantization separately from the physical approximation.

Why it bounds: slopes inside a positive-depth convex box are convex combinations of corner slopes; the directional projection numerator norm is convex. K_j/d bounds the projection Jacobian along axis j. Move from the original source point vertically to the double approximation, then along X/Y/Z to the uploaded barycentric point. Every intermediate point lies in the expanded box; integrating each derivative and applying the triangle inequality yields the sum above. This is a geometric correspondence bound under the recorded pinhole projection, not a GPU rasterization, occlusion, lighting or temporal-image bound.

Finest may still have a positive upload/roundoff floor or near-plane uncertainty. Report `within_budget=false` and `resolution_limited=true` if refinement cannot meet the target. Do not invent source detail to make a request pass.

## Deterministic selection and hysteresis

Recursively evaluate root and children. `was_split(tile)` means a previous committed leaf is a strict descendant of the tile. Split a non-finest tile if pinned, unbounded/near, B > target, or (was_split and B > merge_ratio*target). Equality at the merge threshold permits coarsening. Empty history is cold selection. Behind-near tiles can remain coarse unless pinned.

Balance edge neighbors by splitting the coarser tile until level difference <=1. EVERY newly exposed child reapplies the same pin/error/hysteresis predicates. Repeat to a fixed point; bounds need not decrease in children. Build the exact canonical selected partition using phase-four stitches. Report per-tile catalog and bound diagnostics, selected worst bound/leaf, finite/near reasons and resolution-limited status. Tie-break worst leaf canonically. An aggregate bound is null if any selected tile is near/unbounded; otherwise it is max selected bound. Budget result depends on the current committed partition and current view, independently of whether work is pending.

A separate public evaluation operation measures any validated committed partition under a supplied view without changing its selection. Native observation uses this to report the surface that is actually committed.

## Portable interface and transfer

Add `planet/terrain_view.hpp` with typed view, policy/history, catalog, plan and bound/evaluation types; concrete C++ names may be chosen and documented by the core implementor. Provide parse/serialize view request, plan/build, evaluate a committed partition, and ideal point projection. Preserve old source/query APIs. Rebuilding and serializing a plan must validate all mutable request, catalog, bound, identity and nested mesh fields.

CLI: `planet-core compile-terrain-view --source PATH --view PATH`. Unknown/duplicate/missing flags and malformed/trailing/nonfinite fields fail with nonzero exit and no partial JSON. View file <=64 KiB, source <=512 KiB, output <=8 MiB. View transfer, with every row newline-terminated and single spaces in canonical serialization:

    planet-terrain-view-v1
    SOURCE_ID
    POSITION_E POSITION_N POSITION_UP
    RIGHT_E RIGHT_N RIGHT_UP
    UP_E UP_N UP_UP
    FORWARD_E FORWARD_N FORWARD_UP
    WIDTH HEIGHT FOCAL_X FOCAL_Y PRINCIPAL_X PRINCIPAL_Y NEAR_M
    TARGET_PX MERGE_RATIO PIN_RADIUS_M
    PREVIOUS_SOURCE_ID_OR_none
    PREVIOUS_COUNT
    LEAF_KEY_0
    ...

Input accepts ordinary whitespace between tokens; exact required count and no trailing token. The source ID must match the complete source. Previous count zero requires `none`; positive count requires the exact current source ID.

JSON envelope: `schema_version=planet-terrain-view-v1`, `view_version=regional-view-v1`, core_version, source_id, plan_id, scope, complete `view`, complete `policy` (target_error_px,merge_ratio,pin_radius_m,previous_source_id,previous_leaf_keys), `catalog` (canonical tiles with source bounds and upload bounds), `selection` (canonical leaf keys, selected per-leaf bounds/reasons, aggregate bound_px/worst_leaf/within_budget/resolution_limited), and `terrain` (full validated partition TerrainMesh). Numeric arrays are finite; only explicitly unbounded bound_px fields are null. Native captures both plan and geometry identities, and actual output must match a direct Release invocation byte for byte.

## Native controller

Add bounded StartTerrainTracking(displayId,maxErrorPx=1.5,mergeRatio=0.7,pinRadiusM=0), GetTerrainTrackingStatus(trackingId), StopTerrainTracking(trackingId), GetTerrainTrackingLog(trackingId,offset,maxChars). Page cap 32768. Bind to an existing complete supported terrain actor, its immutable retained source/snapshot and one perspective editor viewport/world. Do not recapture the source through the latest regional job on each update. Source job expiration does not invalidate an owned immutable source.

A narrowly filtered FSceneViewExtension observes BeginRenderViewFamily for the bound viewport/world and a supported single perspective view. UE updates render proxies before this callback. Record this as a render submission, never a GPU completion or presentation. Use FSceneView GetViewRight/Up/Direction, ViewMatrices.GetViewOrigin, the actual initialized unjittered projection as clarified by native amendment 1 below, UnscaledViewRect and NearClippingDistance. Convert positions/basis through the actual supported native/source mapping. Derive focal and principal coordinates from the actual projection matrix and final constrained output rectangle. Reject unsupported/stereo/orthographic projections; do not infer intrinsics from ViewFOV or call CalcSceneView manually. Record the matrix, rectangle, frame IDs and observation time for independent calibration.

Scheduling is separate from observation: an owned editor ticker consumes cached actual views and completion signals. Admission interval at least 0.2 s. One preparation OR cook may run; there is only one coalesced newest desired descriptor. Cheap catalog/partition/error evaluation may run on the game thread (at most 341 tiles), while source serialization, external compilation, complete validation and mesh preparation stay off-thread. The catalog is derived once outside the game thread and immutable. Keep phase-four deadline, pipe, output and cook ownership bounds.

Session/source generation is distinct from camera sequence. A newer observed view updates desired state but does not cancel an accepted same-session operation. This prevents starvation. After publication, evaluate the newest view against the committed partition. Same source/partition means no new preparation or cook; changed camera metadata alone does not create geometry. Hysteresis uses the actually committed partition, not an uncommitted plan.

Stop invalidates session publication and cancels accepted preparation/cook, retaining the complete active surface. An uncancellable cook occupies the single slot until drained. Clear, PIE, viewport/world/actor loss, unsupported projection or transform violation also stop safely. Do not silently bind a different viewport. Mode and explicit Focus remain available. A newer explicit mode choice must survive a pending geometry publication. Legacy manual build/replacement rejects while tracking owns the pipeline; Clear stops tracking first. No ordinary call waits for a worker/cook or pumps the game thread.

Status/log distinguishes observed camera sequence, accepted plan/camera, desired plan/partition, committed source/geometry/collision, pending operation, current-view error, within_budget, resolution_limited, observation age, last publication age and continuous over-budget interval. No fresh observation means no fresh readiness claim. Include preparation/cook/application times, starts/publications/reuses/coalescing counts and bounded queue cardinalities. Keep at most 256 submission rows plus an explicit dropped-record count; retain selected keys and enough view/bound metadata to reconstruct observations. No unbounded telemetry or cached revision list.

Actual Details expose explicit Start/Stop Following controls using the active source and default policy; current state is inspectable. They do not move the camera, change realtime/background throttle settings, dirty assets or save a map. Policy edits take effect at the next explicit start unless a separately specified bounded update is implemented and tested; do not imply live changes silently.

## Independent fixtures and executed evidence

Freeze an independently authored oracle before new implementation access. Check old preset identities/shape, explicit partition corruption, wrong previous source, hysteresis boundaries, balance fixed point, arbitrary-width X/Y quantization, positive/negative binary32 half-ULP heights, off-axis motion, changed aspect/focal/principal point, near equality/inside/behind cases, zero vertical-error upload floor, forced finest unmet state and immutable replay. At least 10000 independently projected source-to-uploaded corresponding points over diverse sources/views must be bounded. Planted defects include underestimated off-axis error, omitted XY quantization, nearest-depth clamping, false finest-ready, wrong basis/source, stale previous partition and geometry ID tied to camera movement.

Trap: camera-space q=(1000,0,1000), vertical direction=(0,0,-1), delta=1, focal_x=1000 yields displacement 1000/999 pixels; naive focal*error/depth gives 1 and understates it. Arbitrary width 41943.0425 m creates near-half-ULP uploaded XY coordinates even on a plane. Reuse the phase-four nonmonotone balancing fixture under a view/target that exposes its larger child bound.

Native tests and actual live paths cover a stationary view, approach and retreat, threshold jitter, rapid cuts faster than readiness, aspect/focal changes, immutable source after region-job expiry, latest mode while pending, stop during preparation/cook, Clear/world cleanup/PIE and invalid transform. Retain at least 100 actual render-submission records and ten geometry publications with explicit unmet durations, no starvation/queue growth and stationary no-recook evidence. Across replacements retain at least 2000 actual collision hits against uploaded triangles within 0.02 m, with consistent identities. Existing portable/global/regional/terrain and native regression suites still pass.

Save original-resolution before/pending/after and near/far/transition views plus a timestamped ordered capture sequence. Independently inspect every delivered sequence frame or an explicitly exhaustive bounded sequence. Report visible popping and readiness lag honestly; no smooth-transition criterion is closed by still images. A finite regional source, no side culling, padded bounds and camera paths selected for testing are not a global streaming, whole-planet traversal, photographic or frame-performance acceptance.

## Frozen JSON field appendix — preimplementation clarification

Added during the final design gate on 2026-09-12, before any phase-five writer or oracle freeze. Required keys below are exact. Unknown optional diagnostic keys may be added, but required fields cannot be renamed or reinterpreted. All vector arrays have three finite numbers; keys are strings; booleans are JSON booleans. Canonical arrays use the hierarchy's (level,y,x) order.

`view` has exactly the view field names listed above: position_m, right, up, forward, viewport_width, viewport_height, focal_x_px, focal_y_px, principal_x_px, principal_y_px, near_m. `policy` has target_error_px, merge_ratio, pin_radius_m, previous_source_id (empty string when no history), previous_leaf_keys (string array).

Each `catalog` entry has:

- `key`: hierarchy key.
- `source_min_m`, `source_max_m`: unexpanded source AABB.
- `upload_error_m`: raw per-axis maximum absolute float upload displacement.
- `quantization_pad_m`: the specified per-axis arithmetic pad.
- `upload_bound_m`: outward-rounded raw upload error plus pad (Q).
- `expanded_min_m`, `expanded_max_m`: source AABB expanded outward by Q.

`selection` and the serialized public committed-partition evaluation use the same object shape:

- `leaf_keys`: canonical selected/committed keys.
- `leaves`: one bound record per key, in the same order.
- `bound_px`: maximum finite leaf bound, or null if any leaf is unbounded.
- `worst_leaf`: first canonical leaf attaining the maximum, or first canonical unbounded leaf.
- `within_budget`: true iff every selected bound is finite and <= target_error_px. This is conservative certification; false does not prove measured displacement exceeds the target.
- `resolution_limited`: true iff at least one actually selected finest leaf has null bound or bound > target_error_px. This states that the failing selected leaf cannot be refined further. A coarse-only unmet partition has false; that is not a promise refinement will succeed. Do not infer impossibility over all alternate partitions: bounds are nonmonotone.
- `pin_satisfied`: true iff pinning is disabled or every selected leaf intersecting the camera-centered closed pin disk is finest. Keep this separate from within_budget; expose no overall ready=true unless both and observation freshness hold.

Each bound record has `key`, `approximation_error_m` (the actual selected stitch-mask vertical error including the inherited error margin), `depth_pad_m`, `depth_min_m` (d), `depth_max_m` (D), `projection_factors_px` (the three padded, outward-rounded K values), `projection_pad_px` (the scalar pad added to each K), `bound_px`, `reason` (exactly finite, behind_near or near_intersection), `within_budget`, and `resolution_limited` with the same leaf-local meaning. For behind_near or near_intersection, unused projection_factors_px is [0,0,0] and projection_pad_px is 0; only bound_px may be null. Behind-near bound is 0 and within_budget true. Selection predicates use the all-mask error; selected/evaluation records use the actual mask, as already specified.

A plan's required top-level keys are schema_version, view_version, core_version, source_id, plan_id, scope (nonempty explanatory string), view, policy, catalog, selection, terrain. The portable interface also serializes the evaluation object above without reconstructing a new selection. A validated immutable catalog may support bounded repeated evaluations; accepting a public mutable catalog must revalidate it, not treat its mere type as proof.

Native log paging freezes one bounded immutable snapshot at offset zero and retains it for later pages. Return snapshot identity, total length and offsets; subsequent pages must describe that snapshot even if new render submissions arrive. Retain at most one such snapshot (<=8 MiB), plus the <=256 live rows, with dropped count. Restarting at offset zero replaces the snapshot. This adds no revision queue.

Outward-rounding order is exact: compute raw upload_error_m and quantization_pad_m with ordinary binary64 arithmetic, then Q=nextafter(raw+pad,+infinity). Each expanded_min is nextafter(source_min-Q,-infinity) and expanded_max is nextafter(source_max+Q,+infinity). Transform those corners with ordinary binary64 dot products, derive depth_pad_m as specified, then d=nextafter(minDepth-depthPad,-infinity) and D=nextafter(maxDepth+depthPad,+infinity). Each K is nextafter(maxCornerHypot+projection_pad_px,+infinity). Compute B with ordinary binary64 operations and apply the specified final nextafter(B*(1+1e-12)+1e-9,+infinity). No additional nextafter is required on raw maxima or pad scalars. Independent implementations may allow a small stated arithmetic tolerance when checking these diagnostic numbers, while actual projected correspondence must remain bounded.

## Native amendment 1 — projection initialization timing (2026-09-12)

The first actual native run rejected both a normal editor perspective view and the standalone view fixture; the fixture then dereferenced an unavailable result and crashed. Keep that run in evidence/phase-5/native-initial-crash. Independent review by terrain_core and terrain_native_review found an installed UE5.8 timing fact missed in the preimplementation API review: FViewMatrices defaults ViewToClipNoAA to identity (SceneView.h:335), Init fills ViewToClip (SceneView.cpp), and the renderer calls SaveProjectionNoAAMatrix later in visibility initialization (SceneVisibility.cpp:5205), after BeginRenderViewFamily. Reading the uninitialized no-AA slot at the chosen callback is incorrect.

At the bound BeginRenderViewFamily callback, require zero actual TemporalAAProjectionJitter and use the initialized current ViewToClip matrix. A local copy of FViewMatrices may call SaveProjectionNoAAMatrix and then GetViewToClipNoAA to name that same matrix; never mutate the renderer's view. Retain raw projection_source and temporal_aa_jitter metadata. Reject an already jittered or unsupported projection. Mono detection uses the engine's semantic IsStereoEyeView predicate, alongside the existing single-view/viewport/world filter, rather than assuming a numeric eye index defines projection type.

This changes only acquisition of the actual unjittered projection at the installed engine callback. Camera transfer, numerical bound, portable JSON, source/partition identities and the independently frozen projection oracle are unchanged. Tests must guard failed prerequisites and return a reported failure instead of dereferencing a missing capture result. The coordinator approved this correction within the authorized phase-five scope before the follow-up native implementation.

## Native amendment 2 — bounded camera-path evidence driver (2026-09-14)

The first live run proved that changing the editor camera does not itself cause a background viewport submission; freshness correctly expired. A follow-up that forced `CaptureViewport` after every change retained 96 actual submissions, 13 geometry publications and 3328 real collision probes, but PNG encoding and MCP transfer made each cut slower than preparation/cook. It therefore could not exercise changed camera submissions while accepted work was pending. Preserve both unsuccessful runs as timing evidence.

Add a bounded, asynchronous editor camera-path driver for executed evidence: `StartTerrainCameraPath(trackingId,posesJson,intervalMs=30)`, `GetTerrainCameraPathStatus(trackingId,pathId)` and `StopTerrainCameraPath(trackingId,pathId)`. Accept one active path with 1–64 rows of `[world_x_cm,world_y_cm,world_z_cm,pitch_deg,yaw_deg,roll_deg]`, at most 32768 input characters, finite positions inside the supported source-view envelope, finite angles in [-360,360], and an interval from 20 to 100 ms. A start returns before changing the camera. An ordinary editor ticker advances at most one pose per tick and requests one draw from the already bound viewport; it does not call the terrain tracking ticker, pump a wait loop, change realtime/background settings, or bind another viewport.

The path belongs to the exact tracking session and viewport. Stop, Clear, active or queued PIE, world/actor/viewport/session loss and a 30-second wall deadline cancel it. Start and every tick reject either ordinary or cinematic/Sequencer actor locks and orbit-camera mode before changing the camera. A busy path rejects. Status retains the path ID, requested/finished/cancelled state, bounded raw request and at most 64 step records with pose index, actual time, tracking sequence before/after and committed revision. Tracking rows created by the path identify `path_id` and `path_pose_index`; final evidence must compare each tagged raw origin and basis with its requested six-number pose. The final camera remains at the last submitted pose so the evidence harness can capture it and restore its own saved camera explicitly. This driver changes only how a test induces actual render submissions; selection, scheduling, readiness and publication remain owned by the existing controller and normal editor ticks.
