#!/usr/bin/env python3
"""Oracle generator of the census-eight family: 18 Blender census rows of the mesh-subd-sculpt and direct-modeling factories that the
kernel covers with a small mesh function (add-primitive tools, extrude and spin, vertex smoothing, shrink/fatten, inflate, sculpt masks
from cavity and boundary, face-set initialisation, sharp-edge marking, bisect).

Every expected value is computed here, in pure Python, from textbook constructions (the primitives built from their defining
formulas, Laplacian averaging, vertex normals from Newell vectors, breadth-first search, union-find, polygon clipping by a plane) and
never by calling the C++ under test.  The extrude and spin tables reuse the pure-Python constructions of gen_meshops.py with new inputs.
Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_census_eight_data.h   tables
  dino8-kernel/tests/extra/fam_census_eight_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/census_eight_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import json, math, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_meshops as G  # vector helpers, small meshes, measures and the extrude / spin constructions (pure Python oracle code)

ROOT = G.ROOT
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_census_eight_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_census_eight_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/census_eight_rows.json")
NS = "fam_census_eight"
SPLIT0 = 5851
add, sub, mul, dot, cross, norm = G.add, G.sub, G.mul, G.dot, G.cross, G.norm
INF = float("inf")
NAN = float("nan")
RING = [(1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 0.0, 1.0), (1.0, 0.0, 1.0)]


def f17(x):
    if isinstance(x, float) and math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    if isinstance(x, float) and math.isinf(x):
        return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    return "%.17g" % x


def pt(p): return "{%s,%s,%s}" % (f17(p[0]), f17(p[1]), f17(p[2]))
def pts(ps): return "{" + ",".join(pt(p) for p in ps) + "}"
def ints(v): return "{" + ",".join(str(int(i)) for i in v) + "}"
def dbls(v): return "{" + ",".join(f17(float(x)) for x in v) + "}"
def meshlit(P, F): return "{%s,%s}" % (pts(P), "{" + ",".join(ints(f) for f in F) + "}")
def b(x): return 1 if x else 0


def f32(x):
    return struct.unpack("f", struct.pack("f", x))[0]


# ---------------------------------------------------------------- small meshes
def tri_grid(n, scale=1.0):
    """(n + 1) x (n + 1) vertices on z = 0, every cell split by the diagonal from its lower-left to its upper-right corner into two upward triangles"""
    P = [(scale * i, scale * j, 0.0) for j in range(n + 1) for i in range(n + 1)]
    F = []
    for j in range(n):
        for i in range(n):
            a = j * (n + 1) + i
            F.append([a, a + 1, a + n + 2])
            F.append([a, a + n + 2, a + n + 1])
    return P, F


def with_point(mesh, k, z):
    P, F = mesh
    P = list(P)
    P[k] = (P[k][0], P[k][1], z)
    return P, F


def unit0(a):
    n = norm(a)
    return mul(a, 1.0 / n) if n > 0.0 else (0.0, 0.0, 0.0)


def neighbours(P, F):
    nb = [set() for _ in P]
    for f in F:
        for k in range(len(f)):
            a, b2 = f[k], f[(k + 1) % len(f)]
            nb[a].add(b2)
            nb[b2].add(a)
    return nb


def octahedron():
    P = [(1.0, 0.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0), (0.0, 0.0, -1.0)]
    F = []
    for sx in (0, 1):
        for sy in (2, 3):
            for sz in (4, 5):
                tri = [sx, sy, sz]
                n = G.newell2(P, tri)
                c = tuple(sum(P[v][k] for v in tri) / 3.0 for k in range(3))
                F.append(tri if dot(n, c) > 0 else [tri[0], tri[2], tri[1]])
    return P, F


# ---------------------------------------------------------------- primitives (from their defining formulas)
def orient_out(P, F):
    """turn every face so that its Newell vector points away from the mesh centre of a convex solid"""
    c = tuple(sum(p[k] for p in P) / len(P) for k in range(3))
    out = []
    for f in F:
        n = G.newell2(P, f)
        fc = tuple(sum(P[v][k] for v in f) / len(f) for k in range(3))
        out.append(f if dot(n, sub(fc, c)) > 0 else list(reversed(f)))
    return out


def cap_faces(ring, up):
    r = list(ring) if up else list(reversed(ring))
    if len(r) <= 4:
        return [r]
    return [[r[0], r[k], r[k + 1]] for k in range(1, len(r) - 1)]  # a convex polygon of m > 4 corners is stored as m - 2 triangles


def prim_cube(size):
    h = size / 2.0
    P = [(h * (2 * (i & 1) - 1), h * (2 * ((i >> 1) & 1) - 1), h * (2 * ((i >> 2) & 1) - 1)) for i in range(8)]
    F = [[0, 2, 3, 1], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5], [4, 5, 7, 6]]
    return P, orient_out(P, F)


def prim_cylinder(n, r, depth, fill):
    P = [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), -depth / 2.0) for i in range(n)]
    P += [(p[0], p[1], depth / 2.0) for p in P]
    F = [[i, (i + 1) % n, n + (i + 1) % n, n + i] for i in range(n)]
    top, bot = list(range(n, 2 * n)), list(range(n))
    if fill == 1:
        F += cap_faces(top, True) + cap_faces(bot, False)
    elif fill == 2:
        for ring, z, up in ((top, depth / 2.0, True), (bot, -depth / 2.0, False)):
            c = len(P)
            P.append((0.0, 0.0, z))
            for i in range(n):
                a, b2 = ring[i], ring[(i + 1) % n]
                F.append([c, a, b2] if up else [c, b2, a])
    return P, orient_out(P, F) if fill else F


def prim_uvsphere(s, rings, R):
    P = [(0.0, 0.0, R)]
    for k in range(1, rings):
        th = math.pi * k / rings
        for i in range(s):
            ph = 2 * math.pi * i / s
            P.append((R * math.sin(th) * math.cos(ph), R * math.sin(th) * math.sin(ph), R * math.cos(th)))
    P.append((0.0, 0.0, -R))
    F = []
    ring = lambda k, i: 1 + (k - 1) * s + i % s
    for i in range(s):
        F.append([0, ring(1, i), ring(1, i + 1)])
    for k in range(1, rings - 1):
        for i in range(s):
            F.append([ring(k, i), ring(k + 1, i), ring(k + 1, i + 1), ring(k, i + 1)])
    for i in range(s):
        F.append([len(P) - 1, ring(rings - 1, i + 1), ring(rings - 1, i)])
    return P, orient_out(P, F)


def prim_icosphere(sub_levels, R):
    t = (1.0 + math.sqrt(5.0)) / 2.0
    base = []
    for a in (-1.0, 1.0):
        for c in (-t, t):
            base += [(0.0, a, c), (a, c, 0.0), (c, 0.0, a)]
    P = [unit0(p) for p in base]
    edge = min(norm(sub(P[i], P[j])) for i in range(12) for j in range(i + 1, 12))
    F = [[i, j, k] for i in range(12) for j in range(i + 1, 12) for k in range(j + 1, 12)
         if all(abs(norm(sub(P[x], P[y])) - edge) < 1e-9 for x, y in ((i, j), (j, k), (i, k)))]
    assert len(F) == 20
    for _ in range(sub_levels - 1):
        mid, nf = {}, []

        def m(a, b2):
            key = (min(a, b2), max(a, b2))
            if key not in mid:
                mid[key] = len(P)
                P.append(unit0(add(P[a], P[b2])))
            return mid[key]
        for a, b2, c in F:
            ab, bc, ca = m(a, b2), m(b2, c), m(c, a)
            nf += [[a, ab, ca], [b2, bc, ab], [c, ca, bc], [ab, bc, ca]]
        F = nf
    P = [mul(p, R) for p in P]
    return P, orient_out(P, F)


def prim_cone(vert, rad, R, H, cap):
    P = []
    for k in range(vert):
        r = R * (1.0 - k / vert)
        P += [(r * math.cos(2 * math.pi * i / rad), r * math.sin(2 * math.pi * i / rad), H * k / vert) for i in range(rad)]
    apex = len(P)
    P.append((0.0, 0.0, H))
    F = []
    for k in range(vert - 1):
        for i in range(rad):
            j = (i + 1) % rad
            F.append([k * rad + i, k * rad + j, (k + 1) * rad + j, (k + 1) * rad + i])
    for i in range(rad):
        F.append([(vert - 1) * rad + i, (vert - 1) * rad + (i + 1) % rad, apex])
    if cap:
        c = len(P)
        P.append((0.0, 0.0, 0.0))
        for i in range(rad):
            F.append([c, (i + 1) % rad, i])
    return P, orient_out(P, F)


def prim_case(label, kind, P, F, i1=0, i2=0, d1=0.0, d2=0.0, fill=0, sphere=0.0):
    ex = G.expect_of(P, F, False)
    lo = tuple(min(P[v][k] for v in G.used(P, F)) for k in range(3))
    hi = tuple(max(P[v][k] for v in G.used(P, F)) for k in range(3))
    return dict(kind="prim", label=label, lit='{"%s", %d, %d, %d, %s, %s, 0.0, %d, 0, %d, %d, %d, %s, %s, %d, %s, %s, %s}' % (
        label, kind, i1, i2, f17(d1), f17(d2), fill, ex["V"], ex["E"], ex["F"], f17(ex["area"]), f17(ex["volume"]), b(ex["closed"]), pt(lo), pt(hi), f17(sphere)))


def prim_bad(label, kind, i1=0, i2=0, d1=1.0, d2=1.0, fill=0):
    return dict(kind="prim", label=label, lit='{"%s", %d, %d, %d, %s, %s, 0.0, %d, 1, 0, 0, 0, 0.0, 0.0, 0, {0,0,0}, {0,0,0}, 0.0}' % (label, kind, i1, i2, f17(d1), f17(d2), fill))


def cube_cases():
    out = []
    for s in (2.0, 1.0, 3.5, 0.25):
        P, F = prim_cube(s)
        out.append(prim_case("size %g" % s, 0, P, F, d1=s))
        assert abs(G.area_volume(P, F)[0] - 6 * s * s) < 1e-12 and abs(G.area_volume(P, F)[1] - s ** 3) < 1e-9
    for s in (0.0, -1.0, NAN, INF):
        out.append(prim_bad("size %s" % s, 0, d1=s))
    return out


def cylinder_cases():
    out = []
    for n, r, d, fill in ((3, 1.0, 2.0, 1), (5, 2.0, 1.0, 1), (8, 1.0, 2.0, 1), (8, 1.5, 3.0, 0), (6, 1.0, 1.0, 2), (12, 0.5, 4.0, 1), (4, 1.0, 2.0, 1), (7, 3.0, 0.5, 2), (5, 0.5, 1.0, 2)):
        P, F = prim_cylinder(n, r, d, fill)
        out.append(prim_case("%d sides radius %g depth %g fill %d" % (n, r, d, fill), 1, P, F, i1=n, d1=r, d2=d, fill=fill))
        if fill:
            assert abs(G.area_volume(P, F)[1] - n / 2.0 * r * r * math.sin(2 * math.pi / n) * d) < 1e-9
    for lab, n, r, d in (("2 sides", 2, 1.0, 1.0), ("radius 0", 8, 0.0, 1.0), ("radius -1", 8, -1.0, 1.0), ("depth 0", 8, 1.0, 0.0), ("depth -2", 8, 1.0, -2.0), ("radius NaN", 8, NAN, 1.0)):
        out.append(prim_bad(lab, 1, i1=n, d1=r, d2=d, fill=1))
    return out


def ico_cases():
    out = []
    for sl, R in ((1, 1.0), (2, 1.0), (3, 2.0), (4, 0.5), (8, 1.0)):
        P, F = prim_icosphere(sl, R)
        out.append(prim_case("subdivisions %d radius %g" % (sl, R), 2, P, F, i1=sl, d1=R, sphere=R))
        assert len(F) == 20 * 4 ** (sl - 1) and len(G.used(P, F)) == 10 * 4 ** (sl - 1) + 2
    for lab, sl, R in (("subdivisions 0", 0, 1.0), ("subdivisions 9", 9, 1.0), ("radius 0", 2, 0.0), ("radius -1", 2, -1.0)):
        out.append(prim_bad(lab, 2, i1=sl, d1=R))
    return out


def uv_cases():
    out = []
    for s, r, R in ((3, 2, 1.0), (4, 3, 1.0), (8, 4, 2.0), (6, 6, 0.5), (32, 16, 1.0), (5, 2, 1.5)):
        P, F = prim_uvsphere(s, r, R)
        out.append(prim_case("%d segments %d rings radius %g" % (s, r, R), 3, P, F, i1=s, i2=r, d1=R, sphere=R))
        assert len(G.used(P, F)) == s * (r - 1) + 2 and len(F) == s * r and len(G.edges_of(F)) == s * (2 * r - 1)
    for lab, s, r, R in (("2 segments", 2, 4, 1.0), ("1 ring", 8, 1, 1.0), ("radius 0", 8, 4, 0.0), ("radius -1", 8, 4, -1.0), ("radius infinite", 8, 4, INF)):
        out.append(prim_bad(lab, 3, i1=s, i2=r, d1=R))
    return out


def cone_cases():
    out = []
    for vert, rad, R, H, cap in ((1, 3, 1.0, 2.0, 1), (2, 4, 1.0, 1.0, 1), (3, 6, 2.0, 3.0, 1), (4, 8, 1.0, 2.0, 0), (2, 5, 1.5, 1.0, 1), (1, 12, 0.5, 4.0, 1)):
        P, F = prim_cone(vert, rad, R, H, cap)
        out.append(prim_case("%d rows %d sides radius %g height %g cap %d" % (vert, rad, R, H, cap), 4, P, F, i1=vert, i2=rad, d1=R, d2=H, fill=cap))
        if cap:
            assert abs(G.area_volume(P, F)[1] - rad / 2.0 * R * R * math.sin(2 * math.pi / rad) * H / 3.0) < 1e-9
    for lab, vert, rad, R, H in (("0 rows", 0, 6, 1.0, 1.0), ("2 sides", 2, 2, 1.0, 1.0), ("radius 0", 2, 6, 0.0, 1.0), ("height -1", 2, 6, 1.0, -1.0), ("height 0", 2, 6, 1.0, 0.0), ("height NaN", 2, 6, 1.0, NAN)):
        out.append(prim_bad(lab, 4, i1=vert, i2=rad, d1=R, d2=H, fill=1))
    return out


# ---------------------------------------------------------------- smooth vertices
def smooth_oracle(P, F, factor, repeat, ax, only):
    nb = neighbours(P, F)
    cur = [tuple(p) for p in P]
    act = [True if not only else (i in only) for i in range(len(P))]
    for _ in range(repeat):
        nxt = list(cur)
        for v in range(len(cur)):
            if not act[v] or not nb[v]:
                continue
            mean = tuple(sum(cur[w][k] for w in nb[v]) / len(nb[v]) for k in range(3))
            nxt[v] = tuple(cur[v][k] + (factor * (mean[k] - cur[v][k]) if ax[k] else 0.0) for k in range(3))
        cur = nxt
    return cur


def smooth_case(label, mesh, factor, repeat, ax=(1, 1, 1), only=(), throws=False):
    P, F = mesh
    exp = []
    if not throws:
        full = smooth_oracle(P, F, factor, repeat, ax, set(only))
        exp = [full[v] for v in G.used(P, F)]  # a vertex no face uses is dropped, the others keep their order
    return dict(kind="smooth", label=label, lit='{"%s", %s, %s, %d, %d, %d, %d, %s, %d, %s}' % (
        label, meshlit(P, F), f17(factor), repeat, ax[0], ax[1], ax[2], ints(only), b(throws), pts(exp)))


def smooth_cases():
    bumpy = with_point(G.grid(3, 3), 5, 1.0)
    bumpy = with_point(bumpy, 10, -0.5)
    cube = G.cube()
    return [
        smooth_case("bumpy 3x3 sheet, factor 0.5, once", bumpy, 0.5, 1),
        smooth_case("bumpy 3x3 sheet, factor 1, once: every vertex jumps to its neighbour mean", bumpy, 1.0, 1),
        smooth_case("bumpy 3x3 sheet, factor 1, twice: the second round reads the first", bumpy, 1.0, 2),
        smooth_case("bumpy 3x3 sheet, factor 0.25, three rounds", bumpy, 0.25, 3),
        smooth_case("bumpy 3x3 sheet, factor 0: nothing moves", bumpy, 0.0, 4),
        smooth_case("bumpy 3x3 sheet, zero rounds: nothing moves", bumpy, 0.7, 0),
        smooth_case("bumpy 3x3 sheet, x axis only", bumpy, 0.5, 2, ax=(1, 0, 0)),
        smooth_case("bumpy 3x3 sheet, y and z axes", bumpy, 0.5, 2, ax=(0, 1, 1)),
        smooth_case("bumpy 3x3 sheet, only vertex 5 moves", bumpy, 0.5, 1, only=(5,)),
        smooth_case("bumpy 3x3 sheet, vertices 5 and 10 move, two rounds", bumpy, 0.5, 2, only=(5, 10)),
        smooth_case("bumpy 3x3 sheet, only the first vertex (a corner)", bumpy, 0.5, 1, only=(0,)),
        smooth_case("bumpy 3x3 sheet, the first and the last vertex", bumpy, 0.5, 1, only=(0, 15)),
        smooth_case("fan around the last vertex, listed first in the face list: the vertices keep their order", ([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (4.0, 1.0, 0.0), (4.0, 3.0, 1.0), (2.0, 4.0, 0.0), (1.0, 1.0, 2.0)], [[0, 1, 5], [1, 2, 5], [2, 3, 5], [3, 4, 5]]), 0.5, 1),
        smooth_case("a vertex no face uses (index 2) is dropped, the others keep their order", ([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (9.0, 9.0, 9.0), (2.0, 2.0, 1.0), (0.0, 2.0, 0.0)], [[0, 1, 3], [0, 3, 4]]), 0.5, 1),
        smooth_case("cube, factor 0.5", cube, 0.5, 1),
        smooth_case("regular tetrahedron, factor 0.3, twice", G.rtetra(), 0.3, 2),
        smooth_case("factor above 1", bumpy, 1.5, 1, throws=True),
        smooth_case("factor just above 1", bumpy, 1.0000000001, 1, throws=True),
        smooth_case("factor below 0", bumpy, -0.01, 1, throws=True),
        smooth_case("factor not a number", bumpy, NAN, 1, throws=True),
        smooth_case("negative round count", bumpy, 0.5, -1, throws=True)]


# ---------------------------------------------------------------- shrink / fatten
def vertex_normals(P, F):
    n = [(0.0, 0.0, 0.0)] * len(P)
    for f in F:
        fn = G.newell2(P, f)
        for v in f:
            n[v] = add(n[v], fn)
    return [unit0(x) for x in n]


def shrink_oracle(P, F, dist, weights, even):
    vn = vertex_normals(P, F)
    fac = [1.0] * len(P)
    if even:
        s, c = [0.0] * len(P), [0] * len(P)
        for f in F:
            fn = G.newell2(P, f)
            if norm(fn) == 0.0:
                continue
            fn = unit0(fn)
            for v in f:
                s[v] += dot(fn, vn[v])
                c[v] += 1
        for v in range(len(P)):
            cc = s[v] / c[v] if c[v] else 0.0
            if cc >= 1e-6:
                fac[v] = 1.0 / cc
    return [add(P[v], mul(vn[v], dist * (weights[v] if weights else 1.0) * fac[v])) for v in range(len(P))]


def shrink_case(label, mesh, dist, weights=(), even=False, throws=False, unused_tail=False):
    P, F = mesh
    P = [tuple(f32(x) for x in p) for p in list(P) + ([(5.0, 5.0, 5.0)] if unused_tail else [])]
    exp = [] if throws else shrink_oracle(P, F, dist, list(weights), even)
    return dict(kind="shrink", label=label, lit='{"%s", %s, %s, %s, %d, %d, %s}' % (label, meshlit(P, F), f17(dist), dbls(weights), b(even), b(throws), pts(exp)))


_d = 3e-4
NEARFOLD = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -math.cos(_d), math.sin(_d))], [[0, 1, 2], [0, 1, 3]])
OPPOSITE = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2], [0, 2, 1]])


def shrink_cases():
    cube, tet, sheet = G.cube(), G.tetra(), G.grid(2, 2)
    cases = [
        shrink_case("cube grown by 0.5, plain", cube, 0.5),
        shrink_case("cube shrunk by 0.25, plain", cube, -0.25),
        shrink_case("cube grown by 0.5, even thickness: every face moves by exactly 0.5", cube, 0.5, even=True),
        shrink_case("cube shrunk by 0.5, even thickness", cube, -0.5, even=True),
        shrink_case("cube, weights 1 and 0 and 0.5 and -1 alternating", cube, 0.6, weights=[1.0, 0.0, 0.5, -1.0, 2.0, 0.0, 1.0, 0.25]),
        shrink_case("cube, weights and even thickness together", cube, 0.4, weights=[1.0, 0.5, 0.5, 1.0, 0.0, 1.0, 0.5, 1.0], even=True),
        shrink_case("tetrahedron grown by 0.3, plain", tet, 0.3),
        shrink_case("tetrahedron grown by 0.3, even thickness", tet, 0.3, even=True),
        shrink_case("flat sheet moved up by 1.5 (normals along +z)", sheet, 1.5),
        shrink_case("flat sheet, even thickness leaves the factor at 1", sheet, 1.5, even=True),
        shrink_case("cube with one vertex no face uses: that vertex stays", cube, 0.5, weights=[1.0] * 9, unused_tail=True),
        shrink_case("a zero-area face before the cube faces is skipped in the even-thickness average", ([p for p in cube[0]] + [(1.0, 0.0, 0.0)], [[0, 8, 1]] + cube[1]), 0.5, even=True),
        shrink_case("two almost opposite faces at one vertex (mean cosine about 2e-4): the step is divided by it", NEARFOLD, 1e-4, even=True),
        shrink_case("two exactly opposite faces at one vertex (mean cosine 0): the step is not divided", OPPOSITE, 0.5, even=True),
        shrink_case("distance NaN", cube, NAN, throws=True),
        shrink_case("distance infinite", cube, INF, throws=True),
        shrink_case("seven weights for eight vertices", cube, 1.0, weights=[1.0] * 7, throws=True),
        shrink_case("a weight that is not a number", cube, 1.0, weights=[1.0, 1.0, 1.0, NAN, 1.0, 1.0, 1.0, 1.0], throws=True)]
    # the closed form of the statement: with even thickness the cube [0, 2]^3 grows to [-d, 2 + d]^3
    d = 0.5
    P2 = shrink_oracle(cube[0], cube[1], d, [], True)
    assert all(abs(abs(p[k] - 1.0) - (1.0 + d)) < 1e-12 for p in P2 for k in range(3))
    return cases


# ---------------------------------------------------------------- inflate
def fan_vertex_normals(P, F):
    """each triangle of the fan from the first corner of a face adds its own cross product (twice its area times its normal) to its three corners"""
    n = [(0.0, 0.0, 0.0)] * len(P)
    for f in F:
        for k in range(1, len(f) - 1):
            c = cross(sub(P[f[k]], P[f[0]]), sub(P[f[k + 1]], P[f[0]]))
            for v in (f[0], f[k], f[k + 1]):
                n[v] = add(n[v], c)
    return [unit0(x) if norm(x) > 1e-12 else x for x in n]


def inflate_case(label, mesh, strength, expected=None):
    P, F = mesh
    P = [tuple(f32(x) for x in p) for p in P]
    vn = fan_vertex_normals(P, F)
    exp = [add(P[v], mul(vn[v], strength)) for v in range(len(P))]
    return dict(kind="inflate", label=label, lit='{"%s", %s, %s, %s}' % (label, meshlit(P, F), f17(strength), pts(exp)))


def inflate_cases():
    ico = prim_icosphere(1, 1.0)
    return [
        inflate_case("regular icosahedron, strength 0.6: each vertex moves out along its radius", ico, 0.6),
        inflate_case("regular icosahedron, strength -0.4: each vertex moves in", ico, -0.4),
        inflate_case("regular icosahedron, strength 0: nothing moves", ico, 0.0),
        inflate_case("regular tetrahedron, strength 0.5", G.rtetra(), 0.5),
        inflate_case("octahedron, strength 0.25", octahedron(), 0.25),
        inflate_case("flat 2x2 sheet raised by 1.5", G.grid(2, 2), 1.5),
        inflate_case("flat 2x2 sheet lowered by 0.75", G.grid(2, 2), -0.75),
        inflate_case("one bent quad: a corner of the quad takes only the triangles of the diagonal from the first to the third corner", ([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 1.0), (0.0, 2.0, 0.0)], [[0, 1, 2, 3]]), 0.5),
        inflate_case("bent quads in a sheet with a corner raised", with_point(G.grid(2, 2), 4, 1.0) if False else ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 1.0), (2.0, 1.0, 0.0), (0.0, 2.0, 0.0), (1.0, 2.0, 0.0), (2.0, 2.0, 0.0)], G.grid(2, 2)[1]), -0.25)]


# ---------------------------------------------------------------- cavity mask
def cavity_oracle(P, F, gain):
    nb = neighbours(P, F)
    nsum = [(0.0, 0.0, 0.0)] * len(P)
    for f in F:
        n = (0.0, 0.0, 0.0)
        for i in range(1, len(f) - 1):
            n = add(n, cross(sub(P[f[i]], P[f[0]]), sub(P[f[i + 1]], P[f[0]])))
        for v in f:
            nsum[v] = add(nsum[v], n)
    out = []
    for v in range(len(P)):
        n = unit0(nsum[v])
        if not nb[v] or norm(n) == 0.0:
            out.append(0.0)
            continue
        mean = tuple(sum(P[w][k] - P[v][k] for w in nb[v]) / len(nb[v]) for k in range(3))
        out.append(f32(min(1.0, max(0.0, gain * dot(n, mean)))))
    return out


def cavity_case(label, mesh, gain, throws=False, unused_tail=False):
    P, F = mesh
    P = list(P) + ([(9.0, 9.0, 9.0)] if unused_tail else [])
    if unused_tail == "head":
        P = [(9.0, 9.0, 9.0)] + list(mesh[0])
        F = [[v + 1 for v in f] for f in F]
    exp = [] if throws else cavity_oracle(P, F, gain)
    return dict(kind="cavity", label=label, lit='{"%s", %s, %s, %d, %s}' % (label, meshlit(P, F), f17(gain), b(throws), dbls(exp)))


def moved_by(mesh, d):
    return [add(p, d) for p in mesh[0]], mesh[1]


def cavity_cases(first):
    base = tri_grid(4)
    dent = with_point(base, 12, -0.5)
    crest = with_point(base, 12, 0.5)
    pit = with_point(with_point(dent, 6, -0.25), 18, -0.25)
    cancel = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [0, 2, 1], [1, 2, 3]])
    if first:
        cases = [
            cavity_case("dent in the middle of a 4x4 triangle sheet, gain 1", dent, 1.0),
            cavity_case("same dent, gain 0.5 halves the value", dent, 0.5),
            cavity_case("crest in the middle: the crest vertex itself gets 0", crest, 1.0),
            cavity_case("flat sheet: everything 0", base, 3.0),
            cavity_case("three dents of different depth, gain 1", pit, 1.0),
            cavity_case("the same dent with the sheet moved far from the origin (10, -7, 3)", moved_by(dent, (10.0, -7.0, 3.0)), 1.0),
            cavity_case("the quad sheet dent moved far from the origin (-6, 9, 4)", moved_by(with_point(G.grid(4, 4), 12, -0.5), (-6.0, 9.0, 4.0)), 1.0),
            cavity_case("a vertex no face uses gets 0", dent, 1.0, unused_tail=True),
            cavity_case("a vertex no face uses in front of the others gets 0 and the others are unaffected", dent, 1.0, unused_tail="head"),
            cavity_case("dent in the middle of a 4x4 quad sheet, gain 1", with_point(G.grid(4, 4), 12, -0.5), 1.0),
            cavity_case("bent quad sheet, gain 1.5", ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.5), (0.0, 1.0, 0.0), (1.0, 1.0, -0.5), (2.0, 1.0, 0.0), (0.0, 2.0, 0.0), (1.0, 2.0, 0.25), (2.0, 2.0, 0.0)], G.grid(2, 2)[1]), 1.5)]
    else:
        cases = [
            cavity_case("dent depth 0.5, gain 2: the product is exactly 1", dent, 2.0),
            cavity_case("dent depth 0.5, gain 1.9999: just below 1", dent, 1.9999),
            cavity_case("dent depth 0.5, gain 40: clamped to 1", dent, 40.0),
            cavity_case("crest with a large gain still clamps at 0", crest, 40.0),
            cavity_case("vertex 0 of two opposite triangles has cancelling normals and gets 0", cancel, 1.0),
            cavity_case("gain 0", dent, 0.0, throws=True),
            cavity_case("negative gain", dent, -1.0, throws=True),
            cavity_case("gain not a number", dent, NAN, throws=True),
            cavity_case("infinite gain", dent, INF, throws=True)]
    return cases


# ---------------------------------------------------------------- boundary mask
def edge_faces(F):
    ef = {}
    for fi, f in enumerate(F):
        for k in range(len(f)):
            if f[k] == f[(k + 1) % len(f)]:
                continue
            ef.setdefault(tuple(sorted((f[k], f[(k + 1) % len(f)]))), []).append(fi)
    return ef


def boundary_oracle(P, F, mode, sets, steps):
    ef = edge_faces(F)
    adj = [set() for _ in P]
    dist = [-1] * len(P)
    front = []
    for (a, b2), fl in ef.items():
        adj[a].add(b2)
        adj[b2].add(a)
        edge_boundary = len(fl) == 1 if mode == 0 else any(sets[f] != sets[fl[0]] for f in fl)
        if edge_boundary:
            for v in (a, b2):
                if dist[v] < 0:
                    dist[v] = 0
                    front.append(v)
    while front:
        nxt = []
        for v in front:
            for w in adj[v]:
                if dist[w] < 0:
                    dist[w] = dist[v] + 1
                    nxt.append(w)
        front = nxt
    return [f32(1.0 - d / (steps + 1.0)) if 0 <= d <= steps else 0.0 for d in dist]


def boundary_case(label, mesh, mode, sets, steps, throws=False, unused_tail=False):
    P, F = mesh
    P = list(P) + ([(9.0, 9.0, 9.0)] if unused_tail else [])
    exp = [] if throws else boundary_oracle(P, F, mode, sets, steps)
    return dict(kind="boundary", label=label, lit='{"%s", %s, %d, %s, %d, %d, %s}' % (label, meshlit(P, F), mode, ints(sets), steps, b(throws), dbls(exp)))


def boundary_cases():
    grid, tg = G.grid(3, 3), tri_grid(3)
    left_right = [0 if (i % 3) < 2 else 1 for i in range(9)]  # quad columns 0 and 1 form set 0, column 2 set 1
    tri_sets = [0 if (fi // 2 % 3) < 2 else 1 for fi in range(18)]
    return [
        boundary_case("3x3 quad sheet, boundary alone (steps 0)", grid, 0, [], 0),
        boundary_case("3x3 quad sheet, one step falls to 0.5", grid, 0, [], 1),
        boundary_case("3x3 quad sheet, three steps", grid, 0, [], 3),
        boundary_case("3x3 triangle sheet with diagonals, two steps", tg, 0, [], 2),
        boundary_case("closed cube has no boundary: all 0", G.cube(), 0, [], 2),
        boundary_case("an unused vertex is never reached: 0", grid, 0, [], 2, unused_tail=True),
        boundary_case("the set ids are ignored in mesh mode", grid, 0, [5, 6, 7], 1),
        boundary_case("face sets: two sets side by side, boundary alone", grid, 1, left_right, 0),
        boundary_case("face sets: two sets, three steps (the sheet rim is not a boundary here)", grid, 1, left_right, 3),
        boundary_case("face sets: one set only, nothing is a boundary", grid, 1, [4] * 9, 2),
        boundary_case("face sets on a triangle sheet", tg, 1, tri_sets, 1),
        boundary_case("a corner repeated inside a face: that self edge is ignored and the other edges still count", ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 0, 1, 2]]), 0, [], 0),
        boundary_case("negative step count", grid, 0, [], -1, throws=True),
        boundary_case("face sets: a list with the wrong length", grid, 1, [0, 1], 1, throws=True)]


# ---------------------------------------------------------------- face sets
def faceset_oracle(P, F, mode, angle):
    nrm = [unit0(G.newell2(P, f)) for f in F]
    ef = edge_faces(F)
    par = list(range(len(F)))

    def find(x):
        while par[x] != x:
            par[x] = par[par[x]]
            x = par[x]
        return x
    for fl in ef.values():
        if len(fl) != 2:
            continue
        a, c = fl
        ok = True if mode == 0 else math.acos(max(-1.0, min(1.0, dot(nrm[a], nrm[c])))) <= angle * math.pi / 180.0 + 1e-9
        if ok:
            par[find(a)] = find(c)
    ids, num, out = {}, 0, []
    for i in range(len(F)):
        r = find(i)
        if r not in ids:
            num += 1
            ids[r] = num
        out.append(ids[r])
    return out


def faceset_case(label, mesh, mode, angle, throws=False):
    P, F = mesh
    exp = [] if throws else faceset_oracle(P, F, mode, angle)
    return dict(kind="faceset", label=label, lit='{"%s", %s, %d, %s, %d, %s}' % (label, meshlit(P, F), mode, f17(angle), b(throws), ints(exp)))


def two_cubes(gap):
    P, F = G.cube()
    P2 = [(p[0] + gap, p[1] + (gap if gap == 2.0 else 0.0), p[2] + (gap if gap == 2.0 else 0.0)) for p in P]
    return P + P2, F + [[v + 8 for v in f] for f in F]


def hinge_strip(angles):
    """a strip of unit quads along x, quad i turned by angles[i] degrees about its shared edge relative to quad i - 1"""
    P = [(0.0, 0.0, 0.0), (0.0, 1.0, 0.0)]
    F = []
    d, tot = (1.0, 0.0), 0.0
    for a in angles:
        tot += math.radians(a)
        last = P[-2:]
        step = (math.cos(tot), 0.0, math.sin(tot))
        nxt = [add(last[0], step), add(last[1], step)]
        base = len(P)
        P += nxt
        F.append([base - 2, base, base + 1, base - 1])
    return P, F


def exact_limit_degrees():
    """a limit in degrees whose limit + 1e-9 (as the kernel adds it) equals acos(0) exactly, so an edge of 90 degrees sits on the threshold"""
    target = math.acos(0.0)
    d = (target - 1e-9) * 180.0 / math.pi
    for _ in range(400):
        d = math.nextafter(d, 0.0)
    for _ in range(800):
        if (d * math.pi / 180.0) + 1e-9 == target:
            return d
        d = math.nextafter(d, 1000.0)
    return None


def reversed_grid(n, rotate):
    P, F = G.grid(n, n)
    F = [f[(i % 4) if rotate else 0:] + f[:(i % 4) if rotate else 0] for i, f in enumerate(F)]
    return P, list(reversed(F))


def tilted_flat_pair(n):
    """two coplanar quads side by side in a plane with the integer normal n"""
    a, b2, c = n
    e1 = (b2, -a, 0.0) if (a or b2) else (1.0, 0.0, 0.0)
    e2 = cross(n, e1)
    P = [(0.0, 0.0, 0.0), e1, add(e1, e2), e2, mul(e1, 2.0), add(mul(e1, 2.0), e2)]
    return P, [[0, 1, 2, 3], [1, 4, 5, 2]]


TWO_QUADS_FIRST = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, -1.0, 0.0), (0.0, -1.0, 0.0)], [[0, 1, 2, 3], [1, 0, 5, 4]])
TWO_QUADS_LAST = (TWO_QUADS_FIRST[0], [[1, 2, 3, 0], [0, 5, 4, 1]])


def shuffled(mesh, order):
    return mesh[0], [mesh[1][i] for i in order]


def faceset_cases():
    cube = G.cube()
    inter = two_cubes(2.0)
    interleaved = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (5.0, 0.0, 0.0), (6.0, 0.0, 0.0), (5.0, 1.0, 0.0)],
                   [[0, 1, 2], [3, 4, 5], [0, 2, 1], [3, 5, 4]])
    triple = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0), (1.0, 1.0, 0.0)],
              [[0, 1, 2], [0, 1, 3], [0, 1, 4], [1, 5, 2]])
    return [
        faceset_case("one cube is one loose part", cube, 0, 30.0),
        faceset_case("two cubes far apart are two loose parts", two_cubes(5.0), 0, 30.0),
        faceset_case("two cubes sharing no vertex index are two parts also when they touch in space", inter, 0, 30.0),
        faceset_case("faces of two pieces in interleaved order are numbered by first appearance", interleaved, 0, 30.0),
        faceset_case("three triangles on one edge are not joined across it, a fourth joins the first by a normal edge", triple, 0, 30.0),
        faceset_case("loose parts ignore the angle", cube, 0, 0.0),
        faceset_case("cube, regions at 0 degrees: six sets", cube, 1, 0.0),
        faceset_case("cube, regions at 89.9 degrees: six sets", cube, 1, 89.9),
        faceset_case("cube, regions at exactly 90 degrees: one set", cube, 1, 90.0),
        faceset_case("cube, regions at 180 degrees: one set", cube, 1, 180.0),
        faceset_case("strip with a 40 degree fold, limit 39.5", hinge_strip([0.0, 0.0, 40.0]), 1, 39.5),
        faceset_case("strip with a 40 degree fold, limit 40.5", hinge_strip([0.0, 0.0, 40.0]), 1, 40.5),
        faceset_case("strip of quads each turned 20 degrees from the one before, limit 25: chain neighbours, one set", hinge_strip([0.0, 20.0, 20.0, 20.0]), 1, 25.0),
        faceset_case("same strip, limit 15: four sets", hinge_strip([0.0, 20.0, 20.0, 20.0]), 1, 15.0),
        faceset_case("flat 3x3 sheet listed in reverse order with turned corner lists: one set", reversed_grid(3, True), 1, 30.0),
        faceset_case("the same sheet as loose parts: one set", reversed_grid(3, True), 0, 30.0),
        faceset_case("strip with a 120 degree fold, limit 119", hinge_strip([0.0, 0.0, 120.0]), 1, 119.0),
        faceset_case("strip with a 120 degree fold, limit 121", hinge_strip([0.0, 0.0, 120.0]), 1, 121.0),
        faceset_case("cube, limit 1e-8 degrees under 90: the angle exceeds it by less than 1e-9 radian, one set", cube, 1, 90.0 - 1e-8),
        faceset_case("cube, limit 1e-6 degrees under 90: the angle exceeds it by about 1.7e-8 radian, six sets", cube, 1, 90.0 - 1e-6),
        faceset_case("two quads whose shared edge is the first edge of both lists: one set", TWO_QUADS_FIRST, 1, 30.0),
        faceset_case("two quads whose shared edge is the last edge of both lists: one set", TWO_QUADS_LAST, 1, 30.0),
        faceset_case("two quads on a shared edge as loose parts: one set", TWO_QUADS_FIRST, 0, 30.0),
        faceset_case("strip of three flat quads listed first, last, middle: one set (the middle one is reached from the first)", shuffled(hinge_strip([0.0, 0.0, 0.0]), [0, 2, 1]), 1, 30.0),
        faceset_case("the same strip as loose parts: one set", shuffled(hinge_strip([0.0, 0.0, 0.0]), [0, 2, 1]), 0, 30.0),
        *[faceset_case("two coplanar quads in a plane with normal (%g, %g, %g): one set" % n, tilted_flat_pair(n), 1, 1.0) for n in ((1.0, 2.0, 2.0), (2.0, 3.0, 6.0), (3.0, 4.0, 12.0), (1.0, 1.0, 1.0), (2.0, 2.0, 1.0), (5.0, 1.0, 7.0), (7.0, 11.0, 13.0), (3.0, 5.0, 8.0), (1.0, 3.0, 7.0), (9.0, 2.0, 4.0))],
        faceset_case("no faces: no ids", ([(0.0, 0.0, 0.0)], []), 1, 30.0),
        *([faceset_case("cube, limit chosen so that limit + 1e-9 radian equals the 90 degree angle exactly: one set", cube, 1, exact_limit_degrees())] if exact_limit_degrees() else []),
        faceset_case("negative angle", cube, 1, -1.0, throws=True),
        faceset_case("angle not a number", cube, 1, NAN, throws=True),
        faceset_case("infinite angle", cube, 1, INF, throws=True),
        faceset_case("negative angle also refused for loose parts", cube, 0, -5.0, throws=True)]


# ---------------------------------------------------------------- sharp edges
def sharp_oracle(P, F, angle):
    nrm = [unit0(G.newell2(P, f)) for f in F]
    out = []
    for e, fl in sorted(edge_faces(F).items()):
        if len(fl) != 2:
            continue
        if math.acos(max(-1.0, min(1.0, dot(nrm[fl[0]], nrm[fl[1]])))) > angle * math.pi / 180.0 + 1e-9:
            out.append(e)
    return out


def sharp_case(label, mesh, angle, throws=False):
    P, F = mesh
    exp = [] if throws else sharp_oracle(P, F, angle)
    return dict(kind="sharp", label=label, lit='{"%s", %s, %s, %d, {%s}}' % (label, meshlit(P, F), f17(angle), b(throws), ",".join("{%d,%d}" % e for e in exp)))


def folded_flat(n):
    """a quad and the same quad turned over on top of it: two faces on four edges, with opposite normals along the integer vector n"""
    a, b2, c = n
    e1 = (b2, -a, 0.0) if (a or b2) else (1.0, 0.0, 0.0)
    e2 = cross(n, e1)
    P = [(0.0, 0.0, 0.0), e1, add(e1, e2), e2]
    return P, [[0, 1, 2, 3], [0, 3, 2, 1]]


def sharp_cases():
    cube = G.cube()
    fold60 = hinge_strip([0.0, 60.0])
    return [
        sharp_case("cube, limit 89.9: all twelve edges", cube, 89.9),
        sharp_case("cube, limit 90 exactly: an edge at the limit is not sharp", cube, 90.0),
        sharp_case("cube, limit 90.1: none", cube, 90.1),
        sharp_case("cube, limit 0: all twelve", cube, 0.0),
        sharp_case("cube, limit 180: none", cube, 180.0),
        sharp_case("two quads folded by 60 degrees, limit 59", fold60, 59.0),
        sharp_case("two quads folded by 60 degrees, limit 61", fold60, 61.0),
        sharp_case("regular tetrahedron (dihedral 70.53), limit 70", G.rtetra(), 70.0),
        sharp_case("regular tetrahedron, limit 71", G.rtetra(), 71.0),
        sharp_case("flat sheet, limit 0: coplanar neighbours are not sharp, boundary edges are never listed", G.grid(2, 2), 0.0),
        sharp_case("three triangles on one edge: that edge has three faces and is never listed", ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [0, 1, 3], [0, 1, 4]]), 0.0),
        sharp_case("two quads folded by 120 degrees, limit 119", hinge_strip([0.0, 120.0]), 119.0),
        sharp_case("two quads folded by 120 degrees, limit 121", hinge_strip([0.0, 120.0]), 121.0),
        sharp_case("two quads folded by 150 degrees, limit 149", hinge_strip([0.0, 150.0]), 149.0),
        sharp_case("cube, limit 1e-8 degrees under 90: within 1e-9 radian of the limit counts as at the limit, none", cube, 90.0 - 1e-8),
        sharp_case("cube, limit 1e-6 degrees under 90: about 1.7e-8 radian over the limit, all twelve", cube, 90.0 - 1e-6),
        *([sharp_case("cube, limit chosen so that limit + 1e-9 radian equals the 90 degree angle exactly: none", cube, exact_limit_degrees())] if exact_limit_degrees() else []),
        *[sharp_case("a quad folded flat onto itself along (%g, %g, %g), limit 179: all four edges" % n, folded_flat(n), 179.0) for n in ((1.0, 2.0, 2.0), (2.0, 3.0, 6.0), (3.0, 4.0, 12.0), (1.0, 1.0, 1.0), (2.0, 2.0, 1.0), (5.0, 1.0, 7.0), (7.0, 11.0, 13.0), (3.0, 5.0, 8.0))],
        sharp_case("negative angle", cube, -1.0, throws=True),
        sharp_case("angle not a number", cube, NAN, throws=True),
        sharp_case("infinite angle", cube, INF, throws=True)]


# ---------------------------------------------------------------- bisect (convex clipping)
def clip_poly(poly, n, d, keep_pos):
    """Sutherland-Hodgman: the part of a polygon with sign * (n . p - d) >= 0, plus the crossing points"""
    sgn = 1.0 if keep_pos else -1.0
    out = []
    for k in range(len(poly)):
        a, b2 = poly[k], poly[(k + 1) % len(poly)]
        da, db = sgn * (dot(n, a) - d), sgn * (dot(n, b2) - d)
        if da >= 0:
            out.append(a)
        if (da > 0 and db < 0) or (da < 0 and db > 0):
            t = da / (da - db)
            out.append(add(a, mul(sub(b2, a), t)))
    return out


def poly_area_vec(poly):
    return G.newell2(poly, list(range(len(poly))))


def bisect_expect(P, F, point, normal, keep_pos, fill):
    """area, volume and closedness of the part of the convex solid on one side of the plane, with or without the cut closed"""
    n = unit0(normal)
    d = dot(n, point)
    faces = [clip_poly([P[v] for v in f], n, d, keep_pos) for f in F]
    faces = [f for f in faces if len(f) >= 3 and norm(poly_area_vec(f)) > 1e-12]
    cut = []
    for f in F:
        pf = [P[v] for v in f]
        for k in range(len(pf)):
            a, b2 = pf[k], pf[(k + 1) % len(pf)]
            da, db = dot(n, a) - d, dot(n, b2) - d
            if abs(da) < 1e-12:
                cut.append(a)
            elif (da > 0 and db < 0) or (da < 0 and db > 0):
                cut.append(add(a, mul(sub(b2, a), da / (da - db))))
    uniq = []
    for p in cut:
        if all(norm(sub(p, q)) > 1e-9 for q in uniq):
            uniq.append(p)
    area = sum(0.5 * norm(poly_area_vec(f)) for f in faces)
    vol = sum(dot(f[0], cross(f[k], f[k + 1])) / 6.0 for f in faces for k in range(1, len(f) - 1))
    if fill and len(uniq) >= 3:
        c = tuple(sum(p[k] for p in uniq) / len(uniq) for k in range(3))
        ref = unit0(sub(uniq[0], c))
        side = cross(n, ref)
        uniq.sort(key=lambda p: math.atan2(dot(sub(p, c), side), dot(sub(p, c), ref)))
        outward = mul(n, -1.0 if keep_pos else 1.0)  # away from the kept half
        cap = uniq if dot(poly_area_vec(uniq), outward) > 0 else list(reversed(uniq))
        area += 0.5 * norm(poly_area_vec(cap))
        vol += sum(dot(cap[0], cross(cap[k], cap[k + 1])) / 6.0 for k in range(1, len(cap) - 1))
    return area, vol


def bisect_case(label, mesh, point, normal, fill=False, ci=False, co=False, counts=None, throws=False, whole=None):
    P, F = mesh
    if throws:
        area = vol = 0.0
        closed = False
    elif whole is not None:
        area, vol, closed = whole
    else:
        keep_pos = ci  # clearing the inner (negative) side keeps the positive side
        area, vol = bisect_expect(P, F, point, normal, keep_pos, fill)
        closed = fill and (ci or co)
        if not (ci or co):
            raise ValueError("whole result expected for no clearing")
    V, E, Fc = counts if counts else (-1, -1, -1)
    return dict(kind="bisect", label=label, lit='{"%s", %s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s, %s, %d}' % (
        label, meshlit(P, F), pt(point), pt(normal), b(fill), b(ci), b(co), b(throws), V, E, Fc, f17(area), f17(vol if closed else 0.0), b(closed)))


def bisect_cases():
    cube = G.cube()
    area_vol_whole = G.area_volume(*cube)
    cases = [
        bisect_case("cube cut at z = 1, lower half kept and closed", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 1.0), fill=True, co=True, counts=(8, 12, 6)),
        bisect_case("cube cut at z = 1, upper half kept and closed", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 1.0), fill=True, ci=True, counts=(8, 12, 6)),
        bisect_case("cube cut at x = 0.5, thin slab kept and closed", cube, (0.5, 0.0, 0.0), (1.0, 0.0, 0.0), fill=True, co=True, counts=(8, 12, 6)),
        bisect_case("normal of length 2 gives the same cut as the unit normal", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 2.0), fill=True, co=True, counts=(8, 12, 6)),
        bisect_case("opposite normal keeps the other side with the same name", cube, (0.0, 0.0, 1.0), (0.0, 0.0, -1.0), fill=True, ci=True, counts=(8, 12, 6)),
        bisect_case("cube cut at z = 1, lower half kept, cut left open", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 1.0), co=True, whole=(12.0, 0.0, False), counts=(8, 12, 5)),
        bisect_case("cube cut at z = 1, nothing cleared: both halves stay and the cube is still closed", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 1.0), whole=(area_vol_whole[0], area_vol_whole[1], True), counts=(12, 20, 10)),
        bisect_case("diagonal plane through four cube corners, one side kept and closed", cube, (1.0, 1.0, 1.0), (1.0, 1.0, 0.0), fill=True, co=True, counts=(6, 9, 5)),
        bisect_case("plane x + y + z = 3 through the centre, one half kept and closed", cube, (1.0, 1.0, 1.0), (1.0, 1.0, 1.0), fill=True, co=True),
        bisect_case("plane x + y + z = 2.5 off the centre, the far part kept and closed", cube, (1.0, 1.0, 0.5), (1.0, 1.0, 1.0), fill=True, ci=True),
        bisect_case("plane misses the cube, the near side kept: the cube unchanged", cube, (0.0, 0.0, 5.0), (0.0, 0.0, 1.0), fill=True, co=True, whole=(area_vol_whole[0], area_vol_whole[1], True), counts=(8, 12, 6)),
        bisect_case("plane zero normal", cube, (0.0, 0.0, 1.0), (0.0, 0.0, 0.0), throws=True)]
    return cases


# ---------------------------------------------------------------- extrude / spin (constructions of gen_meshops, new inputs)
NONMANIFOLD = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [0, 1, 3], [0, 1, 4]])


def geo_extrude_region():
    return [G.case_region("cube top face out 0.75", G.cube(), [5], 0.75),
            G.case_region("cube side face in 0.5", G.cube(), [3], -0.5),
            G.case_region("tetrahedron base face out 1.5", G.tetra(), [0], 1.5),
            G.case_region("3x2 sheet, three quads in a row up 2", G.grid(3, 2), [0, 1, 2], 2.0),
            G.case_region("3x2 sheet, quads 0 and 4 form two regions, down 1", G.grid(3, 2), [0, 4], -1.0),
            G.case_region("3x3 sheet, a 2x2 block of four quads up 0.5: the inner edges get no wall", G.grid(3, 3), [0, 1, 3, 4], 0.5),
            G.case_region("cube top and bottom together out 1 (two regions)", G.cube(), [0, 5], 1.0),
            G.case_region("three triangles on one edge, the last two selected: they form one region", NONMANIFOLD, [1, 2], 0.5),
            G.case_region("face index 6 on a cube", G.cube(), [6], 1.0, throws=True),
            G.case_region("face index -1 on a cube", G.cube(), [-1], 1.0, throws=True)]


def geo_extrude_individual():
    return [G.case_indiv("cube top face out 0.75", G.cube(), [5], 0.75),
            G.case_indiv("cube side face in 0.5", G.cube(), [3], -0.5),
            G.case_indiv("tetrahedron slanted face out 0.5", G.tetra(), [3], 0.5),
            G.case_indiv("3x2 sheet, three quads in a row up 1: each quad gets its own walls", G.grid(3, 2), [0, 1, 2], 1.0),
            G.case_indiv("3x3 sheet, centre quad down 0.5", G.grid(3, 3), [4], -0.5),
            G.case_indiv("cube, three faces around one corner out 1", G.cube(), [0, 1, 3], 1.0),
            G.case_indiv("no face listed leaves the cube as it is", G.cube(), [], 1.0),
            G.case_indiv("face index 6 on a cube", G.cube(), [6], 1.0, throws=True),
            G.case_indiv("face index -1 on a cube", G.cube(), [-1], 1.0, throws=True)]


def geo_spin():
    ax = (0.0, 0.0, 1.0)
    o = (0.0, 0.0, 0.0)
    return [G.case_spin("square ring profile, full turn in 12 steps (a closed ring of quads)", RING, o, ax, 2 * math.pi, 12, True),
            G.case_spin("square ring profile, full turn in 3 steps", RING, o, ax, 2 * math.pi, 3, True),
            G.case_spin("square ring profile, half turn in 6 steps (open at both ends)", RING, o, ax, math.pi, 6, True),
            G.case_spin("open line profile, a quarter turn in 3 steps", [(2.0, 0.0, 0.0), (2.0, 0.0, 1.5)], o, ax, math.pi / 2, 3, False),
            G.case_spin("open polyline of three points, full turn in 5 steps", [(1.0, 0.0, 0.0), (2.0, 0.0, 0.5), (1.0, 0.0, 1.0)], o, ax, 2 * math.pi, 5, False),
            G.case_spin("profile around an axis along x through (0, 1, 0), full turn in 4 steps", [(0.0, 2.0, 0.0), (1.0, 2.0, 0.0), (1.0, 3.0, 0.0), (0.0, 3.0, 0.0)], (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), 2 * math.pi, 4, True),
            G.case_spin("axis of length 3 gives the same turn as the unit axis", RING, o, (0.0, 0.0, 3.0), math.pi, 4, True),
            G.case_spin("negative angle turns the other way", RING, o, ax, -math.pi / 2, 3, True),
            G.case_spin("turn 5e-13 short of a full turn still closes the ring", RING, o, ax, 2 * math.pi - 5e-13, 6, True),
            G.case_spin("turn 2e-12 short of a full turn is not a ring", RING, o, ax, 2 * math.pi - 2e-12, 6, True),
            G.case_spin("a full turn the other way closes the ring too", RING, o, ax, -2 * math.pi, 6, True),
            G.case_spin("zero axis", RING, o, (0.0, 0.0, 0.0), math.pi, 4, True, throws=True),
            G.case_spin("zero steps", RING, o, ax, math.pi, 0, True, throws=True),
            G.case_spin("zero iterations", RING, o, ax, math.pi, 4, True, throws=True, iters=0),
            G.case_spin("angle not a number", RING, o, ax, NAN, 4, True, throws=True),
            G.case_spin("screw offset not a number", RING, o, ax, math.pi, 4, True, throws=True, offset=NAN),
            G.case_spin("a single profile point", [(1.0, 0.0, 0.0)], o, ax, math.pi, 4, False, throws=True)]


def geo_spin_dup():
    ax = (0.0, 0.0, 1.0)
    o = (0.0, 0.0, 0.0)
    return [G.case_spin("quarter turn in 2 steps repeated 4 times: a full turn whose last copy is not merged with the first", RING, o, ax, math.pi / 2, 2, True, iters=4),
            G.case_spin("quarter turn in 2 steps repeated 3 times: three quarters, open", RING, o, ax, math.pi / 2, 2, True, iters=3),
            G.case_spin("eighth turn in 1 step repeated twice", RING, o, ax, math.pi / 4, 1, True, iters=2),
            G.case_spin("line profile rising 1 per quarter turn, 3 steps, repeated twice: a helix of two quarters", [(1.5, 0.0, 0.0), (2.5, 0.0, 0.0)], o, ax, math.pi / 2, 3, False, iters=2, offset=1.0),
            G.case_spin("line profile, one turn with offset 2 in 8 steps (screw, not closed)", [(1.5, 0.0, 0.0), (2.5, 0.0, 0.0)], o, ax, 2 * math.pi, 8, False, offset=2.0),
            G.case_spin("zero repeat steps", RING, o, ax, math.pi / 2, 0, True, iters=2, throws=True),
            G.case_spin("zero axis", RING, o, (0.0, 0.0, 0.0), math.pi / 2, 2, True, iters=2, throws=True)]


# ---------------------------------------------------------------- rows
ROWS = []


def row(rid, test, name, kind, op, statement, rest, clauses, corpus, tol, cases):
    ROWS.append(dict(id=rid, test=test, name=name, kind=kind, op=op, statement=statement, rest=rest, clauses=clauses, corpus=corpus, tol=tol, cases=cases))


PRIM_TOL = {"class": "ABS", "threshold": "1e-4 on area and volume, 1e-5 on positions; counts exact"}
POS_TOL = {"class": "ABS", "threshold": "1e-5 on positions; counts exact"}
GEO_CALLS = [("c1", "CheckGeoCounts"), ("c2", "CheckGeoShape"), ("c3", "CheckGeoThrows")]


def prim_row(rid, test, name, op, statement, rest, cases, extra_clause, corpus):
    n_ok = sum(1 for c in cases if ", 0, " in c["lit"]) or 0
    row(rid, test, name, "prim", op, statement, rest,
        [("c1", "the vertex, edge and face counts equal the closed form for the sizes of the table", "CheckPrimCounts"),
         ("c2", "the area, the volume and the closed-manifold flag equal the closed form for the same sizes", "CheckPrimMeasures"),
         ("c3", extra_clause, "CheckPrimExtent"),
         ("c4", "a size or count outside the allowed range is refused with an invalid-argument error", "CheckPrimThrows")],
        corpus, PRIM_TOL, cases)


def geo_row(rid, test, name, op, statement, rest, cases, texts, corpus):
    row(rid, test, name, "geo", op, statement, rest,
        [("c1", texts[0], "fammo::CheckGeoCounts"), ("c2", texts[1], "fammo::CheckGeoShape"), ("c3", texts[2], "fammo::CheckGeoThrows")], corpus,
        {"class": "ABS", "threshold": "1e-4 on area, volume and positions; counts exact"}, cases)


def build_rows():
    cu, cy, ic, uv, co = cube_cases(), cylinder_cases(), ico_cases(), uv_cases(), cone_cases()
    prim_row("D8-BLENDER-CENSUS-0522", "FamCensusEightAddCube", "prim_cube", "MakeCubeMesh",
             "Add Cube (kernel MakeCubeMesh): a cube centred on the origin with the given edge length has 8 vertices, 12 edges and 6 quad faces, the area 6 s^2, the volume s^3 as a closed manifold, and corners at plus and minus half the edge length on every axis; an edge length that is not positive and finite is refused with an invalid-argument error.",
             "the interactive drawing of the cube with the pointer, its placement on the work plane and cursor, the alignment options and the typed values of the tool",
             cu, "the bounding box is the cube from minus to plus half the edge length", "table of 4 sizes and 4 refusals; expected values from the closed forms in tools/xo/family_harness/gen_census_eight.py")
    prim_row("D8-BLENDER-CENSUS-0524", "FamCensusEightAddCylinder", "prim_cylinder", "MakeCylinderMesh",
             "Add Cylinder (kernel MakeCylinderMesh with the three cap choices): a prism of n sides on a circle of the given radius, centred on the origin with its axis along z and the given depth, has 2n side vertices; with n-gon caps the caps are stored as one face for 3 or 4 corners and as n - 2 triangles beyond that, with triangle-fan caps a centre vertex is added to each cap, and without caps the tube is open; the area, the volume (n / 2 r^2 sin(2 pi / n) times the depth for the capped solids) and the bounding box equal the closed form; fewer than 3 sides and a radius or depth that is not positive are refused with an invalid-argument error.",
             "the interactive drawing of the cylinder with the pointer, its placement on the work plane and cursor, the option of a different top radius and the typed values of the tool",
             cy, "the bounding box is the circle extent in x and y (the first vertex on the positive x axis) and plus and minus half the depth in z", "table of 8 shapes and 6 refusals; expected values from the closed forms in tools/xo/family_harness/gen_census_eight.py")
    prim_row("D8-BLENDER-CENSUS-0526", "FamCensusEightAddIcoSphere", "prim_ico", "MakeIcoSphereMesh",
             "Add Ico Sphere (kernel MakeIcoSphereMesh): subdivision level s of the icosahedron has 10 * 4^(s-1) + 2 vertices, 30 * 4^(s-1) edges and 20 * 4^(s-1) triangles, every vertex lies on the sphere of the given radius, and the area and volume of the closed triangle mesh equal the values of the subdivided icosahedron projected on that sphere; a level below 1 or above 8 and a radius that is not positive are refused with an invalid-argument error.",
             "the interactive drawing of the sphere with the pointer, its placement on the work plane and cursor, and the typed values of the tool",
             ic, "every vertex lies on the sphere of the radius and the bounding box is symmetric about the origin", "table of 4 levels and 4 refusals; expected values from an independent subdivision in tools/xo/family_harness/gen_census_eight.py")
    prim_row("D8-BLENDER-CENSUS-0525", "FamCensusEightAddUvSphere", "prim_uv", "MakeUvSphereMesh",
             "Add UV Sphere (kernel MakeUvSphereMesh): s segments and r rings give s (r - 1) + 2 vertices (two poles on the z axis and r - 1 rings of s points), s (2 r - 1) edges and s r faces (triangles at the poles, quads between rings), every vertex on the sphere of the given radius, and the area and volume of the closed polyhedron equal the values built from the ring formulas; fewer than 3 segments, fewer than 2 rings and a radius that is not positive and finite are refused with an invalid-argument error.",
             "the interactive drawing of the sphere with the pointer, its placement on the work plane and cursor, and the typed values of the tool",
             uv, "every vertex lies on the sphere of the radius, the poles give the full extent in z", "table of 6 shapes and 5 refusals; expected values from the ring formulas in tools/xo/family_harness/gen_census_eight.py")
    prim_row("D8-BLENDER-CENSUS-0523", "FamCensusEightAddCone", "prim_cone", "MakeConeMeshByCounts",
             "Add Cone (kernel MakeConeMeshByCounts): a cone with its base circle on z = 0 and its apex at the given height, built as rows of planar quads and a fan of triangles at the apex, with a triangle-fan cap on the base when asked, has radial * rows + 1 vertices (one more with the cap), radial * (rows - 1) quads and radial triangles (radial more for the cap); with the cap the volume is 1 / 3 times the base polygon area times the height; the area and bounding box equal the closed form; fewer than 1 row, fewer than 3 sides and a radius or height that is not positive and finite are refused with an invalid-argument error.",
             "the interactive drawing of the cone with the pointer, its placement on the work plane and cursor, the option of a top radius, and the typed values of the tool",
             co, "the bounding box is the base circle extent and the height from 0 to the apex", "table of 6 shapes and 5 refusals; expected values from the closed forms in tools/xo/family_harness/gen_census_eight.py")

    geo_row("D8-BLENDER-CENSUS-0527", "FamCensusEightExtrudeRegion", "geo_region", "ExtrudeFaceRegion",
            "Extrude Region (kernel ExtrudeFaceRegion): each group of selected faces that touch along edges moves along its own normal by the distance (negative inward; faces that meet on an edge of three faces count as touching) and walls join it to the outline of the group, with no wall between two selected faces, so that vertex, edge and face counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction; a face index out of range is refused with an invalid-argument error.",
            "the interactive gizmo, dragging with the pointer, the axis and orientation of the move, constraints, the proportional options and selection after the extrude",
            geo_extrude_region(), ["counts, area, volume and closedness equal the closed form of the extruded prisms", "vertex positions and the face geometry equal the textbook construction", "a face index out of range is refused with an invalid-argument error"],
            "table of 7 extrusions on a cube, a tetrahedron and quad sheets and 2 refusals; expected values by construction in tools/xo/family_harness/gen_meshops.py helpers called from gen_census_eight.py")
    geo_row("D8-BLENDER-CENSUS-0530", "FamCensusEightExtrudeIndividual", "geo_individual", "ExtrudeIndividualFaces",
            "Extrude Individual (kernel ExtrudeIndividualFaces): every listed face is extruded on its own along its unit normal by the distance and joined to its old outline by one wall quad per edge, also where two listed faces are neighbours (their walls then coincide), unlisted faces stay; counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction, an empty list changes nothing, and a face index out of range is refused with an invalid-argument error.",
            "the interactive gizmo, dragging with the pointer, the move along normals as an option and the selection after the extrude",
            geo_extrude_individual(), ["counts, area, volume and closedness equal the closed form of the separate prisms", "vertex positions and the face geometry equal the textbook construction", "a face index out of range is refused with an invalid-argument error"],
            "table of 7 extrusions on a cube, a tetrahedron and quad sheets and 2 refusals; expected values by construction in tools/xo/family_harness/gen_meshops.py helpers called from gen_census_eight.py")
    geo_row("D8-BLENDER-CENSUS-0539", "FamCensusEightSpin", "geo_spin", "ScrewPolyline",
            "Spin (kernel ScrewPolyline with one iteration): a profile polyline is copied steps + 1 times about an axis, each copy turned by angle / steps more than the one before, consecutive copies joined by quads, the first and last copy being one ring when the turn is one full turn within 1e-12 radian (either direction) and nothing else is repeated, with the closing quad row when the profile is closed; counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction, the length of the axis does not matter, and a zero axis, zero steps and a single profile point are refused with an invalid-argument error.",
            "the interactive gizmo, the axis taken from the view, the centre taken from the cursor, the duplicate and merge options and the selection after the spin",
            geo_spin(), ["counts, area, volume and closedness equal the closed form of the surface of revolution", "vertex positions and the face geometry equal the textbook construction", "a zero axis, zero steps and a single profile point are refused with an invalid-argument error"],
            "table of 8 spins of closed and open profiles and 3 refusals; expected values by rotation about the axis in tools/xo/family_harness/gen_meshops.py helpers called from gen_census_eight.py")
    geo_row("D8-BLENDER-CENSUS-0540", "FamCensusEightSpinDuplicates", "geo_spin_dup", "ScrewPolyline with iterations",
            "Spin Duplicates (kernel ScrewPolyline with several iterations and a screw offset): the profile is turned by the angle for each iteration, the copies continuing from the end of the previous iteration (a quarter turn repeated four times reaches a full turn, but the last copy is then not merged with the first, which happens only for one iteration), and advances along the axis by the offset per iteration; counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction, and a zero step count or zero axis is refused with an invalid-argument error.",
            "the interactive gizmo, the number of duplicates typed in the tool, the axis taken from the view and the duplicate option that keeps the original",
            geo_spin_dup(), ["counts, area, volume and closedness equal the closed form for the repeated and screwed turns", "vertex positions and the face geometry equal the textbook construction", "a zero step count and a zero axis are refused with an invalid-argument error"],
            "table of 5 repeated or screwed spins and 2 refusals; expected values by rotation about the axis in tools/xo/family_harness/gen_meshops.py helpers called from gen_census_eight.py")

    row("D8-BLENDER-CENSUS-0541", "FamCensusEightSmoothVertices", "smooth", "smooth", "SmoothMeshVertices",
        "Smooth (kernel SmoothMeshVertices): for each round every vertex, or only the listed ones, moves to (1 - f) p + f m with m the mean position of the vertices it shares an edge with, the movement limited to the enabled axes and every round reading the positions of the previous round (the listed vertices are taken inside the mesh); a vertex no face uses is dropped from the result and the others keep their order; a factor of 0 or zero rounds change nothing, and a factor outside 0 to 1 (also just above 1, or not a number) and a negative round count are refused with an invalid-argument error.",
        "smoothing by brushing with the pointer, the strength falloff of a stroke, a stroke that follows the surface and symmetry of the stroke",
        [("c1", "the vertex positions equal the Laplacian averaging of the table for factors, round counts, axis flags and vertex lists", "CheckSmoothPositions"), ("c2", "a factor outside 0 to 1 and a negative round count are refused with an invalid-argument error", "CheckSmoothThrows")],
        "table of 12 smoothings of a bumpy sheet, a cube and a tetrahedron and 5 refusals; expected positions by direct averaging in tools/xo/family_harness/gen_census_eight.py", POS_TOL, smooth_cases())
    row("D8-BLENDER-CENSUS-0544", "FamCensusEightShrinkFatten", "shrink", "shrink", "ShrinkFattenMesh",
        "Shrink/Fatten (kernel ShrinkFattenMesh): every vertex moves along its vertex normal (the unit sum of the area-weighted normals of its faces) by the distance times its weight (1 without a weight list; a negative weight moves it the other way); with even thickness the step is divided by the mean cosine between the vertex normal and the unit normals of its faces (kept when that mean is below 1e-6), so that a cube grows to (a + 2 d)^3; vertices no face uses stay, the topology is unchanged, the cached normals of the input are not carried to the result, a face of zero area is left out of the average, and a distance that is not finite, a weight list of the wrong length and a weight that is not finite are refused with an invalid-argument error.",
        "the interactive gizmo, dragging with the pointer, the typed distance, the selection to which the tool applies and the display of the offset",
        [("c1", "the vertex positions equal the closed form of the normal offset for plain, weighted and even-thickness moves", "CheckShrinkPositions"), ("c2", "a non-finite distance, a weight list of the wrong length and a non-finite weight are refused with an invalid-argument error", "CheckShrinkThrows"), ("c3", "the result carries no cached face or vertex normals of the input", "CheckShrinkNormalsDropped")],
        "table of 11 moves of a cube, a tetrahedron and a sheet and 4 refusals; expected positions by the normal construction in tools/xo/family_harness/gen_census_eight.py", POS_TOL, shrink_cases())
    row("D8-BLENDER-CENSUS-0593", "FamCensusEightInflate", "inflate", "inflate", "InflateMesh",
        "Inflate (kernel InflateMesh, the whole-mesh form): every vertex moves along its unit vertex normal by the strength, outward for a positive value and inward for a negative one, and nothing moves for 0; a quad counts as the two triangles cut along the diagonal from its first to its third corner, each adding its own cross product (twice its area times its normal) to its three corners; checked on bent quads and on solids and sheets whose vertex normals follow from symmetry whatever the weighting of the faces (a regular icosahedron, a regular tetrahedron, an octahedron, a flat sheet).",
        "the brush form with its radius, falloff and stroke, the accumulation over a stroke, the vertex normals of an asymmetric mesh and the masking of the region",
        [("c1", "the vertex positions equal the vertex position plus the strength times the unit vertex normal of the symmetric solids and sheets of the table", "CheckInflatePositions")],
        "table of 7 inflations of an icosahedron, a regular tetrahedron, an octahedron and a flat sheet; expected positions from the symmetry normals in tools/xo/family_harness/gen_census_eight.py", POS_TOL, inflate_cases())
    row("D8-BLENDER-CENSUS-0010", "FamCensusEightDirtyMask", "cavity_a", "cavity", "MaskFromCavity",
        "Create a mask from cavity (kernel MaskFromCavity, values of the mask): per vertex c = n . (mean of the vertices it shares an edge with - the vertex) with n the unit vertex normal (sum of the face cross products), and the mask is clamp(gain c, 0, 1): a vertex at the bottom of a dent is masked in proportion to its depth, a crest or a flat vertex gets 0, a vertex that no face uses gets 0, a quad adds the cross products of its fan from the first corner, and the gain scales the value.",
        "the operator's own options for the number of relaxing and pinching passes, its mask smoothing and the way the result is merged into an existing mask",
        [("c1", "the mask of every vertex equals the closed form for dents, crests, flat sheets and an unused vertex, for two gains", "CheckCavityValues")],
        "table of 6 sheets with dents and crests and an unused vertex; expected masks by direct evaluation in tools/xo/family_harness/gen_census_eight.py", {"class": "ABS", "threshold": "1e-6 on mask values"}, cavity_cases(True))
    row("D8-BLENDER-CENSUS-1880", "FamCensusEightAutoMaskCavity", "cavity_b", "cavity", "MaskFromCavity",
        "Auto-masking by cavity (kernel MaskFromCavity, clamp and gain): the value clamp(gain c, 0, 1) is exactly 1 where gain c is 1 and below 1 just under it, is clamped to 1 for a large gain and to 0 for a crest, is 0 where the vertex normals cancel, and a gain that is zero, negative, infinite or not a number is refused with an invalid-argument error.",
        "the way the reference application limits a brush by this value, the factor and blur of its cavity curve, and its use while a stroke is running",
        [("c1", "the mask equals the closed form at gain 2 (exactly 1), just below, with clamping at 1 and 0 and with cancelling normals", "CheckCavityValues"), ("c2", "a gain that is not positive and finite is refused with an invalid-argument error", "CheckCavityThrows")],
        "table of 5 gains and sheets and 4 refusals; expected masks by direct evaluation in tools/xo/family_harness/gen_census_eight.py", {"class": "ABS", "threshold": "1e-6 on mask values"}, cavity_cases(False))
    row("D8-BLENDER-CENSUS-1878", "FamCensusEightAutoMaskBoundary", "boundary", "boundary", "MaskFromBoundary",
        "Auto-masking near boundary edges (kernel MaskFromBoundary): the boundary of a mesh is every edge used by exactly one face, or in face-set mode every edge whose faces carry different set ids; a vertex d edge steps from the nearest boundary vertex gets 1 - d / (steps + 1) for d up to steps and 0 beyond, a vertex that cannot be reached (unused) or a mesh without a boundary gets 0, an edge from a vertex to itself inside a face is ignored, and in mesh mode the set ids play no role; a negative step count and a face-set list of the wrong length in face-set mode are refused with an invalid-argument error.",
        "the way the reference application limits a brush by this value, its falloff with distance measured on the surface, the option of the face set boundary and its use while a stroke is running",
        [("c1", "the mask of every vertex equals the breadth-first distance formula for sheets, a closed cube, an unused vertex and both modes", "CheckBoundaryValues"), ("c2", "a negative step count and a face-set list of the wrong length are refused with an invalid-argument error", "CheckBoundaryThrows")],
        "table of 11 masks on quad and triangle sheets, a cube and set lists and 2 refusals; expected values by breadth-first search in tools/xo/family_harness/gen_census_eight.py", {"class": "ABS", "threshold": "1e-6 on mask values"}, boundary_cases())
    row("D8-BLENDER-CENSUS-1873", "FamCensusEightFaceSets", "faceset", "faceset", "InitFaceSets",
        "Face sets (kernel InitFaceSets): every face gets a set id numbered 1, 2, ... in the order of the first face of each set; in loose-parts mode faces joined across edges used by exactly two faces share an id, in flat-regions mode only when their normals differ by at most the angle (an angle at the limit, or less than 1e-9 radian above it, joins, the comparison goes from face to neighbouring face along a chain, and an edge of three faces is never crossed); a mesh without faces gives no ids, and an angle that is negative or not finite is refused with an invalid-argument error in both modes.",
        "painting, hiding and extracting face sets in sculpt mode, their colours and display, the operations that grow, shrink and edit them and their storage with the mesh",
        [("c1", "the id of every face equals the union-find numbering of the table for cubes, strips, interleaved pieces and an edge of three faces, in both modes", "CheckFaceSetIds"), ("c2", "a negative, infinite or not-a-number angle is refused with an invalid-argument error in both modes", "CheckFaceSetThrows")],
        "table of 15 meshes with both modes and 4 refusals; expected ids by union-find in tools/xo/family_harness/gen_census_eight.py", {"class": "EXACT", "threshold": "id lists exact"}, faceset_cases())
    row("D8-BLENDER-CENSUS-1946", "FamCensusEightSharpEdges", "sharp", "sharp", "SharpMeshEdges",
        "Sharp edges by angle (kernel SharpMeshEdges): an edge used by exactly two faces is listed when the angle between the unit normals of those faces is larger than the limit (an edge exactly at the limit, or less than 1e-9 radian above it, is not listed; an angle of 0 lists every non-coplanar edge; two faces folded flat onto each other are listed for any limit below 180); boundary edges and edges of more than two faces are never listed; an angle within 1e-9 radian above the limit counts as at the limit, so it is not listed; a limit that is negative or not finite is refused with an invalid-argument error.",
        "marking and clearing sharp edges by hand, their use as sharp in the shading and in the normal edit options, and their storage with the mesh",
        [("c1", "the set of listed edges equals the dihedral-angle rule for cubes, folds, a tetrahedron, a flat sheet and an edge of three faces, on both sides of each limit", "CheckSharpEdges"), ("c2", "a limit that is negative, infinite or not a number is refused with an invalid-argument error", "CheckSharpThrows")],
        "table of 11 meshes with limits on both sides of the dihedral angle and 3 refusals; expected edge sets by direct evaluation in tools/xo/family_harness/gen_census_eight.py", {"class": "EXACT", "threshold": "edge lists exact"}, sharp_cases())


TYPES = {"prim": "PrimCase", "smooth": "SmoothCase", "shrink": "ShrinkCase", "inflate": "InflateCase", "cavity": "CavityCase", "boundary": "BoundaryCase",
         "faceset": "FaceSetCase", "sharp": "SharpCase", "bisect": "BisectCase", "geo": "fammo::GeoCase"}


def emit_data():
    out = ["// GENERATED by tools/xo/family_harness/gen_census_eight.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms, constructions, search), not from the code under test.",
           "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_census_eight_types.h"', "", "namespace %s {" % NS, ""]
    for r in ROWS:
        out.append("inline const std::vector<%s> k_%s = {" % (TYPES[r["kind"]], r["name"]))
        for c in r["cases"]:
            out.append("    " + (G.emit_geo_case(c).strip() if r["kind"] == "geo" else c["lit"]) + ",")
        out.append("};")
        out.append("")
    out.append("}  // namespace %s" % NS)
    return "\n".join(out) + "\n"


def emit_tests():
    out = ["// GENERATED by tools/xo/family_harness/gen_census_eight.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_census_eight_data.h through fam_census_eight_support.h.",
           '#include "data/fam_census_eight_data.h"', '#include "fam_census_eight_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        out.append("D8_EXTRA_TEST(%s) {" % r["test"])
        out.append("  const auto& cases = %s::k_%s;" % (NS, r["name"]))
        for cid, _t, fn in r["clauses"]:
            out.append("  // clause: %s %s" % (r["id"], cid))
            out.append('  %s("%s", cases);' % (fn if "::" in fn else NS + "::" + fn, r["id"]))
        out.append("}")
        out.append("")
    return "\n".join(out)


def emit_rows():
    rows = []
    for i, r in enumerate(ROWS):
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "statement": r["statement"], "rest": r["rest"], "split_id": "D8-BLENDER-SPLITB-%d" % (SPLIT0 + i),
                     "clauses": [{"id": c, "text": t} for c, t, _ in r["clauses"]], "corpus": r["corpus"], "tolerance": r["tol"],
                     "notes": "P2 census8 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_census_eight_tests.cpp, data from tools/xo/family_harness/gen_census_eight.py) of the existing kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in D8-BLENDER-SPLITB-%d; the functions take their inputs by const reference or by value, so that the input is unchanged is not checked; comparison with Blender's own output data is not claimed." % (r["op"], SPLIT0 + i)})
    return json.dumps(rows, indent=1, sort_keys=True) + "\n"


def main():
    build_rows()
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
