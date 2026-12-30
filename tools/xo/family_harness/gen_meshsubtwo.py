#!/usr/bin/env python3
"""Oracle generator of the meshsubtwo family: selection and edit operations on small triangle/quad meshes (kernel functions in
dino8-kernel/src/mesh_edit.cpp, mesh_edit_sq13.cpp, mesh_edit_sq13b.cpp).

Every expected value is computed here in pure Python (graph searches, brute-force path enumeration, plane geometry) from the written
definition of the operation on a small input mesh, never by calling the C++ under test.  Closed forms (rows and columns of a grid,
the 12 edges of a cube at 90 degrees, ...) are asserted against the general oracle in sanity().  Outputs (byte-identical):
  dino8-kernel/tests/extra/data/fam_meshsubtwo_data.h   tables
  dino8-kernel/tests/extra/fam_meshsubtwo_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/meshsubtwo_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import itertools, json, math, os, struct, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_meshsubtwo_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_meshsubtwo_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/meshsubtwo_rows.json")

# ------------------------------------------------------------------ small vector helpers
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def dist(a, b): return norm(sub(a, b))
def unit(a):
    n = norm(a)
    return (a[0] / n, a[1] / n, a[2] / n)

def key(a, b): return (a, b) if a < b else (b, a)

# ------------------------------------------------------------------ meshes: (points, faces)
def grid(nx, ny, xs=None, ys=None):
    xs = xs or [float(i) for i in range(nx + 1)]
    ys = ys or [float(j) for j in range(ny + 1)]
    P = [(xs[i], ys[j], 0.0) for j in range(ny + 1) for i in range(nx + 1)]
    F = []
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            F.append([a, a + 1, a + nx + 2, a + nx + 1])
    return P, F

def tri_grid(nx, ny):
    P, Q = grid(nx, ny)
    F = []
    for q in Q:
        F.append([q[0], q[1], q[2]])
        F.append([q[0], q[2], q[3]])
    return P, F

def cube():
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 1.0), (1.0, 1.0, 1.0), (0.0, 1.0, 1.0)]
    return P, [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]

DIRS = [(1.0, 0.0), (0.0, 1.0), (-1.0, 0.0), (0.0, -1.0)]

def cylinder(rows):
    """four quads round a square tube of `rows` bands; ring k at z = j; both ends open"""
    P = [(DIRS[k][0], DIRS[k][1], float(j)) for j in range(rows + 1) for k in range(4)]
    F = []
    for j in range(rows):
        for k in range(4):
            F.append([j * 4 + k, j * 4 + (k + 1) % 4, (j + 1) * 4 + (k + 1) % 4, (j + 1) * 4 + k])
    return P, F

def torus():
    """4 x 4 quads wrapped both ways: no boundary, every vertex has four edges"""
    prof = [(3.0, 0.0), (4.0, 1.0), (3.0, 2.0), (2.0, 1.0)]
    P = [(prof[j][0] * DIRS[k][0], prof[j][0] * DIRS[k][1], prof[j][1]) for j in range(4) for k in range(4)]
    F = []
    for j in range(4):
        for k in range(4):
            F.append([j * 4 + k, j * 4 + (k + 1) % 4, ((j + 1) % 4) * 4 + (k + 1) % 4, ((j + 1) % 4) * 4 + k])
    return P, F

def bowtie():
    """two quads that meet only at vertex 0"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (-1.0, 0.0, 0.0), (-1.0, -1.0, 0.0), (0.0, -1.0, 0.0)], \
           [[0, 1, 2, 3], [0, 4, 5, 6]]

def islands():
    """two unit quads apart, a triangle, and vertex 12 that no face uses"""
    P, F = grid(1, 1)
    P2 = [(x + 3.0, y, z) for (x, y, z) in P]
    P3 = [(7.0, 0.0, 0.0), (8.0, 0.0, 0.0), (7.0, 1.0, 0.0)]
    return P + P2 + P3 + [(9.0, 9.0, 0.0)], F + [[a + 4 for a in F[0]]] + [[8, 9, 10]]

def fin():
    """three triangles on the one edge 0-1"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (0.5, -1.0, 0.0), (0.5, 0.0, 1.0)], [[0, 1, 2], [1, 0, 3], [0, 1, 4]]

def fold():
    """two unit quads sharing the edge y = 1 and meeting at 45 degrees"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, 2.0, 1.0), (0.0, 2.0, 1.0)], [[0, 1, 2, 3], [3, 2, 4, 5]]

def fin90():
    """three triangles on the one edge 0-1; the first two meet at 90 degrees (normals +z and +y), the third at 90 degrees to the first"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (0.5, 0.0, 1.0), (0.5, -1.0, 0.0)], [[0, 1, 2], [1, 0, 3], [0, 1, 4]]

def slackfold():
    """two quads sharing the edge y = 1 and meeting at about 30 degrees (the second rises by sin 30 over cos 30, rounded to single precision)"""
    f32 = lambda v: struct.unpack("f", struct.pack("f", v))[0]   # the mesh stores single-precision vertices, so the table uses values that are exact in single precision
    c, s_ = f32(math.cos(math.radians(30.0))), f32(math.sin(math.radians(30.0)))
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, f32(1.0 + c), s_), (0.0, f32(1.0 + c), s_)], [[0, 1, 2, 3], [3, 2, 4, 5]]

def fanquads():
    """three quads on the one edge 0-1: quad 0 on the +y side, quad 1 on the -y side, quad 2 rising in +z"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, -1.0, 0.0), (0.0, -1.0, 0.0), (1.0, 0.0, 1.0), (0.0, 0.0, 1.0)], \
           [[0, 1, 2, 3], [1, 0, 5, 4], [0, 1, 6, 7]]

def tetra():
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 2, 1], [0, 1, 3], [0, 3, 2], [1, 2, 3]]

def beauty_quads():
    """integer quads in the plane z = 0 picked by a fixed generator so that, for every one, a wrong triangle in the beauty rule changes the outcome
    or the two diagonals give different outcomes: 8 where the beauty rule takes 1-3 and 8 where it takes 0-2"""
    seed = 12345
    def rnd(n):
        nonlocal seed
        seed = (seed * 1103515245 + 12345) % 2147483648
        return (seed >> 8) % n
    taken = {True: [], False: []}
    P, F = [], []
    tries = 0
    while (len(taken[True]) < 8 or len(taken[False]) < 8) and tries < 5000:
        tries += 1
        q = [(float(rnd(9) - 4), float(rnd(9) - 4), 0.0) for _ in range(4)]
        if len(set(q)) < 4:
            continue
        if abs(norm(newell(q, [0, 1, 2, 3]))) < 2.0 or min(norm(cross(sub(q[1], q[0]), sub(q[2], q[0]))), norm(cross(sub(q[2], q[0]), sub(q[3], q[0]))),
                                                          norm(cross(sub(q[1], q[0]), sub(q[3], q[0]))), norm(cross(sub(q[2], q[1]), sub(q[3], q[1])))) < 1.0:
            continue
        m02 = min(tri_angle_min(q[0], q[1], q[2]), tri_angle_min(q[0], q[2], q[3]))
        m13 = min(tri_angle_min(q[0], q[1], q[3]), tri_angle_min(q[1], q[2], q[3]))
        if abs(m13 - m02) < 0.02:
            continue
        v02 = min(tri_angle_min(q[0], q[1], q[3]), tri_angle_min(q[0], q[2], q[3]))   # the second triangle of 0-2 replaced by the first of 1-3 (a wrong term)
        use02 = not (m13 > m02 + 1e-12)
        if (not (m13 > v02 + 1e-12)) == use02:
            continue
        if len(taken[use02]) >= 8:
            continue
        taken[use02].append(q)
    for q in taken[True] + taken[False]:
        F.append(list(range(len(P), len(P) + 4)))
        P.extend(q)
    return P, F

def windmill():
    """three triangles that share only vertex 0"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (-1.0, 0.0, 0.0), (0.0, -1.0, 0.0), (2.0, 2.0, 1.0), (2.0, -2.0, 1.0)], [[0, 1, 2], [0, 3, 4], [0, 5, 6]]

swap04 = [4, 1, 2, 3, 0] + list(range(5, 16))

def sandwich():
    """one triangle with normal (1,1,1) used twice, wound opposite ways: three edges of two faces whose unit normals are exactly opposite"""
    return [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [2, 1, 0]]

def bigfold():
    """a unit quad in the plane z = 0 and a long quad that rises from its edge y = 1 by 1048577 over a run of 1048576 (45 degrees plus 2.7e-5 degrees)"""
    R, H = 1048576.0, 1048577.0
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0 + R, H), (0.0, 1.0 + R, H)], [[0, 1, 2, 3], [3, 2, 4, 5]]

def wheel():
    """five rim vertices on a shallow arc and a hub far below; triangles hub, rim k, rim k + 1 (rim 0 and rim 4 are not joined)"""
    rim = [(-4.0, 0.0, 0.0), (-2.0, 1.0, 0.0), (0.0, 1.5, 0.0), (2.0, 1.0, 0.0), (4.0, 0.0, 0.0)]
    return rim + [(0.0, -9.0, 0.0)], [[5, k, k + 1] for k in range(4)]

def faceset():
    """seventeen faces used by the similarity tests: 0 unit square, 1 rectangle 2 x 1, 2 right triangle with legs 1, 3 right triangle with legs 2 and 1
    (area 1, its last edge the long leg), 4 parallelogram of base 2 and height 0.5 (area 1), 5 unit square tilted 45 degrees about the x axis through the
    origin (area sqrt 2), 6 unit square one unit above face 0, 7 unit square tilted 45 degrees about the y axis through the origin, 8 face 7 moved
    sideways so that its plane is 0.7071 away, 9 triangle with normal (1,1,1), 10 the same triangle wound the other way, 11 face 9 moved so that its plane is
    0.144 away, 12 unit square in the plane x = 0, 13 a quad that is not planar, 14 face 13 moved up by 0.375, 15 and 16 triangles with the normal of face 13 whose planes are 0.2552 below and above the plane through face 13's first corner"""
    P = []
    F = []
    def add(poly):
        F.append(list(range(len(P), len(P) + len(poly))))
        P.extend(poly)
    add([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)])
    add([(3.0, 0.0, 0.0), (5.0, 0.0, 0.0), (5.0, 1.0, 0.0), (3.0, 1.0, 0.0)])
    add([(6.0, 0.0, 0.0), (7.0, 0.0, 0.0), (6.0, 1.0, 0.0)])
    add([(10.0, 0.0, 0.0), (8.0, 1.0, 0.0), (8.0, 0.0, 0.0)])
    add([(0.0, 3.0, 0.0), (2.0, 3.0, 0.0), (2.5, 3.5, 0.0), (0.5, 3.5, 0.0)])
    add([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 1.0), (0.0, 1.0, 1.0)])
    add([(0.0, 8.0, 1.0), (1.0, 8.0, 1.0), (1.0, 9.0, 1.0), (0.0, 9.0, 1.0)])
    add([(0.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 1.0), (1.0, 0.0, 1.0)])
    add([(-0.5, 0.0, 0.5), (-0.5, 1.0, 0.5), (0.5, 1.0, 1.5), (0.5, 0.0, 1.5)])
    add([(1.0, 20.0, 0.0), (0.0, 21.0, 0.0), (0.0, 20.0, 1.0)])
    add([(0.0, 20.0, 1.0), (0.0, 21.0, 0.0), (1.0, 20.0, 0.0)])
    add([(1.5, 19.0, 0.25), (0.5, 20.0, 0.25), (0.5, 19.0, 1.25)])
    add([(0.0, 10.0, 0.0), (0.0, 11.0, 0.0), (0.0, 11.0, 1.0), (0.0, 10.0, 1.0)])
    add([(0.0, 30.0, 0.0), (1.0, 30.0, 0.0), (1.0, 31.0, 1.0), (0.0, 31.0, 0.0)])
    add([(0.0, 30.0, 0.375), (1.0, 30.0, 0.375), (1.0, 31.0, 1.375), (0.0, 31.0, 0.375)])
    add([(0.0, 30.0, -0.3125), (1.0, 30.0, 0.1875), (0.0, 31.0, 0.1875)])
    add([(0.0, 30.0, 0.3125), (1.0, 30.0, 0.8125), (0.0, 31.0, 0.8125)])
    return P, F

