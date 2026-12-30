#!/usr/bin/env python3
"""Generator of the ghgeom family (wave 30, lane ghgeom): oracle tables, registered tests and Register edit data of 22 Grasshopper component rows
(vector products and constructions, projection and orientation transforms, triangle centres, polyline measurements, knot vectors, line-plane
crossing) modelled by the real Dino Flow graph engine.

Expected values come from this script only: Python's math module with closed-form vector algebra written here in a different arrangement from the
C++ (Gram-Schmidt frames, quaternion rotation, 2D coordinates in the triangle's own plane, shoelace area centroids, cumulative length walks).
Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_ghgeom.py

writes dino8-kernel/tests/extra/data/fam_ghgeom_data.h, dino8-kernel/tests/extra/fam_ghgeom_tests.cpp and tools/xo/family_harness/ghgeom_rows.json.
Python 3.9, standard library only."""
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
INF, PI, NAN = float("inf"), math.pi, float("nan")
CASES = {}
ROWS = {}
NODES = {  # node -> (inputs, outputs)
    "Unit X": (1, 1), "Unit Y": (1, 1), "Unit Z": (1, 1), "Multiply": (2, 2), "Divide": (2, 2), "To Polar": (2, 3), "Points to Numbers": (1, 3), "Numbers to Points": (2, 1),
    "Line + Pt": (2, 1), "Line + Line": (2, 1), "Project Along": (3, 1), "Orient Direction": (5, 1), "Rotate Direction": (4, 2), "One Over X": (1, 1),
    "Circumcentre": (3, 2), "Incentre": (3, 2), "Orthocentre": (3, 1), "Centroid": (3, 1), "Segment Lengths": (1, 3), "Polygon Center": (1, 3),
    "Curve Middle": (1, 2), "Knot Vector": (2, 1), "Line | Plane": (2, 2),
}


# ---------------------------------------------------------------------------------------------------- datum constructors
def N(x): return ("n", float(x), 0.0, 0.0, ())
def I(x): return ("i", float(x), 0.0, 0.0, ())
def P(x, y, z): return ("p", float(x), float(y), float(z), ())
def V(x, y, z): return ("v", float(x), float(y), float(z), ())
def PL(o, x, y): return ("l", 0.0, 0.0, 0.0, tuple(float(t) for t in (tuple(o) + tuple(x) + tuple(y))))
def POLY(*pts): return ("c", 0.0, 0.0, 0.0, tuple(float(t) for p in pts for t in p))
def QUAD(*pts): return ("q", 0.0, 0.0, 0.0, tuple(float(t) for p in pts for t in p))
def T(s): return ("t", 0.0, 0.0, 0.0, (), s)
def VP(p): return V(*p)
def PP(p): return P(*p)


def case(key, label, group, node, ins, outs=None, tol=1e-12, refuse=False):
    CASES.setdefault(key, []).append(dict(label=label, group=group, node=node, tol=tol, refuse=refuse, ins=ins, outs=outs or {}))


def refuse(key, label, node, ins, group=2):
    case(key, label, group, node, ins, {}, refuse=True)


def row(key, rid, name, nodes, statement, rest, clauses, **kw):
    ROWS[key] = dict(id=rid, name=name, nodes=nodes, statement=statement, rest=rest, clauses=clauses, **kw)


# ---------------------------------------------------------------------------------------------------- vector algebra for the oracle
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def mul(a, f): return (a[0] * f, a[1] * f, a[2] * f)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a):
    n = norm(a)
    return (a[0] / n, a[1] / n, a[2] / n)


def gram_frame(x, y):
    """Orthonormal frame of a plane given by an X and a Y vector: Gram-Schmidt, X first."""
    ex = unit(x)
    ey = unit(sub(y, mul(ex, dot(y, ex))))
    return ex, ey, cross(ex, ey)


def quat_rotate(k, ang, v):
    """Rotation of v about the unit axis k by ang, by the quaternion sandwich."""
    w = math.cos(ang / 2.0)
    u = mul(k, math.sin(ang / 2.0))
    t = cross(u, v)
    return add(add(v, mul(t, 2.0 * w)), mul(cross(u, t), 2.0))


def turn_of(a, b):
    """The rotation (axis, angle) that takes direction a onto b by the smallest turn, or None when none is needed; half-turn axes by the stated tie rule."""
    a, b = unit(a), unit(b)
    s, c = norm(cross(a, b)), dot(a, b)
    if s < 1e-12 and c > 0:
        return None
    if s < 1e-12:
        ax, ay, az = abs(a[0]), abs(a[1]), abs(a[2])
        e = (1.0, 0.0, 0.0) if (ax <= ay and ax <= az) else ((0.0, 1.0, 0.0) if ay <= az else (0.0, 0.0, 1.0))
        return unit(cross(a, e)), PI
    return unit(cross(a, b)), math.atan2(s, c)


def rot(turn, v):
    return v if turn is None else quat_rotate(turn[0], turn[1], v)


# ================================================================================================ Vector > Vector
def gen_unit(key, rid, node, axis, name, sibling=False):
    fs = [1.0, -2.0, 0.5, 0.0, 1e10, 3.25, -1e-9]
    ax = [0.0, 0.0, 0.0]
    ax[axis] = 1.0
    case(key, "%s of %d factors" % (node, len(fs)), 1, node, {0: [N(f) for f in fs]}, {0: [V(ax[0] * f, ax[1] * f, ax[2] * f) for f in fs]}, tol=0.0)
    case(key, "%s with a whole number as factor" % node, 1, node, {0: [I(7)]}, {0: [V(ax[0] * 7, ax[1] * 7, ax[2] * 7)]}, tol=0.0)
    case(key, "%s with nothing wired uses the default factor 1" % node, 2, node, {}, {0: [V(*ax)]}, tol=0.0)
    case(key, "%s with the factor wired to nothing counts the factor as 0" % node, 2, node, {0: []}, {0: [V(0.0, 0.0, 0.0)]}, tol=0.0)
    clauses = {1: "the value cases of the table give the %s axis vector times the factor, for every factor" % "XYZ"[axis],
               2: "with nothing wired the factor is 1 and with the factor wired to nothing it counts as 0"}
    if sibling:
        fs3 = [1.0, -2.0, 0.5, 0.0]
        case(key, "the sibling Unit X, built by the same table, gives the X axis vector times the factor", 3, "Unit X", {0: [N(f) for f in fs3]}, {0: [V(f, 0.0, 0.0) for f in fs3]}, tol=0.0)
        case(key, "Unit X with nothing wired uses the default factor 1", 3, "Unit X", {}, {0: [V(1.0, 0.0, 0.0)]}, tol=0.0)
        clauses[3] = "the sibling component Unit X, defined by the same table of axes, gives the X axis vector times the factor (the three entries are not mixed up)"
    row(key, rid, name, (node,) + (("Unit X",) if sibling else ()),
        "%s (Vector > Vector), modelled by the Dino Flow %s component: the world %s axis unit vector multiplied by Factor, item by item (a whole number is accepted as factor); the unwired Factor is 1 and a Factor wired to nothing counts as 0." % (name, node, "XYZ"[axis]) + (" The sibling Dino Flow Unit X component, built from the same table of axes, gives the X axis vector times the factor." if sibling else ""),
        "equality with the reference application's %s component, the handling of factors that are not numbers or not finite, and the component's appearance, nickname and palette position" % name,
        clauses)


def gen_muldiv():
    vs = [(1, 2, 3), (-1.5, 0.25, 4), (3, 4, 0), (1, 1, 1), (1e-3, 2e-3, 3e-3), (0, 0, 0), (-2, 0, 5)]
    fs = [2.0, -3.0, 0.5, 0.0, 1e3, 7.0, -1.0]
    for key, rid, node, name in (("V0085", "D8-GH-VECTOR-0085", "Multiply", "Multiply"), ("V0099", "D8-GH-VECTOR-0099", "Divide", "Divide")):
        div = node == "Divide"
        f2 = [f if (not div or f != 0.0) else 4.0 for f in fs]
        outv = [mul(v, f) if not div else (v[0] / f, v[1] / f, v[2] / f) for v, f in zip(vs, f2)]
        case(key, "%s of %d vectors by %d factors" % (node, len(vs), len(f2)), 1, node, {0: [VP(v) for v in vs], 1: [N(f) for f in f2]},
             {0: [VP(o) for o in outv], 1: [N(math.sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2])) for o in outv]}, tol=1e-12)
        o = (7.0 * 5, 8.0 * 5, 9.0 * 5) if not div else (7.0 / 5, 8.0 / 5, 9.0 / 5)
        case(key, "%s with a point wired as the vector and a whole number as factor" % node, 1, node, {0: [P(7, 8, 9)], 1: [I(5)]},
             {0: [VP(o)], 1: [N(norm(o))]}, tol=1e-12)
        case(key, "%s with nothing wired: vector (0,0,0) and factor 1" % node, 2, node, {}, {0: [V(0, 0, 0)], 1: [N(0.0)]}, tol=0.0)
        case(key, "%s with only the vector wired: the factor is 1" % node, 2, node, {0: [V(7, 8, 9)]}, {0: [V(7, 8, 9)], 1: [N(math.sqrt(194.0))]}, tol=1e-12)
        o = (0.0, 0.0, 0.0) if not div else (0.0, 0.0, 0.0)
        case(key, "%s with only the factor wired: the vector is (0,0,0)" % node, 2, node, {1: [N(2)]}, {0: [V(0, 0, 0)], 1: [N(0.0)]}, tol=0.0)
        refuse(key, "%s with the vector wired to nothing is refused" % node, node, {0: [], 1: [N(2)]})
        refuse(key, "%s with the factor wired to nothing is refused" % node, node, {0: [V(1, 2, 3)], 1: []})
        refuse(key, "%s with an infinite factor is refused" % node, node, {0: [V(1, 2, 3)], 1: [N(INF)]})
        refuse(key, "%s with a not-a-number factor is refused" % node, node, {0: [V(1, 2, 3)], 1: [N(NAN)]})
        refuse(key, "%s with an infinite vector component is refused" % node, node, {0: [V(1, INF, 3)], 1: [N(2)]})
        refuse(key, "%s with a not-a-number vector component is refused" % node, node, {0: [V(1, 2, NAN)], 1: [N(2)]})
        if not div:
            refuse(key, "Multiply with a result that overflows is refused", node, {0: [V(1e200, 0, 0)], 1: [N(1e200)]})
            case(key, "Multiply of large components stays exact", 2, node, {0: [V(3e100, 4e100, 0)], 1: [N(1.0)]}, {0: [V(3e100, 4e100, 0)], 1: [N(5e100)]}, tol=1e90)
        else:
            refuse(key, "Divide by a factor of exactly 0 is refused", node, {0: [V(1, 2, 3)], 1: [N(0.0)]})
            refuse(key, "Divide by a factor of negative zero is refused", node, {0: [V(1, 2, 3)], 1: [N(-0.0)]})
            refuse(key, "Divide with a result that overflows is refused", node, {0: [V(1, 0, 0)], 1: [N(5e-324)]})
            case(key, "Divide by a tiny factor that is not 0 gives the quotient", 2, node, {0: [V(3, 4, 0)], 1: [N(1e-100)]}, {0: [V(3e100, 4e100, 0)], 1: [N(5e100)]}, tol=1e90)
    row("V0085", "D8-GH-VECTOR-0085", "Multiply", ("Multiply",),
        "Multiply (Vector > Vector), modelled by the Dino Flow Multiply component: each component of the Vector input multiplied by Factor, and the length of the result, item by item (a point is accepted as the vector, a whole number as the factor); "
        "the unwired Vector is (0,0,0) and the unwired Factor is 1; an input wired to nothing, a vector or factor that is not finite and a result that overflows are flagged and give no output.",
        "equality with the reference application's component, the pairing of lists of different lengths and of trees, other kinds of operand, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give each component times the factor and the length of the result", 2: "defaults of the unwired inputs, refusals of inputs wired to nothing, of non-finite values and of an overflowing result"})
    row("V0099", "D8-GH-VECTOR-0099", "Divide", ("Divide",),
        "Divide (Vector > Vector), modelled by the Dino Flow Divide component: each component of the Vector input divided by Factor, and the length of the result, item by item (a point is accepted as the vector, a whole number as the factor); "
        "the unwired Vector is (0,0,0) and the unwired Factor is 1; a Factor of exactly 0 (also negative zero), an input wired to nothing, a vector or factor that is not finite and a result that overflows are flagged and give no output.",
        "equality with the reference application's component, the pairing of lists of different lengths and of trees, other kinds of operand, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give each component divided by the factor and the length of the result", 2: "defaults of the unwired inputs, refusal of a factor of exactly 0, of inputs wired to nothing, of non-finite values and of an overflowing result, and a tiny non-zero factor accepted"})


