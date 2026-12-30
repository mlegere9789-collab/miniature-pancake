#!/usr/bin/env python3
"""Generates dino8-kernel/tests/extra/data/fam_rhinogeom_data.h (the tables of the rhinogeom batch) and tools/xo/family_harness/rhinogeom_rows.json.

Every expected value is computed here in pure Python (standard library only) from closed-form mathematics, never by the C++ under test:
exact Fraction arithmetic for the polyline reduction, polygon areas and mesh volumes, the Bernstein form of a rational quadratic arc for the
hyperbola (and the focal-difference property as an independent assertion), de Boor evaluation of rational B-splines for the edit points
and the projections, Cramer-free line meeting via the cross-product formula, breadth-first search for the chains.
"""
import json
import math
import os
from fractions import Fraction as Fr

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_rhinogeom_data.h")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "rhinogeom_rows.json")


def f(x):
    return repr(float(x))


def v3(p):
    return "{%s, %s, %s}" % (f(p[0]), f(p[1]), f(p[2]))


def vlist(ps):
    return "{" + ", ".join(v3(p) for p in ps) + "}"


def dlist(xs):
    return "{" + ", ".join(f(x) for x in xs) + "}"


def ilist(xs):
    return "{" + ", ".join(str(x) for x in xs) + "}"


def S(s):
    return '"%s"' % s


