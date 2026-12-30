#!/usr/bin/env python3
"""Generator of the census15 family (rigging solvers): case tables with an independent Python oracle, the generated test file and the row records
applied to the Register.  Standard library only (python 3.9).  Run from the repository root:
    python3 tools/xo/family_harness/gen_rigcensusfifteen.py
Writes dino8-kernel/tests/extra/data/fam_rigcensusfifteen_data.h, dino8-kernel/tests/extra/fam_rigcensusfifteen_tests.cpp and
tools/xo/family_harness/rigcensusfifteen_rows.json.
The oracle shares no code with the C++: the inverse kinematics uses the law of cosines with exact decimal arithmetic (the C++ projects along the
line), chains use rotation matrices built from axis and angle (the C++ builds them from quaternions), bendy bone points use de Casteljau with exact
fractions (the C++ uses the Bernstein form), envelope distances use exact fractions and decimal square roots, stored weights are rounded to 32 bits."""
import json
import math
import os
import struct
from decimal import Decimal, getcontext
from fractions import Fraction

getcontext().prec = 60
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NAN = float("nan")
INF = float("inf")
TOL = 1e-12
D = Decimal
PI = math.pi


def fmt(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return "%d.0" % x
    if x != x:
        return "std::numeric_limits<double>::quiet_NaN()"
    if x == INF:
        return "std::numeric_limits<double>::infinity()"
    if x == -INF:
        return "-std::numeric_limits<double>::infinity()"
    return repr(float(x))


class T:
    """one table: a list of cases"""
    def __init__(self, name):
        self.name = name
        self.cases = []

    def add(self, label, clause, inp, want=None, refuse=False, tol=TOL):
        self.cases.append((label, clause, list(inp), list(want or []), refuse, tol))


# ------------------------------------------------------------------ oracle: inverse kinematics (law of cosines, exact decimals)
def dsub(a, b): return [x - y for x, y in zip(a, b)]
def ddot(a, b): return sum(x * y for x, y in zip(a, b))
def dscale(a, s): return [x * s for x in a]
def dnorm(a): return ddot(a, a).sqrt()
def dcross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def ik(root, l1, l2, target, pole, ang):
    r, tg, p = [[D(x) for x in v] for v in (root, target, pole)]
    L1, L2 = D(l1), D(l2)
    to = dsub(tg, r)
    d = dnorm(to)
    dr = dscale(to, 1 / d)
    # the regime (extended, folded or in between) is decided on the double-precision lengths, as the specification of the reach interval is inclusive
    tf = [target[i] - root[i] for i in range(3)]
    d_f = math.sqrt(tf[0] * tf[0] + tf[1] * tf[1] + tf[2] * tf[2])
    hi_f, lo_f = l1 + l2, abs(l1 - l2)
    reached = lo_f <= d_f <= hi_f
    up = dsub(p, r)
    side = dsub(up, dscale(dr, ddot(up, dr)))
    u0 = dscale(side, 1 / dnorm(side))
    c, s = D(math.cos(ang)), D(math.sin(ang))
    u = [u0[i] * c + dcross(dr, u0)[i] * s for i in range(3)]
    if d_f >= hi_f:
        dd = D(hi_f)
        mid = [r[i] + dr[i] * L1 for i in range(3)]
    elif d_f <= lo_f:
        dd = D(lo_f)
        mid = [r[i] + dr[i] * (L1 if l1 > l2 else -L1) for i in range(3)]
    else:
        dd = d
        cosA = (L1 * L1 + dd * dd - L2 * L2) / (2 * L1 * dd)
        sinA = (1 - cosA * cosA).sqrt()
        mid = [r[i] + L1 * (dr[i] * cosA + u[i] * sinA) for i in range(3)]
    end = [r[i] + dr[i] * dd for i in range(3)]
    return [float(x) for x in mid] + [float(x) for x in end] + [1.0 if reached else 0.0]


def ik_in(root, l1, l2, target, pole, ang):
    return list(root) + [l1, l2] + list(target) + list(pole) + [ang]


def ik_case(t, label, clause, root, l1, l2, target, pole, ang=0.0, tol=TOL):
    t.add(label, clause, ik_in(root, l1, l2, target, pole, ang), ik(root, l1, l2, target, pole, ang), False, tol)


def ik_refuse(t, label, root, l1, l2, target, pole, ang=0.0):
    t.add(label, "c3", ik_in(root, l1, l2, target, pole, ang), [], True)


def build_ik_reach():
    t = T("ik_reach")
    O = (0.0, 0.0, 0.0)
    ik_case(t, "right angle at the middle joint, target on x", "c1", O, 3.0, 4.0, (5.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "root away from the origin, equal bones", "c1", (1.0, 2.0, 3.0), 2.0, 2.0, (1.0, 2.0, 6.0), (2.0, 2.0, 3.0))
    ik_case(t, "oblique target, long first bone", "c1", O, 2.5, 1.5, (1.0, 2.0, 2.0), (0.0, 0.0, 1.0))
    ik_case(t, "oblique target, short first bone", "c1", O, 1.5, 2.5, (1.0, 2.0, 2.0), (0.0, 0.0, 1.0))
    ik_case(t, "negative coordinates and fractional lengths", "c1", (-1.5, 0.25, 2.0), 1.7, 2.3, (-3.0, -1.0, 0.5), (0.0, 5.0, 0.0))
    ik_case(t, "end at the target: the end equals the target", "c1", O, 3.0, 4.0, (0.0, 3.0, 4.0), (1.0, 0.0, 0.0))
    ik_case(t, "exactly fully extended (distance l1 + l2)", "c2", O, 3.0, 4.0, (0.0, 0.0, 7.0), (0.0, 1.0, 0.0))
    ik_case(t, "exactly fully folded, long first bone (distance l1 - l2)", "c2", O, 4.0, 3.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "exactly fully folded, short first bone (distance l2 - l1)", "c2", O, 3.0, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "beyond the reach: the end stops at l1 + l2 on the target line", "c2", O, 3.0, 4.0, (0.0, 0.0, 10.0), (0.0, 1.0, 0.0))
    ik_case(t, "inside the minimum reach: the end stops at |l1 - l2|", "c2", O, 4.0, 3.0, (0.5, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "inside the minimum reach, short first bone", "c2", O, 3.0, 4.0, (0.0, 0.5, 0.0), (1.0, 0.0, 0.0))
    ik_case(t, "just inside the full extension (0.001 short)", "c2", O, 3.0, 4.0, (0.0, 0.0, 6.999), (0.0, 1.0, 0.0), tol=1e-11)
    ik_case(t, "equal bones, target very close but not refused (distance 2e-9)", "c2", O, 1.0, 1.0, (2e-9, 0.0, 0.0), (0.0, 1.0, 0.0), tol=1e-9)
    ik_case(t, "the reached flag is false just past the extension", "c2", O, 3.0, 4.0, (0.0, 0.0, 7.5), (0.0, 1.0, 0.0))
    hi_ = 4.798 + 2.141
    ik_case(t, "exactly at the sum of two lengths that are not exact in binary: the middle joint is on the line", "c2", O, 4.798, 2.141, (0.0, 0.0, hi_), (0.0, 1.0, 0.0))
    lo_ = abs(2.5 - 2.4)
    ik_case(t, "exactly at the difference of two lengths that are not exact in binary: folded onto the line", "c2", O, 2.5, 2.4, (0.0, 0.0, lo_), (0.0, 1.0, 0.0))
    ik_case(t, "reach boundary: 0.05 percent beyond l1 + l2 is out of reach and clamped to the sum", "c2", O, 3.0, 4.0, (0.0, 0.0, 7.0 * 1.0005), (0.0, 1.0, 0.0))
    ik_case(t, "reach boundary: 1e-9 beyond l1 + l2 is out of reach and clamped to the sum", "c2", O, 3.0, 4.0, (0.0, 0.0, 7.0 + 1e-9), (0.0, 1.0, 0.0), tol=1e-9)
    ik_case(t, "reach boundary: 0.1 percent above |l1 - l2|, long first bone, is reached and off the line", "c2", O, 4.0, 3.0, (1.001, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "reach boundary: 0.1 percent below |l1 - l2|, long first bone, is out of reach and folded", "c2", O, 4.0, 3.0, (0.999, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "reach boundary: 0.1 percent above |l1 - l2|, short first bone, is reached and off the line", "c2", O, 3.0, 4.0, (0.0, 1.001, 0.0), (1.0, 0.0, 0.0))
    ik_case(t, "reach boundary: 0.1 percent below |l1 - l2|, short first bone, is out of reach and folded", "c2", O, 3.0, 4.0, (0.0, 0.999, 0.0), (1.0, 0.0, 0.0))
    ik_case(t, "reach boundary: 0.05 percent above |l1 - l2| is reached and off the line", "c2", O, 4.0, 3.0, (1.0005, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "reach boundary: 0.05 percent below |l1 - l2| is out of reach and folded", "c2", O, 4.0, 3.0, (0.9995, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_case(t, "a target at exactly 1e-9 from the root is accepted", "c2", O, 1.0, 1.0, (1e-9, 0.0, 0.0), (0.0, 1.0, 0.0), tol=1e-9)
    ik_refuse(t, "target on the root", O, 3.0, 4.0, O, (0.0, 1.0, 0.0))
    ik_refuse(t, "second bone length zero", O, 3.0, 0.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "first bone length infinite", O, INF, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "second bone length infinite", O, 3.0, INF, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "second bone length not a number", O, 3.0, NAN, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "target y not a number", O, 3.0, 4.0, (1.0, NAN, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "target z infinite", O, 3.0, 4.0, (1.0, 0.0, INF), (0.0, 1.0, 0.0))
    ik_refuse(t, "root z not a number", (0.0, 0.0, NAN), 3.0, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "target closer than 1e-9", O, 3.0, 4.0, (5e-10, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "first bone length zero", O, 0.0, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "second bone length negative", O, 3.0, -4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "first bone length not a number", O, NAN, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "target not finite", O, 3.0, 4.0, (INF, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "root not finite", (NAN, 0.0, 0.0), 3.0, 4.0, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
    ik_refuse(t, "pole angle not finite", O, 3.0, 4.0, (5.0, 0.0, 0.0), (0.0, 1.0, 0.0), INF)
    return t


def build_ik_pole():
    t = T("ik_pole")
    O = (0.0, 0.0, 0.0)
    a = (5.0, 0.0, 0.0)
    ik_case(t, "pole above: the middle joint bends toward +y", "c1", O, 3.0, 4.0, a, (0.0, 10.0, 0.0))
    ik_case(t, "pole below: the middle joint bends toward -y", "c1", O, 3.0, 4.0, a, (0.0, -1.0, 0.0))
    ik_case(t, "pole to the side: the middle joint bends toward +z", "c1", O, 3.0, 4.0, a, (3.0, 0.0, 7.0))
    ik_case(t, "only the part of the pole off the line counts (far along the line)", "c1", O, 3.0, 4.0, a, (-100.0, 0.001, 0.0))
    ik_case(t, "distance of the pole does not matter", "c1", O, 3.0, 4.0, a, (0.0, 1e-3, 0.0))
    ik_case(t, "oblique pole direction", "c1", (1.0, -2.0, 0.5), 2.5, 2.0, (2.0, 1.0, 2.5), (4.0, 3.0, -1.0))
    ik_case(t, "pole angle a quarter turn", "c2", O, 3.0, 4.0, a, (0.0, 1.0, 0.0), PI / 2)
    ik_case(t, "pole angle a half turn flips the bend", "c2", O, 3.0, 4.0, a, (0.0, 1.0, 0.0), PI)
    ik_case(t, "pole angle minus a quarter turn", "c2", O, 3.0, 4.0, a, (0.0, 1.0, 0.0), -PI / 2)
    ik_case(t, "pole angle a full turn changes nothing", "c2", O, 3.0, 4.0, a, (0.0, 1.0, 0.0), 2 * PI)
    ik_case(t, "pole angle 40 degrees", "c2", O, 3.0, 4.0, a, (0.0, 1.0, 0.0), math.radians(40))
    ik_case(t, "pole angle with an oblique line", "c2", (0.5, 0.5, 0.5), 3.0, 3.5, (2.0, 3.0, 4.0), (0.0, 0.0, 5.0), math.radians(-70))
    ik_case(t, "extended chain: the pole angle changes nothing", "c2", O, 3.0, 4.0, (0.0, 0.0, 9.0), (1.0, 0.0, 0.0), 1.0)
    ik_case(t, "pole exactly 1e-9 off the line is accepted", "c2", O, 3.0, 4.0, a, (2.0, 1e-9, 0.0))
    ik_case(t, "pole 1e-7 off the line is accepted", "c2", O, 3.0, 4.0, a, (2.0, 1e-7, 0.0))
    ik_refuse(t, "pole on the root-target line", O, 3.0, 4.0, a, (10.0, 0.0, 0.0))
    ik_refuse(t, "pole z infinite", O, 3.0, 4.0, a, (0.0, 1.0, INF))
    ik_refuse(t, "pole behind the root on the line", O, 3.0, 4.0, a, (-2.0, 0.0, 0.0))
    ik_refuse(t, "pole at the root", O, 3.0, 4.0, a, O)
    ik_refuse(t, "pole off the line by less than 1e-9", O, 3.0, 4.0, a, (2.0, 5e-10, 0.0))
    ik_refuse(t, "pole not finite", O, 3.0, 4.0, a, (0.0, NAN, 0.0))
    return t


def build_chain_idx():
    t = T("chain_idx")
    line = [-1, 0, 1, 2, 3]
    tree = [-1, 0, 0, 1, 1, 2]

    def case(label, clause, parents, tip, length):
        want = []
        cur = tip
        while cur >= 0 and (length == 0 or len(want) < length):
            want.append(cur)
            cur = parents[cur]
        t.add(label, clause, [tip, length] + parents, list(reversed(want)))

    case("one bone: the tip alone", "c1", line, 4, 1)
    case("two bones", "c1", line, 4, 2)
    case("three bones, root side first", "c1", line, 4, 3)
    case("a chain from a middle tip", "c1", line, 2, 2)
    case("a branch of a tree", "c1", tree, 4, 2)
    case("length 0 runs to the root", "c2", line, 4, 0)
    case("length 0 on a tree branch", "c2", tree, 5, 0)
    case("length equal to the depth gives the whole chain", "c2", line, 4, 5)
    case("length one more than the depth stops at the root", "c2", line, 4, 6)
    case("length far above the depth", "c2", tree, 3, 99)
    case("the tip is the root bone", "c2", line, 0, 3)
    case("the tip is the root bone, length 0", "c2", line, 0, 0)
    t.add("tip below zero", "c3", [-1, 2] + line, [], True)
    t.add("tip past the last bone", "c3", [5, 2] + line, [], True)
    t.add("no bones at all", "c3", [0, 1], [], True)
    t.add("negative length", "c3", [4, -1] + line, [], True)
    t.add("a parent index not before its child", "c3", [1, 2, -1, 2, 0], [], True)
    t.add("a parent index below -1", "c3", [1, 1, -1, -2], [], True)
    t.add("the first bone is its own parent", "c3", [0, 1, 0], [], True)
    t.add("a bone is its own parent", "c3", [0, 1, -1, 1], [], True)
    return t


# ------------------------------------------------------------------ oracle: bone chains with rotation matrices from axis and angle
def rod(axis, ang):
    n = math.sqrt(sum(a * a for a in axis))
    x, y, z = [a / n for a in axis]
    c, s = math.cos(ang), math.sin(ang)
    o = 1 - c
    return [[c + o * x * x, o * x * y - s * z, o * x * z + s * y], [o * y * x + s * z, c + o * y * y, o * y * z - s * x], [o * z * x - s * y, o * z * y + s * x, c + o * z * z]]


def mm(a, b): return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def mv(a, v): return [sum(a[i][k] * v[k] for k in range(3)) for i in range(3)]
IDM = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]


def quat_of(axis, ang, mult=1.0):
    n = math.sqrt(sum(a * a for a in axis))
    h = ang / 2
    return [mult * math.cos(h)] + [mult * math.sin(h) * a / n for a in axis]


class B:
    def __init__(self, parent, offset, length, axis=(0, 0, 1), ang=0.0, scale=1.0, irot=True, iscale=True, qmult=1.0):
        self.parent, self.offset, self.length, self.axis, self.ang, self.scale, self.irot, self.iscale, self.qmult = parent, offset, length, axis, ang, scale, irot, iscale, qmult


def chain_in(bones):
    out = []
    for b in bones:
        out += [float(b.parent)] + list(b.offset) + [b.length] + quat_of(b.axis, b.ang, b.qmult) + [b.scale, 1.0 if b.irot else 0.0, 1.0 if b.iscale else 0.0]
    return out


def chain_want(bones):
    world = []
    out = []
    for i, b in enumerate(bones):
        local = rod(b.axis, b.ang)
        if b.parent < 0:
            head, rot, sc = list(b.offset), local, b.scale
        else:
            p = world[b.parent]
            head = [p["head"][k] + mv(p["rot"], [x * p["scale"] for x in b.offset])[k] for k in range(3)]
            rot = mm(p["rot"], local) if b.irot else local
            sc = p["scale"] * b.scale if b.iscale else b.scale
        tail = [head[k] + mv(rot, [0, b.length * sc, 0])[k] for k in range(3)]
        xa = mv(rot, [1, 0, 0])
        world.append({"head": head, "rot": rot, "scale": sc})
        out += head + tail + xa + [sc]
    return out


def chain_case(t, label, clause, bones, tol=TOL):
    t.add(label, clause, chain_in(bones), chain_want(bones), False, tol)


def build_inherit_rot():
    t = T("inherit_rot")
    Z, X = (0, 0, 1), (1, 0, 0)
    q = math.radians
    for flag, clause, name in ((True, "c1", "inherits"), (False, "c2", "ignores")):
        chain_case(t, "a child %s a parent turned 90 degrees about z" % name, clause, [B(-1, (0, 0, 0), 2, Z, q(90)), B(0, (0, 2, 0), 1, irot=flag)])
        chain_case(t, "a child %s a parent turned 35 degrees about an oblique axis, with its own turn" % name, clause,
                   [B(-1, (1, 1, 1), 2, (1, 2, 3), q(35)), B(0, (0.5, 2, 0), 1.5, X, q(50), irot=flag)])
    chain_case(t, "a chain of three: the flag of the middle bone decides what the last one inherits (middle off)", "c2",
               [B(-1, (0, 0, 0), 2, Z, q(90)), B(0, (0, 2, 0), 1, X, q(30), irot=False), B(1, (0, 1, 0), 1, irot=True)])
    chain_case(t, "a chain of three: all inherit", "c1", [B(-1, (0, 0, 0), 2, Z, q(90)), B(0, (0, 2, 0), 1, X, q(30)), B(1, (0, 1, 0), 1)])
    chain_case(t, "the flag does not move the head: the head follows the parent turn either way", "c2",
               [B(-1, (0, 0, 0), 1, X, q(90)), B(0, (0, 1, 0), 1, irot=False)])
    chain_case(t, "a root bone has nothing to inherit: its flag is ignored", "c2", [B(-1, (0, 0, 0), 2, Z, q(45), irot=False)])
    chain_case(t, "quaternions that are not of unit length are normalised", "c1", [B(-1, (0, 0, 0), 2, Z, q(90), qmult=2.0), B(0, (0, 2, 0), 1, X, q(20), qmult=0.5)])
    chain_case(t, "quaternions of length 3 about y and about an oblique axis are normalised", "c1", [B(-1, (0, 0, 0), 2, (0, 1, 0), q(80), qmult=3.0), B(0, (0, 2, 0), 1, (2, -1, 3), q(65), qmult=0.25)])
    chain_case(t, "a head offset with all three parts through a turned parent", "c1", [B(-1, (0, 0, 0), 2, (1, 2, 3), q(55)), B(0, (1.5, 2, 2.5), 1, X, q(20)), B(1, (-1, 0.5, 3), 1)])
    t.add("a parent index of -2", "c3", [-2.0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1], [], True)
    t.add("an offset with z not a number", "c3", [-1.0, 0, 0, NAN, 1, 1, 0, 0, 0, 1, 1, 1], [], True)
    t.add("a parent index not before its child", "c3", [1.0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1], [], True)
    t.add("a zero rotation quaternion", "c3", [-1.0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 1], [], True)
    t.add("a length that is not a number", "c3", [-1.0, 0, 0, 0, NAN, 1, 0, 0, 0, 1, 1, 1], [], True)
    return t


def build_inherit_scale():
    t = T("inherit_scale")
    Z, X = (0, 0, 1), (1, 0, 0)
    q = math.radians
    for flag, clause, name in ((True, "c1", "multiplies"), (False, "c2", "ignores")):
        chain_case(t, "a child %s the parent scale 2 (own scale 3)" % name, clause, [B(-1, (0, 0, 0), 2, scale=2.0), B(0, (0, 2, 0), 1, scale=3.0, iscale=flag)])
        chain_case(t, "a child %s the parent scale 0.5 on a turned parent" % name, clause,
                   [B(-1, (1, 0, 0), 2, Z, q(60), scale=0.5), B(0, (0, 2, 0), 1.5, X, q(25), scale=1.5, iscale=flag)])
    chain_case(t, "three bones: the middle bone ignores, the last multiplies the middle", "c2",
               [B(-1, (0, 0, 0), 1, scale=2.0), B(0, (0, 1, 0), 1, scale=3.0, iscale=False), B(1, (0, 1, 0), 1, scale=5.0)])
    chain_case(t, "three bones: all multiply", "c1", [B(-1, (0, 0, 0), 1, scale=2.0), B(0, (0, 1, 0), 1, scale=3.0), B(1, (0, 1, 0), 1, scale=5.0)])
    chain_case(t, "the head always follows the parent scale, whatever the flag", "c2", [B(-1, (0, 0, 0), 1, scale=4.0), B(0, (1, 2, 3), 1, scale=1.0, iscale=False)])
    chain_case(t, "a root bone keeps its own scale whatever the flag", "c2", [B(-1, (0, 0, 0), 2, scale=3.0, iscale=False)])
    chain_case(t, "scale zero collapses the bone to its head", "c2", [B(-1, (1, 1, 1), 2, scale=0.0), B(0, (0, 1, 0), 1, scale=2.0)])
    t.add("a parent index not before its child", "c3", [0.0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1], [], True)
    t.add("a scale that is not finite", "c3", [-1.0, 0, 0, 0, 1, 1, 0, 0, 0, INF, 1, 1], [], True)
    return t


# ------------------------------------------------------------------ oracle: bendy bone points (de Casteljau with exact fractions)
def decast(p0, p1, p2, p3, t):
    def lerp(a, b): return [x + (y - x) * t for x, y in zip(a, b)]
    a, b, c = lerp(p0, p1), lerp(p1, p2), lerp(p2, p3)
    d, e = lerp(a, b), lerp(b, c)
    return lerp(d, e)


def bendy(head, tail, ho, hi, eo, ei, n):
    F = lambda v: [Fraction(x) for x in v]
    h, tl, o, i_ = F(head), F(tail), F(ho), F(hi)
    p1 = [h[k] + Fraction(eo) * o[k] for k in range(3)]
    p2 = [tl[k] + Fraction(ei) * i_[k] for k in range(3)]
    out = []
    for i in range(n + 1):
        out += [float(x) for x in decast(h, p1, p2, tl, Fraction(i, n))]
    return out


def bb_in(head, tail, ho, hi, eo, ei, n): return list(head) + list(tail) + list(ho) + list(hi) + [eo, ei, float(n)]


def bb_case(t, label, clause, head, tail, ho, hi, eo, ei, n, tol=TOL):
    t.add(label, clause, bb_in(head, tail, ho, hi, eo, ei, n), bendy(head, tail, ho, hi, eo, ei, n), False, tol)


def bb_refuse(t, label, head, tail, ho, hi, eo, ei, n):
    t.add(label, "c3", bb_in(head, tail, ho, hi, eo, ei, n), [], True)


def build_bb_curve():
    t = T("bb_curve")
    H, Tl = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0)
    Z = (0.0, 0.0, 0.0)
    bb_case(t, "no handles: the points are on the straight bone", "c1", H, Tl, Z, Z, 1.0, 1.0, 4)
    bb_case(t, "an S curve from opposite handles", "c1", H, Tl, (1.0, 0.0, 0.0), (-1.0, 0.0, 0.0), 1.0, 1.0, 4)
    bb_case(t, "a bow from equal handles", "c1", H, Tl, (1.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, 1.0, 8)
    bb_case(t, "a curve out of the plane of the bone, off the origin", "c1", (1.0, -2.0, 3.0), (2.0, 3.0, -1.0), (0.5, 0.0, 2.0), (-1.0, 1.0, 0.0), 1.0, 1.0, 6)
    bb_case(t, "a bone along x with a handle along the bone", "c1", (0.0, 0.0, 0.0), (6.0, 0.0, 0.0), (3.0, 0.0, 0.0), (-3.0, 0.0, 0.0), 1.0, 1.0, 3)
    bb_case(t, "midpoint of one segment: first and last points are the head and tail", "c2", H, Tl, (2.0, 1.0, 0.0), (0.0, 2.0, 1.0), 1.0, 1.0, 1)
    bb_case(t, "two segments, odd handles", "c2", H, Tl, (2.0, 1.0, 0.0), (0.0, 2.0, 1.0), 1.0, 1.0, 2)
    bb_case(t, "head equal to tail: a closed loop through the handles", "c2", (1.0, 1.0, 1.0), (1.0, 1.0, 1.0), (2.0, 0.0, 0.0), (0.0, 2.0, 0.0), 1.0, 1.0, 4)
    bb_refuse(t, "head not finite", (NAN, 0.0, 0.0), Tl, Z, Z, 1.0, 1.0, 4)
    bb_refuse(t, "head y not finite", (0.0, NAN, 0.0), Tl, Z, Z, 1.0, 1.0, 4)
    bb_refuse(t, "head z not finite", (0.0, 0.0, INF), Tl, Z, Z, 1.0, 1.0, 4)
    bb_refuse(t, "tail not finite", H, (0.0, 4.0, NAN), Z, Z, 1.0, 1.0, 4)
    bb_refuse(t, "outgoing handle not finite", H, Tl, (INF, 0.0, 0.0), Z, 1.0, 1.0, 4)
    bb_refuse(t, "incoming handle not finite", H, Tl, Z, (0.0, NAN, 0.0), 1.0, 1.0, 4)
    return t


def build_bb_segments():
    t = T("bb_segments")
    H, Tl, Z = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0), (0.0, 0.0, 0.0)
    for n in (1, 2, 3, 5, 8, 16, 31, 32):
        bb_case(t, "straight bone cut into %d segments: %d points" % (n, n + 1), "c1", H, Tl, Z, Z, 1.0, 1.0, n)
    bb_case(t, "a curved bone with 7 segments", "c1", H, Tl, (1.0, 0.5, 0.0), (-1.0, 0.5, 0.0), 1.0, 1.0, 7)
    bb_case(t, "one segment gives exactly the head and the tail", "c2", (1.0, 2.0, 3.0), (4.0, 5.0, 6.0), (9.0, 9.0, 9.0), (8.0, 8.0, 8.0), 1.0, 1.0, 1)
    bb_case(t, "the segment count 32 is the largest accepted, curved", "c2", H, Tl, (1.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, 1.0, 32)
    bb_refuse(t, "zero segments", H, Tl, Z, Z, 1.0, 1.0, 0)
    bb_refuse(t, "negative segment count", H, Tl, Z, Z, 1.0, 1.0, -3)
    bb_refuse(t, "33 segments", H, Tl, Z, Z, 1.0, 1.0, 33)
    return t


def build_bb_handles():
    t = T("bb_handles")
    H, Tl, Z = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0), (0.0, 0.0, 0.0)
    bb_case(t, "only the outgoing handle", "c1", H, Tl, (2.0, 0.0, 0.0), Z, 1.0, 1.0, 4)
    bb_case(t, "only the incoming handle", "c1", H, Tl, Z, (2.0, 0.0, 0.0), 1.0, 1.0, 4)
    bb_case(t, "both handles, different sizes and directions", "c1", H, Tl, (1.0, 1.0, 0.0), (0.0, 2.0, -3.0), 1.0, 1.0, 4)
    bb_case(t, "the incoming handle is measured from the tail, not the head", "c1", (5.0, 5.0, 5.0), (5.0, 9.0, 5.0), Z, (0.0, 0.0, 3.0), 1.0, 1.0, 4)
    bb_case(t, "the outgoing handle is measured from the head, not the tail", "c1", (5.0, 5.0, 5.0), (5.0, 9.0, 5.0), (0.0, 0.0, 3.0), Z, 1.0, 1.0, 4)
    bb_case(t, "opposite handles swapped mirror the curve", "c2", H, Tl, (-1.0, 0.0, 0.0), (1.0, 0.0, 0.0), 1.0, 1.0, 4)
    bb_case(t, "a handle with a large size", "c2", H, Tl, (100.0, 0.0, 0.0), (-100.0, 0.0, 0.0), 1.0, 1.0, 4, tol=1e-10)
    bb_refuse(t, "outgoing handle not finite", H, Tl, (NAN, 0.0, 0.0), Z, 1.0, 1.0, 4)
    bb_refuse(t, "incoming handle not finite", H, Tl, Z, (NAN, 0.0, 0.0), 1.0, 1.0, 4)
    return t


def build_bb_ease():
    t = T("bb_ease")
    H, Tl = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0)
    ho, hi = (2.0, 0.0, 0.0), (-2.0, 0.0, 0.0)
    bb_case(t, "ease 1 on both: the handles as given", "c1", H, Tl, ho, hi, 1.0, 1.0, 4)
    bb_case(t, "ease 0.5 on both", "c1", H, Tl, ho, hi, 0.5, 0.5, 4)
    bb_case(t, "ease 2 on both", "c1", H, Tl, ho, hi, 2.0, 2.0, 4)
    bb_case(t, "different eases: outgoing only scaled", "c1", H, Tl, ho, hi, 3.0, 1.0, 4)
    bb_case(t, "different eases: incoming only scaled", "c1", H, Tl, ho, hi, 1.0, 3.0, 4)
    bb_case(t, "ease 0 on both: a straight bone", "c2", H, Tl, ho, hi, 0.0, 0.0, 4)
    bb_case(t, "ease 0 on one end only", "c2", H, Tl, ho, hi, 0.0, 1.0, 4)
    bb_case(t, "a very small ease", "c2", H, Tl, ho, hi, 1e-9, 1e-9, 4)
    bb_refuse(t, "negative outgoing ease", H, Tl, ho, hi, -0.1, 1.0, 4)
    bb_refuse(t, "negative incoming ease", H, Tl, ho, hi, 1.0, -1e-9, 4)
    bb_refuse(t, "ease not a number", H, Tl, ho, hi, NAN, 1.0, 4)
    bb_refuse(t, "ease infinite", H, Tl, ho, hi, 1.0, INF, 4)
    return t


# ------------------------------------------------------------------ oracle: envelopes (exact fractions, decimal square root)
def envelope(head, tail, rh, rt, fo, p):
    h, tl, pt = [[Fraction(x) for x in v] for v in (head, tail, p)]
    ax = [tl[k] - h[k] for k in range(3)]
    len2 = sum(a * a for a in ax)
    tt = Fraction(0)
    if len2 > 0:
        tt = max(Fraction(0), min(Fraction(1), sum((pt[k] - h[k]) * ax[k] for k in range(3)) / len2))
    rad = Fraction(rh) + (Fraction(rt) - Fraction(rh)) * tt
    d2 = sum((pt[k] - (h[k] + ax[k] * tt)) ** 2 for k in range(3))
    dist = D(d2.numerator) / D(d2.denominator)
    dist = dist.sqrt()
    radd = D(rad.numerator) / D(rad.denominator)
    fod = D(fo)
    if dist <= radd:
        return 1.0
    if dist >= radd + fod:
        return 0.0
    s = (dist - radd) / fod
    return float(1 - s * s * (3 - 2 * s))


def env_in(head, tail, rh, rt, fo, p): return list(head) + list(tail) + [rh, rt, fo] + list(p)


def env_case(t, label, clause, head, tail, rh, rt, fo, p, tol=TOL):
    t.add(label, clause, env_in(head, tail, rh, rt, fo, p), [envelope(head, tail, rh, rt, fo, p)], False, tol)


def env_refuse(t, label, head, tail, rh, rt, fo, p):
    t.add(label, "c3", env_in(head, tail, rh, rt, fo, p), [], True)


def build_envelope():
    t = T("envelope")
    H, Tl = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0)
    env_case(t, "a point on the bone is fully inside", "c1", H, Tl, 1.0, 0.5, 2.0, (0.0, 2.0, 0.0))
    env_case(t, "a point inside the head radius", "c1", H, Tl, 1.0, 0.5, 2.0, (0.5, 0.0, 0.0))
    env_case(t, "halfway through the falloff (s = 0.5): weight 0.5", "c1", H, Tl, 1.0, 1.0, 2.0, (2.0, 2.0, 0.0))
    env_case(t, "a quarter into the falloff", "c1", H, Tl, 1.0, 1.0, 2.0, (1.5, 2.0, 0.0))
    env_case(t, "three quarters into the falloff", "c1", H, Tl, 1.0, 1.0, 2.0, (2.5, 2.0, 0.0))
    env_case(t, "far outside the falloff", "c1", H, Tl, 1.0, 1.0, 2.0, (5.0, 2.0, 0.0))
    env_case(t, "the radius grows from head to tail: a point beside the tail end", "c1", H, Tl, 0.5, 2.0, 1.0, (2.5, 4.0, 0.0))
    env_case(t, "the radius at the middle is the average", "c1", H, Tl, 0.5, 2.0, 1.0, (1.5, 2.0, 0.0))
    env_case(t, "an oblique point beside the bone", "c1", (1.0, 1.0, 1.0), (3.0, 2.0, 0.0), 0.4, 0.8, 1.5, (2.0, 2.0, 1.2))
    env_case(t, "exactly on the radius: weight 1", "c2", H, Tl, 1.0, 1.0, 2.0, (1.0, 2.0, 0.0))
    env_case(t, "exactly at the end of the falloff: weight 0", "c2", H, Tl, 1.0, 1.0, 2.0, (3.0, 2.0, 0.0))
    env_case(t, "radius boundary: 0.1 percent beyond the radius is partway into the falloff, weight just below 1", "c2", H, Tl, 1.0, 1.0, 2.0, (1.001, 2.0, 0.0), tol=1e-12)
    env_case(t, "radius boundary: 0.05 percent beyond the radius, weight just below 1", "c2", H, Tl, 1.0, 1.0, 2.0, (1.0005, 2.0, 0.0), tol=1e-12)
    env_case(t, "radius boundary: 0.05 percent inside the radius, weight 1", "c2", H, Tl, 1.0, 1.0, 2.0, (0.9995, 2.0, 0.0))
    env_case(t, "falloff end: 0.05 percent of the falloff beyond the end is exactly 0", "c2", H, Tl, 1.0, 1.0, 2.0, (3.001, 2.0, 0.0))
    env_case(t, "falloff end: 0.025 percent of the falloff inside the end is a tiny positive weight", "c2", H, Tl, 1.0, 1.0, 2.0, (2.9995, 2.0, 0.0), tol=1e-12)
    env_case(t, "just inside the end of the falloff", "c2", H, Tl, 1.0, 1.0, 2.0, (2.999, 2.0, 0.0), tol=1e-12)
    env_case(t, "beyond the head: the nearest point is the head", "c2", H, Tl, 1.0, 0.5, 2.0, (0.0, -1.5, 0.0))
    env_case(t, "beyond the tail: the nearest point is the tail", "c2", H, Tl, 1.0, 0.5, 2.0, (0.0, 5.0, 0.0))
    env_case(t, "falloff 0: inside is 1", "c2", H, Tl, 1.0, 1.0, 0.0, (0.5, 2.0, 0.0))
    env_case(t, "falloff 0: outside is 0", "c2", H, Tl, 1.0, 1.0, 0.0, (1.5, 2.0, 0.0))
    env_case(t, "radius 0 and falloff 0: only the bone itself is inside", "c2", H, Tl, 0.0, 0.0, 0.0, (0.0, 2.0, 0.0))
    env_case(t, "a bone of zero length is a sphere of the head radius", "c2", (1.0, 1.0, 1.0), (1.0, 1.0, 1.0), 1.0, 5.0, 1.0, (1.0, 2.5, 1.0))
    env_case(t, "a short bone (length 0.5): the nearest point along it", "c1", H, (0.0, 0.5, 0.0), 0.2, 0.4, 0.5, (0.3, 0.25, 0.0))
    env_refuse(t, "head radius infinite", H, Tl, INF, 1.0, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "tail radius infinite", H, Tl, 1.0, INF, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "tail radius not a number", H, Tl, 1.0, NAN, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "falloff not a number", H, Tl, 1.0, 1.0, NAN, (0.0, 0.0, 0.0))
    env_refuse(t, "negative head radius", H, Tl, -1.0, 1.0, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "negative tail radius", H, Tl, 1.0, -1e-9, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "negative falloff", H, Tl, 1.0, 1.0, -0.5, (0.0, 0.0, 0.0))
    env_refuse(t, "radius not a number", H, Tl, NAN, 1.0, 1.0, (0.0, 0.0, 0.0))
    env_refuse(t, "falloff infinite", H, Tl, 1.0, 1.0, INF, (0.0, 0.0, 0.0))
    env_refuse(t, "point not finite", H, Tl, 1.0, 1.0, 1.0, (0.0, NAN, 0.0))
    env_refuse(t, "tail not finite", H, (0.0, INF, 0.0), 1.0, 1.0, 1.0, (0.0, 0.0, 0.0))
    return t


def env_scale_table(name, kind):
    t = T(name)
    H, Tl = (0.0, 0.0, 0.0), (0.0, 4.0, 0.0)

    def case(label, clause, rh, rt, fo, f):
        want = [rh * f, rt * f, fo] if kind == 0 else [rh, rt, fo * f]
        t.add(label, clause, list(H) + list(Tl) + [rh, rt, fo, f], want + list(H) + list(Tl))

    def refuse(label, f):
        t.add(label, "c3", list(H) + list(Tl) + [1.0, 2.0, 3.0, f], [], True)

    case("factor 2", "c1", 1.0, 0.5, 2.0, 2.0)
    case("factor 0.5", "c1", 1.0, 0.5, 2.0, 0.5)
    case("factor 1.25 on unequal values", "c1", 0.8, 1.6, 0.3, 1.25)
    case("factor 1 changes nothing", "c2", 1.0, 0.5, 2.0, 1.0)
    case("factor 0 collapses the scaled part to 0", "c2", 1.0, 0.5, 2.0, 0.0)
    case("a very small factor", "c2", 1.0, 0.5, 2.0, 1e-9)
    case("a part that is already 0 stays 0", "c2", 0.0, 0.0, 0.0, 7.0)
    refuse("negative factor", -0.5)
    refuse("factor not a number", NAN)
    refuse("factor infinite", INF)
    return t


# ------------------------------------------------------------------ oracle: skinning with the deform flag
def skin(point, bones):
    """bones: list of (matrix12, deform, weight)"""
    p = [Fraction(x) for x in point]
    tot = Fraction(0)
    acc = [Fraction(0)] * 3
    for m, dfm, w in bones:
        if not dfm:
            continue
        m = [Fraction(x) for x in m]
        w = Fraction(w)
        mv_ = [m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7], m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]]
        acc = [acc[k] + mv_[k] * w for k in range(3)]
        tot += w
    if tot <= 0:
        return [float(x) for x in point]
    return [float(a / tot) for a in acc]


def skin_in(point, bones, extra=False):
    out = list(point) + [float(len(bones))]
    for m, dfm, w in bones:
        out += list(m) + [1.0 if dfm else 0.0, w]
    return out + ([0.0] if extra else [])


IDENT = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0]
SHIFT = [1, 0, 0, 1, 0, 1, 0, 2, 0, 0, 1, -3]
ROTZ = [0, -1, 0, 5, 1, 0, 0, 0, 0, 0, 1, 0]
SCALE2 = [2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0]


def build_skin():
    t = T("skin")
    P = (1.0, 2.0, 3.0)

    def case(label, clause, bones, point=P):
        t.add(label, clause, skin_in(point, bones), skin(point, bones))

    case("one deforming bone with weight 1", "c1", [(SHIFT, True, 1.0)])
    case("two deforming bones, weights 0.25 and 0.75", "c1", [(SHIFT, True, 0.25), (ROTZ, True, 0.75)])
    case("weights that do not add up to 1 are scaled", "c1", [(SHIFT, True, 0.2), (SCALE2, True, 0.2)])
    case("three bones with unequal weights", "c1", [(SHIFT, True, 1.0), (ROTZ, True, 2.0), (SCALE2, True, 3.0)])
    DENSE = [1.5, -2, 0.5, 4, 3, 0.25, -1, -2.5, 2, 1, -0.75, 6]
    case("a bone with a full matrix and a point with three different parts", "c1", [(DENSE, True, 0.5), (SHIFT, True, 0.5)], (0.7, -1.3, 2.9))
    case("a bone without the deform flag is dropped, the others scaled", "c2", [(SHIFT, False, 0.5), (ROTZ, True, 0.25), (SCALE2, True, 0.25)])
    case("a dropped bone with the largest weight", "c2", [(SHIFT, False, 10.0), (ROTZ, True, 0.1)])
    case("no bone deforms: the point stays", "c2", [(SHIFT, False, 1.0), (ROTZ, False, 1.0)])
    case("all deforming weights 0: the point stays", "c2", [(SHIFT, True, 0.0), (ROTZ, True, 0.0)])
    case("a deforming bone of weight 0 beside a deforming bone: only the second counts", "c2", [(SHIFT, True, 0.0), (ROTZ, True, 0.5)])
    case("no bones: the point stays", "c2", [])
    case("a very small total weight is still scaled up to 1", "c2", [(SHIFT, True, 1e-12), (ROTZ, True, 1e-12)])
    t.add("a negative weight", "c3", skin_in(P, [(SHIFT, True, -0.1), (ROTZ, True, 1.0)]), [], True)
    t.add("a negative weight on a bone that does not deform", "c3", skin_in(P, [(SHIFT, False, -0.1), (ROTZ, True, 1.0)]), [], True)
    t.add("a weight that is not a number", "c3", skin_in(P, [(SHIFT, True, NAN)]), [], True)
    t.add("one weight too few for the bones", "c3", skin_in(P, [(SHIFT, True, 1.0), (ROTZ, True, 1.0)], True), [], True)
    t.add("a matrix with an infinite entry on a deforming bone", "c3", skin_in(P, [([INF] + IDENT[1:], True, 1.0)]), [], True)
    t.add("a point that is not finite", "c3", skin_in((NAN, 0.0, 0.0), [(SHIFT, True, 1.0)]), [], True)
    t.add("a point y that is not finite", "c3", skin_in((0.0, INF, 0.0), [(SHIFT, True, 1.0)]), [], True)
    t.add("a point z that is not finite", "c3", skin_in((0.0, 0.0, NAN), [(SHIFT, True, 1.0)]), [], True)
    return t


# ------------------------------------------------------------------ oracle: bone selection masking
def f32(x):
    return struct.unpack("f", struct.pack("f", x))[0] if abs(x) < 3.4e38 else INF


def mask_in(groups, verts, sel, table):
    out = [float(groups), float(verts), float(len(sel))] + [float(s) for s in sel]
    for row in table:
        out += [float(x) for x in row]
    return out


def mask_want(sel, table):
    return [float(v) for v, row in enumerate(table) if any(row[g] >= 0 and f32(row[g]) > 0 for g in sel)]


def build_mask():
    t = T("mask")
    tab = [[1.0, -1, -1], [0.0, 0.5, -1], [-1, -1, -1], [-1, 0.0, 0.25], [0.3, 0.3, 0.3]]

    def case(label, clause, sel, table=tab, groups=3):
        t.add(label, clause, mask_in(groups, len(table), sel, table), mask_want(sel, table))

    case("one selected group: its members with a weight above 0", "c1", [0])
    case("another single group", "c1", [1])
    case("two selected groups: the union, ascending", "c1", [2, 0])
    case("all groups selected", "c1", [0, 1, 2])
    case("a member with weight 0 is not masked in", "c2", [1], [[0.0, 0.0], [0.5, 0.0], [-1, 0.0], [0.0, 1.0]], 2)
    case("a weight too small for 32 bits counts as 0", "c2", [0], [[1e-50, -1], [1e-40, -1], [1.0, -1]], 2)
    case("no group selected: no vertex", "c2", [])
    case("an empty mesh", "c2", [0], [], 1)
    case("a vertex in no group is never masked in", "c2", [0, 1, 2], [[-1, -1, -1], [-1, -1, -1]])
    case("the selected group order does not change the result", "c2", [0, 1], tab)
    t.add("a group index past the last", "c3", mask_in(3, len(tab), [3], tab), [], True)
    t.add("a negative group index", "c3", mask_in(3, len(tab), [-1], tab), [], True)
    t.add("a bad index beside a good one", "c3", mask_in(3, len(tab), [0, 7], tab), [], True)
    return t


def build_weight():
    t = T("weight")

    def case(label, clause, prev, new):
        t.add(label, clause, [prev, new], [f32(new), 1.0, 0.0, 0.0, 0.0])

    case("a weight of 0.25 is stored", "c1", -1.0, 0.25)
    case("a weight of 0.1 is stored as a 32-bit float", "c1", -1.0, 0.1)
    case("a new weight replaces the previous one", "c1", 0.75, 0.125)
    case("the weight 0 is accepted and the vertex stays a member", "c2", -1.0, 0.0)
    case("the weight 1 is accepted", "c2", -1.0, 1.0)
    case("the weight just under 1 is accepted", "c2", -1.0, 0.9999999)
    case("a tiny positive weight is accepted", "c2", -1.0, 1e-30)
    case("another vertex stays outside the group", "c2", 0.5, 0.5)
    for lbl, v in (("just above 1", 1.0000001), ("far above 1", 7.0), ("just below 0", -1e-7), ("far below 0", -3.0), ("not a number", NAN), ("infinite", INF)):
        t.add("a weight %s is refused" % lbl, "c3", [-1.0, v], [], True)
    t.add("a refused weight after an earlier stored weight", "c3", [0.5, 1.5], [], True)
    return t


# ------------------------------------------------------------------ oracle: push away from the rest pose (extrapolation along the great circle)
def push_rest(loc, axis, ang, scale, f):
    n = math.sqrt(sum(a * a for a in axis))
    ax = [a / n for a in axis]
    half = ang / 2
    q = [math.cos(half)] + [math.sin(half) * a for a in ax]
    k = 1.0 + f
    nl = [x * k for x in loc]
    ns = [1.0 + (x - 1.0) * k for x in scale]
    th = half * k  # half angle of the pushed rotation
    nq = [math.cos(th)] + [math.sin(th) * a for a in ax]
    return q, nl + nq + ns


def build_push_rest():
    t = T("push_rest")

    def case(label, clause, loc, axis, ang, scale, f, tol=TOL):
        q, want = push_rest(loc, axis, ang, scale, f)
        t.add(label, clause, list(loc) + q + list(scale) + [f], want, False, tol)

    case("factor 0.5 pushes location, rotation and scale to 1.5 times", "c1", (1.0, -2.0, 0.5), (1, 1, 0), math.radians(60), (2.0, 0.5, 1.0), 0.5)
    case("factor 1 doubles the distance from the rest pose", "c1", (1.0, 2.0, 3.0), (0, 0, 1), math.radians(30), (1.5, 1.5, 1.5), 1.0)
    case("a rotation about an oblique axis", "c1", (0.0, 0.0, 0.0), (1, 2, -2), math.radians(75), (1.0, 1.0, 1.0), 0.25)
    case("negative location and scale below 1", "c1", (-3.0, 0.5, -0.25), (0, 1, 0), math.radians(-40), (0.5, 0.25, 2.0), 0.75)
    case("factor 0 leaves the pose unchanged", "c2", (1.0, 2.0, 3.0), (0, 1, 0), math.radians(50), (2.0, 3.0, 4.0), 0.0)
    case("the rest pose pushed from the rest pose stays the rest pose", "c2", (0.0, 0.0, 0.0), (0, 1, 0), 0.0, (1.0, 1.0, 1.0), 0.6)
    case("a push past a half turn continues along the same circle", "c2", (0.0, 0.0, 0.0), (0, 0, 1), math.radians(120), (1.0, 1.0, 1.0), 1.0)
    case("a push with the maximum factor and a long rotation", "c2", (2.0, 0.0, 0.0), (1, 0, 0), math.radians(170), (3.0, 3.0, 3.0), 1.0)
    for lbl, f in (("below 0", -0.1), ("above 1", 1.0000001), ("not a number", NAN), ("infinite", INF)):
        t.add("a factor %s is refused" % lbl, "c3", [0, 0, 0, 1, 0, 0, 0, 1, 1, 1, f], [], True)
    t.add("a zero rotation quaternion is refused", "c3", [0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0.5], [], True)
    t.add("a location that is not finite is refused", "c3", [NAN, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0.5], [], True)
    return t



# ------------------------------------------------------------------ oracle: roll of a bone pointing (nearly) straight down, non-finite coordinates
def calc_roll(head, tail, target):
    d = [D(tail[i]) - D(head[i]) for i in range(3)]
    ln = dnorm(d)
    y = [x / ln for x in d]
    n2 = y[0] * y[0] + y[2] * y[2]
    if y[1] < 0 and n2 < D("1e-12"):
        R = [[-1, 0, 0], [0, -1, 0], [0, 0, 1]]
    elif n2 == 0:
        R = IDM
    else:
        s = n2.sqrt()
        R = rod((float(y[2] / s), 0.0, float(-y[0] / s)), math.atan2(float(s), float(y[1])))
    x1, y1, z1 = [R[i][0] for i in range(3)], [R[i][1] for i in range(3)], [R[i][2] for i in range(3)]
    tg = [D(v) for v in target]
    al = sum(tg[i] * D(y1[i]) for i in range(3))
    tp = [tg[i] - al * D(y1[i]) for i in range(3)]
    return [math.atan2(float(sum(tp[i] * D(x1[i]) for i in range(3))), float(sum(tp[i] * D(z1[i]) for i in range(3))))]


def build_calcroll_extra():
    t = T("calcroll_extra")

    def case(label, clause, head, tail, target, tol=TOL):
        t.add(label, clause, list(head) + list(tail) + list(target), calc_roll(head, tail, target), False, tol)

    O = (0.0, 0.0, 0.0)
    case("straight down, target along x", "c4", O, (0.0, -2.0, 0.0), (1.0, 0.0, 0.0))
    case("straight down, target along z", "c4", O, (0.0, -2.0, 0.0), (0.0, 0.0, 1.0))
    case("straight down, target between x and z", "c4", O, (0.0, -2.0, 0.0), (1.0, 0.0, 1.0))
    case("straight down, target with a part along the bone", "c4", O, (0.0, -2.0, 0.0), (0.0, 3.0, -2.0))
    case("straight down from an offset head", "c4", (1.0, 2.0, 3.0), (1.0, -1.0, 3.0), (0.5, 7.0, -1.5))
    case("nearly straight down above the threshold (squared x and z parts 1e-10)", "c4", O, (1e-5, -1.0, 0.0), (0.0, 0.0, 1.0), 1e-9)
    case("nearly straight down above the threshold, oblique target", "c4", O, (1e-5, -1.0, 0.0), (1.0, 0.0, 0.5), 1e-9)
    case("nearly straight down just above the threshold (4e-12)", "c4", O, (2e-6, -1.0, 0.0), (0.0, 0.0, 1.0), 1e-9)
    case("nearly straight down just below the threshold (2.5e-13)", "c4", O, (5e-7, -1.0, 0.0), (0.0, 0.0, 1.0), 1e-9)
    case("along the positive y axis", "c4", O, (0.0, 3.0, 0.0), (1.0, 0.0, 1.0))
    for nm, h, tl, tg in (("head x", (INF, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)), ("head y", (0.0, -INF, 0.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)),
                          ("head z", (0.0, 0.0, INF), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)), ("tail x", O, (-INF, 1.0, 0.0), (1.0, 0.0, 0.0)),
                          ("tail y", O, (0.0, INF, 0.0), (1.0, 0.0, 0.0)), ("tail z", O, (0.0, 1.0, INF), (1.0, 0.0, 0.0)),
                          ("target x", O, (0.0, 1.0, 0.0), (NAN, 0.0, 1.0)), ("target z", O, (0.0, 1.0, 0.0), (1.0, 0.0, INF))):
        t.add("%s not finite" % nm, "c4", list(h) + list(tl) + list(tg), [], True)
    for nm, h, tl, tg in (("head y", (0.0, NAN, 0.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)), ("tail z", O, (0.0, 1.0, NAN), (1.0, 0.0, 0.0))):
        t.add("%s not a number" % nm, "c4", list(h) + list(tl) + list(tg), [], True)
    t.add("a bone shorter than 1e-9", "c4", [0, 0, 0, 5e-10, 0, 0, 0, 0, 1], [], True)
    t.add("a target along the bone", "c4", [0, 0, 0, 0, 2, 0, 0, 3, 0], [], True)
    return t


def relax_rest(loc, axis, ang, scale, f):
    n = math.sqrt(sum(a * a for a in axis))
    ax = [a / n for a in axis]
    half = ang / 2
    q = [math.cos(half)] + [math.sin(half) * a for a in ax]
    if ang == PI:
        q = [0.0] + ax  # an exact half turn: w is exactly 0
    k = 1.0 - f
    th = half * k
    nq = [math.cos(th)] + [math.sin(th) * a for a in ax]
    return q, [x * k for x in loc] + nq + [1.0 + (x - 1.0) * k for x in scale]


def build_relax_extra():
    t = T("relax_extra")

    def case(label, clause, loc, axis, ang, scale, f, tol=TOL):
        q, want = relax_rest(loc, axis, ang, scale, f)
        t.add(label, clause, list(loc) + q + list(scale) + [f], want, False, tol)

    case("a half turn relaxed halfway: the arc from the half turn to the rest pose", "c4", (2.0, 0.0, 0.0), (0, 0, 1), PI, (3.0, 1.0, 1.0), 0.5, 1e-9)
    case("a half turn about x relaxed by a quarter", "c4", (0.0, 1.0, -2.0), (1, 0, 0), PI, (1.0, 2.0, 0.5), 0.25, 1e-9)
    case("a quarter turn relaxed by 0.3", "c4", (1.0, 1.0, 1.0), (0, 1, 0), PI / 2, (2.0, 2.0, 2.0), 0.3)
    return t


TABLES = [build_ik_reach(), build_ik_pole(), build_chain_idx(), build_inherit_rot(), build_inherit_scale(), build_bb_curve(), build_bb_segments(),
          build_bb_handles(), build_bb_ease(), build_envelope(), env_scale_table("env_radii", 0), env_scale_table("env_falloff", 1), build_skin(), build_mask(),
          build_weight(), build_push_rest(), build_calcroll_extra(), build_relax_extra()]
BY = {t.name: t for t in TABLES}


# ------------------------------------------------------------------ rows
def clauses(texts):
    return [{"id": "c%d" % (i + 1), "text": s} for i, s in enumerate(texts)]


T_ABS = {"class": "ABS", "threshold": "absolute difference at most 1e-12 on every returned number unless a case states a looser bound (at most 1e-9, only where the input is within 1e-9 of a rule boundary or the result is the difference of large numbers); integers and flags exact"}
SPLIT_TAIL = {}


def mk(rid, test, tables, statement, op, rest, c_main, c_edge, c_ref, fn, refusals=True):
    cl = [c_main, c_edge] + ([c_ref] if refusals else [])
    return {"id": rid, "test": test, "tables": tables, "fn": fn, "statement": statement, "op": op, "rest": rest, "clauses": clauses(cl)}


ROWS = []
R = lambda *a, **k: ROWS.append(mk(*a, **k))

R("D8-BLENDER-CENSUS-2009", "extra::FamRigCensusFifteenIkSolver", ["ik_reach"],
  "In the kernel's own rig model (rigsolvefifteen): the two-bone inverse kinematics solver SolveTwoBoneIk: from a root, two bones of given positive lengths reach toward a target; the end lands on the target when its distance from the root lies from the difference to the sum of the lengths (inclusive), otherwise it stops on the root-target line at the nearest of those two distances (the report says whether the target was reached); the middle joint is at the exact distance of each bone length from the root and from the end, in the plane given by the pole, and fully extended or folded chains put it on the line; a target closer than 1e-9 to the root, a length that is not positive, or a value that is not finite is refused.",
  "SolveTwoBoneIk", "the iterative solver for chains of more than two bones, joint limits, stretch, the reference application's own bend direction and pole conventions", 
  "the end and middle joint equal the closed form (law of cosines) on every main case: lengths, positions, reach flag",
  "the boundaries of the reach interval on both sides (exactly extended, exactly folded with either bone longer, just inside, just beyond, a target 2e-9 away) are right and out-of-reach targets are clamped on the target line",
  "every invalid argument of the table is refused with an invalid-argument error and nothing else is returned", "CheckIk")
R("D8-BLENDER-CENSUS-2011", "extra::FamRigCensusFifteenIkPole", ["ik_pole"],
  "In the kernel's own rig model (rigsolvefifteen): the bend plane of the two-bone solver SolveTwoBoneIk: the middle joint is on the side of the root-target line toward the part of the pole vector (pole minus root) that is perpendicular to the line, independent of how far the pole is and of how far along the line it lies, then turned about the root-target line by the pole angle in radians (by the right-hand rule about the direction from the root to the target), so a half turn flips the bend and a full turn changes nothing; a pole within 1e-9 of the line (or at the root) or a value that is not finite is refused.",
  "SolveTwoBoneIk", "the pole target as a bone in a scene, the conventions of the reference application for the angle zero direction, and chains with more than two bones",
  "the middle joint is on the pole side, with the exact bend plane, on every main case",
  "pole angles of a quarter, a half, a full and minus a quarter turn, 40 and -70 degrees, and a fully extended chain (where the angle cannot matter) are right",
  "a pole on the line, behind the root, at the root, 5e-10 off the line or not finite is refused with an invalid-argument error", "CheckIk")
R("D8-BLENDER-CENSUS-2010", "extra::FamRigCensusFifteenIkChainLength", ["chain_idx"],
  "In the kernel's own rig model (rigsolvefifteen): the bones of an inverse kinematics chain IkChain: from the tip bone, the chain takes the given number of bones counted along the parent links, the tip included, listed from the root side to the tip; a length of 0 means all the way to the root bone, and a length larger than the depth stops at the root bone; a tip outside the bone list, a negative length, or a list in which a parent does not come before its child is refused.",
  "IkChain", "the effect of the chain on the pose, solving, and chains that cross several roots or non-connected bones", 
  "the chain lists the right bones, in order from the root side, for chains of 1, 2 and 3 bones, from a middle tip and along a branch of a tree",
  "length 0, a length equal to, one above and far above the depth, and a tip that is the root bone give the whole available chain",
  "a tip below 0 or past the end, an empty list, a negative length and parent indices that are not before their child or below -1 are refused", "CheckChainIndices")
R("D8-BLENDER-CENSUS-2012", "extra::FamRigCensusFifteenInheritRotation", ["inherit_rot"],
  "In the kernel's own rig model (rigsolvefifteen): the inherit-rotation flag of EvaluateChain: a child bone's world turn is its parent's world turn followed by its own turn when the flag is set and only its own turn when it is not; the head of the child is placed by the parent's full turn and scale either way, a root bone has nothing to inherit, and the flag of a middle bone decides what the next bone inherits; rotation quaternions are normalised first, and a parent index not before the bone, a rotation of zero length or a value that is not finite is refused. Checked through the tail point and the world x axis of each bone.",
  "EvaluateChain", "inheritance of location, the average and aligned scale inheritance modes, shear, and the reference application's evaluation order with constraints",
  "with the flag set, heads, tails and x axes equal the matrix-product closed form, also through a chain of three bones",
  "with the flag off the child's turn is its own alone while its head still follows the parent, the root flag is ignored, and non-unit quaternions are normalised",
  "a parent index not before its child, a zero quaternion and a length that is not a number are refused", "CheckChain")
R("D8-BLENDER-CENSUS-2013", "extra::FamRigCensusFifteenInheritScale", ["inherit_scale"],
  "In the kernel's own rig model (rigsolvefifteen): the inherit-scale flag of EvaluateChain with a single uniform scale per bone: a child's world scale is its parent's world scale times its own when the flag is set and its own alone when not; the child's head is placed by the parent's full world scale either way, and the tail lies at the world scale times the bone length along the bone's turned y axis; a root keeps its own scale, a scale of 0 collapses the bone to its head, and a parent index not before the bone or a value that is not finite is refused.",
  "EvaluateChain", "non-uniform scale, shear, the average and aligned inheritance modes and the reference application's scale conventions",
  "with the flag set, scales, heads and tails equal the closed form, also through three bones",
  "with the flag off the child keeps its own scale while its head still follows the parent scale; a root flag is ignored and scale 0 collapses the bone",
  "a parent index not before its child and a scale that is not finite are refused", "CheckChain")
R("D8-BLENDER-CENSUS-2005", "extra::FamRigCensusFifteenBendyCurve", ["bb_curve"],
  "In the kernel's own rig model (rigsolvefifteen): the curve of a bendy bone BendyBonePoints: the points are the cubic Bezier curve with the head and the tail as ends and the two inner control points head + out-ease times outgoing handle and tail + in-ease times incoming handle, sampled at equal steps of the curve parameter; with zero handles the points lie on the straight bone at equal spacing; a head equal to the tail gives a closed loop; a value that is not finite is refused.",
  "BendyBonePoints", "the mapping of the roll, handle types and the reference application's own handle length and inheritance conventions, and the shape of the bone's mesh",
  "the sampled points equal de Casteljau's closed form on every main case: straight, S curve, bow and a curve out of plane",
  "the one- and two-segment curves and a closed loop (head equal to tail) are right; the first and last points are exactly the head and the tail",
  "a head, tail or handle that is not finite is refused", "CheckBendy")
R("D8-BLENDER-CENSUS-2006", "extra::FamRigCensusFifteenBendySegments", ["bb_segments"],
  "In the kernel's own rig model (rigsolvefifteen): the segment count of a bendy bone BendyBonePoints: a bone cut into n segments, from 1 to 32 inclusive, gives n + 1 points at curve parameters i / n (a straight bone gives equal spacing, one segment gives exactly the head and the tail); a count below 1 or above 32 is refused.",
  "BendyBonePoints", "how the segments are used to deform meshes, per-segment rolls and scales, and the reference application's maximum segment count",
  "the number and the positions of the points are right for 1, 2, 3, 5, 8, 16, 31 and 32 segments on a straight bone and for a curved bone",
  "one segment and the largest accepted count 32 (curved) are right, with first and last points equal to the head and tail",
  "0, a negative count and 33 segments are refused", "CheckBendy")
R("D8-BLENDER-CENSUS-2007", "extra::FamRigCensusFifteenBendyHandles", ["bb_handles"],
  "In the kernel's own rig model (rigsolvefifteen): the handles of a bendy bone BendyBonePoints: the outgoing handle is a vector added to the head and the incoming handle a vector added to the tail to give the inner control points of the curve (so an outgoing handle pulls the curve away from the head and an incoming handle pulls it away from the tail, each measured from its own end); swapping opposite handles mirrors the curve; a handle that is not finite is refused.",
  "BendyBonePoints", "automatic handle choice from the neighbouring bones, handle types and the reference application's handle reference frames",
  "an outgoing handle alone, an incoming handle alone and both handles give the closed-form points; each handle is measured from its own end",
  "mirrored handles and a handle of size 100 are right",
  "an outgoing or incoming handle that is not finite is refused", "CheckBendy")
R("D8-BLENDER-CENSUS-2008", "extra::FamRigCensusFifteenBendyEase", ["bb_ease"],
  "In the kernel's own rig model (rigsolvefifteen): the ease of a bendy bone BendyBonePoints: the outgoing ease multiplies the outgoing handle and the incoming ease the incoming handle before the control points are formed (0 gives a straight start or end without a handle effect, 1 the handle as given, larger values a stronger pull); a negative or non-finite ease is refused.",
  "BendyBonePoints", "easing by curve-in and curve-out channels of the reference application, scale easing and roll easing, and animation of the values",
  "eases of 1, 0.5, 2 on both ends and different eases for each end give the closed-form points",
  "ease 0 on both or one end gives the straight or half straightened curve, and a very small ease (1e-9) is nearly straight but not zero",
  "a negative ease (also -1e-9), a not-a-number and an infinite ease are refused", "CheckBendy")
R("D8-BLENDER-CENSUS-2004", "extra::FamRigCensusFifteenEnvelopeWeight", ["envelope"],
  "In the kernel's own rig model (rigsolvefifteen): the envelope weight of a bone EnvelopeWeight: the nearest point on the bone segment to a point decides the radius (linear from head radius to tail radius); the weight is 1 up to and including that radius, 0 from radius plus falloff on, and between them 1 - s * s * (3 - 2 s) with s the part of the falloff passed; a falloff of 0 gives a hard edge, a bone of zero length is a sphere of the head radius, and a negative or non-finite radius or falloff, or a non-finite point or bone end, is refused.",
  "EnvelopeWeight", "creating weights from envelopes when parenting, blending with other bones, and the reference application's own falloff curve",
  "the weight equals the closed form (exact fractions and decimals) inside, in the falloff at a quarter, half and three quarters, and outside, with the radius varying along the bone and an oblique bone",
  "exactly on the radius, exactly at the end of the falloff, 0.001 inside it, beyond head and tail, falloff 0, radius 0 and a zero-length bone are right",
  "negative radii or falloff, not-a-number and infinite values for radius, falloff, point or bone end are refused", "CheckEnvelope")
R("D8-BLENDER-CENSUS-0555", "extra::FamRigCensusFifteenEnvelopeRadiusScale", ["env_radii"],
  "In the kernel's own rig model (rigsolvefifteen): scaling the envelope size of a bone ScaleEnvelopeRadii: the head radius and the tail radius are multiplied by the factor while the falloff and both ends of the bone stay; a factor of 0 gives radius 0; a negative or non-finite factor is refused.",
  "ScaleEnvelopeRadii", "the interactive size tool, the pointer drag, snapping and the undo behaviour of the reference application",
  "radii are multiplied by the factor on every main case and the falloff and bone ends are unchanged",
  "factors 1, 0, 1e-9 and an envelope that is already 0 are right",
  "a negative, not-a-number or infinite factor is refused", "CheckEnvelopeScale0")
R("D8-BLENDER-CENSUS-0556", "extra::FamRigCensusFifteenEnvelopeFalloffScale", ["env_falloff"],
  "In the kernel's own rig model (rigsolvefifteen): scaling the envelope falloff distance of a bone ScaleEnvelopeFalloff: the falloff is multiplied by the factor while the head and tail radius and both ends of the bone stay; a factor of 0 gives a hard edge; a negative or non-finite factor is refused.",
  "ScaleEnvelopeFalloff", "the interactive tool, the pointer drag, and the undo behaviour of the reference application",
  "the falloff is multiplied by the factor on every main case and the radii and bone ends are unchanged",
  "factors 1, 0, 1e-9 and an envelope that is already 0 are right",
  "a negative, not-a-number or infinite factor is refused", "CheckEnvelopeScale1")
R("D8-BLENDER-CENSUS-2016", "extra::FamRigCensusFifteenDeformBone", ["skin"],
  "In the kernel's own rig model (rigsolvefifteen): the deform flag in SkinPoint: a point is moved by each bone's 3x4 matrix (rotation part, then translation column) and the results are blended with the bone weights, counting only the bones whose deform flag is set and dividing by the sum of their weights; when no bone deforms or the deforming weights add up to 0 the point stays; a negative or non-finite weight (also on a bone that does not deform), a weight list of another size than the bone list, a non-finite point or a non-finite matrix of a deforming bone is refused.",
  "SkinPoint", "dual quaternion and other blend methods, envelope and automatic weights, vertex groups by bone name and the reference application's modifier options",
  "single and blended bones, weights not adding to 1 and three bones equal the closed form",
  "bones without the deform flag are dropped and the others scaled, no deforming bone, all weights 0, no bones and a very small total weight are right",
  "a negative or not-a-number weight, a missing weight, an infinite matrix entry and a point that is not finite are refused", "CheckSkin")
R("D8-BLENDER-CENSUS-1649", "extra::FamRigCensusFifteenBoneMask", ["mask"],
  "In the kernel's own rig model (rigsolvefifteen): the vertex mask of selected bones MaskedVertices over a vertex-group set: the result lists, in ascending order, the vertices that have a weight above 0 (as stored, a 32-bit float) in at least one selected group; members with weight 0 and vertices in no group are not listed; no selected group gives an empty list; a selected group index out of range is refused.",
  "MaskedVertices", "the selection of bones in the interface, the painting restriction itself and the reference application's mode handling",
  "one, two and all selected groups give the union of the members with a positive weight, in ascending order",
  "weight 0 members, a weight below the 32-bit range (counts as 0), no selection, an empty mesh and ungrouped vertices are right and the order of the selection does not matter",
  "a group index past the last or negative, also next to a valid one, is refused", "CheckMask")
R("D8-BLENDER-CENSUS-1327", "extra::FamRigCensusFifteenVertexWeight", ["weight"],
  "In the kernel's vertex group set (vertex_weights.h): assigning a weight to the vertices of a group, AssignToGroup, and reading it, Weight: a weight from 0 to 1 inclusive is stored as a 32-bit float and makes the vertex a member of the group (a replaced weight is overwritten, other vertices are not touched, and a vertex number below 0 or past the last is reported as not a member), and a weight below 0, above 1 or not a number is refused.",
  "AssignToGroup", "the data-API object of the reference application, name lookup by group and the undo behaviour",
  "weights 0.25, 0.1 (rounded to 32 bits) and a replacement are stored and read back",
  "0, 1, just under 1, a tiny positive weight, another vertex that is not a member and vertex numbers -1 and past the last (not members) are right",
  "weights just below 0 and just above 1, far outside, not a number and infinite are refused", "CheckAssignWeight")
R("D8-BLENDER-CENSUS-0008", "extra::FamRigCensusFifteenPushRest", ["push_rest"],
  "In the kernel's own rig model (rigmath31 PushPose with the rest pose as both neighbours): pushing a pose away from the rest pose by a factor from 0 to 1: location is multiplied by 1 + factor, scale becomes 1 + (scale - 1) (1 + factor), and the rotation continues along the great circle from the identity through the current rotation by the ratio 1 + factor of its angle; a factor outside 0 to 1, a zero rotation quaternion or a non-finite value is refused.",
  "PushPose", "the interactive operator over selected bones, the pose library and the reference application's own definition of the rest pose",
  "location, scale and rotation equal the closed form on every main case with factors 0.25, 0.5, 0.75 and 1",
  "factor 0, the rest pose itself, a push past a half turn and a 170 degree rotation with the largest factor are right",
  "a factor below 0, above 1, not a number or infinite, a zero quaternion and a non-finite location are refused", "CheckPushRest")

# aliases: rows pinned by the already tested rig mathematics tables, run again with this row's own id
ALIASES = [
    ("D8-BLENDER-CENSUS-0007", "extra::FamRigCensusFifteenCalcRoll", "kARMATURE_0005_CalculateRoll", "D8-BLENDER-ARMATURE-0005", "CalculateRoll, BoneFrame",
     "the reference application's axis-mode choices, the flip option and the treatment of several selected bones"),
    ("D8-BLENDER-CENSUS-0009", "extra::FamRigCensusFifteenRelaxRest", "kPOSE_0004_BlendWithRestPose", "D8-BLENDER-POSE-0004", "BlendWithRest",
     "the interactive operator over selected bones and the reference application's own definition of the rest pose"),
    ("D8-BLENDER-CENSUS-2021", "extra::FamRigCensusFifteenRotationModes", "kANIM_0056_ConvertRotationMode", "D8-BLENDER-ANIM-0056", "ConvertRotation",
     "the per-bone mode setting in the interface, locking of channels and the reference application's own gimbal conventions"),
    ("D8-BLENDER-CENSUS-2018", "extra::FamRigCensusFifteenMirrorEdit", "kARMATURE_0049_SymmetrizeBone", "D8-BLENDER-ARMATURE-0049", "SymmetrizeBone",
     "the live x-axis mirror editing option, the mirroring of the names and the reference application's treatment of the centre bones"),
    ("D8-BLENDER-CENSUS-2014", "extra::FamRigCensusFifteenBoneConnected", "kARMATURE_0033_ParentSetConnect", "D8-BLENDER-ARMATURE-0033", "ConnectChild",
     "the connected flag as a persistent property that keeps the head at the parent's tail during later edits"),
]


TITLES = {"D8-BLENDER-CENSUS-0007": "Calc Roll (bone roll from a target)", "D8-BLENDER-CENSUS-0009": "Relax Rest (blend a pose toward the rest pose)",
          "D8-BLENDER-CENSUS-2021": "Armature Bone Rotation Modes", "D8-BLENDER-CENSUS-2018": "Armature X-Axis Mirror (mirrored bone placement)",
          "D8-BLENDER-CENSUS-2014": "Armature Bone Connected (head at the parent's tail)"}


EXTRA = {"D8-BLENDER-CENSUS-0007": ("calcroll_extra", "CheckCalcRoll", "bones pointing straight down or within 1e-5 of it (both sides of the 1e-12 squared-length threshold) and along y give the closed-form roll, and every coordinate of head, tail and target that is not finite, a bone shorter than 1e-9 and a target along the bone are refused one at a time"),
         "D8-BLENDER-CENSUS-0009": ("relax_extra", "CheckBlendRest", "a half turn (a quaternion with w exactly 0) is relaxed along the arc to the rest pose, without a sign flip, with the closed-form result")}


def load_rigmath():
    return {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "rigmath_rows.json"), encoding="utf-8"))}


def emit():
    data = ["// GENERATED by tools/xo/family_harness/gen_rigcensusfifteen.py - do not edit; regenerate with the script.",
            "// Case tables of the census15 family (rigging solvers). Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_rigcensusfifteen_types.h"', "", "namespace fam_rigcensusfifteen {", ""]
    for t in TABLES:
        data.append("inline const std::vector<Case> k_%s = {" % t.name)
        for label, clause, inp, want, refuse, tol in t.cases:
            data.append('    {"%s", "%s", {%s}, {%s}, %s, %s},' % (label.replace('"', "'"), clause, ", ".join(fmt(x) for x in inp), ", ".join(fmt(x) for x in want), "true" if refuse else "false", fmt(tol)))
        data.append("};")
        data.append("")
    data.append("}  // namespace fam_rigcensusfifteen")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_rigcensusfifteen_data.h"), "w", encoding="utf-8").write("\n".join(data) + "\n")
    cpp = ["// GENERATED by tools/xo/family_harness/gen_rigcensusfifteen.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_rigcensusfifteen_data.h through fam_rigcensusfifteen_support.h.",
           '#include "data/fam_rigcensusfifteen_data.h"', '#include "data/fam_rigmath_data.h"', '#include "fam_rigcensusfifteen_support.h"', '#include "fam_rigmath_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        name = r["test"].split("::")[1]
        cpp.append("D8_EXTRA_TEST(%s) {" % name)
        for i, cl in enumerate(r["clauses"]):
            cpp.append("  // clause: %s %s" % (r["id"], cl["id"]))
            fn = r["fn"]
            ex = ""
            if fn.startswith("CheckEnvelopeScale"):
                call = "fam_rigcensusfifteen::CheckEnvelopeScale(\"%s\", fam_rigcensusfifteen::k_%s, \"%s\", %s);" % (r["id"], r["tables"][0], cl["id"], fn[-1])
            elif fn == "CheckPushRest":
                call = "fam_rigcensusfifteen::CheckPushRest(\"%s\", fam_rigcensusfifteen::k_%s, \"%s\");" % (r["id"], r["tables"][0], cl["id"])
            else:
                call = "fam_rigcensusfifteen::%s(\"%s\", fam_rigcensusfifteen::k_%s, \"%s\");" % (fn, r["id"], r["tables"][0], cl["id"])
            cpp.append("  " + call)
        cpp.append("}")
        cpp.append("")
    rm = load_rigmath()
    for rid, test, table, parent, op, rest in ALIASES:
        name = test.split("::")[1]
        cpp.append("D8_EXTRA_TEST(%s) {" % name)
        cpp.append("  const std::vector<fam_rigmath::Case>& cases = fam_rigmath::%s;" % table)
        for cl, fn in (("c1", "CheckMain"), ("c2", "CheckEdge"), ("c3", "CheckRefused")):
            cpp.append("  // clause: %s %s" % (rid, cl))
            cpp.append("  fam_rigmath::%s(\"%s\", cases);" % (fn, rid))
        if rid in EXTRA:
            cpp.append("  // clause: %s c4" % rid)
            cpp.append("  fam_rigcensusfifteen::%s(\"%s\", fam_rigcensusfifteen::k_%s, \"c4\");" % (EXTRA[rid][1], rid, EXTRA[rid][0]))
        cpp.append("}")
        cpp.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_rigcensusfifteen_tests.cpp"), "w", encoding="utf-8").write("\n".join(cpp))
    # row records
    out = []
    split = 7501
    for r in ROWS:
        cases = [c for tn in r["tables"] for c in BY[tn].cases]
        nmain = sum(1 for c in cases if c[1] == "c1")
        nedge = sum(1 for c in cases if c[1] == "c2")
        nref = sum(1 for c in cases if c[1] == "c3")
        out.append({"id": r["id"], "program": "blender", "split_id": "D8-BLENDER-SPLITB-%d" % split, "rest": r["rest"], "op": r["op"], "test": r["test"], "statement": r["statement"],
                    "clauses": r["clauses"], "corpus": "%d table cases (%d main, %d edge, %d refusals) on hand-built inputs, expected values from tools/xo/family_harness/gen_rigcensusfifteen.py" % (len(cases), nmain, nedge, nref),
                    "tolerance": T_ABS, "notes": "P2 census15 2026-12-30: table-driven family test (tests/extra/fam_rigcensusfifteen_tests.cpp, data from tools/xo/family_harness/gen_rigcensusfifteen.py) of the kernel function %s in the rig model; statement narrowed to that model; equality with the reference application's result is not claimed and lives in D8-BLENDER-SPLITB-%d." % (r["op"], split)})
        split += 1
    for rid, test, table, parent, op, rest in ALIASES:
        p = rm[parent]
        extra_cl = [{"id": "c4", "text": EXTRA[rid][2]}] if rid in EXTRA else []
        stmt = "For the census item \"%s\": %s" % (TITLES[rid], p["statement"])
        out.append({"id": rid, "program": "blender", "split_id": "D8-BLENDER-SPLITB-%d" % split, "rest": rest, "op": op, "test": test, "statement": stmt,
                    "clauses": p["clauses"] + extra_cl, "corpus": p["corpus"].replace("expected values from tools/xo/family_harness/gen_rigmath.py", "the same tables and expected values as the rig mathematics family (tools/xo/family_harness/gen_rigmath.py), run under this row's own test") + (("; plus %d extra cases (clause c4) with expected values from tools/xo/family_harness/gen_rigcensusfifteen.py" % len(BY[EXTRA[rid][0]].cases)) if rid in EXTRA else ""),
                    "tolerance": p["tolerance"], "notes": "P2 census15 2026-12-30: this row's own registered test (tests/extra/fam_rigcensusfifteen_tests.cpp) runs the table of the kernel function %s of the rig mathematics model (tables and Python oracle of tools/xo/family_harness/gen_rigmath.py); statement narrowed to that model; equality with the reference application's result is not claimed and lives in D8-BLENDER-SPLITB-%d." % (op, split)})
        split += 1
    json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "rigcensusfifteen_rows.json"), "w", encoding="utf-8"), indent=1)
    print("tables %d, cases %d, rows %d" % (len(TABLES), sum(len(t.cases) for t in TABLES), len(out)))


if __name__ == "__main__":
    emit()
