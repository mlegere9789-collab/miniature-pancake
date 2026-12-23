#!/usr/bin/env python3
"""Oracle generator of the bim4 geometry residual family (batch splitbim).  Python 3.9, standard library only; no call into the repository.

Outputs (byte-identical on every run; `--check` fails if a committed output differs):
  dino8-kernel/tests/extra/data/fam_bimgeom_data.h     GENERATED tables (inputs and expected values)
  dino8-kernel/tests/extra/sq28_bimgeom_tests.cpp      GENERATED one registered test per Register row, clause tags above each check
  tools/xo/family_harness/bimgeom_rows.json            Register edits of the ten rows (statement, acceptance, notes, clauses)

Independent oracles (none of them is the algorithm of include/dino8/kernel/bim4_calc.h):
  roofs      level sets: the roof height is h(p) = min_i s_i d_i(p); the volume is the integral over z of the area of {h >= z}, the plan
             area of the facet on edge k is the integral of (length of the level line on edge k) / s_k dz, found by clipping the footprint
             with the half planes d_i >= z / s_i and integrating with Simpson's rule; the surface is the sum of facet area * sqrt(1 + s^2).
  wall tops  midpoint sum of min_i s_i d_i along the wall with 400000 samples.
  openings   explicit 3D vertices of the cut prism (sketch lifted to the plane, shifted along the unit normal or straight down), volume of the
             closed triangle mesh by signed tetrahedra from the origin, face area by the Newell vector, plan area by the shoelace sum.
  ceilings   Newell area of the 3D polygon (plane of slope s turned by an angle phi) minus the Newell areas of the holes.
  rooms      cell grids: a cell set with closed or open walls between neighbours, rooms by breadth first search; nested squares by shoelace.
  offsets    wall layers placed on an explicit axis (positions measured from the outer face); polygon offsets by clipping a large box with the
             offset half planes.
"""
import argparse
import json
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_bimgeom_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "sq28_bimgeom_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows.json")
OUT_ROWS_HELD = os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows_held.json")
# Rows whose tests are in the tree but whose Register edit is withheld: their gate on BoundedRegions (bim3_calc.h) is under the 90% rule
# because of equivalent loop-tracing mutants; the XO decides.
HELD = {"D8-REVIT-SPLIT-0018", "D8-REVIT-SPLIT-0031"}


def f(x):
    x = float(x)
    if x == 0:
        return "0.0"
    r = repr(x)
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def pts(p):
    return "{" + ", ".join("{%s, %s}" % (f(a), f(b)) for a, b in p) + "}"


# ------------------------------------------------------------------------------------------------------------------------------
# plane geometry
def shoelace(p):
    s = 0.0
    for i in range(len(p)):
        x0, y0 = p[i]
        x1, y1 = p[(i + 1) % len(p)]
        s += x0 * y1 - x1 * y0
    return 0.5 * s


def clip(poly, a, b, c):
    """keep a x + b y + c >= 0 (Sutherland-Hodgman on one half plane)"""
    out = []
    n = len(poly)
    for i in range(n):
        p, q = poly[i], poly[(i + 1) % n]
        fp, fq = a * p[0] + b * p[1] + c, a * q[0] + b * q[1] + c
        if fp >= 0:
            out.append(p)
        if (fp > 0 and fq < 0) or (fp < 0 and fq > 0):
            t = fp / (fp - fq)
            out.append((p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])))
    return out


def edge_lines(fp):
    """inward unit normal and offset of every edge of a counter clockwise polygon: d(p) = n . p - c"""
    res = []
    for i in range(len(fp)):
        u, v = fp[i], fp[(i + 1) % len(fp)]
        L = math.hypot(v[0] - u[0], v[1] - u[1])
        nx, ny = -(v[1] - u[1]) / L, (v[0] - u[0]) / L
        res.append((nx, ny, nx * u[0] + ny * u[1]))
    return res


def assert_convex_ccw(fp):
    n = len(fp)
    for i in range(n):
        a, b, c = fp[i], fp[(i + 1) % n], fp[(i + 2) % n]
        cr = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])
        assert cr > 1e-9, "footprint not strictly convex counter clockwise"


# ------------------------------------------------------------------------------------------------------------------------------
# roofs by level sets
def simpson(fn, a, b, n=20000):
    h = (b - a) / n
    s = fn(a) + fn(b)
    for i in range(1, n):
        s += fn(a + i * h) * (4 if i % 2 else 2)
    return s * h / 3.0


def roof_oracle(fp, edges):
    """edges: list of (sloped, slope). Returns dict(facets=[plan area per edge], volume, surface, ridge)"""
    assert_convex_ccw(fp)
    lines = edge_lines(fp)
    n = len(fp)

    def level_poly(z):
        poly = list(fp)
        for i in range(n):
            if edges[i][0]:
                nx, ny, c = lines[i]
                poly = clip(poly, nx, ny, -c - z / edges[i][1])
                if not poly:
                    return []
        return poly

    def area(z):
        p = level_poly(z)
        return abs(shoelace(p)) if len(p) >= 3 else 0.0

    def on_line(z, k):
        p = level_poly(z)
        if len(p) < 3:
            return 0.0
        nx, ny, c = lines[k]
        target = z / edges[k][1]
        tot = 0.0
        for i in range(len(p)):
            q0, q1 = p[i], p[(i + 1) % len(p)]
            d0, d1 = nx * q0[0] + ny * q0[1] - c, nx * q1[0] + ny * q1[1] - c
            if abs(d0 - target) < 1e-9 and abs(d1 - target) < 1e-9:
                tot += math.hypot(q1[0] - q0[0], q1[1] - q0[1])
        return tot

    hi = max(edges[i][1] * (lines[i][0] * v[0] + lines[i][1] * v[1] - lines[i][2]) for i in range(n) if edges[i][0] for v in fp)
    lo = 0.0
    for _ in range(200):
        mid = 0.5 * (lo + hi)
        if level_poly(mid):
            lo = mid
        else:
            hi = mid
    H = lo
    vol = simpson(area, 0.0, H)
    facets = []
    surf = 0.0
    for k in range(n):
        if not edges[k][0]:
            facets.append(0.0)
            continue
        a_k = simpson(lambda z: on_line(min(z, H * (1.0 - 1e-7)), k) / edges[k][1], 0.0, H)
        if a_k < 1e-7:
            a_k = 0.0
        facets.append(a_k)
        surf += a_k * math.sqrt(1.0 + edges[k][1] ** 2)
    return {"facets": facets, "volume": vol, "surface": surf, "ridge": H}


def roof_height(fp, edges, p):
    lines = edge_lines(fp)
    h = 1e300
    for i in range(len(fp)):
        if edges[i][0]:
            nx, ny, c = lines[i]
            h = min(h, edges[i][1] * (nx * p[0] + ny * p[1] - c))
    return h


def wall_oracle(fp, edges, z_eave, z_base, a, b, n=400000):
    L = math.hypot(b[0] - a[0], b[1] - a[1])
    s = 0.0
    for i in range(n):
        t = (i + 0.5) / n
        p = (a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]))
        s += (z_eave + roof_height(fp, edges, p) - z_base)
    return s * L / n


# ------------------------------------------------------------------------------------------------------------------------------
# openings by explicit 3D vertices
def newell_area(v):
    nx = ny = nz = 0.0
    for i in range(len(v)):
        p, q = v[i], v[(i + 1) % len(v)]
        nx += (p[1] - q[1]) * (p[2] + q[2])
        ny += (p[2] - q[2]) * (p[0] + q[0])
        nz += (p[0] - q[0]) * (p[1] + q[1])
    return 0.5 * math.sqrt(nx * nx + ny * ny + nz * nz)


def det3(a, b, c):
    return (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0]))


def prism_volume(top, bot):
    """closed mesh of a prism with a convex counter clockwise (seen from above) top polygon: signed tetrahedra from the origin"""
    n = len(top)
    tris = []
    for i in range(1, n - 1):
        tris.append((top[0], top[i], top[i + 1]))
        tris.append((bot[0], bot[i + 1], bot[i]))
    for i in range(n):
        j = (i + 1) % n
        tris.append((top[i], bot[j], top[j]))
        tris.append((top[i], bot[i], bot[j]))
    return abs(sum(det3(*t) for t in tris) / 6.0)


