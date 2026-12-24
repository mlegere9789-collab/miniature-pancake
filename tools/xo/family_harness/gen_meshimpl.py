#!/usr/bin/env python3
"""Oracle generator of the meshimpl family: shading and normals data, edge-ring cuts, face splitting, edge-loop relaxing and
per-corner value rotation on small meshes (kernel functions in dino8-kernel/src/mesh_sq29.cpp).

Every expected value is computed here, in pure Python, from the textbook construction on a small input mesh (cube, box, tetrahedron,
quad sheets, polygon fans) -- never by calling the C++ under test.  Where a case has a closed form (cube corner normal (1,1,1)/sqrt 3,
ring counts V+m*c, E+2*m*c, F+m*c, arc-length targets) the sanity pass asserts that the oracle reproduces it.  Outputs (byte-identical):
  dino8-kernel/tests/extra/data/fam_meshimpl_data.h   tables
  dino8-kernel/tests/extra/fam_meshimpl_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/meshimpl_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import json, math, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_meshops as G  # vector helpers, small meshes, measures and C++ literal emitters (pure Python oracle code)

ROOT = G.ROOT
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_meshimpl_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_meshimpl_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/meshimpl_rows.json")
add, sub, mul, dot, cross, norm = G.add, G.sub, G.mul, G.dot, G.cross, G.norm
pts_lit, faces_lit, ints_lit = G.pts_lit, G.faces_lit, G.ints_lit
def _f17(x):
    if isinstance(x, float) and math.isinf(x):
        return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    return _f17_orig(x)
_f17_orig = G.f17
G.f17 = _f17
f17 = _f17
NTOL = 1e-9
GTOL = 1e-5
S3 = 1.0 / math.sqrt(3.0)

def unit0(a):
    n = norm(a)
    return mul(a, 1.0 / n) if n > 0.0 else (0.0, 0.0, 0.0)

# ---------------------------------------------------------------- meshes
def box(a, b, c):
    P = [(a * (i & 1), b * ((i >> 1) & 1), c * ((i >> 2) & 1)) for i in range(8)]
    return P, [[0, 2, 3, 1], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5], [4, 5, 7, 6]]

def tet3():
    return [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (0.0, 2.0, 0.0), (0.0, 0.0, 1.0)], [[0, 2, 1], [0, 1, 3], [0, 3, 2], [1, 2, 3]]

def fin():
    """two triangles that meet at vertex 0 and face opposite ways"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0)], [[0, 1, 2], [0, 3, 4]]

def sheet_with_flat_triangle():
    """a unit square (quad) and a triangle of zero area on its right edge"""
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, 2.0, 0.0)], [[0, 1, 2, 3], [1, 2, 4]]

def two_row_sheet():
    return G.grid(2, 1)

def mixed_fan():
    """a quad (not a parallelogram: its first triangle has area 3, the whole quad 5) and two triangles around vertex 0; the corner angles
    at vertex 0 are 135 (quad), about 108.4 and about 63.4 degrees, the face areas 5, 1.5 and 3, the unit normals (0,0,1), (2,2,-1)/3, (0,1,0)"""
    return [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (2.0, 2.0, 0.0), (-1.0, 1.0, 0.0), (1.0, 0.0, 2.0)], [[0, 1, 2, 3], [0, 3, 4], [0, 4, 1]]

def mixed_two():
    """a closed fan of four faces around vertex 0: a quad that is not planar, two triangles and a second quad that is not planar"""
    return [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.5, 1.5, 0.5), (0.0, 1.0, 0.0), (-1.0, 0.5, 1.0), (0.5, -1.0, 0.75), (-0.5, -0.5, 1.25)], \
           [[0, 1, 2, 3], [0, 3, 4], [0, 5, 1], [0, 4, 6, 5]]

# ---------------------------------------------------------------- normals oracle
def face_vec_area(P, f):
    if len(f) == 3:
        return mul(cross(sub(P[f[1]], P[f[0]]), sub(P[f[2]], P[f[0]])), 0.5)
    return mul(cross(sub(P[f[2]], P[f[0]]), sub(P[f[3]], P[f[1]])), 0.5)   # half the cross product of the diagonals

def face_unit(P, f):
    return unit0(face_vec_area(P, f))

def corner_angle(P, f, k):
    n = len(f)
    a = unit0(sub(P[f[(k - 1) % n]], P[f[k]]))
    b = unit0(sub(P[f[(k + 1) % n]], P[f[k]]))
    return math.acos(max(-1.0, min(1.0, dot(a, b))))

def wt(P, f, k, w):
    return norm(face_vec_area(P, f)) if w == 0 else (corner_angle(P, f, k) if w == 1 else 1.0)

def vertex_sum(P, F, v, w, only=None):
    s = (0.0, 0.0, 0.0)
    for i, f in enumerate(F):
        if only is not None and not only[i]:
            continue
        for k, u in enumerate(f):
            if u == v:
                s = add(s, mul(face_unit(P, f), wt(P, f, k, w)))
    return s

def shaded(P, F, flags, w):
    out = []
    for i, f in enumerate(F):
        row = []
        for k, v in enumerate(f):
            n = face_unit(P, f)
            if flags[i]:
                s = vertex_sum(P, F, v, w, flags)
                if norm(s) > 0.0:
                    n = unit0(s)
            row.append(n)
        out.append(row)
    return out

def corners_of(F):
    return [[(i, k) for k in range(len(f))] for i, f in enumerate(F)]

def norm_case(label, op, mesh, sel=(), flags=(), weight=0, cur=None, vn=(), factor=0.0, repeat=0, throws=False):
    P, F = mesh
    c = {"label": label, "op": op, "P": P, "F": F, "sel": list(sel), "flags": [1 if x else 0 for x in flags], "weight": weight,
         "cur": cur if cur is not None else [], "vn": list(vn), "factor": factor, "repeat": repeat, "throws": throws, "tol": NTOL,
         "flags_exp": [], "corners_exp": [], "verts_exp": []}
    if throws:
        return c
    assert op != 7, "op 7 (ShadeFlatFaces alone) is only used for refusals"
    if op == 0:
        fl = [bool(x) for x in flags]
        for i in sel:
            fl[i] = False
        c["flags_exp"] = [1 if x else 0 for x in fl]
        c["corners_exp"] = shaded(P, F, fl, weight)
    elif op == 1:
        fl = [False] * len(F)
        c["flags_exp"] = [0] * len(F)
        c["corners_exp"] = shaded(P, F, fl, weight)
    elif op == 2:
        c["corners_exp"] = shaded(P, F, [bool(x) for x in flags], weight)
    elif op == 3:
        out = [list(r) for r in cur]
        for i in set(sel):
            out[i] = [face_unit(P, F[i])] * len(F[i])
        c["corners_exp"] = out
    elif op == 4:
        out = [list(r) for r in cur]
        for v in set(sel):
            s = vertex_sum(P, F, v, weight)
            if norm(s) > 0.0:
                for i, f in enumerate(F):
                    for k, u in enumerate(f):
                        if u == v:
                            out[i][k] = unit0(s)
        c["corners_exp"] = out
    elif op == 5:
        out = [list(r) for r in cur]
        for v in set(sel):
            s = (0.0, 0.0, 0.0)
            for i, f in enumerate(F):
                for k, u in enumerate(f):
                    if u == v:
                        s = add(s, cur[i][k])
            if norm(s) > 0.0:
                for i, f in enumerate(F):
                    for k, u in enumerate(f):
                        if u == v:
                            out[i][k] = unit0(s)
        c["corners_exp"] = out
    else:
        nb = [set() for _ in P]
        for f in F:
            for k in range(len(f)):
                a, b = f[k], f[(k + 1) % len(f)]
                if a != b:
                    nb[a].add(b)
                    nb[b].add(a)
        cur_n = [tuple(x) for x in vn]
        for _ in range(repeat):
            nxt = list(cur_n)
            for v in range(len(P)):
                if not nb[v]:
                    continue
                m = (0.0, 0.0, 0.0)
                for w_ in sorted(nb[v]):
                    m = add(m, cur_n[w_])
                m = mul(m, 1.0 / len(nb[v]))
                bl = add(mul(cur_n[v], 1.0 - factor), mul(m, factor))
                if norm(bl) > 0.0:
                    nxt[v] = unit0(bl)
            cur_n = nxt
        c["verts_exp"] = cur_n
    return c

def fn2():
    return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (2.0, 2.0, 2.0)], [[0, 1, 2], [0, 3, 4], [1, 2, 5]]

def bad_tables(cur):
    """tables that do not match the mesh, one defect each: a face too few, a face too many, one corner fewer or one corner more in the
    first, a middle and the last face"""
    mid = len(cur) // 2
    out = [("with one face too few", cur[:-1]), ("with one face too many", cur + [list(cur[0])])]
    for i, name in ((0, "first"), (mid, "middle"), (len(cur) - 1, "last")):
        out.append(("with one corner fewer in the %s face" % name, [r[:-1] if j == i else r for j, r in enumerate(cur)]))
        out.append(("with one corner more in the %s face" % name, [r + [r[0]] if j == i else r for j, r in enumerate(cur)]))
    return out

def smooth_cur(mesh, w=0):
    P, F = mesh
    return shaded(P, F, [True] * len(F), w)

def flat_cur(mesh):
    P, F = mesh
    return shaded(P, F, [False] * len(F), 0)

# ---------------------------------------------------------------- geometry oracle (ring, split, relax)
GEO = {"RING": 20, "SUBRING": 21, "CONCAVE": 22, "NONPLANAR": 23, "RELAX": 24}

def geo_case(label, op, mesh, sel=(), edges=(), d=0.0, count=0, ip=0, prm=(), throws=False, build=None):
    P, F = mesh
    c = {"label": label, "op": GEO[op], "P": P, "F": F, "sel": list(sel), "edges": [list(e) for e in edges], "d": d, "vec": (0.0, 0.0, 0.0),
         "count": count, "ip": ip, "prm": list(prm), "throws": throws, "tol": GTOL}
    if not throws:
        P2, F2 = build()
        c["exp"] = G.expect_of(P2, F2, True)
    return c

