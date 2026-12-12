#!/usr/bin/env python3
"""Independent executable, geometric and material audit of catchment v1.

This verifier does not import the compiler or its algorithms. Numerical closure
does not establish calibrated hydrology, geological realism or visual fidelity.
"""
from __future__ import annotations

import argparse
import copy
from datetime import datetime, timezone
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import sys
import time
from typing import Any

SECONDS_PER_YEAR = 31_557_600.0


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def near(actual: float, expected: float, label: str, *, relative: float = 3e-11,
         absolute: float = 1e-9) -> None:
    require(isinstance(actual, (float, int)) and math.isfinite(actual), label + " is not finite")
    require(math.isclose(actual, expected, rel_tol=relative, abs_tol=absolute),
            f"{label}: got {actual:.17g}, expected {expected:.17g}")


def dot(a: Any, b: Any) -> float:
    return math.fsum(x*y for x, y in zip(a, b))


def cross(a: Any, b: Any) -> list[float]:
    return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]


def norm(a: Any) -> float:
    return math.sqrt(dot(a, a))


def normalize(a: Any) -> list[float]:
    magnitude = norm(a)
    require(magnitude > 0, "Cannot normalize zero vector")
    return [x/magnitude for x in a]


def finite_tree(value: Any, label: str = "output") -> None:
    if isinstance(value, float):
        require(math.isfinite(value), label + " contains nonfinite data")
    elif isinstance(value, dict):
        for key, child in value.items():
            finite_tree(child, label + "." + key)
    elif isinstance(value, list):
        for index, child in enumerate(value):
            finite_tree(child, f"{label}[{index}]")


def parse_json(raw: str) -> Any:
    def unique(pairs: Any) -> Any:
        result = {}
        for key, value in pairs:
            require(key not in result, "Duplicate JSON key " + key)
            result[key] = value
        return result
    data = json.loads(raw, object_pairs_hook=unique)
    finite_tree(data)
    return data


def parent_audit(data: Any, parent: Any, request: Any) -> dict[str, Any]:
    source = data["global_source"]
    for field in ("recipe_id", "schema_version", "model_version", "recipe"):
        require(source[field] == parent[field], "Regional parent differs from independently compiled full global " + field)
    epoch = request["epoch"]
    require(source["epoch_index"] == epoch, "Wrong selected global epoch")
    snapshot = parent["snapshots"][epoch]
    selected = request["source_cell"]
    if selected == "auto":
        selected = max(snapshot["cells"], key=lambda cell: (cell["continental_fraction"], -cell["id"]))["id"]
    require(source["cell_id"] == selected, "Wrong exact or deterministic automatic source cell")
    cell = snapshot["cells"][selected]
    for field in ("plate_id", "dominant_packet_id", "continental_fraction", "thickness_m", "mean_age_myr"):
        near(source[field], cell[field], "Exact parent material metadata " + field)
    near(source["time_myr"], snapshot["time_myr"], "Parent geological epoch")
    near(source["elapsed_seconds"], snapshot["elapsed_seconds"], "Parent geological clock")
    frame = data["frame"]
    require(frame["height_datum"] == "local tangent plane", "Height datum must be explicit")
    east, north, up = (frame[key] for key in ("east_unit", "north_unit", "up_unit"))
    for name, axis in (("east", east), ("north", north), ("up", up)):
        require(len(axis) == 3, "Malformed tangent axis")
        near(dot(axis, axis), 1, "Unit tangent axis " + name, absolute=2e-12)
    for a, b in ((east, north), (east, up), (north, up)):
        near(dot(a, b), 0, "Orthonormal tangent frame", absolute=2e-12)
    for actual, expected in zip(cross(east, north), up):
        near(actual, expected, "Right-handed east/north/up orientation", absolute=2e-12)
    direction = parent["mesh"]["cell_centroid_unit"][selected]
    radius = parent["recipe"]["radius_m"]
    for component in range(3):
        near(up[component], direction[component], "Up direction comes from selected parent cell", absolute=2e-12)
        near(frame["origin_planet_m"][component], radius*direction[component], "Planetary patch anchor", absolute=1e-6)
    bound = frame["planar_radial_offset_bound_m"]
    require(bound >= 0, "Negative planar/radial offset bound")
    worst_offset = 0.0
    for snapshot in data["snapshots"]:
        for (x, y), z in zip(data["grid"]["positions_xy_m"], snapshot["ground_z_m"]):
            require(radius+z > 0, "Patch reaches or crosses the planet centre")
            offset = (x*x+y*y)/(math.sqrt((radius+z)**2+x*x+y*y)+radius+z)
            worst_offset = max(worst_offset, offset)
    require(worst_offset <= bound+1e-6, "Declared planar/radial bound does not cover actual terrain")
    return {"parent_recipe_id": parent["recipe_id"], "epoch_index": epoch, "source_cell": selected,
            "measured_max_planar_radial_offset_m": worst_offset, "declared_offset_bound_m": bound}


def grid_audit(data: Any, request: Any) -> dict[str, Any]:
    grid = data["grid"]
    n, width = request["resolution"], request["width_m"]
    require(grid["resolution"] == n and grid["node_count"] == (n+1)**2, "Wrong regional grid dimensions")
    xy = grid["positions_xy_m"]
    count = (n+1)**2
    require(len(xy) == count, "Wrong coordinate count")
    for name in ("node_area_m2", "base_z_m", "boundary_type", "authored_lake_mask"):
        require(len(grid[name]) == count, "Wrong grid array length: " + name)
    for j in range(n+1):
        for i in range(n+1):
            point = xy[j*(n+1)+i]
            require(len(point) == 2, "Grid point is not XY")
            near(point[0], -width/2+width*i/n, "Exact metric east coordinate", absolute=1e-7)
            near(point[1], -width/2+width*j/n, "Exact metric north coordinate", absolute=1e-7)
    expected_triangles = []
    for j in range(n):
        for i in range(n):
            a = j*(n+1)+i
            b, c, d = a+1, a+n+1, a+n+2
            expected_triangles.extend(([a,b,d], [a,d,c]))
    require(grid["triangles"] == expected_triangles, "Terrain triangles do not match canonical oriented diagonal")
    weights = [0.0]*count
    adjacency = [set() for _ in range(count)]
    incidence: dict[tuple[int,int], list[tuple[int,int]]] = {}
    for triangle in grid["triangles"]:
        a, b, c = (xy[k] for k in triangle)
        area = ((b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]))/2
        require(area > 0, "Inward or degenerate projected triangle")
        for node in triangle:
            weights[node] += area/3
        for a_id, b_id in zip(triangle, triangle[1:]+triangle[:1]):
            adjacency[a_id].add(b_id)
            adjacency[b_id].add(a_id)
            incidence.setdefault(tuple(sorted((a_id,b_id))), []).append((a_id,b_id))
    for edge, directions in incidence.items():
        require(len(directions) in (1,2), "Nonmanifold terrain edge")
        if len(directions) == 2:
            require(directions[0] == directions[1][::-1], "Shared triangle edge has inconsistent winding")
        else:
            a, b = (xy[node] for node in edge)
            require(any(abs(a[axis]) == width/2 and a[axis] == b[axis] for axis in (0,1)), "Interior hole in ground triangulation")
    require(count-len(incidence)+len(expected_triangles) == 1, "Patch fails disk Euler characteristic")
    near(math.fsum(weights), width**2, "Total projected terrain footprint")
    for index, weight in enumerate(weights):
        near(grid["node_area_m2"][index], weight, "Exact lumped area from exported triangles")
        require(grid["boundary_type"][index] in ("interior", "closed", "ocean"), "Unknown boundary type")
        require(type(grid["authored_lake_mask"][index]) is bool, "Lake mask must contain booleans")
    return {"weights": weights, "adjacency": adjacency, "node_count": count,
            "triangle_count": len(expected_triangles), "total_area_m2": width**2,
            "shared_edge_count": len(incidence)}


def minimax_relaxation(ground: Any, adjacency: Any, seeds: Any) -> list[float]:
    """Independent Bellman minimax relaxation, rather than a flood priority queue."""
    count = len(ground)
    values = [math.inf]*count
    for node in seeds:
        values[node] = ground[node]
    require(seeds, "Minimax problem has no explicit terminals")
    for iteration in range(count):
        changed = False
        for node in range(count):
            candidate = min([values[node]]+[max(ground[node], values[other]) for other in adjacency[node]])
            if candidate < values[node]:
                values[node], changed = candidate, True
        if not changed:
            require(all(math.isfinite(x) for x in values), "Some nodes cannot reach a minimax terminal")
            return values
    raise AssertionError("Independent minimax relaxation did not converge")