def opening_oracle(sketch, s, t):
    top = [(x, y, s * x) for x, y in sketch]
    k = math.sqrt(1.0 + s * s)
    cos_t = math.cos(math.atan(s))
    # perpendicular cut: shift every vertex by t along the downward unit normal (s, 0, -1) / k
    bot_p = [(x + t * s / k, y, z - t / k) for x, y, z in top]
    # vertical cut: the vertical thickness that has normal thickness t is t / cos(tilt)
    bot_v = [(x, y, z - t / cos_t) for x, y, z in top]
    plan = abs(shoelace(sketch))
    face = newell_area(top)
    res = {
        "plan_area": plan,
        "face_area": face,
        "perp_vol": prism_volume(top, bot_p),
        "perp_shift": bot_p[0][0] - top[0][0],
        "perp_plan_bottom": abs(shoelace([(x, y) for x, y, _ in bot_p])),
        "vert_vol": prism_volume(top, bot_v),
        "vert_plan_bottom": abs(shoelace([(x, y) for x, y, _ in bot_v])),
    }
    assert abs(res["perp_vol"] - res["vert_vol"]) < 1e-9 * max(1.0, res["vert_vol"])
    assert abs(res["perp_plan_bottom"] - plan) < 1e-12
    return res


def ngon(cx, cy, r, n, rot=0.0):
    return [(cx + r * math.cos(rot + 2 * math.pi * i / n), cy + r * math.sin(rot + 2 * math.pi * i / n)) for i in range(n)]


# ------------------------------------------------------------------------------------------------------------------------------
# ceilings
def lift_plane(poly, s, phi_deg):
    c, sn = math.cos(math.radians(phi_deg)), math.sin(math.radians(phi_deg))
    return [(x, y, s * (x * c + y * sn) + 3.0) for x, y in poly]


def ceiling_oracle(outer, holes, s, phi):
    a = newell_area(lift_plane(outer, s, phi))
    for h in holes:
        a -= newell_area(lift_plane(h, s, phi))
    return a


# ------------------------------------------------------------------------------------------------------------------------------
# rooms on a cell grid
def grid_case(cells, closed_pairs, cs):
    """cells: set of (i, j); closed_pairs: set of frozenset({cell_a, cell_b}) adjacent cells with a wall between them.
    Returns segments (one per cell side that is a wall) and the expected faces (rooms = connected components)."""
    segs = []

    def side(i, j, d):
        x0, y0 = i * cs, j * cs
        if d == 0:
            return ((x0, y0), (x0 + cs, y0))          # south
        if d == 1:
            return ((x0 + cs, y0), (x0 + cs, y0 + cs))  # east
        if d == 2:
            return ((x0 + cs, y0 + cs), (x0, y0 + cs))  # north
        return ((x0, y0 + cs), (x0, y0))              # west

    nb = [(0, -1), (1, 0), (0, 1), (-1, 0)]
    for (i, j) in sorted(cells):
        for d, (di, dj) in enumerate(nb):
            other = (i + di, j + dj)
            if other not in cells:
                segs.append(side(i, j, d))
            elif frozenset({(i, j), other}) in closed_pairs and (i, j) < other:
                segs.append(side(i, j, d))
    seen = set()
    faces = []
    for c0 in sorted(cells):
        if c0 in seen:
            continue
        comp = [c0]
        seen.add(c0)
        q = [c0]
        while q:
            i, j = q.pop()
            for di, dj in nb:
                o = (i + di, j + dj)
                if o in cells and o not in seen and frozenset({(i, j), o}) not in closed_pairs:
                    seen.add(o)
                    comp.append(o)
                    q.append(o)
        a = len(comp) * cs * cs
        faces.append((a, a, 0))
    return segs, sorted(faces, key=lambda t: (round(t[0], 6), round(t[1], 6), t[2]))


def rect_cells(w, h):
    return {(i, j) for i in range(w) for j in range(h)}


def walls_between(cells, lines_x=(), lines_y=(), gaps=()):
    """closed pairs for full dividers: lines_x = list of x indices (wall between column x-1 and x), lines_y likewise; gaps: cell pairs left open"""
    closed = set()
    for (i, j) in cells:
        for x in lines_x:
            if i == x and (i - 1, j) in cells:
                closed.add(frozenset({(i, j), (i - 1, j)}))
        for y in lines_y:
            if j == y and (i, j - 1) in cells:
                closed.add(frozenset({(i, j), (i, j - 1)}))
    for g in gaps:
        closed.discard(frozenset(g))
    return closed


def nested_case(loops):
    """loops: list of (polygon, parent index or -1) with polygons listed outer first; faces per loop with the polygons nested directly inside removed"""
    faces = []
    for i, (p, par) in enumerate(loops):
        g = abs(shoelace(p))
        kids = [abs(shoelace(q)) for j, (q, pp) in enumerate(loops) if pp == i]
        faces.append((g, g - sum(kids), len(kids)))
    segs = []
    for p, _ in loops:
        for i in range(len(p)):
            segs.append((p[i], p[(i + 1) % len(p)]))
    return segs, sorted(faces, key=lambda t: (round(t[0], 6), round(t[1], 6), t[2]))


# ------------------------------------------------------------------------------------------------------------------------------
# wall layers
def layer_positions(fin, core, fout):
    """positions along the wall axis measured from the OUTER face: outer finish [0, fout], core [fout, fout + core], inner finish [fout + core, t]"""
    t = fin + core + fout
    centre = t / 2.0
    pos = [t, centre, fout + core, fout + core / 2.0]  # WallFinish, WallCenter, CoreFace, CoreCenter (room side = inner finish side)
    return [p - centre for p in pos], t


def offset_oracle(poly, dist):
    """polygon moved inward by dist[i] per edge: the convex intersection of the offset half planes, by clipping a large box"""
    lines = edge_lines(poly)
    box = [(-1e4, -1e4), (1e4, -1e4), (1e4, 1e4), (-1e4, 1e4)]
    for i, (nx, ny, c) in enumerate(lines):
        box = clip(box, nx, ny, -c - dist[i])
    return box


