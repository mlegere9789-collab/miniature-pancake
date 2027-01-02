#!/usr/bin/env python3
"""Independent oracle for the CENSUS2 batch (census rows of the cad-2d factory rewritten into measurable clauses).

Writes dino8-kernel/tests/extra/data/fam_census2_data.h.  Nothing here calls the repository: every expected value is computed from public
mathematics (circumcentre by solving the two perpendicular-bisector equations with exact rationals, tangent circles by exact offset-curve
intersections and by the incentre/excentre formulas, arc length from the closed form chord (1+b^2) atan(b) / b, a tangent direction by building
the arc forward from a centre, radius and sweep, grid lattices and displayed spacings by exact rational arithmetic).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_census2.py          # regenerate
    python3 tools/xo/family_harness/gen_census2.py --check  # fail when the committed file differs
"""
import math
import os
import random
import sys
from fractions import Fraction as F

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "fam_census2_data.h")
TOL = F(1, 10**9)  # the contact tolerance of the kernel clause (relative to max(1, radius^2) for squared lengths)


def num(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if isinstance(x, F):
        x = float(x)
    r = repr(float(x))
    if r == "inf":
        return "std::numeric_limits<double>::infinity()"
    if r == "-inf":
        return "-std::numeric_limits<double>::infinity()"
    if r == "nan":
        return "std::numeric_limits<double>::quiet_NaN()"
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def pt(p):
    return "{%s, %s}" % (num(p[0]), num(p[1]))


def esc(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def norm360(d):
    d = math.fmod(d, 360.0)
    return d + 360.0 if d < 0 else d


# --------------------------------------------------------------------------------------------------------------- arc through three points
ARC = []


def arc_case(label, a, m, b):
    ax, ay = F(a[0]), F(a[1])
    mx, my = F(m[0]), F(m[1])
    bx, by = F(b[0]), F(b[1])
    # perpendicular bisector equations (m-a).c = (|m|^2-|a|^2)/2 and (b-a).c = (|b|^2-|a|^2)/2, Cramer's rule
    a1, b1, c1 = mx - ax, my - ay, (mx * mx + my * my - ax * ax - ay * ay) / 2
    a2, b2, c2 = bx - ax, by - ay, (bx * bx + by * by - ax * ax - ay * ay) / 2
    det = a1 * b2 - a2 * b1
    area2 = (mx - ax) * (by - ay) - (my - ay) * (bx - ax)  # twice the signed area of the triangle a, m, b
    if det == 0:
        ARC.append((label, a, m, b, False, (0, 0), 0, 0, 0, 0, True, 0, 0))
        return
    cx, cy = (c1 * b2 - c2 * b1) / det, (a1 * c2 - a2 * c1) / det
    r2 = (ax - cx) ** 2 + (ay - cy) ** 2
    assert (mx - cx) ** 2 + (my - cy) ** 2 == r2 and (bx - cx) ** 2 + (by - cy) ** 2 == r2
    r = math.sqrt(float(r2))
    ang = lambda p: math.degrees(math.atan2(float(p[1] - cy), float(p[0] - cx)))
    sa, sm, sb = norm360(ang((ax, ay))), norm360(ang((mx, my))), norm360(ang((bx, by)))
    ccw = area2 > 0
    if ccw:
        sweep = norm360(sb - sa)
        assert norm360(sm - sa) < sweep
    else:
        sweep = norm360(sa - sb)
        assert norm360(sa - sm) < sweep
    length = r * math.radians(sweep)
    # bulge from the chord and the sagitta: bulge = 2 s / c, s measured from the chord midpoint to the arc along the bisector (major arcs have s > r)
    chord = math.hypot(float(bx - ax), float(by - ay))
    sag = r * (1 - math.cos(math.radians(sweep) / 2))
    bulge = 2 * sag / chord * (1 if ccw else -1)
    ARC.append((label, a, m, b, True, (float(cx), float(cy)), r, sa, sb, sweep, ccw, length, bulge))


arc_case("unit circle, counter-clockwise half turn", (1, 0), (0, 1), (-1, 0))
arc_case("unit circle, clockwise half turn", (1, 0), (0, -1), (-1, 0))
arc_case("unit circle, counter-clockwise quarter turn", (1, 0), (F(7, 25), F(24, 25)), (0, 1))
arc_case("unit circle, clockwise major arc", (1, 0), (0, 1), (0, -1))
arc_case("circle about (3,4), major arc counter-clockwise", (8, 4), (3, 9), (-2, 4))
arc_case("circle about (3,4), arc counter-clockwise to the bottom", (8, 4), (3, 9), (3, -1))
arc_case("start on the negative x side crossing zero degrees", (-5, -3), (-5, 5), (-1, 5))
arc_case("circle of radius 5 about the origin, three lattice points", (5, 0), (3, 4), (-4, 3))
arc_case("collinear points", (0, 0), (1, 1), (2, 2))
arc_case("collinear points along an axis", (0, 0), (5, 0), (9, 0))
arc_case("repeated first and middle point", (1, 2), (1, 2), (4, 6))
arc_case("repeated middle and last point", (1, 2), (4, 6), (4, 6))
arc_case("repeated first and last point", (1, 2), (4, 6), (1, 2))
arc_case("smallest lattice turn, large radius", (0, 0), (1, 0), (2, 1))
arc_case("shifted circle, counter-clockwise", (10, 10), (13, 14), (F(10), F(19)))
C05 = (math.cos(math.radians(0.5)), math.sin(math.radians(0.5)))
arc_case("start just above zero degrees (half a degree), counter-clockwise quarter", C05, (-0.6, 0.8), (0, -1))
arc_case("start just below zero degrees (minus half a degree), counter-clockwise", (C05[0], -C05[1]), (0.0, 1.0), (-1, 0))
arc_case("end exactly at zero degrees, clockwise from above", (0, 1), (F(3, 5), F(4, 5)), (1, 0))
arc_case("start and end at zero and 90 degrees, counter-clockwise", (1, 0), (F(3, 5), F(4, 5)), (0, 1))
arc_case("end exactly at zero degrees, counter-clockwise from below", (0, -1), (F(3, 5), -F(4, 5)), (1, 0))
rnd = random.Random(20261224)
cnt = 0
while cnt < 30:
    pts = [(rnd.randint(-9, 9), rnd.randint(-9, 9)) for _ in range(3)]
    if len(set(pts)) < 3:
        continue
    arc_case("random lattice points %d" % cnt, pts[0], pts[1], pts[2])
    cnt += 1

INF = float("inf")
NAN = float("nan")
for lab, a, m, b in (("an infinite coordinate", (0, 0), (INF, 1), (2, 3)), ("a not-a-number coordinate", (0, NAN), (1, 1), (2, 3))):
    ARC.append((lab, a, m, b, False, (0, 0), 0, 0, 0, 0, True, 0, 0))

# --------------------------------------------------------------------------------------------------------------- circles tangent to two objects
TTR = []
PYTH = [(1, 0), (0, 1), (3, 4), (4, 3), (-3, 4), (4, -3), (5, 12), (12, 5), (-12, 5), (8, 15), (-5, 12), (7, 24), (24, 7), (-8, 15), (1, 1)]  # (1,1) has an irrational length: only used for refusals


def line_obj(a, d):
    return ("L", a, (a[0] + d[0], a[1] + d[1]))


def circ_obj(c, rr):
    return ("C", c, rr)


def loci(o, r):
    """Exact loci of centres: ('L', A, B, C, len) meaning A x + B y = C with |(A,B)| = len, or ('C', cx, cy, rho)."""
    if o[0] == "L":
        a, b = o[1], o[2]
        dx, dy = F(b[0]) - F(a[0]), F(b[1]) - F(a[1])
        ln = math.isqrt(int(dx * dx + dy * dy))
        assert ln * ln == dx * dx + dy * dy
        A, B = -dy, dx
        C0 = A * F(a[0]) + B * F(a[1])
        return [("L", A, B, C0 + r * ln, ln), ("L", A, B, C0 - r * ln, ln)]
    c, R = o[1], F(o[2])
    out = [("C", F(c[0]), F(c[1]), R + r)]
    if abs(R - r) >= TOL:  # a circle whose radius equals the given radius within 1e-9: the coincident circle is not a solution
        out.append(("C", F(c[0]), F(c[1]), abs(R - r)))
    return out


def sqrt_f(q):
    return math.sqrt(float(q))


def classify(h2, scale):
    tol = TOL * max(F(1), scale)
    if h2 < -tol:
        return 0
    if h2 <= tol:
        return 1
    return 2


def meet(p, q):
    out = []
    if p[0] == "L" and q[0] == "L":
        det = p[1] * q[2] - p[2] * q[1]
        if det * det < TOL * TOL * (p[4] * q[4]) ** 2:  # the sine of the angle between the lines is below 1e-9: parallel
            return out
        out.append((float((p[3] * q[2] - p[2] * q[3]) / det), float((p[1] * q[3] - p[3] * q[1]) / det)))
    elif p[0] == "L" or q[0] == "L":
        l, c = (p, q) if p[0] == "L" else (q, p)
        ln = l[4]
        s = (l[1] * c[1] + l[2] * c[2] - l[3]) / ln
        h2 = c[3] ** 2 - s * s
        k = classify(h2, c[3] ** 2)
        if k == 0:
            return out
        foot = (c[1] - s * l[1] / ln, c[2] - s * l[2] / ln)
        if k == 1:
            out.append((float(foot[0]), float(foot[1])))
        else:
            h = sqrt_f(h2)
            tx, ty = float(-l[2] / ln), float(l[1] / ln)
            out.append((float(foot[0]) + h * tx, float(foot[1]) + h * ty))
            out.append((float(foot[0]) - h * tx, float(foot[1]) - h * ty))
    else:
        dx, dy = q[1] - p[1], q[2] - p[2]
        d2 = dx * dx + dy * dy
        if d2 < TOL * TOL:  # centres closer than 1e-9: concentric
            return out
        # a^2 = (r1^2 - r2^2 + d^2)^2 / (4 d^2), exact
        num_a = p[3] ** 2 - q[3] ** 2 + d2
        a2 = num_a * num_a / (4 * d2)
        h2 = p[3] ** 2 - a2
        k = classify(h2, p[3] ** 2)
        if k == 0:
            return out
        d = sqrt_f(d2)
        a = float(num_a) / (2 * d)
        bx, by = float(p[1]) + a * float(dx) / d, float(p[2]) + a * float(dy) / d
        if k == 1:
            out.append((bx, by))
        else:
            h = sqrt_f(h2)
            out.append((bx - h * float(dy) / d, by + h * float(dx) / d))
            out.append((bx + h * float(dy) / d, by - h * float(dx) / d))
    return out


def uniq(points):
    out = []
    for p in points:
        if not any(math.hypot(p[0] - q[0], p[1] - q[1]) <= 1e-9 for q in out):
            out.append(p)
    return out


def tangent_ok(o, c, r):
    """Independent property check of a result: the circle (c, r) touches the object."""
    if o[0] == "L":
        a, b = o[1], o[2]
        dx, dy = float(b[0] - a[0]), float(b[1] - a[1])
        dist = abs(dx * (c[1] - float(a[1])) - dy * (c[0] - float(a[0]))) / math.hypot(dx, dy)
        return abs(dist - r) < 2e-8
    d = math.hypot(c[0] - float(o[1][0]), c[1] - float(o[1][1]))
    R = float(o[2])
    return abs(d - (R + r)) < 2e-8 or abs(d - abs(R - r)) < 2e-8


def ttr_case(label, o1, o2, r):
    r = F(r)
    if r <= 0:
        want = []
    else:
        want = []
        for p in loci(o1, r):
            for q in loci(o2, r):
                want.extend(meet(p, q))
        want = uniq(want)
        for c in want:
            assert tangent_ok(o1, c, float(r)) and tangent_ok(o2, c, float(r)), (label, c)
    TTR.append((label, o1, o2, float(r), want))


X_AXIS = line_obj((0, 0), (1, 0))
Y_AXIS = line_obj((0, 0), (0, 1))
ttr_case("two perpendicular axes, radius 1: four circles", X_AXIS, Y_AXIS, 1)
ttr_case("two perpendicular axes, radius 5/2", X_AXIS, Y_AXIS, F(5, 2))
ttr_case("two oblique lines 3-4-5 and axis", line_obj((0, 0), (4, 3)), X_AXIS, 2)
ttr_case("two lines crossing off the origin", line_obj((2, 1), (5, 12)), line_obj((-3, 4), (12, 5)), F(3, 2))
ttr_case("parallel lines 4 apart, radius 2 (no isolated centre)", line_obj((0, 0), (1, 0)), line_obj((0, 4), (1, 0)), 2)
ttr_case("parallel lines 4 apart, radius 1 (no circle fits as a pair)", line_obj((0, 0), (1, 0)), line_obj((0, 4), (1, 0)), 1)
ttr_case("parallel lines 4 apart, radius 3", line_obj((0, 0), (1, 0)), line_obj((0, 4), (1, 0)), 3)
ttr_case("parallel oblique lines", line_obj((0, 0), (3, 4)), line_obj((5, 0), (3, 4)), 1)
ttr_case("the same line twice", X_AXIS, line_obj((5, 0), (-2, 0)), 1)
ttr_case("line and circle, two offset lines cut both loci", circ_obj((0, 0), 3), line_obj((0, 0), (1, 0)), 1)
ttr_case("line and circle, one contact point", circ_obj((0, 0), 3), line_obj((0, 5), (1, 0)), 1)
ttr_case("line and circle, line passes through the centre", circ_obj((2, 3), 5), line_obj((2, 3), (0, 1)), 2)
ttr_case("line and circle, line far away", circ_obj((0, 0), 1), line_obj((0, 9), (1, 0)), 1)
ttr_case("line and circle, oblique line", circ_obj((1, 2), 4), line_obj((-3, 0), (4, 3)), F(3, 2))
for eps, lab in ((F(1, 10**10), "inside"), (F(-1, 10**10), "inside below"), (F(1, 10**8), "outside above"), (F(-1, 10**8), "outside below"), (F(-1, 10**9), "inside, scaled by the radius"),
                 (F(-3, 10**9), "outside, scaled by the radius")):
    e = F(float(eps))
    ttr_case("near contact, line offset %s the tolerance (offset %g)" % (lab, float(eps)),
             circ_obj((0, 0), 3), ("L", (0, F(5) + e), (1, F(5) + e)), 1)
for e in (1e-10, 5e-10, 1e-9, 3e-9, 1e-8):
    ttr_case("two circles nearly in external contact, centres %g short of 7 (radius 1)" % e, circ_obj((0, 0), 3), circ_obj((7.0 - e, 0), 2), 1)
ttr_case("two circles, radius 1, apart", circ_obj((0, 0), 3), circ_obj((10, 0), 2), 1)
ttr_case("two circles, overlapping", circ_obj((0, 0), 3), circ_obj((4, 0), 3), 2)
ttr_case("two circles, external contact", circ_obj((0, 0), 3), circ_obj((5, 0), 2), 1)
ttr_case("two circles, centres on a slant", circ_obj((1, 1), 2), circ_obj((4, 5), 3), F(5, 2))
ttr_case("two circles, one inside the other", circ_obj((0, 0), 10), circ_obj((1, 0), 2), 3)
ttr_case("two circles, radius equal to one of them", circ_obj((0, 0), 2), circ_obj((6, 0), 3), 2)
ttr_case("two circles, concentric", circ_obj((1, 1), 2), circ_obj((1, 1), 5), 1)
ttr_case("the same circle twice", circ_obj((1, 1), 2), circ_obj((1, 1), 2), 1)
for e in (1e-10, 5e-10, 2e-9, 1e-8):  # equal circles whose centres are closer than 1e-9 are concentric; beyond it they are not
    ttr_case("two equal circles, centres %g apart (radius 1)" % e, circ_obj((0, 0), 3), circ_obj((e, 0), 3), 1)
for dl in (0.0, 1e-10, 5e-10, 2e-9, 1e-8):  # a circle of radius 1 + dl and a line at distance 1 from its centre, radius 1: the coincident circle counts only beyond 1e-9
    ttr_case("circle of radius 1 + %g and a line at 1 from its centre, radius 1" % dl, circ_obj((0, 0), 1.0 + dl), line_obj((0, 1), (1, 0)), 1)
ttr_case("radius zero", X_AXIS, Y_AXIS, 0)


def ttr_lines_dec(label, o1, o2, r):
    """Two lines whose lengths are not whole numbers: exact offset lines in 80-digit decimals; parallel (sine of the angle below 1e-9) gives none."""
    from decimal import Decimal as D, getcontext
    getcontext().prec = 80
    def unit(o):
        dx, dy = D(o[2][0] - o[1][0]), D(o[2][1] - o[1][1])
        ln = (dx * dx + dy * dy).sqrt()
        A, B = -dy / ln, dx / ln
        return A, B, A * D(o[1][0]) + B * D(o[1][1])
    A1, B1, c1 = unit(o1)
    A2, B2, c2 = unit(o2)
    det = A1 * B2 - A2 * B1
    want = []
    if abs(det) >= D(1) / D(10**9):
        for s1 in (1, -1):
            for s2 in (1, -1):
                C1, C2 = c1 + s1 * D(r), c2 + s2 * D(r)
                want.append((float((C1 * B2 - C2 * B1) / det), float((A1 * C2 - A2 * C1) / det)))
    TTR.append((label, o1, o2, float(r), want))
    return abs(det)


# parallel lines with float noise in their unit normals, and the sine of the angle on both sides of the 1e-9 tolerance
ttr_lines_dec("parallel lines whose unit normals differ by float noise (direction 1,3)", line_obj((0, 0), (1, 3)), line_obj((0, 4), (7, 21)), 1)
ttr_lines_dec("parallel lines whose unit normals differ by float noise (direction 3,4 and 6,8)", line_obj((0, 0), (3, 4)), line_obj((1, 9), (6, 8)), F(3, 2))
for dd in (10**10, 2 * 10**9, 11 * 10**8, 10**9 * 10 // 9 + 1, 9 * 10**8, 5 * 10**8, 10**8):
    sine = ttr_lines_dec("axis and a line at sine %.3g to it (direction %d,1)" % (1 / math.sqrt(dd * dd + 1), dd), X_AXIS, line_obj((0, 4), (dd, 1)), 1)
    assert abs(float(sine) - 1e-9) > 5e-11, sine  # no case sits on the tolerance itself: both sides are at least 5 percent away
ttr_case("radius negative", X_AXIS, Y_AXIS, -1)
TTR.append(("radius infinite", X_AXIS, Y_AXIS, INF, []))
TTR.append(("radius not a number", X_AXIS, Y_AXIS, NAN, []))
TTR.append(("a line without length", line_obj((1, 1), (0, 0)), Y_AXIS, 1.0, []))
TTR.append(("a circle without radius", circ_obj((0, 0), 0), Y_AXIS, 1.0, []))
TTR.append(("a circle of negative radius", circ_obj((0, 0), -2), circ_obj((6, 0), 3), 1.0, []))
TTR.append(("second line without length", X_AXIS, line_obj((2, 2), (0, 0)), 1.0, []))
rnd = random.Random(7771)
n = 0
while n < 30:
    kind = rnd.choice(["LL", "LC", "CC", "LL", "LC"])
    mk_line = lambda: line_obj((rnd.randint(-6, 6), rnd.randint(-6, 6)), rnd.choice(PYTH[:-1]))
    mk_circ = lambda: circ_obj((rnd.randint(-6, 6), rnd.randint(-6, 6)), rnd.randint(1, 6))
    o1 = mk_line() if kind[0] == "L" else mk_circ()
    o2 = mk_line() if kind[1] == "L" else mk_circ()
    r = rnd.choice([F(1), F(2), F(3), F(1, 2), F(3, 2), F(5, 2)])
    if o1[0] == "L" and o2[0] == "L":
        d1 = (o1[2][0] - o1[1][0], o1[2][1] - o1[1][1])
        d2 = (o2[2][0] - o2[1][0], o2[2][1] - o2[1][1])
        if d1[0] * d2[1] - d1[1] * d2[0] == 0:
            continue
    if o1[0] == "C" and o2[0] == "C" and o1[1] == o2[1]:
        continue
    ttr_case("random %s %d" % (kind, n), o1, o2, r)
    n += 1

# --------------------------------------------------------------------------------------------------------------- circles tangent to three lines
TTT = []


def ttt_case(label, lines, want):
    TTT.append((label, lines, want, 1.0, 1e-8))


def tri_case(label, A, B, C):
    la = math.hypot(B[0] - C[0], B[1] - C[1])
    lb = math.hypot(A[0] - C[0], A[1] - C[1])
    lc = math.hypot(A[0] - B[0], A[1] - B[1])
    area = abs((B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])) / 2
    assert area > 0
    out = []
    for sa, sb, sc in ((1, 1, 1), (-1, 1, 1), (1, -1, 1), (1, 1, -1)):
        s = sa * la + sb * lb + sc * lc
        cx = (sa * la * A[0] + sb * lb * B[0] + sc * lc * C[0]) / s
        cy = (sa * la * A[1] + sb * lb * B[1] + sc * lc * C[1]) / s
        out.append((cx, cy, 2 * area / s))
    # the lines are the three sides, each given by two of the vertices (in a different order than the triangle)
    ttt_case(label, [(B, C), (A, C), (A, B)], out)


tri_case("right triangle 3-4-5", (0, 0), (4, 0), (0, 3))
tri_case("triangle with sides 13 14 15", (0, 0), (14, 0), (5, 12))
tri_case("slanted triangle", (-2, 1), (5, 3), (1, 9))
tri_case("thin triangle", (0, 0), (20, 1), (21, 2))
tri_case("triangle far from the origin", (100, -50), (130, -50), (100, -10))
tri_case("equilateral-like lattice triangle", (0, 0), (6, 0), (3, 5))
rnd = random.Random(31337)
n = 0
while n < 12:
    P = [(rnd.randint(-9, 9), rnd.randint(-9, 9)) for _ in range(3)]
    cr = (P[1][0] - P[0][0]) * (P[2][1] - P[0][1]) - (P[1][1] - P[0][1]) * (P[2][0] - P[0][0])
    if cr == 0:
        continue
    tri_case("random triangle %d" % n, P[0], P[1], P[2])
    n += 1
# two parallel lines and a crossing line: radius half the distance, centres on the midline at that distance from the crossing line
for lab, (p1, d1), (p2, d2), (p3, d3) in (
        ("parallel y=0, y=4 and a 3-4-5 transversal", ((0, 0), (1, 0)), ((0, 4), (1, 0)), ((0, 0), (3, 4))),
        ("parallel x=1, x=7 and a vertical-ish 5-12-13 transversal", ((1, 0), (0, 1)), ((7, 0), (0, 1)), ((2, 3), (5, 12))),
        ("parallel oblique pair and a perpendicular line", ((0, 0), (3, 4)), ((10, 0), (3, 4)), ((0, 20), (4, -3)))):
    ln = [(p1, (p1[0] + d1[0], p1[1] + d1[1])), (p2, (p2[0] + d2[0], p2[1] + d2[1])), (p3, (p3[0] + d3[0], p3[1] + d3[1]))]
    # normals (A,B) = (-dy, dx), |(A,B)| = L
    L1 = math.isqrt(d1[0] ** 2 + d1[1] ** 2)
    L3 = math.isqrt(d3[0] ** 2 + d3[1] ** 2)
    c1 = -d1[1] * p1[0] + d1[0] * p1[1]
    c2 = -d1[1] * p2[0] + d1[0] * p2[1]
    dist = abs(F(c2 - c1, L1))  # distance between the parallels (second line given by the same normal)
    r = dist / 2
    cm = F(c1 + c2, 2)  # the midline A x + B y = cm with A,B of the first direction
    c3 = -d3[1] * p3[0] + d3[0] * p3[1]
    sols = []
    for sgn in (1, -1):
        # solve  A1 x + B1 y = cm  and  A3 x + B3 y = c3 + sgn * r * L3
        A1, B1, A3, B3 = -d1[1], d1[0], -d3[1], d3[0]
        rhs3 = c3 + sgn * r * L3
        det = A1 * B3 - A3 * B1
        assert det != 0
        x = (cm * B3 - B1 * rhs3) / det
        y = (A1 * rhs3 - A3 * cm) / det
        sols.append((float(x), float(y), float(r)))
    ttt_case(lab, ln, sols)


def ttt_dec(label, A, B, C, floor, tol):
    """Triangle with exact (rational) vertices, sides in 80-digit decimals: the four circles from the incentre and excentre formulas, then the rule of the clause: a circle is not returned
    when the determinant of its system (twice the area of the triangle of its three unit normals, each pointing from its line to the circle) or its radius is below 1e-9."""
    from decimal import Decimal as D, getcontext
    getcontext().prec = 80
    dec = lambda q: D(q.numerator) / D(q.denominator)
    for v in (A, B, C):
        assert all(F(float(F(c))) == F(c) for c in v)  # the vertices are doubles: the kernel gets exactly what the oracle uses
    P = [(dec(F(v[0])), dec(F(v[1]))) for v in (A, B, C)]
    length = lambda u, v: ((u[0] - v[0]) ** 2 + (u[1] - v[1]) ** 2).sqrt()
    la, lb, lc = length(P[1], P[2]), length(P[0], P[2]), length(P[0], P[1])
    area = abs((P[1][0] - P[0][0]) * (P[2][1] - P[0][1]) - (P[1][1] - P[0][1]) * (P[2][0] - P[0][0])) / 2
    assert area > 0
    lines = [(P[1], P[2]), (P[0], P[2]), (P[0], P[1])]  # as given to the kernel
    norms = []
    for a, b in lines:
        dx, dy = b[0] - a[0], b[1] - a[1]
        ln = (dx * dx + dy * dy).sqrt()
        n = (-dy / ln, dx / ln)
        norms.append((n, n[0] * a[0] + n[1] * a[1]))
    want = []
    info = []
    for sa, sb, sc in ((1, 1, 1), (-1, 1, 1), (1, -1, 1), (1, 1, -1)):
        sm = sa * la + sb * lb + sc * lc
        cx = (sa * la * P[0][0] + sb * lb * P[1][0] + sc * lc * P[2][0]) / sm
        cy = (sa * la * P[0][1] + sb * lb * P[1][1] + sc * lc * P[2][1]) / sm
        rho = 2 * area / sm
        side = [1 if n[0] * cx + n[1] * cy - d > 0 else -1 for n, d in norms]
        for (n, d), sg in zip(norms, side):
            assert abs(abs(n[0] * cx + n[1] * cy - d) - rho) < D("1e-40") * max(D(1), rho)  # every line is at the radius from the centre
        inward = [(sg * n[0], sg * n[1]) for (n, d), sg in zip(norms, side)]
        det = abs((inward[1][0] - inward[0][0]) * (inward[2][1] - inward[0][1]) - (inward[1][1] - inward[0][1]) * (inward[2][0] - inward[0][0]))
        info.append((float(det), float(rho)))
        for v in (float(det), float(rho)):
            assert abs(v - 1e-9) > 5e-11, (label, v)  # no value sits on the tolerance: every value is at least 5 percent away
        if det >= D("1e-9") and rho >= D("1e-9"):
            want.append((float(cx), float(cy), float(rho)))
    TTT.append((label, [(B, C), (A, C), (A, B)], want, floor, tol))
    return info


# a right isosceles triangle with legs e: inradius 0.293 e, exradii 0.707 e (twice) and 1.707 e; circles of radius below 1e-9 are not returned
for e in (1e-10, 1e-9, 1.7e-9, 3e-9, 1e-8):
    ee = F(e)
    info = ttt_dec("tiny right triangle with legs %g" % e, (F(0), F(0)), (ee, F(0)), (F(0), ee), 1e-30, 1e-8)
# thin triangles: the far vertex is the crossing of two lines at a sine of about 1/N; circles whose three unit normals nearly coincide are not returned
for N in (10**10, 2 * 10**9, 10**9 * 10 // 9, 5 * 10**8, 10**8):
    top = F(1.0 + 1.0 / N)
    ttt_dec("thin triangle, far vertex %d away" % N, (F(-N), F(0)), (F(1), top), (F(1), F(0)), 1.0, 1e-8)
ttt_case("three parallel lines", [((0, 0), (1, 0)), ((0, 2), (1, 0)), ((0, 7), (1, 0))], [])
ttt_case("three parallel oblique lines", [((0, 0), (3, 4)), ((1, 0), (3, 4)), ((5, 5), (3, 4))], [])
ttt_case("three lines through one point", [((0, 0), (1, 0)), ((0, 0), (0, 1)), ((0, 0), (1, 1))], [])
ttt_case("a line without length", [((0, 0), (1, 0)), ((0, 0), (0, 0)), ((0, 5), (3, 0))], [])
ttt_case("the same line twice and a crossing line", [((0, 0), (1, 0)), ((3, 0), (5, 0)), ((0, 5), (3, 0))], [])

# --------------------------------------------------------------------------------------------------------------- polylines with widths
VT = lambda x, y, b=0.0, w0=0.0, w1=0.0: (x, y, b, w0, w1)


def fmt_vtx(v):
    return "{%s, %s, %s, %s, %s}" % tuple(num(c) for c in v)


def fmt_pl(vs):
    return "{" + ", ".join(fmt_vtx(v) for v in vs) + "}"


def seg_len(vs, closed, i):
    a, b = vs[i], vs[(i + 1) % len(vs)]
    c = math.hypot(b[0] - a[0], b[1] - a[1])
    bu = abs(a[2])
    if bu == 0:
        return c
    return c * (1 + bu * bu) * math.atan(bu) / bu


def nseg(vs, closed):
    return 0 if len(vs) < 2 else (len(vs) if closed else len(vs) - 1)


TAPER = []


def taper_case(label, vs, closed, w0, w1):
    segs = nseg(vs, closed)
    total = sum(seg_len(vs, closed, i) for i in range(segs)) if segs else 0
    ok = segs > 0 and total > 0 and math.isfinite(w0) and math.isfinite(w1) and w0 >= 0 and w1 >= 0
    want = []
    if ok:
        run = 0.0
        out = list(vs)
        for i in range(segs):
            s0 = w0 + (w1 - w0) * run / total
            run += seg_len(vs, closed, i)
            s1 = w0 + (w1 - w0) * run / total
            out[i] = (vs[i][0], vs[i][1], vs[i][2], s0, s1)
        want = out
    TAPER.append((label, vs, closed, w0, w1, ok, want))


taper_case("straight 3-4-5 pieces, wide to narrow", [VT(0, 0), VT(3, 4), VT(3, 4 + 5), VT(3 + 12, 4 + 5 + 5 * 0)], False, 6.0, 1.0)
taper_case("straight pieces, narrow to wide, other widths dropped", [VT(0, 0, 0, 9, 9), VT(10, 0, 0, 9, 9), VT(10, 10, 0, 9, 9)], False, 0.0, 2.0)
taper_case("one semicircle", [VT(0, 0, 1.0), VT(2, 0)], False, 1.0, 3.0)
taper_case("a semicircle then a line", [VT(0, 0, 1.0), VT(2, 0), VT(2, 5)], False, 0.0, 4.0)
taper_case("a clockwise quarter arc then a line", [VT(0, 0, -math.tan(math.pi / 8)), VT(3, 3), VT(3, 8)], False, 2.0, 0.5)
taper_case("a three-quarter arc", [VT(1, 0, math.tan(3 * math.pi / 8)), VT(0, 1)], False, 0.5, 2.5)
taper_case("closed square, start to end back at the first vertex", [VT(0, 0), VT(4, 0), VT(4, 4), VT(0, 4)], True, 0.0, 8.0)
taper_case("closed with an arc side", [VT(0, 0), VT(4, 0, 1.0), VT(4, 4), VT(0, 4)], True, 1.0, 5.0)
taper_case("equal widths", [VT(0, 0), VT(3, 4), VT(6, 0)], False, 2.0, 2.0)
taper_case("zero widths", [VT(0, 0), VT(3, 4), VT(6, 0)], False, 0.0, 0.0)
taper_case("negative start width refused", [VT(0, 0), VT(3, 4)], False, -1.0, 2.0)
taper_case("negative end width refused", [VT(0, 0), VT(3, 4)], False, 1.0, -0.5)
taper_case("one vertex refused", [VT(0, 0)], False, 1.0, 2.0)
taper_case("no length refused", [VT(1, 1), VT(1, 1)], False, 1.0, 2.0)
taper_case("a small polyline (length 0.5)", [VT(0, 0), VT(F(1, 4), 0), VT(F(1, 4), F(1, 4))], False, 1.0, 3.0)
taper_case("empty polyline refused", [], False, 1.0, 2.0)
taper_case("one vertex, closed, refused", [VT(1, 1)], True, 1.0, 2.0)
taper_case("start width not finite refused", [VT(0, 0), VT(3, 4)], False, INF, 2.0)
taper_case("end width not a number refused", [VT(0, 0), VT(3, 4)], False, 1.0, NAN)
taper_case("two vertices closed (there and back)", [VT(0, 0), VT(5, 0)], True, 0.0, 10.0)

BREAK = []


def break_case(label, vs, closed, i, j):
    n = len(vs)
    ok = n >= 2 and i < j < n
    parts = []
    if ok:
        def end(p):
            p = list(p)
            p[-1] = (p[-1][0], p[-1][1], 0.0, 0.0, 0.0)
            return p
        if closed:
            parts.append(end(vs[j:] + vs[:i + 1]))
        else:
            if i >= 1:
                parts.append(end(vs[:i + 1]))
            if j + 1 < n:
                parts.append(list(vs[j:]))
    BREAK.append((label, vs, closed, i, j, ok, parts))


V5 = [VT(0, 0, 0.1, 1, 2), VT(1, 1, 0.2, 3, 4), VT(2, 0, 0.3, 5, 6), VT(3, 1, 0.4, 7, 8), VT(4, 0, 0.5, 9, 10)]
for (i, j) in ((1, 3), (1, 2), (0, 2), (2, 4), (0, 4), (0, 1), (3, 4), (2, 3), (3, 3), (3, 1), (1, 5), (4, 9)):
    break_case("open five vertices, break %d to %d" % (i, j), V5, False, i, j)
V4C = [VT(0, 0, 0.1, 1, 2), VT(4, 0, 0.2, 3, 4), VT(4, 4, 0.3, 5, 6), VT(0, 4, 0.4, 7, 8)]
for (i, j) in ((0, 1), (1, 3), (0, 3), (1, 2), (2, 3), (2, 1)):
    break_case("closed four vertices, break %d to %d" % (i, j), V4C, True, i, j)
break_case("one vertex", [VT(0, 0)], False, 0, 0)
break_case("one vertex, closed", [VT(0, 0)], True, 0, 0)
break_case("empty polyline", [], False, 0, 1)
break_case("two vertices open, whole thing", [VT(0, 0, 0.5, 1, 2), VT(1, 0, 0.7, 3, 4)], False, 0, 1)

MOVE = []


def move_case(label, vs, closed, i, to):
    ok = 0 <= i < len(vs) and math.isfinite(to[0]) and math.isfinite(to[1])
    want = list(vs)
    if ok:
        want[i] = (to[0], to[1]) + tuple(vs[i][2:])
    lens = [seg_len(want, closed, k) for k in range(nseg(want, closed))] if ok else []
    MOVE.append((label, vs, closed, i, to, ok, want, lens))


MV = [VT(0, 0, 0.0, 1, 1), VT(3, 4, 1.0, 2, 3), VT(3, 10, -0.5, 4, 5), VT(9, 10, 0.25, 6, 7)]
move_case("move a middle vertex of an open polyline", MV, False, 1, (6, 8))
move_case("move the first vertex", MV, False, 0, (-3, -4))
move_case("move the last vertex", MV, False, 3, (9, 18))
move_case("move a vertex of a closed polyline (the closing segment follows)", MV, True, 3, (0, 10))
move_case("move onto the same place", MV, False, 2, (3, 10))
move_case("vertex beyond the end refused", MV, False, 4, (1, 1))
move_case("empty polyline refused", [], False, 0, (1, 1))
move_case("x not finite refused", MV, False, 1, (INF, 1))
move_case("y not finite refused", MV, False, 1, (1, NAN))
move_case("both coordinates not finite refused", MV, False, 1, (-INF, NAN))
move_case("move an arc end so its chord doubles", [VT(0, 0, 1.0), VT(2, 0)], False, 1, (4, 0))
move_case("move the start of an arc, chord 3-4-5", [VT(0, 0, 1.0), VT(2, 0)], False, 0, (-1, 4))

STRAIGHT = []


def straighten_case(label, vs, closed, i, j):
    n = len(vs)
    ok = i < j < n
    want = []
    if ok:
        end_w = vs[j - 1][4]
        want = vs[:i + 1] + vs[j:]
        want[i] = (vs[i][0], vs[i][1], 0.0, vs[i][3], end_w)
    STRAIGHT.append((label, vs, closed, i, j, ok, want))


for (i, j) in ((1, 3), (0, 2), (0, 4), (1, 2), (2, 4), (3, 3), (3, 1), (2, 5)):
    straighten_case("open five vertices, straighten %d to %d" % (i, j), V5, False, i, j)
straighten_case("empty polyline", [], False, 0, 1)
straighten_case("closed four vertices, straighten 0 to 2", V4C, True, 0, 2)
straighten_case("closed four vertices, straighten 1 to 3", V4C, True, 1, 3)

TANGENT = []


def tangent_case(label, vs, closed, i, tdeg, ok, bulge, tol=1e-9):
    TANGENT.append((label, vs, closed, i, tdeg, ok, bulge, tol))


rnd = random.Random(424242)
for n in range(24):
    cx, cy = rnd.randint(-5, 5), rnd.randint(-5, 5)
    rr = rnd.choice([1.0, 2.0, 2.5, 7.0])
    s = rnd.choice([0.0, 30.0, 77.0, 135.0, 200.0, 250.0, 315.0, 359.0, -45.0])
    phi = rnd.choice([20.0, 60.0, 90.0, 120.0, 179.0, 200.0, 270.0, 340.0]) * rnd.choice([1, -1])
    p0 = (cx + rr * math.cos(math.radians(s)), cy + rr * math.sin(math.radians(s)))
    p1 = (cx + rr * math.cos(math.radians(s + phi)), cy + rr * math.sin(math.radians(s + phi)))
    tang = s + (90.0 if phi > 0 else -90.0)
    tang += rnd.choice([0.0, 360.0, -720.0])
    tangent_case("arc from %g degrees through %g degrees (%d)" % (s, phi, n), [VT(p0[0], p0[1], 0.3, 2, 2), VT(p1[0], p1[1], 0.0, 3, 3)], False, 0, tang, True, math.tan(math.radians(phi) / 4))
tangent_case("tangent along the chord gives a straight segment", [VT(0, 0, 0.7), VT(4, 4)], False, 0, 45.0, True, 0.0)
tangent_case("tangent along the chord, one full turn more", [VT(0, 0, 0.7), VT(4, 4)], False, 0, 405.0, True, 0.0)
tangent_case("tangent 90 degrees off the chord to the right (half circle, counter-clockwise)", [VT(0, 0), VT(2, 0)], False, 0, -90.0, True, 1.0)
tangent_case("tangent 90 degrees off the chord to the left (half circle, clockwise)", [VT(0, 0), VT(2, 0)], False, 0, 90.0, True, -1.0)
tangent_case("tangent pointing straight back is refused", [VT(0, 0), VT(2, 0)], False, 0, 180.0, False, 0.0)
tangent_case("tangent pointing straight back, other spelling", [VT(0, 0), VT(2, 0)], False, 0, -180.0, False, 0.0)
tangent_case("tangent within 1e-10 degrees of straight back is refused", [VT(0, 0), VT(2, 0)], False, 0, 180.0 - 1e-10, False, 0.0)
tangent_case("tangent 1e-6 degrees off straight back is accepted", [VT(0, 0), VT(2, 0)], False, 0, 180.0 - 1e-6, True, -math.tan(math.radians(180.0 - 1e-6) / 2), 1e-6)
tangent_case("tangent 1e-6 degrees off straight back on the other side", [VT(0, 0), VT(2, 0)], False, 0, -180.0 + 1e-6, True, math.tan(math.radians(180.0 - 1e-6) / 2), 1e-6)
tangent_case("segment without length is refused", [VT(1, 1), VT(1, 1)], False, 0, 30.0, False, 0.0)
tangent_case("last vertex of an open polyline has no segment", [VT(0, 0), VT(2, 0)], False, 1, 30.0, False, 0.0)
tangent_case("closing segment of a closed polyline", [VT(0, 0), VT(2, 0), VT(2, 2)], True, 2, 0.0, True, math.tan(math.radians(225.0 - 0.0 - 360.0) / 2))
tangent_case("second segment of an open polyline", [VT(0, 0), VT(2, 0), VT(2, 2)], False, 1, 0.0, True, math.tan(math.radians(45.0)))
tangent_case("empty polyline", [], False, 0, 30.0, False, 0.0)
tangent_case("one vertex, closed, no segment", [VT(0, 0)], True, 0, 30.0, False, 0.0)
tangent_case("two vertices, closed: the segment back", [VT(0, 0), VT(2, 0)], True, 1, 90.0, True, math.tan(math.radians(180.0 - 90.0) / 2))
tangent_case("direction one full turn and a quarter beyond the chord", [VT(0, 0), VT(0, 2)], False, 0, 450.0 + 90.0, True, math.tan(math.radians(-90.0 + 450.0 - 450.0 - 0.0) / 2) if False else math.tan(math.radians(90.0 - 540.0 + 360.0) / 2))
tangent_case("direction far negative: chord 135 degrees, direction -300", [VT(0, 0), VT(-2, 2)], False, 0, -300.0, True, math.tan(math.radians(135.0 + 300.0 - 360.0) / 2))
tangent_case("angle at plus 179 from the chord", [VT(0, 0), VT(2, 0)], False, 0, -179.0, True, math.tan(math.radians(179.0) / 2), 1e-9)
tangent_case("angle at minus 179 from the chord", [VT(0, 0), VT(2, 0)], False, 0, 179.0, True, math.tan(math.radians(-179.0) / 2), 1e-9)
tangent_case("angle at 179.9999999 degrees (inside the margin of 1e-9 it would be refused; outside it is not)", [VT(0, 0), VT(2, 0)], False, 0, 180.0 - 1e-8, True, -math.tan(math.radians(180.0 - 1e-8) / 2), 1e-4)
EDGE = 180.0 - 1e-9
tangent_case("angle exactly on the margin 180 - 1e-9 is refused", [VT(0, 0), VT(2, 0)], False, 0, EDGE, False, 0.0)
tangent_case("angle exactly on the margin, negative side, is refused", [VT(0, 0), VT(2, 0)], False, 0, -EDGE, False, 0.0)
tangent_case("angle one step inside the margin is accepted", [VT(0, 0), VT(2, 0)], False, 0, math.nextafter(EDGE, 0.0), True, -math.tan(math.radians(math.nextafter(EDGE, 0.0)) / 2), 1e-3)
tangent_case("tangent angle not a finite number", [VT(0, 0), VT(2, 0)], False, 0, float("nan"), False, 0.0)
tangent_case("tangent angle infinite", [VT(0, 0), VT(2, 0)], False, 0, float("inf"), False, 0.0)

# --------------------------------------------------------------------------------------------------------------- grips
GARC = []


def garc_case(label, vs, closed, i, through):
    n = len(vs)
    ok = n >= 2 and i < (n if closed else n - 1)
    bulge = 0.0
    if ok:
        a, b = vs[i], vs[(i + 1) % n]
        arc_case_ = None
        ax, ay, bx, by = F(a[0]), F(a[1]), F(b[0]), F(b[1])
        mx, my = F(through[0]), F(through[1])
        cr = (mx - ax) * (by - ay) - (my - ay) * (bx - ax)
        if cr == 0:
            ok = False
        else:
            # bulge by the inscribed-angle theorem: the included angle at the arc is 2 x the angle between the chord and the tangent; here read off from the angle at m
            va = (float(ax - mx), float(ay - my))
            vb = (float(bx - mx), float(by - my))
            inscribed = math.atan2(abs(va[0] * vb[1] - va[1] * vb[0]), va[0] * vb[0] + va[1] * vb[1])  # angle a-m-b in (0, pi)
            sweep = 2 * math.pi - 2 * inscribed  # the arc through m spans 2 pi - 2 (angle at m)
            bulge = math.tan(sweep / 4) * (1 if cr > 0 else -1)
    GARC.append((label, vs, closed, i, through, ok, bulge))


GV = [VT(0, 0, 0.0, 1, 1), VT(4, 0, 0.5, 2, 2), VT(4, 4, 0.0, 3, 3)]
garc_case("open: first segment dragged above (clockwise)", GV, False, 0, (2, -1))
garc_case("open: first segment dragged below (counter-clockwise)", GV, False, 0, (2, 1))
garc_case("open: segment of an arc dragged elsewhere", GV, False, 1, (6, 2))
garc_case("through the middle of the chord's semicircle", [VT(0, 0), VT(4, 0)], False, 0, (2, 2))
garc_case("through a far point (major arc)", [VT(0, 0), VT(4, 0)], False, 0, (2, -9))
garc_case("closed: the closing segment", GV, True, 2, (1, 3))
garc_case("through a point in line with the ends is refused", GV, False, 0, (9, 0))
garc_case("through the start point is refused", GV, False, 0, (0, 0))
garc_case("missing segment (last vertex of an open polyline)", GV, False, 2, (1, 3))
garc_case("segment beyond the vertices", GV, True, 3, (1, 3))
garc_case("one past the segments of an open polyline", GV, False, 3, (1, 3))
garc_case("a single vertex has no segment", [VT(0, 0)], False, 0, (1, 3))
garc_case("a single vertex, closed, has no segment", [VT(0, 0)], True, 0, (1, 3))
garc_case("an empty polyline has no segment", [], False, 0, (1, 3))

GLINE = []
for label, vs, closed, i in (("open: middle arc becomes straight", GV, False, 1), ("open: straight stays straight", GV, False, 0),
                              ("closed: closing segment", [VT(0, 0, 0.1), VT(2, 0, 0.2), VT(2, 2, 0.3)], True, 2),
                              ("open: the last vertex has no segment", GV, False, 2), ("closed: segment beyond the vertices", GV, True, 3),
                              ("a single vertex", [VT(0, 0, 0.4)], False, 0), ("a single vertex, closed", [VT(0, 0, 0.4)], True, 0), ("an empty polyline", [], False, 0),
                              ("open: one past the last segment", GV, False, 3)):
    n = len(vs)
    ok = n >= 2 and i < (n if closed else n - 1)
    want = [v[2] for v in vs]
    if ok:
        want[i] = 0.0
    GLINE.append((label, vs, closed, i, ok, want))

GRAD = []
for label, kind, c, r, a0, a1, grip in (
        ("circle, grip to the right", 0, (1, 2), 3.0, 0.0, 0.0, (6, 14)),
        ("circle, grip inside", 0, (0, 0), 5.0, 0.0, 0.0, (3, 0)),
        ("circle, grip onto the centre refused", 0, (0, 0), 5.0, 0.0, 0.0, (0, 0)),
        ("arc keeps its angles", 1, (-2, 3), 4.0, 30.0, 200.0, (-2, 8.5)),
        ("arc, grip on the centre refused", 1, (-2, 3), 4.0, 30.0, 200.0, (-2, 3)),
        ("a line has no radius", 2, (0, 0), 1.0, 0.0, 0.0, (3, 4)),
        ("circle, tiny radius", 0, (5, 5), 1.0, 0.0, 0.0, (5, 5.000001)),
        ("circle, grip x infinite refused", 0, (1, 2), 3.0, 0.0, 0.0, (INF, 0)),
        ("circle, grip y not a number refused", 0, (1, 2), 3.0, 0.0, 0.0, (0, NAN)),
        ("arc, grip at minus infinity refused", 1, (-2, 3), 4.0, 30.0, 200.0, (-INF, 5)),
        ("circle, both grip coordinates not finite refused", 0, (1, 2), 3.0, 0.0, 0.0, (INF, NAN))):
    ok = kind != 2 and math.isfinite(grip[0]) and math.isfinite(grip[1]) and (grip[0] - c[0], grip[1] - c[1]) != (0, 0)
    want = math.hypot(grip[0] - c[0], grip[1] - c[1]) if ok else r
    GRAD.append((label, kind, c, r, a0, a1, grip, ok, want))

GCEN = []
for label, kind, c, r, a0, a1, to in (
        ("circle moved", 0, (1, 2), 3.0, 0.0, 0.0, (6, -4)),
        ("arc moved, angles and radius stay", 1, (-2, 3), 4.0, 30.0, 200.0, (10, 11)),
        ("circle moved onto itself", 0, (1, 2), 3.0, 0.0, 0.0, (1, 2)),
        ("a line has no centre grip", 2, (0, 0), 1.0, 0.0, 0.0, (3, 4)),
        ("target not finite", 0, (1, 2), 3.0, 0.0, 0.0, (float("inf"), 0)),
        ("target not finite in y", 1, (1, 2), 3.0, 0.0, 10.0, (0, float("nan")))):
    ok = kind != 2 and math.isfinite(to[0]) and math.isfinite(to[1])
    GCEN.append((label, kind, c, r, a0, a1, to, ok, to if ok else c))

# --------------------------------------------------------------------------------------------------------------- point entry
PTS = []
rnd = random.Random(99)
for n in range(16):
    p = (F(rnd.randint(-80, 80), 8), F(rnd.randint(-80, 80), 8))
    q = (F(rnd.randint(-80, 80), 8), F(rnd.randint(-80, 80), 8))
    PTS.append(("dyadic pair %d" % n, p, q, (p[0] + q[0], p[1] + q[1]), ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)))
PTS.append(("same point", (F(3), F(-2)), (F(3), F(-2)), (F(6), F(-4)), (F(3), F(-2))))
PTS.append(("opposite points", (F(5), F(7)), (F(-5), F(-7)), (F(0), F(0)), (F(0), F(0))))
PTS.append(("horizontal", (F(0), F(1)), (F(10), F(1)), (F(10), F(2)), (F(5), F(1))))
PTS.append(("vertical, unequal", (F(2), F(-3)), (F(2), F(8)), (F(4), F(5)), (F(2), F(5, 2))))

# --------------------------------------------------------------------------------------------------------------- grid lattice
GRID = []


def grid_case(label, lo, hi, origin, spacing, major):
    lo, hi, origin, spacing = F(lo), F(hi), F(origin), F(spacing)
    want = []
    if spacing > 0 and major >= 1 and hi >= lo:
        eps = spacing / 10**9
        k = math.ceil((lo - origin) / spacing) - 2
        while True:
            p = origin + k * spacing
            if p > hi + eps:
                break
            if p >= lo - eps:
                want.append((float(p), k % major == 0))
            k += 1
    GRID.append((label, float(lo), float(hi), float(origin), float(spacing), major, want))


grid_case("base 0, spacing 1, major 5", 0, 12, 0, 1, 5)
grid_case("base shifted by a fraction of the spacing", 0, 10, F(1, 4), 1, 5)
grid_case("base shifted by a whole number of spacings", 0, 10, 3, 1, 5)
grid_case("base negative", -7, 7, -F(3, 2), F(1, 2), 4)
grid_case("base beyond the window", 0, 6, 100, 2, 3)
grid_case("base below the window", 0, 6, -100, 2, 3)
grid_case("window ends on lines", F(1, 2), F(9, 2), F(1, 2), 1, 2)
grid_case("window between two lines", F(11, 10), F(19, 10), 0, 1, 2)
grid_case("window inside one cell, no line", F(1, 5), F(4, 5), 0, 1, 2)
grid_case("major 1: every line major", -3, 3, 0, 1, 1)
grid_case("major 2", -3, 3, 0, 1, 2)
grid_case("major 3 with negative lines", -9, 9, F(1, 2), 1, 3)
grid_case("major larger than the number of lines", -2, 2, 0, 1, 50)
grid_case("coarse spacing", -100, 100, 25, 50, 2)
grid_case("fine spacing, small window", 0, F(1, 2), F(1, 8), F(1, 8), 4)
grid_case("single point window on a line", 3, 3, 1, 2, 2)
grid_case("single point window off the lines", 4, 4, 1, 2, 2)
grid_case("empty window (hi below lo)", 5, 4, 0, 1, 5)
grid_case("zero spacing", 0, 10, 0, 0, 5)
grid_case("negative spacing", 0, 10, 0, -1, 5)
grid_case("major zero", 0, 10, 0, 1, 0)
grid_case("major negative", 0, 10, 0, 1, -3)
# lines just outside and just inside the window edges (tolerance 1e-9 of the spacing)
for off, tag in ((F(1, 10**10), "1e-10"), (F(95, 10**11), "0.95e-9"), (F(105, 10**11), "1.05e-9"), (F(1, 10**8), "1e-8")):
    sp = F(4)
    grid_case("window ends %s of a spacing short of a line (above)" % tag, F(0), 12 - sp * F(float(off)), 0, sp, 2)
    grid_case("window starts %s of a spacing beyond a line" % tag, 4 + sp * F(float(off)), 16, 0, sp, 2)
rnd = random.Random(555)
for n in range(18):
    sp = F(rnd.choice([1, 2, 3, 5, 8]), rnd.choice([1, 2, 4]))
    org = F(rnd.randint(-40, 40), 8)
    lo = F(rnd.randint(-80, 20), 4)
    hi = lo + F(rnd.randint(0, 120), 4)
    grid_case("random lattice %d" % n, lo, hi, org, sp, rnd.randint(1, 7))

# --------------------------------------------------------------------------------------------------------------- displayed grid spacing
DISP = []


def disp_case(label, spacing, major, adaptive, subdivision, ppu):
    spacing, ppu = F(spacing), F(ppu)
    if not adaptive or major < 2 or spacing <= 0 or ppu <= 0:
        want = spacing
    else:
        # k = the smallest whole number with spacing * major^k * ppu >= 8 (with subdivision allowed to be negative; without it never below zero)
        ks = range(-40, 41) if subdivision else range(0, 41)
        want = None
        for k in ks:
            sp = spacing * F(major) ** k
            if sp * ppu >= 8:
                want = sp
                break
        assert want is not None
    DISP.append((label, float(spacing), major, adaptive, subdivision, float(ppu), float(want)))


disp_case("fits as it is", 1, 5, True, True, 20)
disp_case("fits as it is, subdivision off", 1, 5, True, False, 20)
disp_case("exactly 8 pixels apart", 1, 5, True, False, 8)
disp_case("exactly 8 pixels apart, subdivision on", 1, 5, True, True, 8)
disp_case("just under 8 pixels apart", 1, 5, True, False, F(79, 10))
disp_case("too close: widened by the major frequency", 1, 5, True, False, 3)
disp_case("too close, subdivision on does not narrow it again", 1, 5, True, True, 3)
disp_case("far too close: widened twice", 1, 5, True, False, F(1, 4))
disp_case("far too close: widened twice (major 10)", 2, 10, True, True, F(1, 50))
disp_case("zoomed in: a finer grid appears", 1, 5, True, True, 100)
disp_case("zoomed in, subdivision off: stays", 1, 5, True, False, 100)
disp_case("zoomed in further: two levels finer", 1, 5, True, True, 1000)
disp_case("zoomed in with major 10", 1, 10, True, True, 100)
disp_case("exactly 8 pixels at the finer level", 1, 5, True, True, 40)
disp_case("just under 8 pixels at the finer level", 1, 5, True, True, F(39, 1))
disp_case("adaptive off keeps the spacing, too close", 1, 5, False, True, F(1, 10))
disp_case("adaptive off keeps the spacing, zoomed in", 1, 5, False, True, 1000)
disp_case("major 1 cannot change it", 1, 1, True, True, F(1, 10))
disp_case("major 0 cannot change it", 1, 0, True, True, 1000)
disp_case("negative major cannot change it", 1, -5, True, True, 1000)
disp_case("spacing zero", 0, 5, True, True, 10)
disp_case("spacing negative", -2, 5, True, True, 10)
disp_case("pixels per unit zero", 1, 5, True, True, 0)
disp_case("pixels per unit negative", 1, 5, True, True, -3)
disp_case("fractional spacing, major 2", F(1, 4), 2, True, True, 50)
disp_case("fractional spacing, major 2, too close", F(1, 4), 2, True, False, 5)
disp_case("major 2, exact boundary after halving", 1, 2, True, True, 16)
disp_case("major 2, just under the boundary after halving", 1, 2, True, True, F(31, 2))

# --------------------------------------------------------------------------------------------------------------- tolerance helpers
NEG = [(v, abs(v) < 1e-9) for v in (0.0, 1e-10, -1e-10, 9.9e-10, -9.9e-10, 1e-9, -1e-9, 1.01e-9, -1.01e-9, 2e-9, 1.0, -5.0, INF, NAN)]
CONTACT = []
for scale in (0.0, 0.25, 1.0, 2.0, 16.0, 1e6):
    tol = 1e-9 * max(1.0, scale)
    for h2 in (-2 * tol, math.nextafter(-tol, -INF), -tol, -tol / 2, 0.0, tol / 2, tol, math.nextafter(tol, INF), 2 * tol, 1.0, 1e3):
        CONTACT.append((h2, scale, 0 if h2 < -tol else (1 if h2 <= tol else 2)))
CONTACT.append((NAN, 1.0, 2))  # a comparison with NaN is false both ways: counted as two by the rule; the callers never pass it (documented, not part of the claim)
CONTACT.pop()

# --------------------------------------------------------------------------------------------------------------- 3D object snap list
OSNAP = []
ZV, ZM, ZC, ZK, ZP, ZN = 1, 2, 4, 8, 16, 32
for text, start, ok, want in (
        ("ZVERTEX", 0, True, ZV), ("ZMIDPOINT", 0, True, ZM), ("ZCENTER", 0, True, ZC), ("ZKNOT", 0, True, ZK), ("ZPERPENDICULAR", 0, True, ZP), ("ZNEAREST", 0, True, ZN),
        ("zvertex", 0, True, ZV), ("ZMidPoint", 0, True, ZM), ("zcenter", 0, True, ZC), ("zKnot", 0, True, ZK), ("zperpendicular", 0, True, ZP), ("zNearest", 0, True, ZN),
        ("ZVE", 0, True, ZV), ("ZMI", 0, True, ZM), ("ZCE", 0, True, ZC), ("ZNE", 0, True, ZN), ("ZMID", 0, True, ZM), ("ZCEN", 0, True, ZC), ("ZKN", 0, True, ZK), ("ZPER", 0, True, ZP), ("ZNEA", 0, True, ZN),
        ("ZVERTEX,ZMIDPOINT", 0, True, ZV | ZM), ("zmid, zcen, znea", 0, True, ZM | ZC | ZN),
        ("ZVERTEX, ZMIDPOINT, ZCENTER, ZKNOT, ZPERPENDICULAR, ZNEAREST", 0, True, 63), ("ZKNOT,ZKNOT", 0, True, ZK),
        ("  ZNEAREST  ", 0, True, ZN), ("\tZVERTEX\t,\tZKNOT", 0, True, ZV | ZK),
        ("ZVERTEX", 63, True, ZV), ("ZMIDPOINT,ZNEAREST", 5, True, ZM | ZN),
        ("ZMIDPOINT", 5, True, ZM), ("zmid", 61, True, ZM), ("ZCENTER", 3, True, ZC), ("zcen", 42, True, ZC), ("ZNEAREST", 63, True, ZN), ("zne", 31, True, ZN),
        ("NONE", 63, True, 0), ("none", 21, True, 0), ("NON", 63, True, 0), ("NoN", 7, True, 0),
        ("ZV", 5, False, 5), ("ZM", 5, False, 5), ("Z", 5, False, 5), ("ZK", 5, False, 5), ("ZN", 5, False, 5), ("ZC", 5, False, 5), ("ZP", 5, False, 5),
        ("NO", 5, False, 5), ("N", 5, False, 5), ("", 5, False, 5), (" ", 5, False, 5), (",", 5, False, 5),
        ("ZVERTEX,", 5, False, 5), (",ZVERTEX", 5, False, 5), ("ZVERTEX,,ZKNOT", 5, False, 5), ("ZVERTEX,BOGUS", 5, False, 5), ("BOGUS", 5, False, 5),
        ("NONE,ZVERTEX", 5, False, 5), ("ZVERTEX,NONE", 5, False, 5), ("NONE,NONE", 5, False, 5),
        ("ZVERTEXX", 5, False, 5), ("ZMIDPOINTS", 5, False, 5), ("ZNONE", 5, False, 5), ("VERTEX", 5, False, 5), ("ZVERTEX ZKNOT", 5, False, 5), ("ZVERTEX;ZKNOT", 5, False, 5)):
    OSNAP.append((text, start, ok, want))


# --------------------------------------------------------------------------------------------------------------- selection sets (pick, last, add and remove modes, undo)
SELSCENE = [("P", (0, 0)), ("L", (10, 0), (20, 0)), ("C", (0, 10), 3), ("P", (30, 40)), ("L", (-5, -5), (-5, 5)), ("C", (20, 20), 5), ("P", (30, 40)), ("L", (0, 20), (0, 20)), ("L", (40, 0), (41, 0))]


def sel_dist(o, p):
    if o[0] == "P":
        return math.hypot(p[0] - o[1][0], p[1] - o[1][1])
    if o[0] == "C":
        return abs(math.hypot(p[0] - o[1][0], p[1] - o[1][1]) - o[2])
    a, b = o[1], o[2]
    dx, dy = b[0] - a[0], b[1] - a[1]
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2))
    return math.hypot(p[0] - (a[0] + t * dx), p[1] - (a[1] + t * dy))


