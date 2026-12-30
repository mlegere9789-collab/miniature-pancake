#!/usr/bin/env python3
"""Generator of the geonodes_more family (wave 29, lane geonodes2): oracle tables, registered tests and Register edit data of 22 Blender node rows
(17 geometry-node rows modelled by dino8-kernel/src/geonodes_more_sq29.cpp, 5 shader-node rows modelled by dino8-kernel/src/shadernodes_more_sq29.cpp).

Expected values come from this script only: closed forms (Fresnel equations through Snell's law, barycentric areas, Gauss-Jordan inverses, flood fills,
Euler angles from a rotation matrix, region tests for the closest point of a triangle) written differently from the C++ and checked against each other
and against direct constructions inside this script. Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_geonodes_more.py

writes dino8-kernel/tests/extra/data/fam_geonodes_more_data.h, dino8-kernel/tests/extra/fam_geonodes_more_tests.cpp and
tools/xo/family_harness/geonodes_more_rows.json. Python 3.9, standard library only."""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_geonodes as G  # noqa: E402  (helpers only: vectors, rotations, mesh bank; its tables are not used)

ROOT = G.ROOT
INF, PI, NAN = float("inf"), math.pi, float("nan")
CASES = {}
ROWS = {}
sub, add, mul, dot, cross, norm, unit = G.sub, G.add, G.mul, G.dot, G.cross, G.norm, G.unit
flat3, enc, encs, rot3, trs, mat, parts, mm3, mv3, IDENT = G.flat3, G.enc, G.encs, G.rot3, G.trs, G.mat, G.parts, G.mm3, G.mv3, G.IDENT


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


def mm4(A, B):
    return [sum(A[4 * i + k] * B[4 * k + j] for k in range(4)) for i in range(4) for j in range(4)]


def inv4(M):
    """Gauss-Jordan inverse with partial pivoting of a row-major 4x4 (a flat list of 16)."""
    A = [[M[4 * i + j] for j in range(4)] + [1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]
    for col in range(4):
        piv = max(range(col, 4), key=lambda r: abs(A[r][col]))
        A[col], A[piv] = A[piv], A[col]
        d = A[col][col]
        A[col] = [x / d for x in A[col]]
        for r in range(4):
            if r != col:
                f = A[r][col]
                A[r] = [x - f * y for x, y in zip(A[r], A[col])]
    return [A[i][4 + j] for i in range(4) for j in range(4)]


def apply4(M, p):
    return tuple(M[4 * i] * p[0] + M[4 * i + 1] * p[1] + M[4 * i + 2] * p[2] + M[4 * i + 3] for i in range(3))


def local_py(M, p):
    """The point p in the frame of the affine matrix M: the inverse of its linear part (from a Gauss-Jordan inverse) applied to p - translation."""
    inv = inv4(M)
    d = (p[0] - M[3], p[1] - M[7], p[2] - M[11])
    return tuple(inv[4 * i] * d[0] + inv[4 * i + 1] * d[1] + inv[4 * i + 2] * d[2] for i in range(3))


# ------------------------------------------------------------------------------------------------ rows 0052 and 0169: face groups
def edge_flags(V, F, pred):
    ed, seen = G.edges_py(F)
    return [1 if pred(V[a], V[b]) else 0 for a, b in ed]


def groups_py(F, sel):
    ed, seen, us = G.users_py(F)
    nbr = [[] for _ in F]
    for e, fs in enumerate(us):
        if not sel[e]:
            for x in fs:
                for y in fs:
                    if x != y:
                        nbr[x].append(y)
    label = [-1] * len(F)
    n = 0
    for s in range(len(F)):
        if label[s] >= 0:
            continue
        label[s] = n
        stack = [s]
        while stack:
            x = stack.pop()
            for y in nbr[x]:
                if label[y] < 0:
                    label[y] = n
                    stack.append(y)
        n += 1
    return label


def gen_g0052():
    r = "G0052"

    def add_case(label, m, sel, group=1):
        case(r, label, group, 0.0, groups_py(m[1], sel), a=enc(m), b=sel)
    g32 = G.grid(3, 2)
    n_e = len(G.edges_py(g32[1])[0])
    add_case("grid 3x2, nothing selected: one group", g32, [0] * n_e)
    add_case("grid 3x2, every edge selected: one group per face", g32, [1] * n_e)
    add_case("grid 3x2, the edges on the line x = 1 selected: a left column and the rest", g32, edge_flags(*g32, lambda a, b: a[0] == 1.0 and b[0] == 1.0))
    add_case("grid 3x2, the edges on the line y = 1 selected: a lower and an upper row", g32, edge_flags(*g32, lambda a, b: a[1] == 1.0 and b[1] == 1.0))
    cu = G.cube()
    add_case("cube, the four edges of the top face selected: top apart from the rest", cu, edge_flags(*cu, lambda a, b: a[2] == 1.0 and b[2] == 1.0))
    add_case("cube, the four vertical edges selected: still one group, the faces also meet along the ring edges", cu, edge_flags(*cu, lambda a, b: a[2] != b[2]))
    add_case("cube, top and bottom rings selected: sides together, top and bottom apart", cu, edge_flags(*cu, lambda a, b: a[2] == b[2]))
    two = G.joined(G.cube(), G.cube((3, 0, 0)))
    add_case("two disjoint cubes, nothing selected: one group each", two, [0] * len(G.edges_py(two[1])[0]))
    odd = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, -1, 0), (1, -1, 0), (0, 0, 1), (1, 0, 1)], [[0, 1, 2, 3], [1, 0, 4, 5], [0, 1, 7, 6]])
    ne = len(G.edges_py(odd[1])[0])
    add_case("three quads on one edge, that edge not selected: one group", odd, [0] * ne)
    sel = [1 if (a, b) == (0, 1) else 0 for a, b in G.edges_py(odd[1])[0]]
    add_case("three quads on one edge, that edge selected: three groups", odd, sel)
    add_case("a pentagon, a triangle and a quad: nothing selected", G.house(), [0] * len(G.edges_py(G.house()[1])[0]))
    rng = Rng(5201)
    for (nx, ny) in [(2, 2), (3, 3), (4, 3), (5, 2), (4, 4), (6, 1)]:
        gm = G.grid(nx, ny)
        sel = [1 if rng.u() < 0.45 else 0 for _ in G.edges_py(gm[1])[0]]
        add_case("grid %dx%d with a pseudo-random half of the edges selected" % (nx, ny), gm, sel)
    # faces whose groups only join through a later face: a long snake with the first link cut (numbers must follow the lowest face)
    snake = G.grid(4, 1)
    sel = edge_flags(*snake, lambda a, b: a[0] == 1.0 and b[0] == 1.0)
    add_case("a strip of four quads cut after the first: groups 0 and 1", snake, sel)
    ring = ([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (2, 0, 0), (0, 2, 0), (-2, 0, 0), (0, -2, 0)],
            [[0, 4, 5, 1], [1, 5, 6, 2], [2, 6, 7, 3], [3, 7, 4, 0]])
    ed = G.edges_py(ring[1])[0]
    sel = [1 if (a, b) in ((1, 5), (5, 1)) else 0 for a, b in ed]
    add_case("a ring of four quads cut once stays one group, and cut twice makes two", ring, sel)
    sel2 = [1 if {a, b} in ({1, 5}, {3, 7}) else 0 for a, b in ed]
    add_case("a ring of four quads cut at two opposite spokes", ring, sel2)
    add_case("no faces and no edges", ([], []), [], group=2)
    add_case("a single triangle", ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 2]]), [0, 0, 0], group=2)
    add_case("a single triangle, all edges selected", ([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 2]]), [1, 1, 1], group=2)
    case(r, "one flag too few is refused", 2, 0.0, refuse=True, a=enc(g32), b=[0] * (n_e - 1))
    case(r, "one flag too many is refused", 2, 0.0, refuse=True, a=enc(g32), b=[0] * (n_e + 1))
    case(r, "no flags for a mesh with edges is refused", 2, 0.0, refuse=True, a=enc(g32), b=[])
    case(r, "a flag for a mesh without edges is refused", 2, 0.0, refuse=True, a=enc(([], [])), b=[0])
    for name, bad in G.BAD_MESHES:
        case(r, "an invalid mesh is refused: " + name, 2, 0.0, refuse=True, a=enc(bad), b=[0, 0, 0])
    ROWS[r] = dict(op="geonodes_more::FaceGroupsByEdges", name="Edges to Face Groups", test="FamGeoNodesMore0052", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0052",
                   statement="The Edges to Face Groups node, modelled by geonodes_more::FaceGroupsByEdges: given one selected-or-not flag for each edge of a polygon mesh (edges numbered in order of first appearance while walking the faces, as geonodes::MeshEdges numbers them), two faces are in one group when a chain of faces joins them in which neighbours share an edge that is not selected; the groups are numbered 0, 1, 2 ... in order of their lowest face, an edge used by three or more faces joins all of them, and a flag list of another length than the edge count, or a face with fewer than 3 corners or a corner outside the vertex list, is refused.",
                   rest="the field form over a whole geometry (the selection as a field, the Face Group ID output socket on the mesh domain) and the numbering of groups used by the reference application")


def gen_g0169():
    r = "G0169"

    def py(F, groups):
        ed, seen, us = G.users_py(F)
        return [1 if len(f) >= 2 and len(set(groups[x] for x in f)) > 1 else 0 for f in us]

    def add_case(label, m, groups, group=1):
        case(r, label, group, 0.0, py(m[1], groups), a=enc(m), b=groups)
    g32 = G.grid(3, 2)
    add_case("grid 3x2, a left column against the rest", g32, [0, 1, 1, 0, 1, 1])
    add_case("grid 3x2, one group everywhere: no boundary", g32, [4] * 6)
    add_case("grid 3x2, a different group per face: every inner edge", g32, [0, 1, 2, 3, 4, 5])
    add_case("grid 3x2, a checker pattern", g32, [0, 1, 0, 1, 0, 1])
    cu = G.cube()
    add_case("cube, top against the sides and bottom", cu, [0, 1, 0, 0, 0, 0])
    add_case("cube, opposite faces share a group", cu, [0, 0, 1, 2, 1, 2])
    add_case("cube with negative group numbers", cu, [-1, -1, -2, -2, -2, 7])
    add_case("grid 1x1: an edge of one face is never a boundary", G.grid(1, 1), [3])
    odd = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, -1, 0), (1, -1, 0), (0, 0, 1), (1, 0, 1)], [[0, 1, 2, 3], [1, 0, 4, 5], [0, 1, 7, 6]])
    add_case("three quads on one edge, all alike", odd, [2, 2, 2])
    add_case("three quads on one edge, the second differs", odd, [5, 7, 5])
    add_case("three quads on one edge, only the third differs", odd, [5, 5, 7])
    add_case("three quads on one edge, only the first differs", odd, [7, 5, 5])
    add_case("three quads on one edge, all differ", odd, [1, 2, 3])
    rng = Rng(5202)
    for (nx, ny) in [(2, 2), (3, 3), (4, 2), (5, 3)]:
        gm = G.grid(nx, ny)
        add_case("grid %dx%d with pseudo-random group numbers 0 to 2" % (nx, ny), gm, [int(rng.u() * 3) for _ in gm[1]])
    two = G.joined(G.cube(), G.cube((3, 0, 0)))
    add_case("two disjoint cubes with one group each", two, [0] * 6 + [1] * 6, group=2)
    add_case("no faces", ([], []), [], group=2)
    case(r, "one group number too few is refused", 2, 0.0, refuse=True, a=enc(g32), b=[0] * 5)
    case(r, "one group number too many is refused", 2, 0.0, refuse=True, a=enc(g32), b=[0] * 7)
    case(r, "no group numbers for a mesh with faces is refused", 2, 0.0, refuse=True, a=enc(g32), b=[])
    case(r, "a group number for a mesh without faces is refused", 2, 0.0, refuse=True, a=enc(([], [])), b=[0])
    for name, bad in G.BAD_MESHES:
        case(r, "an invalid mesh is refused: " + name, 2, 0.0, refuse=True, a=enc(bad), b=[0])
    ROWS[r] = dict(op="geonodes_more::FaceGroupBoundaries", name="Face Group Boundaries", test="FamGeoNodesMore0169", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0169",
                   statement="The Face Group Boundaries node, modelled by geonodes_more::FaceGroupBoundaries: given one group number for each face of a polygon mesh, it returns one flag per edge (edges numbered as geonodes::MeshEdges numbers them), 1 when the edge is used by at least two faces whose group numbers are not all equal and 0 otherwise, so an edge of a single face is never a boundary; a group list of another length than the face count, or a face with fewer than 3 corners or a corner outside the vertex list, is refused.",
                   rest="the field form over a whole geometry (the Face Group ID as a field input and the Boundary Edges selection output on the mesh edge domain)")