def skew_quads():
    """a quad with unequal diagonals and the same quad with its corners labelled one step on, a unit square, a triangle and a kite"""
    P = []
    F = []
    def add(poly):
        F.append(list(range(len(P), len(P) + len(poly))))
        P.extend(poly)
    base = [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (5.0, 2.0, 0.0), (0.0, 1.0, 0.0)]
    add(base)
    add(base[1:] + base[:1])
    add([(10.0, 0.0, 0.0), (11.0, 0.0, 0.0), (11.0, 1.0, 0.0), (10.0, 1.0, 0.0)])
    add([(20.0, 0.0, 0.0), (21.0, 0.0, 0.0), (20.0, 1.0, 0.0)])
    kite = [(30.0, 0.0, 0.0), (31.0, 0.5, 0.0), (36.0, 0.0, 0.0), (31.0, -0.5, 0.0)]
    add(kite)
    add(kite[1:] + kite[:1])
    add([(40.0, 0.0, 0.0), (44.0, 0.0, 0.0), (44.0, 3.0, 2.0), (40.0, 4.0, 0.0)])
    return P, F

# ------------------------------------------------------------------ oracle: graph facts
def edge_faces(F):
    m = {}
    for i, f in enumerate(F):
        for k in range(len(f)):
            m.setdefault(key(f[k], f[(k + 1) % len(f)]), []).append(i)
    return m

def directed_uses(F):
    m = {}
    for f in F:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            m.setdefault(key(a, b), []).append((a, b))
    return m

def step_vertices(P, F, sel, face_step, grow):
    groups = [f for f in F] if face_step else [list(e) for e in edge_faces(F)]
    cur = set(sel)
    out = set(sel)
    for g in groups:
        ins = [v for v in g if v in cur]
        outs = [v for v in g if v not in cur]
        if grow and ins:
            out.update(g)
        if not grow and outs:
            out.difference_update(g)
    return sorted(out)

def components(nv, F):
    comp = list(range(nv))
    def find(x):
        while comp[x] != x:
            comp[x] = comp[comp[x]]
            x = comp[x]
        return x
    for f in F:
        for v in f[1:]:
            comp[find(v)] = find(f[0])
    return [find(v) for v in range(nv)]

def linked_vertices(P, F, seeds):
    c = components(len(P), F)
    roots = {c[s] for s in seeds}
    return [v for v in range(len(P)) if c[v] in roots]

def linked_faces_of(P, F, seeds):
    c = components(len(P), F)
    roots = {c[F[s][0]] for s in seeds}
    return [i for i, f in enumerate(F) if c[f[0]] in roots]

def linked_faces(F, seed):
    ef = edge_faces(F)
    seen = {seed}
    todo = [seed]
    while todo:
        f = todo.pop()
        for k in range(len(F[f])):
            for g in ef[key(F[f][k], F[f][(k + 1) % len(F[f])])]:
                if g not in seen:
                    seen.add(g)
                    todo.append(g)
    return sorted(seen)

def newell(P, poly):
    n = (0.0, 0.0, 0.0)
    for k in range(len(poly)):
        c = cross(P[poly[k]], P[poly[(k + 1) % len(poly)]])
        n = (n[0] + c[0], n[1] + c[1], n[2] + c[2])
    return n

def face_measures(P, F):
    out = []
    for f in F:
        n = newell(P, f)
        area = norm(n) / 2.0
        u = unit(n)
        per = sum(dist(P[f[k]], P[f[(k + 1) % len(f)]]) for k in range(len(f)))
        out.append({"area": area, "per": per, "sides": len(f), "n": u, "off": dot(u, P[f[0]])})
    return out

AREA, SIDES, PERIM, NORMAL, COPLANAR = 0, 1, 2, 3, 4   # kernel enum SimilarFace order: Area, Sides, Perimeter, Normal, Coplanar
EQ, GT, LT = 0, 1, 2                                    # SimilarCompare: Equal, Greater, Less

def similar(P, F, seeds, typ, cmp_, thr):
    m = face_measures(P, F)
    out = []
    for i in range(len(F)):
        hit = False
        for s in seeds:
            a, b = m[i], m[s]
            if typ in (AREA, PERIM):
                x, y = (a["area"], b["area"]) if typ == AREA else (a["per"], b["per"])
                hit = abs(x - y) <= thr if cmp_ == EQ else (x >= y - thr if cmp_ == GT else x <= y + thr)
            elif typ == SIDES:
                hit = a["sides"] == b["sides"] if cmp_ == EQ else (a["sides"] >= b["sides"] if cmp_ == GT else a["sides"] <= b["sides"])
            else:
                ang = math.degrees(math.acos(max(-1.0, min(1.0, dot(a["n"], b["n"])))))
                if typ == NORMAL:
                    hit = ang >= thr - 1e-9 if cmp_ == GT else ang <= thr + 1e-9
                else:
                    hit = ang <= thr + 1e-9 and abs(a["off"] - b["off"]) <= thr + 1e-9
            if hit:
                break
        if hit:
            out.append(i)
    return out

def simple_paths(adj, a, b):
    out = []
    def go(v, path):
        if v == b:
            out.append(list(path))
            return
        for w in sorted(adj[v]):
            if w not in path:
                path.append(w)
                go(w, path)
                path.pop()
    go(a, [a])
    return out

def adjacency(P, F, across):
    adj = {v: set() for v in range(len(P))}
    for f in F:
        if across:
            for u in f:
                for v in f:
                    if u != v:
                        adj[u].add(v)
        else:
            for k in range(len(f)):
                u, v = f[k], f[(k + 1) % len(f)]
                adj[u].add(v)
                adj[v].add(u)
    return adj

def shortest(P, F, a, b, topo, across):
    """brute force over all simple paths; returns (path, unique) where unique means the best beats every other path by 1e-6"""
    adj = adjacency(P, F, across)
    paths = simple_paths(adj, a, b)
    if not paths:
        return [], True
    cost = lambda p: float(len(p) - 1) if topo else sum(dist(P[p[i]], P[p[i + 1]]) for i in range(len(p) - 1))
    paths.sort(key=cost)
    unique = len(paths) == 1 or cost(paths[1]) - cost(paths[0]) > 1e-6
    return paths[0], unique

def next_loop_vertex(F, ef, nb, u, v):
    around = nb[v]
    if len(around) == 4:
        found = [w for w in around if w != u and not (set(ef[key(u, v)]) & set(ef[key(v, w)]))]
        return found[0] if len(found) == 1 else None
    if len(ef[key(u, v)]) == 1:
        found = [w for w in around if w != u and len(ef[key(v, w)]) == 1]
        return found[0] if len(found) == 1 else None
    return None

def edge_loop(P, F, a, b):
    ef = edge_faces(F)
    nb = {}
    for (x, y) in ef:
        nb.setdefault(x, []).append(y)
        nb.setdefault(y, []).append(x)
    seq = [a, b]
    closed = False
    while True:
        w = next_loop_vertex(F, ef, nb, seq[-2], seq[-1])
        if w is None:
            break
        if w == seq[0] and len(seq) >= 3:
            closed = True
            break
        if w in seq:
            break
        seq.append(w)
    if not closed:
        while True:
            w = next_loop_vertex(F, ef, nb, seq[1], seq[0])
            if w is None or w in seq:
                break
            seq.insert(0, w)
    return seq, closed

def edge_ring(P, F, a, b):
    ef = edge_faces(F)
    start = key(a, b)
    seen = {start}
    closed = False
    for first in ef[start]:
        f, e = first, start
        while True:
            r = F[f]
            if len(r) != 4:
                break
            nxt = None
            for k in range(4):
                if key(r[k], r[(k + 1) % 4]) == e:
                    nxt = key(r[(k + 2) % 4], r[(k + 3) % 4])
            if nxt == start:
                closed = True
                break
            if nxt in seen:
                break
            seen.add(nxt)
            fl = ef[nxt]
            if len(fl) != 2:
                break
            f = fl[0] if fl[1] == f else fl[1]
            e = nxt
    flat = []
    for e in sorted(seen):
        flat += [e[0], e[1]]
    return flat, closed

SLACK_DELTAS = (2e-8, 2e-7, 2e-6)

def fold_degrees(m):
    n0, n1 = unit(newell(m[0], m[1][0])), unit(newell(m[0], m[1][1]))
    return math.degrees(math.acos(dot(n0, n1)))

def slack_limit(m, below):
    """the limit angle, `below` degrees under the fold angle of a two-face mesh"""
    return fold_degrees(m) - below

def sharp_edges(P, F, ang):
    ef = edge_faces(F)
    n = [unit(newell(P, f)) for f in F]
    out = []
    for e in sorted(ef):
        if len(ef[e]) != 2:
            continue
        c = max(-1.0, min(1.0, dot(n[ef[e][0]], n[ef[e][1]])))
        if math.acos(c) > math.radians(ang) + 1e-9:
            out.append(e)
    return out

def flat_pairs(es):
    out = []
    for e in es:
        out += [e[0], e[1]]
    return out

def nonmanifold_edges(F, boundary, multi, noncontig):
    out = []
    for e, u in sorted(directed_uses(F).items()):
        if len(u) == 1 and boundary:
            out.append(e)
        elif len(u) >= 3 and multi:
            out.append(e)
        elif len(u) == 2 and noncontig and u[0] == u[1]:
            out.append(e)
    return out

def interior_faces(F):
    ef = edge_faces(F)
    return [i for i, f in enumerate(F) if all(len(ef[key(f[k], f[(k + 1) % len(f)])]) >= 3 for k in range(len(f)))]

def poly_pts(P, f): return [P[v] for v in f]

def tri_angle_min(a, b, c):
    def ang(p, q, r):
        u, w = sub(q, p), sub(r, p)
        return math.acos(max(-1.0, min(1.0, dot(u, w) / (norm(u) * norm(w)))))
    return min(ang(a, b, c), ang(b, c, a), ang(c, a, b))

FIXED, FIXEDALT, SHORTEST, LONGEST, BEAUTY = 1, 2, 3, 4, 0   # QuadTriangulation order: Beauty, Fixed, FixedAlternate, ShortestDiagonal, LongestDiagonal

def triangulate(P, F, method, minv):
    out = []
    for f in F:
        if len(f) == 3 or minv > 4:
            out.append(poly_pts(P, f))
            continue
        p = poly_pts(P, f)
        d02, d13 = dist(p[0], p[2]), dist(p[1], p[3])
        if method == FIXED:
            use02 = True
        elif method == FIXEDALT:
            use02 = False
        elif method == SHORTEST:
            use02 = not (d13 < d02 - 1e-12 * d02)
        elif method == LONGEST:
            use02 = not (d13 > d02 + 1e-12 * d02)
        else:
            m02 = min(tri_angle_min(p[0], p[1], p[2]), tri_angle_min(p[0], p[2], p[3]))
            m13 = min(tri_angle_min(p[0], p[1], p[3]), tri_angle_min(p[1], p[2], p[3]))
            use02 = not (m13 > m02 + 1e-12)
        if use02:
            out += [[p[0], p[1], p[2]], [p[0], p[2], p[3]]]
        else:
            out += [[p[0], p[1], p[3]], [p[1], p[2], p[3]]]
    return out

def unweld_groups(P, F, split):
    return [(P[v], g) for (v, g) in unweld_detail(P, F, split)]

