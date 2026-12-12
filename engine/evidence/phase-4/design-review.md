# Phase-four preimplementation review

2026-09-12. Independent reviewers: terrain_contract_review (numerical geometry) and terrain_native_review (installed Unreal source). No production files or editor state changed during review.

The bounded continuation consumes an immutable phase-three snapshot. Preserve original triangles as source authority, give the emitted approximation separate query identity, and retain whole committed revisions across replacement. A four-quad tile lattice reaches the original source at maximum depth; its additional hierarchy does not create physical information.

2:1 neighbor balance is necessary but insufficient. Coarse boundary polygons must include the finer edge midpoint, including both midpoints at a corner. Canonical source-grid IDs make shared heights identical. Validate opposite shared-edge sequences, manifold incidence, positive area and whole-domain coverage.

Grid-node residuals do not bound fan triangulations: source heights [-1,0,0,-1,1,-1,0,-1,0] on a 3×3 grid have sampled maximum error 1 m, but a center fan differs by 1.5 m at (0.5,1.5). Exact triangle overlays are required. World-space error is chosen for this bounded selector; a distance-to-tile-center pixel estimate is not a conservative perspective proof.

Installed Unreal 5.8 findings: stock ProceduralMeshComponent.cpp line 1039 enables async collision only in game worlds. The public UBodySetup::CreatePhysicsMeshesAsync path has no such prohibition (BodySetup.cpp line 493); MeshPartitionPreviewComponents.cpp line 126 uses it for editor preview. Initiation/input copying and physics-state replacement still happen on the game thread. ChaosCooking.cpp line 375 checks cancellation only at entry, so repeated abort-and-launch can accumulate work. The contract caps one active cook, retains safe object lifetimes, and rejects busy replacement. No engine source/global setting changes are needed.

Collision acceptance requires actual engine hits compared against uploaded float geometry, including stale-result, cleanup and application-cost evidence. A successful cook callback is insufficient. Maintain separate collision/render disagreement and approximation-to-source errors. Original-pixel captures and independent numerical evidence both remain required.

Background reference: Thatcher Ulrich's original [Chunked LOD notes](https://tulrich.com/geekstuff/chunklod.html) explicitly discuss representation inconvenience for collision/height queries. This design keeps canonical queryable triangles and source provenance. No implementation or accuracy claim is based solely on that reference.
