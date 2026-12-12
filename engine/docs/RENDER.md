# PlanetCompiler native rendering contract

Owner: Codex / Sean. Updated 2026-09-12. Engine: Unreal 5.8.2 on macOS, Apple M3 Max. The live host uses Epic's official project-local MCP interface; the older AgentBridge capability described by the Unreal corollary skill is not this project's control path.

## Fidelity contract

The completed phase-four contract is **Intent**: make the same regional source inspectable at changing detail, with matching displayed geometry, actual engine collision and committed query identity. Coarse, mixed, finest, error-limited and pinned selections must remain distinguishable, and stitches must not create visible gaps. The completed bounded phase-five addition follows one actual editor view while measuring the committed surface's projected error and readiness lag. Neither phase grants Literal or Spirit equivalence to the photographic and cinematic references preserved in [NORTHSTAR.md](NORTHSTAR.md).

Use a transient editor actor, the exact committed hierarchy triangles and stable vertex colors. The patch uses a declared local metric frame and uniform display scale. No hidden vertical exaggeration, visual-only terrain residual, displaced seam strip, skirt or substituted landing scene is permitted. The parent recipe, epoch, cell, source snapshot, selection and revision accompany every display. Finest detail restores the original source; it adds no physical samples. At 64 quads across 32 kilometres, source spacing is 500 metres.

The separate inspection origin is fixed at Unreal `(0, 0, 10,000,000)` cm, above the starter scene and its cloud layer. This is a display translation, not a source elevation or planetary position. Following the editor camera's downward pitch previously placed the phase-three patch below the scene and yielded unreadable captures. Explicit focus is immediate and uses the actual ground bounds; ordinary show/status/mode changes preserve the camera. Existing scene lighting and assets remain unchanged.

## Terrain technique and publication

Four-quad tiles use explicit midpoint/fan stitches where a neighboring tile is finer. Shared vertices remain exact source-grid samples. Error colors show vertical approximation error against the original finest triangle surface; detail colors show selected tile level. Color changes reuse a committed mesh and initiate no preparation or physics cook.

Terrain preparation and validation run off the game thread. One owned asynchronous Chaos cook uses the same quantized vertices and triangles as the display. The render component itself has collision disabled. Keep the previous complete revision visible and collidable while a replacement is pending; publish render buffers, collision and query identity together only after a current successful cook. Source error can be many metres at coarse detail while collision remains close to that coarse displayed surface. The separate native collision/display gate is 0.02 m, including real world-space hit positions.

Selection/snapshot replacement is discrete. A source-error bound does not imply an imperceptible transition or a pixel-error guarantee. No continuous geomorphing, cube-face stitching, generated microdetail or production traversal is included. Fixed transform guards reject unsupported actor/component edits instead of silently allowing source, render and collision spaces to diverge.

## Camera following and readiness