# ---------------------------------------------------------------------------------------------------------------- 1. Douglas-Peucker
def seg_d2(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    l2 = dx * dx + dy * dy
    t = Fr(0) if l2 == 0 else ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2
    t = max(Fr(0), min(Fr(1), t))
    ex, ey = a[0] + t * dx - p[0], a[1] + t * dy - p[1]
    return ex * ex + ey * ey


def dp_exact(pts, tol, last_wins=False):
    n = len(pts)
    keep = [False] * n
    keep[0] = keep[-1] = True
    todo = [(0, n - 1)]
    while todo:
        a, b = todo.pop()
        worst, at = Fr(-1), a
        for i in range(a + 1, b):
            d2 = seg_d2(pts[i], pts[a], pts[b])
            if d2 > worst or (last_wins and d2 == worst):
                worst, at = d2, i
        if worst > tol * tol and b > a + 1:
            keep[at] = True
            todo.append((a, at))
            todo.append((at, b))
    return [i for i in range(n) if keep[i]]


def dp_cases():
    cases = []

    def add(label, pts, tol):
        fp = [(Fr(str(x)), Fr(str(y))) for x, y in pts]
        kept = dp_exact(fp, Fr(str(tol)))
        cases.append((label, pts, tol, kept, dp_exact(fp, Fr(str(tol)), True)))

    add("collinear points collapse to the two ends", [(0, 0), (1, 0), (2, 0), (3, 0), (4, 0)], 0.1)
    add("collinear points collapse at tolerance 0", [(0, 0), (1, 1), (2, 2), (5, 5)], 0.0)
    add("a bump exactly the tolerance high is dropped", [(0, 0), (5, 3), (10, 0)], 3.0)
    add("a bump a hair above the tolerance is kept", [(0, 0), (5, 3), (10, 0)], 2.999999)
    add("a bump below the tolerance is dropped", [(0, 0), (5, 3), (10, 0)], 3.5)
    add("a bump at tolerance 0 is kept", [(0, 0), (5, 3), (10, 0)], 0.0)
    add("a half-unit scale polyline (base segment shorter than 1)", [(0, 0), (0.25, 0.125), (0.5, 0)], 0.0625)
    add("a half-unit scale polyline just inside the tolerance", [(0, 0), (0.25, 0.125), (0.5, 0)], 0.125)
    add("a single point", [(2, 3)], 1.0)
    add("two points", [(2, 3), (4, 7)], 1.0)
    add("a point past the end of the base segment is measured from that end (clamped projection)", [(0, 0), (10, 3), (4, 0)], 4.0)
    add("a point before the start of the base segment is measured from that start", [(0, 0), (-6, 3), (4, 0)], 4.0)
    add("closed polyline measures from the repeated start point", [(0, 0), (4, 0), (4, 3), (0, 0)], 1.0)
    add("closed polyline with a large tolerance keeps only its two equal ends", [(0, 0), (4, 0), (4, 3), (0, 0)], 6.0)
    add("staircase in negative coordinates", [(-8, -8), (-6, -8), (-6, -6), (-4, -6), (-4, -4), (-2, -4), (-2, -2), (0, -2)], 0.5)
    add("staircase with a coarse tolerance", [(-8, -8), (-6, -8), (-6, -6), (-4, -6), (-4, -4), (-2, -4), (-2, -2), (0, -2)], 2.0)
    add("zigzag at the middle height", [(0, 0), (1, 2), (2, 0), (3, 2), (4, 0), (5, 2), (6, 0)], 1.0)
    # equal worst distances: the first of them is the one kept first
    found = 0
    for ax in range(0, 3):
        for ay in range(-4, 5):
            for bx in range(3, 7):
                for by in range(-4, 5):
                    pts = [(0, 0), (ax + 1, ay), (bx, by), (9, 0)]
                    fp = [(Fr(x), Fr(y)) for x, y in pts]
                    d1, d2 = seg_d2(fp[1], fp[0], fp[3]), seg_d2(fp[2], fp[0], fp[3])
                    if d1 != d2 or d1 == 0:
                        continue
                    for tol in (1, 2):
                        if d1 <= tol * tol:
                            continue
                        first, last = dp_exact(fp, Fr(tol)), dp_exact(fp, Fr(tol), True)
                        # the hypot values must agree exactly in double too
                        h1 = dist_double(pts[1], pts[0], pts[3])
                        h2 = dist_double(pts[2], pts[0], pts[3])
                        if first != last and h1 == h2 and found < 3:
                            add("equal worst distances keep the earlier point first (%d)" % (found + 1), pts, tol)
                            found += 1
    assert found == 3, found
    return cases


def dist_double(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    l2 = dx * dx + dy * dy
    t = ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2 if l2 > 0 else 0
    t = max(0.0, min(1.0, t))
    return math.hypot(a[0] + t * dx - p[0], a[1] + t * dy - p[1])


# ---------------------------------------------------------------------------------------------------------------- 2. hyperbola
def add3(*terms):
    return tuple(sum(t[i] for t in terms) for i in range(3))


def mul(k, a):
    return (k * a[0], k * a[1], k * a[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def norm(a):
    return math.sqrt(dot(a, a))


def dist(a, b):
    return norm(sub(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def rat_bezier2(cps, ws, t):
    b = [(1 - t) ** 2, 2 * t * (1 - t), t * t]
    den = sum(bi * wi for bi, wi in zip(b, ws))
    return tuple(sum(bi * wi * c[k] for bi, wi, c in zip(b, ws, cps)) / den for k in range(3))


def hyp_point(c, T, B, a, b, s, u):
    return add3(c, mul(s * a * math.cosh(u), T), mul(b * math.sinh(u), B))


HYP_ARCS = []
HYP_BUILD = []


def hyp_arc_case(label, c, T, B, a, b, branch, r, ok=True):
    if not ok:
        HYP_ARCS.append((label, c, T, B, a, b, branch, r, False, [], [], [], c, c))
        return
    ch = math.cosh(r)
    s = float(branch)
    p0 = add3(c, mul(s * a * ch, T), mul(-b * math.sinh(r), B))
    p1 = add3(c, mul(s * a / ch, T))
    p2 = add3(c, mul(s * a * ch, T), mul(b * math.sinh(r), B))
    ws = [1.0, ch, 1.0]
    samples = []
    cc = math.sqrt(a * a + b * b)
    f1, f2 = add3(c, mul(-cc, T)), add3(c, mul(cc, T))
    if r <= 5:
        for t in (0.0, 0.25, 0.5, 0.75, 1.0):
            p = rat_bezier2([p0, p1, p2], ws, t)
            # independent property: the curve satisfies x^2/a^2 - y^2/b^2 = 1 in the frame, equivalently |d1-d2| = 2a
            assert abs(abs(dist(p, f1) - dist(p, f2)) - 2 * a) < 1e-9 * max(1, a), (label, t)
            x, y = dot(sub(p, c), T), dot(sub(p, c), B)
            assert abs(x * x / (a * a) - y * y / (b * b) - 1) < 1e-9 * max(1, x * x / (a * a)), (label, t)
            samples.append((t, p))
    HYP_ARCS.append((label, c, T, B, a, b, branch, r, True, [p0, p1, p2], ws, samples, f1, f2))


def build_tables():
    cases = []  # (label, kind, in1, in2, in3, hint, ca, cb, ok, center, T, B, a, b)
    # kind 0: foci f1 f2 and a point p
    def k0(label, f1, f2, p, ok=True, expect=None):
        cases.append((label, 0, f1, f2, p, (0, 0, 0), 0.0, 0.0, ok, expect))
    s = lambda a, b, c: (a, b, c)
    # horizontal axis in the XY plane, a = 3, b = 4, c = 5
    p = (3 * math.cosh(1.0), 4 * math.sinh(1.0), 0.0)
    k0("foci on the x axis, a point of the upper right branch", (-5, 0, 0), (5, 0, 0), p, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    p = (3 * math.cosh(1.0), -4 * math.sinh(1.0), 0.0)
    k0("the conjugate axis points to the side of the given point (below the axis)", (-5, 0, 0), (5, 0, 0), p, True, ((0, 0, 0), (1, 0, 0), (0, -1, 0), 3.0, 4.0))
    p = (-3 * math.cosh(0.5), 4 * math.sinh(0.5), 0.0)
    k0("a point of the left branch gives the same curve data", (-5, 0, 0), (5, 0, 0), p, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    # tilted frame in space: center (1,2,3), axis (0.6,0.8,0), conjugate (0,0,1), a=1.5, b=2 -> c=2.5
    c = (1.0, 2.0, 3.0)
    T = (0.6, 0.8, 0.0)
    B = (0.0, 0.0, 1.0)
    f1, f2 = add3(c, mul(-2.5, T)), add3(c, mul(2.5, T))
    p = hyp_point(c, T, B, 1.5, 2.0, 1.0, 0.7)
    k0("a tilted plane in space", f1, f2, p, True, (c, T, B, 1.5, 2.0))
    c05 = math.sqrt(25 - 0.25)
    p = (0.5 * math.cosh(1.0), c05 * math.sinh(1.0), 0.0)
    k0("a small a = 0.5 below 1 is accepted", (-5, 0, 0), (5, 0, 0), p, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 0.5, c05))
    # a hair below c: a = 5 (1 - 0.0004) = 4.998, b = sqrt(25 - 4.998^2)
    a_ = 4.998
    b_ = math.sqrt(25 - a_ * a_)
    p = (a_ * math.cosh(1.0), b_ * math.sinh(1.0), 0.0)
    k0("a = 0.9996 c (a hair below c) is accepted", (-5, 0, 0), (5, 0, 0), p, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), a_, b_))
    k0("a point equidistant from the foci is no point of any hyperbola", (-5, 0, 0), (5, 0, 0), (0, 7, 0), False)
    k0("a point on the focal axis beyond a focus has a = c and is refused", (-5, 0, 0), (5, 0, 0), (8, 0, 0), False)
    k0("coincident foci are refused", (2, 2, 2), (2, 2, 2), (3, 3, 3), False)
    k0("a point on the focal axis between the foci has no side for the conjugate axis and is refused", (-5, 0, 0), (5, 0, 0), (1, 0, 0), False)
    k0("the centre point has equal distances to the foci and is refused", (-5, 0, 0), (5, 0, 0), (0, 0, 0), False)
    # kind 1: vertices v1 v2, focus, side hint
    def k1(label, v1, v2, foc, hint, ok=True, expect=None):
        cases.append((label, 1, v1, v2, foc, hint, 0.0, 0.0, ok, expect))
    k1("vertices (+-3,0,0) and the focus (5,0,0)", (-3, 0, 0), (3, 0, 0), (5, 0, 0), (0, 1, 0), True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    k1("the vertices given in the other order flip the transverse axis", (3, 0, 0), (-3, 0, 0), (5, 0, 0), (0, 1, 0), True, ((0, 0, 0), (-1, 0, 0), (0, 1, 0), 3.0, 4.0))
    k1("the focus on the other side gives the same curve", (-3, 0, 0), (3, 0, 0), (-5, 0, 0), (0, 1, 0), True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    k1("the side hint is made perpendicular to the axis", (-3, 0, 0), (3, 0, 0), (5, 0, 0), (7, 0, -2), True, ((0, 0, 0), (1, 0, 0), (0, 0, -1), 3.0, 4.0))
    k1("a tilted frame in space", sub(c, mul(1.5, T)), add3(c, mul(1.5, T)), add3(c, mul(2.5, T)), (0, 0, 5), True, (c, T, B, 1.5, 2.0))
    k1("a focus 3e-10 off the line of the vertices is within the relative tolerance 1e-9 of c = 5", (-3, 0, 0), (3, 0, 0), (5, 3e-10, 0), (0, 1, 0), True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    b_ = math.sqrt(3.0012 ** 2 - 9)
    k1("a focus at c = 1.0004 a (a hair beyond the vertex) is accepted", (-3, 0, 0), (3, 0, 0), (3.0012, 0, 0), (0, 1, 0), True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, b_))
    k1("a focus at c = 0.9996 a (a hair inside the vertex) is refused", (-3, 0, 0), (3, 0, 0), (2.9988, 0, 0), (0, 1, 0), False)
    k1("a focus 0.99e-9 of c off the line of the vertices (4.95e-9, c = 5) is accepted", (-3, 0, 0), (3, 0, 0), (5, 4.95e-9, 0), (0, 1, 0), True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    k1("a focus 1.01e-9 of c off the line of the vertices (5.05e-9, c = 5) is refused", (-3, 0, 0), (3, 0, 0), (5, 5.05e-9, 0), (0, 1, 0), False)
    k1("a focus 1e-7 off the line of the vertices is refused", (-3, 0, 0), (3, 0, 0), (5, 1e-7, 0), (0, 1, 0), False)
    k1("a focus at the vertex (c = a) is refused", (-3, 0, 0), (3, 0, 0), (3, 0, 0), (0, 1, 0), False)
    k1("a focus inside the vertices is refused", (-3, 0, 0), (3, 0, 0), (2, 0, 0), (0, 1, 0), False)
    k1("a focus off the line of the vertices is refused", (-3, 0, 0), (3, 0, 0), (5, 1, 0), (0, 1, 0), False)
    k1("coincident vertices are refused", (1, 1, 1), (1, 1, 1), (5, 1, 1), (0, 1, 0), False)
    k1("a side hint parallel to the axis is refused", (-3, 0, 0), (3, 0, 0), (5, 0, 0), (2, 0, 0), False)
    # kind 2: coefficients x^2/A - y^2/B = 1
    def k2(label, ctr, tdir, hint, A, Bc, ok=True, expect=None):
        cases.append((label, 2, ctr, tdir, (0, 0, 0), hint, A, Bc, ok, expect))
    k2("x^2/9 - y^2/16 = 1 about the origin", (0, 0, 0), (1, 0, 0), (0, 1, 0), 9.0, 16.0, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 3.0, 4.0))
    k2("a shifted centre and a non-unit transverse direction", (2, -1, 0.5), (0, 5, 0), (1, 0, 0), 2.25, 6.25, True, ((2, -1, 0.5), (0, 1, 0), (1, 0, 0), 1.5, 2.5))
    k2("the in-plane hint is made perpendicular", (0, 0, 0), (0, 0, 2), (3, 4, 1), 1.0, 4.0, True, ((0, 0, 0), (0, 0, 1), (0.6, 0.8, 0), 1.0, 2.0))
    k2("coefficients below 1: x^2/0.25 - y^2/0.36 = 1", (0, 0, 0), (1, 0, 0), (0, 1, 0), 0.25, 0.36, True, ((0, 0, 0), (1, 0, 0), (0, 1, 0), 0.5, 0.6))
    k2("coefficient A zero is refused", (0, 0, 0), (1, 0, 0), (0, 1, 0), 0.0, 16.0, False)
    k2("a negative coefficient B is refused", (0, 0, 0), (1, 0, 0), (0, 1, 0), 9.0, -16.0, False)
    k2("a zero transverse direction is refused", (0, 0, 0), (0, 0, 0), (0, 1, 0), 9.0, 16.0, False)
    k2("a hint parallel to the transverse direction is refused", (0, 0, 0), (1, 0, 0), (-4, 0, 0), 9.0, 16.0, False)
    k2("a negative coefficient A is refused", (0, 0, 0), (1, 0, 0), (0, 1, 0), -9.0, 16.0, False)
    k2("a zero coefficient B is refused", (0, 0, 0), (1, 0, 0), (0, 1, 0), 9.0, 0.0, False)

    O = (0.0, 0.0, 0.0)
    X, Y = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
    hyp_arc_case("branch +1 to r = 1 on the x axis frame", O, X, Y, 3.0, 4.0, 1, 1.0)
    hyp_arc_case("branch -1 to r = 1 mirrors it", O, X, Y, 3.0, 4.0, -1, 1.0)
    hyp_arc_case("a small arc r = 0.25", O, X, Y, 3.0, 4.0, 1, 0.25)
    hyp_arc_case("a long arc r = 3 (the weights reach cosh 3)", O, X, Y, 3.0, 4.0, 1, 3.0)
    hyp_arc_case("tilted frame in space, branch -1, r = 0.7", c, T, B, 1.5, 2.0, -1, 0.7)
    hyp_arc_case("r = 50 is the largest accepted", O, X, Y, 3.0, 4.0, 1, 50.0)
    hyp_arc_case("r just above 50 is refused", O, X, Y, 3.0, 4.0, 1, 50.0001, ok=False)
    hyp_arc_case("r = 0 is refused", O, X, Y, 3.0, 4.0, 1, 0.0, ok=False)
    hyp_arc_case("a negative r is refused", O, X, Y, 3.0, 4.0, 1, -1.0, ok=False)
    hyp_arc_case("branch 0 is refused", O, X, Y, 3.0, 4.0, 0, 1.0, ok=False)
    hyp_arc_case("branch 2 is refused", O, X, Y, 3.0, 4.0, 2, 1.0, ok=False)
    hyp_arc_case("branch -2 is refused", O, X, Y, 3.0, 4.0, -2, 1.0, ok=False)
    return cases


# ---------------------------------------------------------------------------------------------------------------- 3. meeting lines
def meet(a0, a1, b0, b1, tol):
    da, db = sub(a1, a0), sub(b1, b0)
    n = cross(da, db)
    nn = dot(n, n)
    if not (dot(da, da) > 0 and dot(db, db) > 0) or not (nn > 1e-24 * dot(da, da) * dot(db, db)):
        return None
    w = sub(b0, a0)
    s = dot(cross(w, db), n) / nn
    t = dot(cross(w, da), n) / nn
    pa, pb = add3(a0, mul(s, da)), add3(b0, mul(t, db))
    if dist(pa, pb) > tol:
        return None
    pt = mul(0.5, add3(pa, pb))
    ma = 0 if dist(a0, pt) <= dist(a1, pt) else 1
    mb = 0 if dist(b0, pt) <= dist(b1, pt) else 1
    na = [pt if ma == 0 else a0, pt if ma == 1 else a1]
    nb = [pt if mb == 0 else b0, pt if mb == 1 else b1]
    return pt, na, nb, ma, mb


def meet_cases():
    out = []

    def add(label, a0, a1, b0, b1, tol):
        out.append((label, a0, a1, b0, b1, tol, meet(a0, a1, b0, b1, tol)))
    add("two lines that cross: both ends nearer the crossing move onto it (trim)", (0, 0, 0), (4, 0, 0), (2, -3, 0), (2, 3, 0), 1e-9)
    add("extend the first line to a perpendicular that stops short of it", (0, 0, 0), (2, 0, 0), (5, -2, 0), (5, 2, 0), 1e-9)
    add("both extended to the corner of an L", (0, 0, 0), (3, 0, 0), (5, 1, 0), (5, 4, 0), 1e-9)
    add("both lines extended backwards past their start points", (4, 0, 0), (6, 0, 0), (-1, 5, 0), (-1, 2, 0), 1e-9)
    add("a line ending exactly on the other keeps that end; the other line is trimmed to start there", (0, 0, 0), (3, 3, 0), (0, 3, 0), (6, 3, 0), 1e-9)
    add("equal distance to both ends moves the start end (tie)", (-2, 0, 0), (2, 0, 0), (0, 5, 0), (0, 9, 0), 1e-9)
    add("equal distance on the second line moves its start end", (0, 0, 0), (0, 4, 0), (-3, 2, 0), (3, 2, 0), 1e-9)
    add("lines in space that cross", (0, 0, 0), (2, 2, 2), (0, 0, 4), (4, 4, 0), 1e-9)
    add("skew lines 0.5 apart meet at the midpoint of their closest points", (0, 0, 0), (4, 0, 0), (2, -2, 0.5), (2, 2, 0.5), 0.5)
    add("skew lines a hair farther apart than the tolerance do not meet", (0, 0, 0), (4, 0, 0), (2, -2, 0.5), (2, 2, 0.5), 0.499999)
    add("parallel lines do not meet", (0, 0, 0), (4, 0, 0), (0, 1, 0), (4, 1, 0), 10.0)
    add("lines on one line (overlapping) do not meet", (0, 0, 0), (4, 0, 0), (2, 0, 0), (9, 0, 0), 10.0)
    add("directions at a relative cross product of 2e-12 still meet (far away)", (0, 0, 0), (3, 0, 0), (0, 1, 0), (2, 1 - 4e-12, 0), 1.0)
    add("directions at a relative cross product of 5e-13 are treated as parallel", (0, 0, 0), (3, 0, 0), (0, 1, 0), (2, 1 - 1e-12, 0), 1.0)
    # relative cross product r = |da x db| / (|da| |db|) = |dy| / 2 here (da = (3,0,0), db = (2,dy,0)); the threshold is 1e-12
    add("directions at a relative cross product of 1.001e-12 (just above the threshold) meet", (0, 0, 0), (3, 0, 0), (0, 1, 0), (2, 1 - 2.002e-12, 0), 1.0)
    add("directions at a relative cross product of 0.999e-12 (just below the threshold) are treated as parallel", (0, 0, 0), (3, 0, 0), (0, 1, 0), (2, 1 - 1.998e-12, 0), 1.0)
    add("a zero-length first line does not meet", (1, 1, 1), (1, 1, 1), (0, 0, 0), (4, 4, 4), 10.0)
    add("a zero-length second line does not meet", (0, 0, 0), (4, 4, 4), (1, 1, 1), (1, 1, 1), 10.0)
    add("steep long lines with a large coordinate offset", (100, 200, 300), (100, 200, 310), (95, 205, 307), (105, 195, 307), 1e-9)
    return out


# ---------------------------------------------------------------------------------------------------------------- 4/5. NURBS
def de_boor_rational(p, knots, cps, ws, t):
    """Evaluates a rational B-spline of degree p on the ON-style knot vector (len = n + p - 1) by the Cox-de Boor recursion."""
    n = len(cps)
    full = [knots[0]] + list(knots) + [knots[-1]]  # standard knot vector of length n + p + 1

    if t >= full[-1]:
        t = math.nextafter(full[-1], -math.inf)

    def basis(i, k, x):
        if k == 0:
            return 1.0 if full[i] <= x < full[i + 1] else 0.0
        a = 0.0
        if full[i + k] != full[i]:
            a = (x - full[i]) / (full[i + k] - full[i]) * basis(i, k - 1, x)
        b = 0.0
        if full[i + k + 1] != full[i + 1]:
            b = (full[i + k + 1] - x) / (full[i + k + 1] - full[i + 1]) * basis(i + 1, k - 1, x)
        return a + b
    nb = [basis(i, p, t) for i in range(n)]
    den = sum(b * w for b, w in zip(nb, ws))
    return tuple(sum(b * w * c[k] for b, w, c in zip(nb, ws, cps)) / den for k in range(3))


NURBS = []  # (label, degree, cps, ws, knots)


def nurbs_defs():
    d = []
    d.append(("degree 1 line of two points (the fewest control points a curve has)", 1, [(1, 2, 3), (4, 6, 3)], [1, 1], [0, 1]))
    d.append(("degree 1 polyline of four points", 1, [(0, 0, 0), (2, 0, 1), (2, 3, 1), (-1, 3, 4)], [1, 1, 1, 1], [0, 1, 2, 3]))
    d.append(("degree 2 non-rational clamped, two spans", 2, [(0, 0, 0), (1, 2, 0), (3, 2, 1), (4, 0, 2)], [1, 1, 1, 1], [0, 0, 1, 2, 2]))
    d.append(("degree 3 non-rational clamped single span (a cubic Bezier)", 3, [(0, 0, 0), (1, 3, 1), (3, 3, 2), (4, 0, 0)], [1, 1, 1, 1], [0, 0, 0, 1, 1, 1]))
    d.append(("degree 3 clamped with an interior knot at 1 of 3", 3, [(0, 0, 0), (1, 2, 1), (2, 3, 0), (4, 3, 1), (5, 1, 2), (6, 0, 0)], [1] * 6, [0, 0, 0, 1, 2, 3, 3, 3]))
    d.append(("degree 2 rational (a quarter circle of radius 2: weights 1, sqrt(2)/2, 1)", 2, [(2, 0, 0), (2, 2, 0), (0, 2, 0)], [1.0, math.sqrt(0.5), 1.0], [0, 0, 1, 1]))
    d.append(("degree 3 rational with unequal weights and a non-uniform knot", 3, [(0, 0, 0), (1, 2, 0), (3, 3, 1), (4, 1, 2), (6, 0, 1)], [1.0, 2.0, 0.5, 3.0, 1.0], [0, 0, 0, 0.25, 1, 1, 1]))
    d.append(("degree 2 non-rational clamped at the start only (the last Greville point is outside the domain)", 2, [(0, 0, 0), (1, 1, 0), (2, 0, 0), (3, 1, 0), (4, 0, 0)], [1] * 5, [0, 0, 1, 2, 3, 4]))
    d.append(("degree 2 non-rational on a knot vector that is not clamped (Greville points outside the domain)", 2, [(0, 0, 0), (1, 1, 0), (2, 0, 0), (3, 1, 0), (4, 0, 0)], [1] * 5, [0, 1, 2, 3, 4, 5]))
    d.append(("degree 2 clamped except that the last Greville abscissa is 2e-12 above the end of the domain", 2, [(0, 0, 0), (1, 1, 0), (2, 0, 0), (3, 1, 0), (4, 0, 0)], [1] * 5, [0, 0, 1, 2, 3, 3 + 4e-12]))
    d.append(("degree 2 clamped except that the first Greville abscissa is 2e-12 below the start of the domain", 2, [(0, 0, 0), (1, 1, 0), (2, 0, 0), (3, 1, 0), (4, 0, 0)], [1] * 5, [-4e-12, 0, 1, 2, 3, 3]))
    return d


def greville_cases():
    out = []
    for label, p, cps, ws, kn in nurbs_defs():
        n = len(cps)
        g = [sum(kn[i:i + p]) / p for i in range(n)]
        dom = (kn[p - 1], kn[n - 1])
        ok = all(dom[0] <= x <= dom[1] for x in g)
        pts = [de_boor_rational(p, kn, cps, ws, x) for x in g] if ok else []
        out.append((label, p, cps, ws, kn, ok, g, pts))
    return out


PLANES = [
    ("the XY plane through the origin", (0, 0, 0), (0, 0, 1)),
    ("the plane z = 2 with a non-unit normal", (7, -3, 2), (0, 0, 4)),
    ("a tilted plane through the origin with normal (1,1,1)", (0, 0, 0), (1, 1, 1)),
    ("the plane x = -1.5 (normal -x)", (-1.5, 4, 4), (-2, 0, 0)),
    ("a plane with normal (3,0,4) through (1,1,1)", (1, 1, 1), (3, 0, 4)),
]


def project_pt(p, o, n):
    nn = norm(n)
    u = mul(1 / nn, n)
    d = dot(sub(p, o), u)
    return sub(p, mul(d, u))


def proj_cases():
    out = []
    defs = nurbs_defs()
    pick = [1, 2, 5, 6, 4]
    for k, di in enumerate(pick):
        label, p, cps, ws, kn = defs[di]
        pl = PLANES[k % len(PLANES)]
        pcps = [project_pt(c, pl[1], pl[2]) for c in cps]
        dom = (kn[p - 1], kn[len(cps) - 1])
        ts = [dom[0] + (dom[1] - dom[0]) * q for q in (0.0, 0.125, 0.5, 0.8, 1.0)]
        samples = []
        for t in ts:
            pt = de_boor_rational(p, kn, cps, ws, t)
            exp = project_pt(pt, pl[1], pl[2])
            # independent check of the projected curve: evaluating the projected control polygon gives the same point
            alt = de_boor_rational(p, kn, pcps, ws, t)
            assert dist(exp, alt) < 1e-9, (label, t)
            samples.append((t, exp))
        out.append(("%s projected on %s" % (label, pl[0]), p, cps, ws, kn, pl[1], pl[2], pcps, samples))
    # a curve already in the plane stays; a curve with its control polygon perpendicular collapses to a point
    out.append(("a curve already lying in the plane does not move", 2, [(0, 0, 3), (1, 2, 3), (3, 2, 3)], [1, 1, 1], [0, 0, 1, 1], (0, 0, 3), (0, 0, 1),
                [(0, 0, 3), (1, 2, 3), (3, 2, 3)], [(0.5, rat_bezier2([(0, 0, 3), (1, 2, 3), (3, 2, 3)], [1, 1, 1], 0.5))]))
    return out


# ---------------------------------------------------------------------------------------------------------------- 6. chains
def chain_cases():
    out = []

    def add(label, segs, tol):
        n = len(segs)
        adj = [[] for _ in range(n)]
        for i in range(n):
            for j in range(i + 1, n):
                if any(dist(p, q) <= tol for p in segs[i] for q in segs[j]):
                    adj[i].append(j)
                    adj[j].append(i)
        seen, chains = set(), []
        for i in range(n):
            if i in seen:
                continue
            comp, queue = [], [i]
            seen.add(i)
            while queue:
                x = queue.pop(0)
                comp.append(x)
                for y in adj[x]:
                    if y not in seen:
                        seen.add(y)
                        queue.append(y)
            chains.append(sorted(comp))
        chains.sort(key=lambda c: c[0])
        out.append((label, segs, tol, chains))
    add("three segments end to end in order", [((0, 0, 0), (1, 0, 0)), ((1, 0, 0), (2, 1, 0)), ((2, 1, 0), (3, 1, 0))], 1e-9)
    add("the same chain with segments listed out of order and reversed", [((2, 1, 0), (3, 1, 0)), ((1, 0, 0), (0, 0, 0)), ((2, 1, 0), (1, 0, 0))], 1e-9)
    add("two separate chains and a loose segment", [((0, 0, 0), (1, 0, 0)), ((10, 0, 0), (11, 0, 0)), ((1, 0, 0), (1, 1, 0)), ((11, 0, 0), (11, 5, 0)), ((50, 50, 50), (51, 50, 50))], 1e-9)
    add("an end touching the interior of another curve is not end to end", [((0, 0, 0), (4, 0, 0)), ((2, 0, 0), (2, 3, 0))], 1e-9)
    add("ends exactly the tolerance apart touch", [((0, 0, 0), (1, 0, 0)), ((1.5, 0, 0), (2, 0, 0))], 0.5)
    add("ends a hair farther than the tolerance do not touch", [((0, 0, 0), (1, 0, 0)), ((1.5, 0, 0), (2, 0, 0))], 0.499999)
    add("start to start exactly the tolerance apart touch", [((0, 0, 0), (-1, 0, 0)), ((0.5, 0, 0), (2, 0, 0))], 0.5)
    add("start to end exactly the tolerance apart touch", [((0, 0, 0), (-1, 0, 0)), ((2, 0, 0), (0.5, 0, 0))], 0.5)
    add("end to end exactly the tolerance apart touch", [((-1, 0, 0), (0, 0, 0)), ((2, 0, 0), (0.5, 0, 0))], 0.5)
    add("a third curve touching the first two at their common point does not hide a fourth", [((0, 0, 0), (1, 0, 0)), ((1, 0, 0), (2, 0, 0)), ((1, 0, 0), (1, 1, 0)), ((2, 0, 0), (3, 0, 0))], 1e-9)
    add("three curves meeting at one point form one chain", [((0, 0, 0), (1, 1, 1)), ((1, 1, 1), (2, 0, 0)), ((1, 1, 1), (1, 5, 1))], 1e-9)
    add("a closed loop of three segments", [((0, 0, 0), (2, 0, 0)), ((2, 0, 0), (1, 2, 0)), ((1, 2, 0), (0, 0, 0))], 1e-9)
    add("a chain joined only through its middle member", [((0, 0, 0), (1, 0, 0)), ((5, 5, 5), (6, 5, 5)), ((1, 0, 0), (5, 5, 5)), ((20, 0, 0), (21, 0, 0))], 1e-9)
    add("start of one at the start of another", [((3, 3, 3), (4, 4, 4)), ((3, 3, 3), (0, 9, 0))], 1e-9)
    add("no curves", [], 1e-9)
    add("a single curve", [((0, 0, 0), (1, 1, 1))], 1e-9)
    add("order of chains follows the smallest member (second chain starts at index 1)", [((0, 0, 0), (1, 0, 0)), ((7, 7, 7), (8, 7, 7)), ((8, 7, 7), (9, 9, 9)), ((1, 0, 0), (1, 1, 0))], 1e-9)
    return out


# ---------------------------------------------------------------------------------------------------------------- 7. curve length
def length_cases():
    out = []

    def add(label, deg, cps, ws):
        val = math.fsum(dist(cps[i], cps[i + 1]) for i in range(len(cps) - 1)) if deg == 1 else 0.0
        out.append((label, deg, cps, ws, deg == 1, val))
    add("a single straight piece 3-4-5", 1, [(0, 0, 0), (3, 4, 0)], [1, 1])
    add("a polyline of three pieces in space", 1, [(0, 0, 0), (1, 2, 2), (1, 2, 5), (5, 5, 5)], [1, 1, 1, 1])
    add("a closed rectangle polyline 6 x 8 has length 28", 1, [(0, 0, 0), (6, 0, 0), (6, 8, 0), (0, 8, 0), (0, 0, 0)], [1] * 5)
    add("weights do not change the length of a polyline", 1, [(0, 0, 0), (3, 0, 0), (3, 4, 0)], [1.0, 5.0, 0.25])
    add("the reversed polyline has the same length", 1, [(3, 4, 0), (3, 0, 0), (0, 0, 0)], [1, 1, 1])
    add("a repeated point adds nothing", 1, [(0, 0, 0), (0, 0, 0), (0, 3, 4)], [1, 1, 1])
    add("a long polyline far from the origin", 1, [(1000, 2000, 3000), (1003, 2004, 3000), (1003, 2004, 3012), (1000, 2000, 3012)], [1] * 4)
    add("a quadratic curve is not a polyline and gets no value here", 2, [(0, 0, 0), (1, 1, 0), (2, 0, 0)], [1, 1, 1])
    add("a cubic curve is not a polyline and gets no value here", 3, [(0, 0, 0), (1, 1, 0), (2, 1, 0), (3, 0, 0)], [1, 1, 1, 1])
    return out


# ---------------------------------------------------------------------------------------------------------------- 8. polygon
def poly_cases():
    out = []
    O = (Fr(0), Fr(0), Fr(0))

    def planar(label, pts2, origin, u, v, tol=1e-9, ok=True, dropclose=False, extra=None):
        """pts2: (x, y) in the frame (origin, u, v), all Fractions or ints; returns the case with exact area and centroid."""
        P = []
        for x, y in pts2:
            P.append(tuple(origin[k] + x * u[k] + y * v[k] for k in range(3)))
        n = len(pts2)
        a2 = sum(pts2[i][0] * pts2[(i + 1) % n][1] - pts2[(i + 1) % n][0] * pts2[i][1] for i in range(n))
        area = abs(a2) / 2
        cx = sum((pts2[i][0] + pts2[(i + 1) % n][0]) * (pts2[i][0] * pts2[(i + 1) % n][1] - pts2[(i + 1) % n][0] * pts2[i][1]) for i in range(n)) / (3 * a2)
        cy = sum((pts2[i][1] + pts2[(i + 1) % n][1]) * (pts2[i][0] * pts2[(i + 1) % n][1] - pts2[(i + 1) % n][0] * pts2[i][1]) for i in range(n)) / (3 * a2)
        cen = tuple(origin[k] + cx * u[k] + cy * v[k] for k in range(3))
        pts = [tuple(float(c) for c in p) for p in P]
        if dropclose:
            pts.append(pts[0])
        out.append((label, pts, tol, ok, float(area), tuple(float(c) for c in cen)))

    ux, vy = (Fr(1), Fr(0), Fr(0)), (Fr(0), Fr(1), Fr(0))
    sq = [(0, 0), (4, 0), (4, 3), (0, 3)]
    planar("a 4 x 3 rectangle in the XY plane", sq, O, ux, vy)
    planar("the same rectangle clockwise has the same area and centroid", list(reversed(sq)), O, ux, vy)
    planar("the rectangle with its first vertex repeated at the end", sq, O, ux, vy, dropclose=True)
    planar("a right triangle", [(0, 0), (6, 0), (0, 3)], O, ux, vy)
    planar("a concave L shape (area 12, centroid off the middle)", [(0, 0), (4, 0), (4, 1), (1, 1), (1, 4), (0, 4)], O, ux, vy)
    planar("a polygon far from the origin", [(1000, 1000), (1006, 1000), (1006, 1004), (1000, 1004)], O, ux, vy)
    u2, v2 = (Fr(3, 5), Fr(0), Fr(4, 5)), (Fr(0), Fr(1), Fr(0))
    planar("a 4 x 3 rectangle in a plane tilted by the 3-4-5 rotation", sq, (Fr(1), Fr(2), Fr(3)), u2, v2)
    u3, v3 = (Fr(2, 3), Fr(1, 3), Fr(2, 3)), (Fr(-1, 3), Fr(2, 3) * 0 - Fr(2, 3), Fr(2, 3))
    # (2,1,2)/3 and (-1,-2,2)/3 are orthonormal: 2*-1 + 1*-2 + 2*2 = 0, and both have length 1
    planar("an L shape in a plane through the 2-1-2 / -1-2-2 frame", [(0, 0), (4, 0), (4, 1), (1, 1), (1, 4), (0, 4)], (Fr(0), Fr(1), Fr(-2)), u3, v3)
    planar("a small square of area 0.25", [(0, 0), (Fr(1, 2), 0), (Fr(1, 2), Fr(1, 2)), (0, Fr(1, 2))], O, ux, vy)
    # a skew quadrilateral whose plane distances differ between the first and the second vertex as the reference
    xy = [(0.0, 0.0), (4.0, 0.0), (5.0, 2.0), (2.0, 4.0), (-1.0, 2.0)]
    for zs in ((0.0, 0.0, 0.0, 0.5, 0.0), (0.0, 0.3, 0.0, 0.8, 0.1), (0.2, 0.0, 0.6, 0.0, 0.4), (0.0, 0.9, 0.2, 0.1, 0.5)):
        sk = [(x, y, z) for (x, y), z in zip(xy, zs)]
        nrm = (0.0, 0.0, 0.0)
        for i in range(1, len(sk) - 1):
            nrm = add3(nrm, mul(0.5, cross(sub(sk[i], sk[0]), sub(sk[i + 1], sk[0]))))
        area = norm(nrm)
        unit = mul(1 / area, nrm)
        d0 = max(abs(dot(sub(q, sk[0]), unit)) for q in sk)
        d1 = max(abs(dot(sub(q, sk[1]), unit)) for q in sk)
        if abs(d0 - d1) > 1e-3 * d0:
            break
    assert abs(d0 - d1) > 1e-3 * d0, (d0, d1)
    wsum = (0.0, 0.0, 0.0)
    for i in range(1, len(sk) - 1):
        u, v = sub(sk[i], sk[0]), sub(sk[i + 1], sk[0])
        sgn = dot(mul(0.5, cross(u, v)), unit)
        wsum = add3(wsum, mul(sgn / 3.0, add3(u, v)))
    cen = add3(sk[0], mul(1 / area, wsum))
    out.append(("a skew quadrilateral accepted at a tolerance 0.01 percent above its largest plane distance", sk, d0 * 1.0001, True, area, cen))
    out.append(("the same quadrilateral refused at a tolerance 0.01 percent below its largest plane distance", sk, d0 * 0.9999, False, None, None))
    # a skew quadrilateral over the 4 x 3 rectangle: corners alternately 0.25 above and below z = 0; its normal sum is exactly (0,0,12) and
    # every vertex lies at most 0.5 from the plane through the first vertex (z = 0.25); the fan triangles project to 6 each, their
    # centroids are (8/3, 1, 1/12) and (4/3, 2, 1/12), the area-weighted mean is (2, 1.5, 1/12)
    lift = [(0.0, 0.0, 0.25), (4.0, 0.0, -0.25), (4.0, 3.0, 0.25), (0.0, 3.0, -0.25)]
    out.append(("a skew quadrilateral whose vertices are at most 0.5 off the plane is accepted with tolerance 0.5", lift, 0.5, True, 12.0, (2.0, 1.5, 1.0 / 12.0)))
    out.append(("the same quadrilateral with tolerance 0.4999 is refused", lift, 0.4999, False, None, None))
    out.append(("collinear points have no area", [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0), (2.0, 2.0, 2.0)], 1e-9, False, None, None))
    out.append(("two points are not a polygon", [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0)], 1e-9, False, None, None))
    out.append(("a triangle whose last point repeats the first is two points", [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0), (0.0, 0.0, 0.0)], 1e-9, False, None, None))
    out.append(("no points", [], 1e-9, False, None, None))
    return out


# ---------------------------------------------------------------------------------------------------------------- 9. mesh volume
def mesh_cases():
    out = []

    def add(label, verts, faces, expect=None):
        # exact volume by the divergence theorem in Fractions, quads split along the first diagonal as the definition says
        tri = []
        for fc in faces:
            if len(fc) == 3:
                tri.append(fc)
            else:
                tri.append((fc[0], fc[1], fc[2]))
                tri.append((fc[0], fc[2], fc[3]))
        vol = Fr(0)
        for a, b, c in tri:
            A, B, C = [tuple(Fr(str(x)) for x in verts[i]) for i in (a, b, c)]
            vol += (A[0] * (B[1] * C[2] - B[2] * C[1]) - A[1] * (B[0] * C[2] - B[2] * C[0]) + A[2] * (B[0] * C[1] - B[1] * C[0])) / 6
        if expect is not None:
            assert vol == Fr(str(expect)), (label, vol, expect)
        if any(len(fc) == 4 for fc in faces) and label.startswith("one non-planar"):
            # the other diagonal gives a different volume (the four points are not in a plane), so the case pins the choice
            fc = faces[0]

            def tv(i, j, k):
                A, B, C = [tuple(Fr(str(x)) for x in verts[t]) for t in (i, j, k)]
                return (A[0] * (B[1] * C[2] - B[2] * C[1]) - A[1] * (B[0] * C[2] - B[2] * C[0]) + A[2] * (B[0] * C[1] - B[1] * C[0])) / 6
            alt = tv(fc[0], fc[1], fc[3]) + tv(fc[1], fc[2], fc[3])
            assert alt != vol and abs(alt - vol) > Fr(1, 10), (alt, vol)
        out.append((label, verts, faces, float(vol)))

    def box(x0, y0, z0, x1, y1, z1):
        v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        return v

    quads = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    tris = []
    for q in quads:
        tris.append((q[0], q[1], q[2]))
        tris.append((q[0], q[2], q[3]))
    add("a 2 x 3 x 4 box of triangles", box(0, 0, 0, 2, 3, 4), tris, 24)
    add("the same box of six quads", box(0, 0, 0, 2, 3, 4), quads, 24)
    add("the box with every face flipped has negative volume", box(0, 0, 0, 2, 3, 4), [tuple(reversed(t)) for t in tris], -24)
    add("the box moved away from the origin has the same volume", box(100, -50, 20, 102, -47, 24), tris, 24)
    add("the box straddling the origin", box(-1, -1.5, -2, 1, 1.5, 2), quads, 24)
    add("a tetrahedron (1/6 of the determinant)", [(0, 0, 0), (2, 0, 0), (0, 3, 0), (0, 0, 6)], [(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)], 6)
    add("a tetrahedron away from the origin", [(10, 0, 0), (12, 0, 0), (10, 3, 0), (10, 0, 6)], [(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)], 6)
    add("a mix of triangle faces and one quad (the top)", box(0, 0, 0, 2, 3, 4), tris[:2] + tris[4:] + [quads[1]], 24)
    add("a half-unit box (coordinates exact in single precision)", box(0, 0, 0, 0.5, 0.5, 0.5), quads, 0.125)
    nq = [(1, 0, 1), (2, 3, 0), (0, 4, 2), (-1, 1, 5)]
    add("one non-planar quad is split along its first diagonal (vertices 0 and 2): the sum of two tetrahedra", nq, [(0, 1, 2, 3)])
    add("an open mesh (one face of the box) has the volume the sum of its tetrahedra gives", box(0, 0, 0, 2, 3, 4), [(4, 5, 6, 7)])
    add("an empty mesh has volume 0", [(0, 0, 0)], [])
    return out


# ---------------------------------------------------------------------------------------------------------------- emit
def emit():
    L = []
    L.append("// GENERATED by tools/xo/family_harness/gen_rhinogeom.py - do not edit; regenerate with the script.")
    L.append("// Expected values come from Python mathematics (exact Fractions, Bernstein and Cox-de Boor forms, breadth-first search), not from the C++ under test.")
    L.append("#pragma once")
    L.append('#include "../fam_rhinogeom_types.h"')
    L.append("namespace fam_rhinogeom {")
    dc = dp_cases()
    L.append("inline const std::vector<DpCase>& DpCases() { static const std::vector<DpCase> v = {")
    for label, pts, tol, kept, last in dc:
        L.append("  {%s, {%s}, %s, %s, %s}," % (S(label), ", ".join("{%s, %s}" % (f(x), f(y)) for x, y in pts), f(tol), ilist(kept), ilist(last)))
    L.append("}; return v; }")

    hc = build_tables()
    L.append("inline const std::vector<HypBuildCase>& HypBuildCases() { static const std::vector<HypBuildCase> v = {")
    for label, kind, a1, a2, a3, hint, ca, cb, ok, ex in hc:
        if ok:
            c, T, B, a, b = ex
            exs = "{%s, %s, %s, %s, %s}" % (v3(c), v3(T), v3(B), f(a), f(b))
        else:
            exs = "{{0,0,0},{0,0,0},{0,0,0},0,0}"
        L.append("  {%s, %d, %s, %s, %s, %s, %s, %s, %s, %s}," % (S(label), kind, v3(a1), v3(a2), v3(a3), v3(hint), f(ca), f(cb), "true" if ok else "false", exs))
    L.append("}; return v; }")
    L.append("inline const std::vector<HypArcCase>& HypArcCases() { static const std::vector<HypArcCase> v = {")
    for label, c, T, B, a, b, branch, r, ok, cps, ws, samples, f1, f2 in HYP_ARCS:
        L.append("  {%s, {%s, %s, %s, %s, %s}, %d, %s, %s, %s, %s, %s, %s, %s}," % (
            S(label), v3(c), v3(T), v3(B), f(a), f(b), branch, f(r), "true" if ok else "false", vlist(cps), dlist(ws),
            "{" + ", ".join("{%s, %s}" % (f(t), v3(p)) for t, p in samples) + "}", v3(f1), v3(f2)))
    L.append("}; return v; }")

    L.append("inline const std::vector<MeetCase>& MeetCases() { static const std::vector<MeetCase> v = {")
    for label, a0, a1, b0, b1, tol, res in meet_cases():
        if res:
            pt, na, nb, ma, mb = res
            r = "true, %s, %s, %s, %s, %s, %d, %d" % (v3(pt), v3(na[0]), v3(na[1]), v3(nb[0]), v3(nb[1]), ma, mb)
        else:
            z = "{0,0,0}"
            r = "false, %s, %s, %s, %s, %s, -1, -1" % (z, z, z, z, z)
        L.append("  {%s, %s, %s, %s, %s, %s, %s}," % (S(label), v3(a0), v3(a1), v3(b0), v3(b1), f(tol), r))
    L.append("}; return v; }")

    L.append("inline const std::vector<GrevilleCase>& GrevilleCases() { static const std::vector<GrevilleCase> v = {")
    for label, p, cps, ws, kn, ok, g, pts in greville_cases():
        L.append("  {%s, %d, %s, %s, %s, %s, %s, %s}," % (S(label), p, vlist(cps), dlist(ws), dlist(kn), "true" if ok else "false", dlist(g), vlist(pts)))
    L.append("}; return v; }")

    L.append("inline const std::vector<ProjectCase>& ProjectCases() { static const std::vector<ProjectCase> v = {")
    for label, p, cps, ws, kn, o, n, pcps, samples in proj_cases():
        L.append("  {%s, %d, %s, %s, %s, %s, %s, %s, %s}," % (S(label), p, vlist(cps), dlist(ws), dlist(kn), v3(o), v3(n), vlist(pcps),
                                                              "{" + ", ".join("{%s, %s}" % (f(t), v3(q)) for t, q in samples) + "}"))
    L.append("}; return v; }")

    L.append("inline const std::vector<ChainCase>& ChainCases() { static const std::vector<ChainCase> v = {")
    for label, segs, tol, chains in chain_cases():
        L.append("  {%s, {%s}, %s, {%s}}," % (S(label), ", ".join("{%s, %s}" % (v3(a), v3(b)) for a, b in segs), f(tol), ", ".join(ilist(c) for c in chains)))
    L.append("}; return v; }")

    L.append("inline const std::vector<LengthCase>& LengthCases() { static const std::vector<LengthCase> v = {")
    for label, deg, cps, ws, ok, val in length_cases():
        L.append("  {%s, %d, %s, %s, %s, %s}," % (S(label), deg, vlist(cps), dlist(ws), "true" if ok else "false", f(val)))
    L.append("}; return v; }")

    L.append("inline const std::vector<PolygonCase>& PolygonCases() { static const std::vector<PolygonCase> v = {")
    for label, pts, tol, ok, area, cen in poly_cases():
        L.append("  {%s, %s, %s, %s, %s, %s}," % (S(label), vlist(pts), f(tol), "true" if ok else "false", f(area if area is not None else 0.0), v3(cen if cen else (0, 0, 0))))
    L.append("}; return v; }")

    L.append("inline const std::vector<MeshVolumeCase>& MeshVolumeCases() { static const std::vector<MeshVolumeCase> v = {")
    for label, verts, faces, vol in mesh_cases():
        L.append("  {%s, %s, {%s}, %s}," % (S(label), vlist([tuple(float(c) for c in p) for p in verts]), ", ".join(ilist(fc) for fc in faces), f(vol)))
    L.append("}; return v; }")
    L.append("}  // namespace fam_rhinogeom")
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "w").write("\n".join(L) + "\n")
    print("wrote", OUT, "dp", len(dc), "hyp", len(hc), len(HYP_ARCS), "meet", len(meet_cases()), "greville", len(greville_cases()),
          "proj", len(proj_cases()), "chain", len(chain_cases()), "length", len(length_cases()), "poly", len(poly_cases()), "mesh", len(mesh_cases()))


if __name__ == "__main__":
    emit()
