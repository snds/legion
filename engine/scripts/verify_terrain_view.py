#!/usr/bin/env python3
"""Independent contract-first camera/partition/projection executable audit.

Expected camera bounds and selection are implemented here from VIEW-CONTRACT.
The pre-existing independent phase-four oracle supplies triangle overlays only.
Direct correspondence measurements use high-precision pinhole projections, not
the derivative bound being checked. No production planner or native code is
imported, and this script does not claim actual engine render observations.
"""
from __future__ import annotations

import argparse
import copy
from datetime import datetime, timezone
from decimal import Decimal, localcontext
import hashlib
import importlib.util
import itertools
import json
import math
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import time

_spec = importlib.util.spec_from_file_location("phase4_independent", Path(__file__).with_name("verify_terrain.py"))
old = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(old)
require, near = old.require, old.near
SCHEMA = "planet-terrain-view-v1"
VIEW_VERSION = "regional-view-v1"
KEY = re.compile(r"L(0|[1-9][0-9]*)-X(0|[1-9][0-9]*)-Y(0|[1-9][0-9]*)\Z")
VIEW_FIELDS = ("position_m", "right", "up", "forward", "viewport_width", "viewport_height",
               "focal_x_px", "focal_y_px", "principal_x_px", "principal_y_px", "near_m")
POLICY_FIELDS = ("target_error_px", "merge_ratio", "pin_radius_m", "previous_source_id", "previous_leaf_keys")


def dot(a, b):
    # Ordinary binary64 arithmetic; no hidden normalization or production helper.
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]


def cross(a, b):
    return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]


def float32(value):
    return struct.unpack("!f", struct.pack("!f", value))[0]


def upload(point):
    return [float32(100*value)/100 for value in point]


def number(value, lo, hi, label):
    require(type(value) in (float, int) and math.isfinite(value) and lo <= value <= hi, "invalid " + label)


def vector(value, label):
    require(isinstance(value, list) and len(value) == 3, label + " vector shape")
    for v in value:
        number(v, -math.inf, math.inf, label)


def validate_view(view):
    require(set(VIEW_FIELDS) <= view.keys(), "missing view fields")
    vector(view["position_m"], "position")
    require(max(map(abs, view["position_m"])) <= 1e8, "position range")
    for name in ("right", "up", "forward"):
        vector(view[name], name)
        require(abs(math.sqrt(dot(view[name], view[name]))-1) <= 1e-6, "nonunit " + name)
    r, u, f = (view[k] for k in ("right", "up", "forward"))
    require(all(abs(dot(a, b)) <= 1e-6 for a, b in ((r, u), (r, f), (u, f))), "nonorthogonal camera")
    require(math.dist(cross(r, u), [-x for x in f]) <= 1e-6, "wrong camera handedness")
    for name in ("viewport_width", "viewport_height"):
        require(type(view[name]) is int and 64 <= view[name] <= 8192, "invalid " + name)
    for name in ("focal_x_px", "focal_y_px"):
        number(view[name], 1, 1e7, name)
    for name in ("principal_x_px", "principal_y_px"):
        number(view[name], -16384, 16384, name)
    number(view["near_m"], 1e-4, 1e4, "near")


def partition(geometry, keys):
    require(isinstance(keys, list) and 1 <= len(keys) <= 256 and all(isinstance(k, str) for k in keys),
            "invalid partition key array")
    tiles = []
    for key in keys:
        match = KEY.fullmatch(key)
        require(match is not None, "malformed partition key")
        tile = tuple(map(int, match.groups()))
        level, x, y = tile
        require(level <= geometry.max_level and x < (1 << level) and y < (1 << level), "partition key range")
        tiles.append(tile)
    require(len(set(tiles)) == len(tiles) and tiles == sorted(tiles, key=old.tile_order), "partition order/duplicates")
    # Occupancy of finest cells independently checks overlap and exact coverage.
    occupancy = [0]*(geometry.n*geometry.n)
    for tile in tiles:
        x0, y0, x1, y1 = geometry.bounds(tile)
        for y in range(y0, y1):
            for x in range(x0, x1):
                occupancy[y*geometry.n+x] += 1
    require(all(value == 1 for value in occupancy), "partition has holes or overlaps")
    require(all(abs(a[0]-b[0]) <= 1 for a in tiles for b in tiles if geometry.adjacent(a, b)), "partition is unbalanced")
    return tiles


def validate_policy(source, policy, geometry=None):
    require(set(POLICY_FIELDS) <= policy.keys(), "missing policy fields")
    for name, lo, hi in (("target_error_px", .01, 64), ("merge_ratio", .1, .95), ("pin_radius_m", 0, source["width_m"])):
        number(policy[name], lo, hi, name)
    keys, previous = policy["previous_leaf_keys"], policy["previous_source_id"]
    require(isinstance(keys, list) and isinstance(previous, str), "previous selection types")
    if not keys:
        require(previous == "", "empty history has nonempty source")
        return []
    require(previous == old.source_identity(source), "previous selection source mismatch")
    return partition(geometry or old.GeometryOracle(source), keys)


def policy(target=1.5, merge=.7, pin=0, previous=(), source_id=""):
    return dict(target_error_px=target, merge_ratio=merge, pin_radius_m=pin,
                previous_source_id=source_id, previous_leaf_keys=list(previous))


def view_text(source_id, view, request):
    lines = [SCHEMA, source_id]
    lines += [" ".join(old.g17(x) for x in view[k]) for k in ("position_m", "right", "up", "forward")]
    lines += [" ".join([str(view["viewport_width"]), str(view["viewport_height"])] +
                       [old.g17(view[k]) for k in VIEW_FIELDS[6:]])]
    lines += [" ".join(old.g17(request[k]) for k in POLICY_FIELDS[:3]),
              request["previous_source_id"] or "none", str(len(request["previous_leaf_keys"]))]
    return "\n".join(lines + request["previous_leaf_keys"]) + "\n"


def plan_identity(source_id, view, request):
    transfer = view_text(source_id, view, request).splitlines(keepends=True)[2:]
    return old.fnv1a((source_id + "\n" + VIEW_VERSION + "\n" + "".join(transfer)).encode())


def partition_identity(source_id, keys):
    return old.fnv1a((source_id + "\n" + old.TOPOLOGY + "\nregional-partition-v1\n" +
                      "".join(k+"\n" for k in keys)).encode())


def project_point(view, point):
    relative = [p-c for p, c in zip(point, view["position_m"])]
    x, y, z = (dot(view[k], relative) for k in ("right", "up", "forward"))
    if z <= view["near_m"]:
        return None
    return [view["principal_x_px"]+view["focal_x_px"]*x/z,
            view["principal_y_px"]-view["focal_y_px"]*y/z]


