#!/usr/bin/env python3
"""Generator of the rig mathematics family (rigmath): case tables with an independent Python oracle, the generated test file and the row
records applied to the Register.  Standard library only (python 3.9).  Run from the repository root:
    python3 tools/xo/family_harness/gen_rigmath.py
Writes dino8-kernel/tests/extra/data/fam_rigmath_data.h, dino8-kernel/tests/extra/fam_rigmath_tests.cpp and tools/xo/family_harness/rigmath_rows.json.
The oracle shares no code with the C++: rotation matrices are multiplied out explicitly, interpolation uses quaternion powers (log / exp), the
near-pole bone frame uses exact decimal arithmetic, and inverses use Gauss-Jordan elimination."""
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
# ---- oracle (shares no code with the C++): plain lists, Decimal for the near-pole frame, quaternion powers for interpolation ----------------
import math
from decimal import Decimal, getcontext

getcontext().prec = 60
TOL = 1e-12
PI = math.pi


class Refused(Exception):
    pass


def mm3(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def rot_axis(ax, ang):
    c, s = math.cos(ang), math.sin(ang)
    if ax == 0:
        return [[1, 0, 0], [0, c, -s], [0, s, c]]
    if ax == 1:
        return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


ORDERS = {1: (0, 1, 2), 2: (0, 2, 1), 3: (1, 0, 2), 4: (1, 2, 0), 5: (2, 0, 1), 6: (2, 1, 0)}


def euler_matrix(e, order):
    a, b, c = ORDERS[order]
    return mm3(rot_axis(c, e[c]), mm3(rot_axis(b, e[b]), rot_axis(a, e[a])))


def mat_to_quat(m):
    tr = m[0][0] + m[1][1] + m[2][2]
    if tr > 0:
        s = math.sqrt(tr + 1) * 2
        q = [s / 4, (m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s]
    elif m[0][0] > m[1][1] and m[0][0] > m[2][2]:
        s = math.sqrt(1 + m[0][0] - m[1][1] - m[2][2]) * 2
        q = [(m[2][1] - m[1][2]) / s, s / 4, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s]
    elif m[1][1] > m[2][2]:
        s = math.sqrt(1 + m[1][1] - m[0][0] - m[2][2]) * 2
        q = [(m[0][2] - m[2][0]) / s, (m[0][1] + m[1][0]) / s, s / 4, (m[1][2] + m[2][1]) / s]
    else:
        s = math.sqrt(1 + m[2][2] - m[0][0] - m[1][1]) * 2
        q = [(m[1][0] - m[0][1]) / s, (m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4]
    return canon(q)


def canon(q):
    if not all(math.isfinite(x) for x in q):
        raise Refused
    n = math.sqrt(sum(x * x for x in q))
    if not n > 0:
        raise Refused
    sg = -1.0 if q[0] < 0 else 1.0
    return [sg * x / n for x in q]


def quat_matrix(q):
    w, x, y, z = q
    return [[w * w + x * x - y * y - z * z, 2 * (x * y - w * z), 2 * (x * z + w * y)],
            [2 * (x * y + w * z), w * w - x * x + y * y - z * z, 2 * (y * z - w * x)],
            [2 * (x * z - w * y), 2 * (y * z + w * x), w * w - x * x - y * y + z * z]]


def euler_from_matrix(m, order):
    a, b, c = ORDERS[order]
    s = 1.0 if b == (a + 1) % 3 else -1.0
    sb = -s * m[c][a]
    e = [0.0, 0.0, 0.0]
    if abs(sb) > 1 - 1e-9:
        e[b] = math.copysign(PI / 2, sb)
        e[a] = math.atan2(-s * m[b][c], m[b][b])
        e[c] = 0.0
        return e, True
    e[b] = math.asin(sb)
    e[a] = math.atan2(s * m[c][b], m[c][c])
    e[c] = math.atan2(s * m[b][a], m[a][a])
    return e, False


def mat_close(a, b, t=1e-9):
    return all(abs(a[i][j] - b[i][j]) < t for i in range(3) for j in range(3))


def rot_to_quat(mode, v):
    if mode < 0 or mode > 7:
        raise Refused
    if mode == 0:
        return canon(list(v))
    if mode <= 6:
        if not all(math.isfinite(x) for x in v[:3]):
            raise Refused
        return canon(mat_to_quat(euler_matrix(v[:3], mode)))
    if not all(math.isfinite(x) for x in v):
        raise Refused
    n = math.sqrt(v[1] ** 2 + v[2] ** 2 + v[3] ** 2)
    if n == 0:
        return [1.0, 0.0, 0.0, 0.0]
    h = math.sin(v[0] / 2) / n
    return canon([math.cos(v[0] / 2), v[1] * h, v[2] * h, v[3] * h])


def o_convert(inp, aux, prm):
    frm, to = int(prm[0]), int(prm[1])
    if to < 0 or to > 7:
        raise Refused
    q = rot_to_quat(frm, inp)
    if to == 0:
        return q + [0.0]
    if to <= 6:
        m = quat_matrix(q)
        e, gim = euler_from_matrix(m, to)
        if not gim:  # independent proof: the angles rebuild the same rotation
            assert mat_close(euler_matrix(e, to), m), (q, to)
        return e + [0.0, float(to)]
    s = math.sqrt(q[1] ** 2 + q[2] ** 2 + q[3] ** 2)
    if s <= 1e-12:
        return [0.0, 0.0, 1.0, 0.0, 7.0]
    return [2 * math.atan2(s, q[0]), q[1] / s, q[2] / s, q[3] / s, 7.0]


def vsub(a, b):
    return [a[i] - b[i] for i in range(3)]


def vdot(a, b):
    return sum(a[i] * b[i] for i in range(3))


def vnorm(a):
    return math.sqrt(vdot(a, a))


def frame_m(h, t, roll):
    if not all(math.isfinite(x) for x in list(h) + list(t) + [roll]):
        raise Refused
    df = vsub(t, h)
    if not vnorm(df) >= 1e-9:
        raise Refused
    D = [Decimal(t[i]) - Decimal(h[i]) for i in range(3)]
    L = (D[0] ** 2 + D[1] ** 2 + D[2] ** 2).sqrt()
    Y = [x / L for x in D]
    c = Y[1]
    n2 = Y[0] ** 2 + Y[2] ** 2
    if c < 0 and n2 < Decimal("1e-12"):
        r0 = [[-1.0, 0, 0], [0, -1.0, 0], [0, 0, 1.0]]
    else:
        w, x, y, z = 1 + c, Y[2], Decimal(0), -Y[0]
        n = (w * w + x * x + y * y + z * z).sqrt()
        w, x, y, z = w / n, x / n, y / n, z / n
        r0 = [[float(w * w + x * x - y * y - z * z), float(2 * (x * y - w * z)), float(2 * (x * z + w * y))],
              [float(2 * (x * y + w * z)), float(w * w - x * x + y * y - z * z), float(2 * (y * z - w * x))],
              [float(2 * (x * z - w * y)), float(2 * (y * z + w * x)), float(w * w - x * x - y * y + z * z)]]
    yf = [float(v) for v in Y]
    hr = math.sin(roll / 2)
    qr = [math.cos(roll / 2), yf[0] * hr, yf[1] * hr, yf[2] * hr]
    return mm3(quat_matrix(qr), r0)


def col(m, j):
    return [m[0][j], m[1][j], m[2][j]]


def roll_of(h, t, target):
    if not all(math.isfinite(x) for x in target):
        raise Refused
    f = frame_m(h, t, 0.0)
    X, Y, Z = col(f, 0), col(f, 1), col(f, 2)
    a = vdot(target, Y)
    tt = [target[i] - a * Y[i] for i in range(3)]
    if not vnorm(tt) >= 1e-9:
        raise Refused
    r = math.atan2(vdot(tt, X), vdot(tt, Z))
    z2 = col(frame_m(h, t, r), 2)  # independent proof: the rolled frame's Z is parallel to the target
    cr = [z2[1] * tt[2] - z2[2] * tt[1], z2[2] * tt[0] - z2[0] * tt[2], z2[0] * tt[1] - z2[1] * tt[0]]
    dd = vsub(t, h)
    pole = dd[1] < 0 and (dd[0] ** 2 + dd[2] ** 2) / vdot(dd, dd) < 1e-12  # the straight-down frame is only a rule, so the frame is off the bone axis by up to 1e-6
    assert vnorm(cr) < (1e-5 if pole else 1e-9) * vnorm(tt) and vdot(z2, tt) > 0
    return r


def o_roll(inp, aux, prm):
    return [roll_of(inp[0:3], inp[3:6], prm[0:3])]


def bones(v):
    return [v[i:i + 8] for i in range(0, len(v), 8)]


def flat(bs):
    return [x for b in bs for x in b]


def wrap(a):
    f = Decimal(a) + Decimal(PI)
    r = f % (2 * Decimal(PI))
    if r <= 0:
        r += 2 * Decimal(PI)
    return float(r - Decimal(PI))


def o_clear_roll(inp, aux, prm):
    if not math.isfinite(prm[0]):
        raise Refused
    w = wrap(prm[0])
    return flat([b[:6] + [w if b[7] else b[6], b[7]] for b in bones(inp)])


def o_subdivide(inp, aux, prm):
    cuts = int(prm[0])
    if cuts < 1 or not all(math.isfinite(x) for x in inp[0:7]):
        raise Refused
    b = inp
    out = []
    for i in range(cuts + 1):
        n = cuts + 1
        h = [b[k] + (b[3 + k] - b[k]) * i / n for k in range(3)]
        t = [b[k] + (b[3 + k] - b[k]) * (i + 1) / n for k in range(3)]
        out += h + t + [b[6], b[7]]
    return out


def o_switch(inp, aux, prm):
    h, t, roll = inp[0:3], inp[3:6], inp[6]
    z = col(frame_m(h, t, roll), 2)
    return t + h + [roll_of(t, h, [-z[0], -z[1], -z[2]]), inp[7]]


def o_symm(inp, aux, prm):
    h, t, roll = inp[0:3], inp[3:6], inp[6]
    z = col(frame_m(h, t, roll), 2)
    h2, t2 = [-h[0], h[1], h[2]], [-t[0], t[1], t[2]]
    return h2 + t2 + [roll_of(h2, t2, [-z[0], z[1], z[2]]), inp[7]]


def o_connect(inp, aux, prm):
    ch, pa = inp, aux
    if not all(math.isfinite(x) for x in ch[0:6] + pa[3:6]):
        raise Refused
    if not prm[0]:
        return list(ch)
    h = pa[3:6]
    if not vnorm(vsub(ch[3:6], h)) >= 1e-9:
        raise Refused
    return h + ch[3:6] + [ch[6], ch[7]]


def o_fill(inp, aux, prm):
    a, b = inp[0:3], inp[3:6]
    if not all(math.isfinite(x) for x in inp[0:6]) or not vnorm(vsub(b, a)) >= 1e-9:
        raise Refused
    return a + b + [0.0, 1.0]


def o_side(name, x):
    if not name or not math.isfinite(x):
        raise Refused
    if abs(x) <= 1e-6:
        return name
    base = name
    if len(base) > 2 and (base.endswith(".L") or base.endswith(".R")):
        base = base[:-2]
    return base + (".L" if x > 0 else ".R")


# ---- pose
def clean(c):
    if not all(math.isfinite(x) for x in c):
        raise Refused
    n = math.sqrt(sum(x * x for x in c[3:7]))
    if not n > 0:
        raise Refused
    return c[0:3] + [x / n for x in c[3:7]] + c[7:10]


def qmul(a, b):
    return [a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3], a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
            a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1], a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0]]


def qpow_rel(a, b, t):
    """a * (a^-1 b)^t along the shorter arc (b is negated when the dot is negative); independent of the sine formula: log / exp of the relative quaternion."""
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b = [-x for x in b]
    ai = [a[0], -a[1], -a[2], -a[3]]
    r = qmul(ai, b)
    vn = math.sqrt(r[1] ** 2 + r[2] ** 2 + r[3] ** 2)
    if vn == 0.0:
        return list(a)
    ang = math.atan2(vn, r[0])
    k = t * ang
    rt = [math.cos(k), r[1] / vn * math.sin(k), r[2] / vn * math.sin(k), r[3] / vn * math.sin(k)]
    return qmul(a, rt)


