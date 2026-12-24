#!/usr/bin/env python3
"""Oracle generator of the meshops family (Blender-style data operations on small meshes).

Every expected value is computed here, in pure Python, from the textbook construction of the operation on a small
input mesh (cube, tetrahedron, quad sheet, hexagonal prism, ring profile) -- counts, area, volume, vertex positions
and face geometry -- never by calling the C++ under test.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_meshops_data.h   tables
  dino8-kernel/tests/extra/fam_meshops_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/meshops_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import itertools, json, math, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_meshops_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_meshops_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/meshops_rows.json")

# ---------------------------------------------------------------- vector helpers
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a):
    n = norm(a)
    assert n > 1e-12
    return mul(a, 1.0 / n)
def newell2(P, poly):  # twice the vector area of a polygon
    s = (0.0, 0.0, 0.0)
    for i in range(len(poly)):
        s = add(s, cross(P[poly[i]], P[poly[(i + 1) % len(poly)]]))
    return s

# ---------------------------------------------------------------- input meshes (outward windings, checked below)
def cube(s=2.0):
    P = [(s * (i & 1), s * ((i >> 1) & 1), s * ((i >> 2) & 1)) for i in range(8)]
    F = [[0, 2, 3, 1], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5], [4, 5, 7, 6]]  # z-, y-, y+, x-, x+, z+
    return P, F

def tetra():
    P = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 2.0, 0.0), (0.0, 0.0, 2.0)]
    F = [[0, 2, 1], [0, 1, 3], [0, 3, 2], [1, 2, 3]]
    return P, F

def rtetra():
    """regular tetrahedron on four corners of the cube [-1, 1]^3, outward windings (checked by the volume sign)"""
    P = [(1.0, 1.0, 1.0), (1.0, -1.0, -1.0), (-1.0, 1.0, -1.0), (-1.0, -1.0, 1.0)]
    F = []
    for tri in ([0, 1, 2], [0, 2, 3], [0, 3, 1], [1, 3, 2]):
        n = newell2(P, tri)
        c = tuple(sum(P[v][k] for v in tri) / 3.0 for k in range(3))
        F.append(tri if dot(n, c) > 0 else [tri[0], tri[2], tri[1]])
    assert area_volume(P, F)[1] > 0
    return P, F

def grid(nx, ny, size=1.0):
    P = [(size * i, size * j, 0.0) for j in range(ny + 1) for i in range(nx + 1)]
    F = []
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            F.append([a, a + 1, a + nx + 2, a + nx + 1])
    return P, F

def hexprism(open_top=True):
    P = [(math.cos(k * math.pi / 3), math.sin(k * math.pi / 3), 0.0) for k in range(6)]
    P += [(x, y, 1.0) for (x, y, _) in P[:6]]
    F = [[k, (k + 1) % 6, 6 + (k + 1) % 6, 6 + k] for k in range(6)]
    F += [[0, k + 1, k] for k in range(1, 5)]  # bottom fan, normal -z
    if not open_top:
        F += [[6, 6 + k, 6 + k + 1] for k in range(1, 5)]
    return P, F

def ngonprism(n, open_top=True):
    """regular n-gon prism of circumradius 1 and height 1; the bottom is a fan of n - 2 triangles facing down"""
    P = [(math.cos(2 * math.pi * k / n), math.sin(2 * math.pi * k / n), 0.0) for k in range(n)]
    P += [(x, y, 1.0) for (x, y, _) in P[:n]]
    F = [[k, (k + 1) % n, n + (k + 1) % n, n + k] for k in range(n)]
    F += [[0, k + 1, k] for k in range(1, n - 1)]
    if not open_top:
        F += [[n, n + k, n + k + 1] for k in range(1, n - 1)]
    return P, F

def polyprism(pts, shift=0):
    """prism of height 1 over a simple counter-clockwise polygon, top left open; the bottom is an ear-clipped triangulation facing down; the ring is labelled from corner `shift`"""
    L = pts[shift:] + pts[:shift]
    n = len(L)
    P = [(x, y, 0.0) for x, y in L] + [(x, y, 1.0) for x, y in L]
    F = [[k, (k + 1) % n, n + (k + 1) % n, n + k] for k in range(n)]
    F += [list(reversed(t)) for t in ear_clip(P, list(range(n)))]
    return P, F

def lprism(shift=0):
    """the concave L hexagon (0,0) (2,0) (2,1) (1,1) (1,2) (0,2)"""
    return polyprism([(0.0, 0.0), (2.0, 0.0), (2.0, 1.0), (1.0, 1.0), (1.0, 2.0), (0.0, 2.0)], shift)

def chevron(shift=0):
    """the concave pentagon (0,0) (4,0) (4,3) (2,1) (0,3): the ear at the first corner holds the reflex corner strictly inside"""
    return polyprism([(0.0, 0.0), (4.0, 0.0), (4.0, 3.0), (2.0, 1.0), (0.0, 3.0)], shift)

def moved(mesh, axis=None, ang=0.0, shift=(0.0, 0.0, 0.0)):
    """the mesh turned about an axis through the origin by ang, then shifted"""
    P, F = mesh
    if axis is not None:
        P = [rotate_about(p, (0.0, 0.0, 0.0), axis, ang) for p in P]
    return [add(p, shift) for p in P], [list(f) for f in F]

def cube_without(face_ids):
    P, F = cube()
    return P, [f for i, f in enumerate(F) if i not in face_ids]

# ---------------------------------------------------------------- measures of a face soup
def used(P, F):
    return sorted({v for f in F for v in f})

def edges_of(F):
    return {tuple(sorted((f[k], f[(k + 1) % len(f)]))) for f in F for k in range(len(f))}

def is_closed(F):
    dirs = {}
    for f in F:
        for k in range(len(f)):
            e = (f[k], f[(k + 1) % len(f)])
            dirs[e] = dirs.get(e, 0) + 1
    return bool(dirs) and all(c == 1 and (e[1], e[0]) in dirs and dirs[(e[1], e[0])] == 1 for e, c in dirs.items())

def area_volume(P, F):
    a = vol = 0.0
    for f in F:  # fan from the first corner, the split the kernel's Area and Volume use
        for k in range(1, len(f) - 1):
            p0, p1, p2 = P[f[0]], P[f[k]], P[f[k + 1]]
            a += 0.5 * norm(cross(sub(p1, p0), sub(p2, p0)))
            vol += dot(p0, cross(p1, p2)) / 6.0
    return a, vol

def face_tuple(P, f):
    c = (sum(P[v][0] for v in f) / len(f), sum(P[v][1] for v in f) / len(f), sum(P[v][2] for v in f) / len(f))
    return list(c) + list(mul(newell2(P, f), 0.5)) + [len(f)]

def expect_of(P, F, check_faces=True):
    u = used(P, F)
    a, vol = area_volume(P, F)
    closed = is_closed(F)
    return {"V": len(u), "E": len(edges_of(F)), "F": len(F), "area": a, "volume": vol if closed else 0.0, "closed": closed,
            "pts": [P[v] for v in u], "faces": [face_tuple(P, f) for f in F] if check_faces else None}

# ---------------------------------------------------------------- the textbook constructions
def op_extrude_individual(P, F, sel, d):
    P2, F2 = list(P), [list(f) for f in F]
    for fi in sel:
        poly = F[fi]
        n = unit(newell2(P, poly))
        new = {}
        for v in poly:
            new[v] = len(P2)
            P2.append(add(P[v], mul(n, d)))
        F2[fi] = [new[v] for v in poly]
        for k in range(len(poly)):
            a, b = poly[k], poly[(k + 1) % len(poly)]
            F2.append([a, b, new[b], new[a]])
    return P2, F2

def region_groups(F, sel):
    parent = {fi: fi for fi in sel}
    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    by_edge = {}
    for fi in sel:
        for e in edges_of([F[fi]]):
            by_edge.setdefault(e, []).append(fi)
    for lst in by_edge.values():
        for other in lst[1:]:
            parent[find(other)] = find(lst[0])
    groups = {}
    for fi in sel:
        groups.setdefault(find(fi), []).append(fi)
    return [sorted(g) for g in groups.values()]

def op_extrude_region(P, F, sel, d):
    P2, F2 = list(P), [list(f) for f in F]
    for g in region_groups(F, sorted(set(sel))):
        n = unit(tuple(sum(c) for c in zip(*[newell2(P, F[fi]) for fi in g])))
        directed = set()
        verts = []
        for fi in g:
            poly = F[fi]
            for k in range(len(poly)):
                directed.add((poly[k], poly[(k + 1) % len(poly)]))
                if poly[k] not in verts:
                    verts.append(poly[k])
        moved = {}
        for v in sorted(verts):
            moved[v] = len(P2)
            P2.append(add(P[v], mul(n, d)))
        for (a, b) in sorted(directed):
            if (b, a) not in directed:
                F2.append([a, b, moved[b], moved[a]])
        for fi in g:
            F2[fi] = [moved[v] for v in F[fi]]
    return P2, F2

def op_extrude_edges(P, F, edges, off):
    P2, F2 = list(P), [list(f) for f in F]
    new = {}
    for (a, b) in edges:
        for v in (a, b):
            if v not in new:
                new[v] = len(P2)
                P2.append(add(P[v], off))
    for (a, b) in edges:
        F2.append([a, b, new[b], new[a]])
    return P2, F2

def op_extrude_repeat(P, F, sel, step, count):
    for _ in range(count):
        P, F = op_extrude_region(P, F, sel, step)
    return P, F

def rotate_about(p, c, axis, ang):
    k = unit(axis)
    v = sub(p, c)
    r = add(add(mul(v, math.cos(ang)), mul(cross(k, v), math.sin(ang))), mul(k, dot(k, v) * (1 - math.cos(ang))))
    return add(c, r)

def op_spin(profile, c, axis, ang, steps, close, offset=0.0, iters=1):
    full = abs(abs(ang) - 2 * math.pi) < 1e-12 and offset == 0.0 and iters == 1
    copies = steps if full else steps + 1
    P = []
    for i in range(copies):
        for p in profile:
            P.append(add(rotate_about(p, c, axis, ang * i / steps), mul(unit(axis), offset * i / steps)))
    m = len(profile)
    F = []
    segs = m if close else m - 1
    for i in range(steps):
        i2 = (i + 1) % copies
        for j in range(segs):
            j2 = (j + 1) % m
            F.append([i * m + j, i * m + j2, i2 * m + j2, i2 * m + j])
    # the orientation rule of the spec: the normal is (sweep direction) x (profile direction) for a counter-clockwise sweep
    out = []
    for f in F:
        sweep = sub(P[f[3]], P[f[0]])
        along = sub(P[f[1]], P[f[0]])
        n2 = newell2(P, f)
        if dot(cross(sweep, along), n2) < 0:
            f = list(reversed(f))
        out.append(f)
    return P, out

def op_planar(P, F, sel, factor, repeat):
    P = list(P)
    for _ in range(repeat):
        moves = {}
        for fi in sel:
            poly = F[fi]
            c = (sum(P[v][0] for v in poly) / len(poly), sum(P[v][1] for v in poly) / len(poly), sum(P[v][2] for v in poly) / len(poly))
            n = unit(newell2(P, poly))
            for v in poly:
                moves.setdefault(v, []).append(mul(n, -dot(sub(P[v], c), n) * factor))
        for v, lst in moves.items():
            m = (sum(x[0] for x in lst) / len(lst), sum(x[1] for x in lst) / len(lst), sum(x[2] for x in lst) / len(lst))
            P[v] = add(P[v], m)
    return P, F

def ear_clip(P, loop):
    """textbook ear clipping of a simple polygon given by 3-d points in loop order: n - 2 triangles with the loop's winding"""
    n = unit(newell2(P, loop))
    ref = (1.0, 0.0, 0.0) if abs(n[0]) < 0.9 else (0.0, 1.0, 0.0)
    u = unit(sub(ref, mul(n, dot(ref, n))))
    w = cross(n, u)
    q = {v: (dot(P[v], u), dot(P[v], w)) for v in loop}
    def orient(a, b, c):
        return (q[b][0] - q[a][0]) * (q[c][1] - q[a][1]) - (q[b][1] - q[a][1]) * (q[c][0] - q[a][0])
    def inside(a, b, c, p):
        return orient(a, b, p) >= -1e-12 and orient(b, c, p) >= -1e-12 and orient(c, a, p) >= -1e-12
    rest = list(loop)
    tris = []
    while len(rest) > 3:
        for i in range(len(rest)):
            a, b, c = rest[i - 1], rest[i], rest[(i + 1) % len(rest)]
            if orient(a, b, c) <= 1e-12:
                continue
            if any(inside(a, b, c, p) for p in rest if p not in (a, b, c)):
                continue
            tris.append([a, b, c])
            del rest[i]
            break
        else:
            raise AssertionError("no ear")
    tris.append(list(rest))
    return tris