def correspondence_displacement(view, source_point, uploaded_point):
    """Direct ideal pinhole difference at 60-digit precision, independent of K/d."""
    with localcontext() as context:
        context.prec = 60
        convert = lambda x: Decimal.from_float(float(x))
        def projected(point):
            relative = [convert(p)-convert(c) for p, c in zip(point, view["position_m"])]
            q = [sum((convert(a)*b for a, b in zip(view[k], relative)), Decimal(0))
                 for k in ("right", "up", "forward")]
            if q[2] <= convert(view["near_m"]):
                return None
            # Principal coordinates cancel exactly; avoid introducing pixel origin noise.
            return [convert(view["focal_x_px"])*q[0]/q[2], -convert(view["focal_y_px"])*q[1]/q[2]]
        a, b = projected(source_point), projected(uploaded_point)
        if a is None or b is None:
            return None
        return float(sum(((x-y)**2 for x, y in zip(a, b)), Decimal(0)).sqrt())


class ViewOracle:
    def __init__(self, source):
        old.validate_source(source)
        self.source = copy.deepcopy(source)
        self.geometry = old.GeometryOracle(source)
        n, width = source["resolution"], source["width_m"]
        self.points = [[(i/n-.5)*width, (j/n-.5)*width, source["ground_z_m"][j*(n+1)+i]]
                       for j in range(n+1) for i in range(n+1)]
        self.catalog = {}
        for tile in self.geometry.hierarchy():
            x0, y0, x1, y1 = self.geometry.bounds(tile)
            points = [self.points[y*(n+1)+x] for y in range(y0, y1+1) for x in range(x0, x1+1)]
            lo, hi = [min(p[j] for p in points) for j in range(3)], [max(p[j] for p in points) for j in range(3)]
            raw = [max(abs(float32(100*p[j])/100-p[j]) for p in points) for j in range(3)]
            pads = [1e-10+1e-12*max(1, abs(lo[j]), abs(hi[j])) for j in range(3)]
            q = [math.nextafter(raw[j]+pads[j], math.inf) for j in range(3)]
            self.catalog[old.key_of(tile)] = dict(key=old.key_of(tile), source_min_m=lo, source_max_m=hi,
                upload_error_m=raw, quantization_pad_m=pads, upload_bound_m=q,
                expanded_min_m=[math.nextafter(lo[j]-q[j], -math.inf) for j in range(3)],
                expanded_max_m=[math.nextafter(hi[j]+q[j], math.inf) for j in range(3)])

    def bound(self, tile, error, view, target):
        c = self.catalog[old.key_of(tile)]
        corners = list(itertools.product(*zip(c["expanded_min_m"], c["expanded_max_m"])))
        transformed = [[dot(view[k], [p[j]-view["position_m"][j] for j in range(3)])
                        for k in ("right", "up", "forward")] for p in corners]
        largest = max([1]+list(map(abs, view["position_m"]))+
                      [abs(x) for p in corners+transformed for x in p])
        pad = 1e-8+1e-12*largest
        d = math.nextafter(min(p[2] for p in transformed)-pad, -math.inf)
        D = math.nextafter(max(p[2] for p in transformed)+pad, math.inf)
        reason, result, factors, projection_pad = "finite", None, [0.0]*3, 0.0
        if D < view["near_m"]:
            reason, result = "behind_near", 0.0
        elif d <= view["near_m"]:
            reason = "near_intersection"
        else:
            slopes = [[p[0]/p[2], p[1]/p[2]] for p in transformed]
            projection_pad = 1e-10*(1+max(view["focal_x_px"], view["focal_y_px"]))*(1+max(abs(x) for p in slopes for x in p))
            factors = [math.nextafter(max(math.hypot(
                view["focal_x_px"]*(view["right"][j]-view["forward"][j]*s[0]),
                view["focal_y_px"]*(view["up"][j]-view["forward"][j]*s[1])) for s in slopes)+projection_pad, math.inf)
                for j in range(3)]
            q = c["upload_bound_m"]
            B = (q[0]*factors[0]+q[1]*factors[1]+(error+q[2])*factors[2])/d
            result = math.nextafter(B*(1+1e-12)+1e-9, math.inf)
        within = result is not None and result <= target
        return dict(key=old.key_of(tile), approximation_error_m=error, depth_pad_m=pad,
                    depth_min_m=d, depth_max_m=D, projection_factors_px=factors,
                    projection_pad_px=projection_pad, bound_px=result, reason=reason,
                    within_budget=within, resolution_limited=tile[0] == self.geometry.max_level and not within)

    def pinned(self, tile, view, request):
        return self.geometry.intersects_pin(tile, dict(pin_east_m=view["position_m"][0],
            pin_north_m=view["position_m"][1], pin_radius_m=request["pin_radius_m"]))

    def select(self, view, request, errors):
        validate_view(view)
        previous = validate_policy(self.source, request, self.geometry)
        selected = set()
        bounds = {t: self.bound(t, max(errors[old.key_of(t)]), view, request["target_error_px"])
                  for t in self.geometry.hierarchy()}
        def was_split(tile):
            level, x, y = tile
            return any(p[0] > level and p[1] >> (p[0]-level) == x and p[2] >> (p[0]-level) == y for p in previous)
        def visit(tile):
            b = bounds[tile]["bound_px"]
            split = (self.pinned(tile, view, request) or b is None or b > request["target_error_px"] or
                     (was_split(tile) and b > request["merge_ratio"]*request["target_error_px"]))
            if tile[0] < self.geometry.max_level and split:
                for child in old.children(tile):
                    visit(child)
            else:
                selected.add(tile)
        visit((0, 0, 0))
        while True:
            splits = {a for a in selected for b in selected if a[0]+1 < b[0] and self.geometry.adjacent(a, b)}
            if not splits:
                return sorted(selected, key=old.tile_order)
            for tile in sorted(splits, key=old.tile_order):
                selected.remove(tile)
                for child in old.children(tile):
                    visit(child)

    def evaluate(self, keys, view, request, errors):
        validate_view(view)
        validate_policy(self.source, request, self.geometry)
        tiles = partition(self.geometry, keys)
        records = [self.bound(t, errors[old.key_of(t)][self.geometry.mask(t, tiles)], view, request["target_error_px"])
                   for t in tiles]
        unbounded = [r for r in records if r["bound_px"] is None]
        maximum = None if unbounded else max(r["bound_px"] for r in records)
        worst = unbounded[0] if unbounded else next(r for r in records if r["bound_px"] == maximum)
        return dict(leaf_keys=keys, leaves=records, bound_px=maximum, worst_leaf=worst["key"],
                    within_budget=all(r["within_budget"] for r in records),
                    resolution_limited=any(r["resolution_limited"] for r in records),
                    pin_satisfied=all(t[0] == self.geometry.max_level or not self.pinned(t, view, request) for t in tiles))


class ForcedPartition(old.GeometryOracle):
    """Reuse the frozen phase-four geometry audit without changing its module."""
    def __init__(self, geometry, tiles):
        self.__dict__ = geometry.__dict__.copy()
        self.tiles = tiles

    def expected_selection(self, request, recorded_bounds):
        return self.tiles


