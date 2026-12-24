#!/usr/bin/env python3
"""Generator of the geonodes family (wave 29, lane geonodes): the oracle tables, the registered tests and the Register edit data of 26 Blender
geometry-node rows, each modelled by one function of dino8-kernel/src/geonodes_sq29.cpp.

Expected values come from this script only: closed forms (cube, octahedron, tetrahedron, frustum, circle chords, rotation matrices) which are
asserted against a second, differently written pure-Python re-implementation of each model (written from the statement, not from the C++), and the
re-implementation's output is what the table stores. Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_geonodes.py

writes dino8-kernel/tests/extra/data/fam_geonodes_data.h, dino8-kernel/tests/extra/fam_geonodes_tests.cpp and
tools/xo/family_harness/geonodes_rows.json. Python 3.9, standard library only."""
import json
import math
import os
import random

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INF = float("inf")
PI = math.pi
CASES = {}   # row id -> list of case dicts
ROWS = {}    # row id -> row description


def case(row, label, group, tol, want=None, refuse=False, p=(), a=(), b=(), c=(), d=()):
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, want=list(want or []), refuse=refuse,
                                          p=list(p), a=list(a), b=list(b), c=list(c), d=list(d)))


# ------------------------------------------------------------------------------------------------ vectors and matrices
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a):
    n = norm(a)
    return mul(a, 1.0 / n) if n > 0 else (0.0, 0.0, 0.0)
def flat3(pts): return [x for p in pts for x in p]


def newell(V, f):
    nx = ny = nz = 0.0
    for k in range(len(f)):
        a = V[f[k]]
        b = V[f[(k + 1) % len(f)]]
        nx += (a[1] - b[1]) * (a[2] + b[2])
        ny += (a[2] - b[2]) * (a[0] + b[0])
        nz += (a[0] - b[0]) * (a[1] + b[1])
    return (nx, ny, nz)


# a 3x3 rotation Rz(z) Ry(y) Rx(x) written out entry by entry
def rot3(e):
    cx, sx, cy, sy, cz, sz = math.cos(e[0]), math.sin(e[0]), math.cos(e[1]), math.sin(e[1]), math.cos(e[2]), math.sin(e[2])
    return [[cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz],
            [cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz],
            [-sy, sx * cy, cx * cy]]


def mat(L, t):
    return [L[0][0], L[0][1], L[0][2], t[0], L[1][0], L[1][1], L[1][2], t[1], L[2][0], L[2][1], L[2][2], t[2], 0.0, 0.0, 0.0, 1.0]


def parts(m):
    return [[m[0], m[1], m[2]], [m[4], m[5], m[6]], [m[8], m[9], m[10]]], (m[3], m[7], m[11])


def mm3(A, B): return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def mv3(A, v): return tuple(sum(A[i][k] * v[k] for k in range(3)) for i in range(3))
IDENT = mat([[1, 0, 0], [0, 1, 0], [0, 0, 1]], (0, 0, 0))


def trs(t, e, s):
    R = rot3(e)
    return mat([[R[i][j] * s[j] for j in range(3)] for i in range(3)], t)


# ------------------------------------------------------------------------------------------------ meshes
def cube(o=(0.0, 0.0, 0.0), s=1.0):
    V = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)]
    V = [(o[0] + s * x, o[1] + s * y, o[2] + s * z) for x, y, z in V]
    F = [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]
    return V, F


def hull_faces(V, triples):
    F = []
    for t in triples:
        f = list(t)
        n = newell(V, f)
        c = tuple(sum(V[i][k] for i in f) / len(f) for k in range(3))
        if dot(n, c) < 0:
            f.reverse()
        F.append(f)
    return F


def tetra(s=1.0):
    V = [(s, s, s), (s, -s, -s), (-s, s, -s), (-s, -s, s)]
    return V, hull_faces(V, [(1, 2, 3), (0, 3, 2), (0, 1, 3), (0, 2, 1)])


def octa(s=1.0):
    V = [(s, 0, 0), (-s, 0, 0), (0, s, 0), (0, -s, 0), (0, 0, s), (0, 0, -s)]
    T = [(x, y, z) for x in (0, 1) for y in (2, 3) for z in (4, 5)]
    return V, hull_faces(V, T)


def grid(nx, ny):
    V = [(float(i), float(j), 0.0) for j in range(ny + 1) for i in range(nx + 1)]
    w = nx + 1
    F = [[j * w + i, j * w + i + 1, (j + 1) * w + i + 1, (j + 1) * w + i] for j in range(ny) for i in range(nx)]
    return V, F


def prism(n, r=1.0, h=1.0):
    V = [(r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), 0.0) for i in range(n)] + [(r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), h) for i in range(n)]
    F = [list(reversed(range(n))), list(range(n, 2 * n))] + [[i, (i + 1) % n, n + (i + 1) % n, n + i] for i in range(n)]
    return V, F


def house():
    V = [(0, 0, 0), (2, 0, 0), (3, 1.5, 0), (1, 2.5, 0), (-1, 1.5, 0), (3.5, -0.5, 0), (3.5, 3, 0), (1.5, 3.5, 0)]
    return V, [[0, 1, 2, 3, 4], [2, 1, 5], [3, 2, 6, 7]]


def valley(h):
    return [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (2, 0, h), (2, 1, h)], [[0, 1, 2, 3], [2, 1, 4, 5]]


def joined(m1, m2):
    return m1[0] + m2[0], m1[1] + [[c + len(m1[0]) for c in f] for f in m2[1]]


def enc(m):
    V, F = m
    return [len(V)] + flat3(V) + [len(F)] + [x for f in F for x in [len(f)] + list(f)]


def encs(ms):
    return [len(ms)] + [x for m in ms for x in enc(m)]


def summary(m):
    V, F = m
    ed = set()
    for f in F:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            ed.add((min(a, b), max(a, b)))
    area = sum(0.5 * norm(newell(V, f)) for f in F)
    vol = 0.0
    for f in F:
        for i in range(1, len(f) - 1):
            vol += dot(V[f[0]], cross(V[f[i]], V[f[i + 1]])) / 6.0
    used = [V[i] for f in F for i in f]
    if used:
        lo = [min(p[k] for p in used) for k in range(3)]
        hi = [max(p[k] for p in used) for k in range(3)]
    else:
        lo = hi = [0.0, 0.0, 0.0]
    return [len(V), len(ed), len(F), sum(len(f) for f in F), area, vol] + lo + hi


def dump(m):
    return enc(m)


BANK = [("cube", cube()), ("tetrahedron", tetra()), ("octahedron", octa()), ("grid 3x2", grid(3, 2)), ("mixed pentagon, triangle, quad", house()),
        ("two disjoint cubes", joined(cube(), cube((3, 0, 0)))), ("hexagonal prism", prism(6)), ("valley of two quads", valley(0.5)),
        ("ridge of two quads", valley(-0.75)),
        ("three quads on one edge", ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, -1, 0), (1, -1, 0), (0, 0, 1), (1, 0, 1)], [[0, 1, 2, 3], [1, 0, 4, 5], [0, 1, 7, 6]])),
        ("collinear quad", ([(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)], [[0, 1, 2, 3]])),
        ("cube with a loose vertex", (cube()[0] + [(5.0, 5.0, 5.0)], cube()[1]))]
EMPTY = ([], [])
BAD_MESHES = [("a face with two corners", ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1]])), ("a corner index past the vertices", ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 3]])),
              ("a negative corner index", ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, -1, 2]]))]


def edges_py(F):
    seen, out = {}, []
    for f in F:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            key = (min(a, b), max(a, b))
            if key not in seen:
                seen[key] = len(out)
                out.append((a, b))
    return out, seen


def users_py(F):
    ed, seen = edges_py(F)
    us = [[] for _ in ed]
    for i, f in enumerate(F):
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            us[seen[(min(a, b), max(a, b))]].append(i)
    return ed, seen, us


# ================================================================================================ rows 0027, 0185, 0183: curve index maps
def gen_0027():
    r = "D8-BLENDER-GEONODE-0027"
    for name, sizes in [("one curve of 3 points", [3]), ("curves of 2, 4, 1 and 5 points", [2, 4, 1, 5]), ("a single point curve", [1]), ("equal curves 3 x 3", [3, 3, 3])]:
        table = [(c, i) for c, s in enumerate(sizes) for i in range(s)]
        case(r, name + ": every point", 1, 0.0, [x for t in table for x in t], a=sizes, b=list(range(len(table))))
    sizes = [2, 4, 1, 5]
    total = sum(sizes)
    case(r, "points just past the last curve and negative points give -1, -1", 2, 0.0, [-1, -1] * 4, a=sizes, b=[-1, total, total + 7, -100])
    case(r, "the first and last point of every curve", 2, 0.0, [0, 0, 0, 1, 1, 0, 1, 3, 2, 0, 3, 0, 3, 4], a=sizes, b=[0, 1, 2, 5, 6, 7, 11])
    case(r, "a curve with no point is refused", 2, 0.0, refuse=True, a=[2, 0, 3], b=[0])
    case(r, "a negative size is refused", 2, 0.0, refuse=True, a=[-1], b=[0])
    case(r, "no curves at all gives -1, -1", 2, 0.0, [-1, -1], a=[], b=[0])
    ROWS[r] = dict(op="geonodes::CurveOfPoint", name="Curve of Point", test="FamGeoNodes0027", tol="exact", kind="map",
                   statement="The Curve of Point field, modelled by geonodes::CurveOfPoint: for curves of given point counts (points numbered curve after curve) it returns, for a point number, the number of its curve and the index of the point inside that curve; a point number below 0 or past the last point gives curve -1 and index -1, and a curve with fewer than 1 point is refused.",
                   rest="the field form over a whole geometry (an index input per element, the node's output sockets) and any curve data beyond point counts")


def gen_0185():
    r = "D8-BLENDER-GEONODE-0185"
    sizes = [4, 3, 5]
    starts = [0, 4, 7]
    q, want = [], []
    for c in range(3):
        for s in range(sizes[c]):
            q += [c, s]
            want += [starts[c] + s, sizes[c]]
    case(r, "point order, every sort index of every curve", 1, 0.0, want, a=sizes, c=q)
    rng = random.Random(5)
    w = [round(rng.random(), 3) for _ in range(12)]
    w[5] = w[6]  # a tie inside curve 1
    q, want = [], []
    for c in range(3):
        pts = list(range(starts[c], starts[c] + sizes[c]))
        pts.sort(key=lambda i: (w[i], i))
        for s in range(sizes[c]):
            q += [c, s]
            want += [pts[s], sizes[c]]
    case(r, "weights order the points of a curve (a tie keeps point order)", 1, 0.0, want, a=sizes, b=w, c=q)
    q, want = [], []
    for s in (-1, -2, -4, -5, -6, 4, 5, 9, 14, 100, -100):
        for c in (0, 1):
            pts = list(range(starts[c], starts[c] + sizes[c]))
            pts.sort(key=lambda i: (w[i], i))
            q += [c, s]
            want += [pts[s % sizes[c]], sizes[c]]
    case(r, "sort indices past the ends wrap, negative ones count from the end", 1, 0.0, want, a=sizes, b=w, c=q)
    # many equal weights: a sort that is not stable breaks the point order beyond the sizes that insertion sort handles
    big = [100]
    q = [x for sidx in range(100) for x in (0, sidx)]
    case(r, "100 points with equal weights keep point order", 1, 0.0, [x for sidx in range(100) for x in (sidx, 100)], a=big, b=[1.0] * 100, c=q)
    sz = [45, 50, 5]
    st = [0, 45, 95]
    rng2 = random.Random(8)
    w2 = [float(rng2.randint(0, 2)) for _ in range(100)]
    q, want = [], []
    for c in range(3):
        pts = list(range(st[c], st[c] + sz[c]))
        pts.sort(key=lambda i: (w2[i], i))
        for sidx in range(sz[c]):
            q += [c, sidx]
            want += [pts[sidx], sz[c]]
    case(r, "three curves of 45, 50 and 5 points with weights taking only three values: ties keep point order", 1, 0.0, want, a=sz, b=w2, c=q)
    case(r, "descending weights reverse the order", 1, 0.0, [2, 3, 1, 3, 0, 3], a=[3], b=[3.0, 2.0, 1.0], c=[0, 0, 0, 1, 0, 2])
    case(r, "a curve number outside the list gives -1 and 0", 2, 0.0, [-1, 0, -1, 0, -1, 0], a=sizes, c=[-1, 0, 3, 0, 99, 2])
    case(r, "weights of the wrong count are refused", 2, 0.0, refuse=True, a=sizes, b=[1.0, 2.0], c=[0, 0])
    case(r, "one weight more than the points is refused", 2, 0.0, refuse=True, a=sizes, b=[1.0] * (sum(sizes) + 1), c=[0, 0])
    case(r, "a curve with no point is refused", 2, 0.0, refuse=True, a=[3, 0], c=[0, 0])
    case(r, "a single point curve always gives its point", 2, 0.0, [0, 1, 0, 1, 0, 1], a=[1], c=[0, 0, 0, 5, 0, -3])
    ROWS[r] = dict(op="geonodes::PointsOfCurve", name="Points of Curve", test="FamGeoNodes0185", tol="exact", kind="map",
                   statement="The Points of Curve field, modelled by geonodes::PointsOfCurve: for curves of given point counts it returns, for a curve number and a sort index, the number of one of that curve's points and the curve's point count; the curve's points are ordered by the given weights (equal weights keeping point order, no weights meaning point order) and the sort index is counted modulo the point count, negative values from the end; a curve number outside the list gives point -1 and total 0, and weights not matching the point count or a curve with fewer than 1 point are refused.",
                   rest="the field form over a whole geometry, weights given as a field, and the node's other output sockets")


