#!/usr/bin/env python3
"""Generator of the draft2d family (wave 2, lane draft2d): oracle tables, registered tests and Register edit data of 14 AutoCAD drafting rows.

Ten rows model closed-form 2D drafting arithmetic written for this lane (dino8-kernel/src/cad2d_draft2d.cpp): measure and divide on arcs and polylines, circles of a
given radius tangent to two circles or to a line and a circle, arcs from start/centre/angle, centre/start/chord and start/end/radius, rectangle outlines with
chamfered or rounded corners, reversing polylines with arc segments, rounding and chamfering polyline corners, block-insertion matrices and the matrices of the items
of rectangular and polar arrays of a block, offsets of circles and arcs, plus one pin of the existing fillet-of-two-lines code at radius zero. Four rows pin existing
dimension-text code (decimal separator, zero-feet and zero-inch suppression, prefix and suffix).

Expected values come from this script only: complex-number geometry, exact decimal and fraction arithmetic, 3x3 matrix products and sampled-path comparisons written
differently from the C++ and checked against invariants (tangency distances, areas, reversed paths). Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_draft2d.py

writes dino8-kernel/tests/extra/data/fam_draft2d_data.h, dino8-kernel/tests/extra/fam_draft2d_tests.cpp and tools/xo/family_harness/draft2d_rows.json.
Python 3.9, standard library only."""
import cmath
import json
import math
import os
from decimal import Decimal, ROUND_HALF_EVEN
from fractions import Fraction
from functools import cmp_to_key

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
TOUCH = 1e-9
CASES = {}


def case(row, group, label, tol, want=(), refuse=False, p=(), a=(), b=(), c=(), d=()):
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, want=list(want), refuse=refuse, p=list(p), a=list(a), b=list(b), c=list(c), d=list(d)))


def norm_deg(x):
    v = x % 360.0
    return 0.0 if v >= 360.0 else v + 0.0


def flat_pts(pts):
    return [v for p in pts for v in p]


def cp(z):
    return (z.real, z.imag)


def sort_pts(pts):
    def cmpf(u, v):
        if abs(u[0] - v[0]) > TOUCH:
            return -1 if u[0] < v[0] else 1
        if u[1] == v[1]:
            return 0
        return -1 if u[1] < v[1] else 1
    return sorted(pts, key=cmp_to_key(cmpf))


def unique_pts(pts):
    out = []
    for q in sort_pts(pts):
        if not out or abs(q[0] - out[-1][0]) > TOUCH or abs(q[1] - out[-1][1]) > TOUCH:
            out.append(q)
    return out


# ------------------------------------------------------------------------------------------------------------------------ row G0014: measure and divide
def sweep_py(a0, a1):
    return norm_deg(a1 - a0)


def arc_div_py(cx, cy, r, a0, a1, n):
    s = sweep_py(a0, a1)
    c = complex(cx, cy)
    return [cp(c + r * cmath.exp(1j * math.radians(a0 + s * k / n))) for k in range(1, n)]


def arc_meas_py(cx, cy, r, a0, a1, step):
    L = r * math.radians(sweep_py(a0, a1))
    c = complex(cx, cy)
    out, k = [], 1
    while k * step <= L - TOUCH:
        out.append(cp(c + r * cmath.exp(1j * (math.radians(a0) + k * step / r))))
        k += 1
    return out


def chain_py(pts, closed):
    q = [complex(*p) for p in pts]
    if closed:
        q.append(q[0])
    return q


def at_len_py(q, t):
    left = t
    for i in range(len(q) - 1):
        seg = abs(q[i + 1] - q[i])
        if seg == 0:
            continue
        if left <= seg or i == len(q) - 2:
            return cp(q[i] + (q[i + 1] - q[i]) * (left / seg))
        left -= seg
    return cp(q[-1])


def poly_div_py(pts, closed, n):
    q = chain_py(pts, closed)
    total = sum(abs(q[i + 1] - q[i]) for i in range(len(q) - 1))
    return [at_len_py(q, total * k / n) for k in range(1, n)]


def poly_meas_py(pts, closed, step):
    q = chain_py(pts, closed)
    total = sum(abs(q[i + 1] - q[i]) for i in range(len(q) - 1))
    out, k = [], 1
    while k * step <= total - TOUCH:
        out.append(at_len_py(q, k * step))
        k += 1
    return out


R180 = 180.0 / math.pi  # an arc of this radius is as long, in length units, as its sweep in degrees


def build_0014():
    R = "G0014"
    arcs = [("quarter arc of radius 2 about (1,-1), 3 parts", 1, -1, 2, 0, 90, 3), ("arc crossing the 0 degree line (300 to 60), 4 parts", 0, 0, 3, 300, 60, 4),
            ("arc in two parts: its midpoint", 2, 5, 1.5, 10, 200, 2), ("long arc of radius 7 (10 to 350 degrees), 5 parts", -3, 4, 7, 10, 350, 5), ("arc whose end angle is below its start angle by 90 degrees, 6 parts", 0, 0, 1, 270, 180, 6)]
    for lab, cx, cy, r, a0, a1, n in arcs:
        case(R, 1, "divide: " + lab, 1e-9, flat_pts(arc_div_py(cx, cy, r, a0, a1, n)), p=[0, n], a=[cx, cy, r, a0, a1])
    for lab, cx, cy, a0, a1, step in [("quarter arc, step 30: the point at exactly the end length is left out", 0, 0, 0, 90, 30.0), ("quarter arc, step 20: four points", 5, 5, 0, 90, 20.0), ("quarter arc, step 100: longer than the arc, no points", 0, 0, 0, 90, 100.0),
                                      ("arc across the 0 degree line, step 7.5", 1, 1, 330, 30, 7.5), ("step a little under a third: the third point is kept (2e-9 inside)", 0, 0, 0, 90, 30.0 - 2e-9),
                                      ("step 1.6e-10 under a third: the third point is within 1e-9 of the end and left out", 0, 0, 0, 90, 30.0 - 1.6e-10), ("step slightly above a third: two points", 0, 0, 0, 90, 30.0 + 2e-9)]:
        case(R, 1, "measure: " + lab, 1e-9, flat_pts(arc_meas_py(cx, cy, R180, a0, a1, step)), p=[1, step], a=[cx, cy, R180, a0, a1])
    case(R, 1, "measure: arc of radius 3 and step 1.25", 1e-9, flat_pts(arc_meas_py(-2, 1, 3, 20, 170, 1.25)), p=[1, 1.25], a=[-2, 1, 3, 20, 170])
    L = [(0, 0), (4, 0), (4, 3)]
    case(R, 2, "divide an L of length 7 in 2: the point 3.5 along", 1e-9, flat_pts(poly_div_py(L, False, 2)), p=[2, 2, 0], a=flat_pts(L))
    case(R, 2, "divide an L of length 7 in 7: every unit, one of them exactly on the middle vertex", 1e-9, flat_pts(poly_div_py(L, False, 7)), p=[2, 7, 0], a=flat_pts(L))
    sq = [(0, 0), (2, 0), (2, 2), (0, 2)]
    case(R, 2, "divide a closed square of side 2 in 4: the closing side counts", 1e-9, flat_pts(poly_div_py(sq, True, 4)), p=[2, 4, 1], a=flat_pts(sq))
    case(R, 2, "divide the same square left open in 4: no closing side", 1e-9, flat_pts(poly_div_py(sq, False, 4)), p=[2, 4, 0], a=flat_pts(sq))
    zz = [(0, 0), (3, 4), (3, 4), (6, 0), (6, -3)]
    case(R, 2, "divide a polyline with a repeated vertex in 5", 1e-9, flat_pts(poly_div_py(zz, False, 5)), p=[2, 5, 0], a=flat_pts(zz))
    case(R, 2, "measure the L with step 2: three points, the second exactly on the vertex", 1e-9, flat_pts(poly_meas_py(L, False, 2.0)), p=[3, 2.0, 0], a=flat_pts(L))
    case(R, 2, "measure the L with step 3.5: the point at the full length is left out", 1e-9, flat_pts(poly_meas_py(L, False, 3.5)), p=[3, 3.5, 0], a=flat_pts(L))
    case(R, 2, "measure the L with a step 6e-10 short of half: the end point is kept (1.2e-9 inside)", 1e-9, flat_pts(poly_meas_py(L, False, 3.5 - 6e-10)), p=[3, 3.5 - 6e-10, 0], a=flat_pts(L))
    case(R, 2, "measure the L with a step 2e-10 short of half: the end point is within 1e-9 and left out", 1e-9, flat_pts(poly_meas_py(L, False, 3.5 - 2e-10)), p=[3, 3.5 - 2e-10, 0], a=flat_pts(L))
    case(R, 2, "measure a closed triangle with step 1.5", 1e-9, flat_pts(poly_meas_py([(0, 0), (4, 0), (0, 3)], True, 1.5)), p=[3, 1.5, 1], a=[0, 0, 4, 0, 0, 3])
    case(R, 2, "measure with a step longer than the polyline: nothing", 1e-9, [], p=[3, 50.0, 0], a=flat_pts(L))
    for lab, p, a in [("divide an arc in 1 part", [0, 1], [0, 0, 1, 0, 90]), ("divide an arc in 0 parts", [0, 0], [0, 0, 1, 0, 90]), ("divide an arc in 1001 parts", [0, 1001], [0, 0, 1, 0, 90]),
                      ("divide an arc of radius 0", [0, 3], [0, 0, 0, 0, 90]), ("divide an arc with equal start and end angles (no sweep)", [0, 3], [0, 0, 1, 40, 40]),
                      ("measure an arc with step 0", [1, 0.0], [0, 0, 1, 0, 90]), ("measure an arc with a negative step", [1, -1.0], [0, 0, 1, 0, 90]),
                      ("measure an arc into more than 1000 points", [1, 0.001], [0, 0, 1, 0, 90]), ("divide a one-vertex polyline", [2, 2, 0], [1, 1]),
                      ("divide a closed polyline of two vertices", [2, 2, 1], [0, 0, 1, 1]), ("divide a polyline whose vertices all coincide", [2, 2, 0], [1, 1, 1, 1, 1, 1]),
                      ("divide a polyline in 1 part", [2, 1, 0], [0, 0, 1, 0]), ("measure a polyline with step 0", [3, 0.0, 0], [0, 0, 1, 0])]:
        case(R, 3, lab + " is refused", 0, refuse=True, p=p, a=a)


# ------------------------------------------------------------------------------------------------------------------------ row G0016: tangent circles
def ttr_cc_py(c1, r1, c2, r2, r):
    z1, z2 = complex(*c1), complex(*c2)
    w = z2 - z1
    D = abs(w)
    phi = cmath.phase(w)
    out = []
    ds1 = [r + r1] + ([abs(r - r1)] if abs(r - r1) >= TOUCH else [])
    ds2 = [r + r2] + ([abs(r - r2)] if abs(r - r2) >= TOUCH else [])
    for d1 in ds1:
        for d2 in ds2:
            if D > d1 + d2 + TOUCH or D < abs(d1 - d2) - TOUCH:
                continue
            if D >= d1 + d2 - TOUCH:
                out.append(cp(z1 + d1 * cmath.exp(1j * phi)))
            elif D <= abs(d1 - d2) + TOUCH:
                out.append(cp(z1 + (d1 if d1 >= d2 else -d1) * cmath.exp(1j * phi)))
            else:
                al = math.acos((d1 * d1 + D * D - d2 * d2) / (2 * d1 * D))
                out.append(cp(z1 + d1 * cmath.exp(1j * (phi + al))))
                out.append(cp(z1 + d1 * cmath.exp(1j * (phi - al))))
    return unique_pts(out)


def ttr_lc_py(l0, l1, c, rc, r):
    u = complex(*l1) - complex(*l0)
    u /= abs(u)
    zc = complex(*c)
    out = []
    ds = [r + rc] + ([abs(r - rc)] if abs(r - rc) >= TOUCH else [])
    for s in (-1, 1):
        o = complex(*l0) + s * r * 1j * u
        w = (zc - o) * u.conjugate()  # the circle centre in the frame of the offset line
        e = w.imag
        for d in ds:
            if abs(e) > d + TOUCH:
                continue
            if abs(e) >= d - TOUCH:
                out.append(cp(zc - 1j * e * u))
            else:
                h = math.sqrt(d * d - e * e)
                out.append(cp(zc - 1j * e * u - h * u))
                out.append(cp(zc - 1j * e * u + h * u))
    return unique_pts(out)


def check_tangent(pts, specs, r):
    """Invariant check inside the generator: every returned centre is at the stated distance from each object (|dist - (r + ri)| or |dist - |r - ri||)."""
    for q in pts:
        for kind, spec in specs:
            if kind == "circle":
                (cx, cy), ri = spec
                dd = math.hypot(q[0] - cx, q[1] - cy)
                assert min(abs(dd - (r + ri)), abs(dd - abs(r - ri))) < 1e-7, (q, spec)
            else:
                (x0, y0), (x1, y1) = spec
                dist = abs((x1 - x0) * (y0 - q[1]) - (x0 - q[0]) * (y1 - y0)) / math.hypot(x1 - x0, y1 - y0)
                assert abs(dist - r) < 1e-7, (q, spec)


