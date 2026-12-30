#!/usr/bin/env python3
"""Generator of the census28 family (AutoCAD 2D geometry rows): regular polygons, donuts, area and distance measures, region mass properties, ALIGN point pairs,
polyline bulge arcs and the drawing units display. Python 3.9, standard library only. The oracle is written here from plane geometry (closed forms, exact rational
arithmetic where the inputs allow, the moments of simple shapes combined by superposition) and never calls the kernel.

    python3 tools/xo/family_harness/gen_census28.py          writes the three outputs
    python3 tools/xo/family_harness/gen_census28.py --check  fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_census28_data.h, dino8-kernel/tests/extra/fam_census28_tests.cpp, tools/xo/family_harness/census28_rows.json.
"""
import json
import math
import os
import sys
from fractions import Fraction as F

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_census28_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_census28_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "census28_rows.json")
PI = math.pi
TOL = 1e-9

tables = {}  # name -> list of (clause, label, a, want, tol)


def add(table, clause, label, a, want, tol=TOL):
    tables.setdefault(table, []).append((clause, label, [float(x) for x in a], [float(x) for x in want], tol))


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 1. Regular polygons: a = [sides, cx, cy, radius, inscribed, start_deg]; want = [count, side, apothem, circumradius, first x, first y, second x, second y, last x, last y]
POLYSIDES_SETTING = 7  # the test sets the polygon-sides variable to this before the cases run; 0 sides means "the current setting"


def polygon(table, clause, label, n, cx, cy, r, ins, start):
    a_in = [n, cx, cy, r, ins, start]
    if n == 0:
        n = POLYSIDES_SETTING
    if n < 3 or n > 1024 or not r > 0:
        add(table, clause, label, a_in, [0] * 10)
        return
    R = r if ins else r / math.cos(PI / n)
    a0 = math.radians(start) + (0 if ins else PI / n)
    v = [(cx + R * math.cos(a0 + 2 * PI * k / n), cy + R * math.sin(a0 + 2 * PI * k / n)) for k in (0, 1, n - 1)]
    side = 2 * R * math.sin(PI / n)
    apo = R * math.cos(PI / n)
    add(table, clause, label, a_in, [n, side, apo, R, v[0][0], v[0][1], v[1][0], v[1][1], v[2][0], v[2][1]])


polygon("polygon", "c1", "inscribed hexagon R10 at (0,30): side equals the radius", 6, 0, 30, 10, 1, 0)
polygon("polygon", "c1", "inscribed triangle R1 start 90", 3, 0, 0, 1, 1, 90)
polygon("polygon", "c1", "inscribed pentagon R7.5 at (2,-3) start 17", 5, 2, -3, 7.5, 1, 17)
polygon("polygon", "c1", "inscribed octagon R4 start 22.5", 8, 0, 0, 4, 1, 22.5)
polygon("polygon", "c1", "inscribed 12-gon R3 at (-5,5)", 12, -5, 5, 3, 1, 0)
polygon("polygon", "c2", "circumscribed hexagon R10: apothem equals the radius", 6, 0, 0, 10, 0, 0)
polygon("polygon", "c2", "circumscribed square R1: corners at (1,1)", 4, 0, 0, 1, 0, 0)
polygon("polygon", "c2", "circumscribed heptagon R2.5 at (1,1) start 33", 7, 1, 1, 2.5, 0, 33)
polygon("polygon", "c2", "circumscribed triangle R5", 3, 0, 0, 5, 0, 0)
polygon("polygon", "c3", "3 sides accepted", 3, 0, 0, 2, 1, 0)
polygon("polygon", "c3", "1024 sides accepted", 1024, 0, 0, 100, 1, 0)
polygon("polygon", "c3", "1024 sides circumscribed accepted", 1024, 3, -2, 50, 0, 5)
polygon("polygon", "c3", "2 sides refused", 2, 0, 0, 1, 1, 0)
polygon("polygon", "c3", "1025 sides refused", 1025, 0, 0, 1, 1, 0)
polygon("polygon", "c3", "negative sides refused", -3, 0, 0, 1, 1, 0)
polygon("polygon", "c3", "zero radius refused", 6, 0, 0, 0, 1, 0)
polygon("polygon", "c3", "negative radius refused", 6, 0, 0, -2, 0, 0)
polygon("polygon", "c3", "a tiny radius is accepted", 5, 1, 1, 1e-6, 1, 0)
polygon("polygon", "c3", "0 sides takes the current setting of the sides variable (set to 7)", 0, 2, 3, 5, 1, 10)
polygon("polygon", "c3", "0 sides circumscribed takes the setting too", 0, 0, 0, 2, 0, 0)
polygon("polygon", "c3", "1 side is refused, it is not the setting", 1, 0, 0, 5, 1, 0)
polygon("polygon", "c3", "an explicit 4 does not use the setting", 4, 0, 0, 5, 1, 0)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 2. Donuts: a = [inside, outside, centres...]; want = [ok, rings, rc, width, area, solid]
def donut(clause, label, i, o, centres, cls=0):
    """want = [ok, rings, middle radius, width, area, solid, refusal class]; classes: 1 outside not a positive number, 2 negative inside, 3 inside not smaller, 4 no centre (0 = not pinned)"""
    a = [i, o] + [c for p in centres for c in p]
    if not (math.isfinite(i) and math.isfinite(o)) or not (o > 0) or i < 0 or not i < o or not centres:
        add("donut", clause, label, a, [0, 0, 0, 0, 0, 0, cls])
        return
    rc = (i + o) / 4.0
    w = (o - i) / 2.0
    area = PI * (o * o - i * i) / 4.0  # closed form of the ring between the two diameters
    add("donut", clause, label, a, [1, len(centres), rc, w, area, 1 if i == 0 else 0, 0])


donut("c1", "ID 2 OD 6 at the origin", 2, 6, [(0, 0)])
donut("c1", "ID 1 OD 5 at (3,4)", 1, 5, [(3, 4)])
donut("c1", "ID 0.5 OD 10 at (-2,7)", 0.5, 10, [(-2, 7)])
donut("c2", "ID 0 gives a solid disc", 0, 8, [(1, 1)])
donut("c2", "ID 0 OD 3", 0, 3, [(-4, 2)])
donut("c3", "three centres give three rings in order", 2, 6, [(0, 0), (10, 0), (10, 10)])
donut("c3", "two centres", 4, 5, [(-1.5, 2.5), (7, -3)])
donut("c4", "inside larger than outside refused", 6, 2, [(0, 0)], 3)
donut("c4", "inside equal to outside refused", 3, 3, [(0, 0)], 3)
donut("c4", "negative inside refused", -1, 5, [(0, 0)], 2)
donut("c4", "zero outside refused", 0, 0, [(0, 0)], 1)
donut("c4", "no centre refused", 2, 6, [], 4)
donut("c4", "negative outside refused", 1, -4, [(0, 0)], 1)
donut("c4", "an infinite outside diameter is refused", 1, float("inf"), [(0, 0)], 1)
donut("c4", "an outside diameter that is not a number is refused", 1, float("nan"), [(0, 0)], 1)
donut("c4", "an inside diameter that is not a number is refused", float("nan"), 5, [(0, 0)])
donut("c4", "an infinite inside diameter is refused", float("inf"), 5, [(0, 0)])
donut("c4", "outside 0.8 is accepted (the smallest sizes are not refused)", 0.2, 0.8, [(1, 1)])
donut("c4", "a tiny donut is accepted", 0, 1e-3, [(0, 0)])


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 3. Distances, polygon, circle and region measures (exact rational arithmetic for the polygon sums)
def fr(x):
    return F(x)  # exact binary value of the double


def poly_exact(pts):
    """area, perimeter, centroid of a polygon by the triangle fan from the first vertex (cross products of edge vectors); None when degenerate"""
    n = len(pts)
    if n < 3:
        return None
    p0 = [fr(c) for c in pts[0]]
    A = F(0)
    cx = F(0)
    cy = F(0)
    for k in range(1, n - 1):
        p1 = [fr(c) for c in pts[k]]
        p2 = [fr(c) for c in pts[k + 1]]
        t = ((p1[0] - p0[0]) * (p2[1] - p0[1]) - (p2[0] - p0[0]) * (p1[1] - p0[1])) / 2
        A += t
        cx += t * (p0[0] + p1[0] + p2[0]) / 3
        cy += t * (p0[1] + p1[1] + p2[1]) / 3
    if abs(2 * A) < F(1e-14):  # the measure refuses a doubled area below 1e-14
        return None
    per = sum(math.hypot(float(pts[k][0] - pts[(k + 1) % n][0]), float(pts[k][1] - pts[(k + 1) % n][1])) for k in range(n))
    return float(abs(A)), per, float(cx / A), float(cy / A)


def measure_poly(table, clause, label, pts):
    r = poly_exact(pts)
    a = [len(pts)] + [c for p in pts for c in p]
    if r is None:
        add(table, clause, label, a, [0, 0, 0, 0, 0])
    else:
        add(table, clause, label, a, [1, r[0], r[1], r[2], r[3]])


def measure_dist(table, clause, label, p, q):
    add(table, clause, label, [p[0], p[1], q[0], q[1]], [math.hypot(q[0] - p[0], q[1] - p[1])])


def region(table, clause, label, outer, islands):
    a = [len(outer)] + [c for p in outer for c in p]
    for isl in islands:
        a += [len(isl)] + [c for p in isl for c in p]
    o = poly_exact(outer)
    isls = [poly_exact(i) for i in islands]
    if o is None or any(i is None for i in isls):
        add(table, clause, label, a, [0] * 5)
        return
    A = o[0] - sum(i[0] for i in isls)
    if not A > 0:
        add(table, clause, label, a, [0] * 5)
        return
    per = o[1] + sum(i[1] for i in isls)
    mx = o[0] * o[2] - sum(i[0] * i[2] for i in isls)
    my = o[0] * o[3] - sum(i[0] * i[3] for i in isls)
    add(table, clause, label, a, [1, A, per, mx / A, my / A])


