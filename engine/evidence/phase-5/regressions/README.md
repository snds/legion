# Integrated phase-5 regression runs

All four existing independent suites pass against both exact integrated root executables. Each configuration passes 360 regression groups: terrain 105, regional 112, global 78 and strip 65. Terrain retains 22 detected corruptions and 21,900 geometric probes; regional retains 24 corruptions, global 13 and strip eight.

The integrated executables differ from the earlier G5 worktree binaries, so the view audit was rerun for each. A concurrent Release static-archive rebuild was caught by the final provenance check. Core source and CLI bytes did not change. The terrain and regional Release adapters already used the newer archive; the Release view audit was repeated in `../integrated-release-after-library-rebuild/`. The current Debug view report is `../integrated-debug/report.json`. Both pass 91 groups with 17 corruptions, 14,948 direct finite projected correspondences, 48 API invariants and 2,360 public point-projection results. All 33 compared view JSON results match across five retained worktree/integrated runs.

`inputs-before.json`, `input-change-observation.json` and `inputs-final.json` record exact source, executable and static-library hashes. `completion.json` verifies current report bindings and all declared artifact hashes and inventories retained files. Terrain, regional and view public API probes use root source headers and the matching current library. No editor was called. These numerical regressions do not establish native image fidelity or performance.

Use a fresh evidence directory for every rerun. Never replace preserved phase-3, phase-4 or current phase-5 reports.