# ------------------------------------------------------------------------------------------------ instance rows
def inst_flat(ms):
    return [x for m in ms for x in m]


XS = [trs((1, 2, 3), (0.2, 0.3, 0.4), (1, 2, 3)), trs((-5, 0, 2), (0, 0, 0), (1, 1, 1)), IDENT, trs((0.5, 0.25, -9), (PI / 2, 0, 0), (2, 2, 2)),
      trs((7, 7, 7), (1, 1, 1), (0.5, 0.5, 0.5))]


def gen_g0123():
    r = "G0123"
    meshes = [G.cube(), G.tetra(2.0), G.octa(), G.EMPTY, (G.cube()[0] + [(5.0, 5.0, 5.0)], G.cube()[1]), G.prism(5, 2.0, 3.0)]

    def bounds_py(xf, m, use):
        pts = [apply4(xf, v) if use else v for v in m[0]]
        if not pts:
            return [0.0] * 6
        return [min(p[k] for p in pts) for k in range(3)] + [max(p[k] for p in pts) for k in range(3)]

    def add_case(label, xs, refs, use, group=1):
        want = []
        for x, rf in zip(xs, refs):
            want += bounds_py(x, meshes[rf], use)
        case(r, label, group, 1e-11, want, p=[1.0 if use else 0.0], a=encs(meshes), c=inst_flat(xs), d=refs)
    add_case("five transformed instances of cube, tetra, octa, prism and a cube with a loose vertex, transform ignored", XS, [0, 1, 2, 5, 4], False)
    add_case("the same five with the transform applied", XS, [0, 1, 2, 5, 4], True)
    add_case("a mirrored and a turned instance with the transform applied (min and max stay ordered)", [trs((0, 0, 0), (0, 0, 0), (-1, -2, -3)), trs((1, 1, 1), (0.7, -0.4, 2.2), (1, 1, 1))], [0, 1], True)
    add_case("a turned instance of a prism, transform applied", [trs((0, 0, 0), (0, 0, PI / 4), (1, 1, 1))], [5], True)
    add_case("a reference without vertices gives the zero box, with or without the transform", [trs((9, 9, 9), (0, 0, 0), (1, 1, 1))], [3], True, group=2)
    add_case("a reference without vertices, transform ignored", [trs((9, 9, 9), (0, 0, 0), (1, 1, 1))], [3], False, group=2)
    add_case("the loose vertex counts, transform ignored", [IDENT], [4], False, group=2)
    add_case("the loose vertex counts, transform applied", [trs((1, 0, 0), (0, 0, 0), (2, 2, 2))], [4], True, group=2)
    add_case("no instances", [], [], True, group=2)
    case(r, "a reference past the list is refused", 2, 0.0, refuse=True, p=[0.0], a=encs(meshes), c=inst_flat([IDENT]), d=[len(meshes)])
    case(r, "a negative reference is refused", 2, 0.0, refuse=True, p=[0.0], a=encs(meshes), c=inst_flat([IDENT]), d=[-1])
    case(r, "fewer references than transforms are refused", 2, 0.0, refuse=True, p=[0.0], a=encs(meshes), c=inst_flat([IDENT, IDENT]), d=[0])
    case(r, "more references than transforms are refused", 2, 0.0, refuse=True, p=[0.0], a=encs(meshes), c=inst_flat([IDENT]), d=[0, 0])
    case(r, "a bad reference after a good one is refused", 2, 0.0, refuse=True, p=[1.0], a=encs(meshes), c=inst_flat([IDENT, IDENT]), d=[len(meshes) - 1, len(meshes)])
    ROWS[r] = dict(op="geonodes_more::InstanceBounds", name="Instance Bounds", test="FamGeoNodesMore0123", tol="1e-11", kind="inst", id="D8-BLENDER-GEONODE-0123",
                   statement="The Instance Bounds node, modelled by geonodes_more::InstanceBounds: for each instance it returns the lowest and highest corner of the box around all vertices of the instance's reference mesh (vertices no face uses included), either as the reference is, or with the instance's 4x4 transform applied to every vertex first (so the box of a turned instance is the box of the turned vertices, with the lowest corner below the highest on every axis even for a mirrored instance); a reference without vertices gives the zero box; a reference number outside the list, or a reference count different from the transform count, is refused.",
                   rest="the field form over instance domains, the Use Radius style options of the reference application and the bounds of non-mesh references (curves, point clouds, volumes, nested instances)")


def euler_py(m):
    cols = [[m[0], m[4], m[8]], [m[1], m[5], m[9]], [m[2], m[6], m[10]]]
    R = [[cols[j][i] / math.sqrt(sum(x * x for x in cols[j])) for j in range(3)] for i in range(3)]
    sy = -R[2][0]
    cy = math.hypot(R[0][0], R[1][0])
    # asin is accurate away from +-1, acos of the cosine is accurate near +-pi/2
    ey = math.asin(max(-1.0, min(1.0, sy))) if abs(sy) < 0.7 else math.copysign(math.acos(min(1.0, cy)), sy)
    if cy > 1e-9:
        return [math.atan2(R[2][1], R[2][2]), ey, math.atan2(R[1][0], R[0][0])]
    sgn = 1.0 if sy > 0 else -1.0
    return [math.atan2(sgn * R[0][1], R[1][1]), ey, 0.0]


def gen_g0125():
    r = "G0125"
    ok = []

    def add_case(label, xs, group=1, tol=1e-9):
        want = []
        for x in xs:
            want += euler_py(x)
        case(r, label, group, tol, want, c=inst_flat(xs))
    for e in [(0.3, 0.2, 0.1), (-1.2, 0.8, 2.5), (3.0, -1.4, -3.0), (0.0, 0.0, 0.0), (PI / 2, 0.0, 0.0), (0.0, 0.0, PI), (0.5, -0.5, 1.5)]:
        x = trs((1, 2, 3), e, (1, 1, 1))
        got = euler_py(x)
        assert all(abs(got[k] - e[k]) < 1e-9 for k in range(3)) or abs(abs(e[2]) - PI) < 1e-9, (e, got)
        add_case("rotation by the Euler angles %s" % (e,), [x])
    add_case("scales 2, 3 and 5 on the three axes with a generic rotation", [trs((0, 0, 0), (0.4, -0.9, 1.3), (2, 3, 5))])
    add_case("uniform scale 0.01 and 1000", [trs((4, 4, 4), (-0.7, 0.6, 2.9), (0.01, 0.01, 0.01)), trs((4, 4, 4), (-0.7, 0.6, 2.9), (1000, 1000, 1000))])
    add_case("tiny but valid axis lengths (1e-12 on one axis at a time, 1e-100 on all three) are not refused", [trs((1, 2, 3), (0.4, -0.9, 1.3), (1e-12, 1, 1)), trs((1, 2, 3), (0.4, -0.9, 1.3), (1, 1e-12, 1)),
             trs((1, 2, 3), (0.4, -0.9, 1.3), (1, 1, 1e-12)), trs((1, 2, 3), (0.4, -0.9, 1.3), (1e-100, 1e-100, 1e-100))])
    for sgn in (1.0, -1.0):
        for ez in (0.0, 0.7):
            e = (0.9, sgn * PI / 2, ez)
            x = trs((1, 2, 3), e, (2, 3, 5))
            got = euler_py(x)
            back = mat(mm3(rot3((got[0], got[1], got[2])), [[1, 0, 0], [0, 1, 0], [0, 0, 1]]), (0, 0, 0))
            ref = mat(rot3(e), (0, 0, 0))
            assert max(abs(back[i] - ref[i]) for i in range(16)) < 1e-9, (e, got)
            add_case("gimbal lock at y = %+g pi/2 with z = %g (z reported as 0, x takes the turn)" % (sgn, ez), [x], group=2)
    add_case("y = pi/2 - 5e-10 is already gimbal-locked (cosine below 1e-9)", [trs((0, 0, 0), (0.9, PI / 2 - 5e-10, 0.4), (1, 1, 1))], group=2)
    add_case("y = pi/2 - 2e-9 is not (cosine above 1e-9): z is reported", [trs((0, 0, 0), (0.9, PI / 2 - 2e-9, 0.4), (1, 1, 1))], group=2)
    add_case("y = -pi/2 + 5e-10 is gimbal-locked", [trs((0, 0, 0), (-0.8, -PI / 2 + 5e-10, 0.4), (1, 1, 1))], group=2)
    add_case("y = -pi/2 + 2e-9 is not", [trs((0, 0, 0), (-0.8, -PI / 2 + 2e-9, 0.4), (1, 1, 1))], group=2)
    for sx_ in (0.5, -0.8):
        cx_ = math.sqrt(1.0 - sx_ * sx_)
        # a proper rotation Rz(pi/2) Ry Rx with cos y = 1e-9 exactly (sin y = 1 to double precision), so that the two branches differ in z (0 or pi/2) and in x:
        # rows (0, -cx, sx), (cy, sx, cx), (-1, cy sx, cy cx); the hypot of its first column's top two entries is exactly the double 1e-9
        cos9 = mat([[0.0, -cx_, sx_], [1e-9, sx_, cx_], [-1.0, 1e-9 * sx_, 1e-9 * cx_]], (1, 2, 3))
        assert math.hypot(cos9[0], cos9[4]) == 1e-9
        assert abs(euler_py(cos9)[0] - math.atan2(-cx_, sx_)) < 1e-12 and abs(math.atan2(sx_, cx_) - math.atan2(-cx_, sx_)) > 0.5  # the two branches differ in x too
        add_case("a cosine of y of exactly 1e-9 (a proper rotation turned by pi/2 about z, sin x = %g) is still gimbal-locked: z = 0" % sx_, [cos9], group=2)
    for e in [(0.9, PI / 2 - 1.001e-9, 0.4), (-0.8, -PI / 2 + 1.001e-9, -0.6)]:
        x = trs((0, 0, 0), e, (1, 1, 1))
        got = euler_py(x)
        assert abs(got[2] - e[2]) < 1e-5 and abs(got[2]) > 0.3, (e, got)  # the case tells the two branches apart: z is far from 0
        add_case("y = %+g pi/2 %s 1.001e-9 (cosine 1.001e-9, just above the threshold): z is reported" % (1 if e[1] > 0 else -1, "-" if e[1] > 0 else "+"), [x], group=2)
    add_case("the identity", [IDENT], group=2)
    add_case("no instances", [], group=2)
    for k, s in enumerate([(0, 1, 1), (1, 0, 1), (1, 1, 0)]):
        case(r, "a zero-length axis %d is refused" % k, 2, 0.0, refuse=True, c=trs((1, 2, 3), (0.1, 0.2, 0.3), s))
    case(r, "a zero matrix among good ones is refused", 2, 0.0, refuse=True, c=inst_flat([IDENT, [0.0] * 16]))
    ROWS[r] = dict(op="geonodes_more::InstanceRotations", name="Instance Rotation", test="FamGeoNodesMore0125", tol="1e-9", kind="inst", id="D8-BLENDER-GEONODE-0125",
                   statement="The Instance Rotation node, modelled by geonodes_more::InstanceRotations: for each instance's 4x4 matrix it returns Euler angles (x, y, z in radians, y in [-pi/2, pi/2]) such that, for a matrix whose three axis columns are perpendicular and form a right-handed set (a rotation times positive scales, any translation), Rz Ry Rx of them is its rotation with the lengths of the columns divided out (the translation is ignored, and an axis of any positive length, however tiny, is accepted); when the cosine of y is not above 1e-9 the rotation is gimbal-locked and the angles are z = 0 with x carrying the turn; a matrix with a zero-length axis column is refused.",
                   rest="matrices that are mirrored (negative determinant) or whose axis columns are not perpendicular (shear), where the angles the function gives are the closed-form angle formulas of the normalised columns but no public definition pins them, the field form over instance domains, the rotation-mode and quaternion outputs of the reference application, the choice among equivalent angle triples there, and non-instance rotations")