# ------------------------------------------------------------------------------------------------------------------------------
def build():
    D = {}
    # ---- roofs -----------------------------------------------------------------------------------------------------------
    T = lambda s: (1, s)
    N = lambda: (0, 0.0)
    roofs_diff = [
        ("trapezoid 12 x 5 (top 6), slopes 0.5 0.8 0.4 0.8", [(0, 0), (12, 0), (9, 5), (3, 5)], [T(0.5), T(0.8), T(0.4), T(0.8)]),
        ("right triangle 8 x 6, slopes 0.5 0.75 0.3", [(0, 0), (8, 0), (0, 6)], [T(0.5), T(0.75), T(0.3)]),
        ("pentagon, slopes 0.3 0.6 0.45 0.9 0.6", [(0, 0), (8, 0), (10, 4), (4, 7), (-2, 4)], [T(0.3), T(0.6), T(0.45), T(0.9), T(0.6)]),
        ("rectangle 7 x 5, four slopes 0.3 0.6 0.9 1.2", [(0, 0), (7, 0), (7, 5), (0, 5)], [T(0.3), T(0.6), T(0.9), T(1.2)]),
        ("regular hexagon side 4, equal slope 0.5", [(4 * math.cos(math.pi / 3 * i), 4 * math.sin(math.pi / 3 * i)) for i in range(6)], [T(0.5)] * 6),
        ("kite, slopes 0.35 0.7 0.7 0.35", [(0, 0), (5, 2), (0, 8), (-3, 2)], [T(0.35), T(0.7), T(0.7), T(0.35)]),
    ]
    roofs_flags = [
        ("rectangle 10 x 6, one sloped edge (mono pitch) 0.5", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.5), N(), N(), N()]),
        ("rectangle 10 x 6, mono pitch on the east edge 0.4", [(0, 0), (10, 0), (10, 6), (0, 6)], [N(), T(0.4), N(), N()]),
        ("rectangle 10 x 6, two adjacent sloped edges 0.5 0.5", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.5), T(0.5), N(), N()]),
        ("rectangle 8 x 5, two adjacent sloped edges 0.5 0.8", [(0, 0), (8, 0), (8, 5), (0, 5)], [N(), N(), T(0.5), T(0.8)]),
        ("rectangle 6 x 10, gable along x (ridge turned) 0.5", [(0, 0), (6, 0), (6, 10), (0, 10)], [N(), T(0.5), N(), T(0.5)]),
        ("trapezoid 12 x 5, gable on the parallel edges 0.5 0.8", [(0, 0), (12, 0), (9, 5), (3, 5)], [T(0.5), N(), T(0.8), N()]),
        ("right triangle 8 x 6, one sloped edge 0.6", [(0, 0), (8, 0), (0, 6)], [T(0.6), N(), N()]),
        ("right triangle 8 x 6, two sloped edges 0.6 0.4", [(0, 0), (8, 0), (0, 6)], [T(0.6), T(0.4), N()]),
        ("pentagon, alternate edges sloped 0.5", [(0, 0), (8, 0), (10, 4), (4, 7), (-2, 4)], [T(0.5), N(), T(0.5), N(), T(0.5)]),
    ]

    def roof_rows(cases):
        out = []
        for label, fp, e in cases:
            o = roof_oracle([(float(a), float(b)) for a, b in fp], e)
            out.append((label, fp, e, o))
        return out

    D["roofs_diff"] = roof_rows(roofs_diff)
    D["roofs_flags"] = roof_rows(roofs_flags)
    # sanity: hand values
    sq = roof_oracle([(0.0, 0.0), (6.0, 0.0), (6.0, 6.0), (0.0, 6.0)], [T(0.5)] * 4)
    assert abs(sq["volume"] - 18.0) < 1e-6 and abs(sq["ridge"] - 1.5) < 1e-9          # pyramid h * A / 3 = 1.5 * 36 / 3
    mono = roof_oracle([(0.0, 0.0), (10.0, 0.0), (10.0, 6.0), (0.0, 6.0)], [T(0.5), N(), N(), N()])
    assert abs(mono["volume"] - 90.0) < 1e-6 and abs(mono["ridge"] - 3.0) < 1e-9      # wedge: 0.5 * 6 * 3 / 2 * 10 = 90
    assert abs(mono["surface"] - 60.0 * math.sqrt(1.25)) < 1e-6
    tri = roof_oracle([(0.0, 0.0), (8.0, 0.0), (0.0, 6.0)], [T(0.5)] * 3)
    r_in = (8 * 6) / (8 + 6 + 10)  # inradius 2
    assert abs(tri["ridge"] - 0.5 * r_in) < 1e-9 and abs(tri["volume"] - 24.0 * (0.5 * r_in) / 3.0) < 1e-6

    ov_spec = [
        ("trapezoid 12 x 5, slopes 0.5 0.8 0.4 0.8, overhangs 0.5 0.3 0.6 0.3", 0, [0.5, 0.3, 0.6, 0.3]),
        ("pentagon, slopes 0.3 0.6 0.45 0.9 0.6, overhangs 0.2 0.4 0.3 0.5 0.1", 2, [0.2, 0.4, 0.3, 0.5, 0.1]),
        ("rectangle 7 x 5, four slopes, overhangs 0.6 0.2 0.4 0.8", 3, [0.6, 0.2, 0.4, 0.8]),
        ("kite, slopes 0.35 0.7 0.7 0.35, overhang 0.45 on every edge", 5, [0.45] * 4),
    ]
    D["roof_over"] = []
    for label, idx, ov in ov_spec:
        _, fp, e, o = D["roofs_diff"][idx]
        fpf = [(float(a), float(b)) for a, b in fp]
        outline = abs(shoelace(offset_oracle(fpf, [-x for x in ov])))
        D["roof_over"].append((label, fp, e, ov, o["volume"], o["ridge"], outline))
    D["roof_refuse"] = [
        ("clockwise rectangle with slopes", [(0, 0), (0, 6), (10, 6), (10, 0)], [T(0.5)] * 4),
        ("edge list shorter than the footprint", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.5)] * 3),
        ("no sloped edge", [(0, 0), (10, 0), (10, 6), (0, 6)], [N()] * 4),
        ("a sloped edge with slope 0", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.0), N(), N(), N()]),
        ("a sloped edge with a negative slope", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(-0.5), T(0.5), T(0.5), T(0.5)]),
        ("a two-point footprint", [(0, 0), (10, 0)], [T(0.5), T(0.5)]),
        ("edge list longer than the footprint", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.5)] * 5),
        ("a negative overhang", [(0, 0), (10, 0), (10, 6), (0, 6)], [T(0.5)] * 4, -0.1),
    ]

    # ---- wall tops under roofs -------------------------------------------------------------------------------------------
    rect = [(0.0, 0.0), (10.0, 0.0), (10.0, 6.0), (0.0, 6.0)]
    trap = [(0.0, 0.0), (12.0, 0.0), (9.0, 5.0), (3.0, 5.0)]
    pent = [(0.0, 0.0), (8.0, 0.0), (10.0, 4.0), (4.0, 7.0), (-2.0, 4.0)]
    walls_spec = [
        ("hip 10 x 6 slope 0.5, wall along the ridge line y = 3", rect, [T(0.5)] * 4, 3.0, 0.0, (0, 3), (10, 3)),
        ("hip 10 x 6 slope 0.5, diagonal wall corner to corner", rect, [T(0.5)] * 4, 3.0, 0.0, (0, 0), (10, 6)),
        ("hip 10 x 6 slope 0.5, wall across the hip at x = 2", rect, [T(0.5)] * 4, 3.2, 0.5, (2, 0), (2, 6)),
        ("mono pitch 10 x 6 slope 0.5, wall across the fall at x = 4", rect, [T(0.5), N(), N(), N()], 2.8, 0.0, (4, 0), (4, 6)),
        ("mono pitch 10 x 6 slope 0.5, wall along the fall direction y = 2", rect, [T(0.5), N(), N(), N()], 2.8, 0.0, (0, 2), (10, 2)),
        ("corner shed 10 x 6 slopes 0.5 0.5, diagonal wall", rect, [T(0.5), T(0.5), N(), N()], 3.0, 0.5, (0, 6), (10, 0)),
        ("trapezoid slopes 0.5 0.8 0.4 0.8, wall along y = 2.5", trap, [T(0.5), T(0.8), T(0.4), T(0.8)], 3.0, 0.0, (1.5, 2.5), (10.5, 2.5)),
        ("trapezoid slopes 0.5 0.8 0.4 0.8, oblique wall", trap, [T(0.5), T(0.8), T(0.4), T(0.8)], 3.0, 1.0, (3, 5), (12, 0)),
        ("pentagon slopes 0.3 0.6 0.45 0.9 0.6, wall through the middle", pent, [T(0.3), T(0.6), T(0.45), T(0.9), T(0.6)], 2.5, 0.0, (-1, 4), (9, 4)),
        ("gable 10 x 6 slope 0.5 on the long edges, west end wall", rect, [T(0.5), N(), T(0.5), N()], 3.0, 0.0, (0, 0), (0, 6)),
    ]
    D["walls"] = []
    for label, fp, e, ze, zb, a, b in walls_spec:
        D["walls"].append((label, fp, e, ze, zb, a, b, wall_oracle(fp, e, ze, zb, a, b)))

    # ---- openings --------------------------------------------------------------------------------------------------------
    shapes = [
        ("square 2 x 2", [(3.0, 1.0), (5.0, 1.0), (5.0, 3.0), (3.0, 3.0)]),
        ("triangle 3-4-5", [(0.5, 0.5), (3.5, 0.5), (0.5, 4.5)]),
        ("hexagon side 1", ngon(2.0, 2.0, 1.0, 6)),
        ("rectangle 1.5 x 0.8", [(1.0, 1.0), (2.5, 1.0), (2.5, 1.8), (1.0, 1.8)]),
    ]
    D["open_perp"] = []
    for slope in [0.0, -0.4, 0.3, 1.0]:
        for si, (sl, sk) in enumerate(shapes):
            t = 0.2 if si % 2 == 0 else 0.35
            D["open_perp"].append(("%s on slope %s, thickness %s" % (sl, slope, t), slope, t, opening_oracle(sk, slope, t)))
    D["open_vert"] = []
    for slope in [0.25, 0.5, 1.0, 1.5, -0.6]:
        for si, (sl, sk) in enumerate(shapes):
            t = 0.15 if si % 2 == 0 else 0.3
            D["open_vert"].append(("%s on slope %s, thickness %s" % (sl, slope, t), slope, t, opening_oracle(sk, slope, t)))

    # ---- ceilings --------------------------------------------------------------------------------------------------------
    Lshape = [(0.0, 0.0), (8.0, 0.0), (8.0, 3.0), (4.0, 3.0), (4.0, 6.0), (0.0, 6.0)]
    hexa = ngon(0.0, 0.0, 4.0, 6)
    ceil_spec = [
        ("L shape, a square and a rectangular opening, slope 0.2 toward 30 degrees", Lshape, [[(1.0, 1.0), (2.0, 1.0), (2.0, 2.0), (1.0, 2.0)], [(5.0, 0.5), (7.0, 0.5), (7.0, 2.0), (5.0, 2.0)]], 0.2, 30.0),
        ("right triangle 9 x 6, triangular opening, slope 0.75 toward 0 degrees", [(0.0, 0.0), (9.0, 0.0), (0.0, 6.0)], [[(1.0, 1.0), (3.0, 1.0), (1.0, 2.5)]], 0.75, 0.0),
        ("hexagon R = 4, square opening, slope 0.5 toward 90 degrees", hexa, [[(-1.0, -1.0), (1.0, -1.0), (1.0, 1.0), (-1.0, 1.0)]], 0.5, 90.0),
        ("square 5 x 5, three openings (one clockwise), slope 1.0 toward 0 degrees", [(0.0, 0.0), (5.0, 0.0), (5.0, 5.0), (0.0, 5.0)], [[(0.5, 0.5), (1.5, 0.5), (1.5, 1.5), (0.5, 1.5)], [(3.0, 3.0), (3.0, 4.0), (4.0, 4.0), (4.0, 3.0)], [(2.0, 0.5), (3.0, 0.5), (2.5, 1.5)]], 1.0, 0.0),
        ("square 5 x 5, no opening, slope 0 (flat)", [(0.0, 0.0), (5.0, 0.0), (5.0, 5.0), (0.0, 5.0)], [], 0.0, 0.0),
        ("rectangle 7 x 4 turned 20 degrees, rectangular opening, slope -0.35 toward 180 degrees", [(p[0] * math.cos(0.35) - p[1] * math.sin(0.35), p[0] * math.sin(0.35) + p[1] * math.cos(0.35)) for p in [(0.0, 0.0), (7.0, 0.0), (7.0, 4.0), (0.0, 4.0)]], [[(p[0] * math.cos(0.35) - p[1] * math.sin(0.35), p[0] * math.sin(0.35) + p[1] * math.cos(0.35)) for p in [(1.0, 1.0), (2.5, 1.0), (2.5, 2.0), (1.0, 2.0)]]], -0.35, 180.0),
    ]
    D["ceil"] = []
    for label, o, h, s, phi in ceil_spec:
        D["ceil"].append((label, o, h, s, ceiling_oracle(o, h, s, phi)))

    # ---- rooms: separation lines on a grid -----------------------------------------------------------------------------------
    g = []
    c = rect_cells(6, 4)
    g.append(("6 x 4 cells of 1, two full dividers at x = 2 and x = 4: three rooms of 8", 1.0, c, walls_between(c, lines_x=(2, 4))))
    g.append(("6 x 4 cells, dividers at x = 2 (full) and x = 4 with a one cell gap: rooms 8 and 16", 1.0, c, walls_between(c, lines_x=(2, 4), gaps=[((3, 1), (4, 1))])))
    cl = {(i, j) for i in range(6) for j in range(6) if not (i >= 3 and j >= 3)}
    g.append(("L plan of 6 x 6 cells less a 3 x 3 corner, a divider along y = 3 from x = 0 to 3: rooms 9 and 18", 1.0, cl, walls_between(cl, lines_y=(3,))))
    cg = rect_cells(4, 4)
    g.append(("4 x 4 cells of 1.5 all separated: sixteen rooms of 2.25", 1.5, cg, walls_between(cg, lines_x=(1, 2, 3), lines_y=(1, 2, 3))))
    cg2 = rect_cells(3, 3)
    g.append(("3 x 3 cells of 2, all separated except two openings: rooms by connectivity", 2.0, cg2, walls_between(cg2, lines_x=(1, 2), lines_y=(1, 2), gaps=[((0, 0), (1, 0)), ((1, 0), (1, 1)), ((2, 2), (2, 1))])))
    ct = rect_cells(6, 4)
    g.append(("6 x 4 cells, a T of dividers (full at x = 3, half at y = 2 on the right): rooms 12, 6, 6", 1.0, ct, walls_between(ct, lines_x=(3,), lines_y=(2,)) - {frozenset({(i, j), (i, j - 1)}) for i in range(0, 3) for j in (2,)}))
    def closet_walls(cells, closet):
        out = set()
        for (i, j) in closet:
            for di, dj in ((0, -1), (1, 0), (0, 1), (-1, 0)):
                o = (i + di, j + dj)
                if o in cells and o not in closet:
                    out.add(frozenset({(i, j), o}))
        return out

    cf = rect_cells(6, 5)
    g.append(("6 x 5 cells, a 2 x 1 closet in the south-west corner, flush with two walls: rooms 2 and 28", 1.0, cf, closet_walls(cf, {(0, 0), (1, 0)})))
    g.append(("6 x 5 cells, a 2 x 1 closet flush with the south wall away from the corners: rooms 2 and 28", 1.0, cf, closet_walls(cf, {(2, 0), (3, 0)})))
    g.append(("6 x 5 cells of 1.5, a 1 x 2 closet flush with the west wall: rooms 4.5 and 63", 1.5, cf, closet_walls(cf, {(0, 2), (0, 3)})))
    D["rooms_sep"] = []
    gap_segs = [((0.0, 0.0), (4.0, 0.0)), ((4.0, 0.0), (4.0, 2.0)), ((4.0, 2.0), (0.0, 2.0)), ((0.0, 2.0), (0.0, 0.0)), ((2.0, 0.0), (2.0, 1.0)), ((2.0, 1.0 + 5e-7), (2.0, 2.0))]
    for label, cs, cells, closed in g:
        segs, faces = grid_case(cells, closed, cs)
        D["rooms_sep"].append((label, segs, faces))
    tee = [((0.0, 0.0), (3.0, 0.0)), ((3.0, 0.0), (6.0, 0.0)), ((6.0, 0.0), (6.0, 4.0)), ((6.0, 4.0), (3.0, 4.0)), ((3.0, 4.0), (0.0, 4.0)), ((0.0, 4.0), (0.0, 2.0)), ((0.0, 2.0), (0.0, 0.0)),
           ((0.0, 2.0), (3.0, 2.0)), ((3.0, 0.0), (3.0, 2.0)), ((3.0, 4.0), (3.0, 2.0))]
    D["rooms_sep"].append(("6 x 4 plan, a T of dividers meeting at (3, 2) as the last node listed: rooms 6, 6 and 12", tee, [(6.0, 6.0, 0), (6.0, 6.0, 0), (12.0, 12.0, 0)]))
    tiny = [((0.0, 0.0), (1e-4, 0.0)), ((1e-4, 0.0), (1e-4, 9.5e-5)), ((1e-4, 9.5e-5), (0.0, 9.5e-5)), ((0.0, 9.5e-5), (0.0, 0.0)),
            ((5.0, 5.0), (5.0001, 5.0)), ((5.0001, 5.0), (5.0001, 5.000105)), ((5.0001, 5.000105), (5.0, 5.000105)), ((5.0, 5.000105), (5.0, 5.0))]
    D["rooms_sep"].append(("two tiny closed loops of 9.5e-9 and 1.05e-8: only the larger is a region", tiny, [(abs(shoelace([(5.0, 5.0), (5.0001, 5.0), (5.0001, 5.000105), (5.0, 5.000105)])),) * 2 + (0,)]))
    zero = [((1.0, 1.0), (1.0, 1.0))] + [((0.0, 0.0), (4.0, 0.0)), ((4.0, 0.0), (4.0, 2.0)), ((4.0, 2.0), (0.0, 2.0)), ((0.0, 2.0), (0.0, 0.0)), ((2.0, 0.0), (2.0, 2.0))]
    D["rooms_sep"].append(("4 x 2 box with a partition, and a zero-length segment listed first: two rooms of 4", zero, [(4.0, 4.0, 0), (4.0, 4.0, 0)]))
    D["rooms_sep"].append(("4 x 2 box, partition with a 5e-7 gap between its two collinear segments: one room of 8", gap_segs, [(8.0, 8.0, 0)]))

    # ---- rooms: nested loops ---------------------------------------------------------------------------------------------
    def sq(x0, y0, x1, y1):
        return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]

    nl = []
    nl.append(("concentric squares 10, 6, 2", [(sq(0, 0, 10, 10), -1), (sq(2, 2, 8, 8), 0), (sq(4, 4, 6, 6), 1)]))
    nl.append(("room 12 x 8 with closets 3 x 3 and 2 x 2 and a 1 x 1 pillar inside the larger closet", [(sq(0, 0, 12, 8), -1), (sq(1, 1, 4, 4), 0), (sq(7, 2, 9, 4), 0), (sq(2, 2, 3, 3), 1)]))
    nl.append(("room 10 x 6 with a diamond loop inside", [(sq(0, 0, 10, 6), -1), ([(5, 1), (8, 3), (5, 5), (2, 3)], 0)]))
    nl.append(("three siblings of 1, 2 and 3 inside one room 20 x 5", [(sq(0, 0, 20, 5), -1), (sq(1, 1, 2, 2), 0), (sq(5, 1, 7, 3), 0), (sq(10, 1, 13, 4), 0)]))
    Lroom = [(0, 0), (8, 0), (8, 3), (4, 3), (4, 6), (0, 6)]
    nl.append(("L shaped room 36 with a closet whose corners lie on the line of the inner wall beyond its end", [(Lroom, -1), (sq(2, 3, 3, 4), 0)]))
    nl.append(("L shaped room 36 with a closet whose corners lie on the line of the other wall beyond its end", [(Lroom, -1), (sq(3, 1, 4, 2), 0)]))
    nl.append(("room 10 x 6 at (2, 3) with a closet 2e-8 above the south wall: a hole", [(sq(2, 3, 12, 9), -1), (sq(4, 3 + 2e-8, 6, 5), 0)]))
    nl.append(("room 10 x 6 at (2, 3) with a closet 9.5e-9 above the south wall: touching, no hole", [(sq(2, 3, 12, 9), -1), (sq(4, 3 + 9.5e-9, 6, 5), -1)]))
    dia = [(5, 0), (10, 5), (5, 10), (0, 5)]
    for g_, lab in ((2e-8, "a hole"), (9.5e-9, "touching, no hole")):
        px, py = 7.5 - g_ / math.sqrt(2), 2.5 + g_ / math.sqrt(2)
        nl.append(("diamond room of side 7.07 with a triangular closet whose tip is %s from the oblique wall: %s" % (g_, lab), [(dia, -1), ([(px, py), (6, 3), (6, 4.5)], 0 if g_ > 1e-8 else -1)]))
    nl.append(("triangular room 12 x 9 with a closet 2 x 1", [([(0, 0), (12, 0), (0, 9)], -1), (sq(2, 1, 4, 2), 0)]))
    nl.append(("pentagonal room with a closet 2 x 1", [([(0, 0), (8, 0), (10, 4), (4, 7), (-2, 4)], -1), (sq(3, 2, 5, 3), 0)]))
    def box_segs(x0, y0, x1, y1):
        return [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]

    D["rooms_order"] = []
    for label, ys in (("4 x 6 plan with dividers at y = 1 and 3: heights 1, 2, 3", (0, 1, 3, 6)), ("4 x 6 plan with dividers at y = 3 and 5: heights 3, 2, 1", (0, 3, 5, 6))):
        segs = []
        for a_, b_ in zip(ys, ys[1:]):
            segs += box_segs(0.0, float(a_), 4.0, float(b_))
        rooms_ = [(4.0 * (b_ - a_), (a_ + b_) / 2.0) for a_, b_ in zip(ys, ys[1:])]
        D["rooms_order"].append((label, segs, [(a, a, 0) for a, cy in sorted(rooms_, key=lambda t: t[1])]))
    bx = [(0.0, 0.0, 2.0, 2.0), (3.0, 3.0, 6.0, 6.0), (7.0, 1.0, 8.0, 2.5)]
    segs = []
    for b_ in bx:
        segs += box_segs(*b_)
    cen = sorted(((b_[2] - b_[0]) * (b_[3] - b_[1]), (b_[1] + b_[3]) / 2.0) for b_ in bx)
    D["rooms_order"].append(("three separate boxes of areas 4, 9 and 1.5 at centroid heights 1, 4.5 and 1.75", segs, [(a, a, 0) for a, cy in sorted(cen, key=lambda t: t[1])]))
    ties = [(8.0, 0.0, 10.0, 2.0), (0.0, 0.0, 1.0, 2.0), (3.0, 0.0, 6.0, 2.0)]
    segs = []
    for b_ in ties:
        segs += box_segs(*b_)
    D["rooms_order"].append(("three boxes at the same height listed right to left: ordered by x, areas 2, 6, 4", segs, [(2.0, 2.0, 0), (6.0, 6.0, 0), (4.0, 4.0, 0)]))
    D["rooms_nest"] = []
    for label, loops in nl:
        segs, faces = nested_case(loops)
        D["rooms_nest"].append((label, segs, faces, sum(abs(shoelace(p)) for p, par in loops if par == -1)))

    # ---- layered walls ---------------------------------------------------------------------------------------------------
    stacks = [(0.02, 0.20, 0.05), (0.10, 0.25, 0.02), (0.0, 0.30, 0.0), (0.015, 0.14, 0.03), (0.05, 0.10, 0.12)]
    D["stacks"] = []
    for fin, core, fout in stacks:
        d, t = layer_positions(fin, core, fout)
        D["stacks"].append((fin, core, fout, d, t))
    D["room_off"] = []
    combos = [
        ("10 x 6, all walls stack 0, finish faces", [0, 0, 0, 0], 0),
        ("10 x 6, walls S E N W stacks 0 1 0 1, core faces", [0, 1, 0, 1], 2),
        ("10 x 6, walls S E N W stacks 3 4 2 1, core centres", [3, 4, 2, 1], 3),
        ("10 x 6, walls S E N W stacks 1 3 4 0, centre lines", [1, 3, 4, 0], 1),
        ("10 x 6, walls S E N W stacks 4 4 1 2, finish faces", [4, 4, 1, 2], 0),
        ("10 x 6, walls S E N W stacks 2 0 3 1, core faces", [2, 0, 3, 1], 2),
    ]
    for label, idx, opt in combos:
        dd = [D["stacks"][i][3][opt] for i in idx]
        area = (10.0 - dd[3] - dd[1]) * (6.0 - dd[0] - dd[2])
        D["room_off"].append((label, [D["stacks"][i][:3] for i in idx], opt, area))

    # ---- polygon offsets -------------------------------------------------------------------------------------------------
    off_spec = [
        ("trapezoid 12 x 5 inward 0.3 0.1 0.2 0.1", trap, [0.3, 0.1, 0.2, 0.1]),
        ("pentagon inward 0.2 0.35 0.1 0.25 0.15", pent, [0.2, 0.35, 0.1, 0.25, 0.15]),
        ("right triangle 8 x 6 inward 0.1 0.2 0.3", [(0.0, 0.0), (8.0, 0.0), (0.0, 6.0)], [0.1, 0.2, 0.3]),
        ("rectangle 10 x 6 inward 0.25 0.05 0.25 0.05", rect, [0.25, 0.05, 0.25, 0.05]),
        ("trapezoid 12 x 5 outward 0.15 0.1 0.2 0.1", trap, [-0.15, -0.1, -0.2, -0.1]),
        ("rectangle 10 x 6 inward on two edges and outward on two", rect, [0.2, -0.1, 0.3, -0.25]),
        ("pentagon outward 0.1 0.2 0.3 0.1 0.2", pent, [-0.1, -0.2, -0.3, -0.1, -0.2]),
    ]
    D["off"] = []
    for label, poly, dist in off_spec:
        out = offset_oracle(poly, dist)
        D["off"].append((label, poly, dist, 1, abs(shoelace(out)), out))
    # footprints at layered walls: outer finish face and core outer face, per edge stacks
    lay = []
    for label, idx, kind in [("rectangle 10 x 6, walls S E N W stacks 0 1 2 3, outer finish faces", [0, 1, 2, 3], "finish"),
                             ("rectangle 10 x 6, walls S E N W stacks 4 3 1 0, core outer faces", [4, 3, 1, 0], "core")]:
        dist = []
        for i in idx:
            fin, core, fout, _, t = D["stacks"][i]
            # centre line at t / 2 from the outer face: the outer finish face is t / 2 outward, the core outer face is t / 2 - fout outward
            dist.append(-(t / 2.0) if kind == "finish" else -(t / 2.0 - fout))
        out = offset_oracle(rect, dist)
        lay.append((label, rect, dist, 1, abs(shoelace(out)), out))
    D["off_layer"] = lay
    D["off_refuse"] = [
        ("rectangle with a vertex in the middle of an edge (adjacent parallel edges)", [(0.0, 0.0), (5.0, 0.0), (10.0, 0.0), (10.0, 6.0), (0.0, 6.0)], [0.1] * 5),
        ("rectangle with three distances for four edges", rect, [0.1, 0.1, 0.1]),
        ("a two-point polygon", [(0.0, 0.0), (5.0, 0.0)], [0.1, 0.1]),
    ]
    return D


