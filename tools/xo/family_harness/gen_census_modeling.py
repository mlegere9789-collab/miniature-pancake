#!/usr/bin/env python3
"""Oracle generator of the census-modeling family: 30 Blender census rows of the mesh-subd-sculpt and direct-modeling factories
whose feature the kernel already has as a small function (falloff curves, proportional move, transform algebra, mesh face
selections and splits, mirror selection).

Every expected value is computed here, in pure Python, from textbook maths (closed forms, Fraction arithmetic for the grid
snap, Rodrigues rotation, Dijkstra, union-find, breadth-first search) and never by calling the C++ under test.  Outputs
(byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_census_modeling_data.h   tables
  dino8-kernel/tests/extra/fam_census_modeling_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/census_modeling_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import heapq, json, math, os, sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_census_modeling_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_census_modeling_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/census_modeling_rows.json")
NS = "fam_census_modeling"


# ---------------------------------------------------------------- C++ literal helpers
def num(x):
    if isinstance(x, bool):
        return "1" if x else "0"
    if isinstance(x, int):
        return str(x)
    s = repr(float(x))
    if s in ("-0.0",):
        s = "0.0"
    return s


def vec(v):
    return "{%s, %s, %s}" % (num(v[0]), num(v[1]), num(v[2]))


def vecs(vs):
    return "{" + ", ".join(vec(v) for v in vs) + "}"


def ints(xs):
    return "{" + ", ".join(str(int(x)) for x in xs) + "}"


def pairs(ps):
    return "{" + ", ".join("{%d, %d}" % (a, b) for a, b in ps) + "}"


def meshin(P, F):
    return "{%s, {%s}}" % (vecs(P), ", ".join(ints(f) for f in F))


def soup_result(P, F):
    """the mesh a face soup becomes: only vertices that a face uses stay, numbered in ascending order of their old index; faces keep their corner order"""
    used = sorted({v for f in F for v in f})
    ren = {v: i for i, v in enumerate(used)}
    return [P[v] for v in used], [[ren[v] for v in f] for f in F]


def meshexp(P, F):
    """expected counts, area, vertex positions in result order and face corner lists of a face soup (every face a triangle or quad)"""
    RP, RF = soup_result(P, F)
    edges = {tuple(sorted((f[k], f[(k + 1) % len(f)]))) for f in RF for k in range(len(f))}
    return "{%d, %d, %d, %s, %s, {%s}}" % (len(RP), len(edges), len(RF), num(area_of(RP, RF)), vecs(RP), ", ".join(ints(f) for f in RF))


def with_unused_first(P, F):
    """the same mesh with one unused vertex put in front of all others (every index moves up by one)"""
    return [(7.5, -2.5, 4.0)] + list(P), [[v + 1 for v in f] for f in F]


def label(s):
    return '"%s"' % s


# ---------------------------------------------------------------- vector helpers
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))


def area_of(P, F):
    a = 0.0
    for f in F:
        for k in range(1, len(f) - 1):
            a += 0.5 * norm(cross(sub(P[f[k]], P[f[0]]), sub(P[f[k + 1]], P[f[0]])))
    return a


def rot_matrix(axis, ang):
    """Rodrigues: the 3x3 rotation (rows) turning a vector by ang about the unit axis"""
    n = norm(axis)
    x, y, z = axis[0] / n, axis[1] / n, axis[2] / n
    c, s = math.cos(ang), math.sin(ang)
    t = 1.0 - c
    return [[t * x * x + c, t * x * y - s * z, t * x * z + s * y],
            [t * x * y + s * z, t * y * y + c, t * y * z - s * x],
            [t * x * z - s * y, t * y * z + s * x, t * z * z + c]]


def matmul3(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def flat3(R):
    return [R[i][j] for i in range(3) for j in range(3)]


IDENT = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]


def grid(nx, ny, size=1.0, z=0.0):
    P = [(size * i, size * j, z) for j in range(ny + 1) for i in range(nx + 1)]
    F = []
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            F.append([a, a + 1, a + nx + 2, a + nx + 1])
    return P, F


def cube(s=2.0):
    P = [(s * (i & 1), s * ((i >> 1) & 1), s * ((i >> 2) & 1)) for i in range(8)]
    F = [[0, 2, 3, 1], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5], [4, 5, 7, 6]]
    return P, F


# ================================================================ 1. falloff curves
FALLOFF_KIND = {"constant": 0, "linear": 1, "smooth": 2, "sharp": 3, "root": 4, "sphere": 5}


def falloff_weight(kind, d, r):
    """closed forms written in the normalised distance s = d / r (the kernel uses t = 1 - s, so the forms differ)"""
    s = d / r
    if kind == "constant": return 1.0
    if kind == "linear": return 1.0 - s
    if kind == "smooth": return 1.0 - (3.0 * s * s - 2.0 * s * s * s)  # complement of the cubic smooth step
    if kind == "sharp": return (1.0 - s) ** 2
    if kind == "root": return math.sqrt(1.0 - s)
    if kind == "sphere": return math.sqrt(1.0 - s * s)  # quarter circle through (0, 1) and (1, 0)
    raise ValueError(kind)


def falloff_cases(kind):
    out = []
    for r in (1.0, 2.5):
        for s in (0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0):  # 1.0 = exactly the radius
            d = s * r
            out.append('{%s, %d, %s, %s, %s, 0}' % (label("%s r=%g d=%g" % (kind, r, d)), FALLOFF_KIND[kind], num(d), num(r), num(falloff_weight(kind, d, r))))
        for d in (r * 1.0001, r * 1.5, 100.0 * r):
            out.append('{%s, %d, %s, %s, 0.0, 1}' % (label("%s r=%g beyond d=%g" % (kind, r, d)), FALLOFF_KIND[kind], num(d), num(r)))
    for d, r, why, zone in ((-0.25, 1.0, "negative distance", 2), (0.5, 0.0, "zero radius", 2), (0.5, -1.0, "negative radius", 2), (0.0, 0.0, "zero radius at zero distance", 2),
                            (0.0, 1.0, "infinite distance", 3), (0.0, 1.0, "distance not a number", 4), (0.5, 1.0, "infinite radius", 5), (0.5, 1.0, "radius not a number", 6)):
        out.append('{%s, %d, %s, %s, 0.0, %d}' % (label("%s %s" % (kind, why)), FALLOFF_KIND[kind], num(d), num(r), zone))
    return out


# ================================================================ 2. proportional move
def edge_distances(P, F, selected):
    adj = {i: [] for i in range(len(P))}
    for f in F:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            w = norm(sub(P[a], P[b]))
            adj[a].append((b, w))
            adj[b].append((a, w))
    dist = {i: math.inf for i in range(len(P))}
    heap = []
    for s in selected:
        dist[s] = 0.0
        heapq.heappush(heap, (0.0, s))
    while heap:
        d, u = heapq.heappop(heap)
        if d > dist[u]:
            continue
        for v, w in adj[u]:
            if d + w < dist[v]:
                dist[v] = d + w
                heapq.heappush(heap, (dist[v], v))
    return [dist[i] for i in range(len(P))]


def prop_mesh():
    """a separate triangle (vertices 0 1 2) in front of a 5 x 2 quad strip (vertices 3..12, strip vertex i is 3 + i), nothing at the origin"""
    T = [(1.5, 0.5, 0.75), (2.5, 0.5, 0.75), (2.0, 1.0, 0.75)]
    P, F = grid(4, 1)
    P = T + list(P)
    F = [[0, 1, 2]] + [[v + 3 for v in f] for f in F]
    shift = (0.25, -0.5, 0.125)
    return [add(p, shift) for p in P], F


def detour_mesh():
    """vertex 0 reaches vertex 3 along 0-1-... only by the long way round: quad 0 1 3 2 (edges 0-1 of length 1, 1-3 of length 2.2, 3-2, 2-0 of length 1.2) a triangle 3 4 5 beyond it and a triangle 4 6 5 that only vertex 4 reaches"""
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.2, 0.0), (1.0, 2.2, 0.0), (1.0, 4.2, 0.0), (2.0, 4.2, 0.0), (1.0, 6.2, 0.0)]
    F = [[0, 1, 3, 2], [3, 4, 5], [4, 6, 5]]
    return P, F


def coincident_mesh():
    """one quad 0 1 2 3 whose vertices 0 and 1 sit at the same point, so that the edge 0-1 has length zero"""
    return [(0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0)], [[0, 1, 2, 3]]


def prop_cases(connected):
    P, F = prop_mesh()
    S = lambda i: 3 + i
    out = []
    specs = [
        ("select strip vertex 0 linear r=2.5", [S(0)], (0.0, 0.0, 1.0), 2.5, "linear"),
        ("select strip vertex 0 smooth r=2.5", [S(0)], (0.0, 0.0, 1.0), 2.5, "smooth"),
        ("select strip vertices 0 and 9 sharp r=2", [S(0), S(9)], (0.5, -0.25, 1.0), 2.0, "sharp"),
        ("select strip vertex 7 constant r=1.2", [S(7)], (0.0, 1.0, 0.0), 1.2, "constant"),
        ("select strip vertex 7 root r=3", [S(7)], (0.25, 0.0, -0.5), 3.0, "root"),
        ("select strip vertex 2 sphere r=1.5", [S(2)], (1.0, 1.0, 1.0), 1.5, "sphere"),
        ("select strip vertex 0 constant r=2 (strip vertex 2 lies exactly at the radius)", [S(0)], (0.0, 1.0, 0.0), 2.0, "constant"),
        ("select triangle vertex 0 linear r=1.5", [0], (0.0, 0.5, 1.0), 1.5, "linear"),
        ("select strip vertex 4 and triangle vertex 2 smooth r=1", [S(4), 2], (1.0, 0.0, 0.0), 1.0, "smooth"),
        ("radius exactly 1", [S(5)], (0.0, 0.0, 1.0), 1.0, "linear"),
        ("nothing selected", [], (0.0, 0.0, 1.0), 2.0, "linear"),
    ]
    cases = [(lab, P, F, sel, off, r, kind) for lab, sel, off, r, kind in specs]
    DP, DF = detour_mesh()
    cases.append(("detour: shortest edge path to a far vertex improves after its first discovery, selected vertex 0, r=8", DP, DF, [0], (0.0, 0.0, 1.0), 8.0, "linear"))
    cases.append(("detour: select vertex 4 sharp r=3", DP, DF, [4], (0.5, 0.5, 0.0), 3.0, "sharp"))
    ZP, ZF = coincident_mesh()
    cases.append(("coincident vertices 0 and 1 joined by an edge of length zero, select vertex 0 linear r=2", ZP, ZF, [0], (0.0, 0.0, 1.0), 2.0, "linear"))
    cases.append(("coincident vertices 0 and 1 joined by an edge of length zero, select vertex 2 smooth r=2", ZP, ZF, [2], (0.5, 0.25, 0.0), 2.0, "smooth"))
    for lab, PP, FF, sel, off, r, kind in cases:
        if connected:
            dist = edge_distances(PP, FF, sel)
        else:
            dist = [min([norm(sub(p, PP[s])) for s in sel] or [math.inf]) for p in PP]
        exp = []
        for i, p in enumerate(PP):
            w = 0.0 if dist[i] > r else falloff_weight(kind, dist[i], r)  # beyond the radius, also not reachable (infinity)
            exp.append(add(p, mul(off, w)))
        out.append('{%s, %s, %s, %s, %s, %d, %d, 0, %s}' % (label(lab), meshin(PP, FF), ints(sel), vec(off), num(r), FALLOFF_KIND[kind], 1 if connected else 0, vecs(exp)))
    c = 1 if connected else 0
    for lab, sel, off, r in (("radius zero", [3], (0, 0, 1), 0.0), ("radius zero, nothing selected", [], (0, 0, 1), 0.0), ("selected vertex out of range", [13], (0, 0, 1), 1.0),
                             ("selected vertex negative", [-1], (0, 0, 1), 1.0), ("radius negative", [3], (0, 0, 1), -2.0), ("radius negative, nothing selected", [], (0, 0, 1), -2.0)):
        out.append('{%s, %s, %s, %s, %s, 1, %d, 1, {}}' % (label(lab), meshin(P, F), ints(sel), vec(off), num(r), c))
    for lab, code, sel in (("radius infinite", 2, [3]), ("radius infinite, nothing selected", 2, []), ("radius not a number, nothing selected", 4, []), ("offset x not a number", 3, [3]),
                           ("offset y not a number", 5, [3]), ("offset z not a number", 6, [3]), ("offset x not a number, nothing selected", 3, [])):
        out.append('{%s, %s, %s, {0.0, 0.0, 1.0}, 1.0, 1, %d, %d, {}}' % (label(lab), meshin(P, F), ints(sel), c, code))
    return out


# ================================================================ 3. transform algebra
def trs_matrix(loc, R, sc):
    m = [[R[i][j] * sc[j] for j in range(3)] + [loc[i]] for i in range(3)] + [[0.0, 0.0, 0.0, 1.0]]
    return m


def flat4(m):
    return [m[i][j] for i in range(4) for j in range(4)]


JUST_ABOVE = (1.001e-9, 2e-9)  # values slightly (0.1 %) and clearly above the 1e-9 tolerance
TRS_COUNT = {}


def trs_cases():
    out = []
    specs = [
        ("rotation about z 30 degrees, uniform scale 2", (1.0, 2.0, 3.0), ((0, 0, 1), math.radians(30)), (2.0, 2.0, 2.0)),
        ("rotation about (1,1,0) 70 degrees, scale (1,3,0.5)", (-4.0, 0.5, 2.0), ((1, 1, 0), math.radians(70)), (1.0, 3.0, 0.5)),
        ("no rotation, scale (2,3,4)", (0.25, 0.0, -1.0), ((0, 0, 1), 0.0), (2.0, 3.0, 4.0)),
        ("rotation about y 120 degrees, unit scale", (5.0, 5.0, 5.0), ((0, 1, 0), math.radians(120)), (1.0, 1.0, 1.0)),
    ]
    for lab, loc, (ax, ang), sc in specs:
        R = rot_matrix(ax, ang)
        full = flat4(trs_matrix(loc, R, sc))
        for op, (l2, R2, s2) in enumerate(((((0.0, 0.0, 0.0), R, sc)), (loc, IDENT, sc), (loc, R, (1.0, 1.0, 1.0)))):
            out.append('{%s, {%s}, %d, {%s}, 0}' % (label(lab), ", ".join(num(x) for x in full), op, ", ".join(num(x) for x in flat4(trs_matrix(l2, R2, s2)))))
    # inputs that differ from an exact translation-rotation-scale product by less than the 1e-9 tolerance are accepted and treated as exact
    R = rot_matrix((0, 0, 1), math.radians(30))
    base = flat4(trs_matrix((1.0, 2.0, 3.0), R, (2.0, 3.0, 4.0)))
    near = []
    for lab, idx, val in (("last row entry 0 off by 1e-12", 12, 1e-12), ("last row entry 1 off by 1e-12", 13, 1e-12), ("last row entry 2 off by 1e-12", 14, 1e-12), ("last diagonal entry off by 1e-12", 15, 1.0 + 1e-12)):
        m = list(base)
        m[idx] = val
        near.append((lab, m))
    for lab, m in near:
        for op, (l2, R2, s2) in enumerate(((((0.0, 0.0, 0.0), R, (2.0, 3.0, 4.0))), ((1.0, 2.0, 3.0), IDENT, (2.0, 3.0, 4.0)), ((1.0, 2.0, 3.0), R, (1.0, 1.0, 1.0)))):
            out.append('{%s, {%s}, %d, {%s}, 0}' % (label(lab), ", ".join(num(x) for x in m), op, ", ".join(num(x) for x in flat4(trs_matrix(l2, R2, s2)))))
    # exactly at the tolerance (1e-9) the matrix is still accepted for a projective or shear entry and refused for a scale
    for lab, idx in (("last row entry 0 exactly 1e-9", 12), ("last row entry 1 exactly 1e-9", 13), ("last row entry 2 exactly 1e-9", 14), ("shear entry (0,1) exactly 1e-9", 1),
                     ("shear entry (0,2) exactly 1e-9", 2), ("shear entry (1,2) exactly 1e-9", 6)):
        m = flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0)))
        m[idx] = 1e-9
        if idx >= 12:
            lin = flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0)))  # the last row is dropped by the rebuild
            exp = [lin, flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0))), flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0)))]
            exp[0] = flat4(trs_matrix((0.0, 0.0, 0.0), IDENT, (1.0, 1.0, 1.0)))
        else:
            # unit-length columns that are not quite orthogonal: the rebuild keeps the columns, so the linear part is the input's own
            exp0 = list(m)
            exp0[3], exp0[7], exp0[11] = 0.0, 0.0, 0.0  # clear location
            exp1 = flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0)))  # clear rotation: unit scales
            exp2 = list(m)  # clear scale: unit lengths, so the columns stay
            exp = [exp0, exp1, exp2]
        for op in range(3):
            out.append('{%s, {%s}, %d, {%s}, 0}' % (label(lab), ", ".join(num(x) for x in m), op, ", ".join(num(x) for x in exp[op])))
    tiny = (1.0, 1.0, 1e-6)  # a very small but real scale is accepted
    full = flat4(trs_matrix((1.0, 2.0, 3.0), IDENT, tiny))
    for op, (l2, R2, s2) in enumerate(((((0.0, 0.0, 0.0), IDENT, tiny)), ((1.0, 2.0, 3.0), IDENT, tiny), ((1.0, 2.0, 3.0), IDENT, (1.0, 1.0, 1.0)))):
        out.append('{%s, {%s}, %d, {%s}, 0}' % (label("scale 1e-6 on z"), ", ".join(num(x) for x in full), op, ", ".join(num(x) for x in flat4(trs_matrix(l2, R2, s2)))))
    # scale lengths just above the 1e-9 tolerance are real scales: accepted and cleared like any other (the rotation is recovered from a column of length 1.001e-9 or 2e-9)
    Rt = rot_matrix((1, 2, 2), math.radians(40))
    for ax in range(3):
        for sv in JUST_ABOVE:
            sc = [1.0, 1.0, 1.0]
            sc[ax] = sv
            full = flat4(trs_matrix((1.0, 2.0, 3.0), Rt, tuple(sc)))
            for op, (l2, R2, s2) in enumerate(((((0.0, 0.0, 0.0), Rt, tuple(sc))), ((1.0, 2.0, 3.0), IDENT, tuple(sc)), ((1.0, 2.0, 3.0), Rt, (1.0, 1.0, 1.0)))):
                out.append('{%s, {%s}, %d, {%s}, 0}' % (label("scale %g on %s, rotated about (1,2,2) 40 degrees" % (sv, "xyz"[ax])), ", ".join(num(x) for x in full), op, ", ".join(num(x) for x in flat4(trs_matrix(l2, R2, s2)))))
    zero = "{" + ", ".join(num(0.0) for _ in range(16)) + "}"
    ident4 = flat4(trs_matrix((0, 0, 0), IDENT, (1, 1, 1)))
    refused = []
    for lab, idx, val in (("shear entry (0,1)", 1, 0.5), ("shear entry (0,2)", 2, 0.5), ("shear entry (1,2)", 6, 0.5), ("shear entry (1,0)", 4, 0.5), ("shear entry (2,1)", 9, 0.5),
                          ("shear entry (0,1) of 1e-6", 1, 1e-6), ("projective entry (3,0)", 12, 0.5), ("projective entry (3,1)", 13, 0.5), ("projective entry (3,2)", 14, 0.5),
                          ("last diagonal entry 2", 15, 2.0), ("last diagonal entry 1.000001", 15, 1.000001)):
        m = list(ident4)
        m[idx] = val
        refused.append((lab, m))
    for k, name in enumerate("xyz"):
        sc = [1.0, 1.0, 1.0]
        sc[k] = 0.0
        refused.append(("zero scale on %s" % name, flat4(trs_matrix((1, 2, 3), IDENT, tuple(sc)))))
        sc[k] = 1e-9
        refused.append(("scale exactly 1e-9 on %s" % name, flat4(trs_matrix((1, 2, 3), IDENT, tuple(sc)))))
    sc = [1.0, 1.0, 1.0]
    sc[2] = 1e-12
    refused.append(("scale 1e-12 on z", flat4(trs_matrix((1, 2, 3), IDENT, tuple(sc)))))
    # just above the tolerance a shear, a last-row entry or a last diagonal entry is refused (tolerance 1e-9, not a looser one)
    for sv in JUST_ABOVE:
        for lab, idx, val in (("shear entry (0,1) of %g" % sv, 1, sv), ("shear entry (0,2) of %g" % sv, 2, sv), ("shear entry (1,2) of %g" % sv, 6, sv),
                              ("projective entry (3,0) of %g" % sv, 12, sv), ("projective entry (3,1) of %g" % sv, 13, sv), ("projective entry (3,2) of %g" % sv, 14, sv),
                              ("last diagonal entry 1 + %g" % sv, 15, 1.0 + sv)):
            m = list(ident4)
            m[idx] = val
            refused.append((lab, m))
    TRS_COUNT["refused"] = len(refused)
    TRS_COUNT["accepted_inputs"] = len(specs) + len(near) + 6 + 1 + 3 * len(JUST_ABOVE)
    for lab, m in refused:
        for op in range(3):
            out.append('{%s, {%s}, %d, %s, 1}' % (label(lab), ", ".join(num(x) for x in m), op, zero))
    return out


# ================================================================ 4. pivot points
def points_cases(mode):
    sets = [
        ("one point", [(1.5, -2.0, 4.0)]),
        ("two points", [(0.0, 0.0, 0.0), (2.0, 4.0, 6.0)]),
        ("skewed cloud: median differs from the bounds centre", [(0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (8.0, 4.0, -2.0)]),
        ("unit square corners and a far point", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (10.0, 0.0, 0.0)]),
        ("negative coordinates", [(-3.0, -5.0, -7.0), (-1.0, -1.0, -1.0), (-2.0, -9.0, 0.0)]),
        ("duplicated points", [(2.0, 2.0, 2.0), (2.0, 2.0, 2.0), (4.0, 0.0, 6.0)]),
    ]
    out = []
    for lab, pts in sets:
        if mode == 0:
            lo = tuple(min(p[k] for p in pts) for k in range(3))
            hi = tuple(max(p[k] for p in pts) for k in range(3))
            c = tuple(0.5 * (lo[k] + hi[k]) for k in range(3))
        else:
            c = tuple(sum(Fraction(p[k]) for p in pts) / len(pts) for k in range(3))
            c = tuple(float(x) for x in c)
        out.append('{%s, %s, %s, 0}' % (label(lab), vecs(pts), vec(c)))
    out.append('{%s, {}, {0.0, 0.0, 0.0}, 1}' % label("no points"))
    return out


# ================================================================ 5. grid snap (exact rational arithmetic)
def snap_exact(x, s):
    """nearest multiple of s, exactly half-way values to the larger multiple, in exact rational arithmetic"""
    q = Fraction(x) / Fraction(s)
    k = math.floor(q + Fraction(1, 2))
    return float(k * Fraction(s))


def snap_cases():
    out = []
    for lab, p, s in (("spacing 1 mid values", (0.25, 0.5, 0.75), 1.0), ("spacing 1 negative half-way", (-0.5, -1.5, -2.5), 1.0),
                      ("spacing 0.25", (0.1, 0.125, -0.126), 0.25), ("spacing 2.5", (3.7, -3.7, 6.25), 2.5), ("on the grid already", (4.0, -8.0, 0.0), 4.0),
                      ("just below the half-way value", (0.4999, 1.4999, 2.4999), 1.0), ("large spacing", (7.0, -7.0, 12.5), 10.0)):
        e = tuple(snap_exact(c, s) for c in p)
        out.append('{%s, %s, %s, %s, 0}' % (label(lab), vec(p), num(s), vec(e)))
    for lab, s, code in (("zero spacing", 0.0, 1), ("negative spacing", -1.0, 1), ("infinite spacing", 1.0, 2), ("spacing not a number", 1.0, 3)):
        out.append('{%s, {0.5, 0.5, 0.5}, %s, {0.0, 0.0, 0.0}, %d}' % (label(lab), num(s), code))
    return out


# ================================================================ 6. move selection to a target
def moveto_cases():
    out = []
    sets = [([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0), (0.0, 2.0, 0.0)], (1.0, 1.0, 0.0), (5.0, -3.0, 2.0)),
            ([(1.0, 2.0, 3.0)], (1.0, 2.0, 3.0), (0.0, 0.0, 0.0)),
            ([(0.0, 0.0, 0.0), (6.0, 0.0, 0.0), (0.0, 3.0, 0.0)], (2.0, 1.0, 0.0), (-4.0, 0.5, 8.0))]
    for keep in (1, 0):
        for k, (pts, pivot, tgt) in enumerate(sets):
            if keep:
                exp = [add(p, sub(tgt, pivot)) for p in pts]
            else:
                exp = [tgt for _ in pts]
            out.append('{%s, %s, %s, %s, %d, %s}' % (label("%s set %d" % ("keep offsets" if keep else "all to target", k)), vecs(pts), vec(pivot), vec(tgt), keep, vecs(exp)))
    return out


# ================================================================ 7. move constraints and typed values
AXES = {"none": 0, "x": 1, "y": 2, "z": 3, "xy": 4, "xz": 5, "yz": 6}
KEEP = {"x": (0,), "y": (1,), "z": (2,), "xy": (0, 1), "xz": (0, 2), "yz": (1, 2)}


def constrain_expected(delta, axes, R):
    if axes == "none":
        return delta
    out = (0.0, 0.0, 0.0)
    for j in KEEP[axes]:
        col = (R[0][j], R[1][j], R[2][j])
        out = add(out, mul(col, dot(delta, col)))
    return out


def constrain_cases(frames, axes_list, deltas):
    out = []
    for flab, R in frames:
        for ax in axes_list:
            for d in deltas:
                e = constrain_expected(d, ax, R)
                out.append('{%s, %s, %d, {%s}, 0.0, 0, %s, 0}' % (label("%s %s of (%g,%g,%g)" % (flab, ax, d[0], d[1], d[2])), vec(d), AXES[ax], ", ".join(num(x) for x in flat3(R)), vec(e)))
    return out


def numeric_cases():
    out = []
    frames = [("global", IDENT), ("rotated about z 90", rot_matrix((0, 0, 1), math.pi / 2)), ("rotated about (1,2,2) 40", rot_matrix((1, 2, 2), math.radians(40)))]
    for flab, R in frames:
        for ax in ("x", "y", "z"):
            j = "xyz".index(ax)
            for v in (2.5, -0.75, 0.0):
                e = mul((R[0][j], R[1][j], R[2][j]), v)
                out.append('{%s, {0.0, 0.0, 0.0}, %d, {%s}, %s, 1, %s, 0}' % (label("%s typed %g along %s" % (flab, v, ax)), AXES[ax], ", ".join(num(x) for x in flat3(R)), num(v), vec(e)))
    for ax in ("none", "xy", "xz", "yz"):
        out.append('{%s, {0.0, 0.0, 0.0}, %d, {%s}, 1.0, 1, {0.0, 0.0, 0.0}, 1}' % (label("typed distance with constraint %s" % ax), AXES[ax], ", ".join(num(x) for x in flat3(IDENT))))
    return out


# ================================================================ 8. push / pull, slide, tilt
def pushpull_cases():
    out = []
    for lab, p, c, d in (("toward the centre", (4.0, 0.0, 0.0), (0.0, 0.0, 0.0), 1.5), ("away from the centre", (4.0, 0.0, 0.0), (0.0, 0.0, 0.0), -2.0),
                         ("diagonal 3-4-5", (3.0, 4.0, 0.0), (0.0, 0.0, 0.0), 2.0), ("past the centre", (1.0, 0.0, 0.0), (0.0, 0.0, 0.0), 3.0),
                         ("zero distance", (2.0, 3.0, 4.0), (0.0, 0.0, 0.0), 0.0), ("off-origin centre", (5.0, 5.0, 5.0), (1.0, 2.0, 3.0), 2.0),
                         ("point at the centre stays", (2.0, 3.0, 4.0), (2.0, 3.0, 4.0), 5.0),
                         ("gap of 1e-298 still has a direction", (1e-298, 0.0, 0.0), (0.0, 0.0, 0.0), 2.0), ("gap of exactly 1e-300 has none and the point stays", (1e-300, 0.0, 0.0), (0.0, 0.0, 0.0), 2.0)):
        dv = sub(c, p)
        n = math.hypot(dv[0], dv[1], dv[2])  # scaled, so that a gap of 1e-298 does not underflow
        e = p if n <= 1e-300 else add(p, mul(dv, d / n))
        out.append('{%s, %s, %s, %s, %s}' % (label(lab), vec(p), vec(c), num(d), vec(e)))
    return out


def slide_cases():
    out = []
    V = [(0.5, -1.0, 2.0), (1.5, 0.25, -0.5), (-2.0, 3.0, 1.0)]
    POS = [(1.5, 1.0, 3.5), (2.0, 2.25, -1.5), (0.0, 5.0, 2.0)]  # rails of different length and direction in all three coordinates
    NEG = [(-0.5, -2.0, 1.0), (1.0, -2.75, 0.5), (-2.5, 2.5, -1.0)]

    def run(factor, clamp):
        if clamp:
            factor = max(-1.0, min(1.0, factor))
        T = POS if factor >= 0 else NEG
        f = abs(factor)
        return [add(V[i], mul(sub(T[i], V[i]), f)) for i in range(3)]

    for lab, f, cl in (("half way to the positive rails", 0.5, 1), ("a quarter toward the negative rails", -0.25, 1), ("zero factor", 0.0, 1), ("factor 1 reaches the rail ends", 1.0, 1),
                       ("factor -1 reaches the negative rail ends", -1.0, 1), ("clamped 1.5 stops at the rail ends", 1.5, 1), ("clamped -2 stops at the rail ends", -2.0, 1),
                       ("unclamped 1.5 runs past the rail ends", 1.5, 0), ("unclamped -1.5 runs past the negative ends", -1.5, 0)):
        out.append('{%s, %s, %s, %s, %s, %d, 0, %s}' % (label(lab), vecs(V), vecs(POS), vecs(NEG), num(f), cl, vecs(run(f, cl))))
    out.append('{%s, %s, %s, %s, 0.5, 1, 1, {}}' % (label("positive rail list one short"), vecs(V), vecs(POS[:2]), vecs(NEG)))
    out.append('{%s, %s, %s, %s, 0.5, 1, 1, {}}' % (label("negative rail list one long"), vecs(V), vecs(POS), vecs(NEG + [(0.0, 0.0, 0.0)])))
    out.append('{%s, %s, %s, %s, 0.0, 1, 2, {}}' % (label("factor infinite"), vecs(V), vecs(POS), vecs(NEG)))  # 2 = infinite factor made in the check
    out.append('{%s, %s, %s, %s, 0.0, 0, 3, {}}' % (label("factor not a number"), vecs(V), vecs(POS), vecs(NEG)))
    return out


def tilt_cases():
    out = []
    for lab, t, n, a in (("quarter turn about z", (0, 0, 1), (1, 0, 0), math.pi / 2), ("half turn", (0, 0, 1), (0, 1, 0), math.pi), ("negative thirty degrees", (0, 0, 1), (1, 0, 0), -math.radians(30)),
                         ("zero angle", (1, 0, 0), (0, 1, 0), 0.0), ("tilted tangent (1,1,0), 50 degrees", (1, 1, 0), (0, 0, 1), math.radians(50)),
                         ("normal with a tangent component is projected first", (0, 0, 2), (1, 0, 3), math.radians(90)), ("full turn returns the normal", (0, 1, 0), (0, 0, 1), 2 * math.pi)):
        tu = mul(t, 1.0 / norm(t))
        nn = sub(n, mul(tu, dot(n, tu)))
        nn = mul(nn, 1.0 / norm(nn))
        # Rodrigues for a vector perpendicular to the axis: n cos a + (t x n) sin a
        e = add(mul(nn, math.cos(a)), mul(cross(tu, nn), math.sin(a)))
        out.append('{%s, %s, %s, %s, 0, %s}' % (label(lab), vec(t), vec(n), num(a), vec(e)))
    out.append('{%s, {0.0, 0.0, 1.0}, {0.0, 0.0, 2.0}, 0.5, 1, {0.0, 0.0, 0.0}}' % label("normal parallel to the tangent"))
    out.append('{%s, {0.0, 0.0, 1.0}, {0.0, 0.0, 0.0}, 0.5, 1, {0.0, 0.0, 0.0}}' % label("zero normal"))
    return out


# ================================================================ 9. mesh rows
def face_set_cases():
    out = []
    for lab, sets, sid in (("set 1 of six faces", [1, 1, 2, 2, 1, 3], 1), ("a set of one face", [1, 1, 2, 2, 1, 3], 3), ("a set id nobody has", [1, 1, 2, 2, 1, 3], 7),
                           ("set 2", [1, 1, 2, 2, 1, 3], 2), ("ids can be zero and negative: zero", [0, -1, 0, 5, -1, 0], 0), ("ids can be zero and negative: minus one", [0, -1, 0, 5, -1, 0], -1),
                           ("one face, same id", [4], 4), ("one face, other id", [4], 5), ("no faces at all", [], 0), ("every face in the set", [9, 9, 9], 9)):
        out.append('{%s, %s, %d, %s}' % (label(lab), ints(sets), sid, ints([i for i, s in enumerate(sets) if s == sid])))
    return out


def extract_cases():
    out = []
    P, F = grid(3, 2)  # 4 x 3 vertices, 6 quads
    Pt, Ft = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)], [[0, 1, 2], [1, 3, 2], [1, 4, 3]]  # three triangles in a strip
    Pc, Fc = cube()
    Pu, Fu = with_unused_first(P, F)
    for lab, (PP, FF), sel in (("three faces of a quad grid", (P, F), [0, 1, 4]), ("three faces of a quad grid after an unused vertex", (Pu, Fu), [0, 1, 4]), ("one corner face", (P, F), [5]), ("a face listed twice and out of order", (P, F), [4, 1, 4, 0]),
                               ("every face of the grid", (P, F), [0, 1, 2, 3, 4, 5]), ("two triangles of a strip", (Pt, Ft), [0, 2]), ("one face of a cube", (Pc, Fc), [3]),
                               ("two opposite faces of a cube", (Pc, Fc), [0, 5])):
        kept = [FF[i] for i in sorted(set(sel))]
        out.append('{%s, %s, %s, 0, 0, %s}' % (label(lab), meshin(PP, FF), ints(sel), meshexp(PP, kept)))
    nul = "{0, 0, 0, 0.0, {}, {}}"
    out.append('{%s, %s, {}, 0, 1, %s}' % (label("no faces listed"), meshin(P, F), nul))
    out.append('{%s, %s, {6}, 0, 1, %s}' % (label("face index past the end"), meshin(P, F), nul))
    out.append('{%s, %s, {-1}, 0, 1, %s}' % (label("negative face index"), meshin(P, F), nul))
    out.append('{%s, %s, {0}, 1, 1, %s}' % (label("negative thickness"), meshin(P, F), nul))
    out.append('{%s, %s, {0}, 2, 1, %s}' % (label("thickness not a number"), meshin(P, F), nul))
    out.append('{%s, %s, {0}, 3, 1, %s}' % (label("infinite thickness"), meshin(P, F), nul))
    return out


def linked_mesh():
    P, F = grid(2, 2)  # vertices 0..8, faces 0..3
    P = list(P) + [(3.0, 2.0, 0.0), (3.0, 3.0, 0.0), (2.0, 3.0, 0.0)]  # 9 10 11: quad 4 touches the grid only at vertex 8
    F = [list(f) for f in F] + [[8, 9, 10, 11]]
    P += [(3.0, 0.0, 0.0), (3.0, 1.0, 0.0)]  # 12 13: triangle 5 shares the right edge 2-5 of face 1... uses edge (5, 2)? vertices 2 and 5 are x=2 column
    F += [[2, 12, 5]]  # shares edge (2,5) with face 1
    P += [(10.0, 10.0, 0.0), (11.0, 10.0, 0.0), (11.0, 11.0, 0.0), (10.0, 11.0, 0.0)]  # 14..17 an island
    F += [[14, 15, 16, 17]]
    F += [[2, 5, 13]]  # a third face on the same edge (2,5): the edge now has three faces
    return P, F


def linked_cases():
    P, F = linked_mesh()
    # faces: 0..3 grid, 4 vertex-touch quad, 5 triangle on edge (2,5), 6 island, 7 second triangle on edge (2,5)
    adj = {i: set() for i in range(len(F))}
    by_edge = {}
    for i, f in enumerate(F):
        for k in range(len(f)):
            by_edge.setdefault(tuple(sorted((f[k], f[(k + 1) % len(f)]))), []).append(i)
    for fl in by_edge.values():
        for a in fl:
            for b in fl:
                adj[a].add(b)
    out = []
    for seed in (0, 3, 5, 7, 4, 6):
        seen = {seed}
        todo = [seed]
        while todo:
            u = todo.pop()
            for v in adj[u]:
                if v not in seen:
                    seen.add(v)
                    todo.append(v)
        out.append('{%s, %s, %d, %s, 0}' % (label("seed face %d" % seed), meshin(P, F), seed, ints(sorted(seen))))
    out.append('{%s, %s, 8, {}, 1}' % (label("seed one past the end"), meshin(P, F)))
    out.append('{%s, %s, -1, {}, 1}' % (label("negative seed"), meshin(P, F)))
    return out


def split_soup(P, F, split_edges):
    """each vertex is duplicated once per group of incident faces that stay connected through the edges that are not split"""
    split = {tuple(sorted(e)) for e in split_edges}
    newP, newF = list(P), [list(f) for f in F]
    around = {}
    for fi, f in enumerate(F):
        for v in f:
            around.setdefault(v, []).append(fi)
    new_id = {}
    for v, fl in sorted(around.items()):
        parent = {fi: fi for fi in fl}

        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        by_edge = {}
        for fi in fl:
            f = F[fi]
            for k in range(len(f)):
                a, b = f[k], f[(k + 1) % len(f)]
                if v in (a, b):
                    by_edge.setdefault(tuple(sorted((a, b))), []).append(fi)
        for e, lst in by_edge.items():
            if e in split:
                continue
            for other in lst[1:]:
                parent[find(other)] = find(lst[0])
        roots = []
        for fi in fl:
            r = find(fi)
            if r not in roots:
                roots.append(r)
            if len(roots) > 1 and roots.index(r) > 0:
                if (v, r) not in new_id:
                    new_id[(v, r)] = len(newP)
                    newP.append(P[v])
                newF[fi] = [new_id[(v, r)] if x == v else x for x in newF[fi]]
    return newP, newF


def rip_region_edges(F, faces):
    sel = set(faces)
    by_edge = {}
    for fi, f in enumerate(F):
        for k in range(len(f)):
            by_edge.setdefault(tuple(sorted((f[k], f[(k + 1) % len(f)]))), []).append(fi)
    return [e for e, fl in by_edge.items() if any(x in sel for x in fl) and any(x not in sel for x in fl)]


def split_cases(op):
    out = []
    P, F = grid(3, 3)  # 16 vertices, 9 faces, vertex j*4+i
    Pc, Fc = cube()
    if op == 0:
        specs = [("the centre face of a 3 x 3 grid", P, F, [4]), ("two corner faces of the grid", P, F, [0, 1]), ("a whole row of three faces", P, F, [3, 4, 5]),
                 ("every face (nothing to separate)", P, F, list(range(9))), ("no face listed", P, F, []), ("one face of a cube", Pc, Fc, [0]),
                 ("a face listed twice", P, F, [4, 4]), ("two separate faces of the grid", P, F, [0, 8])]
        Pu, Fu = with_unused_first(P, F)
        specs.append(("two corner faces of the grid after an unused vertex", Pu, Fu, [0, 1]))
        specs.append(("the centre face after an unused vertex", Pu, Fu, [4]))
        for lab, PP, FF, sel in specs:
            NP, NF = split_soup(PP, FF, rip_region_edges(FF, sel))
            out.append('{%s, %s, 0, %s, {}, 0, %s}' % (label(lab), meshin(PP, FF), ints(sel), meshexp(NP, NF)))
        for lab, sel in (("face index past the end", [9]), ("negative face index", [-1])):
            out.append('{%s, %s, 0, %s, {}, 1, {0, 0, 0, 0.0, {}, {}}}' % (label(lab), meshin(P, F), ints(sel)))
    else:
        specs = [("a line of edges across the grid splits it in two", [(1, 5), (5, 9), (9, 13)]), ("one inner edge does not disconnect anything", [(5, 6)]),
                 ("an edge from the border to the inside splits the border vertex only", [(1, 5)]), ("an edge that is not in the mesh is ignored", [(0, 15)]),
                 ("the edge key order does not matter", [(5, 1), (9, 5), (13, 9)]), ("no edge listed", []), ("a closed loop of edges cuts out a face", [(5, 6), (6, 10), (10, 9), (9, 5)]),
                 ("an edge listed twice", [(1, 5), (1, 5), (5, 9), (9, 13)])]
        Pu, Fu = with_unused_first(P, F)
        for lab, ed in specs:
            NP, NF = split_soup(P, F, ed)
            out.append('{%s, %s, 1, {}, %s, 0, %s}' % (label(lab), meshin(P, F), pairs(ed), meshexp(NP, NF)))
        for lab, ed in (("a line of edges across the grid after an unused vertex", [(1, 5), (5, 9), (9, 13)]), ("an edge from the border to the inside after an unused vertex", [(1, 5)])):
            ed2 = [(a + 1, b + 1) for a, b in ed]
            NP, NF = split_soup(Pu, Fu, ed2)
            out.append('{%s, %s, 1, {}, %s, 0, %s}' % (label(lab), meshin(Pu, Fu), pairs(ed2), meshexp(NP, NF)))
        NP, NF = split_soup(Pc, Fc, [(0, 1), (1, 5), (5, 4), (4, 0)])
        out.append('{%s, %s, 1, {}, %s, 0, %s}' % (label("the four edges of one cube face"), meshin(Pc, Fc), pairs([(0, 1), (1, 5), (5, 4), (4, 0)]), meshexp(NP, NF)))
    return out


def mirror_mesh(with_near, axis):
    """vertices 0..6 as listed, 7 has a partner at the end of the list (vertex 9) on this axis, 8 has none; with_near adds a near partner of vertex 0 on each axis (10 11 12)"""
    P = [(1.0, 2.0, 3.0), (-1.0, 2.0, 3.0), (1.0, -2.0, 3.0), (1.0, 2.0, -3.0), (0.0, 2.0, 3.0), (1.0, 0.0, 3.0), (1.0, 2.0, 0.0), (0.5, 1.0, 1.5), (0.25, -3.0, 2.5)]
    m = list(P[7])
    m[axis] = -m[axis]
    P.append(tuple(m))
    if with_near:
        P += [(-1.0, 2.0, 3.0625), (1.0, -2.0625, 3.0), (1.0, 2.0, -3.0625)]
    return P


def mirror_cases(axis):
    out = []

    def expect(P, sel, thr, ext):
        res = set()
        for v in sel:
            m = list(P[v])
            m[axis] = -m[axis]
            best, bd = -1, thr
            for w, q in enumerate(P):
                d = norm(sub(q, tuple(m)))
                if d < bd or (d == bd and best < 0):
                    best, bd = w, d
            if best >= 0:
                assert sum(1 for q in P if norm(sub(q, tuple(m))) == bd) == 1, "tie in the mirror search"
                res.add(best)
        if ext:
            res |= set(sel)
        return sorted(res)

    for near in (False, True):
        P = mirror_mesh(near, axis)
        tag = "with near partners" if near else "plain"
        for lab, sel, thr, ext in (("one vertex", [0], 1e-4, 0), ("its partner", [(1, 2, 3)[axis]], 1e-4, 0), ("a vertex on the mirror plane", [4 + axis], 1e-4, 0),
                                   ("a vertex whose partner is the last vertex", [7], 1e-4, 0), ("a vertex without partner", [8], 1e-4, 0), ("the last vertex", [9], 1e-4, 0),
                                   ("several, replacing", [0, 4 + axis, 7, 8], 1e-4, 0), ("several, extending", [0, 4 + axis, 7, 8], 1e-4, 1),
                                   ("no vertex selected", [], 1e-4, 0), ("no vertex selected, extending", [], 1e-4, 1)):
            out.append('{%s, %s, %s, %d, %s, %d, 0, %s}' % (label("%s: %s" % (tag, lab)), meshin(P, []), ints(sel), axis, num(thr), ext, ints(expect(P, sel, thr, ext))))
    P = mirror_mesh(True, axis)
    near_idx = 10 + axis  # the near partner of vertex 0 on this axis
    for lab, sel, thr in (("near partner found when the threshold equals its distance", [near_idx], 0.0625), ("near partner missed when the threshold is half its distance", [near_idx], 0.03125),
                          ("near partner found with a wide threshold", [near_idx], 0.5), ("exact partner beats the near one", [0], 0.5), ("every vertex, wide threshold", list(range(len(P))), 0.0625),
                          ("two selected vertices with the same counterpart give it once", [(1, 2, 3)[axis], near_idx], 0.0625)):
        out.append('{%s, %s, %s, %d, %s, 0, 0, %s}' % (label(lab), meshin(P, []), ints(sel), axis, num(thr), ints(expect(P, sel, thr, 0))))
    PN = len(P)
    for lab, sel in (("vertex past the end", [99]), ("vertex one past the last", [PN]), ("negative vertex", [-1])):
        out.append('{%s, %s, %s, %d, 1e-4, 0, 1, {}}' % (label(lab), meshin(P, []), ints(sel), axis))
    out.append('{%s, %s, {0}, 3, 1e-4, 0, 1, {}}' % (label("axis 3 does not exist"), meshin(P, [])))
    out.append('{%s, %s, {0}, -1, 1e-4, 0, 1, {}}' % (label("axis -1 does not exist"), meshin(P, [])))
    return out


# ================================================================ rows
FACTORY_M, FACTORY_D = "mesh-subd-sculpt", "direct-modeling"
ROWS = []


def row(rid, test, kind, op, statement, rest, clauses, corpus, tol, cases_name, cases, checks, fact=None):
    ROWS.append(dict(id=rid, test=test, kind=kind, op=op, statement=statement, rest=rest, clauses=clauses, corpus=corpus, tol=tol, name=cases_name, cases=cases, checks=checks))


def falloff_row(num_, kind, nice, formula, inside_text):
    FCASES = falloff_cases(kind)
    row("D8-BLENDER-CENSUS-%04d" % num_, "FamCensusModelingFalloff%s" % kind.capitalize(), "falloff", "FalloffWeight with the %s curve" % kind,
        "Proportional-editing falloff curve %s (kernel FalloffWeight with that curve): for an influence radius r > 0 and a distance d from the selection, %s; beyond the radius the weight is 0; a negative distance and a radius that is zero or negative are refused with an invalid-argument error." % (nice, inside_text),
        "how the reference application names, previews and selects the curve in its editing options, its extra shapes and the way the distance to the selection is measured on its geometry",
        [("c1", "the weight at distances from 0 to exactly the radius equals the closed form (%s) for radii 1 and 2.5" % formula), ("c2", "the weight is 0 for distances beyond the radius"),
         ("c3", "a negative distance and a radius of zero or below are refused with an invalid-argument error")],
        "table of %d cases for radii 1 and 2.5 (7 distances up to the radius, 3 beyond) and %d refusals, expected values from the closed form in tools/xo/family_harness/gen_census_modeling.py" % (len([c for c in FCASES if c.endswith(", 0}") or c.endswith(", 1}")]), len([c for c in FCASES if not (c.endswith(", 0}") or c.endswith(", 1}"))])),
        {"class": "ABS", "threshold": "1e-12 on the weight"}, "falloff_%s" % kind, FCASES,
        [("c1", "CheckFalloffInside"), ("c2", "CheckFalloffBeyond"), ("c3", "CheckFalloffThrows")])


falloff_row(1827, "smooth", "Smooth", "1 - (3 s^2 - 2 s^3) with s = d / r", "the weight is 1 - (3 s^2 - 2 s^3) with s = d / r (the smooth step, 1 at the selection and 0 at the radius, with zero slope at both)")
falloff_row(1828, "sphere", "Sphere", "sqrt(1 - s^2) with s = d / r", "the weight is sqrt(1 - s^2) with s = d / r (a quarter circle, 1 at the selection and 0 at the radius)")
falloff_row(1829, "root", "Root", "sqrt(1 - s) with s = d / r", "the weight is sqrt(1 - s) with s = d / r")
falloff_row(1831, "sharp", "Sharp", "(1 - s)^2 with s = d / r", "the weight is (1 - s)^2 with s = d / r")
falloff_row(1832, "linear", "Linear", "1 - s with s = d / r", "the weight is 1 - d / r")
falloff_row(1833, "constant", "Constant", "1 up to and including the radius", "the weight is 1 for every distance up to and including the radius")

for rid_n, conn, nice, txt in ((1823, 0, "straight distance", "the straight-line distance from the vertex to the nearest selected vertex"),
                               (1824, 1, "connected geometry only", "the length of the shortest path along mesh edges from the vertex to the nearest selected vertex, so a vertex that no chain of edges joins to the selection does not move")):
    row("D8-BLENDER-CENSUS-%04d" % rid_n, "FamCensusModelingProportional%s" % ("Straight" if not conn else "Connected"), "prop", "ProportionalMove",
        "Proportional move (kernel ProportionalMove%s): the selected vertices move by the offset and every other vertex by the offset times the falloff weight of %s, within the influence radius; faces and vertex count are kept and normals stored on the mesh are dropped from the result; a radius that is not finite and positive, an offset that is not finite and a selected vertex outside the mesh are refused with an invalid-argument error." % (", connected_only" if conn else ", straight distance", txt),
        "how the reference application shows and adjusts the influence circle, its screen-space and locked-geometry variants, and its random and inverse-square curves",
        [("c1", "every vertex position equals the selected offset times the weight of the nearest selected vertex (%s), for linear, smooth, sharp, constant, root and sphere curves" % ("path length along edges" if conn else "straight distance")),
         ("c2", "the vertex count and the corner lists of every face are unchanged and cached vertex and face normals of the input are not kept"), ("c3", "a radius that is zero, negative, infinite or not a number, an offset with a non-finite component and a selected vertex out of range are refused with an invalid-argument error")],
        "table of 15 cases on a 5 x 2 vertex quad strip with a separate triangle, on a small detour mesh and on a quad with two coincident vertices joined by an edge of length zero, and 13 refusals; expected values by a Dijkstra search or direct distances in tools/xo/family_harness/gen_census_modeling.py",
        {"class": "ABS", "threshold": "1e-5 on vertex coordinates (positions are stored as 32-bit floats)"}, "prop_%s" % ("conn" if conn else "straight"), prop_cases(conn),
        [("c1", "CheckPropPositions"), ("c2", "CheckPropTopology"), ("c3", "CheckPropThrows")])

TRS_CASES = trs_cases()
row("D8-BLENDER-CENSUS-1850", "FamCensusModelingClearTransform", "trs", "ClearLocation, ClearRotation and ClearScale",
    "Clear Transform on a local matrix that is a translation times a rotation times a positive scale (kernel ClearLocation, ClearRotation, ClearScale): clearing the location leaves rotation and scale, clearing the rotation leaves location and scale, clearing the scale leaves location and rotation; the check uses an absolute tolerance of 1e-9 (the kernel's convention): a matrix with a shear (two normalised columns whose dot product exceeds 1e-9 in size), a last row that differs from (0, 0, 0, 1) by more than 1e-9 in any entry, or a column of length 1e-9 or less (a zero scale) is refused with an invalid-argument error, while a shear or last-row entry of exactly 1e-9 is accepted; matrices with a negative scale (mirrors) are not claimed.",
    "matrices with a negative scale or negative determinant (mirrors), where the split into rotation and scale is a convention of the kernel that no case pins, the reference application's treatment of parented objects and delta transforms, and applying the cleared values to object data",
    [("c1", "clearing the location gives the product of the rotation and the positive scale with no translation"), ("c2", "clearing the rotation gives the translation times the scale only"),
     ("c3", "clearing the scale gives the translation times the rotation only"),
     ("c4", "a sheared matrix, a matrix with a non-affine last row and a matrix with a zero scale are refused with an invalid-argument error, with a tolerance of 1e-9: just above it (1.001e-9 and 2e-9) they are refused and a scale of that length is accepted; exactly at it a shear or last-row entry is accepted and a scale is refused")],
    "table of %d accepted matrices of positive scale, each cleared three ways (4 products of turns about z, (1,1,0), y and none with scales uniform, anisotropic and unit; 4 products off by 1e-12 in the last row; 6 with a shear or last-row entry of exactly 1e-9; 1 with a scale of 1e-6; 6 with a scale of 1.001e-9 or 2e-9 on one axis of a rotated product), and %d refused matrices each tried three ways (11 shears, projective entries and last diagonal entries between 1e-6 and 1 off the identity, 14 of 1.001e-9 or 2e-9 off it, 3 zero scales, 3 scales of exactly 1e-9 and 1 of 1e-12), expected matrices built in Python from Rodrigues rotations; no mirrored matrix is in the table" % (TRS_COUNT["accepted_inputs"], TRS_COUNT["refused"]),
    {"class": "ABS", "threshold": "1e-9 on every matrix entry"}, "trs", TRS_CASES,
    [("c1", "CheckTrs, 0"), ("c2", "CheckTrs, 1"), ("c3", "CheckTrs, 2"), ("c4", "CheckTrsThrows")])

row("D8-BLENDER-CENSUS-1809", "FamCensusModelingPivotBounds", "points", "BoundsCenter",
    "Pivot at the bounds centre (kernel BoundsCenter): the pivot of a set of points is the centre of their axis-aligned bounding box, the midpoint of the smallest and largest coordinate on each axis; an empty set is refused with an invalid-argument error.",
    "how the reference application picks the point set (selected objects, elements or the active one), its other pivot modes and how the pivot is drawn",
    [("c1", "the centre equals the midpoint of the per-axis minimum and maximum, also where it differs from the mean"), ("c2", "an empty point set is refused with an invalid-argument error")],
    "table of 6 point sets (one point, two, skewed, square plus a far point, negative, duplicated) and the empty set, expected centres from min/max in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "bounds", points_cases(0), [("c1", "CheckPointsCentre, 0"), ("c2", "CheckPointsThrows, 0")])

row("D8-BLENDER-CENSUS-1812", "FamCensusModelingPivotMedian", "points", "MedianCenter",
    "Pivot at the median point (kernel MedianCenter): the pivot of a set of points is their arithmetic mean on each axis, so duplicated points count each time; an empty set is refused with an invalid-argument error.",
    "how the reference application picks the point set, its other pivot modes and how the pivot is drawn",
    [("c1", "the centre equals the exact mean of the coordinates, also where it differs from the bounds centre"), ("c2", "an empty point set is refused with an invalid-argument error")],
    "table of 6 point sets (one point, two, skewed, square plus a far point, negative, duplicated) and the empty set, expected means by exact rational arithmetic in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "median", points_cases(1), [("c1", "CheckPointsCentre, 1"), ("c2", "CheckPointsThrows, 1")])

row("D8-BLENDER-CENSUS-1858", "FamCensusModelingCursorToGrid", "snap", "SnapToGrid",
    "Move to grid (kernel SnapToGrid): each coordinate of a point goes to the nearest multiple of the spacing, an exactly half-way value to the larger multiple; a spacing that is zero or negative is refused with an invalid-argument error.",
    "which point is moved (the 3D cursor, a selection or an object), the grid shown in the viewport and its subdivision levels",
    [("c1", "every coordinate equals the nearest multiple of the spacing, with half-way values going up, for positive and negative values"), ("c2", "a zero or negative spacing is refused with an invalid-argument error")],
    "table of 7 points on spacings 1, 0.25, 2.5, 4 and 10 including half-way and just-below-half-way values, and 4 refusals, expected values by exact rational arithmetic (fractions) in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "snap", snap_cases(), [("c1", "CheckSnap"), ("c2", "CheckSnapThrows")])

row("D8-BLENDER-CENSUS-1855", "FamCensusModelingSelectionToCursor", "moveto", "MoveSelectionTo",
    "Selection to cursor (kernel MoveSelectionTo): moving a set of points to a target either translates the whole set so that its pivot lands on the target and the points keep their distances to each other, or puts every point on the target.",
    "how the reference application chooses the pivot of a selection of objects or elements, undo and the cursor itself",
    [("c1", "with offsets kept, every point is translated by the target minus the pivot"), ("c2", "without keeping offsets, every point equals the target")],
    "table of 3 point sets in each of the two modes, expected points by vector arithmetic in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "moveto", moveto_cases(), [("c1", "CheckMoveTo, 1"), ("c2", "CheckMoveTo, 0")])

AX_ALL = ["none", "x", "y", "z", "xy", "xz", "yz"]
ROT_Z30 = rot_matrix((0, 0, 1), math.radians(30))
ROT_ODD = rot_matrix((1, 2, 2), math.radians(40))
ROT_Y90 = rot_matrix((0, 1, 0), math.pi / 2)
DELTAS = [(3.0, 4.0, 5.0), (-1.0, 0.5, 2.0), (0.0, 0.0, 0.0)]

row("D8-BLENDER-CENSUS-1846", "FamCensusModelingAxisConstraint", "constrain", "ConstrainMove",
    "Limit a move to one axis (kernel ConstrainMove with X, Y or Z): the move keeps only its component along the chosen axis of the frame, in the global frame, for the global frame and rotated frames, and with no constraint it is unchanged.",
    "how the reference application picks the axis from a key press or a gizmo handle, its display of the constraint line and the pixel-to-distance mapping of the drag",
    [("c1", "the constrained move equals the delta's projection on the chosen axis column of the frame, and equals the delta with no constraint")],
    "table of 3 frames (global, turned about z 30 degrees, turned about (1,2,2) 40 degrees) x 4 constraints (none, X, Y, Z) x 3 moves, expected vectors by dot products in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "axis",
    constrain_cases([("global", IDENT), ("rotated z30", ROT_Z30), ("rotated odd", ROT_ODD)], ["none", "x", "y", "z"], DELTAS), [("c1", "CheckConstrain")])

row("D8-BLENDER-CENSUS-1847", "FamCensusModelingPlaneConstraint", "constrain", "ConstrainMove",
    "Limit a move to a plane (kernel ConstrainMove with XY, XZ or YZ): the move keeps its components along the two axes of the plane of the frame and loses the one along the third, so it equals the delta minus its component along the plane normal, for the global frame and rotated frames.",
    "how the reference application picks the plane from a key press or a gizmo handle and the drawing of the constraint plane",
    [("c1", "the constrained move equals the sum of the delta's projections on the two plane axis columns of the frame")],
    "table of 3 frames (global, turned about z 30 degrees, turned about (1,2,2) 40 degrees) x 3 planes x 3 moves, expected vectors by dot products in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "plane",
    constrain_cases([("global", IDENT), ("rotated z30", ROT_Z30), ("rotated odd", ROT_ODD)], ["xy", "xz", "yz"], DELTAS), [("c1", "CheckConstrain")])

row("D8-BLENDER-CENSUS-1845", "FamCensusModelingTypedMove", "constrain", "NumericMove",
    "Type a value during a move (kernel NumericMove): a typed distance along one constrained axis moves by that distance along the axis column of the frame, negative values the other way, 0 not at all; a typed value without a single axis (no constraint or a plane) is refused with an invalid-argument error.",
    "how the reference application parses typed text, units, several typed values at once and the on-screen readout",
    [("c1", "the move equals the typed value times the chosen axis column of the frame"), ("c2", "a request without a single axis is refused with an invalid-argument error")],
    "table of 3 frames x 3 axes x 3 values and 4 refusals, expected vectors by scaling the frame column in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "typed", numeric_cases(), [("c1", "CheckNumeric"), ("c2", "CheckNumericThrows")])

row("D8-BLENDER-CENSUS-1815", "FamCensusModelingWorldAxes", "constrain", "ConstrainMove with the identity frame",
    "World axes for a transform (kernel ConstrainMove with the identity frame): constraining a move to X, Y or Z keeps that one global coordinate, constraining to XY, XZ or YZ zeroes the third, and with no constraint the move is unchanged.",
    "how the reference application selects the world frame from its orientation menu, the gizmo drawing and the other frame kinds",
    [("c1", "the constrained move equals the delta with the unconstrained coordinates zeroed, for all seven constraint choices")],
    "table of 7 constraint choices x 3 moves in the global frame, expected vectors by zeroing coordinates in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "world", constrain_cases([("global", IDENT)], AX_ALL, DELTAS), [("c1", "CheckConstrain")])

row("D8-BLENDER-CENSUS-1816", "FamCensusModelingObjectAxes", "constrain", "ConstrainMove with an object's rotation frame",
    "Object axes for a transform (kernel ConstrainMove given the rotation matrix of the object): the move is projected on the object's own X, Y and Z axes, which are the columns of its rotation matrix, so a move along an object axis is kept and one across it is lost, for all seven constraint choices.",
    "how the reference application derives the rotation of an object from its Euler, quaternion or axis-angle settings and its parents, and the other frame kinds",
    [("c1", "for each rotation matrix the constrained move equals the sum of the delta's projections on the kept columns of that matrix")],
    "table of 2 rotated frames (about z 30 degrees, about (1,2,2) 40 degrees) x 7 constraint choices x 3 moves, expected vectors by dot products in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "object", constrain_cases([("object turned z30", ROT_Z30), ("object turned odd", ROT_ODD)], AX_ALL, DELTAS), [("c1", "CheckConstrain")])

row("D8-BLENDER-CENSUS-1821", "FamCensusModelingParentAxes", "constrain", "ConstrainMove with a parent's rotation frame",
    "Parent axes for a transform (kernel ConstrainMove given the world rotation matrix of the parent): the move is projected on the parent's X, Y and Z axes, the columns of the parent's rotation matrix, for a parent turned a quarter turn about y and a parent turned about (1,2,2).",
    "how the reference application finds the parent of an object, the fall-back for an object without a parent, and frames that carry scale or shear",
    [("c1", "for each parent rotation matrix the constrained move equals the sum of the delta's projections on the kept columns of that matrix")],
    "table of 2 parent rotations (quarter turn about y, 40 degrees about (1,2,2)) x 7 constraint choices x 3 moves, expected vectors by dot products in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on vector components"}, "parent", constrain_cases([("parent turned y90", ROT_Y90), ("parent turned odd", ROT_ODD)], AX_ALL, DELTAS), [("c1", "CheckConstrain")])

row("D8-BLENDER-CENSUS-0545", "FamCensusModelingPushPull", "pushpull", "PushPull",
    "Push/pull toward or from a centre (kernel PushPull): a point moves along the line to the centre by the distance, toward it for a positive value, away for a negative one, past it when the distance exceeds the gap, and not at all for 0; a point whose gap to the centre is at most 1e-300 stays (the kernel convention: no direction is defined that close, and a gap of 1e-298 does move), so a point on the centre stays.",
    "how the reference application drives the tool with the mouse, its handling of several selected elements at once, normal-based offsets and undo",
    [("c1", "the new position equals the point plus the unit direction to the centre times the distance, and a point on the centre is unchanged")],
    "table of 9 cases (toward, away, 3-4-5 diagonal, past the centre, zero, off-origin centre, point on the centre, a gap of 1e-298 that moves and a gap of exactly 1e-300 that stays, the kernel convention), expected points by vector arithmetic in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "pushpull", pushpull_cases(), [("c1", "CheckPushPull")])

row("D8-BLENDER-CENSUS-0543", "FamCensusModelingSlideEdges", "slide", "SlideEdgeLoop",
    "Slide a loop of edges along its rails (kernel SlideEdgeLoop): a factor f >= 0 moves each vertex the fraction f of its own rail toward its positive rail end, a negative factor the fraction |f| toward its negative end (rails of different length give different distances), clamped to [-1, 1] when asked, running past the rail end when not; lists of different sizes and a factor that is not finite are refused with an invalid-argument error.",
    "how the reference application finds the rails of a selected edge loop on real topology, its even and flipped options and correction of surrounding faces",
    [("c1", "the slid positions equal the vertices moved the factor fraction toward the chosen rail ends, with and without clamping"), ("c2", "rail lists of the wrong size and a non-finite factor are refused with an invalid-argument error")],
    "table of 9 slides on a 3-vertex loop with rails of different lengths and directions in all three coordinates, and 4 refusals, expected positions by linear interpolation in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on coordinates"}, "slide", slide_cases(), [("c1", "CheckSlide"), ("c2", "CheckSlideThrows")])

row("D8-BLENDER-CENSUS-0552", "FamCensusModelingCurveTilt", "tilt", "TiltNormal",
    "Change the tilt of a curve point (kernel TiltNormal): the unit normal of the point turns about the unit tangent by the tilt angle, right-handed about the tangent, after removing any component of the given normal along the tangent; a normal parallel to the tangent or of zero length is refused with an invalid-argument error.",
    "how the reference application stores and interpolates tilt along a curve, its mouse-driven angle input and its display of the frame",
    [("c1", "the result equals n cos(a) + (t x n) sin(a) for the unit tangent t and the unit normal n made perpendicular to it"), ("c2", "a normal parallel to the tangent and a zero normal are refused with an invalid-argument error")],
    "table of 7 turns (quarter, half, negative, zero, tilted tangent, normal with a tangent part, full turn) and 2 refusals, expected normals from Rodrigues' formula in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-12 on components"}, "tilt", tilt_cases(), [("c1", "CheckTilt"), ("c2", "CheckTiltThrows")])

row("D8-BLENDER-CENSUS-0003", "FamCensusModelingFaceSetExtract", "extract", "FacesInSet and ExtractFaces",
    "Extract a face set to a new mesh (kernel FacesInSet then ExtractFaces): the faces whose set id equals the chosen id are listed in ascending order, and extracting a list of faces with thickness 0 gives a new mesh of exactly those faces (each once, in ascending order, with its corners in the original order) and the vertices they use (kept in the order of the original vertices), so its face, vertex and edge counts, total area, vertex positions and face corner lists equal the closed-form construction, and vertices that no chosen face uses are not in it; an empty list, a face out of range and a negative or non-finite thickness are refused with an invalid-argument error.",
    "the reference application's face-set storage and display, the new object it creates with its name, transform and materials, deletion of the original faces and the thickened-solid option (extraction with a thickness above 0, which the table does not run)",
    [("c1", "the listed faces of each set id equal the faces carrying that id in ascending order, an unused id gives an empty list"),
     ("c2", "with thickness 0 the extracted mesh has the face, vertex and edge counts, total area, vertex positions in the original vertex order and face corner lists of the chosen faces, each face once however often it is listed and with no unused vertex"),
     ("c3", "an empty list, a face index out of range and a negative, infinite or not-a-number thickness are refused with an invalid-argument error")],
    "10 set-id cases, 8 extractions with thickness 0 from a quad grid, a triangle strip and a cube, and 6 refusals; expected values by counting in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-5 on areas and positions; counts and lists exact"}, "extract", extract_cases(), [("c1", "CheckFaceSetFaces"), ("c2", "CheckExtract"), ("c3", "CheckExtractThrows")])
ROWS[-1]["extra_cases"] = ("set_for_extract", face_set_cases())

row("D8-BLENDER-CENSUS-1877", "FamCensusModelingRestrictToFaceSet", "faceset", "FacesInSet",
    "Restrict to a face set (kernel FacesInSet): given one set id per face, the faces of a chosen set are the indices of the entries equal to it, in ascending order, also for set id 0 and negative ids; an id that no face has gives an empty list.",
    "how the reference application paints, hides and stores face sets and how a brush is limited to the set under its first dab",
    [("c1", "the returned faces equal the indices carrying the chosen id in ascending order, and an unused id or an empty id list gives no faces")],
    "table of 10 cases (six faces in three sets, an unused id, zero and negative ids, one face, no faces, all faces), expected lists by scanning in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "EXACT", "threshold": "index lists exact"}, "faceset", face_set_cases(), [("c1", "CheckFaceSetFaces")])

row("D8-BLENDER-CENSUS-1876", "FamCensusModelingRestrictToConnected", "linked", "LinkedFaces",
    "Restrict to the connected area (kernel LinkedFaces): from a seed face the area is every face reachable across shared edges, including faces that share an edge with three faces, and excludes a face that only touches the area at a vertex and a separate island; a seed outside the mesh is refused with an invalid-argument error.",
    "how the reference application uses the area under the brush as the seed, its option to flood by vertices instead of edges and its display",
    [("c1", "the faces equal the breadth-first reachable set over shared edges, sorted ascending"), ("c2", "a seed past the end and a negative seed are refused with an invalid-argument error")],
    "table of 6 seeds on a mesh with a 2 x 2 grid, a quad touching one corner vertex, two triangles on one edge and an island, and 2 refusals; expected sets by breadth-first search in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "EXACT", "threshold": "index lists exact"}, "linked", linked_cases(), [("c1", "CheckLinked"), ("c2", "CheckLinkedThrows")])

row("D8-BLENDER-CENSUS-0548", "FamCensusModelingRipRegion", "split", "SplitOffFaces",
    "Rip a region of faces (kernel SplitOffFaces): the edges between a listed face and an unlisted face are split, so every vertex is copied once per group of incident faces still joined through unsplit edges; nothing moves, so the face count and total area stay and the vertex and edge counts, vertex positions in result order and face corner lists equal the closed-form split (the group of faces with the lowest face index keeps the vertex, further groups get new vertices numbered after the original ones, vertex by vertex, and vertices no face uses are dropped); listing no face or all faces changes nothing; a face index out of range is refused with an invalid-argument error.",
    "which side of the rip the cursor decides, the reference application's rip fill and merge options, selection after the rip and moving the ripped vertices",
    [("c1", "the vertex, edge and face counts, the total area, the vertex positions in result order and the face corner lists equal the union-find split of the input, also with an unused vertex in front"), ("c2", "a face index out of range is refused with an invalid-argument error")],
    "table of 10 rips on a 3 x 3 quad grid and a cube and 2 refusals; expected values by flood fill around each vertex, with the numbering rule of the statement, in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-5 on area and positions; counts exact"}, "rip_region", split_cases(0), [("c1", "CheckSplit, 0"), ("c2", "CheckSplitThrows")])

row("D8-BLENDER-CENSUS-0549", "FamCensusModelingRipEdge", "split", "SplitMeshEdges",
    "Rip along edges (kernel SplitMeshEdges): each vertex is copied once per group of incident faces that stay joined through the edges not listed, so a single inner edge changes nothing, a chain of edges across the mesh separates it, an edge from the border into the inside copies the border vertex, an edge that is not in the mesh is ignored and the order of an edge's two vertices does not matter; positions are kept, the face count and total area stay, and the numbering of the copies is as for Rip a region.",
    "how the reference application picks the edges and the side at the cursor, its fill option, a rip that starts at a vertex and selection after the rip",
    [("c1", "the vertex, edge and face counts, the total area, the vertex positions in result order and the face corner lists equal the union-find split of the input, also with an unused vertex in front")],
    "table of 11 edge lists on a 3 x 3 quad grid and a cube, expected values by flood fill around each vertex, with the numbering rule of the statement, in tools/xo/family_harness/gen_census_modeling.py",
    {"class": "ABS", "threshold": "1e-5 on area and positions; counts exact"}, "rip_edge", split_cases(1), [("c1", "CheckSplit, 1")])

for rid_n, axis, an in ((1839, 0, "X"), (1840, 1, "Y"), (1841, 2, "Z")):
    row("D8-BLENDER-CENSUS-%04d" % rid_n, "FamCensusModelingMirror%s" % an, "mirror", "MirroredVertices on axis %d" % axis,
        "Mirror along %s (kernel MirroredVertices with axis %d): for each selected vertex the counterpart is the vertex nearest to its mirror image in the plane through the origin normal to the %s axis, found only within the threshold (a distance equal to the threshold counts); a vertex on the plane is its own counterpart, a vertex without one contributes nothing, and with extend the selected vertices are kept as well; the result is sorted without duplicates; a vertex out of range and an axis outside 0 to 2 are refused with an invalid-argument error." % (an, axis, an),
        "how the reference application applies the mirror to edits and strokes as they happen, its topology-based pairing, bisect and clipping options and vertex-group name mirroring",
        [("c1", "the counterparts equal the nearest vertex to the mirror image within the threshold, replacing or extending the selection, for exact and near partners and at the threshold"),
         ("c2", "a vertex out of range and an axis outside 0 to 2 are refused with an invalid-argument error")],
        "table of %d cases on a vertex set with exact and near partners, including both sides of the threshold, a counterpart at the end of the list and a doubled counterpart, and 5 refusals; expected values by direct search in tools/xo/family_harness/gen_census_modeling.py" % (20 + 6),
        {"class": "EXACT", "threshold": "index lists exact"}, "mirror_%s" % an.lower(), mirror_cases(axis), [("c1", "CheckMirror"), ("c2", "CheckMirrorThrows")])


# ================================================================ emit
def emit_data():
    types = {"falloff": "FalloffCase", "prop": "PropCase", "trs": "TrsCase", "points": "PointsCase", "snap": "SnapCase", "moveto": "MoveToCase", "constrain": "ConstrainCase",
             "pushpull": "PushPullCase", "slide": "SlideCase", "tilt": "TiltCase", "extract": "ExtractCase", "faceset": "FaceSetCase", "linked": "LinkedCase", "split": "SplitCase", "mirror": "MirrorCase"}
    out = ["// GENERATED by tools/xo/family_harness/gen_census_modeling.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms, exact fractions, Dijkstra, union-find, breadth-first search), not from the code under test.",
           "#pragma once", "", "#include <vector>", "", '#include "../fam_census_modeling_types.h"', "", "namespace %s {" % NS, ""]
    for r in ROWS:
        out.append("inline const std::vector<%s> k_%s = {" % (types[r["kind"]], r["name"]))
        out.extend("    " + c + "," for c in r["cases"])
        out.append("};")
        if "extra_cases" in r:
            nm, cs = r["extra_cases"]
            out.append("inline const std::vector<FaceSetCase> k_%s = {" % nm)
            out.extend("    " + c + "," for c in cs)
            out.append("};")
        out.append("")
    out.append("}  // namespace %s" % NS)
    return "\n".join(out) + "\n"


def emit_tests():
    out = ["// GENERATED by tools/xo/family_harness/gen_census_modeling.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_census_modeling_data.h through fam_census_modeling_support.h.",
           '#include "data/fam_census_modeling_data.h"', '#include "fam_census_modeling_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        out.append("D8_EXTRA_TEST(%s) {" % r["test"])
        out.append("  const auto& cases = %s::k_%s;" % (NS, r["name"]))
        for cid, fn in r["checks"]:
            out.append("  // clause: %s %s" % (r["id"], cid))
            if fn == "CheckFaceSetFaces" and r["kind"] == "extract":
                out.append('  %s::%s("%s", %s::k_%s);' % (NS, fn, r["id"], NS, r["extra_cases"][0]))
            elif "," in fn:
                f, a = [x.strip() for x in fn.split(",")]
                out.append('  %s::%s("%s", cases, %s);' % (NS, f, r["id"], a))
            else:
                out.append('  %s::%s("%s", cases);' % (NS, fn, r["id"]))
        out.append("}")
        out.append("")
    return "\n".join(out)


def emit_rows():
    rows = []
    for i, r in enumerate(ROWS):
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "statement": r["statement"], "rest": r["rest"], "split_id": "D8-BLENDER-SPLITB-%d" % (4701 + i),
                     "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "corpus": r["corpus"], "tolerance": r["tol"],
                     "notes": "P2 census1 2026-12-24: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_census_modeling_tests.cpp, data from tools/xo/family_harness/gen_census_modeling.py) of the existing kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in D8-BLENDER-SPLITB-%d; the functions take their inputs by const reference or by value, so that the input is unchanged is not checked; comparison with Blender's own output data is not claimed." % (r["op"], 4701 + i)})
    return json.dumps(rows, indent=1, sort_keys=True) + "\n"


def main():
    outputs = {OUT_DATA: emit_data(), OUT_TESTS: emit_tests(), OUT_ROWS: emit_rows()}
    check = "--check" in sys.argv
    bad = 0
    for path, text in outputs.items():
        if check:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS: " + path)
                bad += 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    if check:
        sys.exit(1 if bad else 0)
    print("rows %d" % len(ROWS))


main()