def gen_g0126():
    r = "G0126"

    def add_case(label, xs, group=1):
        want = []
        for x in xs:
            want += [math.sqrt(x[i] ** 2 + x[i + 4] ** 2 + x[i + 8] ** 2) for i in range(3)]
        case(r, label, group, 1e-11, want, c=inst_flat(xs))
    add_case("the five bank instances", XS)
    add_case("scales 2, 3 and 5 with a rotation", [trs((0, 0, 0), (0.4, -0.9, 1.3), (2, 3, 5))])
    add_case("negative scales give positive lengths", [trs((0, 0, 0), (0.4, -0.9, 1.3), (-2, -3, 5)), trs((1, 1, 1), (0, 0, 0), (1, -1, 1))])
    add_case("a sheared matrix: the lengths of its columns", [mat([[1, 1, 0], [0, 2, 0], [0, 0, 3]], (0, 0, 0)), mat([[3, 0, 4], [0, 1, 0], [0, 0, 1]], (0, 0, 0))])
    add_case("the translation does not count", [trs((100, -200, 300), (0, 0, 0), (1, 1, 1))])
    add_case("a zero axis has scale 0", [trs((0, 0, 0), (0.1, 0.2, 0.3), (0, 1, 2)), trs((0, 0, 0), (0, 0, 0), (1, 0, 2)), trs((0, 0, 0), (0, 0, 0), (1, 2, 0))], group=2)
    add_case("the identity", [IDENT], group=2)
    add_case("no instances", [], group=2)
    ROWS[r] = dict(op="geonodes_more::InstanceScales", name="Instance Scale", test="FamGeoNodesMore0126", tol="1e-11", kind="inst", id="D8-BLENDER-GEONODE-0126",
                   statement="The Instance Scale node, modelled by geonodes_more::InstanceScales: for each instance's 4x4 matrix it returns the Euclidean lengths of its three axis columns (the first three entries of the first three columns), never negative, so a mirrored axis has a positive scale, the translation is ignored, and a matrix with a zero axis has the scale 0 on that axis.",
                   rest="the field form over instance domains, the sign of a mirrored axis in the reference application and non-instance scales")


def gen_g0235():
    r = "G0235"
    news = [trs((0, 1, 0), (0.0, 0.0, PI / 2), (1, 1, 1)), trs((2, 0, 0), (0.3, 0, 0), (2, 1, 1)), trs((0, 0, 5), (0, 0.5, 0), (1, 3, 1)), IDENT, trs((-1, -1, -1), (1.0, 0.2, 0.1), (0.5, 0.5, 0.5))]
    refs = [3, 1, 4, 1, 5]

    def py(mode, mask):
        out = []
        for i, x in enumerate(XS):
            if mask and not mask[i]:
                out += x
            elif mode == 0:
                out += news[i]
            elif mode == 1:
                out += mm4(news[i], x)
            else:
                out += mm4(x, news[i])
        return [len(XS)] + refs + out

    def add_case(label, mode, mask=(), group=1):
        case(r, label, group, 1e-11, py(mode, list(mask)), p=[mode], a=inst_flat(news), b=list(mask), c=inst_flat(XS), d=refs)
    add_case("mode 0 sets the matrices, every instance", 0)
    add_case("mode 1 composes in world space (new times old), every instance", 1)
    add_case("mode 2 composes in local space (old times new), every instance", 2)
    add_case("mode 0 on a selection", 0, [1, 0, 1, 0, 0])
    add_case("mode 1 on a selection", 1, [0, 1, 1, 0, 1])
    add_case("mode 2 on a selection", 2, [1, 1, 0, 1, 0])
    add_case("nothing selected changes nothing, mode 1", 1, [0] * 5, group=2)
    add_case("everything selected equals an empty selection, mode 2", 2, [1] * 5, group=2)
    case(r, "no instances", 2, 1e-11, [0], p=[1], a=[], b=[], c=[], d=[])
    for label, kw in [("a mode of 3 is refused", dict(p=[3])), ("a negative mode is refused", dict(p=[-1])),
                      ("a selection one short is refused", dict(p=[0], b=[1, 0, 1, 0])), ("a selection one too long is refused", dict(p=[0], b=[1, 0, 1, 0, 1, 1])),
                      ("one new transform too few is refused", dict(p=[0], a=inst_flat(news[:4]))), ("one new transform too many is refused", dict(p=[0], a=inst_flat(news + [IDENT]))),
                      ("one reference too few is refused", dict(p=[0], d=refs[:4])), ("one reference too many is refused", dict(p=[0], d=refs + [0]))]:
        args = dict(p=[0], a=inst_flat(news), b=[], c=inst_flat(XS), d=refs)
        args.update(kw)
        case(r, label, 2, 0.0, refuse=True, **args)
    ROWS[r] = dict(op="geonodes_more::SetInstanceTransform", name="Set Instance Transform", test="FamGeoNodesMore0235", tol="1e-11", kind="inst", id="D8-BLENDER-GEONODE-0235",
                   statement="The Set Instance Transform node, modelled by geonodes_more::SetInstanceTransform: given one new 4x4 matrix N for each instance, each selected instance with matrix M gets N (mode 0), N times M (mode 1, applied in world space) or M times N (mode 2, applied in local space); unselected instances and all reference numbers stay, an empty selection means every instance, and a mode other than 0, 1, 2, a selection, new-transform list or reference list of another length than the instance list is refused.",
                   rest="the field form (the node's Selection and Transform as fields on the instance domain), the choice of the modes in the reference application and non-instance geometry")


def gen_g0253():
    r = "G0253"

    def py(mask, ids):
        groups = {}
        for i, g in enumerate(ids):
            if not mask or mask[i]:
                groups.setdefault(g, []).append(i)
        out = [len(groups)]
        for g in sorted(groups):
            out += [g, len(groups[g])] + groups[g]
        return out

    def add_case(label, mask, ids, group=1):
        case(r, label, group, 0.0, py(mask, ids), a=ids, b=mask)
    add_case("six elements, three groups, every element selected by an empty mask", [], [2, 0, 2, 1, 0, 2])
    add_case("the same with a selection", [1, 1, 0, 1, 0, 1], [2, 0, 2, 1, 0, 2])
    add_case("negative and large ids are ordered numerically", [], [5, -3, 100, -3, 5, 0, 100])
    add_case("ids in descending order of appearance", [], [9, 8, 7, 7, 8, 9])
    add_case("one group", [], [4, 4, 4, 4])
    add_case("every element its own group", [], [3, 1, 2, 0])
    rng = Rng(5253)
    ids = [int(rng.u() * 6) - 2 for _ in range(30)]
    add_case("thirty pseudo-random ids from -2 to 3 with a pseudo-random selection", [1 if rng.u() < 0.6 else 0 for _ in range(30)], ids)
    add_case("nothing selected: no groups", [0, 0, 0], [1, 2, 3], group=2)
    add_case("everything selected by an explicit mask", [1, 1, 1], [1, 2, 1], group=2)
    add_case("no elements", [], [], group=2)
    add_case("a group whose members are all unselected is absent", [1, 0, 1, 0], [5, 7, 5, 7], group=2)
    case(r, "a selection one short is refused", 2, 0.0, refuse=True, a=[1, 2, 3], b=[1, 1])
    case(r, "a selection one too long is refused", 2, 0.0, refuse=True, a=[1, 2, 3], b=[1, 1, 1, 1])
    case(r, "a selection for no elements is refused", 2, 0.0, refuse=True, a=[], b=[1])
    ROWS[r] = dict(op="geonodes_more::SplitToGroups", name="Split to Instances", test="FamGeoNodesMore0253", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0253",
                   statement="The Split to Instances node, modelled by geonodes_more::SplitToGroups: the selected elements (an empty selection means all) are gathered by their integer group id into groups listed by ascending id, each group holding its element numbers in ascending order, and unselected elements appear in no group; a selection of another length than the id list is refused.",
                   rest="building the instance geometry of each group, the domain choice (point, edge, face, curve, instance), the group-ID output socket and the group order and geometry attribute handling of the reference application")


