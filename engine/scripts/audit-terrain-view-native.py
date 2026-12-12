#!/usr/bin/env python3
"""Independently reconstruct saved native camera-readiness and collision evidence.

This audits retained execution; it does not query the editor or grant visual
acceptance. It uses the independently frozen projection/partition oracle.
"""
import argparse
import datetime
import hashlib
import importlib.util
import json
import math
from pathlib import Path

import verify_terrain_view as independent

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("view_mcp", ROOT/"scripts/verify-terrain-view-mcp.py")
live = importlib.util.module_from_spec(spec)
spec.loader.exec_module(live)
check_spec = importlib.util.spec_from_file_location("phase5_evidence_checks", ROOT/"scripts/check-phase5-evidence.py")
evidence_checks = importlib.util.module_from_spec(check_spec)
check_spec.loader.exec_module(evidence_checks)


def read(path):
    return json.loads(path.read_text(), parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def audit_camera_path(folder, run, rows, load, check):
    # Share the retained-record contract with the acceptance checker, including
    # raw request/step/draw binding. This does not run its complete checker or
    # import any native implementation into the frozen numerical oracle.
    name = "rapid-cuts-camera-path.json"
    record = load(name)
    evidence_checks.rapid_camera_path(folder, run, rows, {name: sha(folder/name)})
    check("Completed rapid camera path binds 56 actual poses and publication before the last cut", True,
          {"path_id": record["path_id"], "pose_count": record["pose_count"],
           "submitted_poses": record["submitted_poses"], "state": record["state"]})


def audit(folder, output):
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(), "status": "fail",
              "checks": [], "cases": [], "submissions": [], "inputs": {}, "human_acceptance": "pending"}

    def check(label, condition, detail=None):
        report["checks"].append({"label": label, "passed": bool(condition), "detail": detail})
        if not condition:
            raise AssertionError(label+": "+str(detail))

    def load(name):
        path = folder/name
        report["inputs"][name] = sha(path)
        return read(path)

    try:
        run = load("report.json")
        check("Saved live execution passed every recorded check", run["status"] == "pass" and
              run["checks"] and all(c["passed"] is True for c in run["checks"]))
        initial = load("initial-terrain.json")
        source = initial["source"]
        check("Recorded source transfer is the complete immutable source",
              (folder/"source.txt").read_text() == independent.old.source_text(source))
        report["inputs"]["source.txt"] = sha(folder/"source.txt")
        oracle = independent.ViewOracle(source)
        errors = None
        actual_probes, projected_probes = 0, 0
        all_revisions = {initial["revision_id"]: initial}
        max_collision = 0.0
        for case in run["cases"]:
            plan = load(case["plan"])
            result = independent.validate_plan(plan, source, plan["view"], plan["policy"],
                                                oracle=oracle, correspondences=400)
            mesh = plan["terrain"]
            all_revisions[mesh["revision_id"]] = mesh
            expected_errors = {r["key"]: r["mask_error_m"] for r in mesh["hierarchy"]}
            if errors is None:
                errors = expected_errors
            check("All live plans retain identical validated source hierarchy errors", errors == expected_errors)
            projected_probes += result["direct_projection_count"]
            upload = load(case["uploaded"])
            vertices = [[independent.float32(x*100), independent.float32(-y*100), independent.float32(z*100)]
                        for x, y, z in (v["position_m"] for v in mesh["vertices"])]
            check("Actual CPU upload matches the independently audited plan", upload["vertices_cm"] == vertices and
                  upload["triangles"] == mesh["triangles"] and upload["node_ids"] == [v["node_id"] for v in mesh["vertices"]])
            check("Actual render and collision share geometry identity", upload["revision_id"] ==
                  upload["collision_revision_id"] == mesh["revision_id"])
            transform = upload["inspection_transform"]
            check("Native coordinate mapping remains the declared rigid inspection placement", transform == {
                "location_cm": [0,0,10000000], "rotation_quat_xyzw": [0,0,0,1], "scale_xyz": [1,1,1]})
            surface = live.legacy.UploadedSurface(upload, source["width_m"], source["resolution"])
            probes = load(case["probes"])
            check("Every case retains a stratified collision sample", len(probes) == case["probe_count"] >= 200 and
                  {"domain-boundary", "random-interior"} <= {r["kind"] for r in probes})
            for row in probes:
                x, y = row["point"]
                expected = surface.query(x,y)
                point = expected["source_local_m"]
                world = [point[0]*100, -point[1]*100, 10000000+point[2]*100]
                trace, query = row["trace"], row["query"]
                mismatch = math.dist(trace["world_cm"],world)/100
                check("Actual collision hit satisfies independently recomputed 2 cm agreement",
                      trace["ok"] and trace["hit"] and query["ok"] and
                      trace["revision_id"] == trace["collision_revision_id"] == query["revision_id"] == mesh["revision_id"] and
                      trace["source_id"] == query["source_id"] == mesh["source_id"] and
                      trace["inspection_transform"] == query["inspection_transform"] == transform and
                      mismatch <= .02 and math.dist(trace["source_local_m"],point)<=.02 and
                      math.dist(query["world_cm"],world)/100<=1e-6 and math.dist(query["source_local_m"],point)<=1e-6 and
                      math.isclose(mismatch,row["world_error_m"],abs_tol=1e-12,rel_tol=1e-9))
                actual_probes += 1
                max_collision = max(max_collision,mismatch)
            report["cases"].append({"label": case["label"], "audit": result})
            print(case["label"]+": independently audited plan, upload and "+str(len(probes))+" collision hits",flush=True)
        check("Native replacement evidence has at least 2000 independently checked hits",actual_probes>=2000)
        rows = load("all-submissions.json")
        check("Submission identities are unique and ordered", len({r["sequence"] for r in rows}) == len(rows) and
              all(a["sequence"]<b["sequence"] and a["observed_seconds"]<=b["observed_seconds"] for a,b in zip(rows,rows[1:])))
        check("An audited full source hierarchy is available", errors is not None)
        qualified, unmet, pending, limited = 0,0,0,0
        for row in rows:
            check("Projection provenance identifies the initialized pre-jitter engine submission",
                  row["raw_view"].get("projection_source") ==
                  "ViewMatrices.GetViewToClip@BeginRenderViewFamily_pre_temporal_aa" and
                  row["raw_view"].get("temporal_aa_jitter") == [0, 0])
            matrix = row["raw_view"]["projection_no_aa"]
            check("Raw perspective matrix retains the supported finite structure",
                  len(matrix) == 4 and all(len(r) == 4 for r in matrix) and
                  all(math.isfinite(v) for r in matrix for v in r) and
                  all(abs(matrix[i][j]) <= 1e-12 for i,j in
                      ((0,1),(0,2),(0,3),(1,0),(1,2),(1,3),(3,0),(3,1),(3,3))) and
                  abs(matrix[2][3]-1) <= 1e-12 and matrix[0][0]>0 and matrix[1][1]>0)
            check("Saved view independently calibrates against raw engine matrix and basis",
                  live.close_values(live.calibrated_view(row),row["view"]))
            check("Every submission preserves the retained source and matching collision",
                  row["source_id"] == initial["source_id"] and row["revision_id"] == row["collision_revision_id"])
            if row["evaluation"] is None:
                report["submissions"].append({"sequence":row["sequence"],"evaluation":"unavailable"})
                continue
            policy = dict(row["policy"], previous_source_id=row["source_id"], previous_leaf_keys=row["committed_leaf_keys"])
            expected = oracle.evaluate(row["committed_leaf_keys"], row["view"], policy, errors)
            # Native bounded rows retain the summary; reconstruct every per-leaf
            # diagnostic here instead of filling it from native assertions.
            summary = {k:v for k,v in expected.items() if k != "leaves"}
            independent.compare_record(row["evaluation"],summary,"native committed evaluation")
            qualified+=1
            unmet+=not expected["within_budget"]
            limited+=expected["resolution_limited"]
            pending+=row["pending_operation"] != "none"
            report["submissions"].append({"sequence":row["sequence"],"expected":expected})
        check("At least 100 actual submissions have independently reconstructed readiness",qualified>=100,qualified)
        check("The record includes pending geometry and truthful unmet states",pending>0 and unmet>0,
              {"pending":pending,"unmet":unmet,"resolution_limited":limited})
        final = run["final_tracking"]
        check("At least ten actual publications were recorded",final["counts"]["publications"]>=10)
        check("Following stopped with a complete matching surface",final["state"] == "stopped" and
              final["revision_id"] == final["collision_revision_id"] and final["ready"] is False)
        check("Final scene remains clean",run["final_display"]["world_package_dirty"] is False)
        for capture in run["captures"]:
            check("Original capture bytes retain their hash",sha(folder/capture["file"]) == capture["sha256"])
        ordered = [r for r in run["captures"] if r["file"].startswith("motion-")]
        check("An exhaustive bounded ordered motion capture sequence is retained",len(ordered)==12 and
              all(a["captured_seconds"]<b["captured_seconds"] for a,b in zip(ordered,ordered[1:])))
        audit_camera_path(folder, run, rows, load, check)
        report["summary"] = {"actual_collision_probes":actual_probes,"max_collision_error_m":max_collision,
            "independent_projected_correspondences":projected_probes,"actual_submissions":len(rows),
            "evaluated_submissions":qualified,"unmet_submissions":unmet,"pending_submissions":pending,
            "resolution_limited_submissions":limited,"publications":final["counts"]["publications"],
            "motion_frames":len(ordered)}
        report["status"] = "pass"
    except Exception as error:
        report["error"] = type(error).__name__+": "+str(error)
        print(report["error"],flush=True)
    finally:
        report["script_sha256"] = sha(Path(__file__))
        report["evidence_checker_sha256"] = sha(ROOT/"scripts/check-phase5-evidence.py")
        report["oracle_sha256"] = sha(ROOT/"scripts/verify_terrain_view.py")
        output.write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    return 0 if report["status"] == "pass" else 1


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args()
    if args.output.exists():
        parser.error("Preserve the earlier audit and choose a new output file")
    args.output.parent.mkdir(parents=True,exist_ok=True)
    return audit(args.input,args.output)


if __name__ == "__main__":
    raise SystemExit(main())
