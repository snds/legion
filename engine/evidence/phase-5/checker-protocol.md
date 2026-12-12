# Phase-five acceptance checker protocol

`scripts/check-phase5-evidence.py` audits retained evidence without editor or network calls. The default root is the repository containing the script; `--root /absolute/repository` supports read-only integration review from the isolated checker worktree. Missing fields, files, failures, stale hashes, duplicate JSON keys, nonfinite values, incomplete tests or reviews produce a nonzero exit and `status: fail`. There is no flag that turns incomplete evidence into phase acceptance.

The checker reuses the frozen independent numerical oracle to reconstruct portable plans, uploaded correspondences and native current-partition evaluations. It reconstructs collision/reference distances from retained coordinates. It does not grant human visual acceptance or independently recover an actual UI interaction from a screenshot: control and visual-review records explicitly attest what the named reviewers did, and their retained interaction/image bytes are bound by hashes.

## Final manifest

Create `evidence/phase-5/phase-report.json` after the final source and evidence are stable. Every path below is relative to `evidence/phase-5`, except `sha256` keys, which are repository-relative. Absolute paths and paths escaping their root are rejected. Example path names can be changed to the actual successful run; previous failed and superseded runs remain retained and hashed.

```json
{
  "phase": 5,
  "status": "verified",
  "human_acceptance": "pending",
  "paths": {
    "portable_tests": {"debug": "core-debug.xml", "release": "core-release.xml"},
    "view_runs": {"debug": "integrated-debug", "release": "integrated-release-after-library-rebuild"},
    "native_tests": "native-tests-camera-path.json",
    "native_run": "native-live-camera-path",
    "native_audit": "native-live-camera-path-audit.json",
    "native_build_provenance": "unreal-build-camera-path.json",
    "native_source_review": "native-source-review-final.json",
    "host_live": "host-live.json",
    "ui_controls": "ui-controls.json",
    "ui_review": "ui-review.json"
  },
  "observations": {
    "max_observed_unmet_ms": 0,
    "collision_gate_m": 0.02,
    "timing_scope": "Describe the actual sampled submission intervals and measurement limits."
  },
  "limitations": {
    "bounded_regional_source": "Describe the actual finite regional source and source spacing.",
    "no_added_source_detail": "Camera selection adds no source samples or physical detail.",
    "discrete_replacements_may_pop": "Report observed discrete changes and popping honestly.",
    "cpu_pinhole_correspondence_only": "Bounds apply to uploaded CPU triangle correspondences, not lighting, GPU rasterization or temporal image error.",
    "whole_globe_not_accepted": "This does not establish whole-globe traversal or streaming.",
    "photographic_fidelity_not_accepted": "Photographic/geological fidelity remains unaccepted.",
    "production_performance_not_accepted": "Observed costs are not a production frame-rate guarantee.",
    "human_visual_acceptance_pending": "Human visual acceptance remains pending."
  },
  "sha256": {"repository/relative/file": "64-character SHA-256"}
}
```

`max_observed_unmet_ms` is the maximum saved `over_budget_ms` across `all-submissions.json`, not a guessed or wall-clock-derived value. The example zero is a placeholder, not an accepted observation.

The manifest must hash every retained phase-five file except `phase-report.json` itself, all core and native source/configuration/test files, the contracts and required verification/build tools, both current CLI binaries and static libraries, and the current native dylib. The checker reports the first missing/stale entry. Hashes never excuse a failed execution. The original oracle freeze remains immutable; its runtime amendment must preserve the declared expected-math definitions.

## Portable execution

Both XML files must contain exactly the eleven required portable tests, all actually run, with no skipped/disabled/error/failure counters or nodes. Each selected view run must bind the current binary, library, harness and source, retain at least 91 passing groups, the 27 required view cases, 17 planted corruptions, at least 10,000 directly reconstructed finite correspondences, 48 API invariants and at least 2,000 actual public point-projection results. The checker reads and verifies the retained records; it does not accept these numbers from summaries alone.

Historical model regressions remain at `regressions/{terrain,region,global,strip}-{debug,release}`. The required minimum passing groups are 105/112/78/65, with at least 22/24/13/8 detected corruptions. The terrain geometric point files must agree with the reported count and contain at least 10,000 points. Public API probes for terrain and regional models must bind current matching static libraries. Do not rewrite reports when a library changes; select a fresh rerun and retain the superseded result.

## Native build, source review and host

Extend the successful build receipt with these fields. The source hashes must be recorded for the source actually built, not copied from a later unrelated state.

```json
{
  "returncode": 0,
  "log": "unreal-build-camera-path.log",
  "log_sha256": "...",
  "source_sha256": {"core/or/native/source/path": "..."},
  "artifacts": {
    "build/core-release/planet-core": "...",
    "build/core-release/libplanet_core.a": "...",
    "unreal/PlanetCompilerHost/Binaries/Mac/libUnrealEditor-PlanetCompilerHost.dylib": "..."
  }
}
```