def ring_of(P, F, start):
    """edge ring of the quads crossed by `start` (p, q): returns [(face, in_edge, out_edge)] with every edge directed from the start side"""
    where = {}
    for i, f in enumerate(F):
        for k in range(len(f)):
            where.setdefault(frozenset((f[k], f[(k + 1) % len(f)])), []).append(i)
    def opposite(f, e):
        p, q = e
        assert len(f) == 4, "ring meets a triangle"
        # the other two corners: x is the one that shares a quad edge with p
        rest = [v for v in f if v not in (p, q)]
        nxt = {f[k]: f[(k + 1) % 4] for k in range(4)}
        prv = {f[k]: f[(k - 1) % 4] for k in range(4)}
        x = [v for v in rest if nxt[v] == p or prv[v] == p][0]
        y = [v for v in rest if v != x][0]
        return (x, y)
    ring, seen = [], set()
    key = frozenset(start)
    assert key in where
    for first in where[key]:
        if first in seen:
            continue
        cur, face = start, first
        while True:
            assert face not in seen
            seen.add(face)
            nxt = opposite(F[face], cur)
            ring.append((face, cur, nxt))
            if frozenset(nxt) == key:
                assert nxt == start
                break
            fs = where[frozenset(nxt)]
            if len(fs) == 1:
                break
            face = fs[0] if fs[1] == face else fs[1]
            cur = nxt
    return ring

def op_ring(P, F, start, fractions):
    P2, made = [tuple(p) for p in P], {}
    ring = ring_of(P, F, tuple(start))
    def levels(e):
        if e not in made:
            ids = [e[0]]
            for t in fractions:
                P2.append(add(P[e[0]], mul(sub(P[e[1]], P[e[0]]), t)))
                ids.append(len(P2) - 1)
            ids.append(e[1])
            made[e] = ids
        return made[e]
    repl = {}
    for face, e_in, e_out in ring:
        a, b = levels(e_in), levels(e_out)
        ref = face_vec_area(P, F[face])
        pieces = []
        for k in range(len(a) - 1):
            q = [a[k], a[k + 1], b[k + 1], b[k]]
            if dot(face_vec_area(P2, q), ref) < 0.0:   # the winding of the original face decides the order
                q = q[::-1]
            pieces.append(q)
        repl[face] = pieces
    F2 = []
    for i, f in enumerate(F):
        F2 += repl[i] if i in repl else [list(f)]
    return P2, F2

def check_reflex(P, f, r):
    """independent criterion for a reflex corner r of a quad: the other diagonal (from corner r+1 to r+3) does not separate corner r from
    corner r+2 (the quad is not convex), and corner r is the one nearer to that diagonal's line"""
    a, b, c, d = P[f[r]], P[f[(r + 1) % 4]], P[f[(r + 2) % 4]], P[f[(r + 3) % 4]]
    n = face_vec_area(P, f)
    s1 = dot(cross(sub(d, b), sub(a, b)), n)
    s2 = dot(cross(sub(d, b), sub(c, b)), n)
    assert s1 * s2 > 0.0
    assert abs(s1) < abs(s2)

def op_concave(P, F, sel, tol, check=True):
    out = []
    for i, f in enumerate(F):
        reflex = -1
        if i in sel and len(f) == 4:
            n = face_unit(P, f)
            for k in range(4):
                e1 = sub(P[f[k]], P[f[(k - 1) % 4]])
                e2 = sub(P[f[(k + 1) % 4]], P[f[k]])
                sc = norm(e1) * norm(e2)
                if sc > 0.0 and dot(cross(e1, e2), n) / sc < -tol:
                    reflex = k
                    if check:
                        check_reflex(P, f, k)
                    break
        if reflex < 0:
            out.append(list(f))
        else:
            r = reflex
            out += [[f[r], f[(r + 1) % 4], f[(r + 2) % 4]], [f[r], f[(r + 2) % 4], f[(r + 3) % 4]]]
    return P, out

def tri_angle_deg(P, f):
    n1 = unit0(cross(sub(P[f[1]], P[f[0]]), sub(P[f[2]], P[f[0]])))
    n2 = unit0(cross(sub(P[f[2]], P[f[0]]), sub(P[f[3]], P[f[0]])))
    return math.degrees(math.acos(max(-1.0, min(1.0, dot(n1, n2)))))

def has_normals(P, f):
    return norm(cross(sub(P[f[1]], P[f[0]]), sub(P[f[2]], P[f[0]]))) > 0.0 and norm(cross(sub(P[f[2]], P[f[0]]), sub(P[f[3]], P[f[0]]))) > 0.0

def op_nonplanar(P, F, sel, limit):
    out = []
    for i, f in enumerate(F):
        if i in sel and len(f) == 4 and has_normals(P, f) and tri_angle_deg(P, f) > limit:
            out += [[f[0], f[1], f[2]], [f[0], f[2], f[3]]]
        else:
            out.append(list(f))
    return P, out

def op_relax(P, F, loop, closed, factor):
    pts = [P[v] for v in loop]
    if closed:
        pts = pts + [pts[0]]
    segs = [norm(sub(pts[i + 1], pts[i])) for i in range(len(pts) - 1)]
    total = sum(segs)
    n = len(loop)
    spans = n if closed else n - 1
    def at(s):   # the point at arc length s of the original polyline
        run = 0.0
        for i, ln in enumerate(segs):
            if s <= run + ln or i == len(segs) - 1:
                t = (s - run) / ln if ln > 0.0 else 0.0
                return add(pts[i], mul(sub(pts[i + 1], pts[i]), t))
            run += ln
    P2 = list(P)
    for i in range(1, n if closed else n - 1):
        goal = at(total * i / spans)
        old = P[loop[i]]
        P2[loop[i]] = add(old, mul(sub(goal, old), factor))
    return P2, F

# ---------------------------------------------------------------- the geometry cases
def ring_cases():
    cb = G.cube()
    out = []
    return out

def fan(points, centre):
    n = len(points)
    return list(points) + [centre], [[n, i, (i + 1) % n] for i in range(n)]

def mobius():
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (3.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0), (2.0, 1.0, 0.0), (3.0, 1.0, 0.0)]
    # bottoms 0..3, tops 4..7; the last quad closes the band with the rails exchanged
    return P, [[0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 4, 0, 7]]

def three_on_an_edge():
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, -1.0, 0.0), (0.0, -1.0, 0.0), (1.0, 0.0, 1.0), (0.0, 0.0, 1.0)]
    return P, [[0, 1, 2, 3], [1, 0, 5, 4], [0, 1, 6, 7]]   # three quads share the edge 0-1

def ring_with_a_busy_edge():
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0), (2.0, 1.0, 0.0), (2.0, 0.0, 1.0), (2.0, 1.0, 1.0), (2.0, 0.0, -1.0), (2.0, 1.0, -1.0)]
    return P, [[0, 1, 4, 3], [1, 2, 5, 4], [2, 6, 7, 5], [5, 9, 8, 2]]   # the edge 2-5 has three faces

def sheet_with_end_triangle():
    P = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0), (2.0, 1.0, 0.0), (3.0, 0.5, 0.0)]
    return P, [[0, 1, 4, 3], [1, 2, 5, 4], [2, 6, 5]]

def ring_row_cases(sub_ring):
    cb, g32, g22, g33 = G.cube(), G.grid(3, 2), G.grid(2, 2), G.grid(3, 3)
    cases = []
    def add_case(label, mesh, start, arg, throws=False):
        P, F = mesh
        if sub_ring:
            cases.append(geo_case(label, "SUBRING", mesh, edges=[start], count=arg, throws=throws,
                                  build=None if throws else (lambda: op_ring(P, F, start, [k / (arg + 1.0) for k in range(1, arg + 1)]))))
        else:
            cases.append(geo_case(label, "RING", mesh, edges=[start], d=arg, throws=throws,
                                  build=None if throws else (lambda: op_ring(P, F, start, [arg]))))
    if sub_ring:
        add_case("cube ring around x, 1 cut", cb, (0, 1), 1)
        add_case("cube ring around x, 2 cuts from the far end", cb, (1, 0), 2)
        add_case("cube ring around z, 3 cuts", cb, (0, 4), 3)
        add_case("3x2 sheet row ring, 2 cuts", g32, (1, 5), 2)
        add_case("3x2 sheet column ring, 1 cut", g32, (4, 5), 1)
        add_case("2x2 sheet, 4 cuts", g22, (1, 4), 4)
        add_case("3x3 sheet inner row, 1 cut (neighbours stay)", g33, (5, 9), 1)
        add_case("cuts = 0", g22, (1, 4), 0, throws=True)
        add_case("cuts negative", g22, (1, 4), -2, throws=True)
        add_case("start edge not in the mesh", g22, (0, 8), 1, throws=True)
        add_case("start vertex out of range", g22, (0, 99), 1, throws=True)
        add_case("ring meets a triangle", sheet_with_end_triangle(), (1, 4), 1, throws=True)
        add_case("ring closes with a twist", mobius(), (0, 4), 1, throws=True)
        add_case("edge used by three faces", three_on_an_edge(), (0, 1), 1, throws=True)
        add_case("a later edge of the ring used by three faces", ring_with_a_busy_edge(), (1, 4), 1, throws=True)
    else:
        add_case("cube, middle cut", cb, (0, 1), 0.5)
        add_case("cube, cut a quarter from vertex 0", cb, (0, 1), 0.25)
        add_case("cube, same edge given the other way round", cb, (1, 0), 0.25)
        add_case("cube ring around y, three quarters", cb, (0, 2), 0.75)
        add_case("3x2 sheet row ring, a third", g32, (1, 5), 1.0 / 3.0)
        add_case("3x2 sheet row ring from the top", g32, (5, 1), 1.0 / 3.0)
        add_case("3x3 sheet inner column, middle (neighbours stay)", g33, (5, 6), 0.5)
        add_case("fraction 0", g22, (1, 4), 0.0, throws=True)
        add_case("fraction 1", g22, (1, 4), 1.0, throws=True)
        add_case("fraction above 1", g22, (1, 4), 1.5, throws=True)
        add_case("fraction negative", g22, (1, 4), -0.25, throws=True)
        add_case("start edge not in the mesh", g22, (0, 8), 0.5, throws=True)
        add_case("ring meets a triangle", sheet_with_end_triangle(), (1, 4), 0.5, throws=True)
    return cases

