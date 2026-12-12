# Current-camera surface-step query

The grouped prototype was conservative but overestimated nearby displacement by up to 28.594 m in the recorded 29-camera comparison. It is retained in grouped-prototype/ and is not the candidate for native integration.

refined/ stores each triangle bound and refines intersecting groups. All 29 positions match the full measure_step maximum and near candidate count exactly. The fixture has 172,160 triangles, 11,115 tree nodes and 10,441,296 bytes of owned arrays/data. At most 925 nodes and 7,040 triangles were visited in those positions. Final capacity-result.json includes 400,000-triangle boundary and malformed/immutable-input tests; those expanded tests ran separately in both configurations after the full 25-suite regressions. Debug and Release full logs are preserved.

The 1,000 worst-candidate query loop took 38.5145 ms total in the final Release test, with 5.7977 ms worker preparation. These are standalone measurements under concurrent test load, not native CPU budgets or GPU/display FPS. Per-triangle swept AABBs remain conservative relative to the actual triangle geometry. No visual threshold or moving-camera scheduling is accepted.
