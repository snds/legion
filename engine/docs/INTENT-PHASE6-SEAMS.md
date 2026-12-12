# Phase 6 — watertight uploaded seams

Status: scoped numerical/native checks passed; GPU raster and continuous visual acceptance remain open.

Authorization: Sean directed continuing the planetary roadmap. The transition diagnostic exposed mismatched shared vertices after independent patch-relative float uploads. All work stays in PlanetCompiler; preserve the current diagnostic and earlier evidence.

## Intended change

Give every shared boundary vertex a single representable world position across all incident patches, including stitched fine/coarse boundaries, cube edges and corners. Preserve the full radius, authored surface, bounded patch selection, resident reuse and complete-partition publication. Fix position construction rather than widening ray tolerances or adding skirts that conceal holes.

## First later-breaker

One common double-precision world vertex does not suffice: subtracting different origins and rounding to local float centimetres currently reconstructs different positions. Any new origin/quantization scheme must prove representability after each actual upload conversion. A shared snap must account for the coarsest incident patch; otherwise a fine/coarse boundary can reopen. CPU welding alone does not prove rasterized GPU seam closure.

## Sequence and acceptance checks

1. Preserve the current five-route transition baseline and its failed attempts. Record exact junction misses and independently reconstruct incident uploaded vertices.
2. Implement one canonical position rule and compatible patch origins. Keep its precision loss explicit and bounded; do not sacrifice near-ground precision through a blanket planet-wide coarse grid.
3. Verify shared positions after local-float conversion across all faces, corners, stitched levels and opposite-side poses. Keep independent combinatorial manifold checks and report numerical residuals separately. Test coordinate-axis junction rays and small offsets without widening intersection tolerances.
4. Verify unchanged inputs remain deterministic and reusable; changed neighbour constraints must invalidate a resident patch. Bound worker time, memory, patch count and new uploads per tick.
5. Rebuild native code with archive fingerprint checks. Audit committed native geometry, lifecycle restoration and stopping with work pending. Re-run all five transition routes into a new evidence folder and report hit/miss or far-side leakage, ray displacement, skips and callback timing.
6. Inspect original-resolution native boundary views and continuous travel separately. Numerical seam tests do not accept visual smoothness, GPU presentation FPS or collision. Update the living roadmap with the measured outcome and unresolved limits.

Collision remains a subsequent increment. Do not mark planetary traversal accepted merely because seam tests pass.

## Position construction under test

Patch origins snap to a 256 m integer lattice (exact native centimetres). Each vertex key owns one global centimetre position, snapped to a power-of-two grid selected by the largest local extent among its incident patches. A 24-bit float significand determines that grid; minimum step is 2^-12 cm. The native-world centimetre sum must agree exactly across shared vertices after float conversion. Quantization is per vertex, not a blanket planet-wide coarse grid. Independently recomputed error must stay below 2 cm within 100 km of the camera and below 1 m globally on the declared fixtures; these are position-conversion checks, not terrain approximation or screen-error bounds. Ray tolerances are unchanged.

## Executed checkpoint — 2026-09-27

Debug and Release: 13/13 suites each. Unreal build: passed, 14.18 s. Native: five exact shared-position audits; all 384 components retained on an unchanged repeat; seven discrete poses and 53 lifecycle checks passed, including stop with preparation/upload pending and camera restoration. Linked archive: `db6025fd666b714a8cf187f6e4e79fe7c4229ae89fe67782478f862981f2eedf`.

Five 20-second routes: 411 sampled replacements, zero skips or hit/miss changes; 119.6224 callbacks/s weighted, 21.3619 ms longest callback interval. Earlier far-side leakage was not observed in these sparse samples. Quantization does not remove terrain representation changes: largest descent ray-distance change remains 4,909.13 m; edge 0.232 m, corner 3.999 m and pole 104.882 m. No GPU presentation or whole-screen claim.

Evidence: `evidence/phase-6/seams/`. The implementer inspected original edge, corner and crater-low captures; faceting and reference-band aliasing remain. Independent adversarial visual review and continuous-motion acceptance have not occurred. No design-rule suppression was added; the historical side-tab finding's one-sided border is absent from the current template.