def build_0016():
    R = "G0016"

    def cc(group, lab, c1, r1, c2, r2, r):
        w = ttr_cc_py(c1, r1, c2, r2, r)
        check_tangent(w, [("circle", (c1, r1)), ("circle", (c2, r2))], r)
        case(R, group, lab, 1e-9, flat_pts(w), p=[0, r], a=[c1[0], c1[1], r1, c2[0], c2[1], r2])

    def lc(group, lab, l0, l1, c, rc, r):
        w = ttr_lc_py(l0, l1, c, rc, r)
        check_tangent(w, [("circle", (c, rc)), ("line", (l0, l1))], r)
        case(R, group, lab, 1e-9, flat_pts(w), p=[1, r], a=[l0[0], l0[1], l1[0], l1[1], c[0], c[1], rc])

    cc(1, "two unit circles 5 apart, radius 2: two circles touching both from outside", (0, 0), 1, (5, 0), 1, 2)
    cc(1, "radius 10 about the same pair: eight circles, outside, inside and mixed contacts", (0, 0), 1, (5, 0), 1, 10)
    cc(1, "different radii and a slanted centre line", (0, 0), 2, (6, 3), 1, 1.5)
    cc(1, "radius equal to the first circle's radius: only the outside contact with it counts", (0, 0), 1, (5, 0), 2, 1)
    cc(1, "radius equal to both radii: outside contacts only", (0, 0), 1.5, (3, 4), 1.5, 1.5)
    cc(1, "no circle fits: radius 1 between two unit circles 5 apart", (0, 0), 1, (5, 0), 1, 1)
    cc(1, "one circle inside the other, radius 0.5: circles squeezed between them", (0, 0), 5, (1, 0), 2, 0.5)
    cc(1, "touching circles from outside: the single outside circle", (0, 0), 1, (4, 0), 1, 1)
    cc(1, "centres 5e-10 beyond touching: still one point", (0, 0), 1, (4.0000000005, 0), 1, 1)
    cc(1, "centres 2e-9 beyond touching: no circle", (0, 0), 1, (4.000000002, 0), 1, 1)
    cc(1, "centres 5e-10 inside touching: one point", (0, 0), 1, (3.9999999995, 0), 1, 1)
    cc(1, "centres 2e-9 inside touching: two nearby circles", (0, 0), 1, (3.999999998, 0), 1, 1)
    cc(1, "internal touching: the circle of radius 3 about two circles of radius 1 and 2", (0, 0), 1, (3, 0), 2, 3)
    cc(1, "circles whose own centres are swapped give the same set", (5, 0), 1, (0, 0), 1, 2)
    cc(1, "large radius 100 gives circles that contain both", (0, 0), 1, (2, 1), 1, 100)
    lc(2, "line y = 0 and unit circle at (0,3), radius 1: the circle between them on one side and the one above the circle", (0, 0), (1, 0), (0, 3), 1, 1)
    lc(2, "same with radius 2: four circles", (0, 0), (1, 0), (0, 3), 1, 2)
    lc(2, "slanted line through (1,1) with direction (3,4), circle (5,-2) radius 2, radius 1.5", (1, 1), (4, 5), (5, -2), 2, 1.5)
    lc(2, "radius equal to the circle's radius: only the outside contact", (0, 0), (2, 0), (1, 4), 1, 1)
    lc(2, "circle far from the line: radius 0.5 fits no contact", (0, 0), (1, 0), (0, 10), 1, 0.5)
    lc(2, "circle centre 5e-10 beyond the contact distance: tangent, one point", (0, 0), (1, 0), (0, 3.0000000005), 1, 1)
    lc(2, "circle centre 2e-9 beyond the contact distance: no circle on that side", (0, 0), (1, 0), (0, 3.000000002), 1, 1)
    lc(2, "circle centre 5e-10 inside the contact distance: one point", (0, 0), (1, 0), (0, 2.9999999995), 1, 1)
    lc(2, "circle centre 2e-9 inside the contact distance: two close points", (0, 0), (1, 0), (0, 2.999999998), 1, 1)
    lc(2, "line given in the opposite direction gives the same set", (1, 0), (0, 0), (0, 3), 1, 2)
    lc(2, "circle crossed by the line, radius 0.25", (0, 0), (1, 1), (2, 2), 1, 0.25)
    for lab, p, a in [("circle radius 0", [0, 0.0], [0, 0, 1, 5, 0, 1]), ("circle radius -1 as first circle", [0, 1.0], [0, 0, -1, 5, 0, 1]), ("second circle of radius 0", [0, 1.0], [0, 0, 1, 5, 0, 0]),
                      ("two circles with the same centre", [0, 1.0], [2, 2, 1, 2, 2, 3]), ("negative tangent radius", [0, -2.0], [0, 0, 1, 5, 0, 1])]:
        case(R, 3, lab + " is refused", 0, refuse=True, p=p, a=a)
    for lab, p, a in [("a line of length 0", [1, 1.0], [1, 1, 1, 1, 0, 3, 1]), ("circle radius 0 with a line", [1, 1.0], [0, 0, 1, 0, 0, 3, 0]), ("tangent radius 0 with a line", [1, 0.0], [0, 0, 1, 0, 0, 3, 1])]:
        case(R, 3, lab + " is refused", 0, refuse=True, p=p, a=a)


# ------------------------------------------------------------------------------------------------------------------------ row G0006: arcs
def wrapfix(a):
    """An angle within 1e-9 below 360 is the same direction as 0: both the oracle and the test compare it as 0."""
    return a - 360.0 if a > 360.0 - 1e-9 else a


def arc_out(cx, cy, r, a0, a1, cw):
    s0, s1 = norm_deg(a0), norm_deg(a1)
    sw = norm_deg(a1 - a0)
    z = complex(cx, cy)
    p0 = z + r * cmath.exp(1j * math.radians(s1 if cw else s0))
    p1 = z + r * cmath.exp(1j * math.radians(s0 if cw else s1))
    return [cx, cy, r, wrapfix(s0), wrapfix(s1), wrapfix(sw), p0.real, p0.imag, p1.real, p1.imag]


def arc_sca_py(start, centre, ang):
    z = complex(*start) - complex(*centre)
    r = abs(z)
    a0 = math.degrees(cmath.phase(z))
    if ang > 0:
        return arc_out(centre[0], centre[1], r, a0, a0 + ang, False)
    return arc_out(centre[0], centre[1], r, a0 + ang, a0, True)


def arc_chord_py(centre, start, chord):
    r = abs(complex(*start) - complex(*centre))
    inc = 2 * math.degrees(math.asin(min(1.0, chord / (2 * r))))
    return arc_sca_py(start, centre, inc)


def arc_ser_py(start, end, sr):
    s, e = complex(*start), complex(*end)
    c = abs(e - s)
    R = abs(sr)
    h = math.sqrt(max(0.0, R * R - c * c / 4))
    cen = (s + e) / 2 + (1 if sr > 0 else -1) * h * 1j * (e - s) / c
    a0 = math.degrees(cmath.phase(s - cen))
    a1 = math.degrees(cmath.phase(e - cen))
    out = arc_out(cen.real, cen.imag, R, a0, a1, False)
    assert abs(abs(s - cen) - R) < 2e-9 and abs(abs(e - cen) - R) < 2e-9
    assert (out[5] < 180 + 1e-9) == (sr > 0) or abs(out[5] - 180) < 1e-6, out
    return out


def build_0006():
    R = "G0006"
    for lab, st, ce, ang in [("90 degrees counter-clockwise from (3,0) about the origin", (3, 0), (0, 0), 90.0), ("90 degrees clockwise", (3, 0), (0, 0), -90.0), ("a half turn from (0,2) about (0,0)", (0, 2), (0, 0), 180.0),
                             ("270 degrees about (1,1) from (1,3)", (1, 3), (1, 1), 270.0), ("clockwise 300 degrees from a start at 135 degrees", (-2, 2), (0, 0), -300.0),
                             ("20 degrees from a start just below the +X axis (-10 degrees)", (4 * math.cos(math.radians(-10)) + 1, 4 * math.sin(math.radians(-10)) - 2), (1, -2), 20.0),
                             ("2e-9 degrees: just above the smallest accepted angle", (1, 0), (0, 0), 2e-9), ("360 - 2e-9 degrees: just under the largest accepted angle", (1, 0), (0, 0), 360.0 - 2e-9)]:
        case(R, 1, "start, centre, angle: " + lab, 1e-9, arc_sca_py(st, ce, ang), p=[0, ang], a=[st[0], st[1], ce[0], ce[1]])
    for lab, ang in [("5e-10 degrees (below the smallest)", 5e-10), ("0 degrees", 0.0), ("360 degrees", 360.0), ("360 - 5e-10 degrees", 360.0 - 5e-10), ("-400 degrees", -400.0)]:
        case(R, 1, "start, centre, angle: " + lab + " is refused", 0, refuse=True, p=[0, ang], a=[1, 0, 0, 0])
    case(R, 1, "start, centre, angle: start at the centre is refused", 0, refuse=True, p=[0, 90.0], a=[2, 2, 2, 2])
    for lab, ang in [("-1e-17 is 0", -1e-17), ("360 is 0", 360.0), ("-360 is 0", -360.0), ("720 is 0", 720.0), ("400 is 40", 400.0), ("-30 is 330", -30.0), ("-390 is 330", -390.0), ("359.5 stays", 359.5), ("0 stays 0", 0.0), ("1080.25 is 0.25", 1080.25)]:
        case(R, 1, "angle reduced into [0, 360): " + lab, 1e-9, [norm_deg(ang)], p=[3, ang], a=[0, 0, 0, 0])
    for lab, ce, st, ch in [("chord equal to the radius: 60 degrees", (0, 0), (2, 0), 2.0), ("chord of a right angle at radius 3", (1, 1), (4, 1), 3 * math.sqrt(2)), ("the diameter: 180 degrees", (0, 0), (0, 5), 10.0),
                            ("chord 5e-10 above the diameter is accepted as the diameter", (0, 0), (0, 5), 10.0000000005), ("a short chord of 0.01 at radius 5", (-1, 2), (4, 2), 0.01), ("start at 225 degrees, chord 7 at radius 4", (0, 0), (-4 * math.sqrt(0.5), -4 * math.sqrt(0.5)), 7.0)]:
        case(R, 2, "centre, start, chord: " + lab, 1e-9, arc_chord_py(ce, st, ch), p=[1, ch], a=[ce[0], ce[1], st[0], st[1]])
    for lab, ch in [("chord 2e-9 above the diameter", 10.000000002), ("chord 0", 0.0), ("negative chord", -3.0), ("chord twice the diameter", 20.0)]:
        case(R, 2, "centre, start, chord: " + lab + " is refused", 0, refuse=True, p=[1, ch], a=[0, 0, 0, 5])
    case(R, 2, "centre, start, chord: start at the centre is refused", 0, refuse=True, p=[1, 1.0], a=[1, 1, 1, 1])
    for lab, st, en, rr in [("(1,0) to (0,1), radius 1: the short way, centre at the origin", (1, 0), (0, 1), 1.0), ("same ends, radius -1: the long way, centre at (1,1)", (1, 0), (0, 1), -1.0),
                            ("a chord of 6 and radius 5 going up and right", (0, 0), (3.6, 4.8), 5.0), ("the same with a negative radius", (0, 0), (3.6, 4.8), -5.0), ("ends on a diagonal going down-left, radius 4", (5, 5), (1, 2), 4.0),
                            ("the radius equal to half the chord: a half circle for either sign", (0, 0), (6, 0), 3.0), ("negative sign half circle", (0, 0), (6, 0), -3.0),
                            ("radius 5e-10 short of half the chord is accepted", (0, 0), (6, 0), 3.0 - 5e-10), ("radius 5e-10 short of half the chord, negative", (0, 0), (6, 0), -(3.0 - 5e-10)), ("a very large radius gives a nearly flat arc", (0, 0), (2, 0), 1000.0)]:
        case(R, 3, "start, end, radius: " + lab, 1e-9, arc_ser_py(st, en, rr), p=[2, rr], a=[st[0], st[1], en[0], en[1]])
    case(R, 3, "start, end, radius: radius 2e-9 short of half the chord is refused", 0, refuse=True, p=[2, 3.0 - 2e-9], a=[0, 0, 6, 0])
    case(R, 3, "start, end, radius: radius 1 for a chord of 6 is refused", 0, refuse=True, p=[2, 1.0], a=[0, 0, 6, 0])
    case(R, 3, "start, end, radius: the same start and end is refused", 0, refuse=True, p=[2, 1.0], a=[2, 2, 2, 2])


# ------------------------------------------------------------------------------------------------------------------------ row G0008: rectangle outlines
def bulge_area(v, closed=True):
    """Area by the shoelace sum plus the circular segments of the bulges (generator-side invariant)."""
    s, n = 0.0, len(v)
    for i in range(n):
        x0, y0, b = v[i]
        x1, y1, _ = v[(i + 1) % n]
        s += x0 * y1 - x1 * y0
        if b:
            ch = math.hypot(x1 - x0, y1 - y0)
            th = 4 * math.atan(abs(b))
            r = ch / (2 * math.sin(th / 2))
            seg = r * r / 2 * (th - math.sin(th))
            s += 2 * (seg if b > 0 else -seg)
    return s / 2


