#!/usr/bin/env python3
"""Independent contract-first terrain hierarchy and executable audit.

The oracle uses polygon clipping to form an overlay of source and emitted
triangles. It does not import the compiler, native host, or production geometry
code. Native callers may reuse GeometryOracle, MeshIndex, probe_points,
validate_terrain, and compare_native_probe. An engine collision response must be
supplied by the caller; this module never fabricates one.
"""
from __future__ import annotations

import argparse
import copy
from collections import defaultdict
from datetime import datetime, timezone
from functools import lru_cache
import hashlib
import json
import math
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import time
from typing import Any

SCHEMA = "planet-terrain-v1"
TOPOLOGY = "regional-quadtree-stitch-v1"
SCOPE = "bounded regional source approximation; no added physical detail"
ID_PATTERN = re.compile(r"fnv1a64-[0-9a-f]{16}\Z")
SOURCE_FIELDS = ("region_recipe_id", "snapshot_index", "time_years", "resolution", "width_m", "ground_z_m")
REQUEST_DEFAULTS = dict(selection="mixed", max_error_m=10, pin_east_m=0, pin_north_m=0, pin_radius_m=0)


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def near(actual: float, expected: float, label: str, absolute: float = 2e-8,
         relative: float = 2e-12) -> None:
    require(isinstance(actual, (int, float)) and not isinstance(actual, bool)
            and math.isfinite(actual), label + " is not finite numeric data")
    require(math.isclose(actual, expected, abs_tol=absolute, rel_tol=relative),
            f"{label}: {actual!r} != {expected!r}")


def finite_tree(value: Any) -> None:
    if isinstance(value, float):
        require(math.isfinite(value), "nonfinite JSON number")
    elif isinstance(value, dict):
        for child in value.values():
            finite_tree(child)
    elif isinstance(value, list):
        for child in value:
            finite_tree(child)


def parse_json(raw: str | bytes) -> dict[str, Any]:
    def unique(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            require(key not in result, "duplicate JSON key " + key)
            result[key] = value
        return result
    result = json.loads(raw, object_pairs_hook=unique)
    require(isinstance(result, dict), "JSON envelope must be an object")
    finite_tree(result)
    return result


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def fnv1a(data: bytes) -> str:
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return f"fnv1a64-{value:016x}"


def source_text(source: dict[str, Any]) -> str:
    """Canonical narrow source bytes, as clarified before implementation access."""
    values = "\n".join(g17(v) for v in source["ground_z_m"])
    return ("planet-terrain-source-v1\n" + source["region_recipe_id"] + "\n"
            + f"{source['snapshot_index']} {g17(source['time_years'])} "
            + f"{source['resolution']} {g17(source['width_m'])}\n{values}\n")


def g17(value: float) -> str:
    return "0" if value == 0 else format(float(value), ".17g")


def source_identity(source: dict[str, Any]) -> str:
    return fnv1a(source_text(source).encode())


def revision_identity(source_id: str, request: dict[str, Any]) -> str:
    fields = [source_id, TOPOLOGY, request["selection"]]
    fields.extend(g17(request[field]) for field in ("max_error_m", "pin_east_m", "pin_north_m", "pin_radius_m"))
    return fnv1a(("\n".join(fields)+"\n").encode())


def validate_source(source: dict[str, Any]) -> None:
    require(all(field in source for field in SOURCE_FIELDS), "missing source field")
    require(isinstance(source["region_recipe_id"], str)
            and ID_PATTERN.fullmatch(source["region_recipe_id"]) is not None, "invalid region recipe identity")
    n = source["resolution"]
    require(type(n) is int and n in (16, 32, 64), "invalid source resolution")
    require(type(source["snapshot_index"]) is int and 0 <= source["snapshot_index"] <= 32, "invalid source epoch")
    for field, lo, hi in (("width_m", 8000, 64000), ("time_years", 0, 8000)):
        value = source[field]
        require(type(value) in (int, float) and math.isfinite(value) and lo <= value <= hi, "invalid source " + field)
    heights = source["ground_z_m"]
    require(isinstance(heights, list) and len(heights) == (n + 1)**2, "source height count")
    require(all(type(z) in (int, float) and math.isfinite(z) and -20000 <= z <= 20000 for z in heights), "invalid source height")


def validate_request(request: dict[str, Any], width: float) -> None:
    require(set(REQUEST_DEFAULTS).issubset(request), "incomplete selection request")
    require(request["selection"] in ("coarse", "mixed", "finest", "error"), "invalid selection")
    for field, lo, hi in (("max_error_m", 0, 40000), ("pin_east_m", -width/2, width/2),
                          ("pin_north_m", -width/2, width/2), ("pin_radius_m", 0, width)):
        value = request[field]
        require(type(value) in (int, float) and math.isfinite(value) and lo <= value <= hi, "invalid request " + field)


def cross2(a: tuple[float, float], b: tuple[float, float], c: tuple[float, float]) -> float:
    return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])


def weights(point: tuple[float, float], triangle: list[tuple[float, float]]) -> tuple[float, float, float]:
    a, b, c = triangle
    determinant = cross2(a, b, c)
    require(determinant > 0, "query triangle is not positively oriented")
    wb = cross2(a, point, c) / determinant
    wc = cross2(a, b, point) / determinant
    return 1-wb-wc, wb, wc


def interpolate(point: tuple[float, float], triangle: list[tuple[float, float]],
                heights: list[float]) -> float:
    return math.fsum(a*b for a, b in zip(weights(point, triangle), heights))