def validate_partition_mesh(document, oracle, keys):
    require(document["request"] == dict(selection="partition", max_error_m=0, pin_east_m=0,
            pin_north_m=0, pin_radius_m=0, leaf_keys=keys), "partition request fields")
    require(document["revision_id"] == partition_identity(old.source_identity(oracle.source), keys), "partition revision depends on more than source and keys")
    tiles = partition(oracle.geometry, keys)
    # Only the old request/id envelope is adapted. Original vertices, triangles,
    # hierarchy errors/residuals and ownership still receive the full independent audit.
    adapted = copy.deepcopy(document)
    adapted["request"] = dict(old.REQUEST_DEFAULTS, selection="coarse", max_error_m=0)
    adapted["revision_id"] = old.revision_identity(adapted["source_id"], adapted["request"])
    return old.validate_terrain(adapted, oracle.source, oracle=ForcedPartition(oracle.geometry, tiles))


def compare_record(actual, expected, label):
    require(set(expected) <= actual.keys(), label + " omitted required fields")
    for key, expected_value in expected.items():
        value = actual[key]
        if isinstance(expected_value, list):
            require(isinstance(value, list) and len(value) == len(expected_value), label+" "+key+" array shape")
            for a, e in zip(value, expected_value):
                if isinstance(e, str):
                    require(a == e, label+" "+key)
                else:
                    # Upload pads are much smaller than terrain/camera coordinates.
                    tight = key in ("upload_error_m", "quantization_pad_m", "upload_bound_m")
                    near(a, e, label+" "+key, absolute=2e-14 if tight else 2e-9, relative=5e-12)
        elif isinstance(expected_value, bool) or expected_value is None or isinstance(expected_value, str):
            require(type(value) is type(expected_value) and value == expected_value, label+" "+key)
        else:
            near(value, expected_value, label+" "+key, absolute=2e-10, relative=5e-11)


def validate_evaluation(actual, expected):
    require(isinstance(actual["leaves"], list) and len(actual["leaves"]) == len(expected["leaves"]), "evaluation leaf count")
    compare_record({k: v for k, v in actual.items() if k != "leaves"},
                   {k: v for k, v in expected.items() if k != "leaves"}, "evaluation")
    for a, e in zip(actual["leaves"], expected["leaves"]):
        compare_record(a, e, "leaf bound")


def validate_plan(document, source, view, request, *, oracle=None, correspondences=0, exact_keys=None):
    old.finite_tree(document)
    required = {"schema_version", "view_version", "core_version", "source_id", "plan_id", "scope", "view", "policy", "catalog", "selection", "terrain"}
    require(required <= document.keys(), "missing view plan fields")
    require(document["schema_version"] == SCHEMA and document["view_version"] == VIEW_VERSION, "plan version")
    require(isinstance(document["scope"], str) and document["scope"] and isinstance(document["core_version"], str), "plan scope/version")
    require(document["view"] == view and document["policy"] == request, "input view/policy changed")
    validate_view(document["view"])
    oracle = oracle or ViewOracle(source)
    validate_policy(source, request, oracle.geometry)
    source_id = old.source_identity(source)
    require(document["source_id"] == source_id, "plan source identity")
    require(document["plan_id"] == plan_identity(source_id, view, request), "plan canonical identity")
    expected_catalog = list(oracle.catalog.values())
    require(len(document["catalog"]) == len(expected_catalog), "catalog coverage")
    for a, e in zip(document["catalog"], expected_catalog):
        compare_record(a, e, "catalog")
    keys = document["selection"]["leaf_keys"]
    geometry_audit = validate_partition_mesh(document["terrain"], oracle, keys)
    errors = {r["key"]: r["mask_error_m"] for r in document["terrain"]["hierarchy"]}
    expected_keys = exact_keys or [old.key_of(t) for t in oracle.select(view, request, errors)]
    require(keys == expected_keys, "camera/hysteresis/balance selected the wrong partition")
    evaluation = oracle.evaluate(keys, view, request, errors)
    validate_evaluation(document["selection"], evaluation)
    rows = measure_correspondences(document, oracle, correspondences) if correspondences else []
    return dict(geometry=geometry_audit, selected_leaves=len(keys), within_budget=evaluation["within_budget"],
                resolution_limited=evaluation["resolution_limited"], direct_projection_count=sum(r["displacement_px"] is not None and r["reason"] == "finite" for r in rows),
                max_direct_displacement_px=max((r["displacement_px"] for r in rows if r["displacement_px"] is not None), default=0),
                correspondences=rows)


def measure_correspondences(document, oracle, count):
    mesh = document["terrain"]
    index = old.MeshIndex(mesh)
    by_key = {r["key"]: r for r in document["selection"]["leaves"]}
    rows = []
    for east, north in old.probe_points(mesh, count=count, seed=7821):
        emitted = index.query(east, north)
        original = oracle.geometry.source_query(east, north)["position_m"]
        triangle = mesh["triangles"][emitted["triangle_id"]]
        uploaded_vertices = [upload(mesh["vertices"][node]["position_m"]) for node in triangle]
        uploaded = [math.fsum(w*p[j] for w, p in zip(emitted["barycentric"], uploaded_vertices)) for j in range(3)]
        displacement = correspondence_displacement(document["view"], original, uploaded)
        bound = by_key[emitted["leaf_key"]]
        if bound["reason"] == "behind_near":
            require(displacement is None, "behind-near tile has a visible correspondence")
        elif bound["reason"] == "finite":
            require(displacement is not None and displacement <= bound["bound_px"],
                    f"direct projected correspondence exceeds saved bound: {displacement} > {bound['bound_px']}")
        rows.append(dict(east_m=east, north_m=north, leaf_key=emitted["leaf_key"],
            triangle_index=emitted["triangle_id"], barycentric=emitted["barycentric"],
            source_point_m=original, uploaded_point_m=uploaded, displacement_px=displacement,
            bound_px=bound["bound_px"], reason=bound["reason"]))
    return rows


def fixture(name, n=16, width=32000):
    heights = []
    for j in range(n+1):
        for i in range(n+1):
            if name == "flat":
                z = 0.0
            elif name == "negative":
                z = -20.0
            elif name == "spike":
                z = 800.0 if (i, j) == (3, 5) else (-50.0 if (i, j) == (11, 7) else 0.0)
            elif name == "saddle":
                z = (1 if (i+j)%2 else -1)*3 + .015*i-.023*j
            elif name == "half-ulps":
                z = (1 if (i+j)%2 else -1)*(1048576+.0625)/100
            elif name == "nonmonotone":
                z = 1.0 if (i, j) == (6, 6) else (-1.0 if (i, j) == (5, 6) else 0.0)
            else:
                raise ValueError(name)
            heights.append(z)
    return dict(region_recipe_id="fnv1a64-1847000000000005", snapshot_index=3, time_years=750,
                resolution=n, width_m=width, ground_z_m=heights)


