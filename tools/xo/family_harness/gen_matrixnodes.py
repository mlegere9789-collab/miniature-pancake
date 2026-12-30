#!/usr/bin/env python3
"""Generator of the matrixnodes family (lane blenderflow): oracle tables, registered tests and Register edit data of 10 Blender matrix-node rows,
modelled by dino8-kernel/src/matrixnodes_sq30.cpp.

Expected values come from this script only: exact rational arithmetic (fractions.Fraction) for determinants, inverses and products of integer
or dyadic matrices, quaternion sandwich products q v q* for the rotation matrices, and rotation matrices built from known quaternions as the
inputs of the matrix-to-quaternion rows. Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_matrixnodes.py

writes dino8-kernel/tests/extra/data/fam_matrixnodes_data.h, dino8-kernel/tests/extra/fam_matrixnodes_tests.cpp and
tools/xo/family_harness/matrixnodes_rows.json. Python 3.9, standard library only."""
import json
import math
import os
import re
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
INF, NAN = float("inf"), float("nan")
CASES, ROWS = {}, {}
IDENT = [1.0 if i == j else 0.0 for i in range(4) for j in range(4)]


def case(row, label, group, tol, want=None, refuse=False, p=(), a=(), b=(), c=(), d=()):
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, want=list(want or []), refuse=refuse, p=list(p), a=list(a), b=list(b), c=list(c), d=list(d)))


class Rng:
    def __init__(self, seed):
        self.s = seed

    def u(self):
        self.s = (self.s * 6364136223846793005 + 1442695040888963407) % (1 << 64)
        return (self.s >> 11) / float(1 << 53)

    def r(self, lo, hi):
        return lo + (hi - lo) * self.u()

    def i(self, lo, hi):
        return lo + int(self.u() * (hi - lo + 1))


def tol_of(want, rel=1e-12):
    """Tolerance of one case: rel times the largest compared number (0 when every number is 0, which then must be exact)."""
    return rel * max([abs(x) for x in want] + [0.0])


# ---------------------------------------------------------------- exact helpers (independent of the C++ formulas)
def fmat(M):
    return [[Fraction(M[4 * i + j]) for j in range(4)] for i in range(4)]


def det_exact(M):
    A = fmat(M)
    n, det = 4, Fraction(1)
    for col in range(n):
        piv = next((r for r in range(col, n) if A[r][col] != 0), None)
        if piv is None:
            return Fraction(0)
        if piv != col:
            A[col], A[piv] = A[piv], A[col]
            det = -det
        det *= A[col][col]
        for r in range(col + 1, n):
            f = A[r][col] / A[col][col]
            A[r] = [x - f * y for x, y in zip(A[r], A[col])]
    return det


def inv_exact(M):
    A = [row + [Fraction(1 if i == j else 0) for j in range(4)] for i, row in enumerate(fmat(M))]
    for col in range(4):
        piv = next(r for r in range(col, 4) if A[r][col] != 0)
        A[col], A[piv] = A[piv], A[col]
        d = A[col][col]
        A[col] = [x / d for x in A[col]]
        for r in range(4):
            if r != col and A[r][col] != 0:
                f = A[r][col]
                A[r] = [x - f * y for x, y in zip(A[r], A[col])]
    return [float(A[i][4 + j]) for i in range(4) for j in range(4)]


def qmul(a, b):
    aw, ax, ay, az = a
    bw, bx, by, bz = b
    return (aw * bw - ax * bx - ay * by - az * bz, aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw)


def qnorm(q):
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q)


def rot_columns(q):
    """Rotation matrix (3x3, list of rows) of the quaternion q: column j is the image of the unit vector e_j under v -> q v q*."""
    q = qnorm(q)
    conj = (q[0], -q[1], -q[2], -q[3])
    cols = []
    for e in ((0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)):
        v = qmul(qmul(q, e), conj)
        cols.append(v[1:])
    return [[cols[j][i] for j in range(3)] for i in range(3)]


def trs(t, q, s):
    R = rot_columns(q)
    M = []
    for i in range(3):
        M += [R[i][0] * s[0], R[i][1] * s[1], R[i][2] * s[2], t[i]]
    return M + [0.0, 0.0, 0.0, 1.0]


def matvec_exact(M, v, w):
    F = fmat(M)
    x = [Fraction(v[0]), Fraction(v[1]), Fraction(v[2]), Fraction(w)]
    return [sum(F[i][k] * x[k] for k in range(4)) for i in range(4)]


def int_matrix(rng, lo=-5, hi=5):
    return [float(rng.i(lo, hi)) for _ in range(16)]


def by_column(M):
    return [M[4 * r + c] for c in range(4) for r in range(4)]


def transposed(M):
    return [M[4 * c + r] for r in range(4) for c in range(4)]


def seq16(k=1.0):
    return [k * (i + 1) for i in range(16)]


def stmt_common_tail():
    return "a number that is not finite anywhere in the input is refused with an exception and no result"


# ================================================================================================ rows
def gen_m0408():
    r = "M0408"
    rng = Rng(408)
    case(r, "identity", 1, 0.0, IDENT, a=IDENT)
    case(r, "the numbers 1 to 16 in column order give the transposed layout", 1, 0.0, transposed(seq16()), a=seq16())
    case(r, "a translation listed in the fourth column lands in m[3], m[7], m[11]", 1, 0.0,
         [1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7.5, 0, 0, 0, 1], a=[1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, -6, 7.5, 1])
    case(r, "a scale of 2, 3, 4 on the diagonal", 1, 0.0, [2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1], a=[2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1])
    for k in range(5):
        M = [rng.r(-100, 100) for _ in range(16)]
        case(r, "pseudo-random numbers %d" % k, 1, 0.0, transposed(M), a=M)
    case(r, "the third column alone is non-zero", 1, 0.0, [0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 4, 0], a=[0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 0, 0, 0, 0])
    case(r, "all zeros", 2, 0.0, [0.0] * 16, a=[0.0] * 16)
    case(r, "very large and very small numbers pass unchanged", 2, 0.0, transposed([1e300, -1e300, 1e-300, -1e-300] * 4), a=[1e300, -1e300, 1e-300, -1e-300] * 4)
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in (0, 15):
            M = seq16()
            M[pos] = bad
            case(r, "a number that is not finite at place %d (%d) is refused" % (pos, k), 2, 0.0, refuse=True, a=M)
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0408", op="matrixnodes::CombineMatrix", name="Combine Matrix", test="FamMatrixNodes0408", tol="exact", kind="map",
                   statement="The Combine Matrix node, modelled by matrixnodes::CombineMatrix: 16 numbers listed column after column (the four numbers of column 0 first) become a 4x4 matrix stored row-major, so the numbers 5 to 8 of the list are column 1 and a translation listed as the fourth column ends up in the translation place of the matrix; the numbers pass unchanged; a number that is not finite is refused with an exception and no result.",
                   rest="the node's 16 separate sockets and their names and order in the reference application, the field and vector-of-matrices forms, and the node wired into a graph")


