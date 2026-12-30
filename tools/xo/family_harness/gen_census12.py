#!/usr/bin/env python3
"""Generator of the census12 family (lane census12): Blender node and modifier census rows answered by small closed-form kernel functions.

    python3 tools/xo/family_harness/gen_census12.py            writes the three outputs
    python3 tools/xo/family_harness/gen_census12.py --check    fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_censustwelve_data.h (case tables), dino8-kernel/tests/extra/fam_censustwelve_tests.cpp (one registered test per
row) and tools/xo/family_harness/census12_rows.json (narrowed statements, corpus, clauses and remainder text for the Register).

Every expected value is computed here, outside the C++: truth tables from arithmetic identities, exact Fraction comparison, Python integers with explicit
wrap to 32 bits, rotation matrices and the Rodrigues formula (the quaternions come from the matrices by the largest-of-four method, never from the
half-angle products the kernel uses), exact Fraction matrix products, transforms built from known parts, face normals by fan triangles with atan2 angles,
Fraction interpolation and iteration for the stroke edits and a recursive Ramer-Douglas-Peucker with exact squared distances. Python 3.9, standard library only."""
import itertools
import json
import math
import os
import sys
from fractions import Fraction as Fr

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censustwelve_data.h")
TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censustwelve_tests.cpp")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "census12_rows.json")
NAN = float("nan")
INF = float("inf")
PI = math.pi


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


# ------------------------------------------------------------------ rotation helpers (matrices, not half-angle products)
def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def rot_axis(axis, ang):
    c, s = math.cos(ang), math.sin(ang)
    if axis == 0:
        return [[1, 0, 0], [0, c, -s], [0, s, c]]
    if axis == 1:
        return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


def rodrigues(axis, ang):
    n = math.sqrt(sum(a * a for a in axis))
    x, y, z = [a / n for a in axis]
    c, s = math.cos(ang), math.sin(ang)
    t = 1 - c
    return [[t * x * x + c, t * x * y - s * z, t * x * z + s * y],
            [t * x * y + s * z, t * y * y + c, t * y * z - s * x],
            [t * x * z - s * y, t * y * z + s * x, t * z * z + c]]


def mat_to_quat(r):
    """largest-of-four: the quaternion (w, x, y, z) with w >= 0 of the rotation matrix r"""
    w2 = (1 + r[0][0] + r[1][1] + r[2][2]) / 4
    x2 = (1 + r[0][0] - r[1][1] - r[2][2]) / 4
    y2 = (1 - r[0][0] + r[1][1] - r[2][2]) / 4
    z2 = (1 - r[0][0] - r[1][1] + r[2][2]) / 4
    m = max(w2, x2, y2, z2)
    if m == w2:
        w = math.sqrt(w2)
        x, y, z = (r[2][1] - r[1][2]) / (4 * w), (r[0][2] - r[2][0]) / (4 * w), (r[1][0] - r[0][1]) / (4 * w)
    elif m == x2:
        x = math.sqrt(x2)
        w, y, z = (r[2][1] - r[1][2]) / (4 * x), (r[0][1] + r[1][0]) / (4 * x), (r[0][2] + r[2][0]) / (4 * x)
    elif m == y2:
        y = math.sqrt(y2)
        w, x, z = (r[0][2] - r[2][0]) / (4 * y), (r[0][1] + r[1][0]) / (4 * y), (r[1][2] + r[2][1]) / (4 * y)
    else:
        z = math.sqrt(z2)
        w, x, y = (r[1][0] - r[0][1]) / (4 * z), (r[0][2] + r[2][0]) / (4 * z), (r[1][2] + r[2][1]) / (4 * z)
    if w < 0:
        w, x, y, z = -w, -x, -y, -z
    return [w, x, y, z]


def quat_to_mat(q):
    n = math.sqrt(sum(c * c for c in q))
    w, x, y, z = [c / n for c in q]
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)],
            [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
            [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]]


def axis_angle_q(axis, ang):
    n = math.sqrt(sum(a * a for a in axis))
    s = math.sin(ang / 2)
    return [math.cos(ang / 2)] + [a / n * s for a in axis]


def apply(r, v):
    return [sum(r[i][k] * v[k] for k in range(3)) for i in range(3)]


def vsub(a, b):
    return [a[i] - b[i] for i in range(3)]


def vcross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def vdot(a, b):
    return sum(a[i] * b[i] for i in range(3))


def vlen(a):
    return math.sqrt(vdot(a, a))


# ---------------------------------------------------------------------------------------------------------------------------------
# 0392 boolean math: in = op, a, b ; want = result
# ---------------------------------------------------------------------------------------------------------------------------------
BOOL_FORMULAS = {0: lambda a, b: a * b, 1: lambda a, b: max(a, b), 2: lambda a, b: 1 - a, 3: lambda a, b: 1 - a * b, 4: lambda a, b: (1 - a) * (1 - b),
                 5: lambda a, b: 1 - (a - b) ** 2, 6: lambda a, b: (a + b) % 2, 7: lambda a, b: max(1 - a, b), 8: lambda a, b: a * (1 - b)}
BOOL_NAMES = ["and", "or", "not", "nand", "nor", "xnor", "xor", "imply", "nimply"]


