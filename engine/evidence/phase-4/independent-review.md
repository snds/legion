# Independent portable terrain review

Reviewed 2026-09-12 by the independently assigned Codex terrain verifier. Verdict: pass within the bounded portable terrain contract. No new consequential defect was found in the final source review. Native collision, asynchronous publication, actual controls and original-resolution visual acceptance are separate gates and are not certified by this review.

The independent oracle was authored from the frozen contract before any new implementation or API header was read. Its original SHA-256 is `559d1c7b86e927664e5636c5d6ec00f00cf1472964de05947bbaea9833182ba3`; the source and contract bytes are preserved in `oracle-freeze/`. The final verifier SHA-256 is `fe4114f49169ae0701cdfeec0f6cb425c8286b8a985937d0888ac07a39af3fbc`. Its thin public-API driver has SHA-256 `fa990385e1c2555f7ffc6762fa01c7d01989a0d8807372fee2fbe77e623fa305`. Expected geometry remains independent Python; the C++ driver only calls the actual public library. Implementation source was read after the oracle freeze and the initial executable/API audits. The accompanying `independent-review.json` records the exact reviewed source and report hashes.

## Executed evidence

The coordinator's integrated Debug and Release runs each pass all 105 required checks, detect 22 saved planted corruptions, and retain 21,900 independent geometric probes. Each configuration also executes 1,120 actual public source queries and 1,120 actual emitted-mesh queries. Every 160-point public-query case contains at least 107 non-grid-node points and 138 strict interior points. These counts are distinct from actual engine collision probes.

Both final reports use the final verifier bytes. All 547 artifact hashes in each report were independently checked against the files, with no mismatch. The reports are `independent-debug/report.json` and `independent-release/report.json`.

The checks reconstruct canonical source/revision hashes, every hierarchy record, all sixteen mask errors, parent residuals, deterministic selection and pin refinement, actual emitted triangles and ownership, complete coverage, edge incidence and actual-mask error bounds. Source samples remain authoritative; finest topology and queried geometry agree with the source. Saved sources include controlled planes, omitted spikes, alternating saddles and crossing diagonals, plus several actual regional epochs and the 64-quad case. Repeated CLI runs retain byte-identical output and unchanged source files; invalid inputs fail without partial JSON.

The actual library overlay primitive returns 1.5 m on the crossing-diagonal fixture whose source-node-only maximum is 1 m. Public calls also exercise exact extraction and full-history/source immutability, rejected malformed inputs, and rejection of mutated mesh data before serialization/query. The 22 planted defects consist of 18 corrupted terrain documents, three corrupted collision-response records and one bilinear source-query substitution. The response corruptions test the validators; they are explicitly not real engine traces.

## Corrections and preserved limitations of earlier runs

The core author's self-review found that balancing could expose a child with a larger error than its accepted parent. After that notification, this reviewer independently derived a smaller fixture: N32, all heights zero except `(6,6)=+1` and `(5,6)=−1`, error budget 1.1 m, pin at `(1000,−10000)` m with radius 1 m. Root and southwest-parent errors are 1 m; a balancing split exposes a child with 1.5 m error. Every balancing split now reapplies the complete error/pin predicates. The final tests include the independent sparse fixture and the author's different dense fixture.

The original oracle's selected-error assertion could detect that violation, but its first 90-check execution did not exercise the case. `prior-runs/debug-initial-90/` preserves that passing but incomplete record. `oracle-amendment-1/` records the added fixture, corrected independent selection reconstruction and public-header driver.

Verifier self-review then found that vertex-first point generation could fill the public-query quota before reaching triangle interiors. The prior 105-check Debug and Release records remain in `prior-runs/debug-vertex-first-105/` and `prior-runs/release-vertex-first-105/`. `oracle-amendment-2/` records stratified sampling across vertices, shared edges, triangle centroids, nearby points and random interiors, with explicit non-node/interior coverage assertions. Final integrated runs use this corrected sampler. No earlier report was overwritten or relabeled as a final run.

## Source review and remaining scope

The source review read the complete `core/src/terrain.cpp`, the public header, terrain CLI dispatch and terrain tests. Input bounds precede indexing/allocation; clipping includes triangle intersections; parent residuals use a fixed unstitched parent; selected topology uses shared source nodes and correct ordering; source extraction checks the original coordinates and triangles. The corrected balance recursion handles nonmonotone error. Complete reconstruction validates externally mutable mesh structures before serialization and emitted queries.

That defensive public-query validation rebuilds the hierarchy and is comparatively expensive. The earlier Debug public-driver N64 case took approximately 23.3 seconds for 160 paired source/emitted queries plus its initial build/serialization. This is an observed fixture cost, not a production query or frame-rate guarantee. Native interaction must use its validated, cached uploaded buffers as specified.

The hierarchy adds no physical detail, conserves no new hydrologic quantity, and does not establish geological or photographic fidelity. Coarse error is measured against the original piecewise-linear source in vertical metres. A separate 2 cm native gate compares actual collision against displayed float geometry. Cube-face seams, continuous geomorphing, streaming/cache stress and production traversal remain outside this phase.