def camera(position=(0, 0, 60000), *, target=(0, 0, 0), focal=1200, width=1920, height=1080):
    forward = [b-a for a, b in zip(position, target)]
    length = math.sqrt(dot(forward, forward))
    forward = [x/length for x in forward]
    reference = [0, 1, 0] if abs(forward[2]) > .999 else [0, 0, 1]
    right = cross(forward, reference)
    length = math.sqrt(dot(right, right))
    right = [x/length for x in right]
    up = cross(right, forward)
    return dict(position_m=list(position), right=right, up=up, forward=forward,
                viewport_width=width, viewport_height=height, focal_x_px=focal, focal_y_px=focal,
                principal_x_px=width/2, principal_y_px=height/2, near_m=.1)


def oracle_mesh(oracle, keys):
    """Synthetic self-test document, explicitly not compiler execution evidence."""
    geometry = oracle.geometry
    tiles = partition(geometry, keys)
    hierarchy, errors = [], {}
    for tile in geometry.hierarchy():
        key = old.key_of(tile)
        raw = geometry.errors(tile)
        values = [0 if value == 0 else value+geometry.margin for value in raw]
        errors[key] = values
        level, x, y = tile
        hierarchy.append(dict(key=key, level=level, x=x, y=y, span=geometry.n >> level,
            step=(geometry.n >> level)//4, parent_key="" if level == 0 else old.key_of((level-1, x//2, y//2)),
            node_ids=geometry.canonical_nodes(tile), parent_residual_m=geometry.parent_residuals(tile),
            mask_error_m=values, max_error_m=max(values)))
    node_triangles, owners, leaves = [], [], []
    for index, tile in enumerate(tiles):
        level, x, y = tile
        mask = geometry.mask(tile, tiles)
        triangles = old.tile_triangles(geometry.n, tile, mask)
        leaves.append(dict(key=old.key_of(tile), level=level, x=x, y=y, span=geometry.n >> level,
            step=(geometry.n >> level)//4, edge_mask=mask, first_triangle=len(node_triangles),
            triangle_count=len(triangles), error_m=errors[old.key_of(tile)][mask]))
        node_triangles.extend(triangles)
        owners.extend([index]*len(triangles))
    nodes = sorted({n for t in node_triangles for n in t})
    lookup = {n: i for i, n in enumerate(nodes)}
    return dict(schema_version=old.SCHEMA, topology_version=old.TOPOLOGY, core_version="independent-self-test",
        source_id=old.source_identity(oracle.source), revision_id=partition_identity(old.source_identity(oracle.source), keys),
        scope=old.SCOPE, source=oracle.source, request=dict(selection="partition", max_error_m=0, pin_east_m=0,
            pin_north_m=0, pin_radius_m=0, leaf_keys=keys), error_margin_m=geometry.margin,
        max_error_m=max(r["error_m"] for r in leaves), max_level=geometry.max_level, hierarchy=hierarchy,
        vertices=[dict(node_id=n, grid=list(geometry.xy[n]), position_m=oracle.points[n]) for n in nodes],
        triangles=[[lookup[n] for n in t] for t in node_triangles], triangle_tiles=owners, leaves=leaves)


def self_test():
    checks = {}
    source = fixture("flat", width=41943.0425)
    oracle = ViewOracle(source)
    view, request = camera(), policy()
    mesh = oracle_mesh(oracle, ["L0-X0-Y0"])
    errors = {r["key"]: r["mask_error_m"] for r in mesh["hierarchy"]}
    root = oracle.catalog["L0-X0-Y0"]
    checks["arbitrary-width-xy-quantization-positive"] = root["upload_error_m"][0] > 0 and root["upload_error_m"][1] > 0
    checks["positive-quantization-pads-even-zero-height"] = all(q > raw for q, raw in zip(root["upload_bound_m"], root["upload_error_m"]))
    half = (1048576+.0625)/100
    checks["positive-negative-half-ulp-ties"] = float32(100*half) == 1048576 and float32(-100*half) == -1048576
    off_axis = dict(camera((0, 0, 0), target=(0, 0, 1), focal=1000), right=[1, 0, 0], up=[0, -1, 0], forward=[0, 0, 1])
    displacement = correspondence_displacement(off_axis, [1000, 0, 1000], [1000, 0, 999])
    checks["off-axis-naive-bound-is-false"] = displacement > 1 and math.isclose(displacement, 1000/999, rel_tol=1e-14)
    check_view = dict(view, position_m=[0, 0, -.5], forward=[0, 0, -1], right=[1, 0, 0], up=[0, 1, 0], near_m=1)
    checks["entirely-behind-near-is-zero"] = oracle.bound((0, 0, 0), 0, check_view, 1)["reason"] == "behind_near"
    check_view["position_m"] = [0, 0, 1]
    checks["near-equality-is-unbounded"] = oracle.bound((0, 0, 0), 0, check_view, 1)["bound_px"] is None
    check_view["position_m"] = [0, 0, .0002]
    check_view["near_m"] = .0001
    floor_selection = oracle.select(check_view, policy(target=.01), errors)
    floor_evaluation = oracle.evaluate([old.key_of(t) for t in floor_selection], check_view, policy(target=.01), errors)
    checks["zero-geometric-error-can-be-resolution-limited"] = floor_evaluation["resolution_limited"] and not floor_evaluation["within_budget"]
    coarse_evaluation = oracle.evaluate(["L0-X0-Y0"], check_view, policy(target=.01), errors)
    checks["unmet-coarse-is-not-a-finest-resolution-claim"] = not coarse_evaluation["within_budget"] and not coarse_evaluation["resolution_limited"]
    history = [old.key_of(t) for t in oracle.geometry.hierarchy() if t[0] == oracle.geometry.max_level]
    checks["complete-previous-partition-valid"] = len(validate_policy(source, policy(previous=history, source_id=old.source_identity(source)))) == len(history)
    rejected = 0
    for keys in (["L00-X0-Y0"], ["L0-X0-Y0", "L1-X0-Y0"], history[:-1], history[::-1], history+[history[0]]):
        try:
            partition(oracle.geometry, keys)
        except AssertionError:
            rejected += 1
    checks["partition-spelling-overlap-hole-order-duplicate-rejections"] = rejected == 5
    shifted = dict(view, principal_x_px=view["principal_x_px"]+31)
    checks["principal-shift-keeps-geometry-not-plan-id"] = (plan_identity(old.source_identity(source), shifted, request) !=
        plan_identity(old.source_identity(source), view, request) and oracle.select(view, request, errors) == oracle.select(shifted, request, errors))
    selection = oracle.evaluate(["L0-X0-Y0"], view, request, errors)
    doc = dict(schema_version=SCHEMA, view_version=VIEW_VERSION, core_version="independent-self-test",
        source_id=old.source_identity(source), plan_id=plan_identity(old.source_identity(source), view, request),
        scope="independent synthetic oracle fixture; no compiler execution", view=view, policy=request,
        catalog=list(oracle.catalog.values()), selection=selection, terrain=mesh)
    audit = validate_plan(doc, source, view, request, oracle=oracle, correspondences=400)
    checks["direct-projection-synthetic-correspondences-bounded"] = audit["direct_projection_count"] == 400
    mutated = copy.deepcopy(doc)
    mutated["catalog"][0]["upload_bound_m"][0] = 0
    try:
        validate_plan(mutated, source, view, request, oracle=oracle)
        checks["omitted-xy-quantization-rejected"] = False
    except AssertionError:
        checks["omitted-xy-quantization-rejected"] = True
    sparse = ViewOracle(fixture("nonmonotone", n=32))
    sparse_view = camera((1000, -10000, 32000))
    sparse_errors = {old.key_of(t): [0 if e == 0 else e+sparse.geometry.margin for e in sparse.geometry.errors(t)]
                     for t in sparse.geometry.hierarchy()}
    sparse_request = policy(target=.03, pin=1)
    sparse_keys = [old.key_of(t) for t in sparse.select(sparse_view, sparse_request, sparse_errors)]
    parent_bound = sparse.bound((1, 0, 0), max(sparse_errors["L1-X0-Y0"]), sparse_view, .03)["bound_px"]
    child_bound = sparse.bound((2, 0, 0), max(sparse_errors["L2-X0-Y0"]), sparse_view, .03)["bound_px"]
    checks["balancing-rechecks-larger-projected-child-bound"] = parent_bound < .03 < child_bound and "L2-X0-Y0" not in sparse_keys
    require(all(checks.values()), "independent self-test failed: " + str(checks))
    return dict(status="pass", checks=checks, direct_synthetic_correspondences=400,
                off_axis_displacement_px=displacement, compiler_executed=False, new_implementation_read=False)