# ================================================================================================ Vector > Point, Plane
def gen_topolar():
    k = "V0095"

    def polar(pt, plane=None):
        if plane is None:
            o, ex, ey, ez = (0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)
        else:
            o = plane[0]
            ex, ey, ez = gram_frame(plane[1], plane[2])
        w = sub(pt, o)
        lx, ly, lz = dot(w, ex), dot(w, ey), dot(w, ez)
        return math.atan2(ly, lx), math.atan2(lz, math.hypot(lx, ly)), math.sqrt(lx * lx + ly * ly + lz * lz)

    pts = [(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 2), (0, 0, -2), (1, 1, 1), (-1, -1, -1), (3, -4, 12), (0, 0, 0), (-2, 1, 0.5)]
    az, el, ra = zip(*[polar(p) for p in pts])
    case(k, "world XY plane: %d points" % len(pts), 1, "To Polar", {0: [PP(p) for p in pts]}, {0: [N(t) for t in az], 1: [N(t) for t in el], 2: [N(t) for t in ra]})
    for lab, pl, p in (("a plane turned a quarter about Z and moved", ((1, 2, 3), (0, 1, 0), (-1, 0, 0)), (1, 5, 4)),
                       ("a tilted plane (Y at 45 degrees out of the XY plane)", ((0, 0, 0), (1, 0, 0), (0, 1, 1)), (2, -1, 3)),
                       ("a sheared plane (Y not square to X, so its frame is the Gram-Schmidt one)", ((1, 1, 1), (2, 0, 0), (1, 1, 0)), (4, 5, -2)),
                       ("a plane with a long X axis that is not a unit vector", ((0, 0, 5), (0, 0, 3), (0, 7, 0)), (1, 2, 8)),
                       ("a plane with its normal along the world Y axis", ((0, 0, 0), (0, 0, 1), (1, 0, 0)), (1, 2, 3))):
        a, e, r = polar(p, pl)
        case(k, lab, 1, "To Polar", {0: [PP(p)], 1: [PL(*pl)]}, {0: [N(a)], 1: [N(e)], 2: [N(r)]})
    case(k, "nothing wired: the point is (0,0,0) in the world XY plane", 2, "To Polar", {}, {0: [N(0.0)], 1: [N(0.0)], 2: [N(0.0)]}, tol=0.0)
    case(k, "only the point wired: the plane is the world XY plane", 2, "To Polar", {0: [P(0, 3, 4)]}, {0: [N(PI / 2)], 1: [N(math.atan2(4, 3))], 2: [N(5.0)]})
    case(k, "a point on the plane's normal axis has azimuth 0", 2, "To Polar", {0: [P(1, 2, 7)], 1: [PL((1, 2, 3), (1, 0, 0), (0, 1, 0))]}, {0: [N(0.0)], 1: [N(PI / 2)], 2: [N(4.0)]})
    case(k, "an X axis of length 2e-12 (above 1e-12) is accepted", 2, "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (2e-12, 0, 0), (0, 1e6, 0))]}, {0: [N(PI / 2)], 1: [N(0.0)], 2: [N(1.0)]})
    refuse(k, "an X axis of length 5e-13 (at most 1e-12) is refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (5e-13, 0, 0), (0, 1e6, 0))]})
    refuse(k, "an X axis of length exactly 1e-12 is refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (1e-12, 0, 0), (0, 1e6, 0))]})
    refuse(k, "axes whose cross product has length exactly 1e-12 are refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (1, 0, 0), (0, 1e-12, 0))]})
    case(k, "axes whose cross product has length 2e-12 (above 1e-12) are accepted: the frame is the Gram-Schmidt one", 2, "To Polar", {0: [P(3, 4, 5)], 1: [PL((0, 0, 0), (1, 0, 0), (0, 2e-12, 0))]},
         {0: [N(math.atan2(4, 3))], 1: [N(math.atan2(5, 5))], 2: [N(math.sqrt(50.0))]})
    refuse(k, "a plane whose axes are so long that their cross product overflows is refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (1e200, 0, 0), (0, 1e200, 0))]})
    refuse(k, "an infinite X axis is refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (INF, 0, 0), (0, 1, 0))]})
    refuse(k, "an infinite Y axis is refused", "To Polar", {0: [P(0, 1, 0)], 1: [PL((0, 0, 0), (1, 0, 0), (0, INF, 0))]})
    refuse(k, "parallel plane axes are refused", "To Polar", {0: [P(1, 2, 3)], 1: [PL((0, 0, 0), (1, 0, 0), (-2, 0, 0))]})
    refuse(k, "a zero Y axis is refused", "To Polar", {0: [P(1, 2, 3)], 1: [PL((0, 0, 0), (1, 0, 0), (0, 0, 0))]})
    refuse(k, "an infinite point is refused", "To Polar", {0: [P(INF, 0, 0)]})
    refuse(k, "a not-a-number plane origin is refused", "To Polar", {0: [P(1, 0, 0)], 1: [PL((NAN, 0, 0), (1, 0, 0), (0, 1, 0))]})
    refuse(k, "a point wired to nothing is refused", "To Polar", {0: []})
    refuse(k, "a plane wired to nothing is refused", "To Polar", {0: [P(1, 0, 0)], 1: []})
    row(k, "D8-GH-VECTOR-0095", "To Polar", ("To Polar",),
        "To Polar (Vector > Point), modelled by the Dino Flow To Polar component: the spherical coordinates of a point in the frame of a plane (X axis unit, normal = unit of X cross Y, Y = normal cross X, origin at the plane's origin): "
        "Azimuth = atan2(local Y, local X) in (-pi, pi] (0 on the normal axis), Elevation = atan2(local Z, distance from the axis) in [-pi/2, pi/2], Radius = distance to the origin, all item by item; "
        "the unwired Plane is the world XY plane and the unwired Point (0,0,0); a plane whose X axis is no longer than 1e-12 or whose axes are parallel, a non-finite point or plane, and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's To Polar component (its angle range and output set), data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give azimuth, elevation and radius in the plane's frame, including shifted, turned, tilted and sheared planes", 2: "defaults of the unwired inputs, a point on the normal axis, the 1e-12 limit on the X axis, and refusals of degenerate planes, non-finite values and inputs wired to nothing"})


def gen_points_numbers():
    k = "V0096"
    pts = [(1, 2, 3), (-4.5, 0, 7.25), (0, 0, 0), (1e6, -1e-6, 2)]
    case(k, "four points", 1, "Points to Numbers", {0: [PP(p) for p in pts]}, {0: [N(p[0]) for p in pts], 1: [N(p[1]) for p in pts], 2: [N(p[2]) for p in pts]}, tol=0.0)
    case(k, "one point", 1, "Points to Numbers", {0: [P(9, 8, 7)]}, {0: [N(9)], 1: [N(8)], 2: [N(7)]}, tol=0.0)
    case(k, "an empty list of points gives three empty lists", 2, "Points to Numbers", {0: []}, {0: [], 1: [], 2: []})
    case(k, "a number in the list is read as a point with three equal coordinates", 2, "Points to Numbers", {0: [N(5), P(1, 2, 3)]}, {0: [N(5), N(1)], 1: [N(5), N(2)], 2: [N(5), N(3)]}, tol=0.0)
    case(k, "a vector in the list is read as a point", 2, "Points to Numbers", {0: [P(1, 2, 3), V(4, 5, 6)]}, {0: [N(1), N(4)], 1: [N(2), N(5)], 2: [N(3), N(6)]}, tol=0.0)
    refuse(k, "a point with an infinite coordinate is refused", "Points to Numbers", {0: [P(1, 2, 3), P(0, INF, 0)]})
    refuse(k, "a point with a not-a-number coordinate is refused", "Points to Numbers", {0: [P(NAN, 2, 3)]})
    row(k, "D8-GH-VECTOR-0096", "Points to Numbers", ("Points to Numbers",),
        "Points to Numbers (Vector > Point), modelled by the Dino Flow Points to Numbers component: a list of points gives the lists of their X, Y and Z coordinates in the order of the points (a vector, or a number n (as n, n, n), in the list is read as a point; an empty list gives three empty lists); "
        "an item with a coordinate that is not finite is flagged and gives no output. Values written to the output ports of a component land on their own port, in the order written (checked through this component's evaluation context).",
        "equality with the reference application's Points to Numbers component, tree handling, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the coordinate lists of the points in order", 2: "an empty list, a vector in the list, and refusals of items that are not points or not finite", 3: "values written with Out and OutList land on their own output port in the order written, whichever port is written first"})


def gen_numbers_points():
    k = "V0097"
    nums = [1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0]
    case(k, "six numbers, Size 3: two points", 1, "Numbers to Points", {0: [N(x) for x in nums[:6]], 1: [I(3)]}, {0: [P(1, 2, 3), P(4, 5, 6)]}, tol=0.0)
    case(k, "six numbers, Size 2: three points with Z = 0", 1, "Numbers to Points", {0: [N(x) for x in nums[:6]], 1: [I(2)]}, {0: [P(1, 2, 0), P(3, 4, 0), P(5, 6, 0)]}, tol=0.0)
    case(k, "Size wired to nothing counts as 3", 2, "Numbers to Points", {0: [N(x) for x in nums[:6]], 1: []}, {0: [P(1, 2, 3), P(4, 5, 6)]}, tol=0.0)
    case(k, "nine numbers, Size unwired: the default is 3", 1, "Numbers to Points", {0: [N(x) for x in (0.5, -1, 2, 8, 9, 10, -7, 0, 0.25)]}, {0: [P(0.5, -1, 2), P(8, 9, 10), P(-7, 0, 0.25)]}, tol=0.0)
    case(k, "seven numbers, Size 3: the leftover number is dropped", 2, "Numbers to Points", {0: [N(x) for x in nums], 1: [I(3)]}, {0: [P(1, 2, 3), P(4, 5, 6)]}, tol=0.0)
    case(k, "five numbers, Size 2: the leftover number is dropped", 2, "Numbers to Points", {0: [N(x) for x in nums[:5]], 1: [I(2)]}, {0: [P(1, 2, 0), P(3, 4, 0)]}, tol=0.0)
    case(k, "exactly one whole group of 3", 2, "Numbers to Points", {0: [N(x) for x in nums[:3]], 1: [I(3)]}, {0: [P(1, 2, 3)]}, tol=0.0)
    case(k, "exactly one whole group of 2", 2, "Numbers to Points", {0: [N(4), N(-5)], 1: [I(2)]}, {0: [P(4, -5, 0)]}, tol=0.0)
    case(k, "two numbers with Size 3 give no point", 2, "Numbers to Points", {0: [N(1), N(2)], 1: [I(3)]}, {0: []}, tol=0.0)
    case(k, "an empty list of numbers gives no point", 2, "Numbers to Points", {0: [], 1: [I(3)]}, {0: []}, tol=0.0)
    case(k, "Size given as the number 2.0", 2, "Numbers to Points", {0: [N(x) for x in nums[:4]], 1: [N(2.0)]}, {0: [P(1, 2, 0), P(3, 4, 0)]}, tol=0.0)
    for s in (1, 4, 0, -3):
        refuse(k, "Size %d is refused" % s, "Numbers to Points", {0: [N(x) for x in nums], 1: [I(s)]})
    refuse(k, "an infinite number is refused", "Numbers to Points", {0: [N(1), N(INF), N(3)], 1: [I(3)]})
    refuse(k, "a not-a-number number is refused", "Numbers to Points", {0: [N(1), N(2), N(NAN)], 1: [I(3)]})
    row(k, "D8-GH-VECTOR-0097", "Numbers to Points", ("Numbers to Points",),
        "Numbers to Points (Vector > Point), modelled by the Dino Flow Numbers to Points component: a list of numbers taken in consecutive groups of Size (2 or 3, default 3) gives one point per whole group: a group of three is X, Y, Z and a group of two is X, Y with Z = 0; "
        "numbers left after the last whole group are dropped; a Size other than 2 or 3 and a number that is not finite are flagged and give no output.",
        "equality with the reference application's Numbers to Points component (its mask and grouping inputs), tree handling, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give points from groups of 3, groups of 2 with Z = 0 and the default Size", 2: "leftover numbers are dropped, short and empty lists give no point, and a Size other than 2 or 3 or a non-finite number is refused"})


def plane_row(o, x, y):
    return PL(o, x, y)


def gen_line_pt():
    k = "V0089"

    def lp(a, b, p):
        x = unit(sub(b, a))
        w = sub(p, a)
        y = unit(sub(w, mul(x, dot(w, x))))
        return plane_row(a, x, y)

    specs = [("line along X, point above it", (0, 0, 0), (2, 0, 0), (1, 3, 0)), ("line along Z, point beside it", (1, 1, 1), (1, 1, 5), (4, 1, 3)),
             ("a slanted line and the origin", (1, 2, 3), (4, 6, 3), (0, 0, 0)), ("the same line reversed", (4, 6, 3), (1, 2, 3), (0, 0, 0)),
             ("the point on the other side", (0, 0, 0), (2, 0, 0), (1, -3, 0)), ("a skew line in space", (1, -2, 0.5), (3, 1, 2.5), (-1, 4, 6)),
             ("a long line whose length does not matter", (0, 0, 0), (100, 0, 0), (1, 1, 1))]
    for lab, a, b, p in specs:
        case(k, lab, 1, "Line + Pt", {0: [POLY(a, b)], 1: [PP(p)]}, {0: [lp(a, b, p)]})
    case(k, "default point (0,1,0) with a line along X", 2, "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))]}, {0: [lp((0, 0, 0), (1, 0, 0), (0, 1, 0))]}, tol=0.0)
    case(k, "a point at distance 2e-9 (above 1e-9) from the line is accepted", 2, "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [P(0.5, 2e-9, 0)]}, {0: [lp((0, 0, 0), (1, 0, 0), (0.5, 2e-9, 0))]})
    refuse(k, "a point at distance 5e-10 (at most 1e-9) from the line is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [P(0.5, 5e-10, 0)]})
    refuse(k, "a point at distance exactly 1e-9 from the line is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [P(0.5, 1e-9, 0)]})
    refuse(k, "a line of length exactly 1e-12 is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1e-12, 0, 0))], 1: [P(0, 1, 0)]})
    refuse(k, "a point on the line is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [P(5, 0, 0)]})
    case(k, "a line of length 2e-12 (above 1e-12) is accepted", 2, "Line + Pt", {0: [POLY((0, 0, 0), (2e-12, 0, 0))], 1: [P(0, 1, 0)]}, {0: [lp((0, 0, 0), (2e-12, 0, 0), (0, 1, 0))]})
    refuse(k, "a line of length 5e-13 (at most 1e-12) is refused", "Line + Pt", {0: [POLY((0, 0, 0), (5e-13, 0, 0))], 1: [P(0, 1, 0)]})
    refuse(k, "a line of zero length is refused", "Line + Pt", {0: [POLY((1, 1, 1), (1, 1, 1))], 1: [P(0, 1, 0)]})
    refuse(k, "a polyline of three vertices is not a line", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0), (1, 1, 0))], 1: [P(0, 1, 0)]})
    refuse(k, "a curve of degree 2 is not a line", "Line + Pt", {0: [QUAD((0, 0, 0), (1, 1, 0), (2, 0, 0))], 1: [P(0, 1, 0)]})
    refuse(k, "a line with a vertex that is not finite is refused", "Line + Pt", {0: [POLY((0, 0, 0), (INF, 0, 0))], 1: [P(0, 1, 0)]})
    refuse(k, "a point with an infinite coordinate is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 1, -1))], 1: [P(INF, 0, 0)]})
    refuse(k, "a point that is not finite is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [P(0, NAN, 0)]})
    refuse(k, "a point wired to nothing is refused", "Line + Pt", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: []})
    refuse(k, "nothing wired (no line) is refused", "Line + Pt", {})
    row(k, "D8-GH-VECTOR-0089", "Line + Pt", ("Line + Pt",),
        "Line + Pt (Vector > Plane), modelled by the Dino Flow Line + Pt component: for a line (a degree-1 curve with exactly two control points, longer than 1e-12) and a point, the plane with origin at the line's start, X axis the unit direction of the line and Y axis the unit vector "
        "along the part of start-to-point that is square to the line; the unwired Point is (0,1,0); a point no further than 1e-9 from the line's infinite line, a line that is shorter, has more vertices or another degree, a non-finite vertex or point, and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Line + Pt component and its Line type, the Y axis sign convention of the reference application, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give origin at the start, X along the line and Y towards the point", 2: "the unwired point default, both sides of the 1e-9 distance limit and the 1e-12 length limit, and refusals of degenerate, wrong-shaped, non-finite and missing inputs"})


def gen_line_line():
    k = "V0090"

    def ll(a, b, c, d):
        x = unit(sub(b, a))
        u = unit(sub(d, c))
        y = unit(sub(u, mul(x, dot(u, x))))
        return plane_row(a, x, y)

    specs = [("first line along X, second along Z", (0, 0, 0), (1, 0, 0), (5, 5, 5), (5, 5, 7)), ("the second line leans: direction (1,1,0)", (0, 0, 0), (2, 0, 0), (0, 0, 0), (1, 1, 0)),
             ("slanted first line and a skew second line", (1, 2, 3), (4, 6, 3), (0, 1, 0), (1, 1, 2)), ("second line reversed", (1, 2, 3), (4, 6, 3), (1, 1, 2), (0, 1, 0)),
             ("first line reversed", (4, 6, 3), (1, 2, 3), (0, 1, 0), (1, 1, 2)), ("a long second line whose length does not matter", (0, 0, 0), (1, 0, 0), (0, 0, 0), (-50, 0, 80))]
    for lab, a, b, c, d in specs:
        case(k, lab, 1, "Line + Line", {0: [POLY(a, b)], 1: [POLY(c, d)]}, {0: [ll(a, b, c, d)]})
    s = 2e-9
    case(k, "directions 2e-9 from parallel (above 1e-9) are accepted", 2, "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (1, s, 0))]}, {0: [ll((0, 0, 0), (1, 0, 0), (0, 0, 0), (1, s, 0))]})
    refuse(k, "directions 5e-10 from parallel (at most 1e-9) are refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (1, 5e-10, 0))]})
    refuse(k, "directions exactly 1e-9 from parallel are refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (1, 1e-9, 0))]})
    refuse(k, "a long second line 5e-10 from parallel is refused (the limit is on the unit direction)", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (1000, 5e-7, 0))]})
    case(k, "a short second line 2e-9 from parallel is accepted (the limit is on the unit direction)", 2, "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (1e-3, 2e-12, 0))]},
         {0: [ll((0, 0, 0), (1, 0, 0), (0, 0, 0), (1e-3, 2e-12, 0))]})
    refuse(k, "parallel lines are refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 2, 0), (3, 2, 0))]})
    refuse(k, "opposite parallel lines are refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 2, 0), (-3, 2, 0))]})
    refuse(k, "a second line of zero length is refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((1, 1, 1), (1, 1, 1))]})
    refuse(k, "a first line of zero length is refused", "Line + Line", {0: [POLY((1, 1, 1), (1, 1, 1))], 1: [POLY((0, 0, 0), (0, 1, 0))]})
    refuse(k, "a polyline of three vertices as the second line is refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: [POLY((0, 0, 0), (0, 1, 0), (0, 1, 1))]})
    refuse(k, "a curve of degree 2 as the first line is refused", "Line + Line", {0: [QUAD((0, 0, 0), (1, 1, 0), (2, 0, 0))], 1: [POLY((0, 0, 0), (0, 1, 0))]})
    refuse(k, "the second line wired to nothing is refused", "Line + Line", {0: [POLY((0, 0, 0), (1, 0, 0))], 1: []})
    row(k, "D8-GH-VECTOR-0090", "Line + Line", ("Line + Line",),
        "Line + Line (Vector > Plane), modelled by the Dino Flow Line + Line component: for two lines (degree-1 curves with exactly two control points, each longer than 1e-12) the plane with origin at the first line's start, X axis the unit direction of the first line "
        "and Y axis the unit vector along the part of the second line's unit direction that is square to the first (the second line's position does not matter); lines whose unit directions are within 1e-9 of parallel (that square part no longer than 1e-9), "
        "lines that are shorter, have more vertices or another degree, and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Line + Line component and its Line type, the reference application's check that the two lines are coplanar, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give origin at the first start, X along the first line and Y from the square part of the second direction", 2: "both sides of the 1e-9 parallel limit, and refusals of parallel, zero-length, wrong-shaped and missing lines"})


# ================================================================================================ Transform
def gen_project_along():
    k = "X0025"

    def proj(p, d, pl, point=True):
        o, x, y = pl
        n = unit(cross(x, y))
        if not point:
            t = -dot(n, p) / dot(n, d)
            return add(p, mul(d, t))
        t = dot(n, sub(o, p)) / dot(n, d)
        return add(p, mul(d, t))

    xy = ((0, 0, 0), (1, 0, 0), (0, 1, 0))
    specs = [("straight down onto the XY plane", (1, 2, 3), (0, 0, -1), xy), ("up onto the plane z = 5", (1, 2, 3), (0, 0, 1), ((0, 0, 5), (1, 0, 0), (0, 1, 0))),
             ("along (1,0,1) onto the XY plane", (1, 2, 3), (1, 0, 1), xy), ("the same direction with another length", (1, 2, 3), (2, 0, 2), xy),
             ("the opposite direction gives the same point", (1, 2, 3), (-1, 0, -1), xy), ("a point already on the plane stays", (4, -5, 0), (1, 2, 3), xy),
             ("onto a tilted plane along a slanted direction", (2, -1, 4), (1, 2, -1), ((1, 1, 1), (1, -1, 0), (0, 1, -1))), ("onto a plane square to X", (3, 3, 3), (1, 1, 0), ((0, 0, 0), (0, 1, 0), (0, 0, 1)))]
    for lab, p, d, pl in specs:
        case(k, lab, 1, "Project Along", {0: [PP(p)], 1: [VP(d)], 2: [PL(*pl)]}, {0: [PP(proj(p, d, pl))]})
    case(k, "several points with one direction and plane", 1, "Project Along", {0: [P(1, 2, 3), P(-4, 5, 6), P(0, 0, -7)], 1: [V(1, 0, 1)], 2: [PL(*xy)]},
         {0: [PP(proj(p, (1, 0, 1), xy)) for p in ((1, 2, 3), (-4, 5, 6), (0, 0, -7))]})
    case(k, "a vector is moved by the linear part only (no shift of the plane)", 1, "Project Along", {0: [V(1, 2, 3)], 1: [V(0, 0, 1)], 2: [PL((0, 0, 5), (1, 0, 0), (0, 1, 0))]}, {0: [V(1, 2, 0)]})
    case(k, "a vector along an oblique direction", 1, "Project Along", {0: [V(1, 2, 3)], 1: [V(1, 0, 1)], 2: [PL((9, 9, 9), (1, 0, 0), (0, 1, 0))]}, {0: [V(-2, 2, 0)]})
    case(k, "unwired direction and plane: along Z onto the world XY plane", 2, "Project Along", {0: [P(1, 2, 3)]}, {0: [P(1, 2, 0)]}, tol=0.0)
    case(k, "a direction whose cosine with the normal is 2e-6 is accepted (tolerance 1e-5 for the huge result)", 2, "Project Along", {0: [P(1, 2, 3)], 1: [V(1, 0, 2e-6)]},
         {0: [PP(proj((1, 2, 3), (1, 0, 2e-6), xy))]}, tol=1e-3)
    case(k, "a direction whose cosine with the normal is 2e-9 (above 1e-9) is accepted", 2, "Project Along", {0: [P(1, 2, 3)], 1: [V(1, 0, 2e-9)]},
         {0: [PP(proj((1, 2, 3), (1, 0, 2e-9), xy))]}, tol=1e-3)
    refuse(k, "a direction whose cosine with the normal is 5e-10 (at most 1e-9) is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(1, 0, 5e-10)]})
    refuse(k, "a direction whose cosine with the normal is exactly 1e-9 is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(1, 0, 1e-9)]})
    refuse(k, "a direction of length exactly 1e-12 is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(0, 0, 1e-12)]})
    refuse(k, "a direction along the plane is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(1, 1, 0)]})
    refuse(k, "a zero direction is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(0, 0, 0)]})
    refuse(k, "a direction of length 5e-13 (at most 1e-12) is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(0, 0, 5e-13)]})
    case(k, "a direction of length 2e-12 (above 1e-12) is accepted", 2, "Project Along", {0: [P(1, 2, 3)], 1: [V(0, 0, 2e-12)]}, {0: [P(1, 2, 0)]})
    refuse(k, "a plane with parallel axes is refused", "Project Along", {0: [P(1, 2, 3)], 2: [PL((0, 0, 0), (1, 0, 0), (2, 0, 0))]})
    refuse(k, "a direction that is not finite is refused", "Project Along", {0: [P(1, 2, 3)], 1: [V(0, INF, 1)]})
    refuse(k, "a direction wired to nothing is refused", "Project Along", {0: [P(1, 2, 3)], 1: []})
    refuse(k, "a plane wired to nothing is refused", "Project Along", {0: [P(1, 2, 3)], 2: []})
    row(k, "D8-GH-XFORM-0025", "Project Along", ("Project Along",),
        "Project Along (Transform > Affine), modelled by the Dino Flow Project Along component: a point P goes to P + t d with d the unit Direction and t chosen so that the result lies on Plane (n = unit of X cross Y, origin O): t = n.(O - P) / (n.d); "
        "a vector is moved by the linear part of the same map (without the plane's offset); the unwired Direction is Z and the unwired Plane the world XY plane; a direction no longer than 1e-12 or non-finite, a direction with |n.d| of at most 1e-9, "
        "a plane with parallel axes and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Project Along component (it returns a transform), curves, surfaces and other geometry types, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the projected points and vectors", 2: "the unwired defaults, both sides of the 1e-9 limit on |n.d| and the 1e-12 limit on the direction length, and refusals of degenerate, non-finite and missing inputs"})


def gen_orient():
    k = "X0029"

    def orient(p, a_pt, a_dir, b_pt, b_dir, point=True):
        t = turn_of(a_dir, b_dir)
        if point:
            return add(b_pt, rot(t, sub(p, a_pt)))
        return rot(t, p)

    specs = [("a quarter turn about the target point", (2, 0, 0), (1, 0, 0), (1, 0, 0), (0, 0, 0), (0, 1, 0)),
             ("a general turn and move", (3, -2, 5), (1, 2, 0.5), (1, 2, 3), (-4, 1, 7), (2, -1, 5)),
             ("directions of other lengths", (3, -2, 5), (1, 2, 0.5), (5, 10, 15), (-4, 1, 7), (0.2, -0.1, 0.5)),
             ("equal directions: a pure move", (3, -2, 5), (0, 0, 1), (1, 2, 3), (-4, 1, 7), (0, 0, 7)),
             ("a turn from Z to X", (0, 0, 2), (0, 0, 0), (0, 0, 1), (0, 0, 0), (1, 0, 0))]
    for lab, p, ap, ad, bp, bd in specs:
        case(k, lab, 1, "Orient Direction", {0: [PP(p)], 1: [PP(ap)], 2: [VP(ad)], 3: [PP(bp)], 4: [VP(bd)]}, {0: [PP(orient(p, ap, ad, bp, bd))]})
    pts = [(3, -2, 5), (0, 0, 0), (1, 1, 1)]
    case(k, "several points", 1, "Orient Direction", {0: [PP(p) for p in pts], 1: [P(1, 2, 3)], 2: [V(1, 2, 0.5)], 3: [P(-4, 1, 7)], 4: [V(2, -1, 5)]},
         {0: [PP(orient(p, (1, 2, 3), (1, 2, 0.5), (-4, 1, 7), (2, -1, 5))) for p in pts]})
    case(k, "a vector is turned only (no move)", 1, "Orient Direction", {0: [V(3, -2, 5)], 1: [P(1, 2, 3)], 2: [V(1, 2, 0.5)], 3: [P(-4, 1, 7)], 4: [V(2, -1, 5)]},
         {0: [VP(orient((3, -2, 5), (1, 2, 3), (1, 2, 0.5), (-4, 1, 7), (2, -1, 5), point=False))]})
    for lab, ad, bd in (("opposite directions along X: half turn about Z", (1, 0, 0), (-1, 0, 0)), ("opposite directions along Y", (0, 1, 0), (0, -2, 0)),
                        ("opposite directions along Z", (0, 0, 3), (0, 0, -1)), ("opposite directions (1,2,3): the smallest component is X", (1, 2, 3), (-1, -2, -3)),
                        ("opposite directions (2,1,3): the smallest component is Y", (2, 1, 3), (-4, -2, -6)), ("opposite directions (3,2,1): the smallest component is Z", (3, 2, 1), (-3, -2, -1)),
                        ("opposite directions (1,1,0): Z is the smallest component", (1, 1, 0), (-1, -1, 0)), ("opposite directions (1,0,1): Y is smallest", (1, 0, 1), (-1, 0, -1))):
        case(k, lab, 2, "Orient Direction", {0: [P(1000, 20, 3)], 1: [P(1, 1, 1)], 2: [VP(ad)], 3: [P(-5, 2, 0)], 4: [VP(bd)]}, {0: [PP(orient((1000, 20, 3), (1, 1, 1), ad, (-5, 2, 0), bd))]}, tol=1e-9)
    # the 1e-12 limit on the sine of the angle between the directions
    for lab, bd in (("directions 5e-13 apart (sine below 1e-12): no turn", (1, 5e-13, 0)), ("directions 2e-12 apart (sine above 1e-12): a turn", (1, 2e-12, 0)),
                    ("directions 2e-12 from opposite: a turn of almost pi", (-1, 2e-12, 0)), ("directions 5e-13 from opposite: a half turn about the tie axis", (-1, 5e-13, 0))):
        case(k, lab, 2, "Orient Direction", {0: [P(1000, 0, 0)], 2: [V(1, 0, 0)], 4: [VP(bd)]}, {0: [PP(orient((1000, 0, 0), (0, 0, 0), (1, 0, 0), (0, 0, 0), bd))]}, tol=1e-11)
    for lab, bd in (("directions with sine exactly 1e-12 apart: a turn of 1e-12", (1, 1e-12, 0)), ("directions with sine exactly 1e-12 from opposite: a turn of pi minus 1e-12", (-1, 1e-12, 0))):
        case(k, lab, 2, "Orient Direction", {0: [P(1000, 0, 0)], 2: [V(1, 0, 0)], 4: [VP(bd)]}, {0: [PP(orient((1000, 0, 0), (0, 0, 0), (1, 0, 0), (0, 0, 0), bd))]}, tol=1e-11)
    refuse(k, "a From Direction of length exactly 1e-12 is refused", "Orient Direction", {0: [P(1, 0, 0)], 2: [V(1e-12, 0, 0)]})
    case(k, "unwired points and directions: From X to Y about the origin", 2, "Orient Direction", {0: [P(2, 0, 5)]}, {0: [P(0, 2, 5)]}, tol=1e-12)
    refuse(k, "a zero From Direction is refused", "Orient Direction", {0: [P(1, 0, 0)], 2: [V(0, 0, 0)]})
    refuse(k, "a zero To Direction is refused", "Orient Direction", {0: [P(1, 0, 0)], 4: [V(0, 0, 0)]})
    refuse(k, "a From Direction of length 5e-13 (at most 1e-12) is refused", "Orient Direction", {0: [P(1, 0, 0)], 2: [V(5e-13, 0, 0)]})
    refuse(k, "a To point that is not finite is refused", "Orient Direction", {0: [P(1, 0, 0)], 3: [P(INF, 0, 0)]})
    refuse(k, "a From point that is not finite is refused", "Orient Direction", {0: [P(1, 0, 0)], 1: [P(0, NAN, 0)]})
    refuse(k, "a From Direction that is not finite is refused", "Orient Direction", {0: [P(1, 0, 0)], 2: [V(INF, 0, 0)]})
    refuse(k, "a To Direction that is not finite is refused", "Orient Direction", {0: [P(1, 0, 0)], 4: [V(0, NAN, 1)]})
    refuse(k, "a To Direction wired to nothing is refused", "Orient Direction", {0: [P(1, 0, 0)], 4: []})
    row(k, "D8-GH-XFORM-0029", "Orient Direction", ("Orient Direction",),
        "Orient Direction (Transform > Affine), modelled by the Dino Flow Orient Direction component: geometry (points; vectors are turned without being moved) moved so that the From point goes to the To point and the From Direction turns onto the To Direction "
        "by the smallest rotation about the To point (axis = from x to, angle = atan2(|from x to|, from.to)); directions with sine below 1e-12 and pointing the same way give a pure move, directions with sine below 1e-12 pointing opposite ways give a half turn "
        "about the axis from x e where e is the world axis (X, Y, Z, first on ties) with the smallest absolute component of the unitized From Direction; lengths of directions do not matter; unwired From and To are (0,0,0), From Direction X and To Direction Y; "
        "a direction no longer than 1e-12, a value that is not finite and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Orient Direction component (it returns a transform), curves, surfaces and other geometry types, the reference application's choice of half-turn axis, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the moved and turned points and vectors", 2: "half turns about the stated axes, both sides of the 1e-12 limit on the sine, the unwired defaults, and refusals of zero, non-finite and missing inputs"})


def gen_rotate_dir():
    k = "X0033"

    def rd(p, c, a, b, point=True):
        t = turn_of(a, b)
        if point:
            return add(c, rot(t, sub(p, c)))
        return rot(t, p)

    def ang(a, b):
        return math.atan2(norm(cross(unit(a), unit(b))), dot(unit(a), unit(b)))

    specs = [("From X to Y about the origin", (1, 0, 0), (0, 0, 0), (1, 0, 0), (0, 1, 0)), ("From X to (1,1,0) about the origin", (2, 0, 0), (0, 0, 0), (1, 0, 0), (1, 1, 0)),
             ("a quarter turn about the point (1,1,0)", (2, 1, 0), (1, 1, 0), (1, 0, 0), (0, 1, 0)), ("a general turn about a general centre", (3, -2, 5), (1, 2, 3), (1, 2, 0.5), (2, -1, 5)),
             ("directions of other lengths", (3, -2, 5), (1, 2, 3), (5, 10, 2.5), (0.2, -0.1, 0.5)), ("a point on the axis does not move", (0, 0, 5), (0, 0, 0), (1, 0, 0), (0, 1, 0))]
    for lab, p, c, a, b in specs:
        case(k, lab, 1, "Rotate Direction", {0: [PP(p)], 1: [PP(c)], 2: [VP(a)], 3: [VP(b)]}, {0: [PP(rd(p, c, a, b))], 1: [N(ang(a, b))]})
    case(k, "a vector is turned about the origin (the centre does not move it)", 1, "Rotate Direction", {0: [V(3, -2, 5)], 1: [P(1, 2, 3)], 2: [V(1, 2, 0.5)], 3: [V(2, -1, 5)]},
         {0: [VP(rd((3, -2, 5), (1, 2, 3), (1, 2, 0.5), (2, -1, 5), point=False))], 1: [N(ang((1, 2, 0.5), (2, -1, 5)))]})
    case(k, "equal directions: nothing moves and the angle is 0", 2, "Rotate Direction", {0: [P(3, -2, 5)], 1: [P(1, 2, 3)], 2: [V(1, 2, 3)], 3: [V(2, 4, 6)]}, {0: [P(3, -2, 5)], 1: [N(0.0)]}, tol=0.0)
    for lab, a, b in (("opposite directions along X", (1, 0, 0), (-1, 0, 0)), ("opposite directions (1,2,3): the smallest component is X", (1, 2, 3), (-1, -2, -3)),
                      ("opposite directions (2,1,3): the smallest component is Y", (2, 1, 3), (-2, -1, -3)), ("opposite directions (3,2,1): the smallest component is Z", (3, 2, 1), (-3, -2, -1))):
        case(k, lab, 2, "Rotate Direction", {0: [P(1000, 20, 3)], 1: [P(1, 1, 1)], 2: [VP(a)], 3: [VP(b)]}, {0: [PP(rd((1000, 20, 3), (1, 1, 1), a, b))], 1: [N(PI)]}, tol=1e-9)
    for lab, b in (("directions 5e-13 apart: no turn", (1, 5e-13, 0)), ("directions 2e-12 apart: a turn", (1, 2e-12, 0)), ("directions 5e-13 from opposite: a half turn", (-1, 5e-13, 0)), ("directions 2e-12 from opposite: almost a half turn", (-1, 2e-12, 0))):
        case(k, lab, 2, "Rotate Direction", {0: [P(1000, 0, 0)], 1: [P(0, 0, 0)], 2: [V(1, 0, 0)], 3: [VP(b)]}, {0: [PP(rd((1000, 0, 0), (0, 0, 0), (1, 0, 0), b))], 1: [N(0.0 if turn_of((1, 0, 0), b) is None else turn_of((1, 0, 0), b)[1])]}, tol=1e-11)
    for lab, b in (("directions with sine exactly 1e-12 apart: a turn of 1e-12", (1, 1e-12, 0)), ("directions with sine exactly 1e-12 from opposite: a turn of pi minus 1e-12", (-1, 1e-12, 0))):
        case(k, lab, 2, "Rotate Direction", {0: [P(1000, 0, 0)], 1: [P(0, 0, 0)], 2: [V(1, 0, 0)], 3: [VP(b)]}, {0: [PP(rd((1000, 0, 0), (0, 0, 0), (1, 0, 0), b))], 1: [N(turn_of((1, 0, 0), b)[1])]}, tol=1e-11)
    case(k, "unwired inputs: From X to Y about the origin", 2, "Rotate Direction", {0: [P(2, 0, 5)]}, {0: [P(0, 2, 5)], 1: [N(PI / 2)]})
    refuse(k, "a zero From vector is refused", "Rotate Direction", {0: [P(1, 0, 0)], 2: [V(0, 0, 0)]})
    refuse(k, "a zero To vector is refused", "Rotate Direction", {0: [P(1, 0, 0)], 3: [V(0, 0, 0)]})
    refuse(k, "a From vector that is not finite is refused", "Rotate Direction", {0: [P(1, 0, 0)], 2: [V(INF, 0, 0)]})
    refuse(k, "a To vector that is not finite is refused", "Rotate Direction", {0: [P(1, 0, 0)], 3: [V(0, NAN, 1)]})
    refuse(k, "a centre that is not finite is refused", "Rotate Direction", {0: [P(1, 0, 0)], 1: [P(INF, 0, 0)]})
    refuse(k, "a To vector wired to nothing is refused", "Rotate Direction", {0: [P(1, 0, 0)], 3: []})
    row(k, "D8-GH-XFORM-0033", "Rotate Direction", ("Rotate Direction",),
        "Rotate Direction (Transform > Euclidean), modelled by the Dino Flow Rotate Direction component: geometry (points; vectors are turned without moving) rotated about Center by the smallest rotation that takes the direction From onto the direction To "
        "(axis = from x to, angle = atan2(|from x to|, from.to), also returned); directions with sine below 1e-12 pointing the same way leave the geometry and give angle 0; directions with sine below 1e-12 pointing opposite ways give a half turn "
        "about the axis from x e, with e the world axis (X, Y, Z, first on ties) of the smallest absolute component of From; lengths of directions do not matter; unwired Center is (0,0,0), From X and To Y; a zero or non-finite vector, a non-finite centre "
        "and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Rotate Direction component (it returns a transform), curves, surfaces and other geometry types, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the rotated points and vectors and the angle", 2: "equal and opposite directions with the stated half-turn axis, both sides of the 1e-12 limit on the sine, the unwired defaults, and refusals of zero, non-finite and missing inputs"})


# ================================================================================================ Maths
def gen_one_over_x():
    k = "M0146"
    xs = [2.0, -4.0, 0.5, 1.0, -1.0, 3.0, 1e-300, -1e300, 123456.789, 0.1]
    case(k, "One Over X of %d numbers" % len(xs), 1, "One Over X", {0: [N(x) for x in xs]}, {0: [N(1.0 / x) for x in xs]}, tol=0.0)
    case(k, "a whole number as the input", 1, "One Over X", {0: [I(8)]}, {0: [N(0.125)]}, tol=0.0)
    case(k, "nothing wired: the input is 1", 2, "One Over X", {}, {0: [N(1.0)]}, tol=0.0)
    case(k, "a number at the edge of the range: 1 / 2.5e-308 is finite", 2, "One Over X", {0: [N(2.5e-308)]}, {0: [N(1.0 / 2.5e-308)]}, tol=0.0)
    for lab, x in (("0", 0.0), ("negative zero", -0.0), ("an infinity", INF), ("minus infinity", -INF), ("not a number", NAN)):
        refuse(k, "the input %s is refused" % lab, "One Over X", {0: [N(x)]})
    refuse(k, "an input whose reciprocal overflows (5e-324) is refused", "One Over X", {0: [N(5e-324)]})
    refuse(k, "an input whose reciprocal overflows (-1e-310) is refused", "One Over X", {0: [N(-1e-310)]})
    refuse(k, "the input wired to nothing is refused", "One Over X", {0: []})
    row(k, "D8-GH-MATHS-0146", "One Over X", ("One Over X",),
        "One Over X (Maths > Polynomials), modelled by the Dino Flow One Over X component: 1 divided by the number, item by item (a whole number is accepted); the unwired Value is 1; a value of exactly 0 (also negative zero), a value that is not finite, "
        "a result that overflows and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's One Over X component, tree handling, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the exact reciprocal", 2: "the unwired default, the edge of the range, and refusals of 0, non-finite values, overflowing results and a missing input"})


def tri2d(a, b, c):
    e1 = unit(sub(b, a))
    w = sub(c, a)
    e2 = unit(sub(w, mul(e1, dot(w, e1))))
    to3 = lambda q: add(a, add(mul(e1, q[0]), mul(e2, q[1])))
    return (0.0, 0.0), (dot(sub(b, a), e1), 0.0), (dot(w, e1), dot(w, e2)), to3


def circum2d(p, q, r):
    d = 2 * (p[0] * (q[1] - r[1]) + q[0] * (r[1] - p[1]) + r[0] * (p[1] - q[1]))
    ux = ((p[0] ** 2 + p[1] ** 2) * (q[1] - r[1]) + (q[0] ** 2 + q[1] ** 2) * (r[1] - p[1]) + (r[0] ** 2 + r[1] ** 2) * (p[1] - q[1])) / d
    uy = ((p[0] ** 2 + p[1] ** 2) * (r[0] - q[0]) + (q[0] ** 2 + q[1] ** 2) * (p[0] - r[0]) + (r[0] ** 2 + r[1] ** 2) * (q[0] - p[0])) / d
    return (ux, uy), math.hypot(p[0] - ux, p[1] - uy)


def in2d(p, q, r):
    a, b, c = math.hypot(q[0] - r[0], q[1] - r[1]), math.hypot(r[0] - p[0], r[1] - p[1]), math.hypot(p[0] - q[0], p[1] - q[1])
    s = (a + b + c) / 2.0
    area = abs((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])) / 2.0
    return ((a * p[0] + b * q[0] + c * r[0]) / (a + b + c), (a * p[1] + b * q[1] + c * r[1]) / (a + b + c)), area / s


def ortho2d(p, q, r):
    # H on the altitudes: (H - p).(r - q) = 0 and (H - q).(r - p) = 0
    a1, b1, c1 = r[0] - q[0], r[1] - q[1], p[0] * (r[0] - q[0]) + p[1] * (r[1] - q[1])
    a2, b2, c2 = r[0] - p[0], r[1] - p[1], q[0] * (r[0] - p[0]) + q[1] * (r[1] - p[1])
    det = a1 * b2 - a2 * b1
    return ((c1 * b2 - c2 * b1) / det, (a1 * c2 - a2 * c1) / det)


TRIS = [("a right triangle in the XY plane", (0, 0, 0), (4, 0, 0), (0, 3, 0)), ("an equilateral triangle", (0, 0, 0), (2, 0, 0), (1, math.sqrt(3.0), 0)),
        ("an obtuse triangle (the orthocentre is outside)", (0, 0, 0), (6, 0, 0), (-1, 2, 0)), ("a triangle in space", (1, 2, 3), (4, -1, 2), (0, 5, -2)),
        ("a triangle in a vertical plane", (0, 0, 0), (3, 0, 0), (1, 0, 2)), ("a scalene triangle far from the origin", (10, -20, 30), (14.5, -18, 31), (11, -15, 29.5))]


def gen_center(key, rid, node, name, outs_of, rest_extra, stmt, c1, c2, refuses=True):
    for lab, a, b, c in TRIS:
        o = outs_of(a, b, c)
        case(key, lab, 1, node, {0: [PP(a)], 1: [PP(b)], 2: [PP(c)]}, o, tol=1e-11)
    case(key, "the corners in another order give the same centre", 1, node, {0: [P(0, 3, 0)], 1: [P(0, 0, 0)], 2: [P(4, 0, 0)]}, outs_of((0, 3, 0), (0, 0, 0), (4, 0, 0)), tol=1e-11)
    case(key, "unwired A, B, C are (0,0,0), (1,0,0), (0,1,0)", 2, node, {}, outs_of((0, 0, 0), (1, 0, 0), (0, 1, 0)), tol=1e-12)
    case(key, "only C wired: A and B stay the defaults", 2, node, {2: [P(0, 4, 0)]}, outs_of((0, 0, 0), (1, 0, 0), (0, 4, 0)), tol=1e-11)
    if refuses:
        refuse(key, "three points on one line are refused", node, {0: [P(0, 0, 0)], 1: [P(1, 1, 1)], 2: [P(3, 3, 3)]})
        refuse(key, "two equal points are refused", node, {0: [P(1, 2, 3)], 1: [P(1, 2, 3)], 2: [P(0, 0, 1)]})
        refuse(key, "the second point equal to the third (collinear with A) is refused", node, {0: [P(0, 0, 0)], 1: [P(0, 5, 0)], 2: [P(0, 5, 0)]})
        refuse(key, "an infinite corner is refused", node, {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(0, INF, 0)]})
        refuse(key, "a not-a-number corner is refused", node, {0: [P(0, 0, NAN)], 1: [P(1, 0, 0)], 2: [P(0, 1, 0)]})
        refuse(key, "a corner wired to nothing is refused", node, {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: []})
        refuse(key, "A wired to nothing is refused", node, {0: [], 1: [P(1, 0, 0)], 2: [P(0, 1, 0)]})
        refuse(key, "B wired to nothing is refused", node, {0: [P(0, 0, 0)], 1: [], 2: [P(0, 1, 0)]})


def centre_outs(kind):
    def f(a, b, c):
        p, q, r, to3 = tri2d(a, b, c)
        if kind == "circum":
            o, rad = circum2d(p, q, r)
            return {0: [PP(to3(o))], 1: [N(rad)]}
        if kind == "in":
            o, rad = in2d(p, q, r)
            return {0: [PP(to3(o))], 1: [N(rad)]}
        if kind == "ortho":
            return {0: [PP(to3(ortho2d(p, q, r)))]}
        return {0: [PP(((a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, (a[2] + b[2] + c[2]) / 3.0))]}
    return f


def thin_cases(key, node, kind):
    """Both sides of the 1e-9 limit on the sine at A for a centre node (right angle at B, so the exact answers are simple)."""
    outs_of = centre_outs(kind)
    cases = [("a thin triangle with the sine at A equal to about 2e-9 (above 1e-9) is accepted", (0, 0, 0), (1, 0, 0), (0.5, 1e-9, 0), 1e-6),
             ("a short thin triangle with the sine at A about 2e-9 is accepted (the limit is on the sine)", (0, 0, 0), (1e-3, 0, 0), (0.5e-3, 1e-12, 0), 1e-9)]
    if kind == "circum":  # right angle at B: the centre and radius stay of the size of the triangle
        cases.append(("a thin right triangle (right angle at B) with the sine at A about 2e-9 is accepted", (0, 0, 0), (1, 0, 0), (1, 2e-9, 0), 1e-12))
    for lab, a, b, c, tol in cases:
        case(key, lab, 2, node, {0: [PP(a)], 1: [PP(b)], 2: [PP(c)]}, outs_of(a, b, c), tol=tol)
    refuse(key, "a long thin triangle with the sine at A about 5e-10 is refused (the limit is on the sine)", node, {0: [P(0, 0, 0)], 1: [P(1000, 0, 0)], 2: [P(1000, 5e-7, 0)]})
    refuse(key, "a thin triangle with the sine at A exactly 1e-9 is refused", node, {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(1, 1e-9, 0)]})
    refuse(key, "a thin triangle with the sine at A about 5e-10 (at most 1e-9) is refused", node, {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(1, 5e-10, 0)]})


def gen_centres():
    common_rest = "equality with the reference application's component, tree handling, and the component's appearance, nickname and palette position"
    gen_center("M0151", "D8-GH-MATHS-0151", "Circumcentre", "Circumcentre", centre_outs("circum"), "", "", 0, 0)
    for lab, a, b, c in (("a right triangle: the circumcentre is the middle of the hypotenuse", (0, 0, 0), (4, 0, 0), (0, 3, 0)),):
        case("M0151", lab + " (exact values)", 1, "Circumcentre", {0: [PP(a)], 1: [PP(b)], 2: [PP(c)]}, {0: [P(2, 1.5, 0)], 1: [N(2.5)]}, tol=1e-12)
    thin_cases("M0151", "Circumcentre", "circum")
    row("M0151", "D8-GH-MATHS-0151", "Circumcentre", ("Circumcentre",),
        "Circumcentre (Maths > Trig), modelled by the Dino Flow Circumcentre component: for three points A, B, C (default (0,0,0), (1,0,0), (0,1,0)) not on one line, the centre of the circle through them, in the triangle's own plane in space, and its radius; "
        "points whose angle at A has a sine of at most 1e-9, equal points, values that are not finite points and an input wired to nothing are flagged and give no output.",
        common_rest + ", and the behaviour of triangles that are almost degenerate beyond the limit stated",
        {1: "the value cases of the table give the circle centre and radius of triangles in the plane and in space", 2: "the unwired defaults, both sides of the 1e-9 limit on the sine at A, and refusals of collinear, equal, non-finite and missing points"})
    gen_center("M0152", "D8-GH-MATHS-0152", "Incentre", "Incentre", centre_outs("in"), "", "", 0, 0)
    case("M0152", "a right triangle: exact incentre and inradius", 1, "Incentre", {0: [P(0, 0, 0)], 1: [P(4, 0, 0)], 2: [P(0, 3, 0)]}, {0: [P(1, 1, 0)], 1: [N(1.0)]}, tol=1e-12)
    s = 2e-9
    p, q, r, to3 = tri2d((0, 0, 0), (1, 0, 0), (1, s, 0))
    o, rad = in2d(p, q, r)
    case("M0152", "a thin triangle with the sine at A equal to about 2e-9 (above 1e-9) is accepted", 2, "Incentre", {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(1, s, 0)]},
         {0: [PP(to3(o))], 1: [N(rad)]}, tol=1e-15)
    refuse("M0152", "a long thin triangle with the sine at A about 5e-10 is refused (the limit is on the sine)", "Incentre", {0: [P(0, 0, 0)], 1: [P(1000, 0, 0)], 2: [P(1000, 5e-7, 0)]})
    p, q, r, to3 = tri2d((0, 0, 0), (1e-3, 0, 0), (1e-3, 2e-12, 0))
    o, rad = in2d(p, q, r)
    case("M0152", "a short thin triangle with the sine at A about 2e-9 is accepted (the limit is on the sine)", 2, "Incentre", {0: [P(0, 0, 0)], 1: [P(1e-3, 0, 0)], 2: [P(1e-3, 2e-12, 0)]},
         {0: [PP(to3(o))], 1: [N(rad)]}, tol=1e-18)
    refuse("M0152", "a thin triangle with the sine at A exactly 1e-9 is refused", "Incentre", {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(1, 1e-9, 0)]})
    refuse("M0152", "a thin triangle with the sine at A about 5e-10 (at most 1e-9) is refused", "Incentre", {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(1, 5e-10, 0)]})
    row("M0152", "D8-GH-MATHS-0152", "Incentre", ("Incentre",),
        "Incentre (Maths > Trig), modelled by the Dino Flow Incentre component: for three points A, B, C (default (0,0,0), (1,0,0), (0,1,0)) not on one line, the centre of the circle inside the triangle touching all three sides (the corners averaged with the lengths of the opposite sides as weights) and its radius "
        "(area divided by half the perimeter); points whose angle at A has a sine of at most 1e-9, equal points, values that are not finite points and an input wired to nothing are flagged and give no output.",
        common_rest, {1: "the value cases of the table give the incircle centre and radius", 2: "the unwired defaults, both sides of the 1e-9 limit on the sine at A, and refusals of collinear, equal, non-finite and missing points"})
    gen_center("M0153", "D8-GH-MATHS-0153", "Orthocentre", "Orthocentre", centre_outs("ortho"), "", "", 0, 0)
    case("M0153", "a right triangle: the orthocentre is the right-angle corner", 1, "Orthocentre", {0: [P(0, 0, 0)], 1: [P(4, 0, 0)], 2: [P(0, 3, 0)]}, {0: [P(0, 0, 0)]}, tol=1e-12)
    thin_cases("M0153", "Orthocentre", "ortho")
    row("M0153", "D8-GH-MATHS-0153", "Orthocentre", ("Orthocentre",),
        "Orthocentre (Maths > Trig), modelled by the Dino Flow Orthocentre component: for three points A, B, C (default (0,0,0), (1,0,0), (0,1,0)) not on one line, the point where the three altitudes meet, in the triangle's own plane in space "
        "(for a right triangle the corner of the right angle, for an obtuse one outside the triangle); points whose angle at A has a sine of at most 1e-9, equal points, values that are not finite points and an input wired to nothing are flagged and give no output.",
        common_rest, {1: "the value cases of the table give the point where the altitudes meet", 2: "the unwired defaults, both sides of the 1e-9 limit on the sine at A, and refusals of collinear, equal, non-finite and missing points"})
    gen_center("M0154", "D8-GH-MATHS-0154", "Centroid", "Centroid", centre_outs("cen"), "", "", 0, 0, refuses=False)
    case("M0154", "three points on one line still have a centroid", 2, "Centroid", {0: [P(0, 0, 0)], 1: [P(1, 1, 1)], 2: [P(5, 5, 5)]}, {0: [P(2, 2, 2)]}, tol=1e-12)
    case("M0154", "equal points", 2, "Centroid", {0: [P(1, 2, 3)], 1: [P(1, 2, 3)], 2: [P(1, 2, 3)]}, {0: [P(1, 2, 3)]}, tol=1e-12)
    refuse("M0154", "an infinite corner is refused", "Centroid", {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: [P(0, INF, 0)]})
    refuse("M0154", "a not-a-number corner is refused", "Centroid", {0: [P(0, 0, NAN)], 1: [P(1, 0, 0)], 2: [P(0, 1, 0)]})
    refuse("M0154", "A wired to nothing is refused", "Centroid", {0: [], 1: [P(1, 0, 0)], 2: [P(0, 1, 0)]})
    refuse("M0154", "B wired to nothing is refused", "Centroid", {0: [P(0, 0, 0)], 1: [], 2: [P(0, 1, 0)]})
    refuse("M0154", "C wired to nothing is refused", "Centroid", {0: [P(0, 0, 0)], 1: [P(1, 0, 0)], 2: []})
    row("M0154", "D8-GH-MATHS-0154", "Centroid", ("Centroid",),
        "Centroid (Maths > Trig), modelled by the Dino Flow Centroid component: the average of the three points A, B, C (default (0,0,0), (1,0,0), (0,1,0)), also when they lie on one line or coincide; "
        "values that are not finite points and an input wired to nothing are flagged and give no output.",
        common_rest, {1: "the value cases of the table give the average of the three corners", 2: "the unwired defaults, collinear and equal corners, and refusals of non-finite and missing points"})


# ================================================================================================ Curve
def gen_segment_lengths():
    k = "C0099"

    def seg(pts):
        ls = [math.sqrt((pts[i + 1][0] - pts[i][0]) ** 2 + (pts[i + 1][1] - pts[i][1]) ** 2 + (pts[i + 1][2] - pts[i][2]) ** 2) for i in range(len(pts) - 1)]
        return {0: [N(l) for l in ls], 1: [N(min(ls))], 2: [N(max(ls))]}

    polys = [("a 3-4-5 step then 12 up", [(0, 0, 0), (3, 4, 0), (3, 4, 12)]), ("lengths 5, 3, 4, 1, 7 (the first is neither the shortest nor the longest)", [(0, 0, 0), (5, 0, 0), (5, 3, 0), (1, 3, 0), (1, 4, 0), (8, 4, 0)]),
             ("the first segment is the shortest", [(0, 0, 0), (1, 0, 0), (1, 5, 0), (4, 9, 0)]), ("the first segment is the longest", [(0, 0, 0), (9, 0, 0), (9, 2, 0), (8, 2, 0), (8, 2, 6)]),
             ("a single segment", [(1, 2, 3), (4, 6, 15)]), ("a closed polyline", [(0, 0, 0), (2, 0, 0), (2, 3, 0), (0, 3, 0), (0, 0, 0)]), ("a segment of length 0 (a repeated vertex)", [(0, 0, 0), (1, 0, 0), (1, 0, 0), (1, 2, 0)]),
             ("segments in space with fractions", [(0.5, -1.25, 2), (1.5, 0.75, 4), (-2, 3, 1.5), (0, 0, 0)])]
    for lab, pts in polys:
        case(k, lab, 1, "Segment Lengths", {0: [POLY(*pts)]}, seg(pts), tol=1e-12)
    refuse(k, "a curve of degree 2 is refused", "Segment Lengths", {0: [QUAD((0, 0, 0), (1, 1, 0), (2, 0, 0))]})
    refuse(k, "a polyline with a vertex that is not finite is refused", "Segment Lengths", {0: [POLY((0, 0, 0), (1, 0, 0), (1, INF, 0))]})
    refuse(k, "a number instead of a curve is refused", "Segment Lengths", {0: [N(3)]})
    refuse(k, "a curve wired to nothing is refused", "Segment Lengths", {0: []})
    refuse(k, "nothing wired is refused", "Segment Lengths", {})
    row(k, "D8-GH-CURVE-0099", "Segment Lengths", ("Segment Lengths",),
        "Segment Lengths (Curve > Analysis), modelled by the Dino Flow Segment Lengths component: for a polyline (a degree-1 curve), the lengths of its segments in order and the shortest and the longest of them (a repeated vertex gives a segment of length 0); "
        "a curve of another degree, a polyline with a vertex that is not finite, a value that is not a curve and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Segment Lengths component, the segments of curves that are not polylines (arcs, splines, joined curves), data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the lengths in order, the shortest and the longest", 2: "refusals of curves that are not polylines, non-finite vertices, wrong kinds and missing input",
         3: "the vertex accessors the components read curves through give the degree, the count and the control points of lines and polylines, and refuse an index outside the list"})


def gen_polygon_center():
    k = "C0100"
    U = (1 / 3.0, 2 / 3.0, 2 / 3.0)
    Vv = (2 / 3.0, 1 / 3.0, -2 / 3.0)

    def embed(pts2, o=(0, 0, 0), u=(1, 0, 0), v=(0, 1, 0)):
        return [add(o, add(mul(u, p[0]), mul(v, p[1]))) for p in pts2]

    def centres(pts2, o=(0, 0, 0), u=(1, 0, 0), v=(0, 1, 0)):
        n = len(pts2)
        vc = (sum(p[0] for p in pts2) / n, sum(p[1] for p in pts2) / n)
        ls = [math.hypot(pts2[(i + 1) % n][0] - pts2[i][0], pts2[(i + 1) % n][1] - pts2[i][1]) for i in range(n)]
        tot = sum(ls)
        ec = (sum(ls[i] * (pts2[i][0] + pts2[(i + 1) % n][0]) / 2 for i in range(n)) / tot, sum(ls[i] * (pts2[i][1] + pts2[(i + 1) % n][1]) / 2 for i in range(n)) / tot)
        cr = [pts2[i][0] * pts2[(i + 1) % n][1] - pts2[(i + 1) % n][0] * pts2[i][1] for i in range(n)]
        a = sum(cr) / 2.0
        ac = (sum((pts2[i][0] + pts2[(i + 1) % n][0]) * cr[i] for i in range(n)) / (6 * a), sum((pts2[i][1] + pts2[(i + 1) % n][1]) * cr[i] for i in range(n)) / (6 * a))
        f = lambda q: add(o, add(mul(u, q[0]), mul(v, q[1])))
        return {0: [PP(f(vc))], 1: [PP(f(ec))], 2: [PP(f(ac))]}

    shapes = [("the unit square", [(0, 0), (1, 0), (1, 1), (0, 1)]), ("a triangle", [(0, 0), (4, 0), (1, 3)]), ("an L-shaped polygon (concave)", [(0, 0), (2, 0), (2, 1), (1, 1), (1, 2), (0, 2)]),
              ("the L shape listed clockwise", [(0, 0), (0, 2), (1, 2), (1, 1), (2, 1), (2, 0)]), ("the L shape starting at another corner", [(1, 1), (1, 2), (0, 2), (0, 0), (2, 0), (2, 1)]),
              ("a rectangle far from the origin", [(10, 20), (13, 20), (13, 22), (10, 22)]), ("a pentagon with unequal edges", [(0, 0), (3, 0), (4, 2), (2, 4), (-1, 2)])]
    for lab, s in shapes:
        pts = embed(s)
        case(k, lab, 1, "Polygon Center", {0: [POLY(*(pts + [pts[0]]))]}, centres(s), tol=1e-11)
    for lab, s in shapes[2:3] + shapes[6:]:
        o = (1.0, -2.0, 3.0)
        pts = embed(s, o, U, Vv)
        case(k, lab + " in a tilted plane in space", 1, "Polygon Center", {0: [POLY(*(pts + [pts[0]]))]}, centres(s, o, U, Vv), tol=1e-11)
    sq = [(0, 0), (1, 0), (1, 1), (0, 1)]
    p3 = embed(sq)
    case(k, "a closing vertex 5e-13 from the first (within 1e-12) closes the polygon", 2, "Polygon Center", {0: [POLY(*(p3 + [(5e-13, 0, 0)]))]}, centres(sq), tol=1e-11)
    case(k, "a closing vertex exactly 1e-12 from the first closes the polygon", 2, "Polygon Center", {0: [POLY(*(p3 + [(1e-12, 0, 0)]))]}, centres(sq), tol=1e-11)
    refuse(k, "a triangle with area exactly 1e-12 is refused", "Polygon Center", {0: [POLY((0, 0, 0), (1, 0, 0), (1, 2e-12, 0), (0, 0, 0))]})
    refuse(k, "a closing vertex 2e-12 from the first (beyond 1e-12) leaves the polyline open", "Polygon Center", {0: [POLY(*(p3 + [(2e-12, 0, 0)]))]})
    refuse(k, "an open polyline is refused", "Polygon Center", {0: [POLY(*p3)]})
    refuse(k, "a polyline of three vertices (a closed segment) is refused", "Polygon Center", {0: [POLY((0, 0, 0), (1, 0, 0), (0, 0, 0))]})
    refuse(k, "a closed polyline with all corners on one line is refused", "Polygon Center", {0: [POLY((0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 0, 0))]})
    thin = [(0, 0, 0), (1, 0, 0), (1, 1e-12, 0), (0, 0, 0)]
    refuse(k, "a triangle with area 5e-13 (at most 1e-12) is refused", "Polygon Center", {0: [POLY(*thin)]})
    s2 = [(0, 0), (1, 0), (1, 4e-12)]
    case(k, "a triangle with area 2e-12 (above 1e-12) is accepted", 2, "Polygon Center", {0: [POLY((0, 0, 0), (1, 0, 0), (1, 4e-12, 0), (0, 0, 0))]}, centres(s2), tol=1e-12)
    refuse(k, "a curve of degree 2 is refused", "Polygon Center", {0: [QUAD((0, 0, 0), (1, 1, 0), (0, 0, 0))]})
    refuse(k, "a polyline with a vertex that is not finite is refused", "Polygon Center", {0: [POLY((0, 0, 0), (1, 0, 0), (1, NAN, 0), (0, 0, 0))]})
    refuse(k, "a curve wired to nothing is refused", "Polygon Center", {0: []})
    row(k, "D8-GH-CURVE-0100", "Polygon Center", ("Polygon Center",),
        "Polygon Center (Curve > Analysis), modelled by the Dino Flow Polygon Center component: for a closed planar polyline (degree 1, at least four vertices, the last within 1e-12 of the first) the three centres: the average of the corners (the closing vertex not counted twice), "
        "the average of the edge midpoints weighted by edge length, and the centre of the enclosed area (concave polygons and either winding included); an open polyline, one with area of at most 1e-12, a curve of another degree, "
        "a vertex that is not finite and an input wired to nothing are flagged and give no output; a polyline that is not planar is outside the statement.",
        "equality with the reference application's Polygon Center component, polylines that are not planar or that cross themselves, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the corner, edge and area centres of convex and concave polygons in the plane and in space", 2: "both sides of the 1e-12 closing limit and of the 1e-12 area limit, and refusals of open, degenerate, wrong-shaped and missing input"})


def gen_curve_middle():
    k = "C0105"

    def mid(pts):
        ls = [math.dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1)]
        tot = sum(ls)
        half = tot / 2.0
        cum = 0.0
        for i, l in enumerate(ls):
            if cum + l >= half:
                t = (half - cum) / l
                return {0: [PP(tuple(pts[i][j] + t * (pts[i + 1][j] - pts[i][j]) for j in range(3)))], 1: [N(tot)]}
            cum += l

    polys = [("one segment", [(0, 0, 0), (4, 0, 0)]), ("a 3-4-5 step then 12 up (total 17)", [(0, 0, 0), (3, 4, 0), (3, 4, 12)]), ("two equal segments: the middle is the vertex", [(0, 0, 0), (1, 0, 0), (1, 1, 0)]),
             ("a long first segment holds the middle", [(0, 0, 0), (10, 0, 0), (10, 1, 0)]), ("a long last segment holds the middle", [(0, 0, 0), (1, 0, 0), (1, 10, 0)]),
             ("five segments in space", [(0, 0, 0), (1, 1, 1), (3, 1, 1), (3, 5, 2), (-2, 5, 2), (-2, 0, 7)]), ("a repeated vertex (zero-length segment) before the middle", [(0, 0, 0), (1, 0, 0), (1, 0, 0), (1, 4, 0)]),
             ("the same polyline reversed", [(-2, 0, 7), (-2, 5, 2), (3, 5, 2), (3, 1, 1), (1, 1, 1), (0, 0, 0)]), ("a closed square", [(0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0), (0, 0, 0)])]
    for lab, pts in polys:
        case(k, lab, 1, "Curve Middle", {0: [POLY(*pts)]}, mid(pts), tol=1e-12)
    case(k, "a total length of 2e-12 (above 1e-12) is accepted", 2, "Curve Middle", {0: [POLY((0, 0, 0), (2e-12, 0, 0))]}, {0: [P(1e-12, 0, 0)], 1: [N(2e-12)]}, tol=1e-15)
    refuse(k, "a total length of exactly 1e-12 is refused", "Curve Middle", {0: [POLY((0, 0, 0), (1e-12, 0, 0))]})
    refuse(k, "a total length of 5e-13 (at most 1e-12) is refused", "Curve Middle", {0: [POLY((0, 0, 0), (5e-13, 0, 0))]})
    refuse(k, "a polyline of zero length is refused", "Curve Middle", {0: [POLY((1, 1, 1), (1, 1, 1), (1, 1, 1))]})
    refuse(k, "a curve of degree 2 is refused", "Curve Middle", {0: [QUAD((0, 0, 0), (1, 1, 0), (2, 0, 0))]})
    refuse(k, "a polyline with a vertex that is not finite is refused", "Curve Middle", {0: [POLY((0, 0, 0), (INF, 0, 0))]})
    refuse(k, "a curve wired to nothing is refused", "Curve Middle", {0: []})
    row(k, "D8-GH-CURVE-0105", "Curve Middle", ("Curve Middle",),
        "Curve Middle (Curve > Analysis), modelled by the Dino Flow Curve Middle component: for a polyline (a degree-1 curve) the point half way along it measured along its length (at a vertex when the half length falls exactly there), and its total length; "
        "a total length of at most 1e-12, a curve of another degree, a vertex that is not finite and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Curve Middle component (which works on any curve, by parameter or by length), curves that are not polylines, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the point at half the length and the total length", 2: "both sides of the 1e-12 length limit and refusals of wrong-shaped, non-finite and missing input"})