def routing_audit(data: Any, snapshot: Any, geometry: Any) -> dict[str, Any]:
    count = geometry["node_count"]
    grid = data["grid"]
    ground, routing, receivers = (snapshot[key] for key in ("ground_z_m", "routing_z_m", "receiver_id"))
    ranks = snapshot["routing_rank"]
    require(all(isinstance(rank, int) and rank >= 0 for rank in ranks), "Invalid routing rank")
    mask = grid["authored_lake_mask"]
    lake = snapshot["lake"]
    require(sorted(ranks)==list(range(count)),"Routing ranks are not a permutation of the complete graph")
    seeds=[i for i,boundary in enumerate(grid["boundary_type"])
           if boundary=="ocean" or (lake is not None and lake["is_closed"] and mask[i])]
    minimax=minimax_relaxation(ground,geometry["adjacency"],seeds)
    for actual,expected in zip(routing,minimax):
        near(actual,expected,"Routing height is the independent minimax path barrier",absolute=1e-8)
    successors = []
    for node, receiver in enumerate(receivers):
        require(isinstance(receiver, int) and -2 <= receiver < count, "Receiver references nonexistent node")
        require(routing[node] >= ground[node]-1e-8, "Routing potential cuts the actual bed")
        require(mask[node] or routing[node] <= ground[node]+1e-7,
                "Unrepresented depression was silently routed by filling")
        if mask[node]:
            require(receiver == -2, "Lake mask node does not terminate at represented reservoir")
        if receiver >= 0:
            require(receiver in geometry["adjacency"][node], "Drainage jumps across a non-neighbor")
            require((routing[receiver], ranks[receiver]) < (routing[node], ranks[node]), "Receiver fails strict routing elevation/rank descent")
            successors.append(receiver)
        elif receiver == -1:
            require(grid["boundary_type"][node] == "ocean", "Closed/interior node is a hidden water export")
            successors.append(None)
        else:
            require(lake is not None, "Receiver names a missing reservoir")
            require(mask[node] or any(mask[x] for x in geometry["adjacency"][node]), "Node teleports water into a distant lake")
            successors.append(count)
    if lake is not None:
        receiver = lake["spill_receiver_id"]
        require(isinstance(receiver,int) and -1 <= receiver < count, "Lake spill references nonexistent node")
        if lake["is_closed"]:
            successors.append(None)
        elif receiver == -1:
            successors.append(None)
        else:
            require(not mask[receiver], "Lake spills back into itself")
            successors.append(receiver)
    # Colouring checks conditional reservoir edges as well as ordinary receivers.
    state = [0]*len(successors)
    for start in range(len(successors)):
        if state[start] == 2:
            continue
        path, current = [], start
        while current is not None and state[current] == 0:
            state[current] = 1
            path.append(current)
            current = successors[current]
        require(current is None or state[current] != 1, "Drainage contains a cycle, including its virtual lake edge")
        for node in path:
            state[node] = 2
    potential=[0.0]*len(successors)
    for origin,area in enumerate(geometry["weights"]):
        node=origin
        while node is not None:
            potential[node]+=area
            node=successors[node]
    for actual,expected in zip(snapshot["drainage_area_m2"],potential):
        near(actual,expected,"Potential drainage area equals independent upstream footprint path sums",absolute=1e-5)
    return {"max_routing_raise_m": max(r-z for r,z in zip(routing,ground)),
            "routing_fill_equivalent_m3": math.fsum(a*(r-z) for a,r,z in zip(geometry["weights"],routing,ground))}


def surface_query(data: Any, snapshot_index: int, x: float, y: float) -> dict[str, Any]:
    """Barycentric probes for comparison with actual portable/native queries."""
    points = data["grid"]["positions_xy_m"]
    half = data["recipe"]["width_m"]/2
    require(math.isfinite(x) and math.isfinite(y) and -half <= x <= half and -half <= y <= half,
            "Surface query coordinates must lie inside the exact finite domain")
    ground = data["snapshots"][snapshot_index]["ground_z_m"]
    candidates = []
    for identifier, triangle in enumerate(data["grid"]["triangles"]):
        a,b,c = (points[index] for index in triangle)
        determinant = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
        beta = ((x-a[0])*(c[1]-a[1])-(y-a[1])*(c[0]-a[0]))/determinant
        gamma = ((b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0]))/determinant
        bary = [1-beta-gamma, beta, gamma]
        if min(bary) < -1e-10 or max(bary) > 1+1e-10:
            continue
        z = math.fsum(weight*ground[node] for weight,node in zip(bary,triangle))
        ab = [b[0]-a[0],b[1]-a[1],ground[triangle[1]]-ground[triangle[0]]]
        ac = [c[0]-a[0],c[1]-a[1],ground[triangle[2]]-ground[triangle[0]]]
        normal = normalize(cross(ab,ac))
        frame = data["frame"]
        planet = [frame["origin_planet_m"][k]+frame["east_unit"][k]*x+frame["north_unit"][k]*y+frame["up_unit"][k]*z for k in range(3)]
        candidates.append({"triangle_id":identifier,"node_ids":triangle,"barycentric":bary,
                           "height_m":z,"normal_local_unit":normal,"planet_position_m":planet})
    require(candidates, "Surface query is outside the actual triangles")
    for candidate in candidates[1:]:
        near(candidate["height_m"],candidates[0]["height_m"],"Adjacent authoritative triangles agree at shared query",absolute=1e-7)
    return {"snapshot_index":snapshot_index,"east_m":x,"north_m":y,
            "expected":candidates[0],"candidates":candidates}


