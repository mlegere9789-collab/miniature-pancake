#!/usr/bin/env python3
"""Generator of the census9 family (lane census9): Rhino curve-construction census rows answered by small closed-form kernel functions.

    python3 tools/xo/family_harness/gen_census9.py            writes the three outputs
    python3 tools/xo/family_harness/gen_census9.py --check    fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_censusnine_data.h (case tables), dino8-kernel/tests/extra/fam_censusnine_tests.cpp (one registered test per
row) and tools/xo/family_harness/census9_rows.json (narrowed statements, corpus, clauses and remainder text for the Register).

Every expected value is computed here, outside the C++: complex exponentials (star), complex division into the axis frame (ellipse by axis), the
focal sum and Decimal square roots (ellipse by foci), vector algebra with property assertions (upright shapes), exact Fraction solution of the normal
equations (circle fit), circle geometry with property assertions (arcs), the polar-line closed form (tangents), dense scan plus Newton (feet), exact
unit-vector arithmetic (chamfer) and plane/curve closed forms (contours). Python 3.9, standard library only."""
import cmath
import json
import math
import os
import sys
from decimal import Decimal, getcontext
from fractions import Fraction

getcontext().prec = 60
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusnine_data.h")
TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusnine_tests.cpp")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "census9_rows.json")
NAN = float("nan")
INF = float("inf")


def cd(v):
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    if v == INF:
        return "std::numeric_limits<double>::infinity()"
    if v == -INF:
        return "-std::numeric_limits<double>::infinity()"
    return repr(float(v))


