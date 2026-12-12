#!/usr/bin/env python3
"""Planted-evidence tests for the fail-closed phase-five checker; no editor calls."""
import copy
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import struct
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zlib

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("checker", ROOT/"scripts/check-phase5-evidence.py")
checker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(checker)


def projection():
    return {"projection_source":checker.PROJECTION_SOURCE, "temporal_aa_jitter":[0,0],
        "projection_no_aa":[[2,0,0,0],[0,3,0,0],[.1,-.2,0,1],[0,0,10,0]],
        "rect":{"x":37,"y":19,"width":1024,"height":768}}


def chunk(kind, data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)


def png():
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(b"\0\0\0\0\xff"))+chunk(b"IEND",b"")


def native_report():
    results={"tests":[{"name":n,"state":"Success","errors":[]} for n in sorted(checker.NATIVE_TESTS)],
        "total":28,"passed":28,"failed":0,"skipped":0}
    return {"status":"pass","results":results,"raw":{"RunTestsByFilter":{"content":[{"type":"text","text":json.dumps({"returnValue":json.dumps(results)})}]}}}


def path_fixture():
    poses = [[i%2*1000,0,10000000,-90,0,0] for i in range(56)]
    record = {"ok":True,"state":"completed","path_id":"path-1","tracking_id":"tracking-1",
        "pose_count":56,"applied_poses":56,"submitted_poses":56,"interval_ms":30,"deadline_ms":30000,
        "started_seconds":10,"finished_seconds":12,"elapsed_ms":2000,"poses_json":json.dumps(poses),"steps":[]}
    rows = []
    for i,pose in enumerate(poses):
        record["steps"].append({"pose_index":i,"observed":True,"location_world_cm":pose[:3],
            "rotation_pitch_yaw_roll_deg":pose[3:],"sequence_before":i+10,"sequence_after":i+11,
            "revision_before":"geometry","revision_after":"geometry","applied_seconds":10+i*.03,
            "finished_seconds":10+i*.03+.02})
        rows.append({"path_id":"path-1","path_pose_index":i,"sequence":i+11,"revision_id":"geometry",
            "observed_seconds":10+i*.03+.01,"raw_view":{"origin_world_cm":pose[:3],
                "forward_world":[0,0,-1],"right_world":[0,1,0],"up_world":[1,0,0]},"view":{"position":pose[:3]},
            "pending_operation":"cook","desired_sequence":i+11,"accepted_sequence":0,"publication_count":int(i>=10)})
    run = {"paths":[{"label":"rapid-cuts","path_id":"path-1","pose_count":56,"interval_ms":30,
        "status":{"file":"rapid-cuts-camera-path.json"}}],
        "rapid_before":{"tracking_id":"tracking-1","observed_sequence":10,"counts":{"publications":0}},
        "rapid_after":{"tracking_id":"tracking-1","observed_sequence":66,"counts":{"publications":1}},
        "final_tracking":{"tracking_id":"tracking-1"}}
    return record, run, rows


def retain_path(folder, record, run):
    path = folder/"rapid-cuts-camera-path.json"
    path.write_text(json.dumps(record))
    run["paths"][0]["status"]["sha256"] = checker.digest(path)
    run["rapid_path"] = {k:v for k,v in record.items() if k not in ("poses_json","steps")}
    return {path.name:checker.digest(path)}


def apply_engine_float_basis(record, run, rows):
    # Exact requested pose and submitted axes from the retained first real audit
    # failure: native-live-camera-path-final, yaw -90 float SinCos residual.
    pose=[0,500000,10597818.46451951,-46.34710475102716,-90.0,0]
    poses=json.loads(record["poses_json"]);poses[0]=pose;record["poses_json"]=json.dumps(poses)
    record["steps"][0].update(location_world_cm=pose[:3],rotation_pitch_yaw_roll_deg=pose[3:])
    rows[0]["view"]={"position":pose[:3]}
    rows[0]["raw_view"].update(origin_world_cm=pose[:3],
        forward_world=[-3.017343863719383e-8,-0.6902877862247849,-0.7235349142846424],
        right_world=[0.9999999999999992,-4.371139000186242e-8,0],
        up_world=[-3.16267168182601e-8,-0.7235349142846418,0.6902877862247855])