def gen_knot_vector():
    k = "C0125"

    def kn(d, n):
        return [N(x) for x in [0] * (d + 1) + list(range(1, n - d)) + [n - d] * (d + 1)]

    for d, n in ((3, 4), (3, 7), (1, 2), (2, 3), (2, 6), (5, 6), (1, 5), (4, 9)):
        case(k, "degree %d with %d control points" % (d, n), 1, "Knot Vector", {0: [I(d)], 1: [I(n)]}, {0: kn(d, n)}, tol=0.0)
    case(k, "nothing wired: degree 3 with 4 control points", 2, "Knot Vector", {}, {0: kn(3, 4)}, tol=0.0)
    case(k, "only the degree wired: the count is 4", 2, "Knot Vector", {0: [I(2)]}, {0: kn(2, 4)}, tol=0.0)
    case(k, "only the count wired: the degree is 3", 2, "Knot Vector", {1: [I(6)]}, {0: kn(3, 6)}, tol=0.0)
    case(k, "the degree wired to nothing counts as 3", 2, "Knot Vector", {0: [], 1: [I(5)]}, {0: kn(3, 5)}, tol=0.0)
    case(k, "the count wired to nothing counts as 4", 2, "Knot Vector", {0: [I(2)], 1: []}, {0: kn(2, 4)}, tol=0.0)
    case(k, "an infinite degree counts as 3", 2, "Knot Vector", {0: [N(INF)], 1: [I(5)]}, {0: kn(3, 5)}, tol=0.0)
    case(k, "degree given as the number 2.0", 2, "Knot Vector", {0: [N(2.0)], 1: [N(5.0)]}, {0: kn(2, 5)}, tol=0.0)
    for lab, d, n in (("degree 0", 0, 4), ("degree -1", -1, 4), ("a count equal to the degree", 3, 3), ("a count below the degree", 4, 2), ("degree 1 with 1 control point", 1, 1)):
        refuse(k, "%s is refused" % lab, "Knot Vector", {0: [I(d)], 1: [I(n)]})
    row(k, "D8-GH-CURVE-0125", "Knot Vector", ("Knot Vector",),
        "Knot Vector (Curve > Spline), modelled by the Dino Flow Knot Vector component: the clamped uniform knot vector of a curve of the given Degree (default 3) with Count control points (default 4), as Count + Degree + 1 numbers: Degree + 1 zeros, "
        "the whole numbers 1 to Count - Degree - 1, then Degree + 1 copies of Count - Degree; an input wired to nothing or not a finite number counts as its default; a Degree below 1 and a Count not above the Degree are flagged and give no output.",
        "equality with the reference application's Knot Vector component (its periodic and normalised forms and its output layout), data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the clamped uniform knots for several degrees and counts", 2: "the unwired defaults, inputs wired to nothing, and refusals of a degree below 1 and a count not above the degree"})