def gen_m0413():
    r = "M0413"
    rng = Rng(413)
    case(r, "identity", 1, 0.0, IDENT, a=IDENT)
    case(r, "the numbers 1 to 16 in row order are listed column after column", 1, 0.0, by_column(seq16()), a=seq16())
    case(r, "a translation in m[3], m[7], m[11] is listed as the fourth column", 1, 0.0, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, -6, 7.5, 1],
         a=[1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7.5, 0, 0, 0, 1])
    case(r, "a perspective row is listed as the last number of every column", 1, 0.0, [1, 0, 0, 0.5, 0, 1, 0, 0.25, 0, 0, 1, 0.125, 0, 0, 0, 1],
         a=[1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0.5, 0.25, 0.125, 1])
    for k in range(5):
        M = [rng.r(-100, 100) for _ in range(16)]
        case(r, "pseudo-random numbers %d" % k, 1, 0.0, by_column(M), a=M)
    case(r, "all zeros", 2, 0.0, [0.0] * 16, a=[0.0] * 16)
    case(r, "very large and very small numbers pass unchanged", 2, 0.0, by_column([1e300, -1e300, 1e-300, -1e-300] * 4), a=[1e300, -1e300, 1e-300, -1e-300] * 4)
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in (0, 15):
            M = seq16()
            M[pos] = bad
            case(r, "a number that is not finite at place %d (%d) is refused" % (pos, k), 2, 0.0, refuse=True, a=M)
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0413", op="matrixnodes::SeparateMatrix", name="Separate Matrix", test="FamMatrixNodes0413", tol="exact", kind="map",
                   statement="The Separate Matrix node, modelled by matrixnodes::SeparateMatrix: a 4x4 matrix stored row-major is given as 16 numbers listed column after column (column 0 first), so the translation of a transform is the last four numbers; the numbers pass unchanged; a number that is not finite is refused with an exception and no result.",
                   rest="the node's 16 separate output sockets and their names and order in the reference application, the field and vector-of-matrices forms, and the node wired into a graph")


def gen_m0417():
    r = "M0417"
    rng = Rng(417)
    case(r, "identity", 1, 0.0, IDENT, a=IDENT)
    case(r, "the numbers 1 to 16 swap rows and columns", 1, 0.0, transposed(seq16()), a=seq16())
    case(r, "a translation in the fourth column moves to the fourth row", 1, 0.0, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, -6, 7.5, 1],
         a=[1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7.5, 0, 0, 0, 1])
    sym = [1, 2, 3, 4, 2, 5, 6, 7, 3, 6, 8, 9, 4, 7, 9, 10]
    case(r, "a symmetric matrix is unchanged", 1, 0.0, sym, a=sym)
    skew = [0, 1, 2, 3, -1, 0, 4, 5, -2, -4, 0, 6, -3, -5, -6, 0]
    case(r, "a skew-symmetric matrix changes sign", 1, 0.0, [-x for x in skew], a=skew)
    for k in range(5):
        M = [rng.r(-100, 100) for _ in range(16)]
        case(r, "pseudo-random numbers %d" % k, 1, 0.0, transposed(M), a=M)
    case(r, "all zeros", 2, 0.0, [0.0] * 16, a=[0.0] * 16)
    case(r, "very large and very small numbers pass unchanged", 2, 0.0, transposed([1e300, -1e300, 1e-300, -1e-300] * 4), a=[1e300, -1e300, 1e-300, -1e-300] * 4)
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in (3, 12):
            M = seq16()
            M[pos] = bad
            case(r, "a number that is not finite at place %d (%d) is refused" % (pos, k), 2, 0.0, refuse=True, a=M)
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0417", op="matrixnodes::TransposeMatrix", name="Transpose Matrix", test="FamMatrixNodes0417", tol="exact", kind="map",
                   statement="The Transpose Matrix node, modelled by matrixnodes::TransposeMatrix: element (row, column) of the 4x4 matrix becomes element (column, row), the numbers pass unchanged; a number that is not finite is refused with an exception and no result.",
                   rest="the field and vector-of-matrices forms of the node and the node wired into a graph")