measure_dist("dist", "c1", "3-4-5", (0, 0), (3, 4))
measure_dist("dist", "c1", "zero distance", (1, 1), (1, 1))
measure_dist("dist", "c1", "negative coordinates", (-2, 5), (4, -3))
measure_dist("dist", "c1", "horizontal", (-1.5, 2), (6.5, 2))
measure_dist("dist", "c1", "vertical", (3, -4), (3, 9))
measure_poly("poly", "c2", "2x2 square", [(0, 0), (2, 0), (2, 2), (0, 2)])
measure_poly("poly", "c2", "2x2 square clockwise", [(0, 0), (0, 2), (2, 2), (2, 0)])
measure_poly("poly", "c2", "10x6 rectangle at an offset", [(5, 5), (15, 5), (15, 11), (5, 11)])
measure_poly("poly", "c2", "right triangle 3-4-5", [(0, 0), (3, 0), (0, 4)])
measure_poly("poly", "c2", "L shape counter-clockwise", [(0, 0), (4, 0), (4, 1), (1, 1), (1, 3), (0, 3)])
measure_poly("poly", "c2", "L shape clockwise", [(0, 0), (0, 3), (1, 3), (1, 1), (4, 1), (4, 0)])
measure_poly("poly", "c2", "irregular pentagon", [(0, 0), (6, 1), (7, 5), (3, 8), (-1, 4)])
measure_poly("poly", "c2", "far from the origin", [(1000, 2000), (1004, 2000), (1004, 2003), (1000, 2003)])
add("circle", "c3", "r 2.5 at (1,2)", [1, 2, 2.5], [PI * 2.5 ** 2, 2 * PI * 2.5, 1, 2])
add("circle", "c3", "unit circle", [0, 0, 1], [PI, 2 * PI, 0, 0])
add("circle", "c3", "r 10 at (-3,4)", [-3, 4, 10], [PI * 100, 20 * PI, -3, 4])
region("region", "c4", "10x10 square with a 2x4 hole", [(0, 0), (10, 0), (10, 10), (0, 10)], [[(1, 1), (3, 1), (3, 5), (1, 5)]])
region("region", "c4", "square with two holes", [(0, 0), (10, 0), (10, 10), (0, 10)], [[(1, 1), (3, 1), (3, 3), (1, 3)], [(6, 6), (9, 6), (9, 9), (6, 9)]])
region("region", "c4", "a hole as large as the outer loop refused", [(0, 0), (4, 0), (4, 4), (0, 4)], [[(0, 0), (4, 0), (4, 4), (0, 4)]])
region("region", "c4", "a hole larger than the outer loop refused", [(0, 0), (2, 0), (2, 2), (0, 2)], [[(-1, -1), (5, -1), (5, 5), (-1, 5)]])
region("region", "c4", "a unit square with a half-size hole: area 0.75 is accepted", [(0, 0), (1, 0), (1, 1), (0, 1)], [[(0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75)]])
region("region", "c4", "a collinear outer loop is refused", [(0, 0), (1, 1), (2, 2)], [])
region("region", "c4", "a collinear hole is refused", [(0, 0), (4, 0), (4, 4), (0, 4)], [[(1, 1), (2, 2), (3, 3)]])
region("region", "c4", "a two-point hole is refused", [(0, 0), (4, 0), (4, 4), (0, 4)], [[(1, 1), (2, 2)]])
measure_poly("poly", "c5", "two points refused", [(0, 0), (1, 1)])
measure_poly("poly", "c5", "three collinear points refused", [(0, 0), (1, 1), (3, 3)])
measure_poly("poly", "c5", "one point refused", [(2, 2)])
measure_poly("poly", "c5", "a thin triangle of area 1e-6 is accepted", [(0, 0), (1, 0), (1, 2e-6)])
measure_poly("poly", "c5", "a doubled area of exactly 1e-14 is accepted", [(0, 0), (1, 0), (1, 1e-14)])
measure_poly("poly", "c5", "a doubled area just under 1e-14 is refused", [(0, 0), (1, 0), (1, 9e-15)])
measure_poly("poly", "c5", "a doubled area of 9.99e-15 is refused", [(0, 0), (1, 0), (1, 9.99e-15)])
measure_poly("poly", "c5", "two equal points and a third give no area", [(1, 1), (1, 1), (4, 5)])

# mobile: its own corpus (distances between snapped points, rectangles and other point sequences)
measure_dist("mdist", "c1", "3-4-5 triangle hypotenuse", (0, 0), (3, 4))
measure_dist("mdist", "c1", "5-12-13 triangle hypotenuse", (2, 3), (7, 15))
measure_dist("mdist", "c1", "same point", (4, 4), (4, 4))
measure_dist("mdist", "c1", "diagonal of a unit square", (0, 0), (1, 1))
measure_poly("mpoly", "c2", "rectangle 8x3 from four tapped corners", [(1, 1), (9, 1), (9, 4), (1, 4)])
measure_poly("mpoly", "c2", "rectangle corners tapped clockwise", [(1, 1), (1, 4), (9, 4), (9, 1)])
measure_poly("mpoly", "c2", "unit square", [(0, 0), (1, 0), (1, 1), (0, 1)])
measure_poly("mpoly", "c3", "trapezoid", [(0, 0), (10, 0), (8, 5), (2, 5)])
measure_poly("mpoly", "c3", "triangle 3-4-5", [(0, 0), (3, 0), (3, 4)])
measure_poly("mpoly", "c3", "concave arrow", [(0, 0), (4, 2), (0, 4), (1, 2)])
measure_poly("mpoly", "c4", "two points give no area", [(0, 0), (5, 5)])
measure_poly("mpoly", "c4", "three points on a line give no area", [(0, 0), (2, 0), (7, 0)])


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 4. Region mass properties: shapes as sums of closed-form pieces (area, first and second moments about the origin)
class M:
    def __init__(self, A=0.0, sx=0.0, sy=0.0, sxx=0.0, syy=0.0, sxy=0.0):
        self.A, self.sx, self.sy, self.sxx, self.syy, self.sxy = A, sx, sy, sxx, syy, sxy

    def __add__(s, o):
        return M(s.A + o.A, s.sx + o.sx, s.sy + o.sy, s.sxx + o.sxx, s.syy + o.syy, s.sxy + o.sxy)

    def __sub__(s, o):
        return M(s.A - o.A, s.sx - o.sx, s.sy - o.sy, s.sxx - o.sxx, s.syy - o.syy, s.sxy - o.sxy)

    def __mul__(s, k):
        return M(k * s.A, k * s.sx, k * s.sy, k * s.sxx, k * s.syy, k * s.sxy)

    def rot(s, phi):  # turned about the origin by phi
        c, sn = math.cos(phi), math.sin(phi)
        return M(s.A, c * s.sx - sn * s.sy, sn * s.sx + c * s.sy, c * c * s.sxx - 2 * c * sn * s.sxy + sn * sn * s.syy,
                 sn * sn * s.sxx + 2 * c * sn * s.sxy + c * c * s.syy, c * sn * s.sxx + (c * c - sn * sn) * s.sxy - c * sn * s.syy)

    def at(s, x0, y0):  # the piece, built about the origin, moved by (x0, y0)
        return M(s.A, s.sx + x0 * s.A, s.sy + y0 * s.A, s.sxx + 2 * x0 * s.sx + x0 * x0 * s.A, s.syy + 2 * y0 * s.sy + y0 * y0 * s.A,
                 s.sxy + x0 * s.sy + y0 * s.sx + x0 * y0 * s.A)


def rect(x0, y0, x1, y1):
    return M((x1 - x0) * (y1 - y0), (x1 * x1 - x0 * x0) * (y1 - y0) / 2, (y1 * y1 - y0 * y0) * (x1 - x0) / 2, (x1 ** 3 - x0 ** 3) * (y1 - y0) / 3,
             (y1 ** 3 - y0 ** 3) * (x1 - x0) / 3, (x1 * x1 - x0 * x0) * (y1 * y1 - y0 * y0) / 4)


def disc(cx, cy, r):
    A = PI * r * r
    return M(A, 0, 0, PI * r ** 4 / 4, PI * r ** 4 / 4, 0).at(cx, cy)


def half_disc_right(cx, cy, r):  # the half of the disc with x >= cx
    return M(PI * r * r / 2, 2 * r ** 3 / 3, 0, PI * r ** 4 / 8, PI * r ** 4 / 8, 0).at(cx, cy)


def sector_right(r, alpha):  # the sector from -alpha to +alpha about the +X axis, centre at the origin
    sa, ca = math.sin(alpha), math.cos(alpha)
    return M(r * r * alpha, 2 * r ** 3 * sa / 3, 0, r ** 4 / 4 * (alpha + sa * ca), r ** 4 / 4 * (alpha - sa * ca), 0)


def segment_loops(r, alpha, x0, y0, clockwise, phi=0.0):
    """the circular segment cut by the chord between the angles -alpha and +alpha, moved by (x0, y0): (loop, moments, perimeter)"""
    sa, ca = math.sin(alpha), math.cos(alpha)
    P, Q = (r * ca + x0, -r * sa + y0), (r * ca + x0, r * sa + y0)
    b = math.tan(alpha / 2)
    sgn = 1 if sa * ca > 0 else (-1 if sa * ca < 0 else 0)
    O = (0.0, 0.0)
    m = (sector_right(r, alpha) - tri(O, (r * ca, -r * sa), (r * ca, r * sa)) * sgn).at(x0, y0)
    loop = [(Q[0], Q[1], -b), (P[0], P[1], 0)] if clockwise else [(P[0], P[1], b), (Q[0], Q[1], 0)]
    cp, sp = math.cos(phi), math.sin(phi)  # then the whole shape is turned about the origin by phi
    loop = [(cp * x - sp * y, sp * x + cp * y, bb) for (x, y, bb) in loop]
    return loop, m.rot(phi), 2 * r * sa + 2 * r * alpha


def tri(p, q, r):
    (x1, y1), (x2, y2), (x3, y3) = p, q, r
    A = abs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1)) / 2
    return M(A, A * (x1 + x2 + x3) / 3, A * (y1 + y2 + y3) / 3, A / 6 * (x1 * x1 + x2 * x2 + x3 * x3 + x1 * x2 + x1 * x3 + x2 * x3),
             A / 6 * (y1 * y1 + y2 * y2 + y3 * y3 + y1 * y2 + y1 * y3 + y2 * y3),
             A / 12 * (2 * x1 * y1 + 2 * x2 * y2 + 2 * x3 * y3 + x1 * y2 + x2 * y1 + x1 * y3 + x3 * y1 + x2 * y3 + x3 * y2))


def mass_want(m, per):
    A = m.A
    cx, cy = m.sx / A, m.sy / A
    ix, iy, ixy = m.syy, m.sxx, m.sxy  # Ix = integral of y^2, Iy = integral of x^2
    ixc, iyc, ixyc = ix - A * cy * cy, iy - A * cx * cx, ixy - A * cx * cy
    mid = (ixc + iyc) / 2
    rad = math.sqrt(((ixc - iyc) / 2) ** 2 + ixyc ** 2)
    return [1, A, per, cx, cy, ix, iy, ixy, math.sqrt(ix / A), math.sqrt(iy / A), ixc, iyc, ixyc, math.sqrt(ixc / A), math.sqrt(iyc / A), ixc + iyc, mid + rad, mid - rad]


def loops_a(loops):
    a = [len(loops)]
    for lp in loops:
        a.append(len(lp))
        for (x, y, b) in lp:
            a += [x, y, b]
    return a


def mass(clause, label, loops, m, per):
    add("mass", clause, label, loops_a(loops), mass_want(m, per), 1e-9)


def mass_refused(clause, label, loops):
    add("mass", clause, label, loops_a(loops), [0] * 18, 1e-9)


