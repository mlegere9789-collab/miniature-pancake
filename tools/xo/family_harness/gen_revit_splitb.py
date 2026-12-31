#!/usr/bin/env python3
"""Generator and independent oracle of the census33 family (Revit structural, building-services and analysis rows, remainder series D8-REVIT-SPLITB-87nn).

Writes (python 3.9, standard library only; --check fails when a committed output differs):
  dino8-kernel/tests/extra/data/fam_revit_splitb_data.h   the case table (inputs, expected numbers or refusal)
  dino8-kernel/tests/extra/fam_revit_splitb_tests.cpp     one registered test per Register row, clause tags above each check
  tools/xo/family_harness/revit_splitb_rows.json          the Register edits (narrowed statement, acceptance, notes, remainder row text)

The expected values are computed here by the oracles below (exact fractions for counts, closed forms from the public formula
named in each statement); nothing here calls the C++ under test.
"""
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_revit_splitb"
PI = math.pi


def fr(x):
    return Fraction(repr(float(x)))


SLACK = Fraction(1, 10 ** 9)  # the calculators count a ratio that is within 1e-9 below a whole number as that whole number


def floor_plus_one(a, b):
    return float(math.floor(fr(a) / fr(b) + SLACK) + 1)


# ------------------------------------------------------------------------------------------------ oracles (None = refused)
def o_beam(a):
    x0, y0, z0, x1, y1, z1, b, h = a
    L = math.hypot(math.hypot(x1 - x0, y1 - y0), z1 - z0)
    if b <= 0 or h <= 0 or L <= 0:
        return None
    return [L, b * h]


def o_count(a):
    span, sp = a
    if span < 0 or sp <= 0:
        return None
    return [floor_plus_one(span, sp)]


def o_rebar(a):
    L, sp, c = a
    if sp <= 0 or c < 0 or L <= 2 * c:
        return None
    return [floor_plus_one(L, sp), L - 2 * c]


def o_layer(a):
    w, sp, c = a
    if sp <= 0 or c < 0 or w - 2 * c < 0:
        return None
    return [floor_plus_one(w - 2 * c, sp)]


def o_dev(a):
    allow, legs = a[0], a[1:]
    if not legs or allow < 0 or any(l <= 0 for l in legs):
        return None
    d = math.fsum(legs) - allow * (len(legs) - 1)
    return [d] if d > 0 else None


def o_stirrup(a):
    w, h, c, end_leg = a
    if c < 0 or w - 2 * c <= 0 or h - 2 * c <= 0 or end_leg < 0:
        return None
    return [w - 2 * c, h - 2 * c, w - 2 * c, h - 2 * c, end_leg, end_leg]


def o_groups(a):
    d, rest = a[0], a[1:]
    if d <= 0 or not rest or len(rest) % 2:
        return None
    n = rest[0::2]
    l = rest[1::2]
    if any(x < 0 or x != int(x) for x in n) or any(x <= 0 for x in l):
        return None
    tot = sum(x * y for x, y in zip(n, l))
    return [sum(n), tot, tot * (PI * (d / 1000.0) ** 2 / 4) * 7850.0]


def o_split(a):
    count, at, sp = a
    if count < 2 or count != int(count) or at != int(at) or at < 1 or at >= count or sp <= 0:
        return None
    first = [i * sp for i in range(int(at))]
    second = [i * sp for i in range(int(at), int(count))]
    return [float(len(first)), float(len(second)), first[-1] - first[0], second[-1] - second[0], second[0]]


def o_stock(a):
    L, stock, lap = a
    if L <= 0 or lap < 0 or stock <= lap:
        return None
    n = 1
    while n * fr(stock) - (n - 1) * fr(lap) < fr(L) - Fraction(1, 10 ** 9):
        n += 1
    return [float(n), L + (n - 1) * lap - (n - 1) * stock, L + (n - 1) * lap]


def o_prism(a):
    return None if min(a) <= 0 else [a[0] * a[1] * a[2]]


def o_plan(a):
    t, xy = a[0], a[1:]
    if t <= 0 or len(xy) < 6 or len(xy) % 2:
        return None
    pts = list(zip(xy[0::2], xy[1::2]))
    area = abs(sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(pts, pts[1:] + pts[:1]))) / 2
    return [area, area * t] if area > 0 else None


def o_slant(a):
    off, h = a
    return None if h <= 0 else [math.degrees(math.atan2(off, h))]


def o_bolt(a):
    r, c, px, py, e = a
    if r < 1 or c < 1 or r != int(r) or c != int(c) or px <= 0 or py <= 0 or e < 0:
        return None
    return [r * c, (c - 1) * px + 2 * e, (r - 1) * py + 2 * e]


def o_extent(a):
    w, h, deg = a
    if w <= 0 or h <= 0:
        return None
    t = deg * math.pi / 180.0
    return [abs(w * math.cos(t)) + abs(h * math.sin(t)), abs(w * math.sin(t)) + abs(h * math.cos(t))]


def o_just(a):
    ref, d, m = a
    if d <= 0 or m not in (0, 1, 2):
        return None
    top = {0: ref, 1: ref + d / 2, 2: ref + d}[int(m)]
    return [top - d / 2, top, top - d]


def o_support(a):
    k = a[0]
    table = {0: [1] * 6, 1: [1, 1, 1, 0, 0, 0], 2: [0, 0, 1, 0, 0, 0], 3: [0] * 6}
    return None if k not in table else [float(v) for v in table[int(k)]]


def o_cover(a):
    return {0: [20.0], 1: [30.0], 2: [40.0], 3: [50.0]}.get(a[0])


def o_duct(a):
    k, x0, y0, z0, x1, y1, z1, p, q = a
    L = math.sqrt((x1 - x0) ** 2 + (y1 - y0) ** 2 + (z1 - z0) ** 2)
    if L <= 0:
        return None
    if k == 0 and p > 0 and q > 0:
        return [L, p * q, 2 * p * q / (p + q)]
    if k == 1 and p > 0:
        return [L, PI * p * p / 4, p]
    return None


def o_darcy(a):
    L, D, V, rho, mu, eps = a
    if min(L, D, V, rho, mu) <= 0 or eps < 0:
        return None
    re = rho * V * D / mu
    if re < 2300:
        f = 64 / re
    elif re >= 4000:
        f = 0.25 * math.log(10) ** 2 / math.log(eps / (3.7 * D) + 5.74 / re ** 0.9) ** 2
    else:
        return None
    return [re, f, f * L / D * rho * V * V / 2]


def o_water(a):
    t = a[0]
    pts = [(0, 999.84), (10, 999.70), (20, 998.21), (30, 995.65), (40, 992.22)]
    if t < 0 or t > 40:
        return None
    for (t0, r0), (t1, r1) in zip(pts, pts[1:]):
        if t0 <= t <= t1:
            return [r0 + (r1 - r0) * (t - t0) / (t1 - t0)]


def o_fall(a):
    L, pct = a
    return None if L < 0 or pct < 0 else [L * pct * 10.0]


def o_break(a):
    L, at = a
    return None if L <= 0 or not 0 < at < L else [at, L - at]


def o_rot(a):
    x, y, d = a
    c, s = math.cos(d * math.pi / 180.0), math.sin(d * math.pi / 180.0)
    return [x * c - y * s, x * s + y * c]


def o_share(a):
    tot, w = a[0], a[1:]
    if tot < 0 or not w or min(w) < 0 or sum(w) <= 0:
        return None
    return [tot * x / sum(w) for x in w]


def o_sum(a):
    return None if not a or min(a) < 0 else [math.fsum(a)]


def o_panel(a):
    out, i, tot = [], 0, 0.0
    if not a:
        return None
    while i < len(a):
        n = a[i]
        i += 1
        if n < 1 or n != int(n) or i + int(n) > len(a):
            return None
        loads = a[i:i + int(n)]
        i += int(n)
        if min(loads) < 0:
            return None
        out.append(math.fsum(loads))
        tot += out[-1]
    return out + [tot]


def o_demand(a):
    c, th, f = a
    if c < 0 or th < 0 or not 0 <= f <= 1:
        return None
    return [c if c <= th else th + (c - th) * f]


def o_class(a):
    k, c = a
    if k not in (0, 1, 2) or c < 0:
        return None
    th, f = {0: (0, 1.0), 1: (10000, 0.5), 2: (0, 0.8)}[int(k)]
    return [c if c <= th else th + (c - th) * f]


def o_rating(a):
    va, v, ph, rating = a
    if va < 0 or v <= 0 or rating <= 0 or ph not in (1, 3):
        return None
    i = va / v if ph == 1 else va / (v * math.sqrt(3))
    return [i, 1.0 if i > rating else 0.0]


def o_wire(a):
    amps = a[0]
    if amps <= 0:
        return None
    for area, cap in [(1.5, 16), (2.5, 22), (4, 30), (6, 38), (10, 52), (16, 70), (25, 92)]:
        if amps <= cap:
            return [area, float(cap)]


def o_fill(a):
    n, wires, cond = a
    if n < 1 or n != int(n) or wires <= 0 or cond <= 0:
        return None
    pct = {1: 53, 2: 31}.get(int(n), 40)
    allowed = cond * pct / 100
    return [allowed, 1.0 if wires > allowed else 0.0]


def o_zone(a):
    if not a or len(a) % 4:
        return None
    s = 0.0
    for i in range(0, len(a), 4):
        ar = abs(a[i + 2] - a[i]) * abs(a[i + 3] - a[i + 1])
        if ar <= 0:
            return None
        s += ar
    return [s]


def o_space(a):
    x0, y0, x1, y1, axis, c = a
    xa, xb, ya, yb = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
    if xb <= xa or yb <= ya or axis not in (0, 1):
        return None
    lo, hi = (xa, xb) if axis == 0 else (ya, yb)
    if not lo < c < hi:
        return None
    w, h = xb - xa, yb - ya
    first = (c - xa) * h if axis == 0 else (c - ya) * w
    return [first, w * h - first, w * h]


def o_parallel(a):
    x0, y0, x1, y1, s = a
    L = math.hypot(x1 - x0, y1 - y0)
    if L <= 0 or s <= 0:
        return None
    ux, uy = (x1 - x0) / L, (y1 - y0) / L
    nx, ny = -uy, ux
    ax, ay = x0 + s * nx, y0 + s * ny
    # distance of the new start point from the original line, by projection on the normal
    return [ax, ay, x1 + s * nx, y1 + s * ny, (ax - x0) * nx + (ay - y0) * ny]


