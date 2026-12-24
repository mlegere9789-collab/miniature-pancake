#!/usr/bin/env python3
"""Oracle generator of the modifiers family (kernel functions in dino8-kernel/src/modifiers_sq29.cpp): closed-form models of twenty
stack modifiers (cast, displace, lattice, warp, wave, shrinkwrap, curve bend, armature, anchor, Laplacian smooth, UV project, UV warp,
weight mix, subdivision, multires-style flat subdivision, wireframe, skin, block remesh, normal edit, weighted normals).

Every expected value is computed here, in pure Python, from the textbook construction or a closed form -- never by calling the C++
under test.  Independent constructions: quaternion rotation for the armature, line-offset intersection for the wireframe, inequalities
of the solid for the block remesh (the C++ uses face planes), weight sums over the 8 lattice corners, Euler recurrences for counts.
The sanity pass asserts the closed forms (cube Catmull-Clark vertex 5/9 and counts, frustum volumes, sphere/cube counts).
Outputs (byte-identical on re-run):
  dino8-kernel/tests/extra/data/fam_modifiers_data.h   tables
  dino8-kernel/tests/extra/fam_modifiers_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/modifiers_rows.json          Register edits (statement, acceptance, notes, clauses, remainder text)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import copy, json, math, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_modifiers_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_modifiers_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/modifiers_rows.json")
TOL = 1e-12
NAN = float("nan")
INF = float("inf")
PI = math.pi

# ---------------------------------------------------------------- vectors
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a):
    n = norm(a)
    return mul(a, 1.0 / n)
def unit0(a):
    n = norm(a)
    return mul(a, 1.0 / n) if n > 0 else (0.0, 0.0, 0.0)
def lerp(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
def vsum(vs):
    r = (0.0, 0.0, 0.0)
    for v in vs:
        r = add(r, v)
    return r
def centroid(vs): return mul(vsum(vs), 1.0 / len(vs))

# ---------------------------------------------------------------- meshes
def cube(s=1.0):
    P = [(s * (1 if i & 1 else -1), s * (1 if i & 2 else -1), s * (1 if i & 4 else -1)) for i in range(8)]
    F = [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]]
    return P, orient_out(P, F)

def box(a, b, c):
    P, F = cube(1.0)
    return [(p[0] * a, p[1] * b, p[2] * c) for p in P], F

def orient_out(P, F):
    m = centroid(P)
    out = []
    for f in F:
        n = varea(P, f)
        c = centroid([P[i] for i in f])
        out.append(list(f) if dot(n, sub(c, m)) > 0 else list(reversed(f)))
    return out

def tetra():
    P = [(1.0, 1.0, 1.0), (1.0, -1.0, -1.0), (-1.0, 1.0, -1.0), (-1.0, -1.0, 1.0)]
    return P, orient_out(P, [[0, 1, 2], [0, 1, 3], [0, 2, 3], [1, 2, 3]])

def tet3():
    P = [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (0.0, 2.0, 0.0), (0.0, 0.0, 1.0)]
    return P, orient_out(P, [[0, 1, 2], [0, 1, 3], [0, 2, 3], [1, 2, 3]])

def octa(r):
    P = [(r, 0.0, 0.0), (-r, 0.0, 0.0), (0.0, r, 0.0), (0.0, -r, 0.0), (0.0, 0.0, r), (0.0, 0.0, -r)]
    F = [[a, b, c] for a in (0, 1) for b in (2, 3) for c in (4, 5)]
    return P, orient_out(P, F)

def grid(nx, ny, size=1.0):
    P = [(i * size, j * size, 0.0) for j in range(ny + 1) for i in range(nx + 1)]
    F = [[j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i] for j in range(ny) for i in range(nx)]
    return P, F

def prism(n, h=1.0, r=1.0):
    P = [(r * math.cos(2 * PI * k / n), r * math.sin(2 * PI * k / n), z) for z in (0.0, h) for k in range(n)]
    F = [[k, (k + 1) % n, n + (k + 1) % n, n + k] for k in range(n)] + [list(range(n - 1, -1, -1)), [n + k for k in range(n)]]
    return P, F

def varea(P, f):
    s = (0.0, 0.0, 0.0)
    for i in range(len(f)):
        s = add(s, cross(P[f[i]], P[f[(i + 1) % len(f)]]))
    return mul(s, 0.5)

def used_vertices(F):
    return sorted({i for f in F for i in f})

def measure(P, F):
    """V (used), E, F, area, volume of a polygon soup: fan triangles for area and volume"""
    V = len(used_vertices(F))
    edges = set()
    for f in F:
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            edges.add((min(a, b), max(a, b)))
    area = 0.0
    vol = 0.0
    for f in F:
        for k in range(1, len(f) - 1):
            a, b, c = P[f[0]], P[f[k]], P[f[k + 1]]
            area += 0.5 * norm(cross(sub(b, a), sub(c, a)))
            vol += dot(a, cross(b, c)) / 6.0
    return [V, len(edges), len(F), area, vol]

# ---------------------------------------------------------------- oracles (point maps)
def o_cast(pts, shape, factor, radius, c):
    out = []
    for p in pts:
        d = sub(p, c)
        t = p
        if shape == 0:
            n = norm(d)
            if n > 0:
                t = add(c, mul(d, radius / n))
        elif shape == 1:
            n = math.hypot(d[0], d[1])
            if n > 0:
                t = (c[0] + d[0] * radius / n, c[1] + d[1] * radius / n, p[2])
        else:
            m = max(abs(d[0]), abs(d[1]), abs(d[2]))
            if m > 0:
                t = add(c, mul(d, radius / m))
        out.append(tuple(p[i] + factor * (t[i] - p[i]) for i in range(3)))
    return out

def vnormals(P, F):
    acc = [(0.0, 0.0, 0.0)] * len(P)
    for f in F:
        a = varea(P, f)
        for i in f:
            acc[i] = add(acc[i], a)
    return [unit0(a) for a in acc]

def o_displace(P, F, d, strength, mid, ramp, value, axis, lo, hi):
    nrm = vnormals(P, F)
    out = []
    for i, p in enumerate(P):
        t = value
        if ramp:
            t = min(1.0, max(0.0, (p[axis] - lo) / (hi - lo)))
        dv = nrm[i] if d == 0 else [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)][d - 1]
        out.append(add(p, mul(dv, (t - mid) * strength)))
    return out

def o_lattice(pts, lo, hi, n, ctrl):
    out = []
    for p in pts:
        cells = []
        for a in range(3):
            u = min(1.0, max(0.0, (p[a] - lo[a]) / (hi[a] - lo[a])))
            s = u * (n[a] - 1)
            i = min(int(math.floor(s)), n[a] - 2)
            cells.append((i, s - i))
        r = (0.0, 0.0, 0.0)
        for dk in (0, 1):
            for dj in (0, 1):
                for di in (0, 1):
                    w = (cells[0][1] if di else 1 - cells[0][1]) * (cells[1][1] if dj else 1 - cells[1][1]) * (cells[2][1] if dk else 1 - cells[2][1])
                    q = ctrl[(cells[0][0] + di) + n[0] * ((cells[1][0] + dj) + n[1] * (cells[2][0] + dk))]
                    r = add(r, mul(q, w))
        out.append(r)
    return out

def falloff(kind, t):
    if kind == 0:
        return 1.0
    if t >= 1:
        return 0.0
    return [None, 1 - t, 1 - (3 * t * t - 2 * t ** 3), math.sqrt(1 - t), math.sqrt(1 - t * t), (1 - t) ** 2][kind]

def o_warp(pts, fr, to, radius, kind, strength):
    return [add(p, mul(sub(to, fr), strength * falloff(kind, norm(sub(p, fr)) / radius))) for p in pts]

def o_wave(pts, axis, x0, y0, height, width, speed, time, phase, fall):
    out = []
    for p in pts:
        d = [p[0] - x0, p[1] - y0, math.hypot(p[0] - x0, p[1] - y0)][axis]
        damp = max(0.0, 1.0 - abs(d) / fall) if fall > 0 else 1.0
        out.append((p[0], p[1], p[2] + height * damp * math.sin(2 * PI * (d - speed * time) / width + phase)))
    return out

def o_plane(pts, q, n, off):
    n = unit(n)
    out = []
    for p in pts:
        s = dot(sub(p, q), n)
        side = -1.0 if s < 0 else 1.0
        out.append(add(sub(p, mul(n, s)), mul(n, side * off)))
    return out

def o_sphere(pts, c, R, off):
    out = []
    for p in pts:
        d = sub(p, c)
        n = norm(d)
        out.append(p if n == 0 else add(c, mul(d, (R + off) / n)))
    return out

def o_curve(pts, R):
    return [((R - p[1]) * math.sin(p[0] / R), R - (R - p[1]) * math.cos(p[0] / R), p[2]) for p in pts]

def qrot(v, axis, ang):
    k = unit(axis)
    w = math.cos(ang / 2.0)
    q = mul(k, math.sin(ang / 2.0))
    t = mul(cross(q, v), 2.0)
    return add(add(v, mul(t, w)), cross(q, t))

def o_arm(pts, bones, bw):
    out = []
    for p, ws in zip(pts, bw):
        tot = sum(w for _, w in ws)
        if tot <= 0:
            out.append(p)
            continue
        acc = (0.0, 0.0, 0.0)
        for b, w in ws:
            pv, ax, tr, ang = bones[b][0:3], bones[b][3:6], bones[b][6:9], bones[b][9]
            img = add(add(pv, qrot(sub(p, pv), ax, ang)), tr)
            acc = add(acc, mul(img, w / tot))
        out.append(acc)
    return out

def o_anchor(pts, c, tr, scale, radius, kind, strength, vw):
    out = []
    for i, p in enumerate(pts):
        q = add(add(c, mul(sub(p, c), scale)), tr)
        w = (vw[i] if vw else 1.0) * falloff(kind, norm(sub(p, c)) / radius)
        out.append(add(p, mul(sub(q, p), strength * w)))
    return out

def o_lap(P, F, lam, iters, vw):
    nb = [set() for _ in P]
    for f in F:
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            nb[a].add(b)
            nb[b].add(a)
    cur = list(P)
    for _ in range(iters):
        nxt = list(cur)
        for i in range(len(cur)):
            if nb[i]:
                m = centroid([cur[j] for j in sorted(nb[i])])
                nxt[i] = add(cur[i], mul(sub(m, cur[i]), lam * (vw[i] if vw else 1.0)))
        cur = nxt
    return cur

def o_uvproject(pts, o, eu, ev, su, sv, ou, ov):
    eu, ev = unit(eu), unit(ev)
    return [(dot(sub(p, o), eu) / su + ou, dot(sub(p, o), ev) / sv + ov, 0.0) for p in pts]

def o_uvwarp(uvs, cu, cv, su, sv, ang, ou, ov):
    out = []
    for t in uvs:
        a, b = (t[0] - cu) * su, (t[1] - cv) * sv
        out.append((cu + a * math.cos(ang) - b * math.sin(ang) + ou, cv + a * math.sin(ang) + b * math.cos(ang) + ov, 0.0))
    return out

MIXES = ["replace", "add", "sub", "mul", "div", "diff", "avg"]
SETS = ["all", "a", "b", "either", "both"]

def o_mix(a, b, mode, st, fac):
    out = []
    for x, y in zip(a, b):
        ina = {"all": True, "a": x > 0, "b": y > 0, "either": x > 0 or y > 0, "both": x > 0 and y > 0}[st]
        if not ina:
            out.append(x)
            continue
        m = {"replace": y, "add": x + y, "sub": x - y, "mul": x * y, "div": (x / y if y > 0 else x), "diff": abs(x - y), "avg": (x + y) / 2.0}[mode]
        out.append(min(1.0, max(0.0, x + fac * (m - x))))
    return out

# ---------------------------------------------------------------- oracle: subdivision
def subdiv_once(P, F, smooth):
    eid, ends, efaces = {}, [], []
    for fi, f in enumerate(F):
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            key = (min(a, b), max(a, b))
            if key not in eid:
                eid[key] = len(ends)
                ends.append(key)
                efaces.append([])
            efaces[eid[key]].append(fi)
    assert all(len(x) <= 2 for x in efaces)
    fp = [centroid([P[i] for i in f]) for f in F]
    mid = [mul(add(P[a], P[b]), 0.5) for a, b in ends]
    ep = []
    for e, (a, b) in enumerate(ends):
        if smooth and len(efaces[e]) == 2:
            ep.append(mul(vsum([P[a], P[b], fp[efaces[e][0]], fp[efaces[e][1]]]), 0.25))
        else:
            ep.append(mid[e])
    vp = list(P)
    if smooth:
        for v in range(len(P)):
            es = [e for e, (a, b) in enumerate(ends) if v in (a, b)]
            fs = [fi for fi, f in enumerate(F) if v in f]
            bd = [e for e in es if len(efaces[e]) == 1]
            if len(bd) == 2:
                far = [ends[e][0] if ends[e][1] == v else ends[e][1] for e in bd]
                vp[v] = mul(add(mul(P[v], 6.0), add(P[far[0]], P[far[1]])), 1.0 / 8.0)
            elif not bd and es:
                n = len(es)
                Fa = centroid([fp[fi] for fi in fs])
                Ra = centroid([mid[e] for e in es])
                vp[v] = mul(vsum([Fa, mul(Ra, 2.0), mul(P[v], n - 3.0)]), 1.0 / n)
    nv, nf = len(P), len(F)
    newP = vp + fp + ep
    newF = []
    for fi, f in enumerate(F):
        n = len(f)
        for i in range(n):
            e1 = eid[(min(f[i], f[(i + 1) % n]), max(f[i], f[(i + 1) % n]))]
            e0 = eid[(min(f[(i - 1) % n], f[i]), max(f[(i - 1) % n], f[i]))]
            newF.append([f[i], nv + nf + e1, nv + fi, nv + nf + e0])
    return newP, newF

def o_subdiv(P, F, levels, smooth):
    for _ in range(levels):
        P, F = subdiv_once(P, F, smooth)
    return P, F

# ---------------------------------------------------------------- oracle: wireframe (offset lines, intersected)
def o_wire(P, F, t):
    outP = list(P)
    outF = []
    for f in F:
        n = len(f)
        pts = [P[i] for i in f]
        nf = unit(varea(P, f))
        lines = []
        for i in range(n):
            d = unit(sub(pts[(i + 1) % n], pts[i]))
            inward = cross(nf, d)
            lines.append((add(pts[i], mul(inward, t)), d))
        q = []
        for i in range(n):
            a1, d1 = lines[(i - 1) % n]
            a2, d2 = lines[i]
            cr = cross(d1, d2)
            s = dot(cross(sub(a2, a1), d2), cr) / dot(cr, cr)
            q.append(add(a1, mul(d1, s)))
        base = len(outP)
        outP += q
        for i in range(n):
            j = (i + 1) % n
            outF.append([f[i], f[j], base + j, base + i])
    return outP, outF

# ---------------------------------------------------------------- oracle: skin
def o_skin(pts, radii):
    d = unit(sub(pts[1], pts[0]))
    ax, ay, az = abs(d[0]), abs(d[1]), abs(d[2])
    e = (1.0, 0.0, 0.0) if (ax <= ay and ax <= az) else ((0.0, 1.0, 0.0) if ay <= az else (0.0, 0.0, 1.0))
    u = unit(cross(d, e))
    v = cross(d, u)
    su, sv = [1, -1, -1, 1], [1, 1, -1, -1]
    P = []
    for p, r in zip(pts, radii):
        for k in range(4):
            P.append(add(p, add(mul(u, su[k] * r), mul(v, sv[k] * r))))
    F = []
    for i in range(len(pts) - 1):
        for k in range(4):
            F.append([4 * i + k, 4 * i + (k + 1) % 4, 4 * (i + 1) + (k + 1) % 4, 4 * (i + 1) + k])
    last = 4 * (len(pts) - 1)
    F.append([3, 2, 1, 0])
    F.append([last, last + 1, last + 2, last + 3])
    return P, F

# ---------------------------------------------------------------- oracle: block remesh from inequalities of the solid
def o_remesh(inside, bbox, h, o):
    lo, cnt = [], []
    for a in range(3):
        lo.append(int(math.floor((bbox[0][a] - o[a]) / h)))
        cnt.append(int(math.ceil((bbox[1][a] - o[a]) / h)) - lo[a])
    solid = set()
    for i in range(cnt[0]):
        for j in range(cnt[1]):
            for k in range(cnt[2]):
                c = (o[0] + (lo[0] + i + 0.5) * h, o[1] + (lo[1] + j + 0.5) * h, o[2] + (lo[2] + k + 0.5) * h)
                if inside(c):
                    solid.add((i, j, k))
    nodes, edges, faces = set(), set(), 0
    steps = [(-1, 0, 0), (1, 0, 0), (0, -1, 0), (0, 1, 0), (0, 0, -1), (0, 0, 1)]
    for (i, j, k) in solid:
        for d, (a, b, c) in enumerate(steps):
            if (i + a, j + b, k + c) in solid:
                continue
            faces += 1
            ax = d // 2
            side = 1 if d % 2 else 0
            others = [x for x in range(3) if x != ax]
            cs = []
            for (u, v) in ((0, 0), (1, 0), (1, 1), (0, 1)):
                q = [0, 0, 0]
                q[ax] = (i, j, k)[ax] + side
                q[others[0]] = (i, j, k)[others[0]] + u
                q[others[1]] = (i, j, k)[others[1]] + v
                cs.append(tuple(q))
            nodes.update(cs)
            for t in range(4):
                x, y = cs[t], cs[(t + 1) % 4]
                edges.add((min(x, y), max(x, y)))
    bb = []
    if solid:
        for a in range(3):
            bb.append(o[a] + (lo[a] + min(c[a] for c in solid)) * h)
        for a in range(3):
            bb.append(o[a] + (lo[a] + max(c[a] for c in solid) + 1) * h)
    return [len(nodes), len(edges), faces, faces * h * h, len(solid) * h ** 3] + bb, len(solid)

# ---------------------------------------------------------------- oracle: normals
def o_nedit(pts, cur, mode, tgt, mix, inv):
    out = []
    for p, c in zip(pts, cur):
        d = unit0(sub(p, tgt) if mode == 0 else sub(tgt, p))
        if inv:
            d = mul(d, -1.0)
        s = add(mul(c, 1.0 - mix), mul(d, mix))
        out.append(unit(s) if norm(s) > 0 else c)
    return out

def o_wnormals(P, F, mode):
    acc = [(0.0, 0.0, 0.0)] * len(P)
    for f in F:
        va = varea(P, f)
        area = norm(va)
        if area <= 0:
            continue
        n = mul(va, 1.0 / area)
        m = len(f)
        for i in range(m):
            p = P[f[i]]
            a = unit(sub(P[f[i - 1]], p))
            b = unit(sub(P[f[(i + 1) % m]], p))
            ang = math.acos(max(-1.0, min(1.0, dot(a, b))))
            w = [area, ang, area * ang][mode]
            acc[f[i]] = add(acc[f[i]], mul(n, w))
    return [unit0(a) for a in acc]

# ---------------------------------------------------------------- case builder
def case(label, pts=(), faces=(), prm=(), aux=(), w1=(), w2=(), bones=(), bw=(), throws=False, tol=TOL, exp_pts=None, exp_faces=None,
         num=None, mask=0, exp_w=None):
    return {"label": label, "pts": [tuple(p) for p in pts], "faces": [list(f) for f in faces], "prm": list(prm), "aux": [tuple(p) for p in aux],
            "w1": list(w1), "w2": list(w2), "bones": [list(b) for b in bones], "bw": [[(b, w) for b, w in x] for x in bw], "throws": 1 if throws else 0,
            "tol": tol, "exp_pts": None if exp_pts is None else [tuple(p) for p in exp_pts], "exp_faces": None if exp_faces is None else [list(f) for f in exp_faces],
            "num": num, "mask": mask, "exp_w": None if exp_w is None else list(exp_w)}

PENDING = [None]

def _setter(kind, i, j=0):
    def f(c, k, v):
        if kind == "pts":
            q = list(c["pts"][i]); q[k] = v; c["pts"][i] = tuple(q)
        elif kind == "aux":
            q = list(c["aux"][i]); q[k] = v; c["aux"][i] = tuple(q)
        elif kind == "prm":
            c["prm"][i + k] = v
        else:
            c["bones"][i][j + k] = v
    return f

def fin(cs, specs, pick=lambda c: True):
    """Appends refusal cases: a NaN or an infinity in each of x, y and z of each listed vector of the first valid case."""
    base = next(c for c in cs if not c["throws"] and pick(c))
    names = []
    for what, st in specs:
        names.append(what)
        for k, ax in enumerate("xyz"):
            for bad, bn in ((NAN, "NaN"), (INF, "+infinity")):
                c = copy.deepcopy(base)
                st(c, k, bad)
                c["label"] = "%s %s coordinate %s refused" % (what, ax, bn)
                c["throws"] = 1; c["exp_pts"] = None; c["exp_faces"] = None; c["num"] = None; c["mask"] = 0; c["exp_w"] = None
                cs.append(c)
    PENDING[0] = "a NaN and an infinity in each of the x, y and z coordinates of %s are refused with an invalid-argument error as well" % ", ".join(names)
    return cs

# ---------------------------------------------------------------- the rows (cases per row)
ROWS = []

def row(**kw):
    ROWS.append(kw)

def rows_cast():
    cs = []
    pts = [(1.0, 0.0, 0.0), (0.0, 3.0, 0.0), (1.0, 2.0, 2.0), (0.0, 0.0, 0.0), (-4.0, 0.0, 3.0)]
    for shape, nm in ((0, "sphere"), (1, "cylinder"), (2, "cuboid")):
        for fac in (1.0, 0.5, 0.0, -0.5, 2.0):
            c = (0.0, 0.0, 0.0)
            cs.append(case("%s factor %g radius 2" % (nm, fac), pts, prm=[shape, fac, 2.0, *c], exp_pts=o_cast(pts, shape, fac, 2.0, c)))
    cen = (1.0, -2.0, 10.0)
    pts2 = [(4.0, 2.0, 7.0), (1.0, -2.0, 5.0), (1.0, -2.0, 10.0), (-2.0, -6.0, 1.0), (3.0, -2.0, 11.0), (1.5, 0.5, 12.0), (2.0, -1.0, 11.0)]
    for shape, nm in ((0, "sphere"), (1, "cylinder"), (2, "cuboid")):
        cs.append(case("%s off-centre (1,-2,10) radius 5 factor 0.75" % nm, pts2, prm=[shape, 0.75, 5.0, *cen], exp_pts=o_cast(pts2, shape, 0.75, 5.0, cen)))
    tie = [(2.0, 2.0, 2.0), (3.0, -3.0, 1.0), (1.0, 4.0, -4.0)]
    cs.append(case("cuboid ties between axes", tie, prm=[2, 1.0, 1.0, 0.0, 0.0, 0.0], exp_pts=o_cast(tie, 2, 1.0, 1.0, (0.0, 0.0, 0.0))))
    cs.append(case("sphere with no points", [], prm=[0, 1.0, 1.0, 0.0, 0.0, 0.0], exp_pts=[]))
    for r, nm in ((0.0, "zero"), (-1.0, "negative"), (NAN, "NaN"), (INF, "infinite")):
        cs.append(case("radius %s refused" % nm, [(1.0, 0.0, 0.0)], prm=[0, 1.0, r, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("factor NaN refused", [(1.0, 0.0, 0.0)], prm=[0, NAN, 1.0, 0.0, 0.0, 0.0], throws=True))
    for k in range(3):
        p = [0.0, 0.0, 0.0]
        p[k] = NAN
        cs.append(case("point coordinate %d NaN refused" % k, [(1.0, 1.0, 1.0), tuple(p)], prm=[0, 1.0, 1.0, 0.0, 0.0, 0.0], throws=True))
        c = [0.0, 0.0, 0.0]
        c[k] = INF
        cs.append(case("centre coordinate %d infinite refused" % k, [(1.0, 1.0, 1.0)], prm=[0, 1.0, 1.0, *c], throws=True))
    return cs

def rows_displace():
    cs = []
    P, F = cube(1.0)
    s3 = 1.0 / math.sqrt(3.0)
    cs.append(case("normal direction, constant 1, midlevel 0.5, strength 2: one unit out", P, F, prm=[0, 2.0, 0.5, 0, 1.0, 0, 0.0, 1.0],
                   exp_pts=o_displace(P, F, 0, 2.0, 0.5, 0, 1.0, 0, 0.0, 1.0)))
    cs.append(case("normal direction, constant 0, midlevel 0.5, strength 2: one unit in", P, F, prm=[0, 2.0, 0.5, 0, 0.0, 0, 0.0, 1.0],
                   exp_pts=o_displace(P, F, 0, 2.0, 0.5, 0, 0.0, 0, 0.0, 1.0)))
    cs.append(case("texture equal to midlevel moves nothing", P, F, prm=[0, 7.0, 0.3, 0, 0.3, 0, 0.0, 1.0], exp_pts=P))
    cs.append(case("negative strength reverses", P, F, prm=[0, -1.5, 0.0, 0, 1.0, 0, 0.0, 1.0], exp_pts=o_displace(P, F, 0, -1.5, 0.0, 0, 1.0, 0, 0.0, 1.0)))
    for d, nm in ((1, "x"), (2, "y"), (3, "z")):
        cs.append(case("direction %s, constant 0.75, midlevel 0.25, strength 4" % nm, P, F, prm=[d, 4.0, 0.25, 0, 0.75, 0, 0.0, 1.0],
                       exp_pts=o_displace(P, F, d, 4.0, 0.25, 0, 0.75, 0, 0.0, 1.0)))
    for ax in range(3):
        cs.append(case("ramp along axis %d from -1 to 1, midlevel 0.5, strength 2, along z" % ax, P, F, prm=[3, 2.0, 0.5, 1, 0.0, ax, -1.0, 1.0],
                       exp_pts=o_displace(P, F, 3, 2.0, 0.5, 1, 0.0, ax, -1.0, 1.0)))
    cs.append(case("ramp clamps below and above its range", P, F, prm=[3, 1.0, 0.0, 1, 0.0, 0, -0.5, 0.5], exp_pts=o_displace(P, F, 3, 1.0, 0.0, 1, 0.0, 0, -0.5, 0.5)))
    Q = [(-2.0, 0.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (3.0, 0.0, 0.0)]
    cs.append(case("ramp interior values on a vertex row (lo -2, hi 2)", Q, [[0, 1, 2]], prm=[3, 2.0, 0.0, 1, 0.0, 0, -2.0, 2.0],
                   exp_pts=o_displace(Q, [[0, 1, 2]], 3, 2.0, 0.0, 1, 0.0, 0, -2.0, 2.0)))
    T, TF = tet3()
    cs.append(case("normal direction on a tetrahedron with unequal faces (area-weighted vertex normals)", T, TF, prm=[0, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0],
                   exp_pts=o_displace(T, TF, 0, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0)))
    G, GF = grid(2, 1)
    G2 = G + [(5.0, 5.0, 5.0)]
    cs.append(case("a vertex of no face has no normal and does not move", G2, GF, prm=[0, 3.0, 0.0, 0, 1.0, 0, 0.0, 1.0],
                   exp_pts=o_displace(G2, GF, 0, 3.0, 0.0, 0, 1.0, 0, 0.0, 1.0)))
    cs.append(case("plane sheet moves along its +z normal", G, GF, prm=[0, 2.0, 0.0, 0, 1.0, 0, 0.0, 1.0], exp_pts=o_displace(G, GF, 0, 2.0, 0.0, 0, 1.0, 0, 0.0, 1.0)))
    base = dict(P=P, F=F)
    nrm = lambda label, P_, F_: cs.append(case(label, P_, F_, prm=[-1], exp_pts=vnormals(P_, F_)))
    nrm("vertex normals of the cube are (+-1,+-1,+-1)/sqrt3", P, F)
    nrm("vertex normals of the unequal tetrahedron are the area-weighted ones", T, TF)
    nrm("vertex normals of a sheet are +z and a vertex of no face has the zero vector", G2, GF)
    cs.append(case("vertex normals of two opposite faces on a shared edge cancel to the zero vector", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2], [0, 2, 1]], prm=[-1], exp_pts=[(0.0, 0.0, 0.0)] * 3))
    cs.append(case("vertex normals with a face of two corners refused", P, [[0, 1]], prm=[-1], throws=True))
    cs.append(case("vertex normals with a first corner out of range refused", P, [[8, 0, 1]], prm=[-1], throws=True))
    cs.append(case("vertex normals with a non-finite vertex refused", [(0.0, NAN, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[-1], throws=True))
    cs.append(case("first corner out of range refused", P, [[8, 0, 1]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("first corner negative refused", P, [[-1, 0, 1]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("ramp range empty (hi = lo) refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 0, 1.0, 1.0], throws=True))
    cs.append(case("ramp range reversed refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 0, 1.0, 0.0], throws=True))
    cs.append(case("ramp axis 3 refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 3, 0.0, 1.0], throws=True))
    cs.append(case("ramp axis -1 refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, -1, 0.0, 1.0], throws=True))
    cs.append(case("ramp range NaN refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 0, 0.0, NAN], throws=True))
    cs.append(case("ramp lower end -infinity refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 0, -INF, 1.0], throws=True))
    cs.append(case("ramp upper end +infinity refused", P, F, prm=[1, 1.0, 0.0, 1, 0.0, 0, 0.0, INF], throws=True))
    cs.append(case("strength NaN refused", P, F, prm=[1, NAN, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("midlevel infinite refused", P, F, prm=[1, 1.0, INF, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("constant texture NaN refused", P, F, prm=[1, 1.0, 0.0, 0, NAN, 0, 0.0, 1.0], throws=True))
    cs.append(case("face of two corners refused", P, [[0, 1]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("corner index equal to the vertex count refused", P, [[0, 1, 8]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("negative corner index refused", P, [[0, 1, -1]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("repeated corner refused", P, [[0, 1, 0]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    cs.append(case("non-finite vertex refused", [(0.0, NAN, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[1, 1.0, 0.0, 0, 1.0, 0, 0.0, 1.0], throws=True))
    return cs

LAT_BOX = ((-1.0, -1.0, -1.0), (1.0, 1.0, 1.0))

def lat_ctrl(n, f):
    return [f((i / (n[0] - 1.0)), (j / (n[1] - 1.0)), (k / (n[2] - 1.0))) for k in range(n[2]) for j in range(n[1]) for i in range(n[0])]

def rows_lattice():
    cs = []
    lo, hi = LAT_BOX
    pts = [(0.0, 0.0, 0.0), (-1.0, -1.0, -1.0), (1.0, 1.0, 1.0), (0.5, -0.25, 0.75), (-0.8, 0.3, 0.1), (1.0, -1.0, 0.0)]
    outside = pts + [(3.0, 0.0, 0.0), (0.0, -2.0, 5.0), (-9.0, 9.0, -9.0)]

    def mk(label, n, fn, ps=pts, lo_=lo, hi_=hi):
        ctrl = lat_ctrl(n, lambda u, v, w: fn(lo_[0] + u * (hi_[0] - lo_[0]), lo_[1] + v * (hi_[1] - lo_[1]), lo_[2] + w * (hi_[2] - lo_[2]), u, v, w))
        cs.append(case(label, ps, prm=[*lo_, *hi_, *n], aux=ctrl, exp_pts=o_lattice(ps, lo_, hi_, n, ctrl)))
    mk("2x2x2 lattice left at rest returns the points", (2, 2, 2), lambda x, y, z, u, v, w: (x, y, z))
    mk("2x2x2 lattice scaled by 2", (2, 2, 2), lambda x, y, z, u, v, w: (2 * x, 2 * y, 2 * z))
    mk("2x2x2 lattice translated by (1,2,3)", (2, 2, 2), lambda x, y, z, u, v, w: (x + 1, y + 2, z + 3))
    mk("2x2x2 lattice with one corner pulled out (trilinear)", (2, 2, 2), lambda x, y, z, u, v, w: (x + (1.5 if (u, v, w) == (1, 1, 1) else 0.0), y, z + (-0.5 if (u, v, w) == (1, 0, 1) else 0.0)))
    mk("2x2x2 lattice sheared in z by x*y", (2, 2, 2), lambda x, y, z, u, v, w: (x, y, z + 0.5 * x * y))
    mk("3x2x2 lattice with its middle column raised (cell choice along x)", (3, 2, 2), lambda x, y, z, u, v, w: (x, y, z + (1.0 if u == 0.5 else 0.0)))
    mk("2x3x2 lattice with its middle row raised (stride along y)", (2, 3, 2), lambda x, y, z, u, v, w: (x, y, z + (1.0 if v == 0.5 else 0.0)))
    mk("2x2x3 lattice with its middle layer moved in x (stride along z)", (2, 2, 3), lambda x, y, z, u, v, w: (x + (1.0 if w == 0.5 else 0.0), y, z))
    mk("3x3x3 lattice bulged by a quadratic bump", (3, 3, 3), lambda x, y, z, u, v, w: (x * (1 + 0.5 * (1 - (2 * w - 1) ** 2)), y, z))
    mk("points outside the box are treated as the nearest box point", (2, 2, 2), lambda x, y, z, u, v, w: (2 * x + 1, y, 3 * z), ps=outside)
    mk("shifted non-cubic box (0,0,0)-(4,2,1), 3x2x2", (3, 2, 2), lambda x, y, z, u, v, w: (x, y + (0.5 if u == 0.5 else 0.0), z), ps=[(1.0, 0.5, 0.25), (2.0, 1.0, 0.5), (3.9, 2.0, 1.0), (0.0, 0.0, 0.0)], lo_=(0.0, 0.0, 0.0), hi_=(4.0, 2.0, 1.0))
    n = (2, 2, 2)
    ctrl = lat_ctrl(n, lambda u, v, w: (u, v, w))
    ok = [*lo, *hi, *n]
    cs.append(case("lattice 1x2x2 refused", pts, prm=[*lo, *hi, 1, 2, 2], aux=ctrl[:4], throws=True))
    cs.append(case("lattice 2x1x2 refused", pts, prm=[*lo, *hi, 2, 1, 2], aux=ctrl[:4], throws=True))
    cs.append(case("lattice 2x2x1 refused", pts, prm=[*lo, *hi, 2, 2, 1], aux=ctrl[:4], throws=True))
    cs.append(case("seven control points for 2x2x2 refused", pts, prm=ok, aux=ctrl[:7], throws=True))
    cs.append(case("nine control points for 2x2x2 refused", pts, prm=ok, aux=ctrl + [(0.0, 0.0, 0.0)], throws=True))
    for ax in range(3):
        h = list(hi)
        h[ax] = lo[ax]
        cs.append(case("box with no extent along axis %d refused" % ax, pts, prm=[*lo, *h, *n], aux=ctrl, throws=True))
    h = list(hi)
    h[1] = -3.0
    cs.append(case("box with reversed extent refused", pts, prm=[*lo, *h, *n], aux=ctrl, throws=True))
    cs.append(case("point NaN refused", [(0.0, NAN, 0.0)], prm=ok, aux=ctrl, throws=True))
    c2 = list(ctrl)
    c2[5] = (0.0, INF, 0.0)
    cs.append(case("control point infinite refused", pts, prm=ok, aux=c2, throws=True))
    cs.append(case("box corner NaN refused", pts, prm=[NAN, *lo[1:], *hi, *n], aux=ctrl, throws=True))
    cs.append(case("box upper corner infinite refused", pts, prm=[*lo, hi[0], INF, hi[2], *n], aux=ctrl, throws=True))
    cs.append(case("box lower corner x -infinity refused", pts, prm=[-INF, lo[1], lo[2], *hi, *n], aux=ctrl, throws=True))
    cs.append(case("box lower corner z -infinity refused", pts, prm=[lo[0], lo[1], -INF, *hi, *n], aux=ctrl, throws=True))
    return cs

def rows_warp():
    cs = []
    fr, to = (1.0, 2.0, 3.0), (4.0, 0.0, 5.0)
    pts = [(1.0, 2.0, 3.0), (1.5, 2.0, 3.0), (2.0, 2.0, 3.0), (3.0, 2.0, 3.0), (4.0, 2.0, 3.0), (1.0, 2.0, 5.0), (-3.0, 2.0, 3.0)]
    for kind, nm in enumerate(["none", "linear", "smooth", "root", "sphere", "sharp"]):
        cs.append(case("falloff %s, radius 2, strength 1" % nm, pts, prm=[*fr, *to, 2.0, kind, 1.0], exp_pts=o_warp(pts, fr, to, 2.0, kind, 1.0)))
    for kind in (1, 2, 5):
        cs.append(case("falloff %d, radius 4, strength -0.5" % kind, pts, prm=[*fr, *to, 4.0, kind, -0.5], exp_pts=o_warp(pts, fr, to, 4.0, kind, -0.5)))
    cs.append(case("radius 0.5 (below 1) is accepted", pts, prm=[*fr, *to, 0.5, 1, 1.0], exp_pts=o_warp(pts, fr, to, 0.5, 1, 1.0)))
    cs.append(case("strength 0 moves nothing", pts, prm=[*fr, *to, 2.0, 1, 0.0], exp_pts=pts))
    cs.append(case("from equal to moves nothing", pts, prm=[*fr, *fr, 2.0, 1, 1.0], exp_pts=pts))
    cs.append(case("no points", [], prm=[*fr, *to, 2.0, 1, 1.0], exp_pts=[]))
    cs.append(case("radius 0 refused", pts, prm=[*fr, *to, 0.0, 1, 1.0], throws=True))
    cs.append(case("radius negative refused", pts, prm=[*fr, *to, -1.0, 1, 1.0], throws=True))
    cs.append(case("radius NaN refused", pts, prm=[*fr, *to, NAN, 1, 1.0], throws=True))
    cs.append(case("radius +infinity refused", pts, prm=[*fr, *to, INF, 1, 1.0], throws=True))
    cs.append(case("strength NaN refused", pts, prm=[*fr, *to, 2.0, 1, NAN], throws=True))
    cs.append(case("from NaN refused", pts, prm=[NAN, 2.0, 3.0, *to, 2.0, 1, 1.0], throws=True))
    cs.append(case("to infinite refused", pts, prm=[*fr, 4.0, INF, 5.0, 2.0, 1, 1.0], throws=True))
    cs.append(case("point NaN refused", [(1.0, 2.0, NAN)], prm=[*fr, *to, 2.0, 1, 1.0], throws=True))
    return cs

def rows_wave():
    cs = []
    pts = [(0.0, 0.0, 0.5), (0.25, 1.0, 0.0), (0.5, -1.0, 1.0), (1.0, 2.0, 0.0), (1.75, 0.5, -2.0), (-3.0, 4.0, 0.0), (5.0, -6.0, 1.5), (2.5, 2.5, 0.0)]
    for ax in range(3):
        cs.append(case("axis %d, height 2, width 4, no falloff" % ax, pts, prm=[ax, 0.0, 0.0, 2.0, 4.0, 0.0, 0.0, 0.0, 0.0],
                       exp_pts=o_wave(pts, ax, 0.0, 0.0, 2.0, 4.0, 0.0, 0.0, 0.0, 0.0)))
    cs.append(case("axis 0 with start (1,-1), speed 0.5, time 2, phase 0.3", pts, prm=[0, 1.0, -1.0, 1.5, 3.0, 0.5, 2.0, 0.3, 0.0],
                   exp_pts=o_wave(pts, 0, 1.0, -1.0, 1.5, 3.0, 0.5, 2.0, 0.3, 0.0)))
    cs.append(case("axis 1 with start (1,-1), speed -0.25, time 3", pts, prm=[1, 1.0, -1.0, 1.0, 2.5, -0.25, 3.0, 0.0, 0.0],
                   exp_pts=o_wave(pts, 1, 1.0, -1.0, 1.0, 2.5, -0.25, 3.0, 0.0, 0.0)))
    cs.append(case("axis 2 radial around (1,-1), speed 1, time 0.5", pts, prm=[2, 1.0, -1.0, 1.0, 2.0, 1.0, 0.5, 0.0, 0.0],
                   exp_pts=o_wave(pts, 2, 1.0, -1.0, 1.0, 2.0, 1.0, 0.5, 0.0, 0.0)))
    for ax in range(3):
        cs.append(case("axis %d with falloff distance 3 (damped linearly, zero beyond)" % ax, pts, prm=[ax, 0.5, 0.5, 2.0, 4.0, 0.0, 0.0, 0.0, 3.0],
                       exp_pts=o_wave(pts, ax, 0.5, 0.5, 2.0, 4.0, 0.0, 0.0, 0.0, 3.0)))
    cs.append(case("width 0.5 (below 1) is accepted", pts, prm=[0, 0.0, 0.0, 1.0, 0.5, 0.0, 0.0, 0.0, 0.0], exp_pts=o_wave(pts, 0, 0.0, 0.0, 1.0, 0.5, 0.0, 0.0, 0.0, 0.0)))
    cs.append(case("falloff distance 0.5 (below 1) damps", pts, prm=[0, 0.0, 0.0, 2.0, 4.0, 0.0, 0.0, 0.0, 0.5], exp_pts=o_wave(pts, 0, 0.0, 0.0, 2.0, 4.0, 0.0, 0.0, 0.0, 0.5)))
    cs.append(case("height 0 changes nothing", pts, prm=[0, 0.0, 0.0, 0.0, 4.0, 0.0, 0.0, 0.0, 0.0], exp_pts=pts))
    cs.append(case("width 0 refused", pts, prm=[0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("width negative refused", pts, prm=[0, 0.0, 0.0, 1.0, -2.0, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("width NaN refused", pts, prm=[0, 0.0, 0.0, 1.0, NAN, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("width +infinity refused", pts, prm=[0, 0.0, 0.0, 1.0, INF, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("falloff +infinity refused", pts, prm=[0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, INF], throws=True))
    cs.append(case("falloff negative refused", pts, prm=[0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, -1.0], throws=True))
    cs.append(case("falloff NaN refused", pts, prm=[0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, NAN], throws=True))
    cs.append(case("axis 3 refused", pts, prm=[3, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("axis -1 refused", pts, prm=[-1, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 0.0], throws=True))
    for k in range(3, 9):
        if k in (4, 8):
            continue
        p = [0.0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 0.0]
        p[k] = NAN
        cs.append(case("parameter %d NaN refused" % k, pts, prm=[0, *p[1:]], throws=True))
    for k in (1, 2):
        p = [0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 0.0]
        p[k] = INF
        cs.append(case("start coordinate %d infinite refused" % k, pts, prm=p, throws=True))
    cs.append(case("point NaN refused", [(NAN, 0.0, 0.0)], prm=[0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 0.0], throws=True))
    return cs

def rows_shrink():
    cs = []
    pts = [(0.0, 0.0, 3.0), (2.0, 5.0, -1.0), (1.0, 1.0, 1.0), (-4.0, 2.0, 1.0), (0.5, 0.5, 0.0), (3.0, -2.0, 7.0)]
    q, n = (0.0, 0.0, 1.0), (0.0, 0.0, 2.0)
    for off in (0.0, 0.25, -0.5):
        cs.append(case("plane z=1 with normal (0,0,2), offset %g" % off, pts, prm=[5, *q, *n, off], exp_pts=o_plane(pts, q, n, off)))
    q2, n2 = (1.0, 0.0, 0.0), (1.0, 1.0, 0.0)
    pts2 = [(3.0, 3.0, 2.0), (-1.0, -1.0, 4.0), (1.0, 0.0, 9.0), (0.0, 1.0, 0.0), (5.0, -2.0, 1.0)]
    for off in (0.0, 0.5):
        cs.append(case("tilted plane x+y=1, offset %g" % off, pts2, prm=[5, *q2, *n2, off], exp_pts=o_plane(pts2, q2, n2, off)))
    cs.append(case("plane tilted in all three axes (1,-2,2), offset 0.75", pts2, prm=[5, 0.5, 0.5, 0.5, 1.0, -2.0, 2.0, 0.75], exp_pts=o_plane(pts2, (0.5, 0.5, 0.5), (1.0, -2.0, 2.0), 0.75)))
    c = (1.0, 0.0, 0.0)
    ps = [(1.0, 0.0, 0.0), (3.0, 0.0, 0.0), (1.0, 1.0, 1.0), (-1.0, -5.0, 2.0), (1.5, 0.0, 0.0), (1.0, 0.0, 12.0)]
    for off in (0.0, 0.5, -1.0):
        cs.append(case("sphere centre (1,0,0) radius 2, offset %g" % off, ps, prm=[6, *c, 2.0, off], exp_pts=o_sphere(ps, c, 2.0, off)))
    cs.append(case("sphere radius 0.5 (below 1) is accepted", ps, prm=[6, *c, 0.5, 0.0], exp_pts=o_sphere(ps, c, 0.5, 0.0)))
    cs.append(case("no points", [], prm=[6, *c, 2.0, 0.0], exp_pts=[]))
    cs.append(case("plane normal zero refused", pts, prm=[5, *q, 0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("plane normal NaN refused", pts, prm=[5, *q, NAN, 0.0, 1.0, 0.0], throws=True))
    cs.append(case("plane normal infinite (z) refused", pts, prm=[5, *q, 0.0, 0.0, INF, 0.0], throws=True))
    cs.append(case("plane normal infinite (x) refused", pts, prm=[5, *q, INF, 0.0, 1.0, 0.0], throws=True))
    cs.append(case("plane point infinite refused", pts, prm=[5, INF, 0.0, 0.0, *n, 0.0], throws=True))
    cs.append(case("plane offset NaN refused", pts, prm=[5, *q, *n, NAN], throws=True))
    cs.append(case("plane point NaN refused", [(NAN, 0.0, 0.0)], prm=[5, *q, *n, 0.0], throws=True))
    cs.append(case("sphere radius 0 refused", pts, prm=[6, *c, 0.0, 0.0], throws=True))
    cs.append(case("sphere radius negative refused", pts, prm=[6, *c, -2.0, 0.0], throws=True))
    cs.append(case("sphere radius NaN refused", pts, prm=[6, *c, NAN, 0.0], throws=True))
    cs.append(case("sphere radius +infinity refused", pts, prm=[6, *c, INF, 0.0], throws=True))
    cs.append(case("sphere offset NaN refused", pts, prm=[6, *c, 2.0, NAN], throws=True))
    cs.append(case("sphere centre NaN refused", pts, prm=[6, NAN, 0.0, 0.0, 2.0, 0.0], throws=True))
    cs.append(case("sphere point NaN refused", [(0.0, NAN, 0.0)], prm=[6, *c, 2.0, 0.0], throws=True))
    return cs

def rows_curve():
    cs = []
    R = 2.0
    pts = [(0.0, 0.0, 0.0), (0.0, 0.0, 3.0), (PI, 0.0, 0.0), (2 * PI, 0.0, 1.0), (PI * 2, 1.0, 0.0), (PI, 1.0, 0.0), (1.0, 0.5, -1.0), (-2.0, 0.0, 0.0), (4 * PI, 0.0, 0.0), (PI, 3.0, 0.0), (PI / 2.0, -1.0, 0.0)]
    cs.append(case("radius 2: points along x, with y offsets inside and outside the circle", pts, prm=[R], exp_pts=o_curve(pts, R)))
    cs.append(case("radius 0.5", pts, prm=[0.5], exp_pts=o_curve(pts, 0.5)))
    cs.append(case("quarter turn at arc length R pi/2 lands on (R, R)", [(R * PI / 2, 0.0, 0.0)], prm=[R], exp_pts=[(R, R, 0.0)]))
    cs.append(case("half turn at arc length R pi lands on (0, 2R)", [(R * PI, 0.0, 0.0)], prm=[R], exp_pts=[(0.0, 2 * R, 0.0)]))
    cs.append(case("no points", [], prm=[R], exp_pts=[]))
    cs.append(case("radius 0 refused", pts, prm=[0.0], throws=True))
    cs.append(case("radius negative refused", pts, prm=[-2.0], throws=True))
    cs.append(case("radius NaN refused", pts, prm=[NAN], throws=True))
    cs.append(case("radius infinite refused", pts, prm=[INF], throws=True))
    cs.append(case("point NaN refused", [(0.0, 0.0, NAN)], prm=[R], throws=True))
    return cs

def rows_armature():
    cs = []
    pts = [(1.0, 0.0, 0.0), (0.0, 2.0, 1.0), (2.0, 1.0, -1.0), (0.0, 0.0, 0.0)]
    Z = (0.0, 0.0, 1.0)
    def bone(piv, ax, tr, ang): return [*piv, *ax, *tr, ang]
    def run(label, bones, bw, ps=pts):
        cs.append(case(label, ps, bones=bones, bw=bw, exp_pts=o_arm(ps, bones, bw)))
    one = [[(0, 1.0)]] * 4
    run("one bone: quarter turn about z through the origin", [bone((0, 0, 0), Z, (0, 0, 0), PI / 2)], one)
    run("one bone: quarter turn about z through (1,1,0)", [bone((1, 1, 0), Z, (0, 0, 0), PI / 2)], one)
    run("one bone: translation only", [bone((0, 0, 0), Z, (1, -2, 3), 0.0)], one)
    run("one bone: turn then translation", [bone((0, 0, 0), Z, (1, -2, 3), PI / 2)], one)
    run("one bone: axis of length 2 is normalised", [bone((0, 0, 0), (0, 0, 2.0), (0, 0, 0), PI / 2)], one)
    run("one bone: half turn about x, then 45 degrees about (1,1,1)", [bone((0, 0, 0), (1, 0, 0), (0, 0, 0), PI), bone((0.5, 0, 0), (1, 1, 1), (0, 0, 0), PI / 4)], [[(0, 1.0)]] * 2 + [[(1, 1.0)]] * 2)
    run("one bone: about y by -0.7 rad", [bone((0, 1, 0), (0, 1, 0), (0, 0, 0), -0.7)], one)
    two = [bone((0, 0, 0), Z, (0, 0, 0), PI / 2), bone((0, 0, 0), Z, (2, 0, 0), 0.0)]
    run("two bones, equal weights: the mean of the two images", two, [[(0, 0.5), (1, 0.5)]] * 4)
    run("two bones, weights 0.3 and 0.1 are normalised to 0.75 and 0.25", two, [[(0, 0.3), (1, 0.1)]] * 4)
    run("two bones, weights differ per vertex", two, [[(0, 1.0)], [(1, 1.0)], [(0, 0.2), (1, 0.8)], [(1, 0.6), (0, 0.4)]])
    run("a vertex without weights, one with an empty list of zero weights and one with a zero weight stay where they are", two, [[], [(0, 0.0)], [(0, 0.0), (1, 0.0)], [(1, 1.0)]])
    run("a bone listed twice for a vertex adds its weights", two, [[(0, 0.25), (0, 0.25), (1, 0.5)]] * 4)
    run("angle 0 with no translation leaves the point", [bone((3, 3, 3), Z, (0, 0, 0), 0.0)], one)
    run("no bones and no weights", [], [[]] * 4)
    for tiny in (1e-12, 1e-30):
        run("a weight sum of %g (tiny, not zero) is normalised: one bone with weight %g carries every vertex fully" % (tiny, tiny), [bone((0, 0, 0), Z, (1, -2, 3), PI / 2)], [[(0, tiny)]] * 4)
        run("a weight sum of %g (tiny, not zero) is normalised: two bones with weights %g and %g give the mean of their images" % (tiny, tiny / 2, tiny / 2), two, [[(0, tiny / 2), (1, tiny / 2)]] * 4)
    run("no vertices", two, [], ps=[])
    one0 = [bone((0, 0, 0), Z, (0, 0, 0), 1.0)]
    cs.append(case("bone index -1 refused", pts, bones=one0, bw=[[(-1, 1.0)]] * 4, throws=True))
    cs.append(case("bone index equal to the bone count refused", pts, bones=one0, bw=[[(1, 1.0)]] * 4, throws=True))
    cs.append(case("negative weight refused", pts, bones=one0, bw=[[(0, -0.1)]] * 4, throws=True))
    cs.append(case("NaN weight refused", pts, bones=one0, bw=[[(0, NAN)]] * 4, throws=True))
    cs.append(case("infinite weight refused", pts, bones=one0, bw=[[(0, INF)]] * 4, throws=True))
    cs.append(case("zero axis refused", pts, bones=[bone((0, 0, 0), (0, 0, 0), (0, 0, 0), 1.0)], bw=[[(0, 1.0)]] * 4, throws=True))
    cs.append(case("one weight list too few refused", pts, bones=one0, bw=[[(0, 1.0)]] * 3, throws=True))
    cs.append(case("one weight list too many refused", pts, bones=one0, bw=[[(0, 1.0)]] * 5, throws=True))
    cs.append(case("NaN angle refused", pts, bones=[bone((0, 0, 0), Z, (0, 0, 0), NAN)], bw=[[(0, 1.0)]] * 4, throws=True))
    cs.append(case("NaN pivot refused", pts, bones=[bone((NAN, 0, 0), Z, (0, 0, 0), 1.0)], bw=[[(0, 1.0)]] * 4, throws=True))
    cs.append(case("infinite translation refused", pts, bones=[bone((0, 0, 0), Z, (0, INF, 0), 1.0)], bw=[[(0, 1.0)]] * 4, throws=True))
    cs.append(case("infinite axis refused", pts, bones=[bone((0, 0, 0), (0, INF, 1), (0, 0, 0), 1.0)], bw=[[(0, 1.0)]] * 4, throws=True))
    cs.append(case("point NaN refused", [(NAN, 0.0, 0.0)], bones=one0, bw=[[(0, 1.0)]], throws=True))
    # a bad bone that no weight list refers to is refused all the same (every bone is validated, not only the referenced ones)
    good = bone((0, 0, 0), Z, (0, 0, 0), 1.0)
    only0 = [[(0, 1.0)]] * 4
    cs.append(case("unreferenced bone with a zero axis refused", pts, bones=[good, bone((0, 0, 0), (0, 0, 0), (0, 0, 0), 1.0)], bw=only0, throws=True))
    cs.append(case("unreferenced bone with an infinite axis refused", pts, bones=[good, bone((0, 0, 0), (INF, 0, 1), (0, 0, 0), 1.0)], bw=only0, throws=True))
    cs.append(case("unreferenced bone with a NaN pivot refused", pts, bones=[good, bone((0, NAN, 0), Z, (0, 0, 0), 1.0)], bw=only0, throws=True))
    cs.append(case("unreferenced bone with a NaN angle refused", pts, bones=[good, bone((0, 0, 0), Z, (0, 0, 0), NAN)], bw=only0, throws=True))
    cs.append(case("unreferenced bone with an infinite translation refused", pts, bones=[good, bone((0, 0, 0), Z, (INF, 0, 0), 1.0)], bw=only0, throws=True))
    # a bad weight entry in a list of two entries (one vertex), in either position: every entry of every list is checked
    p1 = pts[:1]
    for lab, bwl in (("bone index 9 second", [(0, 0.5), (9, 0.5)]), ("bone index -1 second", [(0, 0.5), (-1, 0.5)]), ("negative weight second", [(0, 0.5), (0, -0.1)]),
                     ("NaN weight second", [(0, 0.5), (0, NAN)]), ("infinite weight second", [(0, 0.5), (0, INF)]),
                     ("bone index 9 first", [(9, 0.5), (0, 0.5)]), ("negative weight first", [(0, -0.1), (0, 0.5)]), ("NaN weight first", [(0, NAN), (0, 0.5)])):
        cs.append(case("one vertex, a list of two entries with the %s refused" % lab, p1, bones=[good], bw=[bwl], throws=True))
    # a bad bone 0 that no weight list refers to, next to a good bone 1 that is used: every bone is checked, the first one too
    bad0 = [bone((0, 0, 0), (0, 0, 0), (0, 0, 0), 1.0), bone((0, 0, 0), Z, (0, 0, 0), NAN), bone((NAN, 0, 0), Z, (0, 0, 0), 1.0), bone((0, 0, 0), Z, (0, INF, 0), 1.0),
            bone((0, 0, 0), (INF, 0, 1), (0, 0, 0), 1.0)]
    for lab, b0 in zip(("a zero axis", "a NaN angle", "a NaN pivot", "an infinite translation", "an infinite axis"), bad0):
        cs.append(case("unreferenced bone 0 with %s next to a good bone 1 that is used refused" % lab, pts, bones=[b0, good], bw=[[(1, 1.0)]] * 4, throws=True))
    cs.append(case("bad bone with every weight list empty refused", pts, bones=[bone((0, 0, 0), (0, 0, 0), (0, 0, 0), 1.0)], bw=[[]] * 4, throws=True))
    return cs

def rows_anchor():
    cs = []
    c, tr = (1.0, 1.0, 0.0), (2.0, -1.0, 0.5)
    pts = [(1.0, 1.0, 0.0), (1.5, 1.0, 0.0), (2.0, 1.0, 0.0), (3.0, 1.0, 0.0), (1.0, 4.0, 0.0), (-1.0, -1.0, 2.0)]
    for kind in range(6):
        cs.append(case("kind %d, radius 2, strength 1, scale 1" % kind, pts, prm=[*c, *tr, 1.0, 2.0, kind, 1.0], exp_pts=o_anchor(pts, c, tr, 1.0, 2.0, kind, 1.0, [])))
    cs.append(case("pure scale 2 about the centre, no falloff", pts, prm=[*c, 0.0, 0.0, 0.0, 2.0, 5.0, 0, 1.0], exp_pts=o_anchor(pts, c, (0.0, 0.0, 0.0), 2.0, 5.0, 0, 1.0, [])))
    cs.append(case("scale 0.5 with translation, linear falloff, strength 0.5", pts, prm=[*c, *tr, 0.5, 3.0, 1, 0.5], exp_pts=o_anchor(pts, c, tr, 0.5, 3.0, 1, 0.5, [])))
    vw = [1.0, 0.5, 0.0, 0.25, 1.0, 0.75]
    cs.append(case("vertex weights 1, 0.5, 0, 0.25, 1, 0.75 with smooth falloff", pts, prm=[*c, *tr, 1.0, 4.0, 2, 1.0], w1=vw, exp_pts=o_anchor(pts, c, tr, 1.0, 4.0, 2, 1.0, vw)))
    cs.append(case("strength -1 reverses the pull", pts, prm=[*c, *tr, 1.0, 4.0, 0, -1.0], exp_pts=o_anchor(pts, c, tr, 1.0, 4.0, 0, -1.0, [])))
    cs.append(case("radius 0.5 (below 1), linear falloff", pts, prm=[*c, *tr, 1.0, 0.5, 1, 1.0], exp_pts=o_anchor(pts, c, tr, 1.0, 0.5, 1, 1.0, [])))
    cs.append(case("strength 0 changes nothing", pts, prm=[*c, *tr, 3.0, 4.0, 0, 0.0], exp_pts=pts))
    cs.append(case("no points", [], prm=[*c, *tr, 1.0, 2.0, 1, 1.0], exp_pts=[]))
    cs.append(case("radius 0 refused", pts, prm=[*c, *tr, 1.0, 0.0, 1, 1.0], throws=True))
    cs.append(case("radius NaN refused", pts, prm=[*c, *tr, 1.0, NAN, 1, 1.0], throws=True))
    cs.append(case("radius +infinity refused", pts, prm=[*c, *tr, 1.0, INF, 1, 1.0], throws=True))
    cs.append(case("weight list one short refused", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=vw[:5], throws=True))
    cs.append(case("weight list one long refused", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=vw + [0.5], throws=True))
    cs.append(case("weight just above 1 refused", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=[1.0, 1.0, 1.0, 1.0, 1.0, 1.0000001], throws=True))
    cs.append(case("weight just below 0 refused", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=[0.0, 0.0, 0.0, 0.0, 0.0, -1e-9], throws=True))
    cs.append(case("first weight above 1 refused, the others fine", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=[1.5, 1.0, 1.0, 1.0, 1.0, 1.0], throws=True))
    cs.append(case("first weight below 0 refused, the others fine", pts, prm=[*c, *tr, 1.0, 2.0, 1, 1.0], w1=[-0.25, 1.0, 1.0, 1.0, 1.0, 1.0], throws=True))
    cs.append(case("scale NaN refused", pts, prm=[*c, *tr, NAN, 2.0, 1, 1.0], throws=True))
    cs.append(case("strength NaN refused", pts, prm=[*c, *tr, 1.0, 2.0, 1, NAN], throws=True))
    cs.append(case("centre NaN refused", pts, prm=[NAN, 1.0, 0.0, *tr, 1.0, 2.0, 1, 1.0], throws=True))
    cs.append(case("translation infinite refused", pts, prm=[*c, 2.0, INF, 0.5, 1.0, 2.0, 1, 1.0], throws=True))
    cs.append(case("point NaN refused", [(0.0, 0.0, NAN)], prm=[*c, *tr, 1.0, 2.0, 1, 1.0], throws=True))
    return cs

def rows_lap():
    cs = []
    P, F = cube(1.0)
    for lam, it in ((0.5, 1), (0.5, 3), (1.0, 1), (-0.25, 2), (0.0, 4), (1.0, 0), (0.3, 7)):
        cs.append(case("cube lambda %g, %d iterations" % (lam, it), P, F, prm=[lam, it], exp_pts=o_lap(P, F, lam, it, [])))
    cs.append(case("cube lambda 1, 3 iterations: every corner scales by (1/3)^3", P, F, prm=[1.0, 3], exp_pts=[mul(p, (1.0 / 3.0) ** 3) for p in P]))
    cs.append(case("cube lambda 0.5, 2 iterations: every corner scales by (1 - 2*0.5/3)^2", P, F, prm=[0.5, 2], exp_pts=[mul(p, (1 - 2 * 0.5 / 3) ** 2) for p in P]))
    G, GF = grid(2, 2)
    G = [(x, y, 0.1 * x * x * y) for x, y, _ in G]
    for lam, it in ((0.5, 1), (0.5, 4), (1.0, 2)):
        cs.append(case("3x3 vertex sheet with a bump, lambda %g, %d iterations" % (lam, it), G, GF, prm=[lam, it], exp_pts=o_lap(G, GF, lam, it, [])))
    wts = [1.0, 0.0, 0.5, 0.25, 1.0, 0.0, 0.75, 1.0, 0.5]
    cs.append(case("sheet with vertex weights 1, 0, 0.5, ...", G, GF, prm=[0.8, 3], w1=wts, exp_pts=o_lap(G, GF, 0.8, 3, wts)))
    wc = [1.0, 0.0, 1.0, 0.0, 0.5, 1.0, 0.0, 1.0]
    cs.append(case("cube with vertex weights 1, 0, 1, 0, 0.5, 1, 0, 1", P, F, prm=[0.6, 2], w1=wc, exp_pts=o_lap(P, F, 0.6, 2, wc)))
    T, TF = tet3()
    T2 = [T[0], (9.0, 9.0, 9.0)] + T[1:]
    TF2 = [[(i + 1 if i > 0 else 0) for i in f] for f in TF]
    cs.append(case("a vertex without faces (not the last one) stays", T2, TF2, prm=[0.5, 2], exp_pts=o_lap(T2, TF2, 0.5, 2, [])))
    tri = [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (0.0, 4.0, 0.0), (7.0, 7.0, 7.0), (8.0, 7.0, 7.0), (7.0, 8.0, 7.0)]
    tf = [[0, 1, 2], [3, 4, 5]]
    cs.append(case("two disconnected triangles", tri, tf, prm=[0.5, 1], exp_pts=o_lap(tri, tf, 0.5, 1, [])))
    cs.append(case("negative iteration count refused", P, F, prm=[0.5, -1], throws=True))
    cs.append(case("lambda NaN refused", P, F, prm=[NAN, 1], throws=True))
    cs.append(case("lambda infinite refused", P, F, prm=[INF, 1], throws=True))
    cs.append(case("weight list one short refused", P, F, prm=[0.5, 1], w1=[1.0] * 7, throws=True))
    cs.append(case("weight list one long refused", P, F, prm=[0.5, 1], w1=[1.0] * 9, throws=True))
    cs.append(case("weight 1.5 refused", P, F, prm=[0.5, 1], w1=[1.0] * 7 + [1.5], throws=True))
    cs.append(case("weight -0.25 refused", P, F, prm=[0.5, 1], w1=[1.0] * 7 + [-0.25], throws=True))
    cs.append(case("first weight 1.5 refused, the others fine", P, F, prm=[0.5, 1], w1=[1.5] + [1.0] * 7, throws=True))
    cs.append(case("first weight -0.25 refused, the others fine", P, F, prm=[0.5, 1], w1=[-0.25] + [1.0] * 7, throws=True))
    cs.append(case("first corner out of range refused", P, [[9, 0, 1]], prm=[0.5, 1], throws=True))
    cs.append(case("first corner negative refused", P, [[-1, 0, 1]], prm=[0.5, 1], throws=True))
    cs.append(case("face with a repeated corner refused", P, [[0, 1, 0]], prm=[0.5, 1], throws=True))
    cs.append(case("corner index out of range refused", P, [[0, 1, 9]], prm=[0.5, 1], throws=True))
    cs.append(case("face of two corners refused", P, [[0, 1]], prm=[0.5, 1], throws=True))
    cs.append(case("a corner index equal to the vertex count (8) refused, in the last place", P, [[0, 1, 8]], prm=[0.5, 1], throws=True))
    cs.append(case("a corner index equal to the vertex count (8) refused, in the first place", P, [[8, 0, 1]], prm=[0.5, 1], throws=True))
    cs.append(case("a corner index equal to the vertex count (8) refused, in a later face", P, [[0, 1, 2], [4, 5, 8]], prm=[0.5, 1], throws=True))
    cs.append(case("a face of four corners with a non-adjacent repeated corner [0,1,2,1] refused", P, [[0, 1, 2, 1]], prm=[0.5, 1], throws=True))
    cs.append(case("vertex NaN refused", [(0.0, 0.0, NAN), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[0.5, 1], throws=True))
    return cs

def rows_uvproject():
    cs = []
    pts = [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-2.0, 0.5, 1.0), (4.0, -1.0, 0.25)]
    X, Y, Z = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)
    def run(label, o, eu, ev, su, sv, ou, ov, ps=pts):
        cs.append(case(label, ps, prm=[*o, *eu, *ev, su, sv, ou, ov], exp_pts=o_uvproject(ps, o, eu, ev, su, sv, ou, ov)))
    run("front projection onto x and y", (0, 0, 0), X, Y, 1.0, 1.0, 0.0, 0.0)
    run("projector origin (1,1,1), axes z and x", (1, 1, 1), Z, X, 1.0, 1.0, 0.0, 0.0)
    run("scales 2 and 0.5", (0, 0, 0), X, Y, 2.0, 0.5, 0.0, 0.0)
    run("scales 0.5 and 2", (0, 0, 0), X, Y, 0.5, 2.0, 0.0, 0.0)
    run("offsets 0.5 and -0.25", (0, 0, 0), X, Y, 1.0, 1.0, 0.5, -0.25)
    run("axes of length 4 and 0.1 are normalised", (0, 0, 0), (4.0, 0.0, 0.0), (0.0, 0.1, 0.0), 1.0, 1.0, 0.0, 0.0)
    run("oblique, non-orthogonal axes (1,0,0) and (1,1,0)", (0.5, 0.5, 0.5), X, (1.0, 1.0, 0.0), 1.5, 2.5, 0.125, 0.375)
    run("axes along (1,2,2) and (2,1,-2) with scales", (0, 1, 0), (1.0, 2.0, 2.0), (2.0, 1.0, -2.0), 3.0, 0.75, 1.0, 2.0)
    run("no points", (0, 0, 0), X, Y, 1.0, 1.0, 0.0, 0.0, ps=[])
    base = [(0, 0, 0), X, Y, 1.0, 1.0, 0.0, 0.0]
    cs.append(case("u axis zero refused", pts, prm=[0, 0, 0, 0, 0, 0, *Y, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("v axis zero refused", pts, prm=[0, 0, 0, *X, 0, 0, 0, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("u scale 0 refused", pts, prm=[0, 0, 0, *X, *Y, 0.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("v scale 0 refused", pts, prm=[0, 0, 0, *X, *Y, 1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("u scale negative refused", pts, prm=[0, 0, 0, *X, *Y, -1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("v scale negative refused", pts, prm=[0, 0, 0, *X, *Y, 1.0, -1.0, 0.0, 0.0], throws=True))
    cs.append(case("u scale NaN refused", pts, prm=[0, 0, 0, *X, *Y, NAN, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("v scale infinite refused", pts, prm=[0, 0, 0, *X, *Y, 1.0, INF, 0.0, 0.0], throws=True))
    cs.append(case("u offset NaN refused", pts, prm=[0, 0, 0, *X, *Y, 1.0, 1.0, NAN, 0.0], throws=True))
    cs.append(case("v offset NaN refused", pts, prm=[0, 0, 0, *X, *Y, 1.0, 1.0, 0.0, NAN], throws=True))
    cs.append(case("origin infinite refused", pts, prm=[INF, 0, 0, *X, *Y, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("u axis NaN refused", pts, prm=[0, 0, 0, NAN, 0, 0, *Y, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("v axis infinite refused", pts, prm=[0, 0, 0, *X, 0, INF, 0, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("u axis infinite refused", pts, prm=[0, 0, 0, INF, 0, 0, *Y, 1.0, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("u scale infinite refused", pts, prm=[0, 0, 0, *X, *Y, INF, 1.0, 0.0, 0.0], throws=True))
    cs.append(case("point NaN refused", [(0.0, NAN, 0.0)], prm=[0, 0, 0, *X, *Y, 1.0, 1.0, 0.0, 0.0], throws=True))
    return cs

def rows_uvwarp():
    cs = []
    uvs = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.5, 0.5, 0.0), (2.0, -1.0, 0.0), (0.25, 0.75, 5.0)]
    def run(label, cu, cv, su, sv, ang, ou, ov, ps=uvs):
        cs.append(case(label, ps, prm=[cu, cv, su, sv, ang, ou, ov], exp_pts=o_uvwarp(ps, cu, cv, su, sv, ang, ou, ov)))
    run("identity", 0.5, 0.5, 1.0, 1.0, 0.0, 0.0, 0.0)
    run("scale 2 about (0.5,0.5)", 0.5, 0.5, 2.0, 2.0, 0.0, 0.0, 0.0)
    run("non-uniform scale 3 and 0.5 about (0,0)", 0.0, 0.0, 3.0, 0.5, 0.0, 0.0, 0.0)
    run("quarter turn about (0.5,0.5)", 0.5, 0.5, 1.0, 1.0, PI / 2, 0.0, 0.0)
    run("angle 0.3 about (0.25,0.75)", 0.25, 0.75, 1.0, 1.0, 0.3, 0.0, 0.0)
    run("offset (0.1,-0.2)", 0.5, 0.5, 1.0, 1.0, 0.0, 0.1, -0.2)
    run("scale (2,1) then quarter turn: (1,0) goes to (0,2) about the origin", 0.0, 0.0, 2.0, 1.0, PI / 2, 0.0, 0.0)
    run("scale, rotation and offset together", 0.4, 0.6, 1.5, 0.75, -0.9, 0.05, 0.15)
    run("no coordinates", 0.5, 0.5, 2.0, 2.0, 0.3, 1.0, 1.0, ps=[])
    prm = [0.5, 0.5, 1.0, 1.0, 0.0, 0.0, 0.0]
    for k, nm in enumerate(["centre u", "centre v", "scale u", "scale v", "angle", "offset u", "offset v"]):
        p = list(prm)
        p[k] = NAN if k % 2 == 0 else INF
        cs.append(case("%s non-finite refused" % nm, uvs, prm=p, throws=True))
    cs.append(case("coordinate NaN refused", [(NAN, 0.0, 0.0)], prm=prm, throws=True))
    return cs

def rows_mix():
    cs = []
    a = [0.0, 0.2, 0.5, 0.8, 1.0, 0.0, 0.3, 0.6]
    b = [0.0, 0.4, 0.0, 0.5, 1.0, 0.6, 0.3, 0.9]
    for mi, m in enumerate(MIXES):
        for si, s in enumerate(SETS):
            cs.append(case("%s over set %s, factor 1" % (m, s), w1=a, w2=b, prm=[mi, si, 1.0], exp_w=o_mix(a, b, m, s, 1.0)))
    for mi, m in enumerate(MIXES):
        cs.append(case("%s over all, factor 0.4" % m, w1=a, w2=b, prm=[mi, 0, 0.4], exp_w=o_mix(a, b, m, "all", 0.4)))
    cs.append(case("factor 0 keeps a", w1=a, w2=b, prm=[1, 0, 0.0], exp_w=a))
    cs.append(case("clamp above 1: 0.8 + 0.5", w1=[0.8], w2=[0.5], prm=[1, 0, 1.0], exp_w=[1.0]))
    cs.append(case("clamp below 0: 0.2 - 0.5", w1=[0.2], w2=[0.5], prm=[2, 0, 1.0], exp_w=[0.0]))
    cs.append(case("divide by 0.25 clamps to 1; divide by a tiny weight keeps a division", w1=[0.5, 0.1], w2=[0.25, 1e-3], prm=[4, 0, 1.0], exp_w=o_mix([0.5, 0.1], [0.25, 1e-3], "div", "all", 1.0)))
    cs.append(case("no weights", prm=[1, 0, 1.0], exp_w=[]))
    cs.append(case("a longer than b refused", w1=[0.5, 0.5], w2=[0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("a shorter than b refused", w1=[0.5], w2=[0.5, 0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("a weight of 1.1 in a refused", w1=[0.5, 1.1], w2=[0.5, 0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("a weight of -0.1 in a refused", w1=[-0.1, 0.5], w2=[0.5, 0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("a weight of 1.1 in b refused", w1=[0.5, 0.5], w2=[0.5, 1.1], prm=[1, 0, 1.0], throws=True))
    cs.append(case("a weight of -0.1 in b refused", w1=[0.5, 0.5], w2=[-0.1, 0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("NaN weight refused", w1=[NAN], w2=[0.5], prm=[1, 0, 1.0], throws=True))
    cs.append(case("factor 1.1 refused", w1=[0.5], w2=[0.5], prm=[1, 0, 1.1], throws=True))
    cs.append(case("factor -0.1 refused", w1=[0.5], w2=[0.5], prm=[1, 0, -0.1], throws=True))
    cs.append(case("factor NaN refused", w1=[0.5], w2=[0.5], prm=[1, 0, NAN], throws=True))
    cs.append(case("weights exactly 0 and 1 are accepted", w1=[0.0, 1.0], w2=[1.0, 0.0], prm=[1, 0, 1.0], exp_w=[1.0, 1.0]))
    return cs

def soup_case(label, op, P, F, prm, **kw):
    return case(label, P, F, prm=prm, **kw)

def rows_subdiv(smooth):
    cs = []
    s = 1 if smooth else 0
    def run(label, P, F, lev, full=True):
        nP, nF = o_subdiv(P, F, lev, smooth)
        if full:
            cs.append(case(label, P, F, prm=[lev, s], exp_pts=nP, exp_faces=nF, num=measure(nP, nF), mask=31))
        else:
            cs.append(case(label, P, F, prm=[lev, s], num=measure(nP, nF), mask=31))
    C, CF = cube(1.0)
    run("cube, level 0 returns the input", C, CF, 0)
    run("cube, level 1", C, CF, 1)
    run("cube, level 2", C, CF, 2)
    run("cube, level 3 (counts, area, volume)", C, CF, 3, full=False)
    run("cube, level 5 (counts, area, volume)", C, CF, 5, full=False)
    T, TF = tet3()
    run("tetrahedron with unequal edges, level 1", T, TF, 1)
    run("tetrahedron with unequal edges, level 2", T, TF, 2)
    O, OF = octa(2.0)
    run("octahedron (valence 4 corners, triangles), level 1", O, OF, 1)
    PR, PF = prism(5, 2.0, 1.5)
    run("pentagonal prism (pentagon caps), level 1", PR, PF, 1)
    run("pentagonal prism, level 2", PR, PF, 2)
    H, HF = prism(6, 1.0, 1.0)
    run("hexagonal prism, level 1", H, HF, 1)
    G, GF = grid(1, 1)
    run("single quad, level 1", G, GF, 1)
    run("single quad, level 2", G, GF, 2)
    G2, G2F = grid(2, 2)
    run("2x2 sheet (boundary and interior vertices), level 1", G2, G2F, 1)
    run("2x2 sheet, level 2", G2, G2F, 2)
    G3, G3F = grid(3, 2, 1.5)
    run("3x2 sheet, level 1", G3, G3F, 1)
    tri = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 3.0, 1.0)]
    run("single triangle, level 1", tri, [[0, 1, 2]], 1)
    bow = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (2.0, -1.0, 0.0), (2.0, 0.0, 0.0), (1.0, -1.0, 0.0)]
    run("two quads that meet only at a vertex (a vertex with four boundary edges stays)", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (2.0, 1.0, 0.0), (2.0, 2.0, 0.0), (1.0, 2.0, 0.0)], [[0, 1, 2, 3], [2, 4, 5, 6]], 1)
    run("two unequal quads that meet only at the origin (the pinch vertex has four boundary edges and stays; the interior rule would move it)",
        [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (-2.0, -2.0, 0.0), (0.0, -2.0, 0.0), (-2.0, 0.0, 0.0)], [[0, 1, 2, 3], [4, 5, 0, 6]], 1)
    iso = C + [(9.0, 9.0, 9.0)]
    run("cube with a vertex that no face uses (it stays)", iso, CF, 1)
    M = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (1.5, 1.0, 0.5), (0.5, -1.0, 0.5)]
    run("three faces around vertex 0 that is open (fan) plus a triangle", M, [[0, 1, 2], [0, 2, 3], [0, 4, 1]], 1)
    run("empty mesh, level 2", [], [], 2)
    cs.append(case("first corner out of range refused", C, [[9, 0, 1]], prm=[1, s], throws=True))
    cs.append(case("first corner negative refused", C, [[-1, 0, 1]], prm=[1, s], throws=True))
    cs.append(case("level 6 refused", C, CF, prm=[6, s], throws=True))
    cs.append(case("level -1 refused", C, CF, prm=[-1, s], throws=True))
    cs.append(case("three faces on one edge refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0)], [[0, 1, 2], [0, 1, 3], [0, 1, 4]], prm=[1, s], throws=True))
    cs.append(case("face of two corners refused", C, [[0, 1]], prm=[1, s], throws=True))
    cs.append(case("repeated corner refused", C, [[0, 1, 1]], prm=[1, s], throws=True))
    cs.append(case("corner index out of range refused", C, [[0, 1, 8]], prm=[1, s], throws=True))
    cs.append(case("vertex NaN refused", [(NAN, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[1, s], throws=True))
    return cs

def rows_wire():
    cs = []
    def run(label, P, F, t):
        nP, nF = o_wire(P, F, t)
        cs.append(case(label, P, F, prm=[t], exp_pts=nP, exp_faces=nF, num=measure(nP, nF), mask=15))
    sq, sqF = grid(1, 1, 2.0)
    run("square of side 2, thickness 0.25", sq, sqF, 0.25)
    run("square of side 2, thickness 0.999 (inner square of side 0.002)", sq, sqF, 0.999)
    C, CF = cube(1.0)
    run("cube of side 2, thickness 0.5", C, CF, 0.5)
    run("cube of side 2, thickness 0.1", C, CF, 0.1)
    rect = [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (4.0, 1.0, 0.0), (0.0, 1.0, 0.0)]
    run("rectangle 4 x 1, thickness 0.4", rect, [[0, 1, 2, 3]], 0.4)
    et = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (1.0, math.sqrt(3.0), 0.0)]
    run("equilateral triangle of side 2, thickness 0.25", et, [[0, 1, 2]], 0.25)
    hx, hxF = prism(6, 1.0, 2.0)
    run("hexagonal prism of radius 2, thickness 0.3", hx, hxF, 0.3)
    rot = [(1.0, 0.0, 0.0), (1.0, 1.0, 1.0), (0.0, 1.0, 2.0), (0.0, 0.0, 1.0)]
    run("a tilted parallelogram in space, thickness 0.1", rot, [[0, 1, 2, 3]], 0.1)
    run("a tilted parallelogram wound the other way, thickness 0.1", rot, [[3, 2, 1, 0]], 0.1)
    kite = [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (4.0, 2.0, 0.0), (1.0, 3.0, 0.0), (-1.0, 1.0, 0.0)]
    run("a convex pentagon with unequal angles, thickness 0.2", kite, [[0, 1, 2, 3, 4]], 0.2)
    run("two faces: a square and a triangle sharing an edge", [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0), (0.0, 2.0, 0.0), (1.0, 3.5, 0.0)], [[0, 1, 2, 3], [3, 2, 4]], 0.3)
    trap = [(4.0, 0.0, 0.0), (6.0, 0.0, 0.0), (10.0, 10.0, 0.0), (0.0, 10.0, 0.0)]
    run("trapezoid whose short first edge nearly vanishes, thickness 1.4", trap, [[0, 1, 2, 3]], 1.4)
    cs.append(case("trapezoid whose short first edge is turned over at thickness 1.6 (only that edge) is refused", trap, [[0, 1, 2, 3]], prm=[1.6], throws=True))
    # a trapezoid with bottom 10, top 1 and height 4: at thickness 1.5 only the short top edge's inner edge is turned over. The four start
    # corners put that edge at position 2, 1, 0 and 3 of the face, so each position of the turn-over test is the only one that can refuse it.
    def flip_edges(Pf, t):  # oracle for which inner edges turn over: offset lines of neighbouring edges meet at the inner corner
        k = len(Pf)
        lns = []
        for i in range(k):
            dd = unit(sub(Pf[(i + 1) % k], Pf[i]))
            lns.append((add(Pf[i], mul(cross((0.0, 0.0, 1.0), dd), t)), dd))
        qq = []
        for i in range(k):
            a1, d1 = lns[i - 1]
            a2, d2 = lns[i]
            cr = cross(d1, d2)
            qq.append(add(a1, mul(d1, dot(cross(sub(a2, a1), d2), cr) / dot(cr, cr))))
        return [dot(sub(qq[(i + 1) % k], qq[i]), sub(Pf[(i + 1) % k], Pf[i])) <= 0.0 for i in range(k)]
    tz = [(0.0, 0.0, 0.0), (10.0, 0.0, 0.0), (5.5, 4.0, 0.0), (4.5, 4.0, 0.0)]
    for rot in range(4):
        tzr = tz[rot:] + tz[:rot]
        short = (2 - rot) % 4
        assert flip_edges(tzr, 1.2) == [False] * 4 and flip_edges(tzr, 1.5) == [i == short for i in range(4)]
        run("trapezoid (bottom 10, top 1, height 4) started at corner %d, thickness 1.2: no inner edge turned over, accepted" % rot, tzr, [[0, 1, 2, 3]], 1.2)
        cs.append(case("trapezoid (bottom 10, top 1, height 4) started at corner %d, thickness 1.5: only the short top edge (position %d of the face) is turned over, refused" % (rot, short),
                       tzr, [[0, 1, 2, 3]], prm=[1.5], throws=True))
    acute = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (-4.0, 1.0, 0.0)]
    run("thin acute triangle (corner of about 11 degrees), thickness 0.05", acute, [[0, 1, 2]], 0.05)
    cs.append(case("square of side 2 at thickness 1.0001: the inner square is turned over, refused", sq, sqF, prm=[1.0001], throws=True))
    cs.append(case("square of side 2 at thickness 1.2: the inner square is turned over, refused", sq, sqF, prm=[1.2], throws=True))
    cs.append(case("triangle just over its inradius (0.57735) refused", et, [[0, 1, 2]], prm=[0.58], throws=True))
    cs.append(case("triangle just under its inradius accepted", et, [[0, 1, 2]], prm=[0.5773], num=measure(*o_wire(et, [[0, 1, 2]], 0.5773)), mask=15))
    cs.append(case("thickness 0 refused", sq, sqF, prm=[0.0], throws=True))
    cs.append(case("thickness negative refused", sq, sqF, prm=[-0.1], throws=True))
    cs.append(case("thickness NaN refused", sq, sqF, prm=[NAN], throws=True))
    cs.append(case("thickness infinite refused", sq, sqF, prm=[INF], throws=True))
    straight = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0), (0.0, 2.0, 0.0)]
    cs.append(case("a straight (180 degree) corner refused", straight, [[0, 1, 2, 3, 4]], prm=[0.1], throws=True))
    spike = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (1.0, 0.0, 0.0)]
    cs.append(case("a spike (0 degree) corner refused", spike, [[0, 1, 2]], prm=[0.1], throws=True))
    cs.append(case("coincident corner positions refused", [(0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2, 3]], prm=[0.1], throws=True))
    cs.append(case("face of two corners refused", sq, [[0, 1]], prm=[0.1], throws=True))
    cs.append(case("first corner out of range refused", sq, [[9, 0, 1]], prm=[0.1], throws=True))
    cs.append(case("first corner negative refused", sq, [[-1, 0, 1]], prm=[0.1], throws=True))
    cs.append(case("a corner index equal to the vertex count (4) refused, in the last place", sq, [[0, 1, 4]], prm=[0.1], throws=True))
    cs.append(case("a corner index equal to the vertex count (4) refused, in the first place", sq, [[4, 0, 1]], prm=[0.1], throws=True))
    cs.append(case("a face of four corners with a non-adjacent repeated corner [0,1,2,1] refused", sq, [[0, 1, 2, 1]], prm=[0.1], throws=True))
    # two squares touching at vertex 0, walked as one loop of eight corners: every corner is a right angle and the inner edges all point the right way,
    # so only the repeated corner (vertex 0 twice, not next to itself) makes this face malformed
    touch = [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (2.0, 2.0, 0.0), (0.0, 2.0, 0.0), (-2.0, 0.0, 0.0), (-2.0, -2.0, 0.0), (0.0, -2.0, 0.0)]
    cs.append(case("a loop of eight corners that visits vertex 0 twice (two squares touching at a vertex) refused", touch, [[0, 1, 2, 3, 0, 4, 5, 6]], prm=[0.1], throws=True))
    thin = lambda h: [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, h, 0.0)]
    cs.append(case("a thin triangle whose sharp corner has sin(half angle) 5e-8 is accepted (thickness 1e-13)", thin(1e-7), [[0, 1, 2]], prm=[1e-13], num=measure(*o_wire(thin(1e-7), [[0, 1, 2]], 1e-13)), mask=7))
    cs.append(case("a thin triangle whose sharp corner has sin(half angle) 5e-11 is refused", thin(1e-10), [[0, 1, 2]], prm=[1e-13], throws=True))
    flatish = lambda d: [(-1.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, d, 0.0), (1.0, 1.0, 0.0), (-1.0, 1.0, 0.0)]
    cs.append(case("a corner 1e-7 short of straight is accepted", flatish(1e-7), [[0, 1, 2, 3, 4]], prm=[0.1], num=measure(*o_wire(flatish(1e-7), [[0, 1, 2, 3, 4]], 0.1)), mask=7))
    cs.append(case("a corner 1e-10 short of straight is refused", flatish(1e-10), [[0, 1, 2, 3, 4]], prm=[0.1], throws=True))
    cs.append(case("vertex NaN refused", [(NAN, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[0.1], throws=True))
    return cs

def rows_skin():
    cs = []
    def run(label, pts, radii, exact=True):
        P, F = o_skin(pts, radii)
        cs.append(case(label, pts, w1=radii, exp_pts=P if exact else None, exp_faces=F if exact else None, num=measure(P, F), mask=31))
    run("two points on x, equal radius 1, length 4", [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0)], [1.0, 1.0])
    run("two points on x, taper radius 1 to 2, length 3", [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0)], [1.0, 2.0])
    run("three points on y with two different tapers", [(0.0, 1.0, 0.0), (0.0, 3.0, 0.0), (0.0, 7.0, 0.0)], [0.5, 1.5, 0.25])
    run("two points along z", [(1.0, 1.0, 0.0), (1.0, 1.0, 2.5)], [0.75, 0.75])
    run("two points along -x", [(0.0, 0.0, 0.0), (-3.0, 0.0, 0.0)], [1.0, 1.0])
    run("two points along -y", [(0.0, 0.0, 0.0), (0.0, -2.0, 0.0)], [0.5, 0.5])
    run("two points along -z", [(0.0, 0.0, 0.0), (0.0, 0.0, -2.0)], [0.5, 0.5])
    run("two points along (1,1,0)", [(0.0, 0.0, 0.0), (1.0, 1.0, 0.0)], [0.25, 0.25])
    run("two points along (1,0,1)", [(0.0, 0.0, 0.0), (2.0, 0.0, 2.0)], [0.25, 0.5])
    run("two points along (0,1,1)", [(0.0, 0.0, 0.0), (0.0, 2.0, 2.0)], [0.25, 0.5])
    run("two points along (1,2,2)", [(1.0, 0.0, 0.0), (4.0, 6.0, 6.0)], [0.5, 0.5])
    run("two points along (2,1,1)", [(0.0, 0.0, 0.0), (4.0, 2.0, 2.0)], [0.5, 0.5])
    run("two points along (1,2,1)", [(0.0, 0.0, 0.0), (2.0, 4.0, 2.0)], [0.5, 0.5])
    run("two points along (1,1,2)", [(0.0, 0.0, 0.0), (2.0, 2.0, 4.0)], [0.5, 0.5])
    run("four points on a slanted line, radii 1, 2, 1, 3", [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0), (3.0, 3.0, 3.0), (4.0, 4.0, 4.0)], [1.0, 2.0, 1.0, 3.0])
    run("a chain whose last point deviates by exactly 1e-9 of its segment length (4e-9 over a segment of 4) is straight enough", [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (8.0, 4e-9, 0.0)], [1.0, 1.0, 1.0], exact=False)
    run("a short segment of length 0.5 with radius 0.1", [(0.0, 0.0, 0.0), (0.5, 0.0, 0.0)], [0.1, 0.1])
    # unequal segments: the bound is 1e-9 of the length of the segment that is being checked, not of the first, the last or an average one.
    # Lengths are powers of two so that 1e-9 * length is exact. A deviation sideways (y) of exactly 1e-9 of the checked segment is accepted, 1.0001e-9 of it refused.
    for lens in ((2.0, 16.0, 2.0, 16.0, 2.0), (16.0, 2.0, 16.0, 2.0, 16.0)):
        for k in range(1, len(lens)):
            def chain(dev, k=k, lens=lens):
                pts, x, y = [(0.0, 0.0, 0.0)], 0.0, 0.0
                for i, L in enumerate(lens):
                    x += L
                    y += dev if i == k else 0.0
                    pts.append((x, y, 0.0))
                return pts
            name = "chain of segments %s: segment %d (length %g)" % (", ".join("%g" % L for L in lens), k, lens[k])
            run(name + " deviates by exactly 1e-9 of its own length, accepted", chain(1e-9 * lens[k]), [1.0] * (len(lens) + 1), exact=False)
            cs.append(case(name + " deviates by 1.0001e-9 of its own length, refused", chain(1.0001e-9 * lens[k]), w1=[1.0] * (len(lens) + 1), throws=True))
    cs.append(case("an infinite later point on a slanted chain refused", [(0.0, 0.0, 0.0), (1.0, 1.0, 1.0), (2.0, INF, 2.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("one point refused", [(0.0, 0.0, 0.0)], w1=[1.0], throws=True))
    cs.append(case("fewer radii than points refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0], throws=True))
    cs.append(case("more radii than points refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("radius 0 refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0, 0.0], throws=True))
    cs.append(case("radius negative refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[-1.0, 1.0], throws=True))
    cs.append(case("radius NaN refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0, NAN], throws=True))
    cs.append(case("radius infinite refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[INF, 1.0], throws=True))
    cs.append(case("coincident first pair refused", [(1.0, 1.0, 1.0), (1.0, 1.0, 1.0)], w1=[1.0, 1.0], throws=True))
    cs.append(case("a coincident later pair refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("a bend refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("a reversal along the line refused", [(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (1.0, 0.0, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("a deviation of 4e-9 of the segment length (1.6e-8 over a segment of 4) refused", [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (8.0, 1.6e-8, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("a deviation of 1.01e-9 of the segment length (4.04e-9 over a segment of 4) refused", [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (8.0, 4.04e-9, 0.0)], w1=[1.0, 1.0, 1.0], throws=True))
    cs.append(case("point NaN refused", [(0.0, 0.0, 0.0), (NAN, 0.0, 0.0)], w1=[1.0, 1.0], throws=True))
    return cs

def ineq_cube(a):
    return lambda c: max(abs(c[0]), abs(c[1]), abs(c[2])) < a

def rows_remesh():
    cs = []
    def run(label, P, F, h, o, inside, bbox, mask=31):
        num, ncell = o_remesh(inside, bbox, h, o)
        cs.append(case(label, P, F, prm=[h, *o], num=num, mask=mask | (2016 if len(num) == 11 else 0)))
        return num
    C, CF = cube(1.0)
    num = run("cube of side 2, voxel 0.5: a 4x4x4 block of cells", C, CF, 0.5, (0.0, 0.0, 0.0), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    assert num[:3] == [98, 192, 96] and abs(num[3] - 24.0) < 1e-12 and abs(num[4] - 8.0) < 1e-12
    run("cube of side 2, voxel 1: cell centres sit on the faces' planes at +-0.5 (inside)", C, CF, 1.0, (0.0, 0.0, 0.0), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 1, origin (0.5,0,0): centres at x=-1, 0, 1, the ones on the faces are not inside", C, CF, 1.0, (0.5, 0.0, 0.0), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 0.5, origin (0.25,0.25,0.25): centres at multiples of 0.5, so some lie on the faces", C, CF, 0.5, (0.25, 0.25, 0.25), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 0.7, origin (0.1,0.2,0.3)", C, CF, 0.7, (0.1, 0.2, 0.3), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 1, origin (0.5-3e-12,0,0): the cell centres at x=1-3e-12 lie 3e-12 behind the +x face plane and are inside", C, CF, 1.0, (0.5 - 3e-12, 0.0, 0.0), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 1, origin (0.5+3e-12,0,0): the cell centres at x=1+3e-12 lie 3e-12 in front of the +x face plane and are outside", C, CF, 1.0, (0.5 + 3e-12, 0.0, 0.0), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("cube of side 2, voxel 1, origin (0,0.5-3e-12,0.5+3e-12): centres 3e-12 behind the +y plane and 3e-12 in front of the +z plane", C, CF, 1.0, (0.0, 0.5 - 3e-12, 0.5 + 3e-12), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    B, BF = box(1.5, 1.0, 0.5)
    run("box 3 x 2 x 1, voxel 0.5", B, BF, 0.5, (0.0, 0.0, 0.0), lambda c: abs(c[0]) < 1.5 and abs(c[1]) < 1.0 and abs(c[2]) < 0.5, ((-1.5, -1, -0.5), (1.5, 1, 0.5)))
    O, OF = octa(3.0)
    run("octahedron |x|+|y|+|z| < 3, voxel 1", O, OF, 1.0, (0.0, 0.0, 0.0), lambda c: abs(c[0]) + abs(c[1]) + abs(c[2]) < 3.0, ((-3, -3, -3), (3, 3, 3)))
    O2, O2F = octa(2.0)
    run("octahedron |x|+|y|+|z| < 2, voxel 0.5, origin (0.125,0.125,0.125)", O2, O2F, 0.5, (0.125, 0.125, 0.125), lambda c: abs(c[0]) + abs(c[1]) + abs(c[2]) < 2.0, ((-2, -2, -2), (2, 2, 2)))
    T, TF = tetra()
    T4 = [mul(p, 4.0) for p in T]
    def in_tet(c):
        # the tetrahedron (1,1,1),(1,-1,-1),(-1,1,-1),(-1,-1,1) scaled by 4: its four face half-spaces
        s = 4.0
        return (c[0] + c[1] + c[2] > -s) and (-c[0] + c[1] + c[2] < s) and (c[0] - c[1] + c[2] < s) and (c[0] + c[1] - c[2] < s)
    run("regular tetrahedron of edge 4*sqrt(8), voxel 1, origin (0.3,0.1,0.2)", T4, TF, 1.0, (0.3, 0.1, 0.2), in_tet, ((-4, -4, -4), (4, 4, 4)))
    P5, F5 = prism(4, 1.0, 1.0)
    big = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 100.0, 0.0), (0.0, 100.0, 0.0), (0.0, 0.0, 1000.0), (1.0, 0.0, 1000.0), (1.0, 100.0, 1000.0), (0.0, 100.0, 1000.0)]
    bigF = orient_out(big, [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [3, 7, 6, 2], [0, 4, 7, 3], [1, 2, 6, 5]])
    run("a grid of exactly 100000 cubes is accepted (1 x 100 x 1000)", big, bigF, 1.0, (0.0, 0.0, 0.0), lambda c: 0.0 < c[0] < 1.0 and 0.0 < c[1] < 100.0 and 0.0 < c[2] < 1000.0, ((0, 0, 0), (1, 100, 1000)), mask=15)
    over = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 9091.0, 0.0), (0.0, 9091.0, 0.0), (0.0, 0.0, 11.0), (1.0, 0.0, 11.0), (1.0, 9091.0, 11.0), (0.0, 9091.0, 11.0)]
    overF = orient_out(over, [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [3, 7, 6, 2], [0, 4, 7, 3], [1, 2, 6, 5]])
    cs.append(case("a grid of 100001 cubes (1 x 9091 x 11) refused", over, overF, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    run("cube of side 2, voxel 0.5, negative origin (-0.3,-0.2,-0.1)", C, CF, 0.5, (-0.3, -0.2, -0.1), ineq_cube(1.0), ((-1, -1, -1), (1, 1, 1)))
    run("box 3 x 2 x 1, voxel 0.5, origin (0.7,-0.9,0.4): unequal lower grid indices on the three axes", B, BF, 0.5, (0.7, -0.9, 0.4), lambda c: abs(c[0]) < 1.5 and abs(c[1]) < 1.0 and abs(c[2]) < 0.5, ((-1.5, -1, -0.5), (1.5, 1, 0.5)))
    SM, SMF = cube(0.25)
    run("a small cube of side 0.5 (faces of area 0.25), voxel 0.1, origin (0.03,0.02,0.01)", SM, SMF, 0.1, (0.03, 0.02, 0.01), ineq_cube(0.25), ((-0.25, -0.25, -0.25), (0.25, 0.25, 0.25)))
    def slab(cx, half, cy=1.0, cz=1.0, hy=1.0, hz=1.0):  # axis-aligned box, outward oriented, shifted to centre (cx, cy, cz)
        Bp, Bf = box(half, hy, hz)
        return [(p[0] + cx, p[1] + cy, p[2] + cz) for p in Bp], Bf
    E9 = 1e9
    Ap, Af = slab(E9 - 1.0, 1.0)
    run("a box whose upper grid index is exactly 1e9 (x from 1e9-2 to 1e9) is accepted", Ap, Af, 1.0, (0.0, 0.0, 0.0),
        lambda c: abs(c[0] - (E9 - 1.0)) < 1.0 and abs(c[1] - 1.0) < 1.0 and abs(c[2] - 1.0) < 1.0, ((E9 - 2.0, 0, 0), (E9, 2, 2)), mask=15)
    Bp2, Bf2 = slab(-E9 + 1.0, 1.0)
    run("a box whose lower grid index is exactly -1e9 (x from -1e9 to -1e9+2) is accepted", Bp2, Bf2, 1.0, (0.0, 0.0, 0.0),
        lambda c: abs(c[0] - (-E9 + 1.0)) < 1.0 and abs(c[1] - 1.0) < 1.0 and abs(c[2] - 1.0) < 1.0, ((-E9, 0, 0), (-E9 + 2.0, 2, 2)), mask=15)
    Cp, Cf = slab(E9 + 0.5, 0.5, 0.5, 0.5, 0.5, 0.5)
    cs.append(case("a one-cube box whose upper grid index is 1e9+1 (x from 1e9 to 1e9+1) refused", Cp, Cf, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    Dp, Df = slab(-E9 - 0.5, 0.5, 0.5, 0.5, 0.5, 0.5)
    cs.append(case("a one-cube box whose lower grid index is -1e9-1 (x from -1e9-1 to -1e9) refused", Dp, Df, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    Fp, Ff = slab(1e12, 1.0)
    cs.append(case("a small box far from the origin (x near 1e12 voxels) refused", Fp, Ff, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    Gp, Gf = slab(-1e12, 1.0)
    cs.append(case("a small box far on the negative side (x near -1e12 voxels) refused", Gp, Gf, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    Hp, Hf = box(3e9, 3e9, 3e9)
    cs.append(case("a cube of half-side 3e9 at voxel 1 (6e9 cubes along each axis) refused", Hp, Hf, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("a unit-scale cube at voxel 1e-300 (grid indices beyond double range) refused", C, CF, prm=[1e-300, 0.0, 0.0, 0.0], throws=True))
    # the grid is the bounding box rounded OUT to whole cubes: x in [0.7, 100000.2] is 100001 cubes (floor 0, ceil 100001), y and z in [0.2, 0.3] one each
    Kp, Kf = slab(50000.45, 49999.75, 0.25, 0.25, 0.05, 0.05)
    cs.append(case("a thin box x in [0.7, 100000.2], y and z in [0.2, 0.3] at voxel 1 covers 100001 cubes once rounded out to whole cubes, refused", Kp, Kf, prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    # a flat solid (one face, or a sheet of no thickness) has a grid axis of 0 cubes: count 0, nothing to scan, an empty result at once
    # (the other two axes are 9e8 cubes wide each, so a scan of their product would never end)
    cs.append(case("a flat triangle spanning 9e8 x 9e8 at voxel 1 has no cube on the z axis: an empty surface at once", [(0.0, 0.0, 0.0), (9e8, 0.0, 0.0), (0.0, 9e8, 0.0)], [[0, 1, 2]], prm=[1.0, 0.0, 0.0, 0.0],
                   num=[0, 0, 0, 0.0, 0.0], mask=31))
    cs.append(case("first corner out of range refused", C, [[9, 0, 1]], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("first corner negative refused", C, [[-1, 0, 1]], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("a cube too small for the voxel produces no cell and an empty surface", C, CF, prm=[3.0, 0.0, 0.0, 0.0], num=[0, 0, 0, 0.0, 0.0], mask=31))
    cs.append(case("voxel 0 refused", C, CF, prm=[0.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("voxel negative refused", C, CF, prm=[-1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("voxel NaN refused", C, CF, prm=[NAN, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("voxel infinite refused", C, CF, prm=[INF, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("origin x NaN refused", C, CF, prm=[1.0, NAN, 0.0, 0.0], throws=True))
    cs.append(case("origin y NaN refused", C, CF, prm=[1.0, 0.0, NAN, 0.0], throws=True))
    cs.append(case("origin z NaN refused", C, CF, prm=[1.0, 0.0, 0.0, NAN], throws=True))
    cs.append(case("origin x +infinity refused", C, CF, prm=[1.0, INF, 0.0, 0.0], throws=True))
    cs.append(case("origin y -infinity refused", C, CF, prm=[1.0, 0.0, -INF, 0.0], throws=True))
    cs.append(case("origin z +infinity refused", C, CF, prm=[1.0, 0.0, 0.0, INF], throws=True))
    cs.append(case("empty solid refused", [], [], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("solid without faces refused", C, [], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("a face of no area refused", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0)], [[0, 1, 2]], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    cs.append(case("vertex NaN refused", [(NAN, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[1.0, 0.0, 0.0, 0.0], throws=True))
    return cs

def rows_nedit():
    cs = []
    pts = [(1.0, 0.0, 0.0), (0.0, 2.0, 0.0), (-3.0, 0.0, 4.0), (1.0, 1.0, 1.0), (0.0, 0.0, 0.0)]
    cur = [(0.0, 0.0, 1.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.6, 0.0, 0.8), (0.0, 0.0, 1.0)]
    tgt = (0.0, 0.0, 0.0)
    for mode, nm in ((0, "radial"), (1, "directional")):
        for inv in (0, 1):
            for mix in (1.0, 0.5, 0.0, 0.25):
                cs.append(case("%s, mix %g, invert %d, target at the origin" % (nm, mix, inv), pts, prm=[mode, *tgt, mix, inv], aux=cur,
                               exp_pts=o_nedit(pts, cur, mode, tgt, mix, inv)))
    t2 = (1.0, 2.0, 3.0)
    for mode in (0, 1):
        cs.append(case("target (1,2,3), mix 0.7, mode %d" % mode, pts, prm=[mode, *t2, 0.7, 0], aux=cur, exp_pts=o_nedit(pts, cur, mode, t2, 0.7, 0)))
    cs.append(case("a point on the target takes direction 0: with mix 1 the sum vanishes and the current normal stays", [(1.0, 2.0, 3.0), (0.0, 0.0, 0.0)], prm=[0, *t2, 1.0, 0],
                   aux=[(0.0, 1.0, 0.0), (1.0, 0.0, 0.0)], exp_pts=[(0.0, 1.0, 0.0), unit(sub((0.0, 0.0, 0.0), t2))]))
    cs.append(case("opposite directions at mix 0.5 cancel and the current normal stays", [(2.0, 0.0, 0.0)], prm=[0, *tgt, 0.5, 0], aux=[(-1.0, 0.0, 0.0)], exp_pts=[(-1.0, 0.0, 0.0)]))
    # a sum of exactly length 0 keeps the current normal as it is, also when that normal is not of unit length
    for mode, inv, cur_x, nm in ((0, 0, -3.0, "radial"), (0, 1, 3.0, "radial inverted"), (1, 0, 3.0, "directional"), (1, 1, -3.0, "directional inverted")):
        cs.append(case("%s: a current normal of length 3 cancelled exactly by the direction at mix 0.75 stays as it is (not normalised)" % nm, [(2.0, 0.0, 0.0)],
                       prm=[mode, *tgt, 0.75, inv], aux=[(cur_x, 0.0, 0.0)], exp_pts=[(cur_x, 0.0, 0.0)]))
    # a sum that is tiny but not 0 is still normalised
    for tiny in (1e-12, 1e-30):
        cs.append(case("mix 0 with a current normal of length %g along x is normalised to unit length" % tiny, [(2.0, 0.0, 0.0)], prm=[0, *tgt, 0.0, 0], aux=[(tiny, 0.0, 0.0)], exp_pts=[(1.0, 0.0, 0.0)]))
        cs.append(case("mix 0 with a current normal of length %g along -y is normalised to unit length" % tiny, [(2.0, 0.0, 0.0)], prm=[0, *tgt, 0.0, 0], aux=[(0.0, -tiny, 0.0)], exp_pts=[(0.0, -1.0, 0.0)]))
    cs.append(case("mix 0.75 with a current normal (-2.999999999999, 0, 0): the sum is about +2.5e-13 along x and is normalised", [(2.0, 0.0, 0.0)], prm=[0, *tgt, 0.75, 0], aux=[(-2.999999999999, 0.0, 0.0)],
                   exp_pts=o_nedit([(2.0, 0.0, 0.0)], [(-2.999999999999, 0.0, 0.0)], 0, tgt, 0.75, 0)))
    cs.append(case("a current normal of length 3 is normalised after mixing at mix 0", [(2.0, 0.0, 0.0)], prm=[0, *tgt, 0.0, 0], aux=[(0.0, 3.0, 0.0)], exp_pts=[(0.0, 1.0, 0.0)]))
    # a current normal that is not unit length enters the mix as it is (not normalised first): length 3 at mix 0.5
    for mode, nm, p0 in ((0, "radial", (2.0, 0.0, 0.0)), (1, "directional", (2.0, 0.0, 0.0))):
        for inv in (0, 1):
            cs.append(case("%s, invert %d, a current normal of length 3 at mix 0.5 is mixed as it is" % (nm, inv), [p0], prm=[mode, *tgt, 0.5, inv], aux=[(0.0, 3.0, 0.0)],
                           exp_pts=o_nedit([p0], [(0.0, 3.0, 0.0)], mode, tgt, 0.5, inv)))
    cs.append(case("a current normal of length 2 along (1,1,0) at mix 0.25, target (1,2,3)", [(0.0, 1.0, 2.0)], prm=[1, *t2, 0.25, 0], aux=[(2.0, 2.0, 0.0)],
                   exp_pts=o_nedit([(0.0, 1.0, 2.0)], [(2.0, 2.0, 0.0)], 1, t2, 0.25, 0)))
    cs.append(case("no points", prm=[0, *tgt, 0.5, 0], exp_pts=[]))
    cs.append(case("mix 1.1 refused", pts, prm=[0, *tgt, 1.1, 0], aux=cur, throws=True))
    cs.append(case("mix -0.1 refused", pts, prm=[0, *tgt, -0.1, 0], aux=cur, throws=True))
    cs.append(case("mix NaN refused", pts, prm=[0, *tgt, NAN, 0], aux=cur, throws=True))
    cs.append(case("one normal short refused", pts, prm=[0, *tgt, 0.5, 0], aux=cur[:4], throws=True))
    cs.append(case("one normal too many refused", pts, prm=[0, *tgt, 0.5, 0], aux=cur + [(0.0, 0.0, 1.0)], throws=True))
    cs.append(case("target NaN refused", pts, prm=[0, NAN, 0.0, 0.0, 0.5, 0], aux=cur, throws=True))
    cs.append(case("point NaN refused", [(NAN, 0.0, 0.0)], prm=[0, *tgt, 0.5, 0], aux=[(0.0, 0.0, 1.0)], throws=True))
    cs.append(case("current normal infinite refused", [(1.0, 0.0, 0.0)], prm=[0, *tgt, 0.5, 0], aux=[(INF, 0.0, 1.0)], throws=True))
    return cs

def rows_wnormals():
    cs = []
    def run(label, P, F, extra_check=None):
        for mode, nm in ((0, "area"), (1, "angle"), (2, "area times angle")):
            cs.append(case("%s, weighting by %s" % (label, nm), P, F, prm=[mode], exp_pts=o_wnormals(P, F, mode)))
    C, CF = cube(1.0)
    run("cube: every corner (+-1,+-1,+-1)/sqrt3", C, CF)
    B, BF = box(1.5, 1.0, 0.5)
    run("box 3 x 2 x 1", B, BF)
    T, TF = tet3()
    run("tetrahedron with legs 3, 2, 1", T, TF)
    M = [(0.0, 0.0, 0.0), (3.0, 0.0, 0.0), (2.0, 2.0, 0.0), (-1.0, 1.0, 0.0), (1.0, 0.0, 2.0)]
    MF = [[0, 1, 2, 3], [0, 3, 4], [0, 4, 1]]
    run("a quad and two triangles around vertex 0 (areas 5, 1.5, 3)", M, MF)
    H, HF = prism(5, 2.0, 1.5)
    run("pentagonal prism", H, HF)
    flat = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), (0.0, 1.0, 0.0), (1.0, 1.0, 0.0)]
    run("a collinear triangle (zero area) adds nothing next to a real one", flat, [[0, 1, 2], [0, 1, 4], [0, 4, 3]])
    iso = T + [(5.0, 5.0, 5.0)]
    run("a vertex of no face has the zero normal", iso, TF)
    G, GF = grid(2, 1)
    cs.append(case("a flat sheet with opposite-wound faces cancels at the shared vertices", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2], [0, 3, 2]], prm=[0],
                   exp_pts=o_wnormals([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2], [0, 3, 2]], 0)))
    zero_dup = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (5.0, 5.0, 5.0), (5.0, 5.0, 5.0), (6.0, 5.0, 5.0)]
    zf = [[0, 1, 2], [3, 4, 5]]
    for mode in (1, 2):
        cs.append(case("a zero-area face with coincident corners is skipped, weighting %d" % mode, zero_dup, zf, prm=[mode], exp_pts=o_wnormals(zero_dup, zf, mode)))
    sc = [(0.0, -5.5, -1.0), (0.0, -1.5, -0.5), (0.0, 0.5, -0.25), (0.0, -1.0, 3.0), (2.0, -1.0, 1.0)]
    scf = [[0, 1, 2, 3], [1, 3, 4]]
    for mode in (1, 2):
        cs.append(case("a face with a straight (180 degree) corner next to a second face at that vertex, weighting %d: its angle is pi" % mode, sc, scf, prm=[mode], exp_pts=o_wnormals(sc, scf, mode)))
    sp = [(-2.75, -4.75, -0.75), (-2.0, 0.5, -1.5), (-3.25, -8.25, -0.25), (0.0, 0.0, 0.0), (-2.0, 3.0, 4.0)]
    spf = [[0, 1, 2, 3], [1, 3, 4]]
    for mode in (1, 2):
        cs.append(case("a face with a spike (0 degree) corner next to a second face at that vertex, weighting %d: its angle is 0" % mode, sp, spf, prm=[mode], exp_pts=o_wnormals(sp, spf, mode)))
    dup = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)]
    cs.append(case("area weighting does not look at angles, so a coincident corner pair is accepted", dup, [[0, 1, 2, 3]], prm=[0], exp_pts=[(0.0, 0.0, 1.0)] * 4))
    cs.append(case("angle weighting refuses a face with two coincident corner positions", dup, [[0, 1, 2, 3]], prm=[1], throws=True))
    cs.append(case("area-times-angle weighting refuses a face with two coincident corner positions", dup, [[0, 1, 2, 3]], prm=[2], throws=True))
    cs.append(case("face of two corners refused", C, [[0, 1]], prm=[0], throws=True))
    cs.append(case("first corner out of range refused", C, [[9, 0, 1]], prm=[0], throws=True))
    cs.append(case("first corner negative refused", C, [[-1, 0, 1]], prm=[0], throws=True))
    cs.append(case("repeated corner refused", C, [[0, 1, 0]], prm=[0], throws=True))
    cs.append(case("corner index out of range refused", C, [[0, 1, 8]], prm=[0], throws=True))
    cs.append(case("vertex NaN refused", [(0.0, NAN, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)], [[0, 1, 2]], prm=[0], throws=True))
    return cs

# ---------------------------------------------------------------- the row table
def rowdef(id_, ident, test, op, name, cases, statement, clauses, corpus, rest, tol_text, struct=False):
    if PENDING[0]:
        clauses = list(clauses[:-1]) + [(clauses[-1][0], clauses[-1][1] + "; " + PENDING[0])]
        PENDING[0] = None
    ROWS.append({"id": id_, "ident": ident, "test": test, "op": op, "name": name, "cases": cases, "statement": statement, "clauses": clauses,
                 "corpus": corpus, "rest": rest, "tol": tol_text})

def subdiv_corpus(cs):
    exact = [c for c in cs if c["exp_faces"] is not None]
    meshes = {(tuple(c["pts"]), tuple(tuple(f) for f in c["faces"])) for c in exact}
    lv = sorted({int(c["prm"][0]) for c in exact})
    allm = {(tuple(c["pts"]), tuple(tuple(f) for f in c["faces"])) for c in cs if c["mask"] and c["throws"] == 0}
    alllv = sorted({int(c["prm"][0]) for c in cs if c["mask"] and c["throws"] == 0})
    return ("%d table cases (%d refusals); %d cases tabulate exact vertex and face lists (levels %s) on %d distinct meshes, and all %d non-refusal cases on %d distinct meshes (levels %s) check counts, area and volume; expected values from tools/xo/family_harness/gen_modifiers.py"
            % (len(cs), sum(c["throws"] for c in cs), len(exact), ", ".join(map(str, lv)), len(meshes), sum(1 for c in cs if c["mask"] and c["throws"] == 0), len(allm), ", ".join(map(str, alllv))))

TOLP = "1e-12 on coordinates (a 0.1 percent error in a formula term is caught); counts, indices and flags exact"

def build_rows():
    ROWS.clear()
    n = lambda cs: (len(cs), sum(c["throws"] for c in cs))
    cs = rows_cast()
    rowdef("D8-BLENDER-MODIFIER-0006", "k0006", "FamModifiersCast", 0, "CastVertices", cs,
           "Cast modifier, closed-form model (kernel CastVertices): each point moves by Factor of the way (any finite Factor, also negative or above 1) to its projection on a sphere, an upright cylinder (axis parallel to z through the centre, z kept) or an axis-aligned cube of half-size Radius around a centre (sphere: along the line to the centre; cylinder: along the line to the axis; cube: scaled so its largest axis offset equals Radius); a point on the centre or on the cylinder axis has no projection and stays; a radius that is not positive and finite, or a non-finite factor, point or centre, is refused with an invalid-argument error.",
           [("c1", "each point lands on p + factor * (projection - p) for sphere, cylinder and cube targets, factors 1, 0.5, 0, -0.5, 2, centred and off-centre, with ties between axes for the cube"),
            ("c2", "a point on the centre (sphere, cube) or on the axis (cylinder) stays, and the cylinder keeps z whatever the centre's z"),
            ("c3", "a radius of zero, negative, NaN or infinite, a NaN factor, a NaN point coordinate (each axis) and an infinite centre coordinate (each axis) are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on points at, near and away from the centre and axis, three shapes, five factors, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's default radius (taken from the mean distance), its Size option that scales a cuboid target, the per-axis switches, vertex-group and control-object scoping, and the cylinder along any axis",
           TOLP)
    cs = rows_displace()
    fin(cs, [("a vertex", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0013", "k0013", "FamModifiersDisplace", 1, "DisplaceVertices", cs,
           "Displace modifier, closed-form model (kernel DisplaceVertices with VertexNormals): every vertex moves by (texture - midlevel) * strength along the unit vertex normal (the normalised sum of the vector areas of its faces; a vertex of no face does not move) or along the x, y or z axis, where the texture is a constant or a ramp clamp((p[axis] - lo) / (hi - lo), 0, 1) of the vertex's own original coordinate; a ramp with hi not above lo or an axis outside 0..2, a non-finite number or vertex, and a malformed face (fewer than 3 corners, a repeated or out-of-range corner) are refused with an invalid-argument error.",
           [("c1", "the displacement along the normal, along x, y and z, for constant textures above, below and equal to the midlevel and for negative strength equals (texture - midlevel) * strength times the direction, with cube, tetrahedron and sheet normals"),
            ("c2", "a ramp along each axis gives 0 at lo, 1 at hi, linear values between and clamps outside its range"),
            ("c3", "the vertex normal of a tetrahedron with unequal faces is the area-weighted one, a sheet's is +z, and a vertex that no face uses does not move"),
            ("c4", "an empty or reversed ramp range, a ramp end that is NaN or -infinity (lower) or +infinity (upper), a ramp axis of 3 or -1, NaN or infinite numbers, a face of two corners, a corner index equal to the vertex count or negative, a repeated corner and a non-finite vertex are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on a cube, a tetrahedron with unequal faces, a flat sheet and a vertex row, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's texture types, texture coordinates, direction options (including its RGB-to-XYZ and custom-space modes), vertex-group scoping and its handling of normals that change while displacing",
           TOLP)
    cs = rows_lattice()
    fin(cs, [("a point", _setter("pts", 0)), ("a control point", _setter("aux", 0)), ("the lower box corner", _setter("prm", 0)), ("the upper box corner", _setter("prm", 3))])
    rowdef("D8-BLENDER-MODIFIER-0047", "k0047", "FamModifiersLattice", 2, "LatticeDeform", cs,
           "Lattice modifier, closed-form model (kernel LatticeDeform): a box with nx*ny*nz (each at least 2) control points, given where the lattice has been moved to, carries each point to the piecewise trilinear interpolation of the control points of the cell that holds it (a point outside the box acts as the nearest point of the box); a lattice at rest returns the points, a uniform scale or shift of the control points scales or shifts them, and a count that does not match, a size under 2, a box with no extent and non-finite numbers are refused with an invalid-argument error.",
           [("c1", "a lattice at rest, scaled, translated, sheared and bulged returns the closed-form images of the points for 2x2x2 and 3x3x3 lattices"),
            ("c2", "3x2x2, 2x3x2 and 2x2x3 lattices with one raised middle plane move points by the interpolation of the cell they lie in (cell choice and index strides along each axis), including points on cell boundaries and on the upper box face"),
            ("c3", "points outside the box act as the nearest box point"),
            ("c4", "sizes under 2 on each axis, 7 or 9 control points for a 2x2x2 lattice, a box without extent on each axis or with a reversed extent, and NaN or infinite points, control points or box corners (the lower corner at -infinity on x and z, the upper one at +infinity) are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on a cube box and a shifted box, five lattice sizes, expected values from tools/xo/family_harness/gen_modifiers.py (sum over the 8 cell corners)" % n(cs),
           "the reference modifier's higher-order (B-spline) lattice interpolation, its binding of a lattice object and its object space, the lattice resolution and shape-key interplay and vertex-group scoping",
           TOLP)
    cs = rows_warp()
    fin(cs, [("a point", _setter("pts", 0)), ("the from point", _setter("prm", 0)), ("the to point", _setter("prm", 3))])
    rowdef("D8-BLENDER-MODIFIER-0079", "k0079", "FamModifiersWarp", 3, "WarpVertices", cs,
           "Warp modifier, closed-form translation model (kernel WarpVertices with FalloffWeight): every point moves by strength * w * (to - from), where w depends on the point's distance d to `from` and the radius R through t = d / R: no falloff 1 everywhere, otherwise 0 from t = 1 and, below it, Linear 1 - t, Smooth 1 - (3t^2 - 2t^3), Root sqrt(1 - t), Sphere sqrt(1 - t^2) or Sharp (1 - t)^2; a radius that is not positive and finite and non-finite numbers are refused with an invalid-argument error.",
           [("c1", "all six falloffs give the closed-form shift at distances 0, 0.5, 1, 2, 3 and 4 from the origin point for radius 2 and radius 4, for strengths 1, -0.5 and 0, and the shift is exactly zero from t = 1 on"),
            ("c2", "from equal to `to` moves nothing and an empty point list gives an empty list"),
            ("c3", "radius zero, negative, NaN or +infinity, NaN strength, NaN from, infinite to and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals) for six falloffs on points at known distances, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's rotation and scaling between the two centres (this model only translates), its texture-driven falloff, the object-centre options and vertex-group scoping",
           TOLP)
    cs = rows_wave()
    fin(cs, [("a point", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0080", "k0080", "FamModifiersWave", 4, "WaveVertices", cs,
           "Wave modifier, closed-form model (kernel WaveVertices): z changes by height * damp * sin(2 pi (d - speed * time) / width + phase), where d is x - x0 (axis 0), y - y0 (axis 1) or the distance to (x0, y0) (axis 2), and damp is max(0, 1 - |d| / falloff) when falloff is above 0 and 1 when it is 0; x and y never change; a width that is not positive and finite, a negative or non-finite falloff, an axis outside 0..2 and non-finite numbers or points are refused with an invalid-argument error.",
           [("c1", "the three axes give the closed-form z at points of known distance, with a start position, speed and time (travelling), phase and height 2 and 1.5, and height 0 changes nothing"),
            ("c2", "with a falloff distance the damping is linear in |d| (also for negative d) and is exactly zero beyond the distance"),
            ("c3", "width zero, negative, NaN or +infinity, a negative, NaN or +infinity falloff, axis 3 or -1, NaN in height, speed, time, phase, an infinite start coordinate and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on points spread over four quadrants, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's lifetime and start-delay window, its normal-direction displacement option, cyclic and falloff options, texture and vertex-group scoping, and the per-axis Normals mode",
           TOLP)
    cs = rows_shrink()
    fin(cs, [("a point (plane target)", _setter("pts", 0)), ("the plane point", _setter("prm", 1)), ("the plane normal", _setter("prm", 4))], pick=lambda c: c["prm"][0] == 5)
    fin(cs, [("a point (sphere target)", _setter("pts", 0)), ("the sphere centre", _setter("prm", 1))], pick=lambda c: c["prm"][0] == 6)
    PENDING[0] = "a NaN and an infinity in each of the x, y and z coordinates of a point, the plane point and the plane normal (plane target) and of a point and the sphere centre (sphere target) are refused with an invalid-argument error as well"
    rowdef("D8-BLENDER-MODIFIER-0034", "k0034", "FamModifiersShrinkwrap", 5, "ShrinkwrapToPlane / ShrinkwrapToSphere", cs,
           "Shrinkwrap modifier to a plane or a sphere, closed-form nearest-point model (kernel ShrinkwrapToPlane and ShrinkwrapToSphere): each point moves to its nearest point of the target and then by `offset` further to the side it came from (plane: along the unit normal, sign by the side, on the plane counts as the positive side; sphere: radially, the sphere's radius growing by the offset); a point at the sphere's centre stays; a zero or non-finite normal, a radius that is not positive and finite and non-finite numbers or points are refused with an invalid-argument error.",
           [("c1", "plane targets (axis-aligned and tilted, normal of length 2 and 1.7, point not at the origin) with offsets 0, +0.25, -0.5 on points above, below and on the plane"),
            ("c2", "sphere targets (centre off the origin) with offsets 0, 0.5 and -1 for points on, inside, outside and at the centre"),
            ("c3", "a zero, NaN or infinite normal (on z and on x), an infinite plane point, NaN offsets, sphere radius zero, negative, NaN or +infinity, a NaN sphere centre and NaN points are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on points on both sides of each target, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's other target kinds (nearest surface point of an arbitrary mesh, projection along an axis, nearest vertex, target normal project), its wrap-on-surface mode choices, the limit and vertex-group scoping",
           TOLP)
    cs = rows_curve()
    fin(cs, [("a point", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0010", "k0010", "FamModifiersCurve", 7, "CurveBend", cs,
           "Curve modifier, closed-form circular-arc model (kernel CurveBend): the x axis is bent onto the circle of radius R in the xy plane with its centre at (0, R), so that a point (x, y, z) goes to ((R - y) sin(x / R), R - (R - y) cos(x / R), z): points on the axis keep their arc length (a quarter turn at x = R pi / 2 lands on (R, R), a half turn on (0, 2R)), a y offset moves a point toward (positive y) or away from the circle centre, and z is kept; a radius that is not positive and finite and a non-finite point are refused with an invalid-argument error.",
           [("c1", "points along the axis, with y offsets inside, on and outside the circle, negative x and several turns, map to the closed-form positions for radius 2 and 0.5"),
            ("c2", "a quarter turn lands on (R, R), a half turn on (0, 2R) and z is kept"),
            ("c3", "radius zero, negative, NaN or infinite and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals) for radius 2 and 0.5, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's deformation along an arbitrary curve object (spline evaluation, tangent frames, twist and radius), its deformation axis choice and its bounds-clamp option",
           TOLP)
    cs = rows_armature()
    fin(cs, [("a point", _setter("pts", 0)), ("a bone pivot", _setter("bone", 0, 0)), ("a bone axis", _setter("bone", 0, 3)), ("a bone translation", _setter("bone", 0, 6))])
    rowdef("D8-BLENDER-MODIFIER-0001", "k0001", "FamModifiersArmature", 8, "ArmatureDeform", cs,
           "Armature modifier, closed-form rigid-bone skinning model (kernel ArmatureDeform): each bone turns by an angle about its axis (any length, normalised) through a pivot and then shifts by a translation; a vertex goes to the mean of its images under the bones that carry weight for it, weighted by the weights divided by their sum (a bone listed twice adds its weights); a vertex with no weight entries or a zero weight sum stays; a bone index out of range, a negative or non-finite weight, a zero or non-finite axis, a non-finite pivot, angle or translation and a weight list count that differs from the vertex count are refused with an invalid-argument error.",
           [("c1", "one-bone cases (quarter turn through the origin and through another pivot, translation only, turn then translation, axis of length 2, half turn about x with a second bone about a diagonal axis, rotation about y) give the closed-form positions computed with quaternion rotation"),
            ("c2", "two-bone blends with weights 0.5/0.5, 0.3/0.1 (normalised), per-vertex differing weights, a repeated bone entry and vertices with no or zero weights give the weighted means and unchanged positions; a weight sum that is tiny but not zero (1e-12, 1e-30, with one bone or two) is normalised and moves the vertices fully"),
            ("c3", "a bone index of -1 or equal to the bone count, a negative, NaN or infinite weight, a zero or infinite axis, NaN angle, NaN pivot, infinite translation, one weight list too few or too many and a NaN point are refused, a bad entry (bone index 9 or -1, negative, NaN or infinite weight) in the first or the second place of a two-entry list of one vertex is refused, and so is a bad bone 0 (zero or infinite axis, NaN pivot or angle, infinite translation) next to a used good bone 1, and so is a bone with a zero or infinite axis, a NaN pivot or angle or an infinite translation that no weight list refers to (every bone is checked, also with all weight lists empty) with an invalid-argument error")],
           "%d table cases (%d refusals) on four vertices and two bones, expected values from tools/xo/family_harness/gen_modifiers.py (quaternion rotation, independent of the C++ axis-angle form)" % n(cs),
           "the reference modifier's bone envelopes, bone-to-vertex-group matching, dual-quaternion skinning, bone roll and scale handling and rest-pose matrices",
           TOLP)
    cs = rows_anchor()
    fin(cs, [("a point", _setter("pts", 0)), ("the centre", _setter("prm", 0)), ("the translation", _setter("prm", 3))])
    rowdef("D8-BLENDER-MODIFIER-0024", "k0024", "FamModifiersAnchor", 9, "AnchorDeform", cs,
           "Anchor modifier (vertices following a moving anchor), closed-form model (kernel AnchorDeform with FalloffWeight): each point p moves to p + strength * w * (q - p), where q = centre + scale * (p - centre) + translation, and w is the point's own vertex weight (all 1 when the list is empty) times the falloff of its distance to the centre over the radius (none, linear, smooth, root, sphere, sharp as for Warp); a radius that is not positive and finite, a weight list of the wrong size, a weight outside [0, 1] and non-finite numbers or points are refused with an invalid-argument error.",
           [("c1", "all six falloff kinds with translation, pure scale 2, scale 0.5 with translation, strengths 1, -1, 0.5 and 0 give the closed-form positions"),
            ("c2", "vertex weights scale each point's own pull, and weights of exactly 0 and 1 are accepted"),
            ("c3", "radius zero, NaN or +infinity, a weight list one short or one long, weights 1.0000001 and -1e-9, a first weight of 1.5 and one of -0.25 with the others fine, NaN scale, NaN strength, NaN centre, infinite translation and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on six points at known distances from the centre, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's binding to a moving object and bone through its matrices, the stored rest matrix, its falloff types and curve, uniform-falloff and vertex-group scoping and the interplay with other modifiers",
           TOLP)
    cs = rows_lap()
    fin(cs, [("a vertex", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0046", "k0046", "FamModifiersLaplacianSmooth", 10, "LaplacianSmooth", cs,
           "Laplacian smooth modifier, closed-form uniform-weight model (kernel LaplacianSmooth): `iterations` rounds in each of which every vertex that has edge neighbours moves to p + lambda * w * (mean of its neighbours' positions of the previous round - p), with w its vertex weight in [0, 1] (1 when no list is given); a vertex without neighbours stays; on a centred cube a corner scales by (1 - 2 lambda / 3) per round; a negative iteration count, a non-finite lambda or vertex, a weight list of the wrong size or a weight outside [0, 1] and a malformed face are refused with an invalid-argument error.",
           [("c1", "a cube for lambda 0.5, 1, -0.25, 0 and 0.3 and 0 to 7 rounds equals the closed form (1 - 2 lambda / 3)^rounds times each corner (checked at lambda 0.5 and 2 rounds directly), and a 3x3 bumped sheet and the unequal tetrahedron with a lone vertex give the Jacobi iteration of the mean"),
            ("c2", "vertex weights 1, 0, 0.5, 0.25 on a sheet and a cube scale each vertex's own step, and two disconnected triangles and a vertex of no face are smoothed or kept independently"),
            ("c3", "a negative iteration count, NaN and infinite lambda, a weight list one short or one long, weights 1.5 and -0.25 (also as the first weight with the rest fine), a face with a repeated corner (also a non-adjacent one, [0,1,2,1]), a face of two corners, an out-of-range corner and a corner index equal to the vertex count (8, in the first, last and a later face) and a NaN vertex are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on a cube, a bumped 3x3 sheet, a tetrahedron with a lone vertex and two triangles, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's cotangent-weighted Laplacian, its volume-preservation option, its per-axis switches, the boundary handling and its vertex-group scoping",
           TOLP)
    cs = rows_uvproject()
    fin(cs, [("a point", _setter("pts", 0)), ("the origin", _setter("prm", 0)), ("the u axis", _setter("prm", 3)), ("the v axis", _setter("prm", 6))])
    rowdef("D8-BLENDER-MODIFIER-0072", "k0072", "FamModifiersUvProject", 11, "UvProject", cs,
           "UV Project modifier, closed-form planar projector model (kernel UvProject): a point p gets the coordinates u = (p - origin) . eu / scale_u + offset_u and v = (p - origin) . ev / scale_v + offset_v, with eu and ev the normalised projector axes (of any positive length, not necessarily perpendicular); a zero or non-finite axis, a scale that is not positive and finite, non-finite offsets, origin or points are refused with an invalid-argument error.",
           [("c1", "front projection, a shifted origin with swapped axes, scales 2 and 0.5, offsets, axes of length 4 and 0.1, oblique axes and axes along (1,2,2) and (2,1,-2) give the closed-form coordinates, with the third coordinate 0"),
            ("c2", "no points give no coordinates"),
            ("c3", "each zero axis, scale zero, negative, NaN and infinite in each slot, NaN offsets, an infinite origin, NaN and infinite axes (u and v) and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on four points and eight projector set-ups, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's perspective and orthographic camera projectors, its aspect and image-size handling, its projector objects, the UV map selection and polygon scoping",
           TOLP)
    cs = rows_uvwarp()
    fin(cs, [("a coordinate triple", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0073", "k0073", "FamModifiersUvWarp", 12, "UvWarp", cs,
           "UV Warp modifier, closed-form 2D transform model (kernel UvWarp): every (u, v) goes to centre + R(angle) * diag(scale_u, scale_v) * ((u, v) - centre) + offset, the scale applied first and the counter-clockwise rotation second (the third input coordinate is ignored and the output's is 0); a non-finite parameter or coordinate is refused with an invalid-argument error.",
           [("c1", "identity, uniform and non-uniform scale about the centre, a quarter turn, an angle of 0.3 about another centre, an offset, scale then quarter turn (1,0) -> (0,2), and all together give the closed-form coordinates, with the third coordinate 0 even for an input third coordinate of 5"),
            ("c2", "an empty list gives an empty list"),
            ("c3", "each of the seven parameters non-finite, and a NaN coordinate, are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on six coordinate pairs, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's driving by two objects (axis and rotation sources), its UV map choice, the polygon scoping and vertex-group falloff",
           TOLP)
    cs = rows_mix()
    rowdef("D8-BLENDER-MODIFIER-0075", "k0075", "FamModifiersWeightMix", 13, "WeightMix", cs,
           "Vertex weight mix modifier, closed-form model (kernel WeightMix): for the vertices that the set selects (all, a > 0, b > 0, either, both), the weight becomes a + factor * (mix(a, b) - a) clamped to [0, 1], with mix one of b, a + b, a - b, a * b, a / b (a when b is 0), |a - b| and (a + b) / 2; the other vertices keep a; weight lists of different sizes, weights outside [0, 1], a factor outside [0, 1] and NaN are refused with an invalid-argument error.",
           [("c1", "all 7 mix modes over all 5 vertex sets at factor 1 on eight weight pairs including zeros and ones, and all 7 modes at factor 0.4, equal the closed-form lists"),
            ("c2", "factor 0 keeps a; sums above 1 and differences below 0 clamp; division by zero keeps a; weights of exactly 0 and 1 are accepted; an empty list gives an empty list"),
            ("c3", "a longer than b, a shorter than b, weights of 1.1 and -0.1 in either list, NaN weights and factors 1.1, -0.1 and NaN are refused with an invalid-argument error")],
           "%d table cases (%d refusals), every mode and set combination, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's vertex-group names and its missing-group handling, its global influence mask and falloff-curve options, its normalisation switches and its texture-driven mixing",
           "1e-12 on weights (a 0.1 percent error in a mix term is caught)")
    cs = rows_subdiv(True)
    fin(cs, [("a vertex", _setter("pts", 0))], pick=lambda c: len(c["pts"]) > 0)
    rowdef("D8-BLENDER-MODIFIER-0037", "k0037", "FamModifiersSubdivision", 14, "Subdivide (smooth)", cs,
           "Subdivision modifier, closed-form Catmull-Clark model (kernel Subdivide with smooth = true): each level replaces every polygon corner by a quad (old vertex, edge point to the next corner, face point, edge point from the previous corner); new vertices are the old ones, then one face point per face (centroid), then one point per edge in order of first appearance; an edge with two faces gets (a + b + fa + fb) / 4, a boundary edge its midpoint, a vertex with n edges and no boundary edge (F + 2R + (n - 3) P) / n, a vertex on exactly two boundary edges (6P + e1 + e2) / 8, any other vertex stays; counts follow V' = V + E + F, E' = 2E + sum of face sizes, F' = sum of face sizes (a centred cube at level 1 has corner 5/9 of its old position, 26 vertices, 48 edges, 24 faces); levels outside 0..5, an edge with more than two faces, a malformed face and a non-finite vertex are refused with an invalid-argument error.",
           [("c1", "vertex lists and quad lists equal the oracle's exactly in order, for a cube (levels 0, 1, 2), an unequal tetrahedron (1, 2), an octahedron, pentagonal and hexagonal prisms, single quad and triangle, sheets, two quads meeting only at a vertex (a symmetric pair and an unequal pair, whose pinch vertex has four boundary edges and stays), a lone unused vertex, an open fan and an empty mesh"),
            ("c2", "vertex, edge and face counts, area and signed volume (V, E, F, area, volume of the measured output) equal the oracle's for every case, and for the cube at levels 3 and 5 as well, where positions are not tabulated"),
            ("c3", "levels 6 and -1, three faces on an edge, a face of two corners, a repeated corner, an out-of-range corner and a NaN vertex are refused with an invalid-argument error")],
           subdiv_corpus(cs),
           "the reference modifier's limit-surface evaluation (this model tabulates levels only), creases and edge-crease weights, UV smoothing options, quality and optimal-display settings, the viewport/render level split and its adaptive and GPU variants",
           TOLP)
    cs = rows_subdiv(False)
    fin(cs, [("a vertex", _setter("pts", 0))], pick=lambda c: len(c["pts"]) > 0)
    rowdef("D8-BLENDER-MODIFIER-0054", "k0054", "FamModifiersMultires", 14, "Subdivide (flat)", cs,
           "Multiresolution modifier, closed-form flat-subdivision model (kernel Subdivide with smooth = false): each level replaces every polygon corner by a quad (old vertex, edge midpoint to the next corner, face centroid, edge midpoint from the previous corner) without moving any old vertex, so that the surface does not change (area and volume of a cube stay 24 and 8 at every level) while the counts follow V' = V + E + F, E' = 2E + sum of face sizes, F' = sum of face sizes; levels outside 0..5, an edge with more than two faces, a malformed face and a non-finite vertex are refused with an invalid-argument error.",
           [("c1", "vertex lists and quad lists equal the oracle's exactly in order, for a cube (levels 0, 1, 2), an unequal tetrahedron (1, 2), an octahedron, pentagonal and hexagonal prisms, single quad and triangle, sheets, two quads meeting only at a vertex (a symmetric pair and an unequal pair, whose pinch vertex has four boundary edges and stays), a lone unused vertex, an open fan and an empty mesh"),
            ("c2", "counts, area and signed volume of the output equal the oracle's for every case, and for the cube at levels 3 and 5 as well; area and volume equal the input's"),
            ("c3", "levels 6 and -1, three faces on an edge, a face of two corners, a repeated corner, an out-of-range corner and a NaN vertex are refused with an invalid-argument error")],
           subdiv_corpus(cs),
           "the reference modifier's stored displacement levels, its sculpt, reshape and apply operations, its Catmull-Clark and linear smoothing variants, UV and boundary smoothing options and the level-switching behaviour",
           TOLP)
    cs = rows_wire()
    fin(cs, [("a vertex", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0083", "k0083", "FamModifiersWireframe", 15, "Wireframe", cs,
           "Wireframe modifier, closed-form flat inset-ring model (kernel Wireframe): each convex face is turned into a ring of one quad per edge between the original corners and an inner polygon whose edges are `thickness` away from the original edges (the inner corner lies on the corner's bisector, thickness / sin(half the corner angle) away); vertices are the old ones then the inner corners of each face in face order, quads [p_i, p_i+1, q_i+1, q_i]; the ring area of a square of side 2 is 4 - (2 - 2 t)^2; a thickness that is not positive and finite, one that collapses or turns over a face (an inner edge no longer pointing the way of its outer edge; the exact collapse thickness itself is not pinned), a straight or spiked corner, a coincident corner and a malformed face are refused with an invalid-argument error.",
           [("c1", "inner corners and ring quads equal the oracle's exactly for a square, cube, rectangle, equilateral triangle, hexagonal prism, a tilted parallelogram wound both ways, a pentagon with unequal angles and a mixed square and triangle, with the inner corners computed by intersecting offset edge lines"),
            ("c2", "vertex, edge and face counts and the area of the ring surface equal the oracle's, and thickness 0.999 on a side-2 square is accepted while 1.0001 and 1.2 are refused; a triangle of side 2 is accepted at 0.5773 and refused at 0.58 (its inradius is 0.57735; the exact collapse is not pinned, rounding decides there), and a trapezoid with bottom 10, top 1 and height 4 started at each of its four corners is accepted at thickness 1.2 and refused at 1.5, where only the short top edge is turned over"),
            ("c3", "thickness zero, negative, NaN or infinite, a straight corner, a spike, coincident corners, a face of two corners, a corner index equal to the vertex count (4 on the square, in the first and last place), a non-adjacent repeated corner ([0,1,2,1], and an eight-corner loop of two squares touching at vertex 0 that visits vertex 0 twice) and a NaN vertex are refused with an invalid-argument error")],
           "%d table cases (%d refusals), expected values from tools/xo/family_harness/gen_modifiers.py (offset-line intersection, independent of the bisector form in the C++)" % n(cs),
           "the reference modifier's solid wire (extruded tube) with offset, boundary, crease, replace-original and material options, its thickness-by-vertex-group scoping and its even-thickness and relative-thickness modes. The separate checks that refuse a non-finite vertex and a face of two corners before the corner work are not told apart by this function's table: its later length and direction tests refuse those inputs as well.",
           TOLP)
    cs = rows_skin()
    fin(cs, [("a point", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0064", "k0064", "FamModifiersSkin", 16, "SkinChain", cs,
           "Skin modifier, closed-form straight-chain model (kernel SkinChain): a chain of collinear points with a square section of half-side radii[i] at point i becomes a box tube: four corners per point at +-u +-v with u = unit(d x e) for the unit axis e of the smallest component of the chain direction d (ties x before y before z) and v = d x u, four side quads per segment and two end caps, outward oriented, so that equal radii r over length L give volume (2r)^2 L and a taper from half-side r1 to r2 gives the square frustum volume L / 3 (A1 + A2 + sqrt(A1 A2)), A = (2r)^2; fewer than two points, radii of another count or not positive and finite, a first pair of coincident points, a bend or reversal and a deviation above 1e-9 of the segment length are refused with an invalid-argument error.",
           [("c1", "corner positions and quads equal the oracle's exactly for chains along +-x, +-y, +-z, (1,1,0), (1,0,1), (0,1,1), (1,2,2), (2,1,1), (1,2,1), (1,1,2) and a four-point slanted chain with changing radii"),
            ("c2", "vertex, edge and face counts, area and volume equal the closed forms (cylinder-like box 16 for L = 4, r = 1; frustum 28 for L = 3, r from 1 to 2), and a chain deviating by exactly 1e-9 of a segment length (4e-9 over a segment of 4) is accepted; on chains of unequal segments (lengths 2, 16, 2, 16, 2 and 16, 2, 16, 2, 16), a deviation of exactly 1e-9 of the length of the segment that carries it is accepted for each of the four checked segments, so the bound follows the checked segment and not the first or last one"),
            ("c3", "one point, fewer or more radii than points, radius zero, negative, NaN or infinite, coincident points, a bend, a reversal, a deviation of 1.01e-9 and one of 4e-9 of a segment length, on the unequal chains a deviation of 1.0001e-9 of the carrying segment's own length (for each of the four checked segments) and a NaN point are refused with an invalid-argument error")],
           "%d table cases (%d refusals), expected values from tools/xo/family_harness/gen_modifiers.py (frame by the stated rule; counts, area and volume are closed forms)" % n(cs),
           "the reference modifier's branching skeletons and loose-ends handling, its per-axis radius, smoothing and symmetry options, bent chains (joint frames and mitres), its root marking and its vertex-group and armature creation. The separate checks that refuse a non-finite vertex before the corner work are not told apart by this function's table: its later length and direction tests refuse those inputs as well.",
           TOLP)
    cs = rows_remesh()
    fin(cs, [("a vertex", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0060", "k0060", "FamModifiersRemesh", 17, "RemeshBlocks", cs,
           "Remesh modifier in blocks mode on a closed outward-oriented convex polyhedron, closed-form voxel model (kernel RemeshBlocks): a grid of cubes of side `voxel` aligned to an origin covers the bounding box rounded out to whole cubes; a cube is solid when its centre lies strictly behind every face plane, and the output is the surface of the union of the solid cubes (one outward quad per solid-empty neighbour pair, lattice vertices shared), so that its volume is the solid count times voxel^3 and its area the quad count times voxel^2; a cube of side 2 at voxel 0.5 gives 64 cubes, 96 quads, 98 vertices, 192 edges, area 24, volume 8; a centre exactly on a face plane is not inside; a grid of more than 100000 cubes, a grid with an index beyond 1e9 voxels from the origin on either side (worked out in floating point before any conversion to an integer, so a huge box or a far one is refused and never overflows), a voxel that is not positive and finite, a face of no area, an empty solid and non-finite numbers are refused with an invalid-argument error.",
           [("c1", "vertex, edge, face counts, area and volume of the output equal the oracle's (solid cubes counted from the solid's inequalities) for a cube at voxel 0.5, 1, 0.7 and with shifted origins, a box, two octahedra, a regular tetrahedron and a 1 x 100 x 1000 box of exactly 100000 cubes (counts and area only; the volume of that case is left out because fan-volume rounding exceeds the tolerance); two boxes at grid index exactly +1e9 and -1e9 (counts, area and bounds) are accepted"),
            ("c2", "cell centres lying exactly on faces are not solid (origin shifted so that centres land on the cube's faces), centres 3e-12 behind a face plane are inside and centres 3e-12 in front of one are outside (voxel 1 with the origin shifted by 3e-12), a voxel larger than the solid gives an empty result, a grid of 100001 cubes is refused (also when it comes from a thin box x in [0.7, 100000.2], y and z in [0.2, 0.3] that only the rounding out to whole cubes makes 100001 wide), a flat triangle with no cube on one axis (9e8 x 9e8 cubes on the other two) gives an empty result at once, and so are a one-cube box with its upper index at 1e9+1, one with its lower index at -1e9-1, boxes near +-1e12 voxels, a cube of half-side 3e9 and a voxel of 1e-300"),
            ("c3", "voxel zero, negative, NaN or infinite, a NaN origin coordinate on each axis and an infinite one, an empty solid, a solid without faces, a face of no area and a NaN vertex are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on cube, box, two octahedra, a tetrahedron and large boxes, expected counts from tools/xo/family_harness/gen_modifiers.py (inequalities of each solid, independent of the C++ face-plane test)" % n(cs),
           "the reference modifier's octree-depth, scale, smooth and sharp modes, its voxel-mode hole filling, non-convex and open input, remeshed attribute transfer and its own grid placement. The separate checks that refuse a non-finite vertex before the corner work are not told apart by this function's table: its later length and direction tests refuse those inputs as well.",
           "counts exact; area and volume 1e-12 (a one-cube or one-face error is caught)")
    cs = rows_nedit()
    fin(cs, [("a point", _setter("pts", 0)), ("a current normal", _setter("aux", 0)), ("the target", _setter("prm", 1))])
    rowdef("D8-BLENDER-MODIFIER-0056", "k0056", "FamModifiersNormalEdit", 18, "NormalEdit", cs,
           "Normal Edit modifier, closed-form model (kernel NormalEdit): the normal of each point becomes unit((1 - mix) * current + mix * dir), where dir is the unit direction from the target to the point (radial) or from the point to the target (directional), reversed on request and 0 for a point on the target; when the sum has length 0 the current normal stays; a mix outside [0, 1], a normal count that differs from the point count and non-finite numbers are refused with an invalid-argument error.",
           [("c1", "radial and directional modes, with and without invert, at mix 1, 0.5, 0 and 0.25 and a target not at the origin, equal the closed-form normalised mixes (mix 0 normalises a current normal of length 3; at mix 0.5 and 0.25 a current normal of length 3 or 2 enters the mix as it is, radial and directional, with and without invert)"),
            ("c2", "a point on the target takes direction 0, opposite unit directions at mix 0.5 cancel, and in both cases the current normal stays; a current normal of length 3 cancelled exactly by the direction at mix 0.75 (radial and directional, with and without invert) is returned as it is, not normalised; a sum of length 1e-12 or 1e-30 (or about 2.5e-13 from a mix) is not zero and is normalised to unit length; an empty list gives an empty list"),
            ("c3", "mix 1.1, -0.1 and NaN, one normal short or too many, a NaN target, a NaN point and an infinite current normal are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on five points and five current normals, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's target object offset and object-space handling, its vertex-group and mix-mode options (multiply, add, subtract), custom split normals storage and auto-smooth interplay",
           TOLP)
    cs = rows_wnormals()
    fin(cs, [("a vertex", _setter("pts", 0))])
    rowdef("D8-BLENDER-MODIFIER-0081", "k0081", "FamModifiersWeightedNormals", 19, "WeightedNormals", cs,
           "Weighted Normal modifier, closed-form model (kernel WeightedNormals): the normal at a vertex is the normalised sum, over the faces that use it, of weight * unit face normal, the weight being the face area, the face's corner angle at the vertex or their product (a face of zero area adds nothing, a vertex of no face or of cancelling faces gets the zero vector); the angle weightings refuse a face with two coincident corner positions; a face with fewer than 3 corners, a repeated or out-of-range corner and a non-finite vertex are refused with an invalid-argument error.",
           [("c1", "a cube gives (+-1,+-1,+-1)/sqrt3 for all three weightings, and a 3 x 2 x 1 box gives (2,3,6)/7 at the corner (+,+,+) by area, (1,1,1)/sqrt3 by angle and the area result by area times angle (all right angles), a tetrahedron, a quad with two triangles (areas 5, 1.5, 3 around vertex 0) and a pentagonal prism give the oracle's values for each weighting"),
            ("c2", "a collinear triangle adds nothing, a vertex of no face gets the zero vector, opposite-wound faces cancel, area weighting accepts a face with coincident corner positions, a zero-area face with coincident corners is skipped, and a face with a straight corner or a spike corner weights those corners by angle pi and 0"),
            ("c3", "angle and area-times-angle weightings refuse a face with two coincident corner positions, and a face of two corners, a repeated corner, an out-of-range corner and a NaN vertex are refused with an invalid-argument error")],
           "%d table cases (%d refusals) on a cube, a box, two tetrahedra, a mixed fan, a prism and degenerate faces, expected values from tools/xo/family_harness/gen_modifiers.py" % n(cs),
           "the reference modifier's weight (strength) parameter, its threshold and keep-sharp options, its face-influence and vertex-group scoping and the interplay with custom split normals",
           TOLP)

# ---------------------------------------------------------------- C++ emission
def f17(x):
    if isinstance(x, float):
        if math.isnan(x):
            return "std::numeric_limits<double>::quiet_NaN()"
        if math.isinf(x):
            return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
        r = repr(x)
        if "." not in r and "e" not in r and "n" not in r:
            r += ".0"
        return r
    return str(x)

def pts_lit(ps):
    return "{" + ", ".join("{%s, %s, %s}" % (f17(float(p[0])), f17(float(p[1])), f17(float(p[2]))) for p in ps) + "}"

def faces_lit(fs):
    return "{" + ", ".join("{" + ", ".join(str(i) for i in f) + "}" for f in fs) + "}"

def nums_lit(v):
    return "{" + ", ".join(f17(float(x)) for x in v) + "}"

def bones_lit(bs):
    return "{" + ", ".join("{" + ", ".join(f17(float(x)) for x in b) + "}" for b in bs) + "}"

def bw_lit(bw):
    return "{" + ", ".join("{" + ", ".join("{%d, %s}" % (b, f17(float(w))) for b, w in x) + "}" for x in bw) + "}"

def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'

def render_case(c):
    expp = pts_lit(c["exp_pts"]) if c["exp_pts"] is not None else "{}"
    expf = faces_lit(c["exp_faces"]) if c["exp_faces"] is not None else "{}"
    expw = nums_lit(c["exp_w"]) if c["exp_w"] is not None else "{}"
    num = nums_lit(c["num"]) if c["num"] is not None else "{0, 0, 0, 0, 0}"
    chk = (1 if c["exp_pts"] is not None else 0) | (2 if c["exp_faces"] is not None else 0) | (4 if c["exp_w"] is not None else 0)
    return "  {%s, %s, %s, %s, %s, %s, %s, %s, %s, %d, %s, %d, %d, %s, %s, %s, %s}" % (
        cstr(c["label"]), pts_lit(c["pts"]), faces_lit(c["faces"]), nums_lit(c["prm"]), pts_lit(c["aux"]), nums_lit(c["w1"]), nums_lit(c["w2"]),
        bones_lit(c["bones"]), bw_lit(c["bw"]), c["throws"], f17(c["tol"]), chk, c["mask"], num, expp, expf, expw)

def render_data():
    out = ["// GENERATED by tools/xo/family_harness/gen_modifiers.py - do not edit; regenerate with the script.",
           "// Tables of the modifiers family: inputs and expected values (Python oracle) for each Register row, one vector of cases per row.",
           "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_modifiers_types.h"', "", "namespace fam_modifiers {", ""]
    for r in ROWS:
        out.append("// %s: %s" % (r["id"], r["name"]))
        out.append("inline const std::vector<Case> %s = {" % r["ident"])
        out.append(",\n".join(render_case(c) for c in r["cases"]))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_modifiers")
    return "\n".join(out) + "\n"

def render_tests():
    out = ["// GENERATED by tools/xo/family_harness/gen_modifiers.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_modifiers_data.h through fam_modifiers_support.h.",
           '#include "data/fam_modifiers_data.h"', '#include "fam_modifiers_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        has_pts = any(c["exp_pts"] is not None for c in r["cases"])
        has_w = any(c["exp_w"] is not None for c in r["cases"])
        has_struct = any(c["exp_faces"] is not None or c["mask"] for c in r["cases"])
        assert has_pts or has_w or has_struct
        cl = [c[0] for c in r["clauses"]]
        mid = cl[1:-1]
        out.append("D8_EXTRA_TEST(%s) {" % r["test"])
        out.append("  const std::vector<fam_modifiers::Case>& cases = fam_modifiers::%s;" % r["ident"])
        calls = []
        if has_pts:
            calls.append("fam_modifiers::CheckPoints")
        if has_w:
            calls.append("fam_modifiers::CheckWeights")
        if has_struct:
            calls.append("fam_modifiers::CheckStructure")
        # c1 goes above the first check; middle clauses above the structure check when there is one (and a points check came first), else above the first check
        for k, call in enumerate(calls):
            tags = []
            if k == 0:
                tags.append(cl[0])
            if (call.endswith("CheckStructure") and k > 0) or (k == 0 and not (has_struct and len(calls) > 1)):
                tags += mid
            for tg in tags:
                out.append("  // clause: %s %s" % (r["id"], tg))
            out.append("  %s(\"%s\", %d, cases);" % (call, r["id"], r["op"]))
        out.append("  // clause: %s %s" % (r["id"], cl[-1]))
        out.append("  fam_modifiers::CheckRefusals(\"%s\", %d, cases);" % (r["id"], r["op"]))
        out.append("}")
        out.append("")
    return "\n".join(out) + "\n"

def row_json(r):
    return {"id": r["id"], "op": r["name"], "test": "extra::" + r["test"], "statement": r["statement"], "corpus": r["corpus"], "rest": r["rest"],
            "tolerance": {"class": "ABS", "threshold": r["tol"]}, "clauses": [{"id": a, "text": b} for a, b in r["clauses"]],
            "split_id": "D8-BLENDER-SPLITB-%d" % (4201 + [x["id"] for x in ROWS].index(r["id"])),
            "notes": "P2 modifiers 2026-12-24: table-driven family test (tests/extra/fam_modifiers_tests.cpp, data from tools/xo/family_harness/gen_modifiers.py) of the kernel function %s (new code in src/modifiers_sq29.cpp); statement narrowed to the closed-form model the table pins; the reference modifier's own definition and the part not pinned live in %s; the functions take their input by const reference, so that the input is unchanged is an API guarantee that this test does not check; comparison with Blender's own output data is not claimed." % (
                r["name"], "D8-BLENDER-SPLITB-%d" % (4201 + [x["id"] for x in ROWS].index(r["id"])))}

def sanity():
    P, F = cube(1.0)
    nP, nF = subdiv_once(P, F, True)
    assert len(nP) == 26 and len(nF) == 24 and abs(nP[0][0] + 5.0 / 9.0) < 1e-15 and abs(nP[0][1] + 5.0 / 9.0) < 1e-15
    m = measure(nP, nF)
    assert m[:3] == [26, 48, 24]
    for sm in (True, False):
        V, E, Fn = 8, 12, 6
        pp, ff = P, F
        for lev in range(1, 4):
            pp, ff = subdiv_once(pp, ff, sm)
            V, E, Fn = V + E + Fn, 2 * E + 4 * Fn, 4 * Fn
            assert measure(pp, ff)[:3] == [V, E, Fn] and V - E + Fn == 2
    fp, ff = subdiv_once(P, F, False)
    assert abs(measure(fp, ff)[3] - 24.0) < 1e-12 and abs(measure(fp, ff)[4] - 8.0) < 1e-12
    sp, sf = o_skin([(0.0, 0.0, 0.0), (3.0, 0.0, 0.0)], [1.0, 2.0])
    assert abs(measure(sp, sf)[4] - 28.0) < 1e-12
    sp, sf = o_skin([(0.0, 0.0, 0.0), (4.0, 0.0, 0.0)], [1.0, 1.0])
    assert abs(measure(sp, sf)[4] - 16.0) < 1e-12 and measure(sp, sf)[:3] == [8, 12, 6]
    wp, wf = o_wire(*grid(1, 1, 2.0), 0.25)
    assert abs(measure(wp, wf)[3] - (4 - (2 - 0.5) ** 2)) < 1e-12
    q = o_cast([(3.0, 4.0, 7.0)], 1, 1.0, 10.0, (0.0, 0.0, 0.0))[0]
    assert abs(q[0] - 6.0) < 1e-12 and abs(q[1] - 8.0) < 1e-12 and q[2] == 7.0
    r = o_arm([(1.0, 0.0, 0.0)], [[0, 0, 0, 0, 0, 1, 0, 0, 0, PI / 2]], [[(0, 1.0)]])[0]
    assert abs(r[0]) < 1e-12 and abs(r[1] - 1.0) < 1e-12
    c = o_curve([(2 * PI, 0.0, 0.0)], 2.0)[0]
    assert abs(c[0]) < 1e-12 and abs(c[1] - 4.0) < 1e-12
    lap = o_lap(P, F, 0.5, 2, [])
    assert all(abs(lap[i][k] - P[i][k] * (1 - 2 * 0.5 / 3) ** 2) < 1e-12 for i in range(8) for k in range(3))
    bp, bf = box(1.5, 1.0, 0.5)
    wn = o_wnormals(bp, bf, 0)
    assert all(abs(a - b) < 1e-12 for a, b in zip(wn[7], (2 / 7.0, 3 / 7.0, 6 / 7.0))), wn[7]
    wa = o_wnormals(bp, bf, 1)
    assert all(abs(a - 1 / math.sqrt(3.0)) < 1e-12 for a in wa[7])

def build_outputs():
    build_rows()
    sanity()
    return {OUT_DATA: render_data(), OUT_TESTS: render_tests(), OUT_ROWS: json.dumps([row_json(r) for r in ROWS], indent=1, ensure_ascii=False) + "\n"}

def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("ok: outputs identical")
        return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
    print("rows %d, cases %d" % (len(ROWS), sum(len(r["cases"]) for r in ROWS)))

if __name__ == "__main__":
    main()
