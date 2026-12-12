#!/usr/bin/env python3
"""Independent executable oracles for the bounded crust-history laboratory.

Uses only Python's standard library. It invokes the real compiled CLI, computes
expected values from closed-form cases, and records deliberately corrupted
outputs separately from observations of the real implementation.
"""

from __future__ import annotations

import argparse
import copy
from datetime import datetime, timezone
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys
import time
from typing import Any


SCENARIOS = ("spreading", "subduction", "collision", "transform", "rift")
SECONDS_PER_MYR = 31_557_600_000_000.0


def reject_constant(value: str) -> None:
    raise ValueError(f"JSON contains nonfinite constant {value}")


def unique_object(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"JSON repeats object key {key!r}")
        result[key] = value
    return result


def parse_json(text: str) -> Any:
    return json.loads(text, parse_constant=reject_constant,
                      object_pairs_hook=unique_object)


def digest(value: Any) -> str:
    data = json.dumps(value, sort_keys=True, separators=(",", ":"),
                      allow_nan=False).encode("utf-8")
    return hashlib.sha256(data).hexdigest()


def ensure(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def near(actual: float, expected: float, label: str, *,
         relative: float = 5e-12, absolute: float = 1e-8) -> None:
    ensure(isinstance(actual, (int, float)) and math.isfinite(actual),
           f"{label}: observed value is not finite")
    ensure(math.isclose(actual, expected, rel_tol=relative, abs_tol=absolute),
           f"{label}: observed {actual:.17g}, expected {expected:.17g}")


def finite_tree(value: Any, path: str = "result") -> None:
    if isinstance(value, float):
        ensure(math.isfinite(value), f"{path} contains a nonfinite number")
    elif isinstance(value, dict):
        for key, child in value.items():
            finite_tree(child, f"{path}.{key}")
    elif isinstance(value, list):
        for index, child in enumerate(value):
            finite_tree(child, f"{path}[{index}]")


def closed_form(recipe: dict[str, Any], time_myr: float) -> dict[str, float]:
    """Integrate uniform spherical-strip flux; no implementation calls used."""
    radius = recipe["radius_m"]
    area_per_radian = 2 * radius**2 * math.sin(recipe["half_latitude_rad"])
    width = recipe["initial_width_rad"]
    angle = recipe["boundary_speed_cm_per_yr"] * 10_000 * time_myr / radius
    scenario = recipe["scenario"]
    oceanic_initial = scenario in ("spreading", "subduction")
    initial_h = recipe[("oceanic" if oceanic_initial else "continental") + "_thickness_m"]
    initial_age = recipe[("initial_oceanic" if oceanic_initial else "initial_continental") + "_age_myr"]
    initial_area = area_per_radian * width
    initial_volume = initial_area * initial_h
    made_width = removed_width = deformation_width = 0.0
    left = -width / 2
    right = width / 2
    active_creation_time = 0.0
    effective_angle = angle
    if scenario == "spreading":
        made_width = angle
        active_creation_time = time_myr
        left -= angle / 2
        right += angle / 2
    elif scenario == "subduction":
        removed_width = min(angle, width)
        effective_angle = removed_width
        left, right = -width + removed_width, 0.0
    elif scenario == "collision":
        compression = min(angle, width * (1 - recipe["collision_min_width_fraction"]))
        effective_angle = compression
        deformation_width = -compression
        left, right = -(width - compression) / 2, (width - compression) / 2
    elif scenario == "transform":
        left += angle
        right += angle
    elif scenario == "rift":
        stretch_capacity = width * (recipe["breakup_stretch"] - 1)
        deformation_width = min(angle, stretch_capacity)
        made_width = max(0.0, angle - stretch_capacity)
        if angle > 0:
            active_creation_time = time_myr * made_width / angle
        left -= angle / 2
        right += angle / 2
    else:
        raise AssertionError("Unknown scenario in result recipe")
    created_area = made_width * area_per_radian
    removed_area = removed_width * area_per_radian
    created_volume = created_area * recipe["oceanic_thickness_m"]
    retained_volume = initial_volume - removed_area * initial_h
    return {
        "initial_area_m2": initial_area,
        "initial_volume_m3": initial_volume,
        "created_area_m2": created_area,
        "removed_area_m2": removed_area,
        "deformation_area_delta_m2": deformation_width * area_per_radian,
        "created_volume_m3": created_volume,
        "removed_volume_m3": removed_area * initial_h,
        "present_area_m2": initial_area + created_area - removed_area + deformation_width * area_per_radian,
        "present_volume_m3": retained_volume + created_volume,
        "left_rad": left,
        "right_rad": right,
        "relative_displacement_m": effective_angle * radius,
        "age_volume_first_m3_myr": retained_volume * (initial_age + time_myr) + created_volume * active_creation_time / 2,
        "age_volume_second_m3_myr2": retained_volume * (initial_age + time_myr)**2 + created_volume * active_creation_time**2 / 3,
    }


def inspect_history(data: dict[str, Any], *, scenario: str, seed: str,
                    steps: int, dt_myr: float, cells: int) -> dict[str, Any]:
    finite_tree(data)
    ensure(data["schema_version"] == "planet.history.v1", "Unexpected history schema")
    ensure(data["model_version"] == "material-strips.v1", "Unexpected material model")
    recipe = data["recipe"]
    for key, expected in {"scenario": scenario, "seed": seed, "steps": steps,
                          "dt_myr": dt_myr, "cells": cells}.items():
        ensure(recipe[key] == expected, f"Recipe does not match requested {key}")
    ensure(recipe["schema_version"] == data["schema_version"], "Recipe schema disagrees")
    ensure(recipe["model_version"] == data["model_version"], "Recipe model disagrees")
    ensure(bool(recipe["core_version"]), "Missing compiler version")
    ensure(len(data["recipe_id"]) == 24 and data["recipe_id"].startswith("fnv1a64-"),
           "Missing declared recipe fingerprint")
    near(recipe["seconds_per_myr"], SECONDS_PER_MYR, "Julian time conversion")
    ensure(recipe["euler_axis_unit"] == [0, 0, 1], "Unexpected prescribed Euler axis")
    ensure(bool(data.get("scope")), "Model scope is missing")
    snapshots = data["snapshots"]
    ensure(len(snapshots) == steps + 1, "History has wrong number of snapshots")
    catalog = {parcel["id"]: parcel for parcel in data["parcels"]}
    ensure(len(catalog) == len(data["parcels"]), "Duplicate material identities")
    initial_ids = {parcel["id"] for parcel in snapshots[0]["parcels"]}
    ensure(len(initial_ids) == cells, "Initial material resolution differs from recipe")
    initial_material = "oceanic" if scenario in ("spreading", "subduction") else "continental"
    area_scale = 2 * recipe["radius_m"]**2 * math.sin(recipe["half_latitude_rad"])
    source_rate = area_scale * recipe["boundary_speed_cm_per_yr"] * 10_000 / recipe["radius_m"]
    for identifier, parcel in catalog.items():
        ensure(parcel["material"] in ("continental", "oceanic"), "Unknown material class")
        ensure(parcel["reference_area_m2"] > 0, "Nonpositive reference material area")
        near(parcel["density_kg_m3"], recipe[parcel["material"] + "_density_kg_m3"], "Material density")
        near(parcel["reference_volume_m3"], parcel["reference_area_m2"] *
             recipe[parcel["material"] + "_thickness_m"], "Reference material volume")
        start, end, mean = (parcel["birth_start_myr"], parcel["birth_end_myr"], parcel["birth_time_myr"])
        if identifier in initial_ids:
            ensure(parcel["material"] == initial_material, "Initial material class changed")
            age = recipe["initial_" + initial_material + "_age_myr"]
            near(start, -age, "Initial formation interval start")
            near(end, -age, "Initial formation interval end")
            near(mean, -age, "Initial formation time")
        else:
            ensure(scenario in ("spreading", "rift"), "Unexpected newly created material")
            ensure(parcel["material"] == "oceanic", "New source material is not oceanic")
            ensure(0 <= start < end <= steps * dt_myr + 1e-12, "Invalid source formation interval")
            near(mean, (start + end) / 2, "Uniform source mean formation time")
            near(parcel["reference_area_m2"], source_rate * (end - start) / 2,
                 "Independent source flux for each ridge side")

    max_area_residual = max_volume_residual = 0.0
    per_snapshot = []
    for index, snapshot in enumerate(snapshots):
        ensure(snapshot["index"] == index, "Snapshot sequence is out of order")
        time_myr = index * dt_myr
        near(snapshot["time_myr"], time_myr, "Snapshot geological clock")
        near(snapshot["elapsed_seconds"], time_myr * SECONDS_PER_MYR, "Snapshot physical clock")
        expected = closed_form(recipe, time_myr)
        near(snapshot["relative_displacement_m"], expected["relative_displacement_m"],
             "Prescribed displacement and terminal event timing")
        normal_sign = -1 if scenario in ("collision", "subduction") else 1
        normal_distance = 0 if scenario == "transform" else normal_sign * expected["relative_displacement_m"]
        shear_distance = expected["relative_displacement_m"] if scenario == "transform" else 0
        speed = recipe["boundary_speed_cm_per_yr"] * 10_000
        stopped = ((scenario == "subduction" and expected["present_area_m2"] == 0) or
                   (scenario == "collision" and expected["present_area_m2"] <=
                    expected["initial_area_m2"] * recipe["collision_min_width_fraction"] * (1 + 1e-14)))
        near(snapshot["signed_normal_displacement_m"], normal_distance, "Signed opening and convergence displacement")
        near(snapshot["signed_shear_displacement_m"], shear_distance, "Signed transform displacement")
        near(snapshot["normal_rate_m_per_myr"],
             0 if scenario == "transform" or stopped else normal_sign * speed,
             "Boundary normal velocity and terminal stop")
        near(snapshot["shear_rate_m_per_myr"], speed if scenario == "transform" else 0,
             "Boundary tangential velocity")
        ledger = snapshot["ledger"]
        for key in expected.keys() & ledger.keys():
            near(ledger[key], expected[key], "Analytic " + key)
        states = snapshot["parcels"]
        ids = [state["id"] for state in states]
        ensure(len(ids) == len(set(ids)), "Material appears twice in a snapshot")
        ensure(set(ids) <= catalog.keys(), "Snapshot refers to unknown material")
        age_first = age_second = 0.0
        for state in states:
            material = catalog[state["id"]]
            lo, hi = state["longitude_start_rad"], state["longitude_end_rad"]
            ensure(hi > lo, "Parcel longitude interval is empty or reversed")
            ensure(state["thickness_m"] > 0 and state["volume_m3"] > 0,
                   "Surviving material is nonpositive")
            near(state["area_m2"], area_scale * (hi - lo), "Area from independently integrated spherical geometry")
            near(state["volume_m3"], state["area_m2"] * state["thickness_m"], "Material volume from geometry")
            direction = state["centroid_unit"]
            ensure(len(direction) == 3, "Spherical position is not a three-vector")
            near(math.fsum(component**2 for component in direction), 1.0,
                 "Spherical position stays at unit radius", absolute=2e-12)
            angle = (lo + hi) / 2 + recipe["frame_longitude_rad"]
            for component, exact in zip(direction, (math.cos(angle), math.sin(angle), 0.0)):
                near(component, exact, "Closed-form Euler position", absolute=2e-12)
            ensure(material["birth_end_myr"] <= time_myr + 1e-10,
                   "Material appears before its creation interval has completed")
            age = time_myr - material["birth_time_myr"]
            interval = material["birth_end_myr"] - material["birth_start_myr"]
            ensure(age >= 0, "Material age is negative")
            age_first += state["volume_m3"] * age
            age_second += state["volume_m3"] * (age * age + interval * interval / 12)
            if scenario != "subduction":
                near(state["volume_m3"], material["reference_volume_m3"], "Surviving parcel conserves original volume")
        ordered = sorted(states, key=lambda state: state["longitude_start_rad"])
        for left, right in zip(ordered, ordered[1:]):
            near(left["longitude_end_rad"], right["longitude_start_rad"],
                 "Strip coverage has no hidden gap or overlap", absolute=2e-12)
        if states:
            near(ordered[0]["longitude_start_rad"], expected["left_rad"], "Independent left strip boundary", absolute=2e-12)
            near(ordered[-1]["longitude_end_rad"], expected["right_rad"], "Independent right strip boundary", absolute=2e-12)
        else:
            near(expected["present_area_m2"], 0.0, "Empty history requires exhausted inventory")
        area = math.fsum(state["area_m2"] for state in states)
        volume = math.fsum(state["volume_m3"] for state in states)
        near(area, expected["present_area_m2"], "Independent sum of surviving area")
        near(volume, expected["present_volume_m3"], "Independent sum of surviving volume")
        near(age_first, expected["age_volume_first_m3_myr"], "Continuously formed material mean age")
        near(age_second, expected["age_volume_second_m3_myr2"], "Continuously formed material age variance")
        near(ledger["present_area_m2"], area, "Reported area matches actual parcels")
        near(ledger["present_volume_m3"], volume, "Reported volume matches actual parcels")
        area_residual = area - expected["present_area_m2"]
        volume_residual = volume - expected["present_volume_m3"]
        near(ledger["area_residual_m2"], 0, "Area budget closes",
             absolute=expected["initial_area_m2"] * 5e-12)
        near(ledger["volume_residual_m3"], 0, "Volume budget closes",
             absolute=expected["initial_volume_m3"] * 5e-12)
        max_area_residual = max(max_area_residual, abs(area_residual) / expected["initial_area_m2"])
        max_volume_residual = max(max_volume_residual, abs(volume_residual) / expected["initial_volume_m3"])
        per_snapshot.append({"time_myr": time_myr, "area_m2": area,
                             "volume_m3": volume, "age_first": age_first,
                             "age_second": age_second})
    final_expected = closed_form(recipe, steps * dt_myr)
    kinds = {event["kind"] for event in data["events"]}
    for event in data["events"]:
        ensure(0 <= event["start_time_myr"] <= event["end_time_myr"] <= steps * dt_myr + 1e-10,
               "Material event time is outside the compiled history")
        if event["kind"] == "oceanic_creation":
            ensure(event["area_delta_m2"] > 0 and event["volume_delta_m3"] > 0,
                   "Creation event has wrong flux sign")
        elif event["kind"] == "oceanic_removal":
            ensure(event["area_delta_m2"] < 0 and event["volume_delta_m3"] < 0,
                   "Removal event has wrong flux sign")
        elif event["kind"] == "continental_deformation":
            near(event["volume_delta_m3"], 0, "Deformation event cannot create or remove material")
        else:
            ensure(event["kind"] in ("prescribed_breakup", "prescribed_shortening_limit", "oceanic_inventory_exhausted"),
                   "Unrecognized physical event")
            near(event["area_delta_m2"], 0, "Transition event changes no area by itself")
            near(event["volume_delta_m3"], 0, "Transition event changes no volume by itself")
    near(math.fsum(event["area_delta_m2"] for event in data["events"]),
         final_expected["present_area_m2"] - final_expected["initial_area_m2"],
         "Event area ledger reconciles with geometry",
         absolute=final_expected["initial_area_m2"] * 5e-12)
    near(math.fsum(event["volume_delta_m3"] for event in data["events"]),
         final_expected["present_volume_m3"] - final_expected["initial_volume_m3"],
         "Event volume ledger reconciles with material",
         absolute=final_expected["initial_volume_m3"] * 5e-12)
    if scenario == "transform":
        ensure(not data["events"], "Rigid transform transport spuriously exchanges material")
    transitions = {
        "rift": ("prescribed_breakup", recipe["initial_width_rad"] * recipe["radius_m"] *
                 (recipe["breakup_stretch"] - 1) / (recipe["boundary_speed_cm_per_yr"] * 10_000)),
        "collision": ("prescribed_shortening_limit", recipe["initial_width_rad"] * recipe["radius_m"] *
                      (1 - recipe["collision_min_width_fraction"]) / (recipe["boundary_speed_cm_per_yr"] * 10_000)),
        "subduction": ("oceanic_inventory_exhausted", recipe["initial_width_rad"] * recipe["radius_m"] /
                       (recipe["boundary_speed_cm_per_yr"] * 10_000)),
    }
    if scenario in transitions:
        event_kind, expected_time = transitions[scenario]
        matching = [event for event in data["events"] if event["kind"] == event_kind]
        ensure(len(matching) == int(expected_time <= steps * dt_myr),
               "Prescribed transition is missing, premature, or repeated")
        if matching:
            near(matching[0]["start_time_myr"], expected_time, "Exact transition start")
            near(matching[0]["end_time_myr"], expected_time, "Exact transition end")
    return {"snapshots_checked": len(snapshots), "material_identities": len(catalog),
            "events_checked": len(data["events"]), "event_kinds": sorted(kinds),
            "max_area_residual_fraction": max_area_residual,
            "max_volume_residual_fraction": max_volume_residual,
            "final_area_m2": per_snapshot[-1]["area_m2"],
            "final_volume_m3": per_snapshot[-1]["volume_m3"],
            "final_phase": snapshots[-1]["phase"],
            "aggregates": per_snapshot}


class Runner:
    def __init__(self, compiler: Path, output_directory: Path) -> None:
        self.compiler = compiler.resolve()
        self.output_directory = output_directory.resolve()
        self.output_directory.mkdir(parents=True, exist_ok=True)
        self.checks: list[dict[str, Any]] = []
        self.cases: dict[str, Any] = {}
        self.planted_defects: list[dict[str, Any]] = []

    def source_provenance(self) -> dict[str, Any]:
        candidates = [parent for parent in self.compiler.parents
                      if (parent / "core/src/history.cpp").is_file()]
        if not candidates:
            return {"source_root": None, "source_sha256": {},
                    "note": "Source checkout could not be located from executable path."}
        root = candidates[0]
        paths = ("CMakeLists.txt", "core/include/planet/history.hpp", "core/src/history.cpp",
                 "core/tools/main.cpp", "tests/history_tests.cpp", "docs/MODEL.md")
        return {"source_root": str(root), "source_sha256": {
            path: hashlib.sha256((root / path).read_bytes()).hexdigest()
            for path in paths if (root / path).is_file()}}

    def record(self, identifier: str, label: str, action: Any) -> Any:
        start = time.monotonic()
        try:
            evidence = action()
        except Exception as error:
            self.checks.append({"id": identifier, "label": label,
                                "passed": False, "evidence": str(error),
                                "duration_seconds": time.monotonic() - start})
            return None
        self.checks.append({"id": identifier, "label": label,
                            "passed": True, "evidence": evidence,
                            "duration_seconds": time.monotonic() - start})
        return evidence

    def invoke(self, arguments: list[str], *, valid: bool = True) -> dict[str, Any]:
        command = [str(self.compiler), *arguments]
        completed = subprocess.run(command, capture_output=True, text=True,
                                   timeout=20, check=False)
        if valid:
            ensure(completed.returncode == 0,
                   f"CLI exited {completed.returncode}: {completed.stderr[:2000]}")
            ensure(not completed.stderr.strip(),
                   f"Successful CLI emitted diagnostics: {completed.stderr[:1000]}")
            value = parse_json(completed.stdout)
            ensure(isinstance(value, dict), "CLI result must be one JSON object")
            return {"data": value, "stdout_sha256": hashlib.sha256(
                    completed.stdout.encode("utf-8")).hexdigest()}
        ensure(completed.returncode == 2,
               f"Invalid request exited {completed.returncode}, expected 2")
        ensure(bool(completed.stderr.strip()), "Invalid request gave no diagnostic")
        ensure(not completed.stdout.strip(), "Invalid request emitted a result")
        return {"arguments": arguments, "exit_code": completed.returncode,
                "diagnostic": completed.stderr.strip()[:1000]}

    def compile(self, scenario: str, *, seed: str = "oracle-1847", steps: int = 20,
                dt_myr: float = 0.5, cells: int = 16) -> dict[str, Any]:
        return self.invoke(["compile", "--scenario", scenario, "--seed", seed,
                            "--steps", str(steps), "--dt-myr", str(dt_myr),
                            "--cells", str(cells)])

    def save(self, name: str, value: Any) -> None:
        (self.output_directory / name).write_text(
            json.dumps(value, indent=2, allow_nan=False) + "\n", encoding="utf-8")

    def invalid_inputs(self) -> None:
        base = ["compile", "--scenario", "spreading"]
        inputs = [
            ("unknown_scenario", ["compile", "--scenario", "invented"]),
            ("empty_seed", base + ["--seed", ""]),
            ("long_seed", base + ["--seed", "x" * 257]),
            ("zero_steps", base + ["--steps", "0"]),
            ("negative_steps", base + ["--steps", "-1"]),
            ("fractional_steps", base + ["--steps", "1.5"]),
            ("excessive_steps", base + ["--steps", "100000000"]),
            ("zero_timestep", base + ["--dt-myr", "0"]),
            ("negative_timestep", base + ["--dt-myr", "-0.5"]),
            ("nan_timestep", base + ["--dt-myr", "nan"]),
            ("infinite_timestep", base + ["--dt-myr", "inf"]),
            ("excessive_timestep", base + ["--dt-myr", "1e300"]),
            ("zero_cells", base + ["--cells", "0"]),
            ("negative_cells", base + ["--cells", "-1"]),
            ("excessive_cells", base + ["--cells", "100000000"]),
            ("unknown_option", base + ["--invented", "1"]),
            ("missing_value", base + ["--steps"]),
            ("non_ascii_seed", base + ["--seed", "t\u00e9st"]),
            ("steps_above_documented_limit", base + ["--steps", "129"]),
            ("cells_below_documented_limit", base + ["--cells", "1"]),
            ("cells_above_documented_limit", base + ["--cells", "65"]),
            ("timestep_below_documented_limit", base + ["--dt-myr", "0.000999"]),
            ("timestep_above_documented_limit", base + ["--dt-myr", "5.001"]),
            ("duration_above_documented_limit", base + ["--steps", "21", "--dt-myr", "5"]),
            ("control_character_seed", base + ["--seed", "a\nb"]),
            ("duplicate_option", base + ["--steps", "4", "--steps", "8"]),
        ]
        for name, arguments in inputs:
            self.record("invalid_" + name,
                        "Reject invalid request: " + name.replace("_", " "),
                        lambda a=arguments: self.invoke(a, valid=False))

    def report(self) -> dict[str, Any]:
        passed = sum(check["passed"] for check in self.checks)
        return {
            "schema_version": 1,
            "report_kind": "independent executable and analytic verification",
            "created_at_utc": datetime.now(timezone.utc).isoformat(),
            "compiler_path": str(self.compiler),
            "compiler_sha256": hashlib.sha256(self.compiler.read_bytes()).hexdigest(),
            "oracle_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
            **self.source_provenance(),
            "passed": passed == len(self.checks),
            "summary": {"passed": passed, "failed": len(self.checks) - passed,
                        "total": len(self.checks)},
            "checks": self.checks,
            "case_files": {name: name + ".json" for name in self.cases},
            "planted_defects": self.planted_defects,
            "limits": [
                "Closed-form checks validate this prescribed strip model only.",
                "This report does not establish global topology or geological realism.",
                "Planted defects are deliberate local edits of captured output.",
                "Repeated execution tests determinism on this compiler build and host.",
            ],
        }


def compare_refinement(coarse: dict[str, Any], refined: dict[str, Any], *,
                       time_factor: int = 1) -> dict[str, Any]:
    ensure(len(refined["aggregates"]) == (len(coarse["aggregates"]) - 1) * time_factor + 1,
           "Refinement compares inconsistent history durations")
    for index, old in enumerate(coarse["aggregates"]):
        new = refined["aggregates"][index * time_factor]
        for key in ("time_myr", "area_m2", "volume_m3", "age_first", "age_second"):
            near(new[key], old[key], "Refinement preserves analytic " + key)
    return {"common_snapshots": len(coarse["aggregates"]),
            "compared": ["occupied area", "material volume", "mean material age", "age distribution variance"],
            "interpretation": "Closed-form invariants agree; no spatial discretization accuracy order is claimed."}


def exercise(runner: Runner) -> None:
    seed, steps, dt_myr, cells = "oracle-1847", 20, 0.5, 16
    default_request = {"seed": seed, "steps": steps, "dt_myr": dt_myr, "cells": cells}
    for scenario in SCENARIOS:
        def check_case(s: str = scenario) -> dict[str, Any]:
            captured = runner.compile(s, **default_request)
            result = captured["data"]
            metrics = inspect_history(result, scenario=s, **default_request)
            runner.cases[s] = {"data": result, "metrics": metrics,
                               "stdout_sha256": captured["stdout_sha256"]}
            runner.save(s + ".json", result)
            return {key: value for key, value in metrics.items() if key != "aggregates"}
        runner.record(scenario + "_analytic", scenario.title() + ": independent geometry, material, time and event checks", check_case)
    for scenario in SCENARIOS:
        if scenario not in runner.cases:
            continue
        base = runner.cases[scenario]
        def repeated(s: str = scenario, b: dict[str, Any] = base) -> dict[str, Any]:
            again = runner.compile(s, **default_request)
            ensure(again["stdout_sha256"] == b["stdout_sha256"], "Identical recipe changed serialized history")
            return {"stdout_sha256": again["stdout_sha256"], "comparison": "byte-identical CLI output"}
        runner.record(scenario + "_repeat", scenario.title() + ": repeated recipe gives identical history", repeated)
        def changed_seed(s: str = scenario, b: dict[str, Any] = base) -> dict[str, Any]:
            other_seed = 'oracle-1848 "quoted" \\ seed'
            changed = runner.compile(s, seed=other_seed, steps=steps, dt_myr=dt_myr, cells=cells)["data"]
            metrics = inspect_history(changed, scenario=s, seed=other_seed, steps=steps, dt_myr=dt_myr, cells=cells)
            ensure(changed["recipe_id"] != b["data"]["recipe_id"], "Changed seed retained recipe identity")
            compare_refinement(b["metrics"], metrics)
            return {"original_recipe_id": b["data"]["recipe_id"], "changed_recipe_id": changed["recipe_id"],
                    "comparison": "Recipe identity changes; material invariants survive a changed orientation and JSON-escaped seed"}
        runner.record(scenario + "_changed_recipe", scenario.title() + ": changed recipe has a distinct identity", changed_seed)
        def time_refinement(s: str = scenario, b: dict[str, Any] = base) -> dict[str, Any]:
            refined = runner.compile(s, seed=seed, steps=steps * 2, dt_myr=dt_myr / 2, cells=cells)["data"]
            metrics = inspect_history(refined, scenario=s, seed=seed, steps=steps * 2, dt_myr=dt_myr / 2, cells=cells)
            ensure(refined["recipe_id"] != b["data"]["recipe_id"], "Timestep refinement absent from recipe identity")
            return compare_refinement(b["metrics"], metrics, time_factor=2)
        runner.record(scenario + "_time_refinement", scenario.title() + ": halving timestep preserves analytic history", time_refinement)
        def space_refinement(s: str = scenario, b: dict[str, Any] = base) -> dict[str, Any]:
            refined = runner.compile(s, seed=seed, steps=steps, dt_myr=dt_myr, cells=cells * 2)["data"]
            metrics = inspect_history(refined, scenario=s, seed=seed, steps=steps, dt_myr=dt_myr, cells=cells * 2)
            ensure(refined["recipe_id"] != b["data"]["recipe_id"], "Parcel refinement absent from recipe identity")
            return compare_refinement(b["metrics"], metrics)
        runner.record(scenario + "_space_refinement", scenario.title() + ": doubling material resolution preserves analytic history", space_refinement)
    for scenario in ("collision", "subduction"):
        def terminal_case(s: str = scenario) -> dict[str, Any]:
            result = runner.compile(s, seed=seed, steps=40, dt_myr=0.5, cells=16)["data"]
            metrics = inspect_history(result, scenario=s, seed=seed, steps=40, dt_myr=0.5, cells=16)
            runner.save(s + "-terminal.json", result)
            return {"final_phase": metrics["final_phase"], "event_kinds": metrics["event_kinds"],
                    "comparison": "Unaligned event time is resolved exactly, followed by zero boundary velocity"}
        runner.record(scenario + "_terminal", scenario.title() + ": exact terminal event stops motion without losing material", terminal_case)
    valid_edges = [
        ("minimum", "spreading", 1, 0.001, 2, "a"),
        ("odd_resolution", "rift", 17, 0.3, 3, seed),
        ("maximum_dimensions", "spreading", 128, 0.5, 64, "x" * 256),
        ("maximum_duration", "subduction", 20, 5.0, 64, seed),
    ]
    for label, scenario, count, interval, resolution, edge_seed in valid_edges:
        def valid_edge(s: str = scenario, n: int = count, dt: float = interval,
                       c: int = resolution, ss: str = edge_seed) -> dict[str, Any]:
            captured = runner.compile(s, seed=ss, steps=n, dt_myr=dt, cells=c)
            metrics = inspect_history(captured["data"], scenario=s, seed=ss, steps=n, dt_myr=dt, cells=c)
            return {"scenario": s, "steps": n, "dt_myr": dt, "cells": c,
                    "snapshots_checked": metrics["snapshots_checked"],
                    "max_volume_residual_fraction": metrics["max_volume_residual_fraction"]}
        runner.record("valid_" + label, "Accept valid boundary case: " + label.replace("_", " "), valid_edge)
    if "spreading" in runner.cases:
        original = runner.cases["spreading"]["data"]
        mutations = [
            ("invented_volume", "Increase a parcel's volume by one percent", lambda d: d["snapshots"][-1]["parcels"][0].__setitem__("volume_m3", d["snapshots"][-1]["parcels"][0]["volume_m3"] * 1.01)),
            ("wrong_spherical_area", "Increase spherical parcel area by one percent", lambda d: d["snapshots"][-1]["parcels"][0].__setitem__("area_m2", d["snapshots"][-1]["parcels"][0]["area_m2"] * 1.01)),
            ("lost_parcel", "Drop surviving material from the final snapshot", lambda d: d["snapshots"][-1]["parcels"].pop()),
            ("fake_age", "Move initial formation time forward one million years", lambda d: d["parcels"][0].__setitem__("birth_time_myr", d["parcels"][0]["birth_time_myr"] + 1)),
            ("off_sphere", "Move a spherical parcel off the unit sphere", lambda d: d["snapshots"][-1]["parcels"][0]["centroid_unit"].__setitem__(2, 0.1)),
            ("reversed_opening", "Reverse the signed opening displacement", lambda d: d["snapshots"][-1].__setitem__("signed_normal_displacement_m", -d["snapshots"][-1]["signed_normal_displacement_m"])),
            ("wrong_recipe", "Replace recorded seed while retaining the result", lambda d: d["recipe"].__setitem__("seed", "unrequested-seed")),
            ("false_ledger", "Increase recorded creation without actual material", lambda d: d["snapshots"][-1]["ledger"].__setitem__("created_volume_m3", d["snapshots"][-1]["ledger"]["created_volume_m3"] * 1.01)),
        ]
        for name, label, mutate in mutations:
            def planted(n: str = name, description: str = label, mutation: Any = mutate) -> dict[str, Any]:
                corrupt = copy.deepcopy(original)
                mutation(corrupt)
                detection = ""
                try:
                    inspect_history(corrupt, scenario="spreading", **default_request)
                except (AssertionError, ValueError, KeyError) as error:
                    detection = str(error)
                ensure(bool(detection), "Planted corruption escaped the independent oracle")
                filename = "planted-" + n + ".json"
                runner.save(filename, corrupt)
                evidence = {"id": n, "description": description, "deliberately_planted": True,
                            "detected": True, "detector_message": detection, "corrupted_output": filename,
                            "corrupted_output_sha256": hashlib.sha256(
                                (runner.output_directory / filename).read_bytes()).hexdigest()}
                runner.planted_defects.append(evidence)
                return evidence
            runner.record("planted_" + name, "Detect planted fault: " + label.lower(), planted)
    runner.invalid_inputs()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True, help="Actual compiled planet-core executable")
    parser.add_argument("--output-directory", type=Path, required=True, help="Report and captured-result directory")
    args = parser.parse_args()
    runner = Runner(args.compiler, args.output_directory)
    exercise(runner)
    report = runner.report()
    runner.save("report.json", report)
    print(json.dumps({"passed": report["passed"], "summary": report["summary"],
                      "report": str(runner.output_directory / "report.json")}, allow_nan=False))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