def lerpv(a, b, t):
    return [a[i] + (b[i] - a[i]) * t for i in range(3)]


def mix(a, b, t):
    return lerpv(a[0:3], b[0:3], t) + qpow_rel(a[3:7], b[3:7], t) + lerpv(a[7:10], b[7:10], t)


def unit01(f):
    if not (0.0 <= f <= 1.0):
        raise Refused
    return f


REST = [0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0]


def o_breakdown(inp, aux, prm):
    return mix(clean(inp), clean(aux), unit01(prm[0]))


def o_rest(inp, aux, prm):
    return mix(clean(inp), REST, unit01(prm[0]))


def o_neighbor(inp, aux, prm):
    f = prm[0]
    if not (-1.0 <= f <= 1.0):
        raise Refused
    c = clean(inp)
    if f < 0:
        return mix(c, clean(aux[0:10]), -f)
    if f > 0:
        return mix(c, clean(aux[10:20]), f)
    return c


def reference(aux, fp, fc, fn):
    if not all(math.isfinite(x) for x in (fp, fc, fn)):
        raise Refused
    if not fp < fn or fc < fp or fc > fn:
        raise Refused
    return mix(clean(aux[0:10]), clean(aux[10:20]), (fc - fp) / (fn - fp))


def o_push(inp, aux, prm):
    fp, fc, fn, f = prm
    unit01(f)
    ref = reference(aux, fp, fc, fn)
    c = clean(inp)
    return lerpv(ref[0:3], c[0:3], 1 + f) + qpow_rel(ref[3:7], c[3:7], 1 + f) + lerpv(ref[7:10], c[7:10], 1 + f)


def o_relax(inp, aux, prm):
    fp, fc, fn, f = prm
    unit01(f)
    return mix(clean(inp), reference(aux, fp, fc, fn), f)


def m4mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def m4inv(m):
    n = 4
    a = [list(m[i]) + [1.0 if i == j else 0.0 for j in range(n)] for i in range(n)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(a[r][c]))
        if abs(a[p][c]) == 0:
            raise Refused
        a[c], a[p] = a[p], a[c]
        pv = a[c][c]
        a[c] = [x / pv for x in a[c]]
        for r in range(n):
            if r != c:
                f = a[r][c]
                a[r] = [x - f * y for x, y in zip(a[r], a[c])]
    return [row[n:] for row in a]


def rest_m(rb):
    f = frame_m(rb[0:3], rb[3:6], rb[6])
    return [f[0] + [rb[0]], f[1] + [rb[1]], f[2] + [rb[2]], [0.0, 0.0, 0.0, 1.0]]


def local_m(ch):
    c = clean(ch)
    r = quat_matrix(c[3:7])
    return [[r[0][0] * c[7], r[0][1] * c[8], r[0][2] * c[9], c[0]], [r[1][0] * c[7], r[1][1] * c[8], r[1][2] * c[9], c[1]],
            [r[2][0] * c[7], r[2][1] * c[8], r[2][2] * c[9], c[2]], [0.0, 0.0, 0.0, 1.0]]


def chain_base(rest, world, i):
    b = rest_m(rest[i])
    p = int(rest[i][7])
    if p < 0:
        return b
    return m4mul(m4mul(world[p], m4inv(rest_m(rest[p]))), b)


def check_chain(rest, count, index):
    if len(rest) != count or index >= count or index < 0:
        raise Refused
    for i, r in enumerate(rest):
        if r[7] < -1 or r[7] >= i:
            raise Refused


def split_rest(v):
    return [v[i:i + 8] for i in range(0, len(v), 8)]


def split_pose(v):
    return [v[i:i + 10] for i in range(0, len(v), 10)]


def fk_world(rest, pose, index):
    w = []
    for i in range(index + 1):
        w.append(m4mul(chain_base(rest, w, i), local_m(pose[i])))
    return w


def o_fk(inp, aux, prm):
    rest, pose, idx = split_rest(inp), split_pose(aux), int(prm[0])
    check_chain(rest, len(pose), idx)
    return [x for r in fk_world(rest, pose, idx)[idx] for x in r]


def o_visual(inp, aux, prm):
    rest, pose, idx = split_rest(inp), split_pose(aux), int(prm[0])
    check_chain(rest, len(pose), idx)
    wv = prm[1:17]
    if not all(math.isfinite(x) for x in wv):
        raise Refused
    W = [wv[0:4], wv[4:8], wv[8:12], wv[12:16]]
    w = fk_world(rest, pose, idx - 1) if idx > 0 else []
    loc = m4mul(m4inv(chain_base(rest, w, idx)), W)
    cols = [[loc[0][j], loc[1][j], loc[2][j]] for j in range(3)]
    sc = [vnorm(c) for c in cols]
    if not all(s >= 1e-12 for s in sc):
        raise Refused
    u = [[x / s for x in c] for c, s in zip(cols, sc)]
    if max(abs(vdot(u[0], u[1])), abs(vdot(u[0], u[2])), abs(vdot(u[1], u[2]))) > 1e-6:
        raise Refused
    r = [[u[j][i] for j in range(3)] for i in range(3)]
    det = (r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) + r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]))
    if det < 0:
        raise Refused
    return [loc[0][3], loc[1][3], loc[2][3]] + mat_to_quat(r) + sc


def o_pose_clear(inp, aux, prm):
    out = []
    for i in range(0, len(inp), 11):
        b = inp[i:i + 11]
        out += (REST + [b[10]]) if b[10] else b
    return out


def keys3(v):
    return [v[i:i + 3] for i in range(0, len(v), 3)]


def check_keys(ks):
    for i, k in enumerate(ks):
        if not (math.isfinite(k[0]) and math.isfinite(k[1])):
            raise Refused
        if i and not k[0] > ks[i - 1][0]:
            raise Refused


def o_key_neighbor(inp, aux, prm):
    f = prm[0]
    if not (-1.0 <= f <= 1.0):
        raise Refused
    ks = keys3(inp)
    check_keys(ks)
    out = [list(k) for k in ks]
    if f != 0:
        for i, k in enumerate(ks):
            if not k[2]:
                continue
            rng = range(i - 1, -1, -1) if f < 0 else range(i + 1, len(ks))
            for j in rng:
                if not ks[j][2]:
                    out[i][1] = k[1] + (ks[j][1] - k[1]) * abs(f)
                    break
    return [x for k in out for x in k]


def o_smooth(inp, aux, prm):
    f = unit01(prm[0])
    ks = keys3(inp)
    check_keys(ks)
    out = [list(k) for k in ks]
    for i in range(1, len(ks) - 1):
        if ks[i][2]:
            avg = (ks[i - 1][1] + 2 * ks[i][1] + ks[i + 1][1]) / 4
            out[i][1] = ks[i][1] + f * (avg - ks[i][1])
    return [x for k in out for x in k]


def o_bake(inp, aux, prm):
    ks = keys3(inp)
    check_keys(ks)
    if not ks:
        raise Refused
    s, e, st = prm
    if not all(math.isfinite(x) for x in prm) or not st > 0 or e < s:
        raise Refused
    n = math.floor((e - s) / st)
    out = []
    for i in range(n + 1):
        x = s + i * st
        if x <= ks[0][0]:
            y = ks[0][1]
        elif x >= ks[-1][0]:
            y = ks[-1][1]
        else:
            k = max(j for j in range(len(ks)) if ks[j][0] <= x)
            y = ks[k][1] + (ks[k + 1][1] - ks[k][1]) * (x - ks[k][0]) / (ks[k + 1][0] - ks[k][0])
        out += [x, y, 1.0]
    return out


def decode_tracks(v):
    n = int(v[0]) if v else 0
    p, tr = 1, []
    for _ in range(n):
        m = int(v[p])
        p += 1
        tr.append([(v[p + 2 * i], v[p + 2 * i + 1]) for i in range(m)])
        p += 2 * m
    return tr


def o_place(inp, aux, prm):
    fr, a0, a1 = prm
    if not all(math.isfinite(x) for x in prm) or not a1 > a0:
        raise Refused
    end = fr + (a1 - a0)
    tr = decode_tracks(inp)
    for t, spans in enumerate(tr):
        if not any(fr < e and s < end for s, e in spans):
            return [float(t), fr, end]
    return [float(len(tr)), fr, end]


def o_transition(inp, aux, prm):
    s1, e1, s2, e2 = inp
    if not all(math.isfinite(x) for x in inp) or not e1 > s1 or not e2 > s2 or not e1 < s2:
        raise Refused
    return [e1, s2]
# ---- rows and cases ----------------------------------------------------------------------------------------------------------------------
INF = float("inf")
NAN = float("nan")
KINDS = {}


def kind(n):
    def deco(f):
        KINDS[n] = f
        return f
    return deco


for _n, _f in [(0, o_convert), (1, o_roll), (2, o_clear_roll), (3, o_subdivide), (4, o_switch), (5, o_symm), (7, o_connect), (8, o_fill), (9, o_pose_clear),
               (10, o_breakdown), (11, o_rest), (12, o_neighbor), (13, o_push), (14, o_relax), (15, o_visual), (16, o_smooth), (17, o_key_neighbor),
               (18, o_bake), (19, o_place), (20, o_transition), (21, o_fk)]:
    KINDS[_n] = _f


class Row:
    def __init__(self, rid, name, kind_, stmt, rest, op):
        self.id, self.name, self.kind, self.stmt, self.rest, self.op = rid, name, kind_, stmt, rest, op
        self.cases = []

    def case(self, group, label, inp=(), aux=(), prm=(), refuse=False, name="", expect=None, tol=TOL, kind_=None):
        def fl(v):
            return [y for x in v for y in (x if isinstance(x, list) else [x])]
        self.cases.append(dict(group=group, label=label, inp=fl(inp), aux=fl(aux), prm=list(prm), refuse=refuse, name=name, expect=expect, tol=tol,
                               kind=self.kind if kind_ is None else kind_))


ROWS = []


def row(*a):
    r = Row(*a)
    ROWS.append(r)
    return r


def qa(axis, ang):
    n = math.sqrt(sum(x * x for x in axis))
    h = math.sin(ang / 2) / n
    return [math.cos(ang / 2)] + [x * h for x in axis]


def B(h, t, roll=0.0, sel=0):
    return list(h) + list(t) + [roll, float(sel)]


def CH(loc=(0.0, 0.0, 0.0), q=(1.0, 0.0, 0.0, 0.0), s=(1.0, 1.0, 1.0)):
    return list(loc) + list(q) + list(s)


def ev(rot):
    return list(rot) + [0.0]


# 1 rotation conversion --------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ANIM-0056", "ConvertRotationMode", 0,
        "Converting a rotation between modes: a rotation given as a quaternion (w, x, y, z; normalised on input), as Euler angles in one of the six axis orders (the first named axis is rotated about first) or as axis-angle (angle, then axis; a zero axis means no rotation) is converted through the unit quaternion with w not negative (a w of exactly zero keeps its sign) into the requested mode; Euler output has the middle angle within plus or minus a quarter turn and, when its sine is within 1e-9 of plus or minus one, the third angle is set to zero and the first takes the whole rotation; axis-angle output has an angle from 0 to a half turn and, when the vector part is at most 1e-12 long, is the angle 0 about the y axis; a mode outside 0 to 7, a zero quaternion or a value that is not finite is refused",
        "the reference application's own tie-breaks and Euler compatibility with the previous value, the axis-angle sign convention at a half turn, keyed channels and the undo behaviour", "ConvertRotation, RotationToQuat, EulerToQuat, QuatToEuler, CanonicalQuat")
E1 = [0.4, -0.7, 1.1]
for o in range(1, 7):
    r.case(1, "euler order %d to quaternion" % o, inp=E1 + [0.0], prm=[o, 0])
for o in range(1, 7):
    q = o_convert(E1 + [0.0], [], [o, 0])[:4]
    r.case(1, "quaternion to euler order %d" % o, inp=q, prm=[0, o], expect=E1 + [0.0, float(o)])