def sanity_rings():
    # closed-form counts: a closed ring of m quads cut c times adds m*c vertices, 2*m*c edges and m*c faces
    for c in (1, 2, 3):
        P, F = G.cube()
        P2, F2 = op_ring(P, F, (0, 1), [k / (c + 1.0) for k in range(1, c + 1)])
        e = G.expect_of(P2, F2, False)
        assert (e["V"], e["E"], e["F"]) == (8 + 4 * c, 12 + 8 * c, 6 + 4 * c), c
        assert abs(e["volume"] - 8.0) < 1e-9 and e["closed"]
    # an open ring of m quads between two boundary edges: m+1 crossed edges, each cut c times
    P, F = G.grid(3, 2)
    P2, F2 = op_ring(P, F, (1, 5), [0.5])
    e = G.expect_of(P2, F2, False)
    assert (e["V"], e["E"], e["F"]) == (16, 24, 9)
    assert abs(e["area"] - 6.0) < 1e-9
    assert e["V"] - e["E"] + e["F"] == 1   # a disc stays a disc

def concave_row_cases():
    arrow = [(0.0, -2.0, 0.0), (4.0, 0.0, 0.0), (0.0, 2.0, 0.0), (1.0, 0.0, 0.0)]
    cases = []
    def tilt(pts, ang):
        ca, sa = math.cos(ang), math.sin(ang)
        return [(p[0], p[1] * ca - p[2] * sa, p[1] * sa + p[2] * ca) for p in pts]
    def mk(label, pts, faces_list, sel, prm=(), throws=False, tol=1e-6, check=True):
        mesh = (pts, faces_list)
        cases.append(geo_case(label, "CONCAVE", mesh, sel=sel, prm=prm, throws=throws,
                              build=None if throws else (lambda: op_concave(pts, faces_list, set(sel), tol, check))))
    for shift in range(4):
        pts = [arrow[(i + shift) % 4] for i in range(4)]
        mk("arrowhead quad, reflex corner at index %d" % ((3 - shift) % 4), pts, [[0, 1, 2, 3]], [0])
    mk("arrowhead quad wound clockwise", arrow[::-1], [[0, 1, 2, 3]], [0])
    mk("arrowhead quad turned about the x axis", tilt(arrow, 0.7), [[0, 1, 2, 3]], [0])
    mk("convex kite", [(0.0, -2.0, 0.0), (4.0, 0.0, 0.0), (0.0, 2.0, 0.0), (-1.0, 0.0, 0.0)], [[0, 1, 2, 3]], [0])
    mk("unit square", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2, 3]], [0])
    mk("straight corner (180 degrees) is not reflex", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0])
    mk("slightly concave (sine of the turn 2e-4)", [(0.0, 0.0, 0.0), (1.0, 1e-4, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0])
    mk("nearly straight (2e-8) kept with the default tolerance", [(0.0, 0.0, 0.0), (1.0, 1e-8, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0])
    mk("nearly straight (2e-8) split with tolerance 1e-9", [(0.0, 0.0, 0.0), (1.0, 1e-8, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0], prm=[1e-9], tol=1e-9)
    mk("nearly straight (2e-8) split with tolerance 0", [(0.0, 0.0, 0.0), (1.0, 1e-8, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0], prm=[0.0], tol=0.0)
    mk("slightly concave (2e-4) kept with tolerance 1e-3", [(0.0, 0.0, 0.0), (1.0, 1e-4, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0], prm=[1e-3], tol=1e-3)
    mk("straight corner kept even with tolerance 0", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0)], [[0, 1, 2, 3]], [0], prm=[0.0], tol=0.0)
    for y, what in ((-0.0125, "turn sine 0.05 splits at tolerance 0.01"), (-0.0012, "turn sine 0.005 is kept at tolerance 0.01")):
        mk("unequal edge lengths (4 and 0.25), " + what, [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (4.25, y, 0.0), (2.0, 3.0, 0.0)], [[0, 1, 2, 3]], [0], prm=[0.01], tol=0.01)
    # boundary of the tolerance: a quad whose only reflex corner (index 1) has a turning sine of ratio * tolerance, with edge lengths
    # first and second at that corner; the ratio is checked on the corners as the mesh stores them (single precision)
    def f32(x):
        return struct.unpack("f", struct.pack("f", x))[0]
    def edge_case(tol, first, second, ratio, tag):
        s = ratio * tol
        pts = [(0.0, 0.0, 0.0), (first, 0.0, 0.0), (first + second * math.sqrt(1.0 - s * s), -second * s, 0.0), (first * 0.5, 2.0 * first, 0.0)]
        q = [tuple(f32(c) for c in p) for p in pts]
        e1, e2 = sub(q[1], q[0]), sub(q[2], q[1])
        got = -G.cross(e1, e2)[2] / (norm(e1) * norm(e2))
        assert abs(got / tol - ratio) < 2e-5, (tag, got / tol, ratio)
        want = ratio > 1.0
        mk("edge lengths %g and %g, turn sine %g times the tolerance %g, %s" % (first, second, ratio, tol, "split" if want else "kept"),
           pts, [[0, 1, 2, 3]], [0], prm=[tol], tol=tol)
        assert len(cases[-1]["exp"]["faces"]) == (2 if want else 1), (tol, ratio)
    for tol, first, second in ((0.01, 4.0, 0.25), (0.2, 3.0, 0.8), (0.0015, 2.0, 1.5)):
        for ratio in (0.999, 0.9995, 1.0005, 1.001):
            edge_case(tol, first, second, ratio, (tol, ratio))
    cross = [(0.0, 0.0, 0.0), (4.0, 2.0, 0.0), (4.0, 0.0, 0.0), (0.0, 3.0, 0.0)]   # self-crossing quad with reflex corners at index 1 and 2
    mk("self-crossing quad, first reflex corner is index 1", cross, [[0, 1, 2, 3]], [0], check=False)
    mk("self-crossing quad turned so that the first reflex corner is index 0", cross[1:] + cross[:1], [[0, 1, 2, 3]], [0], check=False)
    two = [(0.0, -2.0, 0.0), (4.0, 0.0, 0.0), (0.0, 2.0, 0.0), (1.0, 0.0, 0.0), (5.0, -2.0, 0.0), (9.0, 0.0, 0.0), (5.0, 2.0, 0.0), (6.0, 0.0, 0.0)]
    mk("two arrowheads, only the second listed", two, [[0, 1, 2, 3], [4, 5, 6, 7]], [1])
    mk("two arrowheads, both listed, one listed twice", two, [[0, 1, 2, 3], [4, 5, 6, 7]], [0, 1, 1])
    mk("two arrowheads, none listed", two, [[0, 1, 2, 3], [4, 5, 6, 7]], [])
    mk("triangle listed", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], [0])
    mk("face index out of range", arrow, [[0, 1, 2, 3]], [1], throws=True)
    mk("negative face index", arrow, [[0, 1, 2, 3]], [-1], throws=True)
    mk("negative tolerance", arrow, [[0, 1, 2, 3]], [0], prm=[-1e-3], throws=True)
    return cases

def nonplanar_row_cases():
    cases = []
    def mk(label, pts, sel, limit, throws=False, faces_list=None):
        F = faces_list if faces_list is not None else [[0, 1, 2, 3]]
        cases.append(geo_case(label, "NONPLANAR", (pts, F), sel=sel, d=limit, throws=throws,
                              build=None if throws else (lambda: op_nonplanar(pts, F, set(sel), limit))))
    def skew(h):
        return [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, h)]
    a1 = math.degrees(math.atan(math.sqrt(2.0)))          # the corner (0,1,1) lifted by 1: normals 54.7356 degrees apart
    assert abs(tri_angle_deg(skew(1.0), [0, 1, 2, 3]) - a1) < 1e-9
    mk("lifted corner 1, limit 0.1 percent below its angle", skew(1.0), [0], a1 * 0.999)
    mk("lifted corner 1, limit 0.1 percent above its angle", skew(1.0), [0], a1 * 1.001)
    mk("lifted corner 1, limit 5", skew(1.0), [0], 5.0)
    a2 = math.degrees(math.atan(0.25 * math.sqrt(2.0)))
    assert abs(tri_angle_deg(skew(0.25), [0, 1, 2, 3]) - a2) < 1e-9
    mk("lifted corner 0.25, limit 0.1 percent below", skew(0.25), [0], a2 * 0.999)
    mk("lifted corner 0.25, limit 0.1 percent above", skew(0.25), [0], a2 * 1.001)
    def moved(pts, shift):
        return [(p[0] + shift[0], p[1] + shift[1], p[2] + shift[2]) for p in pts]
    mk("lifted corner 1 moved away from the origin, limit below", moved(skew(1.0), (5.0, -3.0, 2.0)), [0], a1 * 0.999)
    mk("lifted corner 1 moved away from the origin, limit above", moved(skew(1.0), (5.0, -3.0, 2.0)), [0], a1 * 1.001)
    turned = [(p[2], p[0], p[1]) for p in moved(skew(1.0), (0.0, 0.0, 0.0))]
    mk("lifted corner 1 with axes permuted and shifted, limit below", moved(turned, (-2.0, 4.0, 1.0)), [0], a1 * 0.999)
    mk("lifted corner 1 with axes permuted and shifted, limit above", moved(turned, (-2.0, 4.0, 1.0)), [0], a1 * 1.001)
    mk("flat square, limit 0", skew(0.0), [0], 0.0)
    mk("flat square, limit 5", skew(0.0), [0], 5.0)
    mk("slightly lifted corner 0.001, limit 0", skew(0.001), [0], 0.0)
    fold = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (1.0, -1.0, 0.0)]
    mk("fully folded quad (normals opposite), limit 180", fold, [0], 180.0)
    mk("fully folded quad (normals opposite), limit 179.9", fold, [0], 179.9)
    right = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 1.0, 1.0)]
    mk("right-angle fold, limit 89.9", right, [0], 89.9)
    mk("right-angle fold, limit 90.1", right, [0], 90.1)
    two = skew(1.0) + [(p[0] + 3.0, p[1], p[2]) for p in skew(1.0)]
    mk("two lifted quads, only the second listed", two, [1], 5.0, faces_list=[[0, 1, 2, 3], [4, 5, 6, 7]])
    mk("two lifted quads, both listed (one twice)", two, [0, 1, 0], 5.0, faces_list=[[0, 1, 2, 3], [4, 5, 6, 7]])
    mk("triangle listed", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [0], 0.0, faces_list=[[0, 1, 2]])
    mk("degenerate quad (three corners on a line) listed", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 1.0)], [0], 0.0)
    mk("limit negative", skew(1.0), [0], -1.0, throws=True)
    mk("limit above 180", skew(1.0), [0], 180.5, throws=True)
    mk("face index out of range", skew(1.0), [1], 5.0, throws=True)
    mk("negative face index", skew(1.0), [-1], 5.0, throws=True)
    mk("face index out of range after a valid one", skew(1.0), [0, 1], 5.0, throws=True)
    return cases