class SelModel:
    """The behaviour in words: numbers 1..n in creation order; add mode (default) puts hits in the set, remove mode takes them out; a pick hits the nearest object within the
    aperture (the newest of equally near ones); with shift it toggles that object; Last hits the newest; an operation that changes nothing returns false and leaves no undo step;
    Undo returns to the set before the last changing operation."""

    def __init__(self, scene):
        self.scene, self.n, self.sel, self.hist, self.remove = scene, len(scene), set(), [], False
        self.single = self.done = False

    def _apply(self, hit, add):
        if self.done or not hit:
            return False
        before = set(self.sel)
        for h in hit:
            (self.sel.add if add else self.sel.discard)(h)
        if self.sel == before:
            return False
        self.hist.append(before)
        if self.single:
            self.done = True
        return True

    def pick(self, p, ap, shift):
        best, bd = 0, 0.0
        for i, o in enumerate(self.scene):
            d = sel_dist(o, p)
            if d <= ap and (best == 0 or d <= bd):
                best, bd = i + 1, d
        if best == 0:
            return False
        if shift:
            return self._apply([best], best not in self.sel)
        return self._apply([best], not self.remove)

    def last(self):
        return self._apply([self.n], not self.remove) if self.n else False

    def undo(self):
        if not self.hist:
            return False
        self.sel = self.hist.pop()
        self.done = False
        return True