RECT = lambda x0, y0, x1, y1: [(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 0)]
CIRC = lambda cx, cy, r: [(cx - r, cy, 1), (cx + r, cy, 1)]
mass("c1", "rectangle 4x3 at (1,2)", [RECT(1, 2, 5, 5)], rect(1, 2, 5, 5), 14)
mass("c1", "circle r 2 at (3,-1)", [CIRC(3, -1, 2)], disc(3, -1, 2), 4 * PI)
mass("c1", "right triangle 6-8", [[(0, 0, 0), (6, 0, 0), (0, 8, 0)]], tri((0, 0), (6, 0), (0, 8)), 24)
mass("c1", "D shape: square 2x2 with a half circle on the right side", [[(0, 0, 0), (2, 0, 1), (2, 2, 0), (0, 2, 0)]],
     rect(0, 0, 2, 2) + half_disc_right(2, 1, 1), 6 + PI)
mass("c2", "rectangle 10x2 at (-3,4): moments about the origin axes", [RECT(-3, 4, 7, 6)], rect(-3, 4, 7, 6), 24)
mass("c2", "circle r 1.5 at (2,3)", [CIRC(2, 3, 1.5)], disc(2, 3, 1.5), 3 * PI)
mass("c2", "triangle (1,1) (7,2) (3,6)", [[(1, 1, 0), (7, 2, 0), (3, 6, 0)]], tri((1, 1), (7, 2), (3, 6)),
     math.hypot(6, 1) + math.hypot(4, 4) + math.hypot(2, 5))
mass("c3", "rectangle 6x2 at the origin: centroidal moments, radii, polar and principal", [RECT(0, 0, 6, 2)], rect(0, 0, 6, 2), 16)
mass("c3", "triangle (0,0) (5,0) (1,4): a product of inertia", [[(0, 0, 0), (5, 0, 0), (1, 4, 0)]], tri((0, 0), (5, 0), (1, 4)),
     5 + math.hypot(4, 4) + math.hypot(1, 4))
mass("c3", "D shape about its centroid", [[(0, 0, 0), (2, 0, 1), (2, 2, 0), (0, 2, 0)]], rect(0, 0, 2, 2) + half_disc_right(2, 1, 1), 6 + PI)
mass("c1", "a unit square (sides of length 1 are not skipped)", [RECT(0, 0, 1, 1)], rect(0, 0, 1, 1), 4)
mass("c1", "a small square of area 0.25 given counter-clockwise keeps its positive area", [RECT(2, 2, 2.5, 2.5)], rect(2, 2, 2.5, 2.5), 2)
mass("c1", "a repeated vertex adds nothing", [[(0, 0, 0), (2, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0)]], rect(0, 0, 2, 2), 8)
for (lab, r_, al, x0_, y0_, cw, ph) in [("minor segment of a circle r 3 (half angle 30 degrees) at (2,1)", 3, math.radians(30), 2, 1, False, 0.0),
                                         ("major segment of a circle r 2 (half angle 120 degrees) at (-1,2)", 2, math.radians(120), -1, 2, False, 0.0),
                                         ("semicircle segment r 2 (half angle 90 degrees)", 2, math.radians(90), 0, 0, False, 0.0),
                                         ("clockwise minor segment r 4 (half angle 60 degrees) at (1,-2)", 4, math.radians(60), 1, -2, True, 0.0),
                                         ("clockwise major segment r 1.5 (half angle 150 degrees)", 1.5, math.radians(150), 0, 0, True, 0.0),
                                         ("minor segment r 3 (half angle 30 degrees) turned 35 degrees about the origin", 3, math.radians(30), 2, 1, False, math.radians(35)),
                                         ("major segment r 2 (half angle 120 degrees) turned 140 degrees", 2, math.radians(120), -1, 2, False, math.radians(140)),
                                         ("clockwise minor segment r 4 turned -70 degrees", 4, math.radians(60), 1, -2, True, math.radians(-70)),
                                         ("clockwise major segment r 1.5 turned 215 degrees", 1.5, math.radians(150), 3, 1, True, math.radians(215)),
                                         ("semicircle r 2 turned 100 degrees", 2, math.radians(90), 1, 1, False, math.radians(100))]:
    lp, mm, pp = segment_loops(r_, al, x0_, y0_, cw, ph)
    mass("c7", lab, [lp], mm, pp)
mass("c6", "rectangle given clockwise: every property equals the counter-clockwise one", [list(reversed(RECT(1, 2, 5, 5)))], rect(1, 2, 5, 5), 14)
mass("c6", "triangle given clockwise", [[(1, 1, 0), (3, 6, 0), (7, 2, 0)]], tri((1, 1), (7, 2), (3, 6)), math.hypot(6, 1) + math.hypot(4, 4) + math.hypot(2, 5))
mass("c6", "circle given clockwise", [[(1, 2, -1), (5, 2, -1)]], disc(3, 2, 2), 4 * PI)
mass("c6", "D shape given clockwise", [[(0, 0, 0), (0, 2, 0), (2, 2, -1), (2, 0, 0)]], rect(0, 0, 2, 2) + half_disc_right(2, 1, 1), 6 + PI)
mass("c6", "ring with a clockwise hole and a clockwise outer loop", [list(reversed(RECT(0, 0, 8, 6))), list(reversed(RECT(2, 1, 4, 3)))], rect(0, 0, 8, 6) - rect(2, 1, 4, 3), 36)
mass("c6", "thin sliver 1000 x 1e-8 (area above the flatness limit) is accepted", [RECT(0, 0, 1000, 1e-8)], rect(0, 0, 1000, 1e-8), 2000 + 2e-8)
mass("c4", "ring: circle r 3 with a circle r 1 hole", [CIRC(0, 0, 3), CIRC(0, 0, 1)], disc(0, 0, 3) - disc(0, 0, 1), 8 * PI)
mass("c4", "square 10x10 with an off-centre 2x2 hole", [RECT(0, 0, 10, 10), RECT(1, 2, 3, 4)], rect(0, 0, 10, 10) - rect(1, 2, 3, 4), 48)
mass("c4", "disc r 4 with a rectangular hole", [CIRC(5, 5, 4), RECT(4, 4, 6, 7)], disc(5, 5, 4) - rect(4, 4, 6, 7), 8 * PI + 10)
mass_refused("c5", "a loop of two straight vertices has no area", [[(0, 0, 0), (3, 3, 0)]])
mass_refused("c5", "collinear vertices have no area", [[(0, 0, 0), (1, 1, 0), (2, 2, 0)]])
mass_refused("c5", "a hole larger than the outer loop is refused", [RECT(0, 0, 2, 2), RECT(-5, -5, 5, 5)])
mass_refused("c5", "a hole equal to the outer loop leaves no area", [RECT(0, 0, 2, 2), RECT(0, 0, 2, 2)])
mass_refused("c5", "a collinear hole is refused", [RECT(0, 0, 4, 4), [(1, 1, 0), (2, 2, 0), (3, 3, 0)]])
mass_refused("c5", "a hole of one vertex is refused", [RECT(0, 0, 4, 4), [(1, 1, 0)]])
mass_refused("c5", "a hole with a vertex that is not a number is refused", [RECT(0, 0, 4, 4), [(1, 1, 0), (2, float("nan"), 0), (3, 3, 0)]])
mass_refused("c5", "a hole with an infinite bulge is refused", [RECT(0, 0, 4, 4), [(1, 1, float("inf")), (3, 1, 0), (3, 3, 0)]])
mass_refused("c5", "an outer loop with a vertex that is not a number is refused", [[(0, 0, 0), (float("nan"), 0, 0), (2, 2, 0)]])
mass_refused("c5", "a loop of one vertex is refused", [[(0, 0, 0)]])
mass_refused("c5", "thin sliver 1000 x 1e-9 (area below the flatness limit) is refused", [RECT(0, 0, 1000, 1e-9)])


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 4b. the 24-point rule used for arc sides: a = [k], want = [integral of t^k over [0,1]] for k = 0..47 (a Gauss rule with 24 nodes is exact up to degree 47)
for k in range(0, 48):
    add("gauss", "c8", "the rule integrates t^%d exactly" % k, [k], [1.0 / (k + 1)], 1e-14)
add("gauss", "c8", "the rule has 24 nodes", [-1], [24], 0.0)
add("gauss", "c8", "the nodes lie in (0,1) and the weights are positive", [-2], [1], 0.0)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 5. ALIGN point pairs. a = [n source points, n destination points, scale, src (3n), dst (3n), probes count, probes (3 each)]; want = [ok, mapped probes (3 each)]
def vsub(a, b):
    return [a[i] - b[i] for i in range(3)]


def vadd(a, b):
    return [a[i] + b[i] for i in range(3)]


def vmul(k, a):
    return [k * x for x in a]


def vlen(a):
    return math.sqrt(sum(x * x for x in a))


def rodrigues(axis, ang):
    n = vlen(axis)
    x, y, z = [c / n for c in axis]
    c, s = math.cos(ang), math.sin(ang)
    C = 1 - c
    return [[c + x * x * C, x * y * C - z * s, x * z * C + y * s], [y * x * C + z * s, c + y * y * C, y * z * C - x * s], [z * x * C - y * s, z * y * C + x * s, c + z * z * C]]


def rot(R, v):
    return [sum(R[i][j] * v[j] for j in range(3)) for i in range(3)]


def align_a(src, dst, scale, probes):
    a = [len(src), len(dst), 1 if scale else 0] + [c for p in src for c in p] + [c for p in dst for c in p] + [len(probes)] + [c for p in probes for c in p]
    return a


def align_rigid(clause, label, src, R, shift, probes):
    """three pairs: dst_i = shift + R (src_i - src_0); every probe maps to shift + R (p - src_0)"""
    dst = [vadd(shift, rot(R, vsub(p, src[0]))) for p in src]
    want = [1] + [c for p in probes for c in vadd(shift, rot(R, vsub(p, src[0])))]
    add("align", clause, label, align_a(src, dst, False, probes), want, 1e-9)


def align_two(clause, label, src, dst, scale, probes, tol=1e-9):
    """two pairs: the points on the source edge map onto the destination edge: p = src0 + t u maps to dst0 + (s t) v with s = |ed|/|es| when scaling, else 1"""
    es, ed = vsub(src[1], src[0]), vsub(dst[1], dst[0])
    ls, ld = vlen(es), vlen(ed)
    s = ld / ls if scale else 1.0
    want = [1]
    for p in probes:
        t = sum((p[i] - src[0][i]) * es[i] for i in range(3)) / ls  # the probes lie on the source edge line
        want += vadd(dst[0], vmul(s * t / ld, ed))
    add("align", clause, label, align_a(src, dst, scale, probes), want, tol)


add("align", "c1", "one pair is a translation", align_a([[1, 2, 3]], [[4, -1, 0]], False, [[1, 2, 3], [2, 5, 1], [-3, 0, 7]]),
    [1] + [c for p in [[1, 2, 3], [2, 5, 1], [-3, 0, 7]] for c in vadd(p, [3, -3, -3])], 1e-9)