def op_fill(P, F, max_sides):
    nxt = {}
    directed = {(f[k], f[(k + 1) % len(f)]) for f in F for k in range(len(f))}
    for (a, b) in directed:
        if (b, a) not in directed:
            nxt[b] = a  # the hole is walked against the faces that border it
    F2 = [list(f) for f in F]
    seen = set()
    for s in sorted(nxt):
        if s in seen:
            continue
        loop = [s]
        seen.add(s)
        while nxt[loop[-1]] != s:
            loop.append(nxt[loop[-1]])
            seen.add(loop[-1])
        if max_sides and len(loop) > max_sides:
            continue
        if len(loop) <= 4:
            F2.append(loop)
        else:
            F2 += ear_clip(P, loop)
    return P, F2

def sharp_edges(P, F, angle, keep, existing):
    by_edge = {}
    for fi, f in enumerate(F):
        for k in range(len(f)):
            by_edge.setdefault(tuple(sorted((f[k], f[(k + 1) % len(f)]))), []).append(fi)
    res = set()
    for e, lst in by_edge.items():
        if len(lst) != 2:
            continue
        n1, n2 = unit(newell2(P, F[lst[0]])), unit(newell2(P, F[lst[1]]))
        ang = math.degrees(math.acos(max(-1.0, min(1.0, dot(n1, n2)))))
        if ang > angle:
            res.add(e)
    if keep:
        res |= {tuple(sorted(e)) for e in existing if tuple(sorted(e)) in by_edge}
    return sorted(res)