def gen_m0410():
    r = "M0410"
    rng = Rng(410)

    def add(label, M, group=1, rel=1e-12):
        want = [float(det_exact(M))]
        case(r, label, group, abs(want[0]) * rel, want, a=M)
    add("identity", IDENT)
    add("diagonal 2, 3, 4, 5", [2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 5])
    add("a negative diagonal entry", [1, 0, 0, 0, 0, -3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1])
    add("two rows swapped changes the sign", [0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
    add("a translation does not change the determinant", [1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7, 0, 0, 0, 1])
    add("the numbers 1 to 16 (rank 2)", seq16(), group=2)
    add("two equal rows", [1, 2, 3, 4, 1, 2, 3, 4, 0, 1, 0, 2, 5, 6, 7, 8], group=2)
    add("a zero column", [1, 0, 3, 4, 5, 0, 7, 8, 9, 0, 2, 1, 3, 0, 5, 6], group=2)
    add("all zeros", [0.0] * 16, group=2)
    add("a general integer matrix", [2, -1, 0, 3, 4, 1, -2, 0, 0, 5, 1, -3, 1, 0, 2, 2])
    add("a lower-triangular integer matrix", [1, 0, 0, 0, 2, 3, 0, 0, 4, 5, 6, 0, 7, 8, 9, 10])
    add("a matrix with half-integer entries", [0.5, 1.5, -2, 0, 1, 0.25, 3, -1, 2, 2, 0.5, 1, -4, 0, 1, 0.125])
    for k in range(6):
        add("pseudo-random integer matrix %d" % k, int_matrix(rng, -6, 6))
    for k in range(3):
        M = [rng.r(-3, 3) for _ in range(16)]
        add("pseudo-random real matrix %d" % k, M)
    add("a tiny but non-zero determinant (diagonal 1e-5 four times)", [1e-5, 0, 0, 0, 0, 1e-5, 0, 0, 0, 0, 1e-5, 0, 0, 0, 0, 1e-5], group=2)
    add("a large determinant (diagonal 1e50, 1e50, 1, 1)", [1e50, 0, 0, 0, 0, 1e50, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], group=2)
    for e in (-10, -20, -40, -75):
        D = 10.0 ** e
        add("a determinant of about 1e%d is not reported as 0 (diagonal 1e%d four times)" % (4 * e, e), [D, 0, 0, 0, 0, D, 0, 0, 0, 0, D, 0, 0, 0, 0, D], group=2)
    add("a tiny negative determinant (diagonal 1e-10, 1e-10, 1e-10, -1e-10)", [1e-10, 0, 0, 0, 0, 1e-10, 0, 0, 0, 0, 1e-10, 0, 0, 0, 0, -1e-10], group=2)
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in (0, 3, 6, 12, 15):
            M = seq16()
            M[pos] = bad
            case(r, "a number that is not finite (%d) at place %d is refused" % (k, pos), 2, 0.0, refuse=True, a=M)
    case(r, "an infinite number next to zeros is refused", 2, 0.0, refuse=True, a=[INF, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
    case(r, "a determinant that overflows is refused", 2, 0.0, refuse=True, a=[1e100, 0, 0, 0, 0, 1e100, 0, 0, 0, 0, 1e100, 0, 0, 0, 0, 1e100])
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0410", op="matrixnodes::MatrixDeterminant", name="Matrix Determinant", test="FamMatrixNodes0410", tol="1e-12 relative", kind="map",
                   statement="The Matrix Determinant node, modelled by matrixnodes::MatrixDeterminant: the determinant of the 4x4 matrix (exactly 0 for integer matrices with dependent rows or columns, changing sign when two rows are swapped, unchanged by adding a translation, with no smallest magnitude below which a tiny determinant is reported as 0); a number that is not finite, or a determinant that overflows, is refused with an exception and no result.",
                   rest="the field and vector-of-matrices forms of the node and the node wired into a graph")


def gen_m0411():
    r = "M0411"
    rng = Rng(411)

    def add(label, M, group=1, rel=1e-12):
        if det_exact(M) == 0:
            want = [0.0] + IDENT
        else:
            inv = inv_exact(M)
            want = [1.0] + inv
        case(r, label, group, rel * max(abs(x) for x in want), want, a=M)
    add("identity", IDENT)
    add("diagonal 2, 4, 5, 10", [2, 0, 0, 0, 0, 4, 0, 0, 0, 0, 5, 0, 0, 0, 0, 10])
    add("a translation", [1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7, 0, 0, 0, 1])
    add("a rotation of 90 degrees about z with a translation", [0, -1, 0, 3, 1, 0, 0, 4, 0, 0, 1, 5, 0, 0, 0, 1])
    add("a general integer matrix", [2, -1, 0, 3, 4, 1, -2, 0, 0, 5, 1, -3, 1, 0, 2, 2])
    add("a lower-triangular integer matrix", [1, 0, 0, 0, 2, 3, 0, 0, 4, 5, 6, 0, 7, 8, 9, 10])
    add("a perspective matrix", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0.5, 1])
    add("a matrix with half-integer entries", [0.5, 1.5, -2, 0, 1, 0.25, 3, -1, 2, 2, 0.5, 1, -4, 0, 1, 0.125])
    for k in range(6):
        M = int_matrix(rng, -6, 6)
        while det_exact(M) == 0:
            M = int_matrix(rng, -6, 6)
        add("pseudo-random invertible integer matrix %d" % k, M)
    for k in range(3):
        M = trs([rng.r(-5, 5) for _ in range(3)], (rng.r(0.2, 1), rng.r(-1, 1), rng.r(-1, 1), rng.r(-1, 1)), [rng.r(0.5, 3) for _ in range(3)])
        add("a rotation, scale and translation %d" % k, M)
    add("the numbers 1 to 16 (no inverse)", seq16(), group=2)
    add("two equal rows (no inverse)", [1, 2, 3, 4, 1, 2, 3, 4, 0, 1, 0, 2, 5, 6, 7, 8], group=2)
    add("a zero column (no inverse)", [1, 0, 3, 4, 5, 0, 7, 8, 9, 0, 2, 1, 3, 0, 5, 6], group=2)
    add("a zero row (no inverse)", [1, 2, 3, 4, 0, 0, 0, 0, 5, 6, 7, 8, 9, 10, 11, 12], group=2)
    add("all zeros (no inverse)", [0.0] * 16, group=2)
    add("a scale of zero on one axis (no inverse)", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1], group=2)
    add("a tiny but non-zero determinant is still inverted (diagonal 1e-5)", [1e-5, 0, 0, 0, 0, 1e-5, 0, 0, 0, 0, 1e-5, 0, 0, 0, 0, 1e-5], group=2)
    add("a large determinant (diagonal 1e50, 1e50, 1, 1)", [1e50, 0, 0, 0, 0, 1e50, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], group=2)
    for e in (-10, -20, -40, -75):
        D = 10.0 ** e
        add("a determinant of about 1e%d is still inverted (diagonal 1e%d four times)" % (4 * e, e), [D, 0, 0, 0, 0, D, 0, 0, 0, 0, D, 0, 0, 0, 0, D], group=2)
    add("a tiny negative determinant is still inverted (diagonal 1e-10, 1e-10, 1e-10, -1e-10)", [1e-10, 0, 0, 0, 0, 1e-10, 0, 0, 0, 0, 1e-10, 0, 0, 0, 0, -1e-10], group=2)
    add("a tiny determinant of a dense matrix is still inverted (a general integer matrix times 1e-10)", [x * 1e-10 for x in [2, -1, 0, 3, 4, 1, -2, 0, 0, 5, 1, -3, 1, 0, 2, 2]], group=2)
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in (0, 3, 9, 12, 15):
            M = seq16()
            M[pos] = bad
            case(r, "a number that is not finite (%d) at place %d is refused" % (k, pos), 2, 0.0, refuse=True, a=M)
    case(r, "an infinite number next to zeros is refused", 2, 0.0, refuse=True, a=[INF, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
    case(r, "a determinant that overflows is refused", 2, 0.0, refuse=True, a=[1e100, 0, 0, 0, 0, 1e100, 0, 0, 0, 0, 1e100, 0, 0, 0, 0, 1e100])
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0411", op="matrixnodes::InvertMatrix", name="Invert Matrix", test="FamMatrixNodes0411", tol="1e-12 relative", kind="map",
                   statement="The Invert Matrix node, modelled by matrixnodes::InvertMatrix: the result is the flag 1 and the inverse of the 4x4 matrix when its determinant is not exactly 0 (a tiny determinant such as 1e-20 still gives an inverse), and otherwise the flag 0 and the identity matrix; a number that is not finite, and a determinant that overflows are refused with an exception and no result.",
                   rest="the reference application's own tolerance for calling a matrix singular and the values it returns for one, the field and vector-of-matrices forms, and the node wired into a graph")


def gen_vec_row(r, nid, name, op, fn, test, statement, rest, extra=None):
    """Shared by Transform Point (w ignored), Transform Direction and Project Point."""
    rng = Rng(int(nid[-4:]))

    def add(label, M, v, group=1):
        want = fn(M, v)
        case(r, label, group, tol_of(want), want, a=M, b=v)
    add("identity matrix keeps the vector", IDENT, [1.5, -2.5, 3.5])
    add("a translation", [1, 0, 0, 5, 0, 1, 0, -6, 0, 0, 1, 7, 0, 0, 0, 1], [1, 2, 3])
    add("a scale of 2, 3, 4 on the diagonal", [2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1], [1, 2, 3])
    add("a rotation of 90 degrees about z", [0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], [1, 0, 0])
    add("a rotation of 90 degrees about z with a translation", [0, -1, 0, 3, 1, 0, 0, 4, 0, 0, 1, 5, 0, 0, 0, 1], [1, 2, 3])
    add("a matrix with distinct numbers 1 to 16 (non-affine last row)", seq16(), [1, 2, 3])
    add("the zero vector with a matrix of distinct numbers", [float(i + 1) for i in range(16)], [0, 0, 0])
    add("a matrix whose first column alone is non-zero", [1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 4], [1, 10, 100])
    add("a matrix whose third column alone is non-zero", [0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 0, 4], [1, 10, 100])
    for k in range(6):
        M = [rng.r(-5, 5) for _ in range(16)]
        M[15] = rng.r(1, 3) + 5
        add("pseudo-random matrix and vector %d" % k, M, [rng.r(-10, 10) for _ in range(3)])
    if extra:
        extra(add)
    for k, bad in enumerate((NAN, INF, -INF)):
        M = seq16()
        M[5] = bad
        case(r, "a number that is not finite in the matrix (%d) is refused" % k, 2, 0.0, refuse=True, a=M, b=[1, 2, 3])
        case(r, "a number that is not finite in the vector (%d) is refused" % k, 2, 0.0, refuse=True, a=IDENT, b=[1, bad, 3])
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-" + nid, op=op, name=name, test=test, tol="1e-12 relative", kind="map", statement=statement, rest=rest)


def gen_m0416():
    def fn(M, v):
        x = matvec_exact(M, v, 1)
        return [float(x[0]), float(x[1]), float(x[2])]
    gen_vec_row("M0416", "0416", "Transform Point", "matrixnodes::TransformPoint", fn, "FamMatrixNodes0416",
                "The Transform Point node, modelled by matrixnodes::TransformPoint: the point (x, y, z) becomes the first three numbers of M * (x, y, z, 1) for the 4x4 row-major matrix M, with no division and the last row of M ignored; a number that is not finite is refused with an exception and no result.",
                "the field and vector forms of the node and the node wired into a graph")


def gen_m0415():
    def fn(M, v):
        x = matvec_exact(M, v, 0)
        return [float(x[0]), float(x[1]), float(x[2])]
    gen_vec_row("M0415", "0415", "Transform Direction", "matrixnodes::TransformDirection", fn, "FamMatrixNodes0415",
                "The Transform Direction node, modelled by matrixnodes::TransformDirection: the direction (x, y, z) becomes the first three numbers of M * (x, y, z, 0) for the 4x4 row-major matrix M, so the translation and the last row of M are ignored and the result is not normalised; a number that is not finite is refused with an exception and no result.",
                "the field and vector forms of the node, normalisation of the result and the node wired into a graph")


def gen_m0418():
    def fn(M, v):
        x = matvec_exact(M, v, 1)
        return [float(x[0] / x[3]), float(x[1] / x[3]), float(x[2] / x[3])]

    def extra(add):
        P = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0]
        add("a perspective matrix divides by z", P, [2, 4, 8], 1)
        add("a perspective matrix with a negative w flips the sign", P, [2, 4, -8], 1)
        add("a last row (0, 0, 0, 2) halves the point", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2], [2, 4, 8], 1)
        add("a last row (0, 0, 0, -4) divides by a negative number", [1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1, 0, 0, 0, -4], [2, 4, 8], 1)
        add("w close to zero but not zero is divided by", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0], [1e-10, 1e-10, 1e-10], 2)
        add("w of 1e-12 (not zero) is divided by", P, [2e-12, 3e-12, 1e-12], 2)
        add("w of 1e-100 (not zero) is divided by", P, [2e-100, 3e-100, 1e-100], 2)
        add("a negative w of -1e-12 is divided by", P, [2e-12, 3e-12, -1e-12], 2)
        add("w equal to 1 gives the same result as Transform Point", [2, 0, 0, 1, 0, 3, 0, 2, 0, 0, 4, 3, 0, 0, 0, 1], [1, 2, 3], 2)
        P2 = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0]
        case("M0418", "w equal to 0 is refused", 2, 0.0, refuse=True, a=P2, b=[1, 1, 0])
        case("M0418", "w equal to 0 from cancelling terms is refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, -3], b=[3, 1, 1])
        case("M0418", "w equal to 0 with a last row of zeros is refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0], b=[1, 2, 3])
    gen_vec_row("M0418", "0418", "Project Point", "matrixnodes::ProjectPoint", fn, "FamMatrixNodes0418",
                "The Project Point node, modelled by matrixnodes::ProjectPoint: with (x', y', z', w) = M * (x, y, z, 1) for the 4x4 row-major matrix M, the result is (x'/w, y'/w, z'/w) including a negative w, so a matrix whose last row is (0, 0, 0, 1) gives the same result as Transform Point; w equal to 0 and a number that is not finite are refused with an exception and no result.",
                "the field and vector forms of the node, the clipping of points behind the viewer and the node wired into a graph", extra)


def gen_m0409():
    r = "M0409"
    rng = Rng(409)

    def add(label, t, q, s, group=1, tol=None):
        want = trs(t, q, s)
        case(r, label, group, tol_of(want) if tol is None else tol, want, a=t, b=q, c=s)
    add("identity", [0, 0, 0], (1, 0, 0, 0), [1, 1, 1])
    add("translation only", [1, -2, 3.5], (1, 0, 0, 0), [1, 1, 1])
    add("scale only", [0, 0, 0], (1, 0, 0, 0), [2, 3, 4])
    s2 = math.sqrt(0.5)
    add("a quarter turn about z", [0, 0, 0], (s2, 0, 0, s2), [1, 1, 1])
    add("a quarter turn about x", [0, 0, 0], (s2, s2, 0, 0), [1, 1, 1])
    add("a quarter turn about y", [0, 0, 0], (s2, 0, s2, 0), [1, 1, 1])
    add("a quarter turn about z with scale and translation: scale acts first", [3, 4, 5], (s2, 0, 0, s2), [2, 3, 4])
    add("a third of a turn about the diagonal (1, 1, 1)", [0, 0, 0], (0.5, 0.5, 0.5, 0.5), [1, 1, 1])
    add("a quaternion of length 2 is normalised", [0, 0, 0], (2, 0, 0, 2), [1, 1, 1], group=2)
    add("a quaternion of length 2 equals its unit form (identity)", [0, 0, 0], (2, 0, 0, 0), [1, 1, 1], group=2)
    add("a quaternion and its negative give the same matrix", [1, 2, 3], (-s2, 0, 0, -s2), [1, 2, 3], group=2)
    add("a half turn about x (w = 0)", [0, 0, 0], (0, 1, 0, 0), [1, 1, 1], group=2)
    add("a half turn about a diagonal axis (w = 0)", [0, 0, 0], (0, 1, 1, 0), [1, 1, 1], group=2)
    add("negative scales mirror", [0, 0, 0], (1, 0, 0, 0), [-1, 2, -3], group=2)
    add("a zero scale on one axis", [1, 1, 1], (s2, 0, s2, 0), [0, 1, 1], group=2)
    add("a very small quaternion is normalised", [0, 0, 0], (1e-100, 0, 1e-100, 0), [1, 1, 1], group=2)
    add("a very large quaternion is normalised", [0, 0, 0], (1e100, 0, 0, 1e100), [1, 1, 1], group=2)
    for k in range(8):
        q = (rng.r(-1, 1), rng.r(-1, 1), rng.r(-1, 1), rng.r(-1, 1))
        add("pseudo-random translation, quaternion and scale %d" % k, [rng.r(-10, 10) for _ in range(3)], q, [rng.r(-3, 3) for _ in range(3)])
    case(r, "a quaternion of length 0 is refused", 2, 0.0, refuse=True, a=[0, 0, 0], b=[0, 0, 0, 0], c=[1, 1, 1])
    for k, bad in enumerate((NAN, INF, -INF)):
        for pos in range(4):
            qb = [1.0, 0.5, 0.25, 0.125]
            qb[pos] = bad
            case(r, "a number that is not finite (%d) at place %d of the quaternion is refused" % (k, pos), 2, 0.0, refuse=True, a=[0, 0, 0], b=qb, c=[1, 1, 1])
        for pos in range(3):
            tv, sv = [1.0, 2.0, 3.0], [1.0, 2.0, 3.0]
            tv[pos] = bad
            sv[pos] = bad
            case(r, "a number that is not finite (%d) at place %d of the translation is refused" % (k, pos), 2, 0.0, refuse=True, a=tv, b=[1, 0, 0, 0], c=[1, 1, 1])
            case(r, "a number that is not finite (%d) at place %d of the scale is refused" % (k, pos), 2, 0.0, refuse=True, a=[0, 0, 0], b=[1, 0, 0, 0], c=sv)
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0409", op="matrixnodes::CombineTransform", name="Combine Transform", test="FamMatrixNodes0409", tol="1e-12 relative", kind="map",
                   statement="The Combine Transform node, modelled by matrixnodes::CombineTransform: the 4x4 row-major matrix Translation * Rotation * Scale (the scale acts on the point first), where the rotation is the unit quaternion (w, x, y, z) given, divided by its own length first (so a quaternion and its negative, and a quaternion scaled by any positive factor, give the same matrix), a negative scale mirrors, and the last row is (0, 0, 0, 1); a quaternion of length 0 and a number that is not finite are refused with an exception and no result.",
                   rest="rotations given as Euler angles or as the reference application's rotation type, the composition order and handedness conventions of that application, the field forms and the node wired into a graph")


def canon(q):
    q = qnorm(q)
    return tuple(-x for x in q) if q[0] < 0 else q


def gen_m0406():
    r = "M0406"
    rng = Rng(406)

    def mat9(R):
        return [R[i][j] for i in range(3) for j in range(3)]

    def add(label, q, group=1, tol=None):
        R = rot_columns(q)
        want = list(canon(q))
        case(r, label, group, 1e-12 if tol is None else tol, want, a=mat9(R))
    s2 = math.sqrt(0.5)
    add("identity", (1, 0, 0, 0))
    add("a quarter turn about x", (s2, s2, 0, 0))
    add("a quarter turn about y", (s2, 0, s2, 0))
    add("a quarter turn about z", (s2, 0, 0, s2))
    add("a third of a turn about (1, 1, 1)", (0.5, 0.5, 0.5, 0.5))
    add("a turn of 1 radian about (1, 2, 2) / 3", (math.cos(0.5), math.sin(0.5) / 3, 2 * math.sin(0.5) / 3, 2 * math.sin(0.5) / 3))
    add("a turn of -1 radian about (1, 2, 2) / 3 has the same quaternion as the opposite axis", (math.cos(0.5), -math.sin(0.5) / 3, -2 * math.sin(0.5) / 3, -2 * math.sin(0.5) / 3))
    add("a turn of 2.5 radians about z: the trace is negative", (math.cos(1.25), 0, 0, math.sin(1.25)))
    add("a turn of 3 radians about x: the x branch", (math.cos(1.5), math.sin(1.5), 0, 0))
    add("a turn of 3 radians about y: the y branch", (math.cos(1.5), 0, math.sin(1.5), 0))
    add("a turn of 3 radians about z: the z branch", (math.cos(1.5), 0, 0, math.sin(1.5)))
    add("a turn of pi minus 0.1 about (1, 2, 3)", (math.cos((math.pi - 0.1) / 2), math.sin((math.pi - 0.1) / 2) * 1 / math.sqrt(14), math.sin((math.pi - 0.1) / 2) * 2 / math.sqrt(14), math.sin((math.pi - 0.1) / 2) * 3 / math.sqrt(14)))
    add("a turn of 1e-8 radian about (1, 1, 0)", (1.0, 0.5e-8 * s2, 0.5e-8 * s2, 0.0), group=2, tol=1e-12)
    add("a quaternion with negative w gives the same matrix as its negative: w is never negative", (-0.5, 0.5, -0.5, 0.5), group=2)
    add("a half turn about x: w is 0 and x is positive", (0, 1, 0, 0), group=2)
    add("a half turn about y", (0, 0, 1, 0), group=2)
    add("a half turn about z", (0, 0, 0, 1), group=2)
    for k in range(10):
        q = (rng.r(-1, 1), rng.r(-1, 1), rng.r(-1, 1), rng.r(-1, 1))
        add("pseudo-random rotation %d" % k, q)
    # half turns about axes whose matrices are exact: w is 0 and the first non-zero axis component is positive
    def half_turn(n):
        d = sum(Fraction(c) * Fraction(c) for c in n)
        nn = [Fraction(c) for c in n]
        # 2 n n^T / |n|^2 - I with exact fractions
        return [float(2 * nn[i] * nn[j] / d - (1 if i == j else 0)) for i in range(3) for j in range(3)]
    for axis in ((1, 1, 0), (1, 0, 1), (0, 1, 1), (1, -1, 0), (1, 0, -1), (0, 1, -1), (1, 1, 1), (1, 2, 2), (2, -1, 2), (1, -2, 2), (1, 2, -2), (1, -2, -2), (0, 0, 1), (0, 1, 0), (1, 0, 0)):
        nn = qnorm((0.0,) + tuple(float(c) for c in axis))
        if nn[1] < 0 or (nn[1] == 0 and (nn[2] < 0 or (nn[2] == 0 and nn[3] < 0))):
            nn = tuple(-x for x in nn)
        case(r, "a half turn about the axis %s" % (axis,), 2, 1e-12, [0.0, nn[1], nn[2], nn[3]], a=half_turn(axis))
    # rotations that are not axis-aligned, for every branch of the extraction, with every entry non-zero
    for k, q in enumerate(((0.6, 0.48, 0.64, 0.0), (0.1, 0.8, -0.3, 0.5), (0.1, -0.3, 0.8, 0.5), (0.1, 0.5, -0.3, 0.8), (0.05, 0.2, 0.3, -0.9), (0.2, 0.9, 0.1, 0.1))):
        add("dense rotation %d" % k, q)
    # every quaternion whose components are 0 or +-1 (80 of them, each rotation twice) and every half turn with components in -2..2, matrices built with exact fractions
    def exact_rot(q):
        w, x, y, z = (Fraction(c) for c in q)
        d = w * w + x * x + y * y + z * z
        R = [[w * w + x * x - y * y - z * z, 2 * (x * y - z * w), 2 * (x * z + y * w)],
             [2 * (x * y + z * w), w * w - x * x + y * y - z * z, 2 * (y * z - x * w)],
             [2 * (x * z - y * w), 2 * (y * z + x * w), w * w - x * x - y * y + z * z]]
        return [float(R[i][j] / d) for i in range(3) for j in range(3)]

    def canon_exact(q):
        n = math.sqrt(sum(c * c for c in q))
        v = [c / n for c in q]
        neg = v[0] < 0 or (v[0] == 0 and (v[1] < 0 or (v[1] == 0 and (v[2] < 0 or (v[2] == 0 and v[3] < 0)))))
        return [-c if neg else c for c in v]
    combos = [(w, x, y, z) for w in (-1, 0, 1) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) if (w, x, y, z) != (0, 0, 0, 0)]
    for q in combos:
        case(r, "the rotation of the quaternion %s with components 0 or 1 in size" % (q,), 1 if q[0] != 0 else 2, 1e-12, canon_exact(q), a=exact_rot(q))
    for q in [(0, x, y, z) for x in range(-2, 3) for y in range(-2, 3) for z in range(-2, 3) if (x, y, z) != (0, 0, 0) and max(abs(x), abs(y), abs(z)) == 2]:
        case(r, "the half turn of the quaternion %s" % (q,), 2, 1e-12, canon_exact(q), a=exact_rot(q))
    R0 = mat9(rot_columns((s2, 0, 0, s2)))
    # one defect at a time, in every row and every pair of rows
    for row in range(3):
        M = list(R0)
        M[3 * row:3 * row + 3] = [x * 1.1 for x in M[3 * row:3 * row + 3]]
        case(r, "row %d of a rotation scaled by 1.1 is refused" % row, 2, 0.0, refuse=True, a=M)
    case(r, "rows 0 and 1 not orthogonal (unit rows) are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0.6, 0.8, 0, 0, 0, 1])
    case(r, "rows 0 and 2 not orthogonal (unit rows) are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 1, 0, 0.6, 0, 0.8])
    case(r, "rows 1 and 2 not orthogonal (unit rows) are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 1, 0, 0, 0.6, 0.8])
    # a deviation of exactly the slack 1e-9 is accepted, a larger one is refused
    case(r, "rows 0 and 1 with a dot product of exactly 1e-9 are accepted", 2, 1e-9, [1.0, 0.0, 0.0, 0.0], a=[1, 1e-9, 0, 0, 1, 0, 0, 0, 1])
    case(r, "rows 0 and 2 with a dot product of exactly 1e-9 are accepted", 2, 1e-9, [1.0, 0.0, 0.0, 0.0], a=[1, 0, 0, 0, 1, 0, 1e-9, 0, 1])
    case(r, "rows 1 and 2 with a dot product of exactly 1e-9 are accepted", 2, 1e-9, [1.0, 0.0, 0.0, 0.0], a=[1, 0, 0, 0, 1, 1e-9, 0, 0, 1])
    case(r, "rows 0 and 1 with a dot product of 1.5e-9 are refused", 2, 0.0, refuse=True, a=[1, 1.5e-9, 0, 0, 1, 0, 0, 0, 1])
    case(r, "rows 0 and 2 with a dot product of 1.5e-9 are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 1, 0, 1.5e-9, 0, 1])
    case(r, "rows 1 and 2 with a dot product of 1.5e-9 are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 1, 1.5e-9, 0, 0, 1])
    case(r, "rows 0 and 1 with a dot product of -1.5e-9 are refused", 2, 0.0, refuse=True, a=[1, -1.5e-9, 0, 0, 1, 0, 0, 0, 1])
    rr = Rng(4060)
    for k in range(16):
        Mq = mat9(rot_columns((rr.r(-1, 1), rr.r(-1, 1), rr.r(-1, 1), rr.r(-1, 1))))
        if k % 2:
            for row in range(3):
                if row == k % 3:
                    Mq[3 * row:3 * row + 3] = [-x for x in Mq[3 * row:3 * row + 3]]
        else:
            col = k % 3
            for rw in range(3):
                Mq[3 * rw + col] = -Mq[3 * rw + col]
        case(r, "a pseudo-random rotation with a row or a column negated %d (determinant -1) is refused" % k, 2, 0.0, refuse=True, a=Mq)
    for k in range(16):
        add("pseudo-random rotation, second series %d" % (k), (rr.r(-1, 1), rr.r(-1, 1), rr.r(-1, 1), rr.r(-1, 1)))
    # sign witnesses: for every single-index or single-product change of the usual determinant expression of a 3x3 matrix, a pseudo-random
    # orthonormal matrix (a rotation or a mirrored rotation) on which the changed expression has the wrong sign, so a wrong determinant formula shows
    expr = "r[0] * (r[4] * r[8] - r[5] * r[7]) - r[1] * (r[3] * r[8] - r[5] * r[6]) + r[2] * (r[3] * r[7] - r[4] * r[6])"
    variants = []
    for mt in re.finditer(r"r\[(\d)\]", expr):
        for dd in (-1, 1):
            v = int(mt.group(1)) + dd
            if 0 <= v <= 8:
                variants.append(expr[:mt.start(1)] + str(v) + expr[mt.end(1):])
    for mt in re.finditer(r"\*", expr):
        variants.append(expr[:mt.start()] + "+" + expr[mt.end():])
    wit = Rng(40600)
    seen = set()
    for vi, ve in enumerate(variants):
        for _ in range(4000):
            qw = (wit.r(-1, 1), wit.r(-1, 1), wit.r(-1, 1), wit.r(-1, 1))
            Mw = mat9(rot_columns(qw))
            mirrored = wit.u() < 0.5
            if mirrored:
                Mw[0:3] = [-x for x in Mw[0:3]]
            r_ = Mw
            if (eval(ve, {"r": Mw}) < 0) != mirrored:
                key = tuple(Mw)
                if key not in seen:
                    seen.add(key)
                    if mirrored:
                        case(r, "determinant sign witness %d: a mirrored rotation is refused" % vi, 2, 0.0, refuse=True, a=Mw)
                    else:
                        case(r, "determinant sign witness %d: a rotation is accepted" % vi, 2, 1e-12, list(canon(qw)), a=Mw)
                break
    # reflections with every entry non-zero: a dense rotation with one row negated
    Rd = mat9(rot_columns((0.1, 0.8, -0.3, 0.5)))
    for row in range(3):
        M = list(Rd)
        M[3 * row:3 * row + 3] = [-x for x in M[3 * row:3 * row + 3]]
        case(r, "a dense rotation with row %d negated (determinant -1) is refused" % row, 2, 0.0, refuse=True, a=M)
    for col in range(3):
        M = list(Rd)
        for rr in range(3):
            M[3 * rr + col] = -M[3 * rr + col]
        case(r, "a dense rotation with column %d negated (determinant -1) is refused" % col, 2, 0.0, refuse=True, a=M)
    # almost-rotations: the allowed deviation of R R^T from I is 1e-9
    for e, ok in ((2e-10, True), (-2e-10, True), (6e-10, False), (-6e-10, False)):
        M = [x * (1 + e) for x in R0]
        if ok:
            case(r, "a rotation scaled by 1 + (%g) is still accepted" % e, 2, 1e-9, list(canon((s2, 0, 0, s2))), a=M)
        else:
            case(r, "a rotation scaled by 1 + (%g) is refused" % e, 2, 0.0, refuse=True, a=M)
    # the slack of 1e-9 on each single entry of R R^T, the diagonal entries one row at a time and on both sides of 1
    for row in range(3):
        for e, ok in ((0.45e-9, True), (-0.45e-9, True), (0.55e-9, False), (-0.55e-9, False)):
            M = list(R0)
            M[3 * row:3 * row + 3] = [x * (1 + e) for x in M[3 * row:3 * row + 3]]
            if ok:
                case(r, "only row %d scaled by 1 + (%g): a deviation just under 1e-9 is accepted" % (row, e), 2, 1e-9, list(canon((s2, 0, 0, s2))), a=M)
            else:
                case(r, "only row %d scaled by 1 + (%g): a deviation just over 1e-9 is refused" % (row, e), 2, 0.0, refuse=True, a=M)
    for pair, (i, j) in (("0 and 1", (0, 1)), ("0 and 2", (0, 2)), ("1 and 2", (1, 2))):
        for dv, ok in ((-0.9e-9, True), (0.9e-9, True), (-1.1e-9, False), (1.1e-9, False)):
            M = [1.0, 0, 0, 0, 1.0, 0, 0, 0, 1.0]
            M[3 * i + j] = dv
            if ok:
                case(r, "rows %s with a dot product of %g are accepted" % (pair, dv), 2, 1e-9, [1.0, 0.0, 0.0, 0.0], a=M)
            else:
                case(r, "rows %s with a dot product of %g are refused" % (pair, dv), 2, 0.0, refuse=True, a=M)
    # w is exactly 0 only for a half turn: a tiny positive w with x < 0 keeps w positive and x negative
    for axis in ((-3, 1, 2), (-1, 3, 2), (-1, 2, 3), (-1, -2, -2)):
        for wv in (1e-14, 1e-13, 1e-12, 1e-11, 1e-10):
            q = (wv,) + axis
            case(r, "a near half turn with w = %g and the axis %s keeps w positive and x negative" % (wv, axis), 2, 1e-12, canon_exact(q), a=exact_rot(q))
            qn = (-wv,) + tuple(-c for c in axis)
            case(r, "the same near half turn given as the negated quaternion (w = %g, axis %s) has the same result" % (-wv, axis), 2, 1e-12, canon_exact(qn), a=exact_rot(qn))
    case(r, "a reflection (determinant -1) is refused", 2, 0.0, refuse=True, a=[1, 0, 0, 0, 1, 0, 0, 0, -1])
    case(r, "a point reflection (determinant -1) is refused", 2, 0.0, refuse=True, a=[-1, 0, 0, 0, -1, 0, 0, 0, -1])
    case(r, "a mirrored rotation is refused", 2, 0.0, refuse=True, a=[0, -1, 0, 1, 0, 0, 0, 0, -1])
    case(r, "a shear is refused", 2, 0.0, refuse=True, a=[1, 0.1, 0, 0, 1, 0, 0, 0, 1])
    case(r, "a scale of 2 is refused", 2, 0.0, refuse=True, a=[2, 0, 0, 0, 2, 0, 0, 0, 2])
    case(r, "the zero matrix is refused", 2, 0.0, refuse=True, a=[0.0] * 9)
    case(r, "two equal rows are refused", 2, 0.0, refuse=True, a=[1, 0, 0, 1, 0, 0, 0, 0, 1])
    for k, bad in enumerate((NAN, INF, -INF)):
        M = list(R0)
        M[4] = bad
        case(r, "a number that is not finite (%d) is refused" % k, 2, 0.0, refuse=True, a=M)
    ROWS[r] = dict(id="D8-BLENDER-CENSUS-0406", op="matrixnodes::RotationToQuaternion", name="Rotation to Quaternion", test="FamMatrixNodes0406", tol="1e-12 absolute", kind="map",
                   statement="The Rotation to Quaternion node, modelled by matrixnodes::RotationToQuaternion: a 3x3 rotation matrix given row-major (9 numbers) becomes the unit quaternion (w, x, y, z) with v -> q v q* turning vectors as the matrix does, with w never negative (a half turn, where w is 0, has its first non-zero axis component positive); a matrix whose rows are not orthonormal within 1e-9 (the product with its own transpose differs from the identity by more than 1e-9 in some entry), a matrix with a negative determinant and a number that is not finite are refused with an exception and no result.",
                   rest="rotations given as Euler angles, axis-angle or in the reference application's own rotation type, the sign and ordering conventions of its quaternion socket, and the node wired into a graph")


# ================================================================================================ output
def fnum(x):
    x = float(x)
    if x != x:
        return "kNaN"
    if x == INF:
        return "kInf"
    if x == -INF:
        return "-kInf"
    if x == 0.0 and math.copysign(1.0, x) < 0:
        return "-0.0"
    return repr(x)


def vec(v):
    return "{" + ",".join(fnum(x) for x in v) + "}"


GENS = [gen_m0406, gen_m0408, gen_m0409, gen_m0410, gen_m0411, gen_m0413, gen_m0415, gen_m0416, gen_m0417, gen_m0418]
CLAUSES = [{"id": "c1", "text": "the value cases of the table (closed-form, exact-arithmetic and generated inputs of several shapes) give the result of the stated model, every number of every case compared within the stated tolerance"},
           {"id": "c2", "text": "the edge cases of the table (zero and degenerate inputs, thresholds on both sides, identities, extreme magnitudes) give the stated result, and each invalid input of the table is refused with std::invalid_argument and no result"}]


def main():
    for g in GENS:
        g()
    out = ["// GENERATED by tools/xo/family_harness/gen_matrixnodes.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (exact rational arithmetic and quaternion sandwich products), not from the C++ under test.",
           "#pragma once", '#include "../fam_matrixnodes_types.h"', "", "namespace fam_matrixnodes {", ""]
    for rid in sorted(CASES):
        out.append("static const std::vector<Case> k%sc = {" % rid)
        for c in CASES[rid]:
            out.append('    {"%s", %d, %s, %s, %s, %s, %s, %s, %s, %s},' % (c["label"].replace("\\", "\\\\").replace('"', '\\"'), c["group"], fnum(c["tol"]), vec(c["p"]), vec(c["a"]),
                                                                          vec(c["b"]), vec(c["c"]), vec(c["d"]), vec(c["want"]), "true" if c["refuse"] else "false"))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_matrixnodes")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_matrixnodes_data.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_matrixnodes.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_matrixnodes_data.h through fam_matrixnodes_support.h.",
         '#include "data/fam_matrixnodes_data.h"', '#include "fam_matrixnodes_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for key in sorted(ROWS):
        row = ROWS[key]
        rid = row["id"]
        t.append("D8_EXTRA_TEST(%s) {" % row["test"])
        t.append("  const std::vector<fam_matrixnodes::Case>& cases = fam_matrixnodes::k%sc;" % key)
        for cl in ("c1", "c2"):
            t.append("  // clause: %s %s" % (rid, cl))
            t.append('  fam_matrixnodes::CheckGroup("%s", cases, fam_matrixnodes::Run%s, %d);' % (rid, key, 1 if cl == "c1" else 2))
        t.append("}")
        t.append("")
        cs = CASES[key]
        n1 = sum(1 for c in cs if c["group"] == 1)
        nref = sum(1 for c in cs if c["refuse"])
        labels = "; ".join(c["label"] for c in cs)
        tol = row["tol"]
        rows.append(dict(id=rid, key=key, test="extra::" + row["test"], op=row["op"], name=row["name"], split_id=None, statement=row["statement"],
                         corpus="%d value cases and %d edge cases (%d of them invalid inputs that must be refused) generated by tools/xo/family_harness/gen_matrixnodes.py in pure Python (exact rational arithmetic, quaternion sandwich products): %s" % (n1, len(cs) - n1, nref, labels),
                         tolerance=({"class": "EXACT", "threshold": "every compared number equal"} if tol == "exact" else {"class": "TOLERANCE", "threshold": "%s of the largest compared number of the case" % tol if "relative" in tol else tol}),
                         rest=row["rest"], kind=row["kind"], clauses=CLAUSES, src="dino8-kernel/src/matrixnodes_sq30.cpp"))
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_matrixnodes_tests.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(t) + "\n")
    with open(os.path.join(HERE, "matrixnodes_rows.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(rows), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