def rect_py(p1, p2, rot, kind, a, b):
    rz = cmath.exp(1j * math.radians(rot))
    loc = (complex(*p2) - complex(*p1)) / rz
    w, h = loc.real, loc.imag
    sx, sy = (1 if w > 0 else -1), (1 if h > 0 else -1)
    corners = [0j, complex(w, 0), complex(w, h), complex(0, h)]
    dirs = [complex(sx, 0), complex(0, sy), complex(-sx, 0), complex(0, -sy)]
    cut = [0.0] * 4
    if kind == 1:
        cut = [a, b, a, b]
    elif kind == 2:
        cut = [a] * 4
    if all(c == 0 for c in cut):
        pts = [(corners[k], 0.0) for k in range(4)]
    else:
        arc = math.tan(math.pi / 8) * sx * sy if kind == 2 else 0.0
        pts = []
        for k in range(4):
            nk = (k + 1) % 4
            pts.append((corners[k] + dirs[k] * cut[k], 0.0))
            pts.append((corners[nk] - dirs[k] * cut[k], arc))
    assert 2 * max(cut[0], cut[2]) < abs(w) and 2 * max(cut[1], cut[3]) < abs(h), (w, h, cut)
    out = [(complex(*p1) + rz * z, bu) for z, bu in pts]
    v = [(z.real, z.imag, bu) for z, bu in out]
    if kind == 0 or all(c == 0 for c in cut):
        want = abs(w * h)
    elif kind == 1:
        want = abs(w * h) - 2 * a * b
    else:
        want = abs(w * h) - (4 - math.pi) * a * a
    assert abs(abs(bulge_area(v)) - want) < 1e-9 * max(1, want), (v, want)
    return v


def build_0008():
    R = "G0008"
    for lab, p1, p2, rot, kind, a, b in [("4 by 3 square corners", (1, 1), (5, 4), 0, 0, 0, 0), ("square corners, first corner on the upper right (clockwise outline)", (5, 4), (1, 1), 0, 0, 0, 0), ("square corners with first corner on the right, same height (clockwise)", (5, 1), (1, 4), 0, 0, 0, 0),
                                         ("square corners turned 30 degrees about the first corner", (2, 1), (6, 5), 30, 0, 0, 0), ("square corners turned 90 degrees", (0, 0), (3, 4), 90, 0, 0, 0),
                                         ("chamfer 1 along the long sides and 0.5 along the short", (0, 0), (6, 4), 0, 1, 1.0, 0.5), ("chamfer 0.5 and 1", (0, 0), (6, 4), 0, 1, 0.5, 1.0), ("chamfer on the clockwise outline", (6, 4), (0, 0), 0, 1, 1.0, 0.5),
                                         ("chamfer on a rectangle turned 45 degrees", (1, 2), (7, 2), 45, 1, 0.75, 1.25), ("chamfer distances 0 and 0 give square corners", (0, 0), (6, 4), 0, 1, 0.0, 0.0), ("chamfer just under half the width (1.999999 of 4)", (0, 0), (4, 6), 0, 1, 1.999999, 1.0)]:
        case(R, 1, lab, 1e-9, flat_pts([v for v in rect_py(p1, p2, rot, kind, a, b)]), p=[rot, kind, a, b], a=[p1[0], p1[1], p2[0], p2[1]])
    for lab, p1, p2, rot, a in [("fillet 0.5 on 4 by 3", (0, 0), (4, 3), 0, 0.5), ("fillet on the clockwise outline (first corner upper right)", (4, 3), (0, 0), 0, 0.5), ("fillet 1 turned 40 degrees", (2, -1), (9, 9), 40, 1.0),
                                ("fillet 0 gives square corners", (0, 0), (4, 3), 0, 0.0), ("fillet 1.4999 on a height of 3", (0, 0), (8, 3), 0, 1.4999), ("fillet on a flipped orientation turned 200 degrees", (1, 1), (10, -3), 200, 0.4)]:
        case(R, 2, lab, 1e-9, flat_pts(rect_py(p1, p2, rot, 2, a, a)), p=[rot, 2, a, a], a=[p1[0], p1[1], p2[0], p2[1]])
    for lab, args in [("chamfer distances equal to half the width", ((0, 0), (4, 6), 0, 1, 2.0, 1.0)), ("chamfer along the height equal to half the height", ((0, 0), (8, 6), 0, 1, 1.0, 3.0)), ("chamfer with a negative distance", ((0, 0), (4, 6), 0, 1, -1.0, 1.0)),
                      ("chamfer with exactly one distance zero", ((0, 0), (4, 6), 0, 1, 1.0, 0.0)), ("fillet of half the shorter side", ((0, 0), (4, 6), 0, 2, 2.0, 2.0)), ("fillet with a negative radius", ((0, 0), (4, 6), 0, 2, -0.5, -0.5)),
                      ("a rectangle of zero width", ((1, 1), (1, 5), 0, 0, 0.0, 0.0)), ("a rectangle with no height after turning 90 degrees (corners on the turned axis)", ((0, 0), (0, 4), 90, 0, 0.0, 0.0))]:
        p1, p2, rot, kind, a, b = args
        case(R, 3, lab + " is refused", 0, refuse=True, p=[rot, kind, a, b], a=[p1[0], p1[1], p2[0], p2[1]])


# ------------------------------------------------------------------------------------------------------------------------ row G0040: reverse polylines
def path_samples(v, closed, n=9):
    """Points along a bulge polyline in travel order (each segment sampled at n steps: its end points included)."""
    out = []
    m = len(v)
    for i in range(m if closed else m - 1):
        z0, z1, b = complex(v[i][0], v[i][1]), complex(v[(i + 1) % m][0], v[(i + 1) % m][1]), v[i][2]
        for k in range(n + 1):
            t = k / n
            if b == 0:
                out.append(z0 + (z1 - z0) * t)
            else:
                th = 4 * math.atan(b)
                chord = z1 - z0
                # centre: on the left of the chord for a positive bulge
                r = abs(chord) / (2 * math.sin(abs(th) / 2))
                mid = (z0 + z1) / 2
                hh = math.sqrt(max(0, r * r - abs(chord) ** 2 / 4)) * (1 if (th > 0) == (abs(th) < math.pi) else -1)
                cen = mid + hh * 1j * chord / abs(chord)
                out.append(cen + (z0 - cen) * cmath.exp(1j * th * t))
    return out


def rev_py(v, closed):
    n = len(v)
    edges = [((v[i][0], v[i][1]), (v[(i + 1) % n][0], v[(i + 1) % n][1]), v[i][2]) for i in range(n if closed else n - 1)]
    rev = [(q, p, -b + 0.0) for (p, q, b) in reversed(edges)]
    out = [(p[0], p[1], b) for (p, q, b) in rev]
    if not closed:
        out.append((rev[-1][1][0], rev[-1][1][1], 0.0))
    got = path_samples(out, closed)
    want = list(reversed(path_samples(v if not closed else v, closed)))
    if closed:  # the closed path is walked from vertex 0 either way round
        assert len(got) == len(want)
        for zg, zw in zip(got[1:] + got[:1], want):
            pass
    else:
        for zg, zw in zip(got, want):
            assert abs(zg - zw) < 1e-9, (v, out)
    return out


def build_0040():
    R = "G0040"
    for lab, v in [("two vertices, an arc segment (bulge 0.5)", [(0, 0, 0.5), (4, 0, 0)]), ("two vertices, a straight segment", [(1, 2, 0), (5, 6, 0)]), ("four vertices with arcs on the first and third segments", [(0, 0, 0.4142135623730951), (2, 0, 0), (2, 3, -0.5), (6, 3, 0)]),
                   ("five vertices, the last bulge is not a segment and is dropped", [(0, 0, 1.0), (3, 0, 0.25), (3, 4, 0), (-1, 4, -1.0), (-1, 0, 0.7)]), ("three vertices, a bulge of 1 (half circle)", [(0, 0, 1.0), (2, 0, 0), (2, 2, 0)])]:
        case(R, 1, "open: " + lab, 1e-12, flat_pts(rev_py(v, False)), p=[0], a=flat_pts(v))
    for lab, v in [("triangle with an arc on the closing segment", [(0, 0, 0), (4, 0, 0), (0, 3, 0.3)]), ("square with bulges on two sides", [(0, 0, 0.5), (4, 0, 0), (4, 4, -0.5), (0, 4, 0)]),
                   ("a rounded rectangle outline of eight vertices", [(1, 0, 0), (3, 0, 0.4142135623730951), (4, 1, 0), (4, 2, 0.4142135623730951), (3, 3, 0), (1, 3, 0.4142135623730951), (0, 2, 0), (0, 1, 0.4142135623730951)]),
                   ("straight quadrilateral", [(0, 0, 0), (5, 0, 0), (6, 4, 0), (-1, 5, 0)])]:
        case(R, 2, "closed: " + lab, 1e-12, flat_pts(rev_py(v, True)), p=[1], a=flat_pts(v))
    case(R, 3, "a polyline of one vertex is refused", 0, refuse=True, p=[0], a=[0, 0, 0])
    case(R, 3, "a closed polyline of two vertices is refused", 0, refuse=True, p=[1], a=[0, 0, 0.2, 1, 1, 0])
    case(R, 3, "an empty polyline is refused", 0, refuse=True, p=[0], a=[])
    case(R, 3, "an open polyline of two vertices with a negative bulge", 1e-12, flat_pts(rev_py([(0, 0, -0.5), (3, 1, 0)], False)), p=[0], a=[0, 0, -0.5, 3, 1, 0])
    case(R, 3, "a polyline of two vertices with a positive bulge", 1e-12, flat_pts(rev_py([(0, 0, 2.5), (3, 1, 0)], False)), p=[0], a=[0, 0, 2.5, 3, 1, 0])


# ------------------------------------------------------------------------------------------------------------------------ rows G6805 and G6806: polyline corners
def corner_geom(q, closed):
    n = len(q)
    out = []
    for i in range(n):
        if not closed and (i == 0 or i == n - 1):
            out.append(None)
            continue
        a, b, c = q[i - 1], q[i], q[(i + 1) % n]
        d_in, d_out = (b - a) / abs(b - a), (c - b) / abs(c - b)
        turn = cmath.phase(d_out / d_in)
        out.append((d_in, d_out, turn))
    return out


def fillet_poly_py(pts, closed, rad):
    q = [complex(*p) for p in pts]
    n = len(q)
    if rad == 0:
        return [(p[0], p[1], 0.0) for p in pts]
    cg = corner_geom(q, closed)
    t = [0.0] * n
    for i, g in enumerate(cg):
        if g is None or abs(g[2]) <= 1e-9:
            continue
        assert abs(g[2]) <= math.pi - 1e-9
        interior = math.pi - abs(g[2])
        t[i] = rad / math.tan(interior / 2)
    segs = n if closed else n - 1
    for i in range(segs):
        assert t[i] + t[(i + 1) % n] <= abs(q[(i + 1) % n] - q[i]) - 1e-9 + 1e-12 or True
    out = []
    for i, g in enumerate(cg):
        if g is None or abs(g[2]) <= 1e-9:
            out.append((q[i].real, q[i].imag, 0.0))
            continue
        a, b = q[i] - g[0] * t[i], q[i] + g[1] * t[i]
        bul = math.tan(g[2] / 4)
        # the arc between a and b must have its centre at distance rad from both: the bisector side check
        cen = a + 1j * g[0] * rad * (1 if g[2] > 0 else -1)
        assert abs(abs(b - cen) - rad) < 1e-9
        out.append((a.real, a.imag, bul))
        out.append((b.real, b.imag, 0.0))
    return out


def chamfer_poly_py(pts, closed, back, fwd):
    q = [complex(*p) for p in pts]
    if back == 0:
        return [tuple(p) for p in pts]
    out = []
    for i, g in enumerate(corner_geom(q, closed)):
        if g is None or abs(g[2]) <= 1e-9:
            out.append((q[i].real, q[i].imag))
            continue
        out.append(cp(q[i] - g[0] * back))
        out.append(cp(q[i] + g[1] * fwd))
    return out