def gen_g0213():
    r = "G0213"
    vals = [10.0, -2.5, 7.0, 0.125]

    def py(values, idx, clamp):
        out = []
        for i in idx:
            n = len(values)
            if n == 0:
                out += [0.0, 0.0]
            elif 0 <= i < n:
                out += [1.0, values[int(i)]]
            elif clamp:
                out += [1.0, values[0] if i < 0 else values[n - 1]]
            else:
                out += [0.0, 0.0]
        return out

    def add_case(label, values, idx, clamp, group=1):
        case(r, label, group, 0.0, py(values, idx, clamp), p=[1.0 if clamp else 0.0], a=values, b=idx)
    add_case("every index of four values", vals, [0, 1, 2, 3], False)
    add_case("indices out of range on both sides are invalid without clamp", vals, [-1, 4, 5, -100, 3, 0], False)
    add_case("with clamp the indices move to the nearest end", vals, [-1, 4, 5, -100, 3, 0, 2 ** 40, -2 ** 40], True)
    add_case("without clamp huge indices are invalid", vals, [2 ** 40, -2 ** 40], False, group=2)
    add_case("one value, clamp", [3.5], [-7, 0, 1, 9], True, group=2)
    add_case("one value, no clamp", [3.5], [-7, 0, 1, 9], False, group=2)
    add_case("no values: every index invalid even with clamp", [], [0, -1, 5], True, group=2)
    add_case("no values, no clamp", [], [0], False, group=2)
    add_case("no indices", vals, [], True, group=2)
    ROWS[r] = dict(op="geonodes_more::SampleIndex", name="Sample Index", test="FamGeoNodesMore0213", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0213",
                   statement="The Sample Index node, modelled by geonodes_more::SampleIndex for one list of numbers: each requested index gives the value at that place with a valid flag; an index outside the list is invalid with the value 0, or, with clamping on, is moved to the first or last place first (still invalid when the list is empty).",
                   rest="the geometry-domain form (sampling attributes of a geometry component on point, edge, face, corner, curve or instance domains), data types other than a single number, and the evaluation of the sampled field")


def gen_g0122():
    r = "G0122"
    for n in (0, 1, 2, 5, 100):
        case(r, "count %d" % n, 1 if n else 2, 0.0, list(range(n)), p=[n])
    case(r, "a negative count is refused", 2, 0.0, refuse=True, p=[-1])
    case(r, "a count of -1000 is refused", 2, 0.0, refuse=True, p=[-1000])
    ROWS[r] = dict(op="geonodes_more::IndexField", name="Index", test="FamGeoNodesMore0122", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0122",
                   statement="The Index node, modelled by geonodes_more::IndexField: for a domain of count elements it returns the numbers 0, 1 ... count - 1 in order, nothing for an empty domain, and a negative count is refused.",
                   rest="the field form (evaluation on any domain of a real geometry, the evaluation context of the node and the output socket) and its use inside a node group")


def gen_g0223():
    r = "G0223"

    def add_case(label, old, mask, pos, off, group=1):
        want = []
        for i in range(len(old)):
            q = add(pos[i], off[i]) if (not mask or mask[i]) else old[i]
            want += list(q)
        case(r, label, group, 1e-12, want, a=flat3(old), b=list(mask), c=flat3(pos), d=flat3(off))
    old = [(0, 0, 0), (1, 1, 1), (-2, 3, 0.5), (4, 4, 4)]
    pos = [(1, 2, 3), (0, 0, 1), (5, -5, 5), (0.5, 0.5, 0.5)]
    off = [(0.25, 0, 0), (0, -1, 0), (0, 0, 2), (-0.5, -0.5, -0.5)]
    add_case("every point: handle = position + offset", old, [], pos, off)
    add_case("a selection keeps the other handles", old, [0, 1, 0, 1], pos, off)
    add_case("a zero offset puts the handle at the position", old, [1, 1, 1, 1], pos, [(0, 0, 0)] * 4)
    add_case("nothing selected keeps every handle", old, [0, 0, 0, 0], pos, off, group=2)
    add_case("no points", [], [], [], [], group=2)
    case(r, "a selection one short is refused", 2, 0.0, refuse=True, a=flat3(old), b=[1, 0, 1], c=flat3(pos), d=flat3(off))
    case(r, "a selection one too long is refused", 2, 0.0, refuse=True, a=flat3(old), b=[1, 0, 1, 0, 1], c=flat3(pos), d=flat3(off))
    case(r, "one position too few is refused", 2, 0.0, refuse=True, a=flat3(old), b=[], c=flat3(pos[:3]), d=flat3(off))
    case(r, "one position too many is refused", 2, 0.0, refuse=True, a=flat3(old), b=[], c=flat3(pos + [(0, 0, 0)]), d=flat3(off))
    case(r, "one offset too few is refused", 2, 0.0, refuse=True, a=flat3(old), b=[], c=flat3(pos), d=flat3(off[:3]))
    case(r, "one offset too many is refused", 2, 0.0, refuse=True, a=flat3(old), b=[], c=flat3(pos), d=flat3(off + [(0, 0, 0)]))
    ROWS[r] = dict(op="geonodes_more::SetHandlePositions", name="Set Handle Positions", test="FamGeoNodesMore0223", tol="1e-12", kind="map", id="D8-BLENDER-GEONODE-0223",
                   statement="The Set Handle Positions node, modelled by geonodes_more::SetHandlePositions for one handle of each point of a curve: a selected point's handle becomes the given position plus the given offset and an unselected point keeps its handle (an empty selection means every point); a selection, position list or offset list of another length than the handle list is refused.",
                   rest="the choice between the left and the right handle, the node on a whole curve geometry (spline types, handle types that recompute handles) and the field form")


def gen_g0116():
    r = "G0116"

    def add_case(label, pts, hs, rel, group=1):
        want = []
        for p, h in zip(pts, hs):
            want += list(sub(h, p) if rel else h)
        case(r, label, group, 1e-12, want, p=[1.0 if rel else 0.0], a=flat3(pts), b=flat3(hs))
    pts = [(0, 0, 0), (1, 2, 3), (-4, 0.5, 2), (10, 10, 10)]
    hs = [(1, 0, 0), (1, 3, 3), (-5, -0.5, 2), (9, 11, 12)]
    add_case("absolute handle positions", pts, hs, False)
    add_case("relative: handle minus control point", pts, hs, True)
    add_case("a handle on its control point is a zero vector when relative", pts, pts, True, group=2)
    add_case("no points, absolute", [], [], False, group=2)
    add_case("no points, relative", [], [], True, group=2)
    case(r, "one handle too few is refused", 2, 0.0, refuse=True, p=[0.0], a=flat3(pts), b=flat3(hs[:3]))
    case(r, "one handle too many is refused", 2, 0.0, refuse=True, p=[1.0], a=flat3(pts), b=flat3(hs + [(0, 0, 0)]))
    ROWS[r] = dict(op="geonodes_more::HandlePositions", name="Curve Handle Positions", test="FamGeoNodesMore0116", tol="1e-12", kind="map", id="D8-BLENDER-GEONODE-0116",
                   statement="The Curve Handle Positions node, modelled by geonodes_more::HandlePositions for one handle of each point of a curve: it returns the handle's position, or with 'relative' on the vector from the control point to the handle (a handle lying on its control point gives the zero vector); a handle list of another length than the point list is refused.",
                   rest="the choice between the left and the right handle, curves without handles (poly and NURBS splines) and the field form")