Explicit Start Following binds one perspective level viewport and the displayed immutable regional source. The observer records actual render submissions; an editor ticker consumes those views and completed work without forcing draws or changing realtime/background throttling. The initialized pre-temporal-AA projection, zero jitter, constrained output rectangle, camera basis, frame IDs and observation time accompany each retained row. These are submission records, not GPU completion or presentation timestamps. The installed-engine projection timing is documented in [VIEW-CONTRACT.md](VIEW-CONTRACT.md#native-amendment-1--projection-initialization-timing-2026-09-12).

Selection uses a conservative projected correspondence bound, including native float upload displacement, hysteresis and an optional finest-detail disk around the observed camera's source east/north position. A changed partition receives a complete preparation/cook/publication; an unchanged partition reuses its existing geometry and collision identity. The old complete surface remains active while newer work is pending. Status evaluates that actual committed partition under the latest observation, so its error can exceed the target during approach or rapid cuts. Near-plane intersection can leave the bound unavailable even at finest resolution.

Fresh readiness requires an observation no older than 500 ms, a supported transform, enabled valid collision with matching identities, an in-budget committed surface and satisfied pin. A stale or stopped observation never reports ready. Stop preserves the complete display and cancels pending publication; mode changes retain the latest explicit choice through publication. Focus Terrain remains an explicit camera action. See the [following runbook](TERRAIN-FOLLOWING.md) for controls and evidence retrieval.

Phase-five visual verification must retain ordered before/pending/after captures and independently inspect every delivered sequence frame. Report actual lag and popping; neither the mathematical correspondence bound nor a passing collision trace establishes image smoothness, antialiasing, occlusion or a sustained frame rate. Live integration and sequence acceptance remain pending; the phase-four image findings below retain their original scope.

## Historical regional display technique

Use bounded procedural geometry and a preloaded engine vertex-color material. Diagnostic colors may be unlit for readable data; they are not calibrated terrain materials. Engine exposure/tonemapping remains part of the captured appearance. Add no GI, volumetric, atmosphere or post-processing feature in this phase. Water geometry depicts the declared reservoir state; flow ribbons depict connectivity/discharge rather than simulated river free surfaces or velocity waves.

Lake water includes only fully wet authoritative triangles and remains a conservative display approximation of the lumped reservoir. Coastal water clips triangles incident to explicit ocean nodes against the declared sea plane; it never extends beyond the exported footprint. The bounded coastal strip may disappear as its receiving nodes fill to sea level. Separate lake/coastal triangle counts expose these cases. This is not a surrounding ocean scene or a geometric proof of lake volume.

Phase-two review exposed editor debug overlays showing occluded rear edges, a background actor-tick dependency and an isolated black first frame. Use ordinary scene depth, the verified editor playback scheduler, and actual native captures after first use. Never substitute a populated color hash for inspection of rendered pixels. Preserve failed captures and disclose residual aliasing/readiness issues.

## Terrain inspection poses and interactions

| ID | View or sequence | Purpose |
|---|---|---|
| T01 | Coarse, mixed and finest at the same source epoch | Distinguish approximation from added source detail |
| T02 | Mixed-detail seam and corner closeups | Stitches remain attached with no visible gaps or displaced strips |
| T03 | Detail and source-error modes, including a top view | Tile selection, pinned finest area and approximation budget are readable |
| T04 | Before/after replacement across several snapshots | Old complete revision remains until the next display/collision revision commits |
| T05 | Actual Details modes and explicit Focus Terrain | Controls recolor/focus the current cached surface without expensive property work |

Capture transforms, dimensions, source snapshot, selection, source/revision IDs and data mode accompany PNGs. Inspect original pixels independently. Actual triangle topology, uploaded buffers and engine traces supply separate evidence: a screenshot cannot prove collision agreement, and numerical closure cannot prove the absence of visible seams. Human visual acceptance remains pending.

The final [independent inspection](../evidence/phase-4/ui-review.json) covers all 12 original 2027×1090 images. Each contains one filled terrain patch; overview/top views retain all four corners, and complementary detail closeups show no visible internal opening or detached strip. Diagnostic colors interpolate across shared vertices and soften exact leaf/error boundaries. Viewport-only images have no numeric legend, so modes, epochs, source identities and pin settings require the retained metadata. Coarse-to-finest relief changes are subtle; static stills do not establish absence of transition popping. Clouds, horizon changes and exterior pixel aliasing remain engine/background effects.

## Historical phase-three inspection poses

| ID | View or sequence | Purpose |
|---|---|---|
| P01 | Entire region obliquely, initial and final | Ground relief, readable catchment and changed surface |
| P02 | Top-down drainage | Connected receivers, explicit coast/lake terminals and no phantom cross-terrain lines |
| P03 | Reservoir/coast close-up | Water support, stored versus spilling state, sediment changes |
| P04 | Opposite oblique view | Winding, occlusion and attachment of overlays |
| F01 | Recorded first/middle/final and data-mode changes | Geometry/state follows exact cached snapshot revisions |
| F02 | Actual native playback start/stop/reset | Editor scheduling and lifecycle, separately from simulated water motion |

Camera transforms, image dimensions, displayed epoch and data mode are recorded with native PNGs. Fine-detail judgments require original pixels or unscaled crops. Automated field checks and human visual acceptance are separate. A small set of interaction samples does not establish motion smoothness or sustained frame rate.

## Absolute bans and acceptance limits

Do not claim generated background terrain, pixel fidelity from resized images, collision from a height query, a global river system from one bounded catchment, or geological truth from budget closure. Keep external compiler work and JSON preparation off the game thread. Do not adjust unrelated world lighting, assets, viewport ownership or persistent maps to improve a screenshot.

The original production triple gate—native reference comparison, complete motion review and measured GPU/frame performance—remains unpassed. Bounded hierarchy/collision acceptance is defined in [INTENT-PHASE4.md](INTENT-PHASE4.md) and [TERRAIN-CONTRACT.md](TERRAIN-CONTRACT.md); the additive camera/readiness work is defined in [INTENT-PHASE5.md](INTENT-PHASE5.md) and [VIEW-CONTRACT.md](VIEW-CONTRACT.md). The completed regional display record remains under [INTENT-PHASE3.md](INTENT-PHASE3.md). These bounded experiments do not close the broader production gates.