def bool_cases():
    out = []
    for op in range(9):
        for a, b in itertools.product((0, 1), repeat=2):
            out.append(case("%s a=%d b=%d" % (BOOL_NAMES[op], a, b), "c1" if op < 5 else "c2", [op, a, b], [BOOL_FORMULAS[op](a, b)]))
    for op in (-1, 9, 100):
        out.append(case("operation %d" % op, "c3", [op, 1, 0], refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0391 compare: in = op, a, b, eps ; want = result
# ---------------------------------------------------------------------------------------------------------------------------------
def compare_want(op, a, b, eps):
    fa, fb, fe = Fr(a), Fr(b), Fr(eps)
    return [int([fa < fb, fa <= fb, fa > fb, fa >= fb, abs(fa - fb) <= fe, abs(fa - fb) > fe][op])]


def compare_cases():
    out = []
    names = ["less", "less or equal", "greater", "greater or equal"]
    for op in range(4):
        for a, b in ((1.0, 2.0), (2.0, 2.0), (3.0, 2.0), (-5.5, -5.25)):
            out.append(case("%s a=%g b=%g" % (names[op], a, b), "c1", [op, a, b, 0.0], compare_want(op, a, b, 0.0)))
    out.append(case("ordering ignores eps (less, equal values, eps 10)", "c1", [0, 2.0, 2.0, 10.0], [0]))
    out.append(case("ordering ignores eps (greater or equal, a below b by less than eps)", "c1", [3, 1.5, 2.0, 10.0], [0]))
    for op in (4, 5):
        for a, b, eps in ((1.0, 1.5, 0.5), (1.0, 1.5, 0.25), (1.0, 1.4999, 0.5), (1.0, 1.5001, 0.5), (2.0, 2.0, 0.0), (2.0, 2.0000001, 0.0), (-1.0, 1.0, 2.0),
                          (1.5, 1.0, 0.5), (1.5, 1.0, 0.499)):
            out.append(case("%s a=%g b=%g eps=%g" % ("equal" if op == 4 else "not equal", a, b, eps), "c2", [op, a, b, eps], compare_want(op, a, b, eps)))
    for lab, inp in (("operation 6", [6, 1.0, 2.0, 0.0]), ("operation -1", [-1, 1.0, 2.0, 0.0]), ("a not a number", [0, NAN, 2.0, 0.0]),
                     ("b infinite", [4, 1.0, INF, 1.0]), ("a negative infinity", [2, -INF, 1.0, 0.0]), ("negative eps with equal", [4, 1.0, 1.0, -0.001]),
                     ("negative eps with less (eps is checked for every operation)", [0, 1.0, 2.0, -1.0]), ("eps not a number", [5, 1.0, 2.0, NAN]), ("eps infinite", [4, 1.0, 2.0, INF])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0420 bit math: in = op, a, b ; want = result
# ---------------------------------------------------------------------------------------------------------------------------------
def wrap32(x):
    return ((x + 2 ** 31) % 2 ** 32) - 2 ** 31


def bit_want(op, a, b):
    if op == 0:
        return wrap32((a % 2 ** 32) & (b % 2 ** 32))
    if op == 1:
        return wrap32((a % 2 ** 32) | (b % 2 ** 32))
    if op == 2:
        return wrap32((a % 2 ** 32) ^ (b % 2 ** 32))
    if op == 3:
        return -a - 1
    if op == 4:
        return wrap32(a * 2 ** b)
    return a // 2 ** b  # floor division: the arithmetic shift of a two's complement number


def bit_cases():
    out = []
    pairs = ((12, 10), (-1, 5), (0x12345678, -0x0F0F0F10), (-2147483648, 2147483647), (0, 0), (255, -256))
    for op, nm in ((0, "and"), (1, "or"), (2, "xor")):
        for a, b in pairs:
            out.append(case("%s %d %d" % (nm, a, b), "c1", [op, a, b], [bit_want(op, a, b)]))
    for a in (0, 5, -1, 2147483647, -2147483648, -6):
        out.append(case("not %d" % a, "c1", [3, a, 7], [bit_want(3, a, 7)]))
    for a, b in ((1, 0), (1, 4), (3, 30), (3, 31), (1, 31), (-5, 2), (0x7FFFFFFF, 1), (-1, 31), (6, 1)):
        out.append(case("shift left %d by %d" % (a, b), "c2", [4, a, b], [bit_want(4, a, b)]))
    for a, b in ((1024, 3), (1024, 0), (-1024, 3), (-1, 31), (-1, 1), (-7, 1), (7, 1), (2147483647, 31), (-2147483648, 31), (-2147483648, 1), (5, 2)):
        out.append(case("shift right %d by %d" % (a, b), "c2", [5, a, b], [bit_want(5, a, b)]))
    for lab, inp in (("shift left by 32", [4, 1, 32]), ("shift left by -1", [4, 1, -1]), ("shift right by 32", [5, 1, 32]), ("shift right by -1", [5, 8, -1]),
                     ("shift right by 100", [5, -8, 100]), ("operation 6", [6, 1, 1]), ("operation -1", [-1, 1, 1])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0401 axis angle: in = ax, ay, az, angle ; want = w, x, y, z
# ---------------------------------------------------------------------------------------------------------------------------------
def aa_cases():
    out = []
    for axis, ang in (((1, 0, 0), PI / 2), ((0, 1, 0), PI / 3), ((0, 0, 1), -PI / 4), ((1, 1, 0), PI), ((0, 0, 2), 0.0), ((3, 4, 0), 1.0),
                      ((1, 2, 3), 2.5), ((0, -1, 0), 2 * PI), ((1, 0, 0), 7.0), ((0.0, 0.0, 1e-3), 0.5)):
        q = axis_angle_q(axis, ang)
        # cross-check against the rotation matrix of the Rodrigues formula (independent of the half-angle form)
        assert max(abs(quat_to_mat(q)[i][j] - rodrigues(axis, ang)[i][j]) for i in range(3) for j in range(3)) < 1e-12
        out.append(case("axis %s angle %g" % (axis, ang), "c1", list(axis) + [ang], q))
    out.append(case("axis length 2e-12 is accepted", "c2", [2e-12, 0, 0, PI / 2], axis_angle_q((1, 0, 0), PI / 2)))
    out.append(case("axis length 5e-13 is refused", "c2", [5e-13, 0, 0, PI / 2], refuse=True))
    out.append(case("axis length exactly 1e-12 is refused", "c2", [1e-12, 0, 0, 1.0], refuse=True))
    for lab, inp in (("zero axis", [0, 0, 0, 1.0]), ("axis x not a number", [NAN, 0, 1, 1.0]), ("axis z infinite", [0, 1, INF, 1.0]), ("angle not a number", [1, 0, 0, NAN]),
                     ("angle infinite", [1, 0, 0, INF])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0402 euler: in = ex, ey, ez ; want = w, x, y, z (w >= 0)
# ---------------------------------------------------------------------------------------------------------------------------------
def euler_q(ex, ey, ez):
    r = mat_mul(rot_axis(2, ez), mat_mul(rot_axis(1, ey), rot_axis(0, ex)))
    return mat_to_quat(r)


def euler_cases():
    out = []
    for e in ((0.0, 0.0, 0.0), (PI / 2, 0.0, 0.0), (0.0, PI / 2, 0.0), (0.0, 0.0, PI / 2), (0.3, 0.5, 0.7), (-1.0, 2.0, -0.5), (PI / 2, PI / 2, 0.0),
              (0.4, 0.0, 1.2), (1.0, -0.8, 0.0), (0.0, 1.4, -2.2)):
        out.append(case("turns %s" % (e,), "c1", list(e), euler_q(*e)))
    for e in ((3.5, 0.0, 0.0), (0.0, 3.5, 0.0), (0.0, 0.0, 3.5), (3.5, 0.2, -0.1), (2 * PI, 0.0, 0.0), (0.1, 4.0, 4.5)):
        q = euler_q(*e)
        out.append(case("turns %s (w would be negative, sign flipped)" % (e,), "c2", list(e), q))
    for lab, inp in (("x not a number", [NAN, 0, 0]), ("y infinite", [0, INF, 0]), ("z negative infinity", [0, 0, -INF])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0403 invert: in = w, x, y, z ; want = w, x, y, z
# ---------------------------------------------------------------------------------------------------------------------------------
def invert_cases():
    out = []
    for q in ([1, 0, 0, 0], axis_angle_q((1, 2, 3), 1.0), axis_angle_q((0, 0, 1), 2.0), [0.5, 0.5, 0.5, 0.5], axis_angle_q((1, 0, 0), 4.0)):
        n = math.sqrt(sum(c * c for c in q))
        want = [q[0] / n, -q[1] / n, -q[2] / n, -q[3] / n]
        out.append(case("unit %s" % ([round(c, 3) for c in q],), "c1", q, want))
    for k, axis, ang in ((4.0, (1, 0, 0), 1.0), (0.5, (0, 1, 1), 2.2), (1e6, (1, 1, 1), 0.7)):
        q = [k * c for c in axis_angle_q(axis, ang)]
        u = axis_angle_q(axis, ang)
        out.append(case("scaled by %g is turned to unit length first" % k, "c2", q, [u[0], -u[1], -u[2], -u[3]], tol=1e-10))
    out.append(case("length 2e-12 is accepted", "c2", [2e-12, 0, 0, 0], [1, 0, 0, 0]))
    out.append(case("length 5e-13 is refused", "c3", [5e-13, 0, 0, 0], refuse=True))
    out.append(case("length exactly 1e-12 is refused", "c3", [0, 0, 1e-12, 0], refuse=True))
    for lab, inp in (("zero quaternion", [0, 0, 0, 0]), ("w not a number", [NAN, 0, 0, 1]), ("z infinite", [1, 0, 0, INF])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0404 rotate rotation: in = local(0/1), a(4), b(4) ; want = w, x, y, z (w >= 0)
# ---------------------------------------------------------------------------------------------------------------------------------
def rotrot_case(label, clause, local, qa, qb, tol=1e-11):
    ra, rb = quat_to_mat(qa), quat_to_mat(qb)
    r = mat_mul(ra, rb) if local else mat_mul(rb, ra)
    return case(label, clause, [local] + list(qa) + list(qb), mat_to_quat(r), tol=tol)


def rotrot_cases():
    out = []
    qa = axis_angle_q((1, 0, 0), PI / 2)
    qb = axis_angle_q((0, 1, 0), PI / 2)
    qc = axis_angle_q((1, 2, 3), 0.9)
    qd = axis_angle_q((-1, 0.5, 2), 1.3)
    out.append(rotrot_case("x quarter turn then y quarter turn, fixed frame", "c1", 0, qa, qb))
    out.append(rotrot_case("x quarter turn then y quarter turn, own frame", "c1", 1, qa, qb))
    out.append(rotrot_case("general pair, fixed frame", "c1", 0, qc, qd))
    out.append(rotrot_case("general pair, own frame", "c1", 1, qc, qd))
    out.append(rotrot_case("swapped general pair, fixed frame", "c1", 0, qd, qc))
    out.append(rotrot_case("swapped general pair, own frame", "c1", 1, qd, qc))
    out.append(rotrot_case("identity rotated by b", "c1", 0, [1, 0, 0, 0], qc))
    q1 = axis_angle_q((0, 0, 1), 2.4)
    q2 = axis_angle_q((0, 0, 1), 2.0)
    out.append(rotrot_case("two turns about z totalling 4.4 radians (w of the product would be negative)", "c2", 0, q1, q2))
    out.append(rotrot_case("same, own frame", "c2", 1, q1, q2))
    out.append(rotrot_case("scaled inputs are turned to unit length", "c2", 0, [3 * c for c in qc], [0.25 * c for c in qd]))
    out.append(rotrot_case("scaled inputs, own frame", "c2", 1, [3 * c for c in qc], [0.25 * c for c in qd]))
    ident = [1, 0, 0, 0]
    for lab, a, w in (("w 0, x positive stays", [0, 1, 0, 0], [0, 1, 0, 0]), ("w 0, x negative flips", [0, -1, 0, 0], [0, 1, 0, 0]),
                      ("w 0, only y negative flips", [0, 0, -1, 0], [0, 0, 1, 0]), ("w 0, only y positive stays", [0, 0, 1, 0], [0, 0, 1, 0]),
                      ("w 0, only z negative flips", [0, 0, 0, -1], [0, 0, 0, 1]), ("w 0, only z positive stays", [0, 0, 0, 1], [0, 0, 0, 1]),
                      ("w 0, x positive and y negative stays (the first non-zero part decides)", [0, 0.6, -0.8, 0], [0, 0.6, -0.8, 0]),
                      ("w 0, x negative and y positive flips", [0, -0.6, 0.8, 0], [0, 0.6, -0.8, 0]),
                      ("w 0, x 0, y negative and z positive flips", [0, 0, -0.6, 0.8], [0, 0, 0.6, -0.8]),
                      ("w 0, x 0, y positive and z negative stays", [0, 0, 0.6, -0.8], [0, 0, 0.6, -0.8]),
                      ("w tiny negative flips", [-1e-3, 1, 0, 0], [1e-3 / math.sqrt(1 + 1e-6), -1 / math.sqrt(1 + 1e-6), 0, 0]),
                      ("w tiny positive stays", [1e-3, -1, 0, 0], [1e-3 / math.sqrt(1 + 1e-6), -1 / math.sqrt(1 + 1e-6), 0, 0])):
        out.append(case(lab, "c2", [0] + a + ident, w, tol=1e-12))
    out.append(case("a of length 2e-12 is accepted", "c2", [0, 2e-12, 0, 0, 0] + qc, mat_to_quat(mat_mul(quat_to_mat(qc), quat_to_mat([1, 0, 0, 0]))), tol=1e-11))
    for lab, inp in (("a zero", [0, 0, 0, 0, 0] + qc), ("b zero", [1] + qc + [0, 0, 0, 0]), ("a of length 5e-13", [0, 5e-13, 0, 0, 0] + qc),
                     ("b not a number", [0] + qc + [NAN, 0, 0, 1]), ("a infinite", [1, 1, INF, 0, 0] + qc)):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0405 rotate vector: in = w, x, y, z, vx, vy, vz ; want = vx, vy, vz
# ---------------------------------------------------------------------------------------------------------------------------------
def rotvec_case(label, clause, axis, ang, v, scale=1.0, tol=1e-11):
    q = [scale * c for c in axis_angle_q(axis, ang)]
    return case(label, clause, q + list(v), apply(rodrigues(axis, ang), v), tol=tol)


def rotvec_cases():
    out = []
    out.append(rotvec_case("quarter turn about z of the x axis", "c1", (0, 0, 1), PI / 2, (1, 0, 0)))
    out.append(rotvec_case("half turn about x of a general vector", "c1", (1, 0, 0), PI, (1, 2, 3)))
    out.append(rotvec_case("about a slanted axis", "c1", (1, 2, 3), 0.9, (-2, 0.5, 4)))
    out.append(rotvec_case("negative angle", "c1", (0, 1, 0), -1.1, (3, -1, 2)))
    out.append(rotvec_case("vector along the axis stays", "c1", (1, 1, 1), 2.0, (2, 2, 2)))
    out.append(rotvec_case("zero vector", "c1", (0, 1, 1), 1.0, (0, 0, 0)))
    out.append(case("identity rotation", "c1", [1, 0, 0, 0, 5, -6, 7], [5, -6, 7], tol=1e-12))
    out.append(rotvec_case("quaternion of length 4 is turned to unit length first", "c2", (0, 0, 1), 0.6, (1, 2, 3), scale=4.0))
    out.append(rotvec_case("quaternion of length 0.01", "c2", (1, 1, 0), 2.7, (1, -1, 2), scale=0.01))
    out.append(rotvec_case("w negative (the same rotation as its opposite sign)", "c2", (0, 1, 0), 5.0, (1, 2, 3)))
    out.append(rotvec_case("large vector", "c2", (1, 2, 3), 0.4, (1e5, -2e5, 3e5), tol=1e-6))
    for lab, inp in (("zero quaternion", [0, 0, 0, 0, 1, 2, 3]), ("quaternion length 5e-13", [5e-13, 0, 0, 0, 1, 2, 3]), ("vector not a number", [1, 0, 0, 0, NAN, 0, 0]),
                     ("vector infinite", [1, 0, 0, 0, 0, INF, 0]), ("quaternion not finite", [1, INF, 0, 0, 1, 2, 3])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0407 align: in = axis, tx, ty, tz ; want = w, x, y, z
# ---------------------------------------------------------------------------------------------------------------------------------
def align_want(axis, t):
    a = [1.0 if i == axis else 0.0 for i in range(3)]
    n = vlen(t)
    d = [c / n for c in t]
    k = vcross(a, d)
    dot = vdot(a, d)
    if 1 + dot < 1e-9:
        h = (axis + 1) % 3
        return [0.0] + [1.0 if i == h else 0.0 for i in range(3)]
    kl = vlen(k)
    if kl == 0:
        return [1.0, 0.0, 0.0, 0.0]
    ang = math.atan2(kl, dot)
    q = axis_angle_q([c / kl for c in k], ang)
    # the rotation takes the axis onto the target
    got = apply(quat_to_mat(q), a)
    assert max(abs(got[i] - d[i]) for i in range(3)) < 1e-9
    return q


def align_cases():
    out = []
    for axis, t in ((0, (0, 1, 0)), (0, (0, 0, 1)), (1, (1, 0, 0)), (2, (1, 0, 0)), (2, (0, 1, 0)), (0, (1, 1, 1)), (1, (-2, 3, 0.5)), (2, (-1, -1, 2)),
                    (0, (3, 0, 0)), (1, (0, 7, 0)), (2, (0, 0, 0.001)), (0, (4, 3, 0)), (0, (0, -1, 0))):
        out.append(case("axis %d onto %s" % (axis, t), "c1", [axis] + list(t), align_want(axis, t)))
    for axis in (0, 1, 2):
        out.append(case("axis %d onto its own opposite is a half turn about axis %d" % (axis, (axis + 1) % 3), "c2", [axis] + [-1.0 if i == axis else 0.0 for i in range(3)],
                        align_want(axis, [-1.0 if i == axis else 0.0 for i in range(3)])))
    # just inside and just outside the anti-parallel limit: 1 - cos(phi) = 4.5e-10 and 1.25e-9 (limit 1e-9)
    for phi, nm in ((3e-5, "inside the limit"), (5e-5, "outside the limit")):
        t = [-math.cos(phi), math.sin(phi), 0.0]
        out.append(case("x axis onto a direction %g rad from its opposite, %s" % (phi, nm), "c2", [0] + t, align_want(0, t), tol=1e-9))
    # 0.95 and 1.05 times the limit: phi = sqrt(2 * 0.95e-9) and sqrt(2 * 1.05e-9)
    for phi, nm in ((math.sqrt(1.9e-9), "0.95 times the limit, a half turn"), (math.sqrt(2.1e-9), "1.05 times the limit, the ordinary formula")):
        t = [-math.cos(phi), math.sin(phi), 0.0]
        out.append(case("x axis onto a direction with 1 + cos at %s" % nm, "c2", [0] + t, align_want(0, t), tol=1e-9))
    out.append(case("y axis onto an ordinary slanted target", "c2", [1, 0.3, -0.9, 0.1], align_want(1, [0.3, -0.9, 0.1])))
    for lab, inp in (("axis 3", [3, 1, 0, 0]), ("axis -1", [-1, 1, 0, 0]), ("zero target", [0, 0, 0, 0]), ("target length 5e-13", [1, 5e-13, 0, 0]),
                     ("target not a number", [2, NAN, 0, 1]), ("target infinite", [0, 0, INF, 0])):
        out.append(case(lab, "c3", inp, refuse=True))
    out.append(case("target length exactly 1e-12 is refused", "c3", [0, 1e-12, 0, 0], refuse=True))
    out.append(case("target length 2e-12 is accepted", "c3", [0, 0, 2e-12, 0], align_want(0, [0, 2e-12, 0])))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0412 multiply matrices: in = 16 numbers of a, 16 of b (row by row) ; want = 16 numbers of a * b
# ---------------------------------------------------------------------------------------------------------------------------------
def mat4_mul(a, b):
    return [float(sum(Fr(a[i * 4 + k]) * Fr(b[k * 4 + j]) for k in range(4))) for i in range(4) for j in range(4)]


IDENT = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]


def trs_matrix(t, q, s):
    r = quat_to_mat(q)
    m = []
    for i in range(3):
        m.extend([r[i][0] * s[0], r[i][1] * s[1], r[i][2] * s[2], t[i]])
    m.extend([0, 0, 0, 1])
    return m


def mul_cases():
    out = []
    a = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]
    b = [2, 0, 1, 3, 1, 1, 0, 2, 4, 5, 6, 7, -1, -2, -3, -4]
    out.append(case("integer matrices a * b", "c1", a + b, mat4_mul(a, b), tol=0))
    out.append(case("integer matrices b * a (not equal to a * b)", "c1", b + a, mat4_mul(b, a), tol=0))
    out.append(case("identity on the left", "c1", IDENT + a, a, tol=0))
    out.append(case("identity on the right", "c1", a + IDENT, a, tol=0))
    out.append(case("zero matrix", "c1", [0] * 16 + a, [0] * 16, tol=0))
    tr = [1, 0, 0, 5, 0, 1, 0, -2, 0, 0, 1, 3, 0, 0, 0, 1]
    sc = [2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1]
    out.append(case("translate after scale moves the scaled point", "c1", tr + sc, mat4_mul(tr, sc), tol=0))
    out.append(case("scale after translate scales the translation", "c1", sc + tr, mat4_mul(sc, tr), tol=0))
    ra = trs_matrix((1, 2, 3), axis_angle_q((1, 2, 3), 0.7), (1, 1, 1))
    rb = trs_matrix((-4, 0.5, 2), axis_angle_q((0, 1, 1), 1.9), (2, 0.5, 1.5))
    out.append(case("two rotation transforms", "c2", ra + rb, mat4_mul(ra, rb), tol=1e-12))
    p = [0.25, -3.5, 2, 1, 4, 0.125, -1, 2, 8, 7, 0.5, -6, 1, 1, 1, 1]
    out.append(case("fractional entries", "c2", p + b, mat4_mul(p, b), tol=1e-12))
    big = [1e8, 2e8, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    out.append(case("large entries", "c2", big + big, mat4_mul(big, big), tol=1e-3))
    for i in (0, 5, 10, 15):
        bad = list(a)
        bad[i] = NAN
        out.append(case("a has a number that is not a number at %d" % i, "c3", bad + b, refuse=True))
    badb = list(b)
    badb[7] = INF
    out.append(case("b infinite at 7", "c3", a + badb, refuse=True))
    badb = list(b)
    badb[15] = -INF
    out.append(case("b negative infinity at 15", "c3", a + badb, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0414 separate transform: in = 16 numbers ; want = tx, ty, tz, w, x, y, z, sx, sy, sz
# ---------------------------------------------------------------------------------------------------------------------------------
def sep_case(label, clause, t, q, s, tol=1e-11):
    qq = list(q)
    if qq[0] < 0:
        qq = [-c for c in qq]
    return case(label, clause, trs_matrix(t, q, s), list(t) + qq + list(s), tol=tol)


def sep_cases():
    out = []
    out.append(sep_case("identity", "c1", (0, 0, 0), [1, 0, 0, 0], (1, 1, 1)))
    out.append(sep_case("translation only", "c1", (3, -4, 5.5), [1, 0, 0, 0], (1, 1, 1)))
    out.append(sep_case("scale only", "c1", (0, 0, 0), [1, 0, 0, 0], (2, 3, 0.5)))
    out.append(sep_case("small turn, all three parts", "c1", (1, 2, 3), axis_angle_q((1, 2, 3), 0.8), (2, 0.5, 3)))
    out.append(sep_case("turn of 2.0 about z (trace positive branch)", "c1", (-1, 0, 4), axis_angle_q((0, 0, 1), 2.0), (1.5, 1.5, 1.5)))
    out.append(sep_case("turn of 3.1 about x (x largest)", "c1", (0, 1, 0), axis_angle_q((1, 0, 0), 3.1), (1, 2, 3), tol=1e-11))
    out.append(sep_case("turn of 3.1 about y (y largest)", "c1", (0, 1, 0), axis_angle_q((0, 1, 0), 3.1), (3, 2, 1), tol=1e-11))
    out.append(sep_case("turn of 3.1 about z (z largest)", "c1", (0, 1, 0), axis_angle_q((0, 0, 1), 3.1), (1, 5, 1), tol=1e-11))
    out.append(sep_case("turn of 3.0 about a slanted axis (x largest)", "c1", (2, 2, 2), axis_angle_q((3, 1.3, 0.6), 3.0), (1, 1, 2)))
    out.append(sep_case("turn of 3.0 about a slanted axis (y largest)", "c1", (2, 2, 2), axis_angle_q((0.5, 3, 1.1), 3.0), (1, 2, 1)))
    out.append(sep_case("turn of 3.0 about a slanted axis (z largest)", "c1", (2, 2, 2), axis_angle_q((1.2, 0.7, 3), 3.0), (2, 1, 1)))
    out.append(sep_case("turn of 1.0 about a slanted axis (w largest, all parts distinct)", "c1", (0, 0, 0), axis_angle_q((0.4, 1.3, 2.1), 1.0), (1, 1, 1)))
    for lab, m, q in (("exact half turn about x (w exactly 0)", [1, 0, 0, 0, 0, -1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1], [0, 1, 0, 0]),
                      ("exact half turn about y (w exactly 0)", [-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1], [0, 0, 1, 0]),
                      ("exact half turn about z (w exactly 0)", [-1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], [0, 0, 0, 1]),
                      ("exact third of a turn about (1,1,1) (trace exactly 0)", [0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1], [0.5, 0.5, 0.5, 0.5])):
        out.append(case(lab, "c1", m, [0, 0, 0] + q + [1, 1, 1], tol=1e-12))
    out.append(sep_case("scale 1e-6", "c2", (0, 0, 0), axis_angle_q((1, 1, 1), 1.0), (1e-6, 1e-6, 1e-6), tol=1e-9))
    for col in range(3):
        sc = [1.0, 1.0, 1.0]
        sc[col] = 2e-12
        out.append(sep_case("scale of column %d is 2e-12, accepted" % col, "c2", (0, 0, 0), [1, 0, 0, 0], tuple(sc), tol=1e-9))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[1] = 1e-9  # dot product exactly 1e-9 of the product of the lengths
    out.append(case("columns 0 and 1 exactly at the limit of squareness are accepted", "c2", m, [0, 0, 0, 1, 0, 0, 0, 1, 1, 1], tol=1e-8))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[6] = 1e-9  # column 2, y component: dot with column 1 is 1e-9
    out.append(case("columns 1 and 2 exactly at the limit of squareness are accepted", "c2", m, [0, 0, 0, 1, 0, 0, 0, 1, 1, 1], tol=1e-8))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[2] = 1e-9  # column 2, x component: dot with column 0 is 1e-9
    out.append(case("columns 0 and 2 exactly at the limit of squareness are accepted", "c2", m, [0, 0, 0, 1, 0, 0, 0, 1, 1, 1], tol=1e-8))
    m = [2, 2.5e-9, 0, 0, 0, 3, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]  # columns of length 2 and 3: dot 5e-9 is under 6e-9
    out.append(case("columns of length 2 and 3 with dot product 5e-9 (limit 6e-9) are accepted", "c2", m, [0, 0, 0, 1, 0, 0, 0, 2, 3, 1], tol=1e-8))
    # 0.95 and 1.05 times the squareness limit, each pair and for lengths 2 and 3 (limit 6e-9)
    for idx, pair in ((1, "0 and 1"), (6, "1 and 2"), (2, "0 and 2")):
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = 0.95e-9
        out.append(case("columns %s at 0.95 times the limit of squareness are accepted" % pair, "c2", m, [0, 0, 0, 1, 0, 0, 0, 1, 1, 1], tol=1e-8))
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = 1.05e-9
        out.append(case("columns %s at 1.05 times the limit of squareness" % pair, "c3", m, refuse=True))
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = -1.05e-9
        out.append(case("columns %s at -1.05 times the limit of squareness (negative dot product)" % pair, "c3", m, refuse=True))
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = -0.95e-9
        out.append(case("columns %s at -0.95 times the limit of squareness (negative dot product) are accepted" % pair, "c2", m, [0, 0, 0, 1, 0, 0, 0, 1, 1, 1], tol=1e-8))
    out.append(case("columns of length 2 and 3 with dot product 5.7e-9 (0.95 times 6e-9) are accepted", "c2", [2, 2.85e-9, 0, 0, 0, 3, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], [0, 0, 0, 1, 0, 0, 0, 2, 3, 1], tol=1e-8))
    out.append(case("columns of length 2 and 3 with dot product 6.3e-9 (1.05 times 6e-9)", "c3", [2, 3.15e-9, 0, 0, 0, 3, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], refuse=True))
    # scale 0.95 and 1.05 times 1e-12 in each column
    for col in range(3):
        sc = [1.0, 1.0, 1.0]
        sc[col] = 1.05e-12
        out.append(sep_case("scale of column %d is 1.05e-12, accepted" % col, "c2", (0, 0, 0), [1, 0, 0, 0], tuple(sc), tol=1e-9))
        sc[col] = 0.95e-12
        out.append(case("scale of column %d 0.95e-12" % col, "c3", trs_matrix((0, 0, 0), [1, 0, 0, 0], tuple(sc)), refuse=True))
    # last row exactly 0 0 0 1 is required
    for lab, idx, val in (("last row x 1e-13", 12, 1e-13), ("last row y 1e-13", 13, 1e-13), ("last row z -1e-13", 14, -1e-13), ("last row w 1.0000000000001", 15, 1 + 1e-13),
                          ("last row w 0.9999999999999", 15, 1 - 1e-13), ("last row w 0", 15, 0.0)):
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = val
        out.append(case(lab, "c3", m, refuse=True))
    for col in range(3):
        for v, nm in ((5e-13, "5e-13"), (1e-12, "exactly 1e-12"), (0.0, "0")):
            sc = [1.0, 1.0, 1.0]
            sc[col] = v
            out.append(case("scale of column %d %s" % (col, nm), "c3", trs_matrix((0, 0, 0), [1, 0, 0, 0], tuple(sc)), refuse=True))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[1] = 2e-9
    out.append(case("columns 0 and 1 2e-9 away from square", "c3", m, refuse=True))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[6] = 2e-9
    out.append(case("columns 1 and 2 2e-9 away from square", "c3", m, refuse=True))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[2] = 2e-9
    out.append(case("columns 0 and 2 2e-9 away from square", "c3", m, refuse=True))
    m = [2, 3.5e-9, 0, 0, 0, 3, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]  # dot 7e-9 over the limit 6e-9
    out.append(case("columns of length 2 and 3 with dot product 7e-9 (limit 6e-9)", "c3", m, refuse=True))
    for lab, idx in (("shear of column 1 by column 0 (x of column 1)", 1), ("shear of column 2 by column 0", 2), ("shear of column 2 by column 1", 6)):
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = 0.5
        out.append(case(lab, "c3", m, refuse=True))
    for lab, idx in (("negative shear of column 1 by column 0", 1), ("negative shear of column 2 by column 0", 2), ("negative shear of column 2 by column 1", 6)):
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = -0.5
        out.append(case(lab, "c3", m, refuse=True))
        m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
        m[idx] = -2e-9
        out.append(case(lab.replace("shear", "shear of -2e-9 (twice the limit)", 1) if False else lab + " of -2e-9 (twice the limit)", "c3", m, refuse=True))
    qm = axis_angle_q((1, 2, 3), 1.0)
    for lab, sc in (("mirrored x after a turn", (-1, 1, 1)), ("mirrored y after a turn", (1, -2, 1)), ("mirrored z after a turn", (1, 1, -2)), ("all three mirrored", (-1, -1, -1))):
        out.append(case(lab, "c3", trs_matrix((0, 0, 0), qm, sc), refuse=True))
    out.append(case("mirrored x, plain axes", "c3", trs_matrix((0, 0, 0), [1, 0, 0, 0], (-1, 1, 1)), refuse=True))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[3] = NAN
    out.append(case("translation not a number", "c3", m, refuse=True))
    m = trs_matrix((0, 0, 0), [1, 0, 0, 0], (1, 1, 1))
    m[5] = INF
    out.append(case("entry infinite", "c3", m, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0243 sharp edges by angle: in = angle, nverts, verts (3 each), nfaces, per face: k, indices ; want = pairs ; count = pairs
# ---------------------------------------------------------------------------------------------------------------------------------
def mesh_in(angle, verts, faces):
    inp = [angle, len(verts)] + flat(verts) + [len(faces)]
    for f in faces:
        inp.append(len(f))
        inp.extend(f)
    return inp


def face_normal(verts, f):
    s = [0.0, 0.0, 0.0]
    for i in range(1, len(f) - 1):
        c = vcross(vsub(verts[f[i]], verts[f[0]]), vsub(verts[f[i + 1]], verts[f[0]]))
        s = [s[j] + c[j] for j in range(3)]
    n = vlen(s)
    return [c / n for c in s]


def sharp_want(angle, verts, faces):
    uses = {}
    for fi, f in enumerate(faces):
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            uses.setdefault((min(a, b), max(a, b)), []).append(fi)
    res = []
    for e in sorted(uses):
        fs = uses[e]
        if len(fs) >= 3:
            res.append(e)
        elif len(fs) == 2:
            n1, n2 = face_normal(verts, faces[fs[0]]), face_normal(verts, faces[fs[1]])
            if math.atan2(vlen(vcross(n1, n2)), vdot(n1, n2)) > angle:
                res.append(e)
    return res


CUBE_V = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)]
CUBE_F = [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]
TET_V = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)]
TET_F = [[0, 2, 1], [0, 1, 3], [1, 2, 3], [0, 3, 2]]
ROOF_V = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0.5, 0, 0.5), (0.5, 1, 0.5)]
ROOF_F = [[0, 4, 5, 3], [4, 1, 2, 5]]  # two sloping quads meeting at the ridge 4-5, at 90 degrees to each other
FLAT_V = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
FLAT_F = [[0, 1, 2], [0, 2, 3]]
FANS_V = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1)]
FANS_F = [[0, 1, 2], [0, 3, 1], [0, 1, 4]]  # three triangles on the edge 0-1
BOX_OPEN_F = CUBE_F[1:]  # the cube without its bottom: its bottom edges are boundaries


def sharp_case(label, clause, angle, verts, faces):
    w = sharp_want(angle, verts, faces)
    return case(label, clause, mesh_in(angle, verts, faces), flat([list(e) for e in w]), count=len(w), tol=0)


def sharp_cases():
    out = []
    out.append(sharp_case("cube, threshold 1.4: all 12 edges are sharp (angle 90 degrees)", "c1", 1.4, CUBE_V, CUBE_F))
    out.append(sharp_case("cube, threshold 1.7: no edge", "c1", 1.7, CUBE_V, CUBE_F))
    out.append(sharp_case("tetrahedron, threshold 0.5", "c1", 0.5, TET_V, TET_F))
    out.append(sharp_case("tetrahedron, threshold 1.2 (only the edges at the right-angle corner)", "c1", 1.2, TET_V, TET_F))
    out.append(sharp_case("tetrahedron, threshold 2.0", "c1", 2.0, TET_V, TET_F))
    out.append(sharp_case("roof of two quads, threshold 1.0", "c1", 1.0, ROOF_V, ROOF_F))
    out.append(sharp_case("roof of two quads, threshold 1.2", "c1", 1.2, ROOF_V, ROOF_F))
    out.append(sharp_case("coplanar triangles, threshold 0.1", "c1", 0.1, FLAT_V, FLAT_F))
    out.append(sharp_case("coplanar triangles, threshold 0", "c1", 0.0, FLAT_V, FLAT_F))
    out.append(case("cube, threshold exactly half of pi: the 90 degree edges are not sharp", "c2", mesh_in(PI / 2, CUBE_V, CUBE_F), [], count=0, tol=0))
    out.append(sharp_case("cube, threshold just below half of pi (1.5707)", "c2", 1.5707, CUBE_V, CUBE_F))
    out.append(sharp_case("cube, threshold 1e-9 below half of pi: the 90 degree edges are sharp", "c2", PI / 2 - 1e-9, CUBE_V, CUBE_F))
    out.append(case("cube, threshold 1e-9 above half of pi: no edge is sharp", "c2", mesh_in(PI / 2 + 1e-9, CUBE_V, CUBE_F), [], count=0, tol=0))
    out.append(case("a face whose normal has length 1.05e-12 (side 1.0247e-6) is accepted", "c3", mesh_in(0.5, [(0, 0, 0), (1.0246950765959598e-6, 0, 0), (0, 1.0246950765959598e-6, 0)], [[0, 1, 2]]), [], count=0, tol=0))
    out.append(case("a face whose normal has length 0.95e-12 (side 9.747e-7) is refused", "c3", mesh_in(0.5, [(0, 0, 0), (9.746794344808963e-7, 0, 0), (0, 9.746794344808963e-7, 0)], [[0, 1, 2]]), refuse=True))
    out.append(sharp_case("cube, threshold just above half of pi (1.5709)", "c2", 1.5709, CUBE_V, CUBE_F))
    out.append(sharp_case("cube without its bottom: the boundary edges are never sharp", "c2", 0.1, CUBE_V, BOX_OPEN_F))
    out.append(sharp_case("three triangles on one edge are sharp even at threshold pi", "c2", PI, FANS_V, FANS_F))
    out.append(sharp_case("tetrahedron, threshold pi: none", "c2", PI, TET_V, TET_F))
    out.append(sharp_case("two coplanar triangles with one wound the wrong way measure 180 degrees on the shared edge (winding is not repaired), threshold 3.0", "c2", 3.0, FLAT_V, [[0, 1, 2], [0, 3, 2]]))
    shifted = [(x + 1000.0, y - 5.0, z + 0.5) for x, y, z in TET_V]
    out.append(sharp_case("tetrahedron far from the origin", "c2", 0.5, shifted, TET_F))
    big = [(10 * x, 10 * y, 10 * z) for x, y, z in CUBE_V]
    out.append(sharp_case("cube of side 10, threshold 1.4", "c2", 1.4, big, CUBE_F))
    for lab, inp in (("threshold negative", mesh_in(-0.1, FLAT_V, FLAT_F)), ("threshold above pi", mesh_in(3.15, FLAT_V, FLAT_F)),
                     ("threshold not a number", mesh_in(NAN, FLAT_V, FLAT_F)), ("face of two corners", mesh_in(0.5, FLAT_V, [[0, 1]])),
                     ("vertex number out of range", mesh_in(0.5, FLAT_V, [[0, 1, 4]])), ("negative vertex number", mesh_in(0.5, FLAT_V, [[0, 1, -1]])),
                     ("face with equal corners", mesh_in(0.5, FLAT_V, [[0, 1, 1]])), ("face of collinear corners", mesh_in(0.5, [(0, 0, 0), (1, 0, 0), (2, 0, 0)], [[0, 1, 2]])),
                     ("vertex not a number", mesh_in(0.5, [(0, 0, 0), (1, 0, 0), (NAN, 1, 0)], [[0, 1, 2]])), ("vertex infinite", mesh_in(0.5, [(0, 0, 0), (1, 0, 0), (0, INF, 0)], [[0, 1, 2]]))):
        out.append(case(lab, "c3", inp, refuse=True))
    out.append(case("an empty mesh gives no edges", "c3", [0.5, 0, 0], [], count=0, tol=0))
    out.append(case("a face whose normal has length 4e-12 (side 2e-6) is accepted", "c3", mesh_in(0.5, [(0, 0, 0), (2e-6, 0, 0), (0, 2e-6, 0)], [[0, 1, 2]]), [], count=0, tol=0))
    out.append(case("a face whose normal has length exactly 1e-12 (side 1e-6) is refused", "c3", mesh_in(0.5, [(0, 0, 0), (1e-6, 0, 0), (0, 1e-6, 0)], [[0, 1, 2]]), refuse=True))
    out.append(case("a face whose normal has length 2.5e-13 (side 5e-7) is refused", "c3", mesh_in(0.5, [(0, 0, 0), (5e-7, 0, 0), (0, 5e-7, 0)], [[0, 1, 2]]), refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0254 stroke subdivide: in = cuts, closed, points (3 each) ; want = points ; count = points
# ---------------------------------------------------------------------------------------------------------------------------------
def sub_want(cuts, closed, pts):
    n = len(pts)
    segs = n if closed else n - 1
    res = []
    for i in range(segs):
        a, b = pts[i], pts[(i + 1) % n]
        res.append([float(Fr(c)) for c in a])
        for k in range(1, cuts + 1):
            t = Fr(k, cuts + 1)
            res.append([float(Fr(a[j]) + (Fr(b[j]) - Fr(a[j])) * t) for j in range(3)])
    if not closed:
        res.append([float(c) for c in pts[-1]])
    return res


def sub_case(label, clause, cuts, closed, pts):
    w = sub_want(cuts, closed, pts)
    expected = (len(pts) if closed else len(pts) - 1) * (cuts + 1) + (0 if closed else 1)
    assert len(w) == expected
    return case(label, clause, [cuts, int(closed)] + flat(pts), flat(w), count=len(w))


def sub_cases():
    out = []
    P2 = [(0, 0, 0), (4, 8, -12)]
    P4 = [(0, 0, 0), (1, 0, 0), (1, 2, 1), (-3, 2, 5)]
    out.append(sub_case("two points, no cuts", "c1", 0, False, P2))
    out.append(sub_case("two points, one cut (the middle)", "c1", 1, False, P2))
    out.append(sub_case("two points, three cuts", "c1", 3, False, P2))
    out.append(sub_case("four points, two cuts", "c1", 2, False, P4))
    out.append(sub_case("four points, no cuts keeps them", "c1", 0, False, P4))
    out.append(sub_case("one point stays one point", "c1", 5, False, [(1, 2, 3)]))
    out.append(sub_case("closed three points, two cuts (nine points, the first not repeated)", "c2", 2, True, [(0, 0, 0), (3, 0, 0), (0, 3, 0)]))
    out.append(sub_case("closed two points, one cut", "c2", 1, True, P2))
    out.append(sub_case("closed four points, no cuts", "c2", 0, True, P4))
    out.append(sub_case("closed four points, four cuts", "c2", 4, True, P4))
    out.append(sub_case("100 cuts are accepted", "c2", 100, False, P2))
    out.append(sub_case("fractional points", "c2", 3, False, [(0.1, 0.2, 0.3), (-0.7, 1.9, 2.5)]))
    for lab, inp in (("no points", [1, 0]), ("101 cuts", [101, 0, 0, 0, 0, 1, 1, 1]), ("negative cuts", [-1, 0, 0, 0, 0, 1, 1, 1]), ("closed single point", [1, 1, 5, 5, 5]),
                     ("point not a number", [1, 0, 0, 0, 0, NAN, 1, 1]), ("point infinite", [1, 1, 0, 0, 0, 1, INF, 1, 2, 2, 2])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0244 stroke array: in = count, relative, ox, oy, oz, points (3 each) ; want = all copies, copy after copy ; count = copies
# ---------------------------------------------------------------------------------------------------------------------------------
def arr_want(count, relative, off, pts):
    lo = [min(p[j] for p in pts) for j in range(3)]
    hi = [max(p[j] for p in pts) for j in range(3)]
    step = [Fr(off[j]) * (Fr(hi[j]) - Fr(lo[j])) if relative else Fr(off[j]) for j in range(3)]
    res = []
    for k in range(count):
        for p in pts:
            res.append([float(Fr(p[j]) + step[j] * k) for j in range(3)])
    return res


def arr_case(label, clause, count, relative, off, pts):
    return case(label, clause, [count, int(relative)] + list(off) + flat(pts), flat(arr_want(count, relative, off, pts)), count=count)


def arr_cases():
    out = []
    pts = [(0, 0, 0), (2, 1, 0), (3, 4, 5)]
    out.append(arr_case("one copy is the stroke itself", "c1", 1, False, (9, 9, 9), pts))
    out.append(arr_case("three copies with a constant offset", "c1", 3, False, (1, 0, 0), pts))
    out.append(arr_case("five copies, slanted offset", "c1", 5, False, (0.5, -1, 2), pts))
    out.append(arr_case("two copies, zero offset", "c1", 2, False, (0, 0, 0), pts))
    out.append(arr_case("a single point stroke", "c1", 4, False, (1, 2, 3), [(1, 1, 1)]))
    out.append(arr_case("relative offset 1 steps by the size of the box", "c2", 3, True, (1, 0, 0), pts))
    out.append(arr_case("relative offset on every axis", "c2", 3, True, (1.5, -0.5, 2), pts))
    out.append(arr_case("relative offset of a flat stroke is zero along the flat axis", "c2", 3, True, (1, 1, 1), [(0, 0, 0), (2, 0, 0), (2, 3, 0)]))
    out.append(arr_case("relative offset of a stroke off the origin", "c2", 2, True, (1, 1, 0), [(5, 6, 7), (7, 9, 7)]))
    out.append(arr_case("relative offset when the smallest values are not at the first point and every axis is off the origin", "c2", 3, True, (1, 0.5, 2), [(5, 6, 7), (3, 9, 4), (4, 2, 10)]))
    out.append(arr_case("1000 copies are accepted", "c2", 1000, False, (0.001, 0, 0), [(0, 0, 0)]))
    for lab, inp in (("no points", [1, 0, 0, 0, 0]), ("count 0", [0, 0, 1, 0, 0, 1, 1, 1]), ("count -2", [-2, 0, 1, 0, 0, 1, 1, 1]), ("count 1001", [1001, 0, 1, 0, 0, 1, 1, 1]),
                     ("offset not a number", [2, 0, NAN, 0, 0, 1, 1, 1]), ("offset infinite", [2, 1, 0, INF, 0, 1, 1, 1]), ("point not a number", [2, 0, 1, 0, 0, 1, NAN, 1]),
                     ("point infinite", [2, 0, 1, 0, 0, -INF, 1, 1])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0253 stroke smooth: in = factor, steps, closed, points ; want = points
# ---------------------------------------------------------------------------------------------------------------------------------
def smooth_want(factor, steps, closed, pts):
    cur = [[Fr(c) for c in p] for p in pts]
    n = len(cur)
    f = Fr(factor)
    if n >= 3:
        for _ in range(steps):
            nxt = [list(p) for p in cur]
            for i in range(n):
                if not closed and i in (0, n - 1):
                    continue
                a, b = cur[(i - 1) % n], cur[(i + 1) % n]
                for j in range(3):
                    nxt[i][j] = cur[i][j] + (((a[j] + b[j]) / 2) - cur[i][j]) * f
            cur = nxt
    return [[float(c) for c in p] for p in cur]


def smooth_case(label, clause, factor, steps, closed, pts, tol=1e-12):
    return case(label, clause, [factor, steps, int(closed)] + flat(pts), flat(smooth_want(factor, steps, closed, pts)), count=len(pts), tol=tol)


def smooth_cases():
    out = []
    zig = [(0, 0, 0), (1, 4, 0), (2, 0, 0), (3, 4, 0), (4, 0, 0)]
    out.append(smooth_case("zigzag, factor 0.5, one pass", "c1", 0.5, 1, False, zig))
    out.append(smooth_case("zigzag, factor 0.5, three passes", "c1", 0.5, 3, False, zig))
    out.append(smooth_case("zigzag, factor 1, one pass (each inner point to the neighbours' average)", "c1", 1.0, 1, False, zig))
    out.append(smooth_case("zigzag, factor 0.25, two passes", "c1", 0.25, 2, False, zig))
    out.append(smooth_case("space path, factor 0.7, four passes", "c1", 0.7, 4, False, [(0, 0, 0), (1, 2, 3), (-1, 5, 2), (4, 4, 4), (6, 0, 1), (7, 7, 7)]))
    out.append(smooth_case("three points move only the middle one", "c1", 0.5, 1, False, [(0, 0, 0), (1, 4, 2), (2, 0, 0)]))
    out.append(smooth_case("factor 0 changes nothing", "c2", 0.0, 5, False, zig))
    out.append(smooth_case("no passes change nothing", "c2", 0.5, 0, False, zig))
    out.append(smooth_case("two points are unchanged", "c2", 1.0, 3, False, [(0, 0, 0), (5, 5, 5)]))
    out.append(smooth_case("one point is unchanged", "c2", 0.5, 3, False, [(1, 2, 3)]))
    out.append(smooth_case("closed square of four, factor 0.5, one pass (all points move)", "c2", 0.5, 1, True, [(0, 0, 0), (4, 0, 0), (4, 4, 0), (0, 4, 0)]))
    out.append(smooth_case("closed five points, factor 0.8, three passes", "c2", 0.8, 3, True, [(0, 0, 0), (3, 1, 0), (4, 5, 2), (1, 6, 1), (-2, 3, 0)]))
    out.append(smooth_case("closed two points are unchanged (a single pass at factor 0.5 would move them)", "c2", 0.5, 1, True, [(0, 0, 0), (1, 1, 1)]))
    out.append(smooth_case("1000 passes are accepted", "c2", 0.5, 1000, False, zig, tol=1e-9))
    for lab, inp in (("no points", [0.5, 1, 0]), ("factor -0.1", [-0.1, 1, 0, 0, 0, 0]), ("factor 1.1", [1.1, 1, 0, 0, 0, 0]), ("factor not a number", [NAN, 1, 0, 0, 0, 0]),
                     ("steps -1", [0.5, -1, 0, 0, 0, 0]), ("steps 1001", [0.5, 1001, 0, 0, 0, 0]), ("point not a number", [0.5, 1, 0, 0, 0, 0, NAN, 0, 1, 1, 1]),
                     ("point infinite", [0.5, 1, 1, 0, 0, INF, 1, 1, 1, 2, 2])):
        out.append(case(lab, "c3", inp, refuse=True))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
# 0252 stroke simplify: in = tolerance, points ; want = kept points ; count = kept
# ---------------------------------------------------------------------------------------------------------------------------------
def seg_d2(p, a, b):
    p, a, b = [[Fr(c) for c in v] for v in (p, a, b)]
    ab = [b[j] - a[j] for j in range(3)]
    l2 = sum(c * c for c in ab)
    t = Fr(0)
    if l2 > 0:
        t = min(Fr(1), max(Fr(0), sum((p[j] - a[j]) * ab[j] for j in range(3)) / l2))
    d = [p[j] - a[j] - ab[j] * t for j in range(3)]
    return sum(c * c for c in d)


def simp_want(tol, pts):
    n = len(pts)
    keep = [False] * n
    keep[0] = keep[n - 1] = True

    def rec(lo, hi):
        if hi - lo < 2:
            return
        best, at = Fr(-1), lo
        for i in range(lo + 1, hi):
            d = seg_d2(pts[i], pts[lo], pts[hi])
            if d > best:
                best, at = d, i
        if best > Fr(tol) ** 2:
            keep[at] = True
            rec(lo, at)
            rec(at, hi)

    rec(0, n - 1)
    return [list(map(float, pts[i])) for i in range(n) if keep[i]]


def simp_case(label, clause, tol, pts):
    w = simp_want(tol, pts)
    return case(label, clause, [tol] + flat(pts), flat(w), count=len(w), tol=0)


def simp_cases():
    out = []
    out.append(simp_case("collinear points between the ends are dropped", "c1", 0.1, [(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)]))
    out.append(simp_case("a bump higher than the tolerance stays", "c1", 0.5, [(0, 0, 0), (1, 1, 0), (2, 0, 0)]))
    out.append(simp_case("a bump lower than the tolerance goes", "c1", 2.0, [(0, 0, 0), (1, 1, 0), (2, 0, 0)]))
    out.append(simp_case("a staircase keeps its corners at tolerance 0.4", "c1", 0.4, [(0, 0, 0), (1, 0.1, 0), (1.2, 1, 0), (2, 1.1, 0), (2.3, 2, 0), (3, 2.2, 0)]))
    out.append(simp_case("recursion into both halves", "c1", 0.3, [(0, 0, 0), (1, 1, 0), (2, 0.1, 0), (3, 3, 0), (4, 0, 0), (5, 0.2, 0), (6, -2, 0)]))
    out.append(simp_case("space path", "c1", 0.4, [(0, 0, 0), (1, 0.2, 0.9), (2, 0, 0), (3, 1, 1), (4, 0, 2)]))
    out.append(simp_case("tolerance 0 drops only points exactly on the chord", "c1", 0.0, [(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0.5, 0), (4, 0, 0)]))
    for lab, (xa, xm, xb) in (("tolerance 0, a middle point exactly on a chord whose end is not exactly reached by start + (end - start), -6.5 to -0.57", (-6.5, -5.0, -0.5700000000000001)),
                              ("the same with chord -8.8 to -1.73", (-8.8, -3.2, -1.73)),
                              ("the same with chord -9.9 to -0.57", (-9.9, -8.5, -0.5700000000000001))):
        out.append(simp_case(lab, "c1", 0.0, [(xa, 0.3, 0.2), (xm, 0.3, 0.2), (xb, 0.3, 0.2)]))
    out.append(simp_case("a point exactly the tolerance away is dropped (3-4-5)", "c2", 4.0, [(0, 0, 0), (3, 4, 0), (6, 0, 0)]))
    out.append(simp_case("a point just over the tolerance away is kept", "c2", 3.999, [(0, 0, 0), (3, 4, 0), (6, 0, 0)]))
    out.append(simp_case("a point at distance 4 from a slanted chord, tolerance 4", "c2", 4.0, [(0, 0, 0), (0, 4, 0), (6, 0, 0)]))
    out.append(simp_case("equally far points: the first is kept and the second is then within the tolerance of the new chord", "c2", 1.0, [(0, 0, 0), (1, 2, 0), (2, 2, 0), (3, 0, 0)]))
    out.append(simp_case("a point beyond the end of the chord is measured to the end point (not to the line, not to a point past the end), tolerance 1.5", "c2", 1.5, [(0, 0, 0), (3, 0.5, 0), (1, 0, 0)]))
    out.append(simp_case("a point beyond the start of the chord is measured to the start point (3.04 away; the end point is 5.02 away), tolerance 4", "c2", 4.0, [(1, 0, 0), (-2, 0.5, 0), (3, 0, 0)]))
    out.append(simp_case("a closed loop (first point equals the last): distance to that point, tolerance 0.5", "c2", 0.5, [(0, 0, 0), (1, 0, 0), (0, 0, 0)]))
    out.append(simp_case("the same loop at tolerance 1 drops the middle point", "c2", 1.0, [(0, 0, 0), (1, 0, 0), (0, 0, 0)]))
    out.append(simp_case("a short chord (length 0.5) with a bump of 0.2 at its middle, tolerance 0.25: measured to the segment, not the start", "c2", 0.25, [(0, 0, 0), (0.25, 0.2, 0), (0.5, 0, 0)]))
    out.append(simp_case("the same bump at tolerance 0.15 stays", "c2", 0.15, [(0, 0, 0), (0.25, 0.2, 0), (0.5, 0, 0)]))
    out.append(simp_case("two points", "c2", 5.0, [(0, 0, 0), (1, 1, 1)]))
    out.append(simp_case("one point", "c2", 5.0, [(2, 3, 4)]))
    out.append(simp_case("repeated points on a line", "c2", 0.1, [(0, 0, 0), (0, 0, 0), (0, 0, 0), (1, 0, 0)]))
    for lab, inp in (("no points", [0.5]), ("negative tolerance", [-0.1, 0, 0, 0, 1, 1, 1]), ("tolerance not a number", [NAN, 0, 0, 0, 1, 1, 1]),
                     ("tolerance infinite", [INF, 0, 0, 0, 1, 1, 1]), ("point not a number", [0.5, 0, 0, 0, NAN, 1, 1, 2, 2, 2]), ("point infinite", [0.5, 0, 0, 0, 1, 1, 1, 2, INF, 2])):
        out.append(case(lab, "c3", inp, refuse=True))
    out.append(case("tolerance 0 is accepted", "c3", [0.0, 0, 0, 0, 1, 0, 0], [0, 0, 0, 1, 0, 0], count=2, tol=0))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------
BR = "Blender"
ROWS_DEF = [
    dict(id="D8-BLENDER-CENSUS-0392", split="D8-BLENDER-SPLITB-7201", test="extra::FamCensusTwelveBooleanMath", op="boolmath", fn="BooleanMath", cases=bool_cases,
         statement="The kernel gives the logic of two true or false values by operation number (kernel BooleanMath): 0 and, 1 or, 2 not a (b ignored), 3 nand, 4 nor, 5 equal (xnor), 6 different (xor), 7 a implies b, 8 a and not b; every operation matches its truth table for all four value pairs and any other operation number is refused.",
         oracle="truth tables from arithmetic identities (a*b, max, 1-a*b, (a+b) mod 2, 1-(a-b)^2)",
         clauses=[("c1", "operations 0 to 4 (and, or, not, nand, nor) give the truth table for all four value pairs, not ignoring a and ignoring b"),
                  ("c2", "operations 5 to 8 (xnor, xor, imply, a and not b) give the truth table for all four value pairs"),
                  ("c3", "operations -1, 9 and 100 are refused")],
         rest="the field form of the node (one value per element), the socket types and defaults, the node's presence in the editor and its link validation"),
    dict(id="D8-BLENDER-CENSUS-0391", split="D8-BLENDER-SPLITB-7202", test="extra::FamCensusTwelveCompare", op="compare", fn="CompareNumbers", cases=compare_cases,
         statement="The kernel compares two numbers by operation number (kernel CompareNumbers): 0 less, 1 less or equal, 2 greater, 3 greater or equal, 4 equal when the distance is at most eps, 5 not equal when it is more than eps; the ordering operations do not use eps; a negative or non-finite eps, a non-finite operand and any other operation number are refused.",
         oracle="exact Fraction comparison of the operands and of the distance against eps",
         clauses=[("c1", "the four ordering operations give the exact answer for a below, equal to and above b, negative operands and with a large eps that does not change the ordering"),
                  ("c2", "equal and not equal at a distance exactly eps (equal), just inside and just outside eps, with eps 0 and either operand larger"),
                  ("c3", "operation 6 and -1, a not a number, an infinite operand, a negative eps for equal and for less, and an eps that is not a number or infinite are refused")],
         rest="the vector, colour, string and integer variants of the node, the angle and element-wise modes, the field form and the socket defaults"),
    dict(id="D8-BLENDER-CENSUS-0420", split="D8-BLENDER-SPLITB-7203", test="extra::FamCensusTwelveBitMath", op="bitmath", fn="BitMath", cases=bit_cases,
         statement="The kernel gives bitwise operations on 32-bit whole numbers in two's complement (kernel BitMath): 0 and, 1 or, 2 xor, 3 not a (b ignored), 4 shift a left by b places with bits that leave the word lost, 5 shift a right by b places keeping the sign; a shift count outside 0 to 31 and any other operation number are refused.",
         oracle="Python integers masked to 32 bits, floor division for the arithmetic shift",
         clauses=[("c1", "and, or, xor and not equal the masked Python results for positive, negative, extreme and zero values"),
                  ("c2", "left shifts (into the sign bit and past the top) and right shifts (negative and positive values, counts 0 and 31) equal the closed form"),
                  ("c3", "shift counts 32, -1 and 100 and operation numbers 6 and -1 are refused")],
         rest="the node's field form, the socket types and the rotate and other modes of the bit node in the reference application"),
    dict(id="D8-BLENDER-CENSUS-0401", split="D8-BLENDER-SPLITB-7204", test="extra::FamCensusTwelveAxisAngle", op="axisangle", fn="AxisAngleToRotation", cases=aa_cases,
         statement="The kernel gives the unit quaternion (w, x, y, z) of the rotation about an axis direction by an angle in radians (kernel AxisAngleToRotation): w is the cosine of half the angle and the vector part is the sine of half the angle times the unit axis, so the matrix of the result equals the Rodrigues rotation matrix; an axis of length 1e-12 or less and a non-finite axis or angle are refused.",
         oracle="half-angle closed form checked against the Rodrigues rotation matrix",
         clauses=[("c1", "the quaternion equals the closed form for the three coordinate axes, slanted and non-unit axes, angles 0, pi, 2 pi, negative and above 2 pi"),
                  ("c2", "an axis of length 2e-12 is accepted and one of 5e-13 and exactly 1e-12 is refused"),
                  ("c3", "a zero axis, a non-finite axis coordinate and a non-finite angle are refused")],
         rest="the field form, the euler-angle read-out, the socket defaults and the behaviour for the reference application's own rotation type"),
    dict(id="D8-BLENDER-CENSUS-0402", split="D8-BLENDER-SPLITB-7205", test="extra::FamCensusTwelveEulerToRotation", op="euler", fn="EulerToRotation", cases=euler_cases,
         statement="The kernel gives the unit quaternion of three turns in radians about the fixed x, y and z axes applied in that order (kernel EulerToRotation), with w not negative; the quaternion equals the one of the matrix Rz Ry Rx, and a turn that is not finite is refused.",
         oracle="rotation matrices Rz Ry Rx converted by the largest-of-four method",
         clauses=[("c1", "the quaternion equals the matrix route for no turn, quarter turns about each axis, mixed turns and a gimbal-lock pitch of 90 degrees"),
                  ("c2", "turns whose half-angle products would give a negative w come back with w not negative (the opposite sign of the same rotation)"),
                  ("c3", "a turn that is not a number or infinite is refused")],
         rest="the other turn orders, the angle units of the node and the degrees mode, and the quaternion type of the reference application"),
    dict(id="D8-BLENDER-CENSUS-0403", split="D8-BLENDER-SPLITB-7206", test="extra::FamCensusTwelveInvertRotation", op="invert", fn="InvertRotation", cases=invert_cases,
         statement="The kernel gives the opposite of a rotation (kernel InvertRotation): the quaternion is turned to unit length and its vector part changes sign; a quaternion of length 1e-12 or less or with a non-finite part is refused.",
         oracle="normalisation and sign change in plain Python",
         clauses=[("c1", "unit quaternions of several axes and angles come back conjugated"),
                  ("c2", "quaternions of length 4, 0.5 and 1e6 are turned to unit length first; length 2e-12 is accepted"),
                  ("c3", "length 5e-13, exactly 1e-12, the zero quaternion and non-finite parts are refused")],
         rest="the field form, the euler-angle read-out of the result and the node's socket types"),
    dict(id="D8-BLENDER-CENSUS-0404", split="D8-BLENDER-SPLITB-7207", test="extra::FamCensusTwelveRotateRotation", op="rotrot", fn="RotateRotation", cases=rotrot_cases,
         statement="The kernel composes two rotations (kernel RotateRotation): both quaternions are turned to unit length, in the fixed frame b is applied after a (the product b * a) and in the own frame of a the product is a * b, and the result has w not negative; a quaternion of length 1e-12 or less or with a non-finite part is refused.",
         oracle="rotation matrix products converted by the largest-of-four method",
         clauses=[("c1", "fixed-frame and own-frame results equal the matrix route for quarter turns about x and y, a general pair in both orders and the identity"),
                  ("c2", "a product with negative w is flipped, exact zero-w products take the sign that makes the first non-zero vector part positive, scaled inputs are normalised and a first input of length 2e-12 is accepted"),
                  ("c3", "a zero first, a zero second, a first of length 5e-13 and non-finite parts are refused")],
         rest="the pivot-point variant, the field form and the node's socket defaults"),
    dict(id="D8-BLENDER-CENSUS-0405", split="D8-BLENDER-SPLITB-7208", test="extra::FamCensusTwelveRotateVector", op="rotvec", fn="RotateVector", cases=rotvec_cases,
         statement="The kernel turns a vector by a rotation (kernel RotateVector): the quaternion is turned to unit length first and the vector becomes v + w t + u x t with u the vector part and t = 2 u x v, which equals the Rodrigues result for the axis and angle of the quaternion; a quaternion of length 1e-12 or less and any non-finite number are refused.",
         oracle="the Rodrigues rotation matrix applied to the vector",
         clauses=[("c1", "the result equals the Rodrigues result for a quarter turn, a half turn, slanted axes, a negative angle, a vector along the axis, the zero vector and the identity"),
                  ("c2", "scaled quaternions (length 4 and 0.01), the opposite sign of a rotation and a large vector give the same results to rounding"),
                  ("c3", "the zero quaternion, length 5e-13, a non-finite vector and a non-finite quaternion are refused")],
         rest="the inverse mode, the field form and the node's socket defaults"),
    dict(id="D8-BLENDER-CENSUS-0407", split="D8-BLENDER-SPLITB-7209", test="extra::FamCensusTwelveAlignRotation", op="align", fn="AlignRotationToVector", cases=align_cases,
         statement="The kernel gives the shortest rotation that turns a coordinate axis onto a target direction (kernel AlignRotationToVector): the unit quaternion (1 + cos, axis x target) turned to unit length, applied to the axis it gives the unit target; when 1 + cos is below 1e-9 (target against the axis) the result is a half turn about the next axis; an axis number outside 0 to 2, a target of length 1e-12 or less and a non-finite target are refused.",
         oracle="axis-angle from atan2 of the cross product and dot product, with the property that the rotation maps the axis onto the target",
         clauses=[("c1", "the quaternion equals the atan2 route for each axis onto coordinate and slanted targets, a target already on the axis (identity), scaled targets and a very short target"),
                  ("c2", "a target exactly against the axis gives the half turn about the next axis for all three axes; directions 3e-5 and 4.36e-5 from the opposite (1 + cos at 0.45 and 0.95 times the limit) give the half turn and 4.58e-5 and 5e-5 (1.05 and 1.25 times) the ordinary rotation"),
                  ("c3", "axis 3 and -1, the zero target, a target of 5e-13 and non-finite targets are refused; a target of length 2e-12 is accepted")],
         rest="the pivot axis choice, the blend factor, the second axis (up direction) constraint and the field form of the node"),
    dict(id="D8-BLENDER-CENSUS-0412", split="D8-BLENDER-SPLITB-7210", test="extra::FamCensusTwelveMultiplyMatrices", op="mul", fn="MultiplyMatrices", cases=mul_cases,
         statement="The kernel gives the product a * b of two 4x4 matrices (kernel MultiplyMatrices): matrices are 16 numbers row by row for column vectors, b is applied first and a second, the result entry (i, j) is the sum over k of a(i, k) b(k, j); a non-finite entry in either matrix is refused.",
         oracle="exact Fraction matrix products",
         clauses=[("c1", "integer products are exact in both orders (which differ), the identity on either side, a zero matrix and translate-after-scale against scale-after-translate"),
                  ("c2", "products of rotation transforms, of fractional entries and of large entries match to rounding"),
                  ("c3", "a non-finite entry in a (first, middle and last diagonal positions) or in b (positions 7 and 15) is refused")],
         rest="the field form, the matrix socket defaults and the order chosen by the editor for a chain of products"),
    dict(id="D8-BLENDER-CENSUS-0414", split="D8-BLENDER-SPLITB-7211", test="extra::FamCensusTwelveSeparateTransform", op="septransform", fn="SeparateTransform", cases=sep_cases,
         statement="The kernel splits a transform matrix made as translation * rotation * scale (kernel SeparateTransform) into the translation (last column), the scale (the lengths of the three columns of the upper block) and the rotation quaternion with w not negative; a last row other than exactly 0 0 0 1, a column length of 1e-12 or less, columns that are not square to each other (dot product above 1e-9 of the product of lengths), a mirror image and a non-finite entry are refused.",
         oracle="matrices built from known translation, quaternion and scale, whose parts are the expected values",
         clauses=[("c1", "identity, translation only, scale only and rotations of every quaternion-recovery branch (small turn, turns of 3.1 about x, y and z and of 3 about three slanted axes) give back the parts that built the matrix"),
                  ("c2", "scales 1e-6, 2e-12 and 1.05e-12 (each column) and columns at the squareness limit and at 0.95 times it, with either sign of the dot product (each pair, and with lengths 2 and 3), are accepted"),
                  ("c3", "any last row other than exactly 0 0 0 1 (errors of 1e-13 in each place), scales 0.95e-12, 5e-13, exactly 1e-12 and 0 in each column, columns beyond the squareness limit (2e-9 and 1.05 times it, each pair, and with lengths 2 and 3, also with a negative dot product), shears of either sign, mirrored transforms and non-finite entries are refused")],
         rest="the euler-angle read-out of the rotation, shear removal for nearly-square columns, mirrored transforms, the field form, and the accuracy of the rotation for columns that are square only within the 1e-9 limit (the quaternion route taken when two pivots tie is not pinned)"),
    dict(id="D8-BLENDER-CENSUS-0243", split="D8-BLENDER-SPLITB-7212", test="extra::FamCensusTwelveSharpEdgesByAngle", op="sharpangle", fn="SharpEdgesByAngle", cases=sharp_cases,
         statement="The kernel lists the edges of a mesh that are sharp for a threshold angle (kernel SharpEdgesByAngle): an edge shared by two faces is sharp when the angle between their unit face normals (from each face's winding, assumed consistent) is more than the threshold, an edge shared by three or more faces is always sharp, a boundary edge never is, each edge is listed once as a vertex pair with the smaller number first, in ascending order; a threshold outside 0 to pi or not a number, a face of fewer than 3 corners, an out-of-range vertex number, a non-finite vertex and a face with no area are refused.",
         oracle="face normals from fan triangles and atan2 dihedral angles in plain Python",
         clauses=[("c1", "cube, tetrahedron, a two-quad roof and two coplanar triangles give the edge lists at thresholds below and above their dihedral angles"),
                  ("c2", "a threshold of exactly 90 degrees leaves a cube's 90 degree edges not sharp, thresholds 1e-4 and 1e-9 either side flip them, boundary edges are never sharp, three faces on an edge are sharp at threshold pi, a wrongly wound face is not repaired, and a far-off or larger mesh gives the same list"),
                  ("c3", "a threshold of -0.1, 3.15 or not a number, a 2-corner face, a vertex number out of range or negative, repeated corners, collinear corners, non-finite vertices a normal of length exactly 1e-12 and one of 2.5e-13 are refused; an empty mesh and a face with a normal of length 4e-12 are accepted and one of 2.5e-13 refused")],
         rest="the modifier's own shading state (smooth or flat faces, auto smooth), ignoring edges already marked sharp, the angle default, mesh element selection and the result as an edge attribute"),
    dict(id="D8-BLENDER-CENSUS-0254", split="D8-BLENDER-SPLITB-7213", test="extra::FamCensusTwelveStrokeSubdivide", op="subdivide", fn="SubdivideStroke", cases=sub_cases,
         statement="The kernel adds points to a drawn stroke (kernel SubdivideStroke): every segment gets `cuts` equally spaced points strictly inside it with the old points unchanged, a closed stroke also gets them between its last and first point without repeating the first, giving (n-1)(cuts+1)+1 points for an open stroke and n(cuts+1) for a closed one; no points, a closed stroke of one point, cuts outside 0 to 100 and non-finite points are refused.",
         oracle="exact Fraction linear interpolation",
         clauses=[("c1", "open strokes of 1, 2 and 4 points with 0, 1, 2 and 3 cuts give the exact interpolated lists"),
                  ("c2", "closed strokes of 2, 3 and 4 points with 0 to 4 cuts, 100 cuts and fractional points give the exact lists"),
                  ("c3", "no points, 101 cuts, negative cuts, a closed single point and non-finite points are refused")],
         rest="the smooth (curve-following) subdivision, the per-stroke selection, thickness, strength and colour interpolation of new points and the layer and material filters"),
    dict(id="D8-BLENDER-CENSUS-0244", split="D8-BLENDER-SPLITB-7214", test="extra::FamCensusTwelveStrokeArray", op="array", fn="ArrayStroke", cases=arr_cases,
         statement="The kernel repeats a drawn stroke (kernel ArrayStroke): `count` copies are made, copy k being the stroke moved by k times the offset, where with the relative option the offset is first multiplied axis by axis by the size of the box around the stroke; count outside 1 to 1000, no points and non-finite numbers are refused.",
         oracle="exact Fraction arithmetic of the shifted points and of the bounding box",
         clauses=[("c1", "1, 2, 3, 4 and 5 copies with constant offsets, zero offset and a single point stroke match the closed form"),
                  ("c2", "relative offsets (unit, per axis, flat stroke, stroke off the origin) use the box size, and 1000 copies are accepted"),
                  ("c3", "no points, counts 0, -2 and 1001, a non-finite offset and non-finite points are refused")],
         rest="the rotation and scale per copy, the random offset, the object-offset and material options, the replace-of-material choice and the layer filters"),
    dict(id="D8-BLENDER-CENSUS-0253", split="D8-BLENDER-SPLITB-7215", test="extra::FamCensusTwelveStrokeSmooth", op="smooth", fn="SmoothStroke", cases=smooth_cases,
         statement="The kernel smooths a drawn stroke (kernel SmoothStroke): in each of `steps` passes every movable point goes the fraction `factor` of the way to the average of its two neighbours, all together from the previous pass; open strokes keep their end points, closed strokes wrap round, strokes of fewer than 3 points are unchanged; a factor outside 0 to 1, steps outside 0 to 1000, no points and non-finite points are refused.",
         oracle="exact Fraction iteration of the averaging pass",
         clauses=[("c1", "open strokes with factors 0.25, 0.5, 0.7 and 1 and 1 to 4 passes equal the exact iteration, including the three-point case"),
                  ("c2", "factor 0 and 0 passes change nothing, strokes of 1 and 2 points are unchanged, closed strokes of 2, 4 and 5 points follow the wrapped iteration and 1000 passes are accepted"),
                  ("c3", "no points, factors -0.1, 1.1 and not a number, steps -1 and 1001 and non-finite points are refused")],
         rest="smoothing of thickness, strength and UV, the per-point influence, the keep-shape option, the layer filters and the modifier's own factor curve"),
    dict(id="D8-BLENDER-CENSUS-0252", split="D8-BLENDER-SPLITB-7216", test="extra::FamCensusTwelveStrokeSimplify", op="simplify", fn="SimplifyStroke", cases=simp_cases,
         statement="The kernel reduces the points of a drawn stroke (kernel SimplifyStroke): the end points are kept, and between two kept points the point farthest from the segment joining them (the first when tied) is kept when its distance to that segment is more than the tolerance, the two halves being treated the same way, so every dropped point is within the tolerance of the kept path; a negative or non-finite tolerance, no points and non-finite points are refused.",
         oracle="recursive reduction with exact Fraction squared distances to the segment",
         clauses=[("c1", "collinear points, a bump above and below the tolerance, a staircase, a two-sided recursion, a space path and tolerance 0 give the expected kept lists"),
                  ("c2", "a point exactly the tolerance away is dropped and one just over is kept, tied points choose the first, points beyond either end of the chord are measured to the end point, closed loops measure to the repeated point, and 1 to 2 point strokes and repeated points are handled"),
                  ("c3", "no points, negative, not-a-number and infinite tolerances and non-finite points are refused; tolerance 0 is accepted")],
         rest="the fixed (every other point) mode, the sample mode with a length, the keep-shape option, thickness and strength handling and the layer filters"),
]


def fmt_case(c):
    ins = ", ".join(cd(v) for v in c["inp"])
    wnt = ", ".join(cd(v) for v in c["want"])
    return "    {%s, %s, %s, {%s}, {%s}, %d, %s}," % (cs(c["label"]), cs(c["clause"]), "true" if c["refuse"] else "false", ins, wnt, c["count"], cd(c["tol"]))


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_census12.py - do not edit; regenerate with the script.",
            "// Case tables of the census12 family; every expected value is computed by the Python oracle in the generator.",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_censustwelve_types.h"', "", "namespace fam_censustwelve {"]
    tests = ["// GENERATED by tools/xo/family_harness/gen_census12.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censustwelve_data.h through fam_censustwelve_support.h.",
             '#include "data/fam_censustwelve_data.h"', '#include "fam_censustwelve_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for rd in ROWS_DEF:
        cases = rd["cases"]()
        data.append("inline const std::vector<Case> k_%s = {" % rd["op"])
        data.extend(fmt_case(c) for c in cases)
        data.append("};")
        groups = {}
        for c in cases:
            groups[c["clause"]] = groups.get(c["clause"], 0) + 1
        assert set(groups) == set(c for c, _ in rd["clauses"]), (rd["id"], groups)
        name = rd["test"].split("::")[1]
        tests.append("D8_EXTRA_TEST(%s) {" % name)
        for cid, _ in rd["clauses"]:
            tests.append("  // clause: %s %s" % (rd["id"], cid))
            tests.append('  fam_censustwelve::Check_%s("%s", fam_censustwelve::k_%s, "%s");' % (rd["op"], rd["id"], rd["op"], cid))
        tests.append("}")
        tests.append("")
        corpus = "fam_censustwelve_tests.cpp with data/fam_censustwelve_data.h (gen_census12.py): %d cases in %d clause groups (%s) against %s" % (
            len(cases), len(groups), ", ".join("%s %d" % (c, groups[c]) for c, _ in rd["clauses"]), rd["oracle"])
        rows.append(dict(id=rd["id"], split_id=rd["split"], test=rd["test"], program="blender", op=rd["fn"], statement=rd["statement"], corpus=corpus,
                         tolerance={"class": "TOLERANCE", "threshold": "numbers within the tolerance column of each case (1e-12 to 1e-3 absolute, stated per case, most 1e-11 or tighter); lists, counts and refusals equal exactly"},
                         clauses=[dict(id=c, text=t) for c, t in rd["clauses"]], rest=rd["rest"],
                         notes="P2 census12 2026-12-30: test %s in dino8-kernel/tests/extra/fam_censustwelve_tests.cpp, tables from tools/xo/family_harness/gen_census12.py (oracle: %s); clauses %s all asserted; narrowed to the kernel function %s, remainder in open row %s" % (
                             rd["test"], rd["oracle"], ", ".join(c for c, _ in rd["clauses"]), rd["fn"], rd["split"])))
    data.append("}  // namespace fam_censustwelve")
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
        print("census12 outputs are current")
        return 0
    for p, s in outs:
        with open(p, "w") as f:
            f.write(s)
        print("wrote", os.path.relpath(p, ROOT), len(s))
    return 0


if __name__ == "__main__":
    sys.exit(main())