# ================================================================================================ Intersect
def gen_line_plane():
    k = "X0030"

    def lp(a, b, pl):
        o, x, y = pl
        n = unit(cross(x, y))
        d = sub(b, a)
        t = dot(n, sub(o, a)) / dot(n, d)
        return {0: [PP(add(a, mul(d, t)))], 1: [N(t)]}

    xy = ((0, 0, 0), (1, 0, 0), (0, 1, 0))
    specs = [("a vertical line through the XY plane", (0, 0, 5), (0, 0, -5), xy), ("beyond the end of the line (t below 0)", (0, 0, 1), (0, 0, 2), xy), ("beyond the start of the line (t above 1)", (0, 0, 2), (0, 0, 1), xy),
             ("an oblique line", (1, 1, 1), (3, 1, 3), ((0, 0, -2), (1, 0, 0), (0, 1, 0))), ("onto a tilted plane", (2, -1, 4), (3, 5, -2), ((1, 1, 1), (1, -1, 0), (0, 1, -1))),
             ("the line starts on the plane (t = 0)", (4, 5, 0), (7, 9, 3), xy), ("the line ends on the plane (t = 1)", (4, 5, 3), (7, 9, 0), xy), ("a plane with a long normal-making axes", (0, 0, 0), (2, 3, 6), ((0, 0, 7), (0, 3, 0), (5, 0, 0)))]
    for lab, a, b, pl in specs:
        case(k, lab, 1, "Line | Plane", {0: [POLY(a, b)], 1: [PL(*pl)]}, lp(a, b, pl))
    case(k, "unwired plane: the world XY plane", 2, "Line | Plane", {0: [POLY((1, 2, 3), (1, 2, 7))]}, lp((1, 2, 3), (1, 2, 7), xy), tol=1e-12)
    case(k, "a line whose cosine with the normal is 2e-9 (above 1e-9) is accepted", 2, "Line | Plane", {0: [POLY((0, 0, 1), (1, 0, 1 + 2e-9))]}, lp((0, 0, 1), (1, 0, 1 + 2e-9), xy), tol=1e-3)
    refuse(k, "a line whose cosine with the normal is 5e-10 (at most 1e-9) is refused", "Line | Plane", {0: [POLY((0, 0, 1), (1, 0, 1 + 5e-10))]})
    refuse(k, "a line whose cosine with the normal is exactly 1e-9 is refused", "Line | Plane", {0: [POLY((0, 0, 0), (1, 0, 1e-9))]})
    refuse(k, "a long line 5e-10 from parallel is refused (the limit is on the unit direction)", "Line | Plane", {0: [POLY((0, 0, 0), (1000, 0, 5e-7))]})
    case(k, "a short line 2e-9 from parallel is accepted (the limit is on the unit direction)", 2, "Line | Plane", {0: [POLY((0, 0, 1), (1e-3, 0, 1 + 2e-12))]}, lp((0, 0, 1), (1e-3, 0, 1 + 2e-12), xy), tol=1e-3)
    refuse(k, "a line parallel to the plane is refused", "Line | Plane", {0: [POLY((0, 0, 1), (5, 5, 1))]})
    refuse(k, "a line in the plane is refused", "Line | Plane", {0: [POLY((0, 0, 0), (5, 5, 0))]})
    refuse(k, "a line of zero length is refused", "Line | Plane", {0: [POLY((1, 1, 1), (1, 1, 1))]})
    refuse(k, "a polyline of three vertices is refused", "Line | Plane", {0: [POLY((0, 0, 1), (0, 0, 2), (0, 0, 3))]})
    refuse(k, "a curve of degree 2 is refused", "Line | Plane", {0: [QUAD((0, 0, 1), (1, 1, 0), (2, 0, -1))]})
    refuse(k, "a plane with parallel axes is refused", "Line | Plane", {0: [POLY((0, 0, 1), (0, 0, -1))], 1: [PL((0, 0, 0), (1, 0, 0), (3, 0, 0))]})
    refuse(k, "a plane wired to nothing is refused", "Line | Plane", {0: [POLY((0, 0, 1), (0, 0, -1))], 1: []})
    refuse(k, "a line wired to nothing is refused", "Line | Plane", {0: []})
    row(k, "D8-GH-XSECT-0030", "Line | Plane", ("Line | Plane",),
        "Line | Plane (Intersect > Mathematical), modelled by the Dino Flow Line | Plane component: where the infinite line through a line's start S and end E (a degree-1 curve of two control points, longer than 1e-12) meets a plane (unit normal n = X cross Y, origin O): "
        "the point S + t (E - S) with t = n.(O - S) / n.(E - S) and the parameter t itself (0 at the start, 1 at the end, outside 0 to 1 beyond the ends); the unwired plane is the world XY plane; "
        "a line whose unit direction has |n.d| of at most 1e-9, a line that is shorter, has more vertices or another degree, a plane with parallel axes and an input wired to nothing are flagged and give no output.",
        "equality with the reference application's Line | Plane component and its Line type, whether the reference application limits the crossing to the segment, data matching, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the crossing point and the parameter, inside and beyond the ends of the line", 2: "the unwired plane, both sides of the 1e-9 limit on |n.d|, and refusals of parallel, degenerate, wrong-shaped and missing input"})


