# Final native terrain pixel review

**Pass for the bounded visual scope; human acceptance remains pending.** All twelve final 2027 × 1090 PNGs were independently opened at original resolution. No visible internal hole, background-filled seam, detached strip, or missing corner was found in the overview and top views. No framing or visible-seam correction is required for this capture set.

Reviewer: **Codex / terrain_core / Codex desktop / personal Mac**, 2026-09-12. The reviewer authored the portable core but did not author the native implementation, material, viewport setup or capture script. This was a read-only review of the final images and their recorded metadata. No editor action, build, source change, image edit or suppression was performed.

The reviewed native source is `e4f0d5e24bcc8c1b3fb39a6c2b2485a5a28e3545`, integrated as `8a9faa90dbf7e090e36f0b210a179db6d5b93cb9`. These are the fresh captures taken after the collision-child transform correction. The [prior capture review](pre-guard-ui-review.md) was consulted for schema and declared limits only; every final image was opened anew and its new SHA-256 checked. The [final native report](native-final/report.json) has SHA-256 `6c964c1a70dfc5f74faea1ff74da1afbc6b77d092d64b22e21524618c01b1af5`.

## Observed visual behavior

The eight elevation overviews retain every corner with surrounding margin. Both error top views show the full footprint. Both detail close-ups intentionally crop the left, right and near exterior while showing a continuously filled mixed-detail region; the overview and top views supply complementary corner coverage.

The coarse → mixed → finest → coarse sequence has the same recorded camera and source identity across its four stills. The return has the original coarse revision identity. The complete footprint remains visible throughout those saved states, but geometry changes are subtle at this distance and static images cannot establish behavior between captures.

The later mountain-coast snapshot-20 capture is a coarse request with a central 2000 m pin. The report and terrain request identify it as a pinned case; its soft elevation colors alone do not prove exact leaf refinement. The lake-spill basin is a filled cyan terrain region, without cloud background showing through it. Its color does not establish physical water.

Pink, cream and mint error regions remain filled on both sides of their triangular color boundaries. Orange-to-lavender detail views also remain continuous. Shared-vertex interpolation softens exact level and error boundaries, and the viewport-only images contain no numeric legend.

## Capture record

All entries below were inspected with `view_image` at original detail. Their actual SHA-256 values exactly match the final report. [The JSON review](ui-review.json) retains full findings, hashes, camera data, source snapshots, requests, revision identities and display transforms.