add("align", "c1", "one pair, source at the origin", align_a([[0, 0, 0]], [[-5, 5, 2]], False, [[1, 1, 1]]), [1, -4, 6, 3], 1e-9)
align_two("c2", "two pairs, no scaling: the edge keeps its length", [[0, 0, 0], [2, 0, 0]], [[1, 1, 0], [1, 5, 0]], False, [[0, 0, 0], [2, 0, 0], [1, 0, 0], [5, 0, 0]])
align_two("c2", "two pairs, no scaling, an edge in space", [[1, 1, 1], [3, 1, 1]], [[0, 0, 0], [0, 0, 7]], False, [[1, 1, 1], [3, 1, 1], [2, 1, 1], [-1, 1, 1]])
align_two("c3", "two pairs with scaling: the edge lands on the destination edge", [[0, 0, 0], [2, 0, 0]], [[1, 1, 0], [1, 5, 0]], True, [[0, 0, 0], [2, 0, 0], [1, 0, 0]])
align_two("c3", "two pairs with scaling, reduced edge", [[1, 1, 1], [5, 1, 1]], [[0, 0, 0], [0, 0, 1]], True, [[1, 1, 1], [5, 1, 1], [3, 1, 1]])
align_two("c3", "two pairs with scaling, enlarged edge in the plane", [[0, 0, 0], [1, 1, 0]], [[3, 3, 3], [5, 5, 3]], True, [[0, 0, 0], [1, 1, 0], [2, 2, 0]])
R1 = rodrigues([1, 2, 3], 0.7)
R2 = rodrigues([0, 0, 1], PI / 2)
R3 = rodrigues([1, 0, 0], -2.1)
align_rigid("c4", "three pairs, a rotation about a skew axis and a shift", [[0, 0, 0], [3, 0, 0], [0, 2, 0]], R1, [5, -2, 4], [[0, 0, 0], [3, 0, 0], [0, 2, 0], [1, 1, 1], [-2, 3, 5]])
align_rigid("c4", "three pairs, a quarter turn about the Z axis", [[1, 1, 0], [4, 1, 0], [1, 3, 0]], R2, [0, 0, 0], [[1, 1, 0], [4, 1, 0], [1, 3, 0], [2, 2, 2]])
align_rigid("c4", "three pairs, a turn about the X axis of a tilted triangle", [[0, 0, 0], [2, 1, 1], [-1, 3, 0]], R3, [1, 1, 1], [[0, 0, 0], [2, 1, 1], [-1, 3, 0], [0.5, 0.5, 0.5]])
R_PI_Z = rodrigues([0, 0, 1], PI)
R_PI_X = rodrigues([1, 0, 0], PI)
R_PI_DIAG = rodrigues([1, -1, 0], PI)  # maps the direction (1,1,0) to its opposite
R_PI_Y = rodrigues([0, 1, 0], PI)
R_ABOUT_EDGE = rodrigues([1, 0, 0], PI / 2)
align_two("c2", "two pairs, opposite edge directions along X", [[0, 0, 0], [2, 0, 0]], [[5, 5, 5], [3, 5, 5]], False, [[0, 0, 0], [2, 0, 0], [1, 0, 0]])
align_two("c2", "two pairs, opposite edge directions along Y", [[0, 0, 0], [0, 3, 0]], [[1, 1, 1], [1, -2, 1]], False, [[0, 0, 0], [0, 3, 0], [0, 1, 0]])
align_two("c2", "two pairs, opposite edge directions along Z", [[0, 0, 0], [0, 0, 4]], [[0, 0, 9], [0, 0, 5]], False, [[0, 0, 0], [0, 0, 4], [0, 0, 2]])
align_two("c2", "two pairs, opposite edge directions along a diagonal", [[0, 0, 0], [1, 1, 0]], [[3, 3, 0], [2, 2, 0]], False, [[0, 0, 0], [1, 1, 0], [0.5, 0.5, 0]])
align_two("c3", "two pairs with scaling, opposite directions", [[0, 0, 0], [2, 0, 0]], [[0, 0, 0], [-6, 0, 0]], True, [[0, 0, 0], [2, 0, 0], [1, 0, 0]])
align_two("c2", "two pairs, the same direction: only a shift", [[1, 2, 3], [4, 2, 3]], [[0, 0, 0], [3, 0, 0]], False, [[1, 2, 3], [4, 2, 3], [2, 2, 3]])
align_rigid("c4", "three pairs, a half turn about the Z axis (edge direction reversed)", [[0, 0, 0], [3, 0, 0], [0, 2, 0]], R_PI_Z, [1, 1, 1], [[0, 0, 0], [3, 0, 0], [0, 2, 0], [1, 1, 1]])
align_rigid("c4", "three pairs, a half turn about the X axis with the edge along Y", [[0, 0, 0], [0, 3, 0], [0, 0, 2]], R_PI_X, [0, 0, 0], [[0, 0, 0], [0, 3, 0], [0, 0, 2], [1, 2, 3]])
align_rigid("c4", "three pairs, a half turn about a diagonal axis with the edge along (1,1,0)", [[0, 0, 0], [1, 1, 0], [0, 0, 1]], R_PI_DIAG, [2, 0, 0], [[0, 0, 0], [1, 1, 0], [0, 0, 1], [0.5, 0.5, 0.5]])
align_rigid("c4", "three pairs, a half turn about Y with the edge along Z", [[0, 0, 0], [0, 0, 2], [1, 0, 0]], R_PI_Y, [0, 0, 0], [[0, 0, 0], [0, 0, 2], [1, 0, 0], [1, 1, 1]])
align_rigid("c4", "three pairs, equal edge directions, the plane turned a quarter turn about the edge", [[0, 0, 0], [3, 0, 0], [1, 2, 0]], R_ABOUT_EDGE, [4, 4, 4], [[0, 0, 0], [3, 0, 0], [1, 2, 0], [2, 1, 1]])
align_rigid("c4", "three pairs, identity motion", [[0, 0, 0], [3, 0, 0], [1, 2, 0]], rodrigues([0, 0, 1], 0.0), [0, 0, 0], [[0, 0, 0], [3, 0, 0], [1, 2, 0], [2, 1, 1]])
add("align", "c5", "a source edge of length 2e-12 is accepted", align_a([[0, 0, 0], [2e-12, 0, 0]], [[0, 0, 0], [1, 0, 0]], False, []), [1], 1e-9)
add("align", "c5", "a source edge of length 5e-13 is refused", align_a([[0, 0, 0], [5e-13, 0, 0]], [[0, 0, 0], [1, 0, 0]], False, []), [0], 1e-9)
add("align", "c5", "a destination edge of length 2e-12 is accepted", align_a([[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [0, 2e-12, 0]], False, []), [1], 1e-9)
add("align", "c5", "a destination edge of length 5e-13 is refused", align_a([[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [0, 5e-13, 0]], False, []), [0], 1e-9)
add("align", "c5", "a third source point 2e-9 off the edge line is accepted", align_a([[0, 0, 0], [1, 0, 0], [0.5, 2e-9, 0]], [[0, 0, 0], [1, 0, 0], [0, 1, 0]], False, []), [1], 1e-9)
add("align", "c5", "a third source point 5e-10 off the edge line is refused", align_a([[0, 0, 0], [1, 0, 0], [0.5, 5e-10, 0]], [[0, 0, 0], [1, 0, 0], [0, 1, 0]], False, []), [0], 1e-9)
add("align", "c5", "a third destination point 2e-9 off the edge line is accepted", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [1, 0, 0], [0.5, 2e-9, 0]], False, []), [1], 1e-9)
add("align", "c5", "a third destination point 5e-10 off the edge line is refused", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [1, 0, 0], [0.5, 5e-10, 0]], False, []), [0], 1e-9)
add("align", "c5", "two source points with three destination points are refused", align_a([[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [1, 0, 0], [0, 1, 0]], False, []), [0], 1e-9)
add("align", "c5", "three source points with two destination points are refused", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [1, 0, 0]], False, []), [0], 1e-9)
align_rigid("c4", "three pairs, generic points and a generic turn", [[1, 2, 3], [4, -1, 2], [-2, 3, 5]], rodrigues([2, -1, 1], 1.3), [-3, 2, 7], [[1, 2, 3], [4, -1, 2], [-2, 3, 5], [0.5, -2, 4], [7, 1, -3]])
align_rigid("c4", "three pairs, a second generic turn about a nearly vertical axis", [[-1, 4, 2], [3, 3, -2], [0, -2, 6]], rodrigues([0.1, 0.2, 1], -2.4), [5, -5, 5], [[-1, 4, 2], [3, 3, -2], [0, -2, 6], [2, 2, 2], [-4, 0, 1]])
align_rigid("c4", "three pairs, a turn about a nearly horizontal axis", [[2, 0, 1], [2, 5, 1], [-3, 2, 4]], rodrigues([1, 0.3, -0.2], 0.9), [0, 1, -1], [[2, 0, 1], [2, 5, 1], [-3, 2, 4], [1, 1, 1], [3, -2, 0]])
align_rigid("c4", "three pairs, source edge along Z", [[1, 1, 1], [1, 1, 4], [3, 2, 1]], rodrigues([1, 1, 1], 2.0), [-2, 0, 3], [[1, 1, 1], [1, 1, 4], [3, 2, 1], [0, 0, 0], [2, 3, 4]])
align_two("c2", "two pairs, edges 1e-10 radian apart: the turn is still made", [[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [1, 1e-10, 0]], False, [[0, 0, 0], [1000, 0, 0]], 1e-13)
align_two("c2", "two pairs, edges 1e-6 radian apart", [[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [1, 1e-6, 0]], False, [[0, 0, 0], [1000, 0, 0]], 1e-13)
add("align", "c5", "four distinct pairs are refused", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]], [[0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]], False, []), [0], 1e-9)
add("align", "c5", "a source edge of length exactly 1e-12 is refused", align_a([[0, 0, 0], [1e-12, 0, 0]], [[0, 0, 0], [1, 0, 0]], False, []), [0], 1e-9)
add("align", "c5", "a destination edge of length exactly 1e-12 is refused", align_a([[0, 0, 0], [1, 0, 0]], [[0, 0, 0], [0, 1e-12, 0]], False, []), [0], 1e-9)
add("align", "c5", "a third source point 8e-9 off an edge of length 4 is accepted", align_a([[0, 0, 0], [4, 0, 0], [2, 8e-9, 0]], [[0, 0, 0], [4, 0, 0], [0, 1, 0]], False, []), [1], 1e-9)
add("align", "c5", "a third source point 1e-9 off an edge of length 4 is refused", align_a([[0, 0, 0], [4, 0, 0], [2, 1e-9, 0]], [[0, 0, 0], [4, 0, 0], [0, 1, 0]], False, []), [0], 1e-9)
add("align", "c5", "a third destination point 8e-9 off an edge of length 4 is accepted", align_a([[0, 0, 0], [4, 0, 0], [0, 1, 0]], [[0, 0, 0], [4, 0, 0], [2, 8e-9, 0]], False, []), [1], 1e-9)
add("align", "c5", "a third destination point 1e-9 off an edge of length 4 is refused", align_a([[0, 0, 0], [4, 0, 0], [0, 1, 0]], [[0, 0, 0], [4, 0, 0], [2, 1e-9, 0]], False, []), [0], 1e-9)
add("align", "c5", "no pair is refused", align_a([], [], False, []), [0], 1e-9)
add("align", "c5", "four pairs are refused", align_a([[0, 0, 0]] * 4, [[1, 1, 1]] * 4, False, []), [0], 1e-9)
add("align", "c5", "scaling with one pair is refused", align_a([[0, 0, 0]], [[1, 1, 1]], True, []), [0], 1e-9)
add("align", "c5", "scaling with three pairs is refused", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [1, 0, 0], [0, 1, 0]], True, []), [0], 1e-9)
add("align", "c5", "coincident source points are refused", align_a([[1, 1, 1], [1, 1, 1]], [[0, 0, 0], [1, 0, 0]], False, []), [0], 1e-9)
add("align", "c5", "coincident destination points are refused", align_a([[0, 0, 0], [1, 0, 0]], [[2, 2, 2], [2, 2, 2]], False, []), [0], 1e-9)
add("align", "c5", "three collinear source points are refused", align_a([[0, 0, 0], [1, 0, 0], [3, 0, 0]], [[0, 0, 0], [1, 0, 0], [0, 1, 0]], False, []), [0], 1e-9)
add("align", "c5", "three collinear destination points are refused", align_a([[0, 0, 0], [1, 0, 0], [0, 1, 0]], [[0, 0, 0], [1, 1, 1], [2, 2, 2]], False, []), [0], 1e-9)
add("align", "c5", "two pairs with a very short but valid edge are accepted", align_a([[0, 0, 0], [1e-6, 0, 0]], [[1, 1, 1], [1, 1 + 1e-6, 1]], False, []), [1], 1e-9)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 6. Polyline bulge arcs: a = [px, py, qx, qy, bulge]; want = [radius, cx, cy, start_deg, end_deg, sweep_deg]; the bulge is tan(included angle / 4)
def bulge(clause, label, p, q, ang_deg):
    theta = math.radians(ang_deg)  # signed included angle, positive counter-clockwise
    b = math.tan(theta / 4)
    chord = math.hypot(q[0] - p[0], q[1] - p[1])
    r = chord / (2 * math.sin(abs(theta) / 2))
    mx, my = (p[0] + q[0]) / 2, (p[1] + q[1]) / 2
    lx, ly = -(q[1] - p[1]) / chord, (q[0] - p[0]) / chord
    d = (1 if theta > 0 else -1) * r * math.cos(abs(theta) / 2)  # signed distance of the centre to the left of p -> q
    c = (mx + d * lx, my + d * ly)
    ap = wrap360(math.degrees(math.atan2(p[1] - c[1], p[0] - c[0])))
    aq = wrap360(math.degrees(math.atan2(q[1] - c[1], q[0] - c[0])))
    s, e = (ap, aq) if theta > 0 else (aq, ap)
    add("bulge", clause, label, [p[0], p[1], q[0], q[1], b], [r, c[0], c[1], s, e, abs(ang_deg)], 1e-9)