def o_route(a):
    from collections import deque
    cell, rows, cols = a[0], a[1], a[2]
    if len(a) < 7 or cell <= 0 or rows < 1 or cols < 1 or rows != int(rows) or cols != int(cols):
        return None
    rows, cols = int(rows), int(cols)
    if len(a) != 7 + rows * cols:
        return None
    sr, sc, tr, tc = a[3:7]
    if any(v != int(v) or v < 0 for v in (sr, sc, tr, tc)) or sr >= rows or tr >= rows or sc >= cols or tc >= cols:
        return None
    grid = [[a[7 + r * cols + c] for c in range(cols)] for r in range(rows)]
    sr, sc, tr, tc = int(sr), int(sc), int(tr), int(tc)
    if grid[sr][sc] or grid[tr][tc]:
        return None
    seen = {(sr, sc): 0}
    dq = deque([(sr, sc)])
    while dq:
        r, c = dq.popleft()
        for r2, c2 in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
            if 0 <= r2 < rows and 0 <= c2 < cols and not grid[r2][c2] and (r2, c2) not in seen:
                seen[(r2, c2)] = seen[(r, c)] + 1
                dq.append((r2, c2))
    if (tr, tc) not in seen:
        return None
    return [float(seen[(tr, tc)]), seen[(tr, tc)] * cell]


def o_fixture(a):
    if len(a) != 4 or any(v < 0 or v != int(v) for v in a):
        return None
    return [a[0] * 1 + a[1] * 2 + a[2] * 4 + a[3] * 2]