# ------------------------------------------------------------------------------------------------------------------------------
def emit_data(D):
    o = []
    A = o.append
    A("// GENERATED by tools/xo/family_harness/gen_bim_geom.py - do not edit; regenerate with the script.")
    A("// Inputs and independently computed expected values of the bim4 geometry residual family (rows D8-REVIT-SPLIT-0007 ...).")
    A("#pragma once")
    A("")
    A('#include "../fam_bimgeom_types.h"')
    A("")
    A("namespace fambg {")
    A("")

    def roofs(name, rows, tol):
        A("static const std::vector<RoofCase> %s = {" % name)
        for label, fp, e, orc in rows:
            A("  {\"%s\", %s," % (label, pts(fp)))
            A("   {%s}," % ", ".join("{%d, %s}" % (s, f(sl)) for s, sl in e))
            nf = sum(1 for a in orc["facets"] if a > 0)
            A("   %d, {%s}, %s, %s, %s, %s}," % (nf, ", ".join(f(a) for a in orc["facets"]), f(orc["volume"]), f(orc["surface"]), f(orc["ridge"]), f(tol)))
        A("};")
        A("")

    roofs("kRoofsDiff", D["roofs_diff"], 2e-6)
    roofs("kRoofsFlags", D["roofs_flags"], 2e-6)
    A("static const std::vector<RoofOverhang> kRoofsOverhang = {")
    for label, fp, e, ov, vol, ridge, outline in D["roof_over"]:
        A("  {\"%s\", %s, {%s}, {%s}, %s, %s, %s, %s}," % (label, pts(fp), ", ".join("{%d, %s}" % (s_, f(sl)) for s_, sl in e), ", ".join(f(x) for x in ov), f(vol), f(ridge), f(outline), f(2e-6)))
    A("};")
    A("")
    A("static const std::vector<RoofRefusal> kRoofRefusals = {")
    for r_ in D["roof_refuse"]:
        label, fp, e = r_[0], r_[1], r_[2]
        A("  {\"%s\", %s, {%s}, %s}," % (label, pts(fp), ", ".join("{%d, %s}" % (s_, f(sl)) for s_, sl in e), f(r_[3] if len(r_) > 3 else 0.0)))
    A("};")
    A("")
    A("static const std::vector<WallCase> kWalls = {")
    for label, fp, e, ze, zb, a, b, area in D["walls"]:
        A("  {\"%s\", %s, {%s}, %s, %s, {%s, %s}, {%s, %s}, %s, %s}," % (label, pts(fp), ", ".join("{%d, %s}" % (s, f(sl)) for s, sl in e), f(ze), f(zb), f(a[0]), f(a[1]), f(b[0]), f(b[1]), f(area), f(1e-7)))
    A("};")
    A("")

    def opens(name, rows):
        A("static const std::vector<OpenCase> %s = {" % name)
        for label, s, t, r in rows:
            A("  {\"%s\", %s, %s, %s, %s, %s, %s, %s, %s}," % (label, f(s), f(t), f(r["plan_area"]), f(r["face_area"]), f(r["perp_vol"]), f(r["perp_shift"]), f(r["vert_vol"]), f(1e-11)))
        A("};")
        A("")

    opens("kOpenPerp", D["open_perp"])
    opens("kOpenVert", D["open_vert"])
    A("static const std::vector<CeilCase> kCeilings = {")
    for label, o_, h, s, area in D["ceil"]:
        A("  {\"%s\", %s, {%s}, %s, %s, %s}," % (label, pts(o_), ", ".join(pts(x) for x in h), f(s), f(area), f(1e-11)))
    A("};")
    A("")

    def rooms(name, rows, nested):
        A("static const std::vector<RoomCase> %s = {" % name)
        for r in rows:
            label, segs, faces = r[0], r[1], r[2]
            total = r[3] if nested else 0.0
            A("  {\"%s\", {%s}," % (label, ", ".join("{{%s, %s}, {%s, %s}}" % (f(a[0]), f(a[1]), f(b[0]), f(b[1])) for a, b in segs)))
            A("   {%s}, %s, %s}," % (", ".join("{%s, %s, %d}" % (f(g), f(n), h) for g, n, h in faces), f(total), f(1e-9)))
        A("};")
        A("")

    rooms("kRoomsSep", D["rooms_sep"], False)
    rooms("kRoomsNest", D["rooms_nest"], True)
    rooms("kRoomsOrder", [(l_, sg, fc) for l_, sg, fc in D["rooms_order"]], False)
    A("static const std::vector<StackCase> kStacks = {")
    for fin, core, fout, d, t in D["stacks"]:
        A("  {%s, %s, %s, {%s}, %s}," % (f(fin), f(core), f(fout), ", ".join(f(x) for x in d), f(1e-12)))
    A("};")
    A("")
    A("static const std::vector<RoomOffCase> kRoomOff = {")
    for label, st, opt, area in D["room_off"]:
        A("  {\"%s\", {%s}, %d, %s, %s}," % (label, ", ".join("{%s, %s, %s}" % (f(a), f(b), f(c)) for a, b, c in st), opt, f(area), f(1e-9)))
    A("};")
    A("")

    def offs(name, rows):
        A("static const std::vector<OffCase> %s = {" % name)
        for label, poly, dist, ok, area, out in rows:
            A("  {\"%s\", %s, {%s}, %d, %s, %s, %s}," % (label, pts(poly), ", ".join(f(x) for x in dist), ok, f(area), pts(out), f(1e-9)))
        A("};")
        A("")

    offs("kOffsets", D["off"])
    offs("kOffsetsLayered", D["off_layer"])
    A("static const std::vector<OffCase> kOffsetRefusals = {")
    for label, poly, dist in D["off_refuse"]:
        A("  {\"%s\", %s, {%s}, 0, 0.0, {}, 0.0}," % (label, pts(poly), ", ".join(f(x) for x in dist)))
    A("};")
    A("")
    A("}  // namespace fambg")
    A("")
    return "\n".join(o)