def unweld_detail(P, F, split):
    """for every vertex, the faces around it split into the groups that stay joined across the edges at that vertex that are not listed"""
    ef = edge_faces(F)
    sk = {key(a, b) for a, b in split}
    groups = []
    for v in range(len(P)):
        around = [i for i, f in enumerate(F) if v in f]
        if not around:
            continue
        link = {i: {i} for i in around}
        for e, fl in ef.items():
            if v in e and e not in sk:
                merged = set()
                for i in fl:
                    merged |= link[i]
                for i in merged:
                    link[i] = merged
        seen = []
        for i in around:
            g = sorted(link[i])
            if g not in seen:
                seen.append(g)
        for g in seen:
            groups.append((v, g))
    return groups

def dissolve(P, F, groups_faces):
    """the faces of the groups are replaced by their outline (directed edges whose reverse is not used by the group)"""
    gone = set()
    added = []
    for grp in groups_faces:
        gone.update(grp)
        d = set()
        for i in grp:
            f = F[i]
            for k in range(len(f)):
                d.add((f[k], f[(k + 1) % len(f)]))
        nxt = {a: b for (a, b) in d if (b, a) not in d}
        start = min(nxt)
        loop = [start]
        cur = nxt[start]
        while cur != start:
            loop.append(cur)
            cur = nxt[cur]
        assert len(loop) in (3, 4), loop
        added.append(loop)
    kept = [f for i, f in enumerate(F) if i not in gone]
    used = sorted({v for f in kept + added for v in f})
    return [poly_pts(P, f) for f in kept] + [[P[v] for v in f] for f in added], [P[v] for v in used]

def groups_by_edges(F, edges):
    ef = edge_faces(F)
    parent = {}
    def find(x):
        while parent.setdefault(x, x) != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    sel = set()
    for a, b in edges:
        fl = ef.get(key(a, b))
        if fl is None or len(fl) != 2:
            continue
        parent[find(fl[0])] = find(fl[1])
        sel.update(fl)
    comps = {}
    for i in sorted(sel):
        comps.setdefault(find(i), []).append(i)
    return [comps[r] for r in sorted(comps, key=lambda r: min(comps[r]))]

def relabel(m, perm):
    """the same mesh with vertex v renamed perm[v]"""
    P = [None] * len(m[0])
    for v, q in enumerate(m[0]):
        P[perm[v]] = q
    return P, [[perm[v] for v in f] for f in m[1]]

def with_loose(m, at):
    """a vertex that no face uses inserted at index `at`"""
    P = list(m[0])
    P.insert(at, (9.0, 9.0, 0.0))
    return P, [[v + 1 if v >= at else v for v in f] for f in m[1]]

def vlist_used(P, F):
    used = sorted({v for f in F for v in f})
    return [P[v] for v in used]

def unweld_vlist(P, F, split):
    """the used vertices in index order, then one extra vertex per further group of a vertex, vertices in index order"""
    gs = unweld_detail(P, F, split)
    extra = []
    for v in range(len(P)):
        mine = [g for (u, g) in gs if u == v]
        extra += [P[v]] * max(0, len(mine) - 1)
    return vlist_used(P, F) + extra

def tri_interior_cases():
    return []

# ------------------------------------------------------------------ literal emitters
def fl(x):
    if math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    if math.isinf(x):
        return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    return "0.0" if r == "-0.0" else r

def pt(p): return "{%s, %s, %s}" % (fl(p[0]), fl(p[1]), fl(p[2]))
def ints(v): return "{" + ", ".join(str(int(i)) for i in v) + "}"
def mesh_lit(m): return "{{" + ", ".join(pt(p) for p in m[0]) + "}, {" + ", ".join(ints(f) for f in m[1]) + "}}"
def faces_lit(fs): return "{" + ", ".join("{" + ", ".join(pt(p) for p in f) + "}" for f in fs) + "}"
def lists_lit(ls): return "{" + ", ".join(ints(l) for l in ls) + "}"
def pairs_lit(es): return "{" + ", ".join("{%d, %d}" % (a, b) for a, b in es) + "}"
def groups_lit(gs): return "{" + ", ".join("{%s, %s}" % (pt(p), ints(f)) for p, f in gs) + "}"

def case(label, op, mesh, a=(), edges=(), p=0, q=0, r=0, d=0.0, vec=(0.0, 0.0, 0.0), exp=(), expf=(), ordered=0, expg=(), expv=()):
    return {"label": label, "op": op, "mesh": mesh, "a": list(a), "edges": list(edges), "p": p, "q": q, "r": r, "d": d, "vec": vec,
            "exp": [list(e) for e in exp], "expf": [list(f) for f in expf], "ordered": ordered, "expg": list(expg), "expv": list(expv)}

def case_lit(c):
    return "{%s, %d, %s, %s, %s, %d, %d, %d, %s, %s, %s, %s, %d, %s, {%s}}" % (
        json.dumps(c["label"]), c["op"], mesh_lit(c["mesh"]), ints(c["a"]), pairs_lit(c["edges"]), c["p"], c["q"], c["r"], fl(c["d"]), pt(c["vec"]),
        lists_lit(c["exp"]), faces_lit(c["expf"]), c["ordered"], groups_lit(c["expg"]), ", ".join(pt(p) for p in c["expv"]))

# ------------------------------------------------------------------ the rows
ROWS = []

def row(id_, test, op, statement, rest, clauses, corpus, tol, code):
    """clauses: list of (clause id, text, check function name, [cases])"""
    ROWS.append({"id": id_, "test": test, "op": op, "statement": statement, "rest": rest, "clauses": clauses, "corpus": corpus, "tol": tol, "code": code})

EXACT = {"class": "EXACT", "threshold": "integer lists and vertex or face ids compare exactly; corner positions within 1e-9 (a 0.1 percent error in a coordinate is caught)"}
REFUSE_VERTEX = ("c3", "a vertex id that is negative or not in the mesh is refused with an invalid-argument error", "CheckRefused")
BAD_V = lambda m, op, **kw: [case("vertex id past the end", op, m, a=[len(m[0])], **kw), case("negative vertex id", op, m, a=[-1], **kw)]

def sel_cases(op, exp_fn):
    out = []
    meshes = [("grid 3x3", grid(3, 3)), ("triangle grid 2x2", tri_grid(2, 2)), ("bowtie", bowtie()), ("islands", islands())]
    sels = {"grid 3x3": [[5], [0], [5, 6], [], [3, 12], [5, 6, 9, 10], [0, 1, 2, 3, 4, 5, 6, 7], list(range(16))],
            "triangle grid 2x2": [[4], [0], [1, 4], [3, 4, 5], list(range(9))],
            "bowtie": [[0], [2], [0, 1, 2, 3]],
            "islands": [[0], [11], [0, 1, 2, 3], [8, 9, 10]]}
    for name, m in meshes:
        for s in sels[name]:
            for fs in (1, 0):
                out.append(case("%s, select %s, %s" % (name, s, "face step" if fs else "edge step"), op, m, a=s, p=fs, exp=[exp_fn(m[0], m[1], s, fs)]))
    return out