def o_heads(a):
    ar, cov = a
    return None if ar <= 0 or cov <= 0 else [float(-((-(fr(ar) / fr(cov) - SLACK)) // 1))]


def o_riser(a):
    x0, y0, z0, x1, y1, z1 = a
    v, h = abs(z1 - z0), math.hypot(x1 - x0, y1 - y0)
    if v == 0 and h == 0:
        return None
    return [v, h, math.hypot(v, h)]


def o_carbon(a):
    v, d, f = a
    return None if v < 0 or d <= 0 or f < 0 else [v * d * f]


def o_levels(a):
    if not a or len(a) % 2:
        return None
    lv, val = a[0::2], a[1::2]
    if any(l < 0 or l != int(l) or l > 1000 for l in lv) or min(val) < 0:
        return None
    t = [0.0] * (int(max(lv)) + 1)
    for l, v in zip(lv, val):
        t[int(l)] += v
    return t


def o_dist(a):
    return [math.dist(a[0:3], a[3:6])]


def o_lux(a):
    i, d, deg = a
    if i < 0 or d <= 0 or deg < 0 or deg > 180:
        return None
    return [max(0.0, i * math.cos(deg * math.pi / 180.0)) / d ** 2]


def o_face(a):
    if len(a) < 9 or len(a) % 3:
        return None
    pts = [a[i:i + 3] for i in range(0, len(a), 3)]
    o = pts[0]
    sx = sy = sz = 0.0
    for p, q in zip(pts[1:], pts[2:]):  # fan of triangles from the first corner: cross product sum
        u = [p[k] - o[k] for k in range(3)]
        v = [q[k] - o[k] for k in range(3)]
        sx += u[1] * v[2] - u[2] * v[1]
        sy += u[2] * v[0] - u[0] * v[2]
        sz += u[0] * v[1] - u[1] * v[0]
    m = math.sqrt(sx * sx + sy * sy + sz * sz)
    return None if m == 0 else [m / 2, sx / m, sy / m, sz / m]


def o_box(a):
    l, w, h = a
    if min(a) <= 0:
        return None
    return [l * w, l * w, l * h, l * h, w * h, w * h, 2 * (l * w + l * h + w * h)]


def o_open(a):
    w, h, f = a
    if w <= 0 or h <= 0 or f < 0 or 2 * f >= w or 2 * f >= h:
        return None
    return [w * h, (w - 2 * f) * (h - 2 * f)]


def o_load(a):
    dt, vol, ach, ua = a[0], a[1], a[2], a[3:]
    if dt < 0 or vol <= 0 or ach < 0 or not ua or len(ua) % 2:
        return None
    if any(u < 0 for u in ua[0::2]) or any(ar <= 0 for ar in ua[1::2]):
        return None
    fab = sum(u * ar for u, ar in zip(ua[0::2], ua[1::2])) * dt
    vent = 1.2 * 1005 / 3600 * vol * ach * dt
    return [fab, vent, fab + vent]


def o_legend(a):
    return [min(a), max(a)] if a else None


def o_overlap(a):
    if not a or len(a) % 6:
        return None
    bx = [a[i:i + 6] for i in range(0, len(a), 6)]
    out = []
    for i in range(len(bx)):
        for j in range(i + 1, len(bx)):
            ok = True
            for k in range(3):
                lo = max(min(bx[i][k], bx[i][k + 3]), min(bx[j][k], bx[j][k + 3]))
                hi = min(max(bx[i][k], bx[i][k + 3]), max(bx[j][k], bx[j][k + 3]))
                ok = ok and hi - lo > 0
            if ok:
                out += [float(i), float(j)]
    return out


ORACLE = {
    "BeamGeometry": o_beam, "CountBySpacing": o_count, "RebarRun": o_rebar, "BarsPerLayer": o_layer, "DevelopedLength": o_dev,
    "StirrupLegs": o_stirrup, "BarGroupTotals": o_groups, "SplitBarSet": o_split, "StockSplit": o_stock, "PrismVolume": o_prism,
    "PlanVolume": o_plan, "SlantAngle": o_slant, "BoltGrid": o_bolt, "RotatedExtent": o_extent, "JustifiedElevations": o_just,
    "SupportConstraints": o_support, "CoverForExposure": o_cover, "DuctGeometry": o_duct, "DarcyLoss": o_darcy, "WaterDensity": o_water,
    "PipeFall": o_fall, "BreakRun": o_break, "RotateDirection": o_rot, "ShareFlow": o_share, "SumLoads": o_sum, "PanelTotals": o_panel,
    "DemandLoad": o_demand, "ClassDemand": o_class, "RatingCheck": o_rating, "WireByAmpacity": o_wire, "ConduitFill": o_fill,
    "ZoneArea": o_zone, "SplitSpace": o_space, "ParallelRun": o_parallel, "ShortestRoute": o_route, "FixtureUnits": o_fixture,
    "HeadCount": o_heads, "RiserLengths": o_riser, "ElementCarbon": o_carbon, "LevelTotals": o_levels, "Distance3": o_dist,
    "PointSourceIlluminance": o_lux, "FaceAreaNormal": o_face, "BoxSurfaceAreas": o_box, "OpeningAreas": o_open, "SteadyLoad": o_load,
    "LegendRange": o_legend, "OverlappingPairs": o_overlap,
}

# hand-computed anchors the oracles must reproduce (a guard against an oracle typo, independent of the C++)
ANCHORS = [("BeamGeometry", [0, 0, 0, 3, 4, 0, 2, 3], [5.0, 6.0]), ("CountBySpacing", [6, 2], [4.0]), ("StockSplit", [30, 12, 1], [3.0, 8.0, 32.0]),
           ("DarcyLoss", [10, 0.1, 0.01, 1000, 0.001, 0], [1000.0, 0.064, 0.064 * 100 * 1000 * 1e-4 / 2]), ("ShortestRoute", [1, 3, 3, 0, 0, 2, 2, 0, 0, 0, 1, 1, 0, 0, 0, 0], [4.0, 4.0]),
           ("WaterDensity", [20], [998.21]), ("ConduitFill", [3, 10, 100], [40.0, 0.0])]
for _fn, _a, _w in ANCHORS:
    _g = ORACLE[_fn](_a)
    assert _g is not None and all(abs(x - y) <= 1e-9 * max(1, abs(y)) for x, y in zip(_g, _w)) and len(_g) == len(_w), (_fn, _g, _w)

# ------------------------------------------------------------------------------------------------ row specs
ROWS = []


def row(rid, fn, statement, rest, clauses, tol=-1e-9, op=None):
    """clauses: list of (clause id, text, [(label, [numbers])]); a case whose oracle returns None is a refusal case"""
    ROWS.append(dict(id="D8-REVIT-" + rid, fn=fn, statement=statement, rest=rest, clauses=clauses, tol=tol, op=op or fn))


def L(label, *args):
    return (label, list(args))


row("STRUCT-0002", "BeamGeometry",
    "Dino 8 provides a structural beam element from two end points and a rectangular section b x h: its length is the straight distance between the end points (either order) and its section area is b times h; a non-positive section size or coinciding end points are refused with a message.",
    "the families' own type catalogue, non-rectangular sections and section area read from a loaded family",
    [("c1", "length equals the end point distance", [L("3-4-5 in plan", 0, 0, 0, 3, 4, 0, 0.2, 0.3), L("reversed ends", 3, 4, 0, 0, 0, 0, 0.2, 0.3), L("space diagonal 1-2-2", 1, 1, 1, 2, 3, 3, 0.1, 0.1), L("vertical", 0, 0, 0, 0, 0, 2.5, 0.3, 0.5)]),
     ("c2", "section area is width times depth", [L("200 x 300", 0, 0, 0, 5, 0, 0, 0.2, 0.3), L("tall", 0, 0, 0, 5, 0, 0, 0.1, 0.9), L("very small", 0, 0, 0, 1, 0, 0, 0.001, 0.002)]),
     ("c3", "non-positive sizes and zero length are refused", [L("zero width", 0, 0, 0, 5, 0, 0, 0, 0.3), L("negative depth", 0, 0, 0, 5, 0, 0, 0.2, -0.3), L("negative width", 0, 0, 0, 5, 0, 0, -0.2, 0.3), L("zero depth", 0, 0, 0, 5, 0, 0, 0.2, 0), L("coinciding ends", 1, 2, 3, 1, 2, 3, 0.2, 0.3)])])
row("STRUCT-0004", "CountBySpacing",
    "Dino 8 provides a beam system layout along a span at a fixed spacing: the number of beams is the whole number of spacings that fit in the span plus one, with a beam at the start (a span up to 1e-9 of a spacing short of a whole number of spacings counts as that whole number); a span shorter than the spacing gives one beam; a negative span or a spacing that is not positive is refused with a message.",
    "layout by a given count or by maximum spacing with centring, edge offsets and the system's own placement rules",
    [("c1", "exact multiples give span/spacing plus one", [L("6 by 2", 6, 2), L("decimal spacing 0.6 by 0.2", 0.6, 0.2), L("0.9 by 0.3", 0.9, 0.3), L("12 by 0.5", 12, 0.5)]),
     ("c2", "a remainder is dropped", [L("7 by 2", 7, 2), L("just below a multiple", 5.99999999, 2), L("just above a multiple", 6.000001, 2), L("shorter than spacing", 1, 2), L("zero span", 0, 2)]),
     ("c4", "a ratio up to 1e-9 below a whole number counts as that whole number", [L("5e-11 short", 5.9999999999, 2), L("5e-10 short", 5.999999999, 2), L("2e-9 short is a remainder", 5.999999996, 2)]),
     ("c3", "refusals", [L("zero spacing", 6, 0), L("negative spacing", 6, -1), L("negative span", -1, 2)])])
row("STRUCT-0014", "RebarRun",
    "Dino 8 provides a rebar set along a member: the number of bars is the whole number of spacings in the member length (a ratio up to 1e-9 below a whole number counts as that whole number) plus one and a straight bar is the member length less the cover at each end; a spacing that is not positive, a negative cover, or a member not longer than twice the cover is refused with a message.",
    "bent shapes, end legs, bar marks and the reference application's own placement rule names",
    [("c1", "bar count is length/spacing plus one", [L("6 m at 0.2", 6, 0.2, 0.03), L("0.9 at 0.3", 0.9, 0.3, 0.02), L("remainder dropped", 3.1, 0.25, 0.025), L("just below", 2.99999999, 1, 0.025)]),
     ("c2", "bar length is the length less two covers", [L("25 mm", 6, 0.2, 0.025), L("no cover", 4, 0.5, 0), L("large cover", 1, 0.1, 0.4)]),
     ("c4", "a ratio up to 1e-9 below a whole number counts as that whole number", [L("5e-11 short", 2.99999999995, 1, 0.025), L("5e-10 short", 2.9999999995, 1, 0.025), L("2e-9 short is a remainder", 2.999999998, 1, 0.025)]),
     ("c3", "refusals", [L("zero spacing", 6, 0, 0.03), L("negative cover", 6, 0.2, -0.01), L("length equals twice cover", 1, 0.2, 0.5), L("shorter than twice cover", 0.5, 0.2, 0.3)])])
row("STRUCT-0015", "BarsPerLayer",
    "Dino 8 provides rebar layers across an area: the number of bars in a layer is the whole number of spacings in the width left after the cover on both sides (a ratio up to 1e-9 below a whole number counts as that whole number), plus one; a spacing that is not positive, a negative cover or a cover that leaves a negative width is refused with a message.",
    "area boundaries that are not rectangles, layer direction, and the reference application's own layer settings",
    [("c1", "bars across the cover-reduced width", [L("2.0 wide at 0.2 with 0.05 cover", 2.0, 0.2, 0.05), L("1.0 wide exact", 1.0, 0.45, 0.05), L("remainder dropped", 1.3, 0.25, 0.05), L("just below", 1.099999999, 0.5, 0.05)]),
     ("c2", "cover that uses the whole width leaves one bar", [L("width equals twice cover", 0.1, 0.2, 0.05), L("zero cover", 1.0, 0.25, 0)]),
     ("c4", "a ratio up to 1e-9 below a whole number counts as that whole number", [L("5e-11 short", 1.09999999995, 1, 0.05), L("5e-10 short", 1.0999999995, 1, 0.05), L("2e-9 short is a remainder", 1.099999998, 1, 0.05)]),
     ("c3", "refusals", [L("zero spacing", 1, 0, 0.05), L("negative cover", 1, 0.2, -0.05), L("cover wider than the width", 0.1, 0.2, 0.06)])])
row("STRUCT-0019", "DevelopedLength",
    "Dino 8 provides the developed length of a bent bar drawn as straight legs: the sum of the leg lengths less one bend allowance for each bend (one fewer than the number of legs); no legs, a negative allowance, a non-positive leg or an allowance that consumes the whole bar are refused with a message.",
    "bend radius derived from bar diameter and shape code, and the reference application's own shape catalogue",
    [("c1", "sum of legs less allowances", [L("L-shape", 0.05, 0.4, 0.6), L("U-shape", 0.06, 0.2, 1.0, 0.2), L("stirrup", 0.04, 0.3, 0.5, 0.3, 0.5, 0.1, 0.1)]),
     ("c2", "a single leg has no bend", [L("one leg", 0.05, 2.0), L("zero allowance", 0, 0.4, 0.6)]),
     ("c3", "refusals", [L("no legs", 0.05), L("negative allowance", -0.01, 0.4, 0.6), L("zero leg", 0.05, 0.4, 0), L("negative leg", 0.05, -0.4, 0.6), L("allowance consumes the bar", 1.0, 0.4, 0.5), L("allowances consume exactly the bar", 0.25, 0.125, 0.125)])])
row("STRUCT-0063", "StirrupLegs",
    "Dino 8 provides the legs of a closed rectangular stirrup of a section w x h inside a cover: two legs w-2c, two legs h-2c in drawing order, then two end legs of the given length; a cover that leaves no inner width or height, a negative cover or a negative end leg is refused with a message.",
    "round and polygonal stirrups, the shape parameter names and the reference application's shape catalogue",
    [("c1", "legs in order", [L("300 x 500", 0.3, 0.5, 0.03, 0.1), L("square", 0.4, 0.4, 0.05, 0.08), L("no cover", 0.3, 0.5, 0, 0.1), L("zero end leg", 0.3, 0.5, 0.03, 0)]),
     ("c2", "refusals", [L("cover eats the width", 0.1, 0.5, 0.05, 0.1), L("cover eats the height", 0.5, 0.1, 0.05, 0.1), L("negative cover", 0.3, 0.5, -0.01, 0.1), L("negative end leg", 0.3, 0.5, 0.03, -0.1)])])
row("STRUCT-0025", "BarGroupTotals",
    "Dino 8 provides totals of a rebar cage from groups of identical bars (count, length in metres) and a bar diameter in millimetres: total bar count, total length, and mass using steel of 7850 kg per cubic metre; no groups, a non-positive diameter, a count that is negative or not whole, or a non-positive length are refused with a message.",
    "cages that hold several bar diameters, the reference application's own material density and its assembly objects",
    [("c1", "count and length are sums over the groups", [L("two groups", 16, 3, 5.0, 2, 8.0), L("one group", 20, 10, 4.0), L("a group of zero bars", 12, 0, 3.0, 4, 2.0), L("thin bar", 0.5, 10, 4.0), L("one millimetre bar", 1.0, 10, 4.0)]),
     ("c2", "mass follows the diameter", [L("12 mm", 12, 10, 5.0), L("32 mm", 32, 2, 6.0), L("diameter doubles gives four times the mass", 24, 10, 5.0)]),
     ("c3", "refusals", [L("no groups", 12), L("odd list", 12, 5), L("zero diameter", 0, 5, 3.0), L("negative diameter", -12, 5, 3.0), L("fractional count", 12, 2.5, 3.0), L("negative count", 12, -1, 3.0), L("zero length", 12, 5, 0)])])
row("STRUCT-0065", "BarGroupTotals",
    "Dino 8 provides the total bar length of a set of rebar groups as the sum of count times length of each group (with the diameter given in millimetres); an empty set, a non-whole or negative count, or a non-positive length is refused with a message.",
    "length rounding increments, the schedule layout and the reference application's own rebar set object",
    [("c1", "total length is the sum of count times length", [L("three groups", 10, 4, 2.5, 6, 1.25, 1, 12.0), L("single bar", 16, 1, 7.5), L("fractional lengths", 10, 3, 0.333, 3, 0.667)]),
     ("c2", "refusals", [L("empty", 10), L("fractional count", 10, 1.5, 2.0), L("negative length", 10, 3, -2.0), L("zero diameter", 0, 3, 2.0)])])
row("STRUCT-0021", "SplitBarSet",
    "Dino 8 provides splitting a set of bars at equal spacing before a chosen bar: the two parts together hold the original number of bars, each keeps the spacing, and the second part starts at its own place along the original line; a split that leaves no bar on one side, a non-whole count or position, a set of fewer than two bars, or a spacing that is not positive is refused with a message.",
    "constraints and hosts of the sets, tags and the reference application's own handling of the shared host",
    [("c1", "the two parts hold all the bars", [L("20 bars at 8", 20, 8, 0.15), L("split after the first", 5, 1, 0.1), L("split before the last", 5, 4, 0.1), L("two bars", 2, 1, 0.3)]),
     ("c2", "each part keeps the spacing and the second starts where the first stops", [L("20 at 8, 0.15", 20, 8, 0.15), L("10 at 3, 0.25", 10, 3, 0.25)]),
     ("c3", "refusals", [L("split at zero", 20, 0, 0.15), L("split at the count", 20, 20, 0.15), L("beyond the count", 20, 25, 0.15), L("one bar", 1, 1, 0.15), L("fractional split", 20, 8.5, 0.15), L("fractional count", 20.5, 8, 0.15), L("zero spacing", 20, 8, 0)])])
row("STRUCT-0088", "SplitBarSet",
    "Dino 8 provides the example of splitting a 20-bar set at bar 8 into sets of 8 and 12 bars that keep their spacing and line up with the original positions; other splits follow the same arithmetic and impossible splits are refused with a message.",
    "constraints between the sets and their host elements and the reference application's own set editing",
    [("c1", "20 bars at 8 give 8 and 12", [L("20 at 8", 20, 8, 0.2), L("20 at 8, other spacing", 20, 8, 0.125)]),
     ("c2", "other splits", [L("12 at 5", 12, 5, 0.1), L("3 at 2", 3, 2, 0.5)]),
     ("c3", "refusals", [L("at the end", 20, 20, 0.2), L("at zero", 20, 0, 0.2)])])
row("STRUCT-0078", "StockSplit",
    "Dino 8 provides splitting a bar longer than the stock length into pieces joined by laps: n pieces supply n x stock less (n-1) x lap of bar, n is the least number that reaches the length less 1e-9, the last piece is what remains and the total bar used is the length plus the laps; a non-positive length, a negative lap or a stock not longer than the lap is refused with a message.",
    "lap staggering, the reference application's own lap length tables and splice symbols",
    [("c1", "a bar within the stock is one piece", [L("under", 10, 12, 1), L("exactly the stock", 12, 12, 1), L("just over the stock", 12.000001, 12, 1), L("length not above the lap", 0.5, 12, 1)]),
     ("c2", "pieces and last piece", [L("30 m on 12 m stock with 1 m lap", 30, 12, 1), L("two pieces", 20, 12, 0.5), L("four pieces", 40, 12, 0.6), L("exact two pieces", 23, 12, 1), L("zero lap", 30, 12, 0), L("just beyond what two pieces supply", 24, 12, 1), L("just short of what two pieces supply", 22.5, 12, 1), L("within the 1e-9 slack above the stock", 12.0000000005, 12, 1), L("beyond the 1e-9 slack above the stock", 12.000000002, 12, 1), L("exactly at the slack boundary above the stock", 12.000000001, 12, 1)]),
     ("c3", "refusals", [L("zero length", 0, 12, 1), L("negative lap", 10, 12, -1), L("lap equals stock", 10, 12, 12), L("lap above stock", 10, 12, 13)])])
row("STRUCT-0050", "PrismVolume",
    "Dino 8 provides a footing volume as length times width times thickness; a size that is not positive is refused with a message.",
    "footings with sloped or stepped sections and the reference application's own volume parameter",
    [("c1", "product of the three sizes", [L("unit cube", 1, 1, 1), L("typical pad", 2.4, 1.8, 0.6), L("strip", 12, 0.6, 0.3), L("small sizes", 0.001, 0.002, 0.003)]),
     ("c2", "refusals", [L("zero length", 0, 1, 1), L("zero width", 1, 0, 1), L("zero thickness", 1, 1, 0), L("negative thickness", 1, 1, -1), L("negative length", -1, 1, 1)])])
row("STRUCT-0081", "PrismVolume",
    "Dino 8 provides a rectangular member volume as length times width times depth; a size that is not positive is refused with a message.",
    "the volume of a combined set of members (the sum over members), volumes of trimmed or joined members and the reference application's schedule fields",
    [("c1", "length times width times depth", [L("beam", 6, 0.3, 0.5), L("column", 3.2, 0.4, 0.4), L("slab strip", 10, 1, 0.2)]),
     ("c2", "refusals", [L("zero", 6, 0.3, 0), L("negative width", 6, -0.3, 0.5), L("negative length", -6, 0.3, 0.5)])])
row("STRUCT-0007", "PlanVolume",
    "Dino 8 provides a floor slab volume from a plan polygon and a thickness: the plan area by the shoelace formula (either winding) times the thickness; fewer than three corners, a zero-area plan or a non-positive thickness is refused with a message.",
    "span direction storage, openings in the slab and the reference application's own slab parameters",
    [("c1", "area times thickness", [L("rectangle 6 x 4, 0.2 thick", 0.2, 0, 0, 6, 0, 6, 4, 0, 4), L("L shape", 0.25, 0, 0, 4, 0, 4, 2, 2, 2, 2, 4, 0, 4), L("triangle", 0.3, 0, 0, 6, 0, 0, 5), L("rectangle away from the origin", 0.2, 10, 20, 16, 20, 16, 24, 10, 24), L("triangle away from the origin", 0.3, 5, 5, 11, 5, 5, 10), L("half a square metre", 2, 0, 0, 1, 0, 0, 1), L("unit square", 1, 0, 0, 1, 0, 1, 1, 0, 1)]),
     ("c2", "winding does not matter", [L("clockwise rectangle", 0.2, 0, 0, 0, 4, 6, 4, 6, 0), L("clockwise L shape", 0.25, 0, 0, 0, 4, 2, 4, 2, 2, 4, 2, 4, 0)]),
     ("c3", "refusals", [L("two corners", 0.2, 0, 0, 5, 0), L("collinear corners", 0.2, 0, 0, 1, 0, 2, 0), L("zero thickness", 0, 0, 0, 6, 0, 6, 4), L("negative thickness", -0.2, 0, 0, 6, 0, 6, 4), L("odd number of values", 0.2, 0, 0, 6, 0, 6, 4, 7)])])
row("STRUCT-0048", "SlantAngle",
    "Dino 8 provides the slant angle of a member whose end moves sideways by an offset over a height: the angle in degrees is atan(offset/height), negative for a negative offset; a height that is not positive is refused with a message.",
    "the slanted column's own placement parameters and the reference application's sign conventions",
    [("c1", "angle is atan(offset/height)", [L("45 degrees", 1, 1), L("small slant", 0.1, 3), L("steep", 5, 1), L("zero offset", 0, 3)]),
     ("c2", "sign follows the offset", [L("negative offset", -1, 1), L("negative small", -0.1, 3)]),
     ("c3", "refusals", [L("zero height", 1, 0), L("negative height", 1, -3)])])
row("STRUCT-0074", "BoltGrid",
    "Dino 8 provides a rectangular bolt pattern: the number of bolts is rows times columns; whole rows and columns of at least one are required, and the pitches must be positive and the edge distance not negative, otherwise it is refused with a message.",
    "the reference application's bolt types and the placement of the pattern on a connection",
    [("c1", "count is rows times columns", [L("3 x 4", 3, 4, 0.08, 0.07, 0.04), L("1 x 1", 1, 1, 0.08, 0.07, 0.04), L("2 x 5", 2, 5, 0.1, 0.1, 0.03), L("row of 6", 1, 6, 0.1, 0.1, 0.03)]),
     ("c2", "refusals", [L("zero rows", 0, 4, 0.08, 0.07, 0.04), L("zero columns", 3, 0, 0.08, 0.07, 0.04), L("fractional rows", 2.5, 4, 0.08, 0.07, 0.04), L("fractional columns", 3, 1.5, 0.08, 0.07, 0.04), L("zero x pitch", 3, 4, 0, 0.07, 0.04), L("zero y pitch", 3, 4, 0.08, 0, 0.04), L("negative edge", 3, 4, 0.08, 0.07, -0.01)])])
row("STRUCT-0038", "BoltGrid",
    "Dino 8 provides the plate size of a rectangular bolt pattern: width is (columns-1) times the horizontal pitch plus an edge distance at each side, height is (rows-1) times the vertical pitch plus the same edge distances; invalid patterns are refused with a message.",
    "plate thickness, weld sizes, connection types and the reference application's own connection definition",
    [("c1", "plate width and height", [L("3 x 4", 3, 4, 0.08, 0.07, 0.04), L("zero edge", 2, 2, 0.1, 0.12, 0), L("one column", 4, 1, 0.1, 0.1, 0.03), L("one row", 1, 4, 0.1, 0.1, 0.03)]),
     ("c2", "edge distance is added on both sides", [L("big edge", 2, 2, 0.1, 0.1, 0.25)]),
     ("c3", "refusals", [L("zero rows", 0, 2, 0.1, 0.1, 0.03), L("negative pitch", 2, 2, -0.1, 0.1, 0.03), L("negative edge", 2, 2, 0.1, 0.1, -0.03)])])
row("STRUCT-0041", "RotatedExtent",
    "Dino 8 provides the elevation extent of a rectangular w x h section turned by an angle: across |w cos a| + |h sin a| and high |w sin a| + |h cos a|; a quarter turn swaps width and height; a non-positive size is refused with a message.",
    "the member's own rotation about its axis in a view, and the reference application's cross-section rotation parameter",
    [("c1", "a quarter turn swaps the sizes", [L("90", 0.2, 0.5, 90), L("270", 0.2, 0.5, 270), L("-90", 0.2, 0.5, -90)]),
     ("c2", "no turn and a half turn keep the sizes", [L("0", 0.2, 0.5, 0), L("180", 0.2, 0.5, 180)]),
     ("c3", "an oblique angle", [L("30", 0.2, 0.5, 30), L("45 square", 0.3, 0.3, 45), L("-30", 0.2, 0.5, -30)]),
     ("c4", "refusals", [L("zero width", 0, 0.5, 90), L("negative depth", 0.2, -0.5, 90), L("zero depth", 0.2, 0, 90)])])
row("STRUCT-0040", "JustifiedElevations",
    "Dino 8 provides vertical justification of a beam of a given depth against a reference elevation: with mode 0 the top face lies at the reference, with 1 the middle, with 2 the bottom; it returns the centre, top and bottom elevations, and refuses a non-positive depth or a mode other than 0, 1 or 2 with a message.",
    "cross-section offsets in the horizontal direction and the reference application's own justification names",
    [("c1", "top justified", [L("top at 3", 3, 0.5, 0), L("top at 0", 0, 0.3, 0), L("negative reference", -2.5, 0.4, 0)]),
     ("c2", "middle and bottom", [L("middle", 3, 0.5, 1), L("bottom", 3, 0.5, 2), L("bottom at zero", 0, 0.3, 2)]),
     ("c3", "refusals", [L("zero depth", 3, 0, 0), L("negative depth", 3, -0.5, 1), L("mode 3", 3, 0.5, 3), L("mode -1", 3, 0.5, -1), L("mode 0.5", 3, 0.5, 0.5)])])
row("STRUCT-0028", "SupportConstraints",
    "Dino 8 provides support kinds numbered 0 fixed, 1 pinned, 2 roller, 3 free, and for each the six constrained flags in order translation x, y, z then rotation x, y, z; a fixed support constrains all six; any other kind number is refused with a message.",
    "springs, partial releases by degree and the reference application's own boundary condition names",
    [("c1", "fixed constrains all six", [L("fixed", 0)]),
     ("c2", "the other kinds", [L("pinned", 1), L("roller", 2), L("free", 3)]),
     ("c3", "refusals", [L("kind 4", 4), L("kind -1", -1), L("kind 0.5", 0.5)])])
row("STRUCT-0056", "SupportConstraints",
    "Dino 8 provides the pinned release: a pinned support keeps all three translations constrained and leaves all three rotations free, unlike the fixed support which constrains the rotations; a kind that is not 0, 1, 2 or 3 is refused with a message.",
    "releases on member ends by degree of freedom and the reference application's own release dialog",
    [("c1", "pinned frees the rotations", [L("pinned", 1)]),
     ("c2", "fixed keeps the rotations", [L("fixed", 0)]),
     ("c3", "refusals", [L("kind 2.5", 2.5), L("kind 5", 5)])])
row("STRUCT-0029", "CoverForExposure",
    "Dino 8 provides a declared concrete cover table in millimetres by exposure class: 0 dry interior 20, 1 humid 30, 2 exterior 40, 3 buried or marine 50; any other class is refused with a message.",
    "cover by member type and bar size, and the reference application's own cover settings",
    [("c1", "each class gives its table entry", [L("class 0", 0), L("class 1", 1), L("class 2", 2), L("class 3", 3)]),
     ("c2", "refusals", [L("class 4", 4), L("class -1", -1), L("class 1.5", 1.5)])])
row("SYS-0001", "DuctGeometry",
    "Dino 8 provides a duct segment of kind 0 rectangular (a x b) or 1 round (diameter a) between two end points: its length is the end point distance, its free area is a x b or pi a squared over 4, and its hydraulic diameter 2ab/(a+b) or a; coinciding ends, non-positive sizes or another kind are refused with a message.",
    "oval ducts, insulation and lining, and the reference application's own type catalogue",
    [("c1", "length is the end point distance", [L("rect along x", 0, 0, 0, 0, 5, 0, 0, 0.4, 0.3), L("round diagonal", 1, 0, 0, 0, 2, 3, 6, 0.3, 0), L("reversed", 0, 5, 0, 0, 0, 0, 0, 0.4, 0.3), L("no coordinate at zero", 0, 1, 2, 3, 4, 6, 15, 0.4, 0.3)]),
     ("c2", "area and hydraulic diameter", [L("rect 400 x 300", 0, 0, 0, 0, 1, 0, 0, 0.4, 0.3), L("square 300", 0, 0, 0, 0, 1, 0, 0, 0.3, 0.3), L("round 250", 1, 0, 0, 0, 1, 0, 0, 0.25, 0), L("round ignores b", 1, 0, 0, 0, 1, 0, 0, 0.25, 9)]),
     ("c3", "refusals", [L("zero width", 0, 0, 0, 0, 1, 0, 0, 0, 0.3), L("zero height", 0, 0, 0, 0, 1, 0, 0, 0.4, 0), L("zero diameter", 1, 0, 0, 0, 1, 0, 0, 0, 0), L("negative diameter", 1, 0, 0, 0, 1, 0, 0, -0.25, 0), L("negative height", 0, 0, 0, 0, 1, 0, 0, 0.4, -0.3), L("coinciding ends", 0, 1, 1, 1, 1, 1, 1, 0.4, 0.3), L("kind 2", 2, 0, 0, 0, 1, 0, 0, 0.4, 0.3)])])
DARCY_BASE = [10.0, 0.1, 0.01, 1000.0, 0.001, 0.0]
row("SYS-0088", "DarcyLoss",
    "Dino 8 provides the Darcy-Weisbach pressure loss of a straight full pipe, dp = f (L/D) rho V squared over 2, with f = 64/Re when Re = rho V D / mu is below 2300 and the explicit Swamee-Jain friction factor when Re is 4000 or more; the transition band, non-positive length, diameter, velocity, density or viscosity, and a negative roughness are refused with a message.",
    "iterative Colebrook friction factors, fittings and the reference application's own network sizing",
    [("c1", "laminar flow", [L("Re 1000", 10, 0.1, 0.01, 1000, 0.001, 0), L("just below transition", 10, 0.1, 0.0229, 1000, 0.001, 0), L("Re 100", 5, 0.05, 0.002, 1000, 0.001, 0), L("short laminar pipe", 0.5, 0.05, 0.002, 1000, 0.001, 0)]),
     ("c2", "turbulent smooth and rough pipe", [L("Re 100000 smooth", 100, 0.1, 1.0, 1000, 0.001, 0), L("Re 100000 rough 0.15 mm", 100, 0.1, 1.0, 1000, 0.001, 0.00015), L("Re 4000 exactly", 20, 0.1, 0.04, 1000, 0.001, 0.0001), L("water pipe 50 mm", 25, 0.05, 1.5, 998.2, 0.001002, 0.000045), L("gas lighter than 1 kg/m3, short pipe", 0.5, 0.2, 5.0, 0.9, 0.00002, 0.00009)]),
     ("c3", "refusals", [L("transition band", 10, 0.1, 0.03, 1000, 0.001, 0), L("Re 2300 exactly", 10, 0.1, 0.023, 1000, 0.001, 0), L("zero length", 0, 0.1, 1, 1000, 0.001, 0), L("zero diameter", 10, 0, 1, 1000, 0.001, 0), L("zero velocity", 10, 0.1, 0, 1000, 0.001, 0), L("zero density", 10, 0.1, 1, 0, 0.001, 0), L("zero viscosity", 10, 0.1, 1, 1000, 0, 0), L("negative roughness", 10, 0.1, 1, 1000, 0.001, -0.0001)])], tol=-1e-9)
row("SYS-0013", "DarcyLoss",
    "Dino 8 provides the turbulent-flow effect of pipe roughness on the Darcy-Weisbach loss: for the same pipe and flow a rougher wall gives a larger friction factor and loss, with exact values from the Swamee-Jain formula; in laminar flow the loss does not depend on roughness; invalid inputs are refused with a message.",
    "roughness values of the reference application's own material tables and its iterative solution",
    [("c1", "loss grows with roughness in turbulent flow", [L("smooth", 50, 0.08, 1.2, 998, 0.001, 0), L("0.01 mm", 50, 0.08, 1.2, 998, 0.001, 0.00001), L("0.045 mm", 50, 0.08, 1.2, 998, 0.001, 0.000045), L("0.5 mm", 50, 0.08, 1.2, 998, 0.001, 0.0005), L("3 mm", 50, 0.08, 1.2, 998, 0.001, 0.003)]),
     ("c2", "laminar loss ignores roughness", [L("laminar smooth", 10, 0.1, 0.01, 1000, 0.001, 0), L("laminar rough", 10, 0.1, 0.01, 1000, 0.001, 0.002)]),
     ("c3", "refusals", [L("negative roughness", 50, 0.08, 1.2, 998, 0.001, -0.00001), L("zero length", 0, 0.08, 1.2, 998, 0.001, 0.00001)])])
row("SYS-0014", "DarcyLoss",
    "Dino 8 provides the effect of the fluid on the Darcy-Weisbach loss: density and viscosity enter through Re = rho V D / mu and dp = f (L/D) rho V squared over 2, giving exact values for water at 20 C, a glycol-like fluid, air and oil for the same pipe and velocity; invalid inputs are refused with a message.",
    "fluid property tables of the reference application, temperature dependence and its own network solver",
    [("c1", "water", [L("water 20 C", 30, 0.05, 1.0, 998.2, 0.001002, 0.000045)]),
     ("c2", "other fluids", [L("glycol-like", 30, 0.05, 1.0, 1040, 0.0045, 0.000045), L("air", 30, 0.2, 5.0, 1.2, 0.0000181, 0.00009), L("light oil laminar", 30, 0.05, 0.5, 850, 0.04, 0.000045)]),
     ("c3", "the same flow in a heavier fluid has a larger loss", [L("density 800", 20, 0.1, 2.0, 800, 0.001, 0.00005), L("density 1600", 20, 0.1, 2.0, 1600, 0.001, 0.00005)]),
     ("c4", "refusals", [L("zero viscosity", 30, 0.05, 1, 998.2, 0, 0.000045), L("zero density", 30, 0.05, 1, 0, 0.001, 0.000045)])])
row("SYS-0016", "WaterDensity",
    "Dino 8 provides water density in kilograms per cubic metre from a declared table at 0, 10, 20, 30 and 40 degrees C with straight-line interpolation between entries (20 C gives 998.21); a temperature outside 0 to 40 C is refused with a message.",
    "temperature ranges above 40 C, glycol mixtures and the reference application's own fluid tables",
    [("c1", "table entries", [L("0 C", 0), L("10 C", 10), L("20 C", 20), L("30 C", 30), L("40 C", 40)]),
     ("c2", "interpolation", [L("5 C", 5), L("15 C", 15), L("25 C", 25), L("37.5 C", 37.5), L("20.1 C", 20.1)]),
     ("c3", "refusals", [L("below range", -0.5), L("above range", 40.5), L("far above", 100)])])
row("SYS-0018", "PipeFall",
    "Dino 8 provides the fall of a pipe run from its slope: fall in millimetres is the run length in metres times the slope in percent times 10, so 1 percent over 10 m is 100 mm; a negative length or negative slope is refused with a message.",
    "slope displayed in ratio or angle units, the direction of the fall and the reference application's own slope settings",
    [("c1", "1 percent over 10 m is 100 mm", [L("1 percent, 10 m", 10, 1)]),
     ("c2", "other runs", [L("2 percent, 7.5 m", 7.5, 2), L("0.5 percent, 40 m", 40, 0.5), L("zero slope", 10, 0), L("zero length", 0, 2)]),
     ("c3", "refusals", [L("negative length", -1, 1), L("negative slope", 10, -1)])])
row("SYS-0058", "BreakRun",
    "Dino 8 provides breaking a run of length L at a distance from its start into two runs whose lengths are that distance and L minus it, summing to L; a break at either end or outside the run, or a run that is not positive, is refused with a message.",
    "connector creation at the break, system membership and the reference application's own break tool",
    [("c1", "two parts sum to the original", [L("middle", 10, 4), L("near the start", 10, 0.001), L("near the end", 10, 9.999), L("short run", 0.5, 0.25)]),
     ("c2", "refusals", [L("at the start", 10, 0), L("at the end", 10, 10), L("beyond the end", 10, 11), L("negative", 10, -1), L("zero run", 0, 0)])])
row("SYS-0059", "RotateDirection",
    "Dino 8 provides turning a branch direction in plan by an angle counter-clockwise: (x cos a - y sin a, x sin a + y cos a); a quarter turn takes (1,0) to (0,1) and the length of the direction is kept.",
    "rotation of the connected fittings and the reference application's own rotate tool",
    [("c1", "quarter turns", [L("90", 1, 0, 90), L("180", 1, 0, 180), L("270", 1, 0, 270), L("-90", 1, 0, -90), L("90 of 0,1", 0, 1, 90)]),
     ("c2", "oblique angles keep the length", [L("30", 2, 1, 30), L("45", 3, -2, 45), L("0", 3, 4, 0), L("360", 3, 4, 360)])])
row("SYS-0064", "ShareFlow",
    "Dino 8 provides sharing a pump flow among branches in proportion to given weights: the branch flows sum to the pump flow; a negative flow, no branches, a negative weight or all-zero weights are refused with a message.",
    "pressure-balanced distribution, the reference application's own flow settings and its network computation",
    [("c1", "shares in proportion", [L("equal", 12, 1, 1, 1), L("1 to 3", 8, 1, 3), L("zero weight branch", 10, 0, 5, 5), L("one branch", 7.5, 3), L("small weights", 3, 0.25, 0.25)]),
     ("c2", "zero total flow", [L("no flow", 0, 1, 2)]),
     ("c3", "refusals", [L("negative flow", -1, 1, 1), L("no branches", 5), L("negative weight", 5, 1, -1), L("all zero weights", 5, 0, 0)])])
row("SYS-0047", "ShareFlow",
    "Dino 8 provides the total flow of a system as the sum of its terminals' flows by treating each terminal flow as a weight of the total, so the flows returned for the terminals add back to the total; invalid inputs are refused with a message.",
    "inspector layout, system membership and the reference application's own flow reporting",
    [("c1", "terminal shares sum to the total", [L("four terminals", 100, 25, 25, 25, 25), L("uneven", 100, 10, 30, 60), L("small terminal", 100, 0.001, 99.999)]),
     ("c2", "refusals", [L("no terminals", 100), L("all zero", 100, 0, 0), L("negative terminal", 100, 50, -5)])])
row("SYS-0039", "SumLoads",
    "Dino 8 provides the load of a circuit as the sum of its devices' loads in volt-amperes; no devices or a negative load is refused with a message.",
    "voltage drop, demand factors and the reference application's own circuit objects",
    [("c1", "sum of the device loads", [L("three devices", 100, 250, 150), L("one device", 1200), L("fractions", 0.1, 0.2, 0.3), L("zero load device", 0, 500)]),
     ("c2", "refusals", [L("no devices", ), L("negative load", 100, -1)])])
row("SYS-0040", "PanelTotals",
    "Dino 8 provides the total load of a panel as the sum of its circuits' loads: each circuit is given as a device count followed by that many loads, and the result is each circuit total then the panel total; an empty panel, a circuit count that is not a whole number of at least one or runs past the data, or a negative load is refused with a message.",
    "phase balancing, the reference application's panel schedule and its own circuit numbering",
    [("c1", "circuit totals and panel total", [L("two circuits", 2, 100, 200, 3, 50, 50, 50), L("one circuit", 1, 1000), L("three circuits", 1, 10, 1, 20, 1, 30), L("a circuit with a zero load", 2, 0, 5, 1, 0.5), L("small loads", 1, 0.5)]),
     ("c2", "refusals", [L("empty", ), L("count too large", 3, 100, 200), L("zero count", 0, 100), L("fractional count", 1.5, 100, 200), L("negative load", 2, 100, -1), L("trailing count without loads", 1, 5, 1), L("zero count at the end", 1, 5, 0), L("negative count at the end", 1, 5, -1)])])
row("SYS-0041", "DemandLoad",
    "Dino 8 provides a demand load: the connected load up to a threshold at 100 percent plus the rest at a factor between 0 and 1, so changing the factor changes the total linearly above the threshold; a negative load or threshold or a factor outside 0 to 1 is refused with a message.",
    "the reference application's own demand classification and the cascade of several tiers",
    [("c1", "below the threshold nothing is reduced", [L("under", 8000, 10000, 0.5), L("exactly at", 10000, 10000, 0.5), L("no load", 0, 10000, 0.5)]),
     ("c2", "above the threshold the factor applies", [L("20000 at 0.5", 20000, 10000, 0.5), L("20000 at 0.75", 20000, 10000, 0.75), L("20000 at 1", 20000, 10000, 1), L("20000 at 0", 20000, 10000, 0), L("just above", 10001, 10000, 0.5), L("small load and threshold", 0.5, 0.25, 0.5), L("zero threshold", 100, 0, 0.5)]),
     ("c3", "refusals", [L("negative load", -1, 10000, 0.5), L("negative threshold", 100, -1, 0.5), L("factor above 1", 100, 0, 1.01), L("negative factor", 100, 0, -0.1)])])
row("SYS-0042", "ClassDemand",
    "Dino 8 provides a declared demand table by load classification: 0 lighting at 100 percent, 1 receptacles with the first 10000 VA at 100 percent and the rest at 50 percent, 2 process equipment at 80 percent; any other classification or a negative load is refused with a message.",
    "the reference application's own demand factor tables and their selection by building type",
    [("c1", "lighting", [L("lighting 5000", 0, 5000), L("lighting zero", 0, 0)]),
     ("c2", "receptacles", [L("under the threshold", 1, 9000), L("at the threshold", 1, 10000), L("above", 1, 30000), L("just above", 1, 10001)]),
     ("c3", "process", [L("process 10000", 2, 10000), L("process 2500", 2, 2500)]),
     ("c4", "refusals", [L("class 3", 3, 100), L("class -1", -1, 100), L("negative load", 1, -5), L("class 0.5", 0.5, 100)])])
row("ANALYZE-0015", "RatingCheck",
    "Dino 8 provides a circuit rating check: the current is VA/V on a single-phase circuit or VA/(sqrt(3) V) on a three-phase circuit (V line to line), and the flag is raised exactly when the current is above the rating; a negative load, a non-positive voltage or rating, or phases other than 1 or 3 is refused with a message.",
    "the reference application's panel rating object, continuous load rules and its own check report",
    [("c1", "single phase", [L("below the rating", 2300, 230, 1, 20), L("exactly at the rating", 2400, 240, 1, 10), L("just above the rating", 2401, 240, 1, 10), L("far above", 9600, 240, 1, 20), L("small load", 0.2, 0.5, 1, 0.5), L("no load", 0, 230, 1, 20), L("small three phase", 0.4, 0.5, 3, 0.5)]),
     ("c2", "three phase", [L("below", 10000, 400, 3, 20), L("above", 20000, 400, 3, 20), L("tight above", 13856.5, 400, 3, 20), L("tight below", 13856.4, 400, 3, 20)]),
     ("c3", "refusals", [L("negative load", -1, 230, 1, 20), L("zero voltage", 2300, 0, 1, 20), L("zero rating", 2300, 230, 1, 0), L("two phases", 2300, 230, 2, 20), L("negative voltage", 2300, -230, 1, 20)])])
row("SYS-0070", "WireByAmpacity",
    "Dino 8 provides conductor selection from a declared ampacity table (area mm2: 1.5 for 16 A, 2.5 for 22, 4 for 30, 6 for 38, 10 for 52, 16 for 70, 25 for 92): the smallest area whose ampacity covers the current, a current equal to an ampacity being covered; a non-positive current or one above the table is refused with a message.",
    "the reference application's own wire type tables, derating and temperature corrections",
    [("c1", "smallest sufficient entry", [L("small", 5), L("between", 17), L("between 2", 23), L("between 3", 31), L("between 4", 53), L("between 5", 71), L("below the first entry", 0.5)]),
     ("c2", "equal to an ampacity", [L("16 A", 16), L("22 A", 22), L("30 A", 30), L("38 A", 38), L("52 A", 52), L("70 A", 70), L("92 A", 92)]),
     ("c3", "just above an ampacity", [L("16.001", 16.001), L("51.999", 51.999)]),
     ("c4", "refusals", [L("zero", 0), L("negative", -5), L("above the table", 100), L("just above the table", 92.001)])])
row("SYS-0072", "ConduitFill",
    "Dino 8 provides the conduit fill limit: 53 percent of the conduit area for one wire, 31 percent for two, 40 percent for three or more; the result is the allowed area and a flag raised exactly when the total wire area is above it; fewer than one or non-whole wires or non-positive areas are refused with a message.",
    "the reference application's own conduit tables, wire catalogues and its fill report",
    [("c1", "allowed share by wire count", [L("one wire", 1, 40, 100), L("two wires", 2, 25, 100), L("three wires", 3, 30, 100), L("ten wires", 10, 30, 100), L("small areas", 1, 0.2, 0.5), L("small conduit and wires", 3, 0.1, 0.4)]),
     ("c2", "the flag at the limit", [L("exactly at the limit", 1, 53, 100), L("just above", 1, 53.01, 100), L("two just above", 2, 31.01, 100), L("two at", 2, 31, 100), L("three at", 3, 40, 100), L("three above", 3, 40.5, 100)]),
     ("c3", "refusals", [L("zero wires", 0, 10, 100), L("fractional wires", 1.5, 10, 100), L("zero wire area", 2, 0, 100), L("zero conduit", 2, 10, 0)])])
row("SYS-0044", "ZoneArea",
    "Dino 8 provides the area of a zone as the sum of the areas of its rectangular spaces given by two corner points each (corners in any order); no spaces, an incomplete space or a space of zero area is refused with a message.",
    "spaces of any plan shape, room bounding rules and the reference application's own zone object",
    [("c1", "sum of space areas", [L("two rooms", 0, 0, 4, 3, 4, 0, 8, 3), L("corners reversed", 4, 3, 0, 0), L("three rooms", 0, 0, 2, 2, 2, 0, 5, 2, 0, 2, 5, 6), L("fractions", 0, 0, 0.5, 0.25)]),
     ("c2", "refusals", [L("no spaces", ), L("incomplete", 0, 0, 4), L("zero width", 0, 0, 0, 3), L("zero height", 0, 0, 4, 0)])])
row("SYS-0048", "SplitSpace",
    "Dino 8 provides splitting a rectangular space by a separator at a coordinate on the x axis (0) or the y axis (1): the two areas add up to the total; a separator that does not cross the space, another axis or a space of zero area is refused with a message.",
    "separators of any shape, the room bounding rules and the reference application's own separator lines",
    [("c1", "vertical separator", [L("x = 1 in 4 x 3", 0, 0, 4, 3, 0, 1), L("reversed corners", 4, 3, 0, 0, 0, 1), L("at the middle", 0, 0, 4, 3, 0, 2)]),
     ("c2", "horizontal separator", [L("y = 1 in 4 x 3", 0, 0, 4, 3, 1, 1), L("y = 2", 0, 0, 4, 3, 1, 2.5), L("rectangle away from the origin, x", 10, 20, 14, 23, 0, 12), L("rectangle away from the origin, y", 10, 20, 14, 23, 1, 21)]),
     ("c3", "refusals", [L("at the low edge", 0, 0, 4, 3, 0, 0), L("at the high edge", 0, 0, 4, 3, 0, 4), L("outside", 0, 0, 4, 3, 0, 5), L("y at the low edge", 0, 0, 4, 3, 1, 0), L("y at the high edge", 0, 0, 4, 3, 1, 3), L("y outside", 0, 0, 4, 3, 1, -1), L("axis 2", 0, 0, 4, 3, 2, 1), L("zero area", 0, 0, 0, 3, 0, 0), L("zero height only", 0, 2, 4, 2, 0, 2), L("zero width only", 2, 0, 2, 3, 1, 1)])])
row("SYS-0024", "ParallelRun",
    "Dino 8 provides a parallel run: a copy of a run shifted to its left by a spacing, so the distance between the two lines is that spacing; a zero-length run or a spacing that is not positive is refused with a message.",
    "several parallel runs with fittings, transition offsets and the reference application's own parallel pipe tool",
    [("c1", "points of the copy", [L("along x", 0, 0, 10, 0, 0.5), L("along y", 0, 0, 0, 10, 0.5), L("diagonal 3-4-5", 0, 0, 3, 4, 1.0), L("reversed", 10, 0, 0, 0, 0.5), L("short run", 0, 0, 0.5, 0, 0.2)]),
     ("c2", "perpendicular distance equals the spacing", [L("diagonal 0.3", 1, 1, 4, 5, 0.3), L("steep", 0, 0, 1, 5, 0.25), L("offset line", 2, -1, 9, 3, 0.2)]),
     ("c3", "refusals", [L("zero length", 1, 1, 1, 1, 0.5), L("zero spacing", 0, 0, 10, 0, 0), L("negative spacing", 0, 0, 10, 0, -0.5)])])
MAZE = [1, 4, 5, 0, 0, 3, 4,
        0, 0, 1, 0, 0,
        1, 0, 1, 0, 1,
        0, 0, 0, 0, 0,
        0, 1, 1, 1, 0]
row("SYS-0050", "ShortestRoute",
    "Dino 8 provides the shortest route length between two cells of a grid maze (moves to the four neighbours, walls blocked), reported as steps and as steps times the cell size; a start or target that is outside the grid or in a wall, a cell list that does not match the grid, or an unreachable target is refused with a message.",
    "routing in three dimensions, diagonal moves, route cost by fitting count and the reference application's own routing tool",
    [("c1", "a known maze", [L("around the walls", *MAZE), L("cell size 0.5", *([0.5] + MAZE[1:])), L("start equals target", 1, 4, 5, 0, 0, 0, 0, *MAZE[7:])]),
     ("c2", "open and straight", [L("open 3 x 3 corner to corner", 1, 3, 3, 0, 0, 2, 2, *[0] * 9), L("one row", 2, 1, 4, 0, 0, 0, 3, 0, 0, 0, 0), L("reverse route needs up and left moves", 1, 4, 5, 3, 4, 0, 0, *MAZE[7:]), L("one cell", 1, 1, 1, 0, 0, 0, 0, 0), L("one row two cells", 2, 1, 2, 0, 0, 0, 1, 0, 0), L("one column two cells", 1, 2, 1, 0, 0, 1, 0, 0, 0), L("snake needs up and left", 1, 3, 3, 2, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0)]),
     ("c3", "refusals", [L("target in a wall", 1, 4, 5, 0, 0, 0, 2, *MAZE[7:]), L("start in a wall", 1, 4, 5, 0, 2, 3, 4, *MAZE[7:]), L("target outside", 1, 4, 5, 0, 0, 4, 4, *MAZE[7:]), L("start outside", 1, 4, 5, 0, 5, 3, 4, *MAZE[7:]), L("short cell list", 1, 4, 5, 0, 0, 3, 4, *MAZE[7:-1]), L("unreachable", 1, 3, 3, 0, 0, 2, 2, 0, 1, 0, 1, 1, 0, 0, 0, 0), L("zero cell size", 0, 4, 5, 0, 0, 3, 4, *MAZE[7:]), L("start row equals the row count", 1, 4, 5, 4, 0, 3, 4, *MAZE[7:]), L("target column equals the column count", 1, 4, 5, 0, 0, 3, 5, *MAZE[7:]), L("negative start", 1, 4, 5, -1, 0, 3, 4, *MAZE[7:]), L("fractional start", 1, 4, 5, 0.5, 0, 3, 4, *MAZE[7:]), L("zero rows", 1, 0, 5, 0, 0, 0, 0), L("zero columns", 1, 4, 0, 0, 0, 0, 0), L("fractional rows", 1, 2.5, 4, 0, 0, 0, 0, *[0] * 10), L("fractional columns", 1, 4, 2.5, 0, 0, 0, 0, *[0] * 10), L("six numbers", 1, 4, 5, 0, 0, 3), L("six numbers with a huge grid", 1, 4294967296, 4294967296, 0, 0, 3), L("negative start column", 1, 4, 5, 0, -1, 3, 4, *MAZE[7:]), L("fractional start column", 1, 4, 5, 0, 0.5, 3, 4, *MAZE[7:]), L("fractional target row", 1, 4, 5, 0, 0, 2.5, 4, *MAZE[7:]), L("negative target column", 1, 4, 5, 0, 0, 3, -1, *MAZE[7:]), L("fractional target column", 1, 4, 5, 0, 0, 3, 3.5, *MAZE[7:]), L("start column equals the column count in an open grid", 1, 3, 3, 0, 3, 2, 2, *[0] * 9), L("start row equals the row count in an open grid", 1, 3, 3, 3, 0, 2, 2, *[0] * 9), L("too few numbers", 1, 4, 5), L("negative target", 1, 4, 5, 0, 0, -1, 4, *MAZE[7:])])])
row("SYS-0025", "FixtureUnits",
    "Dino 8 provides the fixture unit sum of a group of fixtures as the counts of basins, showers, water closets and kitchen sinks times the declared weights 1, 2, 4 and 2; a list that is not four whole non-negative counts is refused with a message.",
    "the reference application's own fixture unit tables by code and its pipe sizing from them",
    [("c1", "weighted sum", [L("one of each", 1, 1, 1, 1), L("bathroom", 2, 1, 1, 0), L("many", 6, 4, 8, 3), L("none", 0, 0, 0, 0)]),
     ("c2", "each weight shows", [L("basins only", 5, 0, 0, 0), L("showers only", 0, 5, 0, 0), L("closets only", 0, 0, 5, 0), L("sinks only", 0, 0, 0, 5)]),
     ("c3", "refusals", [L("three counts", 1, 1, 1), L("five counts", 1, 1, 1, 1, 1), L("negative", 1, -1, 1, 1), L("fractional", 1, 1, 1.5, 1)])])
row("SYS-0029", "HeadCount",
    "Dino 8 provides the number of sprinkler heads for an area as the area divided by the coverage of one head, rounded up to a whole head (an exact multiple is not rounded up, and a ratio up to 1e-9 above a whole number is not rounded up either); a non-positive area or coverage is refused with a message.",
    "head spacing and wall distance rules of the reference application and its hazard classification",
    [("c1", "exact multiples", [L("90 by 12", 96, 12), L("144 by 12", 144, 12), L("decimal", 0.9, 0.3)]),
     ("c2", "rounded up", [L("100 by 12", 100, 12), L("just above", 144.001, 12), L("less than one head", 1, 12), L("a hair above one head", 12.000001, 12)]),
     ("c4", "a ratio up to 1e-9 above a whole number is not rounded up", [L("5e-11 above", 144.0000000006, 12), L("5e-10 above", 144.000000006, 12), L("2e-9 above rounds up", 144.000000024, 12)]),
     ("c3", "refusals", [L("zero area", 0, 12), L("zero coverage", 100, 0), L("negative area", -1, 12), L("negative coverage", 100, -12)])])
row("SYS-0081", "RiserLengths",
    "Dino 8 provides the lengths of a pipe from its two end points: the vertical length is the absolute elevation difference, the horizontal length the plan distance and the total the straight distance; a pipe whose end points coincide is refused with a message.",
    "riser creation across levels, fittings and the reference application's own riser tool",
    [("c1", "a pure riser", [L("up 3 m", 2, 2, 0, 2, 2, 3), L("down 2.4 m", 0, 0, 5, 0, 0, 2.6), L("short riser", 0, 0, 0, 0, 0, 0.5), L("short horizontal run", 0, 0, 0, 0.5, 0, 0)]),
     ("c2", "mixed", [L("3-4 plan and 12 up", 0, 0, 0, 3, 4, 12), L("downhill", 0, 0, 3, 3, 4, 0), L("offset start", 1, 2, 3, 4, 6, 15)]),
     ("c3", "a level run has no vertical length", [L("level run", 0, 0, 1, 5, 0, 1)]),
     ("c4", "refusals", [L("coinciding ends", 1, 2, 3, 1, 2, 3)])])
row("SYS-0043", "PlanVolume",
    "Dino 8 provides the volume of a space from its plan polygon and its height: area by the shoelace formula (either winding) times the height; fewer than three corners, a zero-area plan or a non-positive height is refused with a message.",
    "bounding rule volumes of the reference application and its own computation settings",
    [("c1", "area times height", [L("room 5 x 4 x 2.7", 2.7, 0, 0, 5, 0, 5, 4, 0, 4), L("L-shaped room", 3.0, 0, 0, 6, 0, 6, 2, 3, 2, 3, 5, 0, 5), L("triangle room", 2.5, 0, 0, 4, 0, 0, 3)]),
     ("c2", "winding", [L("clockwise", 2.7, 0, 0, 0, 4, 5, 4, 5, 0)]),
     ("c3", "refusals", [L("zero height", 0, 0, 0, 5, 0, 5, 4), L("negative height", -2.7, 0, 0, 5, 0, 5, 4), L("collinear", 2.7, 0, 0, 1, 1, 2, 2), L("two corners", 2.7, 0, 0, 5, 0)])])
row("ANALYZE-0004", "PlanVolume",
    "Dino 8 provides the analytical volume of a space as its plan area times height, from the plan polygon in either winding; invalid plans and heights are refused with a message.",
    "the tolerance to the reference application's own room volume and its energy model options",
    [("c1", "area times height", [L("10 x 8 x 3", 3.0, 0, 0, 10, 0, 10, 8, 0, 8), L("trapezoid", 2.8, 0, 0, 6, 0, 5, 3, 1, 3), L("large", 40.0, 0, 0, 100, 0, 100, 50, 0, 50)]),
     ("c2", "refusals", [L("zero height", 0, 0, 0, 10, 0, 10, 8), L("one corner", 3.0, 1, 1), L("repeated corner", 3.0, 0, 0, 0, 0, 0, 0)])])
row("ANALYZE-0022", "ElementCarbon",
    "Dino 8 provides the embodied carbon of an element as volume times density times a carbon factor per unit mass; a negative volume or factor or a non-positive density is refused with a message.",
    "the reference application's own material carbon database and life-cycle stage rules",
    [("c1", "volume times density times factor", [L("concrete wall", 12.5, 2400, 0.13), L("steel", 0.8, 7850, 1.9), L("timber", 3.2, 500, 0.45), L("zero volume", 0, 2400, 0.13), L("zero factor", 5, 2400, 0), L("small values", 0.5, 0.5, 0.5)]),
     ("c2", "refusals", [L("negative volume", -1, 2400, 0.13), L("zero density", 1, 0, 0.13), L("negative density", 1, -2400, 0.13), L("negative factor", 1, 2400, -0.1)])])
row("ANALYZE-0023", "SumLoads",
    "Dino 8 provides the report total of embodied carbon as the sum of the element values; an empty report or a negative value is refused with a message.",
    "carbon of whole assemblies, category rollups and the reference application's own report",
    [("c1", "total is the sum", [L("four elements", 390, 1176.5, 12.25, 600), L("one", 42.5), L("a zero element", 0, 10)]),
     ("c2", "refusals", [L("empty", ), L("negative", 10, -0.5)])])
row("ANALYZE-0024", "LevelTotals",
    "Dino 8 provides report totals per level from pairs of level number and element value: the total of each level 0 up to the highest level used (zero for a level with no element) and no value lost; an empty report, a level that is negative, not whole or above 1000, or a negative value is refused with a message.",
    "level names and elevations of the reference application, grouping by other keys and its own report layout",
    [("c1", "per level sums", [L("three levels", 0, 10, 1, 20, 1, 5, 2, 7), L("a level with nothing", 0, 3, 2, 4), L("only level 3", 3, 9), L("unsorted", 2, 1, 0, 2, 2, 3, 0, 4), L("only level 0", 0, 3), L("a zero value", 0, 0, 1, 2)]),
     ("c2", "refusals", [L("empty", ), L("odd list", 0, 1, 1), L("negative level", -1, 5), L("fractional level", 0.5, 5), L("level 1001", 1001, 5), L("negative value", 0, -5)]),
     ("c3", "the highest level allowed", [L("level 1000", 1000, 2)])])
row("ANALYZE-0025", "Distance3",
    "Dino 8 provides the distance between two points in space as the square root of the sum of squared coordinate differences, the same in either order and zero for equal points.",
    "measuring along surfaces or paths and the reference application's own measure tool",
    [("c1", "known distances", [L("3-4-5", 0, 0, 0, 3, 4, 0), L("1-2-2", 1, 1, 1, 2, 3, 3), L("negative coordinates", -1, -2, -3, 4, 6, 9)]),
     ("c2", "order and equal points", [L("reversed", 3, 4, 0, 0, 0, 0), L("equal points", 2, 2, 2, 2, 2, 2), L("only z differs", 1, 1, 1, 1, 1, 6.5)])])
row("ANALYZE-0029", "PointSourceIlluminance",
    "Dino 8 provides the illuminance on a surface from a point source of intensity I at distance d with the surface turned by an angle from facing the source: E = I cos(angle) / d squared, zero when the surface faces away (angle above 90 degrees); a negative intensity, a non-positive distance or an angle outside 0 to 180 degrees is refused with a message.",
    "luminaire photometry files, light loss factors and the reference application's own lighting analysis",
    [("c1", "inverse square law at normal incidence", [L("1 m", 1000, 1, 0), L("2 m", 1000, 2, 0), L("4 m", 1000, 4, 0), L("0.5 m", 800, 0.5, 0), L("small intensity", 0.5, 1, 0), L("no light", 0, 1, 0)]),
     ("c2", "cosine law", [L("60 degrees", 1000, 2, 60), L("45 degrees", 500, 3, 45), L("89 degrees", 1000, 1, 89), L("90 degrees", 1000, 1, 90)]),
     ("c3", "facing away", [L("120 degrees", 1000, 1, 120), L("180 degrees", 1000, 1, 180), L("91 degrees", 1000, 1, 91)]),
     ("c4", "refusals", [L("negative intensity", -1, 1, 0), L("zero distance", 1000, 0, 0), L("negative angle", 1000, 1, -1), L("angle above 180", 1000, 1, 181)])])
row("ANALYZE-0005", "FaceAreaNormal",
    "Dino 8 provides the area and unit normal of a planar face from its corner points in order (counter-clockwise seen from the normal's side): the area of the polygon and the normal by the right-hand rule; fewer than three corners or corners with no area are refused with a message.",
    "curved faces, faces with holes and the reference application's own analytical surface objects",
    [("c1", "axis planes", [L("floor 4 x 3", 0, 0, 0, 4, 0, 0, 4, 3, 0, 0, 3, 0), L("wall in xz", 0, 0, 0, 5, 0, 0, 5, 0, 2, 0, 0, 2), L("wall in yz", 0, 0, 0, 0, 3, 0, 0, 3, 2, 0, 0, 2)]),
     ("c2", "tilted and reversed", [L("tilted", 0, 0, 0, 2, 0, 0, 2, 2, 2, 0, 2, 2), L("reversed floor", 0, 0, 0, 0, 3, 0, 4, 3, 0, 4, 0, 0), L("triangle", 0, 0, 0, 3, 0, 0, 0, 4, 0), L("L shape", 0, 0, 0, 4, 0, 0, 4, 2, 0, 2, 2, 0, 2, 4, 0, 0, 4, 0), L("floor away from the origin", 10, 20, 30, 14, 20, 30, 14, 23, 30, 10, 23, 30), L("tilted away from the origin", 10, 20, 30, 12, 20, 30, 12, 22, 32, 10, 22, 32), L("small triangle", 0, 0, 0, 0.5, 0, 0, 0, 0.2, 0)]),
     ("c3", "refusals", [L("two corners", 0, 0, 0, 1, 0, 0), L("collinear", 0, 0, 0, 1, 0, 0, 2, 0, 0), L("odd count", 0, 0, 0, 1, 0, 0, 1, 1, 0, 5), L("one corner", 0, 0, 0), L("empty", )])])
row("ANALYZE-0002", "BoxSurfaceAreas",
    "Dino 8 provides the surface areas of a closed box zone l x w x h in the order floor, roof, the two walls l x h, the two walls w x h and the total, which equals twice the sum of the three face products; a non-positive size is refused with a message.",
    "surfaces of non-box zones, the tolerance to the reference application's analytical model and its own surface export",
    [("c1", "areas of a box", [L("5 x 4 x 3", 5, 4, 3), L("cube", 2, 2, 2), L("slab", 10, 8, 0.2), L("small", 0.1, 0.2, 0.3)]),
     ("c2", "refusals", [L("zero length", 0, 4, 3), L("zero width", 5, 0, 3), L("zero height", 5, 4, 0), L("negative", 5, 4, -3)])])
row("ANALYZE-0006", "OpeningAreas",
    "Dino 8 provides the areas of a window opening w x h with a frame of a given width all round: the opening area w times h and the glazing area (w - 2f) times (h - 2f); a frame that leaves no glazing, a negative frame or a non-positive size is refused with a message.",
    "the reference application's own window family parameters and its percentage tolerance",
    [("c1", "opening and glazing", [L("1.2 x 1.5, frame 0.05", 1.2, 1.5, 0.05), L("no frame", 1.0, 2.0, 0), L("thick frame", 1.0, 1.0, 0.4), L("small", 0.3, 0.4, 0.01)]),
     ("c2", "refusals", [L("frame equals half width", 1.0, 2.0, 0.5), L("frame equals half height", 2.0, 1.0, 0.5), L("negative frame", 1, 1, -0.1), L("frame above half", 1.0, 2.0, 0.6), L("zero width without frame", 0, 1, 0), L("zero height without frame", 1, 0, 0)])])
row("ANALYZE-0001", "SteadyLoad",
    "Dino 8 provides the steady-state heat loss of a single zone in watts: the sum of U times area over its surfaces times the temperature difference plus 0.335 times the volume times the air changes per hour times the temperature difference; a negative difference or air change rate, a non-positive volume, no surfaces, a negative U-value or a non-positive area is refused with a message.",
    "the reference application's own climate data, internal gains, schedules and the five percent comparison with its results",
    [("c1", "fabric loss", [L("box walls", 20, 60, 0, 0.3, 90, 0.2, 40), L("small temperature difference", 0.5, 100, 0, 0.5, 10), L("small U-value", 20, 100, 0, 0.1, 10), L("zero U-value", 20, 100, 0, 0, 10), L("small area", 20, 100, 0, 0.5, 0.5), L("one surface", 10, 30, 0, 1.0, 10)]),
     ("c2", "ventilation loss", [L("one air change", 20, 100, 1, 0.5, 10), L("half an air change", 15, 250, 0.5, 0.5, 10), L("no air change", 20, 100, 0, 0.5, 10), L("small volume", 20, 0.5, 1, 0.5, 10), L("small air change rate", 20, 100, 0.5, 0.5, 10)]),
     ("c3", "zero temperature difference", [L("no difference", 0, 100, 1, 0.5, 10)]),
     ("c4", "refusals", [L("negative difference", -5, 100, 1, 0.5, 10), L("zero volume", 20, 0, 1, 0.5, 10), L("negative air changes", 20, 100, -1, 0.5, 10), L("no surfaces", 20, 100, 1), L("odd surface list", 20, 100, 1, 0.5), L("negative U", 20, 100, 1, -0.5, 10), L("zero area", 20, 100, 1, 0.5, 0)])])
row("ANALYZE-0011", "LegendRange",
    "Dino 8 provides the legend range of a result set as its smallest and largest value; an empty set is refused with a message.",
    "legend colours, rounding of the scale and the reference application's own legend settings",
    [("c1", "smallest and largest", [L("mixed", 3, -2, 7.5, 0), L("one value", 4.25), L("all equal", 2, 2, 2), L("descending", 9, 5, 1)]),
     ("c2", "refusal", [L("empty", )])])
row("ANALYZE-0026", "OverlappingPairs",
    "Dino 8 provides a list of the pairs of boxes (six numbers each, corners in any order) whose volumes overlap, as index pairs i < j in order; boxes that only touch on a face do not count; an empty list or a box with missing numbers is refused with a message.",
    "overlap tolerance, curved geometry, the reference application's own interference report and its category filters",
    [("c1", "seeded overlaps", [L("two overlapping", 0, 0, 0, 2, 2, 2, 1, 1, 1, 3, 3, 3), L("three with two pairs", 0, 0, 0, 4, 1, 1, 3, 0, 0, 5, 1, 1, 4.5, 0, 0, 6, 1, 1, 100, 100, 100, 101, 101, 101), L("contained", 0, 0, 0, 10, 10, 10, 2, 2, 2, 3, 3, 3), L("corners in any order", 2, 2, 2, 0, 0, 0, 3, 3, 3, 1, 1, 1), L("six boxes, only the last two overlap", 0, 0, 0, 1, 1, 1, 10, 0, 0, 11, 1, 1, 20, 0, 0, 21, 1, 1, 30, 0, 0, 31, 1, 1, 40, 0, 0, 41, 1, 1, 40.5, 0.5, 0.5, 41, 1, 1)]),
     ("c2", "touching and separate boxes do not count", [L("touching on x", 0, 0, 0, 1, 1, 1, 1, 0, 0, 2, 1, 1), L("touching on y", 0, 0, 0, 1, 1, 1, 0, 1, 0, 1, 2, 1), L("touching on z", 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 2), L("apart", 0, 0, 0, 1, 1, 1, 5, 5, 5, 6, 6, 6), L("overlap in x and y only", 0, 0, 0, 2, 2, 2, 1, 1, 3, 3, 3, 4), L("one box", 0, 0, 0, 1, 1, 1)]),
     ("c3", "refusals", [L("empty", ), L("five numbers", 0, 0, 0, 1, 1), L("seven numbers", 0, 0, 0, 1, 1, 1, 2)])])


# ------------------------------------------------------------------------------------------------ emit
def q(s):
    return json.dumps(s)


def num(x):
    return repr(float(x))


def build():
    cases = []
    out_rows = []
    counts = {"cases": 0, "refusals": 0}
    for r in ROWS:
        oracle = ORACLE[r["fn"]]
        clauses = []
        for cid, text, lst in r["clauses"]:
            clauses.append({"id": cid, "text": text})
            assert lst, (r["id"], cid)
            nref = 0
            for label, args in lst:
                want = oracle(args)
                if want is None:
                    nref += 1
                    counts["refusals"] += 1
                counts["cases"] += 1
                cases.append("    {%s, %s, %s, %s, {%s}, %s, {%s}, %s}," % (
                    q(r["id"]), q(cid), q(label), q(r["fn"]), ", ".join(num(a) for a in args), "true" if want is None else "false",
                    ", ".join(num(w) for w in (want or [])), num(r["tol"])))
            if "refus" in text:
                assert nref == len(lst), (r["id"], cid, "a refusal clause must hold only refusals")
            else:
                assert nref == 0, (r["id"], cid, "an acceptance clause must hold only accepted cases")
        tname = "FamRevitSplitb" + r["id"].replace("D8-REVIT-", "").title().replace("-", "")
        r["test"] = tname
        r["split_id"] = None
        out_rows.append((r, clauses))
    for n, (r, _) in enumerate(out_rows):
        r["split_id"] = "D8-REVIT-SPLITB-%d" % (8701 + n)
    data = ["// GENERATED by tools/xo/family_harness/gen_revit_splitb.py - do not edit; regenerate with the script.",
            "// Case table of the census33 family; expected values come from the Python oracles in the generator.",
            "#pragma once", "", "#include <vector>", "", '#include "../fam_revit_splitb_types.h"', "", "namespace %s {" % NS, "",
            "inline const std::vector<CalcCase> k_cases = {"] + cases + ["};", "", "}  // namespace %s" % NS]
    tests = ["// GENERATED by tools/xo/family_harness/gen_revit_splitb.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases through fam_revit_splitb_support.h.",
             '#include "data/fam_revit_splitb_data.h"', '#include "fam_revit_splitb_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for r, clauses in out_rows:
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for c in clauses:
            tests.append("  // clause: %s %s" % (r["id"], c["id"]))
            tests.append('  %s::CheckClause("%s", "%s");' % (NS, r["id"], c["id"]))
        tests += ["}", ""]
        names = "; ".join("%s: %s" % (c["id"], c["text"]) for c in clauses)
        n = sum(len(lst) for _, _, lst in r["clauses"])
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "split_id": r["split_id"], "program": "revit", "statement": r["statement"],
                     "corpus": "%d cases of %s (accepted cases and refusals) with expected values from the independent Python oracle in tools/xo/family_harness/gen_revit_splitb.py" % (n, r["op"]),
                     "tolerance": {"class": "RELATIVE", "threshold": "relative 1e-9 of the expected value; refusals and flags exact"}, "rest": r["rest"],
                     "clauses": clauses,
                     "notes": "P2 census33 2026-12-30: narrowed to the clauses %s; independent Python oracle in tools/xo/family_harness/gen_revit_splitb.py; remainder row %s." % (names, r["split_id"])})
    return counts, {"dino8-kernel/tests/extra/data/fam_revit_splitb_data.h": "\n".join(data) + "\n",
                    "dino8-kernel/tests/extra/fam_revit_splitb_tests.cpp": "\n".join(tests),
                    "tools/xo/family_harness/revit_splitb_rows.json": json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"}


def main():
    counts, outs = build()
    bad = 0
    for rel, text in outs.items():
        path = os.path.join(ROOT, rel)
        if "--check" in sys.argv:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS:", rel)
                bad = 1
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("check failed" if bad else "ok", len(ROWS), "rows", counts)
    return bad


sys.exit(main())