`source_sha256` covers `CMakeLists.txt`, every core `.cpp`/`.hpp`, and every file under `unreal/PlanetCompilerHost/Source`, including the camera-path APIs, implementation and `CameraPathContract` test added by native amendment 2. The existing source commit and observed build duration may remain as additional metadata. Exact hashes bind the build, rather than assuming reproducible archives across rebuilds.

The final native source-review JSON requires `outcome: "no_remaining_source_level_blocker_identified"`, nonempty `reviewers`, `open_findings: []`, and `source_sha256` covering the final native Source tree. Preserve the earlier reviews and amendment; the final receipt can cite the combined review chain while binding its final source inputs.

The selected actual native test report must pass exactly all 28 expected test names, including `PlanetCompiler.Terrain.CameraPathContract`, without failures, errors or skipped tests. The previous 27-test suite cannot satisfy this amended gate. Its parsed `results` must exactly match the retained raw `RunTestsByFilter` response. The host receipt binds that execution to the current native binary:

```json
{
  "status": "pass",
  "localhost_only": true,
  "listener": "127.0.0.1:8765",
  "clean_editor_restart": true,
  "native_tests": "native-tests-camera-path.json",
  "native_tests_sha256": "...",
  "native_binary_sha256": "...",
  "evidence": [
    {"file": "listener-camera-path.txt", "sha256": "..."},
    {"file": "editor-launch-camera-path.json", "sha256": "..."},
    {"file": "native-tests-camera-path-engine.log", "sha256": "..."}
  ]
}
```

Use actual retained listener, launch/restart and editor-log filenames. At least three links are required. Additional PID, process arguments, timestamps and final-state observations are encouraged when already retained.

## Native live record and independent audit

The live harness report and separate `audit-terrain-view-native.py` result retain their existing schemas. Both must pass, bind their current scripts/oracle and match the exact input file hashes. The checker independently checks plans, actual uploads, source/revision identities and all actual trace/query coordinates against uploaded surfaces. At least 2,000 real collision hits must satisfy the 0.02 m gate, and at least 100 saved render-submission rows must have independently reconstructed current committed-partition readiness.

Every raw view, including a row whose evaluation is unavailable, requires:

```json
{
  "projection_source": "ViewMatrices.GetViewToClip@BeginRenderViewFamily_pre_temporal_aa",
  "temporal_aa_jitter": [0, 0],
  "projection_no_aa": [[0,0,0,0],[0,0,0,0],[0,0,0,0],[0,0,0,0]],
  "rect": {"x": 0, "y": 0, "width": 1920, "height": 1080}
}
```

The matrix above is only a shape illustration and would fail the checker. Retain the actual initialized perspective matrix, basis, origin and near distance. Zero temporal jitter and the exact acquisition tag are mandatory under native amendment 1. Unsupported matrix structure or disagreement with the calibrated source view fails.

`all-submissions.json` must be the ordered union of the immutable retrieved log snapshots, with repeated observation IDs retaining identical content. Each snapshot fits eight MiB and at most 256 rows. The source remains valid after the regional job expires. Saved controller queues cannot exceed one preparation/cook operation and one desired descriptor. At least two distinct changed views must actually be submitted while older accepted work is pending, and a publication must advance before the continuous rapid-cut stream ends. At least ten publications must be present in actual submission rows and the final stopped status. Issued camera commands alone do not establish these conditions.

Native amendment 2 makes the rapid segment a completed asynchronous camera path. The selected run must retain `rapid-cuts-camera-path.json`, and the independent native audit's `inputs` must bind its exact SHA-256. The live report contains one corresponding entry:

```json
{
  "label": "rapid-cuts",
  "path_id": "actual-path-id",
  "interval_ms": 30,
  "pose_count": 56,
  "status": {"file": "rapid-cuts-camera-path.json", "sha256": "..."}
}
```

The native status contains `ok: true`, `state: "completed"`, `pose_count: 56`, `applied_poses: 56`, `submitted_poses: 56`, the actual `tracking_id`/`path_id`, interval/deadline/timestamps, `poses_json` and all 56 `steps`. The report's `rapid_path` must exactly equal this status with only `poses_json` and `steps` omitted. Its tracking identity must match `rapid_before`, `rapid_after` and `final_tracking`.

The bounded raw request must decode to exactly 56 finite six-number poses. Each step must match its requested world position and rotation and bind an actual tagged submission by sequence, time and committed revision. Actual raw camera origins must agree with the request. The checker derives Unreal's forward/right/up world axes from each requested pitch/yaw/roll using `Rz(yaw) Ry(-pitch) Rx(-roll)` and compares all three actual submitted basis vectors, with absolute tolerance `1e-7` and relative tolerance `1e-10`. The actual engine uses float trigonometry and retained a `4.371139e-8` component residual at requested yaw -90; the tolerance admits this rounding while a `2e-7` planted component deviation still fails. A different orthonormal basis fails even when the origin matches. Exactly 56 ordered submission rows must carry the same `path_id` and unique integer `path_pose_index` values 0 through 55; unrelated untagged observations cannot replace missing path poses. At least two distinct changed views among those tagged rows must have preparation/cook pending and `desired_sequence > accepted_sequence`. At least one tagged row with index **less than 55** must show publication count greater than `rapid_before`; publication first observed at the last pose fails. Preserve both earlier timing failures: commands without actual redraw, and synchronous captures too slow to produce changed views during pending work.