def relax_row_cases():
    cases = []
    def strip(xs, ys):
        n = len(xs)
        P = [(x, y, 0.0) for x, y in zip(xs, ys)] + [(x, y - 1.0, 0.0) for x, y in zip(xs, ys)]
        F = [[n + i, n + i + 1, i + 1, i] for i in range(n - 1)]
        return P, F
    def mk(label, mesh, loop, closed, factor, throws=False):
        P, F = mesh
        cases.append(geo_case(label, "RELAX", mesh, sel=loop, ip=1 if closed else 0, d=factor, throws=throws,
                              build=None if throws else (lambda: op_relax(P, F, loop, closed, factor))))
    uneven = strip([0.0, 1.0, 1.5, 4.0, 6.0], [3.0] * 5)
    mk("straight open loop of 5, uneven spacing", uneven, [0, 1, 2, 3, 4], False, 1.0)
    mk("straight open loop, half way", uneven, [0, 1, 2, 3, 4], False, 0.5)
    mk("straight open loop, factor 0", uneven, [0, 1, 2, 3, 4], False, 0.0)
    mk("straight open loop listed backwards", uneven, [4, 3, 2, 1, 0], False, 1.0)
    bent = strip([0.0, 1.0, 2.0, 2.0, 2.0], [0.0, 0.0, 0.0, 3.0, 4.0])
    mk("L-shaped open loop of 5", bent, [0, 1, 2, 3, 4], False, 1.0)
    mk("L-shaped open loop, quarter way", bent, [0, 1, 2, 3, 4], False, 0.25)
    mk("two-vertex loop stays", uneven, [1, 2], False, 1.0)
    mk("open loop of 3 inside a longer strip", uneven, [1, 3, 4], False, 1.0)
    ring = [(2.0, 0.0, 0.0), (3.0, 0.0, 0.0), (3.0, 3.0, 0.0), (1.0, 3.0, 0.0), (0.0, 1.0, 0.0), (0.5, 0.0, 0.0)]
    mk("closed loop of 6, irregular", fan(ring, (1.5, 1.5, 0.0)), [0, 1, 2, 3, 4, 5], True, 1.0)
    mk("closed loop of 6, irregular, third way", fan(ring, (1.5, 1.5, 0.0)), [0, 1, 2, 3, 4, 5], True, 1.0 / 3.0)
    mk("closed loop starting at vertex 2", fan(ring, (1.5, 1.5, 0.0)), [2, 3, 4, 5, 0, 1], True, 1.0)
    sq = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0), (0.0, 2.0, 0.0)]
    mk("closed square loop with evenly spaced corners stays", fan(sq, (1.0, 1.0, 0.0)), [0, 1, 2, 3], True, 1.0)
    mk("closed triangle loop", fan([(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (0.0, 3.0, 0.0)], (1.0, 1.0, 0.0)), [0, 1, 2], True, 1.0)
    twin = strip([0.0, 0.0, 2.0, 3.0, 7.0], [3.0] * 5)
    mk("open loop whose first two vertices coincide", twin, [0, 1, 2, 3, 4], False, 1.0)
    mk("factor above 1", uneven, [0, 1, 2], False, 1.5, throws=True)
    mk("factor negative", uneven, [0, 1, 2], False, -0.5, throws=True)
    mk("repeated vertex", uneven, [0, 1, 1, 2], False, 1.0, throws=True)
    mk("vertex out of range", uneven, [0, 1, 99], False, 1.0, throws=True)
    mk("negative vertex", uneven, [-1, 1, 2], False, 1.0, throws=True)
    mk("vertex id equal to the vertex count", uneven, [0, 1, len(uneven[0])], False, 1.0, throws=True)
    mk("closed loop with a vertex id equal to the vertex count", uneven, [0, 1, 2, len(uneven[0])], True, 1.0, throws=True)
    mk("open loop of one vertex", uneven, [1], False, 1.0, throws=True)
    mk("closed loop of two vertices", uneven, [1, 2], True, 1.0, throws=True)
    flatpts = [(1.0, 1.0, 1.0)] * 3 + [(2.0, 2.0, 2.0)]
    mk("loop of zero length", (flatpts, [[0, 1, 2]]), [0, 1, 2], False, 1.0, throws=True)
    return cases

# ---------------------------------------------------------------- the normals cases
def norm_cases(kind):
    cb, bx, tt, fn, sq = G.cube(), box(1.0, 2.0, 3.0), tet3(), fin(), sheet_with_flat_triangle()
    mf, m2 = mixed_fan(), mixed_two()
    cases = []
    def smooth_mixed(F, picks):
        return [1 if i in picks else 0 for i in range(len(F))]
    if kind == "shade_sel":
        allsm = lambda m: [1] * len(m[1])
        cases += [norm_case("cube all smooth, faces 0 and 3 flat", 0, cb, sel=[0, 3], flags=allsm(cb)),
                  norm_case("cube all smooth, nothing listed", 0, cb, sel=[], flags=allsm(cb)),
                  norm_case("cube all smooth, every face listed", 0, cb, sel=[0, 1, 2, 3, 4, 5], flags=allsm(cb)),
                  norm_case("cube, flag already flat listed", 0, cb, sel=[1, 2], flags=[1, 0, 1, 1, 0, 1]),
                  norm_case("cube, one id twice", 0, cb, sel=[4, 4], flags=allsm(cb)),
                  norm_case("box 1x2x3, face 5 flat, corners by area", 0, bx, sel=[5], flags=allsm(bx), weight=0),
                  norm_case("box 1x2x3, face 5 flat, corners by angle", 0, bx, sel=[5], flags=allsm(bx), weight=1),
                  norm_case("tetrahedron with unequal faces, face 3 flat, corners equal weights", 0, tt, sel=[3], flags=[1, 1, 1, 1], weight=2),
                  norm_case("quad and two triangles at vertex 0, quad flat, by area", 0, mf, sel=[0], flags=[1, 1, 1], weight=0),
                  norm_case("quad and two triangles at vertex 0, quad flat, by angle", 0, mf, sel=[0], flags=[1, 1, 1], weight=1),
                  norm_case("quad and two triangles at vertex 0, one triangle flat, by area", 0, mf, sel=[1], flags=[1, 1, 1], weight=0),
                  norm_case("quad and two triangles at vertex 0, one triangle flat, by angle", 0, mf, sel=[1], flags=[1, 1, 1], weight=1),
                  norm_case("quad and two triangles at vertex 0, one triangle flat, equal weights", 0, mf, sel=[1], flags=[1, 1, 1], weight=2),
                  norm_case("fan of two non-planar quads and two triangles, one quad flat, by area", 0, m2, sel=[3], flags=[1, 1, 1, 1], weight=0),
                  norm_case("fan of two non-planar quads and two triangles, one triangle flat, by angle", 0, m2, sel=[2], flags=[1, 1, 1, 1], weight=1),
                  norm_case("flag list too short", 0, cb, sel=[0], flags=[1, 1], throws=True),
                  norm_case("flag list too long", 0, cb, sel=[0], flags=[1] * 7, throws=True),
                  norm_case("ShadeFlatFaces alone, one flag too few, face in range", 7, cb, sel=[0], flags=[1] * 5, throws=True),
                  norm_case("ShadeFlatFaces alone, one flag too many, face in range", 7, cb, sel=[0], flags=[1] * 7, throws=True),
                  norm_case("ShadeFlatFaces alone, no flags, nothing listed", 7, cb, sel=[], flags=[], throws=True),
                  norm_case("ShadeFlatFaces alone, a flag list twice as long, nothing listed", 7, cb, sel=[], flags=[1] * 12, throws=True),
                  norm_case("face index out of range", 0, cb, sel=[6], flags=allsm(cb), throws=True),
                  norm_case("negative face index", 0, cb, sel=[-1], flags=allsm(cb), throws=True)]
    elif kind == "shade_all":
        cases += [norm_case("cube", 1, cb), norm_case("box 1x2x3", 1, bx, weight=1), norm_case("tetrahedron", 1, tt),
                  norm_case("two triangles facing opposite ways", 1, fn), norm_case("square with a zero-area triangle", 1, sq),
                  norm_case("2x1 sheet", 1, two_row_sheet())]
    elif kind == "shaded":
        allsm = lambda m: [1] * len(m[1])
        cases += [norm_case("cube all flat", 2, cb, flags=[0] * 6),
                  norm_case("cube all smooth, by area", 2, cb, flags=allsm(cb), weight=0),
                  norm_case("box 1x2x3 all smooth, by area", 2, bx, flags=allsm(bx), weight=0),
                  norm_case("box 1x2x3 all smooth, by angle", 2, bx, flags=allsm(bx), weight=1),
                  norm_case("box 1x2x3 all smooth, equal weights", 2, bx, flags=allsm(bx), weight=2),
                  norm_case("tetrahedron 3x2x1 all smooth, by area", 2, tt, flags=[1, 1, 1, 1], weight=0),
                  norm_case("tetrahedron 3x2x1 all smooth, by angle", 2, tt, flags=[1, 1, 1, 1], weight=1),
                  norm_case("tetrahedron 3x2x1 all smooth, equal weights", 2, tt, flags=[1, 1, 1, 1], weight=2),
                  norm_case("cube, only the top face smooth", 2, cb, flags=[0, 0, 0, 0, 0, 1], weight=0),
                  norm_case("cube, top and one side smooth, by area", 2, cb, flags=[0, 1, 0, 0, 0, 1], weight=0),
                  norm_case("box, three faces at a corner smooth, by angle", 2, bx, flags=[1, 1, 0, 1, 0, 0], weight=1),
                  norm_case("opposite triangles at one vertex cancel, by area", 2, fn, flags=[1, 1], weight=0),
                  norm_case("opposite triangles at one vertex cancel, equal weights", 2, fn, flags=[1, 1], weight=2),
                  norm_case("opposite triangles at one vertex cancel, by angle", 2, fn, flags=[1, 1], weight=1),
                  norm_case("square plus a zero-area triangle, all smooth", 2, sq, flags=[1, 1], weight=0),
                  norm_case("quad and two triangles at vertex 0, all smooth, by area", 2, mf, flags=[1, 1, 1], weight=0),
                  norm_case("quad and two triangles at vertex 0, all smooth, by angle", 2, mf, flags=[1, 1, 1], weight=1),
                  norm_case("quad and two triangles at vertex 0, all smooth, equal weights", 2, mf, flags=[1, 1, 1], weight=2),
                  norm_case("quad and two triangles at vertex 0, quad and one triangle smooth, by area", 2, mf, flags=[1, 0, 1], weight=0),
                  norm_case("quad and two triangles at vertex 0, quad and one triangle smooth, by angle", 2, mf, flags=[1, 0, 1], weight=1),
                  norm_case("quad and two triangles at vertex 0, the two triangles smooth, by area", 2, mf, flags=[0, 1, 1], weight=0),
                  norm_case("fan of two non-planar quads and two triangles, all smooth, by area", 2, m2, flags=[1, 1, 1, 1], weight=0),
                  norm_case("fan of two non-planar quads and two triangles, all smooth, by angle", 2, m2, flags=[1, 1, 1, 1], weight=1),
                  norm_case("fan of two non-planar quads and two triangles, all smooth, equal weights", 2, m2, flags=[1, 1, 1, 1], weight=2),
                  norm_case("fan of two non-planar quads and two triangles, three smooth, by area", 2, m2, flags=[1, 0, 1, 1], weight=0),
                  norm_case("flag list too short", 2, cb, flags=[1], throws=True),
                  norm_case("flag list too long", 2, cb, flags=[1] * 9, throws=True)]
    elif kind == "split":
        cases += [norm_case("cube smooth normals, faces 1 and 4 split", 3, cb, sel=[1, 4], cur=smooth_cur(cb)),
                  norm_case("cube smooth normals, nothing listed", 3, cb, sel=[], cur=smooth_cur(cb)),
                  norm_case("cube smooth normals, every face split", 3, cb, sel=list(range(6)), cur=smooth_cur(cb)),
                  norm_case("box 1x2x3 by angle, face 2 split twice listed", 3, bx, sel=[2, 2], cur=smooth_cur(bx, 1)),
                  norm_case("tetrahedron, face 0 split", 3, tt, sel=[0], cur=smooth_cur(tt, 0)),
                  norm_case("zero-area triangle split gets the zero vector", 3, sq, sel=[1], cur=smooth_cur(sq, 0)),
                  norm_case("face index out of range", 3, cb, sel=[6], cur=smooth_cur(cb), throws=True),
                  norm_case("negative face index", 3, cb, sel=[-1], cur=smooth_cur(cb), throws=True),
                  norm_case("current table with too few faces", 3, cb, sel=[0], cur=smooth_cur(cb)[:5], throws=True),
                  norm_case("current table with a wrong corner count", 3, cb, sel=[0], cur=[r[:3] if i == 2 else r for i, r in enumerate(smooth_cur(cb))], throws=True)]
        cases += [norm_case("current table " + lab, 3, cb, sel=[0], cur=tab, throws=True) for lab, tab in bad_tables(smooth_cur(cb))]
    elif kind == "average":
        cases += [norm_case("box 1x2x3 flat normals, corner 0 by area", 4, bx, sel=[0], cur=flat_cur(bx), weight=0),
                  norm_case("box 1x2x3 flat normals, corners 0 and 7 by area", 4, bx, sel=[0, 7], cur=flat_cur(bx), weight=0),
                  norm_case("box 1x2x3 flat normals, corner 3 by angle", 4, bx, sel=[3], cur=flat_cur(bx), weight=1),
                  norm_case("box 1x2x3 flat normals, corner 5 equal weights", 4, bx, sel=[5], cur=flat_cur(bx), weight=2),
                  norm_case("cube flat normals, every vertex by area", 4, cb, sel=list(range(8)), cur=flat_cur(cb), weight=0),
                  norm_case("cube flat normals, nothing listed", 4, cb, sel=[], cur=flat_cur(cb), weight=0),
                  norm_case("tetrahedron flat normals, vertex 0 by area", 4, tt, sel=[0], cur=flat_cur(tt), weight=0),
                  norm_case("tetrahedron flat normals, vertex 0 by angle", 4, tt, sel=[0], cur=flat_cur(tt), weight=1),
                  norm_case("tetrahedron flat normals, vertex 0 equal weights", 4, tt, sel=[0], cur=flat_cur(tt), weight=2),
                  norm_case("quad and two triangles, flat normals, vertex 0 by area", 4, mf, sel=[0], cur=flat_cur(mf), weight=0),
                  norm_case("quad and two triangles, flat normals, vertex 0 by angle", 4, mf, sel=[0], cur=flat_cur(mf), weight=1),
                  norm_case("quad and two triangles, flat normals, vertex 0 equal weights", 4, mf, sel=[0], cur=flat_cur(mf), weight=2),
                  norm_case("quad and two triangles, flat normals, vertices 0, 3 and 4 by area", 4, mf, sel=[0, 3, 4], cur=flat_cur(mf), weight=0),
                  norm_case("quad and two triangles, flat normals, vertices 1 and 3 by angle", 4, mf, sel=[1, 3], cur=flat_cur(mf), weight=1),
                  norm_case("fan of two non-planar quads and two triangles, vertex 0 by area", 4, m2, sel=[0], cur=flat_cur(m2), weight=0),
                  norm_case("fan of two non-planar quads and two triangles, vertex 0 by angle", 4, m2, sel=[0], cur=flat_cur(m2), weight=1),
                  norm_case("fan of two non-planar quads and two triangles, vertices 0 and 2 equal weights", 4, m2, sel=[0, 2], cur=flat_cur(m2), weight=2),
                  norm_case("vertex listed twice", 4, bx, sel=[2, 2], cur=flat_cur(bx), weight=0),
                  norm_case("cancelling faces keep the current normals", 4, fn, sel=[0], cur=flat_cur(fn), weight=0),
                  norm_case("a cancelling vertex listed before a normal one", 4, ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (2.0, 2.0, 2.0)], [[0, 1, 2], [0, 3, 4], [1, 2, 5]]), sel=[0, 1], cur=flat_cur(([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (2.0, 2.0, 2.0)], [[0, 1, 2], [0, 3, 4], [1, 2, 5]])), weight=0),
                  norm_case("vertex index out of range", 4, cb, sel=[8], cur=flat_cur(cb), throws=True),
                  norm_case("negative vertex index", 4, cb, sel=[-1], cur=flat_cur(cb), throws=True),
                  norm_case("current table with too few faces", 4, cb, sel=[0], cur=flat_cur(cb)[:4], throws=True)]
        cases += [norm_case("current table " + lab, 4, cb, sel=[0], cur=tab, throws=True) for lab, tab in bad_tables(flat_cur(cb))]
    elif kind == "merge":
        cur = [[(0.0, 0.0, 2.0)] * 4, [(2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [(0.0, 0.0, 1.0)] * 4,
               [(0.0, 0.0, 1.0)] * 4, [(0.0, 0.0, 1.0)] * 4, [(0.0, 0.0, 1.0)] * 4]
        cases += [norm_case("cube with unequal custom normals, vertex 0", 5, cb, sel=[0], cur=cur),
                  norm_case("cube with unequal custom normals, vertices 0 and 1", 5, cb, sel=[0, 1], cur=cur),
                  norm_case("cube, nothing listed", 5, cb, sel=[], cur=cur),
                  norm_case("cube, vertex listed twice", 5, cb, sel=[1, 1], cur=cur),
                  norm_case("cube flat normals, every vertex", 5, cb, sel=list(range(8)), cur=flat_cur(cb)),
                  norm_case("opposite normals cancel and are kept", 5, fn, sel=[0], cur=flat_cur(fn)),
                  norm_case("tetrahedron flat normals, vertex 3", 5, tt, sel=[3], cur=flat_cur(tt)),
                  norm_case("short normals still merge", 5, tt, sel=[0, 1], cur=[[mul(v, 0.1) for v in r] for r in flat_cur(tt)]),
                  norm_case("a cancelling vertex listed before a normal one", 5, fn2(), sel=[0, 1], cur=flat_cur(fn2())),
                  norm_case("vertex index out of range", 5, cb, sel=[8], cur=cur, throws=True),
                  norm_case("negative vertex index", 5, cb, sel=[-2], cur=cur, throws=True),
                  norm_case("current table with a wrong corner count", 5, cb, sel=[0], cur=[r[:2] if i == 0 else r for i, r in enumerate(cur)], throws=True)]
        cases += [norm_case("current table " + lab, 5, cb, sel=[0], cur=tab, throws=True) for lab, tab in bad_tables(cur)]
    else:   # smooth vectors
        g = two_row_sheet()
        vn = [(0.0, 0.0, 2.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (0.0, 3.0, 0.0), (-1.0, 0.0, 0.0)]
        tri = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]])
        isolated = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (5.0, 5.0, 5.0)], [[0, 1, 2]])
        cases += [norm_case("2x1 sheet, factor 0.5, one round", 6, g, vn=vn, factor=0.5, repeat=1),
                  norm_case("2x1 sheet, factor 0.5, two rounds", 6, g, vn=vn, factor=0.5, repeat=2),
                  norm_case("2x1 sheet, factor 1, one round", 6, g, vn=vn, factor=1.0, repeat=1),
                  norm_case("2x1 sheet, factor 0.25, three rounds", 6, g, vn=vn, factor=0.25, repeat=3),
                  norm_case("2x1 sheet, factor 0 only normalises", 6, g, vn=vn, factor=0.0, repeat=1),
                  norm_case("2x1 sheet, zero rounds returns the input as it is", 6, g, vn=vn, factor=0.5, repeat=0),
                  norm_case("cube corner normals, factor 0.5", 6, G.cube(), vn=[(S3 if i & 1 else -S3, S3 if i & 2 else -S3, S3 if i & 4 else -S3) for i in range(8)], factor=0.5, repeat=2),
                  norm_case("triangle, result zero at one vertex keeps its normal", 6, tri, vn=[(0.0, 0.0, 1.0), (0.0, 0.0, -1.0), (0.0, 0.0, -1.0)], factor=0.5, repeat=1),
                  norm_case("vertex without neighbours is left alone", 6, isolated, vn=[(0.0, 0.0, 2.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 3.0)], factor=0.5, repeat=1),
                  norm_case("unused vertex before the used ones is left alone", 6, ([(5.0, 5.0, 5.0), (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[1, 2, 3]]), vn=[(0.0, 0.0, 2.0), (0.0, 0.0, 3.0), (0.0, 4.0, 0.0), (5.0, 0.0, 0.0)], factor=0.5, repeat=1),
                  norm_case("a normal with a not-a-number z component", 6, g, vn=vn[:5] + [(0.0, 0.0, float("nan"))], factor=0.5, repeat=1, throws=True),
                  norm_case("a normal with a not-a-number y component", 6, g, vn=vn[:5] + [(0.0, float("nan"), 0.0)], factor=0.5, repeat=1, throws=True),
                  norm_case("a normal with an infinite x component", 6, g, vn=vn[:5] + [(float("inf"), 0.0, 0.0)], factor=0.5, repeat=1, throws=True),
                  norm_case("a not-a-number factor", 6, g, vn=vn, factor=float("nan"), repeat=1, throws=True),
                  norm_case("factor above 1", 6, g, vn=vn, factor=1.5, repeat=1, throws=True),
                  norm_case("factor negative", 6, g, vn=vn, factor=-0.1, repeat=1, throws=True),
                  norm_case("negative repeat", 6, g, vn=vn, factor=0.5, repeat=-1, throws=True),
                  norm_case("triangle with a repeated corner has no self neighbour", 6, ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], [[0, 0, 1]]), vn=[(0.0, 0.0, 2.0), (0.0, 1.0, 0.0)], factor=0.5, repeat=1),
                  norm_case("one normal too few", 6, g, vn=vn[:5], factor=0.5, repeat=1, throws=True),
                  norm_case("one normal too many", 6, g, vn=vn + [(0.0, 0.0, 1.0)], factor=0.5, repeat=1, throws=True)]
    return cases