def normalize_all(weights, locked):
    out = []
    for vert in weights:
        locked_sum = sum(w for g, w in vert if g in locked)
        free_sum = sum(w for g, w in vert if g not in locked)
        if not free_sum > 0:
            out.append(list(vert))
            continue
        scale = max(0.0, 1.0 - locked_sum) / free_sum
        out.append([(g, w if g in locked else min(1.0, w * scale)) for g, w in vert])
    return out

# ---------------------------------------------------------------- case builders
OPS = {"INDIV": 0, "REGION": 1, "EDGES": 2, "REPEAT": 3, "SCREW": 4, "FILL": 5, "PLANAR": 6}
GEO_TOL = 1e-4

def geo_case(label, op, P, F, sel=(), edges=(), d=0.0, vec=(0.0, 0.0, 0.0), count=0, ip=0, throws=False, check_faces=True, build=None):
    c = {"label": label, "op": OPS[op], "P": P, "F": F, "sel": list(sel), "edges": [list(e) for e in edges], "d": d, "vec": vec,
         "count": count, "ip": ip, "prm": [], "throws": throws, "tol": GEO_TOL}
    if not throws:
        P2, F2 = build()
        c["exp"] = expect_of(P2, F2, check_faces)
        # sanity: Euler characteristic of the answer is consistent with the faces we produced
        ex = c["exp"]
        if ex["closed"]:
            assert ex["V"] - ex["E"] + ex["F"] <= 2 and (ex["V"] - ex["E"] + ex["F"]) % 2 == 0, label
    return c

def case_indiv(label, mesh, sel, d, throws=False):
    P, F = mesh
    return geo_case(label, "INDIV", P, F, sel=sel, d=d, throws=throws, build=lambda: op_extrude_individual(P, F, sel, d))

def case_region(label, mesh, sel, d, throws=False):
    P, F = mesh
    return geo_case(label, "REGION", P, F, sel=sel, d=d, throws=throws, build=lambda: op_extrude_region(P, F, sel, d))

def case_edges(label, mesh, edges, off, throws=False):
    P, F = mesh
    return geo_case(label, "EDGES", P, F, edges=edges, vec=off, throws=throws, build=lambda: op_extrude_edges(P, F, edges, off))

def case_repeat(label, mesh, sel, step, count, throws=False):
    P, F = mesh
    return geo_case(label, "REPEAT", P, F, sel=sel, d=step, count=count, throws=throws, build=lambda: op_extrude_repeat(P, F, sel, step, count))

def case_planar(label, mesh, sel, factor, repeat, throws=False):
    P, F = mesh
    return geo_case(label, "PLANAR", P, F, sel=sel, d=factor, count=repeat, throws=throws, build=lambda: op_planar(P, F, sel, factor, repeat))

def case_fill(label, mesh, max_sides, check_faces=True, throws=False):
    P, F = mesh
    return geo_case(label, "FILL", P, F, ip=max_sides, throws=throws, check_faces=check_faces, build=lambda: op_fill(P, F, max_sides))

def case_spin(label, profile, c, axis, ang, steps, close, throws=False, iters=1, offset=0.0):
    P, F = [], []
    cs = {"label": label, "op": OPS["SCREW"], "P": list(profile), "F": [], "sel": [], "edges": [], "d": ang, "vec": c, "count": steps,
          "ip": 1 if close else 0, "prm": list(axis) + [float(iters), float(offset)], "throws": throws, "tol": GEO_TOL}
    if not throws:
        P, F = op_spin(profile, c, axis, ang * iters, steps * iters, close, offset * iters, iters)
        cs["exp"] = expect_of(P, F, True)
    return cs

def case_shade(label, mesh, angle, keep, existing, throws=False):
    P, F = mesh
    c = {"label": label, "P": P, "F": F, "angle": angle, "keep": keep, "existing": [list(e) for e in existing], "throws": throws}
    c["sharp"] = [] if throws else [list(e) for e in sharp_edges(P, F, angle, keep, existing)]
    return c

def case_weights(label, weights, locked, throws=False):
    c = {"label": label, "weights": weights, "locked": list(locked), "throws": throws}
    c["exp"] = [] if throws else normalize_all(weights, set(locked))
    return c