r.case(1, "axis angle to quaternion", inp=[1.2, 0.0, 3.0, 4.0], prm=[7, 0])
r.case(1, "quaternion to axis angle", inp=qa([1, 2, -2], 2.0), prm=[0, 7], expect=[2.0, 1 / 3, 2 / 3, -2 / 3, 7.0])
r.case(1, "axis angle to euler zyx", inp=[0.9, 1.0, 1.0, 0.0], prm=[7, 6])
r.case(1, "euler yxz to axis angle", inp=[0.3, 0.5, -0.2, 0.0], prm=[3, 7])
r.case(1, "euler xyz to euler zyx", inp=[0.3, 0.5, -0.2, 0.0], prm=[1, 6])
r.case(1, "euler zxy to euler yzx", inp=[-1.0, 0.2, 0.9, 0.0], prm=[5, 4])
r.case(1, "quaternion is normalised", inp=[2.0, 0.0, 0.0, 0.0], prm=[0, 0])
r.case(1, "quaternion with negative w is flipped", inp=[-0.5, 0.5, 0.5, 0.5], prm=[0, 0])
r.case(1, "unnormalised quaternion to euler", inp=[0.0, 3.0, 0.0, 0.0], prm=[0, 2])
r.case(1, "quaternion with four nonzero parts to quaternion", inp=[1.0, 2.0, -3.0, 4.0], prm=[0, 0])
r.case(1, "quaternion with four nonzero parts to euler zxy", inp=[1.0, 2.0, -3.0, 4.0], prm=[0, 5])
r.case(1, "quaternion with four nonzero parts to axis angle", inp=[1.0, 2.0, -3.0, 4.0], prm=[0, 7])
r.case(2, "vector part exactly at the limit is identity", inp=[1.0, 1e-12, 0.0, 0.0], prm=[0, 7])
r.case(2, "w exactly zero keeps its sign", inp=[0.0, -1.0, 0.0, 0.0], prm=[0, 0])
r.case(2, "negative zero w keeps its sign", inp=[-0.0, 0.0, 0.0, -1.0], prm=[0, 0])
r.case(2, "axis angle over a half turn", inp=[4.0, 0.0, 0.0, 1.0], prm=[7, 7])
r.case(2, "axis angle negative angle", inp=[-1.0, 0.0, 0.0, 1.0], prm=[7, 7])
r.case(2, "zero axis is no rotation", inp=[2.5, 0.0, 0.0, 0.0], prm=[7, 0])
r.case(2, "identity to axis angle", inp=[1.0, 0.0, 0.0, 0.0], prm=[0, 7])
r.case(2, "vector part just under the limit is identity", inp=[1.0, 1e-13, 0.0, 0.0], prm=[0, 7])
r.case(2, "vector part just over the limit has an axis", inp=[1.0, 1e-11, 0.0, 0.0], prm=[0, 7])
r.case(2, "full turn about x", inp=[6.283185307179586, 1.0, 0.0, 0.0], prm=[7, 7])
r.case(2, "euler angles beyond a half turn wrap", inp=[4.0, 0.0, -4.0, 0.0], prm=[1, 1])
r.case(2, "euler x y z all large", inp=[3.0, 1.2, -3.0, 0.0], prm=[1, 1])
for o, ang in [(1, PI / 2), (1, -PI / 2), (3, PI / 2), (6, PI / 2), (5, -PI / 2)]:
    e = [0.5, 0.0, 0.2]
    e[ORDERS[o][1]] = ang
    r.case(2, "gimbal order %d middle %+.1f quarter turns" % (o, ang / (PI / 2)), inp=e + [0.0], prm=[o, o])
r.case(2, "quaternion at gimbal to euler xzy", inp=o_convert([0.5, 0.0, 0.2, 0.0], [], [2, 0])[:4], prm=[0, 2], tol=1e-9)
e = [0.5, PI / 2 - 1e-5, 0.2]
r.case(2, "middle angle 1e-5 below a quarter turn collapses", inp=e + [0.0], prm=[1, 1], tol=1e-9)
e = [0.5, PI / 2 - 1e-3, 0.2]
r.case(2, "middle angle 1e-3 below a quarter turn is kept", inp=e + [0.0], prm=[1, 1], expect=e + [0.0, 1.0], tol=1e-9)
for _d, _sg, _o, _w in [(5e-10, 1, 1, "collapses"), (0.9e-9, 1, 1, "collapses"), (1.1e-9, 1, 1, "is kept"), (2e-9, 1, 1, "is kept"), (5e-10, -1, 3, "collapses"), (2e-9, -1, 3, "is kept")]:
    e = [0.5, 0.0, 0.2]
    e[ORDERS[_o][1]] = _sg * math.asin(1 - _d)
    r.case(2, "middle sine %+d * (1 - %.1e) order %d %s" % (_sg, _d, _o, _w), inp=e + [0.0], prm=[_o, _o], tol=1e-9)
r.case(4, "source mode minus one", inp=[1, 0, 0, 0], prm=[-1, 0], refuse=True)
r.case(4, "source mode eight", inp=[1, 0, 0, 0], prm=[8, 0], refuse=True)
r.case(4, "target mode minus one", inp=[1, 0, 0, 0], prm=[0, -1], refuse=True)
r.case(4, "target mode eight", inp=[1, 0, 0, 0], prm=[0, 8], refuse=True)
r.case(4, "zero quaternion", inp=[0, 0, 0, 0], prm=[0, 7], refuse=True)
r.case(4, "quaternion not finite", inp=[1, NAN, 0, 0], prm=[0, 7], refuse=True)
r.case(4, "euler not finite", inp=[0, INF, 0, 0], prm=[1, 0], refuse=True)
r.case(4, "axis angle angle not finite", inp=[NAN, 0, 0, 1], prm=[7, 0], refuse=True)
r.case(4, "axis angle axis not finite", inp=[1, 0, INF, 1], prm=[7, 0], refuse=True)
for _i, _n in enumerate("wxyz"):
    _q = [1.0, 0.5, 0.25, 0.125]
    _q[_i] = INF
    r.case(4, "quaternion %s part infinite" % _n, inp=_q, prm=[0, 0], refuse=True)
for _i, _n in enumerate("xyz"):
    _e = [0.1, 0.2, 0.3, 0.0]
    _e[_i] = INF
    r.case(4, "euler %s angle infinite" % _n, inp=_e, prm=[1, 0], refuse=True)
for _i, _n in enumerate(["angle", "axis x", "axis y", "axis z"]):
    _a = [1.0, 0.5, 0.25, 0.125]
    _a[_i] = INF
    r.case(4, "axis angle %s infinite" % _n, inp=_a, prm=[7, 0], refuse=True)

# 2 calculate roll -------------------------------------------------------------------------------------------------------------------------
SQ = lambda n2: math.sqrt(1 - n2)
r = row("D8-BLENDER-ARMATURE-0005", "CalculateRoll", 1,
        "Recalculating a bone's roll: the roll-0 frame of a bone is the shortest turn taking the y axis to the bone direction (a half turn about z when the direction points straight down, taken when its x and z parts have squared length under 1e-12 and y is negative), the roll turns that frame about the bone direction, and the roll that makes the frame's z axis point along the part of a target vector perpendicular to the bone is returned in radians in the range minus pi to pi; a bone shorter than 1e-9, a target with perpendicular part shorter than 1e-9 or a value that is not finite is refused",
        "the reference application's axis-mode choices (global, active bone, cursor, view), the flip option and the treatment of several selected bones", "CalculateRoll, BoneFrame")