def gen_g0241():
    r = "G0241"

    def add_case(label, old, mask, val, group=1):
        want = [(max(v, 0.0) if not math.isnan(v) else v) if (not mask or mask[i]) else old[i] for i, v in enumerate(val)]
        case(r, label, group, 0.0, want, a=old, b=list(mask), c=val)
    old = [0.5, 0.5, 0.5, 0.5, 0.5]
    add_case("values around 0 are floored at 0", old, [], [-2.0, -1e-300, 0.0, 1e-300, 3.5])
    add_case("a selection keeps the other radii", [1.0, 2.0, 3.0, 4.0], [0, 1, 0, 1], [-1.0, 5.0, 6.0, -7.0])
    add_case("an unselected radius is kept even when it is negative", [-3.0, 2.0], [0, 1], [1.0, 1.0], group=2)
    add_case("nothing selected keeps every radius", [1.0, 2.0], [0, 0], [9.0, 9.0], group=2)
    add_case("no points", [], [], [], group=2)
    add_case("a not-a-number value on an unselected point is ignored", [1.0, 2.0], [1, 0], [4.0, NAN], group=2)
    add_case("infinite values", [0.0, 0.0], [], [INF, -INF], group=2)
    case(r, "a not-a-number value on a selected point is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[], c=[4.0, NAN])
    case(r, "a not-a-number value on a selected point of a selection is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[0, 1], c=[4.0, NAN])
    case(r, "a selection one short is refused", 2, 0.0, refuse=True, a=[1.0, 2.0, 3.0], b=[1, 1], c=[0.0] * 3)
    case(r, "a selection one too long is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[1, 1, 1], c=[0.0] * 2)
    case(r, "one value too few is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[], c=[0.0])
    case(r, "one value too many is refused", 2, 0.0, refuse=True, a=[1.0, 2.0], b=[], c=[0.0] * 3)
    ROWS[r] = dict(op="geonodes_more::SetPointRadius", name="Set Point Radius", test="FamGeoNodesMore0241", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0241",
                   statement="The Set Point Radius node, modelled by geonodes_more::SetPointRadius: a selected point's radius becomes its given value floored at 0 (infinite values pass the floor as they are) and an unselected point keeps its radius, even a negative one (an empty selection means every point); a not-a-number value on a selected point, a selection of another length than the radius list and a value list of another length are refused.",
                   rest="the field form, the point-cloud and mesh point domains of a real geometry and the default radius of new points")


def int_clamp_row(r, name, op, lo, hi, test, statement, rest, id_):
    def add_case(label, old, mask, val, group=1):
        def f(v):
            v = max(v, lo)
            return v if hi is None else min(v, hi)
        want = [f(v) if (not mask or mask[i]) else old[i] for i, v in enumerate(val)]
        case(r, label, group, 0.0, want, a=old, b=list(mask), c=val)
    probe = [lo - 5, lo - 1, lo, lo + 1, (hi if hi is not None else lo + 7) - 1, hi if hi is not None else lo + 7, (hi if hi is not None else lo + 7) + 1, 1000000]
    add_case("values around the limits", [0] * len(probe), [], probe)
    add_case("a selection keeps the other values", [9, 9, 9, 9], [1, 0, 0, 1], [lo - 3, lo - 3, lo + 3, lo + 3])
    add_case("the minimum itself is kept", [0], [], [lo], group=2)
    add_case("one below the minimum rises to it", [0], [], [lo - 1], group=2)
    add_case("an unselected value is kept even outside the limits", [lo - 100, 77], [0, 1], [lo, lo], group=2)
    add_case("nothing selected", [5, 6], [0, 0], [1, 1], group=2)
    add_case("no splines", [], [], [], group=2)
    case(r, "a selection one short is refused", 2, 0.0, refuse=True, a=[1, 2, 3], b=[1, 1], c=[0] * 3)
    case(r, "a selection one too long is refused", 2, 0.0, refuse=True, a=[1, 2], b=[1, 1, 1], c=[0] * 2)
    case(r, "one value too few is refused", 2, 0.0, refuse=True, a=[1, 2], b=[], c=[0])
    case(r, "one value too many is refused", 2, 0.0, refuse=True, a=[1, 2], b=[], c=[0] * 3)
    ROWS[r] = dict(op=op, name=name, test=test, tol="exact", kind="map", id=id_, statement=statement, rest=rest)


def gen_g0245():
    int_clamp_row("G0245", "Set Spline Resolution", "geonodes_more::SetSplineResolution", 1, None, "FamGeoNodesMore0245",
                  "The Set Spline Resolution node, modelled by geonodes_more::SetSplineResolution: a selected spline's resolution becomes its given whole-number value raised to at least 1 (no upper limit is modelled) and an unselected spline keeps its resolution (an empty selection means every spline); a selection of another length than the resolution list and a value list of another length are refused.",
                  "the upper limit of the resolution, the field form, the effect of the resolution on evaluated curves and curve types that ignore it", "D8-BLENDER-GEONODE-0245")


def gen_g0239():
    int_clamp_row("G0239", "Set NURBS Order", "geonodes_more::SetNurbsOrder", 2, 6, "FamGeoNodesMore0239",
                  "The Set NURBS Order node, modelled by geonodes_more::SetNurbsOrder: a selected spline's order becomes its given whole-number value limited to the range 2 to 6 and an unselected spline keeps its order (an empty selection means every spline); a selection of another length than the order list and a value list of another length are refused.",
                  "the limit of the order by the control point count, the field form and the effect of the order on evaluated curves", "D8-BLENDER-GEONODE-0239")


# ------------------------------------------------------------------------------------------------ rows 0215 and 0217: triangle mesh sampling
def closest_tri_py(p, a, b, c):
    """Region test for the closest point of a triangle (vertex, edge and face regions by sign tests)."""
    ab, ac, ap = sub(b, a), sub(c, a), sub(p, a)
    d1, d2 = dot(ab, ap), dot(ac, ap)
    if d1 <= 0 and d2 <= 0:
        return a
    bp = sub(p, b)
    d3, d4 = dot(ab, bp), dot(ac, bp)
    if d3 >= 0 and d4 <= d3:
        return b
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0:
        return add(a, mul(ab, d1 / (d1 - d3)))
    cp = sub(p, c)
    d5, d6 = dot(ab, cp), dot(ac, cp)
    if d6 >= 0 and d5 <= d6:
        return c
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0:
        return add(a, mul(ac, d2 / (d2 - d6)))
    va = d3 * d6 - d5 * d4
    if va <= 0 and (d4 - d3) >= 0 and (d5 - d6) >= 0:
        return add(b, mul(sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))))
    den = 1.0 / (va + vb + vc)
    return add(a, add(mul(ab, vb * den), mul(ac, vc * den)))


def nearest_py(V, F, q):
    best = None
    for i, f in enumerate(F):
        c = closest_tri_py(q, V[f[0]], V[f[1]], V[f[2]])
        d = dot(sub(q, c), sub(q, c))
        if best is None or d < best[0]:
            best = (d, i, c)
    return [best[1], best[2][0], best[2][1], best[2][2], best[0]]


def sampled_min_py(V, F, q):
    """Dense barycentric sampling: an upper bound of the distance, used only to assert the region test."""
    best = 1e300
    for f in F:
        a, b, c = V[f[0]], V[f[1]], V[f[2]]
        n = 40
        for i in range(n + 1):
            for j in range(n + 1 - i):
                u, v = i / float(n), j / float(n)
                pt = add(a, add(mul(sub(b, a), u), mul(sub(c, a), v)))
                best = min(best, dot(sub(q, pt), sub(q, pt)))
    return best


def gen_g0215():
    r = "G0215"

    def add_case(label, m, qs, group=1):
        want = []
        for q in qs:
            w = nearest_py(m[0], m[1], q)
            assert sampled_min_py(m[0], m[1], q) >= w[4] - 1e-12, (label, q)
            want += w
        case(r, label, group, 1e-11, want, a=enc(m), b=flat3(qs))
    t1 = ([(0, 0, 0), (4, 0, 0), (0, 3, 0)], [[0, 1, 2]])
    qs = [(1, 1, 5), (1, 1, -2), (2, -3, 1), (-3, -3, 0), (6, -1, 2), (-1, 5, 2), (3, 3, 0), (-1, 1, 0.5), (1, 1, 0), (0, 0, 0), (4, 0, 0), (0, 3, 0), (2, 0, 0), (2, 1.5, 0), (5, 5, 5), (-0.5, -0.5, 1)]
    add_case("one triangle: above and below the face, beyond each edge and each vertex, on the face, on an edge and at the vertices", t1, qs)
    t2 = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], [[0, 1, 2], [0, 2, 3]])
    add_case("a unit square of two triangles: queries over each half, outside and on the diagonal", t2, [(0.75, 0.25, 1), (0.25, 0.75, 1), (2, 0.5, 0), (-1, 0.5, 0), (0.5, 0.5, 0.5), (0.5, 0.5, -3)])
    t3 = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], [[0, 2, 3], [0, 1, 2]])
    add_case("the same square with the faces swapped: a tie over the diagonal goes to face 0, whichever it is", t3, [(0.5, 0.5, 1), (0.25, 0.25, 1), (0.75, 0.25, 1)], group=2)
    V = [(1, 1, 1), (1, -1, -1), (-1, 1, -1), (-1, -1, 1)]
    F4 = [list(f) for f in [(1, 2, 3), (0, 3, 2), (0, 1, 3), (0, 2, 1)]]
    tet = (V, F4)
    rng = Rng(5215)
    qs = [(rng.r(-3, 3), rng.r(-3, 3), rng.r(-3, 3)) for _ in range(14)]
    add_case("a tetrahedron's four triangles and fourteen pseudo-random queries around it", tet, qs)
    oc = G.octa()
    qs = [(rng.r(-2, 2), rng.r(-2, 2), rng.r(-2, 2)) for _ in range(12)]
    add_case("an octahedron's eight triangles and twelve pseudo-random queries", (oc[0], [list(f) for f in oc[1]]), qs)
    add_case("a tilted thin triangle", ([(0, 0, 0), (10, 1, 0), (5, 0.5, 2)], [[0, 1, 2]]), [(5, 5, 5), (-3, 0, 0), (12, 1, 1), (5, 0.4, 1)], group=2)
    add_case("no queries", t1, [], group=2)
    add_case("tiny but valid triangles (edges of 1e-7, area 5e-15) are not refused", ([(0, 0, 0), (1e-7, 0, 0), (0, 1e-7, 0)], [[0, 1, 2]]), [(2e-8, 2e-8, 1e-7), (-1e-7, -1e-7, 0), (2e-7, 0, 0), (3e-8, 3e-8, 0)], group=2)
    add_case("a tiny valid triangle behind a unit one", ([(0, 0, 0), (1, 0, 0), (0, 1, 0), (5, 5, 5), (5 + 1e-7, 5, 5), (5, 5 + 1e-7, 5)], [[0, 1, 2], [3, 4, 5]]), [(5.00000003, 5.00000003, 5.0000001), (0.2, 0.2, 1)], group=2)
    case(r, "a quad face is refused", 2, 0.0, refuse=True, a=enc(G.cube()), b=[0, 0, 0])
    case(r, "a mesh without faces is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0)], [])), b=[0, 0, 0])
    case(r, "an empty mesh is refused", 2, 0.0, refuse=True, a=enc(([], [])), b=[0, 0, 0])
    case(r, "a collinear triangle is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0), (1, 0, 0), (2, 0, 0)], [[0, 1, 2]])), b=[0, 0, 0])
    case(r, "a triangle with a repeated corner is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 1]])), b=[0, 0, 0])
    case(r, "a degenerate triangle behind a good one is refused", 2, 0.0, refuse=True,
         a=enc(([(0, 0, 0), (1, 0, 0), (0, 1, 0), (5, 5, 5)], [[0, 1, 2], [3, 3, 3]])), b=[0, 0, 0])
    case(r, "a corner past the vertices is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 3]])), b=[0, 0, 0])
    case(r, "a negative corner is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, -1, 2]])), b=[0, 0, 0])
    ROWS[r] = dict(op="geonodes_more::SampleNearestSurface", name="Sample Nearest Surface", test="FamGeoNodesMore0215", tol="1e-11", kind="map", id="D8-BLENDER-GEONODE-0215",
                   statement="The Sample Nearest Surface node, modelled by geonodes_more::SampleNearestSurface for a mesh made only of triangles: for each query point it returns the number of the face holding the closest point of the mesh surface, that closest point and the squared distance to it, the lowest-numbered face winning an exact tie; a mesh with no face, a face that is not a triangle, a triangle of zero area or a corner outside the vertex list is refused.",
                   rest="meshes with larger faces (triangulation), attribute interpolation at the closest point (the node's value output on points, edges, faces or corners) and the field form")


def gen_g0217():
    r = "G0217"
    tolerance = 1e-11

    def bary_py(uv, q):
        """Barycentric weights from signed areas of the three sub-triangles."""
        def area2(p0, p1, p2):
            return (p1[0] - p0[0]) * (p2[1] - p0[1]) - (p2[0] - p0[0]) * (p1[1] - p0[1])
        p = [(uv[0], uv[1]), (uv[2], uv[3]), (uv[4], uv[5])]
        total = area2(p[0], p[1], p[2])
        if total == 0:
            return None
        return [area2(q, p[1], p[2]) / total, area2(p[0], q, p[2]) / total, area2(p[0], p[1], q) / total]

    def add_case(label, m, uvs, qs, group=1):
        V, F = m
        want = []
        for q in qs:
            hit = None
            for i, f in enumerate(F):
                b = bary_py(uvs[6 * i:6 * i + 6], q)
                if b is not None and min(b) >= -1e-12:
                    hit = (i, b)
                    break
            if hit is None:
                want += [0, -1, 0, 0, 0, 0, 0, 0]
            else:
                i, b = hit
                P = [sum(b[k] * V[F[i][k]][ax] for k in range(3)) for ax in range(3)]
                want += [1, i] + b + P
        case(r, label, group, tolerance, want, a=enc(m), b=uvs, c=[x for q in qs for x in q])
    m1 = ([(0, 0, 0), (2, 0, 0), (0, 4, 0)], [[0, 1, 2]])
    uv1 = [0, 0, 1, 0, 0, 1]
    add_case("one triangle: inside, at corners, on edges and outside", m1, uv1,
             [(0.25, 0.25), (0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (0.5, 0.5), (0.5, 0.0), (0.0, 0.5), (0.6, 0.6), (-0.1, 0.2), (0.2, -0.1), (2, 2)])
    add_case("the same triangle with a clockwise UV triangle", m1, [0, 0, 0, 1, 1, 0], [(0.25, 0.25), (0.75, 0.75), (0.5, 0.5), (0.1, 0.8)])
    add_case("a UV triangle far from the origin and of other size", m1, [10, 20, 14, 20, 10, 26], [(11, 21), (12, 22), (10, 20), (14, 20), (15, 21)])
    m2 = ([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1)], [[0, 1, 2], [0, 2, 3], [0, 3, 4]])
    uv2 = [0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1, -1, 1]
    add_case("three faces: the lowest face holding a point wins on shared UV edges", m2, uv2, [(0.5, 0.25), (0.25, 0.5), (0.5, 0.5), (0.0, 0.5), (-0.5, 0.75), (0.0, 1.0), (0.5, 0.75)])
    add_case("two faces that overlap in UV space: face 0 wins", m2, [0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 5, 5, 6, 5, 5, 6], [(0.25, 0.25), (5.25, 5.25)])
    add_case("a face of zero UV area contains nothing and is skipped", m2, [0, 0, 1, 1, 2, 2, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1], [(0.5, 0.5), (0.25, 0.25)], group=2)
    add_case("a collinear UV triangle holds no query even on its line", m1, [0, 0, 1, 1, 2, 2], [(1, 1), (0.5, 0.5)], group=2)
    add_case("a general UV triangle with no zero difference: corners, inside and outside", m1, [1, 2, 4, 3, 2, 6], [(1, 2), (4, 3), (2, 6), (2.3, 3.7), (2.5, 3.5), (3, 4), (0, 0), (2.9, 3.9)])
    add_case("a weight of exactly -1e-12 is still inside", m1, uv1, [(-1e-12, 0.5), (0.5, -1e-12)], group=2)
    add_case("barycentric slack: -5e-13 is inside, -2e-12 is outside", m1, uv1, [(-5e-13, 0.5), (-2e-12, 0.5), (0.5, -5e-13), (0.5, -2e-12), (0.5 + 3e-13, 0.5 + 3e-13), (0.5 + 2e-12, 0.5 + 2e-12)], group=2)
    from fractions import Fraction as Fr
    for qq in [(-1.001e-12, 0.5), (0.5, -1.001e-12), (0.5 + 5.005e-13, 0.5 + 5.005e-13)]:
        w = [1 - Fr(qq[0]) - Fr(qq[1]), Fr(qq[0]), Fr(qq[1])]  # exact weights in the UV triangle (0,0),(1,0),(0,1): one is below -1e-12 by 1e-15 at least
        assert min(w) < Fr(-1, 10 ** 12) - Fr(1, 10 ** 16), qq
    add_case("a weight of -1.001e-12 on b1, b2 and b0 in turn is outside (just beyond the slack)", m1, uv1, [(-1.001e-12, 0.5), (0.5, -1.001e-12), (0.5 + 5.005e-13, 0.5 + 5.005e-13)], group=2)
    add_case("a tiny valid UV triangle (edges of 1e-7, UV area 5e-15) is not skipped", m1, [0, 0, 1e-7, 0, 0, 1e-7], [(2.5e-8, 2.5e-8), (0.0, 0.0), (1e-7, 0.0), (6e-8, 6e-8), (5e-8, 5e-8)], group=2)
    add_case("no faces and a query", ([(0, 0, 0)], []), [], [(0.5, 0.5)], group=2)
    add_case("no queries", m1, uv1, [], group=2)
    case(r, "a quad face is refused", 2, 0.0, refuse=True, a=enc(G.cube()), b=[0] * 36, c=[0.5, 0.5])
    case(r, "one UV number too few is refused", 2, 0.0, refuse=True, a=enc(m1), b=uv1[:5], c=[0.5, 0.5])
    case(r, "one UV number too many is refused", 2, 0.0, refuse=True, a=enc(m1), b=uv1 + [0], c=[0.5, 0.5])
    case(r, "UV numbers for a mesh without faces are refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0)], [])), b=[0], c=[0.5, 0.5])
    case(r, "a corner past the vertices is refused", 2, 0.0, refuse=True, a=enc(([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [[0, 1, 3]])), b=uv1, c=[0.5, 0.5])
    ROWS[r] = dict(op="geonodes_more::SampleUvSurface", name="Sample UV Surface", test="FamGeoNodesMore0217", tol="1e-11", kind="map", id="D8-BLENDER-GEONODE-0217",
                   statement="The Sample UV Surface node, modelled by geonodes_more::SampleUvSurface for a mesh made only of triangles with one (u, v) pair per corner: for each query (u, v) it returns whether some face's UV triangle contains it (edges and corners included, with 1e-12 of slack on each barycentric weight), and for the lowest-numbered such face its number, the three barycentric weights and the point of that face they give; a triangle of zero UV area contains nothing; a face that is not a triangle, a corner outside the vertex list and a corner-UV list of another length than six numbers per face are refused.",
                   rest="meshes with larger faces, attribute interpolation of the sampled value (the node's value output on any domain), the UV map choice and the field form")


# ------------------------------------------------------------------------------------------------ row 0162: merge points
def merge_py(P, mask, dist):
    n = len(P)
    parent = [None] * n
    kept = []
    for i in range(n):
        if parent[i] is not None:
            continue
        parent[i] = len(kept)
        kept.append(i)
        if mask and not mask[i]:
            continue
        for j in range(i + 1, n):
            if parent[j] is None and (not mask or mask[j]):
                dd = math.sqrt(sum((P[j][k] - P[i][k]) ** 2 for k in range(3)))
                if dd <= dist:
                    parent[j] = parent[i]
    return [len(kept)] + parent + [x for i in kept for x in P[i]]


def gen_g0162():
    r = "G0162"

    def add_case(label, P, mask, dist, group=1):
        case(r, label, group, 0.0, merge_py(P, mask, dist), p=[dist], a=flat3(P), b=list(mask))
    add_case("a chain 0, 1, 2 at distance 1: the third is too far from the first kept point", [(0, 0, 0), (1, 0, 0), (2, 0, 0)], [], 1.0)
    add_case("a chain 0, 1, 2, 3 at distance 1.5", [(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)], [], 1.5)
    add_case("a 3-4-5 triangle: exactly the distance is merged", [(0, 0, 0), (3, 4, 0), (10, 10, 10)], [], 5.0)
    add_case("a 3-4-5 triangle: just under the distance is not", [(0, 0, 0), (3, 4, 0), (10, 10, 10)], [], 4.999999)
    add_case("a point to the left of an earlier one is merged into the earlier one", [(5, 0, 0), (4, 0, 0), (5.5, 0, 0)], [], 1.0)
    add_case("distance 0 merges only identical points", [(1, 1, 1), (1, 1, 1), (1, 1, 1.0000001), (1, 1, 1)], [], 0.0)
    add_case("two clusters in three dimensions", [(0, 0, 0), (0.1, 0.1, 0.1), (5, 5, 5), (5.1, 5, 4.9), (0, 0.2, 0)], [], 0.4)
    add_case("a selection: unselected points are never merged or merged into", [(0, 0, 0), (0.1, 0, 0), (0.2, 0, 0), (0.3, 0, 0)], [1, 0, 1, 1], 0.5)
    add_case("a selection: an unselected first point keeps its neighbours apart", [(0, 0, 0), (0.1, 0, 0), (0.2, 0, 0)], [0, 1, 1], 0.5)
    add_case("coincident points where only the later one is selected", [(1, 1, 1), (1, 1, 1)], [0, 1], 1.0)
    rng = Rng(5162)
    P = [(float(int(rng.u() * 6)), float(int(rng.u() * 6)), float(int(rng.u() * 6))) for _ in range(40)]
    add_case("forty pseudo-random lattice points, distance 1", P, [], 1.0)
    add_case("the same points, distance 1.5 (strictly between lattice distances)", P, [], 1.5)
    add_case("the same points with a pseudo-random selection, distance 2", P, [1 if rng.u() < 0.5 else 0 for _ in P], 2.0)
    add_case("a huge distance merges everything selected into the first", [(0, 0, 0), (50, 0, 0), (0, 70, 0), (9, 9, 9)], [], 1000.0, group=2)
    add_case("nothing selected keeps every point", [(0, 0, 0), (0, 0, 0)], [0, 0], 10.0, group=2)
    add_case("one point", [(1, 2, 3)], [], 1.0, group=2)
    add_case("no points", [], [], 1.0, group=2)
    case(r, "a negative distance is refused", 2, 0.0, refuse=True, p=[-0.001], a=flat3([(0, 0, 0)]))
    case(r, "a tiny negative distance is refused", 2, 0.0, refuse=True, p=[-1e-300], a=flat3([(0, 0, 0), (1, 1, 1)]))
    case(r, "a not-a-number distance is refused", 2, 0.0, refuse=True, p=[NAN], a=flat3([(0, 0, 0)]))
    case(r, "a selection one short is refused", 2, 0.0, refuse=True, p=[1.0], a=flat3([(0, 0, 0), (1, 1, 1), (2, 2, 2)]), b=[1, 1])
    case(r, "a selection one too long is refused", 2, 0.0, refuse=True, p=[1.0], a=flat3([(0, 0, 0), (1, 1, 1)]), b=[1, 1, 1])
    ROWS[r] = dict(op="geonodes_more::MergePoints", name="Merge Points", test="FamGeoNodesMore0162", tol="exact", kind="map", id="D8-BLENDER-GEONODE-0162",
                   statement="The Merge Points node, modelled by geonodes_more::MergePoints for a list of points: scanning in order, a selected point that is not yet merged is kept and every later selected, not yet merged point within the given straight-line distance of it (inclusive) is merged into it, so a chain of points each within the distance of the next is not collapsed as a whole; kept points are not moved, unselected points are always kept, the result lists for each input point the number of its kept point and the kept points in order of their first input point; a negative or not-a-number distance and a selection of another length than the point list are refused (an empty selection means every point).",
                   rest="the 'connected' merge mode, the all-points mode of the reference application and its choice of the surviving point, merging of edges and faces of a mesh (topology updates) and the attribute handling of merged points")


# ------------------------------------------------------------------------------------------------ shader rows
def fresnel_py(c, eta):
    if c == 0:
        return 1.0
    ct = math.sqrt(1.0 - (1.0 - c * c) / (eta * eta))
    rs = (c - eta * ct) / (c + eta * ct)
    rp = (eta * c - ct) / (eta * c + ct)
    return 0.5 * (rs * rs + rp * rp)


def layer_py(blend, n, i):
    ln, li = norm(n), norm(i)
    c = min(1.0, abs(dot(n, i)) / (ln * li))
    b = max(0.0, min(0.99999, blend))
    e = 2.0 * b if b < 0.5 else 0.5 / (1.0 - b)
    return [fresnel_py(c, 1.0 / (1.0 - b)), (1.0 - c) ** e]


def gen_s0038():
    r = "S0038"

    def add_case(label, blend, n, i, group=1):
        case(r, label, group, 1e-12, layer_py(blend, n, i), p=[blend], a=list(n), b=list(i))
    for th in (0.0, 0.3, 0.8, 1.2, 1.5, 1.5707):
        add_case("blend 0.5 at %.4f rad from the normal" % th, 0.5, (0, 0, 1), (math.sin(th), 0, math.cos(th)))
    for bl in (0.0, 0.1, 0.25, 0.4, 0.49, 0.51, 0.6, 0.75, 0.9, 0.99, 0.99999):
        add_case("blend %g at 1 rad" % bl, bl, (0, 0, 1), (math.sin(1.0), 0, math.cos(1.0)))
    add_case("a ray leaving the back of the surface counts like one arriving at the front", 0.3, (0, 0, 1), (0.6, 0.0, -0.8))
    add_case("vectors are normalised: lengths 3 and 0.2", 0.7, (0, 0, 3), (0.12, 0.0, 0.16))
    add_case("a tilted normal", 0.45, (1, 2, 2), (2, -1, 2))
    add_case("a ray along the normal: no facing, only the normal-incidence reflection", 0.8, (0, 0, 2), (0, 0, 5), group=2)
    add_case("blend 0 and a ray along the normal: facing 1 (0 to the power 0), reflection 0", 0.0, (0, 0, 1), (0, 0, 1), group=2)
    add_case("grazing: full reflection, facing 1", 0.5, (0, 0, 1), (1, 0, 0), group=2)
    add_case("grazing with blend 0: still full reflection", 0.0, (0, 0, 1), (0, 1, 0), group=2)
    add_case("a blend below 0 acts like 0", -0.3, (0, 0, 1), (0.6, 0, 0.8), group=2)
    add_case("a blend above 0.99999 acts like 0.99999", 1.7, (0, 0, 1), (0.6, 0, 0.8), group=2)
    add_case("a blend of exactly 1 acts like 0.99999", 1.0, (0, 0, 1), (0.6, 0, 0.8), group=2)
    # parallel vectors whose normalised dot product rounds above 1 in double arithmetic must be clamped (a NaN would follow)
    rng = Rng(5038)
    found = 0
    for _ in range(5000):
        v = (rng.r(0.1, 3), rng.r(0.1, 3), rng.r(0.1, 3))
        s = rng.r(0.3, 4)
        w = mul(v, s)
        w = (w[0], w[1], w[2])
        if abs(dot(v, w)) / (norm(v) * norm(w)) > 1.0:
            add_case("parallel vectors whose rounded cosine exceeds 1 (case %d)" % found, 0.4, v, w, group=2)
            found += 1
            if found == 3:
                break
    assert found == 3
    case(r, "a zero normal is refused", 2, 0.0, refuse=True, p=[0.5], a=[0, 0, 0], b=[0, 0, 1])
    case(r, "a zero incoming direction is refused", 2, 0.0, refuse=True, p=[0.5], a=[0, 0, 1], b=[0, 0, 0])
    case(r, "a not-a-number blend is refused", 2, 0.0, refuse=True, p=[NAN], a=[0, 0, 1], b=[0, 0, 1])
    case(r, "an infinite blend is refused", 2, 0.0, refuse=True, p=[INF], a=[0, 0, 1], b=[0, 0, 1])
    case(r, "an infinite normal is refused", 2, 0.0, refuse=True, p=[0.5], a=[INF, 0, 1], b=[0, 0, 1])
    case(r, "a not-a-number incoming direction is refused", 2, 0.0, refuse=True, p=[0.5], a=[0, 0, 1], b=[0, NAN, 1])
    case(r, "an infinite y of the normal is refused", 2, 0.0, refuse=True, p=[0.5], a=[0, INF, 1], b=[0, 0, 1])
    case(r, "an infinite z of the normal is refused", 2, 0.0, refuse=True, p=[0.5], a=[0, 0, INF], b=[0, 0, 1])
    ROWS[r] = dict(op="shadernodes_more::LayerWeightEval", name="Layer Weight", test="FamGeoNodesMoreShd0038", tol="1e-12", kind="shade", id="D8-BLENDER-SHDNODE-0038",
                   statement="The Layer Weight node, modelled by shadernodes_more::LayerWeightEval: with c the absolute cosine between the unit normal and the unit incoming direction and the blend limited to [0, 0.99999], the facing output is (1 - c) to the power e with e = 2 blend below 0.5 and 0.5 / (1 - blend) from 0.5 on, and the fresnel output is the unpolarised Fresnel reflectance of a dielectric interface of relative index 1 / (1 - blend) at that cosine (full reflection at grazing incidence); a zero-length or not-finite vector and a not-finite blend are refused.",
                   rest="the reference application's own blend-to-index mapping and exponent rule, the normal input defaulting to the interpolated surface normal, back-facing handling and the node's output colours in a shading context")


def gen_s0041():
    r = "S0041"
    for kind, name, f in [(0, "quadratic", lambda s, d: s), (1, "linear", lambda s, d: s * d), (2, "constant", lambda s, d: s * d * d)]:
        for s, d in [(100.0, 4.0), (2.5, 0.5), (-8.0, 3.0), (0.0, 7.0), (1.0, 1e-3), (1000.0, 250.0)]:
            case(r, "%s falloff, strength %g at distance %g" % (name, s, d), 1, 1e-9, [f(s, d)], p=[s, d, kind])
        case(r, "%s falloff at distance 0" % name, 2, 0.0, [f(5.0, 0.0)], p=[5.0, 0.0, kind])
    case(r, "an infinite strength passes through", 2, 0.0, [INF], p=[INF, 3.0, 0])
    case(r, "a negative distance is refused", 2, 0.0, refuse=True, p=[1.0, -1e-9, 1])
    case(r, "a not-a-number distance is refused", 2, 0.0, refuse=True, p=[1.0, NAN, 1])
    case(r, "a not-a-number strength is refused", 2, 0.0, refuse=True, p=[NAN, 1.0, 1])
    case(r, "kind 3 is refused", 2, 0.0, refuse=True, p=[1.0, 1.0, 3])
    case(r, "kind -1 is refused", 2, 0.0, refuse=True, p=[1.0, 1.0, -1])
    ROWS[r] = dict(op="shadernodes_more::LightFalloff", name="Light Falloff", test="FamGeoNodesMoreShd0041", tol="1e-9", kind="shade", id="D8-BLENDER-SHDNODE-0041",
                   statement="The Light Falloff node, modelled by shadernodes_more::LightFalloff: the value it passes to the light's own inverse-square law is the strength for the quadratic kind, strength times distance for the linear kind and strength times distance squared for the constant kind, so the intensity after the 1 / distance^2 of the light is strength / d^2, strength / d and strength; a negative or not-a-number distance, a not-a-number strength and another kind are refused.",
                   rest="the smooth input of the reference application that softens the falloff near the light, the evaluation inside a light-ray shading context and the node's output in a shader graph")


def gen_s0022():
    r = "S0022"

    def add_case(label, M, p, group=1):
        q = local_py(M, p)
        d = norm(q)
        v = (q[0] / d, q[1] / d, q[2] / d) if d > 0 else (0.0, 0.0, 0.0)
        case(r, label, group, 1e-11, list(v) + [-q[2], d], a=M, b=list(p))
    add_case("a camera at the origin looking down -z: a point 5 ahead", IDENT, (0, 0, -5))
    add_case("a point behind the camera has negative depth", IDENT, (1, 2, 3))
    add_case("a translated camera", trs((10, 0, 0), (0, 0, 0), (1, 1, 1)), (10, 0, -2))
    add_case("a camera turned 90 degrees about x (it looks along +y)", trs((0, 0, 0), (PI / 2, 0, 0), (1, 1, 1)), (0, 7, 0))
    add_case("a general rotated and translated camera", trs((1, -2, 3), (0.4, -0.3, 1.1), (1, 1, 1)), (4, 5, -6))
    add_case("a scaled camera frame", trs((1, 2, 3), (0.2, 0.3, 0.4), (2, 3, 0.5)), (0, 0, 0))
    add_case("a mirrored camera frame", trs((0, 0, 0), (0, 0, 0), (-1, 1, 1)), (3, 4, -5))
    add_case("a point closer than one unit: the vector is still a unit vector", IDENT, (0.1, 0.2, -0.3), group=2)
    add_case("a point closer than one unit to a scaled camera", trs((0, 0, 0), (0, 0, 0), (4, 4, 4)), (0.5, 0.25, -0.125), group=2)
    add_case("a tiny but valid camera frame (scale 1e-5, determinant 1e-15) is not singular", trs((1e-5, 2e-5, 3e-5), (0.4, -0.3, 1.1), (1e-5, 1e-5, 1e-5)), (3e-5, -1e-5, -2e-5), group=2)
    add_case("a camera frame with scales 1e-3, 1e-4, 1e-6 (determinant 1e-13)", trs((0, 0, 0), (0.2, 0.1, 0.3), (1e-3, 1e-4, 1e-6)), (1e-3, 2e-4, -3e-6), group=2)
    add_case("a point at the camera: zero vector, zero depth, zero distance", trs((1, 2, 3), (0.3, 0.2, 0.1), (1, 1, 1)), (1, 2, 3), group=2)
    add_case("a point on the viewing plane has zero depth", IDENT, (3, 4, 0), group=2)
    for k, name in [(12, "x"), (13, "y"), (14, "z")]:
        M = list(IDENT)
        M[k] = 0.5
        case(r, "a matrix with a non-zero bottom %s entry is refused" % name, 2, 0.0, refuse=True, a=M, b=[1, 1, 1])
    M = list(IDENT)
    M[15] = 2.0
    case(r, "a matrix whose bottom-right entry is not 1 is refused", 2, 0.0, refuse=True, a=M, b=[1, 1, 1])
    case(r, "a singular matrix is refused", 2, 0.0, refuse=True, a=trs((0, 0, 0), (0, 0, 0), (1, 0, 1)), b=[1, 1, 1])
    case(r, "a zero-scale x axis is refused", 2, 0.0, refuse=True, a=trs((0, 0, 0), (0, 0, 0), (0, 1, 1)), b=[1, 1, 1])
    case(r, "a zero-scale z axis is refused", 2, 0.0, refuse=True, a=trs((0, 0, 0), (0, 0, 0), (1, 1, 0)), b=[1, 1, 1])
    ROWS[r] = dict(op="shadernodes_more::CameraData", name="Camera Data", test="FamGeoNodesMoreShd0022", tol="1e-11", kind="shade", id="D8-BLENDER-SHDNODE-0022",
                   statement="The Camera Data node, modelled by shadernodes_more::CameraData: the world point is expressed in the camera's frame (the inverse of the affine camera-to-world matrix, the camera looking down its -z axis) and the node returns the unit vector from the camera to the point (zero for a point at the camera), the depth along the viewing axis (the negated z) and the straight distance; a matrix that is not affine (bottom row other than 0 0 0 1) or has a zero determinant is refused.",
                   rest="the camera of the active scene or render, the projection type, lens and clipping settings, and the node's use in a shading context (view vector as a surface-relative direction)")


def gen_s0078():
    r = "S0078"

    def add_case(label, M, lo, hi, p, group=1):
        q = local_py(M, p)
        gen = [((q[k] - lo[k]) / (hi[k] - lo[k])) if hi[k] > lo[k] else 0.0 for k in range(3)]
        case(r, label, group, 1e-11, gen + list(q), a=M, b=list(lo), c=list(hi), d=list(p))
    add_case("identity object, unit box: generated equals the point", IDENT, (0, 0, 0), (1, 1, 1), (0.25, 0.5, 0.75))
    add_case("a box from -1 to 3 on each axis", IDENT, (-1, -1, -1), (3, 3, 3), (1, 0, 3))
    add_case("a translated and scaled object", trs((1, 2, 3), (0, 0, 0), (2, 4, 8)), (-1, -1, -1), (1, 1, 1), (3, 6, 11))
    add_case("a turned object", trs((0, 0, 0), (0.3, 0.5, 0.7), (1, 1, 1)), (-2, -3, -4), (2, 3, 4), (1, 1, 1))
    add_case("a mirrored object", trs((0, 0, 0), (0, 0, 0), (-1, 1, 1)), (0, 0, 0), (1, 1, 1), (-0.5, 0.5, 0.5))
    add_case("points outside the box give coordinates outside 0 to 1", IDENT, (0, 0, 0), (2, 2, 2), (-2, 5, 1))
    add_case("a box of zero size on x gives 0 for x only", IDENT, (1, 0, 0), (1, 2, 2), (4, 1, 1), group=2)
    add_case("a box of zero size on y gives 0 for y only", IDENT, (0, 1, 0), (2, 1, 2), (1, 4, 1), group=2)
    add_case("a box of zero size on z gives 0 for z only", IDENT, (0, 0, 1), (2, 2, 1), (1, 1, 4), group=2)
    add_case("a box of zero size everywhere", IDENT, (1, 1, 1), (1, 1, 1), (3, 3, 3), group=2)
    add_case("a tiny but valid object matrix (scale 1e-5, determinant 1e-15) is not singular", trs((1e-5, 2e-5, 3e-5), (0.4, -0.3, 1.1), (1e-5, 1e-5, 1e-5)), (-1, -1, -1), (1, 1, 1), (3e-5, -1e-5, -2e-5), group=2)
    add_case("an object matrix with scales 1e-3, 1e-4, 1e-6 (determinant 1e-13)", trs((0, 0, 0), (0.2, 0.1, 0.3), (1e-3, 1e-4, 1e-6)), (-1, -1, -1), (1, 1, 1), (1e-3, 2e-4, -3e-6), group=2)
    add_case("a very thin box is not zero size", IDENT, (0, 0, 0), (1e-9, 1, 1), (5e-10, 0.5, 0.5), group=2)
    case(r, "a box with max below min on x is refused", 2, 0.0, refuse=True, a=IDENT, b=[1, 0, 0], c=[0.5, 1, 1], d=[0, 0, 0])
    case(r, "a box with max below min on y is refused", 2, 0.0, refuse=True, a=IDENT, b=[0, 1, 0], c=[1, 0.5, 1], d=[0, 0, 0])
    case(r, "a box with max below min on z is refused", 2, 0.0, refuse=True, a=IDENT, b=[0, 0, 1], c=[1, 1, 0.5], d=[0, 0, 0])
    case(r, "a singular object matrix is refused", 2, 0.0, refuse=True, a=trs((0, 0, 0), (0, 0, 0), (1, 0, 1)), b=[0, 0, 0], c=[1, 1, 1], d=[0, 0, 0])
    M = list(IDENT)
    M[13] = 1.0
    case(r, "a non-affine object matrix is refused", 2, 0.0, refuse=True, a=M, b=[0, 0, 0], c=[1, 1, 1], d=[0, 0, 0])
    ROWS[r] = dict(op="shadernodes_more::TextureCoordinates", name="Texture Coordinate", test="FamGeoNodesMoreShd0078", tol="1e-11", kind="shade", id="D8-BLENDER-SHDNODE-0078",
                   statement="The Texture Coordinate node, modelled by shadernodes_more::TextureCoordinates for its object and generated outputs: the object coordinate is the world point expressed in the frame of the affine object-to-world matrix, and the generated coordinate maps the object's bounding box (lowest to highest corner) onto 0 to 1 on each axis, an axis of zero size giving 0; a bounding box with the highest corner below the lowest on some axis, and a non-affine or singular matrix, are refused.",
                   rest="the camera, window, normal, UV, reflection and sky outputs of the node, the bounding box of a real object or mesh and the evaluation of the point inside a render")


def curve_enc(xs, ys=None):
    ys = xs if ys is None else ys
    return [len(xs), len(ys)] + list(xs) + list(ys)


def gen_s0094():
    r = "S0094"

    def ev(xs, ys, v):
        if v <= xs[0]:
            return ys[0]
        if v >= xs[-1]:
            return ys[-1]
        k = max(i for i in range(len(xs)) if xs[i] < v)
        return ys[k] + (ys[k + 1] - ys[k]) * (v - xs[k]) / (xs[k + 1] - xs[k])

    CX = ([0.0, 0.5, 1.0], [0.0, 1.0, 0.5])
    CY = ([-1.0, 0.0, 2.0, 4.0], [1.0, 1.0, 0.0, 3.0])
    CZ = ([0.25], [0.75])

    def add_case(label, v, fac, curves=(CX, CY, CZ), group=1):
        out = []
        f = max(0.0, min(1.0, fac))
        for i in range(3):
            c = ev(curves[i][0], curves[i][1], v[i])
            out.append(v[i] + f * (c - v[i]))
        case(r, label, group, 1e-12, out, p=[fac], a=curve_enc(*curves[0]), b=curve_enc(*curves[1]), c=curve_enc(*curves[2]), d=list(v))
    add_case("full factor, values inside every curve", (0.25, 1.0, 3.0), 1.0)
    add_case("half factor", (0.75, -0.5, 0.0), 0.5)
    add_case("zero factor returns the input", (0.75, -0.5, 0.0), 0.0)
    add_case("values below every first point", (-3.0, -7.0, -1.0), 1.0)
    add_case("values above every last point", (9.0, 11.0, 5.0), 1.0)
    add_case("values exactly on the control points", (0.5, 0.0, 0.25), 1.0)
    add_case("values exactly on the first and last control points", (0.0, 4.0, 0.25), 1.0)
    add_case("a factor below 0 acts as 0", (0.3, 0.3, 0.3), -2.0, group=2)
    add_case("a factor above 1 acts as 1", (0.3, 0.3, 0.3), 3.0, group=2)
    add_case("a factor of 0.25 with values outside the curves", (2.0, -5.0, 0.0), 0.25, group=2)
    add_case("single-point curves on every channel are constants", (0.1, 0.2, 0.3), 1.0, curves=(([0.0], [5.0]), ([1.0], [-5.0]), ([2.0], [0.0])), group=2)
    add_case("a steep segment", (0.001, 0.0, 0.0), 1.0, curves=(([0.0, 0.002], [0.0, 10.0]), CY, CZ), group=2)
    add_case("the end values stay exact beside an infinite neighbour", (0.0, 1.0, 0.5), 1.0, curves=(([0.0, 1.0], [0.0, INF]), ([0.0, 1.0], [-INF, 5.0]), CZ), group=2)
    ok = curve_enc([0.0, 1.0])
    for k, bad in enumerate([curve_enc([]), curve_enc([0.0, 0.0]), curve_enc([1.0, 0.0]), curve_enc([0.0, 1.0, 0.5]), curve_enc([0.0, 1.0], [0.0]), curve_enc([0.0], [0.0, 1.0]), [0, 0]]):
        for ch, name in enumerate("abc"):
            lists = [ok, ok, ok]
            lists[ch] = bad
            case(r, "a bad curve (kind %d) on channel %d is refused" % (k, ch), 2, 0.0, refuse=True, p=[1.0], a=lists[0], b=lists[1], c=lists[2], d=[0.5, 0.5, 0.5])
    case(r, "a not-a-number factor is refused", 2, 0.0, refuse=True, p=[NAN], a=ok, b=ok, c=ok, d=[0.5, 0.5, 0.5])
    ROWS[r] = dict(op="shadernodes_more::VectorCurves", name="Vector Curves", test="FamGeoNodesMoreShd0094", tol="1e-12", kind="shade", id="D8-BLENDER-SHDNODE-0094",
                   statement="The Vector Curves node, modelled by shadernodes_more::VectorCurves: each of the x, y and z channels goes through its own piecewise-linear curve (the first value below the first control point, the last above the last, a single point giving a constant), and the result is the input moved towards that curve value by the factor limited to [0, 1] (factor 0 returns the input); a curve with no point, with lists of different lengths or with x values that do not strictly increase on any channel, and a not-a-number factor, are refused.",
                   rest="the curve interpolation modes of the reference application (smooth, extend modes), the curve editing, the clamping of the curve range and the node's use inside a material")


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


GENS = [gen_g0052, gen_g0169, gen_g0123, gen_g0125, gen_g0126, gen_g0235, gen_g0253, gen_g0213, gen_g0122, gen_g0223, gen_g0116, gen_g0241, gen_g0245, gen_g0239,
        gen_g0215, gen_g0217, gen_g0162, gen_s0038, gen_s0041, gen_s0022, gen_s0078, gen_s0094]
CLAUSES = [{"id": "c1", "text": "the value cases of the table (closed-form and generated inputs of several shapes and sizes) give exactly the result of the stated model, every number of every case compared within the stated tolerance"},
           {"id": "c2", "text": "the edge cases of the table (empty inputs, out-of-range numbers, degenerate shapes, thresholds on both sides, identities) give the stated result, and each invalid input of the table is refused with std::invalid_argument and no result"}]


def main():
    for g in GENS:
        g()
    out = ["// GENERATED by tools/xo/family_harness/gen_geonodes_more.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms and independently written second implementations), not from the C++ under test.",
           "#pragma once", '#include "../fam_geonodes_more_types.h"', "", "namespace fam_geonodes_more {", ""]
    for rid in sorted(CASES):
        out.append("static const std::vector<Case> k%sc = {" % rid)
        for c in CASES[rid]:
            out.append('    {"%s", %d, %s, %s, %s, %s, %s, %s, %s, %s},' % (c["label"].replace("\\", "\\\\").replace('"', '\\"'), c["group"], fnum(c["tol"]), vec(c["p"]), vec(c["a"]),
                                                                          vec(c["b"]), vec(c["c"]), vec(c["d"]), vec(c["want"]), "true" if c["refuse"] else "false"))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_geonodes_more")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_geonodes_more_data.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_geonodes_more.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_geonodes_more_data.h through fam_geonodes_more_support.h.",
         '#include "data/fam_geonodes_more_data.h"', '#include "fam_geonodes_more_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for key in sorted(ROWS):
        row = ROWS[key]
        rid = row["id"]
        t.append("D8_EXTRA_TEST(%s) {" % row["test"])
        t.append("  const std::vector<fam_geonodes_more::Case>& cases = fam_geonodes_more::k%sc;" % key)
        for cl in ("c1", "c2"):
            t.append("  // clause: %s %s" % (rid, cl))
            t.append('  fam_geonodes_more::CheckGroup("%s", cases, fam_geonodes_more::Run%s, %d);' % (rid, key, 1 if cl == "c1" else 2))
        t.append("}")
        t.append("")
        cs = CASES[key]
        n1 = sum(1 for c in cs if c["group"] == 1)
        nref = sum(1 for c in cs if c["refuse"])
        labels = "; ".join(c["label"] for c in cs)
        tol = row["tol"]
        rows.append(dict(id=rid, key=key, test="extra::" + row["test"], op=row["op"], name=row["name"], split_id=None, statement=row["statement"],
                         corpus="%d value cases and %d edge cases (%d of them invalid inputs that must be refused) generated by tools/xo/family_harness/gen_geonodes_more.py in pure Python: %s" % (n1, len(cs) - n1, nref, labels),
                         tolerance=({"class": "EXACT", "threshold": "every compared number equal"} if tol == "exact" else {"class": "TOLERANCE", "threshold": "%s absolute on every compared number" % tol}),
                         rest=row["rest"], kind=row["kind"], clauses=CLAUSES, src=("dino8-kernel/src/shadernodes_more_sq29.cpp" if key.startswith("S") else "dino8-kernel/src/geonodes_more_sq29.cpp")))
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_geonodes_more_tests.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(t) + "\n")
    with open(os.path.join(HERE, "geonodes_more_rows.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(rows), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