class Runner:
    def __init__(self, binary, output, api_probe=None):
        self.binary = binary.resolve()
        self.api_probe = api_probe.resolve() if api_probe else None
        self.output = output.resolve()
        require(not self.output.exists(), "use a fresh output directory; preserved runs cannot be overwritten")
        self.output.mkdir(parents=True)
        self.checks, self.artifacts, self.planted = [], {}, []
        self.started, self.projected = time.monotonic(), 0
        self.api_projection_count, self.api_invariant_count = 0, 0

    def save(self, name, value):
        data = value if isinstance(value, bytes) else (value.encode() if isinstance(value, str) else
            (json.dumps(value, indent=2, allow_nan=False)+"\n").encode())
        path = self.output/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        self.artifacts[name] = old.sha256(data)
        return path

    def check(self, identity, fn):
        try:
            value = fn()
            self.checks.append(dict(id=identity, passed=True, detail=value))
            return value
        except Exception as error:
            self.checks.append(dict(id=identity, passed=False, error=f"{type(error).__name__}: {error}"))
            return None

    def invoke(self, name, source, view, request, *, oracle, count=600, exact_keys=None):
        source_path = self.save(name+".source", old.source_text(source))
        view_path = self.save(name+".view", view_text(old.source_identity(source), view, request))
        before = old.sha256(source_path.read_bytes()), old.sha256(view_path.read_bytes())
        result = subprocess.run([str(self.binary), "compile-terrain-view", "--source", str(source_path), "--view", str(view_path)],
                                capture_output=True, timeout=30, check=False)
        self.save(name+"-stdout.json", result.stdout)
        self.save(name+"-stderr.txt", result.stderr)
        require(result.returncode == 0 and not result.stderr, "view CLI failed: "+result.stderr.decode(errors="replace"))
        require(len(result.stdout) <= 8*1024*1024 and result.stdout.endswith(b"\n"), "plan byte limit/newline")
        document = old.parse_json(result.stdout)
        audit = validate_plan(document, source, view, request, oracle=oracle, correspondences=count, exact_keys=exact_keys)
        rows = audit.pop("correspondences")
        self.projected += audit["direct_projection_count"]
        self.save(name+"-correspondences.json", rows)
        require(before == (old.sha256(source_path.read_bytes()), old.sha256(view_path.read_bytes())), "CLI mutated source/view input")
        return document, audit

    def build_probe(self, source_root):
        source_root = source_root.resolve()
        library = self.binary.parent/"libplanet_core.a"
        harness = Path(__file__).with_name("terrain-view-api-probe.cpp").resolve()
        executable = self.output/"terrain-view-api-probe"
        platform_flags = ["-mmacosx-version-min=14.0"] if sys.platform == "darwin" else []
        command = ["c++", "-std=c++20", "-ffp-contract=off"] + platform_flags + ["-I"+str(source_root/"core/include"),
                   str(harness), str(library), "-o", str(executable)]
        result = subprocess.run(command, capture_output=True, timeout=60, check=False)
        self.save("api-build-stdout.txt", result.stdout)
        self.save("api-build-stderr.txt", result.stderr)
        require(result.returncode == 0, "independent public API adapter compile failed")
        self.api_probe = executable
        self.artifacts[executable.name] = old.sha256(executable.read_bytes())
        source_files = [source_root/"CMakeLists.txt"] + sorted((source_root/"core").rglob("*.cpp")) + sorted((source_root/"core").rglob("*.hpp"))
        provenance = dict(command=command, library_path=str(library), library_sha256=old.sha256(library.read_bytes()),
            harness_sha256=old.sha256(harness.read_bytes()), executable_sha256=old.sha256(executable.read_bytes()),
            source_root=str(source_root), source_hashes={str(path.relative_to(source_root)):old.sha256(path.read_bytes()) for path in source_files},
            expected_math="preimplementation oracle freeze 6f6b4cc; adapter contains no expected projection or partition algorithm")
        self.save("api-build-provenance.json", provenance)
        return provenance