# ================================================================================================ emit
def cxx_double(x):
    if x != x:
        return "kNaN"
    if x == INF:
        return "kInf"
    if x == -INF:
        return "-kInf"
    r = repr(float(x))
    return r


def cxx_item(it):
    k, x, y, z, v = it[:5]
    return "{'%s', %s, %s, %s, {%s}, \"%s\"}" % (k, cxx_double(x), cxx_double(y), cxx_double(z), ", ".join(cxx_double(t) for t in v), it[5] if len(it) > 5 else "")


def cxx_ports(ports):
    return "{%s}" % ", ".join("{%d, {%s}}" % (p, ", ".join(cxx_item(i) for i in items)) for p, items in sorted(ports.items()))


def main():
    gen_unit("U0083", "D8-GH-VECTOR-0083", "Unit Y", 1, "Unit Y", sibling=True)
    gen_unit("U0084", "D8-GH-VECTOR-0084", "Unit Z", 2, "Unit Z")
    gen_muldiv()
    gen_topolar()
    gen_points_numbers()
    gen_numbers_points()
    gen_line_pt()
    gen_line_line()
    gen_project_along()
    gen_orient()
    gen_one_over_x()
    gen_centres()
    gen_segment_lengths()
    gen_polygon_center()
    gen_curve_middle()
    gen_knot_vector()
    gen_line_plane()

    hdr = ["// GENERATED by tools/xo/family_harness/gen_ghgeom.py - do not edit; regenerate with the script.",
           "// The tables of the ghgeom family: one vector of cases per Register row (expected values from the Python oracle in the generator).",
           "#pragma once", "", '#include "../fam_ghgeom_types.h"', "", "namespace fam_ghgeom {", ""]
    for key in sorted(CASES):
        hdr.append("inline const std::vector<GhCase> k%sc = {" % key)
        for c in CASES[key]:
            nin, nout = NODES[c["node"]]
            hdr.append('  {"%s", %d, "%s", %s, %s, %s, %s, %d, %d},' % (c["label"].replace('"', "'"), c["group"], c["node"], cxx_double(c["tol"]), "true" if c["refuse"] else "false", cxx_ports(c["ins"]), cxx_ports(c["outs"]), nin, nout))
        hdr.append("};")
        hdr.append("")
    hdr.append("}  // namespace fam_ghgeom")
    os.makedirs(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data"), exist_ok=True)
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_ghgeom_data.h"), "w").write("\n".join(hdr) + "\n")

    t = ["// GENERATED by tools/xo/family_harness/gen_ghgeom.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_ghgeom_data.h through fam_ghgeom_support.h.",
         "#ifdef DINO8_TEST_HAS_FLOW_ENGINE", '#include "data/fam_ghgeom_data.h"', '#include "fam_ghgeom_support.h"', '#include "test_registry.h"', ""]
    out_rows = []
    for key in sorted(ROWS):
        r = ROWS[key]
        nodes = ", ".join('"%s"' % n for n in r["nodes"])
        t.append("D8_EXTRA_TEST(FamGhgeom%s) {" % key)
        t.append("  const std::vector<fam_ghgeom::GhCase>& cases = fam_ghgeom::k%sc;" % key)
        for cid in sorted(r["clauses"]):
            t.append("  // clause: %s c%d" % (r["id"], cid))
            if key == "V0096" and cid == 3:
                t.append('  fam_ghgeom::CheckOutputCollection("%s");' % r["id"])
            elif key == "C0099" and cid == 3:
                t.append('  fam_ghgeom::CheckCurveAccessors("%s");' % r["id"])
            else:
                t.append('  fam_ghgeom::CheckGroup("%s", cases, %d, {%s});' % (r["id"], cid, nodes))
        t.append("}")
        t.append("")
        ncases = len(CASES[key])
        nref = sum(1 for c in CASES[key] if c["refuse"])
        out_rows.append(dict(id=r["id"], key=key, test="extra::FamGhgeom%s" % key, name=r["name"], nodes=list(r["nodes"]), statement=r["statement"],
                             corpus="%d table cases (%d of them invalid inputs that must be refused) over the component(s) %s, generated in pure Python by tools/xo/family_harness/gen_ghgeom.py; groups: %s" % (
                                 ncases, nref, ", ".join(r["nodes"]), "; ".join("c%d %s" % (c, r["clauses"][c]) for c in sorted(r["clauses"]))),
                             tolerance={"class": "TOLERANCE", "threshold": "absolute 1e-12 on every compared number unless the case states another (tighter for exact values, looser only where the expected value is itself 1e9 large); kinds, counts and refusals exact"},
                             rest=r["rest"], clauses=[{"id": "c%d" % c, "text": r["clauses"][c]} for c in sorted(r["clauses"])], ncases=ncases))
    t.append("#endif  // DINO8_TEST_HAS_FLOW_ENGINE")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_ghgeom_tests.cpp"), "w").write("\n".join(t) + "\n")
    json.dump(out_rows, open(os.path.join(HERE, "ghgeom_rows.json"), "w"), indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(out_rows), sum(len(v) for v in CASES.values())))


main()