def snapshot_audit(data: Any, snapshot: Any, initial: Any, geometry: Any) -> dict[str, Any]:
    count, area = geometry["node_count"], geometry["weights"]
    arrays = ("bedrock_z_m","sediment_solid_m3","ground_z_m","routing_z_m","routing_rank",
              "receiver_id","drainage_area_m2","discharge_m3_s","sediment_flux_m3_s","lake_id","water_depth_m")
    for key in arrays:
        require(len(snapshot[key]) == count,"Incomplete snapshot array "+key)
    base = data["grid"]["base_z_m"]
    mask = data["grid"]["authored_lake_mask"]
    for node in range(count):
        rock, sediment, ground = (snapshot[key][node] for key in ("bedrock_z_m","sediment_solid_m3","ground_z_m"))
        require(rock >= base[node]-1e-8 and sediment >= 0,"Bedrock or sediment inventory is negative")
        near(ground,rock+sediment/area[node],"Authoritative ground equals bedrock plus zero-porosity sediment",absolute=1e-7)
        require(snapshot["lake_id"][node] == (0 if mask[node] else -1),"Lake identity disagrees with authored mask")
        for key in ("water_depth_m","discharge_m3_s","sediment_flux_m3_s","drainage_area_m2"):
            require(snapshot[key][node] >= -1e-12,"Negative physical diagnostic "+key)
    metrics = routing_audit(data,snapshot,geometry)
    diagnostics=snapshot["diagnostics"]
    near(diagnostics["max_routing_raise_m"],metrics["max_routing_raise_m"],"Reported final routing raise describes actual routing field",absolute=1e-8)
    near(diagnostics["routing_fill_equivalent_m3"],metrics["routing_fill_equivalent_m3"],"Reported routing fill is a diagnostic potential volume, not added soil",absolute=.01)
    require(0<=diagnostics["internal_steps"]<=4096 and 0<=diagnostics["stability_limited_steps"]<=4096,"Invalid bounded internal step diagnostic")
    require(0<=diagnostics["max_ground_change_m"]<=data["recipe"]["max_ground_change_m"]+1e-7,"Accepted terrain change exceeds declared stability bound")
    for field in ("lake_spill_m3","lake_displacement_spill_m3","max_water_residual_m3","max_solid_residual_m3"):
        require(diagnostics[field]>=0,"Negative diagnostic: "+field)
    lake = snapshot["lake"]
    storage = 0.0
    if lake is None:
        require(not any(mask),"Declared lake mask has no reservoir state")
    else:
        require(any(mask) and lake["id"] == 0,"Invalid sole lake identity")
        require(lake["stored_water_m3"] >= 0 and lake["capacity_to_spill_m3"] >= 0,"Negative reservoir storage/capacity")
        storage = math.fsum(area[i]*max(lake["level_m"]-snapshot["ground_z_m"][i],0) for i in range(count) if mask[i])
        capacity = math.fsum(area[i]*max(lake["spill_z_m"]-snapshot["ground_z_m"][i],0) for i in range(count) if mask[i])
        near(lake["stored_water_m3"],storage,"Physical lumped lake volume from actual terrain",absolute=max(1,capacity)*3e-11)
        near(lake["capacity_to_spill_m3"],capacity,"Spill capacity from actual terrain")
        require(storage <= capacity+max(capacity,1)*3e-11,"Reservoir silently exceeds supported spill/rim capacity")
        for i in range(count):
            if mask[i]:
                near(snapshot["water_depth_m"][i],max(lake["level_m"]-snapshot["ground_z_m"][i],0),"Explicit lake water depth",absolute=1e-7)
    water = snapshot["water_ledger"]
    water_expected = water["initial_storage_m3"]+water["precipitation_m3"]+water["boundary_inflow_m3"]-water["infiltration_export_m3"]-water["ocean_export_m3"]
    water_scale = max(1,water["initial_storage_m3"]+water["precipitation_m3"]+water["boundary_inflow_m3"])
    near(water["present_storage_m3"],storage,"Finite water storage includes only represented lakes",absolute=water_scale*3e-11)
    near(storage,water_expected,"Actual water input, storage and external loss reconcile",absolute=water_scale*3e-11)
    near(water["initial_storage_m3"],initial["water_ledger"]["present_storage_m3"],"Initial water is an explicit inventory")
    near(water["residual_m3"],storage-water_expected,"Reported water residual follows independently reconstructed balance",absolute=water_scale*3e-11)
    solid = snapshot["solid_ledger"]
    rock_volume = math.fsum(a*(z-b) for a,z,b in zip(area,snapshot["bedrock_z_m"],base))
    sediment_volume = math.fsum(snapshot["sediment_solid_m3"])
    initial_rock = math.fsum(a*(z-b) for a,z,b in zip(area,initial["bedrock_z_m"],base))
    near(solid["initial_bedrock_m3"],initial_rock,"Initial bedrock ledger comes from physical initial terrain",absolute=max(1,initial_rock)*3e-11)
    near(solid["initial_sediment_m3"],math.fsum(initial["sediment_solid_m3"]),"Initial sediment is a physical inventory")
    solid_scale = max(1,solid["initial_bedrock_m3"]+solid["initial_sediment_m3"]+solid["boundary_inflow_m3"])
    solid_expected = solid["initial_bedrock_m3"]+solid["initial_sediment_m3"]+solid["boundary_inflow_m3"]-solid["export_m3"]
    near(solid["present_bedrock_m3"],rock_volume,"Actual bedrock volume above the declared base",absolute=solid_scale*3e-11)
    near(solid["present_sediment_m3"],sediment_volume,"Actual deposited solid inventory",absolute=solid_scale*3e-11)
    near(rock_volume+sediment_volume,solid_expected,"Rock, deposits and external solid flux reconcile",absolute=solid_scale*3e-11)
    near(solid["residual_m3"],rock_volume+sediment_volume-solid_expected,"Reported solid residual follows independently reconstructed balance",absolute=solid_scale*3e-11)
    near(solid["bedrock_eroded_m3"],solid["initial_bedrock_m3"]-rock_volume,"Bedrock erosion is an internal transfer",absolute=solid_scale*3e-11)
    near(sediment_volume,solid["initial_sediment_m3"]+solid["deposited_m3"]-solid["sediment_reentrained_m3"],"Sediment reentrainment and deposition reconcile",absolute=solid_scale*3e-11)
    # A separate triangle integration guards against using sloping surface area
    # as column footprint, or replacing the fixed diagonal with bilinear cells.
    xy = data["grid"]["positions_xy_m"]
    triangle_volume = 0.0
    for triangle in data["grid"]["triangles"]:
        a,b,c = (xy[i] for i in triangle)
        projected = abs((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))/2
        triangle_volume += projected*math.fsum(snapshot["ground_z_m"][i]-base[i] for i in triangle)/3
    near(triangle_volume,rock_volume+sediment_volume,"Exported terrain triangles represent the same physical solid volume",absolute=solid_scale*3e-11)
    return {**metrics,"lake_storage_m3":storage,"water_residual_fraction":abs(storage-water_expected)/water_scale,
            "solid_residual_fraction":abs(rock_volume+sediment_volume-solid_expected)/solid_scale}


def inspect(data: Any,parent: Any,request: Any) -> dict[str,Any]:
    finite_tree(data)
    require(data["schema_version"] == "planet.catchment.v1" and data["model_version"] == "conditioned-drainage.v1","Wrong regional schema/model")
    require(re.fullmatch(r"fnv1a64-[0-9a-f]{16}",data["recipe_id"]) is not None,"Invalid regional fingerprint")
    require(isinstance(data["recipe"],dict) and data["recipe"],"Missing complete recipe")
    require(bool(data["scope"]) and bool(data["units"]),"Missing model scope or units")
    for field,value in {"length":"m","area":"m2","volume":"m3","discharge":"m3/s",
                        "elapsed_time":"s","regional_time":"years","seconds_per_year":31557600}.items():
        require(data["units"][field]==value,"Wrong declared units: "+field)
    for field in ("flux_semantics","diagnostic_semantics"):
        require(isinstance(data["units"][field],str) and data["units"][field],"Missing diagnostic interpretation: "+field)
    for field in ("resolution","width_m","steps","dt_years"):
        require(data["recipe"][field]==request[field],"Complete recipe differs from requested "+field)
    require(data["recipe"]["case_name"]==request["case"],"Complete recipe has wrong case")
    geometry=grid_audit(data,request)
    provenance=parent_audit(data,parent,request)
    snapshots=data["snapshots"]
    require(len(snapshots)==request["steps"]+1,"Wrong regional history length")
    require(geometry["node_count"]*len(snapshots)<=40000,"Node/snapshot budget exceeded")
    metrics=[]
    for index,snapshot in enumerate(snapshots):
        require(snapshot["index"]==index,"Snapshot indices are not canonical")
        near(snapshot["time_years"],index*request["dt_years"],"Regional physical time")
        near(snapshot["elapsed_seconds"],index*request["dt_years"]*SECONDS_PER_YEAR,"Julian year conversion")
        metrics.append(snapshot_audit(data,snapshot,snapshots[0],geometry))
        if index:
            for ledger,fields in (("water_ledger",("precipitation_m3","boundary_inflow_m3","infiltration_export_m3","ocean_export_m3")),
                                  ("solid_ledger",("boundary_inflow_m3","export_m3","bedrock_eroded_m3","sediment_reentrained_m3","deposited_m3"))):
                for field in fields:
                    require(snapshot[ledger][field]>=snapshots[index-1][ledger][field]-1e-7,"Cumulative flux decreases: "+ledger+"."+field)
    for event in data["events"]:
        require(event["kind"] in ("lake_filled","lake_spilled","lake_displacement_spill","material_exhausted"),"Unknown regional event")
        require(0<=event["start_elapsed_seconds"]<=event["end_elapsed_seconds"]<=snapshots[-1]["elapsed_seconds"]+1e-6,"Event outside regional history")
        require(event["water_m3"]>=0 and event["solid_m3"]>=0,"Negative event quantity")
        require(isinstance(event["node_id"],int) and -1<=event["node_id"]<geometry["node_count"],"Event has invalid node")
    return {**provenance,"recipe_id":data["recipe_id"],"nodes":geometry["node_count"],
            "triangles":geometry["triangle_count"],"footprint_m2":geometry["total_area_m2"],
            "snapshots_checked":len(snapshots),"events":len(data["events"]),
            "max_water_residual_fraction":max(x["water_residual_fraction"] for x in metrics),
            "max_solid_residual_fraction":max(x["solid_residual_fraction"] for x in metrics),
            "final_lake_storage_m3":metrics[-1]["lake_storage_m3"]}