## Actual UI controls

```json
{
  "status": "pass",
  "mechanism": "actual_slate_ui",
  "temporary_observer_removed": true,
  "final_state": {"world_package_dirty": false},
  "checks": [
    {"id": "start_following", "passed": true,
     "after": {"tracking_id": "actual-id", "state": "following"},
     "evidence": [{"file": "actual-ui-interactions.json", "sha256": "..."}]},
    {"id": "stop_following", "passed": true,
     "after": {"tracking_id": "actual-id", "state": "stopped", "ready": false,
               "revision_id": "actual-revision", "collision_revision_id": "actual-revision"},
     "evidence": [{"file": "actual-ui-interactions.json", "sha256": "..."}]}
  ]
}
```

Use the actual status returned after each real control interaction; `catalog`, `following`, `preparing` and `cooking` are valid active Start states. The session IDs must match. More control checks and raw before/after state may be retained. A scripted MCP Start/Stop by itself is not an actual Slate UI interaction.

## Original-pixel and ordered-motion review

```json
{
  "status": "pass",
  "human_acceptance": "pending",
  "reviewers": [{"id": "reviewer-role", "independent_of_native_implementation": true}],
  "checks": [{"label": "All retained frames inspected", "passed": true}],
  "captures": [
    {"file": "motion-00.png", "sha256": "...", "width": 1920, "height": 1080,
     "passed": true, "original_pixels_reviewed": true,
     "observations": "Describe what is actually visible and any limitation."}
  ],
  "motion": {
    "kind": "exhaustive_bounded_sequence",
    "frame_files": ["motion-00.png", "motion-01.png"],
    "order_reviewed": true,
    "popping_observation": "Report observed discrete changes or the limits of observing them.",
    "readiness_lag_observation": "Relate visible surface changes to the retained readiness record honestly.",
    "limitations": "Twelve ordered still frames do not certify continuously smooth motion or GPU presentation."
  }
}
```

The abbreviated example must be expanded to **every** final live capture and all twelve `motion-00` through `motion-11` frames in capture order. No duplicate or omitted images are allowed. Width/height must match the original PNG IHDR; PNG chunk checksums and exact image hashes are verified. At least fifteen final original images, including far, pending and settled views, are required. A named reviewer independent of the native implementation must explicitly attest to reading every original image and the complete ordered sequence. Retain observations of popping, readiness lag and diagnostic limits; human acceptance stays pending even when this evidence review passes.

## Checker validation record

`checker-self-test-engine-basis.json` records 33 passing checker tests. Ten audit integration tests pass. The new fixture retains the exact requested pose and raw basis values from the first real audit failure, checks the observed engine float residual, and rejects a component change beyond the new tolerance. The original failed native audit is preserved; a read-only check of its complete 56-pose retained path passes the amended helper.

The historical `checker-self-test-camera-basis.json` records 32 passing tests, adding independent sequential-rotation checks and corruptions of each raw camera axis and a complete alternate orthonormal basis. Nine focused audit integration tests pass, including these basis corruptions. The audit uses the same retained camera-path helper and records its source hash as `evidence_checker_sha256`; the numerical projection/partition oracle is unchanged.

The historical `checker-self-test-camera-path.json` records 30 passing planted-evidence tests. The tests reject the old 27-test native suite, incomplete/misbound camera status, changed audit inputs, missing/duplicated/reordered/tagged poses, mismatched requests and actual draws, absent pending movement and publication only at the last pose. They also preserve the earlier checks for duplicate/nonfinite JSON, escaping paths, forged check counts, raw native response binding, omitted or jittered projection provenance, unsupported matrices, damaged PNG bytes, skipped portable tests, stale hashes and missing final evidence.

The historical `checker-self-test-stationary.json` records the earlier 21 passing tests. The numerical checker sections were executed successfully against the actual retained integrated Debug/Release view and regression records; the previous native report's 27 successful results matched its retained raw tool response. Those historical native results do not satisfy the amended 28-test gate. This is partial checker validation, not phase acceptance.

The complete checker currently fails on missing final evidence, as retained in `checker-missing-final-evidence.json`. An initial checker test expected the unresolved macOS `/var` alias instead of its equivalent `/private/var` path; that test expectation was corrected, and its failed receipt remains in `checker-self-test-initial.json`. Other earlier successful development receipts remain preserved. No numerical oracle or implementation was changed to make the checker tests pass.