def bulge_raw(clause, label, p, q, b, start=None, end=None):
    """a case given by its bulge; the exact start or end angle (known from exact rational arithmetic on the centre) may be pinned"""
    theta = 4 * math.atan(b)
    chord = math.hypot(q[0] - p[0], q[1] - p[1])
    r = chord / (2 * math.sin(abs(theta) / 2))
    mx, my = (p[0] + q[0]) / 2, (p[1] + q[1]) / 2
    k = (1 - b * b) / (4 * b)
    c = (mx - k * (q[1] - p[1]), my + k * (q[0] - p[0]))
    ap = wrap360(math.degrees(math.atan2(p[1] - c[1], p[0] - c[0])))
    aq = wrap360(math.degrees(math.atan2(q[1] - c[1], q[0] - c[0])))
    s, e = (ap, aq) if b > 0 else (aq, ap)
    s = s if start is None else start
    e = e if end is None else end
    add("bulge", clause, label, [p[0], p[1], q[0], q[1], b], [r, c[0], c[1], s, e, math.degrees(abs(theta))], 1e-9)


def wrap360(x):
    # the angle in [0, 360): Python's % gives exactly 360.0 for a tiny negative input, which is folded to 0 here
    x = x % 360
    return 0.0 if x >= 360 else x


bulge("c1", "90 degrees counter-clockwise, bulge tan(22.5)", (0, 0), (2, 0), 90)
bulge("c1", "60 degrees, chord equals the radius", (1, 1), (1, 4), 60)
bulge("c1", "120 degrees over a slanted chord", (-2, 3), (4, 1), 120)
bulge("c1", "45 degrees", (0, 0), (0, 5), 45)
bulge("c2", "half circle: bulge 1, radius is half the chord, centre at the chord midpoint", (0, 0), (6, 0), 180)
bulge("c2", "a major arc of 270 degrees: the centre lies on the right of the chord", (0, 0), (4, 0), 270)
bulge("c2", "a major arc of 200 degrees on a slanted chord", (1, 2), (-3, 5), 200)
bulge("c2", "half circle whose start point lies exactly to the right of the centre (start angle 0)", (5, 0), (-3, 0), 180)
bulge("c1", "start angle of half a degree: no wrap", (10 * math.cos(math.radians(0.5)), 10 * math.sin(math.radians(0.5))), (10 * math.cos(math.radians(90.5)), 10 * math.sin(math.radians(90.5))), 90)
bulge("c3", "clockwise arc ending exactly to the right of the centre", (0, 4), (4, 0), -90)
bulge("c3", "clockwise 90 degrees: negative bulge, counter-clockwise start and end swap", (0, 0), (2, 0), -90)
bulge("c3", "clockwise 150 degrees", (3, -1), (5, 4), -150)
bulge("c3", "clockwise half circle", (0, 0), (0, 8), -180)
bulge_raw("c1", "start point exactly right of the centre (bulge 0.8): the start angle is 0, never 360", (3, 0), (5 / 3, 0.3), 0.8, start=0.0)
bulge_raw("c1", "end point exactly right of the centre (bulge 0.5): the end angle is 0, never 360", (8 / 3, 0), (10 / 3, 0.5), 0.5, end=0.0)
bulge("c3", "clockwise 300 degrees", (2, 2), (-1, 0), -300)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 6b. the unit settings: a = [which setter, value]; want = [accepted]. 0 LUNITS 1..5, 1 LUPREC 0..8, 2 AUNITS 0..4, 3 AUPREC 0..8, 4 ANGDIR 0..1, 5 UNITMODE 0..1, 6 ANGBASE any finite number
for which, lo, hi in [(0, 1, 5), (1, 0, 8), (2, 0, 4), (3, 0, 8), (4, 0, 1), (5, 0, 1)]:
    name = ["LUNITS", "LUPREC", "AUNITS", "AUPREC", "ANGDIR", "UNITMODE"][which]
    for v in [lo - 1, lo, lo + 1 if hi > lo else lo, hi - 1 if hi > lo else hi, hi, hi + 1]:
        add("usetters", "c7", "%s set to %d" % (name, v), [which, v], [1 if lo <= v <= hi else 0], 0.0)
add("usetters", "c7", "ANGBASE 0 accepted", [6, 0.0], [1], 0.0)
add("usetters", "c7", "ANGBASE 1.5 accepted", [6, 1.5], [1], 0.0)
add("usetters", "c7", "ANGBASE not a number refused", [6, float("nan")], [0], 0.0)
add("usetters", "c7", "ANGBASE infinite refused", [6, float("inf")], [0], 0.0)
add("usetters", "c7", "ANGBASE minus infinite refused", [6, float("-inf")], [0], 0.0)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# 7. Drawing units display (own table of the formats). Case: lunits, luprec, aunits, auprec, angdir, unitmode, angbase_deg, is_angle, value (a length or an angle in degrees), want text
units_tables = {}


def uadd(table, clause, label, text, **kw):
    d = dict(lunits=2, luprec=4, aunits=0, auprec=0, angdir=0, unitmode=0, angbase=0.0, is_angle=0)
    d.update(kw)
    units_tables.setdefault(table, []).append((clause, label, d, text))


def round_half_up(x):
    return int(math.floor(x + 0.5))