def gen_0183():
    r = "D8-BLENDER-GEONODE-0183"
    sizes = [4, 1, 3, 5]
    cyc = [1, 0, 1, 0]
    starts = [0, 4, 5, 8]
    total = 13

    def move(pt, off):
        for c in range(4):
            if starts[c] <= pt < starts[c] + sizes[c]:
                i = pt - starts[c] + off
                if cyc[c]:
                    return [1, starts[c] + i % sizes[c]]
                if 0 <= i < sizes[c]:
                    return [1, starts[c] + i]
                return [0, -1]
        return [0, -1]
    for name, offs in [("offsets inside the curve and small wraps", (0, 1, 2, -1, -2, 3)), ("offsets of several turns", (4, 5, 7, -4, -5, -9, 12))]:
        q, want = [], []
        for pt in range(total):
            for off in offs:
                m = move(pt, off)
                if m[0]:
                    q += [pt, off]
                    want += m
        case(r, name + " (moves that stay valid)", 1, 0.0, want, a=sizes, b=cyc, c=q)
    q, want = [], []
    for pt in range(total):
        for off in (1, 2, -1, -3, 5, -5, 9):
            m = move(pt, off)
            if not m[0]:
                q += [pt, off]
                want += m
    case(r, "moves that leave an open curve are not valid", 2, 0.0, want, a=sizes, b=cyc, c=q)
    case(r, "a point outside every curve is not valid", 2, 0.0, [0, -1, 0, -1, 0, -1], a=sizes, b=cyc, c=[-1, 0, 13, 0, 400, 1])
    case(r, "a very large offset still wraps on a cyclic curve", 2, 0.0, [1, (1 + 4000000000) % 4, 1, (3 + 4000000007) % 4], a=[4], b=[1], c=[1, 4000000000, 3, 4000000007])
    case(r, "one cyclic flag per curve is required", 2, 0.0, refuse=True, a=sizes, b=[1, 0], c=[0, 1])
    case(r, "one cyclic flag more than the curves is refused", 2, 0.0, refuse=True, a=sizes, b=cyc + [0], c=[0, 1])
    case(r, "a curve with no point is refused", 2, 0.0, refuse=True, a=[2, 0], b=[0, 0], c=[0, 1])
    ROWS[r] = dict(op="geonodes::OffsetPointInCurve", name="Offset Point in Curve", test="FamGeoNodes0183", tol="exact", kind="map",
                   statement="The Offset Point in Curve field, modelled by geonodes::OffsetPointInCurve: for curves of given point counts and cyclic flags it returns the point reached by moving a point number by an offset along its own curve, wrapping around a cyclic curve (any number of turns) and, on an open curve, reporting 'not valid' with point -1 when the move leaves the curve; a point number outside every curve is not valid, and a cyclic flag list of another length or a curve with fewer than 1 point is refused.",
                   rest="the field form (offset and index as fields), the node's value output socket and its behaviour on other geometry types")


# ================================================================================================ rows 0182, 0019, 0050, 0130, 0131, 0134, 0129, 0133: mesh index maps
def gen_0182():
    r = "D8-BLENDER-GEONODE-0182"
    fs = [3, 4, 5, 3]
    starts = [0, 3, 7, 12]
    tot = 15

    def mv(c, off):
        for f in range(4):
            if starts[f] <= c < starts[f] + fs[f]:
                return starts[f] + (c - starts[f] + off) % fs[f]
        return -1
    for name, offs in [("offsets within a turn", (0, 1, 2, -1, -2)), ("offsets of several turns", (3, 4, 5, 8, -7, -9, 101, -101))]:
        q, want = [], []
        for c in range(tot):
            for off in offs:
                q += [c, off]
                want.append(mv(c, off))
        case(r, name, 1, 0.0, want, a=fs, c=q)
    case(r, "a corner number outside the mesh gives -1", 2, 0.0, [-1, -1, -1], a=fs, c=[-1, 1, 15, 1, 90, -2])
    case(r, "a face with fewer than 3 corners is refused", 2, 0.0, refuse=True, a=[3, 2], c=[0, 1])
    case(r, "no faces gives -1", 2, 0.0, [-1], a=[], c=[0, 1])
    ROWS[r] = dict(op="geonodes::OffsetCornerInFace", name="Offset Corner in Face", test="FamGeoNodes0182", tol="exact", kind="map",
                   statement="The Offset Corner in Face field, modelled by geonodes::OffsetCornerInFace: for faces of given corner counts (corners numbered face after face) it returns the corner reached from a corner number by moving the given offset around its own face, wrapping in either direction and over any number of turns; a corner number outside the mesh gives -1 and a face with fewer than 3 corners is refused.",
                   rest="the field form over a whole mesh, the node's socket layout, and meshes with loose edges")


def mesh_cases(r, tol, fn_want, queries=None, extra=None):
    """One case per bank mesh (group 1), plus an empty mesh and each invalid mesh (group 2: the empty one gives an empty result, the others are refused)."""
    for name, m in BANK:
        kw = dict(a=enc(m))
        if queries:
            kw.update(queries(m))
        case(r, name, 1, tol, fn_want(m, kw), **kw)
    kw = dict(a=enc(EMPTY))
    if queries:
        kw.update(queries(EMPTY))
    case(r, "a mesh without faces", 2, tol, fn_want(EMPTY, kw), **kw)
    for name, m in BAD_MESHES:
        kw = dict(a=enc(m))
        if queries:
            kw.update(queries(m))
        case(r, name + " is refused", 2, tol, refuse=True, **kw)


def corners_of_edge_py(F, e, s):
    ed, seen = edges_py(F)
    if e < 0 or e >= len(ed):
        return [-1, 0]
    key = (min(ed[e]), max(ed[e]))
    cs, base = [], 0
    for f in F:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            if (min(a, b), max(a, b)) == key:
                cs.append(base + k)
        base += len(f)
    return [cs[s % len(cs)], len(cs)]


def gen_0019():
    r = "D8-BLENDER-GEONODE-0019"

    def q(m):
        ed, _ = edges_py(m[1]) if all(len(f) >= 3 and all(0 <= i < len(m[0]) for i in f) for f in m[1]) else ([], {})
        out = []
        for e in range(len(ed)):
            for s in (0, 1, -1, 2, 5):
                out += [e, s]
        out += [-1, 0, len(ed), 0, len(ed) + 9, 3]
        return dict(c=out)

    def want(m, kw):
        out = []
        cc = kw["c"]
        for i in range(0, len(cc), 2):
            out += corners_of_edge_py(m[1], cc[i], cc[i + 1])
        return out
    mesh_cases(r, 0.0, want, q)
    # closed forms: every cube edge is walked by 2 corners; a grid's boundary edges by 1; the 3-quad edge by 3
    cs = [corners_of_edge_py(cube()[1], e, 0)[1] for e in range(12)]
    assert cs == [2] * 12
    ROWS[r] = dict(op="geonodes::CornersOfEdge", name="Corners of Edge", test="FamGeoNodes0019", tol="exact", kind="map",
                   statement="The Corners of Edge field, modelled by geonodes::CornersOfEdge: edges are numbered in order of first appearance while walking the faces (corner k of a face walks its vertex k to vertex k + 1) and corners face after face; for an edge number and a sort index it returns the number of one of the corners that walk that edge, in corner order with the index counted modulo their number (negative from the end), and how many corners walk it (2 on the inside of a closed surface, 1 on a boundary, 3 on an edge shared by three faces); an edge number outside the list gives corner -1 and total 0, and a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="sorting by a weights field, the field form over a whole mesh, and edges that no face uses (loose edges)")


def gen_0050():
    r = "D8-BLENDER-GEONODE-0050"

    def q(m):
        n = sum(len(f) for f in m[1])
        return dict(c=list(range(n)) + [-1, n, n + 40])

    def want(m, kw):
        ed, seen = edges_py(m[1])
        out, base = [], 0
        cs = kw["c"]
        spans = []
        for f in m[1]:
            spans.append((base, f))
            base += len(f)
        for c in cs:
            hit = None
            for b0, f in spans:
                if b0 <= c < b0 + len(f) and c >= 0:
                    k = c - b0
                    n = len(f)
                    a, b, pv = f[k], f[(k + 1) % n], f[(k + n - 1) % n]
                    hit = [seen[(min(a, b), max(a, b))], seen[(min(pv, a), max(pv, a))]]
            out += hit if hit else [-1, -1]
        return out
    mesh_cases(r, 0.0, want, q)
    # closed form on the cube: the two edges of a corner differ and the next edge of the last corner of a face is its first edge
    ROWS[r] = dict(op="geonodes::EdgesOfCorner", name="Edges of Corner", test="FamGeoNodes0050", tol="exact", kind="map",
                   statement="The Edges of Corner field, modelled by geonodes::EdgesOfCorner: with edges numbered in order of first appearance while walking the faces and corners face after face, for a corner number it returns the number of the edge that corner walks to the next corner of its face (the last corner wrapping to the first) and the number of the edge the previous corner walks to it; a corner number outside the mesh gives -1 and -1, and a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the field form over a whole mesh and the node's socket layout")


def gen_0130():
    r = "D8-BLENDER-GEONODE-0130"

    def want(m, kw):
        ed, seen, us = users_py(m[1])
        return [len(u) for u in us]
    mesh_cases(r, 0.0, want)
    assert want(cube(), None) == [2] * 12 and want(grid(1, 1), None) == [1] * 4
    ROWS[r] = dict(op="geonodes::EdgeNeighbors", name="Edge Neighbors", test="FamGeoNodes0130", tol="exact", kind="map",
                   statement="The Edge Neighbors field, modelled by geonodes::EdgeNeighbors: for each edge (numbered in order of first appearance while walking the faces) it returns the number of face corners that walk the edge: 2 for every edge of a cube, 1 on the boundary of a grid, 3 where three faces meet, and an empty list for a mesh without faces; a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the field form over a whole mesh and the node's face-count output as defined by the reference application for non-manifold meshes")


def gen_0131():
    r = "D8-BLENDER-GEONODE-0131"

    def want(m, kw):
        ed, _ = edges_py(m[1])
        out = []
        for a, b in ed:
            out += [a, b] + list(m[0][a]) + list(m[0][b])
        return out
    mesh_cases(r, 1e-12, want)
    ROWS[r] = dict(op="geonodes::EdgeVertices", name="Edge Vertices", test="FamGeoNodes0131", tol="1e-12", kind="map",
                   statement="The Edge Vertices field, modelled by geonodes::EdgeVertices: for each edge (numbered in order of first appearance while walking the faces, oriented as first walked) it returns the numbers of its two vertices and their positions; a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the field form with positions read per edge element and edges that no face uses")


def gen_0134():
    r = "D8-BLENDER-GEONODE-0134"

    def want(m, kw):
        ed, seen, us = users_py(m[1])
        out = []
        for i, f in enumerate(m[1]):
            others = set()
            for k in range(len(f)):
                a, b = f[k], f[(k + 1) % len(f)]
                others.update(u for u in us[seen[(min(a, b), max(a, b))]] if u != i)
            out += [len(f), len(others)]
        return out
    mesh_cases(r, 0.0, want)
    assert want(cube(), None) == [4, 4] * 6 and want(grid(3, 2), None)[1] == 2
    # two faces that share two or more edges are still ONE neighbour of each other (distinct faces, not shared edges)
    tri_quad = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], [[0, 1, 2], [0, 1, 2, 3]])
    assert want(tri_quad, None) == [3, 1, 4, 1]
    case(r, "a triangle on three consecutive corners of a quad: two shared edges, one neighbour each", 1, 0.0, want(tri_quad, None), a=enc(tri_quad))
    twin = ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 2], [2, 1, 0]])
    assert want(twin, None) == [3, 1, 3, 1]
    case(r, "a triangle and its reverse: three shared edges, one neighbour each", 1, 0.0, want(twin, None), a=enc(twin))
    tri3 = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (2, 0, 0)], [[0, 1, 2], [0, 1, 2, 3], [1, 4, 2], [0, 1, 2]])
    assert want(tri3, None) == [3, 3, 4, 3, 3, 3, 3, 3]
    case(r, "four faces around a shared pair of edges: each has three distinct neighbours", 1, 0.0, want(tri3, None), a=enc(tri3))
    ROWS[r] = dict(op="geonodes::FaceNeighbors", name="Face Neighbors", test="FamGeoNodes0134", tol="exact", kind="map",
                   statement="The Face Neighbors field, modelled by geonodes::FaceNeighbors: for each face it returns its number of vertices and the number of other faces that share an edge with it (4 and 4 for every face of a cube, 2 for a corner face of a grid); a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the reference application's own definition of the face-neighbour count (shared edges versus shared vertices) and the field form over a whole mesh")


