# Initial native terrain pixel review

**Pass for the bounded visual scope; human acceptance pending.** All twelve original 2027 × 1090 images were inspected. No visible internal holes, detached seam strips, T-junction-like cracks, or missing corners were found. No framing correction is required for this initial set.

This report preserves the capture set from before the independent native review found a child-component transform guard bypass. It does not approve the rebuilt native feature. Fresh final captures require a new original-pixel review and new recorded hashes.

## What the captures show

The eight elevation overviews keep all four corners within the frame. The two error top views keep the whole square footprint visible. The two detail close-ups intentionally extend beyond the frame while showing a continuously filled southwest mixed-detail area. Their outer crop is complemented by the full-footprint views.

The same-camera coarse → mixed → finest → coarse sequence preserves the complete footprint in all four stills. Surface differences are subtle at this scale. Static captures cannot demonstrate what happened between publication states. The epoch-20 coarse capture includes a local pin and is not a uniformly coarse case.

The error views show pink, cream, and mint regions. The sawtooth appearance along some color boundaries remains continuously filled on both sides and does not expose background. Smooth shared-vertex colors soften exact leaf boundaries. The lake basin is a filled cyan terrain area, not a hole or evidence of rendered physical water.

## Capture record

Actual SHA-256 values were checked against the native capture report. Every listed image was inspected at original resolution.

| Capture | Finding | SHA-256 |
| --- | --- | --- |
| 01-mountain-coast-32-0-coarse.png | Centered filled elevation patch; all four corners have surrounding margin. Low relief and faceted outer boundary remain continuous. | `2f26acc3c07a263ede1335f9f5c950c7bb9371b2eb304d4343dbe832dbd8855c` |
| 02-mountain-coast-32-0-mixed.png | Same overview camera and complete footprint as the preceding coarse frame. No visible detached strips or internal gap; geometry differences are subtle at this scale. | `6ffc10077d57721d3d046556ec3c3e68b3f683ae0e221a8fa2252907a6864ce5` |
| 02-mountain-coast-32-0-mixed-detail-close.png | The selected southwest mixed-detail area fills the foreground; outer patch exits left, right, and bottom intentionally. Orange to lavender color transition lies on a continuously filled surface. No visible seam gap. | `c966a770974fb15d01854c4e4210423d7b72f4391f544d6ff4d3633419d6b24d` |
| 02-mountain-coast-32-0-mixed-error-top.png | The entire square footprint and all four corners are visible. Pink, cream, and mint regions remain continuously filled; sawtooth color boundaries follow triangle interpolation and do not reveal background through a hole. | `cc43d1d4265c5deb7cd2aef31677c0b23d173ee380820146fabac419af31e2e2` |
| 03-mountain-coast-32-0-finest.png | Full elevation footprint remains centered with all corners visible after mixed to finest selection. No visible missing surface; this still frame cannot establish transition timing. | `23ce12e051711474c0101dba907700d2ab9a8648e9842a8437351307fc3d6119` |
| 04-mountain-coast-32-0-coarse.png | The return to coarse retains the same complete footprint and camera as the first three transition overview frames. Background cloud differences must not be interpreted as terrain change. | `446dab6676e3294b59c2d543521c847a4b5cece99bd0711ce0a953e88985fe2e` |
| 06-mountain-coast-32-20-coarse.png | All four corners and the filled elevation surface remain visible at epoch 20. Metadata identifies a pinned coarse selection, so this is not evidence for a uniformly coarse mesh. | `1162117a3f79c0f71bb302424073fb3a473e175c3777c1665f0f6186b7aca977` |
| 08-lake-spill-32-10-finest.png | The central cyan polygonal basin is a filled part of the terrain surface, not a transparent hole. All four external corners remain within the frame; the blue area is not evidence of rendered physical water. | `ed15aed2ed685a850919248d4f72874d0599419a9405f9b10a7a53f045065809` |
| 11-mountain-coast-64-4-mixed.png | The higher source resolution mixed selection has a complete centered footprint with continuous external edges. No visible internal crack at this overview scale. | `0172249042305e4166aaeb6831e44ff7220a7121bc85e748de990d5f540a3e19` |
| 11-mountain-coast-64-4-mixed-detail-close.png | Intentional close crop shows the southwest nested detail area and continuous orange to lavender surface. No detached seam strip or background visible between adjacent color regions. | `dddfb72a2ae2064acfb0116dfef90938761e458a5f0e587e20d470f61a009355` |
| 11-mountain-coast-64-4-mixed-error-top.png | The entire square footprint and every corner are framed. Broad colored bound regions are distinguishable and continuously filled; exact leaf boundaries are softened by shared-vertex color interpolation. | `9876442e918443e74f110eb1c216c61655bc589cf5df3e75dbc3e5fe2cd14bea` |
| 12-mountain-coast-64-8-finest.png | Final finest elevation patch has all four corners and an unbroken external silhouette. Relief remains subtle in this broad view; no visual assertion about extra physical detail is made. | `f4bade947dacf19df80c52dae40e6b24216cfb04fbbd3ca01205f846ec66f346` |

## Retained limits

- This is the initial pre-guard capture review, retained separately. It is not final approval of the rebuilt native feature; final captures must be inspected and their new hashes recorded after the child-component transform guard correction.
- Human acceptance remains pending. No photographic fidelity, geology-generation, physical water, compiler weather, or production walkability claim is made.
- Finite static pixels cannot prove mesh manifoldness, absence of subpixel gaps, collision accuracy, error bounds, or behavior during publication; those require separate geometric and native numerical evidence.
- Wide views show subtle geometric differences and low relief. They do not demonstrate dramatic detail improvement or absence of temporal popping.
- Pastel diagnostic colors and shared-vertex interpolation soften level and error boundaries. No numeric legend is inside these viewport-only captures; metadata is required to identify exact modes and states.
- Close views intentionally crop the outer footprint and do not provide full-domain corner coverage by themselves; the overview and top views provide that complementary coverage.
- The blurred or aliased cloud field and horizon belong to the engine background and change between captures. Whole-image differences are not terrain-state evidence.
- Exterior pixel aliasing remains visible. No world lighting, background, or material redesign was requested for this bounded terrain inspection.

No design or implementation was changed or suppressed by this read-only review. The retained limits above remain standing. Numerical probe counts and collision errors were not used as visual proof.

Full checks and camera, source, and revision metadata are in `pre-guard-ui-review.json`. Initial native report SHA-256: `33e0a88f23279e76ebc72fced33b292b6f482303a3cf8e2694f84b0df646c694`.
