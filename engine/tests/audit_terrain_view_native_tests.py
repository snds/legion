#!/usr/bin/env python3
"""Focused camera-path audit integration tests; retained fixtures, no editor."""
import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/"scripts"))


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


audit = module("native_audit", ROOT/"scripts/audit-terrain-view-native.py")
fixtures = module("evidence_fixtures", ROOT/"tests/check_phase5_evidence_tests.py")


class CameraPathAuditTests(unittest.TestCase):
    def exercise(self, change=None):
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            record, run, rows = fixtures.path_fixture()
            if change:
                change(record, run, rows)
            fixtures.retain_path(folder, record, run)
            inputs, checks = {}, []

            def load(name):
                inputs[name] = audit.sha(folder/name)
                return audit.read(folder/name)

            def check(label, condition, detail=None):
                self.assertTrue(condition, label)
                checks.append((label, detail))

            audit.audit_camera_path(folder, run, rows, load, check)
            self.assertEqual(inputs, {"rapid-cuts-camera-path.json": audit.sha(folder/"rapid-cuts-camera-path.json")})
            self.assertEqual(len(checks), 1)
            self.assertEqual(checks[0][1]["submitted_poses"], 56)
            self.assertNotIn("rapid_during", run)

    def test_completed_path_is_hashed_without_obsolete_polling(self):
        self.exercise()

    def test_observed_unreal_float_sincos_residual_accepted(self):
        self.exercise(fixtures.apply_engine_float_basis)

    def test_incomplete_status_cannot_pass(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: record.update(submitted_poses=55))

    def test_unrelated_tagged_row_cannot_replace_pose(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: rows[0].update(path_id="other-path"))

    def test_request_must_bind_actual_camera_origin(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: rows[0]["raw_view"].update(origin_world_cm=[999,0,0]))

    def test_requested_rotation_must_bind_every_submitted_basis_vector(self):
        for key in ("forward_world","right_world","up_world","orthonormal-other-rotation","beyond-rounding"):
            with self.subTest(key=key),self.assertRaises(ValueError):
                if key=="orthonormal-other-rotation":
                    self.exercise(lambda record, run, rows: rows[0]["raw_view"].update(
                        forward_world=[0,0,-1],right_world=[-1,0,0],up_world=[0,1,0]))
                elif key=="beyond-rounding":
                    self.exercise(lambda record, run, rows: rows[0]["raw_view"].update(forward_world=[2e-7,0,-1]))
                else:
                    self.exercise(lambda record, run, rows: rows[0]["raw_view"].update({key:[-v for v in rows[0]["raw_view"][key]]}))

    def test_step_must_bind_observed_sequence(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: record["steps"][0].update(sequence_after=10))

    def test_changed_views_must_arrive_during_pending_work(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: [r.update(pending_operation="none") for r in rows])

    def test_publication_only_at_pose_55_fails(self):
        with self.assertRaises(ValueError):
            self.exercise(lambda record, run, rows: [r.update(publication_count=int(r["path_pose_index"]==55)) for r in rows])

    def test_summary_and_retained_hash_cannot_be_forged(self):
        with tempfile.TemporaryDirectory() as directory:
            folder=Path(directory)
            for kind in ("summary", "hash"):
                with self.subTest(kind=kind):
                    record, run, rows=fixtures.path_fixture()
                    fixtures.retain_path(folder, record, run)
                    if kind=="summary": run["rapid_path"]["submitted_poses"]=55
                    else: run["paths"][0]["status"]["sha256"]="0"*64
                    with self.assertRaises(ValueError):
                        audit.audit_camera_path(folder, run, rows, lambda name:audit.read(folder/name),
                            lambda *args:self.fail("Invalid evidence produced a passing audit check"))


if __name__ == "__main__":
    unittest.main()