def sanity_normals():
    # closed form: at a cube corner every weighting gives the unit diagonal (+-1, +-1, +-1) / sqrt 3
    P, F = G.cube()
    for w in (0, 1, 2):
        sm = shaded(P, F, [True] * 6, w)
        for i, f in enumerate(F):
            for k, v in enumerate(f):
                want = tuple((1.0 if P[v][a] > 1.0 else -1.0) * S3 for a in range(3))
                assert max(abs(sm[i][k][a] - want[a]) for a in range(3)) < 1e-12, (w, i, k)
    # box a x b x c, by area, corner at the origin: (-bc, -ac, -ab) normalised
    P, F = box(1.0, 2.0, 3.0)
    sm = shaded(P, F, [True] * 6, 0)
    want = unit0((-6.0, -3.0, -2.0))
    for i, f in enumerate(F):
        for k, v in enumerate(f):
            if v == 0:
                assert max(abs(sm[i][k][a] - want[a]) for a in range(3)) < 1e-12
    # a box has right angles everywhere, so angle weights equal equal weights
    assert shaded(P, F, [True] * 6, 1) == shaded(P, F, [True] * 6, 2) or max(abs(x[a] - y[a]) for r1, r2 in zip(shaded(P, F, [True] * 6, 1), shaded(P, F, [True] * 6, 2)) for x, y in zip(r1, r2) for a in range(3)) < 1e-12

