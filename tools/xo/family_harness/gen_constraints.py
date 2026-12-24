#!/usr/bin/env python3
"""Oracle generator of the constraints family (closed-form object constraints in the kernel's world-pose model).

Every expected value is computed here, in pure Python (no numpy, no call into the repository), from the textbook maths of
each constraint: Euler matrices as products of axis rotations, the blend of two rotations as an axis-angle step of
Ra^T Rb, tracking frames by the right-hand rule fixed with a determinant test, minimal-turn rotations with the
Rodrigues form I + K + K^2/(1+c), 4 x 4 Gauss-Jordan inverses.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_constraints_data.h   tables
  dino8-kernel/tests/extra/fam_constraints_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/constraints_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import json, math, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_constraints_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_constraints_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/constraints_rows.json")
NAN = float("nan")
INF = float("inf")
TOL = 1e-12
TIGHT = 1e-14

# ---------------------------------------------------------------- vectors and 3x3 matrices
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a): return mul(a, 1.0 / norm(a))

def mm(a, b): return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def tr(a): return [[a[j][i] for j in range(3)] for i in range(3)]
def mv(a, v): return tuple(sum(a[i][k] * v[k] for k in range(3)) for i in range(3))
def col(a, j): return (a[0][j], a[1][j], a[2][j])
def from_cols(c0, c1, c2): return [[c0[i], c1[i], c2[i]] for i in range(3)]
def det3(a): return dot(col(a, 0), cross(col(a, 1), col(a, 2)))
def rx(t): c, s = math.cos(t), math.sin(t); return [[1, 0, 0], [0, c, -s], [0, s, c]]
def ry(t): c, s = math.cos(t), math.sin(t); return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
def rz(t): c, s = math.cos(t), math.sin(t); return [[c, -s, 0], [s, c, 0], [0, 0, 1]]
def euler_mat(e): return mm(rz(e[2]), mm(ry(e[1]), rx(e[0])))
def rodrigues(k, ang):
    c, s = math.cos(ang), math.sin(ang)
    return [[c * (1 if i == j else 0) + s * [[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]][i][j] + (1 - c) * k[i] * k[j] for j in range(3)] for i in range(3)]
def flat(a): return [a[i][j] for i in range(3) for j in range(3)]

def quat_of(r):  # unit quaternion (w, x, y, z) of a rotation matrix, branch on the largest of trace and diagonal
    t = r[0][0] + r[1][1] + r[2][2]
    if t > 0:
        s = math.sqrt(t + 1.0) * 2
        return (0.25 * s, (r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s)
    i = max(range(3), key=lambda k: r[k][k])
    j, k = (i + 1) % 3, (i + 2) % 3
    s = math.sqrt(1.0 + r[i][i] - r[j][j] - r[k][k]) * 2
    q = [0.0] * 4
    q[1 + i] = 0.25 * s
    q[1 + j] = (r[j][i] + r[i][j]) / s
    q[1 + k] = (r[k][i] + r[i][k]) / s
    q[0] = (r[k][j] - r[j][k]) / s
    return tuple(q)

def mat_of_quat(q):
    w, x, y, z = q
    n = math.sqrt(w * w + x * x + y * y + z * z)
    w, x, y, z = w / n, x / n, y / n, z / n
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]

def rel_angle(ra, rb):
    rr = mm(tr(ra), rb)
    c = (rr[0][0] + rr[1][1] + rr[2][2] - 1.0) / 2.0
    v = ((rr[2][1] - rr[1][2]) / 2.0, (rr[0][2] - rr[2][0]) / 2.0, (rr[1][0] - rr[0][1]) / 2.0)
    return math.atan2(norm(v), c)

def rot_blend(ra, rb, t):
    """shortest-arc spherical interpolation of two orientations (quaternion slerp); the model refuses 0 < t < 1 beyond 3.0 rad"""
    if t == 1.0: return rb  # the fully constrained rotation itself
    if t == 0.0: return ra
    assert rel_angle(ra, rb) <= 3.0 + 1e-9, "blend beyond the model's limit: write it as a refusal case"
    qa, qb = quat_of(ra), quat_of(rb)
    d = sum(x * y for x, y in zip(qa, qb))
    if d < 0:
        qb = tuple(-x for x in qb)
        d = -d
    d = min(d, 1.0)
    om = math.acos(d)
    if math.sin(om) < 1e-15: return ra
    k1, k2 = math.sin((1 - t) * om) / math.sin(om), math.sin(t * om) / math.sin(om)
    return mat_of_quat(tuple(k1 * x + k2 * y for x, y in zip(qa, qb)))

# a pose is (loc, euler, scale); a solved pose is (loc, R (3x3), scale)
def solved(p): return (p[0], euler_mat(p[1]), p[2])
def blend(own, full, w):
    return (add(own[0], mul(sub(full[0], own[0]), w)), rot_blend(own[1], full[1], w), add(own[2], mul(sub(full[2], own[2]), w)))
def P(loc=(0, 0, 0), euler=(0, 0, 0), scale=(1, 1, 1)): return (tuple(float(x) for x in loc), tuple(float(x) for x in euler), tuple(float(x) for x in scale))
def axdir(owner, sa):  # world direction of a signed local axis of the owner
    k, sg = axis_of(sa)
    return mul(col(euler_mat(owner[1]), k), sg)
def perp_of(v):  # a unit vector perpendicular to v
    w = cross(v, (0.0, 0.0, 1.0))
    if norm(w) < 0.5: w = cross(v, (0.0, 1.0, 0.0))
    return unit(w)
assert math.sqrt(1e-12 * 1e-12 + 0.0 + 0.0) == 1e-12, "the 1e-12 boundary cases need an exactly representable length" 

# ---------------------------------------------------------------- oracles of the constraints (fully constrained result, influence 1)
def axis_of(sa): return sa % 3, (1.0 if sa < 3 else -1.0)

def track_frame(a, track, up):
    kt, st = axis_of(track)
    b = cross(cross(a, (0.0, 0.0, 1.0)), a)  # the part of +Z perpendicular to a, without cancellation
    if norm(b) < 1e-12: b = cross(cross(a, (0.0, 1.0, 0.0)), a)
    b = unit(b)
    cols = [None, None, None]
    cols[kt] = mul(a, st)
    cols[up] = b
    kc = 3 - kt - up
    third = cross(cols[kt], cols[up])
    cols[kc] = third
    if det3(from_cols(*cols)) < 0:
        cols[kc] = mul(third, -1.0)
    return from_cols(*cols)

def o_copy_location(own, tgt, prm):
    use, inv, off = prm[0:3], prm[3:6], prm[6]
    loc = list(own[0])
    for i in range(3):
        if use[i]:
            v = tgt[0][i] * (-1.0 if inv[i] else 1.0)
            loc[i] = v + (own[0][i] if off else 0.0)
    return (tuple(loc), euler_mat(own[1]), own[2])

def o_copy_rotation(own, tgt, prm):
    use, inv, mode = prm[0:3], prm[3:6], prm[6]
    e = list(own[1])
    for i in range(3):
        if use[i]:
            v = tgt[1][i] * (-1.0 if inv[i] else 1.0)
            e[i] = v + (own[1][i] if mode == 1 else 0.0)
    return (own[0], euler_mat(tuple(e)), own[2])

def o_copy_scale(own, tgt, prm):
    use, power, multiply = prm[0:3], prm[3], prm[4]
    s = list(own[2])
    for i in range(3):
        if use[i]:
            v = tgt[2][i] ** power
            s[i] = v * (own[2][i] if multiply else 1.0)
    return (own[0], euler_mat(own[1]), tuple(s))

def o_copy_transforms(own, tgt, prm): return solved(tgt)

def o_limit(channel):
    def f(own, tgt, prm):
        umin, umax, lo, hi = prm[0:3], prm[3:6], prm[6:9], prm[9:12]
        p = [list(own[0]), list(own[1]), list(own[2])]
        for i in range(3):
            x = p[channel][i]
            if umax[i] and x > hi[i]: x = hi[i]
            if umin[i] and x < lo[i]: x = lo[i]
            p[channel][i] = x
        return solved((tuple(p[0]), tuple(p[1]), tuple(p[2])))
    return f

def o_limit_distance(own, tgt, prm):
    D, mode = prm[0], prm[1]
    d = sub(own[0], tgt[0])
    dist = norm(d)
    loc = own[0]
    if dist >= 1e-12:
        if (mode == 0 and dist > D) or (mode == 1 and dist < D) or (mode == 2 and dist != D):
            loc = add(tgt[0], mul(unit(d), D))
    return (loc, euler_mat(own[1]), own[2])

def o_track_to(own, tgt, prm):
    d = sub(tgt[0], own[0])
    if norm(d) < 1e-12: return solved(own)
    return (own[0], track_frame(unit(d), int(prm[0]), int(prm[1])), own[2])

def o_damped(own, tgt, prm):
    d = sub(tgt[0], own[0])
    ro = euler_mat(own[1])
    if norm(d) < 1e-12: return solved(own)
    a = unit(d)
    kt, st = axis_of(int(prm[0]))
    a0 = mul(col(ro, kt), st)
    c = dot(a0, a)
    v = cross(a0, a)
    s = norm(v)
    if s < 1e-12: return solved(own)
    K = [[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]
    K2 = mm(K, K)
    R = [[(1 if i == j else 0) + K[i][j] + K2[i][j] * (1 - c) / (s * s) for j in range(3)] for i in range(3)]
    return (own[0], mm(R, ro), own[2])

def o_locked(own, tgt, prm):
    d = sub(tgt[0], own[0])
    ro = euler_mat(own[1])
    if norm(d) < 1e-12: return solved(own)
    track, lock = int(prm[0]), int(prm[1])
    kt, st = axis_of(track)
    l = col(ro, lock)
    a = unit(d)
    p = cross(cross(l, a), l)
    if norm(p) < 1e-12: return solved(own)
    ph = unit(p)
    a0 = mul(col(ro, kt), st)
    phi = math.atan2(dot(l, cross(a0, ph)), dot(a0, ph))
    return (own[0], mm(rodrigues(l, phi), ro), own[2])

def o_floor(own, tgt, prm):
    axis, offset = int(prm[0]), prm[1]
    k, s = axis_of(axis)
    n = mul(col(euler_mat(tgt[1]), k), s)
    h = dot(sub(own[0], tgt[0]), n)
    loc = own[0]
    if h < offset: loc = add(own[0], mul(n, offset - h))
    return (loc, euler_mat(own[1]), own[2])

def o_stretch(own, tgt, prm):
    rest, vol = prm[0], int(prm[1])
    d = sub(tgt[0], own[0])
    dist = norm(d)
    if dist < 1e-12: return solved(own)
    f = dist / rest
    sc = list(own[2])
    sc[1] = own[2][1] * f
    if vol == 1:
        sc[0] = own[2][0] * f ** -0.5
        sc[2] = own[2][2] * f ** -0.5
    elif vol == 2:
        sc[0] = own[2][0] / f
    elif vol == 3:
        sc[2] = own[2][2] / f
    return (own[0], track_frame(unit(d), 1, 2), tuple(sc))

def o_volume(own, tgt, prm):
    free, V = int(prm[0]), prm[1]
    prod = own[2][0] * own[2][1] * own[2][2]
    sc = list(own[2])
    if prod > 0:
        k = math.sqrt(V / prod)
        for i in range(3):
            if i != free: sc[i] = own[2][i] * k
    return (own[0], euler_mat(own[1]), tuple(sc))

def mat4_of(p):  # T R S
    loc, e, s = p
    R = euler_mat(e)
    return [[R[i][0] * s[0], R[i][1] * s[1], R[i][2] * s[2], loc[i]] for i in range(3)] + [[0, 0, 0, 1]]
def mat4_mul(a, b): return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]
def mat4_inv(a):  # Gauss-Jordan with partial pivoting
    n = 4
    m = [list(map(float, a[i])) + [1.0 if i == j else 0.0 for j in range(n)] for i in range(n)]
    for c in range(n):
        piv = max(range(c, n), key=lambda r: abs(m[r][c]))
        assert abs(m[piv][c]) > 1e-9
        m[c], m[piv] = m[piv], m[c]
        pv = m[c][c]
        m[c] = [x / pv for x in m[c]]
        for r in range(n):
            if r != c:
                f = m[r][c]
                m[r] = [x - f * y for x, y in zip(m[r], m[c])]
    return [row[n:] for row in m]
def mat4_flat(a): return [a[i][j] for i in range(4) for j in range(4)]
def mat4_unflat(v): return [list(v[4 * i:4 * i + 4]) for i in range(4)]

def childof_split(w):
    c = [(w[0][j], w[1][j], w[2][j]) for j in range(3)]
    ln = [norm(x) for x in c]
    if min(ln) <= 1e-12: return None
    u = [mul(c[j], 1.0 / ln[j]) for j in range(3)]
    if abs(dot(u[0], u[1])) > 1e-12 or abs(dot(u[0], u[2])) > 1e-12 or abs(dot(u[1], u[2])) > 1e-12: return None
    if not dot(cross(u[0], u[1]), u[2]) > 0: return None
    return ((w[0][3], w[1][3], w[2][3]), from_cols(*u), tuple(ln))

def o_childof(own, tgt, prm, tmat, inv):
    w = mat4_mul(mat4_mul(mat4_unflat(tmat), mat4_unflat(inv)), mat4_of(own))
    r = childof_split(w)
    assert r is not None
    return r

def o_transformation(own, tgt, prm):
    source, dest, mode = int(prm[0]), int(prm[1]), int(prm[2])
    mp, fa, flo, fhi, tlo, thi = prm[3:6], prm[6:9], prm[9:12], prm[12:15], prm[15:18], prm[18:21]
    src = tgt[source]
    p = [list(own[0]), list(own[1]), list(own[2])]
    for i in range(3):
        if not mp[i]: continue
        v = min(max(src[int(fa[i])], flo[i]), fhi[i])
        out = tlo[i]
        if fhi[i] > flo[i]: out += (v - flo[i]) / (fhi[i] - flo[i]) * (thi[i] - tlo[i])
        if mode == 1: out += p[dest][i]
        p[dest][i] = out
    return solved((tuple(p[0]), tuple(p[1]), tuple(p[2])))

def o_clamp(own, poly, prm):
    axis, cyc = int(prm[0]), prm[1]
    cs = [q[axis] for q in poly]
    lo, hi = min(cs), max(cs)
    segs = [norm(sub(poly[i + 1], poly[i])) for i in range(len(poly) - 1)]
    total = sum(segs)
    t = 0.0
    if hi > lo:
        t = (own[0][axis] - lo) / (hi - lo)
        t = t - math.floor(t) if cyc else min(max(t, 0.0), 1.0)
    want = t * total
    pos = poly[0]
    acc = 0.0
    for i, sg in enumerate(segs):
        if want <= acc + sg or i == len(segs) - 1:
            f = 0.0 if sg == 0 else min((want - acc) / sg, 1.0)
            pos = add(poly[i], mul(sub(poly[i + 1], poly[i]), f))
            break
        acc += sg
    return (pos, euler_mat(own[1]), own[2])

# ---------------------------------------------------------------- case plumbing
KIND = {"copy_location": 0, "copy_rotation": 1, "copy_scale": 2, "copy_transforms": 3, "limit_location": 4, "limit_rotation": 5, "limit_scale": 6,
        "limit_distance": 7, "track_to": 8, "damped_track": 9, "locked_track": 10, "floor": 11, "stretch_to": 12, "maintain_volume": 13,
        "child_of": 14, "transformation": 15, "clamp_to": 16, "set_inverse": 100}
ORACLE = {"copy_location": o_copy_location, "copy_rotation": o_copy_rotation, "copy_scale": o_copy_scale, "copy_transforms": o_copy_transforms,
          "limit_location": o_limit(0), "limit_rotation": o_limit(1), "limit_scale": o_limit(2), "limit_distance": o_limit_distance,
          "track_to": o_track_to, "damped_track": o_damped, "locked_track": o_locked, "floor": o_floor, "stretch_to": o_stretch,
          "maintain_volume": o_volume, "transformation": o_transformation}
HAS_TARGET = {"copy_location", "copy_rotation", "copy_scale", "copy_transforms", "limit_distance", "track_to", "damped_track", "locked_track", "floor",
              "stretch_to", "transformation"}

class Case:
    def __init__(self, label, group, kind, owner, target, w, enabled, prm, poly, tmat, inv, throws, tol, exp):
        self.__dict__.update(locals())

def pose9(p): return [x for part in p for x in part]

def make(kind, label, owner, target=None, prm=(), poly=(), tmat=None, inv=None, tol=TOL):
    return dict(kind=kind, label=label, owner=owner, target=target if target is not None else P(), prm=list(prm), poly=list(poly), tmat=tmat, inv=inv, tol=tol)

def full_result(c):
    k = c["kind"]
    if k == "clamp_to": return o_clamp(c["owner"], c["poly"], c["prm"])
    if k == "child_of": return o_childof(c["owner"], c["target"], c["prm"], c["tmat"], c["inv"])
    return ORACLE[k](c["owner"], c["target"], c["prm"])

def case_of(c, group, w, enabled, label=None, throws=False):
    if throws:
        exp = [0.0] * 15
    else:
        own = solved(c["owner"])
        full = full_result(c)
        res = blend(own, full, w) if enabled else own
        exp = list(res[0]) + flat(res[1]) + list(res[2])
    return Case(label or c["label"], group, KIND[c["kind"]], pose9(c["owner"]), pose9(c["target"]), w, 1 if enabled else 0, c["prm"],
                [x for q in c["poly"] for x in q], c["tmat"] or [], c["inv"] or [], 1 if throws else 0, c["tol"], exp)

def row_cases(fulls, partial_extra=(), partial_idx=(0, -1), throw_extra=(), off_idx=(0, -1), full_extra=(), off_extra=()):
    """fulls: list of make() dicts.  Groups: 1 influence 1; 2 partial influence; 3 disabled / influence 0; 4 refusals."""
    out = [case_of(c, 1, 1.0, True) for c in list(fulls) + list(full_extra)]
    ws = [0.3, 0.8]
    for n, i in enumerate(partial_idx):
        out.append(case_of(fulls[i], 2, ws[n % 2], True, "%s, influence %g" % (fulls[i]["label"], ws[n % 2])))
    for c, w in partial_extra:
        out.append(case_of(c, 2, w, True, "%s, influence %g" % (c["label"], w)))
    out.append(case_of(fulls[off_idx[0]], 3, 1.0, False, fulls[off_idx[0]]["label"] + ", disabled"))
    out.append(case_of(fulls[off_idx[1]], 3, 0.0, True, fulls[off_idx[1]]["label"] + ", influence 0"))
    for c in off_extra:
        out.append(case_of(c, 3, 0.0, True, c["label"] + ", influence 0"))
    base = fulls[0]
    out.append(case_of(base, 4, -1e-9, True, "influence just below 0", True))
    out.append(case_of(base, 4, 1.0 + 1e-9, True, "influence just above 1", True))
    out.append(case_of(base, 4, NAN, True, "influence not a number", True))
    out.append(case_of(base, 4, 2.0, False, "influence 2 while disabled", True))
    o = dict(base)
    o["owner"] = (( NAN, 0.0, 0.0), base["owner"][1], base["owner"][2])
    out.append(case_of(o, 4, 1.0, True, "owner location not a number", True))
    o = dict(base)
    o["owner"] = (base["owner"][0], (0.0, INF, 0.0), base["owner"][2])
    out.append(case_of(o, 4, 1.0, True, "owner angle infinite", True))
    o = dict(base)
    o["owner"] = (base["owner"][0], base["owner"][1], (1.0, 1.0, NAN))
    out.append(case_of(o, 4, 1.0, True, "owner scale not a number", True))
    if base["kind"] in HAS_TARGET:
        o = dict(base)
        o["target"] = ((0.0, NAN, 0.0), base["target"][1], base["target"][2])
        out.append(case_of(o, 4, 1.0, True, "target location not a number", True))
        o = dict(base)
        o["target"] = (base["target"][0], (NAN, 0.0, 0.0), base["target"][2])
        out.append(case_of(o, 4, 1.0, True, "target angle not a number", True))
        o = dict(base)
        o["target"] = (base["target"][0], base["target"][1], (1.0, NAN, 1.0))
        out.append(case_of(o, 4, 1.0, True, "target scale not a number", True))
    for item in throw_extra:
        c, label = item[0], item[1]
        out.append(case_of(c, 4, item[2] if len(item) > 2 else 1.0, True, label, True))
    return out

# ---------------------------------------------------------------- the rows
O1 = P((1.5, -2.0, 0.75), (0.3, -0.4, 0.9), (1.2, 0.8, 1.5))
T1 = P((4.0, 3.0, -1.0), (-0.5, 0.7, 0.2), (2.0, 0.5, 1.25))
O2 = P((-3.0, 1.0, 2.0), (1.1, 0.25, -0.6), (0.9, 1.3, 0.7))
T2 = P((0.5, -6.0, 2.5), (0.4, -0.9, 1.3), (0.6, 3.0, 1.75))
T3 = P((-2.25, 2.5, 4.0), (-1.0, 0.35, -0.45), (1.5, 2.5, 0.4))
B3 = (True, True, True)
N3 = (False, False, False)

def tf(flags): return [1.0 if f else 0.0 for f in flags]

def rows():
    R = []
    # ---- Copy Location
    def cl(label, use, inv, off, owner=O1, target=T1): return make("copy_location", label, owner, target, tf(use) + tf(inv) + [1.0 if off else 0.0])
    R.append(dict(id="D8-BLENDER-CONSTRNT-0006", name="CopyLocation", op="CopyLocation", const="Copy Location", cases=row_cases([
        cl("all axes copied", B3, N3, False), cl("x only", (True, False, False), N3, False),
        cl("y and z copied, y inverted", (False, True, True), (False, True, False), False),
        cl("all inverted with the owner's location added", B3, B3, True, O2, T2),
        cl("x and z copied with the owner's location added", (True, False, True), N3, True, O2, T3),
        cl("no axis used", N3, B3, True, O2, T2)], partial_idx=(0, 3), off_idx=(0, 3), partial_extra=[(cl("x and z copied with the owner's location added", (True, False, True), N3, True, O2, T3), 0.5)]),
        what="takes the target's world location for the axes switched on (each negated when its invert flag is set) and leaves the other axes, the rotation and the scale of the owner alone; with the offset flag the owner's own location along each copied axis is added to the copied value",
        rest="the target spaces and owner spaces (local, parent, custom), bones as owner or target, the head/tail and bbone options of a bone target, and the evaluation order among several constraints"))
    # ---- Copy Rotation
    def cr(label, use, inv, mode, owner=O1, target=T1): return make("copy_rotation", label, owner, target, tf(use) + tf(inv) + [float(mode)])
    R.append(dict(id="D8-BLENDER-CONSTRNT-0007", name="CopyRotation", op="CopyRotation", const="Copy Rotation", cases=row_cases([
        cr("all angles replaced", B3, N3, 0), cr("x only", (True, False, False), N3, 0), cr("y and z copied, z negated", (False, True, True), (False, False, True), 0),
        cr("all angles added", B3, N3, 1, O2, T2), cr("y added, x negated", (True, True, False), (True, False, False), 1, O2, T3),
        cr("all negated and replaced", B3, B3, 0, O2, T2)], partial_idx=(0, 3), off_idx=(0, 3),
        partial_extra=[(cr("big turn", B3, N3, 0, P((0, 0, 0), (2.4, 0.3, 0.1)), P((1, 1, 1), (0.1, 0.4, -1.9))), 0.6)],
        throw_extra=[(cr("mode 2", B3, N3, 2), "mode 2 refused"), (cr("mode -1", B3, N3, -1), "mode -1 refused")]),
        what="sets the owner's X, Y and Z rotation angles (the XYZ Euler convention of the model) to the target's for the axes switched on, each negated when its invert flag is set, or in add mode adds them to the owner's own angles; location and scale of the owner are untouched",
        rest="other Euler orders, quaternion and axis-angle rotation modes, the mix modes of the reference operator, target and owner spaces, bones, and the evaluation order among several constraints"))
    # ---- Copy Scale
    def cs(label, use, power, mult, owner=O1, target=T1): return make("copy_scale", label, owner, target, tf(use) + [power, 1.0 if mult else 0.0])
    TNEG = P((0, 0, 0), (0, 0, 0), (2.0, -1.0, 3.0))
    R.append(dict(id="D8-BLENDER-CONSTRNT-0008", name="CopyScale", op="CopyScale", const="Copy Scale", cases=row_cases([
        cs("all axes copied", B3, 1.0, False), cs("power 2", B3, 2.0, False, O2, T2), cs("x and z with power 0.5", (True, False, True), 0.5, False, O2, T3),
        cs("multiplied with the owner's scale", B3, 1.0, True), cs("y with power -1 and multiplied", (False, True, False), -1.0, True, O2, T2),
        cs("power 1.5 and multiplied", B3, 1.5, True, O2, T3),
        cs("a negative target scale on an axis not copied", (True, False, True), 1.0, False, O1, TNEG)], partial_idx=(0, 5), off_idx=(0, 5),
        throw_extra=[(cs("zero target scale on a used axis", B3, 1.0, False, O1, P((0, 0, 0), (0, 0, 0), (1.0, 0.0, 1.0))), "zero target scale on a used axis refused"),
                     (cs("negative target scale on a used axis", B3, 1.0, False, O1, TNEG), "negative target scale on a used axis refused"),
                     (cs("power not finite", B3, INF, False), "infinite power refused")]),
        what="sets the owner's scale on the axes switched on to the target's scale raised to the power (the used target scales must be positive, otherwise the call is refused), multiplied by the owner's own scale when the multiply flag is set; other axes, location and rotation are untouched",
        rest="the uniform-scale option, the additive mode, the offset mode of the reference operator, target and owner spaces, bones, and the evaluation order among several constraints"))
    # ---- Copy Transforms (rotation blend pairs)
    def ct(label, owner, target): return make("copy_transforms", label, owner, target)
    pairs = []
    spins = [("small", (0.1, 0.05, -0.1)), ("x 130 degrees", (2.3, 0.2, 0.1)), ("y 140 degrees", (0.1, 2.45, 0.2)), ("z 126 degrees", (0.2, 0.1, 2.2)), ("mixed", (1.9, -1.2, 2.2))]
    for i, (na, ea) in enumerate(spins):
        nb, eb = spins[(i + 2) % len(spins)]
        pairs.append((ct("owner %s toward target %s" % (na, nb), P((1, 2, 3), ea, (1.1, 0.9, 1.3)), P((-2, 0.5, 4), eb, (0.7, 1.6, 2.2))), 0.35 + 0.1 * i))
    for i, (na, ea) in enumerate(spins):
        nb, eb = spins[(i + 1) % len(spins)]
        pairs.append((ct("owner %s toward target %s (second set)" % (na, nb), P((0, 1, 0), eb, (1, 1, 1)), P((3, 1, -2), ea, (1.4, 1.4, 0.6))), 0.9 - 0.1 * i))
    BO = P((1, 2, 3), (0, 0, 0), (1.1, 0.9, 1.3))
    def far(th): return ct("target orientation %.13g rad from the owner's" % th, BO, P((-2, 0.5, 4), (th, 0, 0), (0.7, 1.6, 2.2)))
    R.append(dict(id="D8-BLENDER-CONSTRNT-0009", name="CopyTransforms", op="CopyTransforms", const="Copy Transforms", cases=row_cases([
        ct("generic poses", O1, T1), ct("second pair of poses", O2, T2), ct("third pair of poses", O2, T3), ct("owner at rest", P(), T1)], partial_idx=(0, 1),
        off_idx=(0, 2), partial_extra=pairs + [(far(2.999), 0.5), (far(3.0), 0.5), (far(2.9), 0.25)], full_extra=[far(3.1)], off_extra=[far(3.1)],
        throw_extra=[(far(3.001), "orientations 3.001 rad apart at influence 0.5 refused", 0.5),
                     (far(3.000001), "orientations 3.000001 rad apart at influence 0.5 refused", 0.5),
                     (far(3.0 + 1e-12), "orientations 3.000000000001 rad apart at influence 0.5 refused", 0.5),
                     (far(3.0 + 1e-9), "orientations 3.000000001 rad apart at influence 0.5 refused", 0.5), (far(3.1), "orientations 3.1 rad apart at influence 0.9 refused", 0.9),
                     (far(3.1), "orientations 3.1 rad apart at influence 0.1 refused", 0.1)]),
        what="gives the owner the target's world location, rotation and scale; the blend by influence moves location and scale linearly and rotation along the shortest arc between the two orientations (checked on ten pairs of orientations up to 2.9 rad apart); a blend with influence strictly between 0 and 1 of orientations more than 3.0 rad apart is refused, while influence 0 and influence 1 are never refused",
        rest="the mix modes (before, after, split), the remove-target-shear option, target and owner spaces, bones, and the evaluation order among several constraints"))
    # ---- Limit Location / Rotation / Scale
    def lim(kind, label, umin, umax, lo, hi, owner): return make(kind, label, owner, None, tf(umin) + tf(umax) + list(lo) + list(hi))
    def limrow(rid, name, kind, const, ow, vals, what, rest, tight_scale=1.0):
        a, b, c = vals
        cases = [lim(kind, "upper limits only on all axes", N3, B3, (0, 0, 0), a, ow), lim(kind, "lower limits only on all axes", B3, N3, b, (0, 0, 0), ow),
                 lim(kind, "x clamped from above, y from below, z inside", B3, B3, (-9, c[0], -9), (c[1], 9, 9), ow),
                 lim(kind, "only the lower x limit switched on", (True, False, False), N3, (c[2], -99, 99), (-99, 99, -99), ow),
                 lim(kind, "equal lower and upper limit on y", (False, True, False), (False, True, False), (0, c[3], 0), (0, c[3], 0), ow),
                 lim(kind, "value exactly on the limit", B3, B3, tuple(x - 0.0 for x in (ow[{"limit_location": 0, "limit_rotation": 1, "limit_scale": 2}[kind]])), tuple(ow[{"limit_location": 0, "limit_rotation": 1, "limit_scale": 2}[kind]]), ow),
                 lim(kind, "reversed limits on an axis with only one limit switched on", (True, False, False), (False, True, False), (-50, 0, 0), (0, 0, 0), ow)]
        thr = [(lim(kind, "lower above upper on a doubly limited axis", B3, B3, (0, 5, 0), (1, 1, 1), ow), "lower limit above upper limit refused"),
               (lim(kind, "lower above upper on the last axis", B3, B3, (0, 0, 2), (1, 1, 1), ow), "lower limit above upper limit on z refused"),
               (lim(kind, "lower above upper on the first axis", B3, B3, (3, 0, 0), (1, 1, 1), ow), "lower limit above upper limit on x refused"),
               (lim(kind, "limit not a number on an unused axis", N3, N3, (NAN, 0, 0), (0, 0, 0), ow), "limit not finite refused, also when unused"),
               (lim(kind, "upper limit infinite on an unused axis", N3, N3, (0, 0, 0), (0, 0, INF), ow), "infinite upper limit refused")]
        R.append(dict(id=rid, name=name, op=name, const=const, cases=row_cases(cases, partial_idx=(0, 2), off_idx=(2, 1), throw_extra=thr), what=what, rest=rest))
    LOC = P((7.0, -4.5, 2.0), (0.3, -0.4, 0.9), (1.2, 0.8, 1.5))
    limrow("D8-BLENDER-CONSTRNT-0017", "LimitLocation", "limit_location", "Limit Location", LOC, ((3.0, -6.0, 1.0), (8.0, -3.0, 2.5), (-1.0, 5.0, 7.5, -5.5)),
           "clamps the owner's world location on each axis between the lower and upper limits that are switched on (a limit that is off has no effect, equal limits pin the axis, a lower limit above an upper limit that are both on is refused) and leaves rotation and scale alone",
           "the owner-space option, the affect-transform option, the per-axis behaviour for parented objects and bones, and the evaluation order among several constraints")
    ROT = P((1, 2, 3), (2.2, -0.7, 1.4), (1.2, 0.8, 1.5))
    limrow("D8-BLENDER-CONSTRNT-0018", "LimitRotation", "limit_rotation", "Limit Rotation", ROT, ((1.0, -1.0, 0.5), (2.6, -0.2, 1.5), (-0.3, 0.4, 2.0, -0.5)),
           "clamps the owner's X, Y and Z rotation angles (the XYZ Euler convention of the model) between the lower and upper limits that are switched on and leaves location and scale alone; a lower limit above an upper limit that are both on is refused",
           "other Euler orders, the per-axis wrap of angles, the owner-space and affect-transform options, bones, and the evaluation order among several constraints")
    SCL = P((1, 2, 3), (0.3, -0.4, 0.9), (2.5, 0.2, 1.7))
    limrow("D8-BLENDER-CONSTRNT-0019", "LimitScale", "limit_scale", "Limit Size", SCL, ((2.0, 0.5, 1.0), (3.0, 0.5, 1.9), (1.0, 0.6, 2.4, 0.35)),
           "clamps the owner's scale on each axis between the lower and upper limits that are switched on and leaves location and rotation alone; a lower limit above an upper limit that are both on is refused",
           "the owner-space and affect-transform options, negative scales, bones, and the evaluation order among several constraints")
    # ---- Limit Distance
    def ld(label, owner, target, D, mode, tol=TOL): return make("limit_distance", label, owner, target, [D, float(mode)], tol=tol)
    OL = P((5.0, -1.0, 3.0), (0.3, -0.4, 0.9), (1.2, 0.8, 1.5))
    TL = P((2.0, 1.0, 1.0), (0.1, 0.2, 0.3), (1, 1, 1))
    R.append(dict(id="D8-BLENDER-CONSTRNT-0016", name="LimitDistance", op="LimitDistance", const="Limit Distance", cases=row_cases([
        ld("inside mode, owner too far", OL, TL, 2.0, 0), ld("inside mode, owner within the distance", OL, TL, 9.0, 0), ld("outside mode, owner too near", OL, TL, 9.0, 1),
        ld("outside mode, owner beyond the distance", OL, TL, 2.0, 1), ld("surface mode, owner inside", OL, TL, 9.0, 2), ld("surface mode, owner outside", OL, TL, 2.0, 2),
        ld("inside mode with distance 0", OL, TL, 0.0, 0), ld("owner exactly on the sphere, inside mode", P((3.0, 4.0, 0.0)), P(), 5.0, 0),
        ld("owner exactly on the sphere, outside mode", P((3.0, 4.0, 0.0)), P(), 5.0, 1), ld("owner exactly on the sphere, surface mode", P((3.0, 4.0, 0.0)), P(), 5.0, 2),
        ld("owner at the target's location, outside mode", P((1, 1, 1)), P((1, 1, 1)), 2.0, 1), ld("owner 2e-12 from the target, outside mode", P((2e-12, 0, 0)), P(), 1.0, 1),
        ld("owner 5e-13 from the target, outside mode", P((5e-13, 0, 0)), P(), 1.0, 1), ld("owner 2e-12 from the target, surface mode", P((0, 2e-12, 0)), P(), 1.0, 2), ld("owner 1e-12 from the target, outside mode", P((1e-12, 0, 0)), P(), 1.0, 1)],
        partial_idx=(0, 4), off_idx=(0, 4), throw_extra=[(ld("negative distance", OL, TL, -0.5, 0), "negative distance refused"), (ld("distance not a number", OL, TL, NAN, 0), "distance not a number refused"),
                                                         (ld("mode 3", OL, TL, 2.0, 3), "mode 3 refused"), (ld("mode -1", OL, TL, 2.0, -1), "mode -1 refused")]),
        what="keeps the owner's world location within (inside mode), at least at (outside mode) or exactly at (surface mode) the distance from the target's location by moving it along the line from the target; an owner on the target's location is left alone; rotation and scale are untouched",
        rest="the reset-distance and distance-from-current-position behaviour, the owner-space option, the target-space and bone-head/tail options, bones, and the evaluation order among several constraints"))
    # ---- Track To
    def tt(label, owner, target, track, up, tol=TOL): return make("track_to", label, owner, target, [float(track), float(up)], tol=tol)
    OT = P((1.0, 2.0, 0.5), (0.0, 0.0, 0.0), (1.3, 0.9, 1.6))
    TT = P((5.0, -2.0, 3.0))
    trk = [tt("track +Y, up Z", OT, TT, 1, 2), tt("track -Z, up Y", O1, T1, 5, 1), tt("track +X, up Z", O2, T2, 0, 2), tt("track -Y, up X", O1, T3, 4, 0),
           tt("track +Z, up Y", O2, T1, 2, 1), tt("track -X, up Z", O1, T2, 3, 2), tt("track +Y, up X", O2, T3, 1, 0), tt("track +X, up Y", O1, T1, 0, 1),
           tt("track -Z, up X", O2, T2, 5, 0),
           tt("target straight above, track +Y", P((1, 1, 1)), P((1, 1, 4)), 1, 2), tt("target straight below, track -X", P((1, 1, 1)), P((1, 1, -2)), 3, 2),
           tt("target 2e-12 off the vertical", P((0, 0, 0)), P((2e-12, 0, 1)), 1, 2), tt("target 1e-12 off the vertical", P((0, 0, 0)), P((1e-12, 0, 1)), 1, 2),
           tt("target 5e-13 off the vertical", P((0, 0, 0)), P((5e-13, 0, 1)), 1, 2, TIGHT),
           tt("target at the owner's location", O1, P((1.5, -2.0, 0.75)), 1, 2), tt("target 1e-12 from the owner", P(), P((1e-12, 0, 0)), 1, 2), tt("target 2e-12 from the owner", P(), P((2e-12, 0, 0)), 0, 2), tt("target 5e-13 from the owner", P(), P((5e-13, 0, 0)), 0, 2)]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0027", name="TrackTo", op="TrackTo", const="Track To", cases=row_cases(trk, partial_idx=(0, 6), off_idx=(0, 7),
        throw_extra=[(tt("track 6", OT, TT, 6, 2), "track axis 6 refused"), (tt("track -1", OT, TT, -1, 2), "track axis -1 refused"), (tt("up 3", OT, TT, 1, 3), "up axis 3 refused"),
                     (tt("up -1", OT, TT, 1, -1), "up axis -1 refused"), (tt("track -X with up X", OT, TT, 3, 0), "track and up on the same axis refused"),
                     (tt("track +Z with up Z", OT, TT, 2, 2), "track +Z with up Z refused")]),
        what="turns the owner so that its chosen signed axis points from its location at the target's location and its chosen up axis lies in the plane of that direction and world +Z on the +Z side (world +Y when the direction is parallel to Z), whatever its previous rotation; location and scale are untouched and a target at the owner's location leaves the owner alone",
        rest="the up-axis flip with target-space and owner-space options, the use-target-Z option, the target space and bone-head/tail options of the reference operator, bones, and the evaluation order among several constraints"))
    # ---- Damped Track
    def dtk(label, owner, target, track, tol=TOL): return make("damped_track", label, owner, target, [float(track)], tol=tol)
    ODT = P((1.0, 2.0, 3.0), (0.3, 0.2, -0.4), (1.2, 0.9, 1.6))
    OS0 = P((0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.2, 0.9, 1.6))
    def off_axis(owner, track, eps, dist=1.0):  # a target whose direction is eps away from the owner's signed axis
        a0 = axdir(owner, track)
        return P(add(owner[0], add(mul(a0, dist), mul(perp_of(a0), eps * dist))))
    dts = [dtk("track +Y", O1, T1, 1), dtk("track -Y", O2, T2, 4), dtk("track +X", O1, T3, 0), dtk("track -X", O2, T1, 3), dtk("track +Z", O1, T2, 2), dtk("track -Z", O2, T3, 5),
           dtk("target on the axis", ODT, P(add(ODT[0], mul(axdir(ODT, 1), 5.0))), 1), dtk("target on the negative axis, tracking -X", ODT, P(add(ODT[0], mul(axdir(ODT, 3), 4.0))), 3),
           dtk("target opposite to the axis", ODT, P(sub(ODT[0], mul(axdir(ODT, 1), 5.0))), 1), dtk("target opposite to the axis, tracking -Z", ODT, P(sub(ODT[0], mul(axdir(ODT, 5), 2.0))), 5),
           dtk("target at the owner's location", O1, P((1.5, -2.0, 0.75)), 4), dtk("target 5e-13 from the owner", P(), P((5e-13, 0, 0)), 1),
           dtk("target 1e-12 from the owner", P(), P((1e-12, 0, 0)), 1), dtk("axis off the target by exactly 1e-12", OS0, P((1e-12, 1, 0)), 1, TIGHT), dtk("target 2e-12 from the owner", P(), P((2e-12, 1e-12, 0)), 0),
           dtk("axis off the target by 5e-13", ODT, off_axis(ODT, 1, 5e-13), 1, TIGHT), dtk("axis off the target by 5e-12", ODT, off_axis(ODT, 1, 5e-12), 1, TIGHT),
           dtk("quarter turn needed", P((0, 0, 0), (0, 0, 0.5)), P((3, 0, 0)), 1), dtk("obtuse turn needed", P((0, 0, 0), (0.2, 0.1, 0.3)), P((0, -2, 1)), 1)]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0010", name="DampedTrack", op="DampedTrack", const="Damped Track", cases=row_cases(dts, partial_idx=(0, 5), off_idx=(0, 2),
        throw_extra=[(dtk("track 6", O1, T1, 6), "track axis 6 refused"), (dtk("track -1", O1, T1, -1), "track axis -1 refused")]),
        what="turns the owner by the smallest rotation (about the axis perpendicular to both directions) that brings its chosen signed axis onto the direction from its location to the target's, so that the turn about that axis is the one the owner already had; a target on the axis, opposite to it, or at the owner's location leaves the owner alone; location and scale are untouched",
        rest="the choice of turn when the target is exactly opposite to the axis, the target-space and bone-head/tail options, bones, and the evaluation order among several constraints"))
    # ---- Locked Track
    def lt(label, owner, target, track, lock, tol=TOL): return make("locked_track", label, owner, target, [float(track), float(lock)], tol=tol)
    OLK = P((1.0, 2.0, 0.5), (0.3, -0.2, 0.8), (1.3, 0.9, 1.6))
    lts = [lt("lock Z, track +Y", OLK, T1, 1, 2), lt("lock Z, track -X", O1, T2, 3, 2), lt("lock Y, track +Z", O2, T3, 2, 1), lt("lock X, track -Y", OLK, T2, 4, 0),
           lt("lock Y, track -X", O1, T1, 3, 1), lt("lock X, track +Z", O2, T1, 2, 0), lt("lock Z, track +X", O2, T2, 0, 2), lt("lock X, track +Y", O1, T3, 1, 0),
           lt("lock Y, track -Z", O2, T3, 5, 1),
           lt("target along the lock axis", OLK, P(add(OLK[0], mul(axdir(OLK, 2), 4.0))), 1, 2), lt("target against the lock axis", OLK, P(sub(OLK[0], mul(axdir(OLK, 2), 4.0))), 1, 2),
           lt("target along the X lock axis", OLK, P(add(OLK[0], mul(axdir(OLK, 0), 3.0))), 1, 0),
           lt("target at the owner's location", OLK, P((1.0, 2.0, 0.5)), 1, 2), lt("target 5e-13 from the owner", OS0, P((5e-13, 0, 0)), 1, 2),
           lt("target 1e-12 from the owner", OS0, P((0, 1e-12, 0)), 0, 2), lt("target 2e-12 from the owner", OS0, P((0, 2e-12, 0)), 1, 2),
           lt("target 2e-12 off the lock axis", OS0, P((2e-12, 0, 1)), 1, 2), lt("target 1e-12 off the lock axis", OS0, P((1e-12, 0, 1)), 1, 2),
           lt("target 5e-13 off the lock axis", OS0, P((5e-13, 0, 1)), 1, 2)]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0020", name="LockedTrack", op="LockedTrack", const="Locked Track", cases=row_cases(lts, partial_idx=(0, 4), off_idx=(0, 3),
        throw_extra=[(lt("track and lock on one axis", OLK, T1, 3, 0), "track and lock axis on one line refused"), (lt("track 6", OLK, T1, 6, 2), "track axis 6 refused"),
                     (lt("lock 3", OLK, T1, 1, 3), "lock axis 3 refused"), (lt("lock -1", OLK, T1, 1, -1), "lock axis -1 refused")]),
        what="turns the owner about its own chosen lock axis only, which keeps its world direction, to the angle at which its chosen signed track axis points as closely at the target as that allows (the track axis ends up along the part of the direction perpendicular to the lock axis); a target on the lock axis or at the owner's location leaves the owner alone; location and scale are untouched",
        rest="the turn direction when the target direction is exactly along the lock axis, the target-space and bone-head/tail options, bones, and the evaluation order among several constraints"))
    # ---- Floor
    def fl(label, owner, target, axis, off): return make("floor", label, owner, target, [float(axis), off])
    TFL = P((0.0, 0.0, 1.0), (0.0, 0.0, 0.0))
    TFR = P((1.0, 2.0, 0.5), (0.6, -0.4, 0.9))
    R.append(dict(id="D8-BLENDER-CONSTRNT-0011", name="Floor", op="Floor", const="Floor", cases=row_cases([
        fl("owner below a level +Z plane", P((2, 3, 0.25), (0.2, 0.1, 0.3), (1.2, 1, 1)), TFL, 2, 0.0), fl("owner above the plane", P((2, 3, 4.0)), TFL, 2, 0.0),
        fl("owner on the plane", P((2, 3, 1.0)), TFL, 2, 0.0), fl("plane normal -Z, owner above", P((2, 3, 4.0)), TFL, 5, 0.0), fl("plane normal -Z, owner below", P((2, 3, -1.0)), TFL, 5, 0.0),
        fl("offset 0.5, owner inside the offset", P((2, 3, 1.25)), TFL, 2, 0.5), fl("negative offset, owner further below", P((2, 3, -2.0)), TFL, 2, -1.0),
        fl("negative offset, owner within it", P((2, 3, 0.5)), TFL, 2, -1.0),
        fl("turned target, +X normal", O1, TFR, 0, 0.0), fl("turned target, -Y normal with offset", O2, TFR, 4, 0.75), fl("turned target, +Y normal", O1, TFR, 1, 0.25),
        fl("turned target, -X normal", O2, TFR, 3, 0.0), fl("turned target, +Z normal", O2, TFR, 2, 1.5), fl("turned target, -Z normal", O1, TFR, 5, -0.5)],
        partial_idx=(0, 8), off_idx=(0, 9), throw_extra=[(fl("axis 6", O1, TFR, 6, 0.0), "axis 6 refused"), (fl("axis -1", O1, TFR, -1, 0.0), "axis -1 refused"),
                                                        (fl("offset not a number", O1, TFR, 2, NAN), "offset not a number refused")]),
        what="keeps the owner's world location on the positive side of the plane through the target's location whose normal is the target's chosen signed axis, at least the offset above it (a negative offset allows that much below); an owner already further out is left alone; rotation and scale are untouched",
        rest="the use-rotation option, the sticky option, the target-space and bone-head/tail options of the reference operator, bones, and the evaluation order among several constraints"))
    # ---- Stretch To
    def st(label, owner, target, rest, vol, tol=TOL): return make("stretch_to", label, owner, target, [rest, float(vol)], tol=tol)
    OS = P((1.0, 1.0, 0.0), (0.0, 0.0, 0.0), (1.2, 0.8, 1.6))
    sts = [st("stretched, no volume mode", OS, P((4, 5, 2)), 2.0, 0), st("compressed, no volume mode", O1, T1, 20.0, 0), st("stretched, X and Z shrink", OS, P((4, 5, 2)), 2.0, 1),
           st("compressed, X and Z grow", O2, T2, 20.0, 1), st("stretched, X shrinks", OS, P((-3, 5, 2)), 4.0, 2), st("compressed, Z grows", O1, T3, 30.0, 3),
           st("stretched, Z shrinks", O2, T1, 3.0, 3), st("stretched, X shrinks again", O1, T2, 1.5, 2),
           st("target straight above", P((0, 0, 0), (0, 0, 0), (1, 1, 1)), P((0, 0, 3)), 1.5, 1),
           st("target at the owner's location", OS, P((1, 1, 0)), 1.0, 1), st("target 5e-13 from the owner", P(), P((0, 5e-13, 0)), 1.0, 1), st("target 2e-12 from the owner", P(), P((0, 2e-12, 0)), 1e-12, 0), st("target 1e-12 from the owner", P(), P((0, 1e-12, 0)), 1.0, 0)]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0026", name="StretchTo", op="StretchTo", const="Stretch To", cases=row_cases(sts, partial_idx=(0, 3), off_idx=(2, 4),
        throw_extra=[(st("rest length 0", OS, P((4, 5, 2)), 0.0, 0), "rest length 0 refused"), (st("rest length negative", OS, P((4, 5, 2)), -1.0, 0), "negative rest length refused"),
                     (st("rest length not a number", OS, P((4, 5, 2)), NAN, 0), "rest length not a number refused"), (st("volume mode 4", OS, P((4, 5, 2)), 2.0, 4), "volume mode 4 refused"),
                     (st("volume mode -1", OS, P((4, 5, 2)), 2.0, -1), "volume mode -1 refused")]),
        what="turns the owner's +Y axis at the target as Track To with up axis Z does and multiplies the owner's Y scale by f = distance / rest length; the volume mode then divides the X and Z scales by the square root of f (mode 1), only X by f (mode 2) or only Z by f (mode 3), or leaves them (mode 0); location is untouched and a target at the owner's location leaves the owner alone",
        rest="the bulge, bulge-min and bulge-max controls, the volume-curve options, the plane-axis choice, the keep-axis option, the target-space and bone-head/tail options, bones, and the evaluation order among several constraints"))
    # ---- Maintain Volume
    def mv_(label, owner, free, V): return make("maintain_volume", label, owner, None, [float(free), V])
    R.append(dict(id="D8-BLENDER-CONSTRNT-0021", name="MaintainVolume", op="MaintainVolume", const="Maintain Volume", cases=row_cases([
        mv_("free Y, volume 1", P((1, 2, 3), (0.3, 0.2, 0.1), (2.0, 0.5, 3.0)), 1, 1.0), mv_("free X, volume 8", O1, 0, 8.0), mv_("free Z, volume 0.5", O2, 2, 0.5),
        mv_("scale already has the volume", P((0, 0, 0), (0, 0, 0), (2.0, 0.5, 1.0)), 1, 1.0),
        mv_("two negative scales", P((0, 0, 0), (0, 0, 0), (-1.0, -2.0, 3.0)), 2, 2.0), mv_("one negative scale", P((0, 0, 0), (0, 0, 0), (-1.0, 2.0, 3.0)), 1, 1.0),
        mv_("a zero scale", P((0, 0, 0), (0, 0, 0), (0.0, 2.0, 3.0)), 1, 1.0)], partial_idx=(0, 2), off_idx=(0, 1),
        throw_extra=[(mv_("volume 0", O1, 1, 0.0), "volume 0 refused"), (mv_("volume negative", O1, 1, -1.0), "negative volume refused"), (mv_("volume infinite", O1, 1, INF), "infinite volume refused"),
                     (mv_("free axis 3", O1, 3, 1.0), "free axis 3 refused"), (mv_("free axis -1", O1, -1, 1.0), "free axis -1 refused")]),
        what="multiplies the two scales other than the free axis's by the common factor sqrt(volume / (sx * sy * sz)) so that the product of the three scales equals the volume while the free axis's scale is kept; a scale product that is not positive leaves the owner alone; location and rotation are untouched",
        rest="the uniform mode, the per-axis mode choices of the reference operator, the volume-preserving definition of the reference application's own formula, the owner-space option, bones, and the evaluation order among several constraints"))
    # ---- Child Of
    def pm(loc, euler, scale): return mat4_flat(mat4_of((loc, euler, scale)))
    def co(label, owner, tm, setm=None, tol=TOL):
        inv = mat4_flat(mat4_inv(mat4_unflat(setm))) if setm is not None else mat4_flat([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]])
        return make("child_of", label, owner, P(), [], tmat=tm, inv=inv, tol=tol)
    P0 = pm((1.0, 2.0, 0.5), (0.3, -0.5, 0.8), (1.0, 1.0, 1.0))
    P1 = pm((-2.0, 4.0, 1.5), (-0.4, 0.2, 1.7), (1.0, 1.0, 1.0))
    P2 = pm((3.0, -1.0, 2.0), (0.7, 0.9, -0.3), (2.0, 2.0, 2.0))
    P3 = pm((0.0, 5.0, 0.0), (0.0, 0.0, 0.0), (2.0, 3.0, 0.5))
    ID4 = mat4_flat([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]])
    def shear(a, b, s):  # identity with element (a, b) = s
        m = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]
        m[a][b] = s
        return mat4_flat(m)
    OCH = P((1.0, -1.0, 2.0), (0.4, 0.3, -0.2), (1.5, 0.8, 1.2))
    OAL = P((1.0, -1.0, 2.0), (0.0, 0.0, 0.0), (1.5, 0.8, 1.2))
    cos_ = [co("parent moved and turned since the inverse was stored", OCH, P1, P0), co("parent unchanged since the inverse was stored", OCH, P0, P0),
            co("stored inverse is the identity", OCH, P1), co("parent with uniform scale 2, inverse stored earlier", OCH, P2, P0),
            co("uniform-scale parent, identity inverse", O2, P2), co("parent scaled along the axes, owner not turned", OAL, P3),
            co("parent scaled along the axes, inverse of the same matrix", OAL, P3, P3), co("pure translation parent", O1, pm((3, 4, 5), (0, 0, 0), (1, 1, 1)), pm((1, 0, 0), (0, 0, 0), (1, 1, 1))),
            co("shear 1e-12 between the first two columns is within the limit", P(), shear(0, 1, 1e-12)),
            co("shear 1e-12 between columns 0 and 2 is within the limit", P(), shear(0, 2, 1e-12)), co("shear 1e-12 between columns 1 and 2 is within the limit", P(), shear(1, 2, 1e-12))]
    thr = [(co("columns 0 and 1 sheared", P(), shear(0, 1, 2e-12)), "sheared result refused (columns 0 and 1)"), (co("columns 0 and 2 sheared", P(), shear(0, 2, 2e-12)), "sheared result refused (columns 0 and 2)"),
           (co("columns 1 and 2 sheared", P(), shear(1, 2, 2e-12)), "sheared result refused (columns 1 and 2)"),
           (co("owner turned under a parent scaled along one axis", P((0, 0, 0), (0, 0, 0.7)), pm((0, 0, 0), (0, 0, 0), (3.0, 1.0, 1.0))), "turned owner under a one-axis scaled parent refused"),
           (co("parent mirrored along x", P(), pm((0, 0, 0), (0, 0, 0), (-1.0, 1.0, 1.0))), "mirrored result refused"),
           (co("parent column exactly 1e-12 long", P(), pm((0, 0, 0), (0, 0, 0), (1e-12, 1.0, 1.0))), "a column of length 1e-12 refused"),
           (co("parent y column exactly 1e-12 long", P(), pm((0, 0, 0), (0, 0, 0), (1.0, 1e-12, 1.0))), "a y column of length 1e-12 refused"),
           (co("parent z column exactly 1e-12 long", P(), pm((0, 0, 0), (0, 0, 0), (1.0, 1.0, 1e-12))), "a z column of length 1e-12 refused"),
           (co("parent collapsed on z", P(), pm((0, 0, 0), (0, 0, 0), (1.0, 1.0, 0.0))), "collapsed last axis refused"),
           (co("parent collapsed on x", P(), pm((0, 0, 0), (0, 0, 0), (0.0, 1.0, 1.0))), "collapsed first axis refused"),
           (dict(co("target bottom row not finite", P(), ID4), tmat=[1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, NAN, 0, 0, 1.0]), "a non-finite number outside the used rows refused"),
           (co("parent collapsed on y", P(), pm((0, 0, 0), (0, 0, 0), (1.0, 0.0, 1.0))), "collapsed axis refused"),
           (co("parent matrix not finite", P(), [NAN] + ID4[1:]), "matrix with a non-finite number refused"),
           (dict(co("stored inverse not finite", P(), ID4), inv=ID4[:15] + [INF]), "stored inverse with a non-finite number refused")]
    chof = row_cases(cos_, partial_idx=(0, 3), off_idx=(0, 3), throw_extra=thr)
    # set-inverse cases (group 5)
    for label, m in [("rigid matrix", P0), ("matrix with uniform scale", P2), ("matrix scaled along the axes", P3), ("translation only", pm((3, 4, 5), (0, 0, 0), (1, 1, 1))), ("matrix with a shear term", shear(0, 1, 0.5))]:
        inv = mat4_flat(mat4_inv(mat4_unflat(m)))
        chof.append(Case("set inverse of a " + label, 5, KIND["set_inverse"], [0.0] * 9, [0.0] * 9, 1.0, 1, [], [], m, [], 0, TOL, inv))
    for label, m in [("matrix with a non-finite bottom row", [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, INF, 0, 0, 1.0]), ("matrix with determinant exactly 1e-12", pm((0, 0, 0), (0, 0, 0), (1e-12, 1.0, 1.0))), ("matrix with a collapsed axis", pm((0, 0, 0), (0, 0, 0), (1.0, 0.0, 1.0))), ("matrix with a non-finite number", [NAN] + ID4[1:])]:
        chof.append(Case("set inverse of a " + label + " refused", 5, KIND["set_inverse"], [0.0] * 9, [0.0] * 9, 1.0, 1, [], [], m, [], 1, TOL, [0.0] * 16))
    R.append(dict(id="D8-BLENDER-CONSTRNT-0004", name="ChildOf", op="ChildOf", const="Child Of", cases=chof,
        what="makes the owner's world matrix target_world * stored_inverse * owner_world, then reads location, rotation and scale off it (a result with sheared columns, a collapsed axis or a negative determinant is refused); the stored inverse set by the set-inverse operation is the matrix inverse of the target's world matrix at that moment, so that the owner does not move until the target does (a singular or non-finite matrix is refused)",
        rest="the per-channel inherit switches, the inverse-matrix reset and set operations as UI actions, the target and owner space options, parent-chain evaluation, shear handling by the reference application, bones, and the evaluation order among several constraints",
        extra_clause=("c5", "the stored inverse equals the matrix inverse of the target's world matrix and a singular or non-finite matrix is refused", "CheckSetInverse")))
    # ---- Transformation
    def tr_(label, owner, target, source, dest, mode, mp, fa, flo, fhi, tlo, thi, tol=TOL):
        return make("transformation", label, owner, target, [float(source), float(dest), float(mode)] + tf(mp) + [float(x) for x in fa] + list(flo) + list(fhi) + list(tlo) + list(thi), tol=tol)
    TX = P((2.5, -1.0, 6.0), (0.5, -0.25, 1.0), (1.5, 0.5, 2.0))
    OX = P((1.0, 1.0, 1.0), (0.1, 0.2, 0.3), (1.0, 2.0, 3.0))
    trs = [tr_("location to location, ranges rescaled", OX, TX, 0, 0, 0, B3, (0, 1, 2), (0, -2, 0), (5, 2, 10), (0, 0, 0), (1, 1, 1)),
           tr_("location to scale, axes crossed", OX, TX, 0, 2, 0, B3, (2, 0, 1), (0, -2, 0), (10, 2, 10), (1, 2, 3), (2, 4, 5)),
           tr_("angles to location, added to the owner's", OX, TX, 1, 0, 1, B3, (0, 1, 2), (-1, -1, -1), (1, 1, 1), (-10, 0, 5), (10, 4, 15)),
           tr_("scale to angles, input clamped on both ends", OX, TX, 2, 1, 0, B3, (0, 1, 2), (1.8, 0.6, 0.0), (3.0, 2.0, 1.5), (0.0, -1.0, 2.0), (1.0, 1.0, 3.0)),
           tr_("only y written", OX, TX, 0, 0, 0, (False, True, False), (0, 1, 2), (0, 0, 0), (4, 4, 4), (10, 10, 10), (20, 20, 20)),
           tr_("source range of zero width", OX, TX, 0, 0, 0, B3, (0, 1, 2), (2.5, -1.0, 6.0), (2.5, -1.0, 6.0), (3, 4, 5), (30, 40, 50)),
           tr_("reversed destination range", OX, TX, 0, 0, 0, B3, (0, 1, 2), (0, -2, 0), (5, 2, 10), (1, 1, 1), (0, 0, 0)),
           tr_("source value exactly at the range ends", P((0, 0, 0)), P((2.0, 4.0, 0.0)), 0, 0, 0, B3, (0, 1, 2), (2.0, 0.0, 0.0), (6.0, 4.0, 5.0), (-1, -1, -1), (1, 1, 1)),
           tr_("scale to scale, added", OX, TX, 2, 2, 1, B3, (1, 2, 0), (0, 0, 0), (4, 4, 4), (0, 0, 0), (2, 2, 2)),
           tr_("angles to angles, replaced", OX, TX, 1, 1, 0, B3, (2, 0, 1), (-2, -2, -2), (2, 2, 2), (0, 0, 0), (math.pi / 2, math.pi / 2, math.pi / 2))]
    thr = [(tr_("source range reversed", OX, TX, 0, 0, 0, B3, (0, 1, 2), (0, 5, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "reversed source range refused"),
           (tr_("source range reversed on an unmapped axis", OX, TX, 0, 0, 0, (True, True, False), (0, 1, 2), (0, 0, 5), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "reversed source range refused on the last axis, mapped or not"),
           (tr_("source axis 3", OX, TX, 0, 0, 0, B3, (0, 3, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "source axis 3 refused"),
           (tr_("source axis -1", OX, TX, 0, 0, 0, B3, (-1, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "source axis -1 refused"),
           (tr_("source channel -1", OX, TX, -1, 0, 0, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "source channel -1 refused"),
           (tr_("destination channel 3", OX, TX, 0, 3, 0, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "destination channel 3 refused"),
           (tr_("source channel 3", OX, TX, 3, 0, 0, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "source channel 3 refused"),
           (tr_("destination channel -1", OX, TX, 0, -1, 0, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "destination channel -1 refused"),
           (tr_("mode 2", OX, TX, 0, 0, 2, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1)), "mode 2 refused"),
           (tr_("destination range not finite", OX, TX, 0, 0, 0, B3, (0, 1, 2), (0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, INF)), "destination range not finite refused"),
           (tr_("destination range not a number on an unmapped axis", OX, TX, 0, 0, 0, (True, True, False), (0, 1, 2), (0, 0, 0), (1, 1, 1), (NAN, 0, 0), (1, 1, 1)), "non-finite destination range refused, also when unmapped")]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0029", name="Transformation", op="Transformation", const="Transformation", cases=row_cases(trs, partial_idx=(0, 3), off_idx=(1, 4), throw_extra=thr),
        what="for each destination axis switched on, reads one chosen axis of the target's location, angles or scale, clamps it to the source range, maps it linearly onto the destination range (a source range of zero width gives the start of the destination range, a reversed destination range reverses the mapping) and writes it into the owner's location, angles or scale, or adds it to the owner's own value in add mode; a reversed source range or an invalid choice is refused",
        rest="the extrapolate option, the rotation modes other than the XYZ Euler convention, the per-channel map-from and map-to controls of the reference operator in their own value ranges, the target and owner space options, bones, and the evaluation order among several constraints"))
    # ---- Clamp To
    def cp(label, owner, poly, axis, cyc, tol=TOL): return make("clamp_to", label, owner, None, [float(axis), 1.0 if cyc else 0.0], poly=poly, tol=tol)
    PL = [(0.0, 0.0, 0.0), (4.0, 3.0, 0.0), (4.0, 3.0, 5.0), (8.0, 0.0, 2.0)]
    OC = P((2.0, 7.0, -1.0), (0.2, 0.4, -0.3), (1.3, 0.7, 1.1))
    PL2 = [(1.0, 0.0, 0.0), (3.0, 2.0, 0.0), (3.0, 2.0, 4.0), (9.0, -1.0, 1.0)]
    SH = [(0.0, 0.0, 0.0), (0.5, 0.0, 0.0), (0.5, 0.5, 0.0), (1.0, 0.5, 0.0)]
    cps = [cp("inside the range along x", OC, PL, 0, False), cp("below the range along x", P((-3.0, 1.0, 1.0)), PL, 0, False), cp("beyond the range along x", P((11.0, 1.0, 1.0)), PL, 0, False),
           cp("inside the range along y", P((1.0, 1.0, 1.0)), PL, 1, False), cp("inside the range along z", P((1.0, 1.0, 3.5)), PL, 2, False),
           cp("cyclic, one and a quarter turns", P((10.0, 0.0, 0.0)), PL, 0, True), cp("cyclic, a quarter turn below", P((-2.0, 0.0, 0.0)), PL, 0, True), cp("cyclic, exactly one turn", P((8.0, 0.0, 0.0)), PL, 0, True),
           cp("exactly at the lower end", P((0.0, 0.0, 0.0)), PL, 0, False), cp("exactly at the upper end", P((8.0, 0.0, 0.0)), PL, 0, False),
           cp("a third of the way along the x range", P((8.0 / 3.0, 0, 0)), PL, 0, False),
           cp("polyline with a repeated point", P((2.5, 0, 0)), [(0, 0, 0), (2, 0, 0), (2, 0, 0), (5, 0, 0)], 0, False),
           cp("zero extent along the chosen axis", P((5.0, 1.0, 1.0)), [(1, 0, 0), (1, 3, 0), (1, 3, 4)], 0, False),
           cp("all points the same", P((5.0, 1.0, 1.0)), [(1, 2, 3), (1, 2, 3)], 0, False), cp("two points", P((1.0, 1.0, 1.0)), [(0, 0, 0), (3, 4, 0)], 0, False),
           cp("polyline not starting at zero", P((4.0, 0, 0)), PL2, 0, False), cp("below a range that does not start at zero", P((-4.0, 0, 0)), PL2, 0, False),
           cp("beyond a range that does not start at zero", P((15.0, 0, 0)), PL2, 0, False), cp("slightly beyond the range", P((10.6, 0, 0)), PL2, 0, False), cp("cyclic, range that does not start at zero", P((10.0, 0, 0)), PL2, 0, True),
           cp("short segments, inside", P((0.7, 0, 0)), SH, 0, False), cp("short segments, beyond the end", P((5.0, 0, 0)), SH, 0, False),
           cp("short segments, cyclic", P((2.3, 0, 0)), SH, 0, True), cp("short segments, along y", P((0, 0.2, 0)), SH, 1, False)]
    R.append(dict(id="D8-BLENDER-CONSTRNT-0005", name="ClampTo", op="ClampTo", const="Clamp To", cases=row_cases(cps, partial_idx=(0, 3), off_idx=(0, 4),
        throw_extra=[(cp("one point", OC, [(0, 0, 0)], 0, False), "polyline of one point refused"), (cp("polyline not finite", OC, [(0, 0, 0), (1, NAN, 0)], 0, False), "non-finite polyline refused"),
                     (cp("axis 3", OC, PL, 3, False), "axis 3 refused"), (cp("axis -1", OC, PL, -1, False), "axis -1 refused")]),
        what="moves the owner's world location onto a polyline (the target curve of the model: straight segments between its points): the owner's coordinate along the chosen axis, taken as a fraction of the polyline's own range along that axis and clamped to 0..1 (or wrapped when cyclic), selects the point at that fraction of the total length; a polyline with no extent along the axis gives its first point; rotation and scale are untouched",
        rest="splines and Bezier curves as targets, curve resampling and bevel, the main-axis auto choice, the owner-space and target-space options, the curve-length scaling, bones, and the evaluation order among several constraints"))
    return R

# ---------------------------------------------------------------- C++ emission
def f17(x):
    if isinstance(x, float) and math.isnan(x): return "std::numeric_limits<double>::quiet_NaN()"
    if isinstance(x, float) and math.isinf(x): return "std::numeric_limits<double>::infinity()" if x > 0 else "-std::numeric_limits<double>::infinity()"
    return "%.17g" % x

def vec(v): return "{" + ",".join(f17(float(x)) for x in v) + "}"

def emit_case(c):
    return '    {"%s", %d, %d, %s, %s, %s, %d, %s, %s, %s, %s, %d, %s, %s}' % (c.label, c.group, c.kind, vec(c.owner), vec(c.target), f17(c.w), c.enabled, vec(c.prm), vec(c.poly), vec(c.tmat), vec(c.inv), c.throws, f17(c.tol), vec(c.exp))

def clause_list(r):
    L = [("c1", "at influence 1 the result pose equals the closed form on every table case: " + r["what"], "CheckFull"),
         ("c2", "at influence strictly between 0 and 1 the location and scale are the linear blend and the rotation the shortest-arc blend of the unconstrained and the fully constrained pose", "CheckPartial"),
         ("c3", "disabled, or at influence 0, the result is the unconstrained pose of the owner", "CheckOff"),
         ("c4", "an influence outside [0, 1] or not a number (also when disabled), a pose with a non-finite number and every invalid option of the table are refused with an invalid-argument error", "CheckRefused")]
    if "extra_clause" in r: L.append(r["extra_clause"])
    return L

def render(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_constraints.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (textbook maths of each constraint), not from the C++ under test.",
            "#pragma once", "#include <limits>", '#include "../fam_constraints_types.h"', "", "namespace famcn {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_constraints.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_constraints_data.h through fam_constraints_support.h.",
             '#include "data/fam_constraints_data.h"', '#include "fam_constraints_support.h"', '#include "test_registry.h"', ""]
    for r in R:
        n = r["id"].split("-")[-1]
        var = "k%s_%s" % (n, r["name"])
        data.append("static const std::vector<Case> %s = {" % var)
        data.append(",\n".join(emit_case(c) for c in r["cases"]))
        data += ["};", ""]
        tests.append("D8_EXTRA_TEST(FamConstraint%s) {" % r["name"])
        tests.append("  const std::vector<famcn::Case>& cases = famcn::%s;" % var)
        for cid, _t, call in clause_list(r):
            tests += ["  // clause: %s %s" % (r["id"], cid), "  famcn::%s(\"%s\", cases);" % (call, r["id"])]
        tests += ["}", ""]
    data.append("}  // namespace famcn")
    return "\n".join(data) + "\n", "\n".join(tests)

SPLIT0 = 4101

def row_json(r, k):
    sid = "D8-BLENDER-SPLITB-%d" % (SPLIT0 + k)
    stmt = ('In the kernel\'s world-pose constraint model (functions of constraints_sq29.h: a pose is a location, XYZ Euler angles and a scale in world space; influence blends location and scale linearly and rotation along the shortest arc), the "%s" constraint %s; with the constraint disabled or at influence 0 the unconstrained pose is returned, and an influence outside 0 to 1 or invalid options are refused with an invalid-argument error.' % (r["const"], r["what"]))
    cnt = {g: sum(1 for c in r["cases"] if c.group == g) for g in (1, 2, 3, 4, 5)}
    corpus = "%d table cases (%d at full influence, %d at partial influence, %d disabled or at zero influence, %d refusals%s) on generic and boundary poses, expected values from tools/xo/family_harness/gen_constraints.py" % (
        len(r["cases"]), cnt[1], cnt[2], cnt[3], cnt[4], (", %d set-inverse" % cnt[5]) if cnt[5] else "")
    return {"id": r["id"], "split_id": sid, "rest": r["rest"], "op": r["op"], "const": r["const"], "test": "extra::FamConstraint" + r["name"], "statement": stmt,
            "clauses": [{"id": a, "text": b} for a, b, _ in clause_list(r)], "corpus": corpus,
            "tolerance": {"class": "ABS", "threshold": "1e-12 on locations, scales and rotation-matrix entries (1e-14 on the threshold-boundary cases that pin sub-1e-12 distinctions); refusals and flags exact"},
            "notes": "P2 constraints 2026-12-24: table-driven family test (tests/extra/fam_constraints_tests.cpp, data from tools/xo/family_harness/gen_constraints.py) of the kernel function %s in the world-pose constraint model; statement narrowed to that model; equality with the reference application's resulting transform is not claimed and lives in %s." % (r["op"], sid)}

def build_outputs():
    R = rows()
    for r in R:
        for g in (1, 2, 3, 4):
            assert any(c.group == g for c in r["cases"]), (r["id"], g)
    data, tests = render(R)
    return {OUT_DATA: data, OUT_TESTS: tests, OUT_ROWS: json.dumps([row_json(r, k) for k, r in enumerate(R)], indent=1, sort_keys=True) + "\n"}

def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p).read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad)); sys.exit(1)
        print("constraints outputs up to date"); return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as fh: fh.write(t)
        print("wrote", os.path.relpath(p, ROOT))

if __name__ == "__main__":
    main()