# ---------------------------------------------------------------- the rows
def rows():
    R = []
    s2 = math.sqrt(2.0)
    # ---- D8-BLENDER-MESH-0042 Extrude Individual Faces
    R.append(dict(id="D8-BLENDER-MESH-0042", kind="geo", test="FamMeshOpsMesh0042", op="ExtrudeIndividualFaces", cases=[
        case_indiv("cube top out 2", cube(), [5], 2.0),
        case_indiv("cube top in 1 (pocket)", cube(), [5], -1.0),
        case_indiv("cube two opposite faces", cube(), [0, 5], 1.0),
        case_indiv("cube two adjacent faces (coinciding walls)", cube(), [5, 1], 1.5),
        case_indiv("tetrahedron slanted face out 1", tetra(), [3], 1.0),
        case_indiv("sheet one quad up 2", grid(2, 2), [3], 2.0),
        case_indiv("sheet all four quads up 0.5", grid(2, 2), [0, 1, 2, 3], 0.5),
        case_indiv("face index equal to the face count", cube(), [6], 1.0, throws=True),
        case_indiv("negative face index", cube(), [-1], 1.0, throws=True)],
        statement='Extrude Individual Faces (kernel ExtrudeIndividualFaces) on the faces listed from a closed cube, a tetrahedron and a quad sheet: each listed face moves along its own unit normal by the distance and is joined to its old outline by one wall quad per edge, so the counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction; a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form of the extruded prisms", c_geo="vertex positions and the face geometry (centroid, vector area, corner count) equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0040 Extrude Only Edges
    sheet = grid(2, 2)
    R.append(dict(id="D8-BLENDER-MESH-0040", kind="geo", test="FamMeshOpsMesh0040", op="ExtrudeMeshEdges", cases=[
        case_edges("sheet two chained boundary edges up 3", sheet, [(0, 1), (1, 2)], (0.0, 0.0, 3.0)),
        case_edges("sheet one boundary edge sideways", sheet, [(0, 1)], (0.0, -2.0, 0.0)),
        case_edges("cube top rim up 1.5", cube(), [(4, 5), (5, 7), (6, 7), (4, 6)], (0.0, 0.0, 1.5)),
        case_edges("sheet interior edge up 1", sheet, [(1, 4)], (0.0, 0.0, 1.0)),
        case_edges("two separate edges", sheet, [(0, 1), (7, 8)], (1.0, 0.0, 1.0)),
        case_edges("edge that is not in the mesh", sheet, [(0, 8)], (0.0, 0.0, 1.0), throws=True)],
        statement='Extrude Edges (kernel ExtrudeMeshEdges) on the edges listed from a quad sheet and a cube: each listed edge is copied and moved by the offset, a vertex shared by listed edges is copied once, one wall quad joins every edge to its copy, and the faces of the input stay; counts, area, vertex positions and face geometry equal the closed-form construction; an edge that is not in the mesh is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area and closedness equal the closed form (one new vertex per listed edge end, one wall quad per edge)", c_geo="vertex positions and the face geometry of the walls and of the untouched faces equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0038 Extrude Context (region of selected faces)
    R.append(dict(id="D8-BLENDER-MESH-0038", kind="geo", test="FamMeshOpsMesh0038", op="ExtrudeFaceRegion", cases=[
        case_region("cube bottom face out 1.25", cube(), [0], 1.25),
        case_region("cube east face in 0.5", cube(), [4], -0.5),
        case_region("tetra bottom face out 2", tetra(), [0], 2.0),
        case_region("sheet whole 2x2 region up 1.5 (one outline of four sides)", grid(2, 2), [0, 1, 2, 3], 1.5),
        case_region("sheet corner quad down 1", grid(2, 2), [0], -1.0),
        case_region("negative face index", cube(), [-1], 1.0, throws=True),
        case_region("face index equal to the face count", cube(), [6], 1.0, throws=True)],
        statement='Extrude Context on a face selection (kernel ExtrudeFaceRegion) of a cube, a tetrahedron and a quad sheet: the selected faces move along their unit normal by the distance and walls join them to the outline of the selection (no wall between two selected faces), so counts, area, volume, closedness, vertex positions and face geometry equal the closed-form construction; a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form", c_geo="vertex positions and the face geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0039 Extrude Region and Move (partial regions of a sheet)
    R.append(dict(id="D8-BLENDER-MESH-0039", kind="geo", test="FamMeshOpsMesh0039", op="ExtrudeFaceRegion", cases=[
        case_region("3x3 sheet centre quad up 1", grid(3, 3), [4], 1.0),
        case_region("3x3 sheet L-shaped region of three quads up 2", grid(3, 3), [0, 1, 3], 2.0),
        case_region("3x3 sheet two separate regions (corners)", grid(3, 3), [0, 8], 0.75),
        case_region("2x1 strip both quads down 1", grid(2, 1), [0, 1], -1.0),
        case_region("3x3 sheet middle row of three quads up 0.5", grid(3, 3), [3, 4, 5], 0.5),
        case_region("face index out of range", grid(3, 3), [9], 1.0, throws=True)],
        statement='Extrude Region and Move on faces selected from a flat quad sheet (kernel ExtrudeFaceRegion): every group of selected faces that touch along edges moves along its own normal by the distance, one wall quad per outline edge of the group, separate groups move independently; counts, area, vertex positions and face geometry equal the closed-form construction, a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F and area equal the closed form (outline length of the region sets the number of walls)", c_geo="vertex positions and the face geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0044 Extrude Manifold (solids stay closed)
    R.append(dict(id="D8-BLENDER-MESH-0044", kind="geo", test="FamMeshOpsMesh0044", op="ExtrudeFaceRegion", cases=[
        case_region("cube top out 3: volume 8 + 4 * 3", cube(), [5], 3.0),
        case_region("cube top in 1.5: volume 8 - 4 * 1.5", cube(), [5], -1.5),
        case_region("cube top and bottom out 1: two groups, volume 8 + 2 * 4", cube(), [0, 5], 1.0),
        case_region("tetra slanted face out 1", tetra(), [3], 1.0),
        case_region("tetra slanted face in 0.25", tetra(), [3], -0.25),
        case_region("cube two adjacent faces fold out 1", cube(), [5, 1], 1.0)],
        statement='Extrude Manifold on faces of a closed solid (kernel ExtrudeFaceRegion on a cube and a tetrahedron): the result is again a closed manifold, the Euler characteristic of the solid is kept, and the volume changes by the prism swept by the selection (cube top face of area 4 pushed out by d adds 4 d, pushed in removes 4 |d|); counts, area, volume, vertex positions and face geometry equal the closed-form construction.',
        c_ok="counts, Euler characteristic, closedness, area and volume equal the closed form", c_geo="vertex positions and the face geometry equal the textbook construction", no_throw=True))
    # ---- D8-BLENDER-MESH-0047 Extrude Region and Shrink/Fatten (non-planar regions)
    R.append(dict(id="D8-BLENDER-MESH-0047", kind="geo", test="FamMeshOpsMesh0047", op="ExtrudeFaceRegion", cases=[
        case_region("cube top and front faces: region normal (0,-1,1)/sqrt2, out 1.5", cube(), [5, 1], 1.5),
        case_region("cube corner of three faces: region normal (1,1,1)/sqrt3, out 1", cube(), [4, 2, 5], 1.0),
        case_region("cube corner of three faces in 0.5", cube(), [4, 2, 5], -0.5),
        case_region("tetra two faces out 1", tetra(), [3, 0], 1.0),
        case_region("cube top and bottom: two groups, each along its own normal", cube(), [0, 5], 2.0),
        case_region("3x3 sheet quads 0 and 4 share only a corner: two independent groups", grid(3, 3), [0, 4], 1.0),
        case_region("face index out of range", cube(), [6], 1.0, throws=True)],
        statement='Extrude Region and Shrink/Fatten on a selection whose faces are not coplanar (kernel ExtrudeFaceRegion on a cube, a tetrahedron and a quad sheet; model: the group moves along its area-vector normal): the selected group moves as one piece along the unit vector of the sum of its face area vectors by the distance, walls join it to its outline, and groups that only touch at a corner move separately; counts, area, volume, vertex positions and face geometry equal the closed-form construction, a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form", c_geo="vertex positions (the group displaced by distance times the unit area-vector sum) and the face geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0048 Extrude Repeat
    R.append(dict(id="D8-BLENDER-MESH-0048", kind="geo", test="FamMeshOpsMesh0048", op="ExtrudeRepeat", cases=[
        case_repeat("cube top 3 steps of 1: volume 8 + 4 * 3", cube(), [5], 1.0, 3),
        case_repeat("2x1 strip 2 steps of 0.5", grid(2, 1), [0, 1], 0.5, 2),
        case_repeat("cube top 4 steps of -0.25 (pocket)", cube(), [5], -0.25, 4),
        case_repeat("tetra slanted face 2 steps of 0.5", tetra(), [3], 0.5, 2),
        case_repeat("count 0 leaves the mesh as it is", cube(), [5], 1.0, 0),
        case_repeat("count 0 still refuses a face index equal to the face count", cube(), [6], 1.0, 0, throws=True),
        case_repeat("negative count", cube(), [5], 1.0, -1, throws=True),
        case_repeat("face index equal to the face count", cube(), [6], 1.0, 2, throws=True),
        case_repeat("negative face index", cube(), [-1], 1.0, 2, throws=True)],
        statement='Extrude Repeat (kernel ExtrudeRepeat) of a face selection of a cube, a tetrahedron and a quad strip: the selection is extruded count times along its normal by the step, so it ends at count times the step from the start and the walls of the steps stack (one wall ring per step); counts, area, volume, vertex positions and face geometry equal the closed-form construction; a negative count or a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form (one wall ring per step)", c_geo="vertex positions and the face geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0152 Spin
    ring = [(1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 0.0, 1.0), (1.0, 0.0, 1.0)]
    R.append(dict(id="D8-BLENDER-MESH-0152", kind="geo", test="FamMeshOpsMesh0152", op="ScrewPolyline", cases=[
        case_spin("rectangle profile (radii 1..2, height 1) full turn in 8 steps", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), 2 * math.pi, 8, True),
        case_spin("same profile full turn in 6 steps", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), 2 * math.pi, 6, True),
        case_spin("same profile quarter turn in 3 steps (open, 4 profile copies)", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi / 2, 3, True),
        case_spin("open vertical line profile, half turn in 4 steps", [(1.5, 0.0, 0.0), (1.5, 0.0, 2.0)], (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi, 4, False),
        case_spin("rectangle profile spun about a shifted axis", [(3.0, 1.0, 0.0), (4.0, 1.0, 0.0), (4.0, 1.0, 1.0), (3.0, 1.0, 1.0)], (2.0, 1.0, 0.0), (0.0, 0.0, 1.0), 2 * math.pi, 5, True),
        case_spin("quarter turn in 2 steps repeated for 2 iterations: copies continue to a half turn", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi / 2, 2, True, iters=2),
        case_spin("vertical line profile rising 2 over a half turn in 4 steps (screw offset)", [(1.5, 0.0, 0.0), (1.5, 0.0, 1.0)], (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi, 4, False, offset=2.0),
        case_spin("rectangle profile turned by 2 pi minus 1e-6 in 8 steps: not a full turn, so no ring closes", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), 2 * math.pi - 1e-6, 8, True),
        case_spin("zero axis", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), math.pi, 4, True, throws=True),
        case_spin("steps 0", ring, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi, 0, True, throws=True),
        case_spin("one profile point", [(1.0, 0.0, 0.0)], (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), math.pi, 4, False, throws=True)],
        statement='Spin (kernel ScrewPolyline with its screw offset and iterations) of a profile polyline about an axis: the profile is copied at equal angle steps (each further iteration continues the turn) and lifted along the axis by the offset share of its step, consecutive copies are joined by quads whose normals follow the sweep-direction cross profile-direction rule, a full turn closes onto the first copy; counts, area, volume (a rectangle profile of radii a < b and height h over n steps encloses n/2 sin(2 pi / n) (b^2 - a^2) h), vertex positions and face geometry equal the closed-form construction; fewer than two profile points, zero steps or a zero axis are refused with an invalid-argument error.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form", c_geo="vertex positions (profile points rotated by the step angle) and the face geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0056 Fill (boundary loops closed with faces)
    R.append(dict(id="D8-BLENDER-MESH-0056", kind="geo", test="FamMeshOpsMesh0056", op="FillHolesBySides", cases=[
        case_fill("cube without top: 4-edge loop gives one quad", cube_without({5}), 4),
        case_fill("tetra without slanted face: 3-edge loop gives one triangle", (tetra()[0], tetra()[1][:3]), 3),
        case_fill("hexagonal prism without top, any size: 6-edge loop gives 4 triangles", hexprism(True), 0, check_faces=False),
        case_fill("hexagonal prism without top, limit 6", hexprism(True), 6, check_faces=False),
        case_fill("hexagonal prism without top, limit 5 leaves it open", hexprism(True), 5),
        case_fill("pentagonal prism without top: 5-edge loop gives 3 triangles", ngonprism(5), 5, check_faces=False),
        case_fill("hexagonal prism turned about (1,2,3) by 0.7 rad, hole in a tilted plane", moved(hexprism(True), (1.0, 2.0, 3.0), 0.7), 0, check_faces=False),
        case_fill("hexagonal prism turned a quarter turn about y: the hole faces along x", moved(hexprism(True), (0.0, 1.0, 0.0), math.pi / 2), 6, check_faces=False),
        case_fill("concave L hole, ring labelled from the second corner", lprism(1), 6, check_faces=False),
        case_fill("concave L hole, ring labelled from the third corner", lprism(2), 6, check_faces=False),
        case_fill("concave L hole, ring labelled from the reflex corner", lprism(3), 6, check_faces=False),
        case_fill("concave L hole, ring labelled from the fifth corner", lprism(4), 6, check_faces=False),
        case_fill("concave L hole, ring labelled from the sixth corner", lprism(5), 6, check_faces=False),
        case_fill("concave chevron hole of 5 edges: the first ear candidate holds the reflex corner inside", chevron(0), 5, check_faces=False),
        case_fill("chevron hole, ring labelled from the second corner", chevron(1), 5, check_faces=False),
        case_fill("chevron hole, ring labelled from the third corner", chevron(2), 5, check_faces=False),
        case_fill("chevron hole, ring labelled from the reflex corner", chevron(3), 5, check_faces=False),
        case_fill("chevron hole, ring labelled from the last corner", chevron(4), 5, check_faces=False),
        case_fill("concave L-shaped hole turned about (1,2,3) by 0.7 rad, shifted", moved(lprism(), (1.0, 2.0, 3.0), 0.7, (5.0, -3.0, 2.0)), 6, check_faces=False),
        case_fill("concave L-shaped hole of 6 edges (area 3): 4 triangles inside the outline", lprism(), 6, check_faces=False),
        case_fill("cube without top and bottom, limit 4: both loops closed", cube_without({0, 5}), 4),
        case_fill("closed cube has nothing to fill", cube(), 4),
        case_fill("negative limit", cube_without({5}), -1, throws=True)],
        statement='Fill on open boundary loops (kernel FillHolesBySides on a cube or tetrahedron with faces left out and on open prisms over a regular hexagon, a regular pentagon, a concave L hexagon and a concave pentagon): a loop of n edges (within the size limit) is closed by a polygon wound against the faces that border the hole, one triangle for 3 edges, one quad for 4, n - 2 triangles beyond, so the result is a closed manifold whose area and volume equal the closed form (the closed hexagonal prism of side 1 and height 1 has area 3 sqrt3 + 6 and volume 3 sqrt3 / 2); loops longer than the limit stay open, a negative limit is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F, area, volume and closedness equal the closed form (n - 2 triangles for n > 4)", c_geo="vertex positions and, where the filling polygon is one face, its geometry equal the textbook construction"))
    # ---- D8-BLENDER-MESH-0060 Flatten (corners brought onto the plane of the face)
    skew = ([(0.0, 0.0, 0.5), (2.0, 0.0, -0.5), (2.0, 2.0, 0.5), (0.0, 2.0, -0.5)], [[0, 1, 2, 3]])
    twosk = ([(0.0, 0.0, 0.5), (1.0, 0.0, -0.5), (2.0, 0.0, 0.5), (0.0, 1.0, -0.5), (1.0, 1.0, 0.5), (2.0, 1.0, -0.5)], [[0, 1, 4, 3], [1, 2, 5, 4]])
    tri = ([(0.0, 0.0, 1.0), (2.0, 0.0, 2.0), (0.0, 2.0, 3.0)], [[0, 1, 2]])
    trisk = ([(0.0, 0.0, 0.5), (2.0, 0.0, -0.5), (2.0, 2.0, 0.5), (0.0, 2.0, -0.5), (4.0, 1.0, 1.0)], [[0, 1, 2, 3], [1, 4, 2]])
    R.append(dict(id="D8-BLENDER-MESH-0060", kind="geo", test="FamMeshOpsMesh0060", op="MakeFacesPlanar", cases=[
        case_planar("skew quad, factor 1: corners land on the mean plane z = 0", skew, [0], 1.0, 1),
        case_planar("skew quad, factor 0.5: half way to the plane", skew, [0], 0.5, 1),
        case_planar("skew quad, factor 0.5 repeated twice: three quarters of the way", skew, [0], 0.5, 2),
        case_planar("skew quad lifted to height 3: the plane goes through the corner mean at z = 3", moved(skew, None, 0.0, (0.0, 0.0, 3.0)), [0], 1.0, 1),
        case_planar("skew quad turned about (1,1,0) by 0.5 rad and shifted: the plane follows the face", moved(skew, (1.0, 1.0, 0.0), 0.5, (2.0, 3.0, -1.0)), [0], 1.0, 1),
        case_planar("factor 0 leaves every corner where it is", skew, [0], 0.0, 1),
        case_planar("flat quad is left where it is", grid(1, 1), [0], 1.0, 1),
        case_planar("two skew quads sharing an edge: the shared corners move by the mean of both moves", twosk, [0, 1], 1.0, 1),
        case_planar("unlisted face keeps its corners", twosk, [0], 1.0, 1),
        case_planar("triangle (always planar) is left where it is", tri, [0], 1.0, 1),
        case_planar("a triangle and a skew quad sharing an edge", trisk, [0, 1], 1.0, 1),
        case_planar("negative factor", skew, [0], -0.5, 1, throws=True),
        case_planar("factor that is not a number", skew, [0], float("nan"), 1, throws=True),
        case_planar("factor above 1", skew, [0], 1.5, 1, throws=True),
        case_planar("face index equal to the face count", skew, [1], 1.0, 1, throws=True)],
        statement='Flatten on faces (kernel MakeFacesPlanar, the plane through the corner mean with the face normal): every corner of a listed face moves along the face normal toward that plane by factor times its distance, repeated for the given number of rounds, a corner shared by several listed faces moves by the mean of their moves and corners of unlisted faces stay; vertex positions and face geometry equal the closed-form construction, a factor outside [0, 1] or a face index out of range is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="counts V, E, F and area equal the closed form (the topology is unchanged)", c_geo="vertex positions (each corner moved toward the plane by factor times its signed distance) and the face geometry equal the textbook construction"))
    # ---- shading rows
    fold = ([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (1.0, 0.0, 1.0), (1.0, 1.0, 1.0)], [[0, 1, 2, 3], [1, 4, 5, 2]])
    cb = cube()
    book = ([(0.0, 0.0, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0), (1.0, 0.0, 1.0), (0.0, 1.0, 0.0), (0.0, 1.0, 1.0), (-1.0, 0.0, 0.0), (-1.0, 0.0, 1.0)],
            [[0, 2, 3, 1], [0, 1, 5, 4], [0, 1, 7, 6]])
    R.append(dict(id="D8-BLENDER-MESH-0055", kind="shade", test="FamMeshOpsMesh0055", op="ShadeSmoothByAngle", cases=[
        case_shade("cube, limit 180: every face smooth, no sharp edge", cb, 180.0, False, []),
        case_shade("cube, limit 180, two old sharp edges kept", cb, 180.0, True, [(0, 1), (6, 7)]),
        case_shade("cube, limit 180, an old mark on a pair that is not an edge is dropped", cb, 180.0, True, [(0, 7), (0, 1)]),
        case_shade("cube, limit 100, old marks kept", cb, 100.0, True, [(0, 1)]),
        case_shade("flat sheet, any old mark kept", grid(2, 2), 30.0, True, [(0, 1)]),
        case_shade("negative limit", cb, -1.0, False, [], throws=True)],
        statement='Shade Smooth (kernel ShadeSmoothByAngle with a limit of 180 degrees or more) on a cube and a flat sheet: every face is smooth-shaded and no edge becomes sharp, and with the keep option the old sharp marks that are edges of the mesh stay while marks on pairs that are not edges are dropped; the sharp-edge list equals the dihedral-angle rule computed from the face normals, a negative limit is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="the smooth flag is set and the sharp edge list equals the dihedral rule plus the kept old marks", c_geo=None))
    R.append(dict(id="D8-BLENDER-OBJECT-0178", kind="shade", test="FamMeshOpsObject0178", op="ShadeSmoothByAngle", cases=[
        case_shade("cube, limit 180, old marks replaced (not kept)", cb, 180.0, False, [(0, 1), (2, 3)]),
        case_shade("tetra, limit 180, old marks replaced", tetra(), 180.0, False, [(0, 1)]),
        case_shade("fold of two quads at 90 degrees, limit 180", fold, 180.0, False, []),
        case_shade("sheet, limit 180", grid(2, 2), 180.0, False, [(1, 4)]),
        case_shade("non-finite limit", cb, float("nan"), False, [], throws=True)],
        statement='Shade Smooth on an object (kernel ShadeSmoothByAngle with a limit of 180 degrees and without the keep option): every face becomes smooth-shaded, no edge is sharp and the old sharp marks are replaced, for a cube, a tetrahedron, a folded pair of quads and a flat sheet; a limit that is not finite is refused with an invalid-argument error and the input mesh is not changed.',
        c_ok="the smooth flag is set and the sharp edge list is empty (old marks replaced)", c_geo=None))
    R.append(dict(id="D8-BLENDER-OBJECT-0176", kind="shade", test="FamMeshOpsObject0176", op="ShadeSmoothByAngle", cases=[
        case_shade("cube, limit 89.5 degrees: all 12 edges (90) are sharp", cb, 89.5, False, []),
        case_shade("cube, limit 90.5 degrees: none is sharp", cb, 90.5, False, []),
        case_shade("regular tetra, limit 109 degrees: all 6 edges (normals 109.47 apart) are sharp", rtetra(), 109.0, False, []),
        case_shade("regular tetra, limit 110 degrees: none is sharp", rtetra(), 110.0, False, []),
        case_shade("fold of two quads, limit 89.5: the fold edge is sharp", fold, 89.5, False, []),
        case_shade("fold of two quads, limit 90.5: none", fold, 90.5, False, []),
        case_shade("cube, limit exactly 90 degrees: edges exactly at the limit are not sharp", cb, 90.0, False, []),
        case_shade("three pages on one edge (an edge of three faces is never marked), limit 10", book, 10.0, False, []),
        case_shade("cube, limit 0 degrees: every edge with a turn is sharp", cb, 0.0, False, []),
        case_shade("flat sheet, limit 0: no turn, no sharp edge", grid(2, 2), 0.0, False, []),
        case_shade("cube, limit 89.5, old marks kept", cb, 89.5, True, [(0, 1)])],
        statement='Shade Auto Smooth (kernel ShadeSmoothByAngle with a limit angle) on a cube, a tetrahedron, a folded pair of quads and a flat sheet: every face is smooth-shaded and exactly the edges between two faces whose normals differ by more than the limit are marked sharp (an edge shared by three faces is never marked; a cube has 12 edges turning 90 degrees, none of them sharp at a limit of exactly 90, a regular tetrahedron 6 edges whose face normals differ by 180 - 70.53 = 109.47 degrees, a flat sheet none); the sharp-edge list equals the dihedral-angle rule computed from the face normals and the input mesh is not changed.',
        c_ok="the smooth flag is set and the sharp edge list equals the dihedral-angle rule", c_geo=None, no_throw=True))
    # ---- weights row
    R.append(dict(id="D8-BLENDER-OBJECT-0231", kind="weights", test="FamMeshOpsObject0231", op="NormalizeAllGroups", cases=[
        case_weights("three vertices, three groups, nothing locked", [[(0, 0.2), (1, 0.6)], [(0, 1.0), (1, 1.0), (2, 2.0)], [(2, 0.25)]], []),
        case_weights("group 0 locked: the others scale to fill the rest", [[(0, 0.5), (1, 0.25), (2, 0.25)], [(0, 0.2), (1, 0.6), (2, 0.2)]], [0]),
        case_weights("group 0 locked at 0.4, free weights 0.1 and 0.1 rescale to 0.3 each", [[(0, 0.4), (1, 0.1), (2, 0.1)]], [0]),
        case_weights("locked weights at 1 or more zero the free ones", [[(0, 1.0), (1, 0.5)], [(0, 0.75), (1, 0.5), (2, 0.5)]], [0, 1]),
        case_weights("all-zero and empty vertices stay", [[(0, 0.0), (1, 0.0)], [], [(1, 0.4)]], []),
        case_weights("free weights all zero, locked below 1: left as it is", [[(0, 0.3), (1, 0.0)]], [0]),
        case_weights("already normalised weights stay", [[(0, 0.25), (1, 0.75)]], []),
        case_weights("locked group out of range", [[(0, 0.5)]], [3], throws=True)],
        statement='Normalize All on vertex groups (kernel NormalizeAllGroups): for every vertex the weights over its groups are scaled so that they add up to 1, groups listed as locked keep their weights and the free ones scale to fill the rest (zero when the locked ones already add up to 1 or more), vertices without weights or with all-zero free weights stay, membership never changes; every weight equals the closed form, a locked group index out of range is refused with an invalid-argument error.',
        c_ok="every weight equals the closed form scaling and the memberships are unchanged", c_geo=None))
    return R

# ---------------------------------------------------------------- C++ emission
def f17(x):
    if isinstance(x, float) and math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    return "%.17g" % x

def pts_lit(pts):
    return "{" + ",".join("{%s,%s,%s}" % (f17(p[0]), f17(p[1]), f17(p[2])) for p in pts) + "}"

def faces_lit(F):
    return "{" + ",".join("{" + ",".join(str(i) for i in f) + "}" for f in F) + "}"

def ints_lit(v):
    return "{" + ",".join(str(i) for i in v) + "}"

def pairs_lit(v):
    return "{" + ",".join("{%d,%d}" % (a, b) for a, b in v) + "}"

def ftuples_lit(ft):
    return "{" + ",".join("{{%s},%d}" % (",".join(f17(x) for x in t[:6]), t[6]) for t in ft) + "}"

def emit_geo_case(c):
    ex = c.get("exp")
    if ex is None:
        exp = "{}"
        has = 0
    else:
        has = 1
        exp = "{%d,%d,%d,%s,%s,%d,%d,%s,%s}" % (ex["V"], ex["E"], ex["F"], f17(ex["area"]), f17(ex["volume"]), 1 if ex["closed"] else 0,
                                                   1 if ex["faces"] is not None else 0, pts_lit(ex["pts"]), ftuples_lit(ex["faces"]) if ex["faces"] is not None else "{}")
    return ('    {"%s", %d, {%s,%s}, %s, %s, %s, {%s,%s,%s}, %d, %d, %s, %d, %s, %s}' % (
        c["label"], c["op"], pts_lit(c["P"]), faces_lit(c["F"]), ints_lit(c["sel"]), pairs_lit(c["edges"]), f17(c["d"]),
        f17(c["vec"][0]), f17(c["vec"][1]), f17(c["vec"][2]), c["count"], c["ip"], "{" + ",".join(f17(x) for x in c["prm"]) + "}",
        1 if c["throws"] else 0, f17(c["tol"]), exp))

def emit_shade_case(c):
    return '    {"%s", {%s,%s}, %s, %d, %s, %d, %s}' % (c["label"], pts_lit(c["P"]), faces_lit(c["F"]), f17(c["angle"]), 1 if c["keep"] else 0,
                                                    pairs_lit(c["existing"]), 1 if c["throws"] else 0, pairs_lit(c["sharp"]))

def wl(v):
    return "{" + ",".join("{" + ",".join("{%d,%s}" % (g, f17(w)) for g, w in vert) + "}" for vert in v) + "}"

def emit_weights_case(c):
    return '    {"%s", %s, %s, %d, %s}' % (c["label"], wl(c["weights"]), ints_lit(c["locked"]), 1 if c["throws"] else 0, wl(c["exp"]))

def render(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_meshops.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (textbook construction of each operation), not from the C++ under test.",
            "#pragma once", '#include <limits>', '#include "../fam_meshops_types.h"', "", "namespace fammo {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_meshops.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_meshops_data.h through fam_meshops_support.h.",
             '#include "data/fam_meshops_data.h"', '#include "fam_meshops_support.h"', '#include "test_registry.h"', ""]
    for r in R:
        n = r["id"].split("-")[-1]
        var = "k%s" % n
        typ = {"geo": "GeoCase", "shade": "ShadeCase", "weights": "WeightCase"}[r["kind"]]
        emit = {"geo": emit_geo_case, "shade": emit_shade_case, "weights": emit_weights_case}[r["kind"]]
        data.append("static const std::vector<%s> %s_%s = {" % (typ, var, r["id"].split("-")[2].lower()))
        data.append(",\n".join(emit(c) for c in r["cases"]))
        data.append("};")
        data.append("")
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        vn = "%s_%s" % (var, r["id"].split("-")[2].lower())
        rid = r["id"]
        ctype = {"geo": "GeoCase", "shade": "ShadeCase", "weights": "WeightCase"}[r["kind"]]
        tests.append("  const std::vector<fammo::%s>& cases = fammo::%s;" % (ctype, vn))
        for cid, _text, call in clause_list(r):
            tests += ["  // clause: %s %s" % (rid, cid), "  fammo::%s(\"%s\", cases);" % (call, rid)]
        tests += ["}", ""]
    data.append("}  // namespace fammo")
    return "\n".join(data) + "\n", "\n".join(tests)

def clause_list(r):
    """(id, text, C++ call) per clause of a row; one list drives both the tests and the Register edit"""
    has_throw = any(c["throws"] for c in r["cases"])
    if r["kind"] == "geo":
        L = [("c1", r["c_ok"] + "; no vertex is left that no face uses", "CheckGeoCounts"), ("c2", r["c_geo"], "CheckGeoShape")]
        if has_throw:
            L.append(("c3", "an invalid input of the case table is refused with an invalid-argument error", "CheckGeoThrows"))
    elif r["kind"] == "shade":
        L = [("c1", r["c_ok"], "CheckShadeResult")]
        if has_throw:
            L.append(("c2", "an invalid limit of the case table is refused with an invalid-argument error", "CheckShadeThrows"))
    else:
        L = [("c1", r["c_ok"], "CheckWeightValues"), ("c2", "the group memberships of every vertex are unchanged", "CheckWeightMembership"),
             ("c3", "a locked group index out of range is refused with an invalid-argument error", "CheckWeightThrows")]
    return L

CORPUS = {
    "D8-BLENDER-MESH-0042": "cube, tetrahedron and 2x2 quad sheet",
    "D8-BLENDER-MESH-0040": "2x2 quad sheet and cube",
    "D8-BLENDER-MESH-0038": "cube, tetrahedron and 2x2 quad sheet",
    "D8-BLENDER-MESH-0039": "3x3 and 2x1 quad sheets",
    "D8-BLENDER-MESH-0044": "cube and tetrahedron",
    "D8-BLENDER-MESH-0047": "cube, tetrahedron and 3x3 quad sheet",
    "D8-BLENDER-MESH-0048": "cube, tetrahedron and 2x1 quad strip",
    "D8-BLENDER-MESH-0152": "a rectangle ring profile and a vertical line profile",
    "D8-BLENDER-MESH-0056": "cube and tetrahedron with faces left out, and open hexagonal, pentagonal, L-shaped and chevron-shaped prisms (upright, turned and shifted)",
    "D8-BLENDER-MESH-0060": "skew quads, a flat quad and triangles (upright, lifted, turned and shifted)",
    "D8-BLENDER-MESH-0055": "cube and 2x2 flat sheet, limit 180 degrees in five cases and 100 degrees in one",
    "D8-BLENDER-OBJECT-0178": "cube, tetrahedron, fold of two quads and 2x2 flat sheet, limit 180 degrees",
    "D8-BLENDER-OBJECT-0176": "cube, regular tetrahedron, fold of two quads, three-page book and 2x2 flat sheet",
    "D8-BLENDER-OBJECT-0231": "per-vertex group weight tables",
}
REST = {
    "D8-BLENDER-MESH-0042": "how the reference application treats neighbouring selected faces (merged walls or separate), attribute and UV propagation to the new faces, and the operator's own selection afterwards",
    "D8-BLENDER-MESH-0040": "the reference operator's handling of edge selections that share vertices (individual versus connected extrusion), the interactive move that follows it, and the selection it leaves",
    "D8-BLENDER-MESH-0038": "the reference operator's choice of what to extrude from the active selection mode (vertices, edges or faces), and the interactive move that follows",
    "D8-BLENDER-MESH-0039": "the interactive move after the extrusion with its constraint, orientation and proportional options, and the selection it leaves",
    "D8-BLENDER-MESH-0044": "the reference operator's own manifold handling: removing the faces that the extrusion covers, joining with neighbouring geometry, and its limits on depth",
    "D8-BLENDER-MESH-0047": "the reference operator's shrink/fatten after the extrusion, which moves vertices along their own vertex normals with optional even thickness, rather than the one group normal modelled here",
    "D8-BLENDER-MESH-0048": "the reference operator's repeat offset (a vector set by the view and transform), its step count semantics, and the selection it leaves",
    "D8-BLENDER-MESH-0152": "the reference operator's centre and axis taken from the cursor and view, optional duplication, merging of the seam, and its angle and step semantics",
    "D8-BLENDER-MESH-0056": "the reference operator's choice of triangulation (beauty, fixed, or by selected edges), filling of loops that are not simple or not planar, and attribute and UV handling",
    "D8-BLENDER-MESH-0060": "the reference operator's best-fit plane through any vertex selection (not only the corners of one face), its axis options, and its interactive factor",
    "D8-BLENDER-MESH-0055": "the reference application's storage of smooth shading (custom normals and attributes), scoping to the selected faces, and the effect on existing sharp marks beyond the kept-edge rule modelled here",
    "D8-BLENDER-OBJECT-0178": "the reference application's storage of smooth shading on objects, scoping to the selected objects, and the interplay with modifiers",
    "D8-BLENDER-OBJECT-0176": "the reference operator's exact angle comparison and tolerance, scoping to selected objects, and its attribute and modifier representation of the sharp edges",
    "D8-BLENDER-OBJECT-0231": "the reference operator's options (lock the active group, subset of groups), scoping to selected objects and vertex selections, and its handling of groups on several objects",
}
SPLIT_NO = {}

def split_id(rid):
    if rid not in SPLIT_NO:
        SPLIT_NO[rid] = "D8-BLENDER-SPLITB-%d" % (3301 + len(SPLIT_NO))
    return SPLIT_NO[rid]

def row_json(r):
    n = r["id"]
    clauses = [(cid, text) for cid, text, _ in clause_list(r)]
    if r["kind"] == "geo":
        tol = {"class": "ABS", "threshold": "1e-4 on areas and volumes, positions and face tuples; counts and flags exact"}
        corpus = "%d table cases on cubes, tetrahedra, quad sheets and a hexagonal prism, expected values from tools/xo/family_harness/gen_meshops.py" % len(r["cases"])
    elif r["kind"] == "shade":
        tol = {"class": "EXACT", "threshold": "sharp edge lists and flags equal the dihedral rule exactly (limits chosen away from the knife edge)"}
        corpus = "%d table cases on a cube, a tetrahedron, a fold of two quads and a flat sheet, expected sharp edges from tools/xo/family_harness/gen_meshops.py" % len(r["cases"])
    else:
        tol = {"class": "ABS", "threshold": "1e-6 on float weights"}
        corpus = "%d table cases of per-vertex group weights, expected values from tools/xo/family_harness/gen_meshops.py" % len(r["cases"])
    if n in CORPUS:
        corpus = "%d table cases on %s, expected values from tools/xo/family_harness/gen_meshops.py" % (len(r["cases"]), CORPUS[n])
    sid = split_id(n)
    return {"id": n, "split_id": sid, "rest": REST[n], "op": r["op"], "test": "extra::" + r["test"], "statement": r["statement"],
            "clauses": [{"id": a, "text": b} for a, b in clauses], "corpus": corpus, "tolerance": tol,
            "notes": "P1 meshops 2026-12-23: table-driven family test (tests/extra/fam_meshops_tests.cpp, data from tools/xo/family_harness/gen_meshops.py); statement narrowed to the closed-form property the table pins for the kernel function %s; the part not pinned lives in %s; the operations take the mesh by const reference, so that the input is unchanged is an API guarantee that this test does not check; comparison with Blender's own output data is not claimed." % (r["op"], sid)}

def narrow(r):
    r["statement"] = re.sub(r",? and the input mesh is not changed", "", r["statement"])
    r["statement"] = r["statement"].replace("with a limit of 180 degrees or more)", "tested at a limit of 180 degrees and, in one case, 100 degrees)")
    return r

def build_outputs():
    R = [narrow(r) for r in rows()]
    data, tests = render(R)
    return {OUT_DATA: data, OUT_TESTS: tests, OUT_ROWS: json.dumps([row_json(r) for r in R], indent=1, sort_keys=True) + "\n"}

def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p).read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            sys.exit(1)
        print("meshops outputs up to date")
        return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as fh:
            fh.write(t)
        print("wrote", os.path.relpath(p, ROOT))

if __name__ == "__main__":
    main()