def rows_def(D):
    nd, nf, nw = len(D["roofs_diff"]), len(D["roofs_flags"]), len(D["walls"])
    r = []
    r.append(dict(
        id="D8-REVIT-SPLIT-0007", test="Sq28BimGeomRoofFootprintsSlopes",
        calls=[("c1", "the roof has one facet per sloped edge and each facet's plan area equals the level-set integral", "CheckRoofFacets(fambg::kRoofsDiff)"),
               ("c2", "the volume under the roof equals the integral of the plan area above each height", "CheckRoofVolume(fambg::kRoofsDiff)"),
               ("c3", "the true surface area equals the sum of facet plan area times sqrt(1 + slope^2)", "CheckRoofSurface(fambg::kRoofsDiff)"),
               ("c4", "the ridge height equals the greatest height reached over the footprint", "CheckRoofRidge(fambg::kRoofsDiff)"),
               ("c5", "a clockwise or two-point footprint, a mismatching edge list, no sloped edge, a sloped edge with a slope of zero or less, or a negative overhang gives no roof", "CheckRoofRefusals(fambg::kRoofRefusals)"),
               ("c6", "a per-edge overhang grows the roof outline by the offset polygon area, tiles it with the facets and leaves the volume over the footprint and the ridge height unchanged", "CheckRoofOverhang(fambg::kRoofsOverhang)")],
        statement="A roof over a convex footprint that is not a rectangle (trapezoid, right triangle, pentagon, regular hexagon, kite), or a rectangle whose four edges all carry a different slope, has one facet per sloped edge with the plan area of each facet, a volume under the roof, a true surface area and a ridge height that equal the values found by integrating the roof height over level sets of the footprint; a clockwise or two-point footprint, a mismatching edge list, no sloped edge, or a sloped edge with a slope of zero or less, or a negative overhang gives no roof; a per-edge overhang (0.1 to 0.8) grows the outline to the offset polygon, the facets tile the outline, and the volume over the footprint and the ridge height stay the same.",
        corpus="Six convex footprints with per-edge slopes (trapezoid 12 x 5, right triangle 8 x 6, pentagon, rectangle with four different slopes, regular hexagon, kite) built through ConvexRoof; expected facet areas, volume, surface and ridge from the level-set integral (half-plane clipping of the footprint at each height, Simpson's rule), checked in the generator against hand values for a square pyramid, a mono-pitch wedge and a triangle pyramid.",
        note="the sketching of the footprint, per-edge slopes on non-convex footprints and the footprint picking UI stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0011", test="Sq28BimGeomRoofEdgeFlagMixtures",
        calls=[("c1", "the facet count and each facet's plan area for the flag mixture equal the level-set integral", "CheckRoofFacets(fambg::kRoofsFlags)"),
               ("c2", "the volume under the roof for the flag mixture equals the level-set integral", "CheckRoofVolume(fambg::kRoofsFlags)"),
               ("c3", "the true surface area for the flag mixture equals the sum of facet area times sqrt(1 + slope^2)", "CheckRoofSurface(fambg::kRoofsFlags)"),
               ("c4", "the ridge height and its turning with the unflagged edges equals the greatest height over the footprint", "CheckRoofRidge(fambg::kRoofsFlags)")],
        statement="When only some edges of a convex footprint carry the slope-defining flag, the roof has one facet per flagged edge with the plan area, volume, true surface area and ridge height of the level-set integral, for a single flagged edge (mono pitch), two adjacent flagged edges, a ridge turned along x on a 6 x 10 footprint, and flag mixtures on a trapezoid, a right triangle and a pentagon.",
        corpus="Nine flag mixtures on rectangles, a trapezoid, a right triangle and a pentagon built through ConvexRoof; expected values from the level-set integral and the hand values of a mono-pitch wedge (volume 90, ridge 3).",
        note="the edge picking and the slope-defining toggle UI, and the hip, one-end hip and gable mixtures already pinned by the parent test, stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0010", test="Sq28BimGeomWallTopsUnderRoofFacets",
        calls=[("c1", "the area of a wall elevation under the roof equals the midpoint sum of eave plus roof height minus base along the wall", "CheckWallAreas(fambg::kWalls, false)"),
               ("c2", "the wall area does not depend on the direction in which the wall is given", "CheckWallAreas(fambg::kWalls, true)")],
        statement="The elevation area of a wall whose top follows a roof, for walls under hip, mono-pitch, corner-shed and gable roofs and under trapezoid and pentagon roofs with a different slope per edge, along, across and diagonal to the facets and with a raised base, equals the midpoint sum of the roof height along the wall, and does not depend on the direction in which the wall is given.",
        corpus="Ten walls under six roofs built through ConvexRoof; expected areas by a 400000-sample midpoint sum of eave elevation plus min over edges of slope times distance, minus the base elevation.",
        note="join cut order between roof and wall solids and non-convex footprints stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0020", test="Sq28BimGeomOpeningPerpendicular",
        calls=[("c1", "the volume removed by a perpendicular cut equals the volume of the closed 3D prism mesh", "CheckOpenPerpVolume(fambg::kOpenPerp)"),
               ("c2", "the plan area of the cut equals the shoelace area of the projected sketch", "CheckOpenPerpPlan(fambg::kOpenPerp)"),
               ("c3", "the lower outline is shifted horizontally by the normal thickness times sine of the tilt, with the sign of the slope", "CheckOpenPerpShift(fambg::kOpenPerp)")],
        statement="A cut perpendicular to a roof, floor or ceiling face for a sketch of area 4, 6, 2.598 or 1.2 (a square, triangle, hexagon and rectangle: shape names are labels of the sketched area) on a flat host, a descending host and rising hosts of slope 0.3 and 1.0 removes the volume of the closed prism built from the explicit 3D vertices, has the plan area of the projected sketch and a horizontal shift of the lower outline of thickness times slope over sqrt(1 + slope^2).",
        corpus="Sixteen sketches (4 shapes x slopes 0, -0.4, 0.3, 1.0, thickness 0.2 or 0.35); expected values from explicit 3D vertices: closed triangle-mesh volume, shoelace plan area, vertex displacement.",
        note="sketching an opening and picking the host face stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0021", test="Sq28BimGeomOpeningVertical",
        calls=[("c1", "the face area of a vertical cut equals the Newell area of the sketch lifted onto the plane", "CheckOpenVertFace(fambg::kOpenVert)"),
               ("c2", "the removed volume equals the volume of the closed 3D prism mesh with the vertical thickness", "CheckOpenVertVolume(fambg::kOpenVert)"),
               ("c3", "the upper and lower outlines coincide in plan: no shift and the plan area of the sketch", "CheckOpenVertNoShift(fambg::kOpenVert)"),
               ("c4", "the volume equals that of the perpendicular cut of the same face outline", "CheckOpenVertEqualsPerp(fambg::kOpenVert)")],
        statement="A cut along the vertical direction through a roof or floor of slope 0.25, 0.5, 1.0, 1.5 or -0.6, for a sketch of area 4, 6, 2.598 or 1.2 (a square, triangle, hexagon and rectangle: shape names are labels of the sketched area), has the face area of the lifted sketch, removes the volume of the closed prism built from the explicit 3D vertices with the vertical thickness equal to the normal thickness over the cosine of the tilt, has no shift between the upper and lower outline, and removes the same volume as a perpendicular cut of the same face outline.",
        corpus="Twenty sketches (4 shapes x slopes 0.25, 0.5, 1.0, 1.5, -0.6, thickness 0.15 or 0.3); expected values from explicit 3D vertices (Newell area, closed mesh volume).",
        note="shaft opening elements and the opening edit UI stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0012", test="Sq28BimGeomCeilingSurfaceArea",
        calls=[("c1", "the surface of a sloped ceiling over a boundary with openings equals the 3D polygon area of the boundary minus that of the openings", "CheckCeilingArea(fambg::kCeilings, false)"),
               ("c2", "the area does not depend on the winding of the boundary and the openings", "CheckCeilingArea(fambg::kCeilings, true)")],
        statement="The surface area of a sloped ceiling whose boundary is an L shape, a triangle, a hexagon, a square with three openings or a turned rectangle, with the plane built to rise along a direction turned by 0, 30, 90 or 180 degrees (the direction is a case label: the routine takes only the slope), including a descending slope, or flat, equals the 3D area of the boundary polygon on the sloped plane minus the 3D areas of its openings, whichever way round the boundary and the openings are wound.",
        corpus="Six boundaries with 0 to 3 openings; expected areas from the Newell vector of the 3D polygons on the plane z = 3 + s (x cos phi + y sin phi).",
        note="sketching the boundary in a ceiling plan and the slope-defining boundary line stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0018", test="Sq28BimGeomRoomSeparationGrids",
        calls=[("c1", "the rooms found in a plan divided by separation lines have the areas of the connected cells", "CheckRegions(fambg::kRoomsSep, false)"),
               ("c2", "the rooms found do not depend on the order or direction of the line work", "CheckRegions(fambg::kRoomsSep, true)"),
               ("c3", "the plain region finder with its default tolerance finds the same room areas", "CheckPlainRegions(fambg::kRoomsSep)"),
               ("c4", "the regions are listed from the lowest centroid upward", "CheckRegionOrder(fambg::kRoomsOrder)")],
        statement="For line work given as segments that already end on each other's end points, dividing a plan with separation lines that are closed at both ends splits it into the rooms of its connected cells, and a gap in a separation line keeps the neighbouring rooms joined, for a 6 x 4 plan with two dividers, with and without a gap, an L shaped plan, a 4 x 4 grid of 16 rooms, a 3 x 3 grid with three openings, a T of dividers, and closets flush with one or two walls (not nested, so no hole), whatever the order and direction of the lines; a gap of 5e-7 between two collinear separation segments does not close the plan; a closed loop enclosing less than about 1e-8 m2 is not a region (9.5e-9 is dropped, 1.05e-8 is kept); the plain region finder with its default tolerance gives the same rooms; a zero-length segment is ignored; rooms are listed from the lowest centroid upward (checked where the centroid heights differ).",
        corpus="Nine cell-grid plans (cell side 1, 1.5 or 2; every side is its own segment, so all segments end on each other's end points) one plan with a 5e-7 gap in a divider, a T of dividers, a zero-length segment, two tiny loops and three plans for the order of the regions; expected room areas by breadth-first connected components of the cells over open sides.",
        note="drawing a separation line as an element, its display and curved separators stay outside the claim. Splitting of crossing or T-meeting line work (the noding of BoundedRegions) is not claimed, and the noding tolerance is pinned only by a 5e-7 gap staying open, and the smallest region by the 9.5e-9 and 1.05e-8 loops."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0031", test="Sq28BimGeomRoomNestedLoops",
        calls=[("c1", "each closed loop inside a region is its own room and is removed from the net area of the region around it, with the holes counted", "CheckRegions(fambg::kRoomsNest, false)"),
               ("c2", "the net areas of all regions add up to the area of the loops that are not inside another", "CheckRegionNetSum(fambg::kRoomsNest)")],
        statement="Closed loops inside a bounded region (three concentric squares, two closets with a pillar in one, a rotated diamond, three siblings of different sizes, a closet in an L shaped room whose corners lie on the line of a wall beyond its end, in two positions) each give a room and are subtracted from the net area of the region directly around them, the hole counts are right, the net areas of all regions add up to the area of the loops that are not inside another, a closet 2e-8 above the wall is a hole and one 9.5e-9 above it touches the wall (touch tolerance 1e-8) and is not (the same against an oblique wall), and closets in a triangular and a pentagonal room are holes.",
        corpus="Eleven nested line-work cases; expected gross, net and hole counts from shoelace areas of the loops and their parents.",
        note="creating the room element in each region with one command, walls with thickness and linked-model bounding stay outside the claim. The noding of crossing or T-meeting lines is not claimed; the touch tolerance of the nesting test is pinned only by the 2e-8 and 9.5e-9 cases."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0022", test="Sq28BimGeomRoomBoundaryLayerStacks",
        calls=[("c1", "the distance from the wall centre line to the room boundary for the four boundary options equals the position of that boundary on the wall axis", "CheckStackOffsets(fambg::kStacks)"),
               ("c2", "the room area of a 10 x 6 plan whose four walls have different layer stacks equals (W minus the side offsets) times (L minus the end offsets)", "CheckRoomOffsetArea(fambg::kRoomOff)")],
        statement="For wall stacks with unequal inner and outer finish and a core (five stacks, including one whose inner finish is thicker than the outer one), the distance from the centre line to the room boundary at the wall finish, the wall centre, the core face and the core centre equals the position of that boundary on the axis through the wall, and a 10 x 6 room whose four walls carry different stacks has the area given by those four distances.",
        corpus="Five layer stacks times four boundary options, and six rooms with a different stack on each wall; expected distances from layer positions measured from the outer face of the wall.",
        note="which bounding elements bound each edge, curved walls and door openings stay outside the claim."))
    r.append(dict(
        id="D8-REVIT-SPLIT-0029", test="Sq28BimGeomFootprintOffsetUnequal",
        calls=[("c1", "a convex polygon moved inward by a different distance on every edge has the corners and area of the intersection of the offset half planes", "CheckOffsets(fambg::kOffsets, 0)"),
               ("c2", "negative distances move edges outward and mixed signs are allowed", "CheckOffsets(fambg::kOffsets, 1)"),
               ("c3", "the footprint at the outer finish face or the core outer face of walls with different stacks has the area and corners of the outward offset", "CheckOffsets(fambg::kOffsetsLayered, 1)"),
               ("c4", "a polygon with adjacent parallel edges, a distance list of the wrong length or fewer than three points is refused", "CheckOffsetRefusals(fambg::kOffsetRefusals)")],
        statement="A convex footprint (trapezoid, pentagon, triangle, rectangle) moved by a different distance on each edge, inward, outward or mixed, has the corners and area of the intersection of the offset half planes; moving a rectangle outward from the wall centre line to the outer finish face or the core outer face of walls with different layer stacks gives the matching outline; a polygon with two adjacent parallel edges, a mismatching distance list or fewer than three points is refused.",
        corpus="Seven unequal offsets of four footprints, two layered-wall outlines and three refusals; expected corners and areas from clipping a large box with the offset half planes.",
        note="non-convex footprints and which layer the offset is measured from in the wall type dialog stay outside the claim."))
    return r