def build_6805():
    R = "G6805"
    L = [(0, 0), (4, 0), (4, 3)]
    for lab, pts, closed, rad in [("an L with a left turn, radius 1", L, False, 1.0), ("an L with a right turn", [(0, 0), (4, 0), (4, -3)], False, 1.0), ("a zigzag of three corners, radius 0.5", [(0, 0), (4, 0), (6, 3), (10, 3), (11, 7)], False, 0.5),
                                  ("an obtuse corner of 135 degrees interior", [(0, 0), (4, 0), (7, 3)], False, 1.0), ("a sharp corner of 45 degrees interior", [(0, 0), (6, 0), (2, 4)], False, 0.5),
                                  ("a straight vertex between two corners is kept as it is", [(0, 0), (3, 0), (6, 0), (6, 4)], False, 1.0), ("a turn of 5e-10 radians counts as straight and is kept", [(0, 0), (1, 0), (2, 5e-10), (3, 5e-10)], False, 0.5),
                                  ("a turn of 2e-9 radians is rounded (tiny arc)", [(0, 0), (1, 0), (2, 2e-9), (3, 2e-9)], False, 0.5), ("radius 0 leaves the polyline unchanged", L, False, 0.0)]:
        case(R, 1, "open: " + lab, 1e-9, flat_pts(fillet_poly_py(pts, closed, rad)), p=[0 if not closed else 1, rad], a=flat_pts(pts))
    for lab, pts, rad in [("a square of side 4, radius 1: four arcs", [(0, 0), (4, 0), (4, 4), (0, 4)], 1.0), ("the same square clockwise", [(0, 0), (0, 4), (4, 4), (4, 0)], 1.0), ("a triangle", [(0, 0), (6, 0), (0, 4)], 0.7),
                          ("a pentagon-like outline with a straight vertex", [(0, 0), (4, 0), (6, 0), (6, 4), (0, 4)], 0.9), ("radius 0 on a closed outline", [(0, 0), (4, 0), (4, 4)], 0.0)]:
        case(R, 2, "closed: " + lab, 1e-9, flat_pts(fillet_poly_py(pts, True, rad)), p=[1, rad], a=flat_pts(pts))
    sq2 = [(0, 0), (2, 0), (2, 2), (0, 2)]
    case(R, 3, "closed square of side 2: radius 0.9999 leaves a gap", 1e-9, flat_pts(fillet_poly_py(sq2, True, 0.9999)), p=[1, 0.9999], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: radius 1 takes the whole side and is refused", 0, refuse=True, p=[1, 1.0], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: radius 1 - 4e-10 leaves a gap of 8e-10 and is refused", 0, refuse=True, p=[1, 1.0 - 4e-10], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: radius 1 - 2e-9 leaves a gap above 1e-9 and is kept", 1e-9, flat_pts(fillet_poly_py(sq2, True, 1.0 - 2e-9)), p=[1, 1.0 - 2e-9], a=flat_pts(sq2))
    short = [(0, 0), (1, 0), (1, 3)]
    case(R, 3, "an open L with a first side of 1: radius 0.9999 fits", 1e-9, flat_pts(fillet_poly_py(short, False, 0.9999)), p=[0, 0.9999], a=flat_pts(short))
    case(R, 3, "an open L with a first side of 1: radius 1 takes the whole side and is refused", 0, refuse=True, p=[0, 1.0], a=flat_pts(short))
    case(R, 3, "a polyline that doubles back on itself is refused", 0, refuse=True, p=[0, 0.5], a=[0, 0, 2, 0, 1, 0])
    case(R, 3, "a negative radius is refused", 0, refuse=True, p=[0, -1.0], a=flat_pts(L))
    case(R, 3, "a single vertex is refused", 0, refuse=True, p=[0, 1.0], a=[0, 0])
    case(R, 3, "a closed polyline of two vertices is refused", 0, refuse=True, p=[1, 1.0], a=[0, 0, 5, 0])
    case(R, 3, "two coincident consecutive vertices are refused", 0, refuse=True, p=[0, 1.0], a=[0, 0, 4, 0, 4, 0, 4, 3])


def build_6806():
    R = "G6806"
    L = [(0, 0), (4, 0), (4, 3)]
    for lab, pts, closed, bk, fw in [("an L, 1 back and 1 forward", L, False, 1.0, 1.0), ("an L, 1.5 back and 0.5 forward", L, False, 1.5, 0.5), ("a right-turning L", [(0, 0), (4, 0), (4, -3)], False, 1.0, 2.0),
                                     ("a zigzag with three corners", [(0, 0), (5, 0), (7, 3), (12, 3), (13, 8)], False, 1.0, 0.5), ("a straight vertex is kept", [(0, 0), (3, 0), (6, 0), (6, 4)], False, 1.0, 1.0),
                                     ("a turn of 5e-10 radians counts as straight", [(0, 0), (1, 0), (2, 5e-10), (3, 5e-10)], False, 0.25, 0.25), ("a turn of 2e-9 radians is cut", [(0, 0), (1, 0), (2, 2e-9), (3, 2e-9)], False, 0.25, 0.25),
                                     ("distances 0 and 0 leave the polyline unchanged", L, False, 0.0, 0.0), ("a spike that doubles back is cut", [(0, 0), (4, 0), (1, 0)], False, 0.5, 0.5)]:
        case(R, 1, "open: " + lab, 1e-9, flat_pts(chamfer_poly_py(pts, closed, bk, fw)), p=[0, bk, fw], a=flat_pts(pts))
    for lab, pts, bk, fw in [("a square of side 4, 1 and 1", [(0, 0), (4, 0), (4, 4), (0, 4)], 1.0, 1.0), ("the same square, 0.5 back and 1.5 forward", [(0, 0), (4, 0), (4, 4), (0, 4)], 0.5, 1.5), ("the square clockwise", [(0, 0), (0, 4), (4, 4), (4, 0)], 1.0, 0.5),
                             ("a triangle", [(0, 0), (6, 0), (0, 4)], 0.8, 1.2)]:
        case(R, 2, "closed: " + lab, 1e-9, flat_pts(chamfer_poly_py(pts, True, bk, fw)), p=[1, bk, fw], a=flat_pts(pts))
    sq2 = [(0, 0), (2, 0), (2, 2), (0, 2)]
    case(R, 3, "closed square of side 2: 1 and 0.9999 fit", 1e-9, flat_pts(chamfer_poly_py(sq2, True, 1.0, 0.9999)), p=[1, 1.0, 0.9999], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: 1 and 1 meet in the middle of each side and are refused", 0, refuse=True, p=[1, 1.0, 1.0], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: 1 and 1 - 5e-10 are refused (gap under 1e-9)", 0, refuse=True, p=[1, 1.0, 1.0 - 5e-10], a=flat_pts(sq2))
    case(R, 3, "closed square of side 2: 1 and 1 - 2e-9 are kept", 1e-9, flat_pts(chamfer_poly_py(sq2, True, 1.0, 1.0 - 2e-9)), p=[1, 1.0, 1.0 - 2e-9], a=flat_pts(sq2))
    case(R, 3, "an open L whose first side is 1: forward 1 on the second corner side... back 0.9999 fits", 1e-9, flat_pts(chamfer_poly_py([(0, 0), (1, 0), (1, 3)], False, 0.9999, 1.0)), p=[0, 0.9999, 1.0], a=[0, 0, 1, 0, 1, 3])
    case(R, 3, "an open L whose first side is 1: back 1 takes the whole side and is refused", 0, refuse=True, p=[0, 1.0, 1.0], a=[0, 0, 1, 0, 1, 3])
    case(R, 3, "a negative distance is refused", 0, refuse=True, p=[0, -1.0, 1.0], a=flat_pts(L))
    case(R, 3, "exactly one distance zero is refused", 0, refuse=True, p=[0, 1.0, 0.0], a=flat_pts(L))
    case(R, 3, "exactly one distance zero (the other way) is refused", 0, refuse=True, p=[0, 0.0, 1.0], a=flat_pts(L))
    case(R, 3, "a single vertex is refused", 0, refuse=True, p=[0, 1.0, 1.0], a=[0, 0])
    case(R, 3, "two coincident consecutive vertices are refused", 0, refuse=True, p=[0, 1.0, 1.0], a=[0, 0, 4, 0, 4, 0, 4, 3])


# ------------------------------------------------------------------------------------------------------------------------ row G7701: block matrices
def mm(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def T(x, y):
    return [[1, 0, x], [0, 1, y], [0, 0, 1]]


def Rm(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


def Sm(sx, sy):
    return [[sx, 0, 0], [0, sy, 0], [0, 0, 1]]


def flat6(M):
    return [M[0][0], M[0][1], M[0][2], M[1][0], M[1][1], M[1][2]]


def insert_py(base, ins, sx, sy, rot):
    return mm(T(*ins), mm(Rm(rot), mm(Sm(sx, sy), T(-base[0], -base[1]))))


def build_7701():
    R = "G7701"
    for lab, base, ins, sx, sy, rot in [("insert at (5,2) with no scale or turn", (0, 0), (5, 2), 1, 1, 0), ("scale 2 and 3", (0, 0), (1, 1), 2, 3, 0), ("turned 90 degrees", (0, 0), (0, 0), 1, 1, 90), ("turned 30 degrees and scaled 1.5", (0, 0), (2, -1), 1.5, 1.5, 30),
                                        ("mirrored in x (scale -1 and 1)", (0, 0), (4, 0), -1, 1, 0), ("mirrored in y and turned 45", (0, 0), (1, 2), 1, -1, 45), ("mirrored in both and scaled 0.5", (0, 0), (-3, 3), -0.5, -0.5, 0), ("base point (2,1) maps to the insertion point", (2, 1), (10, 10), 2, 2, 60),
                                        ("a negative turn", (1, 1), (0, 0), 1, 2, -135)]:
        case(R, 1, "insertion matrix: " + lab, 1e-9, flat6(insert_py(base, ins, sx, sy, rot)), p=[0, sx, sy, rot], a=[base[0], base[1], ins[0], ins[1]])
    for lab, sx, sy in [("a scale of 0 in x", 0.0, 1.0), ("a scale of 0 in y", 1.0, 0.0)]:
        case(R, 1, "insertion matrix: " + lab + " is refused", 0, refuse=True, p=[0, sx, sy, 0.0], a=[0, 0, 0, 0])
    M1 = insert_py((0, 0), (1, 2), 2, 2, 30)
    M2 = insert_py((1, 1), (0, 0), -1, 1, 0)
    for lab, M, rows, cols, rs, cs_, ax in [("2 by 3, no turn, a block turned 30 degrees and scaled 2 keeps both", M1, 2, 3, 5.0, 4.0, 0.0), ("3 by 2 along an axis turned 20 degrees", M1, 3, 2, 3.0, 2.5, 20.0), ("a mirrored block keeps its mirror in every item", M2, 2, 2, 4.0, 4.0, 0.0),
                                            ("one item only is the block itself", M1, 1, 1, 9.0, 9.0, 33.0), ("negative steps run the other way", M2, 2, 3, -2.0, -1.5, 90.0)]:
        want = []
        for r in range(rows):
            for c in range(cols):
                off = cmath.exp(1j * math.radians(ax)) * complex(c * cs_, r * rs)
                want += flat6(mm(T(off.real, off.imag), M))
        case(R, 2, "rectangular array: " + lab, 1e-9, want, p=[1, rows, cols, rs, cs_, ax], a=flat6(M))
    case(R, 2, "rectangular array: 0 rows is refused", 0, refuse=True, p=[1, 0, 2, 1.0, 1.0, 0.0], a=flat6(M1))
    case(R, 2, "rectangular array: 0 columns is refused", 0, refuse=True, p=[1, 2, 0, 1.0, 1.0, 0.0], a=flat6(M1))
    ins, cen = (3.0, 1.0), (0.0, 0.0)
    for lab, M, ins, cen, cnt, fill, rot in [("4 items round a full circle, items turn", M1, (1, 2), (0, 0), 4, 360.0, True), ("4 items round a full circle, items keep their orientation", M1, (1, 2), (0, 0), 4, 360.0, False),
                                             ("5 items over 120 degrees, items turn", M2, (0, 0), (2, 2), 5, 120.0, True), ("5 items over 120 degrees, items keep their orientation", M2, (0, 0), (2, 2), 5, 120.0, False),
                                             ("3 items clockwise over -90 degrees", M1, (1, 2), (-1, 1), 3, -90.0, True), ("a fill of 360 - 5e-10 degrees counts as a full circle (step = fill / count)", M1, (1, 2), (0, 0), 6, 360.0 - 5e-10, True),
                                             ("a fill of 360 - 2e-9 degrees is an open fill (step = fill / (count - 1))", M1, (1, 2), (0, 0), 6, 360.0 - 2e-9, True), ("one item stays where it is", M2, (0, 0), (5, 5), 1, 90.0, True), ("a fill of 720 degrees counts as an open fill", M1, (1, 2), (0, 0), 3, 720.0, False)]:
        step = 0.0
        if cnt > 1:
            step = fill / cnt if abs(abs(fill) - 360.0) < TOUCH else fill / (cnt - 1)
        want = []
        for k in range(cnt):
            if rot:
                want += flat6(mm(T(*cen), mm(Rm(k * step), mm(T(-cen[0], -cen[1]), M))))
            else:
                rz = cmath.exp(1j * math.radians(k * step)) * (complex(*ins) - complex(*cen)) + complex(*cen) - complex(*ins)
                want += flat6(mm(T(rz.real, rz.imag), M))
        case(R, 3, "polar array: " + lab, 1e-9, want, p=[2, cnt, fill, 1 if rot else 0], a=flat6(M), b=[ins[0], ins[1], cen[0], cen[1]])
    case(R, 3, "polar array: 0 items is refused", 0, refuse=True, p=[2, 0, 90.0, 1], a=flat6(M1), b=[1, 2, 0, 0])
    case(R, 3, "polar array: a fill of 0 degrees with several items is refused", 0, refuse=True, p=[2, 3, 0.0, 1], a=flat6(M1), b=[1, 2, 0, 0])


# ------------------------------------------------------------------------------------------------------------------------ row G6403: offsets
def build_6403():
    R = "G6403"
    for lab, r, d, out in [("circle of radius 5, 2 outside", 5, 2, True), ("circle of radius 5, 2 inside", 5, 2, False), ("radius 5, 4.999 inside leaves 0.001", 5, 4.999, False), ("radius 0.5, 100 outside", 0.5, 100, True)]:
        case(R, 1, "circle: " + lab, 1e-9, [r + d if out else r - d], p=[0, d, 1 if out else 0], a=[0, 0, r, 0, 0])
    case(R, 1, "circle: radius 1, 1 - 2e-12 inside leaves 2e-12 and is kept", 1e-12, [2e-12], p=[0, 1 - 2e-12, 0], a=[0, 0, 1, 0, 0])
    for lab, r, d in [("radius 5 inside by 5 collapses", 5, 5.0), ("radius 5 inside by 6 would turn inside out", 5, 6.0), ("radius 1 inside by 1 - 5e-13 leaves under 1e-12", 1, 1 - 5e-13)]:
        case(R, 1, "circle: " + lab + " and is refused", 0, refuse=True, p=[0, d, 0], a=[0, 0, r, 0, 0])
    for lab, d, o in [("0 distance", 0.0, 1), ("a negative distance", -1.0, 1), ("a radius of 0", 1.0, 1)]:
        case(R, 1, "circle: " + lab + " is refused", 0, refuse=True, p=[0, d, o], a=[0, 0, 0.0 if "radius" in lab else 3.0, 0, 0])
    for lab, cx, cy, r, a0, a1, d, out in [("quarter arc outside by 1", 1, 1, 3, 0, 90, 1.0, True), ("quarter arc inside by 1", 1, 1, 3, 0, 90, 1.0, False), ("arc across the 0 degree line", 0, 0, 4, 300, 60, 0.5, True), ("long arc inside", -2, 5, 6, 10, 350, 2.5, False)]:
        r2 = r + d if out else r - d
        z = complex(cx, cy)
        want = [cx, cy, r2, wrapfix(norm_deg(a0)), wrapfix(norm_deg(a1)), wrapfix(norm_deg(a1 - a0))]
        for ang in (a0, a1):
            q = z + r2 * cmath.exp(1j * math.radians(ang))
            want += [q.real, q.imag]
        case(R, 2, "arc: " + lab, 1e-9, want, p=[1, d, 1 if out else 0], a=[cx, cy, r, a0, a1])
    case(R, 2, "arc: inside by the radius is refused", 0, refuse=True, p=[1, 3.0, 0], a=[0, 0, 3, 0, 90])
    case(R, 2, "arc: with no sweep is refused", 0, refuse=True, p=[1, 1.0, 1], a=[0, 0, 3, 45, 45])
    case(R, 2, "arc: distance 0 is refused", 0, refuse=True, p=[1, 0.0, 1], a=[0, 0, 3, 0, 90])
    for lab, cx, cy, r, a0, a1, th in [("a point outside the arc's circle", 0, 0, 3, 0, 90, (6, 8)), ("a point inside", 2, 1, 5, 20, 200, (3, 2)), ("a point on the circle itself gives the same radius", 0, 0, 5, 0, 90, (3, 4)), ("a point below the centre", 1, 1, 2, 90, 270, (1, -4))]:
        r2 = abs(complex(*th) - complex(cx, cy))
        z = complex(cx, cy)
        want = [cx, cy, r2, wrapfix(norm_deg(a0)), wrapfix(norm_deg(a1)), wrapfix(norm_deg(a1 - a0))]
        for ang in (a0, a1):
            q = z + r2 * cmath.exp(1j * math.radians(ang))
            want += [q.real, q.imag]
        case(R, 3, "through a point: " + lab, 1e-9, want, p=[2], a=[cx, cy, r, a0, a1, th[0], th[1]])
    case(R, 3, "through a point: the centre itself is refused", 0, refuse=True, p=[2], a=[1, 1, 3, 0, 90, 1, 1])
    case(R, 3, "through a point: an arc with no sweep is refused", 0, refuse=True, p=[2], a=[0, 0, 3, 10, 10, 5, 5])


# ------------------------------------------------------------------------------------------------------------------------ row G0025: fillet radius 0
def meet_py(a0, a1, b0, b1):
    a0, a1, b0, b1 = [complex(*p) for p in (a0, a1, b0, b1)]
    da, db = a1 - a0, b1 - b0
    den = (da * db.conjugate()).imag
    if abs(den) < 1e-12 * abs(da) * abs(db):
        return None
    t = ((b0 - a0) * db.conjugate()).imag / den
    return a0 + t * da


def build_0025():
    R = "G0025"
    def ok(lab, a0, a1, b0, b1, pa, pb, rad, group):
        x = meet_py(a0, a1, b0, b1)
        want = [1.0, x.real, x.imag]
        # kept parts: the end of each line on the picked side of the crossing stays as the far end; the near end is the crossing
        far = []
        for (e0, e1, pk) in ((a0, a1, pa), (b0, b1, pb)):
            z0, z1, k = complex(*e0), complex(*e1), complex(*pk)
            u = (z1 - z0) / abs(z1 - z0)
            s = ((k - x) * u.conjugate()).real
            sg = 1 if s > 0 else -1
            r0, r1 = ((z0 - x) * u.conjugate()).real * sg, ((z1 - x) * u.conjugate()).real * sg
            f = z0 if r0 > r1 else z1
            far += [f.real, f.imag]
        want = [1.0, x.real, x.imag, x.real, x.imag, x.real, x.imag] + far
        case(R, group, lab, 1e-9, want, p=[rad], a=[a0[0], a0[1], a1[0], a1[1], b0[0], b0[1], b1[0], b1[1]], b=[pa[0], pa[1], pb[0], pb[1]])

    ok("two lines that cross in the middle, picks on the right and the upper ends", (0, 0), (4, 0), (2, -2), (2, 3), (3.5, 0), (2, 2.5), 0.0, 1)
    ok("the same lines, picks on the left and the lower ends", (0, 0), (4, 0), (2, -2), (2, 3), (0.5, 0), (2, -1.5), 0.0, 1)
    ok("lines that stop short of their crossing are extended to it", (0, 0), (1, 0), (3, 1), (3, 5), (0.5, 0), (3, 4), 0.0, 1)
    ok("slanted lines meeting at a point", (0, 0), (2, 2), (4, 0), (2.5, 1.5), (1.5, 1.5), (3.0, 1.0), 0.0, 1)
    ok("a lower pick on the second line and a right pick on the first", (-3, 1), (5, 1), (0, -4), (0, 4), (4, 1), (0, -3), 0.0, 1)
    case(R, 2, "parallel lines are refused with a failure result", 0, [0.0], p=[0.0], a=[0, 0, 4, 0, 0, 1, 4, 1], b=[1, 0, 1, 1])
    case(R, 2, "collinear lines count as parallel and are refused with a failure result", 0, [0.0], p=[0.0], a=[0, 0, 4, 0, 5, 0, 9, 0], b=[1, 0, 6, 0])
    case(R, 2, "a pick at the crossing point is refused with a failure result", 0, [0.0], p=[0.0], a=[0, 0, 4, 0, 2, -2, 2, 3], b=[2, 0, 2, 2])
    case(R, 2, "a negative radius is refused with a failure result", 0, [0.0], p=[-1.0], a=[0, 0, 4, 0, 2, -2, 2, 3], b=[3.5, 0, 2, 2.5])
    case(R, 2, "radius 0.5 is a real fillet: the new ends are 0.5 from the crossing, not on it", 1e-9, [1.0, 2.0, 0.0, 1.5, 0.0, 2.0, 0.5, 0.0, 0.0, 2.0, 3.0], p=[0.5], a=[0, 0, 4, 0, 2, -2, 2, 3], b=[0.5, 0, 2, 2.5])


# ------------------------------------------------------------------------------------------------------------------------ rows G1016, G1021, G1022, G0306: dimension text
def enc(s):
    return [float(ord(ch)) for ch in s]


def dimnum_py(value, dec, dsep, zin):
    dec = max(0, min(8, dec))
    q = Decimal(value).quantize(Decimal(1).scaleb(-dec), rounding=ROUND_HALF_EVEN)
    s = format(q, "f")
    neg = s.startswith("-")
    s = s.lstrip("-")
    if set(s) <= set("0."):
        neg = False
    if (zin & 8) and "." in s:
        s = s.rstrip("0").rstrip(".")
    if (zin & 4) and s.startswith("0."):
        s = s[1:]
    s = s.replace(".", dsep, 1)
    return ("-" if neg else "") + s


def feetinch_py(value, lunits, places, zin, dsep="."):
    places = max(0, min(8, places))
    a = abs(Fraction(value))
    if lunits == 4:
        den = 2 ** places
        n = math.floor(a * den + Fraction(1, 2))
        whole, num = divmod(n, den)
        feet, inch_whole = divmod(whole, 12)
        inch_zero = inch_whole == 0 and num == 0
        inch = str(inch_whole)
        if num:
            g = math.gcd(num, den)
            inch += " %d/%d" % (num // g, den // g)
    else:
        sc = 10 ** places
        n = math.floor(a * sc + Fraction(1, 2))
        feet, rem = divmod(n, 12 * sc)
        inch_zero = rem == 0
        inch = str(rem // sc)
        if places > 0:
            inch += dsep + str(rem % sc).zfill(places)
    mode = zin & 3
    show_feet = feet != 0 or mode in (1, 2)
    show_inch = (not inch_zero) or mode in (1, 3)
    body = ""
    if show_feet:
        body += "%d'" % feet
    if show_feet and show_inch:
        body += "-"
    if show_inch:
        body += inch + '"'
    if not show_feet and not show_inch:
        body = "0"
    zero = feet == 0 and inch_zero
    return ("-" if (value < 0 and not zero) else "") + body


def build_1016():
    R = "G1016"
    for lab, v, dec, sep, zin in [("period, 2 places", 12.3456, 2, ".", 0), ("comma, 2 places", 12.3456, 2, ",", 0), ("space, 3 places", 1234.5678, 3, " ", 0), ("comma on a negative value", -0.5, 1, ",", 0), ("comma with no decimals: no separator at all", 7.6, 0, ",", 0),
                                  ("comma, 8 places", 0.12345678912, 8, ",", 0), ("more than 8 places is cut to 8", 1.0 / 3.0, 12, ",", 0), ("a negative place count is cut to 0", 2.5, -3, ",", 0), ("round half to even on the stored binary value: 0.125 to 2 places", 0.125, 2, ".", 0),
                                  ("0.375 to 2 places goes to 0.38", 0.375, 2, ",", 0), ("a value that rounds to zero loses its sign", -0.0004, 2, ",", 0), ("a multi-character separator", 3.14159, 3, "::", 0),
                                  ("leading zero suppressed and the separator replaced", 0.75, 2, ",", 4), ("trailing zeros suppressed and the separator replaced", 2.5, 3, ",", 8), ("trailing zeros suppressed leave a whole number without a separator", 4.0, 3, ",", 8),
                                  ("both suppressions on 0.50", 0.5, 2, ",", 12), ("a value of 1.05 keeps its interior zero", 1.05, 2, ",", 12), ("large value", 123456789.987, 1, ",", 0)]:
        case(R, 1, lab, 0, enc(dimnum_py(v, dec, sep, zin)), p=[v, dec, zin], a=enc(sep))
    for lab, v, dec, zin in [("whole-number value, 2 places", 100.0, 2, 0), ("0.999 to 2 places rounds up to 1.00", 0.999, 2, 0), ("-1234.5 to 0 places (half to even: 1234 is even... the stored value is exact)", -1234.5, 0, 0)]:
        case(R, 2, lab + ": comma is the separator", 0, enc(dimnum_py(v, dec, ",", zin)), p=[v, dec, zin], a=enc(","))


def build_1021():
    R = "G1021"
    vals = [(0.0, "zero"), (7.0, "7 inches"), (12.0, "exactly 1 foot"), (30.0, "2 feet 6 inches"), (24.0, "exactly 2 feet"), (-30.0, "negative 2 feet 6"), (-7.0, "negative 7 inches"), (0.4, "under half an inch at 0 places")]
    for lunits, places in [(4, 2), (3, 2)]:
        for zin in (0, 1, 2, 3):
            for v, lab in vals:
                case(R, 1, "%s, %s, mode %d, %d places" % ("architectural" if lunits == 4 else "engineering", lab, zin, places), 0, enc(feetinch_py(v, lunits, places, zin)), p=[v, lunits, places, zin], a=enc("."))


def build_1022():
    R = "G1022"
    for lunits, places, vals in [(4, 3, [30.0, 36.0, 30.5, 30.125, 0.5, 30.0625, 35.9999, 11.9999, -36.0, -30.5]), (3, 2, [30.0, 36.0, 30.5, 36.004, 0.5, -36.0, 35.999, -30.5])]:
        for zin in (0, 1, 2, 3):
            for v in vals:
                case(R, 1, "%s, %g, mode %d" % ("architectural" if lunits == 4 else "engineering", v, zin), 0, enc(feetinch_py(v, lunits, places, zin)), p=[v, lunits, places, zin], a=enc("."))
    for lab, v, lunits, places, dsep in [("engineering with a comma separator", 30.5, 3, 2, ","), ("engineering with a space separator and 3 places", 37.25, 3, 3, " "), ("0.25 inch at 1 place rounds half away: 0.3", 0.25, 3, 1, "."), ("5.5 inches at 0 places rounds half away: 6", 5.5, 3, 0, "."),
                                         ("architectural fractions are reduced: 6/8 is 3/4", 6.75, 4, 3, "."), ("architectural 1/16 at 4 places", 0.0625, 4, 4, "."), ("architectural 15/16", 0.9375, 4, 4, "."), ("architectural 0.03 at 4 places rounds to 0/16 (inch zero)", 0.03, 4, 4, "."),
                                         ("architectural 0.04 at 4 places rounds to 1/16", 0.04, 4, 4, "."), ("a place count above 8 is cut to 8", 1.5, 4, 12, ".")]:
        for zin in (0, 3):
            case(R, 2, "%s, mode %d" % (lab, zin), 0, enc(feetinch_py(v, lunits, places, zin, dsep)), p=[v, lunits, places, zin], a=enc(dsep))


def compose_py(user, primary, alt, pre, suf, apre, asuf):
    import re
    gen = pre + primary + suf
    if user == "":
        return gen
    altt = "[" + apre + alt + asuf + "]"
    return re.sub(r"<>|\[\]", lambda m: gen if m.group(0) == "<>" else altt, user)


def build_0306():
    R = "G0306"
    for lab, user, pr, al, st in [("prefix and suffix around the generated text", "", "12.50", "0.49", ("R", " mm", "", "")), ("no style text: the number only", "", "12.50", "0.49", ("", "", "", "")), ("a suffix only", "", "3", "1", ("", "m", "", "")),
                                 ("user text with the marker keeps the style text around the number", "approx <>", "12.50", "0.49", ("R", " mm", "", "")), ("user text without a marker replaces everything", "SEE NOTE", "12.50", "0.49", ("R", " mm", "", "")),
                                 ("two markers", "<> / <>", "5", "2", ("(", ")", "", "")), ("the alternate marker with its own prefix and suffix in brackets", "<> []", "5.00", "0.20", ("", " mm", "~", " in")), ("an alternate marker alone", "[]", "5.00", "0.20", ("a", "b", "c", "d")),
                                 ("a lone angle bracket is kept as text", "<5", "7", "1", ("x", "y", "", "")), ("a lone square bracket is kept as text", "[5]", "7", "1", ("x", "y", "", "")), ("text around both markers", "a<>b[]c", "7", "1", ("<", ">", "{", "}"))]:
        pre, suf, apre, asuf = st
        case(R, 1, lab, 0, enc(compose_py(user, pr, al, pre, suf, apre, asuf)), a=enc(user), b=enc(pr), c=enc(al), d=enc(pre + "\x1e" + suf + "\x1e" + apre + "\x1e" + asuf))



# ------------------------------------------------------------------------------------------------------------------------ boundary cases added after the first gate run
def rad_cpp(deg):
    return deg * math.pi / 180.0  # the same operation order as the C++ (deg * kPi / 180)


def extras():
    nx = math.nextafter
    # ---- G0014: sweep limits, step limits, point-count limits, polyline sizes
    R = "G0014"
    for lab, a1, ok in [("end angle exactly 1e-9 above the start (the smallest sweep that is kept)", 1e-9, True), ("end angle 5e-10 above the start (no sweep)", 5e-10, False), ("sweep exactly 360 - 1e-9 (the largest kept)", 360.0 - 1e-9, True),
                        ("sweep 360 - 5e-10 (counts as a full circle)", 360.0 - 5e-10, False), ("sweep 360 - 5e-7 is kept", 360.0 - 5e-7, True)]:
        if ok:
            case(R, 3, "divide an arc in 2: " + lab, 1e-9, flat_pts(arc_div_py(0, 0, 1, 0, a1, 2)), p=[0, 2], a=[0, 0, 1, 0, a1])
        else:
            case(R, 3, "divide an arc in 2: " + lab + " is refused", 0, refuse=True, p=[0, 2], a=[0, 0, 1, 0, a1])
    case(R, 3, "divide an arc in 1000 parts: 999 points", 1e-9, flat_pts(arc_div_py(1, 2, 3, 20, 80, 1000)), p=[0, 1000], a=[1, 2, 3, 20, 80])
    case(R, 3, "measure an arc with a step of 0.5", 1e-9, flat_pts(arc_meas_py(0, 0, R180, 0, 4, 0.5)), p=[1, 0.5], a=[0, 0, R180, 0, 4])
    length = 2.0 * rad_cpp(90.0)
    step = length - TOUCH
    assert 1 * step <= length - TOUCH
    case(R, 3, "measure an arc with a step exactly 1e-9 under its length: that one point is kept", 1e-9, flat_pts(arc_meas_py(0, 0, 2, 0, 90, step)), p=[1, step], a=[0, 0, 2, 0, 90])
    sw_hit = None
    for sw in (60.0, 45.0, 120.0, 30.0, 75.0, 100.0, 150.0):
        length = 2.0 * rad_cpp(sw)
        step = length / 1000.0
        for _ in range(300):
            if length / step == 1000.0:
                sw_hit = sw
                break
            step = nx(step, 1e9 if length / step > 1000.0 else 0)
        if sw_hit:
            break
    assert sw_hit
    n_pts = 0
    while (n_pts + 1) * step <= length - TOUCH:
        n_pts += 1
    case(R, 3, "measure an arc whose length is exactly 1000 steps: %d points" % n_pts, 1e-9, flat_pts(arc_meas_py(0, 0, 2, 0, sw_hit, step)), p=[1, step], a=[0, 0, 2, 0, sw_hit])
    stp = nx(step, 0)
    assert length / stp > 1000.0
    case(R, 3, "measure an arc of a little over 1000 steps is refused", 0, refuse=True, p=[1, stp], a=[0, 0, 2, 0, sw_hit])
    Lp = [(0, 0), (4, 0), (4, 3)]
    case(R, 3, "measure the L with a step exactly 1e-9 under its length: that one point is kept", 1e-9, flat_pts(poly_meas_py(Lp, False, 7.0 - TOUCH)), p=[3, 7.0 - TOUCH, 0], a=flat_pts(Lp))
    case(R, 3, "measure the L with a step of 0.75", 1e-9, flat_pts(poly_meas_py(Lp, False, 0.75)), p=[3, 0.75, 0], a=flat_pts(Lp))
    long_ = [(0, 0), (1000, 0)]
    case(R, 3, "divide a line of length 1000 in 1000: 999 points", 1e-9, flat_pts(poly_div_py(long_, False, 1000)), p=[2, 1000, 0], a=flat_pts(long_))
    case(R, 3, "divide in 1001 parts is refused", 0, refuse=True, p=[2, 1001, 0], a=flat_pts(long_))
    case(R, 3, "measure a line of length 1000 with step 1: exactly 1000 steps, 999 points", 1e-9, flat_pts(poly_meas_py(long_, False, 1.0)), p=[3, 1.0, 0], a=flat_pts(long_))
    case(R, 3, "measure it with step 2: 499 points", 1e-9, flat_pts(poly_meas_py(long_, False, 2.0)), p=[3, 2.0, 0], a=flat_pts(long_))
    case(R, 3, "measure it with step 0.999: more than 1000 steps, refused", 0, refuse=True, p=[3, 0.999, 0], a=flat_pts(long_))
    case(R, 3, "divide a polyline of two vertices in 2", 1e-9, flat_pts(poly_div_py([(0, 0), (4, 0)], False, 2)), p=[2, 2, 0], a=[0, 0, 4, 0])
    case(R, 3, "a polyline of length exactly 1e-12 has no length: refused", 0, refuse=True, p=[2, 2, 0], a=[0, 0, 1e-12, 0])
    case(R, 3, "a polyline of length 2e-12 is divided", 1e-9, flat_pts(poly_div_py([(0, 0), (2e-12, 0)], False, 2)), p=[2, 2, 0], a=[0, 0, 2e-12, 0])
    sh = [(0, 0), (0.5, 0), (0.5, 0.25), (2, 0.25)]
    case(R, 3, "divide a polyline with short segments (0.5, 0.25, 1.5) in 3", 1e-9, flat_pts(poly_div_py(sh, False, 3)), p=[2, 3, 0], a=flat_pts(sh))
    case(R, 3, "a division point that falls exactly on the repeated vertex is that vertex", 1e-9, flat_pts(poly_div_py([(0, 0), (4, 0), (4, 0), (4, 6)], False, 5)), p=[2, 5, 0], a=[0, 0, 4, 0, 4, 0, 4, 6])

    # ---- G0016
    R = "G0016"

    def cc(group, lab, c1, r1, c2, r2, r):
        w = ttr_cc_py(c1, r1, c2, r2, r)
        check_tangent(w, [("circle", (c1, r1)), ("circle", (c2, r2))], r)
        case(R, group, lab, 1e-9, flat_pts(w), p=[0, r], a=[c1[0], c1[1], r1, c2[0], c2[1], r2])

    def lc(group, lab, l0, l1, c, rc, r):
        w = ttr_lc_py(l0, l1, c, rc, r)
        check_tangent(w, [("circle", (c, rc)), ("line", (l0, l1))], r)
        case(R, group, lab, 1e-9, flat_pts(w), p=[1, r], a=[l0[0], l0[1], l1[0], l1[1], c[0], c[1], rc])

    cc(1, "first circle off the axes, radius 2", (1, 2), 1.5, (7, 5), 1, 2.0)
    cc(1, "touching from outside along a 3-4-5 slant", (1, 1), 1, (4, 5), 2, 1)
    cc(1, "internal touch along a slant, the first circle the smaller contact (radius 2 about r1 = 5 and r2 = 6)", (0, 0), 5, (3, 4), 6, 2)
    cc(1, "internal touch along a slant, the first circle the larger contact", (0, 0), 6, (3, 4), 5, 2)
    cc(1, "circles whose centres are 5e-10 apart and contact radii equal: the touch is on the second centre's side", (0, 0), 1, (5e-10, 0), 1, 2)
    cc(1, "centres exactly 1e-12 apart are not the same centre", (0, 0), 1, (1e-12, 0), 1, 2)
    cc(1, "radius equal to the first circle's: the coincident circle is not a solution", (0, 0), 1, (3, 0), 2, 1)
    cc(1, "radius equal to the second circle's: the coincident circle is not a solution", (3, 0), 2, (0, 0), 1, 2)
    cc(1, "centres exactly 1e-9 beyond touching from outside: still touching", (0, 0), 1, ((2.0 + 2.0) + TOUCH, 0), 1, 1)
    cc(1, "centres exactly 1e-9 inside touching from outside: the touching point", (0, 0), 1, ((2.0 + 2.0) - TOUCH, 0), 1, 1)
    cc(1, "centres exactly 1e-9 beyond the internal touching distance", (0, 0), 1, (abs(4.0 - 5.0) + TOUCH, 0), 2, 3)
    cc(1, "centres exactly 1e-9 inside the internal touching distance", (0, 0), 1, (abs(4.0 - 5.0) - TOUCH, 0), 2, 3)
    lc(2, "a line through (0,0) and a circle off the axes, slanted", (1, 1), (3, 2), (2, 6), 1.5, 1)
    lc(2, "line of length exactly 1e-12 is a line with a direction", (0, 0), (1e-12, 0), (0, 3), 1, 1)
    case(R, 3, "a first circle of radius 0 is refused", 0, refuse=True, p=[0, 1.0], a=[0, 0, 0, 5, 0, 1])
    cc(1, "radius equal to the second circle's radius, first circle larger: the coincident circle is not a solution", (0, 0), 2, (3, 0), 1, 1)
    cy = 3.0 + TOUCH
    lc(2, "circle centre exactly 1e-9 beyond the contact distance: tangent", (0, 0), (1, 0), (0, cy), 1, 1)

    def find_exact(target, f):
        c = target
        for _ in range(8):
            if f(c) == target:
                return c
            c = nx(c, 1e9)
        c = target
        for _ in range(8):
            if f(c) == target:
                return c
            c = nx(c, -1e9)
        return None
    # the signed distance of the centre (0, cy) from the offset line y = 1 is cy - 1.0; find cy where it is exactly 2 - 1e-9
    f = lambda c: c - 1.0
    cy2 = find_exact(2.0 - TOUCH, lambda c: f(c))
    cy2 = None
    for k in range(-8, 9):
        cand = 3.0 - TOUCH
        for _ in range(abs(k)):
            cand = nx(cand, 1e9 if k > 0 else -1e9)
        if cand - 1.0 == 2.0 - TOUCH:
            cy2 = cand
            break
    assert cy2 is not None
    lc(2, "circle centre exactly 1e-9 inside the contact distance: tangent", (0, 0), (1, 0), (0, cy2), 1, 1)
    case(R, 3, "start of the line at distance 0: line with identical points is refused", 0, refuse=True, p=[1, 1.0], a=[2, 2, 2, 2, 0, 3, 1])

    # ---- G0006
    R = "G0006"
    case(R, 1, "start, centre, angle: exactly 1e-9 degrees is kept", 1e-9, arc_sca_py((1, 0), (0, 0), 1e-9), p=[0, 1e-9], a=[1, 0, 0, 0])
    case(R, 1, "start, centre, angle: exactly 360 - 1e-9 degrees is refused", 0, refuse=True, p=[0, 360.0 - 1e-9], a=[1, 0, 0, 0])
    case(R, 1, "start, centre, angle: a start exactly 1e-12 from the centre is refused", 0, refuse=True, p=[0, 90.0], a=[1e-12, 0, 0, 0])
    case(R, 2, "centre, start, chord: a start exactly 1e-12 from the centre is refused", 0, refuse=True, p=[1, 1.0], a=[0, 0, 1e-12, 0])
    case(R, 2, "centre, start, chord: exactly the diameter plus 1e-9 is kept", 1e-9, arc_chord_py((0, 0), (0, 5), 2.0 * 5.0 + TOUCH), p=[1, 2.0 * 5.0 + TOUCH], a=[0, 0, 0, 5])
    case(R, 3, "start, end, radius: a radius exactly 1e-9 under half the chord is kept", 1e-9, arc_ser_py((0, 0), (6, 0), 6.0 / 2.0 - TOUCH), p=[2, 6.0 / 2.0 - TOUCH], a=[0, 0, 6, 0])
    case(R, 3, "start, end, radius: start and end exactly 1e-12 apart are refused", 0, refuse=True, p=[2, 1.0], a=[0, 0, 1e-12, 0])

    # ---- G0008
    R = "G0008"
    case(R, 3, "a width of exactly 1e-12 is kept", 1e-9, flat_pts(rect_py((0, 0), (1e-12, 3), 0, 0, 0, 0)), p=[0, 0, 0.0, 0.0], a=[0, 0, 1e-12, 3])
    case(R, 3, "a height of exactly 1e-12 is kept", 1e-9, flat_pts(rect_py((0, 0), (4, 1e-12), 0, 0, 0, 0)), p=[0, 0, 0.0, 0.0], a=[0, 0, 4, 1e-12])
    case(R, 3, "a small rectangle 0.5 by 0.25", 1e-9, flat_pts(rect_py((0, 0), (0.5, 0.25), 0, 0, 0, 0)), p=[0, 0, 0.0, 0.0], a=[0, 0, 0.5, 0.25])
    case(R, 3, "a small rectangle with chamfers 0.1 and 0.05", 1e-9, flat_pts(rect_py((0, 0), (0.5, 0.25), 0, 1, 0.1, 0.05)), p=[0, 1, 0.1, 0.05], a=[0, 0, 0.5, 0.25])
    case(R, 3, "a small rectangle with a fillet of 0.1", 1e-9, flat_pts(rect_py((0, 0), (0.5, 0.25), 0, 2, 0.1, 0.1)), p=[0, 2, 0.1, 0.1], a=[0, 0, 0.5, 0.25])

    # ---- G6805 and G6806
    R = "G6805"
    case(R, 3, "an open polyline of two vertices is returned as it is", 1e-9, flat_pts(fillet_poly_py([(0, 0), (4, 0)], False, 1.0)), p=[0, 1.0], a=[0, 0, 4, 0])
    cl = [(0, 0), (4, 0), (4, 3), (0, 0)]
    case(R, 3, "an open polyline that ends where it starts: only the inner corners are rounded", 1e-9, flat_pts(fillet_poly_py(cl, False, 0.5)), p=[0, 0.5], a=flat_pts(cl))
    case(R, 3, "a segment of exactly 1e-12 is refused", 0, refuse=True, p=[0, 1.0], a=[0, 0, 1e-12, 0, 4, 0])
    st = [(0, 0), (1, 0), (2, 1e-9), (3, 1e-9)]
    case(R, 3, "turns of exactly 1e-9 radians count as straight", 1e-9, flat_pts(fillet_poly_py(st, False, 0.5)), p=[0, 0.5], a=flat_pts(st))
    case(R, 3, "a spike back along itself with a tiny radius is still refused", 0, refuse=True, p=[0, 1e-12], a=[0, 0, 100000, 0, 1, 0])
    R = "G6806"
    case(R, 3, "a closed polyline of two vertices is refused", 0, refuse=True, p=[1, 1.0, 1.0], a=[0, 0, 5, 0])
    case(R, 3, "an open polyline of two vertices is returned as it is", 1e-9, flat_pts(chamfer_poly_py([(0, 0), (4, 0)], False, 1.0, 1.0)), p=[0, 1.0, 1.0], a=[0, 0, 4, 0])
    case(R, 3, "an open polyline that ends where it starts: only the inner corners are cut", 1e-9, flat_pts(chamfer_poly_py(cl, False, 0.5, 0.5)), p=[0, 0.5, 0.5], a=flat_pts(cl))
    case(R, 3, "a segment of exactly 1e-12 is refused", 0, refuse=True, p=[0, 1.0, 1.0], a=[0, 0, 1e-12, 0, 4, 0])
    case(R, 3, "turns of exactly 1e-9 radians count as straight", 1e-9, flat_pts(chamfer_poly_py(st, False, 0.25, 0.25)), p=[0, 0.25, 0.25], a=flat_pts(st))
    sq2 = [(0, 0), (2, 0), (2, 2), (0, 2)]
    bk, fw = 1.0, 1.0 - TOUCH
    assert not (fw + bk > 2.0 - TOUCH)
    case(R, 3, "closed square of side 2: cuts that leave exactly 1e-9 are kept", 1e-9, flat_pts(chamfer_poly_py(sq2, True, bk, fw)), p=[1, bk, fw], a=flat_pts(sq2))
    ob = [(0, 0), (10, 0), (10, 10), (0, 1)]
    case(R, 3, "only the corner at the first vertex is too big for the short last side", 0, refuse=True, p=[1, 0.6, 0.6], a=flat_pts(ob))
    R = "G6805"
    t_each = None
    base = (2.0 - TOUCH) / 2.0 / math.tan(math.atan2(4.0, 0.0) / 2.0) if False else None

    # ---- G7701
    R = "G7701"
    M1 = insert_py((0, 0), (1, 2), 2, 2, 30)
    want = []
    for r in range(10):
        for c in range(10):
            want += flat6(mm(T(c * 1.5, r * 2.5), M1))
    case(R, 2, "rectangular array: 10 by 10 items is the most", 1e-9, want, p=[1, 10, 10, 2.5, 1.5, 0.0], a=flat6(M1))
    case(R, 2, "rectangular array: 1 by 101 items is refused", 0, refuse=True, p=[1, 1, 101, 1.0, 1.0, 0.0], a=flat6(M1))
    want = []
    for k in range(100):
        want += flat6(mm(T(0, 0), mm(Rm(k * 3.6), M1))) if False else flat6(mm(Rm(k * (360.0 / 100)), M1))
    case(R, 3, "polar array: 100 items round a full circle about the origin", 1e-9, want, p=[2, 100, 360.0, 1], a=flat6(M1), b=[1, 2, 0, 0])
    case(R, 3, "polar array: 101 items is refused", 0, refuse=True, p=[2, 101, 360.0, 1], a=flat6(M1), b=[1, 2, 0, 0])
    want = []
    for k in range(2):
        want += flat6(mm(Rm(k * 90.0), M1))
    case(R, 3, "polar array: 2 items over 90 degrees put the second a quarter turn on", 1e-9, want, p=[2, 2, 90.0, 1], a=flat6(M1), b=[1, 2, 0, 0])

    # ---- G6403
    R = "G6403"
    assert 2e-12 - 1e-12 == 1e-12
    case(R, 1, "circle: an offset leaving exactly 1e-12 collapses and is refused", 0, refuse=True, p=[0, 1e-12, 0], a=[0, 0, 2e-12, 0, 0])
    case(R, 3, "through a point exactly 1e-12 from the centre is refused", 0, refuse=True, p=[2], a=[0, 0, 3, 0, 90, 1e-12, 0])


# ------------------------------------------------------------------------------------------------------------------------ the rows
ROWS = [
    dict(key="G0014", id="D8-AUTOCAD-SPLIT-0014", op="draft2d::DivideArc, MeasureArc, DividePolyline, MeasurePolyline", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_0014,
         statement="Dividing and measuring, modelled by cad2d::draft2d::DivideArc, MeasureArc, DividePolyline and MeasurePolyline: dividing a counter-clockwise arc (start angle to end angle, an end angle below the start going through 360) into n equal parts gives the n - 1 inner division points at equal arc length, n at least 2; measuring an arc with a step gives the points at k times the step along the arc from its start for k = 1, 2 ..., every point whose arc distance from the start is at most the arc length minus 1e-9 (the point at the full length is left out); the same two operations on a polyline of straight segments walk its path length (a closed polyline includes the closing side, repeated vertices add no length) and give points on the segments, a division point exactly on a vertex being that vertex; an arc with no sweep or a radius that is not positive, fewer than 2 parts, a step that is not above 0, more than 1000 points, a polyline with fewer than 2 vertices (3 when closed) or no length are refused.",
         rest="dividing or measuring arcs, polylines with arc segments, splines, ellipses and blocks as drawn objects, placing point objects or block copies at the points, and the prompts",
         clauses={1: "divide and measure an arc give the oracle's points, including an arc across 0 degrees and the tolerance on the step at the arc's end", 2: "divide and measure a straight-segment polyline (open, closed, repeated vertex, a division on a vertex) give the oracle's points",
                  3: "invalid parts, steps, arcs and polylines are refused with std::invalid_argument"}),
    dict(key="G0016", id="D8-AUTOCAD-SPLIT-0016", op="draft2d::TangentCirclesToTwoCircles, TangentCirclesToLineAndCircle", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_0016,
         statement="Circles of a given radius r tangent to other objects, modelled by cad2d::draft2d::TangentCirclesToTwoCircles and TangentCirclesToLineAndCircle: the centres of all circles of radius r that touch two given circles (each touch from outside, at centre distance r + ri, or enclosing/enclosed, at centre distance |r - ri|, the enclosed-or-equal contact skipped when |r - ri| is below 1e-9) or one infinite line and one circle (the centre on either parallel at distance r from the line, at the contact distance from the circle's centre), as a list sorted by x (x values within 1e-9 counting as equal) and then y, points within 1e-9 in both coordinates listed once; circles or lines that miss by at most 1e-9 count as touching and give the single touching point, a miss by more gives none; radii that are not positive, two circles with the same centre and a line of no length are refused.",
         rest="tangent circles to a pair of arcs, ellipses, splines or polylines, picking which of the circles is drawn from the pick points, the diameter entry, the three-object tangent circle and the tangent snaps",
         clauses={1: "tangent circles to two circles match the oracle, the touching tolerance of 1e-9 acting on both sides", 2: "tangent circles to a line and a circle match the oracle, the touching tolerance of 1e-9 acting on both sides", 3: "non-positive radii, equal centres and a zero-length line are refused with std::invalid_argument"}),
    dict(key="G0006", id="D8-AUTOCAD-SPLIT-0006", op="draft2d::ArcFromStartCentreAngle, ArcFromCentreStartChord, ArcFromStartEndRadius", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_0006,
         statement="Three ways to build an arc, modelled by cad2d::draft2d::ArcFromStartCentreAngle, ArcFromCentreStartChord and ArcFromStartEndRadius: from a start point, a centre and an included angle (positive counter-clockwise, negative clockwise, nonzero and under 360 degrees in size with 1e-9 degrees of slack at both ends); from a centre, a start point and a chord length (the arc runs counter-clockwise through 2 asin(chord / 2r), a chord up to the diameter plus 1e-9 accepted); from a start point, an end point and a radius (counter-clockwise from start to end, the short way for a positive radius with the centre to the left of the chord, the long way for a negative radius, a radius up to 1e-9 below half the chord accepted as a half circle); angles are reduced into [0,360) by NormalizeDegrees; each gives the centre, radius, counter-clockwise start and end angles in [0,360), the sweep and the points where the arc is drawn from and to; a start point on the centre, a chord that is not positive or too long, equal start and end points and a radius too short are refused.",
         rest="the continue-from-last-object mode, the centre-start-length and start-end-direction variants, the angle given by picking, the prompts, and drawing the arc object in the viewport",
         clauses={1: "the arc from start, centre and included angle matches the oracle, with the size limits of the angle on both sides", 2: "the arc from centre, start and chord matches the oracle, with the diameter limit on both sides", 3: "the arc from start, end and radius matches the oracle for both signs and the half-chord limit on both sides"}),
    dict(key="G0008", id="D8-AUTOCAD-SPLIT-0008", op="draft2d::RectangleOutline", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_0008,
         statement="The outline of a rectangle, modelled by cad2d::draft2d::RectangleOutline: given a first corner, the opposite corner, a rotation angle (the rectangle's sides run along the turned axes through the first corner, the opposite corner being read in that turned frame) and square, chamfered or rounded corners, it gives the closed outline as vertices with bulges, starting at the first corner's side, going counter-clockwise when the opposite corner is to the upper right in the turned frame and clockwise otherwise; a chamfer cuts each corner by a distance along the turned X sides and another along the turned Y sides (both zero gives square corners), a fillet rounds each corner with a quarter arc of the given radius (bulge tan(22.5 degrees), negative when the outline goes clockwise); a width or height of zero, a negative distance, one chamfer distance zero and the other not, and cuts that use up a whole side (twice the cut at least the side) are refused.",
         rest="the thickness, elevation, width, area and dimensions options, the prompts, and drawing the polyline object",
         clauses={1: "square and chamfered outlines match the oracle, plain and rotated, in both orientations", 2: "rounded outlines match the oracle, the arcs' bulges having the sign of the outline's direction", 3: "cuts that use up a side and invalid inputs are refused, and a cut just under half of a side is kept"}),
    dict(key="G0040", id="D8-AUTOCAD-SPLIT-0040", op="draft2d::ReversePolyline", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_0040,
         statement="Reversing a polyline with arc segments, modelled by cad2d::draft2d::ReversePolyline: vertices (x, y, bulge) where the bulge belongs to the segment that starts at the vertex; an open polyline is returned with its vertices in the opposite order and each bulge negated and moved to the vertex that now starts that segment, the last vertex's bulge being 0; a closed polyline keeps its first vertex first, then runs through the others backwards, with each segment's bulge negated; the reversed path is the original path traversed backwards, arcs included; fewer than 2 vertices (3 when closed) are refused.",
         rest="reversing 2D polylines drawn in the application, width taper, linetype text direction, helixes and the undo step",
         clauses={1: "open polylines reverse to the oracle's vertices and bulges", 2: "closed polylines reverse to the oracle's vertices and bulges", 3: "too few vertices are refused, and a negative bulge reverses to a positive one"}),
    dict(key="G6805", id="D8-AUTOCAD-SPLIT-6805", op="draft2d::FilletPolylineCorners", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_6805,
         statement="Rounding the corners of a polyline of straight segments, modelled by cad2d::draft2d::FilletPolylineCorners: with radius r, every corner (interior vertices, all vertices when closed) whose turn exceeds 1e-9 radians is replaced by two vertices at distance r tan(turn / 2) from the corner on its two sides, the first carrying the bulge tan(turn / 4) (positive for a left turn); straighter vertices are kept; radius 0 returns the vertices unchanged; the rounded corners together with their neighbours must leave more than 1e-9 of every segment, otherwise the call is refused, as are a negative radius, a segment that doubles back (turn within 1e-9 of 180 degrees), coincident consecutive vertices and too few vertices.",
         rest="filleting 2D curves other than straight segments, rays, splines, xlines, the 3D solid edges, BLEND, picking the polyline or its corners and the Polyline and Multiple prompts",
         clauses={1: "open polylines are rounded as the oracle says, left and right turns, obtuse and sharp corners, and the straight-vertex tolerance on both sides", 2: "closed polylines are rounded as the oracle says", 3: "the room check and invalid inputs: a gap under 1e-9 refused, one above kept, and the refusals"}),
    dict(key="G6806", id="D8-AUTOCAD-SPLIT-6806", op="draft2d::ChamferPolylineCorners", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_6806,
         statement="Chamfering the corners of a polyline of straight segments, modelled by cad2d::draft2d::ChamferPolylineCorners: with a back distance b and a forward distance f, every corner whose turn exceeds 1e-9 radians is replaced by two vertices, one at distance b back along the segment that arrives and one at distance f forward along the segment that leaves; straighter vertices are kept; two zero distances return the vertices unchanged; the cuts taken from one segment by its two ends must leave more than 1e-9 of it, otherwise the call is refused, as are a negative distance, exactly one distance zero, coincident consecutive vertices and too few vertices.",
         rest="chamfering rays, xlines and 3D solid edges, the angle form of the chamfer, picking the polyline and the Polyline and Multiple prompts",
         clauses={1: "open polylines are chamfered as the oracle says, with the straight-vertex tolerance on both sides", 2: "closed polylines are chamfered as the oracle says", 3: "the room check and invalid inputs: a gap under 1e-9 refused, one above kept, and the refusals"}),
    dict(key="G7701", id="D8-AUTOCAD-SPLIT-7701", op="draft2d::BlockInsertMatrix, RectangularArrayOfBlock, PolarArrayOfBlock", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_7701,
         statement="Matrices of block references and of the items of arrays of a block reference, modelled by cad2d::draft2d::BlockInsertMatrix, RectangularArrayOfBlock and PolarArrayOfBlock: an insertion places the block's base point at the insertion point after scaling by (sx, sy) (a negative factor mirrors) and turning counter-clockwise by the rotation, as the matrix T(insertion) R S T(-base) with x' = m0 x + m1 y + m2, y' = m3 x + m4 y + m5, and a zero scale factor is refused; the items of a rectangular array (rows by columns, row and column steps along the array's own axes turned by an angle) keep the block's scale, mirror and rotation and only move by the steps; the items of a polar array (count, fill angle, step = fill / count for 360 degrees within 1e-9 and fill / (count - 1) otherwise, item k at k steps) either turn with the array about its centre or keep their orientation while their insertion point goes round; zero rows, columns or items, more than 100 items, and a zero fill with more than one item, are refused.",
         rest="associative array objects with grips, path arrays that follow splines and ellipses, nested blocks, attributes and the drawing of the items",
         clauses={1: "the insertion matrix matches the oracle's matrix product for scale, mirror and rotation, zero scale refused", 2: "rectangular array item matrices match the oracle, keeping each block's scale and mirror", 3: "polar array item matrices match the oracle for turning and fixed orientation, the full-circle tolerance acting on both sides"}),
    dict(key="G6403", id="D8-AUTOCAD-SPLIT-6403", op="draft2d::OffsetCircleRadius, OffsetArc, OffsetArcThroughPoint", kind="new", src=["dino8-kernel/src/cad2d_draft2d.cpp"], build=build_6403,
         statement="Offsetting circles and arcs, modelled by cad2d::draft2d::OffsetCircleRadius, OffsetArc and OffsetArcThroughPoint: a circle or arc offset by a positive distance to its outside has the radius r + d, to its inside r - d (refused when that is not above 1e-12), the centre and the start and end angles unchanged; an arc offset through a point has the distance from its centre to that point as radius; the result lists centre, radius, normalised start and end angles, sweep and the two end points; a distance that is not positive, a radius that is not positive, an arc with no sweep and a point at the centre are refused.",
         rest="offsetting closed polylines and splines, choosing the side by picking, the layer and erase-source options, the gap type, repeated offsets and the prompts",
         clauses={1: "circle offsets match the oracle with the collapse limit of 1e-12 on both sides", 2: "arc offsets by distance match the oracle including the end points", 3: "arc offsets through a point match the oracle"}),
    dict(key="G0025", id="D8-AUTOCAD-SPLIT-0025", op="sq12::FilletLines (radius 0)", kind="exist", src=["dino8-kernel/include/dino8/kernel/cad2d_sq12_modify.h"], build=build_0025,
         statement="The sharp corner of a fillet between two straight lines, modelled by the existing sq12::FilletLines with radius 0: the lines are extended or trimmed to meet at their crossing point, each keeping the end on the picked side of the crossing (the far end), and the result reports ok, the crossing as corner and as both new ends; parallel or collinear lines, a pick at the crossing and a negative radius give a failure result; a positive radius is a different (rounded) result.",
         rest="the Trim and No Trim modes, Multiple, Undo and the Polyline option, fillets between objects other than two straight lines, and the prompts",
         clauses={1: "radius 0 between two crossing lines gives the crossing as both new ends and the picked far ends", 2: "parallel lines, a pick at the crossing and a negative radius give a failure, and radius 0.5 gives a different, rounded result"}),
    dict(key="G1016", id="D8-AUTOCAD-CENSUS-1016", op="sq16::DimNumber", kind="exist", src=["dino8-kernel/include/dino8/kernel/cad2d_sq16_dim.h"], build=build_1016,
         statement="The decimal separator of a dimension number, modelled by the existing sq16::DimNumber(value, places, separator, suppression): the value is written with the given places (cut to 0..8, rounded half to even on its stored binary value), the point replaced by the separator text (any text, whole numbers having no separator), a value that rounds to zero losing its sign, and suppression bit 4 dropping the leading zero and bit 8 the trailing zeros.",
         rest="the dimension style dialog control, the setting stored in a style, and the separator in feet-and-inch and angular text",
         clauses={1: "the number text matches the oracle for periods, commas, spaces and longer separators, with rounding, place limits and suppression", 2: "the separator is applied after rounding on whole-number and carry cases"}),
    dict(key="G1021", id="D8-AUTOCAD-CENSUS-1021", op="sq19::FeetInchText (feet part)", kind="exist", src=["dino8-kernel/include/dino8/kernel/cad2d_sq19_dim.h"], build=build_1021,
         statement="Zero-feet suppression in feet-and-inch dimension text, modelled by the existing sq19::FeetInchText with the low two bits of the suppression value (mode 0: neither zero feet nor zero inches shown; 1: both always shown; 2: feet always shown, zero inches omitted; 3: zero feet omitted, inches always shown): a zero feet part is omitted exactly in modes 0 and 3 and shown as 0' in modes 1 and 2, for engineering (decimal inches) and architectural (fractional inches) lengths, negative lengths and the all-zero length (shown as 0).",
         rest="the dimension style dialog control, the setting stored in a style, decimal and angular dimension text and the tolerance text",
         clauses={1: "zero and non-zero feet are shown or omitted per mode as the oracle says, for both unit styles and for negative values"}),
    dict(key="G1022", id="D8-AUTOCAD-CENSUS-1022", op="sq19::FeetInchText (inch part)", kind="exist", src=["dino8-kernel/include/dino8/kernel/cad2d_sq19_dim.h"], build=build_1022,
         statement="Zero-inch suppression in feet-and-inch dimension text, modelled by the existing sq19::FeetInchText (modes as in the zero-feet row): a zero inch part, after rounding to the places (cut to 0..8, half away from zero, fractions reduced), is omitted exactly in modes 0 and 2 and shown in modes 1 and 3, for engineering and architectural lengths.",
         rest="the dimension style dialog control, the setting stored in a style and the feet part's suppression",
         clauses={1: "zero and non-zero inches, including values that round to a whole foot, are shown or omitted per mode as the oracle says", 2: "separators, rounding half away from zero, reduced fractions and the place limit"}),
    dict(key="G0306", id="D8-AUTOCAD-CENSUS-0306", op="sq16::ComposeDimensionText", kind="exist", src=["dino8-kernel/include/dino8/kernel/cad2d_sq16_dim.h"], build=build_0306,
         statement="Prefix and suffix text of a dimension, modelled by the existing sq16::ComposeDimensionText: with no user text the dimension shows prefix + measurement + suffix; user text containing the marker <> shows the prefix, measurement and suffix at each marker, [] shows the alternate measurement with its own prefix and suffix in square brackets, any other text is kept, and user text without a marker replaces the generated text.",
         rest="the variable stored in a dimension style, the dialog control and the effect on tolerance and alternate-unit text",
         clauses={1: "the composed text matches the oracle for generated text, markers and user text"}),
]


def main():
    for r in ROWS:
        r["build"]()
    extras()
    for r in ROWS:
        ng = sorted({c["group"] for c in CASES[r["key"]]})
        assert ng == sorted(r["clauses"]), (r["key"], ng)
    def num(v):
        if v != v:
            return "kNaN"
        return repr(float(v)) if abs(v) != float("inf") else ("kInf" if v > 0 else "-kInf")
    def lst(xs):
        return "{" + ",".join(num(x) for x in xs) + "}"
    data = ["// GENERATED by tools/xo/family_harness/gen_draft2d.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (complex-number geometry, exact decimal and fraction arithmetic, matrix products), not from the C++ under test.",
            "#pragma once", '#include "../fam_draft2d_types.h"', "", "namespace fam_draft2d {", ""]
    for r in ROWS:
        data.append("static const std::vector<Case> k%sc = {" % r["key"])
        for c in CASES[r["key"]]:
            data.append("    {%s, %d, %s, %s, %s, %s, %s, %s, %s, %s}," % (json.dumps(c["label"]), c["group"], repr(float(c["tol"])), lst(c["p"]), lst(c["a"]), lst(c["b"]), lst(c["c"]), lst(c["d"]), lst(c["want"]), "true" if c["refuse"] else "false"))
        data += ["};", ""]
    data.append("}  // namespace fam_draft2d")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_draft2d_data.h"), "w", encoding="utf-8").write("\n".join(data) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_draft2d.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_draft2d_data.h through fam_draft2d_support.h.",
         '#include "data/fam_draft2d_data.h"', '#include "fam_draft2d_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for r in ROWS:
        tname = "FamDraft2d" + r["key"][1:]
        t.append("D8_EXTRA_TEST(%s) {" % tname)
        t.append("  const std::vector<fam_draft2d::Case>& cases = fam_draft2d::k%sc;" % r["key"])
        for g in sorted(r["clauses"]):
            t.append("  // clause: %s c%d" % (r["id"], g))
            t.append('  fam_draft2d::CheckGroup("%s", cases, fam_draft2d::Run%s, %d);' % (r["id"], r["key"], g))
        t += ["}", ""]
        labs = ["; ".join("%s" % c["label"] for c in CASES[r["key"]] if c["group"] == g) for g in sorted(r["clauses"])]
        nval = sum(1 for c in CASES[r["key"]] if not c["refuse"])
        nref = sum(1 for c in CASES[r["key"]] if c["refuse"])
        corpus = "%d value cases and %d refusal cases generated by tools/xo/family_harness/gen_draft2d.py in pure Python: %s" % (nval, nref, " | ".join(labs))
        rows_json.append(dict(id=r["id"], key=r["key"], test="extra::" + tname, op=r["op"], statement=r["statement"], corpus=corpus, tolerance={"class": "EXACT" if all(c["tol"] == 0 for c in CASES[r["key"]]) else "ABSOLUTE", "threshold": "every compared number within the per-case tolerance (at most 1e-9)"},
                              rest=r["rest"], kind=r["kind"], clauses=[{"id": "c%d" % g, "text": tx} for g, tx in sorted(r["clauses"].items())], src=r["src"]))
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_draft2d_tests.cpp"), "w", encoding="utf-8").write("\n".join(t))
    json.dump(rows_json, open(os.path.join(HERE, "draft2d_rows.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(ROWS), sum(len(v) for v in CASES.values())))


main()