class Runner:
    def __init__(self,compiler: Path,directory: Path) -> None:
        self.compiler=compiler.resolve()
        self.directory=directory.resolve()
        self.directory.mkdir(parents=True,exist_ok=True)
        self.checks=[]
        self.measurements={}
        self.artifacts={}
        self.planted=[]
        self.parents={}
        self.sources={}

    def record(self,identifier: str,label: str,action: Any) -> Any:
        began=time.monotonic()
        try:
            evidence=action()
            passed=True
        except Exception as error:
            evidence,passed=str(error),False
        self.checks.append({"id":identifier,"label":label,"passed":passed,"evidence":evidence,
                            "duration_seconds":time.monotonic()-began})
        return evidence if passed else None

    def invoke(self,args: list[str],valid: bool=True) -> Any:
        result=subprocess.run([str(self.compiler),*args],capture_output=True,text=True,timeout=45,check=False)
        if not valid:
            require(result.returncode==2,"Invalid request did not return exit 2")
            require(result.stderr.strip() and not result.stdout.strip(),"Invalid request omitted diagnostic or published partial JSON")
            return {"arguments":args,"exit_code":2,"diagnostic":result.stderr.strip()[:1500]}
        require(result.returncode==0,"Compiler failed: "+result.stderr[:2500])
        require(not result.stderr.strip(),"Successful compiler wrote unexpected diagnostics")
        raw=result.stdout.encode()
        require(len(raw)<=16*1024*1024,"Serialized result exceeds 16 MiB")
        return {"data":parse_json(result.stdout),"stdout_sha256":hashlib.sha256(raw).hexdigest(),"output_bytes":len(raw)}

    def parent(self,request: Any) -> Any:
        key=tuple(request[name] for name in ("global_recipe","seed","parent_subdivisions","parent_steps","parent_dt_myr"))
        if key not in self.parents:
            self.parents[key]=self.invoke(["compile-global","--recipe",str(key[0]),"--seed",str(key[1]),
                "--subdivisions",str(key[2]),"--steps",str(key[3]),"--dt-myr",str(key[4])])["data"]
        return self.parents[key]

    def compile(self,request: Any) -> Any:
        args=["compile-catchment"]
        for key,value in request.items():
            args.extend(["--"+key.replace("_","-"),str(value)])
        return self.invoke(args)

    def save(self,name: str,data: Any) -> str:
        path=self.directory/name
        path.write_text(json.dumps(data,indent=2,allow_nan=False)+"\n",encoding="utf-8")
        digest=hashlib.sha256(path.read_bytes()).hexdigest()
        self.artifacts[name]={"sha256":digest,"bytes":path.stat().st_size}
        return digest

    def report(self) -> Any:
        passed=sum(row["passed"] for row in self.checks)
        return {"schema_version":1,"report_kind":"independent regional catchment verification",
                "created_at_utc":datetime.now(timezone.utc).isoformat(),"compiler_path":str(self.compiler),
                "compiler_sha256":hashlib.sha256(self.compiler.read_bytes()).hexdigest(),
                "oracle_sha256":hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                "source_sha256":self.sources,
                "passed":passed==len(self.checks),"summary":{"passed":passed,"failed":len(self.checks)-passed,"total":len(self.checks)},
                "checks":self.checks,"measurements":self.measurements,"artifacts":self.artifacts,"planted_defects":self.planted,
                "limits":["Numerical closure does not validate geological realism or calibrate hydrology.",
                          "Finite water storage is a lumped reservoir model; channel travel time and pore water are absent.",
                          "Rainfall runoff fraction applies to land; lake-mask and ocean-port rainfall enters fully.",
                          "Coupled morphology time differences decrease only modestly in the coarse mountain fixture; this does not establish an asymptotic convergence order.",
                          "Two discovered syntactically valid parent seeds exceed inherited global material/thickness bounds and are preserved as explicit no-partial-output rejection checks.",
                          "Surface probes are independent expected values; actual native query agreement is recorded separately.",
                          "Planted defects are deliberate modifications of captured compiler output."]}


def forcing_audit(data: Any) -> dict[str,Any]:
    recipe=data["recipe"]
    area=math.fsum(data["grid"]["node_area_m2"])
    land_area=math.fsum(a for a,b,lake in zip(data["grid"]["node_area_m2"],data["grid"]["boundary_type"],data["grid"]["authored_lake_mask"]) if b!="ocean" and not lake)
    rain=recipe["rain_m_per_year"]
    runoff=recipe["runoff_fraction"]
    water_rate=math.fsum(port["water_m3_s"] for port in recipe["inflows"])
    solid_rate=math.fsum(port["solid_m3_s"] for port in recipe["inflows"])
    for snapshot in data["snapshots"]:
        years,seconds=snapshot["time_years"],snapshot["elapsed_seconds"]
        water,solid=snapshot["water_ledger"],snapshot["solid_ledger"]
        near(water["precipitation_m3"],rain*area*years,"Rainfall integrates over the physical horizontal footprint")
        near(water["infiltration_export_m3"],rain*land_area*years*(1-runoff),"Declared land runoff fraction accounts for infiltration; lake/ocean rain enters fully")
        near(water["boundary_inflow_m3"],water_rate*seconds,"Regional water ports integrate over physical seconds")
        near(solid["boundary_inflow_m3"],solid_rate*seconds,"Regional solid ports integrate over physical seconds")
    return {"rain_m_per_year":rain,"runoff_fraction":runoff,"boundary_water_m3_s":water_rate,
            "boundary_solid_m3_s":solid_rate,"physical_footprint_m2":area,"infiltration_eligible_land_area_m2":land_area}


def frozen_water_audit(data: Any) -> dict[str,Any]:
    initial=data["snapshots"][0]
    recipe=data["recipe"]
    require(recipe["erosion_m_per_year"]==0,"Frozen-water oracle requires detachment disabled")
    require(not any(p["solid_m3_s"] for p in recipe["inflows"]),"Frozen-water oracle excludes solid inflow")
    count=len(initial["receiver_id"])
    rates=[a*recipe["rain_m_per_year"]*(1 if b=="ocean" or lake else recipe["runoff_fraction"])/SECONDS_PER_YEAR
           for a,b,lake in zip(data["grid"]["node_area_m2"],data["grid"]["boundary_type"],data["grid"]["authored_lake_mask"])]
    for port in recipe["inflows"]: rates[port["node_id"]]+=port["water_m3_s"]
    direct=[0.0]*count
    lake_rate=0.0
    for origin,rate in enumerate(rates):
        node=origin
        visited=set()
        while node>=0:
            require(node not in visited,"Water path cycles")
            visited.add(node)
            direct[node]+=rate
            node=initial["receiver_id"][node]
        if node==-2: lake_rate+=rate
    lake=initial["lake"]
    initial_storage=lake["stored_water_m3"] if lake else 0
    capacity=lake["capacity_to_spill_m3"] if lake else 0
    def stored(t: float) -> float:
        value=initial_storage+lake_rate*t
        return value if lake and lake["is_closed"] else min(capacity,value)
    def spilled(t: float) -> float:
        return 0 if not lake or lake["is_closed"] else max(0,initial_storage+lake_rate*t-capacity)
    for index,snapshot in enumerate(data["snapshots"]):
        require(snapshot["ground_z_m"]==initial["ground_z_m"],"Frozen routing changed physical terrain")
        require(snapshot["receiver_id"]==initial["receiver_id"],"Frozen terrain changed deterministic drainage")
        near(snapshot["water_ledger"]["present_storage_m3"],stored(snapshot["elapsed_seconds"]),"Exact constant-input reservoir retention",absolute=max(1,capacity)*3e-11)
        if not index: continue
        previous=data["snapshots"][index-1]
        dt=snapshot["elapsed_seconds"]-previous["elapsed_seconds"]
        expected=direct.copy()
        overflow=spilled(snapshot["elapsed_seconds"])-spilled(previous["elapsed_seconds"])
        if lake and not lake["is_closed"]:
            node=lake["spill_receiver_id"]
            while node>=0:
                expected[node]+=overflow/dt
                node=initial["receiver_id"][node]
            require(node==-1,"Spill path did not reach an explicit ocean")
        for actual,value in zip(snapshot["discharge_m3_s"],expected):
            near(actual,value,"Interval mean water flux follows independent source paths and exact filling",absolute=1e-11)
        exported=math.fsum(expected[i]*dt for i,r in enumerate(initial["receiver_id"]) if r==-1)
        if lake and not lake["is_closed"] and lake["spill_receiver_id"]==-1: exported+=overflow
        near(snapshot["water_ledger"]["ocean_export_m3"]-previous["water_ledger"]["ocean_export_m3"],exported,
             "Actual outlet flux agrees with interval ocean ledger",absolute=max(1,exported)*3e-10)
    fill_time=(capacity-initial_storage)/lake_rate if lake and lake_rate else None
    if lake and not lake["is_closed"] and fill_time is not None and fill_time<data["snapshots"][-1]["elapsed_seconds"]:
        events=[e for e in data["events"] if e["kind"]=="lake_filled"]
        require(events,"Exact lake filling was not recorded")
        near(events[0]["end_elapsed_seconds"],fill_time,"Lake filling event occurs at independently derived time",absolute=1e-3)
    return {"reservoir_inflow_m3_s":lake_rate,"capacity_m3":capacity,"analytic_fill_time_seconds":fill_time,
            "final_analytic_storage_m3":stored(data["snapshots"][-1]["elapsed_seconds"]),
            "analytic_spill_m3":spilled(data["snapshots"][-1]["elapsed_seconds"])}