def clip_polygon(subject: list[tuple[float, float]], boundary: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """Sutherland-Hodgman triangle intersection, independently implemented."""
    polygon = subject
    for a, b in zip(boundary, boundary[1:] + boundary[:1]):
        result: list[tuple[float, float]] = []
        if not polygon:
            return []
        previous = polygon[-1]
        previous_side = cross2(a, b, previous)
        for point in polygon:
            side = cross2(a, b, point)
            if (side >= 0) != (previous_side >= 0):
                fraction = previous_side / (previous_side-side)
                result.append((previous[0] + fraction*(point[0]-previous[0]),
                               previous[1] + fraction*(point[1]-previous[1])))
            if side >= 0:
                result.append(point)
            previous, previous_side = point, side
        polygon = result
    return polygon


def triangle_pair_error(a: list[tuple[float, float]], az: list[float],
                        b: list[tuple[float, float]], bz: list[float]) -> float:
    intersection = clip_polygon(a, b)
    return max((abs(interpolate(point, a, az) - interpolate(point, b, bz))
                for point in intersection), default=0.0)


def key_of(tile: tuple[int, int, int]) -> str:
    level, x, y = tile
    return f"L{level}-X{x}-Y{y}"


def tile_order(tile: tuple[int, int, int]) -> tuple[int, int, int]:
    return tile[0], tile[2], tile[1]


def children(tile: tuple[int, int, int]) -> list[tuple[int, int, int]]:
    level, x, y = tile
    return [(level+1, 2*x+i, 2*y+j) for j in range(2) for i in range(2)]


@lru_cache(maxsize=None)
def tile_triangles(n: int, tile: tuple[int, int, int], mask: int) -> tuple[tuple[int, int, int], ...]:
    """Contract topology oracle; returned indices are original source node IDs."""
    level, tx, ty = tile
    span = n >> level
    step = span // 4
    require(step > 0 and (step > 1 or mask == 0), "invalid finest stitch mask")
    start_x, start_y = tx*span, ty*span
    node = lambda x, y: y*(n+1)+x
    triangles: list[tuple[int, int, int]] = []
    for j in range(4):
        for i in range(4):
            x, y = start_x+i*step, start_y+j*step
            a, b, c, d = node(x, y), node(x+step, y), node(x, y+step), node(x+step, y+step)
            edges = (j == 0 and mask & 1, i == 3 and mask & 2,
                     j == 3 and mask & 4, i == 0 and mask & 8)
            if not any(edges):
                triangles.extend(((a, b, d), (a, d, c)))
                continue
            midpoint = step // 2
            polygon = [a]
            if edges[0]: polygon.append(node(x+midpoint, y))
            polygon.append(b)
            if edges[1]: polygon.append(node(x+step, y+midpoint))
            polygon.append(d)
            if edges[2]: polygon.append(node(x+midpoint, y+step))
            polygon.append(c)
            if edges[3]: polygon.append(node(x, y+midpoint))
            center = node(x+midpoint, y+midpoint)
            triangles.extend((center, left, right) for left, right in zip(polygon, polygon[1:]+polygon[:1]))
    return tuple(triangles)


class GeometryOracle:
    """Immutable source, independent hierarchy/error/selection reconstruction."""

    def __init__(self, source: dict[str, Any]):
        validate_source(source)
        self.source = copy.deepcopy(source)
        self.n = source["resolution"]
        self.width = source["width_m"]
        self.z = source["ground_z_m"][:]
        self.xy = [(i, j) for j in range(self.n+1) for i in range(self.n+1)]
        self.max_level = int(math.log2(self.n//4))
        self.margin = 1e-8 + 1e-12*max(map(abs, self.z))
        self._errors: dict[tuple[int, int, int], list[float]] = {}
        self._triangle_errors: dict[tuple[int, int, int], float] = {}

    def source_triangles(self, x: int, y: int) -> tuple[tuple[int, int, int], tuple[int, int, int]]:
        a = y*(self.n+1)+x
        return (a, a+1, a+self.n+2), (a, a+self.n+2, a+self.n+1)

    def hierarchy(self) -> list[tuple[int, int, int]]:
        return [(level, x, y) for level in range(self.max_level+1)
                for y in range(1 << level) for x in range(1 << level)]

    def bounds(self, tile: tuple[int, int, int]) -> tuple[int, int, int, int]:
        level, x, y = tile
        span = self.n >> level
        return x*span, y*span, (x+1)*span, (y+1)*span

    def canonical_nodes(self, tile: tuple[int, int, int]) -> list[int]:
        x0, y0, x1, _ = self.bounds(tile)
        step = (x1-x0)//4
        return [(y0+j*step)*(self.n+1) + x0+i*step for j in range(5) for i in range(5)]

    def raw_triangle_error(self, triangle: tuple[int, int, int]) -> float:
        # Cyclic orientation does not change the geometric error.
        canonical = min(triangle, triangle[1:]+triangle[:1], triangle[2:]+triangle[:2])
        if canonical in self._triangle_errors:
            return self._triangle_errors[canonical]
        coordinates = [self.xy[node] for node in triangle]
        elevations = [self.z[node] for node in triangle]
        error = 0.0
        min_x, max_x = min(p[0] for p in coordinates), max(p[0] for p in coordinates)
        min_y, max_y = min(p[1] for p in coordinates), max(p[1] for p in coordinates)
        for y in range(min_y, max_y):
            for x in range(min_x, max_x):
                for original in self.source_triangles(x, y):
                    error = max(error, triangle_pair_error(coordinates, elevations,
                                [self.xy[node] for node in original], [self.z[node] for node in original]))
        self._triangle_errors[canonical] = error
        return error

    def errors(self, tile: tuple[int, int, int]) -> list[float]:
        if tile not in self._errors:
            self._errors[tile] = ([0.0]*16 if tile[0] == self.max_level else
                                 [max(self.raw_triangle_error(t) for t in tile_triangles(self.n, tile, mask))
                                  for mask in range(16)])
        return self._errors[tile]

    def parent_residuals(self, tile: tuple[int, int, int]) -> list[float]:
        if tile[0] == 0:
            return [0.0]*25
        parent = tile[0]-1, tile[1]//2, tile[2]//2
        parent_mesh = tile_triangles(self.n, parent, 0)
        result = []
        for node in self.canonical_nodes(tile):
            point = self.xy[node]
            for triangle in parent_mesh:
                coordinate = [self.xy[i] for i in triangle]
                barycentric = weights(point, coordinate)
                if min(barycentric) >= -1e-12:
                    result.append(self.z[node] - math.fsum(w*self.z[i] for w, i in zip(barycentric, triangle)))
                    break
            else:
                raise AssertionError("independent parent triangulation misses child node")
        return result

    def adjacent(self, a: tuple[int, int, int], b: tuple[int, int, int]) -> bool:
        ax0, ay0, ax1, ay1 = self.bounds(a)
        bx0, by0, bx1, by1 = self.bounds(b)
        return (((ax1 == bx0 or bx1 == ax0) and max(ay0, by0) < min(ay1, by1)) or
                ((ay1 == by0 or by1 == ay0) and max(ax0, bx0) < min(ax1, bx1)))

    def intersects_pin(self, tile: tuple[int, int, int], request: dict[str, Any]) -> bool:
        radius = request["pin_radius_m"]
        if radius == 0:
            return False
        x0, y0, x1, y1 = ((v/self.n-.5)*self.width for v in self.bounds(tile))
        dx = max(x0-request["pin_east_m"], 0, request["pin_east_m"]-x1)
        dy = max(y0-request["pin_north_m"], 0, request["pin_north_m"]-y1)
        return dx*dx + dy*dy <= radius*radius

    def expected_selection(self, request: dict[str, Any], recorded_bounds: dict[str, float]) -> list[tuple[int, int, int]]:
        selection = request["selection"]
        chosen: set[tuple[int, int, int]] = set()
        def visit(tile: tuple[int, int, int]) -> None:
            level, x, y = tile
            refine = (selection == "finest" or (selection == "mixed" and x == 0 and y == 0)
                      or (selection == "error" and recorded_bounds[key_of(tile)] > request["max_error_m"])
                      or self.intersects_pin(tile, request))
            if level < self.max_level and refine:
                for child in children(tile): visit(child)
            else:
                chosen.add(tile)
        visit((0, 0, 0))
        while True:
            split = set()
            ordered = sorted(chosen, key=tile_order)
            for a in ordered:
                for b in ordered:
                    if a[0]+1 < b[0] and self.adjacent(a, b): split.add(a)
            if not split:
                return ordered
            for tile in sorted(split, key=tile_order):
                chosen.remove(tile)
                # Balancing can expose a nonmonotone child bound; apply the full
                # request again, just as for children reached in the first pass.
                for child in children(tile): visit(child)

    def mask(self, tile: tuple[int, int, int], leaves: list[tuple[int, int, int]]) -> int:
        x0, y0, x1, y1 = self.bounds(tile)
        result = 0
        for other in leaves:
            if other[0] <= tile[0]: continue
            a0, b0, a1, b1 = self.bounds(other)
            if max(x0, a0) < min(x1, a1):
                if b1 == y0: result |= 1
                if b0 == y1: result |= 4
            if max(y0, b0) < min(y1, b1):
                if a0 == x1: result |= 2
                if a1 == x0: result |= 8
        return result

    def source_query(self, east_m: float, north_m: float) -> dict[str, Any]:
        require(math.isfinite(east_m) and math.isfinite(north_m)
                and -self.width/2 <= east_m <= self.width/2
                and -self.width/2 <= north_m <= self.width/2, "source query outside domain")
        gx, gy = (east_m/self.width+.5)*self.n, (north_m/self.width+.5)*self.n
        candidates = []
        for y in range(max(0, math.floor(gy)-1), min(self.n-1, math.floor(gy)+1)+1):
            for x in range(max(0, math.floor(gx)-1), min(self.n-1, math.floor(gx)+1)+1):
                for local, triangle in enumerate(self.source_triangles(x, y)):
                    barycentric = weights((gx, gy), [self.xy[node] for node in triangle])
                    if min(barycentric) >= -1e-10:
                        candidates.append((2*(y*self.n+x)+local, triangle, barycentric))
        require(bool(candidates), "independent source query found no face")
        index, triangle, barycentric = min(candidates)
        points = [[(self.xy[node][0]/self.n-.5)*self.width,
                   (self.xy[node][1]/self.n-.5)*self.width, self.z[node]] for node in triangle]
        return dict(triangle_id=index, node_ids=list(triangle), barycentric=list(barycentric),
                    position_m=[east_m, north_m, math.fsum(w*self.z[i] for w, i in zip(barycentric, triangle))],
                    normal_local_unit=normal(points))


def normal(points: list[list[float]]) -> list[float]:
    a, b, c = points
    u, v = [b[i]-a[i] for i in range(3)], [c[i]-a[i] for i in range(3)]
    result = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]
    length = math.sqrt(math.fsum(x*x for x in result))
    require(length > 0, "zero-area 3D face")
    return [x/length for x in result]


class MeshIndex:
    """Spatial index of actual emitted/uploaded triangles, not regenerated LOD."""

    def __init__(self, document: dict[str, Any], positions_m: list[list[float]] | None = None):
        self.document = document
        self.n = document["source"]["resolution"]
        self.width = document["source"]["width_m"]
        self.positions = positions_m or [v["position_m"] for v in document["vertices"]]
        self.grid = [[(p[0]/self.width+.5)*self.n, (p[1]/self.width+.5)*self.n] for p in self.positions]
        self.bins: dict[tuple[int, int], list[int]] = defaultdict(list)
        for index, triangle in enumerate(document["triangles"]):
            points = [self.grid[v] for v in triangle]
            for y in range(max(0, math.floor(min(p[1] for p in points))), min(self.n-1, math.floor(max(p[1] for p in points)))+1):
                for x in range(max(0, math.floor(min(p[0] for p in points))), min(self.n-1, math.floor(max(p[0] for p in points)))+1):
                    self.bins[x, y].append(index)

    def query(self, east_m: float, north_m: float) -> dict[str, Any]:
        require(math.isfinite(east_m) and math.isfinite(north_m)
                and -self.width/2 <= east_m <= self.width/2 and -self.width/2 <= north_m <= self.width/2,
                "emitted query outside domain")
        gx, gy = (east_m/self.width+.5)*self.n, (north_m/self.width+.5)*self.n
        candidates = set()
        for y in range(max(0, math.floor(gy)-1), min(self.n-1, math.floor(gy)+1)+1):
            for x in range(max(0, math.floor(gx)-1), min(self.n-1, math.floor(gx)+1)+1):
                candidates.update(self.bins[x, y])
        for index in sorted(candidates):
            triangle = self.document["triangles"][index]
            barycentric = weights((gx, gy), [self.grid[v] for v in triangle])
            if min(barycentric) < -1e-10: continue
            points = [self.positions[v] for v in triangle]
            return dict(triangle_id=index, leaf_key=self.document["leaves"][self.document["triangle_tiles"][index]]["key"],
                        node_ids=[self.document["vertices"][v]["node_id"] for v in triangle],
                        barycentric=list(barycentric), position_m=[east_m, north_m, math.fsum(w*p[2] for w, p in zip(barycentric, points))],
                        normal_local_unit=normal(points), revision_id=self.document["revision_id"], source_id=self.document["source_id"])
        raise AssertionError("actual emitted geometry has no containing triangle")


def probe_points(document: dict[str, Any], count: int = 12000, seed: int = 1847) -> list[tuple[float, float]]:
    """Distinct stratified probes; a vertex-rich mesh cannot consume the entire quota."""
    n, width = document["source"]["resolution"], document["source"]["width_m"]
    rng = random.Random(seed)
    unique: dict[tuple[float, float], None] = {}
    def add(point: tuple[float, float]) -> None:
        if len(unique) < count:
            gx, gy = point
            unique[((gx/n-.5)*width, (gy/n-.5)*width)] = None
    for corner in ((0, 0), (n, 0), (0, n), (n, n)): add(corner)
    vertices = [tuple(v["grid"]) for v in document["vertices"]]
    rng.shuffle(vertices)
    for point in vertices[:count//8]: add(point)
    incidents: dict[tuple[int, int], set[int]] = defaultdict(set)
    for index, triangle in enumerate(document["triangles"]):
        for a, b in zip(triangle, triangle[1:]+triangle[:1]):
            incidents[tuple(sorted((a, b)))].add(document["triangle_tiles"][index])
    seam_edges = [edge for edge, owners in incidents.items() if len(owners) > 1]
    other_edges = [edge for edge, owners in incidents.items() if len(owners) == 1]
    rng.shuffle(seam_edges)
    rng.shuffle(other_edges)
    edges = seam_edges[:count//8]+other_edges[:count//8]
    for left, right in edges:
        a, b = document["vertices"][left]["grid"], document["vertices"][right]["grid"]
        middle = ((a[0]+b[0])/2, (a[1]+b[1])/2)
        add(middle)
    triangles = document["triangles"][:]
    rng.shuffle(triangles)
    for triangle in triangles[:count//4]:
        points = [document["vertices"][v]["grid"] for v in triangle]
        add(tuple(math.fsum(p[axis] for p in points)/3 for axis in (0, 1)))
    for left, right in edges[:count//8]:
        a, b = document["vertices"][left]["grid"], document["vertices"][right]["grid"]
        middle = ((a[0]+b[0])/2, (a[1]+b[1])/2)
        for direction in (-1, 1):
            delta = direction*1e-6
            add((min(n, max(0, middle[0]+delta)), min(n, max(0, middle[1]-delta))))
    while len(unique) < count:
        unique[(rng.uniform(-width/2, width/2), rng.uniform(-width/2, width/2))] = None
    return list(unique)[:count]


def validate_terrain(document: dict[str, Any], expected_source: dict[str, Any] | None = None,
                     expected_request: dict[str, Any] | None = None, *, oracle: GeometryOracle | None = None,
                     probe_count: int = 0) -> dict[str, Any]:
    """Raise on a real contract violation; otherwise return measured audit details."""
    finite_tree(document)
    require(document["schema_version"] == SCHEMA and document["topology_version"] == TOPOLOGY, "terrain version")
    require(document["scope"] == SCOPE, "terrain scope")
    require(isinstance(document["core_version"], str) and bool(document["core_version"]), "core version")
    for field in ("source_id", "revision_id"):
        require(isinstance(document[field], str) and ID_PATTERN.fullmatch(document[field]) is not None, "invalid " + field)
    source, request = document["source"], document["request"]
    validate_source(source)
    validate_request(request, source["width_m"])
    require(document["source_id"] == source_identity(source), "source FNV does not match canonical complete source bytes")
    require(document["revision_id"] == revision_identity(document["source_id"], request), "revision FNV does not match complete request")
    if expected_source is not None:
        require(all(source[k] == expected_source[k] for k in SOURCE_FIELDS), "source snapshot or provenance changed")
    if expected_request is not None:
        require(all(request[k] == expected_request[k] for k in REQUEST_DEFAULTS), "selection request changed")
    oracle = oracle or GeometryOracle(source)
    require(all(oracle.source[k] == source[k] for k in SOURCE_FIELDS), "oracle/source mismatch")
    n = source["resolution"]
    near(document["error_margin_m"], oracle.margin, "explicit error margin", absolute=1e-15)
    require(document["max_level"] == oracle.max_level, "maximum level")
    expected_tiles = oracle.hierarchy()
    hierarchy = document["hierarchy"]
    require(len(hierarchy) == len(expected_tiles) <= 341, "complete hierarchy count")
    bounds = {}
    checked_masks = 0
    max_raw_error = 0.0
    for record, tile in zip(hierarchy, expected_tiles):
        level, x, y = tile
        span, step = n >> level, (n >> level)//4
        for field, expected in (("key", key_of(tile)), ("level", level), ("x", x), ("y", y), ("span", span), ("step", step),
                                ("parent_key", "" if level == 0 else key_of((level-1, x//2, y//2)))):
            require(record[field] == expected, "hierarchy " + field)
        require(record["node_ids"] == oracle.canonical_nodes(tile), "canonical tile samples")
        require(len(record["parent_residual_m"]) == 25, "residual count")
        for actual, expected in zip(record["parent_residual_m"], oracle.parent_residuals(tile)):
            near(actual, expected, "canonical parent residual")
        raw_errors = oracle.errors(tile)
        require(len(record["mask_error_m"]) == 16, "all sixteen mask bounds required")
        for mask, (actual, expected) in enumerate(zip(record["mask_error_m"], raw_errors)):
            require(type(actual) in (int, float) and actual >= 0, "negative mask error")
            if level == oracle.max_level:
                require(actual == 0, "finest hierarchy mask errors must be zero")
            else:
                require(actual + 2e-9 >= expected, f"understated overlay error {key_of(tile)} mask {mask}: {actual} < {expected}")
                require(actual <= expected + 2*oracle.margin + 2e-9, "error bound has unexplained excess")
                if expected > oracle.margin:
                    require(actual + 2e-9 >= expected+oracle.margin, "missing declared error margin")
            max_raw_error = max(max_raw_error, expected)
            checked_masks += 1
        near(record["max_error_m"], max(record["mask_error_m"]), "tile maximum mask bound")
        bounds[key_of(tile)] = record["max_error_m"]
    tiles = oracle.expected_selection(request, bounds)
    leaves = document["leaves"]
    require(len(leaves) == len(tiles) <= 256, "selected leaf count")
    expected_node_triangles = []
    expected_triangle_tiles = []
    maximum_error = 0.0
    selected_masks = set()
    by_key = {record["key"]: record for record in hierarchy}
    for index, (record, tile) in enumerate(zip(leaves, tiles)):
        level, x, y = tile
        mask = oracle.mask(tile, tiles)
        expected = tile_triangles(n, tile, mask)
        for field, value in (("key", key_of(tile)), ("level", level), ("x", x), ("y", y), ("span", n >> level),
                             ("step", (n >> level)//4), ("edge_mask", mask),
                             ("first_triangle", len(expected_node_triangles)), ("triangle_count", len(expected))):
            require(record[field] == value, "selected leaf " + field)
        expected_error = by_key[key_of(tile)]["mask_error_m"][mask]
        near(record["error_m"], expected_error, "selected actual-mask error")
        if request["selection"] == "error":
            require(record["error_m"] <= request["max_error_m"] + oracle.margin + 2e-9, "selected error exceeds requested budget")
        if oracle.intersects_pin(tile, request):
            require(level == oracle.max_level, "pin disk has coarse geometry")
        maximum_error = max(maximum_error, record["error_m"])
        selected_masks.add(mask)
        expected_node_triangles.extend(expected)
        expected_triangle_tiles.extend([index]*len(expected))
    near(document["max_error_m"], maximum_error, "selected global maximum")
    expected_nodes = sorted({node for triangle in expected_node_triangles for node in triangle})
    vertices = document["vertices"]
    require([v["node_id"] for v in vertices] == expected_nodes, "ascending deduplicated source node IDs")
    require(len(vertices) <= (n+1)**2, "vertex budget")
    for vertex, node in zip(vertices, expected_nodes):
        x, y = oracle.xy[node]
        require(vertex["grid"] == [x, y], "vertex integer source coordinates")
        require(len(vertex["position_m"]) == 3, "vertex position shape")
        for actual, expected in zip(vertex["position_m"], ((x/n-.5)*oracle.width, (y/n-.5)*oracle.width, oracle.z[node])):
            near(actual, expected, "source-owned vertex", absolute=1e-10)
    triangles = document["triangles"]
    require(len(triangles) == len(expected_node_triangles) and len(triangles) <= 2*n*n, "actual triangle count/budget")
    require(document["triangle_tiles"] == expected_triangle_tiles, "contiguous triangle ownership")
    expected_lookup = {node: index for index, node in enumerate(expected_nodes)}
    expected_indices = [[expected_lookup[node] for node in triangle] for triangle in expected_node_triangles]
    require(triangles == expected_indices, "emitted topology differs from canonical stitch construction")
    edges: dict[tuple[int, int], list[tuple[int, int]]] = defaultdict(list)
    area = 0.0
    for triangle in triangles:
        require(len(triangle) == 3 and all(type(v) is int and 0 <= v < len(vertices) for v in triangle), "triangle index")
        a, b, c = [vertices[v]["grid"] for v in triangle]
        signed = cross2(a, b, c)
        require(signed > 0, "negative or zero face winding")
        area += signed/2
        for left, right in zip(triangle, triangle[1:]+triangle[:1]):
            edges[tuple(sorted((left, right)))].append((left, right))
    boundary_count = 0
    for edge, incidents in edges.items():
        if len(incidents) == 2:
            require(incidents[0] == incidents[1][::-1], "interior winding disagreement")
        else:
            require(len(incidents) == 1, "nonmanifold edge")
            a, b = [vertices[v]["grid"] for v in edge]
            require(any(a[axis] == b[axis] == bound for axis in (0, 1) for bound in (0, n)), "interior crack/T-junction")
            boundary_count += 1
    near(area, n*n, "domain coverage in grid units", absolute=0, relative=0)
    near(area*(oracle.width/n)**2, oracle.width**2, "metric domain area", absolute=1e-5)
    mesh = MeshIndex(document)
    max_probe_error = 0.0
    probes = []
    for east, north in probe_points(document, probe_count) if probe_count else []:
        emitted, original = mesh.query(east, north), oracle.source_query(east, north)
        error = abs(emitted["position_m"][2] - original["position_m"][2])
        leaf_error = by_key[emitted["leaf_key"]]["mask_error_m"][next(leaf["edge_mask"] for leaf in leaves if leaf["key"] == emitted["leaf_key"])]
        require(error <= leaf_error + 5e-8, "independent query exceeds actual tile error")
        if all(tile[0] == oracle.max_level for tile in tiles):
            near(error, 0, "finest query/source agreement", absolute=5e-8)
        max_probe_error = max(max_probe_error, error)
        probes.append(dict(east_m=east, north_m=north, emitted=emitted, source=original, absolute_error_m=error))
    return dict(status="pass", hierarchy_count=len(hierarchy), mask_bounds_checked=checked_masks,
                selected_masks=sorted(selected_masks), leaf_count=len(leaves), vertex_count=len(vertices),
                triangle_count=len(triangles), boundary_edge_count=boundary_count, area_m2=oracle.width**2,
                maximum_overlay_error_m=max_raw_error, maximum_selected_bound_m=maximum_error,
                probe_count=len(probes), maximum_probe_error_m=max_probe_error, probes=probes)


def float32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def displayed_float_positions(document: dict[str, Any]) -> list[list[float]]:
    """Expected CPU upload rounding, useful only when independently checked against actual buffers."""
    return [[float32(100*p[0])/100, -float32(-100*p[1])/100, float32(100*p[2])/100]
            for p in (v["position_m"] for v in document["vertices"])]


def compare_native_probe(document: dict[str, Any], mesh: MeshIndex, east_m: float, north_m: float,
                         source_position_m: list[float], *, hit: bool, revision_id: str,
                         collision_revision_id: str, tolerance_m: float = .02) -> dict[str, Any]:
    """Validate externally supplied real collision against actual uploaded geometry."""
    require(hit is True, "actual engine collision missed terrain")
    require(revision_id == collision_revision_id == document["revision_id"], "stale collision revision")
    require(len(source_position_m) == 3 and all(math.isfinite(v) for v in source_position_m), "invalid actual trace position")
    expected = mesh.query(east_m, north_m)
    error = math.sqrt(math.fsum((a-b)**2 for a, b in zip(source_position_m, expected["position_m"])))
    require(error <= tolerance_m, f"actual collision/display disagreement {error} m exceeds {tolerance_m} m")
    return dict(position_error_m=error, expected=expected)


def compare_source_query(oracle: GeometryOracle, east_m: float, north_m: float,
                         response: dict[str, Any]) -> dict[str, Any]:
    """Validate a normalized actual source-query response against the independent oracle."""
    expected = oracle.source_query(east_m, north_m)
    require(response["triangle_id"] == expected["triangle_id"], "source query triangle ownership")
    require(response["node_ids"] == expected["node_ids"], "source query node identity")
    for field, tolerance in (("position_m", 2e-8), ("barycentric", 1e-10), ("normal_local_unit", 1e-10)):
        require(len(response[field]) == 3, "source query response shape")
        for actual, wanted in zip(response[field], expected[field]): near(actual, wanted, field, absolute=tolerance)
    return expected


def crossing_fixture() -> dict[str, Any]:
    xy = [(x, y) for y in range(3) for x in range(3)]
    z = [-1, 0, 0, -1, 1, -1, 0, -1, 0]
    source = []
    for y in range(2):
        for x in range(2):
            a = y*3+x
            source.extend(((a, a+1, a+4), (a, a+4, a+3)))
    fan = ((4, 0, 2), (4, 2, 8), (4, 8, 6), (4, 6, 0))
    overlay = max(triangle_pair_error([xy[i] for i in a], [z[i] for i in a],
                                     [xy[i] for i in b], [z[i] for i in b]) for a in source for b in fan)
    def height(point: tuple[float, float], faces: Any) -> float:
        for face in faces:
            w = weights(point, [xy[i] for i in face])
            if min(w) >= -1e-12: return math.fsum(v*z[i] for v, i in zip(w, face))
        raise AssertionError("crossing fixture missing face")
    sampled = max(abs(height(point, source)-height(point, fan)) for point in xy)
    near(sampled, 1, "crossing fixture node-only error", absolute=0, relative=0)
    near(overlay, 1.5, "crossing fixture exact overlay error", absolute=0, relative=0)
    point = (.5, 1.5)
    near(height(point, source), -1, "crossing source height", absolute=0, relative=0)
    near(height(point, fan), .5, "crossing fan height", absolute=0, relative=0)
    return dict(source_z_m=z, sampled_nodes_error_m=sampled, exact_overlay_error_m=overlay,
                critical_grid_point=list(point), source_height_m=-1, emitted_height_m=.5)


class Runner:
    def __init__(self, binary: Path, output: Path):
        self.binary, self.output = binary.resolve(), output.resolve()
        require(not self.output.exists() or not any(self.output.iterdir()), "output directory must be new/empty; preserve prior runs")
        self.output.mkdir(parents=True, exist_ok=True)
        self.checks: list[dict[str, Any]] = []
        self.artifacts: dict[str, str] = {}
        self.fixtures: dict[str, tuple[dict[str, Any], GeometryOracle]] = {}
        self.corruptions = 0
        self.geometric_probes = 0
        self.started = time.monotonic()

    def save(self, name: str, value: Any) -> None:
        data = value if isinstance(value, bytes) else (value.encode() if isinstance(value, str)
                                                      else (json.dumps(value, indent=2, allow_nan=False)+"\n").encode())
        path = self.output/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        self.artifacts[name] = sha256(data)

    def check(self, identifier: str, function: Any) -> Any:
        started = time.monotonic()
        try:
            detail = function()
            self.checks.append(dict(id=identifier, passed=True, elapsed_seconds=time.monotonic()-started, detail=detail))
            return detail
        except Exception as exc:
            self.checks.append(dict(id=identifier, passed=False, elapsed_seconds=time.monotonic()-started,
                                    error=f"{type(exc).__name__}: {exc}"))
            return None

    def invoke(self, arguments: list[str], name: str, expect_success: bool = True) -> bytes:
        started = time.monotonic()
        result = subprocess.run([str(self.binary), *arguments], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=35)
        self.save(name+".stdout", result.stdout)
        self.save(name+".stderr", result.stderr)
        self.save(name+".invocation.json", dict(arguments=arguments, returncode=result.returncode,
                  elapsed_seconds=time.monotonic()-started, stdout_sha256=sha256(result.stdout), stderr_sha256=sha256(result.stderr)))
        if expect_success:
            require(result.returncode == 0, "CLI failed: " + result.stderr.decode(errors="replace")[:1200])
            require(result.stdout.endswith(b"\n") and len(result.stdout) <= 8*1024*1024, "output framing or cap")
        else:
            require(result.returncode != 0 and not result.stdout.strip(), "invalid request succeeded or emitted partial output")
        return result.stdout

    def compile(self, name: str, source: dict[str, Any], request: dict[str, Any], oracle: GeometryOracle,
                probes: int = 0) -> dict[str, Any]:
        text = source_text(source)
        self.save(name+".source.txt", text)
        path = self.output/(name+".source.txt")
        arguments = ["compile-terrain", "--source", str(path)]
        for field in REQUEST_DEFAULTS:
            value = request[field]
            arguments.extend(("--"+field.replace("_", "-"), str(value)))
        raw = self.invoke(arguments, name)
        document = parse_json(raw)
        result = validate_terrain(document, source, request, oracle=oracle, probe_count=probes)
        self.save(name+".json", document)
        self.save(name+".queries.json", result.pop("probes"))
        self.save(name+".audit.json", result)
        require(path.read_text() == text, "compiler modified source file")
        self.fixtures[name] = document, oracle
        self.geometric_probes += result["probe_count"]
        # Every valid fixture is compiled twice; timings and bytes are retained.
        again = self.invoke(arguments, name+".replay")
        require(raw == again, "same source/request does not replay byte for byte")
        return result

    def corrupt(self, name: str, fixture: str, mutation: Any) -> dict[str, Any]:
        document, oracle = self.fixtures[fixture]
        bad = copy.deepcopy(document)
        mutation(bad)
        self.save("corruptions/"+name+".json", bad)
        try:
            validate_terrain(bad, document["source"], document["request"], oracle=oracle)
        except (AssertionError, KeyError, IndexError, TypeError, ValueError) as exc:
            self.corruptions += 1
            return dict(detected=True, file="corruptions/"+name+".json", reason=f"{type(exc).__name__}: {exc}")
        raise AssertionError("actual terrain validator accepted planted corruption " + name)


def synthetic_source(kind: str, n: int = 16) -> dict[str, Any]:
    z = []
    for y in range(n+1):
        for x in range(n+1):
            if kind == "plane": height = 5 + 2*x - 3*y
            elif kind == "spike": height = 400 if (x, y) == (1, 1) else -10
            elif kind == "saddle": height = (30 if (x+y) % 2 else -30) + .125*x
            elif kind == "crossing": height = [-1, 0, 0, -1, 1, -1, 0, -1, 0][y*3+x] if x <= 2 and y <= 2 else 0
            elif kind == "nonmonotone": height = 1 if (x, y) == (6, 6) else (-1 if (x, y) == (5, 6) else 0)
            else: raise ValueError(kind)
            z.append(height)
    return dict(region_recipe_id=fnv1a(kind.encode()), snapshot_index=0, time_years=0,
                resolution=n, width_m=32000, ground_z_m=z)


def source_from_catchment(document: dict[str, Any], index: int) -> dict[str, Any]:
    snapshot = document["snapshots"][index]
    return dict(region_recipe_id=document["recipe_id"], snapshot_index=snapshot["index"], time_years=snapshot["time_years"],
                resolution=document["grid"]["resolution"], width_m=document["recipe"]["width_m"], ground_z_m=snapshot["ground_z_m"][:])


def exercise(runner: Runner) -> None:
    runner.check("crossing-diagonal-overlay-primitive", crossing_fixture)
    sources: list[tuple[str, dict[str, Any]]] = [(kind, synthetic_source(kind)) for kind in ("plane", "spike", "saddle", "crossing")]
    sources.append(("nonmonotone", synthetic_source("nonmonotone", 32)))
    for n, steps in ((32, 20), (64, 1)):
        name = f"region-{n}"
        def region(n: int = n, steps: int = steps, name: str = name) -> Any:
            # Scientific source generation is phase-three code, not an alternate relief model.
            raw = runner.invoke(["compile-catchment", "--case", "mountain-coast", "--resolution", str(n),
                                 "--steps", str(steps), "--dt-years", "250"], name)
            document = parse_json(raw)
            runner.save(name+".json", document)
            for index in ((0, 10, 20) if n == 32 else (0,)):
                sources.append((f"{name}-epoch-{index}", source_from_catchment(document, index)))
            return dict(source_bytes_sha256=sha256(raw), snapshot_count=len(document["snapshots"]))
        runner.check(name+"-actual-catchment-source", region)
    for name, source in sources:
        oracle = GeometryOracle(source)
        selections = ("coarse", "mixed", "finest", "error") if source["resolution"] <= 32 else ("mixed",)
        for selection in selections:
            request = dict(REQUEST_DEFAULTS, selection=selection, max_error_m=10)
            fixture = name+"-"+selection
            probes = 1200 if name.startswith("region-32") else 250
            runner.check(fixture, lambda fixture=fixture, source=source, request=request, oracle=oracle, probes=probes:
                         runner.compile(fixture, source, request, oracle, probes))
        if name in ("spike", "region-32-epoch-20"):
            for pin_label, east, north, radius, selection, error in (
                    ("center-pin", 0, 0, 1, "coarse", 10),
                    ("corner-pin", -16000, -16000, 0.01, "mixed", 10),
                    ("whole-pin", 0, 0, 32000, "coarse", 10),
                    ("zero-error", 0, 0, 0, "error", 0)):
                request = dict(REQUEST_DEFAULTS, selection=selection, max_error_m=error,
                               pin_east_m=east, pin_north_m=north, pin_radius_m=radius)
                fixture = name+"-"+pin_label
                runner.check(fixture, lambda fixture=fixture, source=source, request=request, oracle=oracle:
                             runner.compile(fixture, source, request, oracle, 250))
        if name == "nonmonotone":
            request = dict(REQUEST_DEFAULTS, selection="error", max_error_m=1.1,
                           pin_east_m=1000, pin_north_m=-10000, pin_radius_m=1)
            def balance_fixture(source: Any = source, request: Any = request, oracle: Any = oracle) -> Any:
                near(max(oracle.errors((0, 0, 0))), 1, "nonmonotone root raw bound", absolute=1e-12)
                near(max(oracle.errors((1, 0, 0))), 1, "nonmonotone southwest parent bound", absolute=1e-12)
                near(oracle.errors((2, 0, 0))[0], 1.5, "nonmonotone newly exposed child bound", absolute=1e-12)
                result = runner.compile("nonmonotone-balance-error", source, request, oracle, 250)
                result["independent_minimal_repro"] = dict(positive_node_grid=[6, 6], negative_node_grid=[5, 6],
                                                          parent_error_m=1, exposed_child_error_m=1.5)
                return result
            runner.check("nonmonotone-balance-error", balance_fixture)
    for name, source in sources:
        keys = [key for key in runner.fixtures if key.startswith(name+"-")]
        if len(keys) < 2: continue
        def identities(keys: list[str] = keys) -> Any:
            documents = [runner.fixtures[key][0] for key in keys]
            require(len({d["source_id"] for d in documents}) == 1, "source identity depends on selection")
            require(len({d["revision_id"] for d in documents}) == len(documents), "complete requests lack distinct revision identities")
            require(all(d["source"] == documents[0]["source"] for d in documents), "selection mutates source snapshot")
            return dict(fixtures=keys, common_source_id=documents[0]["source_id"], distinct_revisions=len(documents))
        runner.check(name+"-identity-immutability", identities)
    corruption_exercise(runner)
    invalid_exercise(runner)
    runner.check("independent-geometric-probe-coverage", lambda: require(runner.geometric_probes >= 10000,
                 "fewer than 10,000 independent geometric queries") or dict(probes=runner.geometric_probes,
                 note="Portable geometry probes only; native real collision is a separate required gate."))


def corruption_exercise(runner: Runner) -> None:
    fixture = "saddle-mixed"
    if fixture not in runner.fixtures: return
    mutations = {
        "changed-shared-height": lambda d: d["vertices"][0]["position_m"].__setitem__(2, d["vertices"][0]["position_m"][2]+1),
        "missing-face": lambda d: d["triangles"].pop(),
        "reversed-winding": lambda d: d["triangles"][0].reverse(),
        "wrong-source-snapshot": lambda d: d["source"].__setitem__("snapshot_index", 1),
        "changed-original-height": lambda d: d["source"]["ground_z_m"].__setitem__(1, 100),
        "wrong-source-provenance": lambda d: d["source"].__setitem__("region_recipe_id", "fnv1a64-0000000000000000"),
        "wrong-transform-scale": lambda d: d["vertices"][0]["position_m"].__setitem__(0, d["vertices"][0]["position_m"][0]*100),
        "wrong-parent-residual": lambda d: d["hierarchy"][1]["parent_residual_m"].__setitem__(1, 999),
        "missing-hierarchy-tile": lambda d: d["hierarchy"].pop(),
        "wrong-tile-sample": lambda d: d["hierarchy"][1]["node_ids"].__setitem__(0, 1),
        "understated-overlay-error": lambda d: d["hierarchy"][0]["mask_error_m"].__setitem__(15, 0),
        "unexplained-error-inflation": lambda d: d["hierarchy"][0]["mask_error_m"].__setitem__(0, 40000),
        "wrong-error-margin": lambda d: d.__setitem__("error_margin_m", 0),
        "unbalanced-leaf-label": lambda d: d["leaves"][0].__setitem__("level", 0),
        "missing-transition-mask": lambda d: next(v for v in d["leaves"] if v["edge_mask"]).__setitem__("edge_mask", 0),
        "wrong-triangle-owner": lambda d: d["triangle_tiles"].__setitem__(0, 99),
        "duplicate-source-node": lambda d: d["vertices"][1].__setitem__("node_id", d["vertices"][0]["node_id"]),
        "changed-selection-request": lambda d: d["request"].__setitem__("selection", "finest"),
    }
    for name, mutation in mutations.items():
        runner.check("detect-"+name, lambda name=name, mutation=mutation: runner.corrupt(name, fixture, mutation))
    document, _ = runner.fixtures[fixture]
    mesh = MeshIndex(document)
    def collision_bad(name: str, position: list[float], revision: str, hit: bool) -> Any:
        artifact = dict(east_m=0, north_m=0, position_m=position, revision_id=document["revision_id"],
                        collision_revision_id=revision, hit=hit)
        runner.save("corruptions/"+name+".json", artifact)
        try:
            compare_native_probe(document, mesh, 0, 0, position, hit=hit, revision_id=document["revision_id"], collision_revision_id=revision)
        except AssertionError as exc:
            runner.corruptions += 1
            return dict(detected=True, reason=str(exc), classification="planted response; not an actual native trace")
        raise AssertionError("collision-response validator accepted corruption")
    good = mesh.query(0, 0)["position_m"]
    for name, position, revision, hit in (("stale-collision-identity", good, "fnv1a64-0000000000000000", True),
            ("collision-height-offset", [good[0], good[1], good[2]+.1], document["revision_id"], True),
            ("collision-miss", good, document["revision_id"], False)):
        runner.check("detect-"+name, lambda name=name, position=position, revision=revision, hit=hit:
                     collision_bad(name, position, revision, hit))
    def bilinear() -> Any:
        # Find a point whose original triangle height differs from bilinear interpolation.
        source = document["source"]
        oracle = GeometryOracle(source)
        x, y = .25, .75
        z = [source["ground_z_m"][i] for i in (0, 1, source["resolution"]+1, source["resolution"]+2)]
        substitute = (1-x)*(1-y)*z[0]+x*(1-y)*z[1]+(1-x)*y*z[2]+x*y*z[3]
        east, north = (x/oracle.n-.5)*oracle.width, (y/oracle.n-.5)*oracle.width
        actual = oracle.source_query(east, north)["position_m"][2]
        require(abs(actual-substitute) > 1, "bilinear corruption fixture is trivial")
        bad_response = oracle.source_query(east, north)
        bad_response["position_m"][2] = substitute
        artifact = dict(east_m=east, north_m=north, substituted_response=bad_response, authoritative_triangle_height_m=actual)
        runner.save("corruptions/bilinear-substitution.json", artifact)
        try: compare_source_query(oracle, east, north, bad_response)
        except AssertionError as exc:
            runner.corruptions += 1
            return dict(detected=True, reason=str(exc), error_m=abs(actual-substitute))
        raise AssertionError("bilinear substitution undetected")
    runner.check("detect-bilinear-substitution", bilinear)


def invalid_exercise(runner: Runner) -> None:
    valid = synthetic_source("plane")
    runner.save("invalid/base.source.txt", source_text(valid))
    path = runner.output/"invalid/base.source.txt"
    prefix = ["compile-terrain", "--source", str(path)]
    cases = {"unknown-option": ["--unsupported", "1"], "duplicate-option": ["--selection", "coarse", "--selection", "mixed"],
             "missing-value": ["--max-error-m"], "nan": ["--max-error-m", "nan"], "infinity": ["--pin-east-m", "inf"],
             "trailing-number": ["--max-error-m", "1oops"], "negative-error": ["--max-error-m", "-1"],
             "large-error": ["--max-error-m", "40001"], "negative-radius": ["--pin-radius-m", "-1"],
             "outside-pin": ["--pin-east-m", "16001"], "large-radius": ["--pin-radius-m", "32001"],
             "bad-selection": ["--selection", "camera"], "positional-input": ["extra"]}
    for name, arguments in cases.items():
        runner.check("reject-"+name, lambda name=name, arguments=arguments:
                     runner.invoke(prefix+arguments, "invalid/"+name, False) or dict(rejected=True))
    runner.check("reject-missing-source", lambda: runner.invoke(["compile-terrain"], "invalid/missing-source", False) or dict(rejected=True))
    text = source_text(valid)
    malformed = {"trailing-source-token": text+"oops\n", "short-source": "\n".join(text.splitlines()[:3])+"\n0\n",
                 "source-nan": text.replace("\n5\n", "\nnan\n", 1),
                 "source-header": text.replace("planet-terrain-source-v1", "planet-terrain-source-v2"),
                 "source-identity": text.replace(valid["region_recipe_id"], "fnv1a64-ABCDEFGHIJKLMNOP"),
                 "source-limit": text + " "*(512*1024+1)}
    for name, content in malformed.items():
        runner.save("invalid/"+name+".source.txt", content)
        arguments = ["compile-terrain", "--source", str(runner.output/("invalid/"+name+".source.txt"))]
        runner.check("reject-"+name, lambda name=name, arguments=arguments:
                     runner.invoke(arguments, "invalid/"+name, False) or dict(rejected=True))


def api_exercise(runner: Runner, source_root: Path, library: Path) -> None:
    """Compile a thin public-header driver; all expected geometry stays in Python."""
    harness_source = Path(__file__).with_name("terrain-api-probe.cpp")
    runner.save("public-api-probe.cpp", harness_source.read_bytes())
    source = runner.output/"public-api-probe.cpp"
    executable = runner.output/"public-api-probe"
    command = ["/usr/bin/clang++", "-std=c++20", "-O2", "-I", str(source_root/"core/include"),
               str(source), str(library), "-o", str(executable)]
    def build() -> Any:
        result = subprocess.run(command, capture_output=True, timeout=60)
        runner.save("public-api-build.stdout", result.stdout)
        runner.save("public-api-build.stderr", result.stderr)
        require(result.returncode == 0, "public header driver failed to compile: " + result.stderr.decode(errors="replace"))
        runner.artifacts["public-api-probe"] = sha256(executable.read_bytes())
        provenance = dict(command=command, library_sha256=sha256(library.read_bytes()),
                          header_sha256=sha256((source_root/"core/include/planet/terrain.hpp").read_bytes()),
                          harness_sha256=sha256(source.read_bytes()), executable_sha256=sha256(executable.read_bytes()),
                          scope="Public API calls only; independently authored expected geometry remains in Python.")
        runner.save("public-api-build.json", provenance)
        return provenance
    if runner.check("public-api-driver-build", build) is None: return
    def invoke(arguments: list[str], label: str) -> bytes:
        result = subprocess.run([str(executable), *arguments], capture_output=True, timeout=60)
        runner.save(label+".jsonl", result.stdout)
        runner.save(label+".stderr", result.stderr)
        require(result.returncode == 0, "public API driver failed: " + result.stderr.decode(errors="replace"))
        return result.stdout
    def invariants() -> Any:
        result = parse_json(invoke(["invariants"], "public-api-invariants"))
        near(result["overlay_error_m"], 1.5, "actual library overlay crossing fixture", absolute=1e-12)
        require(len(result["checks"]) >= 20 and all(result["checks"].values()), "public API invariant failures: "
                + ", ".join(k for k, v in result["checks"].items() if not v))
        return result
    runner.check("public-api-actual-overlay-and-immutability", invariants)
    for fixture in ("saddle-coarse", "saddle-mixed", "saddle-finest", "spike-center-pin",
                    "region-32-epoch-0-mixed", "region-32-epoch-20-error", "region-64-epoch-0-mixed"):
        if fixture not in runner.fixtures: continue
        def queries(fixture: str = fixture) -> Any:
            document, oracle = runner.fixtures[fixture]
            points = probe_points(document, 160, seed=9103)
            interior_count = sum(abs(x) < oracle.width/2 and abs(y) < oracle.width/2 for x, y in points)
            non_node_count = sum(any(abs((v/oracle.width+.5)*oracle.n-round((v/oracle.width+.5)*oracle.n)) > 1e-8
                                    for v in (x, y)) for x, y in points)
            require(interior_count >= len(points)//4 and non_node_count >= len(points)//4,
                    "public query sampling failed to include enough non-node interior points")
            runner.save(fixture+"-api.points", "".join(g17(x)+" "+g17(y)+"\n" for x, y in points))
            request = document["request"]
            arguments = [str(runner.output/(fixture+".source.txt")), request["selection"]]
            arguments.extend(g17(request[field]) for field in ("max_error_m", "pin_east_m", "pin_north_m", "pin_radius_m"))
            arguments.append(str(runner.output/(fixture+"-api.points")))
            raw = invoke(arguments, fixture+"-api")
            rows = [parse_json(line) for line in raw.splitlines()]
            require(rows[0]["kind"] == "mesh" and rows[0]["data"] == document, "public API/CLI mesh outputs differ")
            require(rows[-1] == dict(kind="summary", count=len(points), source_unchanged=True), "public API source changed or queries missing")
            require(len(rows) == len(points)+2, "public API response count")
            mesh = MeshIndex(document)
            maximum_error = 0.0
            for (east, north), row in zip(points, rows[1:-1]):
                require(row["kind"] == "query" and row["east_m"] == east and row["north_m"] == north, "public API query request changed")
                original = compare_source_query(oracle, east, north, row["source"])
                require(row["source"]["source_id"] == document["source_id"], "public source query source identity")
                expected, actual = mesh.query(east, north), row["emitted"]
                for field in ("source_id", "revision_id", "leaf_key", "triangle_id", "node_ids"):
                    require(actual[field] == expected[field], "public emitted query " + field)
                for field, tolerance in (("position_m", 2e-8), ("barycentric", 1e-10), ("normal_local_unit", 1e-10)):
                    require(len(actual[field]) == 3, "public emitted query array shape")
                    for a, b in zip(actual[field], expected[field]): near(a, b, "public emitted query " + field, absolute=tolerance)
                near(actual["source_height_m"], original["position_m"][2], "actual source-reference height")
                difference = abs(expected["position_m"][2]-original["position_m"][2])
                near(actual["source_error_m"], difference, "actual absolute source-reference error")
                maximum_error = max(maximum_error, difference)
            return dict(actual_public_source_queries=len(points), actual_public_emitted_queries=len(points),
                        strictly_interior_points=interior_count, non_grid_node_points=non_node_count,
                        maximum_source_reference_error_m=maximum_error, independent_expected_geometry=True)
        runner.check(fixture+"-actual-public-queries", queries)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--source-root", type=Path)
    parser.add_argument("--library", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        print(json.dumps(dict(status="pass", crossing_fixture=crossing_fixture())))
        return 0
    parser.error("--binary and --output are required") if args.binary is None or args.output is None else None
    runner = Runner(args.binary, args.output)
    runner.save("oracle-source.py", Path(__file__).read_bytes())
    runner.save("frozen-inputs.json", dict(oracle_sha256=sha256(Path(__file__).read_bytes()), binary_path=str(runner.binary),
                binary_sha256=sha256(runner.binary.read_bytes()), authored_from="TERRAIN-CONTRACT.md before implementation access",
                post_freeze_amendments="Public header driver; independently derived nonmonotone balance fixture; stratified sampling fixes vertex-first truncation and explicitly asserts non-node interior coverage. Original freeze and earlier limited 90/90 and105/105 runs retained.",
                native_collision_tested=False))
    exercise(runner)
    roots = [parent for parent in runner.binary.parents if (parent/"core/include/planet/terrain.hpp").is_file()]
    source_root = args.source_root or (roots[0] if roots else None)
    library = args.library or runner.binary.parent/"libplanet_core.a"
    if source_root is not None and library.is_file():
        api_exercise(runner, source_root, library)
    else:
        runner.check("public-api-driver-available", lambda: require(False, "public terrain header/static library unavailable; pass --source-root/--library"))
    passed = sum(check["passed"] for check in runner.checks)
    report = dict(status="pass" if passed == len(runner.checks) else "fail", passed=passed == len(runner.checks),
                  generated_at=datetime.now(timezone.utc).isoformat(), checks=runner.checks,
                  summary=dict(passed=passed, failed=len(runner.checks)-passed, total=len(runner.checks),
                               detected_corruptions=runner.corruptions, independent_geometric_probes=runner.geometric_probes,
                               native_collision_tested=False), artifacts=runner.artifacts.copy(),
                  elapsed_seconds=time.monotonic()-runner.started,
                  limits="Independent portable geometry and CLI audit; actual native collision, async lifecycle and pixel acceptance are separate gates.")
    runner.save("report.json", report)
    print(json.dumps(dict(status=report["status"], summary=report["summary"], report=str(runner.output/"report.json"))))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