# ops: ("pick", x, y, aperture, shift) ("last",) ("mode", remove_flag) ("undo",)
SELSEQ = []


def sel_seq(label, ops, empty=False):
    m = SelModel([] if empty else SELSCENE)
    out = []
    for op in ops:
        if op[0] == "pick":
            r = m.pick((op[1], op[2]), op[3], op[4])
        elif op[0] == "last":
            r = m.last()
        elif op[0] == "mode":
            m.remove = bool(op[1])
            r = True
        elif op[0] == "single":
            m.single = bool(op[1])
            r = True
        else:
            r = m.undo()
        out.append((op, r, sorted(m.sel)))
    SELSEQ.append((label, empty, out))


sel_seq("last then undo", [("last",), ("undo",), ("undo",)])
sel_seq("last twice: the second changes nothing and leaves no undo step", [("last",), ("last",), ("undo",), ("undo",)])
sel_seq("picks add in add mode", [("pick", 0, 0, 1, 0), ("pick", 15, 0.5, 1, 0), ("pick", 0, 13, 0.5, 0), ("pick", -5, 2, 0.25, 0)])
sel_seq("picking an object already in the set changes nothing", [("pick", 0, 0, 1, 0), ("pick", 0.5, 0, 1, 0), ("undo",), ("undo",)])
sel_seq("pick at exactly the aperture, and just beyond", [("pick", 3, 4, 5, 0), ("pick", 33, 44, 5, 0), ("pick", 33, 44, 4.999, 0)])
sel_seq("pick finds nothing", [("pick", 100, 100, 3, 0), ("last",), ("pick", 100, 100, 3, 0)])
sel_seq("two objects at the same place: the newest wins", [("pick", 30, 40, 1, 0), ("undo",), ("pick", 31, 40, 1, 0)])
sel_seq("nearest wins over a farther one in the aperture", [("pick", 2, 0, 20, 0), ("pick", 19, 2, 12, 0)])
sel_seq("circle picked on its curve not its inside", [("pick", 0, 10, 2, 0), ("pick", 0, 7, 0.5, 0), ("pick", 3, 10, 0.5, 0)])
sel_seq("remove mode takes objects out", [("last",), ("pick", 0, 0, 1, 0), ("mode", 1), ("pick", 0, 0, 1, 0), ("pick", 0, 0, 1, 0), ("last",), ("last",)])
sel_seq("remove mode on an empty set changes nothing", [("mode", 1), ("pick", 0, 0, 1, 0), ("last",), ("undo",)])
sel_seq("back to add mode after remove mode", [("pick", 0, 0, 1, 0), ("mode", 1), ("pick", 0, 0, 1, 0), ("mode", 0), ("pick", 0, 0, 1, 0), ("undo",), ("undo",), ("undo",)])
sel_seq("shift toggles whatever the mode", [("pick", 0, 0, 1, 1), ("pick", 0, 0, 1, 1), ("mode", 1), ("pick", 15, 0, 1, 1), ("pick", 15, 0, 1, 1), ("pick", 15, 0, 1, 0), ("undo",)])
sel_seq("undo steps back several operations in order", [("pick", 0, 0, 1, 0), ("pick", 15, 0, 1, 0), ("last",), ("undo",), ("undo",), ("undo",), ("undo",)])
sel_seq("undo after a remove restores the objects", [("pick", 0, 0, 1, 0), ("pick", 15, 0, 1, 0), ("mode", 1), ("pick", 0, 0, 1, 0), ("undo",), ("mode", 0), ("undo",)])
sel_seq("a line without length is picked at its point", [("pick", 0, 20, 0.1, 0), ("pick", 0, 21, 0.5, 0)])
sel_seq("single mode: the first change finishes the selection until undo", [("single", 1), ("pick", 0, 0, 1, 0), ("pick", 15, 0, 1, 0), ("last",), ("undo",), ("pick", 15, 0, 1, 0), ("pick", 0, 0, 1, 0)])
sel_seq("single mode: a pick that changes nothing does not finish it", [("pick", 0, 0, 1, 0), ("single", 1), ("pick", 0, 0, 1, 0), ("pick", 100, 100, 1, 0), ("pick", 15, 0, 1, 0), ("pick", 30, 40, 1, 0), ("undo",), ("pick", 30, 40, 1, 0)])
sel_seq("single mode off again lets picks continue", [("single", 1), ("pick", 0, 0, 1, 0), ("single", 0), ("pick", 15, 0, 1, 0), ("undo",), ("undo",)])
sel_seq("single mode with shift and remove", [("pick", 0, 0, 1, 0), ("single", 1), ("mode", 1), ("pick", 0, 0, 1, 0), ("pick", 15, 0, 1, 1), ("undo",), ("pick", 15, 0, 1, 1)])
sel_seq("picks beyond the ends of a segment find nothing", [("pick", 25, 0, 1, 0), ("pick", 5, 0, 1, 0), ("pick", -5, 8, 1, 0), ("pick", -5, -8, 1, 0), ("pick", 21, 0, 1, 0), ("pick", 9, 0, 1, 0)])
sel_seq("picks along a segment find it between its ends", [("pick", 12, 0.5, 1, 0), ("pick", 20, 1, 1, 0), ("pick", -5.5, 5, 1, 0)])
sel_seq("a segment of length one is hit along its whole length", [("pick", 41, 0, 0.5, 0), ("pick", 40.5, 0.25, 0.5, 0), ("undo",), ("pick", 40, 0, 0.5, 0), ("pick", 41.75, 0, 0.5, 0), ("pick", 39.25, 0, 0.5, 0)])
sel_seq("an empty scene: Last, pick and undo do nothing", [("last",), ("pick", 0, 0, 5, 0), ("mode", 1), ("last",), ("undo",)], True)
sel_seq("a refused pick leaves the set and the undo steps alone", [("pick", 0, 0, 1, 0), ("pick", 100, 100, 1, 0), ("undo",), ("undo",)])
rnd = random.Random(1356)
for n in range(24):
    ops = []
    for _ in range(rnd.randint(6, 14)):
        k = rnd.random()
        if k < 0.5:
            tgt = rnd.choice(SELSCENE)
            base = tgt[1] if tgt[0] != "L" else tgt[1]
            ops.append(("pick", base[0] + rnd.choice([-1, 0, 1]), base[1] + rnd.choice([-1, 0, 1, 2]), rnd.choice([0.5, 1, 2, 4]), 1 if rnd.random() < 0.2 else 0))
        elif k < 0.62:
            ops.append(("last",))
        elif k < 0.70:
            ops.append(("mode", rnd.choice([0, 1])))
        elif k < 0.74:
            ops.append(("single", rnd.choice([0, 0, 1])))
        else:
            ops.append(("undo",))
    sel_seq("random sequence %d" % n, ops)