def lake_morphology_audit(data: Any) -> dict[str,Any]:
    require(data["snapshots"][0]["lake"] is not None,"Expected reservoir fixture")
    grid=data["grid"]
    mask=grid["authored_lake_mask"]
    area=grid["node_area_m2"]
    largest_error=0.0
    displaced=0.0
    for previous,current in zip(data["snapshots"],data["snapshots"][1:]):
        if previous["lake"]["stored_water_m3"]<previous["lake"]["capacity_to_spill_m3"]-1e-3: continue
        require(not current["lake"]["is_closed"],"Morphology displacement fixture must have spill")
        reduction=previous["lake"]["capacity_to_spill_m3"]-current["lake"]["capacity_to_spill_m3"]
        deposition=math.fsum((current["ground_z_m"][i]-previous["ground_z_m"][i])*area[i] for i,v in enumerate(mask) if v)
        # This fixture's complete mask remains wet. Under zero porosity the
        # exact loss of capacity equals added solid volume, independently of Q.
        require(all(previous["ground_z_m"][i]<previous["lake"]["spill_z_m"] and current["ground_z_m"][i]<current["lake"]["spill_z_m"] for i,v in enumerate(mask) if v),"Wet footprint changed; linear displacement fixture no longer applies")
        near(reduction,deposition,"Lake-bed deposition removes the same physical water capacity",absolute=.01)
        near(current["diagnostics"]["lake_displacement_spill_m3"],reduction,"Filled lake exports only deposition-displaced water",absolute=.01)
        largest_error=max(largest_error,abs(reduction-deposition))
        displaced+=reduction
    require(displaced>0,"Fixture did not exercise deposition displacement")
    return {"audited_displaced_water_m3":displaced,"max_capacity_vs_solid_difference_m3":largest_error}


def freeze_sources(runner: Runner,source_root: Path) -> None:
    paths=("core/include/planet/catchment.hpp","core/src/catchment.cpp","core/tools/main.cpp",
           "core/include/planet/global.hpp","core/src/global.cpp","core/src/core.cpp",
           "core/include/planet/core.hpp","docs/REGION-CONTRACT.md","docs/REGION-MODEL.md")
    for relative in paths:
        path=source_root/relative
        if path.exists():
            runner.sources[relative]=hashlib.sha256(path.read_bytes()).hexdigest()


API_PROBE_SOURCE=r'''#include "planet/catchment.hpp"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
int main(int argc,char**argv) {
 try {
  if(argc!=2)throw std::invalid_argument("probe mode required");
  const std::string mode=argv[1];
  auto parent=planet::compile_global(planet::GlobalRecipe{});
  auto r=planet::catchment_preset(mode=="lake-ports"?"lake-spill":mode=="zero-runoff"?"mountain-coast":"plane");
  r.resolution=16;r.steps=4;r.dt_years=1;
  if(mode=="water-ports") {r.rain_m_per_year=.2;r.runoff_fraction=.25;r.inflows={{136,2,0}};}
  else if(mode=="solid-ports") {r.rain_m_per_year=0;r.inflows={{136,2,.003}};}
  else if(mode=="zero-runoff") {r.runoff_fraction=0;}
  else if(mode=="lake-ports") {
    r.rain_m_per_year=0;r.erosion_m_per_year=0;
    auto initial=planet::compile_catchment(parent,r);
    r.initial_lake_water_m3=initial.snapshots[0].lake->capacity_to_spill_m3;
    r.inflows={{144,1,.1}};
  }
  else if(mode=="exhausted") {r.rain_m_per_year=0;r.erosion_m_per_year=1;r.bedrock_inventory_m=.001;r.inflows={{151,2,0}};}
  else if(mode.starts_with("incision-")) {
    r.rain_m_per_year=0;r.erosion_m_per_year=.4;r.discharge_exponent=.5;r.transport_coefficient=1;
    r.steps=static_cast<unsigned>(std::stoul(mode.substr(9)));r.dt_years=400.0/r.steps;r.inflows={{151,2,0}};
  }
  else if(mode=="hypsometry") {
    std::cout<<std::setprecision(17)<<"{\"capacity_at_3\":"<<planet::lake_capacity({1,1,1,1},{0,1,1,2},3)<<",\"levels\":[";
    bool first=true;for(double v:{1.,4.,5.,8.}) {if(!first)std::cout<<',';first=false;std::cout<<planet::lake_level({1,1,1,1},{0,1,1,2},v);}
    std::cout<<"]}\n";return 0;
  }
  else if(mode!="queries")throw std::invalid_argument("unknown probe mode");
  auto h=planet::compile_catchment(parent,r);
  if(mode=="queries") {
    std::cout<<std::setprecision(17)<<"{\"history\":"<<planet::catchment_history_json(h)<<",\"queries\":[";
    bool first=true;
    for(auto xy:{std::array<double,2>{0,0},{1000,1000},{-10144,3616},{-16000,-16000},{16000,16000}}) {
      auto q=planet::query_catchment_surface(h,4,xy[0],xy[1]);
      if(!first)std::cout<<',';first=false;
      std::cout<<"{\"east_m\":"<<xy[0]<<",\"north_m\":"<<xy[1]<<",\"triangle_id\":"<<q.triangle_id<<",\"barycentric\":[";
      for(unsigned i=0;i<3;++i){if(i)std::cout<<',';std::cout<<q.barycentric[i];}
      std::cout<<"],\"point_local_m\":[";
      for(unsigned i=0;i<3;++i){if(i)std::cout<<',';std::cout<<q.point_local_m[i];}
      std::cout<<"],\"normal_local_unit\":[";
      for(unsigned i=0;i<3;++i){if(i)std::cout<<',';std::cout<<q.normal_local_unit[i];}
      std::cout<<"],\"point_planet_m\":[";
      for(unsigned i=0;i<3;++i){if(i)std::cout<<',';std::cout<<q.point_planet_m[i];}std::cout<<"]}";
    }
    std::cout<<"],\"outside_rejected\":";
    bool rejected=false;try{(void)planet::query_catchment_surface(h,4,16000.000001,0);}catch(const std::invalid_argument&){rejected=true;}
    std::cout<<(rejected?"true":"false")<<"}\n";
  } else std::cout<<planet::catchment_history_json(h)<<'\n';
  return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 2;}
}
'''