def exercise(runner):
    sources = {name: fixture(name) for name in ("flat", "spike", "saddle", "half-ulps")}
    sources["xy-plane"] = fixture("flat", width=41943.0425)
    sources["nonmonotone"] = fixture("nonmonotone", n=32)
    sources["maximum-grid"] = fixture("negative", n=64)
    oracles = {name: ViewOracle(source) for name, source in sources.items()}
    cases = []
    for name in ("flat", "xy-plane", "spike", "saddle", "half-ulps"):
        cases += [(name+"-top", name, camera(), policy()),
                  (name+"-oblique", name, camera((18000, -35000, 50000)), policy()),
                  (name+"-far-off-axis", name, camera((200000, -100000, 180000), target=(150000, 0, 0)), policy(target=3))]
    cases += [("aspect-focal", "spike", dict(camera((10000, -18000, 45000), width=800, height=1600),
                 focal_x_px=650, focal_y_px=2400), policy()),
              ("principal-offset", "spike", dict(camera(), principal_x_px=-4000, principal_y_px=3000), policy()),
              ("maximum-grid", "maximum-grid", camera(), policy()),
              ("nonmonotone-pin", "nonmonotone", camera((1000, -10000, 32000)), policy(target=.03, pin=1)),
              ("outside-pin", "spike", camera((17000, 0, 50000)), policy(pin=2000)),
              ("outside-disjoint-pin", "spike", camera((50000, 0, 50000)), policy(pin=1000)),
              ("whole-domain-pin", "flat", camera(), policy(pin=32000)),
              ("negative-height-half-ulp", "half-ulps", camera((0, 0, 25000)), policy(target=.01)),
              ("behind-near", "flat", dict(camera(), position_m=[0, 0, -100]), policy()),
              ("near-equality", "flat", dict(camera(), position_m=[0, 0, 1], near_m=1), policy()),
              ("near-intersection", "spike", dict(camera(), position_m=[0, 0, 400], near_m=1), policy()),
              ("finest-unmet-upload-floor", "xy-plane", dict(camera(), position_m=[0, 0, .0002], near_m=.0001), policy(target=.01))]
    documents = {}
    for label, name, view, request in cases:
        def run(label=label, name=name, view=view, request=request):
            doc, audit = runner.invoke(label, sources[name], view, request, oracle=oracles[name])
            documents[label] = (doc, name, view, request)
            return audit
        runner.check("plan-"+label, run)
    if "spike-top" in documents and "principal-offset" in documents:
        def principal():
            a, b = documents["spike-top"][0], documents["principal-offset"][0]
            require(a["terrain"]["revision_id"] == b["terrain"]["revision_id"] and a["plan_id"] != b["plan_id"],
                    "principal point changed geometry or failed to change plan identity")
            return dict(geometry_id=a["terrain"]["revision_id"], plan_ids=[a["plan_id"], b["plan_id"]])
        runner.check("identity-principal-metadata-not-geometry", principal)
    if "flat-top" in documents:
        doc, name, view, request = documents["flat-top"]
        def replay():
            repeated, _ = runner.invoke("replay", sources[name], view, request, oracle=oracles[name], count=0)
            require(repeated == doc and (runner.output/"replay-stdout.json").read_bytes() ==
                    (runner.output/"flat-top-stdout.json").read_bytes(), "immutable replay differs")
            return dict(byte_equal=True)
        runner.check("identity-exact-replay", replay)
    if "spike-top" in documents:
        def hysteresis():
            source, oracle, view = sources["spike"], oracles["spike"], camera()
            base, _ = runner.invoke("threshold-reference", source, view, policy(target=64), oracle=oracle, count=0)
            require(base["selection"]["leaf_keys"] == ["L0-X0-Y0"], "hysteresis fixture root not selected")
            bound = base["selection"]["bound_px"]
            require(.01 <= bound*2 <= 64, "hysteresis fixture threshold outside contract")
            previous = [old.key_of(t) for t in oracle.geometry.hierarchy() if t[0] == oracle.geometry.max_level]
            ids = {}
            for label, multiplier in (("equal", 2), ("retain", 2*(1-1e-5)), ("release", 2*(1+1e-5))):
                request = policy(target=bound*multiplier, merge=.5, previous=previous, source_id=old.source_identity(source))
                # The exact equality target uses the independently validated serialized
                # bound from the same view; multiplication by two/.5 is exact binary64.
                plan, _ = runner.invoke("hysteresis-"+label, source, view, request, oracle=oracle, count=0,
                                        exact_keys=["L0-X0-Y0"] if label == "equal" else None)
                ids[label] = plan["selection"]["leaf_keys"]
            require(ids["equal"] == ids["release"] == ["L0-X0-Y0"] and len(ids["retain"]) > 1,
                    "hysteresis threshold/equality semantics")
            return dict(root_bound_px=bound, partitions=ids)
        runner.check("hysteresis-equality-retain-release", hysteresis)
    plant_defects(runner, documents, sources, oracles)
    invalid_cli(runner, fixture("flat", n=32))
    for preset in ("coarse", "mixed", "finest", "error"):
        def legacy(preset=preset):
            source = sources["flat"]
            path = runner.save("legacy-"+preset+".source", old.source_text(source))
            result = subprocess.run([str(runner.binary), "compile-terrain", "--source", str(path), "--selection", preset],
                                    capture_output=True, timeout=30, check=False)
            runner.save("legacy-"+preset+".json", result.stdout)
            require(result.returncode == 0 and not result.stderr, "legacy terrain preset failed")
            doc = old.parse_json(result.stdout)
            require("leaf_keys" not in doc["request"], "legacy request shape changed")
            old.validate_terrain(doc, source, dict(old.REQUEST_DEFAULTS, selection=preset), oracle=oracles["flat"].geometry)
            return dict(revision_id=doc["revision_id"], request=doc["request"], old_encoding_preserved=True)
        runner.check("legacy-preset-"+preset, legacy)
    def count():
        require(runner.projected >= 10000, "fewer than 10000 finite directly projected bounded correspondences")
        return dict(independent_projected_correspondences=runner.projected, actual_native_observations=False)
    runner.check("direct-projection-minimum-coverage", count)
    if runner.api_probe:
        public_api_checks(runner, documents, sources, oracles)