| Final capture | Observation |
| --- | --- |
| [01-mountain-coast-32-0-coarse.png](native-final/01-mountain-coast-32-0-coarse.png) | A centered, fully filled pale cyan-to-cream terrain patch. All four corners have generous margin; its subtly faceted outer silhouette is continuous. No internal hole or detached strip is visible. |
| [02-mountain-coast-32-0-mixed.png](native-final/02-mountain-coast-32-0-mixed.png) | The complete footprint remains centered with all four corners visible. No internal gap is visible in the mixed-selection overview. Differences from the coarse surface are subtle at this distance; the changing cloud field is outside the terrain. |
| [02-mountain-coast-32-0-mixed-detail-close.png](native-final/02-mountain-coast-32-0-mixed-detail-close.png) | The close view shows a continuously filled orange-to-lavender surface across the selected mixed-detail region. The patch intentionally extends past the left, right and bottom edges; there is no visible background seam within it. The crop alone cannot establish all-domain corner coverage. |
| [02-mountain-coast-32-0-mixed-error-top.png](native-final/02-mountain-coast-32-0-mixed-error-top.png) | The top view contains the full footprint and all four corners. Pink, cream and mint regions are filled; the triangular color boundary in the upper right has no visible gap or exposed background. Smoothed colors do not provide an exact per-leaf or pointwise error map. |
| [03-mountain-coast-32-0-finest.png](native-final/03-mountain-coast-32-0-finest.png) | The finest-selection overview retains every corner and the complete filled footprint. No visible internal crack or detached piece appears. The broad view does not demonstrate temporal popping or dramatic new geometric detail. |
| [04-mountain-coast-32-0-coarse.png](native-final/04-mountain-coast-32-0-coarse.png) | The coarse return shows a complete centered footprint with a continuous exterior and no visible internal holes. Its terrain framing matches the earlier overview sequence visually; cloud changes are an engine-background confound, not terrain-state evidence. |
| [06-mountain-coast-32-20-coarse.png](native-final/06-mountain-coast-32-20-coarse.png) | The later-epoch overview remains fully filled with every corner in frame and no visible internal opening. Source metadata identifies a coarse request with a central 2000 m pin; this is not a uniformly coarse case, and the subtle elevation colors alone do not prove the pin refinement. |
| [08-lake-spill-32-10-finest.png](native-final/08-lake-spill-32-10-finest.png) | The central cyan polygonal basin remains visibly filled and distinct from the surrounding cloud background. No hole or detached terrain is visible; all four outer corners are in frame. The basin color does not establish rendered physical water. |
| [11-mountain-coast-64-4-mixed.png](native-final/11-mountain-coast-64-4-mixed.png) | The 64-quad mixed overview retains a centered, completely filled footprint and all four corners. The subtly curved exterior is unbroken, with no visible internal crack at this scale. |
| [11-mountain-coast-64-4-mixed-detail-close.png](native-final/11-mountain-coast-64-4-mixed-detail-close.png) | The orange detail region near the far corner blends into a lavender foreground that remains continuously filled. No detached strip or internal background opening is visible across the mixed-detail area. Left, right and near outer boundaries are intentionally cropped. |
| [11-mountain-coast-64-4-mixed-error-top.png](native-final/11-mountain-coast-64-4-mixed-error-top.png) | The full square footprint and all corners are visible in the 64-quad top view. Pink and mint regions are separated by filled interpolated color transitions, including the triangular upper-right boundary; no internal background gap is visible. |
| [12-mountain-coast-64-8-finest.png](native-final/12-mountain-coast-64-8-finest.png) | The final 64-quad finest overview is fully filled, with every corner inside the frame and an unbroken exterior. No visible internal opening or separate surface fragment appears. The low relief remains subtle at this overview distance. |

## Metadata cross-check

Every image matches its terrain file’s source and revision identity. Display metadata records the declared translation, unit scale and identity rotation, with display and collision revision IDs in agreement. Requested camera positions match actual metadata exactly; rotations agree within 1e-12 degrees, with a largest difference of 2.018e-15 degrees of roll in the close views. Every field of view is 90 degrees. These checks bind the pixels to their recorded states; they are not independent proof of collision correctness.

## Retained limitations

- Human acceptance remains pending. This bounded native diagnostic is not photographic fidelity, a geology generator, physical water, compiler weather, or a production walkable world.
- Static finite-resolution images cannot prove topology, subpixel closure, collision accuracy, exact error bounds or atomic publication. Those claims require separate geometry and runtime evidence.
- The overview relief and coarse-to-finest differences are subtle. These captures neither prove absence of temporal popping nor demonstrate added physical source resolution.
- Diagnostic colors interpolate across shared vertices and soften level/error boundaries. Viewport-only images have no numeric legend; exact modes, identities, source epochs and pin settings require retained metadata.
- Detail close-ups intentionally crop the outer footprint; complementary overview and top views are required to inspect all four domain corners.
- Clouds and horizon are engine background and visibly change between frames. Their aliasing and whole-image differences are not evidence of generated terrain, weather or a surface discontinuity.
- Exterior pixel aliasing remains visible. No background, lighting or material redesign was part of this bounded review.
- No continuous geomorphing, camera-driven streaming, cube-face traversal, cache stress or sustained frame-rate acceptance is established.

No design or implementation was fixed or suppressed by this reviewer. The retained limitations remain standing. Numerical probe counts and error summaries were not used as visual proof.