def emit_tests(rows):
    o = []
    A = o.append
    A("// GENERATED by tools/xo/family_harness/gen_bim_geom.py - do not edit; regenerate with the script.")
    A("// One registered test per Register row; each runs only its own row's cases from data/fam_bimgeom_data.h through the shared checks of")
    A("// fam_bimgeom_support.h, whose expected values are computed outside the C++ (level sets, explicit 3D meshes, cell grids, layer positions).")
    A('#include "data/fam_bimgeom_data.h"')
    A('#include "fam_bimgeom_support.h"')
    A('#include "test_registry.h"')
    A("")
    for r in rows:
        A("D8_EXTRA_TEST(%s) {" % r["test"])
        for cid, text, call in r["calls"]:
            A("  // clause: %s %s" % (r["id"], cid))
            A("  fambg::%s;" % call.replace("(", "(\"%s\", " % r["id"], 1))
        A("}")
        A("")
    return "\n".join(o)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    D = build()
    rows = rows_def(D)
    outs = {}
    outs[OUT_DATA] = emit_data(D)
    outs[OUT_TESTS] = emit_tests(rows)
    jr = []
    for r in rows:
        jr.append({
            "id": r["id"], "test": "extra::" + r["test"], "statement": r["statement"], "corpus": r["corpus"],
            "tolerance": {"class": "NUMERIC", "threshold": "per case: roofs relative 2e-6 on volume, surface, ridge and facet areas; wall areas 1e-7 absolute; openings, ceilings 1e-11; rooms and offsets 1e-9 (column in the table)"},
            "notes": "P1 splitbim 2026-12-23: table-driven family test (tests/extra/sq28_bimgeom_tests.cpp, data from tools/xo/family_harness/gen_bim_geom.py); statement narrowed to the cases the table pins; " + r["note"],
            "clauses": [{"id": c, "text": t} for c, t, _ in r["calls"]],
        })
    outs[OUT_ROWS] = json.dumps([r for r in jr if r["id"] not in HELD], indent=1, sort_keys=True) + "\n"
    outs[OUT_ROWS_HELD] = json.dumps([r for r in jr if r["id"] in HELD], indent=1, sort_keys=True) + "\n"
    bad = 0
    for path, text in outs.items():
        if a.check:
            old = open(path, encoding="utf-8").read() if os.path.exists(path) else None
            if old != text:
                print("DIFFERS: " + path)
                bad += 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as fh:
                fh.write(text)
    if a.check:
        sys.exit(1 if bad else 0)
    print("wrote %d files, %d rows" % (len(outs), len(rows)))


if __name__ == "__main__":
    main()
