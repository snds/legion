#!/usr/bin/env python3
"""Independent executable and geometric checks for spherical finite volumes.

Numerical checks do not certify geological mechanisms. Reports retain measured
transport diffusion and explicitly unresolved column deformation.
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

SECONDS_PER_MYR = 31_557_600_000_000.0


def ensure(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def near(actual: float, expected: float, label: str, *, relative: float = 2e-11,
         absolute: float = 1e-9) -> None:
    ensure(isinstance(actual, (float, int)) and math.isfinite(actual), label + " is not finite")
    ensure(math.isclose(actual, expected, rel_tol=relative, abs_tol=absolute),
           f"{label}: got {actual:.17g}, expected {expected:.17g}")


def dot(a: Any, b: Any) -> float:
    return math.fsum(x * y for x, y in zip(a, b))


def cross(a: Any, b: Any) -> list[float]:
    return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]


def norm(a: Any) -> float:
    return math.sqrt(dot(a, a))


def normalized(a: Any) -> list[float]:
    size = norm(a)
    ensure(size > 1e-30, "Cannot normalize a zero direction")
    return [value / size for value in a]


def rotate(vector: Any, omega: Any, elapsed: float) -> list[float]:
    speed = norm(omega)
    if speed == 0:
        return list(vector)
    axis = [value / speed for value in omega]
    angle = speed * elapsed
    sine, cosine = math.sin(angle), math.cos(angle)
    skew = cross(axis, vector)
    return [cosine * vector[k] + sine * skew[k] +
            (1-cosine) * dot(axis, vector) * axis[k] for k in range(3)]


def finite_tree(value: Any, path: str = "result") -> None:
    if isinstance(value, float):
        ensure(math.isfinite(value), path + " is nonfinite")
    elif isinstance(value, dict):
        for key, child in value.items():
            finite_tree(child, path + "." + key)
    elif isinstance(value, list):
        for index, child in enumerate(value):
            finite_tree(child, f"{path}[{index}]")


def parse_json(text: str) -> Any:
    def unique(pairs: Any) -> dict[str, Any]:
        result = {}
        for key, value in pairs:
            ensure(key not in result, "Repeated JSON key " + key)
            result[key] = value
        return result
    result = json.loads(text, object_pairs_hook=unique)
    finite_tree(result)
    return result


def inspect_mesh(data: dict[str, Any]) -> dict[str, Any]:
    mesh = data["mesh"]
    radius = data["recipe"]["radius_m"]
    vertices, faces = mesh["vertices_unit"], mesh["faces"]
    levels = data["recipe"]["subdivisions"]
    ensure(len(faces) == 20 * 4**levels, "Unexpected icosahedral face count")
    ensure(len(vertices) == 10 * 4**levels + 2, "Unexpected icosahedral vertex count")
    ensure(len({tuple(sorted(face)) for face in faces}) == len(faces), "Duplicate spherical triangle")
    for vertex in vertices:
        ensure(len(vertex) == 3, "Vertex must have three coordinates")
        near(dot(vertex, vertex), 1, "Mesh vertex stays on the unit sphere", absolute=2e-12)
    incidences: dict[tuple[int, int], list[tuple[int, int, int]]] = {}
    areas, means = [], []
    for identifier, face in enumerate(faces):
        ensure(len(face) == 3 and len(set(face)) == 3, "Degenerate face indices")
        ensure(all(isinstance(v, int) and 0 <= v < len(vertices) for v in face), "Face references nonexistent vertex")
        a, b, c = (vertices[index] for index in face)
        determinant = dot(a, cross(b, c))
        ensure(determinant > 0, "Triangle is inward-facing or degenerate")
        solid_angle = 2 * math.atan2(determinant, 1 + dot(a, b) + dot(b, c) + dot(c, a))
        ensure(0 < solid_angle < 2 * math.pi, "Invalid spherical triangle area")
        area = solid_angle * radius**2
        areas.append(area)
        near(mesh["cell_area_m2"][identifier], area, "Independent spherical solid-angle area")
        vector_area = [0.0, 0.0, 0.0]
        for left, right in zip(face, face[1:] + face[:1]):
            incidences.setdefault(tuple(sorted((left, right))), []).append((identifier, left, right))
            edge_cross = cross(vertices[left], vertices[right])
            edge_angle = math.atan2(norm(edge_cross), dot(vertices[left], vertices[right]))
            pole = normalized(edge_cross)
            for component in range(3):
                vector_area[component] += 0.5 * edge_angle * pole[component]
        means.append([value / solid_angle for value in vector_area])
        centre = mesh["cell_centroid_unit"][identifier]
        near(dot(centre, centre), 1, "Cell centre is on the sphere", absolute=2e-12)
        for left, right in zip(face, face[1:] + face[:1]):
            ensure(dot(cross(vertices[left], vertices[right]), centre) >= -1e-12,
                   "Cell centre lies outside its face")
    edges = mesh["edges"]
    ensure(len(edges) == len(incidences) == 30 * 4**levels, "Missing or duplicate shared edge")
    ensure(len(vertices) - len(edges) + len(faces) == 2, "Mesh fails spherical Euler characteristic")
    ensure({edge["id"] for edge in edges} == set(range(len(edges))), "Edge IDs are not unique and complete")
    visited_edges = set()
    adjacency = [set() for _ in faces]
    for edge in edges:
        a, b = edge["vertices"]
        key = tuple(sorted((a, b)))
        ensure(key in incidences and key not in visited_edges, "Shared edge is missing or repeated")
        visited_edges.add(key)
        actual = incidences[key]
        ensure(len(actual) == 2, "Every edge needs exactly two incident cells")
        ensure((edge["left_cell"], a, b) in actual, "Edge direction disagrees with its left cell")
        ensure((edge["right_cell"], b, a) in actual, "Edge direction disagrees with its right cell")
        ensure(edge["left_cell"] != edge["right_cell"], "Edge has the same cell on both sides")
        adjacency[edge["left_cell"]].add(edge["right_cell"])
        adjacency[edge["right_cell"]].add(edge["left_cell"])
        angle = math.atan2(norm(cross(vertices[a], vertices[b])), dot(vertices[a], vertices[b]))
        near(edge["arc_length_m"], radius * angle, "Shared geodesic edge length")
    reached, pending = {0}, [0]
    while pending:
        for neighbor in adjacency[pending.pop()]:
            if neighbor not in reached:
                reached.add(neighbor)
                pending.append(neighbor)
    ensure(len(reached) == len(faces), "Sphere contains disconnected components")
    sphere_area = 4 * math.pi * radius**2
    near(math.fsum(areas), sphere_area, "Whole mesh covers four pi R squared", relative=2e-12)
    # A common Euler field must telescope for every closed cell. This arbitrary
    # vector is an independent geometric fixture, not a recipe-provided pole.
    omega = [0.31, -0.27, 0.19]
    worst_flux_residual = 0.0
    worst_quadrature_residual = 0.0
    # Eight-point Gaussian integration of v dot outward-conormal along the
    # actual great-circle arc independently checks the compact endpoint flux.
    gauss = ((-0.9602898564975363, 0.1012285362903763),
             (-0.7966664774136267, 0.2223810344533745),
             (-0.5255324099163290, 0.3137066458778873),
             (-0.1834346424956498, 0.3626837833783620),
             (0.1834346424956498, 0.3626837833783620),
             (0.5255324099163290, 0.3137066458778873),
             (0.7966664774136267, 0.2223810344533745),
             (0.9602898564975363, 0.1012285362903763))
    for edge in edges:
        a, b = (vertices[index] for index in edge["vertices"])
        pole = normalized(cross(a, b))
        tangent = cross(pole, a)
        angle = math.atan2(norm(cross(a, b)), dot(a, b))
        outward = [-value for value in pole]
        integrand = []
        for point, weight in gauss:
            parameter = angle*(point+1)/2
            location = [math.cos(parameter)*a[k]+math.sin(parameter)*tangent[k] for k in range(3)]
            integrand.append(weight*dot(cross(omega, location), outward))
        quadrature = radius**2*angle/2*math.fsum(integrand)
        exact = radius**2*dot(omega, [b[k]-a[k] for k in range(3)])
        residual = abs(exact-quadrature)/(radius**2*norm(omega)*angle)
        worst_quadrature_residual = max(worst_quadrature_residual, residual)
        ensure(residual < 2e-12, "Endpoint flux disagrees with independent surface-velocity quadrature")
    for face in faces:
        fluxes = [radius**2 * dot(omega, [vertices[b][k]-vertices[a][k] for k in range(3)])
                  for a, b in zip(face, face[1:] + face[:1])]
        residual = abs(math.fsum(fluxes)) / sphere_area
        worst_flux_residual = max(worst_flux_residual, residual)
        ensure(residual < 2e-15, "Common Euler field creates a spurious cell divergence")
    return {"cells": len(faces), "vertices": len(vertices), "shared_edges": len(edges),
            "sphere_area_m2": sphere_area, "area_residual_fraction": abs(math.fsum(areas)-sphere_area)/sphere_area,
            "max_common_euler_flux_residual_per_myr": worst_flux_residual,
            "max_edge_velocity_quadrature_error_fraction": worst_quadrature_residual,
            "areas": areas, "cell_mean_directions": means}


def edge_flux(data: Any, edge: Any, plate_id: int) -> float:
    vertices = data["mesh"]["vertices_unit"]
    a, b = (vertices[index] for index in edge["vertices"])
    omega = next(plate["omega_rad_per_myr"] for plate in data["plates"] if plate["id"] == plate_id)
    return data["recipe"]["radius_m"]**2 * dot(omega, [b[k]-a[k] for k in range(3)])


def inspect_boundaries(data: Any, snapshot: Any) -> None:
    edges = {edge["id"]: edge for edge in data["mesh"]["edges"]}
    plates = {plate["id"]: plate for plate in data["plates"]}
    cells = snapshot["cells"]
    expected = {identifier for identifier, edge in edges.items()
                if cells[edge["left_cell"]]["plate_id"] != cells[edge["right_cell"]]["plate_id"]}
    actual = [boundary["edge_id"] for boundary in snapshot["boundaries"]]
    ensure(set(actual) == expected and len(actual) == len(expected), "Diagnostic boundaries do not match shared dominant-owner edges")
    for boundary in snapshot["boundaries"]:
        edge = edges[boundary["edge_id"]]
        left, right = (cells[edge[key]]["plate_id"] for key in ("left_cell", "right_cell"))
        ensure(boundary["left_plate_id"] == left and boundary["right_plate_id"] == right,
               "Boundary plate labels disagree with adjacent cells")
        normal = (edge_flux(data, edge, right)-edge_flux(data, edge, left))/edge["arc_length_m"]
        a, b = (data["mesh"]["vertices_unit"][index] for index in edge["vertices"])
        difference = [plates[right]["omega_rad_per_myr"][k]-plates[left]["omega_rad_per_myr"][k] for k in range(3)]
        shear = data["recipe"]["radius_m"] * dot(difference, normalized(cross(a, b)))
        near(boundary["normal_rate_m_per_myr"], normal, "Independent edge-averaged opening/convergence rate", absolute=1e-7)
        near(boundary["shear_rate_m_per_myr"], shear, "Independent edge tangential rate", absolute=1e-7)
        epsilon = data["recipe"]["boundary_rate_tolerance_m_per_myr"]
        kind = "divergent" if normal > epsilon else "convergent" if normal < -epsilon else "transform" if abs(shear) > epsilon else "stationary"
        ensure(boundary["type"] == kind, "Boundary mechanism has incorrect motion sign")


def inspect_events(data: Any) -> dict[str, Any]:
    catalog = {packet["id"]: packet for packet in data["packets"]}
    edges = {edge["id"]: edge for edge in data["mesh"]["edges"]}
    duration = data["recipe"]["steps"]*data["recipe"]["dt_myr"]
    kinds: dict[str, int] = {}
    prior_extension: dict[tuple[int, int, float], float] = {}
    for event in data["events"]:
        kind = event["kind"]
        kinds[kind] = kinds.get(kind, 0) + 1
        ensure(kind in ("oceanic_creation", "oceanic_removal", "continental_extension",
                        "continental_compression", "continental_breakup", "unresolved_extension",
                        "unresolved_compression"), "Unexpected global mechanism event")
        ensure(0 <= event["cell_id"] < len(data["mesh"]["faces"]), "Event has invalid cell")
        ensure(0 <= event["start_time_myr"] <= event["end_time_myr"] <= duration+1e-10,
               "Event lies outside compiled history")
        area, volume, birth = event["area_delta_m2"], event["volume_delta_m3"], event["birth_moment_delta_m3_myr"]
        local_key = (event["cell_id"], event["plate_id"], event["end_time_myr"])
        if kind == "continental_extension":
            prior_extension[local_key] = area
        if kind == "continental_breakup":
            threshold = data["mesh"]["cell_area_m2"][event["cell_id"]]*data["recipe"]["roundoff_relative_tolerance"]
            ensure(prior_extension.get(local_key, 0) > threshold,
                   "Subresolution extension was labeled a geological thinning-limit encounter")
        if kind.startswith("unresolved_"):
            ensure(event["support"] is None and not event["boundary_edges"], "Unresolved correction falsely claims supported geology")
            near(volume, 0, "Unresolved deformation conserves volume")
            near(birth, 0, "Unresolved deformation conserves formation history")
            ensure((area > 0) == (kind == "unresolved_extension") and area != 0,
                   "Unresolved correction sign is inconsistent")
            continue
        support = event["support"]
        ensure(support is not None, "Supported mechanism omitted its boundary evidence")
        edge = edges[support["edge_id"]]
        ensure(event["boundary_edges"] == [edge["id"]], "Event edge list disagrees with support")
        ensure(event["cell_id"] in (edge["left_cell"], edge["right_cell"]), "Event is detached from its supporting edge")
        a, b = support["plate_a"], support["plate_b"]
        ensure(a != b and event["plate_id"] in (a, b), "Event does not involve its stated plate pair")
        ensure(event["other_plate_id"] == (b if event["plate_id"] == a else a), "Event counterpart plate is wrong")
        contrast = support["fraction_contrast"]
        ensure(0 < abs(contrast) <= 1+1e-10, "Unsupported or invalid composition contrast")
        relative = edge_flux(data, edge, b)-edge_flux(data, edge, a)
        oriented = math.copysign(1, contrast)*relative
        near(support["relative_flux_m2_per_myr"], relative, "Support uses exact own-plate relative flux")
        near(support["oriented_relative_flux_m2_per_myr"], oriented, "Support respects composition-gradient direction")
        opening = kind in ("oceanic_creation", "continental_extension", "continental_breakup")
        ensure((oriented > 0) == opening and oriented != 0, "Source/sink is attached to the wrong signed mechanism")
        if kind == "oceanic_creation":
            ensure(area > 0 and volume > 0, "Created material has wrong flux sign")
            near(volume, area*data["recipe"]["oceanic_thickness_m"], "New ocean thickness matches declared source")
            packet = catalog[event["packet_id"]]
            ensure(packet["material"] == "oceanic" and packet["birth_plate_id"] == event["plate_id"], "Source has wrong material provenance")
            ensure(event["start_time_myr"]-1e-10 <= birth/volume <= event["end_time_myr"]+1e-10,
                   "Created material formation time is outside its event interval")
            near(birth/volume, (event["start_time_myr"]+event["end_time_myr"])/2,
                 "Uniform source interval has the correct independent mean formation time")
        elif kind == "oceanic_removal":
            ensure(area < 0 and volume < 0, "Removed material has wrong flux sign")
            ensure(data["recipe"]["pair_polarity"][a][b] == event["plate_id"], "Oceanic recycling violates authored subduction polarity")
        else:
            near(volume, 0, "Continental deformation cannot create volume")
            near(birth, 0, "Continental deformation cannot change formation history")
            if kind == "continental_breakup":
                near(area, 0, "Breakup marker cannot itself add crust")
            else:
                ensure((area > 0) == (kind == "continental_extension") and area != 0, "Continental deformation sign is wrong")
    return kinds


def inspect_allocations(data: Any, geometry: Any) -> dict[str, Any]:
    packets = {packet["id"]: packet for packet in data["packets"]}
    final = data["snapshots"][-1]
    cells = final["cells"]
    rows = data["final_allocations"]
    ensure([row["cell_id"] for row in rows] == list(range(len(cells))), "Final allocations omit or repeat cells")
    global_totals = {identifier: [0.0, 0.0, 0.0] for identifier in packets}
    weighted_centres = {identifier: [0.0, 0.0, 0.0] for identifier in packets}
    max_coverage_error = 0.0
    for row in rows:
        identifier = row["cell_id"]
        area = geometry["areas"][identifier]
        entries = row["contents"]
        ensure(entries and len({entry[0] for entry in entries}) == len(entries), "Allocation is empty or repeats a material identity")
        plate_area: dict[int, float] = {}
        continental = tracer = 0.0
        for entry in entries:
            ensure(len(entry) == 4, "Allocation tuple does not match declared area/volume/birth moment schema")
            packet_id, occupied, volume, birth = entry
            ensure(packet_id in packets and occupied > 0 and volume > 0, "Invalid or nonpositive material allocation")
            packet = packets[packet_id]
            ensure(packet["birth_start_myr"]-1e-8 <= birth/volume <= packet["birth_end_myr"]+1e-8,
                   "Local material formation time escaped immutable birth interval")
            ensure(volume/occupied <= data["recipe"]["max_thickness_m"]*(1+1e-10), "Local thickness exceeds declared bound")
            if packet["material"] == "continental" and final["ledger"]["unresolved_area_abs_m2"] == 0:
                ensure(volume/occupied >= data["recipe"]["continental_thickness_m"]/data["recipe"]["breakup_stretch"]*(1-1e-10),
                       "Supported continental extension crossed its prescribed thinning limit")
            for component, value in enumerate((occupied, volume, birth)):
                global_totals[packet_id][component] += value
            for component in range(3):
                weighted_centres[packet_id][component] += occupied*data["mesh"]["cell_centroid_unit"][identifier][component]
            plate_area[packet["birth_plate_id"]] = plate_area.get(packet["birth_plate_id"], 0)+occupied
            continental += occupied if packet["material"] == "continental" else 0
            tracer += occupied*packet["tracer_value"]
        occupied = math.fsum(entry[1] for entry in entries)
        volume = math.fsum(entry[2] for entry in entries)
        birth = math.fsum(entry[3] for entry in entries)
        near(occupied, area, "Final cell contains exactly one surface area")
        max_coverage_error = max(max_coverage_error, abs(occupied-area)/area)
        summary = cells[identifier]
        near(summary["volume_m3"], volume, "Displayed cell volume matches actual allocations")
        near(summary["thickness_m"], volume/area, "Displayed thickness is V over spherical area")
        near(summary["mean_age_myr"], final["time_myr"]-birth/volume, "Displayed age follows local formation moments")
        near(summary["continental_fraction"], continental/area, "Displayed material fraction matches allocations")
        near(summary["tracer_fraction"], tracer/area, "Passive tracer uses actual material fractions")
        near(summary["mixed_fraction"], 1-max(plate_area.values())/area, "Mixed fraction preserves minority plate provenance")
        ensure(plate_area.get(summary["plate_id"], 0) >= max(plate_area.values())-area*1e-11,
               "Dominant plate does not match transported provenance")
        allocation_by_id = {entry[0]: entry[1] for entry in entries}
        ensure(allocation_by_id.get(summary["dominant_packet_id"], 0) >= max(allocation_by_id.values())-area*1e-11,
               "Dominant material identity is incorrect")
    totals = {row["packet_id"]: row for row in final["packet_totals"]}
    for identifier, values in global_totals.items():
        recorded = totals[identifier]
        for key, value in zip(("area_m2", "volume_m3", "birth_moment_m3_myr"), values):
            near(recorded[key], value, "Global provenance total reconciles with cell allocations")
        direction = weighted_centres[identifier]
        direction = normalized(direction) if norm(direction) > 0 else [0, 0, 0]
        for actual, expected in zip(recorded["centroid_unit"], direction):
            near(actual, expected, "Material centroid matches its distributed allocations", absolute=2e-11)
    return {"allocation_cells_checked": len(rows), "allocation_rows_checked": sum(len(row["contents"]) for row in rows),
            "max_cell_coverage_error_fraction": max_coverage_error}


def inspect_history(data: Any, *, recipe: str, seed: str, subdivisions: int,
                    steps: int, dt_myr: float) -> dict[str, Any]:
    finite_tree(data)
    ensure(data["schema_version"] == "planet.global.v1" and data["model_version"] == "spherical-fv.v1", "Global schema/model mismatch")
    r = data["recipe"]
    for field, expected in {"name": recipe, "seed": seed, "subdivisions": subdivisions,
                            "steps": steps, "dt_myr": dt_myr}.items():
        ensure(r[field] == expected, "Result recipe differs from requested "+field)
    ensure(data["recipe_id"].startswith("fnv1a64-") and len(data["recipe_id"]) == 24, "Missing recipe identity")
    near(r["seconds_per_myr"], SECONDS_PER_MYR, "Julian time conversion")
    ensure(bool(data.get("scope")), "Missing explicit global model scope")
    geometry = inspect_mesh(data)
    ensure(len(data["plates"]) == 4 and {plate["id"] for plate in data["plates"]} == {0,1,2,3}, "Wrong authored plate catalog")
    for plate in data["plates"]:
        declared = r["plates"][plate["id"]]
        ensure(plate["omega_rad_per_myr"] == declared["omega_rad_per_myr"], "Motion differs between recipe and plate catalog")
    snapshots = data["snapshots"]
    ensure(len(snapshots) == steps+1, "Wrong global history length")
    packets = {packet["id"]: packet for packet in data["packets"]}
    ensure(len(packets) == len(data["packets"]), "Duplicate immutable packet ID")
    initial_ids = {cell["dominant_packet_id"] for cell in snapshots[0]["cells"]}
    ensure(len(initial_ids) == geometry["cells"], "Initial crust identity is not one packet per cell")
    for identifier, packet in packets.items():
        ensure(packet["birth_plate_id"] in range(4), "Packet has nonexistent birth plate")
        ensure(packet["material"] in ("oceanic", "continental"), "Unknown material kind")
        near(packet["density_kg_m3"], r[packet["material"]+"_density_kg_m3"], "Immutable material density")
        near(packet["reference_volume_m3"], packet["reference_area_m2"]*r[packet["material"]+"_thickness_m"], "Initial/source reference volume")
        ensure(packet["birth_start_myr"] <= packet["birth_time_myr"] <= packet["birth_end_myr"], "Invalid mean birth time")
        if identifier not in initial_ids:
            ensure(packet["material"] == "oceanic" and packet["birth_start_myr"] >= 0, "New material has incorrect provenance")
            near(packet["tracer_value"], r["source_tracer_value"], "Source diagnostic tracer")
            source = [event for event in data["events"] if event["kind"] == "oceanic_creation" and event["packet_id"] == identifier]
            ensure(source, "New material identity has no creation event")
            near(packet["reference_area_m2"], math.fsum(event["area_delta_m2"] for event in source), "Cohort source-area provenance")
            near(packet["reference_volume_m3"], math.fsum(event["volume_delta_m3"] for event in source), "Cohort source-volume provenance")
            near(packet["birth_time_myr"]*packet["reference_volume_m3"],
                 math.fsum(event["birth_moment_delta_m3_myr"] for event in source), "Cohort mean preserves actual source weighting")
    for cell in snapshots[0]["cells"]:
        identifier = cell["id"]
        packet = packets[cell["dominant_packet_id"]]
        plate = r["plates"][packet["birth_plate_id"]]
        ensure(packet["material"] == plate["initial_material"], "Initial material disagrees with authored plate")
        near(packet["birth_time_myr"], -plate["initial_age_myr"], "Initial formation age follows recipe")
        near(packet["birth_start_myr"], packet["birth_end_myr"], "Initial material birth is an instantaneous prescribed age")
        near(packet["reference_area_m2"], geometry["areas"][identifier], "Initial material area follows its cell")
        expected_tracer = r["tracer_offset"]+r["tracer_amplitude"]*dot(r["tracer_axis_unit"], geometry["cell_mean_directions"][identifier])
        near(packet["tracer_value"], expected_tracer, "Independent exact spherical cell-average tracer")
    initial_volume = math.fsum(packets[k]["reference_volume_m3"] for k in initial_ids)
    initial_birth = math.fsum(packets[k]["reference_volume_m3"]*packets[k]["birth_time_myr"] for k in initial_ids)
    area_scale = geometry["sphere_area_m2"]
    max_volume_residual = max_birth_residual = max_transport_residual = 0.0
    total_substeps = 0
    for index, snapshot in enumerate(snapshots):
        ensure(snapshot["index"] == index, "History indices are not ordered")
        near(snapshot["time_myr"], index*dt_myr, "Recorded geological epoch")
        near(snapshot["elapsed_seconds"], index*dt_myr*SECONDS_PER_MYR, "Physical simulated clock")
        ensure([cell["id"] for cell in snapshot["cells"]] == list(range(geometry["cells"])), "Snapshot cell list is incomplete")
        inspect_boundaries(data, snapshot)
        totals = snapshot["packet_totals"]
        ensure(len({packet["packet_id"] for packet in totals}) == len(totals), "Snapshot repeats a packet total")
        area = math.fsum(packet["area_m2"] for packet in totals)
        volume = math.fsum(packet["volume_m3"] for packet in totals)
        birth = math.fsum(packet["birth_moment_m3_myr"] for packet in totals)
        for total in totals:
            packet = packets[total["packet_id"]]
            ensure(total["area_m2"] >= 0 and total["volume_m3"] >= 0, "Negative global material inventory")
            ensure(total["volume_m3"] <= packet["reference_volume_m3"]*(1+2e-11), "Material volume appeared without source provenance")
            if total["volume_m3"] > 0:
                ensure(packet["birth_start_myr"]-1e-8 <= total["birth_moment_m3_myr"]/total["volume_m3"] <= packet["birth_end_myr"]+1e-8,
                       "Global packet formation history escaped its birth interval")
        ledger = snapshot["ledger"]
        near(ledger["initial_area_m2"], area_scale, "Initial globe area")
        near(ledger["initial_volume_m3"], initial_volume, "Initial global material volume")
        near(ledger["initial_birth_moment_m3_myr"], initial_birth, "Initial global formation moment")
        near(area, area_scale, "Every epoch covers exactly one sphere")
        near(ledger["present_area_m2"], area, "Global area ledger matches packet totals")
        near(ledger["present_volume_m3"], volume, "Global volume ledger matches packet totals")
        near(ledger["present_birth_moment_m3_myr"], birth, "Global birth ledger matches packet totals")
        near(area, area_scale+ledger["created_area_m2"]-ledger["removed_area_m2"]+
             ledger["deformation_area_delta_m2"]+ledger["unresolved_area_delta_m2"]+ledger["roundoff_area_delta_m2"], "Separate area operations close")
        volume_expected = initial_volume+ledger["created_volume_m3"]-ledger["removed_volume_m3"]
        birth_expected = initial_birth+ledger["created_birth_moment_m3_myr"]-ledger["removed_birth_moment_m3_myr"]
        near(volume, volume_expected, "Sources and sinks explain global material volume")
        near(birth, birth_expected, "Sources and sinks explain formation-time moment")
        near(ledger["area_residual_m2"], 0, "Reported area residual", absolute=area_scale*2e-11)
        near(ledger["volume_residual_m3"], 0, "Reported volume residual", absolute=initial_volume*2e-11)
        near(ledger["birth_moment_residual_m3_myr"], 0, "Reported birth residual", absolute=abs(initial_birth)*2e-11)
        ensure(ledger["unresolved_area_abs_m2"]+area_scale*1e-14 >= abs(ledger["unresolved_area_delta_m2"]), "Signed cancellation conceals unresolved area")
        max_volume_residual = max(max_volume_residual, abs(volume-volume_expected)/initial_volume)
        max_birth_residual = max(max_birth_residual, abs(birth-birth_expected)/abs(initial_birth))
        diagnostics = snapshot["diagnostics"]
        ensure(0 <= diagnostics["max_cfl"] <= r["cfl_limit"]+1e-12, "Outgoing donor CFL exceeds positivity bound")
        total_substeps += diagnostics["substeps"]
        ensure(total_substeps <= r["max_substeps"], "Internal work budget exceeded")
        mixed = math.fsum(cell["mixed_fraction"]*geometry["areas"][cell["id"]] for cell in snapshot["cells"])/area_scale
        near(diagnostics["mixed_area_fraction"], mixed, "Mixture diagnostic matches cell fractions")
        ensure(diagnostics["mixed_cell_count"] == sum(cell["mixed_fraction"] > 1e-12 for cell in snapshot["cells"]), "Mixed-cell count is inconsistent")
        if index > 0:
            for noun, unit, scale in (("area", "m2", area_scale), ("volume", "m3", initial_volume), ("birth_moment", "m3_myr", abs(initial_birth))):
                before = diagnostics[f"transport_{noun}_before_{unit}"]
                after = diagnostics[f"transport_{noun}_after_{unit}"]
                near(before, after, "Before/after conservative transport "+noun, absolute=scale*2e-11)
                ensure(diagnostics[f"max_transport_{noun}_residual_{unit}"] <= scale*2e-11, "Transport loss concealed by occupancy repair")
                max_transport_residual = max(max_transport_residual, diagnostics[f"max_transport_{noun}_residual_{unit}"]/scale)
        through = [event for event in data["events"] if event["end_time_myr"] <= snapshot["time_myr"]+1e-10]
        created = [event for event in through if event["kind"] == "oceanic_creation"]
        removed = [event for event in through if event["kind"] == "oceanic_removal"]
        for noun, unit in (("area", "m2"), ("volume", "m3"), ("birth_moment", "m3_myr")):
            scale = area_scale if noun == "area" else initial_volume if noun == "volume" else abs(initial_birth)
            near(ledger[f"created_{noun}_{unit}"], math.fsum(event[f"{noun}_delta_{unit}"] for event in created), "Creation events reconcile with ledger", absolute=scale*2e-11)
            near(ledger[f"removed_{noun}_{unit}"], -math.fsum(event[f"{noun}_delta_{unit}"] for event in removed), "Removal events reconcile with ledger", absolute=scale*2e-11)
        supported = [event for event in through if event["kind"] in ("continental_extension", "continental_compression")]
        unresolved = [event for event in through if event["kind"].startswith("unresolved_")]
        near(ledger["deformation_area_delta_m2"], math.fsum(event["area_delta_m2"] for event in supported), "Supported deformation ledger", absolute=area_scale*2e-11)
        near(ledger["unresolved_area_delta_m2"], math.fsum(event["area_delta_m2"] for event in unresolved), "Unresolved signed ledger", absolute=area_scale*2e-11)
        near(ledger["unresolved_area_abs_m2"], math.fsum(abs(event["area_delta_m2"]) for event in unresolved), "Unresolved absolute ledger", absolute=area_scale*2e-11)
    if recipe in ("static", "rigid"):
        ensure(not data["events"], "Zero/common Euler motion invented geological events")
        for snapshot in snapshots:
            near(snapshot["ledger"]["created_volume_m3"], 0, "Common field creates no crust")
            near(snapshot["ledger"]["removed_volume_m3"], 0, "Common field recycles no crust")
    kinds = inspect_events(data)
    allocation_metrics = inspect_allocations(data, geometry)
    final = snapshots[-1]
    return {"seed": seed, "recipe_id": data["recipe_id"],
            "mesh": {key: value for key, value in geometry.items() if key not in ("areas", "cell_mean_directions")},
            "snapshots_checked": len(snapshots), "packet_identities": len(packets), "event_kinds": kinds,
            "max_volume_residual_fraction": max_volume_residual,
            "max_birth_moment_residual_fraction": max_birth_residual,
            "max_transport_residual_fraction": max_transport_residual,
            "unresolved_area_abs_sphere_fraction": final["ledger"]["unresolved_area_abs_m2"]/area_scale,
            "unresolved_area_signed_sphere_fraction": final["ledger"]["unresolved_area_delta_m2"]/area_scale,
            "roundoff_area_abs_sphere_fraction": final["ledger"]["roundoff_area_abs_m2"]/area_scale,
            "mixed_area_fraction": final["diagnostics"]["mixed_area_fraction"],
            "substeps_total": total_substeps, **allocation_metrics}


def tracer_error(data: Any) -> dict[str, Any]:
    geometry = inspect_mesh(data)
    r = data["recipe"]
    omega = data["plates"][0]["omega_rad_per_myr"]
    ensure(all(plate["omega_rad_per_myr"] == omega for plate in data["plates"]), "Analytic tracer requires one common Euler field")
    final = data["snapshots"][-1]
    axis = rotate(r["tracer_axis_unit"], omega, final["time_myr"])
    exact = [r["tracer_offset"]+r["tracer_amplitude"]*dot(axis, mean) for mean in geometry["cell_mean_directions"]]
    actual = [cell["tracer_fraction"] for cell in final["cells"]]
    initial = [cell["tracer_fraction"] for cell in data["snapshots"][0]["cells"]]
    ensure(min(actual) >= min(initial)-1e-11 and max(actual) <= max(initial)+1e-11,
           "Donor-cell tracer violates its maximum principle")
    weighted = lambda values: math.fsum(area*value for area, value in zip(geometry["areas"], values))/geometry["sphere_area_m2"]
    near(weighted(actual), r["tracer_offset"], "Global passive tracer integral")
    near(weighted(initial), r["tracer_offset"], "Initial exact spherical tracer integral")
    errors = [abs(observed-expected) for observed, expected in zip(actual, exact)]
    return {"seed": r["seed"], "recipe_id": data["recipe_id"],
            "cells": len(actual), "time_myr": final["time_myr"],
            "rotation_radians": norm(omega)*final["time_myr"],
            "rotation_degrees": math.degrees(norm(omega)*final["time_myr"]),
            "area_weighted_l1": weighted(errors), "linfinity": max(errors),
            "mean_tracer": weighted(actual), "minimum": min(actual), "maximum": max(actual),
            "max_cfl": max(snapshot["diagnostics"]["max_cfl"] for snapshot in data["snapshots"])}


def first_inventory(data: Any) -> list[dict[int, list[float]]]:
    catalog = {packet["id"]: packet for packet in data["packets"]}
    result = []
    for cell in data["snapshots"][0]["cells"]:
        identifier = cell["dominant_packet_id"]
        packet = catalog[identifier]
        result.append({identifier: [packet["reference_area_m2"], packet["reference_volume_m3"],
                                    packet["reference_volume_m3"]*packet["birth_time_myr"]]})
    return result


def final_inventory(data: Any) -> list[dict[int, list[float]]]:
    return [{entry[0]: list(entry[1:]) for entry in row["contents"]} for row in data["final_allocations"]]


def one_substep_transport(previous: Any | None, following: Any) -> dict[str, Any]:
    """Independent face-integral calculation before reported physical operations.

    Checks all three extensive quantities per cell, and recomputes interface
    support from actual pretransport fractions, including minority packets.
    """
    dt = following["recipe"]["dt_myr"]
    final = following["snapshots"][-1]
    ensure(final["diagnostics"]["substeps"] == 1, "Tiny-step oracle needs exactly one internal substep")
    beginning = final["time_myr"]-dt
    before = first_inventory(following) if previous is None else final_inventory(previous)
    after = final_inventory(following)
    catalog = {packet["id"]: packet for packet in following["packets"]}
    areas = following["mesh"]["cell_area_m2"]
    predicted = [[math.fsum(entry[k] for entry in cell.values()) for k in range(3)] for cell in before]
    predicted_packets = copy.deepcopy(before)
    fractions = [[0.0]*4 for _ in before]
    for index, cell in enumerate(before):
        for packet, values in cell.items():
            fractions[index][catalog[packet]["birth_plate_id"]] += values[0]/areas[index]
    outgoing = [[0.0]*4 for _ in before]
    for edge in following["mesh"]["edges"]:
        for plate in range(4):
            q = edge_flux(following, edge, plate)
            donor = edge["left_cell"] if q >= 0 else edge["right_cell"]
            receiver = edge["right_cell"] if q >= 0 else edge["left_cell"]
            factor = abs(q)*dt/areas[donor]
            outgoing[donor][plate] += factor
            for packet, values in before[donor].items():
                if catalog[packet]["birth_plate_id"] != plate:
                    continue
                for component in range(3):
                    transfer = factor*values[component]
                    predicted[donor][component] -= transfer
                    predicted[receiver][component] += transfer
                    predicted_packets[donor][packet][component] -= transfer
                    predicted_packets[receiver].setdefault(packet, [0.0, 0.0, 0.0])[component] += transfer
    actual_cfl = max(max(cell) for cell in outgoing)
    near(final["diagnostics"]["max_cfl"], actual_cfl, "Independently calculated outgoing donor CFL")
    edge_map = {edge["id"]: edge for edge in following["mesh"]["edges"]}
    audited_events = 0
    for event in following["events"]:
        if event["end_time_myr"] <= beginning+1e-13:
            continue
        audited_events += 1
        for component, field in enumerate(("area_delta_m2", "volume_delta_m3", "birth_moment_delta_m3_myr")):
            predicted[event["cell_id"]][component] += event[field]
        inventory = predicted_packets[event["cell_id"]]
        if event["kind"] == "oceanic_creation":
            source = inventory.setdefault(event["packet_id"], [0.0, 0.0, 0.0])
            for component, field in enumerate(("area_delta_m2", "volume_delta_m3", "birth_moment_delta_m3_myr")):
                source[component] += event[field]
        elif event["kind"] == "oceanic_removal":
            losing = [packet for packet in inventory if catalog[packet]["birth_plate_id"] == event["plate_id"]
                      and catalog[packet]["material"] == "oceanic"]
            available = math.fsum(inventory[packet][0] for packet in losing)
            ensure(available > 0, "Recycling has no actual losing-plate ocean inventory")
            removed_fraction = -event["area_delta_m2"]/available
            ensure(0 < removed_fraction <= 1+1e-11, "Recycling removes more than available oceanic material")
            for component, field in ((1, "volume_delta_m3"), (2, "birth_moment_delta_m3_myr")):
                independently_removed = -removed_fraction*math.fsum(inventory[packet][component] for packet in losing)
                near(event[field], independently_removed, "Recycling removes the actual losing cohorts' "+field,
                     absolute=max(abs(independently_removed), 1)*3e-11)
            for packet in losing:
                inventory[packet] = [value*(1-min(1.0, removed_fraction)) for value in inventory[packet]]
        if event["support"]:
            support = event["support"]
            edge = edge_map[support["edge_id"]]
            left, right = fractions[edge["left_cell"]], fractions[edge["right_cell"]]
            a, b = support["plate_a"], support["plate_b"]
            expected_contrast = left[a]*right[b]-left[b]*right[a]
            near(support["fraction_contrast"], expected_contrast, "Eligibility uses actual pretransport minority fractions", absolute=1e-15)
    max_volume_error = 0.0
    packet_comparisons = 0
    for index, cell in enumerate(after):
        actual = [math.fsum(entry[k] for entry in cell.values()) for k in range(3)]
        scales = [areas[index], max(abs(actual[1]), 1), max(abs(actual[2]), 1)]
        for component, label in enumerate(("area", "volume", "formation moment")):
            near(actual[component], predicted[index][component], "Own-plate transfer and events explain cell "+label,
                 absolute=scales[component]*3e-11)
        max_volume_error = max(max_volume_error, abs(actual[1]-predicted[index][1])/scales[1])
        # All supported and unresolved column deformation preserves each
        # packet's V and B. Thus these can be checked individually without
        # duplicating the solver's extension/compression capacity algorithm.
        for packet in set(cell) | set(predicted_packets[index]):
            actual_packet = cell.get(packet, [0, 0, 0])
            expected_packet = predicted_packets[index].get(packet, [0, 0, 0])
            for component, label in ((1, "volume"), (2, "formation moment")):
                reference = catalog[packet]["reference_volume_m3"]
                if component == 2:
                    reference *= max(abs(catalog[packet]["birth_start_myr"]), abs(catalog[packet]["birth_end_myr"]), 1)
                near(actual_packet[component], expected_packet[component],
                     f"Own-plate transport preserves individual packet {packet} {label}",
                     absolute=max(max(abs(expected_packet[component]), 1)*3e-10, reference*5e-15))
            packet_comparisons += 1
    return {"cells_checked": len(before), "events_checked": audited_events, "max_cfl": actual_cfl,
            "max_cell_volume_error_fraction": max_volume_error,
            "individual_packet_volume_and_birth_checks": packet_comparisons,
            "minority_material_present_at_start": any(sum(value > 1e-12 for value in row) > 1 for row in fractions)}


class Runner:
    def __init__(self, compiler: Path, directory: Path) -> None:
        self.compiler = compiler.resolve()
        self.directory = directory.resolve()
        self.directory.mkdir(parents=True, exist_ok=True)
        self.checks: list[dict[str, Any]] = []
        self.cases: dict[str, Any] = {}
        self.planted: list[dict[str, Any]] = []
        self.measurements: dict[str, Any] = {}

    def record(self, identifier: str, label: str, action: Any) -> Any:
        began = time.monotonic()
        try:
            evidence = action()
            passed = True
        except Exception as error:
            evidence, passed = str(error), False
        self.checks.append({"id": identifier, "label": label, "passed": passed,
                            "evidence": evidence, "duration_seconds": time.monotonic()-began})
        return evidence if passed else None

    def invoke(self, args: list[str], *, valid: bool = True) -> Any:
        completed = subprocess.run([str(self.compiler), *args], capture_output=True,
                                   text=True, timeout=45, check=False)
        if not valid:
            ensure(completed.returncode == 2, f"Invalid request exit {completed.returncode}; expected 2")
            ensure(bool(completed.stderr.strip()) and not completed.stdout.strip(), "Invalid request needs diagnostic and no partial result")
            return {"arguments": args, "exit_code": 2, "diagnostic": completed.stderr.strip()[:1000]}
        ensure(completed.returncode == 0, f"Global compiler exit {completed.returncode}: {completed.stderr[:2000]}")
        ensure(not completed.stderr.strip(), "Successful compilation emitted unexpected diagnostics")
        ensure(len(completed.stdout.encode()) <= 16 * 1024 * 1024, "Global result exceeds 16 MiB")
        data = parse_json(completed.stdout)
        return {"data": data, "stdout_sha256": hashlib.sha256(completed.stdout.encode()).hexdigest(),
                "output_bytes": len(completed.stdout.encode())}

    def compile(self, recipe: str = "mixed", *, seed: str = "oracle-global-1847",
                subdivisions: int = 1, steps: int = 20, dt_myr: float = 1.0) -> Any:
        return self.invoke(["compile-global", "--recipe", recipe, "--seed", seed,
                            "--subdivisions", str(subdivisions), "--steps", str(steps),
                            "--dt-myr", str(dt_myr)])

    def save(self, name: str, value: Any) -> str:
        path = self.directory / name
        path.write_text(json.dumps(value, indent=2, allow_nan=False)+"\n", encoding="utf-8")
        return hashlib.sha256(path.read_bytes()).hexdigest()

    def invalid_requests(self) -> None:
        base = ["compile-global"]
        requests = [
            ("unknown_recipe", ["--recipe", "invented"]),
            ("empty_seed", ["--seed", ""]),
            ("long_seed", ["--seed", "x"*257]),
            ("non_ascii_seed", ["--seed", "t\u00e9st"]),
            ("control_seed", ["--seed", "a\nb"]),
            ("negative_subdivisions", ["--subdivisions", "-1"]),
            ("excessive_subdivisions", ["--subdivisions", "3"]),
            ("fractional_subdivisions", ["--subdivisions", "1.5"]),
            ("zero_steps", ["--steps", "0"]),
            ("negative_steps", ["--steps", "-1"]),
            ("excessive_steps", ["--steps", "33"]),
            ("integer_overflow", ["--steps", "999999999999999999999"]),
            ("zero_dt", ["--dt-myr", "0"]),
            ("below_minimum_dt", ["--dt-myr", "0.000999"]),
            ("above_maximum_dt", ["--dt-myr", "1.001"]),
            ("negative_dt", ["--dt-myr", "-1"]),
            ("nan_dt", ["--dt-myr", "nan"]),
            ("infinite_dt", ["--dt-myr", "inf"]),
            ("overflow_dt", ["--dt-myr", "1e999"]),
            ("state_budget", ["--subdivisions", "2", "--steps", "21"]),
            ("unknown_option", ["--invented", "1"]),
            ("duplicate_option", ["--steps", "4", "--steps", "8"]),
            ("missing_value", ["--steps"]),
        ]
        for identifier, args in requests:
            self.record("invalid_"+identifier, "Reject invalid request: "+identifier.replace("_", " "),
                        lambda a=base+args: self.invoke(a, valid=False))

    def report(self) -> Any:
        passed = sum(check["passed"] for check in self.checks)
        candidates = [parent for parent in self.compiler.parents if (parent/"core/src/global.cpp").is_file()]
        sources = {}
        if candidates:
            root = candidates[0]
            for name in ("core/include/planet/global.hpp", "core/src/global.cpp", "core/tools/main.cpp", "docs/GLOBAL-MODEL.md"):
                path = root/name
                if path.is_file():
                    sources[name] = hashlib.sha256(path.read_bytes()).hexdigest()
        return {"schema_version": 1, "report_kind": "independent global finite-volume verification",
                "created_at_utc": datetime.now(timezone.utc).isoformat(),
                "compiler_path": str(self.compiler),
                "compiler_sha256": hashlib.sha256(self.compiler.read_bytes()).hexdigest(),
                "oracle_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                "source_sha256": sources, "passed": passed == len(self.checks),
                "summary": {"passed": passed, "failed": len(self.checks)-passed, "total": len(self.checks)},
                "checks": self.checks, "measurements": self.measurements, "planted_defects": self.planted,
                "case_files": {name: name+".json" for name in self.cases},
                "limits": ["Numerical closure does not validate geological mechanisms.",
                           "First-order transport diffuses material interfaces; measured shape error is reported.",
                           "Unresolved deformation is a declared occupancy repair, not validated geology.",
                           "Dominant plate boundaries are a diagnostic view of mixed cells.",
                           "CLI presets exercised here have zero unresolved repair; custom public-API fallback coverage belongs to the separate portable C++ test suite.",
                           "Source attribution uses signed pair eligibility, not an independently derived per-boundary source-volume budget.",
                           "Fixed authored recycling polarity can leave new oceanic cohorts on initially continental birth tags ineligible for recycling.",
                           "Continental breakup counts local thinning-limit encounters; the authored four-plate catalog does not split.",
                           "Planted defects are deliberately modified captured outputs."]}


def exercise(runner: Runner) -> None:
    seed = "oracle-global-1847"
    default = {"seed": seed, "subdivisions": 1, "steps": 20, "dt_myr": 1.0}
    for name in ("mixed", "static", "rigid"):
        def baseline(recipe: str = name) -> Any:
            captured = runner.compile(recipe, **default)
            metrics = inspect_history(captured["data"], recipe=recipe, **default)
            runner.cases[recipe] = captured
            runner.save(recipe+".json", captured["data"])
            if recipe == "rigid":
                runner.measurements["primary_rigid_transport_error"] = tracer_error(captured["data"])
            if recipe == "mixed":
                runner.measurements["primary_mixed_fixture"] = metrics
            return {**metrics, "output_bytes": captured["output_bytes"]}
        runner.record(name+"_history", name.title()+": independent sphere, material, age and event audit", baseline)
    if "mixed" in runner.cases:
        mixed = runner.cases["mixed"]["data"]
        def repeated() -> Any:
            again = runner.compile("mixed", **default)
            ensure(again["stdout_sha256"] == runner.cases["mixed"]["stdout_sha256"], "Repeated complete recipe changed serialized output")
            return {"stdout_sha256": again["stdout_sha256"], "comparison": "byte-identical real CLI output"}
        runner.record("repeat", "The same complete recipe reproduces identical output", repeated)
        def different_seed() -> Any:
            other = 'different "quoted" \\ seed'
            result = runner.compile("mixed", seed=other, subdivisions=1, steps=20, dt_myr=1)["data"]
            inspect_history(result, recipe="mixed", seed=other, subdivisions=1, steps=20, dt_myr=1)
            ensure(result["recipe_id"] != mixed["recipe_id"], "Changed recipe retained identity")
            return {"original_recipe_id": mixed["recipe_id"], "changed_recipe_id": result["recipe_id"],
                    "note": "Different orientation can change coarse-grid initialization; physical totals are not required to match."}
        runner.record("changed_seed", "Changed and JSON-escaped seed receives a distinct recipe identity", different_seed)
        for prefix in range(1, default["steps"]):
            def check_prefix(count: int = prefix) -> Any:
                result = runner.compile("mixed", seed=seed, subdivisions=1, steps=count, dt_myr=1)["data"]
                metrics = inspect_history(result, recipe="mixed", seed=seed, subdivisions=1, steps=count, dt_myr=1)
                ensure(result["snapshots"][-1] == mixed["snapshots"][count],
                       "Changing requested duration changed an existing history prefix")
                if count in (1, 10):
                    runner.save(f"mixed-prefix-{count}.json", result)
                return {"epoch": count, "allocation_rows_checked": metrics["allocation_rows_checked"],
                        "max_cell_coverage_error_fraction": metrics["max_cell_coverage_error_fraction"]}
            runner.record(f"prefix_{prefix}", f"Epoch {prefix}: actual prefix allocations reconcile with recorded history", check_prefix)
        def mechanisms() -> Any:
            counts = inspect_events(mixed)
            for kind in ("oceanic_creation", "oceanic_removal", "continental_extension", "continental_compression", "continental_breakup"):
                ensure(counts.get(kind, 0) > 0, "Mixed fixture never exercised "+kind)
            changes = sum(a["plate_id"] != b["plate_id"] for a, b in zip(mixed["snapshots"][0]["cells"], mixed["snapshots"][-1]["cells"]))
            ensure(changes > 0, "Connected fixture has no migrating dominant-owner boundary")
            return {"events": counts, "changed_dominant_cells": changes,
                    "breakup_interpretation": "Local thinning-limit encounters above numerical area tolerance; not new plates or global topology splits."}
        runner.record("coupled_mechanisms", "Connected fixture exercises authored interactions and local thinning limits", mechanisms)
    if "static" in runner.cases:
        def no_motion() -> Any:
            result = runner.cases["static"]["data"]
            start, finish = result["snapshots"][0], result["snapshots"][-1]
            for first, last in zip(start["cells"], finish["cells"]):
                for key in ("plate_id", "dominant_packet_id", "continental_fraction", "thickness_m", "volume_m3", "mixed_fraction", "tracer_fraction"):
                    near(last[key], first[key], "Static unchanged "+key)
                near(last["mean_age_myr"]-first["mean_age_myr"], finish["time_myr"], "Static material ages only by elapsed time")
            ensure(all(len(row["contents"]) == 1 for row in result["final_allocations"]), "Zero motion mixed material identities")
            return {"unchanged_cells": len(start["cells"]), "geological_events": 0}
        runner.record("zero_motion", "Zero Euler velocities preserve material positions and advance age only", no_motion)
    tiny: list[Any] = []
    for count in (1, 2):
        def tiny_transport(n: int = count) -> Any:
            result = runner.compile("mixed", seed=seed, subdivisions=1, steps=n, dt_myr=0.001)["data"]
            inspect_history(result, recipe="mixed", seed=seed, subdivisions=1, steps=n, dt_myr=0.001)
            metrics = one_substep_transport(None if n == 1 else tiny[0], result)
            tiny.append(result)
            runner.save(f"mixed-tiny-{n}.json", result)
            if n == 2:
                ensure(metrics["minority_material_present_at_start"], "Own-pole test did not contain minority material")
            return metrics
        runner.record(f"own_pole_{count}", f"Tiny step {count}: each material uses its own Euler flux and actual support fractions", tiny_transport)
    spatial_results = []
    for level in range(3):
        def spatial(subdivision: int = level) -> Any:
            steps = 5*2**subdivision
            dt = 1/2**subdivision
            result = runner.compile("rigid", seed=seed, subdivisions=subdivision, steps=steps, dt_myr=dt)["data"]
            inspect_history(result, recipe="rigid", seed=seed, subdivisions=subdivision, steps=steps, dt_myr=dt)
            metrics = tracer_error(result)
            spatial_results.append(metrics)
            runner.save(f"rigid-spatial-{subdivision}.json", result)
            return metrics
        runner.record(f"tracer_mesh_{level}", f"Tracer transport: exact cell-average comparison at mesh level {level}", spatial)
    def spatial_trend() -> Any:
        ensure(len(spatial_results) == 3, "Spatial convergence runs are incomplete")
        errors = [result["area_weighted_l1"] for result in spatial_results]
        ensure(errors[1] < errors[0] and errors[2] < errors[1], "Spatial refinement did not reduce analytic tracer error")
        result = {"runs": spatial_results, "successive_error_ratios": [errors[1]/errors[0], errors[2]/errors[1]],
                  "interpretation": "Geometry resolution and timestep refined together at approximately matched CFL; finite transport arc, not a full-turn benchmark."}
        runner.measurements["spatial_tracer_refinement"] = result
        return result
    runner.record("tracer_spatial_convergence", "Spatial refinement reduces independently measured transport diffusion", spatial_trend)
    temporal_data = []
    for steps in (8, 16, 32):
        def temporal(count: int = steps) -> Any:
            dt = 8/count
            result = runner.compile("rigid", seed=seed, subdivisions=1, steps=count, dt_myr=dt)["data"]
            inspect_history(result, recipe="rigid", seed=seed, subdivisions=1, steps=count, dt_myr=dt)
            temporal_data.append(result)
            metrics = tracer_error(result)
            runner.save(f"rigid-temporal-{count}.json", result)
            return metrics
        runner.record(f"tracer_dt_{steps}", f"Fixed-mesh temporal study with {steps} steps", temporal)
    def time_trend() -> Any:
        ensure(len(temporal_data) == 3, "Temporal convergence runs are incomplete")
        area = temporal_data[0]["mesh"]["cell_area_m2"]
        sphere = math.fsum(area)
        fields = [[cell["tracer_fraction"] for cell in data["snapshots"][-1]["cells"]] for data in temporal_data]
        differences = [math.fsum(a*abs(x-y) for a, x, y in zip(area, fields[k], fields[k+1]))/sphere for k in range(2)]
        ensure(differences[0] > 0 and differences[1] < 0.75*differences[0], "Successive dt refinements did not converge toward a fixed-grid solution")
        result = {"successive_solution_l1_differences": differences, "ratio": differences[1]/differences[0],
                  "analytic_errors": [tracer_error(data) for data in temporal_data],
                  "interpretation": "Temporal solution differences converge. Smaller timestep at fixed grid can increase upwind numerical diffusion; analytic error need not decrease."}
        runner.measurements["temporal_tracer_refinement"] = result
        return result
    runner.record("tracer_temporal_convergence", "Successive timestep refinements converge without hiding fixed-grid diffusion", time_trend)
    mixed_refinement = []
    for level in (0, 1, 2):
        def mixed_resolution(subdivision: int = level) -> Any:
            result = (runner.cases["mixed"]["data"] if subdivision == 1 and "mixed" in runner.cases else
                      runner.compile("mixed", seed=seed, subdivisions=subdivision, steps=20, dt_myr=1)["data"])
            metrics = inspect_history(result, recipe="mixed", seed=seed, subdivisions=subdivision, steps=20, dt_myr=1)
            row = {key: metrics[key] for key in ("unresolved_area_abs_sphere_fraction", "unresolved_area_signed_sphere_fraction", "roundoff_area_abs_sphere_fraction", "mixed_area_fraction", "event_kinds")}
            row["cells"] = len(result["mesh"]["faces"])
            row["seed"] = seed
            row["recipe_id"] = result["recipe_id"]
            mixed_refinement.append(row)
            runner.save(f"mixed-resolution-{subdivision}.json", result)
            return row
        runner.record(f"mixed_resolution_{level}", f"Measure unresolved mechanisms and mixture at mesh level {level}", mixed_resolution)
    runner.measurements["mixed_refinement_observations"] = {
        "runs": mixed_refinement,
        "interpretation": "Measured limitations only: changing coarse initialization and mixed interfaces is not a calibrated geological convergence study."}
    for label, recipe, level, steps, dt, edge_seed in (
            ("minimum", "static", 0, 1, 0.001, "a"),
            ("maximum_seed", "static", 0, 1, 1, "x"*256),
            ("maximum_steps", "static", 1, 32, 1, seed)):
        def valid_bound(p: str = recipe, l: int = level, n: int = steps, interval: float = dt, s: str = edge_seed) -> Any:
            result = runner.compile(p, seed=s, subdivisions=l, steps=n, dt_myr=interval)["data"]
            inspect_history(result, recipe=p, seed=s, subdivisions=l, steps=n, dt_myr=interval)
            return {"recipe": p, "subdivisions": l, "steps": n, "dt_myr": interval, "seed_bytes": len(s)}
        runner.record("valid_"+label, "Accept valid boundary request: "+label.replace("_", " "), valid_bound)
    if "mixed" in runner.cases:
        original = runner.cases["mixed"]["data"]
        def flip_polarity(data: Any) -> None:
            event = next(event for event in data["events"] if event["kind"] == "oceanic_removal")
            a, b = event["support"]["plate_a"], event["support"]["plate_b"]
            loser = event["plate_id"]
            other = b if loser == a else a
            data["recipe"]["pair_polarity"][a][b] = other
            data["recipe"]["pair_polarity"][b][a] = other
        def hidden_unresolved(data: Any) -> None:
            event = next(event for event in data["events"] if event["kind"] == "continental_extension")
            event["kind"] = "unresolved_extension"
            event["support"] = None
            event["boundary_edges"] = []
        mutations = [
            ("inward_face", "Reverse one spherical triangle", lambda d: d["mesh"]["faces"][0].reverse()),
            ("duplicate_face", "Replace a face with a duplicate", lambda d: d["mesh"]["faces"].__setitem__(1, list(d["mesh"]["faces"][0]))),
            ("wrong_neighbor", "Attach both sides of an edge to one cell", lambda d: d["mesh"]["edges"][0].__setitem__("right_cell", d["mesh"]["edges"][0]["left_cell"])),
            ("false_cell_area", "Inflate a reported spherical cell area", lambda d: d["mesh"]["cell_area_m2"].__setitem__(0, d["mesh"]["cell_area_m2"][0]*1.01)),
            ("lost_material", "Delete a surviving allocation", lambda d: d["final_allocations"][0]["contents"].pop(0)),
            ("invented_volume", "Increase allocation volume by one percent", lambda d: d["final_allocations"][0]["contents"][0].__setitem__(2, d["final_allocations"][0]["contents"][0][2]*1.01)),
            ("false_local_age", "Reset a local formation moment", lambda d: d["final_allocations"][0]["contents"][0].__setitem__(3, 0)),
            ("wrong_birth_plate", "Reassign immutable birth-plate provenance", lambda d: d["packets"][0].__setitem__("birth_plate_id", (d["packets"][0]["birth_plate_id"]+1)%4)),
            ("reversed_boundary", "Reverse boundary normal motion", lambda d: d["snapshots"][-1]["boundaries"][0].__setitem__("normal_rate_m_per_myr", -d["snapshots"][-1]["boundaries"][0]["normal_rate_m_per_myr"])),
            ("wrong_polarity", "Change authored subduction polarity without changing recycling", flip_polarity),
            ("concealed_unresolved", "Relabel deformation while hiding its unresolved budget", hidden_unresolved),
            ("false_transport", "Inject a transport-stage volume residual", lambda d: d["snapshots"][-1]["diagnostics"].__setitem__("max_transport_volume_residual_m3", d["snapshots"][-1]["ledger"]["initial_volume_m3"]*0.01)),
            ("wrong_seed", "Replace recorded recipe seed", lambda d: d["recipe"].__setitem__("seed", "unrequested")),
        ]
        for identifier, label, mutation in mutations:
            def planted(name: str = identifier, description: str = label, mutate: Any = mutation) -> Any:
                corrupt = copy.deepcopy(original)
                mutate(corrupt)
                detected = ""
                try:
                    inspect_history(corrupt, recipe="mixed", **default)
                except (AssertionError, ValueError, KeyError, IndexError) as error:
                    detected = str(error)
                ensure(bool(detected), "Planted corruption escaped independent audit")
                filename = "planted-"+name+".json"
                byte_hash = runner.save(filename, corrupt)
                ensure(byte_hash == hashlib.sha256((runner.directory/filename).read_bytes()).hexdigest(), "Saved corruption hash does not identify artifact bytes")
                evidence = {"id": name, "description": description, "deliberately_planted": True,
                            "detected": True, "detector_message": detected,
                            "corrupted_output": filename, "corrupted_output_sha256": byte_hash,
                            "hash_definition": "SHA-256 of the named saved file bytes"}
                runner.planted.append(evidence)
                return evidence
            runner.record("planted_"+identifier, "Detect planted defect: "+label.lower(), planted)
    runner.invalid_requests()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--output-directory", type=Path, required=True)
    args = parser.parse_args()
    runner = Runner(args.compiler, args.output_directory)
    exercise(runner)
    report = runner.report()
    runner.save("report.json", report)
    print(json.dumps({"passed": report["passed"], "summary": report["summary"],
                      "report": str(runner.directory/"report.json")}))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