r.case(1, "up bone, target z", inp=[0, 0, 0, 0, 2, 0], prm=[0, 0, 1])
r.case(1, "up bone, target x", inp=[0, 0, 0, 0, 2, 0], prm=[1, 0, 0])
r.case(1, "up bone, target minus x", inp=[0, 0, 0, 0, 2, 0], prm=[-1, 0, 0])
r.case(1, "up bone, target minus z", inp=[0, 0, 0, 0, 2, 0], prm=[0, 0, -1])
r.case(1, "up bone, oblique target", inp=[0, 0, 0, 0, 2, 0], prm=[1, 5, 2])
r.case(1, "bone along x", inp=[1, 1, 1, 4, 1, 1], prm=[0, 0, 1])
r.case(1, "bone along x, target y", inp=[1, 1, 1, 4, 1, 1], prm=[0, 1, 0])
r.case(1, "bone along z", inp=[0, 0, 0, 0, 0, 3], prm=[1, 0, 0])
r.case(1, "oblique bone", inp=[0.5, -1, 2, 1.5, 1, 4], prm=[0, 0, 1])
r.case(1, "oblique bone, other target", inp=[0.5, -1, 2, 1.5, 1, 4], prm=[1, -2, 0.5])
r.case(1, "bone tilted below the horizon", inp=[0, 0, 0, 1, -2, 0.5], prm=[0, 0, 1])
r.case(1, "short bone", inp=[0, 0, 0, 0.001, 0.002, 0.0005], prm=[0.3, 0.2, 0.9])
r.case(2, "straight down, target z", inp=[0, 0, 0, 0, -2, 0], prm=[0, 0, 1])
r.case(2, "straight down, target x", inp=[0, 0, 0, 0, -2, 0], prm=[1, 0, 0])
r.case(2, "just inside the straight-down limit", inp=[0, 0, 0, 5e-7, -SQ(2.5e-13), 0], prm=[0, 0, 1])
r.case(2, "just outside the straight-down limit", inp=[0, 0, 0, 2e-6, -SQ(4e-12), 0], prm=[0, 0, 1])
r.case(2, "just outside the limit, target x", inp=[0, 0, 0, 2e-6, -SQ(4e-12), 0], prm=[1, 0, 0])
r.case(2, "slightly off straight down", inp=[0, 0, 0, 0.001, -1, 0.002], prm=[0, 0, 1])
r.case(2, "bone slightly tilted from straight up", inp=[0, 0, 0, 1e-7, 2, 0], prm=[1, 0, 0])
r.case(2, "just inside the straight-down limit, tilted toward z, target x", inp=[0, 0, 0, 0, -SQ(2.5e-13), 5e-7], prm=[1, 0, 0])
r.case(2, "just outside the straight-down limit, tilted toward z, target x", inp=[0, 0, 0, 0, -SQ(4e-12), 2e-6], prm=[1, 0, 0])
r.case(2, "just inside, tilted toward z, target z", inp=[0, 0, 0, 0, -SQ(2.5e-13), 5e-7], prm=[0, 0, 1])
r.case(2, "just outside, tilted toward z, target z", inp=[0, 0, 0, 0, -SQ(4e-12), 2e-6], prm=[0, 0, 1])
r.case(2, "bone of length exactly 1e-9", inp=[0, 0, 0, 0, 1e-9, 0], prm=[0, 0, 1])
r.case(2, "target perpendicular part exactly 1e-9", inp=[0, 0, 0, 0, 2, 0], prm=[1e-9, 0, 0])
r.case(2, "bone of length 2e-9", inp=[0, 0, 0, 0, 2e-9, 0], prm=[0, 0, 1])
r.case(2, "target perpendicular part 2e-9", inp=[0, 0, 0, 0, 2, 0], prm=[2e-9, 0, 0])
r.case(2, "target perpendicular part minus 2e-9", inp=[0, 0, 0, 0, 2, 0], prm=[0, 0, -2e-9])
r.case(4, "zero length bone", inp=[1, 1, 1, 1, 1, 1], prm=[0, 0, 1], refuse=True)
r.case(4, "bone of length 5e-10", inp=[0, 0, 0, 0, 5e-10, 0], prm=[0, 0, 1], refuse=True)
r.case(4, "target along the bone", inp=[0, 0, 0, 0, 2, 0], prm=[0, 3, 0], refuse=True)
r.case(4, "target perpendicular part 5e-10", inp=[0, 0, 0, 0, 2, 0], prm=[5e-10, 0, 0], refuse=True)
r.case(4, "zero target", inp=[0, 0, 0, 0, 2, 0], prm=[0, 0, 0], refuse=True)
r.case(4, "head not finite", inp=[NAN, 0, 0, 0, 2, 0], prm=[0, 0, 1], refuse=True)
r.case(4, "target not finite", inp=[0, 0, 0, 0, 2, 0], prm=[0, INF, 1], refuse=True)
for _i in range(6):
    _b = [0.0, 0.0, 0.0, 0.5, 2.0, 0.25]
    _b[_i] = INF
    r.case(4, "%s %s infinite" % (["head", "tail"][_i // 3], "xyz"[_i % 3]), inp=_b, prm=[0, 0, 1], refuse=True)
for _i in range(3):
    _t = [0.5, 0.25, 1.0]
    _t[_i] = INF
    r.case(4, "target %s infinite" % "xyz"[_i], inp=[0, 0, 0, 0, 2, 0], prm=_t, refuse=True)

# 3 roll clear -----------------------------------------------------------------------------------------------------------------------------
BR = [B([0, 0, 0], [0, 1, 0], 0.5, 1), B([1, 0, 0], [1, 2, 0], -1.0, 0), B([0, 1, 1], [2, 1, 1], 2.0, 1)]
r = row("D8-BLENDER-ARMATURE-0035", "ClearRoll", 2,
        "Clearing bone roll: every selected bone's roll is set to the given angle brought into the range minus pi (excluded) to pi (included), all heads, tails and unselected bones are unchanged; an angle that is not finite is refused",
        "the choice of the roll about the world axes in the reference application, the handling of the bone's children and its undo behaviour", "ClearRoll")
r.case(1, "to zero", inp=BR, prm=[0.0])
r.case(1, "to half", inp=BR, prm=[0.5])
r.case(1, "to minus one", inp=BR, prm=[-1.0])
r.case(1, "seven wraps by a full turn", inp=BR, prm=[7.0])
r.case(1, "minus four wraps up", inp=BR, prm=[-4.0])
r.case(2, "exactly pi stays", inp=BR, prm=[PI])
r.case(2, "exactly minus pi becomes pi", inp=BR, prm=[-PI])
r.case(2, "just over pi", inp=BR, prm=[PI + 1e-9])
r.case(2, "just under pi", inp=BR, prm=[PI - 1e-9])
r.case(2, "just over minus pi", inp=BR, prm=[-PI + 1e-9])
r.case(2, "none selected", inp=[BR[1]], prm=[0.3])
r.case(2, "no bones", inp=[], prm=[0.3])
r.case(4, "angle infinite", inp=BR, prm=[INF], refuse=True)
r.case(4, "angle not a number", inp=BR, prm=[NAN], refuse=True)

# 4 subdivide ------------------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ARMATURE-0047", "SubdivideBone", 3,
        "Subdividing a bone: a bone cut n times becomes n + 1 bones of equal length lying end to end between the original head and tail, in order from head to tail, each keeping the original roll and selection; fewer than one cut or a value that is not finite is refused",
        "the number of cuts taken from the operator property, children and parent links of the new bones, bone properties other than roll and the undo behaviour", "SubdivideBone")
r.case(1, "one cut", inp=B([0, 0, 0], [0, 4, 0], 0.5, 1), prm=[1])
r.case(1, "two cuts", inp=B([1, 2, 3], [4, 8, -3], 0.0, 1), prm=[2])
r.case(1, "four cuts keeps roll", inp=B([-1, 0, 2], [3, 1, 2.5], -1.25, 0), prm=[4])
r.case(1, "nine cuts", inp=B([0, 0, 0], [1, 1, 1], 2.0, 1), prm=[9])
r.case(2, "negative direction", inp=B([5, 5, 5], [-5, -5, -5], 0.1, 1), prm=[3])
r.case(2, "short bone", inp=B([0, 0, 0], [0.003, 0, 0], 0.0, 0), prm=[2])
r.case(4, "zero cuts", inp=B([0, 0, 0], [0, 4, 0]), prm=[0], refuse=True)
r.case(4, "negative cuts", inp=B([0, 0, 0], [0, 4, 0]), prm=[-2], refuse=True)
r.case(4, "head not finite", inp=B([NAN, 0, 0], [0, 4, 0]), prm=[2], refuse=True)
r.case(4, "roll not finite", inp=B([0, 0, 0], [0, 4, 0], INF), prm=[2], refuse=True)
for _i in range(6):
    _b = [0.0, 0.0, 0.0, 0.5, 2.0, 0.25]
    _b[_i] = INF
    r.case(4, "%s %s infinite" % (["head", "tail"][_i // 3], "xyz"[_i % 3]), inp=_b + [0.0, 0.0], prm=[2], refuse=True)

# 5 switch direction -----------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ARMATURE-0048", "SwitchDirection", 4,
        "Switching a bone's direction: head and tail exchange places and the roll becomes the roll that makes the new frame's x axis equal the old frame's x axis (so the new z axis is the old one reversed), the selection is kept; a bone shorter than 1e-9 or a value that is not finite is refused",
        "bone connections and parent links, the other bones of the chain and the undo behaviour of the reference application", "SwitchDirection, CalculateRoll, BoneFrame")
r.case(1, "up bone", inp=B([0, 0, 0], [0, 2, 0], 0.0, 1))
r.case(1, "up bone with roll", inp=B([0, 0, 0], [0, 2, 0], 0.7, 1))
r.case(1, "along x", inp=B([1, 1, 1], [4, 1, 1], -0.4, 0))
r.case(1, "oblique", inp=B([0.5, -1, 2], [1.5, 1, 4], 1.1, 1))
r.case(1, "oblique with large roll", inp=B([0.5, -1, 2], [1.5, 1, 4], -2.8, 0))
r.case(2, "pointing down", inp=B([0, 3, 0], [0, 1, 0], 0.3, 1))
r.case(2, "nearly down, outside the limit", inp=B([0, 0, 0], [2e-6, -SQ(4e-12), 0], 0.3, 1))
r.case(4, "zero length", inp=B([1, 1, 1], [1, 1, 1]), refuse=True)
r.case(4, "roll not finite", inp=B([0, 0, 0], [0, 2, 0], NAN), refuse=True)

# 6 symmetrize -----------------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ARMATURE-0049", "SymmetrizeBone", 5,
        "Symmetrizing a bone across the plane x = 0: the head and tail keep y and z and change the sign of x, and the roll becomes the roll that makes the new frame's z axis the mirror image (x sign changed) of the old frame's z axis; the selection is kept; a bone shorter than 1e-9 or a value that is not finite is refused",
        "naming of the mirrored bones, the choice of axis and direction, merging with existing bones, constraints and the undo behaviour of the reference application", "SymmetrizeBone, CalculateRoll, BoneFrame")
r.case(1, "off-centre up bone", inp=B([1, 0, 0], [1, 2, 0], 0.6, 1))
r.case(1, "centre bone keeps position, negates roll", inp=B([0, 0, 0], [0, 2, 0], 0.9, 1))
r.case(1, "oblique bone", inp=B([0.5, -1, 2], [1.5, 1, 4], 1.1, 0))
r.case(1, "negative side", inp=B([-2, 1, 0], [-3, 2, 1], -0.5, 1))
r.case(1, "along x", inp=B([1, 1, 1], [4, 1, 1], 0.4, 1))
r.case(2, "pointing down", inp=B([2, 3, 0], [2, 1, 0], 0.3, 1))
r.case(2, "crossing the plane", inp=B([-1, 0, 0], [2, 1, 3], 2.5, 0))
r.case(4, "zero length", inp=B([1, 1, 1], [1, 1, 1]), refuse=True)
r.case(4, "tail not finite", inp=B([0, 0, 0], [INF, 2, 0]), refuse=True)

# 7/8 auto side names ----------------------------------------------------------------------------------------------------------------------
def side_cases(r):
    r.case(1, "left of the centre", name="Arm", prm=[0.5])
    r.case(1, "right of the centre", name="Arm", prm=[-0.5])
    r.case(1, "name with a dot", name="spine.upper", prm=[2.0])
    r.case(1, "left suffix replaced when on the right", name="Arm.L", prm=[-0.5])
    r.case(1, "right suffix replaced when on the left", name="Arm.R", prm=[0.5])
    r.case(1, "left suffix kept when on the left", name="Arm.L", prm=[0.5])
    r.case(2, "exactly on the centre", name="Spine", prm=[0.0])
    r.case(2, "centre keeps an existing suffix", name="Spine.L", prm=[0.0])
    r.case(2, "at the limit on the left is centre", name="Arm", prm=[1e-6])
    r.case(2, "at the limit on the right is centre", name="Arm", prm=[-1e-6])
    r.case(2, "just past the limit on the left", name="Arm", prm=[1.1e-6])
    r.case(2, "just past the limit on the right", name="Arm", prm=[-1.1e-6])
    r.case(2, "name that is only a suffix keeps it", name=".L", prm=[0.5])
    r.case(2, "three character name with suffix", name="A.R", prm=[0.5])
    r.case(2, "lower case suffix is not a side", name="Arm.l", prm=[0.5])
    r.case(2, "suffix inside the name is not a side", name="Arm.L.001", prm=[0.5])
    r.case(4, "empty name", name="", prm=[0.5], refuse=True)
    r.case(4, "position not finite", name="Arm", prm=[NAN], refuse=True)
    r.case(4, "position infinite", name="Arm", prm=[INF], refuse=True)


r = row("D8-BLENDER-ARMATURE-0003", "AutoSideNamesArmature", 6,
        "Naming bones by side in armature editing: a bone whose head x is more than 1e-6 gets the suffix .L, one whose head x is less than minus 1e-6 gets .R (a name already ending in .L or .R, with at least one more character before it, loses that ending first), and a bone within 1e-6 of the centre keeps its name unchanged; an empty name or a position that is not finite is refused",
        "the choice of axis, the other side words and number groups the reference application understands, names that would collide and its undo behaviour", "AutoSideName")
side_cases(r)
r = row("D8-BLENDER-POSE-0002", "AutoSideNamesPose", 6,
        "Naming pose bones by side: a bone whose head x is more than 1e-6 gets the suffix .L, one whose head x is less than minus 1e-6 gets .R (a name already ending in .L or .R, with at least one more character before it, loses that ending first), and a bone within 1e-6 of the centre keeps its name unchanged; an empty name or a position that is not finite is refused",
        "the choice of axis, the other side words and number groups the reference application understands, renaming of animation channels and its undo behaviour", "AutoSideName")
side_cases(r)

# 9 connect --------------------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ARMATURE-0033", "ParentSetConnect", 7,
        "Making a parent with the connected option: the child's head moves to the parent's tail while its tail, roll and selection stay, and without the option the child is unchanged; a connection that would leave the child shorter than 1e-9 or a value that is not finite is refused",
        "the parent link itself, the keep-offset variants, the effect on the child's children and the undo behaviour of the reference application", "ConnectChild")
P0 = B([0, 0, 0], [1, 2, 3], 0.0, 0)
r.case(1, "connected", inp=B([5, 5, 5], [3, 3, 0], 0.7, 1), aux=P0, prm=[1])
r.case(1, "not connected", inp=B([5, 5, 5], [3, 3, 0], 0.7, 1), aux=P0, prm=[0])
r.case(1, "connected, already touching", inp=B([1, 2, 3], [4, 4, 4], -0.2, 0), aux=P0, prm=[1])
r.case(2, "not connected, would be degenerate", inp=B([5, 5, 5], [1, 2, 3], 0.7, 1), aux=P0, prm=[0])
r.case(2, "connected, tail 2e-9 from the parent tail", inp=B([5, 5, 5], [1, 2, 3 + 2e-9], 0.7, 1), aux=P0, prm=[1])
r.case(4, "connected, tail on the parent tail", inp=B([5, 5, 5], [1, 2, 3], 0.7, 1), aux=P0, prm=[1], refuse=True)
r.case(4, "connected, tail 5e-10 from the parent tail", inp=B([5, 5, 5], [1, 2, 3 + 5e-10], 0.7, 1), aux=P0, prm=[1], refuse=True)
r.case(2, "connected, tail exactly 1e-9 from the parent tail", inp=B([5, 5, 5], [1e-9, 0, 0], 0.2, 0), aux=B([0, 0, 0], [0, 0, 0], 0.0, 0), prm=[1])
for _i in range(6):
    _b = [1.0, 1.0, 1.0, 3.0, 3.0, 0.0]
    _b[_i] = INF
    r.case(4, "child %s %s infinite" % (["head", "tail"][_i // 3], "xyz"[_i % 3]), inp=_b + [0.0, 0.0], aux=P0, prm=[0], refuse=True)
for _i in range(3):
    _p = [1.0, 2.0, 3.0]
    _p[_i] = INF
    r.case(4, "parent tail %s infinite" % "xyz"[_i], inp=B([5, 5, 5], [3, 3, 0]), aux=[0, 0, 0] + _p + [0.0, 0.0], prm=[0], refuse=True)
r.case(4, "child not finite", inp=B([NAN, 5, 5], [3, 3, 0]), aux=P0, prm=[0], refuse=True)
r.case(4, "parent tail not finite", inp=B([5, 5, 5], [3, 3, 0]), aux=B([0, 0, 0], [INF, 2, 3]), prm=[1], refuse=True)

# 10 fill ----------------------------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-ARMATURE-0028", "FillBetweenJoints", 8,
        "Filling between two joints: a new selected bone with roll 0 runs from the first joint (head) to the second (tail); joints closer than 1e-9 or not finite are refused",
        "the choice of the two joints from the selection, the parent of the new bone and the undo behaviour of the reference application", "FillBetween")
r.case(1, "two joints", inp=[0, 0, 0, 0, 3, 0])
r.case(1, "negative coordinates", inp=[-1, -2, -3, 4, 5, 6])
r.case(1, "order matters", inp=[0, 3, 0, 0, 0, 0])
r.case(2, "joints 2e-9 apart", inp=[1, 1, 1, 1, 1, 1 + 2e-9])
r.case(4, "same joint", inp=[1, 1, 1, 1, 1, 1], refuse=True)
r.case(4, "joints 5e-10 apart", inp=[1, 1, 1, 1 + 5e-10, 1, 1], refuse=True)
r.case(4, "joint not finite", inp=[1, 1, NAN, 2, 2, 2], refuse=True)
r.case(2, "joints exactly 1e-9 apart", inp=[0, 0, 0, 1e-9, 0, 0])
for _i in range(6):
    _j = [0.0, 0.0, 0.0, 1.0, 2.0, 3.0]
    _j[_i] = INF
    r.case(4, "joint %s %s infinite" % (["first", "second"][_i // 3], "xyz"[_i % 3]), inp=_j, refuse=True)

# 11 pose clear ----------------------------------------------------------------------------------------------------------------------------
PQ = qa([1, 1, 0], 1.0)
PB = lambda sel, loc=(1, 2, 3), s=(2, 3, 4): CH(loc, PQ, s) + [float(sel)]
r = row("D8-BLENDER-POSE-0049", "ClearPoseTransforms", 9,
        "Clearing pose transforms: every selected pose bone returns to location (0,0,0), quaternion (1,0,0,0) and scale (1,1,1) and unselected bones keep all their values and the order of bones",
        "euler and axis-angle rotation channels, locked channels, custom properties and the undo behaviour of the reference application", "ClearPoseTransforms")
r.case(1, "one selected", inp=PB(1))
r.case(1, "mixed", inp=PB(1) + PB(0, (5, 6, 7), (0.5, 0.5, 0.5)) + PB(1, (-1, 0, 0), (1, 2, 1)))
r.case(1, "none selected", inp=PB(0) + PB(0, (4, 4, 4)))
r.case(2, "already at rest", inp=REST + [1.0])
r.case(2, "no bones", inp=[])

# 12.. pose slides -------------------------------------------------------------------------------------------------------------------------
CA = CH((1, 2, 3), qa([0, 0, 1], 0.4), (1, 2, 1))
CB = CH((3, -2, 1), qa([0, 0, 1], 1.4), (3, 1, 0.5))
CX = CH((0.5, 0.5, 0.5), qa([1, 0, 0], 2.0), (1, 1, 1))
CY = CH((2, 0, -1), qa([1, 1, 0], -1.2), (0.5, 2, 1.5))
CNEG = CH((0, 0, 0), [-x for x in qa([0, 0, 1], 0.4)], (1, 1, 1))
r = row("D8-BLENDER-POSE-0005", "PoseBreakdownBlend", 10,
        "Breaking down a pose between two poses at a factor from 0 to 1: location and scale are interpolated linearly and the rotation quaternion (normalised first) along the shorter great-circle arc, factor 0 giving the first pose and 1 the second; a factor outside 0 to 1, a zero quaternion or a value that is not finite is refused",
        "the pose bones and frames the reference application chooses neighbours from, euler rotation modes, locked channels and its undo behaviour", "PoseBreakdown, Mix, Slerp, CleanChannels, Unit01")
r.case(1, "half way", inp=CA, aux=CB, prm=[0.5])
r.case(1, "quarter", inp=CA, aux=CB, prm=[0.25])
r.case(1, "different rotation axes", inp=CX, aux=CY, prm=[0.3])
r.case(1, "three quarters with scale change", inp=CY, aux=CA, prm=[0.75])
r.case(1, "unnormalised quaternions", inp=CH((0, 0, 0), [2, 0, 0, 0]), aux=CH((0, 0, 0), [0, 0, 3, 0]), prm=[0.5])
CW = CH((1, 1, 1), qa([0.3, 1, 0.8], 0.8), (1, 1, 1))
CV = CH((0, 2, 0), qa([-0.2, 1, 0.5], 1.9), (1, 2, 1))
r.case(1, "rotation axes with y parts on both sides", inp=CW, aux=CV, prm=[0.35])
r.case(2, "factor zero is the first", inp=CA, aux=CB, prm=[0.0])
r.case(2, "factor one is the second", inp=CA, aux=CB, prm=[1.0])
r.case(2, "opposite sign quaternion takes the short way", inp=CA, aux=CNEG, prm=[0.5])
r.case(2, "opposite sign quaternion, other end", inp=CNEG, aux=CB, prm=[0.4])
r.case(2, "identical rotations", inp=CA, aux=CA, prm=[0.5])
r.case(4, "factor below zero", inp=CA, aux=CB, prm=[-0.01], refuse=True)
r.case(4, "factor above one", inp=CA, aux=CB, prm=[1.01], refuse=True)
r.case(4, "factor not a number", inp=CA, aux=CB, prm=[NAN], refuse=True)
r.case(4, "zero quaternion", inp=CH((0, 0, 0), [0, 0, 0, 0]), aux=CB, prm=[0.5], refuse=True)
r.case(4, "location not finite", inp=CH((NAN, 0, 0)), aux=CB, prm=[0.5], refuse=True)
r.case(4, "second scale not finite", inp=CA, aux=CH((0, 0, 0), s=(1, INF, 1)), prm=[0.5], refuse=True)

r = row("D8-BLENDER-POSE-0004", "BlendWithRestPose", 11,
        "Blending a pose toward the rest pose at a factor from 0 to 1: location moves linearly to (0,0,0), scale to (1,1,1) and the rotation (normalised first) along the shorter arc to the identity quaternion, factor 0 leaving the pose and 1 giving the rest pose; a factor outside 0 to 1 or an unusable channel value is refused",
        "the choice of bones, euler rotation modes, keyed values and the undo behaviour of the reference application", "BlendWithRest, Mix, Slerp")
r.case(1, "half way", inp=CA, prm=[0.5])
r.case(1, "quarter", inp=CY, prm=[0.25])
r.case(1, "three quarters", inp=CX, prm=[0.75])
r.case(2, "factor zero keeps the pose", inp=CA, prm=[0.0])
r.case(2, "factor one is the rest pose", inp=CA, prm=[1.0])
r.case(2, "negative-sign quaternion", inp=CH((1, 1, 1), [-0.9, 0.1, 0.2, 0.3]), prm=[0.5])
r.case(2, "already at rest", inp=REST, prm=[0.6])
r.case(4, "factor below zero", inp=CA, prm=[-0.5], refuse=True)
r.case(4, "factor above one", inp=CA, prm=[1.5], refuse=True)
r.case(4, "zero quaternion", inp=CH((0, 0, 0), [0, 0, 0, 0]), prm=[0.5], refuse=True)

PN = CA + CB
r = row("D8-BLENDER-POSE-0003", "BlendToNeighborPose", 12,
        "Blending a pose toward a neighbouring pose with a factor from minus 1 to 1: a negative factor blends toward the previous pose by its size, a positive one toward the next pose, zero leaves the pose; location and scale are interpolated linearly and the rotation (normalised first) along the shorter arc; a factor outside minus 1 to 1 or an unusable channel value is refused",
        "finding the neighbouring poses from keys, the choice of bones, euler rotation modes and the undo behaviour of the reference application", "BlendToNeighbor, Mix, Slerp, CleanChannels")
r.case(1, "toward the next", inp=CX, aux=PN, prm=[0.5])
r.case(1, "toward the previous", inp=CX, aux=PN, prm=[-0.5])
r.case(1, "small positive", inp=CY, aux=PN, prm=[0.1])
r.case(1, "small negative", inp=CY, aux=PN, prm=[-0.2])
r.case(2, "factor one is the next", inp=CX, aux=PN, prm=[1.0])
r.case(2, "factor minus one is the previous", inp=CX, aux=PN, prm=[-1.0])
r.case(2, "factor zero leaves the pose", inp=CX, aux=PN, prm=[0.0])
r.case(2, "zero ignores unusable neighbours", inp=CX, aux=CH((0, 0, 0), [0, 0, 0, 0]) + CH((0, 0, 0), [0, 0, 0, 0]), prm=[0.0])
r.case(2, "zero with usable neighbours", inp=CX, aux=PN, prm=[-0.0])
r.case(4, "factor above one", inp=CX, aux=PN, prm=[1.01], refuse=True)
r.case(4, "factor below minus one", inp=CX, aux=PN, prm=[-1.01], refuse=True)
r.case(4, "factor not a number", inp=CX, aux=PN, prm=[NAN], refuse=True)
r.case(4, "toward an unusable next", inp=CX, aux=CA + CH((0, 0, 0), [0, 0, 0, 0]), prm=[0.5], refuse=True)
r.case(4, "toward an unusable previous", inp=CX, aux=CH((0, 0, 0), [0, 0, 0, 0]) + CB, prm=[-0.5], refuse=True)

slide_rest = "the choice of neighbouring keys, euler rotation modes, locked channels and the undo behaviour of the reference application"
r = row("D8-BLENDER-POSE-0022", "PushPoseFromBreakdown", 13,
        "Pushing a pose away from the breakdown of its neighbours: the breakdown is the interpolation of the previous and next poses at the fraction (current frame - previous frame) / (next frame - previous frame), and the result moves from it through the current pose and on by the factor (0 to 1): location and scale are breakdown + (current - breakdown) * (1 + factor), the rotation continues along the great circle from the breakdown through the current rotation by the same ratio; the current frame must lie from the previous to the next frame inclusive, the previous before the next, and the factor within 0 to 1",
        slide_rest, "PushPose, Reference, Mix, Slerp, Unit01")
for rr, fn in [(r, 13)]:
    rr.case(1, "mid frame, factor half", inp=CX, aux=PN, prm=[0, 5, 10, 0.5])
    rr.case(1, "quarter frame, factor one", inp=CX, aux=PN, prm=[10, 12.5, 20, 1.0])
    rr.case(1, "factor zero is the current pose", inp=CY, aux=PN, prm=[0, 3, 10, 0.0])
    rr.case(1, "uneven frames", inp=CY, aux=CX + CB, prm=[2, 3, 8, 0.3])
    rr.case(2, "current frame on the previous", inp=CX, aux=PN, prm=[4, 4, 9, 0.5])
    rr.case(2, "current frame on the next", inp=CX, aux=PN, prm=[4, 9, 9, 0.5])
    rr.case(2, "opposite-sign current quaternion", inp=CNEG, aux=PN, prm=[0, 5, 10, 0.5])
    rr.case(2, "current equals the breakdown", inp=CH((2, 0, 1), qa([0, 0, 1], 0.9), (2, 1.5, 0.75)), aux=PN, prm=[0, 5, 10, 0.7])
    rr.case(4, "current frame before the previous", inp=CX, aux=PN, prm=[4, 3.9, 9, 0.5], refuse=True)
    rr.case(4, "current frame after the next", inp=CX, aux=PN, prm=[4, 9.1, 9, 0.5], refuse=True)
    rr.case(4, "previous not before next", inp=CX, aux=PN, prm=[4, 4, 4, 0.5], refuse=True)
    rr.case(4, "factor above one", inp=CX, aux=PN, prm=[0, 5, 10, 1.01], refuse=True)
    rr.case(4, "factor below zero", inp=CX, aux=PN, prm=[0, 5, 10, -0.01], refuse=True)
    rr.case(4, "frame not finite", inp=CX, aux=PN, prm=[0, NAN, 10, 0.5], refuse=True)
    rr.case(4, "neighbour quaternion zero", inp=CX, aux=CA + CH((0, 0, 0), [0, 0, 0, 0]), prm=[0, 5, 10, 0.5], refuse=True)

r = row("D8-BLENDER-POSE-0024", "RelaxPoseToBreakdown", 14,
        "Relaxing a pose toward the breakdown of its neighbours: the breakdown is the interpolation of the previous and next poses at the fraction (current frame - previous frame) / (next frame - previous frame), and the result is the interpolation from the current pose to it by the factor (0 to 1) (linear for location and scale, the shorter arc for the rotation); the current frame must lie from the previous to the next frame inclusive, the previous before the next, and the factor within 0 to 1",
        slide_rest, "RelaxPose, Reference, Mix, Slerp, Unit01")
r.case(1, "mid frame, factor half", inp=CX, aux=PN, prm=[0, 5, 10, 0.5])
r.case(1, "quarter frame, factor one gives the breakdown", inp=CX, aux=PN, prm=[10, 12.5, 20, 1.0])
r.case(1, "factor zero is the current pose", inp=CY, aux=PN, prm=[0, 3, 10, 0.0])
r.case(1, "uneven frames", inp=CY, aux=CX + CB, prm=[2, 3, 8, 0.3])
r.case(2, "current frame on the previous", inp=CX, aux=PN, prm=[4, 4, 9, 0.5])
r.case(2, "current frame on the next", inp=CX, aux=PN, prm=[4, 9, 9, 0.5])
r.case(2, "opposite-sign current quaternion", inp=CNEG, aux=PN, prm=[0, 5, 10, 0.5])
r.case(4, "current frame before the previous", inp=CX, aux=PN, prm=[4, 3.9, 9, 0.5], refuse=True)
r.case(4, "current frame after the next", inp=CX, aux=PN, prm=[4, 9.1, 9, 0.5], refuse=True)
r.case(4, "previous not before next", inp=CX, aux=PN, prm=[4, 4, 4, 0.5], refuse=True)
r.case(4, "next before previous", inp=CX, aux=PN, prm=[9, 5, 4, 0.5], refuse=True)
r.case(4, "factor above one", inp=CX, aux=PN, prm=[0, 5, 10, 1.01], refuse=True)
r.case(4, "factor below zero", inp=CX, aux=PN, prm=[0, 5, 10, -0.01], refuse=True)
r.case(4, "frame not finite", inp=CX, aux=PN, prm=[0, 5, INF, 0.5], refuse=True)
r.case(4, "current quaternion zero", inp=CH((0, 0, 0), [0, 0, 0, 0]), aux=PN, prm=[0, 5, 10, 0.5], refuse=True)

# 15 FK and visual transform ---------------------------------------------------------------------------------------------------------------
RB = [0, 0, 0, 0, 2, 0, 0.0, -1,   0, 2, 0, 1, 3, 1, 0.5, 0,   1, 3, 1, 1, 3, 4, 0.0, 1]
CHN = CH((0.5, 0, 0), qa([0, 1, 0], 0.4), (1, 1, 1)) + CH((0, 0.3, 0), qa([1, 0, 0], 0.9), (2, 1, 1)) + CH((0.2, 0.2, 0.2), qa([1, 1, 1], 1.1), (1, 0.5, 2))
RBD = [0, 0, 0, 0, -2, 0, 0.3, -1,   0, -2, 0, 1, -3, 1, 0.5, 0]
CHD = CH((0.1, 0.2, 0.3), qa([0, 0, 1], 0.7), (1, 1, 1)) + CH((0, 0, 0.5), qa([1, 0, 0], 0.2), (1.5, 1, 1))
r = row("D8-BLENDER-POSE-0051", "ApplyVisualTransform", 15,
        "Chain evaluation and applying a visual transform: a bone's rest matrix has the bone frame (see D8-BLENDER-ARMATURE-0005) as rotation and the head as translation, its local pose matrix is translation * rotation * scale from its channels, and the pose matrix is parent pose matrix * inverse(parent rest) * rest * local (no parent: rest * local); applying a desired pose matrix returns the location, normalised w-not-negative quaternion (for a half turn about the x, y or z axis, the unit vector of that axis) and scale channels whose pose matrix is the desired one given the parent's channels; parents must come before children and the index must exist; a desired matrix whose axes are of length under 1e-12, not perpendicular within 1e-6 (as cosines), that mirrors, or that is not finite (in any of its sixteen numbers) is refused; the last row of the desired matrix is not examined",
        "constraints and driven channels that make the visual transform differ from the channels, euler and axis-angle rotation modes, locked channels and the undo behaviour of the reference application",
        "ApplyVisualTransform, PoseMatrix, ChainBase, CheckChain, RestMatrix, LocalMatrix, InvertAffine, Mul4, BoneFrame, CanonicalQuat")
for idx in (0, 1, 2):
    r.case(1, "pose matrix of bone %d" % idx, inp=RB, aux=CHN, prm=[idx], kind_=21)
r.case(1, "pose matrix, parent pointing down", inp=RBD, aux=CHD, prm=[1], kind_=21)
RGEN = [0.3, 0.1, 0.2, 1.1, 2.4, -0.7, 0.4, -1,   1.1, 2.4, -0.7, 2.0, 3.0, 1.0, -0.9, 0]
CGEN = CH((0.4, -0.5, 0.6), qa([1, 2, 3], 0.9), (2, 3, 0.5)) + CH((-0.3, 0.2, 0.7), qa([-2, 1, 0.5], 1.7), (0.5, 4, 3))
r.case(1, "pose matrix with general rotations and scales, bone 0", inp=RGEN, aux=CGEN, prm=[0], kind_=21)
r.case(1, "pose matrix with general rotations and scales, bone 1", inp=RGEN, aux=CGEN, prm=[1], kind_=21)
r.case(2, "pose matrix of the rest pose", inp=RB, aux=REST * 3, prm=[2], kind_=21)
r.case(2, "pose matrix with a single bone", inp=RB[0:8], aux=CHN[0:10], prm=[0], kind_=21)
r.case(4, "bone index past the end", inp=RB, aux=CHN, prm=[3], refuse=True, kind_=21)
r.case(4, "channel count differs", inp=RB, aux=CHN[0:20], prm=[0], refuse=True, kind_=21)
r.case(4, "parent after child", inp=[0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -1], aux=REST * 2, prm=[0], refuse=True, kind_=21)
for _i in range(7):
    _r = [0.0, 0.0, 0.0, 0.0, 2.0, 0.5, 0.25, -1]
    _r[_i] = INF
    r.case(4, "rest %s infinite" % ["head x", "head y", "head z", "tail x", "tail y", "tail z", "roll"][_i], inp=_r, aux=REST, prm=[0], refuse=True, kind_=21)
r.case(4, "parent is itself", inp=[0, 0, 0, 0, 1, 0, 0, 0], aux=REST, prm=[0], refuse=True, kind_=21)
r.case(4, "parent below minus one", inp=[0, 0, 0, 0, 1, 0, 0, -2], aux=REST, prm=[0], refuse=True, kind_=21)
r.case(4, "zero quaternion channel", inp=RB[0:8], aux=CH((0, 0, 0), [0, 0, 0, 0]), prm=[0], refuse=True, kind_=21)


def visual(idx, rest, pose, want, label, group=1, refuse=False, **kw):
    """the desired matrix is built from the wanted channels (oracle), so the expected channels are known without inverting anything"""
    rs, ps = split_rest(rest), split_pose(pose)
    ps2 = [list(p) for p in ps]
    ps2[idx] = list(want)
    w = fk_world(rs, ps2, idx)[idx]
    wv = [x for rw in w for x in rw]
    exp = want[0:3] + canon(want[3:7]) + want[7:10]
    if refuse:
        r.case(4, label, inp=rest, aux=pose, prm=[float(idx)] + wv, refuse=True, **kw)
    else:
        r.case(group, label, inp=rest, aux=pose, prm=[float(idx)] + wv, expect=exp, **kw)


visual(0, RB, CHN, CH((1, -2, 0.5), qa([0, 0, 1], 0.5), (1, 1, 1)), "root bone from its matrix")
visual(1, RB, CHN, CH((0.3, 0.1, -0.4), qa([1, 2, 3], 0.8), (1.5, 0.5, 2)), "child bone with scale")
visual(2, RB, CHN, CH((-1, 2, 3), qa([-1, 0.5, 2], 2.4), (0.3, 3, 1)), "grandchild bone")
visual(1, RBD, CHD, CH((0.2, 0, 0), qa([0, 1, 0], 1.3), (1, 2, 1)), "bone under a parent pointing down")
visual(0, RB, CHN, CH((0, 0, 0), qa([1, 0, 0], 3.0), (1, 1, 1)), "half turn about x uses the x branch", group=2)
visual(0, RB, CHN, CH((0, 0, 0), qa([0, 1, 0], 3.0), (1, 1, 1)), "half turn about y uses the y branch", group=2)
visual(0, RB, CHN, CH((0, 0, 0), qa([0, 0, 1], 3.0), (1, 1, 1)), "half turn about z uses the z branch", group=2)
visual(0, RB, CHN, CH((0, 0, 0), qa([1, 1, 0], -2.9), (1, 1, 1)), "negative-angle rotation gives w not negative", group=2)
visual(0, RB, CHN, REST, "rest pose matrix", group=2)
visual(0, RB, CHN, CH((0, 0, 0), qa([0, 0, 1], 0.3), (1e-11, 1, 1)), "scale 1e-11 is not zero", group=2)
for _ax, _an in [([1, 0.2, 0.1], 3.0), ([0.2, 1, 0.1], 2.8), ([0.1, 0.2, 1], 3.1), ([1, 1, 0.3], 2.9), ([0.3, 1, 1], 2.7), ([1, 0.3, 1], 2.6), ([-1, 0.4, 0.2], 2.95),
                 ([0.2, -1, 0.3], 2.85), ([0.3, 0.4, -1], 3.05)]:
    visual(0, RB, CHN, CH((0.1, 0.2, 0.3), qa(_ax, _an), (1.5, 0.7, 2.5)), "rotation of %.2f about %s" % (_an, _ax), group=2)
for _sc in [(-1, 1, 1), (1, -1, 1), (1, 1, -1)]:
    visual(0, RB, CHN, CH((0, 0, 0), qa([1, 2, 3], 0.9), _sc), "mirrored along %s" % (_sc,), refuse=True)
_pz = CH((0.5, 0, 0), qa([0, 1, 0], 0.4), (0, 1, 1)) + CHN[10:]
visual(1, RB, _pz, CH((0, 0, 0), qa([1, 2, 3], 0.9), (1, 1, 1)), "zero scale on the parent", refuse=True)
_zq = CHN[0:10] + CH((0, 0, 0), [0, 0, 0, 0]) + CHN[20:30]
visual(1, RB, _zq, CH((0.3, 0.1, -0.4), qa([1, 2, 3], 0.8), (1.5, 0.5, 2)), "current channels of the bone itself are not used", group=2)
visual(0, RB[0:8], REST, CH((0, 0, 0), (1.0, 0.0, 0.0, 0.0), (1e-12, 1, 1)), "scale exactly 1e-12 is not zero", group=2)
def explicit(label, mat, group, exp=None):
    """a desired matrix given directly (axes as columns of mat, no translation) on a one-bone rest chain at identity"""
    wv = [mat[0][0], mat[0][1], mat[0][2], 0.0, mat[1][0], mat[1][1], mat[1][2], 0.0, mat[2][0], mat[2][1], mat[2][2], 0.0, 0.0, 0.0, 0.0, 1.0]
    if exp is None:
        r.case(4, label, inp=RB[0:8], aux=REST, prm=[0.0] + wv, refuse=True)
    else:
        r.case(group, label, inp=RB[0:8], aux=REST, prm=[0.0] + wv, expect=exp)


explicit("cyclic permutation is a third of a turn", [[0, 0, 1], [1, 0, 0], [0, 1, 0]], 2, [0, 0, 0, 0.5, 0.5, 0.5, 0.5, 1, 1, 1])
explicit("inverse cyclic permutation", [[0, 1, 0], [0, 0, 1], [1, 0, 0]], 2, [0, 0, 0, 0.5, -0.5, -0.5, -0.5, 1, 1, 1])
explicit("half turn about x", [[1, 0, 0], [0, -1, 0], [0, 0, -1]], 2, [0, 0, 0, 0, 1, 0, 0, 1, 1, 1])
explicit("half turn about y", [[-1, 0, 0], [0, 1, 0], [0, 0, -1]], 2, [0, 0, 0, 0, 0, 1, 0, 1, 1, 1])
explicit("half turn about z", [[-1, 0, 0], [0, -1, 0], [0, 0, 1]], 2, [0, 0, 0, 0, 0, 0, 1, 1, 1, 1])
explicit("swap of x and y mirrors", [[0, 1, 0], [1, 0, 0], [0, 0, 1]], 4)
explicit("swap of y and z mirrors", [[1, 0, 0], [0, 0, 1], [0, 1, 0]], 4)
explicit("swap of x and z mirrors", [[0, 0, 1], [0, 1, 0], [1, 0, 0]], 4)
explicit("all axes reversed mirrors", [[-1, 0, 0], [0, -1, 0], [0, 0, -1]], 4)
explicit("one axis reversed mirrors", [[1, 0, 0], [0, 1, 0], [0, 0, -1]], 4)
for _ax, _lab in [([3e-6, 0, 1], "z-dominant half turn tilted toward x"), ([0, 3e-6, 1], "z-dominant half turn tilted toward y"), ([3e-6, 1, 0], "y-dominant half turn tilted toward x"),
                  ([1, 3e-6, 0], "x-dominant half turn tilted toward y"), ([1, 0, 3e-6], "x-dominant half turn tilted toward z"), ([0, 1, 3e-6], "y-dominant half turn tilted toward z")]:
    visual(0, RB, CHN, CH((0, 0, 0), qa(_ax, PI - 0.002), (1, 1, 1)), _lab, group=2)
import random
_rng = random.Random(5)
for _k in range(8):
    _ax = [_rng.uniform(-1, 1) for _ in range(3)]
    _an = _rng.uniform(0.3, 3.0)
    _sc = [_rng.uniform(0.4, 2.5) for _ in range(3)]
    visual(0, RB, CHN, CH((_rng.uniform(-1, 1), 0.5, -0.5), qa(_ax, _an), _sc), "random proper rotation %d" % _k, group=2)
    _mi = _k % 3
    _scm = list(_sc)
    _scm[_mi] = -_scm[_mi]
    visual(0, RB, CHN, CH((0, 0, 0), qa(_ax, _an), _scm), "random mirrored rotation %d" % _k, refuse=True)
w0 = [x for rw in fk_world(split_rest(RB), split_pose(CHN), 0)[0] for x in rw]


def tweak(i, v):
    w = list(w0)
    w[i] = v
    return w


r.case(4, "axis shorter than the limit", inp=RB, aux=CHN, prm=[0.0] + [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1e-13, 0, 0, 0, 0, 1], refuse=True)
r.case(4, "matrix not finite", inp=RB, aux=CHN, prm=[0.0] + tweak(3, NAN), refuse=True)
r.case(4, "matrix mirrors", inp=RB[0:8], aux=REST, prm=[0.0] + [-1.0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], refuse=True)
r.case(4, "axes at a cosine of 1e-5", inp=RB[0:8], aux=REST, prm=[0.0] + [1.0, 1e-5, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], refuse=True)
r.case(4, "index past the end", inp=RB, aux=CHN, prm=[3.0] + w0, refuse=True)
r.case(4, "parent chain invalid", inp=[0, 0, 0, 0, 1, 0, 0, 5], aux=REST, prm=[0.0] + w0, refuse=True)
r.case(2, "axes at a cosine of 1e-7 are accepted", inp=RB[0:8], aux=REST, prm=[0.0] + [1.0, 1e-7, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], tol=1e-6)
r.case(2, "second and third axes at a cosine of 1e-7", inp=RB[0:8], aux=REST, prm=[0.0] + [1.0, 0, 0, 0, 0, 1, 1e-7, 0, 0, 0, 1, 0, 0, 0, 0, 1], tol=1e-6)
for _c, _ok in [(5e-7, True), (9e-7, True), (1.1e-6, False), (2e-6, False)]:
    for _nm, _mm in [("first and second", [1.0, _c, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]), ("first and third", [1.0, 0, _c, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]),
                     ("second and third", [1.0, 0, 0, 0, 0, 1, _c, 0, 0, 0, 1, 0, 0, 0, 0, 1])]:
        if _ok:
            r.case(2, "%s axes at a cosine of %.1e are accepted" % (_nm, _c), inp=RB[0:8], aux=REST, prm=[0.0] + _mm, tol=1e-6)
        else:
            r.case(4, "%s axes at a cosine of %.1e" % (_nm, _c), inp=RB[0:8], aux=REST, prm=[0.0] + _mm, refuse=True)
r.case(4, "first and third axes at a cosine of 1e-5", inp=RB[0:8], aux=REST, prm=[0.0] + [1.0, 0, 1e-5, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], refuse=True)
r.case(4, "second and third axes at a cosine of 1e-5", inp=RB[0:8], aux=REST, prm=[0.0] + [1.0, 0, 0, 0, 0, 1, 1e-5, 0, 0, 0, 1, 0, 0, 0, 0, 1], refuse=True)

# extra refusals and the unexamined bottom row (fix after review): every element, every axis, both limits
_I = [1.0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
for _pos in range(16):
    for _bad, _nm in [(NAN, "not a number"), (INF, "infinite")]:
        _m = list(_I)
        _m[_pos] = _bad
        r.case(4, "desired matrix element %d %s" % (_pos, _nm), inp=RB[0:8], aux=REST, prm=[0.0] + _m, refuse=True)
for _ax in range(3):
    _m = list(_I)
    _m[5 * _ax] = 1e-13
    r.case(4, "axis %d of length 1e-13" % _ax, inp=RB[0:8], aux=REST, prm=[0.0] + _m, refuse=True)
    _m = list(_I)
    _m[5 * _ax] = 1e-12
    r.case(2, "axis %d of length exactly 1e-12 is accepted" % _ax, inp=RB[0:8], aux=REST, prm=[0.0] + _m,
           expect=[0, 0, 0, 1, 0, 0, 0] + [1e-12 if _k == _ax else 1.0 for _k in range(3)])
    _m = list(_I)
    _m[5 * _ax] = 0.0
    r.case(4, "axis %d of length zero" % _ax, inp=RB[0:8], aux=REST, prm=[0.0] + _m, refuse=True)
_g = list(w0)
_g[12:16] = [5.0, -6.0, 7.0, 9.0]
r.case(2, "bottom row of the desired matrix is not examined", inp=RB, aux=CHN, prm=[0.0] + _g, expect=CHN[0:3] + canon(CHN[3:7]) + CHN[7:10])
r.case(2, "bottom row of a half turn matrix is not examined", inp=RB[0:8], aux=REST,
       prm=[0.0] + [-1.0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 3, 4, 5, 6], expect=[0, 0, 0, 0, 0, 0, 1, 1, 1, 1])
r.case(4, "a later bone with a parent after it is refused", inp=RB[0:8] + [0, 0, 0, 0, 1, 0, 0, 2], aux=REST * 2, prm=[0.0] + w0, refuse=True)
r.case(4, "channel count above the bone count", inp=RB, aux=CHN + REST, prm=[0.0] + w0, refuse=True)

# 16 smooth / 17 neighbour / 18 bake -------------------------------------------------------------------------------------------------------
K5 = [0, 0, 0, 1, 4, 1, 2, -2, 1, 3, 6, 0, 4, 1, 1]
r = row("D8-BLENDER-GRAPH-0060", "SmoothKeys", 16,
        "Smoothing keys: with a factor f from 0 to 1 each selected key that has a neighbour on both sides takes the value y + f * ((previous + 2 * y + next) / 4 - y), computed from the original values; the first and last key, unselected keys and all frames are unchanged; a factor outside 0 to 1, key frames that are not strictly increasing or a value that is not finite is refused",
        "handle recalculation, the filter widths and passes of the reference application and its undo behaviour", "SmoothKeys, CheckKeys, Unit01")
r.case(1, "factor one", inp=K5, prm=[1.0])
r.case(1, "factor half", inp=K5, prm=[0.5])
r.case(1, "factor quarter", inp=[0, 3, 1, 1, -1, 1, 2, 5, 1, 3, 2, 1, 4, 0, 1], prm=[0.25])
r.case(1, "selected keys use original neighbour values", inp=[0, 0, 0, 1, 8, 1, 2, 0, 1, 3, 8, 0], prm=[1.0])
r.case(2, "factor zero changes nothing", inp=K5, prm=[0.0])
r.case(1, "unselected interior key does not stop later keys", inp=[0, 3, 1, 1, -1, 0, 2, 5, 1, 3, 2, 1, 4, 0, 1], prm=[1.0])
r.case(2, "only ends selected", inp=[0, 5, 1, 1, 1, 0, 2, 9, 1], prm=[1.0])
r.case(2, "two keys", inp=[0, 1, 1, 1, 5, 1], prm=[1.0])
r.case(2, "no keys", inp=[], prm=[0.5])
r.case(2, "none selected", inp=[0, 1, 0, 1, 5, 0, 2, 3, 0], prm=[1.0])
r.case(4, "factor above one", inp=K5, prm=[1.01], refuse=True)
r.case(4, "factor below zero", inp=K5, prm=[-0.01], refuse=True)
r.case(4, "frames equal", inp=[0, 0, 1, 1, 1, 1, 1, 2, 1], prm=[0.5], refuse=True)
r.case(4, "frames decreasing", inp=[2, 0, 1, 1, 1, 1, 0, 2, 1], prm=[0.5], refuse=True)
r.case(4, "value not finite", inp=[0, 0, 1, 1, NAN, 1, 2, 2, 1], prm=[0.5], refuse=True)
r.case(4, "frame not finite", inp=[0, 0, 1, INF, 1, 1], prm=[0.5], refuse=True)

r = row("D8-BLENDER-GRAPH-0005", "BlendKeysToNeighbor", 17,
        "Blending keys toward a neighbour with a factor from minus 1 to 1: with a negative factor each selected key moves toward the value of the nearest unselected key before it (by the size of the factor), with a positive factor toward the nearest unselected key after it, a key with no such neighbour and every unselected key stay, factor 0 changes nothing, and all frames are unchanged; a factor outside minus 1 to 1, key frames not strictly increasing or a value that is not finite is refused",
        "handle recalculation, the way the reference application finds its reference keys across curves and its undo behaviour", "BlendKeysToNeighbor, CheckKeys")
KN = [0, 10, 0, 1, 2, 1, 2, 4, 1, 3, 20, 0, 4, 6, 1, 5, -4, 0]
r.case(1, "toward the next", inp=KN, prm=[0.5])
r.case(1, "toward the previous", inp=KN, prm=[-0.5])
r.case(1, "factor one", inp=KN, prm=[1.0])
r.case(1, "factor minus one", inp=KN, prm=[-1.0])
r.case(1, "small factor", inp=KN, prm=[0.1])
r.case(2, "factor zero changes nothing", inp=KN, prm=[0.0])
r.case(1, "first key selected moves toward the next unselected", inp=[0, 2, 1, 1, 6, 0, 2, 9, 1], prm=[0.5])
r.case(1, "last key selected moves toward the previous unselected", inp=[0, 2, 0, 1, 6, 1, 2, 9, 1], prm=[-0.5])
r.case(2, "negative zero factor", inp=KN, prm=[-0.0])
r.case(2, "no unselected neighbour after", inp=[0, 1, 1, 1, 2, 1], prm=[0.5])
r.case(2, "no unselected neighbour before", inp=[0, 1, 1, 1, 2, 1], prm=[-0.5])
r.case(2, "selected run skips to the first unselected", inp=[0, 8, 0, 1, 0, 1, 2, 2, 1, 3, 4, 0], prm=[1.0])
r.case(2, "selected run skips backwards", inp=[0, 8, 0, 1, 0, 1, 2, 2, 1, 3, 4, 0], prm=[-1.0])
r.case(2, "no keys", inp=[], prm=[0.5])
r.case(4, "factor above one", inp=KN, prm=[1.01], refuse=True)
r.case(4, "factor below minus one", inp=KN, prm=[-1.01], refuse=True)
r.case(4, "factor not a number", inp=KN, prm=[NAN], refuse=True)
r.case(4, "frames not increasing", inp=[1, 0, 1, 1, 1, 0], prm=[0.5], refuse=True)
r.case(4, "value not finite", inp=[0, INF, 1, 1, 1, 0], prm=[0.5], refuse=True)

KB = [2, 1, 0, 6, 5, 1, 10, -3, 0]
bake_stmt = "Baking a curve to keys: the curve is the straight lines through the given keys, holding the first value before the first key and the last value after the last key; one selected key is created at start, start + step, start + 2 * step and so on up to and including the last frame not beyond end, with the value of the curve there; a step that is not above zero, an end before the start, no keys, key frames not strictly increasing or a value that is not finite is refused"
bake_rest = "curves that use bezier or easing interpolation, handle types, extrapolation modes, the reference application's options (only selected keys, channel selection, replacing keys) and its undo behaviour"
for rid, nm in [("D8-BLENDER-GRAPH-0001", "BakeKeysGraph"), ("D8-BLENDER-ACTION-0001", "BakeKeysAction")]:
    r = row(rid, nm, 18, bake_stmt.replace("Baking a curve to keys:", "Baking a curve to keys from the graph editor:" if "GRAPH" in rid else "Baking a curve to keys from the action editor:"), bake_rest, "BakeKeys, CheckKeys")
    r.case(1, "whole frames", inp=KB, prm=[0, 10, 2])
    r.case(1, "step one over the middle", inp=KB, prm=[2, 6, 1])
    r.case(1, "step half", inp=KB, prm=[1, 3, 0.5])
    r.case(1, "range inside one segment", inp=KB, prm=[3, 5, 1])
    r.case(2, "start before the first key holds the first value", inp=KB, prm=[-2, 2, 2])
    r.case(2, "samples after the last key hold the last value", inp=KB, prm=[6, 14, 4])
    r.case(2, "end not on a step", inp=KB, prm=[0, 7, 2])
    r.case(2, "end on a step", inp=KB, prm=[0, 8, 2])
    r.case(2, "start equals end", inp=KB, prm=[4, 4, 1])
    r.case(2, "single key", inp=[3, 7, 1], prm=[0, 4, 2])
    r.case(2, "sample on a key frame takes the key value", inp=KB, prm=[2, 10, 4])
    r.case(4, "step zero", inp=KB, prm=[0, 4, 0], refuse=True)
    r.case(4, "step negative", inp=KB, prm=[0, 4, -1], refuse=True)
    r.case(4, "end before start", inp=KB, prm=[4, 3, 1], refuse=True)
    r.case(4, "no keys", inp=[], prm=[0, 4, 1], refuse=True)
    r.case(4, "frames equal", inp=[1, 0, 1, 1, 1, 1], prm=[0, 4, 1], refuse=True)
    r.case(4, "start not finite", inp=KB, prm=[NAN, 4, 1], refuse=True)
    r.case(4, "end infinite", inp=KB, prm=[0, INF, 1], refuse=True)
    r.case(4, "key value not finite", inp=[0, NAN, 1], prm=[0, 4, 1], refuse=True)

# 19/20 strips -----------------------------------------------------------------------------------------------------------------------------
TR = [2, 2, 0, 10, 20, 30, 1, 5, 8]
r = row("D8-BLENDER-NLA-0004", "PlaceActionStrip", 19,
        "Adding an action strip at a frame: the strip starts at the frame and ends at frame + (action end - action start) (scale and repeat 1), and goes on the first track (counting from 0) that has no strip overlapping its span (strips that only touch do not overlap), or on a new track after the last when every track clashes; an action with no length or a value that is not finite is refused",
        "the track the reference application prefers, strip naming, extrapolation and blend settings, slot assignment and its undo behaviour", "PlaceActionStrip")
r.case(1, "empty tracks list gives a new track 0", inp=[0], prm=[5, 0, 10])
r.case(1, "free first track", inp=TR, prm=[12, 0, 5])
r.case(1, "first track clashes, second is free", inp=TR, prm=[4, 0, 3])
r.case(1, "both clash gives a new track", inp=TR, prm=[6, 0, 5])
r.case(1, "action range offset does not matter", inp=TR, prm=[12, 100, 105])
r.case(2, "starting where a strip ends is free", inp=TR, prm=[10, 0, 5])
r.case(2, "ending where a strip starts is free", inp=TR, prm=[15, 0, 5])
r.case(2, "exactly filling the gap is free", inp=TR, prm=[10, 0, 10])
r.case(2, "one frame overlap at the start", inp=TR, prm=[9, 0, 2])
r.case(2, "one frame overlap at the end", inp=TR, prm=[29, 0, 2])
r.case(2, "empty first track", inp=[2, 0, 1, 5, 6], prm=[0, 0, 3])
r.case(2, "fractional frames", inp=TR, prm=[10.5, 1.25, 2.5])
r.case(2, "negative frame", inp=TR, prm=[-6, 0, 4])
r.case(4, "action with no length", inp=TR, prm=[12, 3, 3], refuse=True)
r.case(4, "action reversed", inp=TR, prm=[12, 5, 3], refuse=True)
r.case(4, "frame not finite", inp=TR, prm=[NAN, 0, 3], refuse=True)
r.case(4, "action end infinite", inp=TR, prm=[0, 0, INF], refuse=True)

r = row("D8-BLENDER-NLA-0034", "TransitionBetween", 20,
        "Adding a transition between two strips: the transition runs from the end of the first strip to the start of the second; strips with no length, strips that touch or overlap (the first ending at or after the second's start) or values that are not finite are refused",
        "the choice of strip pairs from the selection, the properties of the new strip, reordering of tracks and the undo behaviour of the reference application", "TransitionBetween")
r.case(1, "gap of ten", inp=[0, 10, 20, 30])
r.case(1, "fractional frames", inp=[0.5, 4.25, 6.75, 9])
r.case(1, "negative frames", inp=[-30, -20, -10, 0])
r.case(2, "gap of 1e-9", inp=[0, 10, 10 + 1e-9, 20])
r.case(2, "second longer than first", inp=[0, 1, 2, 100])
r.case(4, "touching", inp=[0, 10, 10, 20], refuse=True)
r.case(4, "overlapping", inp=[0, 10, 9, 20], refuse=True)
r.case(4, "wrong order", inp=[20, 30, 0, 10], refuse=True)
r.case(4, "first without length", inp=[5, 5, 8, 9], refuse=True)
r.case(4, "second without length", inp=[0, 3, 8, 8], refuse=True)
r.case(4, "frame not finite", inp=[0, NAN, 8, 9], refuse=True)
r.case(4, "frame infinite", inp=[0, 3, 8, INF], refuse=True)
# ---- emit --------------------------------------------------------------------------------------------------------------------------------
def num(x):
    if isinstance(x, float):
        if math.isnan(x):
            return "std::numeric_limits<double>::quiet_NaN()"
        if math.isinf(x):
            return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
        return repr(x)
    return str(x)


def lst(v):
    return "{" + ",".join(num(x) for x in v) + "}"


def run_oracle(c):
    k = c["kind"]
    if k == 6:
        if c["refuse"]:
            try:
                o_side(c["name"], c["prm"][0])
            except Refused:
                return [], ""
            raise SystemExit("oracle accepted a refusal case: " + c["label"])
        return [], o_side(c["name"], c["prm"][0])
    f = KINDS[k]
    if c["refuse"]:
        try:
            f(c["inp"], c["aux"], c["prm"])
        except Refused:
            return [], ""
        raise SystemExit("oracle accepted a refusal case: " + c["label"])
    got = [float(x) for x in f(c["inp"], c["aux"], c["prm"])]
    if c["expect"] is not None:
        want = [float(x) for x in c["expect"]]
        assert len(got) == len(want) and all(abs(a - b) < 1e-7 for a, b in zip(got, want)), (c["label"], got, want)
        return want, ""
    return got, ""


def main():
    hdr = ["// GENERATED by tools/xo/family_harness/gen_rigmath.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms checked by rebuilding the rotation, interpolation by quaternion powers, exact decimal arithmetic",
           "// near the straight-down pole), not from the C++ under test.", "#pragma once", "#include <limits>", '#include "../fam_rigmath_types.h"', "",
           "namespace fam_rigmath {", ""]
    rows_json = []
    tests = ["// GENERATED by tools/xo/family_harness/gen_rigmath.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_rigmath_data.h through fam_rigmath_support.h.",
             '#include "data/fam_rigmath_data.h"', '#include "fam_rigmath_support.h"', '#include "test_registry.h"', ""]
    for i, r in enumerate(ROWS):
        code = r.id.split("-")[-1]
        var = "k%s_%s_%s" % (r.id.split("-")[2], code, r.name)
        hdr.append("static const std::vector<Case> %s = {" % var)
        counts = {1: 0, 2: 0, 4: 0}
        for c in r.cases:
            counts[c["group"]] += 1
            exp, nexp = run_oracle(c)
            hdr.append('    {"%s", %d, %d, %s, %s, %s, %s, %s, "%s", "%s"},' % (c["label"], c["group"], c["kind"], lst(c["inp"]), lst(c["aux"]), lst(c["prm"]), lst(exp),
                                                                              num(c["tol"]), c["name"], nexp))
        hdr.append("};\n")
        has_refuse = counts[4] > 0
        clauses = [("c1", "the result equals the closed form on every main table case: " + r.stmt),
                   ("c2", "the same holds on the edge cases of the table: the boundaries of each rule and its thresholds on both sides, empty and single-element inputs and ties")]
        if has_refuse:
            clauses.append(("c3", "every invalid argument of the table is refused with an invalid-argument error and nothing else is returned"))
        n = sum(counts.values())
        corpus = "%d table cases (%d main, %d edge%s) on hand-built inputs, expected values from tools/xo/family_harness/gen_rigmath.py" % (
            n, counts[1], counts[2], (", %d refusals" % counts[4]) if has_refuse else "")
        sid = "D8-BLENDER-SPLITB-%d" % (6801 + i)
        rows_json.append({"id": r.id, "split_id": sid, "rest": r.rest, "op": r.op, "test": "extra::FamRigmath" + r.name,
                          "statement": "In the kernel's own rig mathematics model (rigmath31): " + r.stmt[0].lower() + r.stmt[1:] + ".",
                          "clauses": [{"id": a, "text": b} for a, b in clauses], "corpus": corpus,
                          "tolerance": {"class": "ABS", "threshold": "absolute difference at most 1e-12 on every returned number unless a case states a looser bound (at most 1e-6, only where the input is within 1e-9 of a rule boundary); integers and flags exact; names exact"},
                          "notes": "P2 rigmath 2026-12-30: table-driven family test (tests/extra/fam_rigmath_tests.cpp, data from tools/xo/family_harness/gen_rigmath.py) of the kernel function %s in the rig mathematics model; statement narrowed to that model; equality with the reference application's result is not claimed and lives in %s." % (r.op.split(",")[0], sid)})
        tests.append("D8_EXTRA_TEST(FamRigmath%s) {" % r.name)
        tests.append("  const std::vector<fam_rigmath::Case>& cases = fam_rigmath::%s;" % var)
        tests.append("  // clause: %s c1\n  fam_rigmath::CheckMain(\"%s\", cases);" % (r.id, r.id))
        tests.append("  // clause: %s c2\n  fam_rigmath::CheckEdge(\"%s\", cases);" % (r.id, r.id))
        if has_refuse:
            tests.append("  // clause: %s c3\n  fam_rigmath::CheckRefused(\"%s\", cases);" % (r.id, r.id))
        tests.append("}\n")
    hdr.append("}  // namespace fam_rigmath\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_rigmath_data.h"), "w").write("\n".join(hdr))
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_rigmath_tests.cpp"), "w").write("\n".join(tests))
    json.dump(rows_json, open(os.path.join(ROOT, "tools/xo/family_harness/rigmath_rows.json"), "w"), indent=1)
    print("rows", len(ROWS), "cases", sum(len(r.cases) for r in ROWS))


main()