class EvidenceTests(unittest.TestCase):
    def test_duplicate_json_key_rejected(self):
        with self.assertRaises(ValueError):checker.parse('{"passed": false, "passed": true}')

    def test_nonfinite_json_rejected(self):
        for value in ("NaN","Infinity","-Infinity","1e999"):
            with self.subTest(value=value),self.assertRaises(ValueError):checker.parse('{"duration":'+value+'}')

    def test_relative_path_is_bounded(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d)
            self.assertEqual(checker.safe(base,"case/report.json"),(base/"case/report.json").resolve())
            for name in ("../outside","/etc/passwd"):
                with self.assertRaises(ValueError):checker.safe(base,name)

    def test_symlink_escape_rejected(self):
        with tempfile.TemporaryDirectory() as d, tempfile.TemporaryDirectory() as other:
            base=Path(d);(base/"escape").symlink_to(other,target_is_directory=True)
            with self.assertRaises(ValueError):checker.safe(base,"escape/report.json")

    def test_passing_summary_cannot_hide_failed_row(self):
        report={"checks":[{"id":"x","passed":False}],"summary":{"passed":1,"total":1,"failed":0}}
        with self.assertRaises(ValueError):checker.passing(report,"trap")

    def test_boolean_success_is_required(self):
        with self.assertRaises(ValueError):checker.passing({"checks":[{"id":"x","passed":1}]},"trap")

    def test_duplicate_check_ids_rejected(self):
        with self.assertRaises(ValueError):checker.passing({"checks":[{"id":"x","passed":True}]*2},"trap")

    def test_inflated_summary_rejected(self):
        with self.assertRaises(ValueError):checker.passing({"checks":[{"id":"x","passed":True}],"summary":{"passed":100,"total":100}},"trap")

    def test_raw_native_tool_result_unwraps(self):
        actual={"total":28,"passed":28,"failed":0}
        raw={"content":[{"type":"text","text":json.dumps({"returnValue":json.dumps(actual)})}]}
        self.assertEqual(checker.unwrap(raw),actual)

    def test_ambiguous_raw_native_result_rejected(self):
        with self.assertRaises(ValueError):checker.unwrap({"content":[{"type":"text","text":"{}"}]*2})

    def test_complete_raw_native_execution_accepted(self):
        checker.native_results(native_report())

    def test_previous_27_test_suite_rejected(self):
        report=native_report()
        report["results"]["tests"]=[r for r in report["results"]["tests"] if r["name"]!="PlanetCompiler.Terrain.CameraPathContract"]
        report["results"].update(total=27,passed=27)
        report["raw"]["RunTestsByFilter"]={"returnValue":json.dumps(report["results"])}
        with self.assertRaises(ValueError):checker.native_results(report)

    def test_native_summary_cannot_replace_raw_failure(self):
        report=native_report();report["results"]["tests"][0]["duration"]=999
        with self.assertRaises(ValueError):checker.native_results(report)

    def test_repeated_native_names_cannot_meet_count(self):
        report=native_report();report["results"]["tests"][0]=copy.deepcopy(report["results"]["tests"][1])
        report["raw"]["RunTestsByFilter"]={"returnValue":json.dumps(report["results"])}
        with self.assertRaises(ValueError):checker.native_results(report)

    def test_complete_56_pose_camera_path_accepted(self):
        with tempfile.TemporaryDirectory() as d:
            record,run,rows=path_fixture();folder=Path(d)
            checker.rapid_camera_path(folder,run,rows,retain_path(folder,record,run))

    def test_observed_unreal_float_sincos_residual_accepted(self):
        with tempfile.TemporaryDirectory() as d:
            record,run,rows=path_fixture();folder=Path(d)
            apply_engine_float_basis(record,run,rows)
            checker.rapid_camera_path(folder,run,rows,retain_path(folder,record,run))

    def test_unreal_rotator_axes_match_sequential_rotations(self):
        # Apply elementary axis rotations to each basis vector independently of
        # the checker's expanded FRotator expressions, including nonzero roll.
        for angles in ((0,0,0),(90,0,0),(0,90,0),(0,0,90),(30,45,60),(-113,221,-307)):
            pitch,yaw,roll=map(math.radians,angles)
            basis=checker.unreal_camera_basis(*angles)
            for key,vector in (("forward_world",[1,0,0]),("right_world",[0,1,0]),("up_world",[0,0,1])):
                x,y,z=vector
                y,z=math.cos(-roll)*y-math.sin(-roll)*z,math.sin(-roll)*y+math.cos(-roll)*z
                x,z=math.cos(-pitch)*x+math.sin(-pitch)*z,-math.sin(-pitch)*x+math.cos(-pitch)*z
                x,y=math.cos(yaw)*x-math.sin(yaw)*y,math.sin(yaw)*x+math.cos(yaw)*y
                for actual,expected in zip(basis[key],(x,y,z)):
                    self.assertAlmostEqual(actual,expected,places=12)

    def test_camera_path_submitted_basis_corruption_rejected(self):
        for key in ("forward_world","right_world","up_world","orthonormal-other-rotation","beyond-rounding"):
            with self.subTest(key=key),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d);inputs=retain_path(folder,record,run)
                if key=="orthonormal-other-rotation":
                    rows[0]["raw_view"].update(forward_world=[0,0,-1],right_world=[-1,0,0],up_world=[0,1,0])
                elif key=="beyond-rounding": rows[0]["raw_view"]["forward_world"][0]=2e-7
                else: rows[0]["raw_view"][key]=[-v for v in rows[0]["raw_view"][key]]
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_incomplete_camera_path_rejected(self):
        for field,value in (("state","running"),("pose_count",55),("submitted_poses",55),("applied_poses",55)):
            with self.subTest(field=field),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();record[field]=value;folder=Path(d)
                inputs=retain_path(folder,record,run)
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_missing_or_changed_audit_input_rejected(self):
        for inputs in ({},{"rapid-cuts-camera-path.json":"0"*64}):
            with self.subTest(inputs=inputs),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d);retain_path(folder,record,run)
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_status_summary_and_link_must_match(self):
        for field in ("summary","link"):
            with self.subTest(field=field),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d);inputs=retain_path(folder,record,run)
                if field=="summary":run["rapid_path"]["elapsed_ms"]=1
                else:run["paths"][0]["status"]["sha256"]="0"*64
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_requires_exact_tagged_pose_rows(self):
        for kind in ("missing","duplicate","reordered","wrong-path","boolean-index"):
            with self.subTest(kind=kind),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d);inputs=retain_path(folder,record,run)
                if kind=="missing":rows.pop()
                elif kind=="duplicate":rows[-1]["path_pose_index"]=54
                elif kind=="reordered":rows[0],rows[1]=rows[1],rows[0]
                elif kind=="wrong-path":rows[0]["path_id"]="unrelated"
                else:rows[0]["path_pose_index"]=False
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_request_step_submission_binding(self):
        for kind in ("request","step","origin","sequence","revision","time","session"):
            with self.subTest(kind=kind),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d)
                if kind=="request":record["poses_json"]="[]"
                elif kind=="step":record["steps"][0]["rotation_pitch_yaw_roll_deg"][0]=0
                elif kind=="origin":rows[0]["raw_view"]["origin_world_cm"][0]=999
                elif kind=="sequence":record["steps"][0]["sequence_before"]=11
                elif kind=="revision":record["steps"][0]["revision_after"]="unrelated"
                elif kind=="time":record["steps"][0]["applied_seconds"]=13
                else:record["tracking_id"]="unrelated"
                inputs=retain_path(folder,record,run)
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_requires_changed_views_during_pending_work(self):
        for kind in ("not-pending","not-changed","only-one-view"):
            with self.subTest(kind=kind),tempfile.TemporaryDirectory() as d:
                record,run,rows=path_fixture();folder=Path(d);inputs=retain_path(folder,record,run)
                for row in rows:
                    if kind=="not-pending":row["pending_operation"]="none"
                    elif kind=="not-changed":row["desired_sequence"]=row["accepted_sequence"]
                    else:row["view"]={"position":[0,0,0]}
                with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_camera_path_publication_only_at_last_pose_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            record,run,rows=path_fixture();folder=Path(d);inputs=retain_path(folder,record,run)
            for row in rows:row["publication_count"]=int(row["path_pose_index"]==55)
            with self.assertRaises(ValueError):checker.rapid_camera_path(folder,run,rows,inputs)

    def test_amended_projection_is_accepted(self):
        checker.validate_projection(projection())

    def test_missing_or_stale_projection_provenance_rejected(self):
        for changed in ({}, {"projection_source":"uninitialized_GetViewToClipNoAA"}):
            raw=projection();raw.pop("projection_source");raw.update(changed)
            with self.assertRaises(ValueError):checker.validate_projection(raw)

    def test_nonzero_or_boolean_jitter_rejected(self):
        for jitter in ([.125,0],[0,-.25],[False,0]):
            raw=projection();raw["temporal_aa_jitter"]=jitter
            with self.assertRaises(ValueError):checker.validate_projection(raw)

    def test_unsupported_projection_rejected(self):
        for i,j,value in ((0,1,.01),(3,3,1),(2,3,0),(0,0,-1),(1,1,float("nan"))):
            raw=projection();raw["projection_no_aa"][i][j]=value
            with self.assertRaises(ValueError):checker.validate_projection(raw)

    def test_png_checksums_and_completeness(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"original.png";data=png();path.write_bytes(data)
            self.assertEqual(checker.png_size(path),(1,1))
            for bad in (data[:-2],data+b"trailing",data[:29]+bytes([data[29]^1])+data[30:]):
                path.write_bytes(bad)
                with self.assertRaises(ValueError):checker.png_size(path)

    def test_skipped_or_disabled_portable_tests_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"tests.xml"
            root=ET.Element("testsuite",tests="11",failures="0",disabled="0",skipped="0",errors="0")
            for name in sorted(checker.PORTABLE_TESTS):ET.SubElement(root,"testcase",name=name,status="run")
            ET.ElementTree(root).write(path);checker.portable_xml(path)
            for attr in ("skipped","disabled","failures","errors"):
                bad=copy.deepcopy(root);bad.set(attr,"1");ET.ElementTree(bad).write(path)
                with self.assertRaises(ValueError):checker.portable_xml(path)
            bad=copy.deepcopy(root);ET.SubElement(bad[0],"skipped");ET.ElementTree(bad).write(path)
            with self.assertRaises(ValueError):checker.portable_xml(path)

    def test_missing_final_evidence_fails_closed(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(FileNotFoundError):checker.Checker(Path(d)).execute()

    def test_stale_artifact_hash_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);path=root/"report.json";path.write_text('{"passed":true}')
            before=checker.digest(path);path.write_text('{"passed":false}')
            with self.assertRaises(ValueError):checker.Checker(root).hashes(root,{"report.json":before})


if __name__ == "__main__":
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(EvidenceTests)
    result=unittest.TextTestRunner(verbosity=1).run(suite)
    print(json.dumps({"status":"pass" if result.wasSuccessful() else "fail","tests_run":result.testsRun,
        "failures":len(result.failures),"errors":len(result.errors),"compiler_executed":False,"editor_called":False,
        "checker_sha256":hashlib.sha256((ROOT/"scripts/check-phase5-evidence.py").read_bytes()).hexdigest(),
        "test_source_sha256":hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}))
    raise SystemExit(0 if result.wasSuccessful() else 1)