def public_api_checks(runner, documents, sources, oracles):
    """Post-freeze thin API adapter; all expected projection/evaluation math above is frozen."""
    def invariants():
        result = subprocess.run([str(runner.api_probe), "invariants", str(runner.output/"spike-top.source"),
                                 str(runner.output/"spike-top.view")], capture_output=True, timeout=60, check=False)
        runner.save("api-invariants-stdout.json", result.stdout)
        runner.save("api-invariants-stderr.txt", result.stderr)
        require(result.returncode == 0 and not result.stderr, "API invariant driver failed")
        doc = old.parse_json(result.stdout)
        require(len(doc["checks"]) >= 48 and all(value is True for value in doc["checks"].values()),
                "public API invariant rejected: " + str([key for key, value in doc["checks"].items() if value is not True]))
        require(doc["source_unchanged"] is True, "API mutated source")
        runner.api_invariant_count = len(doc["checks"])
        return doc
    runner.check("public-api-invariants", invariants)
    for label, committed in (("spike-top", "coarse"), ("spike-oblique", "finest"),
                             ("aspect-focal", "coarse"), ("principal-offset", "coarse"),
                             ("near-equality", "coarse"), ("finest-unmet-upload-floor", "finest"),
                             ("outside-pin", "coarse"), ("behind-near", "coarse")):
        if label not in documents:
            continue
        def sample(label=label, committed=committed):
            doc, source_name, view, request = documents[label]
            oracle = oracles[source_name]
            keys = (["L0-X0-Y0"] if committed == "coarse" else
                    [old.key_of(t) for t in oracle.geometry.hierarchy() if t[0] == oracle.geometry.max_level])
            name = "api-"+label+"-"+committed
            key_path = runner.save(name+".keys", "\n".join(keys)+"\n")
            points = oracle.points[::max(1, len(oracle.points)//180)]
            points += [[view["position_m"][j]+view["forward"][j]*depth for j in range(3)]
                       for depth in (-1, 0, view["near_m"]*.999, view["near_m"], view["near_m"]*1.001, 1e7)]
            point_path = runner.save(name+".points", "".join(" ".join(format(x, ".17g") for x in p)+"\n" for p in points))
            result = subprocess.run([str(runner.api_probe), "sample", str(runner.output/(label+".source")),
                    str(runner.output/(label+".view")), str(key_path), str(point_path)], capture_output=True, timeout=30, check=False)
            runner.save(name+"-stdout.jsonl", result.stdout)
            runner.save(name+"-stderr.txt", result.stderr)
            require(result.returncode == 0 and not result.stderr, "API sample driver failed")
            rows = [old.parse_json(line) for line in result.stdout.splitlines()]
            require(len(rows) == len(points)+3, "API result coverage")
            require(rows[0]["kind"] == "evaluation" and rows[1]["kind"] == "decision", "API result order")
            errors = {r["key"]: r["mask_error_m"] for r in doc["terrain"]["hierarchy"]}
            expected = oracle.evaluate(keys, view, request, errors)
            validate_evaluation(rows[0]["data"], expected)
            require(rows[1]["plan_id"] == doc["plan_id"] and rows[1]["geometry_revision_id"] == doc["terrain"]["revision_id"], "cheap decision identity")
            validate_evaluation(rows[1]["data"], doc["selection"])
            for row, point in zip(rows[2:-1], points):
                require(row["kind"] == "projection" and row["point_m"] == point, "API point preservation")
                expected_pixel = project_point(view, point)
                if expected_pixel is None:
                    require(row["pixel"] is None, "near/behind public point projection should be null")
                else:
                    require(isinstance(row["pixel"], list) and len(row["pixel"]) == 2, "projection pixel shape")
                    for actual, value in zip(row["pixel"], expected_pixel):
                        near(actual, value, "public API ideal pinhole projection", absolute=2e-7, relative=2e-12)
            require(rows[-1] == dict(kind="summary", count=len(points), source_unchanged=True), "API source mutation or coverage")
            runner.api_projection_count += len(points)
            return dict(committed_leaf_keys=keys, current_evaluation=expected, projected_points=len(points), source_unchanged=True)
        runner.check("public-api-current-"+label+"-"+committed, sample)


def plant_defects(runner, documents, sources, oracles):
    mutations = [
        ("omitted-xy-upload", "xy-plane-top", lambda d: d["catalog"][0]["upload_bound_m"].__setitem__(0, 0)),
        ("omitted-quantization-pad", "flat-top", lambda d: d["catalog"][0]["quantization_pad_m"].__setitem__(2, 0)),
        ("coarse-node-only-aabb", "spike-top", lambda d: d["catalog"][0]["source_max_m"].__setitem__(2, 0)),
        ("understated-off-axis-bound", "spike-oblique", lambda d: d["selection"]["leaves"][0].__setitem__("bound_px", 0)),
        ("wrong-projection-factor", "spike-oblique", lambda d: d["selection"]["leaves"][0]["projection_factors_px"].__setitem__(2, 0)),
        ("nearest-depth-clamp", "near-equality", lambda d: d["selection"]["leaves"][0].update(bound_px=0, reason="finite", within_budget=True)),
        ("false-finest-ready", "finest-unmet-upload-floor", lambda d: d["selection"].update(within_budget=True, resolution_limited=False)),
        ("wrong-basis", "flat-top", lambda d: d["view"]["forward"].__setitem__(2, 1)),
        ("wrong-source", "flat-top", lambda d: d.__setitem__("source_id", "fnv1a64-0000000000000000")),
        ("stale-previous-source", "flat-top", lambda d: d["policy"].update(previous_source_id="fnv1a64-0000000000000000", previous_leaf_keys=["L0-X0-Y0"])),
        ("geometry-tied-to-camera", "flat-top", lambda d: d["terrain"].__setitem__("revision_id", d["plan_id"])),
        ("partition-missing-face", "spike-top", lambda d: d["terrain"]["triangles"].pop()),
        ("partition-duplicate-key", "spike-top", lambda d: d["terrain"]["request"]["leaf_keys"].append(d["terrain"]["request"]["leaf_keys"][0])),
        ("partition-hidden-policy", "flat-top", lambda d: d["terrain"]["request"].__setitem__("max_error_m", 10)),
        ("false-pin-satisfied", "outside-pin", lambda d: d["selection"].__setitem__("pin_satisfied", False)),
        ("wrong-worst-leaf", "flat-top", lambda d: d["selection"].__setitem__("worst_leaf", "L1-X0-Y0")),
    ]
    for identity, label, mutate in mutations:
        if label not in documents:
            continue
        original, source_name, view, request = documents[label]
        def run(identity=identity, original=original, source_name=source_name, view=view, request=request, mutate=mutate):
            changed = copy.deepcopy(original)
            mutate(changed)
            name = "corrupt-"+identity+".json"
            runner.save(name, changed)
            try:
                validate_plan(changed, sources[source_name], view, request, oracle=oracles[source_name])
            except (AssertionError, KeyError, IndexError, TypeError) as error:
                row = dict(id=identity, detected=True, file=name, sha256=runner.artifacts[name], diagnostic=str(error))
                runner.planted.append(row)
                return row
            raise AssertionError("planted corruption was accepted: "+identity)
        runner.check("detect-"+identity, run)

    def missed_balance_child():
        doc, name, view, request = documents["nonmonotone-pin"]
        oracle = oracles[name]
        wrong_tiles = [t for t in partition(oracle.geometry, doc["selection"]["leaf_keys"])
                       if not (t[0] > 2 and t[1] >> (t[0]-2) == 0 and t[2] >> (t[0]-2) == 0)]
        wrong_tiles.append((2, 0, 0))
        wrong_keys = [old.key_of(t) for t in sorted(wrong_tiles, key=old.tile_order)]
        partition(oracle.geometry, wrong_keys)  # The trap must still cover and balance.
        changed = copy.deepcopy(doc)
        changed["terrain"] = oracle_mesh(oracle, wrong_keys)
        errors = {row["key"]:row["mask_error_m"] for row in changed["terrain"]["hierarchy"]}
        changed["selection"] = oracle.evaluate(wrong_keys, view, request, errors)
        runner.save("corrupt-skipped-balance-child-predicates.json", changed)
        try:
            validate_plan(changed, sources[name], view, request, oracle=oracle)
        except AssertionError as error:
            require("wrong partition" in str(error), "trap rejected for incidental geometry defect: "+str(error))
            runner.planted.append("skipped-balance-child-predicates")
            return dict(detected=True, reason=str(error), still_complete_and_balanced=True)
        raise AssertionError("skipped balance-child predicates accepted")
    if "nonmonotone-pin" in documents:
        runner.check("detect-skipped-balance-child-predicates", missed_balance_child)


def invalid_cli(runner, source):
    source_path = runner.save("invalid-base.source", old.source_text(source))
    valid = view_text(old.source_identity(source), camera(), policy())
    invalid_views = {
        "trailing-token": valid+"extra\n", "short-view": "\n".join(valid.splitlines()[:-1])+"\n",
        "nonfinite": valid.replace("60000", "nan", 1), "wrong-source": valid.replace(old.source_identity(source), "fnv1a64-0000000000000000", 1),
        "bad-magic": valid.replace(SCHEMA, "planet-terrain-view-v0"),
        "oversize": valid + " "*65537,
    }
    for label, changed in (("wrong-handedness", dict(camera(), forward=[0, 0, 1])),
                           ("nonunit", dict(camera(), right=[2, 0, 0])),
                           ("bad-focal", dict(camera(), focal_x_px=0)),
                           ("bad-viewport", dict(camera(), viewport_width=63)),
                           ("bad-near", dict(camera(), near_m=0)),
                           ("large-position", dict(camera(), position_m=[1e9, 0, 60000]))):
        invalid_views[label] = view_text(old.source_identity(source), changed, policy())
    for label, request in (("zero-budget", policy(target=0)), ("bad-merge", policy(merge=1)),
                           ("negative-pin", policy(pin=-1)), ("wrong-previous", policy(previous=["L0-X0-Y0"], source_id="fnv1a64-0000000000000000")),
                           ("previous-overlap", policy(previous=["L0-X0-Y0", "L1-X0-Y0"], source_id=old.source_identity(source))),
                           ("previous-hole", policy(previous=["L1-X0-Y0"], source_id=old.source_identity(source))),
                           ("previous-spelling", policy(previous=["L00-X0-Y0"], source_id=old.source_identity(source)))):
        invalid_views[label] = view_text(old.source_identity(source), camera(), request)
    unsorted = ["L1-X1-Y0", "L1-X0-Y0", "L1-X0-Y1", "L1-X1-Y1"]
    unbalanced = [(1, 1, 0), (1, 0, 1), (1, 1, 1), (2, 0, 0), (2, 1, 0), (2, 0, 1)] + old.children((2, 1, 1))
    for label, keys in (("previous-unsorted", unsorted), ("previous-duplicate", ["L0-X0-Y0", "L0-X0-Y0"]),
                        ("previous-unbalanced", [old.key_of(t) for t in sorted(unbalanced, key=old.tile_order)])):
        invalid_views[label] = view_text(old.source_identity(source), camera(), policy(previous=keys, source_id=old.source_identity(source)))
    for label, text in invalid_views.items():
        def run(label=label, text=text):
            path = runner.save("invalid-"+label+".view", text)
            result = subprocess.run([str(runner.binary), "compile-terrain-view", "--source", str(source_path), "--view", str(path)],
                                    capture_output=True, timeout=30, check=False)
            runner.save("invalid-"+label+"-response.json", dict(returncode=result.returncode,
                stdout=result.stdout.decode(errors="replace"), stderr=result.stderr.decode(errors="replace")))
            require(result.returncode != 0 and not result.stdout and result.stderr, "invalid view accepted or partial JSON exposed")
            return dict(returncode=result.returncode)
        runner.check("reject-"+label, run)
    view_path = runner.save("valid-base.view", valid)
    base = ["compile-terrain-view", "--source", str(source_path), "--view", str(view_path)]
    for label, arguments in (("unknown-option", base+["--unexpected", "1"]), ("duplicate-option", base+["--view", str(view_path)]),
                             ("missing-value", base+["--source"]), ("missing-view", base[:3]), ("positional", base+["extra"])):
        def run(label=label, arguments=arguments):
            result = subprocess.run([str(runner.binary)]+arguments, capture_output=True, timeout=30, check=False)
            runner.save("invalid-"+label+"-response.json", dict(returncode=result.returncode,
                stdout=result.stdout.decode(errors="replace"), stderr=result.stderr.decode(errors="replace")))
            require(result.returncode != 0 and not result.stdout and result.stderr, "invalid CLI options accepted")
            return dict(returncode=result.returncode)
        runner.check("reject-"+label, run)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--api-probe", type=Path, help="post-freeze thin public-header API executable")
    parser.add_argument("--source-root", type=Path, help="build and retain the API adapter against this public source root and the CLI's adjacent static library")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        print(json.dumps(self_test(), allow_nan=False))
        return 0
    if args.binary is None or args.output is None:
        parser.error("--binary and --output are required")
    runner = Runner(args.binary, args.output, args.api_probe)
    runner.save("oracle-source.py", Path(__file__).read_bytes())
    if args.source_root:
        runner.check("public-api-adapter-build", lambda: runner.build_probe(args.source_root))
    if runner.api_probe:
        runner.save("api-probe-source.cpp", Path(__file__).with_name("terrain-view-api-probe.cpp").read_bytes())
    runner.save("frozen-inputs.json", dict(binary_path=str(runner.binary), binary_sha256=old.sha256(runner.binary.read_bytes()),
        oracle_sha256=old.sha256(Path(__file__).read_bytes()), phase4_oracle_sha256=old.sha256(Path(old.__file__).read_bytes()),
        authored_from="VIEW-CONTRACT.md before new implementation access", native_observations_tested=False,
        api_probe_path=str(runner.api_probe) if runner.api_probe else None,
        api_probe_sha256=old.sha256(runner.api_probe.read_bytes()) if runner.api_probe else None,
        api_probe_source_sha256=old.sha256(Path(__file__).with_name("terrain-view-api-probe.cpp").read_bytes()) if runner.api_probe else None))
    runner.check("independent-self-test", self_test)
    exercise(runner)
    def stable_inputs():
        saved = old.parse_json((runner.output/"frozen-inputs.json").read_bytes())
        require(old.sha256(runner.binary.read_bytes()) == saved["binary_sha256"], "CLI changed during independent run")
        require(old.sha256(Path(__file__).read_bytes()) == saved["oracle_sha256"], "oracle changed during independent run")
        require(old.sha256(Path(old.__file__).read_bytes()) == saved["phase4_oracle_sha256"], "geometry oracle changed during run")
        if runner.api_probe:
            require(old.sha256(runner.api_probe.read_bytes()) == saved["api_probe_sha256"], "API executable changed during run")
        if (runner.output/"api-build-provenance.json").exists():
            provenance = old.parse_json((runner.output/"api-build-provenance.json").read_bytes())
            require(old.sha256(Path(provenance["library_path"]).read_bytes()) == provenance["library_sha256"], "API library changed during run")
            for name, digest in provenance["source_hashes"].items():
                require(old.sha256((Path(provenance["source_root"])/name).read_bytes()) == digest, "production source changed during run: "+name)
        return dict(binary_and_oracle_unchanged=True, compiled_library_and_sources_unchanged=bool(args.source_root))
    runner.check("retained-run-inputs-stable", stable_inputs)
    passed = sum(row["passed"] for row in runner.checks)
    report = dict(status="pass" if passed == len(runner.checks) else "fail", passed=passed == len(runner.checks),
        generated_at=datetime.now(timezone.utc).isoformat(), checks=runner.checks,
        summary=dict(passed=passed, failed=len(runner.checks)-passed, total=len(runner.checks),
                     detected_corruptions=len(runner.planted), independent_projected_correspondences=runner.projected,
                     public_api_invariants=runner.api_invariant_count, public_api_projected_points=runner.api_projection_count),
        planted_defects=runner.planted, artifacts=runner.artifacts.copy(), elapsed_seconds=time.monotonic()-runner.started,
        limits="Portable ideal pinhole correspondence and partition audit; no real engine render submission, collision, GPU image or temporal acceptance.")
    runner.save("report.json", report)
    print(json.dumps(dict(status=report["status"], summary=report["summary"], report=str(runner.output/"report.json"))))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