# --------------------------------------------------------------------------------------------------------------- emit
def emit():
    o = []
    w = o.append
    w("// Generated by tools/xo/family_harness/gen_census2.py -- do not edit by hand (regenerate with that script).\n")
    w("// Oracle data for the CENSUS2 batch; the expected values were computed outside the C++ (exact rationals and closed forms, see the generator).\n")
    w("#pragma once\n\n#include <vector>\n\nnamespace fam_census2 {\n\n")
    w("struct Pt { double x, y; };\n")
    w("struct ArcCase { const char* label; Pt a, m, b; bool ok; Pt centre; double radius, start, end, sweep; bool ccw; double length, bulge; };\n")
    w("struct Obj { int circle; double ax, ay, bx, by, r; };\n")
    w("struct TtrCase { const char* label; Obj o1, o2; double r; std::vector<Pt> want; };\n")
    w("struct Circ { double x, y, r; };\n")
    w("struct TttCase { const char* label; Pt a[3], b[3]; std::vector<Circ> want; double floor, tol; };\n")
    w("struct Vtx { double x, y, bulge, w0, w1; };\n")
    w("struct TaperCase { const char* label; std::vector<Vtx> in; bool closed; double w0, w1; bool ok; std::vector<Vtx> want; };\n")
    w("struct BreakCase { const char* label; std::vector<Vtx> in; bool closed; int i, j; bool ok; std::vector<std::vector<Vtx>> parts; };\n")
    w("struct MoveCase { const char* label; std::vector<Vtx> in; bool closed; int i; Pt to; bool ok; std::vector<Vtx> want; std::vector<double> lens; };\n")
    w("struct StraightCase { const char* label; std::vector<Vtx> in; bool closed; int i, j; bool ok; std::vector<Vtx> want; };\n")
    w("struct TangentCase { const char* label; std::vector<Vtx> in; bool closed; int i; double tangent; bool ok; double bulge, tol; };\n")
    w("struct GripArcCase { const char* label; std::vector<Vtx> in; bool closed; int i; Pt through; bool ok; double bulge; };\n")
    w("struct GripLineCase { const char* label; std::vector<Vtx> in; bool closed; int i; bool ok; std::vector<double> bulges; };\n")
    w("struct GripRadiusCase { const char* label; int kind; Pt c; double r, a0, a1; Pt grip; bool ok; double want_r; };\n")
    w("struct GripCentreCase { const char* label; int kind; Pt c; double r, a0, a1; Pt to; bool ok; Pt want_c; };\n")
    w("struct PointCase { const char* label; Pt p, q, from_sum, mid; };\n")
    w("struct GridLn { double pos; bool major; };\n")
    w("struct GridCase { const char* label; double lo, hi, origin, spacing; int major; std::vector<GridLn> want; };\n")
    w("struct DispCase { const char* label; double spacing; int major; bool adaptive, subdivision; double ppu, want; };\n")
    w("struct OsnapCase { const char* label; const char* text; unsigned start; bool ok; unsigned want; };\n")
    w("struct NegCase { double v; bool want; };\n")
    w("struct ContactCase { double h2, scale; int want; };\n")
    w("struct SelObj { int kind; double ax, ay, bx, by, r; };\n")
    w("struct SelOp { int op; double x, y, aperture; bool shift; bool ok; std::vector<int> set; };\n")
    w("struct SelSeq { const char* label; bool empty_scene; std::vector<SelOp> ops; };\n\n")

    def obj(o):
        if o[0] == "L":
            return "{0, %s, %s, %s, %s, 0.0}" % (num(o[1][0]), num(o[1][1]), num(o[2][0]), num(o[2][1]))
        return "{1, %s, %s, 0.0, 0.0, %s}" % (num(o[1][0]), num(o[1][1]), num(o[2]))

    w("inline const std::vector<ArcCase> kArcs = {\n")
    for (lab, a, m, b, ok, c, r, sa, sb, sw, ccw, ln, bu) in ARC:
        w("    {%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s},\n" % (esc(lab), pt(a), pt(m), pt(b), num(ok), pt(c), num(r), num(sa), num(sb), num(sw), num(ccw), num(ln), num(bu)))
    w("};\n\ninline const std::vector<TtrCase> kTtr = {\n")
    for (lab, o1, o2, r, want) in TTR:
        w("    {%s, %s, %s, %s, {%s}},\n" % (esc(lab), obj(o1), obj(o2), num(r), ", ".join(pt(p) for p in want)))
    w("};\n\ninline const std::vector<TttCase> kTtt = {\n")
    for (lab, ln, want, floor, tol) in TTT:
        a = ", ".join(pt(l[0]) for l in ln)
        b = ", ".join(pt(l[1]) for l in ln)
        w("    {%s, {%s}, {%s}, {%s}, %s, %s},\n" % (esc(lab), a, b, ", ".join("{%s, %s, %s}" % (num(c[0]), num(c[1]), num(c[2])) for c in want), num(floor), num(tol)))
    w("};\n\ninline const std::vector<TaperCase> kTaper = {\n")
    for (lab, vs, closed, w0, w1, ok, want) in TAPER:
        w("    {%s, %s, %s, %s, %s, %s, %s},\n" % (esc(lab), fmt_pl(vs), num(closed), num(w0), num(w1), num(ok), fmt_pl(want)))
    w("};\n\ninline const std::vector<BreakCase> kBreak = {\n")
    for (lab, vs, closed, i, j, ok, parts) in BREAK:
        w("    {%s, %s, %s, %d, %d, %s, {%s}},\n" % (esc(lab), fmt_pl(vs), num(closed), i, j, num(ok), ", ".join(fmt_pl(p) for p in parts)))
    w("};\n\ninline const std::vector<MoveCase> kMove = {\n")
    for (lab, vs, closed, i, to, ok, want, lens) in MOVE:
        w("    {%s, %s, %s, %d, %s, %s, %s, {%s}},\n" % (esc(lab), fmt_pl(vs), num(closed), i, pt(to), num(ok), fmt_pl(want), ", ".join(num(x) for x in lens)))
    w("};\n\ninline const std::vector<StraightCase> kStraight = {\n")
    for (lab, vs, closed, i, j, ok, want) in STRAIGHT:
        w("    {%s, %s, %s, %d, %d, %s, %s},\n" % (esc(lab), fmt_pl(vs), num(closed), i, j, num(ok), fmt_pl(want)))
    w("};\n\ninline const std::vector<TangentCase> kTangent = {\n")
    for (lab, vs, closed, i, t, ok, bu, tol) in TANGENT:
        tt = "std::numeric_limits<double>::quiet_NaN()" if t != t else num(t)
        w("    {%s, %s, %s, %d, %s, %s, %s, %s},\n" % (esc(lab), fmt_pl(vs), num(closed), i, tt, num(ok), num(bu), num(tol)))
    w("};\n\ninline const std::vector<GripArcCase> kGripArc = {\n")
    for (lab, vs, closed, i, th, ok, bu) in GARC:
        w("    {%s, %s, %s, %d, %s, %s, %s},\n" % (esc(lab), fmt_pl(vs), num(closed), i, pt(th), num(ok), num(bu)))
    w("};\n\ninline const std::vector<GripLineCase> kGripLine = {\n")
    for (lab, vs, closed, i, ok, want) in GLINE:
        w("    {%s, %s, %s, %d, %s, {%s}},\n" % (esc(lab), fmt_pl(vs), num(closed), i, num(ok), ", ".join(num(x) for x in want)))
    w("};\n\ninline const std::vector<GripRadiusCase> kGripRadius = {\n")
    for (lab, kind, c, r, a0, a1, g, ok, want) in GRAD:
        w("    {%s, %d, %s, %s, %s, %s, %s, %s, %s},\n" % (esc(lab), kind, pt(c), num(r), num(a0), num(a1), pt(g), num(ok), num(want)))
    w("};\n\ninline const std::vector<GripCentreCase> kGripCentre = {\n")
    for (lab, kind, c, r, a0, a1, to, ok, wc) in GCEN:
        def pf(p):
            return "{%s, %s}" % tuple(("std::numeric_limits<double>::infinity()" if x == float("inf") else "std::numeric_limits<double>::quiet_NaN()" if x != x else num(x)) for x in p)
        w("    {%s, %d, %s, %s, %s, %s, %s, %s, %s},\n" % (esc(lab), kind, pt(c), num(r), num(a0), num(a1), pf(to), num(ok), pt(wc) if ok else pt(c)))
    w("};\n\ninline const std::vector<PointCase> kPoints = {\n")
    for (lab, p, q, s, mid) in PTS:
        w("    {%s, %s, %s, %s, %s},\n" % (esc(lab), pt(p), pt(q), pt(s), pt(mid)))
    w("};\n\ninline const std::vector<GridCase> kGrid = {\n")
    for (lab, lo, hi, org, sp, major, want) in GRID:
        w("    {%s, %s, %s, %s, %s, %d, {%s}},\n" % (esc(lab), num(lo), num(hi), num(org), num(sp), major, ", ".join("{%s, %s}" % (num(p), num(m)) for p, m in want)))
    w("};\n\ninline const std::vector<DispCase> kDisp = {\n")
    for (lab, sp, major, ad, sub, ppu, want) in DISP:
        w("    {%s, %s, %d, %s, %s, %s, %s},\n" % (esc(lab), num(sp), major, num(ad), num(sub), num(ppu), num(want)))
    w("};\n\ninline const std::vector<OsnapCase> kOsnap = {\n")
    for (text, start, ok, want) in OSNAP:
        w("    {%s, %s, %du, %s, %du},\n" % (esc(text), esc(text), start, num(ok), want))
    w("};\n\ninline const std::vector<NegCase> kNeg = {\n")
    for v, want in NEG:
        w("    {%s, %s},\n" % (num(v), num(want)))
    w("};\n\ninline const std::vector<ContactCase> kContact = {\n")
    for h2, sc, want in CONTACT:
        w("    {%s, %s, %d},\n" % (num(h2), num(sc), want))
    w("};\n\ninline const std::vector<SelObj> kSelScene = {\n")
    for so in SELSCENE:
        if so[0] == "P":
            w("    {2, %s, %s, 0.0, 0.0, 0.0},\n" % (num(so[1][0]), num(so[1][1])))
        elif so[0] == "L":
            w("    {0, %s, %s, %s, %s, 0.0},\n" % (num(so[1][0]), num(so[1][1]), num(so[2][0]), num(so[2][1])))
        else:
            w("    {1, %s, %s, 0.0, 0.0, %s},\n" % (num(so[1][0]), num(so[1][1]), num(so[2])))
    w("};\n\ninline const std::vector<SelSeq> kSelSeqs = {\n")
    for lab, empty, steps in SELSEQ:
        ops = []
        for op, ok, sset in steps:
            k = {"pick": 0, "last": 1, "mode": 2, "undo": 3, "single": 4}[op[0]]
            x = op[1] if op[0] in ("pick", "mode", "single") else 0.0
            y = op[2] if op[0] == "pick" else 0.0
            ap = op[3] if op[0] == "pick" else 0.0
            sh = op[4] if op[0] == "pick" else 0
            ops.append("{%d, %s, %s, %s, %s, %s, {%s}}" % (k, num(float(x)), num(float(y)), num(float(ap)), num(bool(sh)), num(ok), ", ".join(str(i) for i in sset)))
        w("    {%s, %s, {%s}},\n" % (esc(lab), num(empty), ", ".join(ops)))
    w("};\n\n}  // namespace fam_census2\n")
    s = "".join(o)
    return s.replace("#include <vector>", "#include <limits>\n#include <vector>")


def main():
    text = emit()
    path = os.path.normpath(OUT)
    if "--check" in sys.argv:
        with open(path) as f:
            if f.read() != text:
                print("DIFFERS: " + path)
                sys.exit(1)
        print("ok: " + path)
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)
    print("wrote %s (%d bytes); arcs %d ttr %d ttt %d taper %d break %d move %d straighten %d tangent %d garc %d gline %d grad %d gcen %d pts %d grid %d disp %d osnap %d neg %d contact %d selseq %d" % (
        path, len(text), len(ARC), len(TTR), len(TTT), len(TAPER), len(BREAK), len(MOVE), len(STRAIGHT), len(TANGENT), len(GARC), len(GLINE), len(GRAD), len(GCEN),
        len(PTS), len(GRID), len(DISP), len(OSNAP), len(NEG), len(CONTACT), len(SELSEQ)))


if __name__ == "__main__":
    main()