def fmt_len(v, lunits, prec, unitmode):
    a = abs(v)
    sign = "-" if v < 0 else ""
    if lunits == 1:
        return "%.*E" % (prec, v)
    if lunits == 2:
        s = "%.*f" % (prec, v)
        return ("%.*f" % (prec, 0.0)) if float(s) == 0 else s
    if lunits == 3:
        feet = int(math.floor(a / 12.0))
        inch = a - 12.0 * feet
        sc = 10 ** prec
        inch = round_half_up(inch * sc) / sc
        if inch >= 12.0:
            feet += 1
            inch -= 12.0
        return "%s%d'%s%.*f\"" % (sign, feet, "" if unitmode else "-", prec, inch)
    den = 1 << prec
    n = round_half_up(a * den)
    whole, rem = divmod(n, den)
    fr_ = ""
    if rem:
        g = math.gcd(rem, den)
        fr_ = "%d/%d" % (rem // g, den // g)
    if lunits == 4:
        feet, inch = divmod(whole, 12)
        s = "%s%d'%s%d" % (sign, feet, "" if unitmode else "-", inch)
        if fr_:
            s += ("-" if unitmode else " ") + fr_
        return s + '"'
    if not fr_:
        return sign + str(whole)
    if whole == 0:
        return sign + fr_
    return sign + str(whole) + ("-" if unitmode else " ") + fr_


def dms(deg, prec):
    a = abs(deg)
    if prec <= 0:
        return "%dd" % round_half_up(a)
    if prec <= 2:
        tm = round_half_up(a * 60)
        return "%dd%d'" % (tm // 60, tm % 60)
    q = 0 if prec <= 4 else min(prec - 4, 6)
    sc = 10 ** q
    ts = round_half_up(a * 3600 * sc)
    d, rest = divmod(ts, 3600 * sc)
    m, srest = divmod(rest, 60 * sc)
    return "%dd%d'%.*f\"" % (d, m, q, srest / sc)


def fmt_ang(deg, aunits, prec, angdir, unitmode, angbase):
    d = deg - angbase
    if angdir:
        d = -d
    d = d % 360.0
    if aunits == 0:
        s = "%.*f" % (prec, d)
        return ("%.*f" % (prec, 0.0)) if float(s) >= 360 else s
    if aunits == 1:
        s = dms(d, prec)
        return dms(0, prec) if s.startswith("360d") else s
    if aunits == 2:
        s = "%.*f" % (prec, d * 400 / 360)
        return ("%.*f" % (prec, 0.0) if float(s) >= 400 else s) + "g"
    if aunits == 3:
        return "%.*f" % (prec, math.radians(d)) + "r"
    eps = 1e-9
    if d < eps or d > 360 - eps:
        return "E"
    if abs(d - 90) < eps:
        return "N"
    if abs(d - 180) < eps:
        return "W"
    if abs(d - 270) < eps:
        return "S"
    if d < 90:
        ns, ew, th = "N", "E", 90 - d
    elif d < 180:
        ns, ew, th = "N", "W", d - 90
    elif d < 270:
        ns, ew, th = "S", "W", 270 - d
    else:
        ns, ew, th = "S", "E", d - 270
    sp = "" if unitmode else " "
    return ns + sp + dms(th, prec) + sp + ew


def ulen(table, clause, label, v, lunits, prec, unitmode=0):
    uadd(table, clause, label, fmt_len(v, lunits, prec, unitmode), lunits=lunits, luprec=prec, unitmode=unitmode, value=v)


def uang(table, clause, label, deg, aunits, prec, angdir=0, unitmode=0, angbase=0.0):
    uadd(table, clause, label, fmt_ang(deg, aunits, prec, angdir, unitmode, angbase), aunits=aunits, auprec=prec, angdir=angdir, unitmode=unitmode, angbase=angbase, is_angle=1, value=deg)


# WEB-0100: architectural length and degrees-minutes-seconds angle of created objects
ulen("web", "c1", "10.5 architectural 1/16: 0'-10 1/2\"", 10.5, 4, 4)
ulen("web", "c1", "10.5 architectural 1/2", 10.5, 4, 1)
ulen("web", "c1", "37.3125 architectural 1/16", 37.3125, 4, 4)
ulen("web", "c1", "12 inches is one foot", 12.0, 4, 4)
ulen("web", "c1", "negative architectural", -10.5, 4, 4)
ulen("web", "c1", "a whole inch shows no fraction", 7.0, 4, 4)
ulen("web", "c1", "rounding to the nearest sixteenth carries into the next inch", 11.97, 4, 4)
ulen("web", "c1", "exactly half a step rounds away from zero", 0.03125, 4, 4)
uang("web", "c2", "30.5 degrees in degrees minutes seconds, 4 digits", 30.5, 1, 4)
uang("web", "c2", "45 degrees whole", 45.0, 1, 0)
uang("web", "c2", "12.3456 degrees, 6 digits (seconds with 2 decimals)", 12.3456, 1, 6)
uang("web", "c2", "minutes only at precision 2", 12.3456, 1, 2)
uang("web", "c2", "precision 1 shows minutes: 12.5 degrees is 12d30'", 12.5, 1, 1)
uang("web", "c2", "precision 1 rounds the minutes: 12.3456 degrees", 12.3456, 1, 1)
uang("web", "c2", "precision 3 shows whole seconds: 12.5 degrees is 12d30'0\"", 12.5, 1, 3)
uang("web", "c2", "precision 3 rounds the seconds: 12.3456 degrees", 12.3456, 1, 3)
uang("web", "c2", "359.9999 degrees rounds to a full turn and shows zero", 359.9999, 1, 0)
ulen("web", "c3", "the same 10.5 at 1/16 and at 1/2 differ", 10.5, 4, 3)
ulen("web", "c3", "precision 0 shows whole inches", 10.5, 4, 0)
uang("web", "c3", "angle at precision 0 against precision 4", 30.5, 1, 0)
uang("web", "c3", "angle 30.75 at precision 2", 30.75, 1, 2)

# SNAP-0033: every length format, every angle format, direction, base and input style
ulen("snap", "c1", "scientific 1234.5678 at 3 digits", 1234.5678, 1, 3)
ulen("snap", "c1", "scientific 0.00123 at 2 digits", 0.00123, 1, 2)
ulen("snap", "c1", "decimal 3.14159 at 4", 3.14159, 2, 4)
ulen("snap", "c1", "decimal 3.14159 at 0", 3.14159, 2, 0)
ulen("snap", "c1", "decimal negative zero shows no sign", -0.00001, 2, 2)
ulen("snap", "c1", "engineering 30.5 at 2: feet and decimal inches", 30.5, 3, 2)
ulen("snap", "c1", "engineering 11.999 carries into the next foot", 11.999, 3, 2)
ulen("snap", "c1", "engineering negative", -30.5, 3, 1)
ulen("snap", "c1", "architectural 30.4375 at 1/16", 30.4375, 4, 4)
ulen("snap", "c1", "architectural 100.5 at 1/2", 100.5, 4, 1)
ulen("snap", "c1", "fractional 2.75 at 1/8", 2.75, 5, 3)
ulen("snap", "c1", "fractional 0.375 at 1/16", 0.375, 5, 4)
ulen("snap", "c1", "fractional a whole number", 5.0, 5, 3)
ulen("snap", "c1", "fractional negative", -2.25, 5, 2)
ulen("snap", "c2", "input style engineering", 30.5, 3, 2, 1)
ulen("snap", "c2", "input style architectural", 30.4375, 4, 4, 1)
ulen("snap", "c2", "input style fractional", 2.75, 5, 3, 1)
ulen("snap", "c2", "input style leaves decimal unchanged", 3.14159, 2, 3, 1)
uang("snap", "c3", "decimal degrees 45.5 at 1", 45.5, 0, 1)
uang("snap", "c3", "decimal degrees 270 at 0", 270.0, 0, 0)
uang("snap", "c3", "decimal degrees -90 reads as 270", -90.0, 0, 2)
uang("snap", "c3", "grads 90 degrees is 100 grads", 90.0, 2, 2)
uang("snap", "c3", "grads 360 minus a hair rounds to zero", 359.9999, 2, 1)
uang("snap", "c3", "radians 180 degrees", 180.0, 3, 5)
uang("snap", "c3", "degrees minutes seconds 12.5 at 4", 12.5, 1, 4)
uang("snap", "c4", "surveyor: 45 degrees is N 45 E", 45.0, 4, 0)
uang("snap", "c4", "surveyor: 135 degrees is N 45 W", 135.0, 4, 0)
uang("snap", "c4", "surveyor: 225 degrees is S 45 W", 225.0, 4, 0)
uang("snap", "c4", "surveyor: 315 degrees is S 45 E", 315.0, 4, 0)
uang("snap", "c4", "surveyor: 0, 90, 180 and 270 are the four directions", 0.0, 4, 0)
uang("snap", "c4", "surveyor: north", 90.0, 4, 0)
uang("snap", "c4", "surveyor: west", 180.0, 4, 0)
uang("snap", "c4", "surveyor: south", 270.0, 4, 0)
uang("snap", "c4", "surveyor with minutes at precision 2", 30.5, 4, 2)
uang("snap", "c4", "surveyor input style has no spaces", 30.5, 4, 2, 0, 1)
uang("snap", "c5", "clockwise direction: 90 reads as 270", 90.0, 0, 1, 1)
uang("snap", "c5", "angle base 90: 90 reads as 0", 90.0, 0, 1, 0, 0, 90.0)
uang("snap", "c5", "angle base 90 clockwise: 180 reads as 270", 180.0, 0, 1, 1, 0, 90.0)
uang("snap", "c5", "angle base 30: 10 degrees wraps to 340", 10.0, 0, 1, 0, 0, 30.0)
uang("snap", "c5", "angle base 45, degrees minutes seconds", 100.5, 1, 4, 0, 0, 45.0)
ulen("snap", "c1", "engineering 100.25 at 2: more than one foot", 100.25, 3, 2)
ulen("snap", "c1", "engineering 500.5 at 1", 500.5, 3, 1)
ulen("snap", "c1", "engineering 1.234 at 2 rounds the inches to the digits", 1.234, 3, 2)
ulen("snap", "c1", "engineering 5.678 at 1", 5.678, 3, 1)
ulen("snap", "c1", "engineering zero", 0.0, 3, 2)
ulen("snap", "c1", "architectural 200.4375 at 1/16: many feet", 200.4375, 4, 4)
ulen("snap", "c1", "architectural zero", 0.0, 4, 3)
ulen("snap", "c1", "architectural 13.3 at 1/8 rounds to the step", 13.3, 4, 3)
ulen("snap", "c1", "fractional 2.7 at 1/8 rounds to the step", 2.7, 5, 3)
ulen("snap", "c1", "fractional 0.3 at 1/16", 0.3, 5, 4)
ulen("snap", "c1", "fractional -1.1 at 1/4", -1.1, 5, 2)
ulen("snap", "c1", "fractional zero", 0.0, 5, 3)
ulen("snap", "c1", "scientific zero", 0.0, 1, 2)
ulen("snap", "c1", "scientific negative", -1234.5678, 1, 3)
uang("snap", "c3", "degrees minutes seconds 12.5 at precision 1 shows minutes", 12.5, 1, 1)
uang("snap", "c3", "degrees minutes seconds 12.5 at precision 3 shows whole seconds", 12.5, 1, 3)
uang("snap", "c3", "degrees minutes seconds 12.3456 at precision 5 shows one decimal of a second", 12.3456, 1, 5)
uang("snap", "c3", "degrees minutes seconds 12.3456 at precision 8 shows four decimals", 12.3456, 1, 8)
uang("snap", "c3", "degrees minutes seconds 100.5 at precision 6", 100.5, 1, 6)
uang("snap", "c3", "degrees minutes seconds 359.5 at precision 5", 359.5, 1, 5)
uang("snap", "c3", "degrees minutes seconds 100.25 at precision 4", 100.25, 1, 4)
uang("snap", "c3", "decimal 359.999 at precision 1 rounds up to a full turn and shows zero", 359.999, 0, 1)
uang("snap", "c3", "decimal 400 degrees wraps to 40", 400.0, 0, 1)
uang("snap", "c3", "decimal 720.5 degrees wraps to 0.5", 720.5, 0, 1)
uang("snap", "c3", "decimal -400 degrees wraps to 320", -400.0, 0, 1)
uang("snap", "c3", "radians zero", 0.0, 3, 3)
uang("snap", "c3", "radians 400 degrees wraps", 400.0, 3, 3)
uang("snap", "c3", "grads zero", 0.0, 2, 2)
uang("snap", "c3", "grads 400 degrees wraps", 400.0, 2, 2)
uang("snap", "c3", "degrees minutes seconds 400 degrees wraps", 400.0, 1, 2)
uang("snap", "c3", "grads 359.9999 degrees at precision 1 rounds to a full circle and shows zero", 359.9999, 2, 1)
uang("snap", "c5", "clockwise direction of zero shows no negative zero", 0.0, 0, 1, 1)
uang("snap", "c5", "clockwise direction of zero in radians", 0.0, 3, 2, 1)
uang("snap", "c4", "surveyor: 89.5 degrees is N 0.5 E", 89.5, 4, 3)
uang("snap", "c4", "surveyor: 90.5 degrees is N 0.5 W", 90.5, 4, 3)
uang("snap", "c4", "surveyor: 179.5 degrees is N 89.5 W", 179.5, 4, 3)
uang("snap", "c4", "surveyor: 180.5 degrees is S 89.5 W", 180.5, 4, 3)
uang("snap", "c4", "surveyor: 269.5 degrees is S 0.5 W", 269.5, 4, 3)
uang("snap", "c4", "surveyor: 270.5 degrees is S 0.5 E", 270.5, 4, 3)
uang("snap", "c4", "surveyor: 10 degrees is N 80 E", 10.0, 4, 0)
uang("snap", "c4", "surveyor: 100 degrees is N 10 W", 100.0, 4, 0)
uang("snap", "c4", "surveyor: 200 degrees is S 70 W", 200.0, 4, 0)
uang("snap", "c4", "surveyor: 300 degrees is S 30 E", 300.0, 4, 0)
uang("snap", "c4", "surveyor: 5e-10 degrees counts as east", 5e-10, 4, 0)
uang("snap", "c4", "surveyor: 2e-9 degrees is not east", 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 360 minus 5e-10 degrees counts as east", 360 - 5e-10, 4, 0)
uang("snap", "c4", "surveyor: 360 minus 2e-9 degrees is not east", 360 - 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 90 plus 5e-10 counts as north", 90 + 5e-10, 4, 0)
uang("snap", "c4", "surveyor: 90 plus 2e-9 is not north", 90 + 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 90 minus 2e-9 is not north", 90 - 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 90 plus 5e-7 is not north", 90 + 5e-7, 4, 0)
uang("snap", "c4", "surveyor: 180 plus 5e-10 counts as west", 180 + 5e-10, 4, 0)
uang("snap", "c4", "surveyor: 180 minus 2e-9 is not west", 180 - 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 270 minus 5e-10 counts as south", 270 - 5e-10, 4, 0)
uang("snap", "c4", "surveyor: 270 plus 2e-9 is not south", 270 + 2e-9, 4, 0)
uang("snap", "c4", "surveyor: 270 minus 2e-9 is not south", 270 - 2e-9, 4, 0)
ulen("snap", "c6", "precision 8 decimal", 2.5, 2, 8)
ulen("snap", "c6", "precision 0 scientific", 12345.0, 1, 0)
ulen("snap", "c6", "precision 6 architectural", 0.015625, 4, 6)
ulen("snap", "c6", "precision 0 architectural rounds to whole inches", 10.5, 4, 0)
uang("snap", "c6", "precision 8 decimal degrees", 12.123456789, 0, 8)
uang("snap", "c6", "precision 3 degrees minutes seconds", 12.5, 1, 3)


# ---------------------------------------------------------------------------------------------------------------------------------------------------------
# Rows
ROWS = [
    dict(id="D8-AUTOCAD-DRAW-0009", split="D8-AUTOCAD-SPLITB-8101", test="FamCensus28PolygonCentre", check="CheckPolygon", table="polygon", op="the regular polygon vertices of RegularPolygon (centre method)",
         statement="A regular polygon made from a centre, a radius and a number of sides between 3 and 1024 has that many vertices, counter-clockwise from a first vertex set by a start angle; inscribed, the vertices lie at the radius from the centre (a hexagon of radius 10 has side 10); circumscribed, the radius is the distance from the centre to the sides (the apothem) and the vertices lie at radius / cos(180 / sides) from the centre, with a side touched in the start direction; fewer than 3 or more than 1024 sides, and a radius that is zero or negative, are refused; a side count of 0 takes the current setting of the polygon-sides variable.",
         clauses=[("c1", "inscribed: all vertices at the radius from the centre, equal sides 2 R sin(pi / n), the first vertex in the start direction, for 3 to 12 sides and several centres and start angles"),
                  ("c2", "circumscribed: the distance from the centre to every side is the radius (apothem), the vertices lie at radius / cos(pi / n), the first side is touched at the start angle"),
                  ("c3", "the limits: 3 and 1024 sides are accepted (inscribed and circumscribed), 2, 1025 and negative counts are refused, a zero or negative radius is refused, a tiny radius is accepted, a side count of 0 takes the current setting of the sides variable (set to 7 by the test), 1 side is refused")],
         rest="the Edge option (a polygon from the two end points of one side), the polygon as a closed polyline object with its options, and the prompts of the command", tol="vertex coordinates, side, apothem and circumradius within 1e-9 (relative or absolute, whichever is larger); counts and refusals exact"),
    dict(id="D8-AUTOCAD-DRAW-0010", split="D8-AUTOCAD-SPLITB-8102", test="FamCensus28Donut", check="CheckDonut", table="donut", op="the donut rings of MakeDonuts",
         statement="A donut from an inside and an outside diameter is a closed polyline of two half-circle arcs (bulge 1) through the points left and right of the centre at the middle radius (inside + outside) / 4, drawn with the constant width (outside - inside) / 2, so that it covers the ring between the two diameters (area pi (OD^2 - ID^2) / 4); an inside diameter of 0 gives a filled disc of diameter OD; one ring is made at each centre, in the order given; an outside diameter that is not positive, a negative inside diameter, an inside diameter not smaller than the outside one, and no centre are refused.",
         clauses=[("c1", "the ring: two vertices at the middle radius left and right of the centre, bulge 1 at both, equal widths (OD - ID) / 2, closed, and the covered area pi (OD^2 - ID^2) / 4"),
                  ("c2", "an inside diameter of 0 gives a solid disc: the same vertices with the width OD / 2 and the solid flag set, and a ring with a positive inside diameter does not set it"),
                  ("c3", "one ring per centre, in the order of the centres, each placed at its own centre"),
                  ("c4", "refusals: inside larger than or equal to outside, negative inside, outside zero, negative, infinite or not a number, inside not a number or infinite, no centre; the same reason gives the same message and different reasons different messages; small sizes (outside 0.8, outside 0.001) are accepted")],
         rest="repeating the prompt until Enter, the fill display, the arcs as a wide polyline object in a drawing and its undo", tol="vertex coordinates, widths, middle radius and area within 1e-9 (relative or absolute); counts, flags and refusals exact"),
    dict(id="D8-AUTOCAD-DRAW-0046", split="D8-AUTOCAD-SPLITB-8103", test="FamCensus28MeasureGeom", check="CheckMeasure", table="dist;poly;circle;region", op="the distance, polygon, circle and region measures of cad2d and sq19",
         statement="The measure functions give the distance between two points (3-4-5 gives 5), the area, perimeter (closing side included) and centroid of the polygon through three or more points whichever way round they run (a 2 x 2 square has area 4 and perimeter 8), the area pi r^2 and perimeter 2 pi r of a circle, and the area, perimeter (every boundary) and centroid of a region with holes; fewer than 3 points, collinear points and a hole as large as or larger than the outer loop are refused.",
         clauses=[("c1", "distance: the Euclidean distance between two points, zero for equal points, horizontal, vertical and negative-coordinate pairs"),
                  ("c2", "polygon: area (shoelace), perimeter including the closing side and the area-weighted centroid, for counter-clockwise and clockwise point order, concave shapes and shapes far from the origin"),
                  ("c3", "circle: area pi r^2, perimeter 2 pi r, centroid at the centre"),
                  ("c4", "region with holes: area is the outer area less the holes, perimeter adds every hole, the centroid is area-weighted; a hole not smaller than the outer loop, a collinear outer loop or hole and a two-point hole are refused; a region of area 0.75 is accepted"),
                  ("c5", "refusals: fewer than three points, three collinear points, repeated points with a third; a doubled area of exactly 1e-14 is accepted and one of 9e-15 refused; a thin triangle of area 1e-6 is accepted")],
         rest="the interactive MEASUREGEOM prompts, radius, angle and volume measures, the Quick mode and cumulative area", tol="distances, areas, perimeters and centroids within 1e-9 (relative or absolute); acceptance flags exact"),
    dict(id="D8-AUTOCAD-MOBILE-0019", split="D8-AUTOCAD-SPLITB-8104", test="FamCensus28MobileMeasure", check="CheckMobile", table="mdist;mpoly", op="the distance and area-by-points measures used by the mobile MEASURE",
         statement="Measuring the distance between two points gives their Euclidean distance (3-4-5 gives 5, 5-12-13 gives 13), and measuring an area from a sequence of points gives the area and perimeter (closing side included) of the polygon through them in either point order (four corners of an 8 x 3 rectangle give area 24 and perimeter 22), including concave shapes; fewer than three points or three points on a line give no area.",
         clauses=[("c1", "distance between two snapped points, including equal points and the diagonal of a unit square"),
                  ("c2", "area and perimeter from four rectangle corners tapped counter-clockwise or clockwise, and of a unit square"),
                  ("c3", "area, perimeter and centroid of a trapezoid, a 3-4-5 triangle and a concave arrow"),
                  ("c4", "two points, or three points on a line, give no area")],
         rest="the angle measure between arcs, circles or two lines, the quick mode with rays, object-snap picking and the touch interface", tol="distances, areas, perimeters and centroids within 1e-9 (relative or absolute); acceptance flags exact"),
    dict(id="D8-AUTOCAD-WEB-0100", split="D8-AUTOCAD-SPLITB-8105", test="FamCensus28WebUnitsArch", check="CheckUnits", table="web", op="the drawing units display of FormatLength and FormatAngle (architectural and degrees-minutes-seconds)",
         statement="With the linear format set to architectural with precision 1/16 a length of 10.5 displays as 0'-10 1/2\" (feet, inches and a reduced fraction of an inch with denominator 2^precision, nothing after the inches when the fraction is zero, a leading minus sign for a negative length, a value rounded to the nearest step, halves away from zero, with a carry into the next inch or foot); with the angular format degrees-minutes-seconds a value displays as degrees d, minutes ' and seconds \" (precision 0 degrees, 1 or 2 minutes, 3 or 4 whole seconds, 6 seconds with two decimals, a value rounding up to 360 degrees showing zero); the precision setting changes the displayed text of the same value.",
         clauses=[("c1", "architectural lengths at precision 1/16, 1/2 and others: feet, inches, reduced fraction, carry, sign, half-step rounding"),
                  ("c2", "degrees-minutes-seconds angles at precision 0, 1, 2, 3, 4 and 6 (1 and 2 show minutes, 3 and 4 whole seconds), and a value just under a full turn"),
                  ("c3", "the same value displays differently when the precision setting changes, for lengths and angles")],
         rest="the web app settings dialog, the dimension-style precision that stays independent of the drawing precision, and the display of created objects in the web app; of the units display itself, not covered by this test: the scientific, decimal, engineering and fractional length formats (every precision), the grads, radians and surveyor's angle formats (every precision), degrees-minutes-seconds at precision 5, 7 and 8, the architectural precisions other than 0, 1, 3 and 4 (here 1/16, 1/2 and whole inches are pinned), and the clockwise direction, base angle and input style", tol="the displayed text equals exactly"),
    dict(id="D8-AUTOCAD-SNAP-0033", split="D8-AUTOCAD-SPLITB-8106", test="FamCensus28SnapUnits", check="CheckUnits", table="snap", op="the drawing units display of FormatLength and FormatAngle",
         statement="The drawing units set the display of lengths (scientific, decimal, engineering = feet and decimal inches, architectural = feet, inches and a fraction, fractional = units and a fraction) with a precision 0 to 8 (fractions in steps of 1/2^precision), and of angles (decimal degrees, degrees-minutes-seconds, grads, radians, surveyor's bearings) with a precision, a clockwise or counter-clockwise direction and a base direction for zero; the input style writes engineering, architectural and fractional values without spaces and with a hyphen before the fraction, and surveyor's bearings without spaces.",
         clauses=[("c1", "the five length formats at several precisions, including carry and sign; the decimal format never shows a negative zero (a small negative value shows 0.00, without a minus sign)"),
                  ("c2", "the input style of the length formats"),
                  ("c3", "decimal degrees, degrees-minutes-seconds, grads and radians, with wrap into 0 to 360 degrees"),
                  ("c4", "surveyor's bearings: the four quadrants, the four axes, minutes and the input style"),
                  ("c5", "clockwise direction and a base angle shift the displayed value"),
                  ("c6", "precision extremes 0 and 8 and the matching steps"),
                  ("c7", "the unit settings are range checked: LUNITS 1 to 5, LUPREC 0 to 8, AUNITS 0 to 4, AUPREC 0 to 8, ANGDIR and UNITMODE 0 or 1, ANGBASE a finite number; a refused value leaves the setting as it was")],
         rest="the insertion scale of the drawing, the unit-system choice and the units dialog; and that the scientific, engineering, architectural and fractional length formats show no negative zero (a tiny negative value there still shows a minus sign before zero, which the test does not pin and which is not claimed)", tol="the displayed text equals exactly"),
    dict(id="D8-AUTOCAD-MODIFY-0018", split="D8-AUTOCAD-SPLITB-8107", test="FamCensus28AlignPairs", check="CheckAlign", table="align", op="the ALIGN transform of AlignObjects",
         statement="Aligning with one pair of points moves the source point onto the destination point; with two pairs it also turns the source edge so it lies along the destination edge (the points on the source edge land on the destination edge, at their distance from the first point unless scaling is chosen, in which case at distances multiplied by the destination edge length over the source edge length); with three pairs it turns the source plane onto the destination plane so that all three source points land on their destinations (a rigid motion); scaling is offered with two pairs only; none or more than three pairs, differing counts, coincident points of an edge and three collinear points are refused.",
         clauses=[("c1", "one pair is a pure translation of every point"),
                  ("c2", "two pairs without scaling: points on the source edge land on the destination edge keeping their distance from the first point, also for opposite and nearly equal edge directions"),
                  ("c3", "two pairs with scaling: distances along the edge are multiplied by the destination over source edge length, the second point lands on the second destination"),
                  ("c4", "three pairs: every point of the source set maps by the rigid motion that carries the three source points onto the three destinations, for generic points and turns, half turns and a turn about the edge"),
                  ("c5", "refusals: no pair, four distinct pairs, differing counts, scaling with one or three pairs, coincident or 1e-12 long edges, collinear triples; edges of 2e-12 and third points 2e-9 or 8e-9 off the line are accepted")],
         rest="the selection of objects, the command prompts, the object-by-object preview and the 2D rotation shortcut", tol="mapped points within 1e-9 (relative or absolute); acceptance exact"),
    dict(id="D8-AUTOCAD-DRAW-0061", split="D8-AUTOCAD-SPLITB-8108", test="FamCensus28RegionMass", check="CheckMass", table="mass", op="the region mass properties of RegionMassProperties",
         statement="A closed loop of straight and arc (bulge) segments, with optional holes, has the mass properties of its region: area, perimeter (every loop), centroid, the moments of inertia about the X and Y axes through the origin (Ix = integral of y^2, Iy = integral of x^2) and the product Ixy, their radii of gyration, the same moments about the axes through the centroid, the polar moment (their sum) and the principal moments (the two roots of the centroidal tensor, larger first), whichever way round the loop runs; a loop with no area and a hole not smaller than the outer loop are refused.",
         clauses=[("c1", "area, perimeter and centroid of a rectangle, a circle, a triangle, a D shape with an arc side, a unit square, a small square and a repeated vertex"),
                  ("c2", "moments of inertia about the origin axes, the product of inertia and the radii of gyration"),
                  ("c3", "centroidal moments and product, centroidal radii, polar moment and principal moments"),
                  ("c4", "regions with holes: ring, square with a hole, disc with a rectangular hole"),
                  ("c5", "refusals: one or two vertices, collinear vertices, a flat sliver, a hole equal to or larger than the outer loop, a hole of one vertex or with a vertex that is not a number"),
                  ("c6", "orientation: a loop (and its holes) given clockwise has the same properties, every one of them, as given counter-clockwise; a repeated vertex adds nothing"),
                  ("c7", "arcs of other bulges: minor, major and half circle segments, counter-clockwise and clockwise, at an offset, against the closed forms of sector minus triangle"),
                  ("c8", "the 24-point Gauss rule for arc sides integrates t^k over [0,1] exactly for k = 0..47 and has 24 nodes inside (0,1) with positive weights")],
         rest="the union, subtract and intersect of regions, regions from spline and ellipse loops, and the region objects and commands", tol="every property within 1e-9 (relative or absolute) of the closed form; acceptance exact"),
    dict(id="D8-AUTOCAD-DRAW-0002", split="D8-AUTOCAD-SPLITB-8109", test="FamCensus28PolylineBulge", check="CheckBulge", table="bulge", op="the bulge arcs of BulgeArc",
         statement="A polyline segment from p to q with bulge b = tan(angle / 4) is a circular arc whose included angle is 4 atan(b) (positive counter-clockwise, negative clockwise; a bulge of 1 is a half circle), with radius chord / (2 sin(|angle| / 2)) and a centre on the left of p to q at distance sign(b) r cos(|angle| / 2) from the chord midpoint (on the right for a clockwise arc under 180 degrees, past the chord for a major arc); the arc is reported counter-clockwise from its start angle to its end angle in [0, 360), so a clockwise segment starts at q.",
         clauses=[("c1", "counter-clockwise arcs under 180 degrees: radius and centre from the bulge, start at p and end at q"),
                  ("c2", "the half circle (bulge 1) and major arcs of more than 180 degrees"),
                  ("c3", "clockwise (negative bulge) arcs: the same radius and centre, the counter-clockwise start and end angles swap")],
         rest="widths and tapers, the arc sub-options of the polyline command (angle, centre, direction, radius, second point), the Length, Undo and Close options and the DXF LWPOLYLINE round trip", tol="radius, centre and angles within 1e-9 (relative or absolute)"),
]


def c_str(s):
    return json.dumps(s)


def c_num(x):
    x = float(x)
    if math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    if math.isinf(x):
        return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    return repr(x)


def c_nums(v):
    return "{" + ", ".join(c_num(x) for x in v) + "}"


def emit_data():
    out = ["// GENERATED by tools/xo/family_harness/gen_census28.py - do not edit; regenerate with the script.",
           "// Tables of the census28 family (AutoCAD 2D geometry rows). Expected values come from the independent Python oracle in the generator.",
           "#pragma once", "", '#include "../fam_census28_types.h"', "", "namespace fam_census28 {", ""]
    for name in sorted(tables):
        out.append("inline const std::vector<NumCase> k_%s = {" % name)
        for (cl, lab, a, w, tol) in tables[name]:
            out.append("    {%s, %s, %s, %s, %s}," % (c_str(cl), c_str(lab), c_nums(a), c_nums(w), repr(float(tol))))
        out.append("};")
        out.append("")
    for name in sorted(units_tables):
        out.append("inline const std::vector<UnitCase> k_%s = {" % name)
        for (cl, lab, d, text) in units_tables[name]:
            out.append("    {%s, %s, %d, %d, %d, %d, %d, %d, %s, %d, %s, %s}," % (c_str(cl), c_str(lab), d["lunits"], d["luprec"], d["aunits"], d["auprec"], d["angdir"], d["unitmode"],
                                                                           repr(float(d["angbase"])), d["is_angle"], repr(float(d.get("value", 0.0))), c_str(text)))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_census28")
    return "\n".join(out) + "\n"


def emit_tests():
    out = ["// GENERATED by tools/xo/family_harness/gen_census28.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_census28_data.h through fam_census28_support.h.",
           '#include "data/fam_census28_data.h"', '#include "fam_census28_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        out.append("D8_EXTRA_TEST(%s) {" % r["test"])
        tabs = r["table"].split(";")
        for cid, _ in r["clauses"]:
            out.append("  // clause: %s %s" % (r["id"], cid))
            if r["check"] == "CheckMeasure":
                kind = {"c1": "dist", "c2": "poly", "c3": "circle", "c4": "region", "c5": "poly"}[cid]
                out.append('  fam_census28::CheckMeasure("%s", fam_census28::k_%s, "%s", fam_census28::kMeasure_%s);' % (r["id"], kind, cid, kind))
            elif r["check"] == "CheckMobile":
                kind = {"c1": "mdist", "c2": "mpoly", "c3": "mpoly", "c4": "mpoly"}[cid]
                kk = "dist" if kind == "mdist" else "poly"
                out.append('  fam_census28::CheckMeasure("%s", fam_census28::k_%s, "%s", fam_census28::kMeasure_%s);' % (r["id"], kind, cid, kk))
            elif r["check"] == "CheckMass":
                if cid == "c8":
                    out.append('  fam_census28::CheckGauss("%s", fam_census28::k_gauss, "%s");' % (r["id"], cid))
                    continue
                lo, hi = {"c1": (0, 5), "c2": (5, 10), "c3": (10, 18), "c4": (0, 18), "c5": (0, 1), "c6": (0, 18), "c7": (0, 18)}[cid]
                out.append('  fam_census28::CheckMass("%s", fam_census28::k_mass, "%s", %d, %d);' % (r["id"], cid, lo, hi))
            elif r["check"] == "CheckUnits" and cid == "c7":
                out.append('  fam_census28::CheckUnitSetters("%s", fam_census28::k_usetters, "%s");' % (r["id"], cid))
            else:
                out.append('  fam_census28::%s("%s", fam_census28::k_%s, "%s");' % (r["check"], r["id"], tabs[0], cid))
        out.append("}")
        out.append("")
    return "\n".join(out)


def emit_rows():
    rows = []
    for r in ROWS:
        tabs = r["table"].split(";")
        counts = {}
        for t in tabs:
            for case in (tables.get(t) or units_tables.get(t)):
                counts[case[0]] = counts.get(case[0], 0) + 1
        total = sum(counts.values())
        by = ", ".join("%s %d" % (k, counts[k]) for k in sorted(counts))
        rows.append({
            "id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "autocad", "op": r["op"], "statement": r["statement"],
            "corpus": "fam_census28_tests.cpp with data/fam_census28_data.h (gen_census28.py): %d cases in %d clause groups (%s); expected values from closed forms and exact arithmetic in Python" % (total, len(counts), by),
            "tolerance": {"class": "TOLERANCE", "threshold": r["tol"]},
            "clauses": [{"id": c, "text": t} for c, t in r["clauses"]],
            "rest": r["rest"],
            "notes": "P2 census28 2026-12-30: test extra::%s in dino8-kernel/tests/extra/fam_census28_tests.cpp, tables from tools/xo/family_harness/gen_census28.py (oracle: closed-form plane geometry and exact arithmetic written in Python); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (r["test"], ", ".join(c for c, _ in r["clauses"]), r["op"], r["split"]),
        })
    return json.dumps(rows, indent=1, ensure_ascii=False) + "\n"


outputs = {OUT_DATA: emit_data(), OUT_TESTS: emit_tests(), OUT_ROWS: emit_rows()}
if "--check" in sys.argv:
    bad = [p for p, t in outputs.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
    if bad:
        print("DIFFERS: " + ", ".join(bad))
        sys.exit(1)
    print("census28 outputs match")
else:
    os.makedirs(os.path.dirname(OUT_DATA), exist_ok=True)
    for p, t in outputs.items():
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
    print("wrote %d tables, %d unit tables" % (len(tables), len(units_tables)))