def build_rows():
    # ---- UV select more / less
    cases = sel_cases(0, lambda P, F, s, fs: step_vertices(P, F, s, fs, True))
    row("D8-BLENDER-UV-0041", "FamMeshSubTwoSelectMoreUv", "GrowVertexSelection",
        "Select More on a vertex selection of a UV layout held as a mesh (kernel GrowVertexSelection): with face stepping every vertex of every face that has a selected vertex "
        "becomes selected, without it every vertex joined by an edge to a selected vertex does; selected vertices stay selected, the result is the sorted vertex list, an empty "
        "selection stays empty, and a vertex id that is negative or past the end is refused with an invalid-argument error.",
        "the reference application's own definition of the operator on UV islands (seams, pinned and hidden UVs, sync selection), its element-mode handling and equality with its output",
        [("c1", "the grown selection equals the independently computed vertex list for every case of the table, in both stepping modes", "CheckInts", cases),
         REFUSE_VERTEX + (BAD_V(grid(1, 1), 0, p=1) + BAD_V(grid(1, 1), 0, p=0),)],
        "%d table cases on a 3x3 quad grid, a 2x2 triangle grid with diagonals, two quads that meet at one vertex and a mesh of separate islands with a loose vertex" % len(cases), EXACT,
        "mesh_edit.cpp")
    cases = sel_cases(1, lambda P, F, s, fs: step_vertices(P, F, s, fs, False))
    row("D8-BLENDER-UV-0036", "FamMeshSubTwoSelectLessUv", "ShrinkVertexSelection",
        "Select Less on a vertex selection of a UV layout held as a mesh (kernel ShrinkVertexSelection): with face stepping every selected vertex that shares a face with an "
        "unselected vertex is dropped, without it every selected vertex that shares an edge with an unselected vertex is; other vertices stay, the result is the sorted vertex "
        "list, and a vertex id that is negative or past the end is refused with an invalid-argument error.",
        "the reference application's own definition of the operator on UV islands (seams, pinned and hidden UVs, sync selection), its treatment of the island border, and equality with its output",
        [("c1", "the shrunk selection equals the independently computed vertex list for every case of the table, in both stepping modes", "CheckInts", cases),
         REFUSE_VERTEX + (BAD_V(grid(1, 1), 1, p=1) + BAD_V(grid(1, 1), 1, p=0),)],
        "%d table cases on a 3x3 quad grid, a 2x2 triangle grid with diagonals, two quads that meet at one vertex and a mesh of separate islands with a loose vertex" % len(cases), EXACT,
        "mesh_edit.cpp")

    # ---- linked
    isl = islands()
    bow = bowtie()
    g33 = grid(3, 3)
    c1 = []
    for name, m, seeds in [("islands", isl, [[0], [4], [8], [11], [0, 4], [1, 9], []]), ("bowtie", bow, [[2], [5]]), ("grid 3x3", g33, [[7]])]:
        for s in seeds:
            c1.append(case("linked vertices of %s from %s" % (name, s), 2, m, a=s, exp=[linked_vertices(m[0], m[1], s)]))
    c2 = []
    for name, m, seeds in [("islands", isl, [[0], [1], [2], [0, 2], []]), ("bowtie", bow, [[0], [1]]), ("grid 3x3", g33, [[4]])]:
        for s in seeds:
            c2.append(case("linked faces of %s from faces %s" % (name, s), 3, m, a=s, exp=[linked_faces_of(m[0], m[1], s)]))
    r3 = [case("vertex id past the end", 2, isl, a=[12]), case("negative vertex id", 2, isl, a=[-1]), case("face id past the end", 3, isl, a=[3]),
          case("negative face id", 3, isl, a=[-1])]
    row("D8-BLENDER-UV-0037", "FamMeshSubTwoSelectLinkedUv", "LinkedVerticesOf",
        "Select Linked on a UV layout held as a mesh (kernels LinkedVerticesOf and LinkedFacesOf): from a set of vertices, or of faces, the selection grows to every vertex, or "
        "face, that is joined to it through a chain of shared vertices (two faces that meet at one corner are joined, a vertex that no face uses is joined to nothing); an empty "
        "seed gives an empty result, results are sorted, and an id that is negative or not in the mesh is refused with an invalid-argument error.",
        "the reference application's own definition of linked selection on UV islands (seams, stitching, sync selection), its delimit options and equality with its output",
        [("c1", "the linked vertex list equals the independently computed connected components of the seed vertices", "CheckInts", c1),
         ("c2", "the linked face list equals the faces of the components of the seed faces", "CheckInts", c2),
         ("c3", "a vertex or face id that is negative or not in the mesh is refused with an invalid-argument error", "CheckRefused", r3)],
        "%d table cases on a mesh of separate islands with a loose vertex, two quads that meet at one vertex and a 3x3 quad grid" % (len(c1) + len(c2)), EXACT, "mesh_edit_sq13.cpp")

    def linked_cases(meshes):
        out = []
        for name, m, seeds in meshes:
            for s in seeds:
                out.append(case("linked faces of %s from face %d" % (name, s), 4, m, p=s, exp=[linked_faces(m[1], s)]))
        return out
    fn = fin()
    cb = cube()
    c1 = linked_cases([("islands", isl, [0, 1, 2]), ("bowtie", bow, [0, 1]), ("grid 3x3", g33, [4, 0]), ("three triangles on one edge", fn, [0, 2]), ("cube", cb, [3])])
    r2 = [case("face id past the end", 4, isl, p=3), case("negative face id", 4, isl, p=-1)]
    row("D8-BLENDER-UV-0038", "FamMeshSubTwoSelectLinkedPickUv", "LinkedFaces",
        "Select Linked Pick on a UV layout held as a mesh (kernel LinkedFaces): the face under the pick grows to every face that can be reached from it across shared edges "
        "(faces that meet only at a corner are not reached, an edge used by three faces joins all three), returned sorted; a face id that is negative or past the end is refused "
        "with an invalid-argument error.",
        "the reference application's own definition of the pick (nearest UV element, sync selection, seams and delimit options) and equality with its output",
        [("c1", "the reached face list equals the independently computed edge-connected component of the picked face", "CheckInts", c1),
         ("c2", "a face id that is negative or past the end is refused with an invalid-argument error", "CheckRefused", r2)],
        "%d table cases on separate islands, a bowtie, a 3x3 grid, three triangles on one edge and a cube" % len(c1), EXACT, "mesh_edit.cpp")

    fan = ([(0.0, 0.0, 0.0)] + [(math.cos(k * math.pi / 3), math.sin(k * math.pi / 3), 0.0) for k in range(6)] + [(5.0, 5.0, 0.0), (6.0, 5.0, 0.0), (5.0, 6.0, 0.0)],
           [[0, k + 1, (k + 1) % 6 + 1] for k in range(6)] + [[7, 8, 9]])
    tg = tri_grid(3, 1)
    P2, F2 = grid(1, 1)
    lq = (tg[0] + [(x + 10.0, y, z) for (x, y, z) in P2], tg[1] + [[a + len(tg[0]) for a in F2[0]]])
    c1 = linked_cases([("triangle strip and a separate quad", lq, [0, 5, 6]), ("hexagon fan and a separate triangle", fan, [0, 3, 6]),
                       ("three triangles on one edge", fn, [1]), ("two quads that meet at a corner", bow, [1])])
    row("D8-RHINO-MESH-0017", "FamMeshSubTwoSeparateConnectedFaces", "LinkedFaces",
        "The set of faces that Separate Connected Faces would take with a picked face (kernel LinkedFaces): every face reachable from the picked face across shared edges, as "
        "a sorted face list (faces that touch only at a corner are not in it, an edge used by three faces joins all three); a face id that is negative or past the end is refused "
        "with an invalid-argument error.",
        "building the new mesh object from the picked faces, removing them from the source, the welded or unwelded edge rule of the command and equality with the reference application's result",
        [("c1", "the face list equals the independently computed edge-connected component of the picked face", "CheckInts", c1),
         ("c2", "a face id that is negative or past the end is refused with an invalid-argument error", "CheckRefused", [case("face id past the end", 4, lq, p=7), case("negative face id", 4, lq, p=-1)])],
        "%d table cases on a triangle strip with a separate quad, a hexagon fan with a separate triangle, three triangles on one edge and two quads that meet at a corner" % len(c1), EXACT,
        "mesh_edit.cpp")

    # ---- similar
    fs_P, fs_F = faceset()
    fsm = (fs_P, fs_F)
    ang_a, _ = None, None
    spec = [("area equal, threshold 0, seed 0", [0], AREA, EQ, 0.0), ("area equal, threshold 0.5 (a difference of exactly 0.5 counts), seed 0", [0], AREA, EQ, 0.5),
            ("area equal, threshold 0.499 (a difference of 0.5 does not count), seed 0", [0], AREA, EQ, 0.499), ("area greater, threshold 0, seed 0", [0], AREA, GT, 0.0),
            ("area greater, threshold 0.5, seed 0", [0], AREA, GT, 0.5), ("area less, threshold 0, seed 0", [0], AREA, LT, 0.0), ("area less, threshold 1, seed 0", [0], AREA, LT, 1.0),
            ("area equal, threshold 0, seed 1", [1], AREA, EQ, 0.0), ("area equal, threshold 0, seeds 1 and 2", [1, 2], AREA, EQ, 0.0), ("area equal, threshold 0, seeds 2 and 1", [2, 1], AREA, EQ, 0.0),
            ("area equal, no seed", [], AREA, EQ, 0.0),
            ("perimeter equal, threshold 0, seed 0", [0], PERIM, EQ, 0.0), ("perimeter equal, threshold 2, seed 0", [0], PERIM, EQ, 2.0), ("perimeter equal, threshold 1.999, seed 0", [0], PERIM, EQ, 1.999),
            ("perimeter greater, threshold 0, seed 0", [0], PERIM, GT, 0.0), ("perimeter less, threshold 0, seed 1", [1], PERIM, LT, 0.0), ("perimeter greater, threshold 1, seed 1", [1], PERIM, GT, 1.0),
            ("perimeter equal, threshold 0, seed 3 (long last edge)", [3], PERIM, EQ, 0.0), ("perimeter equal, threshold 0.5, seed 3", [3], PERIM, EQ, 0.5),
            ("perimeter equal, threshold 0.001, seeds 0 and 3", [0, 3], PERIM, EQ, 0.001), ("perimeter equal, threshold 0.001, seeds 3 and 0", [3, 0], PERIM, EQ, 0.001),
            ("sides equal, seed 0", [0], SIDES, EQ, 0.0), ("sides equal, seed 2", [2], SIDES, EQ, 0.0), ("sides greater, seed 0, threshold 0", [0], SIDES, GT, 0.0),
            ("sides greater, seed 0, threshold 1 (the threshold plays no part)", [0], SIDES, GT, 1.0), ("sides less, seed 2, threshold 1 (the threshold plays no part)", [2], SIDES, LT, 1.0),
            ("sides greater, seed 2", [2], SIDES, GT, 0.0), ("sides less, seed 0", [0], SIDES, LT, 0.0), ("sides equal, seeds 0 and 2", [0, 2], SIDES, EQ, 0.0),
            ("sides equal, seeds 2 and 0", [2, 0], SIDES, EQ, 0.0), ("sides greater, seeds 0 and 2", [0, 2], SIDES, GT, 0.0), ("sides less, seeds 2 and 0", [2, 0], SIDES, LT, 0.0),
            ("normal equal, threshold 0, seed 0", [0], NORMAL, EQ, 0.0), ("normal equal, threshold 45 (an angle of exactly 45 degrees counts), seed 0", [0], NORMAL, EQ, 45.0),
            ("normal equal, threshold 44.9, seed 0", [0], NORMAL, EQ, 44.9), ("normal equal, threshold 44.9999999995 (5e-10 degrees under the angle, inside the slack), seed 0", [0], NORMAL, EQ, 44.9999999995),
            ("normal equal, threshold 44.9999995 (5e-7 degrees under the angle, outside the slack), seed 0", [0], NORMAL, EQ, 44.9999995),
            ("normal greater, threshold 30, seed 0", [0], NORMAL, GT, 30.0), ("normal greater, threshold 46, seed 0", [0], NORMAL, GT, 46.0),
            ("normal greater, threshold 45.0000000005 (inside the slack), seed 0", [0], NORMAL, GT, 45.0000000005), ("normal greater, threshold 45.0000005 (outside the slack), seed 0", [0], NORMAL, GT, 45.0000005),
            ("normal less, threshold 30, seed 5", [5], NORMAL, LT, 30.0), ("normal less, threshold 50, seed 5", [5], NORMAL, LT, 50.0),
            ("normal less, threshold 44.9999999995, seed 0", [0], NORMAL, LT, 44.9999999995), ("normal less, threshold 44.9999995, seed 0", [0], NORMAL, LT, 44.9999995),
            ("normal equal, threshold 0, seed 9 (unit normal whose self dot product rounds above 1)", [9], NORMAL, EQ, 0.0), ("normal greater, threshold 179, seed 9 (opposite face)", [9], NORMAL, GT, 179.0),
            ("normal greater, threshold 100, seed 0", [0], NORMAL, GT, 100.0), ("normal equal, threshold 90, seed 0", [0], NORMAL, EQ, 90.0),
            ("normal equal, threshold 0, seeds 0 and 9", [0, 9], NORMAL, EQ, 0.0), ("normal equal, threshold 0, seeds 9 and 0", [9, 0], NORMAL, EQ, 0.0),
            ("normal equal, threshold 60, seeds 0 and 12", [0, 12], NORMAL, EQ, 60.0), ("normal equal, threshold 60, seeds 12 and 0", [12, 0], NORMAL, EQ, 60.0),
            ("coplanar, threshold 0, seed 0", [0], COPLANAR, EQ, 0.0), ("coplanar, threshold 1 (planes one apart count), seed 0", [0], COPLANAR, EQ, 1.0),
            ("coplanar, threshold 0.9, seed 0", [0], COPLANAR, EQ, 0.9), ("coplanar, threshold 0.9999999995 (inside the slack), seed 0", [0], COPLANAR, EQ, 0.9999999995),
            ("coplanar, threshold 0.9999995 (outside the slack), seed 0", [0], COPLANAR, EQ, 0.9999995),
            ("coplanar, threshold 45, seed 0 (a plane through the origin at 45 degrees)", [0], COPLANAR, EQ, 45.0), ("coplanar, threshold 44.9999999995, seed 0", [0], COPLANAR, EQ, 44.9999999995),
            ("coplanar, threshold 44.9999995, seed 0", [0], COPLANAR, EQ, 44.9999995), ("coplanar, threshold 100, seed 0 (the vertical square through the origin)", [0], COPLANAR, EQ, 100.0),
            ("coplanar, threshold 0, seed 10 (opposite triangle)", [10], COPLANAR, EQ, 0.0), ("coplanar, threshold 179, seed 9", [9], COPLANAR, EQ, 179.0),
            ("coplanar, threshold 180 (the opposite triangle, 24 apart, now counts), seed 9", [9], COPLANAR, EQ, 180.0), ("coplanar, threshold 180, seed 10", [10], COPLANAR, EQ, 180.0),
            ("coplanar, threshold 0.143 (the moved triangle is 0.144 away), seed 9", [9], COPLANAR, EQ, 0.143), ("coplanar, threshold 0.145, seed 9", [9], COPLANAR, EQ, 0.145),
            ("coplanar, threshold 0.7, seed 7 (parallel square 0.7071 away)", [7], COPLANAR, EQ, 0.7), ("coplanar, threshold 0.72, seed 7", [7], COPLANAR, EQ, 0.72),
            ("coplanar, threshold 0.2, seed 13 (non planar quad, plane through its first corner)", [13], COPLANAR, EQ, 0.2), ("coplanar, threshold 0.3, seed 13", [13], COPLANAR, EQ, 0.3),
            ("coplanar, threshold 0.4, seed 13", [13], COPLANAR, EQ, 0.4), ("coplanar, threshold 0.1, seed 13", [13], COPLANAR, EQ, 0.1),
            ("coplanar, threshold 0.2, seed 15", [15], COPLANAR, EQ, 0.2), ("coplanar, threshold 0.4, seed 16", [16], COPLANAR, EQ, 0.4),
            ("coplanar, threshold 0, seeds 0 and 12", [0, 12], COPLANAR, EQ, 0.0), ("coplanar, threshold 0, seeds 12 and 0", [12, 0], COPLANAR, EQ, 0.0)]
    c1 = [case(l, 5, fsm, a=s, p=t, q=c, d=th, exp=[similar(fs_P, fs_F, s, t, c, th)]) for (l, s, t, c, th) in spec]
    c2 = [case("seed face past the end", 5, fsm, a=[len(fs_F)], p=AREA, q=EQ, d=0.0), case("negative seed face", 5, fsm, a=[-1], p=AREA, q=EQ, d=0.0),
          case("negative threshold", 5, fsm, a=[0], p=AREA, q=EQ, d=-0.1), case("threshold not a number", 5, fsm, a=[0], p=AREA, q=EQ, d=float("nan"))]
    row("D8-BLENDER-UV-0044", "FamMeshSubTwoSelectSimilarUv", "SimilarFaces",
        "Select Similar on the faces of a UV layout held as a mesh (kernel SimilarFaces): the faces whose area, perimeter, corner count, normal direction or plane compare with that "
        "of any seed face; area and perimeter take a numeric slack (equal within it, greater or less with it), the corner count is compared exactly whatever the threshold, a normal "
        "compares by the angle in degrees, and coplanar needs both the angle and the plane distance within the threshold; the result is a sorted face list, and a seed id out of range, "
        "a negative threshold or a threshold that is not a number is refused with an invalid-argument error.",
        "the reference application's own list of similarity types, its UV-specific measures (UV area, UV edge length, island), its threshold semantics and equality with its output",
        [("c1", "the face list equals the independently computed comparison for each type, comparison and threshold of the table, including a difference exactly at the threshold and just beyond it", "CheckInts", c1),
         ("c2", "a seed id out of range, a negative threshold or a threshold that is not a number is refused with an invalid-argument error", "CheckRefused", c2)],
        "%d table cases on seven faces: two squares, a rectangle, two triangles, a parallelogram, a tilted square and a square one unit up" % len(c1), EXACT, "mesh_edit.cpp")

    # ---- shortest paths
    def path_cases(meshes, op, across):
        out = []
        for name, m, topos in meshes:
            n = len(m[0])
            for topo in topos:
                picked = 0
                for a in range(n):
                    for b in range(n):
                        if a == b:
                            continue
                        path, uniq = shortest(m[0], m[1], a, b, topo, across)
                        if not uniq or (not path and name != "islands") or picked >= 6:
                            continue
                        if name == "wheel" and (a, b) not in ((0, 4), (1, 3), (2, 5), (4, 1)):
                            continue
                        if name == "ladder" and (a, b) not in ((0, 5), (3, 2), (4, 0), (1, 5)):
                            continue
                        if name == "islands" and (a, b) not in ((0, 2), (0, 4), (0, 11), (8, 10)):
                            continue
                        picked += 1
                        out.append(case("%s, %d to %d, %s" % (name, a, b, "fewest edges" if topo else "shortest length"), op, m, p=a, q=b, r=int(topo), exp=[path]))
                out.append(case("%s, %d to itself, %s" % (name, 0, "fewest edges" if topo else "shortest length"), op, m, p=0, q=0, r=int(topo), exp=[[0]]))
        return out
    wh = wheel()
    ladder = grid(2, 1, xs=[0.0, 1.0, 3.0], ys=[0.0, 2.0])
    c1 = path_cases([("wheel", wh, [False, True]), ("ladder", ladder, [False]), ("islands", isl, [False])], 6, False)
    # the length metric and the topology metric disagree on the wheel: pin that
    assert shortest(wh[0], wh[1], 0, 4, False, False)[0] == [0, 1, 2, 3, 4] and shortest(wh[0], wh[1], 0, 4, True, False)[0] == [0, 5, 4]
    r2 = [case("from vertex past the end", 6, wh, p=6, q=0), case("to vertex past the end", 6, wh, p=0, q=6), case("negative vertex", 6, wh, p=-1, q=0)]
    row("D8-BLENDER-UV-0047", "FamMeshSubTwoPickShortestPathUv", "ShortestEdgePath",
        "Pick Shortest Path on a UV layout held as a mesh (kernel ShortestEdgePath): the vertex path from one vertex to another along mesh edges with the smallest total edge "
        "length, or with the fewest edges when topology distance is asked for; a vertex to itself gives the one-vertex path, vertices in different pieces give an empty path, and a "
        "vertex id that is negative or past the end is refused with an invalid-argument error. Only cases whose best path is unique are pinned.",
        "which of several equally short paths the reference application picks, its UV-space weighting, seams, island and sync options, and equality with its output",
        [("c1", "the path equals the independently found best path over all simple paths for the length metric and the edge-count metric", "CheckInts", c1),
         ("c2", "a vertex id that is negative or past the end is refused with an invalid-argument error", "CheckRefused", r2)],
        "%d table cases on a fan of triangles whose length-shortest and edge-shortest paths differ, a two-quad ladder with unequal spacing and a mesh of islands" % len(c1), EXACT, "mesh_edit.cpp")
    c1 = path_cases([("ladder", ladder, [False]), ("wheel", wh, [False, True]), ("two quads in a row", grid(2, 1, xs=[0.0, 1.0, 5.0], ys=[0.0, 3.0]), [False])], 7, True)
    r2 = [case("from vertex past the end", 7, wh, p=6, q=0), case("to vertex past the end", 7, wh, p=0, q=6), case("negative vertex", 7, wh, p=-1, q=0)]
    row("D8-BLENDER-UV-0048", "FamMeshSubTwoSelectShortestPathUv", "ShortestVertexPathAcrossFaces",
        "Select Shortest Path with face stepping on a UV layout held as a mesh (kernel ShortestVertexPathAcrossFaces): a step may go from a vertex to any other vertex of a face "
        "it belongs to, costing their distance (or 1 with topology distance); the best path is returned from the first vertex to the last, a vertex to itself gives the one-vertex "
        "path, and a vertex id that is negative or past the end is refused with an invalid-argument error. Only cases whose best path is unique are pinned.",
        "which of several equally short paths the reference application picks, its UV-space weighting and options, the selection it leaves behind and equality with its output",
        [("c1", "the path equals the independently found best path over all simple paths when a step may cross a face", "CheckInts", c1),
         ("c2", "a vertex id that is negative or past the end is refused with an invalid-argument error", "CheckRefused", r2)],
        "%d table cases on a two-quad ladder, a fan of triangles and a second two-quad strip" % len(c1), EXACT, "mesh_edit.cpp")

    # ---- loops and rings
    tor = torus()
    cyl = cylinder(2)
    tg22 = tri_grid(2, 2)
    mixed = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0), (2.0, 1.0, 0.0), (3.0, 1.0, 0.0), (1.5, 2.0, 0.0)],
             [[0, 1, 4, 3], [1, 2, 5, 4], [2, 6, 5], [3, 4, 5, 7]])
    def ring_cases(meshes):
        out = []
        for name, m, edges in meshes:
            for a, b in edges:
                flat, closed = edge_ring(m[0], m[1], a, b)
                out.append(case("%s, ring through edge %d-%d" % (name, a, b), 9, m, p=a, q=b, exp=[flat, [int(closed)]]))
        return out
    c1 = ring_cases([("grid 3x2", grid(3, 2), [(0, 1), (5, 6), (1, 5), (4, 8), (9, 10)]), ("cylinder", cyl, [(0, 1), (0, 4), (5, 9), (8, 9)]), ("torus", tor, [(0, 1), (0, 4), (5, 6)]),
                     ("cube", cube(), [(0, 1), (4, 7)]), ("triangle grid", tg22, [(0, 1), (1, 4)]), ("quads and triangles", mixed, [(0, 1), (3, 4), (1, 4), (2, 5)]),
                     ("three triangles on one edge", fin(), [(0, 1)]), ("two quads at a corner", bow, [(0, 1), (0, 3)]),
                     ("three quads on one edge", fanquads(), [(2, 3), (4, 5), (6, 7), (0, 1), (1, 2)]),
                     ("one triangle", ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]]), [(0, 1), (2, 0), (1, 2)]), ("grid 3x2 with the labels 0 and 4 exchanged", relabel(grid(3, 2), [4, 1, 2, 3, 0] + list(range(5, 12))), [(5, 6), (1, 5)])])
    r2 = [case("edge that is not in the mesh", 9, grid(2, 2), p=0, q=8), case("vertex past the end", 9, grid(2, 2), p=0, q=99)]
    for rid, test, text, nm in [("D8-BLENDER-UV-0034", "FamMeshSubTwoEdgeRingSelectUv", "Edge Ring Select on a UV layout held as a mesh", "UV"),
                                ("D8-BLENDER-MESH-0124", "FamMeshSubTwoMultiSelectEdgeRings", "Multi Select Edge Rings on a mesh", "mesh")]:
        code = "mesh_edit_sq13b.cpp"
        sub_c1 = c1 if nm == "UV" else list(reversed(c1))
        row(rid, test, "EdgeRingThrough",
            text + " (kernel EdgeRingThrough): from an edge the selection steps across each quad that uses it to the opposite edge, in both directions, until it reaches a boundary "
            "edge, an edge of other than two faces, a triangle, or the start edge again; the result is the sorted list of edges (start edge included) with a flag that is true "
            "when the walk closed on the start edge, and an edge that is not in the mesh is refused with an invalid-argument error.",
            "the reference application's own definition of ring selection (pole and non-quad handling, multiple selected edges, hidden elements, selection mode) and equality with its output",
            [("c1", "the ring edge list and the closed flag equal the independently computed ring for every case of the table", "CheckInts", sub_c1),
             ("c2", "an edge that is not in the mesh is refused with an invalid-argument error", "CheckRefused", r2)],
            "%d table cases on a quad grid, a square tube, a wrapped torus, a cube, a triangle grid, a mix of quads and triangles, three triangles on one edge, three quads on one edge (the ring stops at that edge with it included) and two quads at a corner" % len(c1),
            EXACT, code)

    def loop_cases(meshes):
        out = []
        for name, m, edges in meshes:
            for a, b in edges:
                seq, closed = edge_loop(m[0], m[1], a, b)
                out.append(case("%s, loop through edge %d-%d" % (name, a, b), 8, m, p=a, q=b, exp=[seq, [int(closed)]]))
        return out
    c1 = loop_cases([("grid 3x3", grid(3, 3), [(5, 6), (6, 5), (5, 9), (0, 1), (1, 2), (0, 4), (12, 13)]), ("cylinder", cyl, [(4, 5), (5, 4), (4, 0), (0, 1), (8, 9)]),
                     ("torus", tor, [(0, 1), (1, 0), (0, 4), (5, 9)]), ("cube", cube(), [(0, 1), (4, 5)]), ("triangle grid", tg22, [(3, 4), (1, 4)]),
                     ("three triangles on one edge", fin(), [(0, 1), (0, 2)]), ("grid 2x1", grid(2, 1), [(1, 4), (0, 1)]),
                     ("triangle grid 2x2 (boundary vertices with four edges)", tg22, [(0, 1), (1, 0), (1, 2)]), ("one triangle", ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]]), [(0, 1), (2, 0)]),
                     ("one quad", grid(1, 1), [(0, 1), (2, 0)]), ("three triangles at one corner", windmill(), [(2, 0), (0, 2), (1, 0), (4, 0)]),
                     ("grid 3x3 with the labels 0 and 4 exchanged", relabel(grid(3, 3), swap04), [(5, 6), (6, 5), (0, 5)])])
    r2 = [case("edge that is not in the mesh", 8, grid(2, 2), p=0, q=8)]
    row("D8-BLENDER-MESH-0123", "FamMeshSubTwoMultiSelectEdgeLoops", "EdgeLoopThrough",
        "Multi Select Edge Loops on a mesh (kernel EdgeLoopThrough): from an edge the loop is walked both ways as a vertex sequence listed so that the start edge appears in its given "
        "direction; at a vertex with four edges it continues along the edge that shares no face with the edge it came in on, along a boundary it continues along the next boundary edge "
        "(a boundary vertex with three edges ends an interior loop), and anywhere else it stops; the closed flag is true when the walk returns to its start; an edge that is not in the "
        "mesh is refused with an invalid-argument error.",
        "the reference application's own definition of loop selection (poles, triangles, several selected edges, selection mode, hidden elements) and equality with its output",
        [("c1", "the vertex sequence and the closed flag equal the independently computed loop for every case of the table", "CheckInts", c1),
         ("c2", "an edge that is not in the mesh is refused with an invalid-argument error", "CheckRefused", r2)],
        "%d table cases on a quad grid, a square tube, a torus, a cube, a triangle grid, three triangles on one edge and a 2x1 grid, starting edges in both directions" % len(c1), EXACT, "mesh_edit.cpp")

    # ---- sharp edges
    fo = fold()
    sf = slackfold()
    fl33 = grid(3, 3)
    def sharp_case(name, m, ang):
        return case("%s, angle %s" % (name, ang), 10, m, d=ang, exp=[flat_pairs(sharp_edges(m[0], m[1], ang))])
    c1 = [sharp_case("cube", cube(), a) for a in (0.0, 89.9, 90.0, 90.1, 179.0)] + [sharp_case("45 degree fold", fo, a) for a in (0.0, 44.9, 45.0, 45.1)] + \
         [sharp_case("flat grid", fl33, a) for a in (0.0, 10.0)] + [sharp_case("tetrahedron", tetra(), a) for a in (0.0, 89.9, 90.0, 90.1, 125.2, 125.3)] + \
         [sharp_case("two coincident triangles facing opposite ways", sandwich(), a) for a in (0.0, 179.9, 180.0)] + \
         [sharp_case("fold of 45 degrees plus 2.7e-5 degrees (a big quad rising 1048577 over 1048576)", bigfold(), a) for a in (45.0, 45.00003, 44.9)] + \
         [sharp_case("three triangles on one edge", fin(), 0.0), sharp_case("two quads at a corner", bow, 0.0),
          sharp_case("three triangles on one edge, the first two at 90 degrees", fin90(), 10.0), sharp_case("three triangles on one edge, the first two at 90 degrees", fin90(), 0.0),
          sharp_case("three triangles on one edge, the first two at 90 degrees", fin90(), 80.0)] + \
         [sharp_case("fold of about 30 degrees, limit %s degrees under the fold" % dl, sf, slack_limit(sf, dl)) for dl in SLACK_DELTAS] + \
         [sharp_case("fold of about 30 degrees, limit exactly the fold", sf, slack_limit(sf, 0.0)), sharp_case("fold of about 30 degrees, limit 1e-5 degrees above the fold", sf, slack_limit(sf, -1e-5))]
    def shade_case(name, m, ang, keep, existing):
        sharp = {key(a, b) for a, b in sharp_edges(m[0], m[1], ang)}
        if keep:
            ef = edge_faces(m[1])
            sharp |= {key(a, b) for a, b in existing if key(a, b) in ef}
        return case("%s, angle %s, %s, existing %s" % (name, ang, "keep" if keep else "replace", existing), 11, m, d=ang, r=int(keep), edges=existing, exp=[flat_pairs(sorted(sharp)), [1]])
    c2 = [shade_case("cube", cube(), 89.9, True, [(1, 0), (0, 7), (3, 7), (0, 99)]), shade_case("cube", cube(), 89.9, False, [(1, 0), (0, 7)]), shade_case("cube", cube(), 90.0, True, [(5, 6)]),
          shade_case("cube", cube(), 90.0, False, [(5, 6)]), shade_case("flat grid", fl33, 30.0, True, [(5, 6), (6, 10)]), shade_case("45 degree fold", fo, 44.9, True, [(0, 1)]),
          shade_case("45 degree fold", fo, 45.0, True, []),
          shade_case("three triangles on one edge, the first two at 90 degrees", fin90(), 10.0, True, []), shade_case("three triangles on one edge, the first two at 90 degrees", fin90(), 10.0, False, [(0, 1)])] + \
         [shade_case("fold of about 30 degrees, limit %s degrees under the fold" % dl, sf, slack_limit(sf, dl), False, []) for dl in SLACK_DELTAS]
    c3 = [case("negative angle", 10, cube(), d=-1.0), case("angle not a number", 10, cube(), d=float("nan")), case("angle infinite", 10, cube(), d=float("inf")),
          case("negative angle in shade smooth", 11, cube(), d=-1.0)]
    row("D8-BLENDER-MESH-0144", "FamMeshSubTwoSetSharpnessByAngle", "SharpMeshEdges",
        "Set Sharpness by Angle on a mesh (kernels SharpMeshEdges and ShadeSmoothByAngle): an edge used by exactly two faces is marked sharp when the angle between the unit "
        "normals of the two faces is more than the given angle in degrees plus a slack of 1e-9 radian (so an edge exactly at the angle, or above it by under about 6e-8 degrees, is not marked), edges on a boundary or used by three faces are never marked, "
        "and the marking is returned sorted; the shading form marks the same edges, reports the faces smooth, and with the keep option adds the earlier sharp marks that name an edge of the mesh "
        "(in either vertex order) while without it the earlier marks are dropped; a negative or non-finite angle is refused with an invalid-argument error.",
        "the reference application's own definition of the operator (selection scope, the extend option, custom normals, face smoothing flags) and equality with its output",
        [("c1", "the sharp edge list equals the independently computed dihedral test for every case, including angles just under and just over the fold and exactly at it, a limit 2e-8 degrees under a fold (not marked, inside the slack) and 2e-7 and 2e-6 degrees under it (marked), and a three-face edge whose first two faces meet at 90 degrees (never marked)", "CheckInts", c1),
         ("c2", "the shading form returns the marked edges and the smooth flag, with and without the keep option and with earlier marks, some not in the mesh", "CheckInts", c2),
         ("c3", "a negative, infinite or non-numeric angle is refused with an invalid-argument error", "CheckRefused", c3)],
        "%d table cases on a cube, a 45 degree fold, a flat grid, a tetrahedron, three triangles on one edge (also with the first two at 90 degrees), a fold of about 30 degrees with limits at both edges of the slack, and two quads at a corner" % (len(c1) + len(c2)), EXACT, "mesh_edit.cpp")

    # ---- non-manifold
    nc = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (2.0, 0.0, 0.0), (2.0, 1.0, 0.0)], [[0, 1, 2, 3], [1, 2, 5, 4]])  # shared edge 1-2 walked 1->2 by both
    mixed_nm = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (0.5, -1.0, 0.0), (0.5, 0.0, 1.0), (3.0, 0.0, 0.0), (4.0, 0.0, 0.0), (3.0, 1.0, 0.0), (4.0, 1.0, 0.0), (3.5, 2.0, 0.0)],
                [[0, 1, 2], [1, 0, 3], [0, 1, 4], [5, 6, 8, 7], [7, 8, 9]])
    same3 = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (0.5, -1.0, 0.0), (0.5, 0.0, 1.0)], [[0, 1, 2], [0, 1, 3], [1, 0, 4]])  # edge 0-1 walked 0->1, 0->1, 1->0
    c1 = []
    for name, m in [("three triangles on one edge", fin()), ("three triangles on one edge, the first two walking it the same way", same3), ("two quads with the shared edge walked the same way", nc), ("cube", cube()), ("open grid 2x1", grid(2, 1)), ("mixed", mixed_nm)]:
        for flags in itertools.product((1, 0), repeat=3):
            if name in ("cube", "open grid 2x1") and flags not in ((1, 1, 1), (1, 0, 0), (0, 0, 1)):
                continue
            c1.append(case("%s, boundary %d, three or more faces %d, same direction %d" % ((name,) + flags), 12, m, p=flags[0], q=flags[1], r=flags[2],
                           exp=[flat_pairs(nonmanifold_edges(m[1], *[bool(x) for x in flags]))]))
    stack = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [0, 1, 2], [0, 1, 2], [0, 1, 3]])
    P7 = [(float(i), float(i * i % 5), float(i % 3)) for i in range(7)]
    stack_last = (stack[0], [[0, 1, 3], [0, 1, 2], [0, 1, 2], [0, 1, 2]])
    thin_first = (P7, [[0, 1, 2], [1, 2, 3], [2, 1, 4], [2, 0, 5], [0, 2, 6]])
    thin_last = (P7, [[0, 1, 2], [0, 1, 3], [1, 0, 4], [1, 2, 5], [2, 1, 6]])
    c2 = [case(n, 13, m, exp=[interior_faces(m[1])]) for n, m in [("three stacked triangles and one more on an edge", stack), ("one more triangle first, three stacked triangles after", stack_last),
          ("a triangle whose first edge has one user and the others three", thin_first), ("a triangle whose last edge has one user and the others three", thin_last),
          ("cube", cube()), ("three triangles on one edge", fin()), ("open grid 2x1", grid(2, 1))]]
    row("D8-RHINO-MESH-0026", "FamMeshSubTwoNonManifoldFaces", "NonManifoldMeshEdges",
        "The non-manifold part of a mesh that Separate Non-Manifold Faces works from (kernels NonManifoldMeshEdges and InteriorMeshFaces): the edges used by one face (boundary), by three or "
        "more faces, and by exactly two faces that walk the edge the same way (an edge of three faces whose first two uses agree is not of that kind), each kind switchable, returned sorted; and the faces all of whose edges are used by three or more faces.",
        "turning those faces into a separate mesh object, the faces next to a non-manifold edge that are not interior, the welding rule of the command and equality with the reference application's result",
        [("c1", "the non-manifold edge list equals the independently computed list for every combination of the three kinds on every mesh of the table, including an edge of three faces whose first two uses run the same way (listed by the three-or-more kind only, never by the same-direction kind)", "CheckInts", c1),
         ("c2", "the interior face list equals the faces whose every edge has three or more users", "CheckInts", c2)],
        "%d table cases on three triangles on one edge, two quads with a shared edge walked the same way, a cube, an open grid, a mix and three stacked triangles" % (len(c1) + len(c2)), EXACT, "mesh_edit.cpp")

    # ---- triangulate
    sq = skew_quads()
    c1 = []
    for mname, meth in [("beauty", BEAUTY), ("fixed", FIXED), ("fixed alternate", FIXEDALT), ("shortest diagonal", SHORTEST), ("longest diagonal", LONGEST)]:
        for minv in (4, 3):
            c1.append(case("seven mixed faces, %s, minimum corners %d" % (mname, minv), 14, sq, p=meth, q=minv, expf=triangulate(sq[0], sq[1], meth, minv)))
    c1.append(case("seven mixed faces, beauty, minimum corners 5 (quads kept)", 14, sq, p=BEAUTY, q=5, expf=triangulate(sq[0], sq[1], BEAUTY, 5)))
    c1.append(case("seven mixed faces, fixed, minimum corners 5 (quads kept)", 14, sq, p=FIXED, q=5, expf=triangulate(sq[0], sq[1], FIXED, 5)))
    c1.append(case("cube, fixed", 14, cube(), p=FIXED, q=4, expf=triangulate(cube()[0], cube()[1], FIXED, 4)))
    bq = beauty_quads()
    c1.append(case("%d integer quads, beauty" % len(bq[1]), 14, bq, p=BEAUTY, q=4, expf=triangulate(bq[0], bq[1], BEAUTY, 4)))
    for meth, nm in ((SHORTEST, "shortest diagonal"), (LONGEST, "longest diagonal")):
        c1.append(case("%d integer quads, %s" % (len(bq[1]), nm), 14, bq, p=meth, q=4, expf=triangulate(bq[0], bq[1], meth, 4)))
    for c in c1:
        c["expv"] = vlist_used(c["mesh"][0], c["mesh"][1])
    c3 = [c for c in c1 if c["q"] != 5]
    c2 = [case("minimum corners 2", 14, sq, p=BEAUTY, q=2), case("minimum corners 0", 14, sq, p=FIXED, q=0)]
    row("D8-RHINO-MESH-0087", "FamMeshSubTwoSplitQuadsToTriangles", "TriangulateFaces",
        "Split Quads Into Triangles on a mesh (kernel TriangulateFaces): every quad of 4 or more corners (per the minimum-corner option, default 4) becomes two triangles along the diagonal "
        "0-2 (fixed), 1-3 (fixed alternate), the shorter or the longer diagonal (0-2 when equal within 1e-12 of the length), or the one whose triangles have the larger smallest interior "
        "angle (beauty, 0-2 when equal); triangles are kept, a minimum above 4 keeps all quads, the corner windings are kept, and a minimum below 3 is refused with an invalid-argument "
        "error. The face set is compared up to the order of the output faces.",
        "the order of the output faces and vertices, render-mesh versus object-mesh handling, n-gons, vertex normals and colours, the reference application's own choice of diagonal and equality with its output",
        [("c1", "the output triangles and untouched faces equal the independently computed split for every method and minimum option of the table", "CheckFaces", c1),
         ("c2", "the result keeps every vertex in index order", "CheckVertices", c1),
         ("c3", "cached face and vertex normals of the input are not carried over to the result", "CheckNoNormals", c3),
         ("c4", "a minimum corner count below 3 is refused with an invalid-argument error", "CheckRefused", c2)],
        "%d table cases on seven faces (a skew quad in two labellings, a unit square, a triangle, a kite in two labellings, a non-planar quad), a cube and a set of integer quads chosen so that the beauty rule decides both ways" % len(c1), EXACT, "mesh_edit.cpp")

    # ---- unweld
    g21 = grid(2, 1)
    g22 = grid(2, 2)
    cb = cube()
    def unweld_case(name, m, edges):
        pos = [poly_pts(m[0], f) for f in m[1]]
        return case("%s, unweld %s" % (name, edges), 15, m, edges=edges, ordered=1, expf=pos, expg=unweld_groups(m[0], m[1], edges), expv=unweld_vlist(m[0], m[1], edges))
    ucases = [unweld_case("grid 2x1", g21, [(1, 4)]), unweld_case("grid 2x1", g21, [(4, 1)]), unweld_case("grid 2x1", g21, []), unweld_case("grid 2x1", g21, [(0, 1)]),
              unweld_case("grid 2x2", g22, [(4, 5)]), unweld_case("grid 2x2", g22, [(3, 4), (4, 5)]), unweld_case("grid 2x2", g22, [(1, 4), (4, 7)]), unweld_case("grid 2x2", g22, [(1, 4), (4, 5), (4, 7), (3, 4)]),
              unweld_case("grid 2x2", g22, [(1, 4), (4, 7), (0, 8)]), unweld_case("cube", cb, [(0, 1)]), unweld_case("cube", cb, [(6, 2), (6, 5), (6, 7)]), unweld_case("cube", cb, [(0, 1), (1, 2), (2, 3), (3, 0)]),
              unweld_case("three triangles on one edge", fin(), [(0, 1)]), unweld_case("triangle grid 2x2", tri_grid(2, 2), [(1, 4), (4, 3)]), unweld_case("two quads at a corner", bow, [(0, 1)]),
              unweld_case("grid 2x1 with a loose vertex first", with_loose(g21, 0), [(2, 5)]), unweld_case("grid 2x1 with a loose vertex in the middle", with_loose(g21, 3), [(1, 5)]),
              unweld_case("islands", isl, [(0, 1), (4, 5)])]
    c1 = ucases
    c2 = ucases
    row("D8-RHINO-MESH-0090", "FamMeshSubTwoUnweldEdges", "SplitMeshEdges",
        "Unweld on a mesh edge list (kernel SplitMeshEdges): at every vertex the faces around it are divided into the groups that stay joined across the unlisted edges at that vertex, and "
        "each group gets its own vertex at the same position (an edge listed in either vertex order counts, an edge not in the mesh or on the boundary changes nothing, and one cut edge "
        "alone does not separate the faces around an interior vertex); every face keeps its position in the list and its corner positions.",
        "the vertex numbering of the result, unwelding per selected face or by draft angle, vertex normals and colours, render versus object mesh, and equality with the reference application's result",
        [("c1", "the output vertices, each with its position and the faces that use it, equal the independently computed groups for every case of the table", "CheckGroups", c1),
         ("c2", "every face keeps its index, its corner order and its corner positions", "CheckFaces", c2),
         ("c3", "the result keeps the used vertices in index order (a vertex no face uses is dropped) and appends one more vertex per further group, in vertex order", "CheckVertices", c1)],
        "%d table cases on a 2x1 and a 2x2 grid, a cube, three triangles on one edge, a triangle grid and two quads at a corner, with cuts that separate, cuts that do not, and listed edges that are absent" % len(c1),
        EXACT, "mesh_edit.cpp")
    # by angle
    def angle_case(name, m, ang):
        es = sharp_edges(m[0], m[1], ang)
        pos = [poly_pts(m[0], f) for f in m[1]]
        return case("%s, split at angle %s" % (name, ang), 19, m, d=ang, ordered=1, expf=pos, expg=unweld_groups(m[0], m[1], es), expv=unweld_vlist(m[0], m[1], es))
    a1 = [angle_case("cube", cb, 89.9), angle_case("cube", cb, 90.0), angle_case("45 degree fold", fo, 44.9), angle_case("45 degree fold", fo, 45.0), angle_case("tetrahedron", tetra(), 100.0),
          angle_case("two coincident triangles facing opposite ways", sandwich(), 179.0),
          angle_case("flat grid", fl33, 0.0), angle_case("three triangles on one edge", fin(), 0.0), angle_case("three triangles on one edge, the first two at 90 degrees", fin90(), 10.0)] + \
         [angle_case("fold of about 30 degrees, limit %s degrees under the fold" % dl, sf, slack_limit(sf, dl)) for dl in SLACK_DELTAS]
    a2 = [case("negative angle", 19, cb, d=-1.0), case("angle not a number", 19, cb, d=float("nan"))]
    row("D8-RHINO-MESH-0031", "FamMeshSubTwoUnweldByAngle", "EdgeSplitByAngle",
        "Making creases by unwelding the edges whose two faces meet at more than a given angle (kernels EdgeSplitByAngle with SharpMeshEdges and SplitMeshEdges): the edges used by two faces "
        "whose normals differ by more than the angle plus a slack of 1e-9 radian (not those exactly at it or above it by under about 6e-8 degrees) are unwelded, an edge of three faces is never unwelded, each vertex group that stays joined across the other edges keeps one vertex, and faces keep "
        "their positions; a negative or non-numeric angle is refused with an invalid-argument error.",
        "unwelding a hand-picked edge selection, the vertex numbering, shading and vertex data of the result, and equality with the reference application's result",
        [("c1", "the output vertex groups equal the independently computed unwelding at the sharp edges for every case", "CheckGroups", a1),
         ("c2", "every face keeps its index, its corner order and its corner positions", "CheckFaces", a1),
         ("c3", "the result keeps the used vertices in index order and appends one more vertex per further group, in vertex order", "CheckVertices", a1),
         ("c4", "a negative or non-numeric angle is refused with an invalid-argument error", "CheckRefused", a2)],
        "%d table cases on a cube, a 45 degree fold, a tetrahedron, a flat grid and three triangles on one edge (also with the first two at 90 degrees), with angles just under, at and just over the fold angle and a fold of about 30 degrees with limits at both edges of the slack" % len(a1), EXACT, "mesh_edit.cpp")

    # ---- dissolve
    sq2 = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (0.5, 0.5, 0.0)], [[0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4]])
    tri3 = ([(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (0.0, 3.0, 0.0), (1.0, 1.0, 0.0)], [[0, 1, 3], [1, 2, 3], [2, 0, 3]])
    pair = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2], [0, 2, 3]])
    strip = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0), (2.0, 1.0, 0.0)], [[0, 1, 4], [0, 4, 3], [1, 2, 5], [1, 5, 4]])
    def dis_e(name, m, edges):
        groups = groups_by_edges(m[1], edges)
        fc, vl = dissolve(m[0], m[1], groups)
        return case("%s, dissolve edges %s" % (name, edges), 16, m, edges=edges, expf=fc, expv=vl)
    c1 = [dis_e("two triangles", pair, [(0, 2)]), dis_e("two triangles", pair, [(2, 0)]), dis_e("two triangles", pair, [(0, 2), (2, 0)]), dis_e("two triangles", pair, [(0, 1)]), dis_e("two triangles", pair, []),
          dis_e("strip of four triangles", strip, [(0, 4)]), dis_e("strip of four triangles", strip, [(0, 4), (1, 5)]), dis_e("strip of four triangles", strip, [(1, 4)]),
          dis_e("triangle fan of three", tri3, [(0, 3), (1, 3)]), dis_e("square of four triangles", sq2, [(0, 4), (1, 4), (2, 4)]), dis_e("square of four triangles", sq2, [(4, 0), (4, 2)]),
          dis_e("three triangles on one edge", fin(), [(0, 1)]), dis_e("two triangles", pair, [(0, 2), (0, 1)]), dis_e("two triangles", pair, [(0, 1), (0, 2)]),
          dis_e("strip of four triangles", strip, [(0, 3), (0, 4)]), dis_e("strip of four triangles", strip, [(3, 4), (0, 4), (1, 5)])]
    gr44 = grid(4, 4)
    cshape = [(6, 7), (2, 7), (3, 8), (8, 9), (13, 14), (13, 18)]
    cube_all = [(0, 1), (1, 2), (2, 3), (3, 0), (4, 5), (5, 6), (6, 7), (7, 4), (0, 4), (1, 5), (2, 6), (3, 7)]
    c2 = [case("edge not in the mesh", 16, pair, edges=[(1, 3)]), case("edge with a vertex past the end", 16, pair, edges=[(0, 9)]),
          case("outline of two loops (a ring of four quads round a tube)", 16, cylinder(1), edges=[(0, 4), (1, 5), (2, 6), (3, 7)]),
          case("every edge of a cube (the faces have no outline)", 16, cb, edges=cube_all),
          case("a chain of seven faces that closes on itself at one vertex (the outline touches itself)", 16, gr44, edges=cshape),
          case("seven faces of a 3x3 grid, the middle and one corner left out (the outline touches itself)", 16, grid(3, 3), edges=[(2, 6), (6, 7), (10, 11), (10, 14), (9, 13), (8, 9)])]
    row("D8-BLENDER-MESH-0024", "FamMeshSubTwoDissolveEdgesMesh", "DissolveEdges",
        "Dissolve Edges on a mesh (kernel DissolveEdges): the two faces on each listed edge that has exactly two faces become one polygon, faces joined through several listed edges become "
        "one polygon bounded by the outline of the group, edges with one face or with three or more faces are ignored, an edge may be listed in either vertex order or twice, and the "
        "other faces are kept; an edge that is not in the mesh, or a group whose outline is not one simple loop (a ring of faces round a hole, a chain that touches itself, a closed surface with no outline), is refused with an invalid-argument error. Compared up to the order of faces and the starting corner, for outlines of three or four corners.",
        "outlines of more than four corners (stored as ear-clipped triangles), the order of the output faces, the reference application's options (dissolve vertices, face split, boundary tolerance) and equality with its output",
        [("c1", "the output faces equal the independently computed outline polygons plus the unchanged faces for every case of the table", "CheckFaces", c1),
         ("c2", "the result keeps the vertices that the faces still use, in index order, and drops the others", "CheckVertices", c1),
         ("c3", "an edge that is not in the mesh, an outline of two loops, an outline that touches itself or no outline at all is refused with an invalid-argument error", "CheckRefused", c2)],
        "%d table cases on two triangles, a strip of four triangles, a fan of three, a square of four triangles and three triangles on one edge" % len(c1), EXACT, "mesh_edit.cpp")
    def dis_v(name, m, verts):
        ef = edge_faces(m[1])
        groups = {}
        parent = {}
        def find(x):
            while parent.setdefault(x, x) != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        sel = set()
        for v in verts:
            around = sorted({i for e, fl in ef.items() if v in e for i in fl})
            for i in around:
                parent[find(i)] = find(around[0])
                sel.add(i)
        comps = {}
        for i in sorted(sel):
            comps.setdefault(find(i), []).append(i)
        gl = [comps[r] for r in sorted(comps, key=lambda r: min(comps[r]))]
        fc, vl = dissolve(m[0], m[1], gl)
        return case("%s, dissolve vertices %s" % (name, verts), 17, m, a=verts, expf=fc, expv=vl)
    sq2c = ([(0.5, 0.5, 0.0), (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[1, 2, 0], [2, 3, 0], [3, 4, 0], [4, 1, 0]])
    fan3 = (sq2c[0], sq2c[1] + [[1, 2, 0]])           # the square of four triangles round vertex 0 plus a second copy of one face: edges 0-1 and 0-2 have three faces
    fan4 = (sq2c[0] + [(0.5, -1.0, 0.5)], sq2c[1] + [[0, 1, 5], [1, 0, 5]])   # plus two faces on a new vertex 5 that both use edge 0-1: it has four faces, every other edge of 0 has two
    p2 = ([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (4.0, 0.0, 0.0), (0.0, 2.0, 0.0), (2.0, 2.0, 0.0), (4.0, 2.0, 0.0), (1.0, 1.0, 0.0), (3.0, 1.0, 0.0)],
          [[0, 1, 6], [1, 4, 6], [4, 3, 6], [3, 0, 6], [1, 2, 7], [2, 5, 7], [5, 4, 7], [4, 1, 7]])
    c1 = [dis_v("square of four triangles", sq2, [4]), dis_v("three triangles", tri3, [3]), dis_v("two squares of four triangles", p2, [6]), dis_v("two squares of four triangles", p2, [7]),
          dis_v("two squares of four triangles", p2, [6, 7]), dis_v("three triangles", tri3, [3, 3]), dis_v("square of four triangles", sq2, []),
          dis_v("square of four triangles with the centre numbered 0", sq2c, [0])]
    c2 = [case("vertex on the boundary", 17, sq2, a=[0]), case("vertex past the end", 17, sq2, a=[9]), case("vertex one past the end", 17, sq2, a=[5]), case("negative vertex", 17, sq2, a=[-1]), case("vertex that no face uses", 17, islands(), a=[11]),
          case("vertex on an edge of three faces", 17, fin(), a=[0]),
          case("interior vertex whose other edges have two faces each, two edges have three", 17, fan3, a=[0]),
          case("interior vertex whose other edges have two faces each, one edge has four", 17, fan4, a=[0])]
    row("D8-BLENDER-MESH-0028", "FamMeshSubTwoDissolveVerticesMesh", "DissolveVertices",
        "Dissolve Vertices on a mesh (kernel DissolveVertices): every listed interior vertex (all its edges used by two faces) disappears and the faces around it become one polygon bounded "
        "by their outline; faces around several listed vertices that touch become one polygon, an empty list or a repeated vertex changes nothing more, and other faces are kept; a vertex "
        "on the boundary or on an edge of three faces, a vertex that no face uses, or a vertex id that is negative or past the end is refused with an invalid-argument error. Compared up "
        "to the order of faces and the starting corner, for outlines of three or four corners.",
        "outlines of more than four corners (stored as ear-clipped triangles), the order of the output faces, the reference application's face-split and tolerance options and equality with its output",
        [("c1", "the output faces equal the independently computed outline polygons plus the unchanged faces for every case of the table", "CheckFaces", c1),
         ("c2", "the result keeps the vertices that the faces still use, in index order, and drops the others (the dissolved vertices)", "CheckVertices", c1),
         ("c3", "a boundary vertex, a vertex on a non-manifold edge, an unused vertex or an id out of range is refused with an invalid-argument error", "CheckRefused", c2)],
        "%d table cases on a square of four triangles, three triangles round a point and two such squares side by side, with one, two and repeated vertices" % len(c1), EXACT, "mesh_edit.cpp")

    # ---- duplicate
    def dup(name, m, faces, vec):
        n = len(m[0])
        copy = {}
        newpts = []
        newf = []
        for fi in faces:
            poly = []
            for v in m[1][fi]:
                if v not in copy:
                    copy[v] = n + len(newpts)
                    newpts.append((m[0][v][0] + vec[0], m[0][v][1] + vec[1], m[0][v][2] + vec[2]))
                poly.append(copy[v])
            newf.append(poly)
        P = m[0] + newpts
        F = m[1] + newf
        users = {}
        for i, f in enumerate(F):
            for v in f:
                users.setdefault(v, []).append(i)
        gs = [(P[v], sorted(set(fl))) for v, fl in sorted(users.items())]
        return case("%s, duplicate faces %s by %s" % (name, faces, list(vec)), 18, m, a=faces, vec=vec, ordered=1, expf=[poly_pts(P, f) for f in F], expg=gs, expv=vlist_used(P, F))
    c1 = [dup("grid 2x1", g21, [0], (0.0, 0.0, 1.0)), dup("grid 2x1", g21, [0, 1], (0.5, 0.0, 0.0)), dup("grid 2x1", g21, [1, 0], (0.0, -2.0, 0.5)), dup("grid 2x1", g21, [], (1.0, 1.0, 1.0)),
          dup("grid 2x1", g21, [0, 0], (0.0, 0.0, 2.0)), dup("cube", cb, [0, 1], (0.0, 0.0, 3.0)), dup("triangle grid 2x2", tri_grid(2, 2), [0, 1, 2], (0.0, 0.0, 0.0)), dup("cube", cb, [5], (-1.0, 0.0, 0.0))]
    c2 = [case("face past the end", 18, g21, a=[2]), case("negative face", 18, g21, a=[-1])]
    row("D8-BLENDER-MESH-0030", "FamMeshSubTwoDuplicateFacesMesh", "DuplicateFaces",
        "Duplicate (and move) on a mesh face list (kernel DuplicateFaces): every listed face is copied after the existing faces in list order (a face listed twice is copied twice), the copies "
        "share one new vertex per original vertex they use, each placed at the original position plus the offset, with the corner order of the original, and the original faces and vertices are "
        "unchanged; a face id that is negative or past the end is refused with an invalid-argument error.",
        "the reference application's own definition of duplicate (selection afterwards, interactive translation, linked data, hidden faces) and equality with its output",
        [("c1", "the result faces, in order, equal the original faces followed by the offset copies in list order, with their corner order", "CheckFaces", c1),
         ("c2", "the vertices of the result, with the faces that use each, show that copies share one vertex per original vertex and that the original vertices keep their original faces", "CheckGroups", c1),
         ("c3", "the result keeps the original vertices in order and appends the copies in order of first use", "CheckVertices", c1),
         ("c4", "a face id that is negative or past the end is refused with an invalid-argument error", "CheckRefused", c2)],
        "%d table cases on a 2x1 grid, a cube and a triangle grid, with one, several, repeated and no faces and zero and non-zero offsets" % len(c1), EXACT, "mesh_edit.cpp")

def sanity():
    # closed forms against the general oracle
    P, F = grid(3, 3)
    assert edge_loop(P, F, 5, 6) == ([4, 5, 6, 7], False)       # interior row: stops at the boundary vertices
    P, F = grid(3, 2)
    assert edge_ring(P, F, 5, 6) == ([1, 2, 5, 6, 9, 10], False)   # the horizontal edge of the middle row: one per row, none closes
    assert edge_ring(P, F, 1, 5) == ([0, 4, 1, 5, 2, 6, 3, 7][0:0] + flat_pairs([(1, 5), (2, 6), (3, 7)])[0:0] + flat_pairs([(0, 4), (1, 5), (2, 6), (3, 7)]), False)
    P, F = cube()
    assert len(sharp_edges(P, F, 89.9)) == 12 and sharp_edges(P, F, 90.0) == []
    P, F = cylinder(2)
    seq, closed = edge_loop(P, F, 4, 5)
    assert closed and seq == [4, 5, 6, 7]
    P, F = torus()
    seq, closed = edge_loop(P, F, 0, 1)
    assert closed and seq == [0, 1, 2, 3]
    flat, closed = edge_ring(P, F, 0, 1)
    assert closed and flat == flat_pairs([(0, 1), (4, 5), (8, 9), (12, 13)])
    P, F = fold()
    assert sharp_edges(P, F, 44.9) == [(2, 3)] and sharp_edges(P, F, 45.0) == []
    sf = slackfold()
    assert [bool(sharp_edges(sf[0], sf[1], slack_limit(sf, dl))) for dl in SLACK_DELTAS] == [False, True, True]   # both edges of the 1e-9 radian slack
    assert not sharp_edges(sf[0], sf[1], slack_limit(sf, 0.0)) and not sharp_edges(sf[0], sf[1], slack_limit(sf, -1e-5))
    assert sharp_edges(*fin90(), 10.0) == [] and nonmanifold_edges([[0, 1, 2], [0, 1, 3], [1, 0, 4]], False, False, True) == []
    P, F = wheel()
    assert shortest(P, F, 0, 4, False, False)[0] == [0, 1, 2, 3, 4]

# ------------------------------------------------------------------ emit
def build_outputs():
    sanity()
    ROWS.clear()
    build_rows()
    data = ["// GENERATED by tools/xo/family_harness/gen_meshsubtwo.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle in that script, never from the code under test.", "#pragma once", "",
            "#include <limits>", "#include <vector>", "", '#include "../fam_meshsubtwo_types.h"', "", "namespace fam_meshsubtwo {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_meshsubtwo.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_meshsubtwo_data.h through fam_meshsubtwo_support.h.",
             '#include "data/fam_meshsubtwo_data.h"', '#include "fam_meshsubtwo_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for n, r in enumerate(ROWS):
        tag = r["id"].replace("D8-", "").replace("-", "_").lower()
        for cid, text, fn, cases in r["clauses"]:
            data.append("inline const std::vector<Case> k_%s_%s = {" % (tag, cid))
            for c in cases:
                data.append("    " + case_lit(c) + ",")
            data.append("};")
        data.append("")
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cid, text, fn, cases in r["clauses"]:
            tests.append("  // clause: %s %s" % (r["id"], cid))
            tests.append('  fam_meshsubtwo::%s("%s", fam_meshsubtwo::k_%s_%s);' % (fn, r["id"], tag, cid))
        tests.append("}")
        tests.append("")
        code = "BLENDER" if r["id"].startswith("D8-BLENDER") else "RHINO"
        sid = "D8-%s-SPLITB-%d" % (code, 5801 + n)
        rows_json.append({"id": r["id"], "split_id": sid, "code": code, "rest": r["rest"], "op": r["op"], "test": "extra::" + r["test"], "statement": r["statement"],
                          "clauses": [{"id": c[0], "text": c[1]} for c in r["clauses"]],
                          "corpus": r["corpus"] + ", expected values from tools/xo/family_harness/gen_meshsubtwo.py", "tolerance": r["tol"], "source": r["code"],
                          "notes": "P2 meshsub2 2026-12-30: table-driven family test (tests/extra/fam_meshsubtwo_tests.cpp, data from tools/xo/family_harness/gen_meshsubtwo.py) of the existing kernel function %s (src/%s); "
                                   "statement narrowed to the model the table pins; the reference application's own definition and the part not pinned live in %s; the functions take the mesh by const reference, so that "
                                   "the input is unchanged is an API guarantee that this test does not check; comparison with the reference application's output data is not claimed." % (r["op"], r["code"], sid)})
    data.append("}  // namespace fam_meshsubtwo")
    return {OUT_DATA: "\n".join(data) + "\n", OUT_TESTS: "\n".join(tests), OUT_ROWS: json.dumps(rows_json, indent=1, sort_keys=True) + "\n"}

def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p).read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            sys.exit(1)
        print("meshsubtwo outputs up to date")
        return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as fh:
            fh.write(t)
        print("wrote", os.path.relpath(p, ROOT))

if __name__ == "__main__":
    main()