def api_exercise(runner: Runner,source_root: Path) -> None:
    library=runner.compiler.parent/"libplanet_core.a"
    source=runner.directory/"public-api-probe.cpp"
    executable=runner.directory/"public-api-probe"
    source.write_text(API_PROBE_SOURCE,encoding="utf-8")
    command=["/usr/bin/clang++","-std=c++20","-O2","-I",str(source_root/"core/include"),str(source),str(library),"-o",str(executable)]
    def build() -> Any:
        result=subprocess.run(command,capture_output=True,text=True,timeout=60,check=False)
        require(result.returncode==0,"Public API probe could not link: "+result.stderr)
        provenance={"source":"public-api-probe.cpp","source_sha256":hashlib.sha256(source.read_bytes()).hexdigest(),
                    "library":"libplanet_core.a","library_sha256":hashlib.sha256(library.read_bytes()).hexdigest(),
                    "executable":"public-api-probe","executable_sha256":hashlib.sha256(executable.read_bytes()).hexdigest(),
                    "compile_command":command,"purpose":"Exercise public API inputs unavailable as CLI flags; no solver algorithm is implemented in this harness."}
        runner.save("public-api-probe-build.json",provenance)
        return provenance
    if runner.record("api-probe-build","Link a separate public-API driver against the tested core library",build) is None: return
    def invoke(mode: str) -> Any:
        result=subprocess.run([str(executable),mode],capture_output=True,text=True,timeout=45,check=False)
        require(result.returncode==0,"Public API probe failed: "+result.stderr)
        require(not result.stderr,"Public API probe emitted unexpected diagnostic")
        return parse_json(result.stdout)
    request={"case":"plane","global_recipe":"mixed","seed":"1847","parent_subdivisions":1,"parent_steps":20,
             "parent_dt_myr":1,"epoch":20,"source_cell":"auto","resolution":16,"width_m":32000,"steps":4,"dt_years":1}
    parent=runner.parent(request)
    histories={}
    for mode in ("water-ports","solid-ports","zero-runoff","lake-ports","exhausted","incision-4","incision-8","incision-16"):
        def capture(mode: str=mode) -> Any:
            data=invoke(mode)
            q={**request,"case":data["recipe"]["case_name"],"steps":data["recipe"]["steps"],"dt_years":data["recipe"]["dt_years"]}
            metrics=inspect(data,parent,q)
            forcing=forcing_audit(data)
            runner.save("api-"+mode+".json",data)
            histories[mode]=data
            return {**metrics,"forcing":forcing}
        runner.record("api-"+mode,"Audit real public-API "+mode.replace("-"," ")+" fixture",capture)
    if "water-ports" in histories:
        runner.record("api-water-port-paths","External upstream water and partial runoff follow exact source paths",lambda:frozen_water_audit(histories["water-ports"]))
    if "solid-ports" in histories:
        def solids() -> Any:
            last=histories["solid-ports"]["snapshots"][-1]["solid_ledger"]
            require(last["boundary_inflow_m3"]>0 and last["deposited_m3"]>0 and last["export_m3"]>0,"Nonzero incoming sediment did not exercise both retention and export")
            near(last["present_sediment_m3"]+last["export_m3"],last["boundary_inflow_m3"],"Boundary sediment partitions into retained and exported inventory",absolute=.001)
            return {"incoming_solid_m3":last["boundary_inflow_m3"],"retained_solid_m3":last["present_sediment_m3"],"exported_solid_m3":last["export_m3"]}
        runner.record("api-solid-port-partition","Nonzero boundary sediment is retained or exported without unaccounted loss",solids)
    if "zero-runoff" in histories:
        def zero() -> Any:
            data=histories["zero-runoff"];first,last=data["snapshots"][0],data["snapshots"][-1]
            require(first["ground_z_m"]==last["ground_z_m"],"Zero runoff eroded terrain")
            require(all(q==0 for q,b in zip(last["discharge_m3_s"],data["grid"]["boundary_type"]) if b!="ocean"),"Zero land runoff generated channel flow")
            require(all(q==0 for q in last["sediment_flux_m3_s"]),"Zero runoff transported sediment")
            near(last["water_ledger"]["precipitation_m3"],last["water_ledger"]["infiltration_export_m3"]+last["water_ledger"]["ocean_export_m3"],"Zero-runoff land rainfall infiltrates; direct ocean rainfall exits")
            return {"rainfall_m3":last["water_ledger"]["precipitation_m3"],"infiltration_m3":last["water_ledger"]["infiltration_export_m3"],"direct_ocean_rain_m3":last["water_ledger"]["ocean_export_m3"]}
        runner.record("api-zero-runoff-limit","Rain with zero runoff infiltrates and causes no incision",zero)
    if "lake-ports" in histories:
        runner.record("api-lake-port-displacement","External solids trapped in a full lake displace the same water volume",lambda:lake_morphology_audit(histories["lake-ports"]))
    if "exhausted" in histories:
        def exhausted() -> Any:
            data=histories["exhausted"];last=data["snapshots"][-1];source_node=data["recipe"]["inflows"][0]["node_id"]
            near(last["bedrock_z_m"][source_node],data["grid"]["base_z_m"][source_node],"Finite source bedrock stops at its actual base",absolute=1e-9)
            events=[e for e in data["events"] if e["kind"]=="material_exhausted" and e["node_id"]==source_node]
            require(events,"Source inventory exhaustion is not reported")
            return {"source_node":source_node,"remaining_bedrock_m":last["bedrock_z_m"][source_node]-data["grid"]["base_z_m"][source_node],"events":len(events)}
        runner.record("api-finite-inventory-exhaustion","Incision stops at the declared bedrock base and records exhaustion",exhausted)
    def incision() -> Any:
        results=[]
        for steps in (4,8,16):
            data=histories["incision-"+str(steps)];r=data["recipe"];node=r["inflows"][0]["node_id"]
            receiver=data["snapshots"][0]["receiver_id"][node]
            require(data["grid"]["boundary_type"][receiver]=="ocean","Analytic incision needs a fixed outlet")
            x,y=data["grid"]["positions_xy_m"][node];rx,ry=data["grid"]["positions_xy_m"][receiver]
            length=math.hypot(x-rx,y-ry);outlet=data["snapshots"][0]["ground_z_m"][receiver]
            alpha=r["erosion_m_per_year"]*(r["inflows"][0]["water_m3_s"]/r["discharge_reference_m3_s"])**r["discharge_exponent"]/length
            expected=outlet+(data["snapshots"][0]["ground_z_m"][node]-outlet)*math.exp(-alpha*400)
            actual=data["snapshots"][-1]["ground_z_m"][node]
            results.append({"steps":steps,"dt_years":r["dt_years"],"analytic_height_m":expected,"computed_height_m":actual,"absolute_error_m":abs(actual-expected)})
        require(results[-1]["absolute_error_m"]<results[0]["absolute_error_m"]*.35,"Incision failed independent exponential refinement")
        require(results[-1]["absolute_error_m"]<.05,"Fine-step analytic incision error exceeds 5 cm")
        return {"equation":"z(t)-z_out=(z0-z_out)*exp[-K*(Q/Qref)^m*t/L] for n=1, constant Q and fixed outlet","samples":results}
    runner.record("api-analytic-incision","Constant-discharge incision converges to an independent exponential solution",incision)
    def hypso() -> Any:
        data=invoke("hypsometry")
        near(data["capacity_at_3"],8,"Four-column analytic reservoir capacity")
        for actual,expected in zip(data["levels"],[1,2,2.25,3]): near(actual,expected,"Independent piecewise hypsometry inversion")
        runner.save("api-hypsometry.json",data)
        return data
    runner.record("api-piecewise-hypsometry","Reservoir helper matches a four-column closed-form fixture",hypso)
    def queries() -> Any:
        data=invoke("queries");h=data["history"]
        inspect(h,parent,request)
        for query in data["queries"]:
            expected=surface_query(h,4,query["east_m"],query["north_m"])["expected"]
            require(query["triangle_id"]==expected["triangle_id"],"Portable query selected wrong triangle")
            for actual,value in zip(query["barycentric"],expected["barycentric"]):near(actual,value,"Portable barycentric weights",absolute=1e-10)
            near(query["point_local_m"][2],expected["height_m"],"Portable triangle surface height",absolute=1e-8)
            for actual,value in zip(query["normal_local_unit"],expected["normal_local_unit"]):near(actual,value,"Portable normal",absolute=1e-10)
            for actual,value in zip(query["point_planet_m"],expected["planet_position_m"]):near(actual,value,"Portable source planet mapping",absolute=1e-6)
        require(data["outside_rejected"],"Portable surface query accepted outside coordinate")
        runner.save("api-queries.json",data)
        return {"independent_queries_checked":len(data["queries"]),"outside_domain_rejected":True}
    runner.record("api-authoritative-surface-queries","Actual portable queries match independent triangles, normals and source mapping",queries)