# ---------------------------------------------------------------- per-corner values
def bad_values(mesh, v, other):
    """value tables that do not match the mesh, one defect each: one face too few, one too many, one corner fewer or more in each face"""
    out = [("with one face too few", v[:-1]), ("with one face too many", v + [other[0]]), ("with no face at all", [])]
    for i in range(len(v)):
        out.append(("with one corner fewer in face %d" % i, [r[:-1] if j == i else r for j, r in enumerate(v)]))
        out.append(("with one corner more in face %d" % i, [r + [r[0]] if j == i else r for j, r in enumerate(v)]))
    return out

def value_cases(kind):
    sheet = G.grid(2, 1)                      # two quads
    mixed = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (2.0, 0.5, 0.0)], [[0, 1, 2, 3], [1, 4, 2]])
    cube = G.cube()
    width = 2 if "uv" in kind else 4
    def vals(mesh, seed):
        return [[[round(0.015625 * (seed + 7 * i + 3 * k + 5 * c), 6) for c in range(width)] for k in range(len(f))] for i, f in enumerate(mesh[1])]
    out = []
    def mk(label, op, mesh, sel, steps=0, throws=False, values=None):
        v = values if values is not None else vals(mesh, 1)
        c = {"label": label, "op": op, "P": mesh[0], "F": mesh[1], "values": v, "sel": list(sel), "steps": steps, "throws": throws, "exp": []}
        if not throws:
            e = [[list(x) for x in r] for r in v]
            for i in set(sel):
                n = len(v[i])
                if op == 0:
                    e[i] = [list(v[i][n - 1 - k]) for k in range(n)]
                else:
                    e[i] = [list(v[i][(k + steps) % n]) for k in range(n)]
            c["exp"] = e
        out.append(c)
    if kind in ("rev_uv", "rev_col"):
        mk("2x1 sheet, first quad", 0, sheet, [0])
        mk("2x1 sheet, both quads", 0, sheet, [0, 1])
        mk("2x1 sheet, nothing listed", 0, sheet, [])
        mk("quad and triangle, the triangle", 0, mixed, [1])
        mk("quad and triangle, both", 0, mixed, [0, 1])
        mk("cube, three faces", 0, cube, [0, 2, 5])
        mk("cube, one face listed twice", 0, cube, [3, 3])
        mk("face index out of range", 0, sheet, [2], throws=True)
        mk("negative face index", 0, sheet, [-1], throws=True)
        for lab, tab in bad_values(sheet, vals(sheet, 1), vals(sheet, 2)):
            mk("values " + lab, 0, sheet, [0], throws=True, values=tab)
    else:
        mk("2x1 sheet, first quad, one step", 1, sheet, [0], 1)
        mk("2x1 sheet, both quads, one step", 1, sheet, [0, 1], 1)
        mk("2x1 sheet, one step backwards", 1, sheet, [0], -1)
        mk("2x1 sheet, two steps", 1, sheet, [1], 2)
        mk("2x1 sheet, four steps is a full turn", 1, sheet, [0], 4)
        mk("2x1 sheet, five steps equals one", 1, sheet, [0], 5)
        mk("2x1 sheet, minus five steps equals minus one", 1, sheet, [0], -5)
        mk("2x1 sheet, zero steps", 1, sheet, [0, 1], 0)
        mk("2x1 sheet, nothing listed", 1, sheet, [], 1)
        mk("quad and triangle, one step on both", 1, mixed, [0, 1], 1)
        mk("quad and triangle, two steps on the triangle", 1, mixed, [1], 2)
        mk("quad and triangle, minus one step on the triangle", 1, mixed, [1], -1)
        mk("cube, three faces, one step", 1, cube, [0, 2, 5], 1)
        mk("cube, one face listed twice rotates once", 1, cube, [3, 3], 1)
        mk("face index out of range", 1, sheet, [2], 1, throws=True)
        mk("negative face index", 1, sheet, [-1], 1, throws=True)
        for lab, tab in bad_values(sheet, vals(sheet, 1), vals(sheet, 2)):
            mk("values " + lab, 1, sheet, [0], 1, throws=True, values=tab)
    return out