def cs(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def case(label, clause, inp, want=None, refuse=False, count=-1, tol=1e-12):
    return dict(label=label, clause=clause, refuse=refuse, inp=list(inp), want=list(want or []), count=count, tol=tol)


def flat(points):
    out = []
    for p in points:
        out.extend(p)
    return out


def dsqrt(x):
    return float(Decimal(x).sqrt())


# ---------------------------------------------------------------------------------------------------------------------------------
# 1 star (D8-RHINO-CENSUS-0001): in = cx, cy, r_outer, r_inner, n, rot_deg ; want = corners x, y ...
# ---------------------------------------------------------------------------------------------------------------------------------
def star_cases():
    cs_ = []

    def good(label, clause, c, ro, ri, n, rot, tol=1e-12):
        z = complex(c[0], c[1])
        pts = []
        for k in range(n):
            pts.append(((z + ro * cmath.exp(1j * math.radians(rot + 360.0 * k / n))).real, (z + ro * cmath.exp(1j * math.radians(rot + 360.0 * k / n))).imag))
            pts.append(((z + ri * cmath.exp(1j * math.radians(rot + 360.0 * (k + 0.5) / n))).real, (z + ri * cmath.exp(1j * math.radians(rot + 360.0 * (k + 0.5) / n))).imag))
        cs_.append(case(label, clause, [c[0], c[1], ro, ri, n, rot], flat(pts), count=2 * n, tol=tol))

    good("five points about (1,2)", "c1", (1.0, 2.0), 3.0, 1.2, 5, 0.0)
    good("six points turned 90 degrees", "c1", (0.0, 0.0), 2.0, 1.0, 6, 90.0)
    good("three points turned -30 degrees", "c1", (0.0, 0.0), 5.0, 2.0, 3, -30.0)
    good("ten points turned 17.5 degrees about (-4,3.5)", "c1", (-4.0, 3.5), 0.5, 0.3, 10, 17.5)
    good("four points with a deep inner radius", "c1", (2.0, -1.0), 10.0, 0.5, 4, 45.0)
    good("rotation of 720 degrees equals none", "c1", (0.0, 0.0), 1.0, 0.4, 5, 720.0)
    for n in (3, 7, 10000):
        cs_.append(case("%d points give %d corners" % (n, 2 * n), "c2", [0.0, 0.0, 2.0, 1.0, n, 0.0], [], count=2 * n))
    # alternation: the inner corners sit half a step after the outer ones and on the inner circle, the outer ones on the outer circle
    good("alternation of outer and inner corners, 8 points", "c2", (0.5, -0.5), 4.0, 1.5, 8, 10.0)
    for label, inp in (
        ("two points", [0, 0, 2.0, 1.0, 2, 0.0]),
        ("ten thousand and one points", [0, 0, 2.0, 1.0, 10001, 0.0]),
        ("negative point count", [0, 0, 2.0, 1.0, -5, 0.0]),
        ("outer radius 0", [0, 0, 0.0, 1.0, 5, 0.0]),
        ("outer radius negative", [0, 0, -1.0, 1.0, 5, 0.0]),
        ("outer radius not a number", [0, 0, NAN, 1.0, 5, 0.0]),
        ("outer radius infinite", [0, 0, INF, 1.0, 5, 0.0]),
        ("inner radius 0", [0, 0, 2.0, 0.0, 5, 0.0]),
        ("inner radius negative", [0, 0, 2.0, -1.0, 5, 0.0]),
        ("inner radius not a number", [0, 0, 2.0, NAN, 5, 0.0]),
        ("inner radius infinite", [0, 0, 2.0, INF, 5, 0.0]),
        ("rotation not a number", [0, 0, 2.0, 1.0, 5, NAN]),
        ("rotation infinite", [0, 0, 2.0, 1.0, 5, INF]),
        ("centre x not a number", [NAN, 0, 2.0, 1.0, 5, 0.0]),
        ("centre y infinite", [0, INF, 2.0, 1.0, 5, 0.0]),
    ):
        cs_.append(case(label, "c3", inp, refuse=True))
    cs_.append(case("a tiny positive radius is accepted", "c3", [0, 0, 1e-9, 1e-12, 5, 0.0], [], count=10))
    return cs_


# ---------------------------------------------------------------------------------------------------------------------------------
# 2 ellipse by one axis and the end of the other (D8-RHINO-CENSUS-0436): in = ax, ay, bx, by, qx, qy ;
#   want = cx, cy, semi_first, semi_second, fdx, fdy, sdx, sdy
# ---------------------------------------------------------------------------------------------------------------------------------
def axis_cases():
    out = []

    def good(label, clause, a, b, q, tol=1e-12):
        za, zb, zq = complex(*a), complex(*b), complex(*q)
        e = (zb - za) / abs(zb - za)
        w = (zq - za) / e  # q in the frame of the axis: real along, imaginary across
        side = w.imag
        assert abs(side) > 1e-9
        sd = e * 1j * (1 if side > 0 else -1)
        c = (za + zb) / 2
        out.append(case(label, clause, [a[0], a[1], b[0], b[1], q[0], q[1]], [c.real, c.imag, abs(zb - za) / 2, abs(side), e.real, e.imag, sd.real, sd.imag], tol=tol))

    good("horizontal axis, second end above", "c1", (-4.0, 0.0), (4.0, 0.0), (0.0, 3.0))
    good("horizontal axis, second end below", "c1", (-4.0, 0.0), (4.0, 0.0), (0.0, -3.0))
    good("the second end may lie off the middle of the axis", "c1", (-4.0, 0.0), (4.0, 0.0), (1.5, 3.0))
    good("vertical axis, second end to the left", "c1", (0.0, -2.0), (0.0, 6.0), (-5.0, 2.0))
    good("vertical axis, second end to the right", "c1", (0.0, -2.0), (0.0, 6.0), (5.0, 2.0))
    good("diagonal axis of length 5", "c1", (1.0, 1.0), (4.0, 5.0), (0.0, 4.0))
    good("axis drawn from right to left", "c1", (4.0, 0.0), (-4.0, 0.0), (0.0, 3.0))
    good("second half axis longer than the first", "c1", (-1.0, 2.0), (1.0, 2.0), (0.0, 12.0))
    good("non-binary decimal coordinates", "c1", (0.1, 0.2), (3.3, -1.7), (-2.4, 0.9), tol=1e-12)
    good("a second end whose side distance is 5e-9 is accepted", "c2", (-1.0, 0.0), (1.0, 0.0), (0.0, 5e-9), tol=1e-12)
    good("an axis of length 2e-9 is accepted", "c2", (0.0, 0.0), (2e-9, 0.0), (1e-9, 1.0), tol=1e-12)
    for label, inp in (
        ("both axis ends equal", [1.0, 1.0, 1.0, 1.0, 3.0, 4.0]),
        ("axis of exactly 1e-9", [0.0, 0.0, 1e-9, 0.0, 0.0, 1.0]),
        ("axis of 5e-10", [0.0, 0.0, 5e-10, 0.0, 0.0, 1.0]),
        ("second end on the axis", [-4.0, 0.0, 4.0, 0.0, 1.0, 0.0]),
        ("second end on the line beyond the axis", [-4.0, 0.0, 4.0, 0.0, 10.0, 0.0]),
        ("side distance exactly 1e-9", [-1.0, 0.0, 1.0, 0.0, 0.0, 1e-9]),
        ("side distance 5e-10", [-1.0, 0.0, 1.0, 0.0, 0.0, 5e-10]),
        ("first end not a number", [NAN, 0.0, 4.0, 0.0, 0.0, 3.0]),
        ("first end y infinite", [0.0, INF, 4.0, 0.0, 0.0, 3.0]),
        ("last end x not a number", [0.0, 0.0, NAN, 0.0, 0.0, 3.0]),
        ("last end y infinite", [0.0, 0.0, 4.0, INF, 0.0, 3.0]),
        ("second end not a number", [0.0, 0.0, 4.0, 0.0, NAN, 3.0]),
        ("second end y not a number", [0.0, 0.0, 4.0, 0.0, 0.0, NAN]),
        ("second end x infinite beside a vertical axis", [0.0, 0.0, 0.0, 4.0, INF, 1.0]),
        ("second end y infinite beside a horizontal axis", [-1.0, 0.0, 1.0, 0.0, 0.0, INF]),
        ("second end x negative infinite beside a vertical axis", [0.0, 0.0, 0.0, 4.0, -INF, 1.0]),
    ):
        out.append(case(label, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 3 ellipse by foci (D8-RHINO-CENSUS-0437): in = f1x, f1y, f2x, f2y, px, py ; want = cx, cy, semi_major, semi_minor, dx, dy
# ---------------------------------------------------------------------------------------------------------------------------------
def foci_cases():
    out = []

    def good(label, clause, f1, f2, p, tol=1e-12, flip=False):
        d1 = math.hypot(p[0] - f1[0], p[1] - f1[1])
        d2 = math.hypot(p[0] - f2[0], p[1] - f2[1])
        a = Decimal((Decimal(p[0]) - Decimal(f1[0])) ** 2 + (Decimal(p[1]) - Decimal(f1[1])) ** 2).sqrt()
        a = (a + Decimal((Decimal(p[0]) - Decimal(f2[0])) ** 2 + (Decimal(p[1]) - Decimal(f2[1])) ** 2).sqrt()) / 2
        c = Decimal((Decimal(f2[0]) - Decimal(f1[0])) ** 2 + (Decimal(f2[1]) - Decimal(f1[1])) ** 2).sqrt() / 2
        assert a - c > Decimal("1e-9")
        b = (a * a - c * c).sqrt()
        if c > Decimal("1e-12"):
            dx = float((Decimal(f2[0]) - Decimal(f1[0])) / (2 * c))
            dy = float((Decimal(f2[1]) - Decimal(f1[1])) / (2 * c))
        else:
            dx, dy = 1.0, 0.0
        # the sum of the focal distances of the point equals 2 a (property of the ellipse)
        assert abs((d1 + d2) - 2 * float(a)) < 1e-9
        out.append(case(label, clause, [f1[0], f1[1], f2[0], f2[1], p[0], p[1]], [(f1[0] + f2[0]) / 2, (f1[1] + f2[1]) / 2, float(a), float(b), dx, dy], tol=tol))

    good("foci on the x axis, point above the centre (3, 4, 5)", "c1", (-3.0, 0.0), (3.0, 0.0), (0.0, 4.0))
    good("foci swapped turn the direction round", "c1", (3.0, 0.0), (-3.0, 0.0), (0.0, 4.0))
    good("point at the end of the major axis", "c1", (-3.0, 0.0), (3.0, 0.0), (5.0, 0.0))
    good("foci on a vertical line", "c1", (1.0, 1.0), (1.0, 7.0), (3.5, 4.0))
    good("foci on a slanted line", "c1", (-1.0, -2.0), (5.0, 6.0), (2.0, 7.0))
    good("point inside the focal circle is still on its own ellipse", "c1", (-3.0, 0.0), (3.0, 0.0), (0.0, 0.5), tol=1e-12)
    good("coinciding foci give a circle and the x axis direction", "c2", (2.0, 3.0), (2.0, 3.0), (5.0, 3.0))
    good("foci 4e-12 apart: direction from the foci", "c2", (0.0, 0.0), (0.0, 4e-12), (3.0, 0.0), tol=1e-9)
    good("foci 1e-12 apart: the x axis direction", "c2", (0.0, 0.0), (0.0, 1e-12), (3.0, 0.0), tol=1e-9)
    good("foci exactly 2e-12 apart: the x axis direction", "c2", (0.0, 0.0), (0.0, 2e-12), (3.0, 0.0), tol=1e-9)
    good("point 1e-8 off the focal line beyond a focus is accepted", "c2", (-3.0, 0.0), (3.0, 0.0), (3.0, 1e-8), tol=1e-7)
    for label, inp in (
        ("point on the segment between the foci", [-3.0, 0.0, 3.0, 0.0, 0.0, 0.0]),
        ("point on a focus", [-3.0, 0.0, 3.0, 0.0, 3.0, 0.0]),
        ("coinciding foci and a point exactly 1e-9 away", [0.0, 0.0, 0.0, 0.0, 1e-9, 0.0]),
        ("point 1e-10 from a focus", [-3.0, 0.0, 3.0, 0.0, 3.0, 1e-10]),
        ("coinciding foci and the point on them", [1.0, 1.0, 1.0, 1.0, 1.0, 1.0]),
        ("first focus not a number", [NAN, 0.0, 3.0, 0.0, 0.0, 4.0]),
        ("first focus y infinite", [0.0, INF, 3.0, 0.0, 0.0, 4.0]),
        ("second focus x not a number", [-3.0, 0.0, NAN, 0.0, 0.0, 4.0]),
        ("second focus y infinite", [-3.0, 0.0, 3.0, INF, 0.0, 4.0]),
        ("point x not a number", [-3.0, 0.0, 3.0, 0.0, NAN, 4.0]),
        ("point y infinite", [-3.0, 0.0, 3.0, 0.0, 0.0, INF]),
    ):
        out.append(case(label, "c3", inp, refuse=True))
    # a point 1e-8 above a focus: major half axis exceeds the focal half distance by 5e-9: accepted above; 5e-11: refused (checked above at 1e-10)
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 4 upright frame, circle and rectangle (D8-RHINO-CENSUS-0432 / 0438)
# ---------------------------------------------------------------------------------------------------------------------------------
def vsub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def vdot(a, b):
    return sum(x * y for x, y in zip(a, b))


def vcross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def vnorm(a):
    return math.sqrt(vdot(a, a))


def vunit(a):
    n = vnorm(a)
    return tuple(x / n for x in a)


def vadd(a, b):
    return tuple(x + y for x, y in zip(a, b))


def vscale(a, k):
    return tuple(x * k for x in a)


def circle_cases():
    out = []

    def good(label, clause, c, r, d, u, tol=1e-12):
        un = vunit(u)
        s = vsub(d, vscale(un, vdot(d, un)))
        across = vunit(s)
        normal = vcross(across, un)
        assert abs(vdot(across, un)) < 1e-12 and abs(vnorm(normal) - 1) < 1e-12 and abs(vdot(normal, across)) < 1e-12
        high = vadd(c, vscale(un, r))
        far = vadd(c, vscale(across, r))
        out.append(case(label, clause, list(c) + [r] + list(d) + list(u), list(across) + list(un) + list(normal) + list(high) + list(far), tol=tol))

    good("direction x, up z", "c1", (0.0, 0.0, 0.0), 2.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0))
    good("direction y, up z", "c1", (1.0, 2.0, 3.0), 1.5, (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    good("direction (1,1,0) gives a unit across vector", "c1", (0.0, 0.0, 0.0), 1.0, (1.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    good("a direction with a part along up uses only the part square to up", "c1", (-1.0, 4.0, 2.0), 2.5, (2.0, 0.0, 5.0), (0.0, 0.0, 1.0))
    good("a long up vector is only a direction", "c1", (0.0, 0.0, 0.0), 3.0, (0.0, -2.0, 0.0), (0.0, 0.0, 3.0))
    good("a tilted up vector", "c1", (0.0, 0.0, 0.0), 2.0, (1.0, 0.0, 0.0), (0.0, 1.0, 1.0))
    good("a general direction and up", "c1", (0.5, -0.5, 1.0), 4.0, (1.0, 2.0, 3.0), (0.3, -0.2, 1.0))
    good("a direction 1e-8 square to up is accepted", "c2", (0.0, 0.0, 0.0), 1.0, (1e-8, 0.0, 1.0), (0.0, 0.0, 1.0), tol=1e-6)
    good("a short direction with its part square to up 5e-10 of 0.1 is accepted", "c2", (0.0, 0.0, 0.0), 1.0, (5e-10, 0.0, 0.1), (0.0, 0.0, 1.0), tol=1e-6)
    for label, c, r, d, u in (
        ("radius 0", (0.0, 0.0, 0.0), 0.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("radius negative", (0.0, 0.0, 0.0), -1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("radius not a number", (0.0, 0.0, 0.0), NAN, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("radius infinite", (0.0, 0.0, 0.0), INF, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("centre x not a number", (NAN, 0.0, 0.0), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("centre y infinite", (0.0, INF, 0.0), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("centre z not a number", (0.0, 0.0, NAN), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("zero direction", (0.0, 0.0, 0.0), 1.0, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("zero up", (0.0, 0.0, 0.0), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 0.0)),
        ("direction along up", (0.0, 0.0, 0.0), 1.0, (0.0, 0.0, 5.0), (0.0, 0.0, 1.0)),
        ("direction against up", (0.0, 0.0, 0.0), 1.0, (0.0, 0.0, -2.0), (0.0, 0.0, 1.0)),
        ("direction 1e-10 square to up", (0.0, 0.0, 0.0), 1.0, (1e-10, 0.0, 1.0), (0.0, 0.0, 1.0)),
        ("direction exactly 1e-9 square to up", (0.0, 0.0, 0.0), 1.0, (1e-9, 0.0, 1.0), (0.0, 0.0, 1.0)),
        ("direction 5e-9 square to up with a length of 10", (0.0, 0.0, 0.0), 1.0, (5e-9, 0.0, 10.0), (0.0, 0.0, 1.0)),
        ("centre coordinates that sum to not a number", (INF, -INF, 0.0), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("direction y infinite", (0.0, 0.0, 0.0), 1.0, (1.0, INF, 0.0), (0.0, 0.0, 1.0)),
        ("up not a number", (0.0, 0.0, 0.0), 1.0, (1.0, 0.0, 0.0), (NAN, 0.0, 1.0)),
        ("direction not a number", (0.0, 0.0, 0.0), 1.0, (NAN, 0.0, 0.0), (0.0, 0.0, 1.0)),
        ("up infinite", (0.0, 0.0, 0.0), 1.0, (1.0, 0.0, 0.0), (0.0, 0.0, INF)),
    ):
        out.append(case(label, "c3", list(c) + [r] + list(d) + list(u), refuse=True))
    return out


def rect_cases():
    out = []

    def good(label, clause, a, b, h, u, tol=1e-12):
        e = vunit(vsub(b, a))
        s = vsub(u, vscale(e, vdot(u, e)))
        w = vscale(vunit(s), h)
        corners = [a, b, vadd(b, w), vadd(a, w)]
        # a true rectangle: the four sides meet at right angles, and the height is the distance of the raised edge
        assert abs(vdot(vsub(corners[1], corners[0]), vsub(corners[3], corners[0]))) < 1e-9
        assert abs(vnorm(w) - abs(h)) < 1e-12
        out.append(case(label, clause, list(a) + list(b) + [h] + list(u), flat(corners), tol=tol))

    good("a base along x, up z, height 3", "c1", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 3.0, (0.0, 0.0, 1.0))
    good("a base along a slanted floor line", "c1", (0.0, 0.0, 0.0), (3.0, 4.0, 0.0), 2.0, (0.0, 0.0, 1.0))
    good("a negative height goes down", "c1", (1.0, 1.0, 1.0), (1.0, 5.0, 1.0), -2.5, (0.0, 0.0, 1.0))
    good("a long up vector is only a direction", "c1", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 3.0, (0.0, 0.0, 7.0))
    good("a base that rises: the height is square to the base", "c2", (0.0, 0.0, 0.0), (2.0, 0.0, 2.0), 2.0, (0.0, 0.0, 1.0))
    good("a tilted up vector", "c2", (1.0, 2.0, 3.0), (4.0, 2.0, 3.0), 1.0, (1.0, 1.0, 1.0))
    good("an up vector 1e-8 square to the base is accepted", "c2", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, (1.0, 1e-8, 0.0), tol=1e-6)
    good("a base of 2e-9 is accepted", "c2", (0.0, 0.0, 0.0), (2e-9, 0.0, 0.0), 1.0, (0.0, 0.0, 1.0))
    good("a general base in space with a general up vector", "c1", (1.0, -1.0, 2.0), (2.0, 1.0, 4.0), 1.5, (0.3, -0.2, 1.0))
    good("an up vector with a large y part", "c1", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 2.0, (0.0, 3.0, 1.0))
    good("an up vector of length 0.1 with a part square to the base of 5e-10 is accepted", "c2", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, (0.1, 5e-10, 0.0), tol=1e-6)
    for label, a, b, h, u in (
        ("base of exactly 1e-9", (0.0, 0.0, 0.0), (1e-9, 0.0, 0.0), 1.0, (0.0, 0.0, 1.0)),
        ("base of 5e-10", (0.0, 0.0, 0.0), (5e-10, 0.0, 0.0), 1.0, (0.0, 0.0, 1.0)),
        ("equal base ends", (1.0, 1.0, 1.0), (1.0, 1.0, 1.0), 1.0, (0.0, 0.0, 1.0)),
        ("zero up", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (0.0, 0.0, 0.0)),
        ("up along the base", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (2.0, 0.0, 0.0)),
        ("up against the base", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (-2.0, 0.0, 0.0)),
        ("up 1e-10 square to the base", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, (1.0, 1e-10, 0.0)),
        ("up exactly 1e-9 square to the base", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, (1.0, 1e-9, 0.0)),
        ("up of length 10 with a part square to the base of 5e-9", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, (10.0, 5e-9, 0.0)),
        ("up y infinite beside a base along x", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (0.0, INF, 1.0)),
        ("height 0", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 0.0, (0.0, 0.0, 1.0)),
        ("height not a number", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), NAN, (0.0, 0.0, 1.0)),
        ("height infinite", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), INF, (0.0, 0.0, 1.0)),
        ("base end not a number", (0.0, 0.0, 0.0), (NAN, 0.0, 0.0), 1.0, (0.0, 0.0, 1.0)),
        ("up not a number", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (NAN, 0.0, 1.0)),
        ("up infinite", (0.0, 0.0, 0.0), (4.0, 0.0, 0.0), 1.0, (0.0, INF, 1.0)),
    ):
        out.append(case(label, "c3", list(a) + list(b) + [h] + list(u), refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 5 circle fit (D8-RHINO-CENSUS-0433): in = x0, y0, x1, y1, ... ; want = cx, cy, r
# ---------------------------------------------------------------------------------------------------------------------------------
def kasa(points):
    """Exact solution (Fractions) of the algebraic least-squares circle: minimise sum (x^2 + y^2 + D x + E y + F)^2 over D, E, F."""
    n = len(points)
    P = [(Fraction(x), Fraction(y)) for x, y in points]
    sx = sum(p[0] for p in P)
    sy = sum(p[1] for p in P)
    sxx = sum(p[0] ** 2 for p in P)
    syy = sum(p[1] ** 2 for p in P)
    sxy = sum(p[0] * p[1] for p in P)
    z = [p[0] ** 2 + p[1] ** 2 for p in P]
    sz = sum(z)
    sxz = sum(p[0] * zz for p, zz in zip(P, z))
    syz = sum(p[1] * zz for p, zz in zip(P, z))
    # normal equations of  z + D x + E y + F ~ 0
    m = [[sxx, sxy, sx, -sxz], [sxy, syy, sy, -syz], [sx, sy, Fraction(n), -sz]]
    for i in range(3):
        piv = next(r for r in range(i, 3) if m[r][i] != 0)
        m[i], m[piv] = m[piv], m[i]
        for r in range(3):
            if r != i:
                f = m[r][i] / m[i][i]
                m[r] = [a - f * b for a, b in zip(m[r], m[i])]
    D, E, F = (m[i][3] / m[i][i] for i in range(3))
    cx, cy = -D / 2, -E / 2
    r2 = cx * cx + cy * cy - F
    return float(cx), float(cy), float((Decimal(r2.numerator) / Decimal(r2.denominator)).sqrt())


def ratio(points):
    """The collinearity measure of the kernel, computed exactly: det of the centred second moments over the squared spread."""
    n = len(points)
    mx = sum(Fraction(p[0]) for p in points) / n
    my = sum(Fraction(p[1]) for p in points) / n
    suu = sum((Fraction(p[0]) - mx) ** 2 for p in points)
    svv = sum((Fraction(p[1]) - my) ** 2 for p in points)
    suv = sum((Fraction(p[0]) - mx) * (Fraction(p[1]) - my) for p in points)
    return float(abs(suu * svv - suv * suv) / (suu + svv) ** 2)


def arc_points(c, r, deg0, deg1, n):
    return [(c[0] + r * math.cos(math.radians(deg0 + (deg1 - deg0) * k / (n - 1))), c[1] + r * math.sin(math.radians(deg0 + (deg1 - deg0) * k / (n - 1)))) for k in range(n)]


def fit_cases():
    out = []

    def good(label, clause, pts, tol):
        cx, cy, r = kasa(pts)
        out.append(case(label, clause, flat(pts), [cx, cy, r], count=len(pts), tol=tol))

    good("four points on the unit circle", "c1", [(1.0, 0.0), (0.0, 1.0), (-1.0, 0.0), (0.0, -1.0)], 1e-12)
    good("three points of a circle of radius 5 about (3,-2)", "c1", [(8.0, -2.0), (3.0, 3.0), (-2.0, -2.0)], 1e-11)
    good("six points on a circle of radius 5 about (3,-2)", "c1", [(3.0 + 5.0 * math.cos(a), -2.0 + 5.0 * math.sin(a)) for a in (0.1, 1.0, 2.2, 3.5, 4.4, 5.9)], 1e-11)
    good("a half circle only", "c1", arc_points((0.0, 0.0), 2.0, 0.0, 180.0, 7), 1e-11)
    good("a circle far from the origin", "c1", arc_points((1e6, -1e6), 1.0, 10.0, 350.0, 9), 1e-6)
    noisy = [(8.1, -2.0), (3.0, 3.2), (-1.9, -2.1), (3.1, -7.2), (6.4, 1.1), (0.2, 1.3), (5.0, -6.0)]
    good("scattered points: the least-squares solution of the normal equations", "c2", noisy, 1e-9)
    good("scattered points with a repeated point", "c2", noisy + [noisy[0]], 1e-9)
    good("a rectangle's four corners (circle through all of them)", "c2", [(0.0, 0.0), (4.0, 0.0), (4.0, 3.0), (0.0, 3.0)], 1e-12)
    good("an unevenly spaced scatter, the order of the points does not matter", "c2", list(reversed(noisy)), 1e-9)
    # collinearity threshold on both sides: the exact measure of the generated sets lies a factor of ten from 1e-12 on each side
    lo = hi = None
    for k in range(1, 8000):
        th = 1e-6 * 1.002 ** k
        pts = arc_points((0.0, 0.0), 1.0, 0.0, math.degrees(th), 5)
        rt = ratio(pts)
        if lo is None and rt > 3e-12:
            lo = (pts, rt, th)
        if hi is None and rt > 3e-13:
            hi = (pts, rt, th)
        if lo and hi:
            break
    assert hi and lo
    assert 3e-13 < hi[1] < 3.1e-13 and 3e-12 < lo[1] < 3.1e-12, (hi[1], lo[1])
    out.append(case("points that curve very slightly are refused (measure 3e-13)", "c3", flat(arc_points((0.0, 0.0), 1.0, 0.0, math.degrees(hi[2]), 5)), refuse=True))
    # the refused set above has a measure below 1e-12; the accepted set has a measure above it
    out.append(case("points that curve enough are accepted (measure 3e-12)", "c3", flat(lo[0]), [], count=5, tol=0.0))
    for label, pts in (
        ("three points on a line", [(0.0, 0.0), (1.0, 1.0), (2.0, 2.0)]),
        ("points on the x axis", [(0.0, 0.0), (1.0, 0.0), (5.0, 0.0)]),
        ("points on the y axis", [(0.0, 0.0), (0.0, 3.0), (0.0, 5.0), (0.0, -2.0)]),
        ("two points", [(0.0, 0.0), (1.0, 0.0)]),
        ("one point", [(1.0, 1.0)]),
        ("no points", []),
        ("three equal points", [(2.0, 2.0), (2.0, 2.0), (2.0, 2.0)]),
        ("a coordinate not a number", [(0.0, 0.0), (1.0, NAN), (0.0, 1.0), (1.0, 1.0)]),
        ("a coordinate infinite", [(0.0, 0.0), (INF, 0.0), (0.0, 1.0), (1.0, 1.0)]),
    ):
        out.append(case(label, "c3", flat(pts), refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 6 arc from the ends and a radius (D8-RHINO-CENSUS-0435): in = sx, sy, ex, ey, r, bulge ; want = cx, cy, mx, my, sweep_deg, length
# ---------------------------------------------------------------------------------------------------------------------------------
def arc_cases():
    out = []

    def good(label, clause, s, e, r, bulge, tol=1e-11):
        S, E = Decimal(s[0]), Decimal(s[1])
        dx, dy = Decimal(e[0]) - S, Decimal(e[1]) - E
        chord = (dx * dx + dy * dy).sqrt()
        R = Decimal(r)
        h = (R * R - (chord / 2) ** 2).sqrt()
        left = (-dy / chord, dx / chord)
        mid = ((S + Decimal(e[0])) / 2, (E + Decimal(e[1])) / 2)
        cx = mid[0] - bulge * h * left[0]
        cy = mid[1] - bulge * h * left[1]
        mx = mid[0] + bulge * (R - h) * left[0]
        my = mid[1] + bulge * (R - h) * left[1]
        # properties: both ends and the middle are at distance r from the centre; the middle is on the bulge side of the chord
        for px, py in ((S, E), (Decimal(e[0]), Decimal(e[1])), (mx, my)):
            assert abs(((px - cx) ** 2 + (py - cy) ** 2).sqrt() - R) < Decimal("1e-40"), label
        assert (mx - mid[0]) * left[0] * bulge + (my - mid[1]) * left[1] * bulge >= 0
        half = float(chord / 2)
        sweep = 2.0 * math.degrees(math.asin(min(1.0, half / float(R))))
        # the sweep also from the angle between the two radii (the dot product of the unit radius vectors)
        u1 = (S - cx, E - cy)
        u2 = (Decimal(e[0]) - cx, Decimal(e[1]) - cy)
        cosang = float((u1[0] * u2[0] + u1[1] * u2[1]) / (R * R))
        assert abs(math.degrees(math.acos(max(-1.0, min(1.0, cosang)))) - sweep) < 1e-6
        out.append(case(label, clause, [s[0], s[1], e[0], e[1], r, bulge], [float(cx), float(cy), float(mx), float(my), sweep, float(R) * math.radians(sweep)], tol=tol))

    good("chord along x, bulge to the left", "c1", (0.0, 0.0), (6.0, 0.0), 5.0, 1)
    good("chord along x, bulge to the right", "c1", (0.0, 0.0), (6.0, 0.0), 5.0, -1)
    good("chord along y, bulge to the left", "c1", (1.0, -1.0), (1.0, 7.0), 5.0, 1)
    good("diagonal chord, bulge to the right", "c1", (-2.0, 1.0), (4.0, 9.0), 13.0, -1)
    good("a short chord of a large circle", "c2", (0.0, 0.0), (1.0, 0.0), 100.0, 1)
    good("a semicircle when the diameter equals the chord", "c2", (0.0, 0.0), (4.0, 0.0), 2.0, 1)
    good("a chord 20 percent of a diameter", "c2", (0.0, 0.0), (2.0, 0.0), 5.0, -1)
    good("non-binary decimal coordinates", "c2", (0.1, 0.2), (3.3, -1.7), 2.5, 1, tol=1e-11)
    good("a chord of 2e-9 is accepted", "c2", (0.0, 0.0), (2e-9, 0.0), 1.0, 1, tol=1e-8)
    for label, inp in (
        ("chord exactly 1e-9", [0.0, 0.0, 1e-9, 0.0, 1.0, 1]),
        ("chord 5e-10", [0.0, 0.0, 5e-10, 0.0, 1.0, 1]),
        ("equal ends", [1.0, 1.0, 1.0, 1.0, 1.0, 1]),
        ("radius 0", [0.0, 0.0, 6.0, 0.0, 0.0, 1]),
        ("radius negative", [0.0, 0.0, 6.0, 0.0, -5.0, 1]),
        ("radius not a number", [0.0, 0.0, 6.0, 0.0, NAN, 1]),
        ("radius infinite", [0.0, 0.0, 6.0, 0.0, INF, 1]),
        ("diameter shorter than the chord", [0.0, 0.0, 4.0000001, 0.0, 2.0, 1]),
        ("bulge 0", [0.0, 0.0, 6.0, 0.0, 5.0, 0]),
        ("bulge 2", [0.0, 0.0, 6.0, 0.0, 5.0, 2]),
        ("bulge -2", [0.0, 0.0, 6.0, 0.0, 5.0, -2]),
    ):
        out.append(case(label, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# curves of the foot row: kind 0 circle, kind 1 ellipse (centre, semi axes, turn in degrees), kind 2 straight segment
# ---------------------------------------------------------------------------------------------------------------------------------
def ell_point(c, a, b, rot, t):
    z = complex(c[0], c[1]) + cmath.exp(1j * math.radians(rot)) * complex(a * math.cos(t), b * math.sin(t))
    return z.real, z.imag


def foot_cases():
    out = []

    def circ(c, r, p):
        d = math.hypot(p[0] - c[0], p[1] - c[1])
        return (c[0] + r * (p[0] - c[0]) / d, c[1] + r * (p[1] - c[1]) / d)

    def seg(a, b, p):
        ab = (b[0] - a[0], b[1] - a[1])
        t = ((p[0] - a[0]) * ab[0] + (p[1] - a[1]) * ab[1]) / (ab[0] ** 2 + ab[1] ** 2)
        assert 0.0 <= t <= 1.0
        return (a[0] + t * ab[0], a[1] + t * ab[1])

    def ell(c, a, b, rot, p):
        # dense scan for the nearest point, then Newton on the derivative of the squared distance; the foot must be perpendicular
        best = min(range(20000), key=lambda i: math.dist(ell_point(c, a, b, rot, 2 * math.pi * i / 20000), p))
        t = 2 * math.pi * best / 20000
        for _ in range(60):
            h = 1e-6
            f = lambda tt: math.dist(ell_point(c, a, b, rot, tt), p) ** 2
            d1 = (f(t + h) - f(t - h)) / (2 * h)
            d2 = (f(t + h) - 2 * f(t) + f(t - h)) / (h * h)
            t -= d1 / d2
        q = ell_point(c, a, b, rot, t)
        tang = cmath.exp(1j * math.radians(rot)) * complex(-a * math.sin(t), b * math.cos(t))
        dq = complex(q[0] - p[0], q[1] - p[1])
        assert abs((dq.conjugate() * tang).real) < 1e-6 * abs(dq) * abs(tang)
        return q

    def add(label, clause, kind, c, a, b, rot, p, foot, tol=1e-6):
        out.append(case(label, clause, [kind, c[0], c[1], a, b, rot, p[0], p[1]], list(foot), tol=tol))

    def no(label, clause, kind, c, a, b, rot, p):
        out.append(case(label, clause, [kind, c[0], c[1], a, b, rot, p[0], p[1]], refuse=True))

    add("circle of radius 2 from (5,0)", "c1", 0, (0.0, 0.0), 2.0, 2.0, 0.0, (5.0, 0.0), circ((0, 0), 2.0, (5.0, 0.0)))
    add("circle of radius 2 about (1,-1) from (-3,2)", "c1", 0, (1.0, -1.0), 2.0, 2.0, 0.0, (-3.0, 2.0), circ((1.0, -1.0), 2.0, (-3.0, 2.0)))
    add("circle of radius 5 from a point inside", "c1", 0, (0.0, 0.0), 5.0, 5.0, 0.0, (1.0, 2.0), circ((0, 0), 5.0, (1.0, 2.0)))
    add("segment along x from (3,4)", "c1", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (3.0, 4.0), (3.0, 0.0))
    add("slanted segment from (6,-2)", "c1", 2, (0.0, 0.0), 6.0, 8.0, 0.0, (9.0, 2.0), seg((0.0, 0.0), (6.0, 8.0), (9.0, 2.0)))
    add("a point square to the segment end gives the end", "c2", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (10.0, 5.0), (10.0, 0.0))
    add("a point 2e-6 off the square to the end is accepted", "c2", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (10.000002, 5.0), (10.0, 0.0))
    add("ellipse 4 by 2 from (7,1)", "c3", 1, (0.0, 0.0), 4.0, 2.0, 0.0, (7.0, 1.0), ell((0.0, 0.0), 4.0, 2.0, 0.0, (7.0, 1.0)))
    add("ellipse 4 by 2 turned 30 degrees from (3,5)", "c3", 1, (1.0, 2.0), 4.0, 2.0, 30.0, (3.0, 5.0), ell((1.0, 2.0), 4.0, 2.0, 30.0, (3.0, 5.0)))
    add("ellipse 3 by 5 turned -70 degrees from a point inside", "c3", 1, (0.5, 0.5), 3.0, 5.0, -70.0, (1.0, 0.7), ell((0.5, 0.5), 3.0, 5.0, -70.0, (1.0, 0.7)))
    add("a point 5e-10 off a short segment still gets a line", "c2", 2, (0.0, 0.0), 1.0, 0.0, 0.0, (0.5, 5e-10), (0.5, 0.0))
    add("a point 2e-12 off a short segment (just above the 1e-12 limit) gets a line", "c2", 2, (0.0, 0.0), 1.0, 0.0, 0.0, (0.5, 2e-12), (0.5, 0.0))
    add("a point 5e-11 off a short segment gets a line", "c2", 2, (0.0, 0.0), 1.0, 0.0, 0.0, (0.5, 5e-11), (0.5, 0.0))
    add("a point square to the end to within a dot product of 9e-7 is accepted", "c2", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (10.0000045, 5.0), (10.0, 0.0))
    no("a point square to the end only to a dot product of 1.5e-6 is refused", "c4", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (10.0000075, 5.0))
    no("a point exactly 1e-12 from a short segment", "c4", 2, (0.0, 0.0), 1.0, 0.0, 0.0, (0.5, 1e-12))
    no("a point on the segment", "c4", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (3.0, 0.0))
    no("a point on the circle", "c4", 0, (0.0, 0.0), 2.0, 2.0, 0.0, (2.0, 0.0))
    no("beyond the end of the segment", "c4", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (12.0, 5.0))
    no("a point 2e-5 off the square to the segment end", "c4", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (10.00002, 5.0))
    no("beyond the other end of the segment", "c4", 2, (-10.0, 0.0), 10.0, 0.0, 0.0, (-14.0, -3.0))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 9 chamfer of a corner (D8-RHINO-CENSUS-0443): in = p0 xyz, corner xyz, p1 xyz, d0, d1 ; want = T0 xyz, T1 xyz ; count = outcome (0 built, 1 refused by exception, 2 too large)
# ---------------------------------------------------------------------------------------------------------------------------------
def chamfer_cases():
    out = []

    def good(label, clause, p0, c, p1, d0, d1, tol=1e-12):
        u = vunit(vsub(p0, c))
        v = vunit(vsub(p1, c))
        t0 = vadd(c, vscale(u, d0))
        t1 = vadd(c, vscale(v, d1))
        out.append(case(label, clause, list(p0) + list(c) + list(p1) + [d0, d1], list(t0) + list(t1), count=0, tol=tol))

    def bad(label, clause, p0, c, p1, d0, d1, outcome):
        out.append(case(label, clause, list(p0) + list(c) + list(p1) + [d0, d1], refuse=True, count=outcome))

    good("a right corner, distances 2 and 3", "c1", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, 3.0)
    good("equal distances", "c1", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 4.0, 4.0)
    good("a corner in space", "c1", (6.0, 2.0, 3.0), (1.0, 2.0, 3.0), (1.0, 2.0, 15.0), 1.5, 2.5)
    good("an oblique corner away from the origin", "c1", (7.0, -1.0, 2.0), (2.0, 3.0, 1.0), (-4.0, 8.0, 5.0), 2.0, 3.0)
    good("distances unequal and the legs of unequal length", "c1", (3.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 20.0, 0.0), 0.5, 7.0)
    good("a straight line through the corner is accepted", "c2", (-5.0, 0.0, 0.0), (0.0, 0.0, 0.0), (5.0, 0.0, 0.0), 2.0, 2.0)
    good("distance just under the leg length", "c2", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 9.999999, 1.0)
    bad("first distance equals its leg", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 10.0, 2.0, 2)
    bad("second distance equals its leg", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, 10.0, 2)
    bad("first distance beyond its leg", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 11.0, 2.0, 2)
    bad("second distance beyond its leg", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, 11.0, 2)
    bad("first distance 0", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 0.0, 2.0, 1)
    bad("second distance 0", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, 0.0, 1)
    bad("first distance negative", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), -1.0, 2.0, 1)
    bad("second distance negative", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, -1.0, 1)
    bad("a distance not a number", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), NAN, 2.0, 1)
    bad("first end equal to the corner", "c3", (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 10.0, 0.0), 2.0, 2.0, 1)
    bad("last end equal to the corner", "c3", (10.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), 2.0, 2.0, 1)
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 10 contours at a spacing (D8-RHINO-CENSUS-0480)
#   in = kind, curve numbers (line: x0 y0 z0 x1 y1 z1 ; circle in the xz plane: cx cy cz r 0 0), origin xyz, normal xyz, spacing, tolerance
#   want = offset, x, y, z per hit ; count = number of hits (-1 for refusals: exception when refuse)
# ---------------------------------------------------------------------------------------------------------------------------------
def contour_cases():
    out = []

    def line(label, clause, a, b, o, n, sp, hits, tol=1e-9, ptol=1e-8):
        """hits: list of (offset, z); the points lie on the line a-b at those heights; ordered by offset"""
        want = []
        for off, z in sorted(hits):
            frac = (z - a[2]) / (b[2] - a[2])
            want += [off, a[0] + frac * (b[0] - a[0]), a[1] + frac * (b[1] - a[1]), z, frac]
        out.append(case(label, clause, [0] + list(a) + list(b) + list(o) + list(n) + [sp, tol], want, count=len(hits), tol=ptol))

    a, b = (0.0, 0.0, 0.0), (10.0, 4.0, 7.0)
    up = (0.0, 0.0, 1.0)
    line("a rising line, spacing 2 from the origin plane", "c1", a, b, (0.0, 0.0, 0.0), up, 2.0, [(2.0 * k, 2.0 * k) for k in range(0, 4)])
    a2, b2 = (0.0, 0.0, 0.0), (12.0, -6.0, 6.0)
    line("a line that ends exactly on a plane includes both ends", "c1", a2, b2, (0.0, 0.0, 0.0), up, 2.0, [(2.0 * k, 2.0 * k) for k in range(0, 4)])
    line("a base plane above the start moves the levels", "c1", a, b, (0.0, 0.0, 1.0), up, 2.0, [(2.0 * k, 1.0 + 2.0 * k) for k in range(0, 4)])
    line("a plane normal of length 3 is only a direction", "c1", a, b, (0.0, 0.0, 0.0), (0.0, 0.0, 3.0), 2.0, [(2.0 * k, 2.0 * k) for k in range(0, 4)])
    line("a downward normal reverses the offsets and the order", "c1", a, b, (0.0, 0.0, 0.0), (0.0, 0.0, -1.0), 2.0, [(-2.0 * k, 2.0 * k) for k in range(0, 4)])
    line("a spacing larger than the extent gives only the plane through the start", "c1", a, b, (0.0, 0.0, 0.0), up, 10.0, [(0.0, 0.0)])
    line("a line below the base plane gives negative offsets", "c1", (0.0, 0.0, -5.0), (5.0, 0.0, -1.0), (0.0, 0.0, 0.0), up, 2.0, [(-4.0, -4.0), (-2.0, -2.0)])
    line("a line parallel to the planes and off them gives nothing", "c1", (0.0, 0.0, 1.0), (5.0, 0.0, 1.0), (0.0, 0.0, 0.0), up, 2.0, [])
    line("spacing 0.5 over a short line", "c2", (0.0, 0.0, 0.0), (1.0, 2.0, 1.0), (0.0, 0.0, 0.0), up, 0.5, [(0.5 * k, 0.5 * k) for k in range(0, 3)])
    line("spacing 0.5 over a line that runs below the base plane", "c2", (0.0, 0.0, -2.0), (1.0, 2.0, 1.0), (0.0, 0.0, 0.0), up, 0.5, [(0.5 * k, 0.5 * k) for k in range(-4, 3)])
    # end-point planes whose number is an integer only up to rounding: z = 3 * 0.7 is 2.0999999999999996, and z / 0.7 is 2.9999999999999996 (just below 3);
    # the same for -z (just above -3) at the low end and for 6 * 0.35 -> 5.999999999999999.  A plane through an end point must still be used.
    s7, s35 = 0.7, 0.35
    line("an end point on plane 3 of spacing 0.7 (height over spacing just below 3) keeps plane 3", "c1", (0.0, 0.0, 0.0), (1.0, 2.0, 3 * s7), (0.0, 0.0, 0.0), up, s7, [(k * s7, k * s7) for k in range(0, 4)])
    line("a start point on plane -3 of spacing 0.7 (height over spacing just above -3) keeps plane -3", "c1", (0.0, 0.0, -3 * s7), (1.0, 2.0, 0.0), (0.0, 0.0, 0.0), up, s7, [(k * s7, k * s7) for k in range(-3, 1)])
    line("both ends on planes 3 and -3 of spacing 0.7 keep all seven planes", "c1", (0.0, 0.0, -3 * s7), (1.0, 2.0, 3 * s7), (0.0, 0.0, 0.0), up, s7, [(k * s7, k * s7) for k in range(-3, 4)])
    line("an end point on plane 6 of spacing 0.35 (height over spacing 5.999999999999999) keeps plane 6", "c2", (0.0, 0.0, 0.0), (1.0, 2.0, 6 * s35), (0.0, 0.0, 0.0), up, s35, [(k * s35, k * s35) for k in range(0, 7)])
    line("a start point on plane -6 of spacing 0.35 keeps plane -6", "c2", (0.0, 0.0, -6 * s35), (1.0, 2.0, 0.0), (0.0, 0.0, 0.0), up, s35, [(k * s35, k * s35) for k in range(-6, 1)])
    out.append(case("a line split in two spans by a middle control point gives one point, not two, on the plane through the middle", "c2",
                    [2, 0, 0, 0, 4, 0, 4, 0, 0, 0, 0, 0, 1, 2.0, 1e-9],
                    [0.0, 0.0, 0.0, 0.0, 0.0, 2.0, 2.0, 0.0, 2.0, 0.5, 4.0, 4.0, 0.0, 4.0, 1.0], count=3, tol=1e-8))
    out.append(case("a curve without control points gives no points", "c4", [3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2.0, 1e-9], [], count=0))
    # circle of radius 5 about (1, 2, 0.5) in the xz plane (parameter runs from the x direction towards z): two points on every level that cuts it;
    # above the centre the right-hand point comes first, below it the left-hand one
    cx, cy, cz, r = 1.0, 2.0, 0.5, 5.0

    def circle_hits(levels):
        want = []
        for off, z in levels:
            dz = z - cz
            assert abs(dz) < r and dz != 0.0
            dx = math.sqrt(r * r - dz * dz)
            pair = [(cx + dx, z), (cx - dx, z)] if dz > 0 else [(cx - dx, z), (cx + dx, z)]
            for x, zz in pair:
                want += [off, x, cy, zz, -1.0]
        return want

    out.append(case("a circle in the xz plane, spacing 2: two points on each of five levels", "c3", [1, cx, cy, cz, r, 0, 0, 0, 0, 0, 0, 0, 1, 2.0, 1e-9],
                    circle_hits([(2.0 * k, 2.0 * k) for k in range(-2, 3)]), count=10, tol=1e-8))
    out.append(case("the circle with the base plane at height 0.75: shifted levels", "c3", [1, cx, cy, cz, r, 0, 0, 0, 0, 0.75, 0, 0, 1, 2.0, 1e-9],
                    circle_hits([(2.0 * k, 0.75 + 2.0 * k) for k in range(-2, 3)]), count=10, tol=1e-8))
    # a line of 100001 planes is the most that is accepted (last - first = 100000); 100002 planes are refused
    out.append(case("a line crossing 100001 planes at spacing 1 is accepted", "c4", [0, 0, 0, 0, 1, 0, 100000, 0, 0, 0, 0, 0, 1, 1.0, 1e-9], [], count=100001))
    out.append(case("a line needing 100002 planes at spacing 1 is refused", "c4", [0, 0, 0, 0, 1, 0, 100001, 0, 0, 0, 0, 0, 1, 1.0, 1e-9], refuse=True))
    out.append(case("a line from -50000 to 50000 at spacing 1 (100001 planes) is accepted", "c4", [0, 0, 0, -50000, 1, 0, 50000, 0, 0, 0, 0, 0, 1, 1.0, 1e-9], [], count=100001))
    out.append(case("a line from -50001 to 50001 at spacing 1 (100003 planes) is refused", "c4", [0, 0, 0, -50001, 1, 0, 50001, 0, 0, 0, 0, 0, 1, 1.0, 1e-9], refuse=True))
    for label, sp, tl in (("spacing 0", 0.0, 1e-9), ("spacing negative", -1.0, 1e-9), ("spacing not a number", NAN, 1e-9), ("spacing infinite", INF, 1e-9), ("tolerance 0", 2.0, 0.0), ("tolerance negative", 2.0, -1e-9), ("tolerance not a number", 2.0, NAN), ("tolerance infinite", 2.0, INF), ("spacing so small that it needs over 100000 planes", 1e-6, 1e-9)):
        out.append(case(label, "c4", [0] + list(a) + list(b) + [0, 0, 0, 0, 0, 1, sp, tl], refuse=True))
    out.append(case("a plane with a zero normal gives no points", "c4", [0] + list(a) + list(b) + [0, 0, 0, 0, 0, 0, 2.0, 1e-9], [], count=0))
    return out


ROWS_DEF = [
    dict(id="D8-RHINO-CENSUS-0001", split="D8-RHINO-SPLITB-5901", test="extra::FamCensusNineStar", op="star", fn="StarCorners", cases=star_cases,
         statement="The kernel gives the corners of a star by centre, outer radius, inner radius, point count and turn (kernel StarCorners): the outer corners lie on the outer circle, the first at the stated turn in degrees from the x axis and the others every 360 / n degrees counter-clockwise, and between two outer corners, half a step further round, lies an inner corner on the inner circle; the 2 n corners are listed outer, inner, outer, inner; a point count below 3 or above 10000, a radius that is zero, negative or not finite, and a turn or centre that is not finite are refused and leave the list empty.",
         oracle="complex exponentials (centre + r e^(i angle))",
         clauses=[("c1", "the corners equal the complex-exponential closed form for 3, 4, 5, 6 and 10 points, turns of 0, 90, -30, 17.5, 45 and 720 degrees and off-origin centres"),
                  ("c2", "2 n corners come back (6 for 3 points, 14 for 7, 20000 for 10000) in the order outer, inner, outer, inner"),
                  ("c3", "a point count of 2, 10001 or negative, a zero, negative, NaN or infinite radius (each radius alone), a NaN or infinite turn and a NaN or infinite centre are refused with an empty list; a radius of 1e-9 and 1e-12 is accepted")],
         rest="drawing the star by picking the centre and a corner on screen, the live preview, the choice of a second radius by pointing, making a closed curve object of the corners and the construction plane",
         ),
    dict(id="D8-RHINO-CENSUS-0436", split="D8-RHINO-SPLITB-5902", test="extra::FamCensusNineEllipseAxis", op="axis", fn="EllipseFromAxisAndSide", cases=axis_cases,
         statement="The kernel gives the ellipse whose first axis runs between two end points and whose second axis reaches a third point (kernel EllipseFromAxisAndSide): the centre is the middle of the two ends, the first half axis is half their distance, the second half axis is the distance of the third point from the line through the two ends, and the second direction is square to the first and points towards the third point; two ends 1e-9 apart or less, a third point 1e-9 from that line or nearer and a coordinate that is not finite are refused.",
         oracle="complex division into the frame of the axis",
         clauses=[("c1", "centre, both half axes and both unit directions equal the closed form for horizontal, vertical, diagonal, reversed and off-centre second ends and for a second half axis longer than the first"),
                  ("c2", "a side distance of 5e-9 and an axis of 2e-9 are accepted with the closed-form values"),
                  ("c3", "equal ends, an axis of exactly 1e-9 and of 5e-10, a second end on the axis, beyond it, at exactly 1e-9 and at 5e-10 from the line, and each coordinate not a number or infinite are refused")],
         rest="picking the axis ends and the second axis end on screen, the live preview, making the curve object (a NURBS ellipse with its parameter frame) and the construction plane",
         ),
    dict(id="D8-RHINO-CENSUS-0437", split="D8-RHINO-SPLITB-5903", test="extra::FamCensusNineEllipseFoci", op="foci", fn="EllipseFromFoci", cases=foci_cases,
         statement="The kernel gives the ellipse with two foci that passes through a point (kernel EllipseFromFoci): the centre is the middle of the foci, the major half axis is half the sum of the distances from the point to the foci, the minor half axis is the square root of the difference of the squares of the major half axis and half the focal distance, and the major direction is the unit vector from the first to the second focus (the x axis when the foci are 2e-12 apart or less); a point making the minor half axis zero (the segment between the foci) and a coordinate that is not finite are refused.",
         oracle="the focal sum and Decimal square roots",
         clauses=[("c1", "centre, major and minor half axes and direction equal the closed form for foci on the x axis (3-4-5), swapped foci, a point at a vertex, vertical and slanted foci and a point between the foci and the curve"),
                  ("c2", "coinciding foci give a circle with the x axis direction; foci 4e-12 apart take the direction from the foci and foci 2e-12 apart or less take the x axis; a point 1e-8 beyond a focus is accepted"),
                  ("c3", "a point on the segment between the foci, on a focus, 1e-10 from a focus, the point on coinciding foci and each coordinate not a number or infinite are refused")],
         rest="picking the foci and the point on screen, the live preview, making the curve object (a NURBS ellipse) and the construction plane",
         ),
    dict(id="D8-RHINO-CENSUS-0432", split="D8-RHINO-SPLITB-5904", test="extra::FamCensusNineCircleUpright", op="circle", fn="UprightCircle", cases=circle_cases,
         statement="The kernel gives the placement of a circle that stands upright on the construction plane (kernel UprightCircle): with the up direction as a unit vector, the circle's plane is spanned by that direction and the part of the stated direction that is square to it (turned to a unit vector), its normal is that part crossed with up, its highest point is the centre plus radius times up and its far end is the centre plus radius times the across vector; a radius that is zero, negative or not finite, a centre that is not finite, a zero or non-finite direction or up vector and a direction along up (the part square to up shorter than 1e-9 of the direction) are refused.",
         oracle="vector algebra with property assertions",
         clauses=[("c1", "across, up, normal, highest point and far end equal the closed form for directions x, y, diagonal, tilted out of the floor, a long up vector, a tilted up vector and a general direction"),
                  ("c2", "a direction whose part square to up is 1e-8 of its length is accepted"),
                  ("c3", "radius 0, negative, NaN or infinite, a non-finite centre, a zero direction or up vector, a direction along or against up, a part square to up of 1e-10 and a NaN direction or infinite up are refused")],
         rest="picking the centre and the radius point on screen, the live preview, making the circle curve object from the frame, choosing the up direction from the construction plane or a view and the rule that picks the plane direction from the second point",
         ),
    dict(id="D8-RHINO-CENSUS-0438", split="D8-RHINO-SPLITB-5905", test="extra::FamCensusNineRectangleUpright", op="rect", fn="UprightRectangle", cases=rect_cases,
         statement="The kernel gives the four corners of a rectangle that stands on a base segment (kernel UprightRectangle): in order the two base ends, then the second and the first base end moved by the height along the part of the up vector that is square to the base (turned to a unit vector, a negative height goes the other way), so the sides meet at right angles; a base of 1e-9 or less, a zero or non-finite up vector, an up vector along the base (its part square to the base shorter than 1e-9 of its length) and a height that is zero or not finite are refused.",
         oracle="vector algebra with rectangle property assertions",
         clauses=[("c1", "corners equal the closed form for a base along x, a slanted floor base, a negative height and a long up vector"),
                  ("c2", "a rising base uses the part of up square to it, a tilted up vector works, an up vector 1e-8 off square and a base of 2e-9 are accepted"),
                  ("c3", "a base of exactly 1e-9 and 5e-10, equal ends, a zero up, an up along or against the base, an up 1e-10 off the base direction, a height of 0, NaN or infinity and non-finite coordinates are refused")],
         rest="picking the base corners and the height on screen, the live preview, making the closed polyline object, the choice of up from the construction plane or a view and the rectangle-by-three-points variants",
         ),
    dict(id="D8-RHINO-CENSUS-0433", split="D8-RHINO-SPLITB-5906", test="extra::FamCensusNineCircleFit", op="fit", fn="FitCircle", cases=fit_cases,
         statement="The kernel gives the circle that best fits a set of points in the algebraic least-squares sense (kernel FitCircle): the centre and radius minimise the sum over the points of (squared distance from the centre minus squared radius) squared, which is the solution of the three linear normal equations; exact circles are recovered to rounding, fewer than 3 points, a coordinate that is not finite and points that lie nearly on a straight line (determinant of the centred moments at most 1e-12 of the squared spread) are refused.",
         oracle="exact Fraction solution of the normal equations",
         clauses=[("c1", "points on a circle (4 on the unit circle, 3 and 6 on a circle of radius 5, a half circle and a circle a million units from the origin) give its centre and radius"),
                  ("c2", "scattered points (with a repeated point, in either order, and a rectangle's corners) give the exact least-squares solution of the normal equations"),
                  ("c3", "an arc whose straightness measure is below 1e-12 (3e-13) is refused and one above it (3e-12) accepted; points on a line, on the axes, fewer than 3 points, equal points and a NaN or infinite coordinate are refused")],
         rest="picking the points, the geometric (true least-squares distance) fit that differs from the algebraic one on scattered data, circles in space and the plane of the points, the preview and making the curve object",
         ),
    dict(id="D8-RHINO-CENSUS-0435", split="D8-RHINO-SPLITB-5907", test="extra::FamCensusNineArcRadius", op="arc", fn="ArcFromEndsAndRadius", cases=arc_cases,
         statement="The kernel gives the shorter arc of a stated radius through two end points (kernel ArcFromEndsAndRadius): it bulges to the left (bulge 1) or the right (bulge -1) of the way from the first to the second end, its centre is on the other side of the chord at distance the square root of the squared radius minus the squared half chord, its middle point is the point of the arc halfway along it, its sweep is 2 asin(half chord / radius) in degrees (at most 180) and its length radius times the sweep in radians; a chord of 1e-9 or less, a radius that is not finite and greater than 0, a diameter shorter than the chord and a bulge other than 1 and -1 are refused.",
         oracle="Decimal closed form with geometric property assertions (equal radii, bulge side, angle between the radii)",
         clauses=[("c1", "centre and middle point equal the closed form on both sides of horizontal, vertical and diagonal chords"),
                  ("c2", "sweep and length equal the closed form for a short chord of a large circle, a semicircle (diameter equal to the chord), a chord of 20 percent of the diameter and decimal coordinates; a chord of 2e-9 is accepted"),
                  ("c3", "a chord of exactly 1e-9 and 5e-10, equal ends, a radius of 0, negative, NaN or infinity, a diameter shorter than the chord by 1e-7 and bulges 0, 2 and -2 are refused")],
         rest="picking the end points and the radius on screen, the choice of the longer arc, the live preview, making the arc curve object, the direction option and the construction plane",
         ),
    dict(id="D8-RHINO-CENSUS-0426", split="D8-RHINO-SPLITB-5908", test="extra::FamCensusNineLinePerpendicular", op="foot", fn="LinePerpendicularToCurve", cases=foot_cases,
         statement="The kernel gives the line from a point to the foot of the perpendicular on a curve (kernel LinePerpendicularToCurve): the foot is the nearest point of the curve and must be square to the curve there (the unit vector from the point to it makes a dot product of at most 1e-6 with the unit tangent; 9e-7 is accepted and 1.5e-6 refused); for a circle, a straight segment and an ellipse the foot equals the closed form; a point 1e-12 or less from the curve (2e-12 is accepted) and a nearest point that is an end of the curve with a non-square tangent give no line.",
         oracle="circle projection, segment projection and a dense scan with Newton refinement for the ellipse",
         clauses=[("c1", "circles (from outside and inside) and straight segments give the foot of the closed form"),
                  ("c2", "a point square to the segment end gives the end; one 2e-6 off square is still accepted (dot product 4e-7), and points 5e-10, 5e-11 and 2e-12 off a short segment get a line; one 4.5e-6 off square (dot product 9e-7) is accepted"),
                  ("c3", "ellipses (axis-aligned, turned 30 and -70 degrees, from outside and inside) give the dense-scan foot, perpendicular to 1e-6"),
                  ("c4", "a point on a segment or a circle, exactly 1e-12 from a short segment, beyond either end of a segment and points 7.5e-6 and 2e-5 off square to the end (dot products 1.5e-6 and 4e-6) give no line")],
         rest="the nearest-point search of the curve itself, curves other than circles, ellipses and straight segments, points within 1e-11 of the curve, several perpendiculars from one point and the live preview",
         ),
    dict(id="D8-RHINO-CENSUS-0443", split="D8-RHINO-SPLITB-5909", test="extra::FamCensusNineChamferCorner", op="chamfer", fn="NurbsCurve::ChamferCorner", cases=chamfer_cases,
         statement="The kernel gives the polyline that joins two legs through a chamfer (kernel NurbsCurve::ChamferCorner): from the first end, the corner point cut back along the first leg by the first distance, the corner cut back along the second leg by the second distance and the second end, as one degree-1 curve of four points; a distance of 0, negative or not a number and a leg end equal to the corner are refused with an exception, and a distance equal to or longer than its leg is reported as too large and leaves the result unchanged; a straight line through the corner is accepted.",
         oracle="exact unit-vector arithmetic",
         clauses=[("c1", "the two cut points equal the corner moved along the unit leg vectors by the distances, for right, oblique and spatial corners, equal and unequal distances"),
                  ("c2", "the curve has degree 1 and four points starting at the first end and finishing at the second; a straight line through the corner and a distance of 9.999999 on a leg of 10 are accepted"),
                  ("c3", "a distance equal to or above its leg gives 'too large' and leaves a prefilled result unchanged; a distance of 0, negative or NaN and either end equal to the corner throw")],
         rest="trimming or extending real curves and joining the pieces into one curve object, chamfer between curves that are not straight, the live preview and picking the legs on screen",
         ),
    dict(id="D8-RHINO-CENSUS-0480", split="D8-RHINO-SPLITB-5910", test="extra::FamCensusNineContourSpacing", op="contour", fn="ContourCurvePoints", cases=contour_cases,
         statement="The kernel gives the points where evenly spaced parallel planes cut a curve (kernel ContourCurvePoints): the planes are the base plane moved along its unit normal by whole multiples of the spacing (offsets are signed multiples along that normal, so a downward normal gives negative offsets for planes above); the points come back in order of offset (the order of the points within one plane is produced by the plane-intersection routine the function calls, which is not claimed code), and each carries its curve parameter (for a straight line the fraction of the way along it), every plane that meets the curve (including one through an end point, also when the end height divided by the spacing is a whole number only up to rounding, as for 3 times 0.7) gives its points, and they come back with their offset; a spacing or tolerance that is zero, negative or not finite and a spacing so small that the last plane number minus the first exceeds 100000 (so a line crossing 100001 planes is accepted and one crossing 100002 is refused) are refused with an exception, a zero normal and a curve without control points give no points.",
         oracle="plane and straight-line / circle closed forms",
         clauses=[("c1", "straight lines cut by spacing-2 planes (rising, ending on a plane, ending on a plane whose number is a whole number only up to rounding at the high end and at the low end, offset base plane, long and downward normals, large spacing, below the base, parallel to the planes) give the closed-form points and offsets"),
                  ("c2", "a spacing of 0.5 over a short line gives the closed-form points (a plane through the join of two spans of one line also gives one point, not two; that is a check of the plane-intersection routine and is not claimed)"),
                  ("c3", "a circle cut by spacing-2 planes gives two points per level in the closed form (their order within a level is the routine's and is not claimed; the table lists right-hand first above the centre, left-hand first below it), with the base plane at the origin and at height 0.75"),
                  ("c4", "a line crossing exactly 100001 planes (from 0 to 100000, or from -50000 to 50000; last plane number minus first = 100000) is accepted and ones crossing 100002 and 100003 planes (difference above 100000) are refused with an exception; a spacing or tolerance of 0, negative, NaN or infinite and a spacing of 1e-6 over this extent throw; a zero plane normal gives no points")],
         rest="the order of the points within one plane and the single point at the join of two spans (both come from the plane-intersection routine, not from this function), curves whose coordinates are so large against the spacing (above about a million times it) that rounding could hide an end plane, the choice of the spacing from a count of contours, the direction of the cutting planes from a picked line, contours of surfaces, solids and meshes (the object-based command), the live preview and grouping the points into curves",
         ),
]


def fmt_case(c):
    ins = ", ".join(cd(v) for v in c["inp"])
    wnt = ", ".join(cd(v) for v in c["want"])
    return "    {%s, %s, %s, {%s}, {%s}, %d, %s}," % (cs(c["label"]), cs(c["clause"]), "true" if c["refuse"] else "false", ins, wnt, c["count"], cd(c["tol"]))


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_census9.py - do not edit; regenerate with the script.",
            "// Case tables of the census9 family; every expected value is computed by the Python oracle in the generator.",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_censusnine_types.h"', "", "namespace fam_censusnine {"]
    tests = ["// GENERATED by tools/xo/family_harness/gen_census9.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusnine_data.h through fam_censusnine_support.h.",
             '#include "data/fam_censusnine_data.h"', '#include "fam_censusnine_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for rd in ROWS_DEF:
        cases = rd["cases"]()
        data.append("inline const std::vector<Case> k_%s = {" % rd["op"])
        data.extend(fmt_case(c) for c in cases)
        data.append("};")
        groups = {}
        for c in cases:
            groups[c["clause"]] = groups.get(c["clause"], 0) + 1
        for cid, _ in rd["clauses"]:
            assert cid in groups, (rd["id"], cid)
        assert set(groups) == set(c for c, _ in rd["clauses"]), (rd["id"], groups)
        name = rd["test"].split("::")[1]
        tests.append("D8_EXTRA_TEST(%s) {" % name)
        for cid, _ in rd["clauses"]:
            tests.append("  // clause: %s %s" % (rd["id"], cid))
            tests.append('  fam_censusnine::Check_%s("%s", fam_censusnine::k_%s, "%s");' % (rd["op"], rd["id"], rd["op"], cid))
        tests.append("}")
        tests.append("")
        corpus = "fam_censusnine_tests.cpp with data/fam_censusnine_data.h (gen_census9.py): %d cases in %d clause groups (%s) against %s" % (
            len(cases), len(groups), ", ".join("%s %d" % (c, groups[c]) for c, _ in rd["clauses"]), rd["oracle"])
        rows.append(dict(id=rd["id"], split_id=rd["split"], test=rd["test"], program="rhino", op=rd["fn"], statement=rd["statement"], corpus=corpus,
                         tolerance={"class": "TOLERANCE", "threshold": "numbers within the tolerance column of each case (1e-12 to 1e-6 absolute, stated per case); refusals and counts equal exactly"},
                         clauses=[dict(id=c, text=t) for c, t in rd["clauses"]], rest=rd["rest"],
                         notes="P2 census9 2026-12-30: test %s in dino8-kernel/tests/extra/fam_censusnine_tests.cpp, tables from tools/xo/family_harness/gen_census9.py (oracle: %s); clauses %s all asserted; narrowed to the kernel function %s, remainder in open row %s" % (
                             rd["test"], rd["oracle"], ", ".join(c for c, _ in rd["clauses"]), rd["fn"], rd["split"])))
    data.append("}  // namespace fam_censusnine")
    data.append("")
    return "\n".join(data), "\n".join(tests), json.dumps(rows, indent=1, ensure_ascii=True) + "\n"


def main():
    d, t, r = build()
    outs = ((DATA, d), (TESTS, t), (ROWS, r))
    if "--check" in sys.argv:
        bad = [p for p, s in outs if not os.path.exists(p) or open(p).read() != s]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            return 1
        print("census9 outputs are current")
        return 0
    for p, s in outs:
        with open(p, "w") as f:
            f.write(s)
        print("wrote", os.path.relpath(p, ROOT), len(s))
    return 0


if __name__ == "__main__":
    sys.exit(main())