def gen_0129():
    r = "D8-BLENDER-GEONODE-0129"

    def want(m, kw):
        ed, seen, us = users_py(m[1])
        out = []
        for e, (a, b) in enumerate(ed):
            if len(us[e]) != 2:
                out += [0.0, 0.0]
                continue
            n1, n2 = unit(newell(m[0], m[1][us[e][0]])), unit(newell(m[0], m[1][us[e][1]]))
            if norm(n1) == 0 or norm(n2) == 0:
                out += [0.0, 0.0]
                continue
            ang = math.atan2(norm(cross(n1, n2)), dot(n1, n2))
            convex = dot(cross(n1, n2), sub(m[0][b], m[0][a])) > 0
            out += [ang, ang if convex else -ang]
        return out
    mesh_cases(r, 1e-11, want)
    cw = want(cube(), None)
    assert all(abs(cw[2 * i] - PI / 2) < 1e-12 and abs(cw[2 * i + 1] - PI / 2) < 1e-12 for i in range(12))
    ow = want(octa(), None)
    assert all(abs(ow[2 * i] - math.acos(1 / 3.0)) < 1e-12 and ow[2 * i + 1] > 0 for i in range(12))
    tw = want(tetra(), None)
    assert all(abs(tw[2 * i] - math.acos(-1 / 3.0)) < 1e-12 for i in range(6))
    for h in (0.5, 1.0, 2.0):
        w = want(valley(h), None)
        # the shared edge is walked by face 0 from vertex 1 to vertex 2: edge number 1
        assert abs(w[2] - math.atan(h)) < 1e-12 and abs(w[3] + math.atan(h)) < 1e-12, w
        w = want(valley(-h), None)
        assert abs(w[3] - math.atan(h)) < 1e-12, w
    deg = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (-1, 0, 0), (2, 0, 0), (2, 0, 0.5), (2, 1, 0.5)], [[0, 1, 2, 3], [1, 0, 4, 5], [2, 1, 6, 7]])
    dw = want(deg, None)
    assert dw[0:2] == [0.0, 0.0] and abs(dw[2] - math.atan(0.5)) < 1e-12 and dw[3] < 0
    case(r, "an edge shared with a face without area gives 0, 0 and the next edge is still measured", 2, 1e-11, dw, a=enc(deg))
    fold = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 1, 0), (1, 1, 0)], [[0, 1, 2, 3], [1, 0, 4, 5]])
    fw = want(fold, None)
    assert abs(fw[0] - PI) < 1e-15 and fw[1] == -fw[0]
    # three faces walk the edge 0-1: the first two (90 degrees apart, not coplanar) must still give 0 and 0
    tri_edge = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1), (1, 0, 1), (1, -1, 0), (0, -1, 0)], [[0, 1, 2, 3], [1, 0, 4, 5], [0, 1, 6, 7]])
    tw3 = want(tri_edge, None)
    assert tw3[0:2] == [0.0, 0.0]
    case(r, "three faces on one edge at 0, 90 and 180 degrees (the first two not coplanar) give 0 and 0", 2, 1e-11, tw3, a=enc(tri_edge))
    four_edge = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1), (1, 0, 1), (1, -1, 0), (0, -1, 0), (0, 0, -1), (1, 0, -1)],
                 [[0, 1, 2, 3], [1, 0, 4, 5], [0, 1, 6, 7], [1, 0, 8, 9]])
    fw4 = want(four_edge, None)
    assert fw4[0:2] == [0.0, 0.0]
    case(r, "four faces on one edge give 0 and 0", 2, 1e-11, fw4, a=enc(four_edge))
    case(r, "two faces folded flat onto each other: pi, and not convex", 2, 1e-11, fw, a=enc(fold))
    for h in (0.25, 3.0):
        V, F = valley(h)
        case(r, "valley of height %g: angle atan(h), negative (concave)" % h, 1, 1e-11, want((V, F), None), a=enc((V, F)))
    ROWS[r] = dict(op="geonodes::EdgeAngles", name="Edge Angle", test="FamGeoNodes0129", tol="1e-11", kind="map",
                   statement="The Edge Angle field, modelled by geonodes::EdgeAngles: for an edge walked by exactly two faces it returns the angle between their unit normals (Newell normals) and the same angle with a sign that is positive where the surface is convex (the first face walking the edge from a to b, positive when (n1 x n2) . (b - a) > 0): pi/2 on every edge of a cube, arccos(1/3) on the octahedron, arccos(-1/3) on the tetrahedron, atan(h) in magnitude on the two-quad ridge or valley of height h (negative for the valley); an edge walked by one face or by three, or by a face without area, gives 0 and 0, and a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="meshes whose faces are not consistently wound, the reference application's sign convention at concave edges, and the field form over a whole mesh")


def gen_0133():
    r = "D8-BLENDER-GEONODE-0133"

    def planar(m, thr):
        out = []
        for f in m[1]:
            n = unit(newell(m[0], f))
            c = tuple(sum(m[0][i][k] for i in f) / len(f) for k in range(3))
            worst = max(abs(dot(sub(m[0][i], c), n)) for i in f)
            out.append(1.0 if worst <= thr else 0.0)
        return out
    for name, m in BANK:
        if name == "valley of two quads":
            continue
        case(r, name + ", threshold 1e-6", 1, 0.0, planar(m, 1e-6), p=[1e-6], a=enc(m))
    for h in (0.01, 0.5, 2.0, 7.0):
        V = [(0, 0, 0), (1, 0, 0), (1, 1, h), (0, 1, 0)]
        exact = h / (2 * math.sqrt(2 * h * h + 4))   # largest distance of a corner from the best plane, derived by hand
        m = (V, [[0, 1, 2, 3]])
        assert abs(max(abs(dot(sub(V[i], (0.5, 0.5, h / 4)), unit(newell(V, [0, 1, 2, 3])))) for i in range(4)) - exact) < 1e-12
        for sgn, lab in ((1 + 1e-6, "just above"), (1 - 1e-6, "just below")):
            case(r, "quad with one corner lifted by %g, threshold %s the corner distance %.9g" % (h, lab, exact), 2 if sgn < 1 else 1, 0.0,
                 [0.0 if sgn < 1 else 1.0], p=[exact * sgn], a=enc(m))
            assert planar(m, exact * sgn) == [0.0 if sgn < 1 else 1.0]
    case(r, "an axis-aligned quad is planar at threshold 0 (the corner distances are exactly 0)", 2, 0.0, [1.0], p=[0.0], a=enc(grid(1, 1)))
    case(r, "a negative threshold is refused", 2, 0.0, refuse=True, p=[-1e-9], a=enc(cube()))
    case(r, "a face without area counts as planar", 2, 0.0, [1.0], p=[0.0], a=enc(([(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)], [[0, 1, 2, 3]])))
    case(r, "a mesh without faces", 2, 0.0, [], p=[0.1], a=enc(EMPTY))
    case(r, "a corner index outside the vertices is refused", 2, 0.0, refuse=True, p=[0.1], a=enc(BAD_MESHES[1][1]))
    ROWS[r] = dict(op="geonodes::FacePlanar", name="Is Face Planar", test="FamGeoNodes0133", tol="exact", kind="map",
                   statement="The Is Face Planar field, modelled by geonodes::FacePlanar: a face is planar when every corner lies within the threshold (inclusive) of the plane through the average of its corners with the face's Newell normal, so a quad with one corner lifted by h is planar exactly when the threshold is at least h / (2 sqrt(2 h^2 + 4)); a face without area counts as planar and a negative threshold, a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the reference application's own planarity measure and default threshold, and the field form over a whole mesh")


# ================================================================================================ mesh edits 0042, 0053, 0222, 0218
def delete_py(m, domain, mask):
    V, F = m
    if domain == 0:
        keepv = [not x for x in mask]
        keepf = [all(keepv[c] for c in f) for f in F]
    else:
        keepf = [not x for x in mask]
        used = set(c for f in F for c in f)
        still = set(c for f, k in zip(F, keepf) if k for c in f)
        keepv = [(i not in used) or (i in still) for i in range(len(V))]
    new = {}
    V2 = []
    for i, v in enumerate(V):
        if keepv[i]:
            new[i] = len(V2)
            V2.append(v)
    return V2, [[new[c] for c in f] for f, k in zip(F, keepf) if k]


def gen_0042():
    r = "D8-BLENDER-GEONODE-0042"

    def add(label, m, domain, sel, group=1):
        mask = [1 if i in sel else 0 for i in range(len(m[0]) if domain == 0 else len(m[1]))]
        out = delete_py(m, domain, mask)
        case(r, label, group, 1e-12, dump(out) + summary(out), p=[domain], a=enc(m), b=mask)
        return out
    o = add("cube: delete one vertex (3 faces go)", cube(), 0, {0})
    assert (len(o[0]), len(o[1])) == (7, 3)
    o = add("cube: delete two opposite vertices (all faces touch one)", cube(), 0, {0, 6})
    assert len(o[1]) == 0
    o = add("cube: delete two vertices of one edge", cube(), 0, {0, 1})
    o = add("cube: delete the top face (every vertex still used)", cube(), 1, {1})
    assert (len(o[0]), len(o[1])) == (8, 5)
    o = add("cube: delete top and bottom (no vertex is left alone)", cube(), 1, {0, 1})
    assert (len(o[0]), len(o[1])) == (8, 4)
    o = add("grid 3x2: delete a corner face (its corner vertex goes)", grid(3, 2), 1, {0})
    assert (len(o[0]), len(o[1])) == (11, 5)
    o = add("grid 3x2: delete a middle face (no vertex goes)", grid(3, 2), 1, {1})
    assert (len(o[0]), len(o[1])) == (12, 5)
    o = add("grid 2x2: delete the faces around one corner vertex", grid(2, 2), 1, {0, 1, 2})
    o = add("grid 3x2: delete an interior vertex", grid(3, 2), 0, {5})
    assert len(o[1]) == 6 - 4
    o = add("hexagonal prism: delete the side faces (the caps keep every vertex)", prism(6), 1, {2, 3, 4, 5, 6, 7})
    assert (len(o[0]), len(o[1])) == (12, 2)
    o = add("loose vertex: deleting a face keeps the unused vertex", (cube()[0] + [(5.0, 5.0, 5.0)], cube()[1]), 1, {2})
    assert len(o[0]) == 9
    o = add("loose vertex: deleting it as a vertex", (cube()[0] + [(5.0, 5.0, 5.0)], cube()[1]), 0, {8})
    assert (len(o[0]), len(o[1])) == (8, 6)
    o = add("two disjoint cubes: delete one cube's vertex", joined(cube(), cube((3, 0, 0))), 0, {9})
    o = add("mixed mesh: delete the pentagon (vertex 0 and 4 go)", house(), 1, {0})
    # group 2
    add("nothing selected leaves the mesh as it is", cube(), 1, set(), 2)
    add("every face selected leaves no vertex that a face used", cube(), 1, set(range(6)), 2)
    add("every vertex selected leaves nothing", cube(), 0, set(range(8)), 2)
    add("a mesh without faces and one loose vertex: delete it", ([(1, 2, 3)], []), 0, {0}, 2)
    case(r, "an empty selection list is refused (face domain)", 2, 0.0, refuse=True, p=[1], a=enc(cube()), b=[])
    case(r, "an empty selection list is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(cube()), b=[])
    case(r, "a mask of the wrong length is refused (face domain)", 2, 0.0, refuse=True, p=[1], a=enc(cube()), b=[1, 0])
    case(r, "a mask of the wrong length is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(cube()), b=[0] * 6)
    case(r, "a mask one longer than the faces is refused (face domain)", 2, 0.0, refuse=True, p=[1], a=enc(cube()), b=[0] * 7)
    case(r, "a mask one longer than the vertices is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(cube()), b=[0] * 9)
    case(r, "a domain other than 0 and 1 is refused", 2, 0.0, refuse=True, p=[2], a=enc(cube()), b=[0] * 6)
    case(r, "a negative domain is refused", 2, 0.0, refuse=True, p=[-1], a=enc(cube()), b=[0] * 6)
    case(r, "a corner index outside the vertices is refused", 2, 0.0, refuse=True, p=[1], a=enc(BAD_MESHES[1][1]), b=[0])
    case(r, "a corner index outside the vertices is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(BAD_MESHES[1][1]), b=[0, 0, 0])
    case(r, "a negative corner index is refused (face domain)", 2, 0.0, refuse=True, p=[1], a=enc(BAD_MESHES[2][1]), b=[0])
    case(r, "a negative corner index is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(BAD_MESHES[2][1]), b=[0, 0, 0])
    case(r, "a face with two corners is refused (face domain)", 2, 0.0, refuse=True, p=[1], a=enc(BAD_MESHES[0][1]), b=[0])
    case(r, "a face with two corners is refused (vertex domain)", 2, 0.0, refuse=True, p=[0], a=enc(BAD_MESHES[0][1]), b=[0, 0, 0])
    ROWS[r] = dict(op="geonodes::DeleteGeometry", name="Delete Geometry", test="FamGeoNodes0042", tol="1e-12", kind="mesh",
                   statement="The Delete Geometry node on a polygon mesh, modelled by geonodes::DeleteGeometry: in the vertex domain the selected vertices are removed together with every face that uses one (unselected vertices all stay, in order); in the face domain the selected faces are removed together with every vertex only they used (vertices no face used stay); the remaining vertices and faces keep their order and are renumbered, so deleting one vertex of a cube leaves 7 vertices and 3 faces and deleting the top face leaves 8 vertices and 5 faces; a selection of the wrong length, a domain other than vertex or face, a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the edge domain, curve and point-cloud geometry, the 'only faces' and 'only edges and faces' modes, and the instance and volume components")


def extrude_py(m, mask, dist):
    V, F = m
    V2 = list(V)
    F2 = [list(f) for f in F]
    sides = []
    for i, f in enumerate(F):
        if not mask[i]:
            continue
        n = unit(newell(V, f))
        cap = []
        for c in f:
            cap.append(len(V2))
            V2.append(add(V[c], mul(n, dist)))
        for k in range(len(f)):
            j = (k + 1) % len(f)
            sides.append([f[k], f[j], cap[j], cap[k]])
        F2[i] = cap
    return V2, F2 + sides


def gen_0053():
    r = "D8-BLENDER-GEONODE-0053"

    def add(label, m, sel, dist, group=1):
        mask = [1 if i in sel else 0 for i in range(len(m[1]))]
        o = extrude_py(m, mask, dist)
        case(r, label, group, 1e-12, dump(o) + summary(o), p=[dist], a=enc(m), b=mask)
        return o
    for d in (0.5, 1.0, 0.125):
        o = add("cube, every face extruded by %g" % d, cube(), set(range(6)), d)
        s = summary(o)
        assert (s[0], s[2]) == (32, 30) and abs(s[4] - (6 + 24 * d)) < 1e-12 and abs(s[5] - (1 + 6 * d)) < 1e-12 and abs(s[6] + d) < 1e-12 and abs(s[9] - 1 - d) < 1e-12, s
    o = add("cube, only the top face extruded by 2", cube(), {1}, 2.0)
    s = summary(o)
    assert (s[0], s[2]) == (12, 10) and abs(s[5] - 3.0) < 1e-12 and abs(s[4] - (6 + 4 * 2)) < 1e-12
    o = add("cube, top face pushed in by 0.25", cube(), {1}, -0.25)
    assert abs(summary(o)[5] - 0.75) < 1e-12
    o = add("cube, two opposite faces extruded by 1.5", cube(), {0, 1}, 1.5)
    assert abs(summary(o)[5] - 4.0) < 1e-12
    o = add("octahedron (triangles), every face extruded by 0.3", octa(), set(range(8)), 0.3)
    s0 = summary(octa())
    s = summary(o)
    assert (s[0], s[2]) == (6 + 24, 8 + 24)
    # the volume grows by the volume of a prism of height d over every face: area * d (each face of the octahedron has area sqrt(3)/2)
    assert abs(s[5] - (4.0 / 3.0 + 8 * (math.sqrt(3) / 2) * 0.3)) < 1e-12
    o = add("hexagonal prism, the top cap extruded by 0.5", prism(6), {1}, 0.5)
    s = summary(o)
    assert abs(s[5] - (summary(prism(6))[5] + 0.5 * (3 * math.sqrt(3) / 2))) < 1e-12
    o = add("grid 3x2, two faces extruded by 1", grid(3, 2), {0, 4}, 1.0)
    add("tilted quad: the offset is along its own unit normal", ([(0, 0, 0), (2, 0, 0), (2, 0, 2), (0, 0, 2)], [[0, 1, 2, 3]]), {0}, 3.0)
    add("mixed mesh, pentagon and quad extruded", house(), {0, 2}, 0.75)
    add("distance 0 keeps the shape but adds the vertices and sides", cube(), {1}, 0.0, 2)
    add("nothing selected leaves the mesh as it is", cube(), set(), 5.0, 2)
    add("a face without area extrudes by zero", ([(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)], [[0, 1, 2, 3]]), {0}, 1.0, 2)
    case(r, "an empty selection list is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(cube()), b=[])
    case(r, "a mask of the wrong length is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(cube()), b=[1, 0])
    case(r, "a mask one longer than the faces is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(cube()), b=[0] * 7)
    case(r, "a corner index outside the vertices is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(BAD_MESHES[1][1]), b=[1])
    case(r, "a negative corner index is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(BAD_MESHES[2][1]), b=[1])
    case(r, "a face with two corners is refused", 2, 0.0, refuse=True, p=[1.0], a=enc(BAD_MESHES[0][1]), b=[1])
    ROWS[r] = dict(op="geonodes::ExtrudeFacesIndividual", name="Extrude Mesh", test="FamGeoNodes0053", tol="1e-12", kind="mesh",
                   statement="The Extrude Mesh node in its individual-faces mode on a polygon mesh, modelled by geonodes::ExtrudeFacesIndividual: each selected face is copied along its own unit normal by the distance (negative inward) and the copy replaces the face, one outward-wound quad per edge joins the old edge to the new one, and the old vertices stay, so extruding every face of a unit cube by d gives 32 vertices, 30 faces, area 6 + 24 d and volume 1 + 6 d, and one face of area A gains the volume A d; a face without area moves by zero, and a selection of the wrong length, a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the vertex and edge domains, the region mode with its offset scale and shared-edge handling, per-element offsets, and the node's top and side selection outputs")


def gen_0222():
    r = "D8-BLENDER-GEONODE-0222"

    def sep(m, mask):
        V, F = m
        outs = []
        for want_sel in (1, 0):
            keep = [f for f, k in zip(F, mask) if bool(k) == bool(want_sel)]
            used = sorted(set(c for f in keep for c in f))
            new = {v: i for i, v in enumerate(used)}
            outs.append(([V[v] for v in used], [[new[c] for c in f] for f in keep]))
        return outs

    def add(label, m, sel, group=1):
        mask = [1 if i in sel else 0 for i in range(len(m[1]))]
        s, rst = sep(m, mask)
        case(r, label, group, 1e-12, dump(s) + dump(rst) + summary(s) + summary(rst), a=enc(m), b=mask)
        return s, rst
    s, rst = add("cube: the top face against the other five", cube(), {1})
    assert (len(s[0]), len(s[1]), len(rst[0]), len(rst[1])) == (4, 1, 8, 5)
    s, rst = add("grid 3x2: a checkerboard of faces", grid(3, 2), {0, 2, 4})
    s, rst = add("two disjoint cubes: split them apart", joined(cube(), cube((3, 0, 0))), set(range(6)))
    assert (len(s[0]), len(s[1]), len(rst[0]), len(rst[1])) == (8, 6, 8, 6)
    assert abs(summary(s)[5] - 1.0) < 1e-12 and abs(summary(rst)[5] - 1.0) < 1e-12
    s, rst = add("tetrahedron: one face", tetra(), {2})
    s, rst = add("mixed mesh: the quad", house(), {2})
    s, rst = add("octahedron: four faces on one side", octa(), {0, 1, 2, 3})
    s, rst = add("every face selected leaves the rest empty", cube(), set(range(6)), 2)
    assert len(rst[0]) == 0 and len(s[0]) == 8
    s, rst = add("no face selected leaves the selection empty", cube(), set(), 2)
    assert len(s[0]) == 0
    s, rst = add("a loose vertex belongs to neither part", (cube()[0] + [(5.0, 5.0, 5.0)], cube()[1]), {0}, 2)
    assert len(s[0]) + len(rst[0]) <= 12 and all(v != (5.0, 5.0, 5.0) for v in s[0] + rst[0])
    case(r, "an empty selection list is refused", 2, 0.0, refuse=True, a=enc(cube()), b=[])
    case(r, "a mask of the wrong length is refused", 2, 0.0, refuse=True, a=enc(cube()), b=[1, 0, 0])
    case(r, "a mask one longer than the faces is refused", 2, 0.0, refuse=True, a=enc(cube()), b=[0] * 7)
    case(r, "a face with two corners is refused", 2, 0.0, refuse=True, a=enc(BAD_MESHES[0][1]), b=[1])
    case(r, "a corner index outside the vertices is refused", 2, 0.0, refuse=True, a=enc(BAD_MESHES[1][1]), b=[1])
    case(r, "a negative corner index is refused", 2, 0.0, refuse=True, a=enc(BAD_MESHES[2][1]), b=[1])
    ROWS[r] = dict(op="geonodes::SeparateFaces", name="Separate Geometry", test="FamGeoNodes0222", tol="1e-12", kind="mesh",
                   statement="The Separate Geometry node on the face domain of a polygon mesh, modelled by geonodes::SeparateFaces: it returns the selected faces and the other faces as two meshes, each keeping only the vertices its faces use (original order) and the face order, so the two parts' face counts add up to the original's and a loose vertex belongs to neither; a selection of the wrong length, a face with fewer than 3 corners or a corner index outside the vertices is refused.",
                   rest="the point and edge domains, curve, point-cloud and instance geometry, and attribute propagation to the two outputs")


def scale_py(m, mask, factor):
    V, F = m
    sel = [i for i, k in enumerate(mask) if k]
    seen = set()
    out = list(V)
    for s in sel:
        if s in seen:
            continue
        isl, queue = set(), [s]
        while queue:   # grow the island over selected faces that share a vertex
            f = queue.pop()
            if f in isl:
                continue
            isl.add(f)
            vs = set(F[f])
            queue += [g for g in sel if g not in isl and vs & set(F[g])]
        seen |= isl
        verts = sorted(set(c for f in isl for c in F[f]))
        cen = tuple(sum(V[v][k] for v in verts) / len(verts) for k in range(3))
        for v in verts:
            out[v] = tuple(cen[k] + factor * (V[v][k] - cen[k]) for k in range(3))
    return out, F


def gen_0218():
    r = "D8-BLENDER-GEONODE-0218"

    def add(label, m, sel, factor, group=1):
        mask = [1 if i in sel else 0 for i in range(len(m[1]))]
        o = scale_py(m, mask, factor)
        case(r, label, group, 1e-12, dump(o) + summary(o), p=[factor], a=enc(m), b=mask)
        return o
    for s in (0.5, 2.0, 0.25):
        o = add("cube: the top face scaled by %g (a frustum)" % s, cube(), {1}, s)
        assert abs(summary(o)[5] - (1 + s + s * s) / 3.0) < 1e-12
    for s in (0.5, 3.0, -1.0):
        o = add("cube: every face scaled by %g about the cube's centre" % s, cube(), set(range(6)), s)
        assert abs(summary(o)[5] - s ** 3) < 1e-12 or s < 0
    o = add("grid 3x2: two faces that share an edge scale as one island", grid(3, 2), {0, 1}, 0.5)
    o = add("grid 3x2: two faces that share only a vertex scale as one island", grid(3, 2), {0, 4}, 0.5)
    o = add("grid 3x2: two separate faces scale as two islands", grid(3, 2), {0, 2}, 0.5)
    assert abs(sum(1 for a, b in zip(o[0], grid(3, 2)[0]) if a != b) - 8) == 0
    o = add("two disjoint cubes: one scaled, the other left", joined(cube(), cube((3, 0, 0))), set(range(6, 12)), 2.0)
    o = add("octahedron: two adjacent faces", octa(), {0, 1}, 1.5)
    o = add("factor 0 collapses the face to its centre", cube(), {1}, 0.0)
    # chains of selected faces: A touches B at one vertex and B touches C at another, A and C disjoint; one island whatever the face order
    def chain_mesh(order):
        n = len(order)
        V = [(float(i) * 0.9, float((i * i) % 5) * 0.7, 0.3 * (i % 4)) for i in range(2 * n + 1)]
        F = {t: [2 * t, 2 * t + 1, 2 * t + 2] for t in range(n)}      # chain face t shares vertex 2t+2 with face t+1
        return V, [F[t] for t in order]
    for order in ([0, 1, 2], [0, 2, 1], [1, 0, 2], [2, 0, 1], [1, 2, 0], [2, 1, 0]):
        m = chain_mesh(order)
        o = add("three faces in a chain, listed in the order %s: one island" % "".join("ABC"[t] for t in order), m, {0, 1, 2}, 0.5)
        assert sum(1 for a, b in zip(o[0], m[0]) if a != b) == 7
    hub = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (2, 0, 0.5), (2, -1, 0.5), (0, 2, 0.5), (-1, 2, 0.5)], [[0, 1, 2, 3], [1, 4, 5], [3, 6, 7]])
    o = add("a quad touched at two different vertices by two disjoint triangles: one island (F1, F2 touch F0 only)", hub, {0, 1, 2}, 0.5)
    for order in ([0, 1, 2, 3], [0, 3, 1, 2], [3, 0, 2, 1], [1, 3, 0, 2], [2, 0, 3, 1], [3, 2, 1, 0], [1, 0, 3, 2], [0, 2, 3, 1]):
        m = chain_mesh(order)
        o = add("four faces in a chain, listed in the order %s: one island" % "".join("ABCD"[t] for t in order), m, {0, 1, 2, 3}, 0.5)
    m = chain_mesh([0, 2, 1, 3])
    o = add("a chain of four with one middle face not selected splits into two islands", m, {0, 1, 3}, 0.5)
    o = add("factor 1 changes nothing", cube(), {1, 3}, 1.0, 2)
    o = add("nothing selected changes nothing", cube(), set(), 7.0, 2)
    o = add("mixed mesh: the pentagon and the triangle", house(), {0, 1}, 0.8, 2)
    case(r, "an empty selection list is refused", 2, 0.0, refuse=True, p=[2.0], a=enc(cube()), b=[])
    case(r, "a mask of the wrong length is refused", 2, 0.0, refuse=True, p=[2.0], a=enc(cube()), b=[1, 0])
    case(r, "a mask one longer than the faces is refused", 2, 0.0, refuse=True, p=[2.0], a=enc(cube()), b=[0] * 7)
    case(r, "a corner index outside the vertices is refused", 2, 0.0, refuse=True, p=[2.0], a=enc(BAD_MESHES[1][1]), b=[1])
    case(r, "a negative corner index is refused", 2, 0.0, refuse=True, p=[2.0], a=enc(BAD_MESHES[2][1]), b=[1])
    ROWS[r] = dict(op="geonodes::ScaleFaceIslands", name="Scale Elements", test="FamGeoNodes0218", tol="1e-12", kind="mesh",
                   statement="The Scale Elements node on the face domain of a polygon mesh, modelled by geonodes::ScaleFaceIslands: selected faces that share a vertex form an island and every vertex of an island moves to centre + factor (p - centre), the centre being the average of the island's distinct vertices (so the top face of a unit cube scaled by s gives a frustum of volume (1 + s + s^2) / 3, and the whole cube scaled by s has volume s^3), unselected faces on those vertices follow; factor 1 or no selection changes nothing and a selection of the wrong length or a corner index outside the vertices is refused.",
                   rest="the vertex and edge domains, the single-axis scaling mode with its axis input, a per-element scale field and an explicit centre input")


# ================================================================================================ curve and field nodes 0063, 0148, 0112, 0248
def fillet_py(P, closed, r, cnt):
    n = len(P)
    out = []
    for i in range(n):
        if not closed and (i == 0 or i == n - 1):
            out.append(P[i])
            continue
        p, a, b = P[i], P[(i - 1) % n], P[(i + 1) % n]
        u, w = sub(a, p), sub(b, p)
        lu, lw = norm(u), norm(w)
        if r == 0 or lu == 0 or lw == 0:
            out.append(p)
            continue
        u, w = mul(u, 1 / lu), mul(w, 1 / lw)
        cr = norm(cross(u, w))
        if cr <= 1e-9:
            out.append(p)
            continue
        theta = math.atan2(cr, dot(u, w))
        tl = min(r / math.tan(theta / 2), 0.5 * min(lu, lw))
        rr = tl * math.tan(theta / 2)
        A = add(p, mul(u, tl))
        C = add(p, mul(unit(add(u, w)), rr / math.sin(theta / 2)))
        k = unit(cross(sub(A, C), sub(add(p, mul(w, tl)), C)))
        phi = PI - theta
        for j in range(cnt + 1):   # Rodrigues rotation of A - C about the arc's axis
            t = phi * j / cnt
            v = sub(A, C)
            rv = add(add(mul(v, math.cos(t)), mul(cross(k, v), math.sin(t))), mul(k, dot(k, v) * (1 - math.cos(t))))
            out.append(add(C, rv))
    return out


def length(P, closed=False):
    s = sum(norm(sub(P[i + 1], P[i])) for i in range(len(P) - 1))
    return s + (norm(sub(P[0], P[-1])) if closed else 0.0)


def gen_0063():
    r = "D8-BLENDER-GEONODE-0063"

    def add(label, P, closed, rad, cnt, group=1):
        o = fillet_py(P, closed, rad, cnt)
        case(r, label, group, 1e-11, [len(o)] + flat3(o) + [length(o, closed)], p=[1.0 if closed else 0.0, rad, cnt], a=flat3(P))
        return o
    sq = [(0, 0, 0), (4, 0, 0), (4, 4, 0), (0, 4, 0)]
    for rad, cnt in ((1.0, 4), (1.0, 1), (0.5, 3), (1.5, 8)):
        o = add("closed square of side 4, radius %g, %d chords per corner" % (rad, cnt), sq, True, rad, cnt)
        want_len = 4 * (4 - 2 * rad) + 4 * cnt * 2 * rad * math.sin(PI / (4 * cnt))
        assert len(o) == 4 * (cnt + 1) and abs(length(o, True) - want_len) < 1e-11, (length(o, True), want_len)
    o = add("radius larger than half the side shrinks to fit (r = 3 gives r = 2)", sq, True, 3.0, 4)
    assert abs(length(o, True) - 4 * 4 * 2 * 2.0 * math.sin(PI / 16)) < 1e-11
    tri = [(0, 0, 0), (6, 0, 0), (3, 3 * math.sqrt(3), 0)]
    o = add("closed equilateral triangle of side 6, radius 1, 5 chords", tri, True, 1.0, 5)
    want_len = 3 * (6 - 2 * math.sqrt(3)) + 3 * 5 * 2 * 1.0 * math.sin((2 * PI / 3) / 10)
    assert abs(length(o, True) - want_len) < 1e-10
    ls = [(0, 0, 0), (5, 0, 0), (5, 5, 0)]
    o = add("open L of legs 5, radius 2: only the inner corner is filleted", ls, False, 2.0, 6)
    assert len(o) == 2 + 7 and o[0] == ls[0] and o[-1] == ls[-1]
    assert abs(length(o) - (10 - 4 + 6 * 2 * 2 * math.sin(PI / 24))) < 1e-11
    add("open 3-D polyline, two corners", [(0, 0, 0), (3, 0, 1), (3, 4, 2), (0, 6, 5)], False, 0.7, 3)
    add("an acute corner (60 degrees) with a small radius", [(0, 0, 0), (4, 0, 0), (2, 2 * math.sqrt(3), 0.0)], False, 0.4, 2)
    add("an obtuse corner (120 degrees)", [(0, 0, 0), (2, 0, 0), (3, math.sqrt(3), 0.0)], False, 0.9, 4)
    rect = [(7, -3, 5), (9, -3, 5), (9, 7, 5), (7, 7, 5)]
    o = add("closed 2 x 10 rectangle away from the origin, radius 3: shrinks to half the short side, 1", rect, True, 3.0, 3)
    assert abs(length(o, True) - (2 * (10 - 2) + 4 * 3 * 2 * 1.0 * math.sin(PI / 12))) < 1e-10
    add("the same rectangle listed from another corner", rect[1:] + rect[:1], True, 3.0, 3)
    add("closed 2 x 10 rectangle, radius 0.5 (no shrinking)", rect, True, 0.5, 2)
    for sn, lab in ((0.9e-9, "sin 0.9e-9: left alone"), (1e-9, "sin 1e-9 exactly: left alone (the straightness limit is inclusive)"), (1.1e-9, "sin 1.1e-9: just past the limit, filleted"), (2e-9, "sin 2e-9: past the limit, filleted"), (1e-7, "sin 1e-7: filleted")):
        Pn = [(1, 0, 0), (0, 0, 0), (-1, sn, 0)]
        u, w = unit(sub(Pn[0], Pn[1])), unit(sub(Pn[2], Pn[1]))
        if sn == 1e-9:
            assert norm(cross(u, w)) == 1e-9, norm(cross(u, w))
        o = add("open corner with " + lab, Pn, False, 1.0, 2, 2)
        assert (len(o) == 3) == (sn <= 1e-9)
    add("radius 0 leaves every point", sq, True, 0.0, 4, 2)
    add("a straight middle point is left alone", [(0, 0, 0), (1, 0, 0), (2, 0, 0), (2, 2, 0)], False, 0.3, 3, 2)
    add("a point where the line doubles back is left alone", [(0, 0, 0), (2, 0, 0), (1, 0, 0)], False, 0.3, 3, 2)
    add("a repeated point (a zero-length segment) is left alone", [(0, 0, 0), (2, 0, 0), (2, 0, 0), (2, 2, 0)], False, 0.3, 3, 2)
    add("two points only", [(0, 0, 0), (1, 1, 1)], False, 1.0, 3, 2)
    add("closed two points", [(0, 0, 0), (1, 1, 1)], True, 1.0, 3, 2)
    case(r, "one point is refused", 2, 0.0, refuse=True, p=[0.0, 1.0, 3], a=[0, 0, 0])
    case(r, "no point is refused", 2, 0.0, refuse=True, p=[0.0, 1.0, 3], a=[])
    case(r, "a negative radius is refused", 2, 0.0, refuse=True, p=[0.0, -0.1, 3], a=flat3(sq))
    case(r, "a count of 0 is refused", 2, 0.0, refuse=True, p=[0.0, 1.0, 0], a=flat3(sq))
    case(r, "a negative count is refused", 2, 0.0, refuse=True, p=[0.0, 1.0, -2], a=flat3(sq))
    ROWS[r] = dict(op="geonodes::FilletPolyline", name="Fillet Curve", test="FamGeoNodes0063", tol="1e-11", kind="curve",
                   statement="The Fillet Curve node in its poly mode on a polyline, modelled by geonodes::FilletPolyline: every corner (all points of a closed polyline, the inner points of an open one) becomes a circular arc of the given radius tangent to both segments, drawn as count chords (count + 1 points, tangent points included), with the radius reduced so the tangent length is at most half the shorter adjacent segment; a closed square of side s with radius r not above s/2 has length 4 (s - 2 r) + 8 count r sin(pi / (4 count)); a straight or doubling-back corner, a zero radius and a zero-length segment leave the point unchanged; fewer than 2 points, a negative radius or a count below 1 is refused.",
                   rest="the Bezier mode with its handle output, the per-point radius and count fields, the limit-radius option, and NURBS and Bezier input splines")


def tangents_py(P, closed):
    n = len(P)
    out = []
    for i in range(n):
        s = (0.0, 0.0, 0.0)
        if n >= 2:
            if closed or i > 0:
                s = add(s, unit(sub(P[i], P[(i - 1) % n])))
            if closed or i < n - 1:
                s = add(s, unit(sub(P[(i + 1) % n], P[i])))
        out.append(unit(s))
    return out


def gen_0148():
    r = "D8-BLENDER-GEONODE-0148"

    def add(label, P, closed, group=1):
        o = tangents_py(P, closed)
        case(r, label, group, 1e-12, flat3(o), p=[1.0 if closed else 0.0], a=flat3(P))
        return o
    for n in (4, 8, 7):
        P = [(math.cos(2 * PI * i / n), math.sin(2 * PI * i / n), 0.0) for i in range(n)]
        o = add("regular %d-gon on the unit circle, closed" % n, P, True)
        for i in range(n):   # on a regular polygon the tangent is the circle's tangent direction
            assert abs(o[i][0] + math.sin(2 * PI * i / n)) < 1e-12 and abs(o[i][1] - math.cos(2 * PI * i / n)) < 1e-12
    o = add("open straight line: every tangent is the line direction", [(0, 0, 0), (1, 2, 2), (2, 4, 4), (5, 10, 10)], False)
    assert all(abs(norm(t) - 1) < 1e-12 and abs(t[0] - 1 / 3.0) < 1e-12 for t in o)
    o = add("open right angle: the corner tangent bisects", [(0, 0, 0), (3, 0, 0), (3, 3, 0)], False)
    assert abs(o[1][0] - math.sqrt(0.5)) < 1e-12 and abs(o[1][1] - math.sqrt(0.5)) < 1e-12
    add("open zigzag in 3-D", [(0, 0, 0), (2, 1, 0), (3, 3, 2), (6, 3, 2), (6, 0, 5)], False)
    add("closed triangle", [(0, 0, 0), (4, 0, 0), (0, 3, 0)], True)
    add("closed 3-D quadrilateral", [(0, 0, 0), (2, 0, 1), (2, 2, 0), (0, 2, 3)], True)
    o = add("a point where the line doubles back has a zero tangent", [(0, 0, 0), (2, 0, 0), (1, 0, 0)], False, 2)
    assert o[1] == (0.0, 0.0, 0.0)
    o = add("a repeated point: the zero-length segment contributes nothing", [(0, 0, 0), (1, 0, 0), (1, 0, 0), (1, 1, 0)], False, 2)
    add("two points open", [(0, 0, 0), (0, 0, 3)], False, 2)
    add("two points closed (the two segments cancel)", [(0, 0, 0), (0, 0, 3)], True, 2)
    add("one point gives the zero vector", [(1, 2, 3)], False, 2)
    add("one point closed gives the zero vector", [(1, 2, 3)], True, 2)
    add("no points", [], False, 2)
    ROWS[r] = dict(op="geonodes::CurveTangents", name="Curve Tangent", test="FamGeoNodes0148", tol="1e-12", kind="curve",
                   statement="The Curve Tangent field on polylines, modelled by geonodes::CurveTangents: at an inner point (or any point of a closed polyline) it is the unit vector along the sum of the unit directions of the arriving and leaving segments (zero where they cancel, a zero-length segment contributing nothing), the first and last point of an open polyline take the direction of their only segment, and one point gives the zero vector; on a regular polygon inscribed in a circle it is the circle's tangent direction.",
                   rest="Bezier, NURBS and Catmull-Rom splines, and the node's field form over a whole geometry")


def gen_0112():
    r = "D8-BLENDER-GEONODE-0112"

    def near(P, G):
        out = []
        for i in range(len(P)):
            cand = sorted((sum((P[j][k] - P[i][k]) ** 2 for k in range(3)), j) for j in range(len(P)) if j != i and G[j] == G[i])
            out += [cand[0][1], 1.0] if cand else [i, 0.0]
        return out

    def add(label, P, G, group=1):
        case(r, label, group, 0.0, near(P, G), a=flat3(P), b=G)
    rng = random.Random(11)
    P = [(round(rng.uniform(-5, 5), 3), round(rng.uniform(-5, 5), 3), round(rng.uniform(-5, 5), 3)) for _ in range(14)]
    add("14 random points, one group", P, [0] * 14)
    add("the same points in three interleaved groups", P, [i % 3 for i in range(14)])
    add("the same points in groups of different size", P, [0, 0, 1, 0, 2, 2, 1, 0, 0, 3, 3, 3, 3, 1])
    add("a line of points: neighbours on both sides, nearer one wins", [(0, 0, 0), (1, 0, 0), (3, 0, 0), (7, 0, 0), (15, 0, 0)], [0] * 5)
    add("points on a 3-D grid: ties go to the lower index", [(float(x), float(y), float(z)) for x in range(2) for y in range(2) for z in range(2)], [0] * 8)
    add("an equal distance in the other order", [(0, 0, 0), (2, 0, 0), (-2, 0, 0), (0, 5, 0)], [0, 0, 0, 0])
    add("a point alone in its group names itself with no neighbour", [(0, 0, 0), (1, 1, 1), (2, 2, 2)], [0, 1, 0], 2)
    add("one point", [(1, 2, 3)], [0], 2)
    add("coincident points", [(1, 1, 1), (1, 1, 1), (4, 4, 4)], [0, 0, 0], 2)
    add("no points", [], [], 2)
    add("negative and large group numbers", [(0, 0, 0), (1, 0, 0), (0, 2, 0), (1, 2, 0)], [-4, 1000000, -4, 1000000], 2)
    case(r, "one group number per point is required", 2, 0.0, refuse=True, a=flat3(P[:3]), b=[0, 0])
    case(r, "one group number more than the points is refused", 2, 0.0, refuse=True, a=flat3(P[:3]), b=[0, 0, 0, 0])
    ROWS[r] = dict(op="geonodes::IndexOfNearest", name="Index of Nearest", test="FamGeoNodes0112", tol="exact", kind="field",
                   statement="The Index of Nearest field, modelled by geonodes::IndexOfNearest: for each point it returns the number of the other point of the same group at the least Euclidean distance (the lower number on a tie) and 'has neighbour' = true; a point alone in its group names itself with 'has neighbour' = false; a group list of another length than the point list is refused.",
                   rest="the field form over a whole geometry, the position input as a field and the reference application's choice among equidistant points")


def gen_0248():
    r = "D8-BLENDER-GEONODE-0248"

    def add(label, K, G, group=1):
        o = sorted(range(len(K)), key=lambda i: (G[i], K[i], i))
        case(r, label, group, 0.0, o, a=K, b=G)
        return o
    rng = random.Random(3)
    K = [round(rng.uniform(-10, 10), 2) for _ in range(12)]
    add("12 random keys, one group", K, [0] * 12)
    add("the same keys in three groups", K, [i % 3 for i in range(12)])
    add("groups numbered out of order", K, [2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1])
    o = add("equal keys keep element order", [1.0, 1.0, 0.0, 1.0, 0.0], [0] * 5)
    assert o == [2, 4, 0, 1, 3]
    o = add("100 equal keys keep element order", [2.5] * 100, [0] * 100)
    assert o == list(range(100))
    o = add("45 equal keys in each of two interleaved groups keep element order within a group", [1.0] * 90, [i % 2 for i in range(90)])
    assert o[:45] == list(range(0, 90, 2))
    rng4 = random.Random(21)
    o = add("90 keys of three values in three interleaved groups: ties keep element order", [float(rng4.randint(0, 2)) for _ in range(90)], [i % 3 for i in range(90)])
    o = add("already sorted", [1.0, 2.0, 3.0, 4.0], [0] * 4)
    assert o == [0, 1, 2, 3]
    o = add("reversed", [4.0, 3.0, 2.0, 1.0], [0] * 4)
    assert o == [3, 2, 1, 0]
    add("infinite keys sort to the ends", [3.0, INF, -INF, 0.0, INF], [0] * 5)
    add("negative group numbers come first", [1.0, 2.0, 3.0, 4.0], [5, -1, 5, -1])
    add("one element", [7.0], [0], 2)
    add("no elements", [], [], 2)
    add("negative zero and zero tie", [0.0, -0.0, 0.0, -0.0], [0] * 4, 2)
    case(r, "a NaN key is refused", 2, 0.0, refuse=True, a=[1.0, float("nan"), 2.0], b=[0, 0, 0])
    case(r, "one group number per key is required", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[0])
    case(r, "one group number more than the keys is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[0, 0, 0])
    ROWS[r] = dict(op="geonodes::SortOrder", name="Sort Elements", test="FamGeoNodes0248", tol="exact", kind="field",
                   statement="The Sort Elements node on an index list, modelled by geonodes::SortOrder: it returns the element numbers ordered by group number ascending, then sort key ascending (infinite keys at the ends, equal keys keeping element order); a NaN key, or a group list of another length than the key list, is refused.",
                   rest="reordering the elements of a real geometry domain with its attributes, the domain selection and the reference application's handling of NaN keys")


# ================================================================================================ instance rows
def inst_flat(ms):
    return [x for m in ms for x in m]


def gen_0150():
    r = "D8-BLENDER-GEONODE-0150"

    def iop(P, mask, rots, scs, nref, pick):
        out_m, out_r = [], []
        for i, p in enumerate(P):
            if mask and not mask[i]:
                continue
            e = rots[i] if rots else (0.0, 0.0, 0.0)
            s = scs[i] if scs else (1.0, 1.0, 1.0)
            out_m.append(trs(p, e, s))
            out_r.append(i % nref if pick else 0)
        return [len(out_m)] + out_r + inst_flat(out_m)

    def add(label, P, mask=(), rots=(), scs=(), nref=1, pick=False, group=1):
        case(r, label, group, 1e-12, iop(P, list(mask), list(rots), list(scs), nref, pick), p=[nref, 1.0 if pick else 0.0], a=flat3(P), b=list(mask),
             c=flat3(rots), d=flat3(scs))
    P = [(0, 0, 0), (1, 2, 3), (-4, 5, 0.5), (2.5, -1, 7)]
    add("four points, no rotation or scale: pure translations", P)
    add("rotations about each axis", P, rots=[(PI / 2, 0, 0), (0, PI / 2, 0), (0, 0, PI / 2), (0.3, 0.4, 0.5)])
    add("scales", P, scs=[(1, 1, 1), (2, 3, 4), (0.5, 0.5, 0.5), (-1, 1, 2)])
    add("rotation and scale together", P, rots=[(0.1, 0.2, 0.3), (1.0, -0.5, 2.0), (3.0, 0.0, 0.0), (0.0, 0.0, -1.2)], scs=[(2, 1, 1), (1, 2, 1), (1, 1, 2), (3, 3, 3)])
    add("selection keeps only the picked points", P, mask=[1, 0, 1, 0], rots=[(0, 0, PI / 2)] * 4)
    add("pick instance: reference = point number modulo the count", P + [(9, 9, 9), (8, 8, 8)], nref=3, pick=True)
    add("pick instance with a selection (numbers are the points' own)", P + [(9, 9, 9), (8, 8, 8)], mask=[0, 1, 1, 0, 1, 1], nref=4, pick=True)
    add("without pick instance every instance uses reference 0", P, nref=5, pick=False)
    add("no points", [], group=2)
    add("nothing selected", P, mask=[0, 0, 0, 0], group=2)
    add("a point at the origin with a 90 degree turn about z", [(0, 0, 0)], rots=[(0, 0, PI / 2)], group=2)
    add("a single reference with pick instance", P, nref=1, pick=True, group=2)
    case(r, "no reference is refused", 2, 0.0, refuse=True, p=[0, 0.0], a=flat3(P))
    case(r, "a negative reference count is refused", 2, 0.0, refuse=True, p=[-1, 1.0], a=flat3(P))
    case(r, "a selection of the wrong length is refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), b=[1, 0])
    case(r, "rotations of the wrong count are refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), c=flat3([(0, 0, 0)]))
    case(r, "scales of the wrong count are refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), d=flat3([(1, 1, 1)] * 3))
    case(r, "a selection one longer than the points is refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), b=[1, 0, 1, 0, 1])
    case(r, "one rotation more than the points is refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), c=flat3([(0, 0, 0)] * 5))
    case(r, "one scale more than the points is refused", 2, 0.0, refuse=True, p=[1, 0.0], a=flat3(P), d=flat3([(1, 1, 1)] * 5))
    ROWS[r] = dict(op="geonodes::InstanceOnPoints", name="Instance on Points", test="FamGeoNodes0150", tol="1e-12", kind="inst",
                   statement="The Instance on Points node, modelled by geonodes::InstanceOnPoints: it makes one instance for each selected point (none for an unselected one) with the transform T(point) Rz Ry Rx S(scale) from optional per-point Euler angles in radians and scales, and the reference is reference 0, or with 'pick instance' the point's own number modulo the reference count; no reference, or a non-empty selection, rotation list or scale list of another length than the points, is refused (an empty selection list means every point, an empty rotation or scale list means no turn or no scaling).",
                   rest="the instance-index and pick-by-index inputs, the instance geometry as a real geometry input, attribute propagation, and mesh, curve and volume point sources")


def gen_0194():
    r = "D8-BLENDER-GEONODE-0194"
    tri = ([(0, 0, 0), (2, 0, 0), (0, 3, 0)], [[0, 1, 2]])

    def add(label, refs, xfs, rr, group=1):
        V, F = [], []
        for x, ri in zip(xfs, rr):
            L, t = parts(x)
            base = len(V)
            V += [add3(mv3(L, p), t) for p in refs[ri][0]]
            F += [[c + base for c in f] for f in refs[ri][1]]
        o = (V, F)
        case(r, label, group, 1e-11, dump(o) + summary(o), a=encs(refs), b=rr, c=inst_flat(xfs))
        return o

    def add3(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
    o = add("three unit cubes at translations: volume 3, 24 vertices", [cube()], [trs((0, 0, 0), (0, 0, 0), (1, 1, 1)), trs((2, 0, 0), (0, 0, 0), (1, 1, 1)), trs((0, 5, 1), (0, 0, 0), (1, 1, 1))], [0, 0, 0])
    s = summary(o)
    assert (s[0], s[2]) == (24, 18) and abs(s[5] - 3.0) < 1e-12 and abs(s[4] - 18) < 1e-12
    o = add("a cube scaled by 2 has volume 8 and area 24", [cube()], [trs((0, 0, 0), (0, 0, 0), (2, 2, 2))], [0])
    s = summary(o)
    assert abs(s[5] - 8) < 1e-12 and abs(s[4] - 24) < 1e-12
    o = add("a cube turned by 0.7, 0.2, 1.1 keeps volume and area", [cube()], [trs((1, 1, 1), (0.7, 0.2, 1.1), (1, 1, 1))], [0])
    s = summary(o)
    assert abs(s[5] - 1) < 1e-12 and abs(s[4] - 6) < 1e-12
    o = add("non-uniform scale 1 x 2 x 3: volume 6", [cube()], [trs((0, 0, 0), (0, 0, 0), (1, 2, 3))], [0])
    assert abs(summary(o)[5] - 6) < 1e-12
    o = add("a cube turned 90 degrees about z at x = 2: its box is [1, 2] x [0, 1]", [cube()], [trs((2, 0, 0), (0, 0, PI / 2), (1, 1, 1))], [0])
    s = summary(o)
    assert abs(s[6] - 1) < 1e-12 and abs(s[9] - 2) < 1e-12 and abs(s[7]) < 1e-12 and abs(s[10] - 1) < 1e-12
    o = add("two different references: a cube and a triangle", [cube(), tri], [trs((0, 0, 0), (0, 0, 0), (1, 1, 1)), trs((4, 0, 0), (0, 0, 0), (1, 1, 1)), trs((0, 0, 9), (0, 0, 0), (1, 1, 1))], [0, 1, 1])
    s = summary(o)
    assert (s[0], s[2], s[3]) == (8 + 6, 6 + 2, 24 + 6) and abs(s[4] - (6 + 2 * 3.0)) < 1e-12
    o = add("a mirrored instance (scale -1 in x) flips the volume sign", [cube()], [trs((0, 0, 0), (0, 0, 0), (-1, 1, 1))], [0])
    assert abs(summary(o)[5] + 1) < 1e-12
    o = add("references picked out of order", [tri, cube()], [trs((0, 0, 0), (0, 0, 0), (1, 1, 1)), trs((1, 1, 1), (0, 0, 0), (1, 1, 1)), trs((2, 2, 2), (0, 0, 0), (1, 1, 1))], [1, 0, 1])
    add("no instances", [cube()], [], [], 2)
    add("a single instance with the identity transform", [tri], [IDENT], [0], 2)
    add("a reference with no vertices", [EMPTY, cube()], [IDENT, trs((1, 0, 0), (0, 0, 0), (1, 1, 1))], [0, 1], 2)
    case(r, "a reference index past the list is refused", 2, 0.0, refuse=True, a=encs([cube()]), b=[0, 1], c=inst_flat([IDENT, IDENT]))
    case(r, "fewer references than transforms is refused", 2, 0.0, refuse=True, a=encs([cube()]), b=[0], c=inst_flat([IDENT, IDENT]))
    case(r, "more references than transforms is refused", 2, 0.0, refuse=True, a=encs([cube()]), b=[0, 0, 0], c=inst_flat([IDENT, IDENT]))
    case(r, "a negative reference index is refused", 2, 0.0, refuse=True, a=encs([cube()]), b=[-1], c=inst_flat([IDENT]))
    case(r, "a reference with a bad face is refused", 2, 0.0, refuse=True, a=encs([BAD_MESHES[1][1]]), b=[0], c=inst_flat([IDENT]))
    ROWS[r] = dict(op="geonodes::RealizeInstances", name="Realize Instances", test="FamGeoNodes0194", tol="1e-11", kind="inst",
                   statement="The Realize Instances node on mesh references, modelled by geonodes::RealizeInstances: it returns one mesh holding each instance's reference mesh transformed by the instance's matrix, instance after instance with faces renumbered, so n unit cubes give 8 n vertices, volume n and area 6 n, scaling by s multiplies the volume by s^3 and the area by s^2, rotations keep both, and a mirroring scale negates the signed volume; a reference index outside the list or a reference with a bad face is refused.",
                   rest="curve, point-cloud and volume instances, nested instances and the 'realize all levels' options, per-instance attribute propagation and the selection and depth inputs")


def gen_0152():
    r = "D8-BLENDER-GEONODE-0152"
    xs = [trs((1, 2, 3), (0.2, 0.3, 0.4), (1, 2, 3)), trs((-5, 0, 2), (0, 0, 0), (1, 1, 1)), IDENT, trs((0.5, 0.25, -9), (PI / 2, 0, 0), (2, 2, 2)), trs((7, 7, 7), (1, 1, 1), (0.1, 0.1, 0.1))]

    def add(label, xfs, mask=(), group=1):
        pts = [(x[3], x[7], x[11]) for i, x in enumerate(xfs) if not mask or mask[i]]
        case(r, label, group, 0.0, flat3(pts), b=list(mask), c=inst_flat(xfs))
    add("every instance's origin", xs)
    add("a selection", xs, [1, 0, 1, 0, 1])
    add("the last instance only", xs, [0, 0, 0, 0, 1])
    add("a single instance", xs[:1])
    add("no instances", [], (), 2)
    add("nothing selected", xs, [0] * 5, 2)
    case(r, "a selection of the wrong length is refused", 2, 0.0, refuse=True, b=[1, 0], c=inst_flat(xs))
    case(r, "a selection one longer than the instances is refused", 2, 0.0, refuse=True, b=[1, 0, 1, 0, 1, 1], c=inst_flat(xs))
    case(r, "a reference list shorter than the transforms is refused", 2, 0.0, refuse=True, c=inst_flat(xs), d=[0, 0, 0])
    case(r, "a reference list one longer than the transforms is refused", 2, 0.0, refuse=True, c=inst_flat(xs), d=[0] * 6)
    ROWS[r] = dict(op="geonodes::InstancesToPoints", name="Instances to Points", test="FamGeoNodes0152", tol="exact", kind="inst",
                   statement="The Instances to Points node, modelled by geonodes::InstancesToPoints: it returns one point for each selected instance, at the translation of the instance's matrix, in instance order, whatever its rotation and scale; a non-empty selection of another length than the instance list is refused (an empty selection means every instance).",
                   rest="the point radius input, attribute propagation, and the node's behaviour for non-instance geometry")


def gen_0069():
    r = "D8-BLENDER-GEONODE-0069"
    for n, ms in ((1, [cube()]), (2, [cube(), tetra()]), (3, [cube((0, 0, 0)), cube((2, 0, 0)), grid(2, 1)]), (4, [octa(), cube(), tetra(2.0), prism(5)])):
        V, F = [], []
        for m in ms:
            F += [[c + len(V) for c in f] for f in m[1]]
            V += m[0]
        joinedm = (V, F)
        case(r, "%d pieces: %d identity instances referring to the pieces in order, realizing to their join" % (n, n), 1, 1e-12,
             [n] + list(range(n)) + inst_flat([IDENT] * n) + dump(joinedm) + summary(joinedm), p=[n], a=encs(ms))
        if n == 3:
            s = summary(joinedm)
            assert abs(s[5] - 2.0) < 1e-12 and s[0] == 8 + 8 + 6
    case(r, "no piece gives no instance", 2, 0.0, [0] + dump(EMPTY) + summary(EMPTY), p=[0], a=encs([]))
    ROWS[r] = dict(op="geonodes::GeometryToInstance", name="Geometry to Instance", test="FamGeoNodes0069", tol="1e-12", kind="inst",
                   statement="The Geometry to Instance node, modelled by geonodes::GeometryToInstance: n geometry pieces become n instances with the identity transform that refer to the pieces in order, so realizing them gives the pieces' join (vertices and faces concatenated with faces renumbered, volumes adding up); no piece gives no instance.",
                   rest="geometry with several component types per piece, attribute propagation, and the instance-domain attributes the node adds")


def inst_ops(r, name, fn, params_list, rest, statement, op):
    xs = [trs((1, 2, 3), (0.2, 0.3, 0.4), (1, 2, 3)), trs((-5, 0, 2), (0, 0, 0), (1, 1, 1)), IDENT, trs((0.5, 0.25, -9), (PI / 2, 0, 0), (2, 2, 2)), trs((7, 7, 7), (1, 1, 1), (0.5, 0.5, 0.5))]
    for label, mask, par, group in params_list(xs):
        out = []
        for i, x in enumerate(xs):
            out += fn(x, par) if (not mask or mask[i]) else x
        case(r, label, group, 1e-11, out, p=par["p"], b=list(mask), c=inst_flat(xs))
    case(r, "a selection of the wrong length is refused", 2, 0.0, refuse=True, p=params_list(xs)[0][2]["p"], b=[1, 0], c=inst_flat(xs))
    case(r, "a selection one longer than the instances is refused", 2, 0.0, refuse=True, p=params_list(xs)[0][2]["p"], b=[1, 0, 1, 0, 1, 1], c=inst_flat(xs))
    case(r, "a reference list shorter than the transforms is refused", 2, 0.0, refuse=True, p=params_list(xs)[0][2]["p"], c=inst_flat(xs), d=[0, 0, 0])
    case(r, "a reference list one longer than the transforms is refused", 2, 0.0, refuse=True, p=params_list(xs)[0][2]["p"], c=inst_flat(xs), d=[0] * 6)
    ROWS[r] = dict(op=op, name=name, test="FamGeoNodes" + r[-4:], tol="1e-11", kind="inst", statement=statement, rest=rest)


def gen_0272():
    r = "D8-BLENDER-GEONODE-0272"

    def fn(x, par):
        L, t = parts(x)
        off = par["off"]
        if par["local"]:
            t = add(t, mv3(L, off))
        else:
            t = add(t, off)
        return mat(L, t)

    def pl(xs):
        return [("world-space translation by (1, -2, 3)", (), dict(p=[1, -2, 3, 0], off=(1, -2, 3), local=False), 1),
                ("local-space translation by (1, -2, 3) follows each instance's axes", (), dict(p=[1, -2, 3, 1], off=(1, -2, 3), local=True), 1),
                ("a selection, world space", [1, 0, 1, 0, 1], dict(p=[0.5, 0.25, -4, 0], off=(0.5, 0.25, -4), local=False), 1),
                ("a selection, local space", [0, 1, 1, 1, 0], dict(p=[2, 0, 0, 1], off=(2, 0, 0), local=True), 1),
                ("a zero offset changes nothing", (), dict(p=[0, 0, 0, 1], off=(0, 0, 0), local=True), 2),
                ("nothing selected changes nothing", [0] * 5, dict(p=[9, 9, 9, 0], off=(9, 9, 9), local=False), 2)]
    inst_ops(r, "Translate Instances", fn, pl,
             "the node's selection and translation as fields, and the translation of non-instance geometry",
             "The Translate Instances node, modelled by geonodes::TranslateInstances: in world space each selected instance's matrix M becomes T(offset) M (the origin moves by the offset), in local space M T(offset) (the origin moves by the offset turned and scaled by the instance's own axes); unselected instances and a zero offset change nothing, and a non-empty selection of another length than the instance list is refused (an empty selection means every instance).",
             "geonodes::TranslateInstances")


def gen_0202():
    r = "D8-BLENDER-GEONODE-0202"

    def fn(x, par):
        L, t = parts(x)
        R = rot3(par["e"])
        if par["local"]:
            return mat(mm3(L, R), t)
        c = par["c"] if par["use"] else t
        return mat(mm3(R, L), add(c, mv3(R, sub(t, c))))

    def pl(xs):
        return [("world-space turn of 90 degrees about z around each origin", (), dict(p=[0, 0, PI / 2, 0, 0, 0, 0, 0], e=(0, 0, PI / 2), local=False, use=False, c=(0, 0, 0)), 1),
                ("world-space turn about a given pivot", (), dict(p=[0.3, -0.4, 1.0, 1, 2, -1, 3, 0], e=(0.3, -0.4, 1.0), local=False, use=True, c=(2, -1, 3)), 1),
                ("local-space turn", (), dict(p=[0.3, -0.4, 1.0, 0, 0, 0, 0, 1], e=(0.3, -0.4, 1.0), local=True, use=False, c=(0, 0, 0)), 1),
                ("local-space turn ignores the pivot", (), dict(p=[PI / 3, 0, 0, 1, 5, 5, 5, 1], e=(PI / 3, 0, 0), local=True, use=True, c=(5, 5, 5)), 1),
                ("world-space turn of a selection about a pivot", [0, 1, 0, 1, 1], dict(p=[0, PI, 0, 1, 0, 0, 0, 0], e=(0, PI, 0), local=False, use=True, c=(0, 0, 0)), 1),
                ("a selection, local space", [1, 0, 0, 0, 1], dict(p=[0.1, 0.2, 0.3, 0, 0, 0, 0, 1], e=(0.1, 0.2, 0.3), local=True, use=False, c=(0, 0, 0)), 1),
                ("a zero turn changes nothing", (), dict(p=[0, 0, 0, 1, 9, 9, 9, 0], e=(0, 0, 0), local=False, use=True, c=(9, 9, 9)), 2),
                ("nothing selected changes nothing", [0] * 5, dict(p=[1, 1, 1, 0, 0, 0, 0, 0], e=(1, 1, 1), local=False, use=False, c=(0, 0, 0)), 2)]
    inst_ops(r, "Rotate Instances", fn, pl,
             "the node's selection, rotation and pivot as fields, the rotation-mode choices other than Euler angles, and the rotation of non-instance geometry",
             "The Rotate Instances node, modelled by geonodes::RotateInstances: in world space each selected instance's matrix M becomes T(c) R T(-c) M with R = Rz Ry Rx of the Euler angles and the pivot c (the instance's own origin unless a pivot is given), so an instance turned about its own origin keeps its position; in local space it becomes M R and the pivot is not used; unselected instances and a zero turn change nothing and a non-empty selection of another length than the instance list is refused (an empty selection means every instance).",
             "geonodes::RotateInstances")


def gen_0219():
    r = "D8-BLENDER-GEONODE-0219"

    def fn(x, par):
        L, t = parts(x)
        s = par["s"]
        S = [[s[0], 0, 0], [0, s[1], 0], [0, 0, s[2]]]
        if par["local"]:
            return mat(mm3(L, S), t)
        c = par["c"] if par["use"] else t
        return mat(mm3(S, L), add(c, mv3(S, sub(t, c))))

    def pl(xs):
        return [("world-space scale by 2 about each origin", (), dict(p=[2, 2, 2, 0, 0, 0, 0, 0], s=(2, 2, 2), local=False, use=False, c=(0, 0, 0)), 1),
                ("world-space scale about a given centre", (), dict(p=[2, 3, 0.5, 1, 1, -2, 4, 0], s=(2, 3, 0.5), local=False, use=True, c=(1, -2, 4)), 1),
                ("local-space scale", (), dict(p=[2, 3, 0.5, 0, 0, 0, 0, 1], s=(2, 3, 0.5), local=True, use=False, c=(0, 0, 0)), 1),
                ("local-space scale ignores the centre", (), dict(p=[0.5, 1, 2, 1, 8, 8, 8, 1], s=(0.5, 1, 2), local=True, use=True, c=(8, 8, 8)), 1),
                ("world-space scale of a selection", [1, 0, 1, 1, 0], dict(p=[-1, 1, 1, 1, 0, 0, 0, 0], s=(-1, 1, 1), local=False, use=True, c=(0, 0, 0)), 1),
                ("local-space scale of a selection", [0, 0, 1, 0, 1], dict(p=[3, 3, 3, 0, 0, 0, 0, 1], s=(3, 3, 3), local=True, use=False, c=(0, 0, 0)), 1),
                ("scale 1 changes nothing", (), dict(p=[1, 1, 1, 1, 9, 9, 9, 0], s=(1, 1, 1), local=False, use=True, c=(9, 9, 9)), 2),
                ("nothing selected changes nothing", [0] * 5, dict(p=[2, 2, 2, 0, 0, 0, 0, 0], s=(2, 2, 2), local=False, use=False, c=(0, 0, 0)), 2)]
    inst_ops(r, "Scale Instances", fn, pl,
             "the node's selection, scale and centre as fields, and the scaling of non-instance geometry",
             "The Scale Instances node, modelled by geonodes::ScaleInstances: in world space each selected instance's matrix M becomes T(c) S T(-c) M with the per-axis scale S and the centre c (the instance's own origin unless a centre is given), so an instance scaled about its own origin keeps its position; in local space it becomes M S and the centre is not used; unselected instances and a scale of 1 change nothing and a non-empty selection of another length than the instance list is refused (an empty selection means every instance).",
             "geonodes::ScaleInstances")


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


GENS = [gen_0027, gen_0185, gen_0183, gen_0182, gen_0019, gen_0050, gen_0130, gen_0131, gen_0134, gen_0129, gen_0133, gen_0042, gen_0053, gen_0222, gen_0218,
        gen_0063, gen_0148, gen_0112, gen_0248, gen_0150, gen_0194, gen_0152, gen_0069, gen_0272, gen_0202, gen_0219]


def main():
    for g in GENS:
        g()
    out = ["// GENERATED by tools/xo/family_harness/gen_geonodes.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms and a second implementation written from each statement), not from the C++ under test.",
           "#pragma once", '#include "../fam_geonodes_types.h"', "", "namespace fam_geonodes {", ""]
    for rid in sorted(CASES):
        out.append("static const std::vector<Case> k%sc = {" % rid[-4:])
        for c in CASES[rid]:
            out.append('    {"%s", %d, %s, %s, %s, %s, %s, %s, %s, %s},' % (c["label"].replace("\\", "\\\\").replace('"', '\\"'), c["group"], fnum(c["tol"]), vec(c["p"]), vec(c["a"]),
                                                                          vec(c["b"]), vec(c["c"]), vec(c["d"]), vec(c["want"]), "true" if c["refuse"] else "false"))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_geonodes")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_geonodes_data.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_geonodes.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_geonodes_data.h through fam_geonodes_support.h.",
         '#include "data/fam_geonodes_data.h"', '#include "fam_geonodes_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for rid in sorted(ROWS):
        row = ROWS[rid]
        short = rid[-4:]
        t.append("D8_EXTRA_TEST(%s) {" % row["test"])
        t.append("  const std::vector<fam_geonodes::Case>& cases = fam_geonodes::k%sc;" % short)
        for cl in ("c1", "c2"):
            t.append("  // clause: %s %s" % (rid, cl))
            t.append('  fam_geonodes::CheckGroup("%s", cases, fam_geonodes::Run%s, %d);' % (rid, short, 1 if cl == "c1" else 2))
        t.append("}")
        t.append("")
        cs = CASES[rid]
        n1 = sum(1 for c in cs if c["group"] == 1)
        n2 = len(cs) - n1
        nref = sum(1 for c in cs if c["refuse"])
        labels = "; ".join(c["label"] for c in cs)
        tol = row["tol"]
        rows.append(dict(id=rid, test="extra::" + row["test"], op=row["op"], name=row["name"], split_id=None, statement=row["statement"],
                         corpus="%d value cases and %d edge cases (%d of them invalid inputs that must be refused) generated by tools/xo/family_harness/gen_geonodes.py in pure Python: %s" % (n1, n2, nref, labels),
                         tolerance=({"class": "EXACT", "threshold": "every compared number equal"} if tol == "exact" else {"class": "TOLERANCE", "threshold": "%s absolute on every compared number" % tol}),
                         rest=row["rest"], kind=row["kind"],
                         clauses=[{"id": "c1", "text": "the value cases of the table (closed-form and generated inputs of several shapes and sizes) give exactly the result of the stated model, every number of every case compared within the stated tolerance"},
                                  {"id": "c2", "text": "the edge cases of the table (empty inputs, out-of-range numbers, degenerate shapes, thresholds on both sides, identities) give the stated result, and each invalid input of the table is refused with std::invalid_argument and no result"}]))
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_geonodes_tests.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(t) + "\n")
    with open(os.path.join(ROOT, "tools", "xo", "family_harness", "geonodes_rows.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(rows), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