# ---------------------------------------------------------------- rows
def rows():
    R = []
    N = lambda **k: k
    # (id, test, kind, op name, cases, narrowed statement, clauses [(id, text, check call)], rest, corpus)
    def add_row(rid, test, kind, op, cases, statement, clauses, rest, corpus, tol):
        R.append(dict(id=rid, test=test, kind=kind, op=op, cases=cases, statement=statement, clauses=clauses, rest=rest, corpus=corpus, tol=tol))
    norm_tol = {"class": "ABS", "threshold": "1e-9 on normal components (a 0.1 percent error in a weight is caught); flags and counts exact"}
    geo_tol = {"class": "ABS", "threshold": "1e-5 on areas, volumes, positions and face tuples (a 0.1 percent error moves a position by 1e-3 or more); counts and flags exact"}
    val_tol = {"class": "EXACT", "threshold": "values are copies of the input values, compared with equality"}
    add_row("D8-BLENDER-MESH-0054", "FamMeshImplShadeFlatSel", "norm", "ShadeFlatFaces", norm_cases("shade_sel"),
            "Shade Flat on a face selection (kernel ShadeFlatFaces, with ShadedCornerNormals for the normals that follow): every listed face becomes flat, every other face keeps its flag (listing a face twice or listing a flat face changes nothing), and the corner normals that follow carry the unit face normal on every corner of a flat face and the weighted vertex normal of the smooth faces on the others; a flag list of the wrong size or a face index out of range is refused with an invalid-argument error.",
            [("c1", "the face flags equal the expected list: listed faces false, all others as before", "CheckNormFlags"),
             ("c2", "the corner normals computed from the resulting flags equal the closed-form face and vertex normals", "CheckNormCorners"),
             ("c3", "a flag list of the wrong size or a face index out of range is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's scoping to the mesh selection mode, its effect on stored custom normals and sharp marks, and the viewport result", "cube, box, tetrahedron with unequal faces, a quad with two triangles (the quad not a parallelogram) and a fan of two non-planar quads with two triangles at one vertex, selections of none, some and all faces", norm_tol)
    add_row("D8-BLENDER-OBJECT-0177", "FamMeshImplShadeFlatAll", "norm", "ShadeFlatAllFaces", norm_cases("shade_all"),
            "Shade Flat on a whole object (kernel ShadeFlatAllFaces, with ShadedCornerNormals for the normals that follow): every face of the mesh is flat, and the corner normals that follow are the unit normal of their own face (the zero vector for a face of zero area, which has no direction), also on a mesh with two faces that point opposite ways.",
            [("c1", "one flag per face of the mesh, all false", "CheckNormFlags"),
             ("c2", "the corner normals computed from the flags equal the unit normal of the face at every corner (zero for a zero-area face)", "CheckNormCorners")],
            "the reference operator's scoping to the selected objects, the interplay with modifiers, and the stored shading attribute", "cube, box, tetrahedron, two opposed triangles, a square with a zero-area triangle and a 2x1 sheet", norm_tol)
    add_row("D8-BLENDER-MESH-0143", "FamMeshImplNormalsFromFaces", "norm", "ShadedCornerNormals", norm_cases("shaded"),
            "Set Normals from Faces (kernel ShadedCornerNormals): a corner of a flat face carries the unit face normal; a corner of a smooth face carries the normalised sum of the unit normals of the smooth faces at its vertex, each weighted by face area, by corner angle or equally; flat faces take no part in the sum, a sum of zero falls back to the face normal, and a zero-area face contributes nothing; a flag list of the wrong size is refused with an invalid-argument error.",
            [("c1", "corner normals equal the closed-form weighted vertex normals for each weighting (cube corners give (1,1,1)/sqrt 3 and a box separates area from angle weights)", "CheckNormCorners"),
             ("c2", "a flag list of the wrong size is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's options (keep sharp edges, face-influence weights, mix factor), its handling of custom normals already present, and loose edges", "cube, 1x2x3 box, 3x2x1 tetrahedron, opposed triangles, square with a zero-area triangle, a quad with two triangles (the quad not a parallelogram) and a fan of two non-planar quads with two triangles at one vertex; three weightings", norm_tol)
    add_row("D8-BLENDER-MESH-0154", "FamMeshImplSplitNormals", "norm", "SplitNormals", norm_cases("split"),
            "Split Normals on a face selection (kernel SplitNormals): every corner of every listed face gets that face's unit normal, listing a face twice changes nothing more, the corners of unlisted faces keep the normals they had, and a zero-area face gets the zero vector; a normal table that does not match the mesh or a face index out of range is refused with an invalid-argument error.",
            [("c1", "corner normals equal the expected table: listed faces carry the face normal, the others are as given", "CheckNormCorners"),
             ("c2", "a mismatching normal table or a face index out of range is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's own definition of splitting (which corners it separates, how it treats vertices shared by selected and unselected faces), its mix and weight options, and the stored custom normal layer", "cube, box, tetrahedron and a square with a zero-area triangle", norm_tol)
    add_row("D8-BLENDER-MESH-0002", "FamMeshImplAverageNormals", "norm", "AverageNormals", norm_cases("average"),
            "Average Normals on a vertex selection (kernel AverageNormals): every corner at a listed vertex gets one shared normal, the normalised sum of the unit normals of all faces at the vertex weighted by face area, by corner angle or equally; corners at unlisted vertices keep the normals they had, and a sum of zero keeps the current normals; a normal table that does not match the mesh or a vertex index out of range is refused with an invalid-argument error.",
            [("c1", "corner normals equal the closed-form weighted vertex normal at listed vertices and the given normals elsewhere, for each weighting", "CheckNormCorners"),
             ("c2", "a mismatching normal table or a vertex index out of range is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's custom-normal averaging mode (averaging the normals already stored), its per-loop-fan grouping, and its weight and threshold options", "cube, 1x2x3 box, 3x2x1 tetrahedron, opposed triangles, a quad with two triangles (the quad not a parallelogram) and a fan of two non-planar quads with two triangles at one vertex; three weightings", norm_tol)
    add_row("D8-BLENDER-MESH-0078", "FamMeshImplMergeNormals", "norm", "MergeNormals", norm_cases("merge"),
            "Merge Normals on a vertex selection (kernel MergeNormals): every corner at a listed vertex gets the normalised plain sum of the current normals of all corners at that vertex (so longer normals count for more and the corners then agree); corners at unlisted vertices keep their normals, and a sum of zero keeps the corners as they were; a normal table that does not match the mesh or a vertex index out of range is refused with an invalid-argument error.",
            [("c1", "corner normals equal the normalised sum of the current normals at each listed vertex and the given normals elsewhere", "CheckNormCorners"),
             ("c2", "a mismatching normal table or a vertex index out of range is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's selection-driven grouping of loops, its option to keep the length of the normals, and its use on custom normals together with smooth fans", "cube with unequal custom normals, flat normals of cube, tetrahedron and opposed triangles", norm_tol)
    add_row("D8-BLENDER-MESH-0148", "FamMeshImplSmoothNormalVectors", "norm", "SmoothNormalVectors", norm_cases("smooth"),
            "Smooth Normal Vectors (kernel SmoothNormalVectors): in each of the given number of rounds the normal of every vertex with edge neighbours becomes the normalisation of (1 - factor) times its own plus factor times the mean of its neighbours' normals of the previous round; a vertex without neighbours, or with a zero result, keeps its normal, zero rounds return the input unchanged; a factor outside [0, 1] (or not a number), a negative round count, a wrong number of normals or a normal with a non-finite component is refused with an invalid-argument error.",
            [("c1", "the vertex normals equal the closed-form rounds of blending with the neighbour mean (also factor 0 only normalising and the cases that keep a normal)", "CheckNormVerts"),
             ("c2", "a factor outside [0, 1] or not a number, a negative round count, a wrong number of normals or a non-finite normal component is refused with an invalid-argument error", "CheckNormThrows")],
            "the reference operator's own blending rule and its factor semantics, its use on stored corner normals instead of per-vertex vectors, and its selection scoping", "a 2x1 sheet, cube corner normals, a triangle and a mesh with an unused vertex", norm_tol)
    ring1 = ring_row_cases(False)
    ring2 = ring_row_cases(True)
    add_row("D8-BLENDER-MESH-0072", "FamMeshImplLoopCut", "geo", "LoopCutAt", ring1,
            "Loop Cut (kernel LoopCutAt): the ring of quads crossed by the start edge is cut once, the new vertex on each crossed edge lying at the given fraction of its length measured from the end on the start edge's first vertex side; every ring quad becomes two quads of the same winding, a closed ring on a cube gives V+4, E+8, F+4 with the volume unchanged, a ring on a sheet ends at its boundary and quads outside the ring stay; a fraction outside (0, 1), an edge that is not in the mesh or a ring that meets a triangle is refused with an invalid-argument error.",
            [("c1", "counts V, E, F, area, volume and closedness equal the closed form; no vertex is left that no face uses", "CheckGeoCountsI"),
             ("c2", "vertex positions (cut at the fraction from the start side) and the face geometry (centroid, vector area, corner count) equal the textbook construction", "CheckGeoShapeI"),
             ("c3", "a fraction outside (0, 1), an edge not in the mesh or a ring that meets a triangle is refused with an invalid-argument error", "CheckGeoThrowsI")],
            "the reference operator's interactive slide and its even and flip options, the cut across non-quad faces, multi-edge selections, and the selection it leaves", "cube, 3x2 and 3x3 quad sheets, a 2x2 sheet and meshes that must be refused", geo_tol)
    add_row("D8-BLENDER-MESH-0156", "FamMeshImplSubdivideEdgeRing", "geo", "SubdivideEdgeRing", ring2,
            "Subdivide Edge-Ring (kernel SubdivideEdgeRing): the ring of quads crossed by the start edge is cut by the given number of loops spaced evenly along each crossed edge (fractions k/(cuts+1) from the start-side end); every ring quad becomes cuts+1 quads of the same winding, a closed ring of m quads gives V+m*cuts, E+2*m*cuts, F+m*cuts, an open ring ends at the boundary and quads outside it stay; fewer than one cut, an edge that is not in the mesh, an edge shared by three faces, a twisted ring or a ring that meets a triangle is refused with an invalid-argument error.",
            [("c1", "counts V, E, F, area, volume and closedness equal the closed form; no vertex is left that no face uses", "CheckGeoCountsI"),
             ("c2", "vertex positions (evenly spaced from the start side) and the face geometry equal the textbook construction", "CheckGeoShapeI"),
             ("c3", "fewer than one cut, an edge not in the mesh, an edge of three faces, a twisted ring or a ring through a triangle is refused with an invalid-argument error", "CheckGeoThrowsI")],
            "the reference operator's smoothness and falloff options, the cut across non-quad faces, multi-edge selections, and the selection it leaves", "cube, 3x2, 3x3 and 2x2 quad sheets; a twisted band, an edge of three faces and a sheet with a triangle", geo_tol)
    add_row("D8-BLENDER-MESH-0166", "FamMeshImplSplitConcave", "geo", "SplitConcaveFaces", concave_row_cases(),
            "Split Concave Faces (kernel SplitConcaveFaces): every listed quad with a reflex corner (the sine of its turning angle below minus the tolerance) is replaced by the two triangles that share the diagonal from its first reflex corner in corner order, so area is kept and both triangles wind like the quad; convex quads, quads with a straight corner, triangles and unlisted faces stay; a negative tolerance or a face index out of range is refused with an invalid-argument error.",
            [("c1", "counts V, E, F and the area equal the closed form (a split adds one face and one edge, the area is kept)", "CheckGeoCountsI"),
             ("c2", "the triangles share the diagonal from the reflex corner and every face tuple (centroid, vector area, corner count) equals the construction, also for turned, mirrored and clockwise quads", "CheckGeoShapeI"),
             ("c3", "a negative tolerance or a face index out of range is refused with an invalid-argument error", "CheckGeoThrowsI")],
            "the reference operator's handling of faces with more than four corners, its selection scoping, and its choice of diagonal when a face has several reflex corners", "arrowhead quads (all four corner positions, turned, mirrored), convex and near-straight quads at several tolerances, and twelve quads whose reflex corner turns by 0.999, 0.9995, 1.0005 and 1.001 times the tolerance (0.01, 0.2 and 0.0015) at unequal edge lengths", geo_tol)
    add_row("D8-BLENDER-MESH-0167", "FamMeshImplSplitNonPlanar", "geo", "SplitNonPlanarFaces", nonplanar_row_cases(),
            "Split Non-Planar Faces (kernel SplitNonPlanarFaces): every listed quad whose triangles (c0, c1, c2) and (c0, c2, c3) have unit normals more than the limit apart (degrees) is replaced by those two triangles; flat quads, triangles and unlisted faces stay, a fully folded quad is split at any limit below 180 and kept at 180; the limit is tested within 0.1 percent of the measured angle; a limit outside [0, 180] or a face index out of range is refused with an invalid-argument error.",
            [("c1", "counts V, E, F and the area equal the closed form (a split adds one face and one edge)", "CheckGeoCountsI"),
             ("c2", "split quads become the two triangles about the c0-c2 diagonal and every face tuple equals the construction, limits placed 0.1 percent either side of the measured angle", "CheckGeoShapeI"),
             ("c3", "a limit outside [0, 180] or a face index out of range is refused with an invalid-argument error", "CheckGeoThrowsI")],
            "the reference operator's own planarity measure (it may use face-to-corner normals rather than the c0-c2 diagonal), its choice of diagonal, and faces with more than four corners", "skew and folded quads at limits on both sides of the measured angle, flat quads, triangles and a degenerate quad", geo_tol)
    add_row("D8-BLENDER-MESH-0109", "FamMeshImplRelaxLoop", "geo", "RelaxEdgeLoop", relax_row_cases(),
            "Relax Edge Loops (kernel RelaxEdgeLoop): the listed loop vertices move toward equal spacing by arc length along the original polyline (open loops keep their two ends and vertex i of n goes to L*i/(n-1); closed loops keep the first vertex and use L*i/n over the closed perimeter), moving only the given factor of the way, faces unchanged; a factor outside [0, 1], too few vertices, a repeated or missing vertex or a loop of zero length is refused with an invalid-argument error.",
            [("c1", "counts V, E, F and closedness are those of the input and the area equals the area after the move", "CheckGeoCountsI"),
             ("c2", "the moved vertex positions equal the arc-length targets of the original polyline blended by the factor, and every face tuple follows", "CheckGeoShapeI"),
             ("c3", "a factor outside [0, 1], too few vertices, a repeated or out-of-range vertex or a zero-length loop is refused with an invalid-argument error", "CheckGeoThrowsI")],
            "the reference operator's own relaxing rule and interpolation, its keep-ends and regular-spacing options, and loops found from the mesh selection rather than listed", "straight, L-shaped and closed loops of 3 to 6 vertices on strips and polygon fans", geo_tol)
    rv = {"rev_uv": value_cases("rev_uv"), "rev_col": value_cases("rev_col")}
    rot = {"rot_uv": value_cases("rot_uv"), "rot_col": value_cases("rot_col")}
    add_row("D8-BLENDER-MESH-0163", "FamMeshImplReverseUvs", "val", "ReverseCornerValues", rv["rev_uv"],
            "Reverse UVs on a face selection (kernel ReverseCornerValues on pairs): in every listed face the UV pair of corner k becomes the pair of corner n-1-k, other faces keep their pairs, a face listed twice is reversed once; a table that does not match the mesh's faces and corners or a face index out of range is refused with an invalid-argument error.",
            [("c1", "per-corner pairs equal the expected table exactly", "CheckValueResult"),
             ("c2", "a mismatching table or a face index out of range is refused with an invalid-argument error", "CheckValueThrows")],
            "the reference operator's axis options and its effect on UV selection and seams, and its handling of mesh selection modes", "a 2x1 quad sheet, a quad with a triangle and a cube", val_tol)
    add_row("D8-BLENDER-MESH-0009", "FamMeshImplReverseColors", "val", "ReverseCornerValues", rv["rev_col"],
            "Reverse Colors on a face selection (kernel ReverseCornerValues on four-component values): in every listed face the colour of corner k becomes the colour of corner n-1-k, other faces keep their colours, a face listed twice is reversed once; a table that does not match the mesh's faces and corners or a face index out of range is refused with an invalid-argument error.",
            [("c1", "per-corner colours equal the expected table exactly", "CheckValueResult"),
             ("c2", "a mismatching table or a face index out of range is refused with an invalid-argument error", "CheckValueThrows")],
            "the reference operator's choice of colour attribute layer and its colour-space handling, and its mesh selection scoping", "a 2x1 quad sheet, a quad with a triangle and a cube", val_tol)
    add_row("D8-BLENDER-MESH-0164", "FamMeshImplRotateUvs", "val", "RotateCornerValues", rot["rot_uv"],
            "Rotate UVs on a face selection (kernel RotateCornerValues on pairs): in every listed face of n corners the UV pair of corner k becomes the pair of corner (k + steps) mod n for any whole number of steps, other faces keep their pairs, a face listed twice rotates once; a table that does not match the mesh's faces and corners or a face index out of range is refused with an invalid-argument error.",
            [("c1", "per-corner pairs equal the expected table exactly, for steps of either sign, zero, a full turn and more", "CheckValueResult"),
             ("c2", "a mismatching table or a face index out of range is refused with an invalid-argument error", "CheckValueThrows")],
            "the reference operator's direction convention, its UV selection and seam handling, and the interactive step", "a 2x1 quad sheet, a quad with a triangle and a cube", val_tol)
    add_row("D8-BLENDER-MESH-0010", "FamMeshImplRotateColors", "val", "RotateCornerValues", rot["rot_col"],
            "Rotate Colors on a face selection (kernel RotateCornerValues on four-component values): in every listed face of n corners the colour of corner k becomes the colour of corner (k + steps) mod n for any whole number of steps, other faces keep their colours, a face listed twice rotates once; a table that does not match the mesh's faces and corners or a face index out of range is refused with an invalid-argument error.",
            [("c1", "per-corner colours equal the expected table exactly, for steps of either sign, zero, a full turn and more", "CheckValueResult"),
             ("c2", "a mismatching table or a face index out of range is refused with an invalid-argument error", "CheckValueThrows")],
            "the reference operator's direction convention, its colour attribute layer choice and its mesh selection scoping", "a 2x1 quad sheet, a quad with a triangle and a cube", val_tol)
    return R

# ---------------------------------------------------------------- C++ emission
def tri_lit(v):
    return "{%s,%s,%s}" % (f17(v[0]), f17(v[1]), f17(v[2]))

def corner_lit(cp):
    return "{" + ",".join(pts_lit(r) for r in cp) + "}"

def vals_lit(v):
    return "{" + ",".join("{" + ",".join("{" + ",".join(f17(x) for x in c) + "}" for c in r) + "}" for r in v) + "}"

def emit_norm_case(c):
    return '    {"%s", %d, {%s,%s}, %s, %s, %d, %s, %s, %s, %d, %d, %s, %s, %s, %s}' % (
        c["label"], c["op"], pts_lit(c["P"]), faces_lit(c["F"]), ints_lit(c["sel"]), ints_lit(c["flags"]), c["weight"], corner_lit(c["cur"]),
        pts_lit(c["vn"]), f17(c["factor"]), c["repeat"], 1 if c["throws"] else 0, f17(c["tol"]), ints_lit(c["flags_exp"]),
        corner_lit(c["corners_exp"]), pts_lit(c["verts_exp"]))

def emit_val_case(c):
    return '    {"%s", %d, {%s,%s}, %s, %s, %d, %d, %s}' % (c["label"], c["op"], pts_lit(c["P"]), faces_lit(c["F"]), vals_lit(c["values"]), ints_lit(c["sel"]),
                                                      c["steps"], 1 if c["throws"] else 0, vals_lit(c["exp"]))

KIND = {"norm": ("NormCase", emit_norm_case), "geo": ("GeoCase", G.emit_geo_case), "val": ("ValueCase", emit_val_case)}
NS = {"norm": "fammi", "geo": "fammo", "val": "fammi"}

def render(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_meshimpl.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (textbook construction of each operation), not from the C++ under test.",
            "#pragma once", "#include <limits>", '#include "../fam_meshimpl_types.h"', "", "namespace fammi {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_meshimpl.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_meshimpl_data.h through fam_meshimpl_support.h.",
             '#include "data/fam_meshimpl_data.h"', '#include "fam_meshimpl_support.h"', '#include "test_registry.h"', ""]
    for r in R:
        n = r["id"].split("-")[-1]
        typ, emit = KIND[r["kind"]]
        var = "k%s_%s" % (n, r["id"].split("-")[2].lower())
        data.append("static const std::vector<%s::%s> %s = {" % (NS[r["kind"]], typ, var))
        data.append(",\n".join(emit(c) for c in r["cases"]))
        data += ["};", ""]
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        tests.append("  const std::vector<%s::%s>& cases = fammi::%s;" % (NS[r["kind"]], typ, var))
        for cid, _text, call in r["clauses"]:
            tests += ["  // clause: %s %s" % (r["id"], cid), "  fammi::%s(\"%s\", cases);" % (call, r["id"])]
        tests += ["}", ""]
    data.append("}  // namespace fammi")
    return "\n".join(data) + "\n", "\n".join(tests)

def split_ids(R):
    return {r["id"]: "D8-BLENDER-SPLITB-%d" % (3901 + i) for i, r in enumerate(R)}

def row_json(r, sid):
    return {"id": r["id"], "split_id": sid, "rest": r["rest"], "op": r["op"], "test": "extra::" + r["test"], "statement": r["statement"],
            "clauses": [{"id": a, "text": b} for a, b, _ in r["clauses"]],
            "corpus": "%d table cases on %s, expected values from tools/xo/family_harness/gen_meshimpl.py" % (len(r["cases"]), r["corpus"]),
            "tolerance": r["tol"],
            "notes": "P2 meshimpl 2026-12-23: table-driven family test (tests/extra/fam_meshimpl_tests.cpp, data from tools/xo/family_harness/gen_meshimpl.py) of the kernel function %s (new code in src/mesh_sq29.cpp); statement narrowed to the model the table pins; the vendor operator's own definition and the part not pinned live in %s; the operations take the mesh by const reference, so that the input is unchanged is an API guarantee that this test does not check; comparison with Blender's own output data is not claimed." % (r["op"], sid)}

def build_outputs():
    sanity_rings()
    sanity_normals()
    R = rows()
    sids = split_ids(R)
    data, tests = render(R)
    return {OUT_DATA: data, OUT_TESTS: tests, OUT_ROWS: json.dumps([row_json(r, sids[r["id"]]) for r in R], indent=1, sort_keys=True) + "\n"}

def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p).read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            sys.exit(1)
        print("meshimpl outputs up to date")
        return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as fh:
            fh.write(t)
        print("wrote", os.path.relpath(p, ROOT))

if __name__ == "__main__":
    main()