def generate_queries(data: Any) -> dict[str,Any]:
    width=data["recipe"]["width_m"]
    half=width/2
    spacing=width/data["grid"]["resolution"]
    # Irrational-looking fractions avoid the regular grid diagonal; exact
    # nodes, diagonal midpoints and boundary points deliberately exercise ties.
    points=[(-.317*width,.113*width),(.217*width,-.131*width),(.031*width,.079*width),
            (0,0),(spacing/2,spacing/2),(0,spacing/2),(-half,-half),(half,half),
            (-half,.187*width),(half,-.217*width)]
    epochs=sorted(set([0,(len(data["snapshots"])-1)//2,len(data["snapshots"])-1]))
    return {"schema_version":1,"kind":"independent authoritative-triangle query references",
            "region_recipe_id":data["recipe_id"],"parent_recipe_id":data["global_source"]["recipe_id"],
            "tie_rule":"lowest exported triangle ID; normalized barycentric tolerance 1e-10",
            "coordinate_units":"metres in source east/north tangent frame",
            "probes":[surface_query(data,epoch,x,y) for epoch in epochs for x,y in points],
            "invalid_probes":[{"east_m":half+1e-6,"north_m":0},
                              {"east_m":0,"north_m":-half-1e-6}],
            "note":"Expected values only. Native runtime comparison must execute QueryRegionSurface separately."}


def plant_corruptions(runner: Runner,data: Any,parent: Any,request: Any) -> None:
    count=data["grid"]["node_count"]
    land=next(i for i,value in enumerate(data["grid"]["authored_lake_mask"]) if not value and data["snapshots"][-1]["receiver_id"][i]>=0)
    def set_value(path: tuple[Any,...],value: Any) -> Any:
        def mutation(document: Any) -> None:
            cursor=document
            for part in path[:-1]: cursor=cursor[part]
            cursor[path[-1]]=value
        return mutation
    cases=[
      ("reversed-ground-triangle","Detect an inward terrain triangle",lambda d:d["grid"]["triangles"][0].reverse()),
      ("wrong-node-footprint","Detect sloping or corrupted control area",set_value(("grid","node_area_m2",0),data["grid"]["node_area_m2"][0]*1.2)),
      ("moved-grid-node","Detect a grid coordinate inconsistent with the regional recipe",set_value(("grid","positions_xy_m",0,0),12345)),
      ("wrong-parent-fingerprint","Detect detached global provenance",set_value(("global_source","recipe_id"),"fnv1a64-0000000000000000")),
      ("wrong-parent-epoch","Detect a false selected geological epoch",set_value(("global_source","epoch_index"),request["epoch"]+1)),
      ("wrong-parent-material","Detect invented parent material metadata",set_value(("global_source","thickness_m"),-1)),
      ("left-handed-source-frame","Detect a reflected regional tangent frame",lambda d:d["frame"].__setitem__("north_unit",[-x for x in d["frame"]["north_unit"]])),
      ("understated-curvature-bound","Detect a source mapping bound that excludes the terrain",set_value(("frame","planar_radial_offset_bound_m"),0)),
      ("negative-solid-inventory","Detect negative deposited sediment",set_value(("snapshots",-1,"sediment_solid_m3",land),-1)),
      ("ground-solid-disagreement","Detect terrain detached from its material inventory",lambda d:d["snapshots"][-1]["ground_z_m"].__setitem__(land,d["snapshots"][-1]["ground_z_m"][land]+10)),
      ("receiver-self-cycle","Detect a cyclic drainage edge",set_value(("snapshots",-1,"receiver_id",land),land)),
      ("receiver-out-of-range","Detect drainage to a nonexistent node",set_value(("snapshots",-1,"receiver_id",land),count)),
      ("negative-routing-rank","Detect a malformed routing order",set_value(("snapshots",-1,"routing_rank",land),-1)),
      ("routing-cuts-bed","Detect a routing surface below physical ground",lambda d:d["snapshots"][-1]["routing_z_m"].__setitem__(land,d["snapshots"][-1]["ground_z_m"][land]-100)),
      ("unrepresented-depression","Detect hidden physical filling outside the reservoir",lambda d:d["snapshots"][-1]["routing_z_m"].__setitem__(land,d["snapshots"][-1]["ground_z_m"][land]+100)),
      ("unexplained-water-export","Detect water loss without a balancing input",lambda d:d["snapshots"][-1]["water_ledger"].__setitem__("ocean_export_m3",d["snapshots"][-1]["water_ledger"]["ocean_export_m3"]+1e8)),
      ("unexplained-solid-export","Detect solid loss without physical erosion",lambda d:d["snapshots"][-1]["solid_ledger"].__setitem__("export_m3",d["snapshots"][-1]["solid_ledger"]["export_m3"]+1e8)),
      ("wrong-physical-clock","Detect an incorrect year-to-second conversion",lambda d:d["snapshots"][-1].__setitem__("elapsed_seconds",d["snapshots"][-1]["elapsed_seconds"]+SECONDS_PER_YEAR)),
      ("omitted-array-node","Detect a truncated regional field",lambda d:d["snapshots"][-1]["discharge_m3_s"].pop()),
      ("negative-discharge","Detect a negative water transport diagnostic",set_value(("snapshots",-1,"discharge_m3_s",land),-1)),
      ("wrong-drainage-area","Detect a contributing area unsupported by upstream terrain",set_value(("snapshots",-1,"drainage_area_m2",land),1e20)),
    ]
    if data["snapshots"][-1]["lake"] is not None:
        cases.extend([
          ("invented-lake-storage","Detect reservoir water unsupported by its level",lambda d:d["snapshots"][-1]["lake"].__setitem__("stored_water_m3",d["snapshots"][-1]["lake"]["stored_water_m3"]+1e8)),
          ("wrong-spill-capacity","Detect capacity inconsistent with physical lake bed",lambda d:d["snapshots"][-1]["lake"].__setitem__("capacity_to_spill_m3",d["snapshots"][-1]["lake"]["capacity_to_spill_m3"]+1e8)),
          ("lake-self-spill","Detect a virtual reservoir cycle",set_value(("snapshots",-1,"lake","spill_receiver_id"),next(i for i,v in enumerate(data["grid"]["authored_lake_mask"]) if v))),
        ])
    for identifier,label,mutate in cases:
        corrupt=copy.deepcopy(data)
        mutate(corrupt)
        filename="corrupt-"+identifier+".json"
        sha=runner.save(filename,corrupt)
        def verify(corrupt: Any=corrupt) -> Any:
            try: inspect(corrupt,parent,request)
            except (AssertionError,KeyError,IndexError,TypeError,ValueError) as error:
                return {"detected":True,"reason":str(error)}
            raise AssertionError("Planted defect escaped independent audit")
        evidence=runner.record("plant-"+identifier,label,verify)
        runner.planted.append({"id":identifier,"description":label,"deliberately_planted":True,
                               "corrupted_output":filename,"corrupted_output_sha256":sha,
                               "detected":evidence is not None,"detector_message":evidence,
                               "hash_definition":"SHA-256 of the named saved file bytes"})


def invalid_requests(runner: Runner) -> None:
    common=["compile-catchment","--parent-steps","1","--epoch","1","--resolution","16","--steps","1"]
    cases=[("unknown-case",["--case","not-a-case"]),
           ("resolution-between-grids",["--resolution","24"]),
           ("resolution-below-limit",["--resolution","0"]),
           ("width-below-limit",["--width-m","7999"]),
           ("width-above-limit",["--width-m","64001"]),
           ("zero-output-steps",["--steps","0"]),
           ("too-many-output-steps",["--steps","33"]),
           ("node-snapshot-budget",["--resolution","64","--steps","9"]),
           ("timestep-below-limit",["--dt-years","0.0009"]),
           ("timestep-above-limit",["--dt-years","251"]),
           ("nonfinite-timestep",["--dt-years","nan"]),
           ("negative-rain",["--rain-m-per-year","-1"]),
           ("rain-above-limit",["--rain-m-per-year","10.01"]),
           ("negative-erosion",["--erosion-m-per-year","-1"]),
           ("erosion-above-limit",["--erosion-m-per-year","1.01"]),
           ("epoch-outside-full-parent",["--epoch","2"]),
           ("source-cell-outside-parent",["--source-cell","999999"]),
           ("invalid-source-name",["--source-cell","automatic"]),
           ("unknown-parent-recipe",["--global-recipe","invented"]),
           ("empty-seed",["--seed",""]),
           ("missing-option-value",["--width-m"]),
           ("unknown-option",["--made-up","1"])]
    for name,extra in cases:
        # Replace existing options so rejection exercises the named bound,
        # rather than accidentally exercising a duplicate-option guard.
        args=common.copy()
        for option in extra[::2]:
            if option in args:
                index=args.index(option)
                del args[index:index+2]
        args.extend(extra)
        runner.record("invalid-"+name,"Reject invalid input: "+name.replace("-"," "),lambda args=args:runner.invoke(args,False))


def exercise(runner: Runner) -> None:
    base={"case":"mountain-coast","global_recipe":"mixed","seed":"1847","parent_subdivisions":1,
          "parent_steps":20,"parent_dt_myr":1,"epoch":20,"source_cell":"auto","resolution":16,
          "width_m":32000,"steps":20,"dt_years":250}
    fixtures={}
    def capture(name: str,**overrides: Any) -> Any:
        request={**base,**overrides}
        result=runner.compile(request)
        data=result["data"]
        parent=runner.parent(request)
        metrics=inspect(data,parent,request)
        filename=name+".json"
        runner.save(filename,data)
        fixtures[name]=(data,parent,request,result)
        return {**metrics,"saved_output":filename,"compiler_stdout_sha256":result["stdout_sha256"],"output_bytes":result["output_bytes"]}
    cases={"primary-mountain-coast":{"resolution":32},"plane":{"case":"plane"},
           "closed-basin":{"case":"closed-basin"},"lake-spill":{"case":"lake-spill"},
           "frozen-lake-spill":{"case":"lake-spill","erosion_m_per_year":0},
           "dry-mountain":{"rain_m_per_year":0},
           "early-epoch":{"case":"plane","steps":1,"epoch":3},
           "static-parent":{"case":"plane","steps":1,"global_recipe":"static","epoch":0,"source_cell":0},
           "maximum-records":{"resolution":64,"steps":8,"dt_years":1}}
    for name,options in cases.items():
        runner.record("compile-"+name,"Audit actual "+name.replace("-"," ")+" history",lambda name=name,options=options:capture(name,**options))
        if name in fixtures:
            data=fixtures[name][0]
            runner.record("forcing-"+name,"Reconstruct rainfall and external ports for "+name.replace("-"," "),lambda data=data:forcing_audit(data))
    if "primary-mountain-coast" in fixtures:
        data,parent,request,result=fixtures["primary-mountain-coast"]
        runner.record("query-reference-triangles","Produce independent first/middle/final triangle queries",
                      lambda:{"query_probes_sha256":runner.save("query-probes.json",generate_queries(data)),"probe_count":30})
        def repeat() -> Any:
            second=runner.compile(request)
            require(second["stdout_sha256"]==result["stdout_sha256"],"Same complete recipe did not reproduce exact bytes")
            return {"stdout_sha256":second["stdout_sha256"],"recipe_id":data["recipe_id"]}
        runner.record("identity-exact-repeat","The same complete recipe reproduces byte-identical output",repeat)
    for name in ("plane","closed-basin","frozen-lake-spill","dry-mountain"):
        if name not in fixtures: continue
        data=fixtures[name][0]
        if name=="dry-mountain":
            def dry(data: Any=data) -> Any:
                a,b=data["snapshots"][0],data["snapshots"][-1]
                require(a["ground_z_m"]==b["ground_z_m"] and a["sediment_solid_m3"]==b["sediment_solid_m3"],"Dry landscape changed physical terrain")
                require(all(q==0 for q in b["discharge_m3_s"]+b["sediment_flux_m3_s"]),"Dry landscape transported water or sediment")
                return {"ground_identical":True,"final_water_flux_m3_s":0,"final_solid_flux_m3_s":0}
            runner.record("dry-no-erosion","Zero water forcing leaves sediment and bedrock unchanged",dry)
        else:
            runner.record("frozen-water-"+name,"Independent path sums and exact reservoir filling for "+name.replace("-"," "),lambda data=data:frozen_water_audit(data))
    if "lake-spill" in fixtures:
        data,parent,request,_=fixtures["lake-spill"]
        runner.record("lake-deposit-displacement","Lake-bed deposition displaces its own physical water volume",lambda:lake_morphology_audit(data))
        plant_corruptions(runner,data,parent,request)
    # A parent epoch is selected from the full global request. It must not be
    # relabeled as a newly compiled, shortened parent history.
    if "early-epoch" in fixtures:
        data,parent,request,_=fixtures["early-epoch"]
        def provenance_prefix() -> Any:
            shortened=runner.parent({**request,"parent_steps":request["epoch"]})
            require(data["global_source"]["recipe_id"]!=shortened["recipe_id"],"Regional provenance silently shortened the global history")
            return {"full_parent_recipe_id":parent["recipe_id"],"shortened_parent_recipe_id":shortened["recipe_id"],"selected_epoch":request["epoch"]}
        runner.record("identity-full-parent-not-prefix","An early epoch retains the exact full global recipe identity",provenance_prefix)
    for name,options in (("changed-seed",{"seed":"1849","case":"plane","steps":1}),
                         ("changed-width",{"width_m":16000,"case":"plane","steps":1}),
                         ("short-plane",{"case":"plane","steps":1})):
        runner.record("compile-"+name,"Audit "+name.replace("-"," ")+" recipe",lambda name=name,options=options:capture(name,**options))
    if all(name in fixtures for name in ("short-plane","changed-seed","changed-width")):
        def changed_identity() -> Any:
            identifiers={name:fixtures[name][0]["recipe_id"] for name in ("short-plane","changed-seed","changed-width")}
            require(len(set(identifiers.values()))==3,"A changed complete recipe retained an old fingerprint")
            require(fixtures["changed-seed"][0]["global_source"]["recipe_id"]!=fixtures["short-plane"][0]["global_source"]["recipe_id"],"Changed global seed has stale provenance")
            return identifiers
        runner.record("identity-changed-inputs","Seed and physical domain changes alter complete recipe identity",changed_identity)
    # Separate prefix requests expose intermediate state without trusting only
    # a final balance. Output step count changes identity, not earlier physics.
    if "lake-spill" in fixtures:
        full=fixtures["lake-spill"][0]
        for steps in (1,7,10,15):
            name=f"prefix-{steps}"
            runner.record("compile-"+name,"Audit saved prefix through interval "+str(steps),lambda name=name,steps=steps:capture(name,case="lake-spill",steps=steps))
            if name in fixtures:
                prefix=fixtures[name][0]
                def prefix_check(prefix: Any=prefix,steps: int=steps) -> Any:
                    require(prefix["snapshots"]==full["snapshots"][:steps+1],"Earlier physical states depend on requested future duration")
                    return {"prefix_steps":steps,"snapshots_equal":steps+1,"prefix_recipe_id":prefix["recipe_id"],"full_recipe_id":full["recipe_id"]}
                runner.record("prefix-identical-"+str(steps),"Requested future duration does not alter earlier physical states",prefix_check)
    # Fixed physical paraboloid: C(h)=pi*(h-z0)^2/(2 alpha), with alpha=relief/W².
    # The chosen water level stays strictly inside the authored circular mask.
    capacities=[]
    for n in (16,32,64):
        name=f"capacity-grid-{n}"
        runner.record("compile-"+name,"Audit closed-basin geometry at grid "+str(n),lambda name=name,n=n:capture(name,case="closed-basin",resolution=n,steps=1,dt_years=1))
        if name in fixtures:
            data=fixtures[name][0]
            recipe=data["recipe"]
            level=recipe["lake_floor_m"]+20
            lumped=math.fsum(a*max(level-z,0) for a,z,v in zip(data["grid"]["node_area_m2"],data["snapshots"][0]["ground_z_m"],data["grid"]["authored_lake_mask"]) if v)
            continuum=math.pi*20**2*recipe["width_m"]**2/(2*recipe["relief_m"])
            capacities.append({"resolution":n,"fixed_water_level_m":level,"lumped_capacity_m3":lumped,"continuum_paraboloid_capacity_m3":continuum,"relative_error":abs(lumped-continuum)/continuum})
    def capacity_refinement() -> Any:
        require(len(capacities)==3,"Missing capacity refinement fixtures")
        require(capacities[-1]["relative_error"]<capacities[0]["relative_error"]/4,"Lumped lake capacity did not approach the analytic continuum bowl")
        require(capacities[-1]["relative_error"]<.005,"Fine-grid reservoir capacity error exceeds declared 0.5% fixture threshold")
        return {"samples":capacities,"interpretation":"Lumped nodal reservoir storage differs from clipped/continuum water geometry; this fixed bowl approaches its analytic volume with grid refinement."}
    runner.record("refinement-continuum-lake-volume","Lumped lake volume approaches the independent continuum paraboloid",capacity_refinement)
    # First-order morphology is measured against smaller output intervals at
    # the same final physical time, not mistaken for an exact erosion solution.
    refinements=[]
    for steps,dt in ((4,250),(8,125),(16,62.5)):
        name=f"time-grid-{steps}"
        runner.record("compile-"+name,"Audit morphology with "+str(steps)+" equal time intervals",lambda name=name,steps=steps,dt=dt:capture(name,steps=steps,dt_years=dt))
        if name in fixtures: refinements.append(fixtures[name][0])
    def time_refinement() -> Any:
        require(len(refinements)==3,"Missing temporal refinement fixtures")
        norms=[]
        for coarse,fine in zip(refinements,refinements[1:]):
            differences=[abs(a-b) for a,b in zip(coarse["snapshots"][-1]["ground_z_m"],fine["snapshots"][-1]["ground_z_m"])]
            weights=coarse["grid"]["node_area_m2"]
            norms.append({"coarse_dt_years":coarse["recipe"]["dt_years"],"fine_dt_years":fine["recipe"]["dt_years"],
                          "area_weighted_l1_m":dot(weights,differences)/math.fsum(weights),"linfinity_m":max(differences)})
        require(norms[1]["area_weighted_l1_m"]<norms[0]["area_weighted_l1_m"],"Temporal ground differences do not decrease under refinement")
        require(norms[0]["area_weighted_l1_m"]>1e-12,"Time-refinement fixture is trivial")
        return {"final_time_years":1000,"differences":norms,"interpretation":"Convergence between numerical time steps; not a calibrated geological prediction."}
    runner.record("refinement-morphology-time","Successive time refinements reduce physical-ground differences",time_refinement)
    invalid_requests(runner)
    runner.record("unsupported-closed-lake-overtop","An overflowing terminal reservoir fails without invented outflow or partial JSON",
                  lambda:runner.invoke(["compile-catchment","--case","closed-basin","--resolution","16","--steps","1","--dt-years","250","--rain-m-per-year","10"],False))
    for seed in ("oracle-region-2718","1848"):
        def unsupported(seed: str=seed) -> Any:
            global_error=runner.invoke(["compile-global","--recipe","mixed","--seed",seed,"--subdivisions","1","--steps","20","--dt-myr","1"],False)
            region_error=runner.invoke(["compile-catchment","--case","plane","--seed",seed,"--steps","1"],False)
            require("global material or thickness" in global_error["diagnostic"] and global_error["diagnostic"]==region_error["diagnostic"],"Regional unsupported-parent rejection differs from direct parent solver")
            return {"seed":seed,"global_rejection":global_error,"catchment_rejection":region_error,"limitation":"Syntactically valid global recipes can exceed the inherited material/thickness solver bound; no partial regional output is published."}
        runner.record("unsupported-parent-"+seed,"Preserve and explain discovered unsupported global seed "+seed,unsupported)


def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",type=Path,required=True)
    parser.add_argument("--output-directory",type=Path,required=True)
    parser.add_argument("--source-root",type=Path)
    args=parser.parse_args()
    runner=Runner(args.compiler,args.output_directory)
    roots=[p for p in runner.compiler.parents if (p/"core/src/catchment.cpp").exists()]
    source_root=args.source_root or (roots[0] if roots else None)
    if source_root: freeze_sources(runner,source_root)
    exercise(runner)
    if source_root: api_exercise(runner,source_root)
    report=runner.report()
    runner.save("report.json",report)
    print(json.dumps({"passed":report["passed"],"summary":report["summary"],"report":str(runner.directory/"report.json")}))
    return 0 if report["passed"] else 1


if __name__=="__main__":
    sys.exit(main())
