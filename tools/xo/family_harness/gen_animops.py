#!/usr/bin/env python3
"""Oracle generator of the animation operations family (F-curve evaluation and key editing, pose-bone reset and rest-pose operations, bone-name
flipping, channel list operations in the kernel's own animation operations model).

Every expected value is computed here, in pure Python (no numpy, no call into the repository), from the closed forms stated in
dino8-kernel/include/dino8/kernel/animops_sq29.h: cubic Bezier points and a bisection on the frame coordinate, the standard easing functions
(sine, polynomial of degree 2 to 5, exponential, circular), a Rodrigues / quaternion / Euler-product rotation matrix, run-based list moves and a
regular-expression split of bone names.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_animops_data.h   tables
  dino8-kernel/tests/extra/fam_animops_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/animops_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import json, math, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_animops_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_animops_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/animops_rows.json")
NAN = float("nan")
INF = float("inf")
PI = math.pi
TOL = 1e-12
TOLB = 1e-9  # Bezier segments: the frame-to-parameter solve is a bisection

X, Y, LX, LY, RX, RY, IP, EA, LT, RT, SL = range(11)


class Refused(Exception):
    pass


def need(cond, why="refused"):
    if not cond:
        raise Refused(why)


# ---------------------------------------------------------------- curves
def key(x, y, ip=2, ea=0, lt=4, rt=4, sel=0, lh=None, rh=None):
    k = [x, y, x, y, x, y, ip, ea, lt, rt, sel]
    if lh is not None:
        k[LX], k[LY] = lh
    if rh is not None:
        k[RX], k[RY] = rh
    return [float(v) for v in k]


def req(c):
    need(c["ex"] in (0, 1), "extrapolation")
    ks = c["keys"]
    for i, k in enumerate(ks):
        need(all(math.isfinite(v) for v in k[0:6]), "finite")
        need(0 <= k[IP] <= 9 and 0 <= k[EA] <= 2 and 0 <= k[LT] <= 4 and 0 <= k[RT] <= 4, "enum")
        if i > 0:
            need(ks[i - 1][X] < k[X], "sorted")


def handle_off(ks, i, right):
    k = ks[i]
    t = k[RT] if right else k[LT]
    p = ks[i - 1] if i > 0 else None
    n = ks[i + 1] if i + 1 < len(ks) else None
    if t == 2:
        if right:
            if n: return ((n[X] - k[X]) / 3.0, (n[Y] - k[Y]) / 3.0)
            if p: return ((k[X] - p[X]) / 3.0, (k[Y] - p[Y]) / 3.0)
        else:
            if p: return ((p[X] - k[X]) / 3.0, (p[Y] - k[Y]) / 3.0)
            if n: return (-(n[X] - k[X]) / 3.0, -(n[Y] - k[Y]) / 3.0)
        return (0.0, 0.0)
    s = 0.0
    if p and n:
        s = (n[Y] - p[Y]) / (n[X] - p[X])
        if t == 4 and ((k[Y] >= p[Y] and k[Y] >= n[Y]) or (k[Y] <= p[Y] and k[Y] <= n[Y])):
            s = 0.0
    if right:
        dx = (n[X] - k[X]) / 3.0 if n else ((k[X] - p[X]) / 3.0 if p else 0.0)
        return (dx, s * dx)
    dx = (k[X] - p[X]) / 3.0 if p else ((n[X] - k[X]) / 3.0 if n else 0.0)
    return (-dx, -s * dx)


def recalc(keys):
    need(all(math.isfinite(v) for k in keys for v in k[0:6]), "finite")
    for i in range(1, len(keys)):
        need(keys[i - 1][X] < keys[i][X], "sorted")
    out = [k[:] for k in keys]
    for i, k in enumerate(out):
        ll = math.hypot(k[LX] - k[X], k[LY] - k[Y])
        rl = math.hypot(k[RX] - k[X], k[RY] - k[Y])
        if k[LT] >= 2:
            o = handle_off(keys, i, False)
            k[LX], k[LY] = k[X] + o[0], k[Y] + o[1]
        if k[RT] >= 2:
            o = handle_off(keys, i, True)
            k[RX], k[RY] = k[X] + o[0], k[Y] + o[1]
        if k[LT] == 1:
            l = math.hypot(k[RX] - k[X], k[RY] - k[Y])
            if l > 0.0:
                k[LX], k[LY] = k[X] - (k[RX] - k[X]) / l * ll, k[Y] - (k[RY] - k[Y]) / l * ll
        elif k[RT] == 1:
            l = math.hypot(k[LX] - k[X], k[LY] - k[Y])
            if l > 0.0:
                k[RX], k[RY] = k[X] - (k[LX] - k[X]) / l * rl, k[Y] - (k[LY] - k[Y]) / l * rl
    return out


def C(keys, ex=0, sel=0, calc=True):
    c = {"sel": sel, "ex": ex, "keys": [k[:] for k in keys]}
    if calc:
        c["keys"] = recalc(c["keys"])
    return c


def mk(pts, ip=2, sels=None, ea=0, lt=4, rt=4, ex=0, csel=0, calc=True):
    ks = []
    for i, (x, y) in enumerate(pts):
        ks.append(key(x, y, ip=ip, ea=ea, lt=lt, rt=rt, sel=(sels[i] if sels is not None else 0)))
    return C(ks, ex=ex, sel=csel, calc=calc)


def withc(c, **kw):
    d = {"sel": c["sel"], "ex": c["ex"], "keys": [k[:] for k in c["keys"]]}
    d.update(kw)
    return d


def setk(c, i, **kw):
    """copy of a curve with fields of key i changed (idx names: ip, ea, lt, rt, sel, lh, rh, y, x)"""
    d = withc(c)
    k = d["keys"][i]
    for n, v in kw.items():
        if n == "lh": k[LX], k[LY] = v
        elif n == "rh": k[RX], k[RY] = v
        elif n == "ip": k[IP] = float(v)
        elif n == "ea": k[EA] = float(v)
        elif n == "lt": k[LT] = float(v)
        elif n == "rt": k[RT] = float(v)
        elif n == "sel": k[SL] = float(v)
    return d


def sels(c, flags):
    d = withc(c)
    for k, f in zip(d["keys"], flags):
        k[SL] = float(f)
    return d


def shift(k, dx, dy):
    k[X] += dx; k[Y] += dy; k[LX] += dx; k[LY] += dy; k[RX] += dx; k[RY] += dy


def lerp(a, b, x):
    return a[Y] + (b[Y] - a[Y]) * ((x - a[X]) / (b[X] - a[X]))


# ---------------------------------------------------------------- evaluation
def ease(ip, ea, t):
    need(3 <= ip <= 9 and 0 <= ea <= 2 and math.isfinite(t) and 0.0 <= t <= 1.0, "ease")
    if ip == 3:
        return [1 - math.cos(t * PI / 2), math.sin(t * PI / 2), -(math.cos(PI * t) - 1) / 2][ea]
    if ip == 8:
        if ea == 0: return 0.0 if t == 0 else 2.0 ** (10 * t - 10)
        if ea == 1: return 1.0 if t == 1 else 1 - 2.0 ** (-10 * t)
        if t == 0: return 0.0
        if t == 1: return 1.0
        return 2.0 ** (20 * t - 10) / 2 if t < 0.5 else (2 - 2.0 ** (-20 * t + 10)) / 2
    if ip == 9:
        if ea == 0: return 1 - math.sqrt(1 - t * t)
        if ea == 1: return math.sqrt(1 - (t - 1) ** 2)
        return (1 - math.sqrt(1 - (2 * t) ** 2)) / 2 if t < 0.5 else (math.sqrt(1 - (-2 * t + 2) ** 2) + 1) / 2
    n = ip - 2
    if ea == 0: return t ** n
    if ea == 1: return 1 - (1 - t) ** n
    return 2 ** (n - 1) * t ** n if t < 0.5 else 1 - (-2 * t + 2) ** n / 2


def bez(p, t):
    u = 1 - t
    return u * u * u * p[0] + 3 * u * u * t * p[1] + 3 * u * t * t * p[2] + t * t * t * p[3]


def bez_seg(a, b, f):
    L = b[X] - a[X]
    rl = a[RX] - a[X]
    rr = b[X] - b[LX]
    d0 = min(max(rl, 0.0), L)
    d3 = min(max(rr, 0.0), L)
    if d0 + d3 > L:
        s = L / (d0 + d3)
        d0 *= s
        d3 *= s
    y1 = a[Y] + (a[RY] - a[Y]) * (d0 / rl) if rl > 0 else a[Y]
    y2 = b[Y] + (b[LY] - b[Y]) * (d3 / rr) if rr > 0 else b[Y]
    xs = [a[X], a[X] + d0, b[X] - d3, b[X]]
    ys = [a[Y], y1, y2, b[Y]]
    lo, hi = 0.0, 1.0
    for _ in range(200):
        mid = (lo + hi) / 2
        if bez(xs, mid) < f: lo = mid
        else: hi = mid
    return bez(ys, (lo + hi) / 2)


def extrap(c, f, after):
    ks = c["keys"]
    e = ks[-1] if after else ks[0]
    if c["ex"] == 0 or len(ks) == 1:
        return e[Y]
    if e[IP] == 2:
        dx = (e[RX] - e[X]) if after else (e[LX] - e[X])
        dy = (e[RY] - e[Y]) if after else (e[LY] - e[Y])
        s = dy / dx if dx != 0 else 0.0
    else:
        o = ks[-2] if after else ks[1]
        s = (o[Y] - e[Y]) / (o[X] - e[X])
    return e[Y] + s * (f - e[X])


def ev(c, f):
    req(c)
    need(math.isfinite(f), "frame")
    ks = c["keys"]
    need(len(ks) > 0, "empty")
    if f < ks[0][X]: return extrap(c, f, False)
    if f == ks[-1][X]: return ks[-1][Y]
    if f > ks[-1][X]: return extrap(c, f, True)
    i = max(j for j in range(len(ks) - 1) if ks[j][X] <= f)
    a, b = ks[i], ks[i + 1]
    if a[IP] == 0: return a[Y]
    if a[IP] == 1: return lerp(a, b, f)
    if a[IP] == 2: return bez_seg(a, b, f)
    return a[Y] + (b[Y] - a[Y]) * ease(int(a[IP]), int(a[EA]), (f - a[X]) / (b[X] - a[X]))


def out_c(c, keys):
    return {"sel": c["sel"], "ex": c["ex"], "keys": recalc(keys)}


# ---------------------------------------------------------------- operations (oracles)
def o_set_interp(c, mode):
    req(c); need(0 <= mode <= 9)
    d = withc(c)
    for k in d["keys"]:
        if k[SL]: k[IP] = float(mode)
    return d


def o_set_easing(c, e):
    req(c); need(0 <= e <= 2)
    d = withc(c)
    for k in d["keys"]:
        if k[SL]: k[EA] = float(e)
    return d


def o_set_extrap(cs, m):
    need(0 <= m <= 1)
    out = []
    for c in cs:
        req(c)
        out.append(withc(c, ex=m) if c["sel"] else withc(c))
    return out


def o_handle_type(c, t, side):
    req(c); need(0 <= t <= 4 and 0 <= side <= 2)
    d = withc(c)
    for k in d["keys"]:
        if k[SL]:
            if side != 1: k[LT] = float(t)
            if side != 0: k[RT] = float(t)
    return withc(d, keys=recalc(d["keys"]))


def o_clean(c, thr):
    req(c); need(math.isfinite(thr) and thr >= 0)
    ks = c["keys"]
    kept = []
    for i, k in enumerate(ks):
        if 0 < i < len(ks) - 1 and k[SL] and abs(k[Y] - lerp(kept[-1], ks[i + 1], k[X])) <= thr:
            continue
        kept.append(k[:])
    return out_c(c, kept)


def o_decimate(c, margin):
    req(c); need(math.isfinite(margin) and margin >= 0)
    ks = [k[:] for k in c["keys"]]
    while True:
        cand = [(abs(ks[i][Y] - lerp(ks[i - 1], ks[i + 1], ks[i][X])), i) for i in range(1, len(ks) - 1) if ks[i][SL]]
        if not cand: break
        dev, i = min(cand)
        if dev > margin: break
        del ks[i]
    return out_c(c, ks)


def o_gauss(c, sigma, radius):
    req(c); need(math.isfinite(sigma) and sigma > 0 and radius >= 1)
    radius = int(radius)
    ks = [k[:] for k in c["keys"]]
    ys = [k[Y] for k in c["keys"]]
    for i, k in enumerate(ks):
        if not k[SL]: continue
        js = range(max(0, i - radius), min(len(ks) - 1, i + radius) + 1)
        ws = [math.exp(-(j - i) ** 2 / (2 * sigma * sigma)) for j in js]
        shift(k, 0.0, sum(w * ys[j] for w, j in zip(ws, js)) / sum(ws) - k[Y])
    return out_c(c, ks)


def o_k2s(c, a, b):
    need(b >= a and b - a <= 4096)
    return [ev(c, float(f)) for f in range(a, b + 1)]


def o_s2k(first, vals):
    need(len(vals) > 0 and all(math.isfinite(v) for v in vals))
    ks = [key(float(first + i), v, sel=1) for i, v in enumerate(vals)]
    return {"sel": 0, "ex": 0, "keys": recalc(ks)}


def o_equalize(c, side, length):
    req(c); need(0 <= side <= 2 and math.isfinite(length) and length >= 0)
    d = withc(c)
    for k in d["keys"]:
        if not k[SL]: continue
        if side != 1 and k[LX] != k[X]:
            f = length / abs(k[LX] - k[X])
            k[LY] = k[Y] + (k[LY] - k[Y]) * f
            k[LX] = k[X] - length
        if side != 0 and k[RX] != k[X]:
            f = length / abs(k[RX] - k[X])
            k[RY] = k[Y] + (k[RY] - k[Y]) * f
            k[RX] = k[X] + length
    return d


def o_mirror(c, axis, center):
    req(c); need(math.isfinite(center) and 0 <= axis <= 1)
    ks = [k[:] for k in c["keys"]]
    for k in ks:
        if not k[SL]: continue
        if axis == 0:
            o = k[:]
            k[X] = 2 * center - o[X]
            k[LX], k[LY] = 2 * center - o[RX], o[RY]
            k[RX], k[RY] = 2 * center - o[LX], o[LY]
            k[LT], k[RT] = o[RT], o[LT]
        else:
            k[Y] = 2 * center - k[Y]; k[LY] = 2 * center - k[LY]; k[RY] = 2 * center - k[RY]
    ks.sort(key=lambda k: k[X])
    return out_c(c, ks)


def o_time_offset(c, cur):
    req(c); need(math.isfinite(cur))
    ks = [k[:] for k in c["keys"]]
    s = [k[X] for k in ks if k[SL]]
    if not s: return withc(c)
    d = cur - min(s)
    for k in ks:
        if k[SL]: shift(k, d, 0.0)
    ks.sort(key=lambda k: k[X])
    return out_c(c, ks)


def o_pushpull(c, f):
    req(c); need(math.isfinite(f))
    ks = [k[:] for k in c["keys"]]
    for i in range(1, len(ks) - 1):
        if ks[i][SL]:
            shift(ks[i], 0.0, f * (ks[i][Y] - lerp(c["keys"][i - 1], c["keys"][i + 1], ks[i][X])))
    return out_c(c, ks)


def o_scale_avg(c, f):
    req(c); need(math.isfinite(f))
    sel = [k[Y] for k in c["keys"] if k[SL]]
    if not sel: return withc(c)
    avg = sum(sel) / len(sel)
    ks = [k[:] for k in c["keys"]]
    for k in ks:
        if k[SL]: shift(k, 0.0, f * (k[Y] - avg) + avg - k[Y])
    return out_c(c, ks)


def o_scale_nb(c, f, side):
    req(c); need(math.isfinite(f) and 0 <= side <= 1)
    ks = [k[:] for k in c["keys"]]
    n = len(ks)
    for i in range(n):
        if not c["keys"][i][SL]: continue
        step = -1 if side == 0 else 1
        r = i
        while 0 <= r < n and c["keys"][r][SL]: r += step
        if not (0 <= r < n): continue
        ref = c["keys"][r][Y]
        shift(ks[i], 0.0, ref + f * (ks[i][Y] - ref) - ks[i][Y])
    return out_c(c, ks)


def o_breakdown(c, f):
    req(c); need(math.isfinite(f) and 0 <= f <= 1)
    ks = [k[:] for k in c["keys"]]
    for i in range(1, len(ks) - 1):
        if ks[i][SL]:
            shift(ks[i], 0.0, c["keys"][i - 1][Y] + f * (c["keys"][i + 1][Y] - c["keys"][i - 1][Y]) - ks[i][Y])
    return out_c(c, ks)


def o_blend_default(c, f, dv):
    req(c); need(math.isfinite(dv) and math.isfinite(f) and 0 <= f <= 1)
    ks = [k[:] for k in c["keys"]]
    for k in ks:
        if k[SL]: shift(k, 0.0, f * (dv - k[Y]))
    return out_c(c, ks)


def o_delete(cs):
    out = []
    for c in cs:
        req(c)
        left = [k[:] for k in c["keys"] if not k[SL]]
        if not left and c["keys"]: continue
        out.append(out_c(c, left))
    return out


def o_insert(cs, f):
    need(math.isfinite(f))
    out = []
    for c in cs:
        d = withc(c)
        if c["sel"]:
            v = ev(c, f)
            ks = d["keys"]
            at = next((i for i, k in enumerate(ks) if k[X] >= f), len(ks))
            if not (at < len(ks) and ks[at][X] == f):
                m = ks[0] if at == 0 else ks[at - 1]
                ks.insert(at, key(f, v, ip=int(m[IP]), ea=int(m[EA]), sel=1))
                d["keys"] = recalc(ks)
        out.append(d)
    return out


def o_copy(c):
    req(c)
    return [k[:] for k in c["keys"] if k[SL]]


def o_paste(c, buf, f, om, mm):
    req(c); need(math.isfinite(f) and buf and 0 <= om <= 2 and 0 <= mm <= 1)
    req({"ex": 0, "keys": buf})
    delta = [f - buf[0][X], f - buf[-1][X], 0.0][int(om)]
    pasted = []
    for k in buf:
        k = k[:]
        shift(k, delta, 0.0)
        k[SL] = 1.0
        pasted.append(k)
    keep = []
    for k in c["keys"]:
        drop = any(p[X] == k[X] for p in pasted) or (mm == 1 and pasted[0][X] <= k[X] <= pasted[-1][X])
        if not drop:
            k = k[:]
            k[SL] = 0.0
            keep.append(k)
    allk = sorted(keep + pasted, key=lambda k: k[X])
    return out_c(c, allk)


def o_euler(c):
    req(c)
    ks = [k[:] for k in c["keys"]]
    for i in range(1, len(ks)):
        turns = math.floor((ks[i][Y] - ks[i - 1][Y]) / (2 * PI) + 0.5)
        shift(ks[i], 0.0, -turns * 2 * PI)
    return out_c(c, ks)


# ---------------------------------------------------------------- pose bones
def bone(parent=-1, rest=None, loc=(0, 0, 0), quat=(1, 0, 0, 0), euler=(0, 0, 0), aa=(0, 0, 1, 0), mode=0, scale=(1, 1, 1), sel=0,
         ll=(0, 0, 0), lr=(0, 0, 0, 0), ls=(0, 0, 0)):
    ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    return [float(v) for v in [parent] + list(rest or ident) + list(loc) + list(quat) + list(euler) + list(aa) + [mode] + list(scale) + [sel] + list(ll) + list(lr) + list(ls)]


PARENT, REST, LOC, QUAT, EUL, AA, MODE, SCALE, BSEL, LLOC, LROT, LSC = 0, 1, 17, 20, 24, 27, 31, 32, 35, 36, 39, 43
BONE_N = 46


def req_bones(bs):
    for i, b in enumerate(bs):
        need(-1 <= b[PARENT] < i and b[MODE] in (0, 1, 2) and all(math.isfinite(v) for v in b[1:32]) and all(math.isfinite(v) for v in b[32:35]), "bone")


def clear_wrap(bs, fn):
    req_bones(bs)
    out = [b[:] for b in bs]
    for b in out:
        if b[BSEL]: fn(b)
    return out


def o_clear_loc(bs):
    def f(b):
        for i in range(3):
            if not b[LLOC + i]: b[LOC + i] = 0.0
    return clear_wrap(bs, f)


def o_clear_rot(bs):
    def f(b):
        m = int(b[MODE])
        if m == 0:
            for i in range(4):
                if not b[LROT + i]: b[QUAT + i] = 1.0 if i == 0 else 0.0
        elif m == 1:
            for i in range(3):
                if not b[LROT + 1 + i]: b[EUL + i] = 0.0
        else:
            for i in range(4):
                if not b[LROT + i]: b[AA + i] = 1.0 if i == 2 else 0.0
    return clear_wrap(bs, f)


def o_clear_scale(bs):
    def f(b):
        for i in range(3):
            if not b[LSC + i]: b[SCALE + i] = 1.0
    return clear_wrap(bs, f)


def o_flip_quat(bs):
    def f(b):
        if b[MODE] == 0:
            for i in range(4): b[QUAT + i] = -b[QUAT + i]
    return clear_wrap(bs, f)


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(len(b))) for j in range(len(b[0]))] for i in range(len(a))]


def rot_of(b):
    m = int(b[MODE])
    if m == 1:
        ax, ay, az = b[EUL:EUL + 3]
        rx = [[1, 0, 0], [0, math.cos(ax), -math.sin(ax)], [0, math.sin(ax), math.cos(ax)]]
        ry = [[math.cos(ay), 0, math.sin(ay)], [0, 1, 0], [-math.sin(ay), 0, math.cos(ay)]]
        rz = [[math.cos(az), -math.sin(az), 0], [math.sin(az), math.cos(az), 0], [0, 0, 1]]
        return mat_mul(rz, mat_mul(ry, rx))
    if m == 2:
        ang, x, y, z = b[AA:AA + 4]
        n = math.sqrt(x * x + y * y + z * z)
        if n == 0: return [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
        x, y, z = x / n, y / n, z / n
        K = [[0, -z, y], [z, 0, -x], [-y, x, 0]]
        K2 = mat_mul(K, K)
        return [[(1 if i == j else 0) + math.sin(ang) * K[i][j] + (1 - math.cos(ang)) * K2[i][j] for j in range(3)] for i in range(3)]
    w, x, y, z = b[QUAT:QUAT + 4]
    n = math.sqrt(w * w + x * x + y * y + z * z)
    if n == 0: return [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
    w, x, y, z = w / n, x / n, y / n, z / n
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def pose_matrix(b):
    R = rot_of(b)
    S = b[SCALE:SCALE + 3]
    return [[R[0][0] * S[0], R[0][1] * S[1], R[0][2] * S[2], b[LOC]], [R[1][0] * S[0], R[1][1] * S[1], R[1][2] * S[2], b[LOC + 1]],
            [R[2][0] * S[0], R[2][1] * S[1], R[2][2] * S[2], b[LOC + 2]], [0, 0, 0, 1]]


def o_apply_rest(bs):
    req_bones(bs)
    out = []
    for b in bs:
        rest = [b[REST + 4 * i:REST + 4 * i + 4] for i in range(4)]
        prod = mat_mul(rest, pose_matrix(b))
        n = b[:]
        n[REST:REST + 16] = [v for row in prod for v in row]
        n[LOC:LOC + 3] = [0.0] * 3
        n[QUAT:QUAT + 4] = [1.0, 0.0, 0.0, 0.0]
        n[EUL:EUL + 3] = [0.0] * 3
        n[AA:AA + 4] = [0.0, 0.0, 1.0, 0.0]
        n[SCALE:SCALE + 3] = [1.0] * 3
        out.append(n)
    return out


def world_matrices(bs):
    w = []
    for b in bs:
        local = mat_mul([b[REST + 4 * i:REST + 4 * i + 4] for i in range(4)], pose_matrix(b))
        w.append(local if b[PARENT] < 0 else mat_mul(w[int(b[PARENT])], local))
    return w


SIDE = [("L", "R"), ("l", "r"), ("Left", "Right"), ("left", "right"), ("LEFT", "RIGHT")]


def side_word(w):
    for a, b in SIDE:
        if w == a: return b
        if w == b: return a
    return None


def o_flip_name(name):
    m = re.search(r"\.[0-9]+$", name)
    base, tail = (name[:m.start()], name[m.start():]) if m else (name, "")
    seps = [i for i, ch in enumerate(base) if ch in "._-"]
    if seps:
        w = side_word(base[seps[-1] + 1:])
        if w is not None:
            return base[:seps[-1] + 1] + w + tail
        w = side_word(base[:seps[0]])
        if w is not None:
            return w + base[seps[0]:] + tail
    return name


# ---------------------------------------------------------------- channels
def o_move_channels(chs, d):
    need(0 <= d <= 3)
    if d == 2: return [c for c in chs if c[3]] + [c for c in chs if not c[3]]
    if d == 3: return [c for c in chs if not c[3]] + [c for c in chs if c[3]]
    runs = []
    for c in chs:
        if runs and runs[-1][0] == bool(c[3]): runs[-1][1].append(c)
        else: runs.append([bool(c[3]), [c]])
    if d == 0:
        for j in range(1, len(runs)):
            if runs[j][0]:
                runs[j][1].append(runs[j - 1][1].pop())
    else:
        for j in range(len(runs) - 2, -1, -1):
            if runs[j][0]:
                runs[j][1].insert(0, runs[j + 1][1].pop(0))
    return [c for r in runs for c in r[1]]


def o_delete_channels(chs):
    gone = {c[0] for c in chs if c[1] == 1 and c[3]}
    return [c for c in chs if not c[3] and not (c[1] == 0 and c[2] in gone)]


# ---------------------------------------------------------------- flat encodings
def f_curve(c):
    return [float(c["sel"]), float(c["ex"]), float(len(c["keys"]))] + [v for k in c["keys"] for v in k]


def f_curves(cs):
    return [float(len(cs))] + [v for c in cs for v in f_curve(c)]


def f_keys(ks):
    return [float(len(ks))] + [v for k in ks for v in k]


def f_bones(bs):
    return [float(len(bs))] + [v for b in bs for v in b]


def f_chans(chs):
    return [float(len(chs))] + [float(v) for c in chs for v in c]


class Case:
    def __init__(self, label, group, kind, inp=(), aux=(), prm=(), strs=(), exp=(), expstrs=(), tol=TOL):
        self.label, self.group, self.kind = label, group, kind
        self.inp, self.aux, self.prm, self.strs, self.exp, self.expstrs, self.tol = list(inp), list(aux), list(prm), list(strs), list(exp), list(expstrs), tol


KIND = {n: i for i, n in enumerate(["eval", "set_interp", "set_interp_eval", "set_easing", "set_easing_eval", "ease", "set_extrap", "handle_type", "clean", "decimate",
                                    "gauss", "k2s", "s2k", "equalize", "mirror", "time_offset", "pushpull", "scale_avg", "scale_nb", "breakdown", "blend_default",
                                    "delete", "insert", "copy", "paste", "euler", "clear_loc", "clear_rot", "clear_scale", "flip_quat", "apply_rest", "flip_name",
                                    "move_channels", "delete_channels"])}


# ---------------------------------------------------------------- case plumbing
def K(name): return KIND[name]


def cc(label, kind, c, prm=(), fn=None, group=1, tol=TOL, out="curve"):
    """a case on one curve: expected = fn(c, *prm), flattened according to out"""
    exp = fn(c, *prm)
    e = {"curve": f_curve, "vals": list, "curves": f_curves}[out](exp)
    return Case(label, group, K(kind), f_curve(c), (), prm, (), e, (), tol)


def rc(label, kind, c, prm=(), fn=None, raw=None):
    """a refusal case: the oracle must refuse too"""
    try:
        fn(c, *prm)
    except Refused:
        pass
    else:
        raise AssertionError("oracle accepted a refusal case: " + label)
    return Case(label, 4, K(kind), raw if raw is not None else f_curve(c), (), prm)


def lc(label, kind, cs, prm=(), fn=None, group=1, tol=TOL):
    return Case(label, group, K(kind), f_curves(cs), (), prm, (), f_curves(fn(cs, *prm)), (), tol)


def lrc(label, kind, cs, prm=(), fn=None):
    try:
        fn(cs, *prm)
    except Refused:
        pass
    else:
        raise AssertionError("oracle accepted a refusal case: " + label)
    return Case(label, 4, K(kind), f_curves(cs), (), prm)


PA = [(0, 0), (10, 5), (20, 2), (30, 8), (40, 3)]
PD = [(0, 1), (1, 4), (3, 2), (4, 2), (8, 7), (10, 0)]
A = mk(PA)
D = mk(PD)
B = mk([(0, 1), (8, 4)])
S1 = mk([(5, 2)])
EMPTY = C([], calc=False)
ALL5 = [1, 1, 1, 1, 1]
ODD5 = [0, 1, 0, 1, 0]


def bad_unsorted():
    return {"sel": 0, "ex": 0, "keys": [key(5, 1), key(5, 2)]}


def bad_inf():
    k = key(0, 1); k[LY] = INF
    return {"sel": 0, "ex": 0, "keys": [k, key(3, 2)]}


def bad_enum(idx, v):
    k = key(0, 1); k[idx] = float(v)
    return {"sel": 0, "ex": 0, "keys": [k, key(3, 2)]}


def bad_ex(v=2):
    return {"sel": 0, "ex": v, "keys": [key(0, 1), key(3, 2)]}


def refusals_curve_inputs(kind, prm, fn):
    """the invalid-curve refusals shared by every single-curve operation: unsorted frames, a non-finite number, a handle type, an interpolation, an easing and an extrapolation out of range"""
    return [rc("keys with equal frames", kind, bad_unsorted(), prm, fn), rc("a handle with an infinite value", kind, bad_inf(), prm, fn),
            rc("handle type 5 on a key", kind, bad_enum(LT, 5), prm, fn), rc("interpolation 10 on a key", kind, bad_enum(IP, 10), prm, fn),
            rc("easing 3 on a key", kind, bad_enum(EA, 3), prm, fn), rc("extrapolation 2 on the curve", kind, bad_ex(), prm, fn), rc("extrapolation -1 on the curve", kind, bad_ex(-1), prm, fn),
            rc("right handle type 5 on a key", kind, bad_enum(RT, 5), prm, fn), rc("left handle type -1 on a key", kind, bad_enum(LT, -1), prm, fn), rc("right handle type -1 on a key", kind, bad_enum(RT, -1), prm, fn),
            rc("interpolation -1 on a key", kind, bad_enum(IP, -1), prm, fn), rc("easing -1 on a key", kind, bad_enum(EA, -1), prm, fn)]


FR5 = [-5.0, 0.0, 2.5, 10.0, 12.5, 17.0, 20.0, 29.0, 30.0, 35.0, 39.5, 40.0, 45.0]


def evalvals(c, frames): return [ev(c, f) for f in frames]


def ec(label, kind, c, mode, frames, group=1, tol=TOL, fn=None):
    """set a mode on the selected keys, then evaluate at the frames"""
    d = fn(c, mode)
    return Case(label, group, K(kind), f_curve(c), (), [float(mode)] + [float(f) for f in frames], (), evalvals(d, frames), (), tol)


def ev_case(label, c, frames, group=1, tol=TOL):
    return Case(label, group, K("eval"), f_curve(c), (), [float(f) for f in frames], (), evalvals(c, frames), (), tol)


def with_ip(c, ips):
    d = withc(c)
    for k, i in zip(d["keys"], ips): k[IP] = float(i)
    return d


def free_handles(pts, offs, ip=2, sels_=None, types=(0, 0)):
    """keys with explicit free handles: offs[i] = ((ldx, ldy), (rdx, rdy))"""
    ks = []
    for i, (x, y) in enumerate(pts):
        (a, b), (c_, d) = offs[i]
        ks.append(key(x, y, ip=ip, lt=types[0], rt=types[1], sel=(sels_[i] if sels_ else 0), lh=(x + a, y + b), rh=(x + c_, y + d)))
    return C(ks, calc=False)


# curves whose automatic, vector and auto-clamped handles are NOT at their formula positions (input of the stale-handle cases): an operation that
# must leave handles alone returns them as they are, one that recomputes returns the formula positions
STALE_P = [(0.0, 0.0), (10.0, 5.0), (20.0, 2.0), (30.0, 8.0), (40.0, 3.0)]
STALE_OFFS = [((-1, 1), (2, 3)), ((-2, -1), (1, 4)), ((-3, 2), (3, -2)), ((-1, 0.5), (2, 1)), ((-2, 2), (1, 1))]
STALE_T = [(3, 3), (4, 2), (3, 4), (2, 4), (4, 3)]


def stale(sel_flags=None, ip=2, ex=0, csel=0):
    ks = []
    for i, (x, y) in enumerate(STALE_P):
        (a, b), (c_, d) = STALE_OFFS[i]
        ks.append(key(x, y, ip=ip, lt=STALE_T[i][0], rt=STALE_T[i][1], sel=(sel_flags[i] if sel_flags else 0), lh=(x + a, y + b), rh=(x + c_, y + d)))
    return C(ks, ex=ex, sel=csel, calc=False)


def rows_a():
    R = []
    mid5 = [2.5, 5.0, 7.5, 10.0, 15.0, 20.0, 25.0, 30.0, 35.0, 39.0]
    # ------------------------------------------------ GRAPH-0035 Set Keyframe Interpolation (+ evaluation of the three basic modes)
    pair = [(3.0, 1.0), (11.0, 4.0)]
    ov = free_handles(pair, [((-2, 0), (3, 10)), ((-3, -6), (2, 0))])
    ov_far = free_handles(pair, [((-2, 0), (20, 3)), ((-12, 2), (2, 0))])
    ov_back = free_handles(pair, [((-2, 0), (-2, 9)), ((2, 9), (2, 0))])
    ov_vert = free_handles(pair, [((-2, 0), (0, 9)), ((-3, -2), (2, 0))])
    ov_vert2 = free_handles(pair, [((-2, 0), (3, 9)), ((0, -2), (2, 0))])
    ov_tiny = free_handles(pair, [((-2, 0), (1e-9, 9)), ((-1e-9, -2), (2, 0))])
    ov_vec = mk(pair, lt=2, rt=2)
    cs = []
    for lbl, flags, mode in [("keys 2 and 4 to constant", ODD5, 0), ("all keys to linear", ALL5, 1), ("first and last to bezier, others linear", [1, 0, 0, 0, 1], 2), ("one key to circ", [0, 0, 1, 0, 0], 9), ("no key selected", [0, 0, 0, 0, 0], 5)]:
        base = with_ip(A, [1, 1, 1, 1, 1]) if mode == 2 else A
        d = sels(base, flags)
        cs.append(cc(lbl, "set_interp", d, [float(mode)], o_set_interp))
    cs.append(cc("a six-key curve, keys 1, 3 and 5 to quad", "set_interp", sels(D, [0, 1, 0, 1, 0, 1]), [4.0], o_set_interp))
    cs.append(ec("all constant: values hold the left key, extrapolation constant", "set_interp_eval", sels(A, ALL5), 0, FR5, fn=o_set_interp))
    cs.append(ec("all linear", "set_interp_eval", sels(A, ALL5), 1, FR5, fn=o_set_interp))
    cs.append(ec("all bezier with auto-clamped handles", "set_interp_eval", sels(A, ALL5), 2, mid5, tol=TOLB, fn=o_set_interp))
    cs.append(ec("keys 1 and 3 to linear, the others stay bezier", "set_interp_eval", sels(A, [1, 0, 1, 0, 0]), 1, mid5, tol=TOLB, fn=o_set_interp))
    mixed = with_ip(sels(A, [0, 0, 0, 0, 0]), [0, 1, 2, 2, 2])
    cs.append(ec("no key selected keeps constant, linear and bezier segments as they were", "set_interp_eval", mixed, 3, mid5, tol=TOLB, fn=o_set_interp))
    cs.append(ec("free handles that overshoot", "set_interp_eval", sels(ov, [1, 1]), 2, [3.5, 4, 5, 6, 7, 8, 9, 10, 10.9], tol=TOLB, fn=o_set_interp))
    cs.append(ec("handles reaching past the segment are scaled down together", "set_interp_eval", sels(ov_far, [1, 1]), 2, [3.5, 4, 5, 6, 7, 8, 9, 10, 10.9], tol=TOLB, fn=o_set_interp))
    cs.append(ec("handles pointing backwards collapse onto their keys", "set_interp_eval", sels(ov_back, [1, 1]), 2, [3.5, 4, 5, 7, 9, 10.5], tol=TOLB, fn=o_set_interp))
    cs.append(ec("a vertical handle collapses onto its key", "set_interp_eval", sels(ov_vert, [1, 1]), 2, [3.5, 4, 5, 7, 9, 10.5], tol=TOLB, fn=o_set_interp))
    cs.append(ec("a vertical handle on the left of the right key collapses onto that key", "set_interp_eval", sels(ov_vert2, [1, 1]), 2, [3.5, 4, 5, 7, 9, 10.5], tol=TOLB, fn=o_set_interp))
    cs.append(ec("a handle one billionth of a frame long keeps its direction", "set_interp_eval", sels(ov_tiny, [1, 1]), 2, [3.5, 4, 5, 7, 9, 10.5], tol=TOLB, fn=o_set_interp))
    cs.append(ec("vector handles make the frame-linear cubic", "set_interp_eval", sels(ov_vec, [1, 1]), 2, [3.5, 4, 5, 6, 7, 8, 9, 10], tol=TOLB, fn=o_set_interp))
    cs.append(ec("uneven spacing, all bezier", "set_interp_eval", sels(D, [1] * 6), 2, [0.5, 1, 2, 3, 3.5, 4, 5, 6.5, 8, 9], tol=TOLB, fn=o_set_interp))
    cs.append(ec("uneven spacing, all sine", "set_interp_eval", sels(D, [1] * 6), 3, [0.5, 1, 2, 3, 3.5, 4, 5, 6.5, 8, 9], fn=o_set_interp))
    cs.append(cc("stale formula handles of the input stay where they were, selected or not", "set_interp", stale([1, 0, 1, 0, 0]), [1.0], o_set_interp))
    cs.append(cc("stale formula handles stay when no key is selected", "set_interp", stale([0, 0, 0, 0, 0]), [0.0], o_set_interp))
    g2 = [ec("a single key holds its value everywhere", "set_interp_eval", sels(S1, [1]), 1, [0.0, 5.0, 12.0], group=2, fn=o_set_interp),
          ec("evaluation exactly on the keys gives the key values", "set_interp_eval", sels(A, ALL5), 2, [0.0, 10.0, 20.0, 30.0, 40.0], group=2, fn=o_set_interp),
          ec("two keys, linear, at the quarter points", "set_interp_eval", sels(B, [1, 1]), 1, [0.0, 2.0, 4.0, 6.0, 8.0], group=2, fn=o_set_interp),
          ec("two shifted keys, bezier, at the ends and inside", "set_interp_eval", sels(mk([(3, 1), (11, 4)]), [1, 1]), 2, [3.0, 4.0, 7.0, 10.9, 11.0], group=2, tol=TOLB, fn=o_set_interp),
          ec("two keys, constant, just before the second", "set_interp_eval", sels(B, [1, 1]), 0, [0.0, 7.999, 8.0], group=2, fn=o_set_interp),
          Case("evaluating a curve directly with its stored modes", 2, K("eval"), f_curve(with_ip(A, [1, 0, 2, 3, 2])), (), mid5, (), evalvals(with_ip(A, [1, 0, 2, 3, 2]), mid5), (), TOLB)]
    g4 = [rc("mode 10", "set_interp", sels(A, ALL5), [10.0], o_set_interp), rc("mode -1", "set_interp", sels(A, ALL5), [-1.0], o_set_interp),
          rc("evaluating a curve without keys", "eval", EMPTY, [1.0], lambda c, f: ev(c, f)),
          rc("evaluating at a frame that is not a number", "eval", A, [NAN], lambda c, f: ev(c, f)),
          rc("evaluating at an infinite frame", "eval", A, [INF], lambda c, f: ev(c, f)),
          rc("evaluating a curve with equal key frames", "eval", bad_unsorted(), [5.0], lambda c, f: ev(c, f)), rc("evaluating a curve with an infinite handle", "eval", bad_inf(), [1.0], lambda c, f: ev(c, f)),
          rc("evaluating a curve with a handle type out of range", "eval", bad_enum(LT, 5), [1.0], lambda c, f: ev(c, f)), rc("evaluating a curve with extrapolation 2", "eval", bad_ex(), [1.0], lambda c, f: ev(c, f))] + refusals_curve_inputs("set_interp", [1.0], o_set_interp)
    R.append(dict(id="D8-BLENDER-GRAPH-0035", name="SetInterpolation", op="SetInterpolation, EvaluateCurve", const="Set Keyframe Interpolation", cases=cs + g2 + g4,
        what='sets the interpolation mode (constant, linear, Bezier or one of the seven easing curves) of the selected keys only, leaving every other key, handle and setting alone, and the curve then evaluates between its keys by those modes: constant holds the left key\'s value, linear is the straight line, Bezier is the cubic through the keys with the stored handles (handle frames limited to the segment and scaled together when they overreach, a handle pointing backwards or straight up collapsing onto its key) solved on the frame, and the value on a key frame is the key\'s value',
        edge="a single key, evaluation exactly on key frames, two-key curves and a Bezier curve evaluated with stored modes",
        rest="the interpolation menu's own behaviours in the editor (the default mode for new keys, the choice of operator target keys, the handle behaviour of the reference application's Bezier segments), the cubic solve of the reference application and the evaluation of drivers and modifiers"))
    # ------------------------------------------------ GRAPH-0021 Set Keyframe Easing Type
    cs = []
    for lbl, flags, e in [("keys 2 and 4 to out", ODD5, 1), ("all keys to in-out", ALL5, 2), ("no key selected", [0] * 5, 1), ("last key to in", [0, 0, 0, 0, 1], 0)]:
        cs.append(cc(lbl, "set_easing", with_ip(sels(A, flags), [4, 4, 4, 4, 4]), [float(e)], o_set_easing))
    cs.append(cc("stale formula handles of the input stay where they were, selected or not", "set_easing", stale([0, 1, 1, 0, 1], ip=4), [2.0], o_set_easing))
    cs.append(cc("stale formula handles stay when no key is selected", "set_easing", stale([0, 0, 0, 0, 0], ip=5), [1.0], o_set_easing))
    names = {3: "sine", 4: "quad", 5: "cubic", 6: "quart", 7: "quint", 8: "expo", 9: "circ"}
    tv = [0.0, 0.1, 0.25, 0.4, 0.5, 0.6, 0.75, 0.9, 1.0]
    for ip in range(3, 10):
        for e, en in enumerate(["in", "out", "in-out"]):
            cs.append(Case("%s %s at nine fractions" % (names[ip], en), 1, K("ease"), (), (), [float(ip), float(e)] + tv, (), [ease(ip, e, t) for t in tv], (), TOL))
    for ip in (3, 4, 8, 9):
        for e in (0, 1, 2):
            c = with_ip(sels(A, ALL5), [ip] * 5)
            cs.append(ec("a curve of %s keys set to easing %d" % (names[ip], e), "set_easing_eval", c, e, [2.5, 5.0, 12.0, 15.0, 22.5, 28.0, 33.0, 36.0], fn=o_set_easing))
    g2 = []
    for ip in range(3, 10):
        tv2 = [0.0, 0.4999999, 0.5, 0.5000001, 1.0, 1e-9, 1 - 1e-9]
        for e in (0, 1, 2):
            g2.append(Case("%s easing %d at the ends, the middle and next to them" % (names[ip], e), 2, K("ease"), (), (), [float(ip), float(e)] + tv2, (), [ease(ip, e, t) for t in tv2], (), TOL))
    g2.append(ec("a curve whose keys have mixed easing modes keeps the unselected ones", "set_easing_eval", with_ip(sels(A, [1, 0, 1, 0, 0]), [4, 5, 4, 8, 3]), 1, [2.5, 12.0, 22.5, 33.0], group=2, fn=o_set_easing))
    g4 = [Case("interpolation 2 (Bezier) has no easing", 4, K("ease"), (), (), [2.0, 0.0, 0.5]), Case("interpolation 10", 4, K("ease"), (), (), [10.0, 0.0, 0.5]),
          Case("interpolation 0", 4, K("ease"), (), (), [0.0, 0.0, 0.5]), Case("easing 3", 4, K("ease"), (), (), [4.0, 3.0, 0.5]), Case("easing -1", 4, K("ease"), (), (), [4.0, -1.0, 0.5]),
          Case("fraction below 0", 4, K("ease"), (), (), [4.0, 0.0, -0.1]), Case("fraction above 1", 4, K("ease"), (), (), [4.0, 0.0, 1.1]), Case("fraction not a number", 4, K("ease"), (), (), [4.0, 0.0, NAN]),
          rc("setting easing 3", "set_easing", sels(A, ALL5), [3.0], o_set_easing), rc("setting easing -1", "set_easing", sels(A, ALL5), [-1.0], o_set_easing)] + refusals_curve_inputs("set_easing", [1.0], o_set_easing)
    R.append(dict(id="D8-BLENDER-GRAPH-0021", name="SetEasing", op="SetEasing, Ease", const="Set Keyframe Easing Type", cases=cs + g2 + g4,
        what='sets the easing (in, out or in-out) of the selected keys only, and a segment whose left key has an easing interpolation (sine, quad, cubic, quart, quint, expo or circ) runs from the left key\'s value to the right key\'s value along the standard easing function of that mode and easing at the segment fraction',
        edge="the ends of the fraction range, both sides of the in-out midpoint, the exponential special cases at 0 and 1, and keys that keep their own easing when unselected",
        rest="the automatic easing choice of the reference application, easing of Bezier and other modes in the editor, the strength parameters of back and elastic easing, and the key-type and handle interplay of the real editor"))
    # ------------------------------------------------ GRAPH-0024 Set F-Curve Extrapolation
    PAs = [(5, 2), (15, 7), (25, 4), (35, 10), (45, 5)]
    vec5 = mk(PAs, lt=2, rt=2, ex=1)
    lin5 = mk(PAs, ip=1, ex=1)
    cs = [lc("curves 1 and 3 of three to linear", "set_extrap", [withc(A, sel=1), withc(D, sel=0), withc(B, sel=1, ex=0)], [1.0], o_set_extrap),
          lc("the selected curve back to constant", "set_extrap", [withc(vec5, sel=1), withc(lin5, sel=0)], [0.0], o_set_extrap),
          ev_case("vector end handles: the slope of the first and last segment continues", vec5, [-15.0, 0.0, 4.9, 45.0, 46.0, 65.0]),
          ev_case("linear keys: the line through the two end keys continues", lin5, [-15.0, 0.0, 4.9, 45.0, 46.0, 65.0]),
          ev_case("constant extrapolation holds the end values", withc(vec5, ex=0), [-15.0, 0.0, 4.9, 45.0, 46.0, 65.0]),
          ev_case("easing keys use the line through the two end keys", withc(with_ip(vec5, [4, 4, 4, 4, 4]), ex=1), [-7.0, 47.0]),
          ev_case("constant-interpolated keys use the line through the two end keys", withc(with_ip(vec5, [0, 0, 0, 0, 0]), ex=1), [-7.0, 47.0]),
          ev_case("two keys", withc(mk([(3, 1), (11, 4)], ip=1), ex=1), [-8.0, 16.0]),
          ev_case("two Bezier keys with vector handles", withc(mk([(3, 1), (11, 4)], lt=2, rt=2), ex=1), [-8.0, 16.0])]
    cs.append(lc("stale formula handles of selected and unselected curves stay where they were", "set_extrap", [stale(csel=1), stale([1, 0, 1, 0, 0], csel=0), withc(stale(ip=1), sel=1)], [1.0], o_set_extrap))
    fe = free_handles([(4.0, 2.0), (14.0, 6.0)], [((2, 1), (3, 0)), ((-3, 0), (2, -4))])
    fe = withc(fe, ex=1)
    fv = withc(free_handles([(4.0, 2.0), (14.0, 6.0)], [((0, 3), (3, 0)), ((-3, 0), (0, -4))]), ex=1)
    cs += [ev_case("free end handles: the slope is dy/dx of the handle, whichever side of the key it lies on", fe, [-6.0, 2.0, 16.0, 34.0]),
           ev_case("vertical end handles give a flat extrapolation", fv, [-6.0, 2.0, 16.0, 34.0])]
    one_free = withc(free_handles([(5.0, 2.0)], [((-2, -1), (3, 2))]), ex=1)
    g2 = [ev_case("a single key stays constant", withc(S1, ex=1), [-4.0, 5.0, 20.0], group=2),
          ev_case("a single key with sloped handles stays constant", one_free, [-4.0, 5.0, 20.0], group=2),
          ev_case("exactly on the end keys", vec5, [5.0, 45.0], group=2),
          ev_case("just outside the end keys", vec5, [4.999999, 45.000001], group=2),
          lc("an empty list", "set_extrap", [], [1.0], o_set_extrap, group=2),
          lc("a selected curve without keys takes the setting", "set_extrap", [withc(EMPTY, sel=1)], [1.0], o_set_extrap, group=2)]
    g4 = [lrc("mode 2", "set_extrap", [withc(A, sel=1)], [2.0], o_set_extrap), lrc("mode -1", "set_extrap", [withc(A, sel=1)], [-1.0], o_set_extrap),
          lrc("a curve with unsorted keys in the list", "set_extrap", [withc(A, sel=1), bad_unsorted()], [1.0], o_set_extrap),
          rc("evaluating an empty curve", "eval", withc(EMPTY, ex=1), [3.0], lambda c, f: ev(c, f))]
    R.append(dict(id="D8-BLENDER-GRAPH-0024", name="SetExtrapolation", op="SetExtrapolation, EvaluateCurve", const="Set F-Curve Extrapolation", cases=cs + g2 + g4,
        what='sets the extrapolation mode (constant or linear) of the selected curves only, and a curve evaluated outside its first and last key continues the end value (constant) or continues along the slope of the end key\'s outer handle when the end key is Bezier (zero for a vertical handle) and otherwise along the line through the two end keys (a single key stays constant); a frame on an end key gives that key\'s value',
        edge="a single key, frames on and just outside the end keys, an empty list and a selected curve without keys",
        rest="cyclic and repeating extrapolation modes, the effect of curve modifiers on extrapolation, the handle interpretation of the reference application's linear extrapolation, and the editor's selection of which curves are affected"))
    return R


def find_tie_case():
    """a curve and margin where removing the earliest of several equally deviating keys gives another result than removing the last one"""
    import itertools
    def run(c, margin, last):
        ks = [k[:] for k in c["keys"]]
        while True:
            cand = [(abs(ks[i][Y] - lerp(ks[i - 1], ks[i + 1], ks[i][X])), i) for i in range(1, len(ks) - 1) if ks[i][SL]]
            if not cand: break
            m = min(d for d, _ in cand)
            if m > margin: break
            pick = max(i for d, i in cand if d == m) if last else min(i for d, i in cand if d == m)
            del ks[pick]
        return [k[X] for k in ks]
    for ys in itertools.product([0, 1, 2, 3], repeat=5):
        c = mk([(i, ys[i]) for i in range(5)], ip=1, sels=[1] * 5)
        for margin in (0.5, 1.0):
            first, last = run(c, margin, False), run(c, margin, True)
            if first != last:
                return (c, margin)
    raise AssertionError("no tie case found")


def rows_b():
    R = []
    # ------------------------------------------------ GRAPH-0033 Set Keyframe Handle Type
    F5 = free_handles(PA, [((-3, -1), (2, 2)), ((-2, 1), (4, -1)), ((-4, 0), (3, 1)), ((-1, -2), (2, 2)), ((-3, 1), (2, 0))])
    cs = []
    for t, tn in [(4, "auto-clamped"), (3, "auto"), (2, "vector"), (1, "aligned"), (0, "free")]:
        for side, sn in [(2, "both sides"), (0, "left sides"), (1, "right sides")]:
            cs.append(cc("%s on %s of every key" % (tn, sn), "handle_type", sels(F5, ALL5), [float(t), float(side)], o_handle_type))
    for t in (4, 3, 2, 1):
        cs.append(cc("type %d on keys 2 and 4 only" % t, "handle_type", sels(F5, ODD5), [float(t), 2.0], o_handle_type))
    PAo = [(3, 1.5), (13, 6.5), (23, 3.5), (33, 9.5), (43, 4.5)]
    F5o = free_handles(PAo, [((-3, -1), (2, 2)), ((-2, 1), (4, -1)), ((-4, 0), (3, 1)), ((-1, -2), (2, 2)), ((-3, 1), (2, 0))])
    for t, tn in [(4, "auto-clamped"), (3, "auto"), (2, "vector"), (1, "aligned")]:
        for side, sn in [(2, "both sides"), (0, "left sides"), (1, "right sides")]:
            cs.append(cc("%s on %s of every key, curve away from the origin" % (tn, sn), "handle_type", sels(F5o, ALL5), [float(t), float(side)], o_handle_type))
    ASL = free_handles(PA, [((-3, -1), (2, 2)), ((-2, 1), (4, -1)), ((-4, 0), (3, 1)), ((-1, -2), (2, 2)), ((-3, 1), (2, 0))], types=(1, 1))
    cs.append(cc("aligned on both sides: the left handle follows the right one, keeping its length", "handle_type", sels(ASL, ALL5), [1.0, 2.0], o_handle_type))
    ASR = setk(setk(F5, 1, lt=3), 2, lt=0)
    cs.append(cc("aligned on the right side only: the right handle follows the left one", "handle_type", sels(ASR, [0, 1, 1, 0, 0]), [1.0, 1.0], o_handle_type))
    cs.append(cc("aligned left with the right handle of another type", "handle_type", sels(setk(F5, 2, rt=2), [0, 0, 1, 0, 0]), [1.0, 0.0], o_handle_type))
    g2 = []
    flat = mk([(0, 1), (5, 3), (10, 3), (15, 3), (20, 0)], lt=0, rt=0)
    g2.append(cc("auto-clamped on a flat stretch and its ends keeps the slope zero where a neighbour is level", "handle_type", sels(flat, ALL5), [4.0, 2.0], o_handle_type, group=2))
    g2.append(cc("auto on the same flat stretch follows the neighbour slope", "handle_type", sels(flat, ALL5), [3.0, 2.0], o_handle_type, group=2))
    rampk = mk([(0, 0), (4, 2), (8, 3), (12, 7)], lt=0, rt=0)
    g2.append(cc("auto-clamped on a monotone run keeps the slope between the neighbours", "handle_type", sels(rampk, [1, 1, 1, 1]), [4.0, 2.0], o_handle_type, group=2))
    g2.append(cc("auto-clamped at a minimum and a maximum", "handle_type", sels(mk([(0, 2), (3, 0), (6, 4), (9, 1)], lt=0, rt=0), [1, 1, 1, 1]), [4.0, 2.0], o_handle_type, group=2))
    g2.append(cc("a single key: vector, auto and aligned put the handles on the key", "handle_type", sels(withc(mk([(5, 2)], lt=0, rt=0, calc=False), keys=[key(5, 2, lt=0, rt=0, sel=1, lh=(4, 1), rh=(7, 3))]), [1]), [2.0, 2.0], o_handle_type, group=2))
    g2.append(cc("a single key set to auto", "handle_type", sels(withc(mk([(5, 2)], lt=0, rt=0, calc=False), keys=[key(5, 2, lt=0, rt=0, sel=1, lh=(4, 1), rh=(7, 3))]), [1]), [3.0, 2.0], o_handle_type, group=2))
    g2.append(cc("two keys: the end handles of each reach a third of the way", "handle_type", sels(mk([(0, 1), (9, 4)], lt=0, rt=0, calc=False), [1, 1]), [4.0, 2.0], o_handle_type, group=2))
    g2.append(cc("two keys, vector", "handle_type", sels(mk([(0, 1), (9, 4)], lt=0, rt=0, calc=False), [1, 1]), [2.0, 2.0], o_handle_type, group=2))
    g2.append(cc("a curve without keys", "handle_type", EMPTY, [3.0, 2.0], o_handle_type, group=2))
    g2.append(cc("aligned handle with a zero-length opposite handle stays put", "handle_type", sels(free_handles([(0.0, 0.0), (6.0, 1.0)], [((-2, 1), (0, 0)), ((-2, 0), (2, 0))]), [1, 0]), [1.0, 0.0], o_handle_type, group=2))
    g2.append(cc("aligned handle follows a short opposite handle (0.5 long)", "handle_type", sels(free_handles([(0.0, 0.0), (6.0, 1.0)], [((-2, 1), (0.5, 0)), ((-2, 0), (2, 0))]), [1, 0]), [1.0, 0.0], o_handle_type, group=2))
    g2.append(cc("aligned right handle follows a short left handle (0.3 long)", "handle_type", sels(free_handles([(0.0, 0.0), (6.0, 1.0)], [((-0.3, 0), (2, 1)), ((-2, 0), (2, 0))]), [1, 0]), [1.0, 1.0], o_handle_type, group=2))
    g2.append(cc("aligned right handle with a zero-length left handle stays put", "handle_type", sels(free_handles([(0.0, 0.0), (6.0, 1.0)], [((0, 0), (2, 1)), ((-2, 0), (2, 0))]), [1, 0]), [1.0, 1.0], o_handle_type, group=2))
    g4 = [rc("type 5 with no key selected", "handle_type", F5, [5.0, 2.0], o_handle_type), rc("side 3 with no key selected", "handle_type", F5, [3.0, 3.0], o_handle_type), rc("type -1 with no key selected", "handle_type", F5, [-1.0, 2.0], o_handle_type), rc("side -1 with no key selected", "handle_type", F5, [3.0, -1.0], o_handle_type),
          rc("a selected key with an invalid handle type is refused even though the new type is valid", "handle_type", sels(withc(bad_enum(LT, 5)), [1, 1]), [3.0, 2.0], o_handle_type),
          rc("type 5", "handle_type", sels(F5, ALL5), [5.0, 2.0], o_handle_type), rc("type -1", "handle_type", sels(F5, ALL5), [-1.0, 2.0], o_handle_type),
          rc("side 3", "handle_type", sels(F5, ALL5), [3.0, 3.0], o_handle_type), rc("side -1", "handle_type", sels(F5, ALL5), [3.0, -1.0], o_handle_type)] + refusals_curve_inputs("handle_type", [3.0, 2.0], o_handle_type)
    R.append(dict(id="D8-BLENDER-GRAPH-0033", name="SetHandleType", op="SetHandleType, RecalcHandles", const="Set Keyframe Handle Type", cases=cs + g2 + g4,
        what='sets the handle type (free, aligned, vector, auto or auto-clamped) of the left, the right or both handles of the selected keys, then recomputes every handle whose type is a formula: vector puts the handle a third of the way to the neighbouring key (an end key mirrors the handle of its other side), auto puts both handles on the line with the slope between the neighbours at a third of the frame distance to each (slope 0 at an end key), auto-clamped is auto with slope 0 at a key whose value is at least the value of both neighbours or at most the value of both neighbours (ties included), and aligned turns the handle to point away from the opposite one keeping its own length (the left follows the right when both are aligned); free handles keep their place',
        edge="single-key and two-key curves, flat stretches, extremes, an aligned handle next to a zero-length handle and a curve without keys",
        rest="the handle display and selection of the editor, the smoothing options of the reference application (such as the overshoot limit of auto handles), animation-driven auto handles at cyclic curves, and the exact auto-handle formula of the reference application"))
    # ------------------------------------------------ GRAPH-0008 Clean Keyframes
    ramp = mk([(0, 0), (4, 1), (8, 3), (12, 3), (16, 3), (20, 4)])
    drift = mk([(0, 0), (2, 0.2), (4, 0.4), (6, 0.6), (8, 0.8), (10, 1.0)], ip=1)
    cs = [cc("threshold 0 removes keys exactly on the line between their neighbours", "clean", sels(ramp, [1] * 6), [0.0], o_clean),
          cc("threshold 0.5 removes a key whose deviation equals it", "clean", sels(ramp, [1] * 6), [0.5], o_clean),
          cc("threshold just below that deviation keeps the key", "clean", sels(ramp, [1] * 6), [0.4999], o_clean),
          cc("a large threshold leaves the two end keys", "clean", sels(ramp, [1] * 6), [10.0], o_clean),
          cc("only selected keys are removed", "clean", sels(ramp, [0, 0, 1, 1, 0, 0]), [10.0], o_clean),
          cc("a drifting ramp: each removal is judged from the last kept key", "clean", sels(drift, [1] * 6), [0.1], o_clean),
          cc("the same ramp with a smaller threshold", "clean", sels(drift, [1] * 6), [0.05], o_clean),
          cc("a flat run of equal values", "clean", sels(mk([(0, 2), (3, 2), (6, 2), (9, 2), (12, 5)]), [1] * 5), [0.0], o_clean),
          cc("auto-clamped handles are recomputed after the removal", "clean", sels(D, [1] * 6), [1.0], o_clean),
          cc("first and last keys are never removed even when selected", "clean", sels(mk([(0, 1), (5, 1), (10, 1)]), [1, 1, 1]), [0.0], o_clean)]
    g2 = [cc("a curve of two keys", "clean", sels(B, [1, 1]), [5.0], o_clean, group=2), cc("a curve of one key", "clean", sels(S1, [1]), [5.0], o_clean, group=2),
          cc("no key selected", "clean", sels(ramp, [0] * 6), [10.0], o_clean, group=2), cc("a curve without keys", "clean", EMPTY, [1.0], o_clean, group=2),
          cc("the last interior key next to an unselected end key", "clean", sels(ramp, [0, 0, 0, 0, 1, 0]), [0.0], o_clean, group=2),
          cc("the first interior key next to an unselected end key", "clean", sels(ramp, [0, 1, 0, 0, 0, 0]), [10.0], o_clean, group=2)]
    badmid = [key(0, 0), key(5, 1, sel=1), key(10, 2)]
    badmid[1][LY] = INF
    badmid_c = {"sel": 0, "ex": 0, "keys": badmid}
    badtype_c = {"sel": 0, "ex": 0, "keys": [key(0, 0), key(5, 1, sel=1, lt=7), key(10, 2)]}
    g4 = [rc("an invalid key that the clean would remove", "clean", badmid_c, [5.0], o_clean), rc("a key with an invalid handle type that the clean would remove", "clean", badtype_c, [5.0], o_clean),
          rc("negative threshold", "clean", ramp, [-0.1], o_clean), rc("threshold not a number", "clean", ramp, [NAN], o_clean), rc("infinite threshold", "clean", ramp, [INF], o_clean)] + refusals_curve_inputs("clean", [0.5], o_clean)
    R.append(dict(id="D8-BLENDER-GRAPH-0008", name="CleanKeys", op="CleanKeys", const="Clean Keyframes", cases=cs + g2 + g4,
        what='removes a selected interior key when its value is within the threshold of the straight line (in frame and value) from the last key kept before it to the next key of the curve (a deviation equal to the threshold counts as within), going from the first key to the last, never removes the first or last key or an unselected key, and recomputes the formula handles afterwards',
        edge="curves of zero, one and two keys, no selection, and selected keys next to unselected end keys",
        rest="the channel-clean option and the removal of curves that become flat, the reference application's own deviation measure and handle test, the effect on keys of other types, and its undo step"))
    # ------------------------------------------------ GRAPH-0013 Decimate Keyframes
    tie = find_tie_case()
    dec = mk([(0, 0), (1, 1), (2, 1.2), (3, 3), (4, 3.1), (5, 3.0), (6, 6), (7, 2)])
    cs = [cc("margin 0 removes only keys exactly on their neighbours' line", "decimate", sels(mk([(0, 0), (1, 1), (2, 2), (3, 5), (4, 5)]), [1] * 5), [0.0], o_decimate),
          cc("margin 0.5 removes the keys in order of smallness", "decimate", sels(dec, [1] * 8), [0.5], o_decimate),
          cc("margin 0.1 removes less", "decimate", sels(dec, [1] * 8), [0.1], o_decimate),
          cc("margin 2 removes more", "decimate", sels(dec, [1] * 8), [2.0], o_decimate),
          cc("margin 100 keeps only the end keys", "decimate", sels(dec, [1] * 8), [100.0], o_decimate),
          cc("only selected keys are candidates", "decimate", sels(dec, [0, 1, 1, 0, 0, 1, 0, 0]), [100.0], o_decimate),
          cc("deviations are measured against the neighbours that remain", "decimate", sels(mk([(0, 0), (1, 1), (2, 2), (3, 3.5), (4, 3)], ip=1), [1] * 5), [0.6], o_decimate),
          cc("equal deviations: the earlier key goes first", "decimate", sels(mk([(0, 0), (2, 1), (4, 0), (6, 1), (8, 0)], ip=1), [1] * 5), [1.0], o_decimate),
          cc("equal smallest deviations with different consequences: the earliest key goes first", "decimate", tie[0], [tie[1]], o_decimate),
          cc("a deviation exactly equal to the margin is removed", "decimate", sels(mk([(0, 0), (4, 1), (8, 3), (12, 3)], ip=1), [1] * 4), [0.5], o_decimate)]
    g2 = [cc("a curve of two keys", "decimate", sels(B, [1, 1]), [5.0], o_decimate, group=2), cc("a curve of one key", "decimate", sels(S1, [1]), [5.0], o_decimate, group=2),
          cc("no key selected", "decimate", sels(dec, [0] * 8), [100.0], o_decimate, group=2), cc("a curve without keys", "decimate", EMPTY, [1.0], o_decimate, group=2),
          cc("three keys, the middle removed", "decimate", sels(mk([(0, 0), (3, 1), (6, 2)], ip=1), [1, 1, 1]), [0.0], o_decimate, group=2),
          cc("a margin just below the smallest deviation removes nothing", "decimate", sels(mk([(0, 0), (4, 1), (8, 3)], ip=1), [1, 1, 1]), [0.9999], o_decimate, group=2)]
    g4 = [rc("an invalid key that the decimation would remove", "decimate", badmid_c, [5.0], o_decimate), rc("a key with an invalid handle type that the decimation would remove", "decimate", badtype_c, [5.0], o_decimate),
          rc("negative margin", "decimate", dec, [-1.0], o_decimate), rc("margin not a number", "decimate", dec, [NAN], o_decimate), rc("infinite margin", "decimate", dec, [INF], o_decimate)] + refusals_curve_inputs("decimate", [0.5], o_decimate)
    R.append(dict(id="D8-BLENDER-GRAPH-0013", name="DecimateKeys", op="DecimateKeys", const="Decimate Keyframes", cases=cs + g2 + g4,
        what='repeatedly removes the selected interior key whose value is closest to the straight line between its present neighbours (the earlier key when two are equally close) for as long as that distance is not more than the error margin, never removes the first or last key or an unselected key, and recomputes the formula handles afterwards',
        edge="curves of zero, one, two and three keys, no selection, and a margin just below the smallest deviation",
        rest="the ratio mode of the reference application's decimate, its own error measure, the choice of channels and the reference application's own order of removal"))
    # ------------------------------------------------ GRAPH-0030 Gaussian Smooth
    gz = mk([(0, 0), (1, 4), (2, 0), (3, 4), (4, 0), (5, 4), (6, 0)])
    cs = [cc("sigma 1, radius 2, every key", "gauss", sels(gz, [1] * 7), [1.0, 2.0], o_gauss, tol=1e-10),
          cc("sigma 0.5, radius 1", "gauss", sels(gz, [1] * 7), [0.5, 1.0], o_gauss, tol=1e-10),
          cc("sigma 3, radius 3: a wide window is a near average", "gauss", sels(gz, [1] * 7), [3.0, 3.0], o_gauss, tol=1e-10),
          cc("sigma 1, radius 6 reaches the whole curve", "gauss", sels(gz, [1] * 7), [1.0, 6.0], o_gauss, tol=1e-10),
          cc("only selected keys change, all keys are read as they were", "gauss", sels(gz, [0, 1, 1, 0, 1, 0, 0]), [1.0, 2.0], o_gauss, tol=1e-10),
          cc("a ramp with a step", "gauss", sels(mk([(0, 0), (2, 0), (3, 10), (5, 10), (9, 10)]), [1] * 5), [0.8, 2.0], o_gauss, tol=1e-10),
          cc("a constant curve is unchanged", "gauss", sels(mk([(0, 3), (2, 3), (3, 3), (5, 3)]), [1] * 4), [1.0, 1.0], o_gauss, tol=1e-10),
          cc("uneven frames do not enter the weights", "gauss", sels(D, [1] * 6), [1.0, 2.0], o_gauss, tol=1e-10)]
    g2 = [cc("a single key", "gauss", sels(S1, [1]), [1.0, 1.0], o_gauss, group=2), cc("two keys, radius larger than the curve", "gauss", sels(B, [1, 1]), [1.0, 5.0], o_gauss, group=2, tol=1e-10),
          cc("no key selected", "gauss", sels(gz, [0] * 7), [1.0, 2.0], o_gauss, group=2), cc("a curve without keys", "gauss", EMPTY, [1.0, 1.0], o_gauss, group=2),
          cc("radius 1 at the ends", "gauss", sels(gz, [1, 0, 0, 0, 0, 0, 1]), [1.0, 1.0], o_gauss, group=2, tol=1e-10)]
    g4 = [rc("sigma 0", "gauss", gz, [0.0, 1.0], o_gauss), rc("negative sigma", "gauss", gz, [-1.0, 1.0], o_gauss), rc("sigma not a number", "gauss", gz, [NAN, 1.0], o_gauss),
          rc("radius 0", "gauss", gz, [1.0, 0.0], o_gauss), rc("negative radius", "gauss", gz, [1.0, -1.0], o_gauss), rc("infinite sigma", "gauss", gz, [INF, 1.0], o_gauss)] + refusals_curve_inputs("gauss", [1.0, 1.0], o_gauss)
    R.append(dict(id="D8-BLENDER-GRAPH-0030", name="GaussianSmooth", op="GaussianSmooth", const="Gaussian Smooth", cases=cs + g2 + g4,
        what='replaces the value of each selected key by the weighted mean of the values of the keys within the radius (counted in keys, cut off at the ends of the curve) with weights exp(-d^2 / (2 sigma^2)) for key distance d, reading every value as it was before the operation, keeps frames, moves the handles with their key and recomputes the formula handles afterwards',
        edge="curves of zero, one and two keys, a radius larger than the curve, no selection and the cut-off at both ends",
        rest="the filter-width and sigma conventions of the reference application (its width is in frames, not keys), its handling of unselected neighbours and of curve ends, and the other smoothing filters"))
    return R


def rows_c():
    R = []
    # ------------------------------------------------ GRAPH-0038 Keys to Samples
    def k2s(label, c, a, b, group=1, tol=TOL):
        return Case(label, group, K("k2s"), f_curve(c), (), [float(a), float(b)], (), o_k2s(c, a, b), (), tol)
    cs = [k2s("bezier curve, one value per frame over the key range", A, 0, 40, tol=TOLB), k2s("linear keys at every frame", mk(PD, ip=1), 0, 10),
          k2s("constant keys", mk(PD, ip=0), 0, 10), k2s("quad keys, a window inside the range", with_ip(A, [4] * 5), 5, 25),
          k2s("extrapolated linear before and after the keys", withc(mk(PD, ip=1), ex=1), -3, 14), k2s("frames before the first key hold its value", mk(PD, ip=1), -4, 2),
          k2s("expo in-out keys", setk(setk(with_ip(A, [8] * 5), 1, ea=2), 3, ea=1), 0, 40)]
    g2 = [k2s("a single frame", A, 12, 12, group=2, tol=TOLB), k2s("a single key curve", S1, 0, 9, group=2), k2s("negative frames", mk([(-5, 1), (5, 3)], ip=1), -6, 6, group=2),
          k2s("the first and last key frames", mk(PD, ip=1), 0, 10, group=2), k2s("the longest range, 4096 frames beyond the first", withc(mk(PD, ip=1), ex=1), -50, 4046, group=2), k2s("a long range at large frame numbers", withc(mk(PD, ip=1), ex=1), 4000, 4090, group=2), k2s("a range of the longest length at large frame numbers", withc(mk(PD, ip=0), ex=0), 5000, 9096, group=2)]
    g4 = [rc("last frame before the first", "k2s", A, [10.0, 9.0], lambda c, a, b: o_k2s(c, int(a), int(b))), rc("a range of 4097 frames beyond the first", "k2s", mk(PD, ip=1), [0.0, 4097.0], lambda c, a, b: o_k2s(c, int(a), int(b))), rc("a late range of the same length", "k2s", mk(PD, ip=1), [5000.0, 9097.0], lambda c, a, b: o_k2s(c, int(a), int(b))),
          rc("a curve without keys", "k2s", EMPTY, [0.0, 3.0], lambda c, a, b: o_k2s(c, int(a), int(b)))]
    R.append(dict(id="D8-BLENDER-GRAPH-0038", name="KeysToSamples", op="KeysToSamples", const="Keys to Samples", cases=cs + g2 + g4,
        what='turns the curve into one value per whole frame from the first to the last frame asked for, each value being the curve\'s evaluation at that frame (extrapolation included), and refuses a range that is empty or spans more than 4096 frames',
        edge="a single frame, a one-key curve, negative frames and the frames of the end keys",
        rest="the sampled-curve storage of the reference application and its handling of the selected range, key removal and the setting of the new samples as the curve's own data, and the return of baked samples as editable keys"))
    # ------------------------------------------------ GRAPH-0046 Samples to Keys
    def s2k(label, first, vals, group=1, tol=TOL):
        return Case(label, group, K("s2k"), [float(first)] + vals, (), (), (), f_curve(o_s2k(first, vals)), (), tol)
    cs = [s2k("five samples with a peak", 0, [0.0, 2.0, 5.0, 3.0, 4.0]), s2k("starting at frame 10", 10, [1.0, 1.0, 1.0, 6.0, 0.5, 0.25]), s2k("negative first frame", -3, [4.0, -2.0, 7.0]),
          s2k("a monotone run", 1, [0.0, 1.0, 2.0, 3.0, 5.0, 8.0]), s2k("a valley and a hill", 0, [3.0, 1.0, 1.0, 4.0, 4.0, 2.0, 0.0])]
    g2 = [s2k("a single sample", 7, [2.5], group=2), s2k("two samples", 0, [1.0, 3.0], group=2), s2k("three equal samples", 0, [2.0, 2.0, 2.0], group=2)]
    g4 = [Case("no samples", 4, K("s2k"), [0.0]), Case("a sample that is not a number", 4, K("s2k"), [0.0, 1.0, NAN, 2.0]), Case("an infinite sample", 4, K("s2k"), [0.0, INF])]
    R.append(dict(id="D8-BLENDER-GRAPH-0046", name="SamplesToKeys", op="SamplesToKeys", const="Samples to Keys", cases=cs + g2 + g4,
        what='turns a run of values at consecutive whole frames starting at a given frame into a curve with one selected Bezier key per value at that frame, with auto-clamped handles on both sides and constant extrapolation, and refuses an empty run or a value that is not finite',
        edge="a single sample, two samples and a run of equal samples",
        rest="the sampled-curve storage and the selection of the range of the reference application, key thinning of the converted curve and the handle types the reference application chooses for converted keys"))
    # ------------------------------------------------ GRAPH-0022 Equalize Handles
    EQ = free_handles([(0.0, 0.0), (10.0, 4.0), (20.0, 1.0)], [((-2, -1), (3, 1.5)), ((-4, 2), (5, -3)), ((-1, 0.5), (2, 2))])
    cs = [cc("both sides of the selected keys to length 2", "equalize", sels(EQ, ALL5[:3]), [2.0, 2.0], o_equalize),
          cc("left side only to length 6", "equalize", sels(EQ, ALL5[:3]), [0.0, 6.0], o_equalize),
          cc("right side only to length 1", "equalize", sels(EQ, ALL5[:3]), [1.0, 1.0], o_equalize),
          cc("only the selected key", "equalize", sels(EQ, [0, 1, 0]), [2.0, 3.0], o_equalize),
          cc("length 0 collapses the handle onto its key", "equalize", sels(EQ, ALL5[:3]), [2.0, 0.0], o_equalize)]
    vertical = free_handles([(0.0, 0.0), (10.0, 4.0)], [((0, 2), (0, -3)), ((-4, 2), (5, -3))])
    cs += [cc("stale automatic and vector handles: the unselected keys and the side not asked for stay where they were", "equalize", stale([0, 1, 0, 1, 0]), [0.0, 2.0], o_equalize),
           cc("stale handles of a selected key: only the handles of the asked side are changed", "equalize", stale([1, 1, 0, 0, 1]), [1.0, 1.5], o_equalize)]
    g2 = [cc("a vertical handle keeps its place", "equalize", sels(vertical, [1, 1]), [2.0, 2.0], o_equalize, group=2),
          cc("a handle lying on the wrong side of its key is made the right length on the same side", "equalize", sels(free_handles([(0.0, 0.0), (10.0, 4.0)], [((2, 1), (-3, 2)), ((4, 2), (-5, -3))]), [1, 1]), [2.0, 2.0], o_equalize, group=2),
          cc("no key selected", "equalize", sels(EQ, [0, 0, 0]), [2.0, 2.0], o_equalize, group=2), cc("no key selected on a curve with stale handles", "equalize", stale([0, 0, 0, 0, 0]), [2.0, 2.0], o_equalize, group=2), cc("a curve without keys", "equalize", EMPTY, [2.0, 2.0], o_equalize, group=2),
          cc("handles already of that length", "equalize", sels(free_handles([(0.0, 0.0), (10.0, 4.0)], [((-2, -1), (2, 1)), ((-2, 0), (2, 0))]), [1, 1]), [2.0, 2.0], o_equalize, group=2)]
    g4 = [rc("side 3", "equalize", EQ, [3.0, 2.0], o_equalize), rc("side -1", "equalize", EQ, [-1.0, 2.0], o_equalize), rc("negative length", "equalize", EQ, [2.0, -1.0], o_equalize),
          rc("length not a number", "equalize", EQ, [2.0, NAN], o_equalize), rc("infinite length", "equalize", EQ, [2.0, INF], o_equalize)] + refusals_curve_inputs("equalize", [2.0, 2.0], o_equalize)
    R.append(dict(id="D8-BLENDER-GRAPH-0022", name="EqualizeHandles", op="EqualizeHandles", const="Equalize Handles", cases=cs + g2 + g4,
        what='gives the left, the right or both handles of the selected keys the stated length along the frame axis on its own side of the key, scaling its value offset from the key by the factor length divided by its old frame extent (a handle on the correct side of its key keeps its direction; one on the wrong side is moved to the correct side with its scaled value offset), leaves a handle that has no frame extent and every unselected key alone, and changes no key, no handle type and no other handle (handles of the input that are away from their formula position stay where they are)',
        edge="a vertical handle, a handle on the wrong side of its key, no selection, a curve without keys and handles that already have the length",
        rest="the reference application's length semantics (it may scale the handle by its own length rather than its frame extent), the handling of aligned and auto handle types after the change, and the editor's choice of the side"))
    # ------------------------------------------------ GRAPH-0041 Mirror Keys
    MK = mk([(0, 1), (10, 4), (20, -2), (30, 5)], lt=0, rt=0, calc=False)
    MKf = free_handles([(0.0, 1.0), (10.0, 4.0), (20.0, -2.0), (30.0, 5.0)], [((-2, 0), (3, 1)), ((-4, 1), (2, 3)), ((-3, -1), (5, 0)), ((-1, 2), (4, -2))])
    MKt = setk(setk(MKf, 1, lt=2, rt=0), 2, lt=1, rt=3)
    cs = [cc("frames of every key about frame 15", "mirror", sels(MKf, [1] * 4), [0.0, 15.0], o_mirror),
          cc("frames of every key about frame 0 reverse the curve", "mirror", sels(MKf, [1] * 4), [0.0, 0.0], o_mirror),
          cc("frames of the selected keys about their own mean", "mirror", sels(MKf, [0, 1, 1, 0]), [0.0, 15.0], o_mirror),
          cc("handle types swap sides with the handles", "mirror", sels(MKt, [1] * 4), [0.0, 10.0], o_mirror),
          cc("values of every key about 2", "mirror", sels(MKf, [1] * 4), [1.0, 2.0], o_mirror),
          cc("values of one key about 0", "mirror", sels(MKf, [0, 0, 1, 0]), [1.0, 0.0], o_mirror),
          cc("values with formula handles are recomputed", "mirror", sels(A, ALL5), [1.0, 4.0], o_mirror),
          cc("a selected key moves past an unselected one and the curve is re-sorted", "mirror", sels(MKf, [1, 0, 0, 0]), [0.0, 12.0], o_mirror)]
    g2 = [cc("a single key", "mirror", sels(S1, [1]), [0.0, 5.0], o_mirror, group=2), cc("no key selected", "mirror", sels(MKf, [0] * 4), [0.0, 5.0], o_mirror, group=2),
          cc("a curve without keys", "mirror", EMPTY, [1.0, 5.0], o_mirror, group=2), cc("a key on the mirror line stays", "mirror", sels(MKf, [0, 1, 0, 0]), [0.0, 10.0], o_mirror, group=2),
          cc("a negative centre", "mirror", sels(MKf, [1] * 4), [0.0, -10.0], o_mirror, group=2)]
    g4 = [rc("axis 2", "mirror", MKf, [2.0, 0.0], o_mirror), rc("axis -1", "mirror", MKf, [-1.0, 0.0], o_mirror), rc("centre not a number", "mirror", MKf, [0.0, NAN], o_mirror),
          rc("infinite centre", "mirror", MKf, [1.0, INF], o_mirror),
          rc("a mirrored key lands on an unselected key", "mirror", sels(MKf, [0, 1, 0, 0]), [0.0, 5.0], o_mirror),
          rc("a curve whose frames run backwards is refused although the mirror would sort it", "mirror", {"sel": 0, "ex": 0, "keys": [key(9, 1, sel=1), key(5, 2, sel=1), key(1, 3, sel=1)]}, [0.0, 0.0], o_mirror)] + refusals_curve_inputs("mirror", [0.0, 5.0], o_mirror)
    R.append(dict(id="D8-BLENDER-GRAPH-0041", name="MirrorKeys", op="MirrorKeys", const="Mirror Keys", cases=cs + g2 + g4,
        what='mirrors the frames (axis 0) or the values (axis 1) of the selected keys about a centre, taking the handles with them (a frame mirror swaps the left and right handles and their types), sorts the keys by frame, recomputes the formula handles, and refuses a mirror that puts two keys on one frame',
        edge="a single key, no selection, a key on the mirror line, a negative centre and a curve without keys",
        rest="the reference application's mirror centre choices (current frame, cursor value, selected key, the zero line), mirroring of unselected handles of selected keys, and the editing of curves that are part of a group"))
    # ------------------------------------------------ GRAPH-0064 Time Offset Keyframes
    TO = mk([(0, 1), (10, 4), (20, -2), (30, 5), (40, 0)])
    TOf = free_handles([(0.0, 1.0), (10.0, 4.0), (20.0, -2.0), (30.0, 5.0)], [((-2, 0), (3, 1)), ((-4, 1), (2, 3)), ((-3, -1), (5, 0)), ((-1, 2), (4, -2))])
    cs = [cc("the first selected key goes to frame 100", "time_offset", sels(TO, [0, 1, 1, 0, 0]), [100.0], o_time_offset),
          cc("a move to an earlier frame", "time_offset", sels(TO, [0, 0, 1, 1, 0]), [5.0], o_time_offset),
          cc("a move onto the key's own frame changes nothing", "time_offset", sels(TO, [0, 1, 0, 1, 0]), [10.0], o_time_offset),
          cc("free handles move with their key", "time_offset", sels(TOf, [0, 1, 0, 0]), [14.5], o_time_offset),
          cc("a block of keys passes an unselected key and the curve is re-sorted", "time_offset", sels(TO, [1, 1, 0, 0, 0]), [25.0], o_time_offset),
          cc("every key selected moves the whole curve", "time_offset", sels(TO, ALL5), [-7.0], o_time_offset),
          cc("a fractional frame", "time_offset", sels(TO, [0, 0, 0, 1, 0]), [12.25], o_time_offset)]
    g2 = [cc("no key selected leaves the curve as it is", "time_offset", sels(TO, [0] * 5), [50.0], o_time_offset, group=2), cc("a single key", "time_offset", sels(S1, [1]), [9.0], o_time_offset, group=2),
          cc("a curve without keys", "time_offset", EMPTY, [3.0], o_time_offset, group=2), cc("selection of the last key only", "time_offset", sels(TO, [0, 0, 0, 0, 1]), [-5.0], o_time_offset, group=2),
          cc("no key selected leaves stale automatic handles as they are", "time_offset", sels(mk(PA, calc=False), [0] * 5), [50.0], o_time_offset, group=2)]
    g4 = [rc("frame not a number", "time_offset", TO, [NAN], o_time_offset), rc("infinite frame", "time_offset", TO, [INF], o_time_offset),
          rc("the moved key lands on an unselected key", "time_offset", sels(TO, [0, 1, 0, 0, 0]), [20.0], o_time_offset),
          rc("a curve whose frames run backwards is refused although the move would sort it", "time_offset", {"sel": 0, "ex": 0, "keys": [key(10, 1, sel=1), key(2, 2)]}, [0.0], o_time_offset)] + refusals_curve_inputs("time_offset", [3.0], o_time_offset)
    R.append(dict(id="D8-BLENDER-GRAPH-0064", name="TimeOffset", op="TimeOffsetKeys", const="Time Offset Keyframes", cases=cs + g2 + g4,
        what='moves the selected keys, with their handles, by the same amount so that the earliest selected key lands on the given frame, keeps their values, sorts the keys by frame, recomputes the formula handles, leaves the curve alone when no key is selected and refuses a move that puts two keys on one frame',
        edge="no selection, a single key, a curve without keys and a move of the last key",
        rest="the frame-offset modes of the reference application (relative to the current frame, to the first selected key per curve or per channel), the snapping of the result and the keys of other curves of the same channel group"))
    return R


def rows_d():
    R = []
    PP = mk([(0, 0), (10, 5), (20, 2), (30, 8), (40, 3)])
    PPl = mk([(0, 0), (10, 5), (20, 2), (30, 8), (40, 3)], ip=1, lt=0, rt=0, calc=False)
    PPf = free_handles(PA, [((-3, -1), (2, 2)), ((-2, 1), (4, -1)), ((-4, 0), (3, 1)), ((-1, -2), (2, 2)), ((-3, 1), (2, 0))])
    # ------------------------------------------------ GRAPH-0044 Push Pull Keyframes
    cs = [cc("factor 1 pushes each key away from the line between its neighbours", "pushpull", sels(PP, [0, 1, 1, 1, 0]), [1.0], o_pushpull),
          cc("factor -0.5 pulls them towards it", "pushpull", sels(PP, [0, 1, 1, 1, 0]), [-0.5], o_pushpull),
          cc("factor 0 changes no value", "pushpull", sels(PP, [0, 1, 1, 1, 0]), [0.0], o_pushpull),
          cc("neighbour values are read as they were: adjacent selected keys do not feed each other", "pushpull", sels(PP, [0, 1, 1, 0, 0]), [2.0], o_pushpull),
          cc("uneven frame spacing weights the line", "pushpull", sels(D, [0, 1, 1, 1, 1, 0]), [1.0], o_pushpull),
          cc("free handles move with their key", "pushpull", sels(PPf, [0, 1, 0, 1, 0]), [0.5], o_pushpull),
          cc("a key on the line does not move", "pushpull", sels(mk([(0, 0), (2, 1), (4, 2)], ip=1), [1, 1, 1]), [3.0], o_pushpull)]
    g2 = [cc("the end keys never move", "pushpull", sels(PP, ALL5), [1.0], o_pushpull, group=2), cc("two keys", "pushpull", sels(B, [1, 1]), [1.0], o_pushpull, group=2),
          cc("a single key", "pushpull", sels(S1, [1]), [1.0], o_pushpull, group=2), cc("no key selected", "pushpull", sels(PP, [0] * 5), [1.0], o_pushpull, group=2),
          cc("a curve without keys", "pushpull", EMPTY, [1.0], o_pushpull, group=2)]
    g4 = [rc("factor not a number", "pushpull", PP, [NAN], o_pushpull), rc("infinite factor", "pushpull", PP, [INF], o_pushpull)] + refusals_curve_inputs("pushpull", [1.0], o_pushpull)
    R.append(dict(id="D8-BLENDER-GRAPH-0044", name="PushPull", op="PushPullKeys", const="Push Pull Keyframes", cases=cs + g2 + g4,
        what='moves each selected interior key by factor times its distance from the straight line (in frame and value) between its two neighbours as they were before the operation, so a positive factor pushes it away and a negative one pulls it towards the line, never moves the first or last key, moves the handles with their key and recomputes the formula handles afterwards',
        edge="end keys, two keys, a single key, no selection, a curve without keys and keys already on the line",
        rest="the reference application's own push and pull definition (it works from a blended in-between value), its factor range, and the choice of channels"))
    # ------------------------------------------------ GRAPH-0047 Scale Average Keyframes
    cs = [cc("factor 2 about the average of the selected values", "scale_avg", sels(PP, [0, 1, 1, 1, 0]), [2.0], o_scale_avg),
          cc("factor 0.5", "scale_avg", sels(PP, [1, 1, 1, 1, 1]), [0.5], o_scale_avg),
          cc("factor 0 puts every selected key on the average", "scale_avg", sels(PP, [0, 1, 0, 1, 1]), [0.0], o_scale_avg),
          cc("factor -1 mirrors about the average", "scale_avg", sels(PP, [1, 0, 1, 0, 1]), [-1.0], o_scale_avg),
          cc("factor 1 changes nothing", "scale_avg", sels(PP, [1, 1, 0, 0, 0]), [1.0], o_scale_avg),
          cc("free handles move with their key", "scale_avg", sels(PPf, [1, 0, 1, 0, 1]), [1.5], o_scale_avg)]
    g2 = [cc("a single selected key stays on its own average", "scale_avg", sels(PP, [0, 0, 1, 0, 0]), [3.0], o_scale_avg, group=2), cc("no key selected", "scale_avg", sels(PP, [0] * 5), [2.0], o_scale_avg, group=2),
          cc("a curve without keys", "scale_avg", EMPTY, [2.0], o_scale_avg, group=2), cc("two selected keys", "scale_avg", sels(B, [1, 1]), [2.0], o_scale_avg, group=2),
          cc("no key selected leaves stale automatic handles as they are", "scale_avg", sels(mk(PA, calc=False), [0] * 5), [2.0], o_scale_avg, group=2),
          cc("one selected key still has the automatic handles recomputed", "scale_avg", sels(mk(PA, calc=False), [0, 0, 1, 0, 0]), [2.0], o_scale_avg, group=2)]
    g4 = [rc("factor not a number", "scale_avg", PP, [NAN], o_scale_avg), rc("infinite factor", "scale_avg", PP, [INF], o_scale_avg)] + refusals_curve_inputs("scale_avg", [2.0], o_scale_avg)
    R.append(dict(id="D8-BLENDER-GRAPH-0047", name="ScaleAverage", op="ScaleKeysAboutAverage", const="Scale Average Keyframes", cases=cs + g2 + g4,
        what='scales the values of the selected keys by the factor about the mean of the selected keys\' values (a factor of 1 changes nothing, 0 puts them all on the mean, a negative factor flips them), moves the handles with their key and recomputes the formula handles afterwards, and leaves the curve alone when no key is selected',
        edge="a single selected key, no selection, a curve without keys and two keys",
        rest="the per-curve and per-channel averaging choices of the reference application and its handling of handles of selected keys during the scaling"))
    # ------------------------------------------------ GRAPH-0048 Scale from Neighbor
    SN = mk([(0, 2), (10, 5), (20, 3), (30, 8), (40, 6), (50, 1)])
    cs = [cc("left reference: a run of selected keys scales from the unselected key before it", "scale_nb", sels(SN, [0, 1, 1, 0, 0, 0]), [2.0, 0.0], o_scale_nb),
          cc("right reference: the same run scales from the unselected key after it", "scale_nb", sels(SN, [0, 1, 1, 0, 0, 0]), [2.0, 1.0], o_scale_nb),
          cc("two runs each with their own reference, left", "scale_nb", sels(SN, [0, 1, 0, 1, 1, 0]), [0.5, 0.0], o_scale_nb),
          cc("two runs each with their own reference, right", "scale_nb", sels(SN, [0, 1, 0, 1, 1, 0]), [0.5, 1.0], o_scale_nb),
          cc("factor 0 puts the run on the reference value", "scale_nb", sels(SN, [0, 0, 1, 1, 0, 0]), [0.0, 0.0], o_scale_nb),
          cc("factor -1 mirrors the run about the reference value", "scale_nb", sels(SN, [0, 0, 1, 1, 0, 0]), [-1.0, 1.0], o_scale_nb),
          cc("a single selected key", "scale_nb", sels(SN, [0, 0, 0, 1, 0, 0]), [1.5, 0.0], o_scale_nb)]
    g2 = [cc("a run that starts at the first key has no left reference and stays", "scale_nb", sels(SN, [1, 1, 0, 0, 0, 0]), [2.0, 0.0], o_scale_nb, group=2),
          cc("a run that ends at the last key has no right reference and stays", "scale_nb", sels(SN, [0, 0, 0, 0, 1, 1]), [2.0, 1.0], o_scale_nb, group=2),
          cc("a run that starts at the first key has a right reference", "scale_nb", sels(SN, [1, 1, 0, 0, 0, 0]), [2.0, 1.0], o_scale_nb, group=2),
          cc("a run that ends at the last key has a left reference", "scale_nb", sels(SN, [0, 0, 0, 0, 1, 1]), [2.0, 0.0], o_scale_nb, group=2),
          cc("a run without a reference does not stop the later runs", "scale_nb", sels(SN, [1, 1, 0, 1, 0, 0]), [2.0, 0.0], o_scale_nb, group=2),
          cc("a run without a reference at the end does not stop the earlier runs", "scale_nb", sels(SN, [0, 1, 0, 1, 1, 1]), [2.0, 1.0], o_scale_nb, group=2),
          cc("every key selected", "scale_nb", sels(SN, [1] * 6), [2.0, 0.0], o_scale_nb, group=2), cc("no key selected", "scale_nb", sels(SN, [0] * 6), [2.0, 0.0], o_scale_nb, group=2),
          cc("a curve without keys", "scale_nb", EMPTY, [2.0, 0.0], o_scale_nb, group=2)]
    g4 = [rc("side 2", "scale_nb", SN, [2.0, 2.0], o_scale_nb), rc("side -1", "scale_nb", SN, [2.0, -1.0], o_scale_nb), rc("factor not a number", "scale_nb", SN, [NAN, 0.0], o_scale_nb),
          rc("infinite factor", "scale_nb", SN, [INF, 0.0], o_scale_nb)] + refusals_curve_inputs("scale_nb", [2.0, 0.0], o_scale_nb)
    R.append(dict(id="D8-BLENDER-GRAPH-0048", name="ScaleFromNeighbor", op="ScaleKeysFromNeighbor", const="Scale from Neighbor", cases=cs + g2 + g4,
        what='scales the value of each selected key about the value of the nearest unselected key on the chosen side (left or right) by the factor, so a run of selected keys shares one reference, leaves a run that has no unselected key on that side alone, moves the handles with their key and recomputes the formula handles afterwards',
        edge="runs touching the first or last key with and without a reference on the chosen side, every key selected, no selection and a curve without keys",
        rest="the reference application's choice of the neighbour (it uses the current frame to pick), its both-sides option and its strength limits"))
    # ------------------------------------------------ GRAPH-0006 Breakdown
    cs = [cc("factor 0.5 puts the key midway between its neighbours' values", "breakdown", sels(PP, [0, 1, 0, 0, 0]), [0.5], o_breakdown),
          cc("factor 0 takes the previous key's value", "breakdown", sels(PP, [0, 1, 1, 1, 0]), [0.0], o_breakdown),
          cc("factor 1 takes the next key's value", "breakdown", sels(PP, [0, 1, 1, 1, 0]), [1.0], o_breakdown),
          cc("factor 0.25 on uneven frames uses the values, not the frames", "breakdown", sels(D, [0, 1, 1, 1, 1, 0]), [0.25], o_breakdown),
          cc("neighbours are read as they were", "breakdown", sels(PP, [0, 1, 1, 0, 0]), [0.75], o_breakdown),
          cc("free handles move with their key", "breakdown", sels(PPf, [0, 1, 0, 1, 0]), [0.4], o_breakdown)]
    g2 = [cc("the end keys are left alone", "breakdown", sels(PP, ALL5), [0.5], o_breakdown, group=2), cc("two keys", "breakdown", sels(B, [1, 1]), [0.5], o_breakdown, group=2),
          cc("no key selected", "breakdown", sels(PP, [0] * 5), [0.5], o_breakdown, group=2), cc("a curve without keys", "breakdown", EMPTY, [0.5], o_breakdown, group=2)]
    g4 = [rc("factor below 0", "breakdown", PP, [-0.01], o_breakdown), rc("factor above 1", "breakdown", PP, [1.01], o_breakdown), rc("factor not a number", "breakdown", PP, [NAN], o_breakdown)] + refusals_curve_inputs("breakdown", [0.5], o_breakdown)
    R.append(dict(id="D8-BLENDER-GRAPH-0006", name="Breakdown", op="BreakdownKeys", const="Breakdown", cases=cs + g2 + g4,
        what='sets each selected interior key\'s value to the mix of the previous and the next key\'s values (as they were) by the factor, 0 giving the previous value and 1 the next, never changes the first or last key, moves the handles with their key and recomputes the formula handles afterwards, and refuses a factor outside 0 to 1',
        edge="end keys, two keys, no selection, a curve without keys and both ends of the factor range",
        rest="the reference application's slider semantics (a factor from -1 to 1 about the neighbours), its pose-style channel handling and the effect on keys that are not neighbours in time of other channels"))
    # ------------------------------------------------ GRAPH-0003 Blend to Default Value
    cs = [cc("factor 0.5 towards 0", "blend_default", sels(PP, [0, 1, 1, 1, 0]), [0.5, 0.0], o_blend_default),
          cc("factor 1 puts the selected keys on the default", "blend_default", sels(PP, [1, 0, 1, 0, 1]), [1.0, 1.5], o_blend_default),
          cc("factor 0 changes nothing", "blend_default", sels(PP, [1] * 5), [0.0, 9.0], o_blend_default),
          cc("a negative default and factor 0.25", "blend_default", sels(PP, [1, 1, 0, 0, 1]), [0.25, -4.0], o_blend_default),
          cc("free handles move with their key", "blend_default", sels(PPf, [1, 0, 1, 0, 1]), [0.6, 2.0], o_blend_default)]
    g2 = [cc("a single key", "blend_default", sels(S1, [1]), [0.5, 0.0], o_blend_default, group=2), cc("no key selected", "blend_default", sels(PP, [0] * 5), [1.0, 0.0], o_blend_default, group=2),
          cc("a curve without keys", "blend_default", EMPTY, [0.5, 0.0], o_blend_default, group=2), cc("the end keys are blended too", "blend_default", sels(PP, [1, 0, 0, 0, 1]), [0.5, 10.0], o_blend_default, group=2)]
    g4 = [rc("factor below 0", "blend_default", PP, [-0.1, 0.0], o_blend_default), rc("factor above 1", "blend_default", PP, [1.1, 0.0], o_blend_default),
          rc("factor not a number", "blend_default", PP, [NAN, 0.0], o_blend_default), rc("default not a number", "blend_default", PP, [0.5, NAN], o_blend_default),
          rc("infinite default", "blend_default", PP, [0.5, INF], o_blend_default)] + refusals_curve_inputs("blend_default", [0.5, 0.0], o_blend_default)
    R.append(dict(id="D8-BLENDER-GRAPH-0003", name="BlendToDefault", op="BlendKeysToDefault", const="Blend to Default Value", cases=cs + g2 + g4,
        what='moves the value of each selected key towards the given default value by the factor (0 changes nothing, 1 gives the default), end keys included, moves the handles with their key and recomputes the formula handles afterwards, and refuses a factor outside 0 to 1 or a default that is not finite',
        edge="a single key, no selection, a curve without keys and the end keys",
        rest="the property defaults of the reference application (which come from the animated property, not from an argument), the slider semantics and the handling of rotation and array properties"))
    # ------------------------------------------------ GRAPH-0014 Delete Keyframes
    def dl(label, curves, group=1):
        return lc(label, "delete", curves, (), o_delete, group=group)
    DA = sels(PP, [0, 1, 0, 1, 0])
    cs = [dl("the selected keys of one curve", [DA]), dl("selected keys of several curves, others untouched", [sels(PP, [1, 0, 0, 0, 0]), sels(D, [0, 0, 1, 1, 0, 0]), sels(B, [0, 0])]),
          dl("a curve with every key selected is removed", [sels(PP, ALL5), sels(B, [0, 1])]), dl("auto handles of the remaining keys are recomputed", [sels(PP, [0, 0, 1, 0, 0])]),
          dl("the first and last keys can be deleted", [sels(PP, [1, 0, 0, 0, 1])]), dl("curve order is kept", [sels(B, [1, 1]), sels(PP, [0, 1, 0, 0, 0]), sels(S1, [1]), sels(D, [0] * 6)])]
    cs += [dl("a curve with no selected key has its formula handles recomputed too", [stale([0, 0, 0, 0, 0])]),
           dl("stale handles of every curve it returns are recomputed, changed or not", [stale([0, 1, 0, 0, 0]), stale([0, 0, 0, 0, 0], ip=1), stale([1, 1, 1, 1, 1])])]
    g2 = [dl("an empty list", [], group=2), dl("a curve without keys stays in the list", [EMPTY, sels(PP, [0, 1, 0, 0, 0])], group=2), dl("nothing selected anywhere", [PP, D], group=2),
          dl("a single selected key removes its curve", [sels(S1, [1])], group=2), dl("selected flags of the remaining keys and curve settings are kept", [withc(sels(PP, [1, 0, 1, 0, 1]), ex=1, sel=1)], group=2)]
    badsel = [key(0, 0), key(5, 1, sel=1, lt=7), key(10, 2)]
    g4 = [lrc("an invalid key that the delete would remove", "delete", [{"sel": 0, "ex": 0, "keys": badsel}], (), o_delete), lrc("an unsorted curve in the list", "delete", [PP, bad_unsorted()], (), o_delete), lrc("a curve with a non-finite handle", "delete", [bad_inf()], (), o_delete),
          lrc("a curve with an easing out of range", "delete", [bad_enum(EA, 3)], (), o_delete)]
    R.append(dict(id="D8-BLENDER-GRAPH-0014", name="DeleteKeys", op="DeleteSelectedKeys", const="Delete Keyframes", cases=cs + g2 + g4,
        what='removes every selected key from every curve of the list, keeps the order of the curves and of the remaining keys and all other settings, recomputes the formula handles of every curve it returns (a curve with no selected key included), and drops a curve whose keys were all removed (a curve that had no keys stays)',
        edge="an empty list, a curve without keys, no selection anywhere, a single selected key and the curve-level settings of a changed curve",
        rest="the removal of the animation data and the empty action itself, the reference application's handling of driver curves and of curves with modifiers, the confirmation prompt and the undo step"))
    # ------------------------------------------------ GRAPH-0036 Insert Keyframes
    def ik(label, curves, frame, group=1, tol=TOL):
        return Case(label, group, K("insert"), f_curves(curves), (), [float(frame)], (), f_curves(o_insert(curves, frame)), (), tol)
    sa = withc(PP, sel=1)
    lin = withc(mk(PD, ip=1), sel=1)
    cs = [ik("a bezier curve gets a key at a frame between two keys", [sa], 15.0, tol=TOLB), ik("a linear curve keeps its shape", [lin], 2.0), ik("a constant curve keeps its steps", [withc(mk(PD, ip=0), sel=1)], 2.5),
          ik("an easing curve takes the left key's mode and easing", [withc(setk(with_ip(PP, [4, 5, 6, 7, 8]), 1, ea=2), sel=1)], 12.5, tol=TOLB),
          ik("only the selected curves are changed", [sa, withc(D, sel=0), withc(B, sel=1)], 4.0, tol=TOLB), ik("a frame before the first key takes the first key's mode", [lin], -2.0),
          ik("a frame after the last key", [withc(mk(PD, ip=1), sel=1, ex=1)], 14.0), ik("an extrapolated linear value before the first key", [withc(mk(PD, ip=1), sel=1, ex=1)], -3.0)]
    cs += [ik("an unselected curve with stale handles is returned as it was", [stale(csel=0), withc(stale(), sel=1)], 15.0, tol=TOLB),
           ik("a selected curve that already holds a key at the frame keeps its stale handles", [withc(stale(), sel=1)], 20.0)]
    g2 = [ik("a frame that already holds a key leaves the curve as it was", [sa], 20.0), ik("an empty list", [], 4.0, group=2), ik("no curve selected", [PP, D], 4.0, group=2),
          ik("the new key is selected and the others keep their selection flags", [withc(sels(PP, [1, 0, 1, 0, 0]), sel=1)], 25.0, group=2, tol=TOLB),
          ik("a frame just next to a key", [lin], 1.0000001, group=2), ik("a curve with a single key", [withc(S1, sel=1)], 9.0, group=2)]
    MI = withc(setk(with_ip(PP, [4, 5, 6, 7, 8]), 3, ea=1), sel=1)
    cs += [ik("a frame before the first key of keys with different modes", [MI], -2.0), ik("a frame after the last key of keys with different modes", [withc(MI, ex=1)], 47.0, tol=TOLB),
           ik("a frame between the second and third key of keys with different modes", [MI], 15.0, tol=TOLB), ik("a frame between the fourth and last key of keys with different modes", [MI], 35.0, tol=TOLB),
           ik("a curve with an existing key does not stop the curves after it", [withc(PP, sel=1), withc(D, sel=1)], 20.0, tol=TOLB)]
    g4 = [lrc("frame not a number with no selected curve", "insert", [PP], [NAN], o_insert), lrc("infinite frame with no selected curve", "insert", [PP, D], [INF], o_insert),
          lrc("a selected curve without keys", "insert", [withc(EMPTY, sel=1)], [3.0], o_insert), lrc("frame not a number", "insert", [sa], [NAN], o_insert),
          lrc("infinite frame", "insert", [sa], [INF], o_insert), lrc("an unsorted selected curve", "insert", [withc(bad_unsorted(), sel=1)], [3.0], o_insert)]
    R.append(dict(id="D8-BLENDER-GRAPH-0036", name="InsertKeys", op="InsertKeysAtFrame", const="Insert Keyframes", cases=cs + g2 + g4,
        what='inserts into every selected curve a selected key at the given frame whose value is the curve\'s own value there (extrapolation included) and whose interpolation and easing are those of the key to its left (of the first key before the curve starts), with auto-clamped handles, then recomputes the formula handles of that curve; a frame that already holds a key leaves the curve unchanged, every curve that is not selected is returned exactly as it was, and a selected curve without keys is refused',
        edge="a frame on an existing key, an empty list, no selected curve, a frame next to a key and a one-key curve",
        rest="the reference application's insertion modes (all channels, selected, active, only needed), its keyframe types and handle defaults for new keys, and the interaction with keying sets and the current-frame cursor"))
    # ------------------------------------------------ GRAPH-0011 Copy Keyframes
    def cp(label, c, group=1):
        return Case(label, group, K("copy"), f_curve(c), (), (), (), f_keys(o_copy(c)), (), TOL)
    CPf = free_handles(PA, [((-3, -1), (2, 2)), ((-2, 1), (4, -1)), ((-4, 0), (3, 1)), ((-1, -2), (2, 2)), ((-3, 1), (2, 0))], types=(0, 1))
    cs = [cp("the selected keys in frame order with all their fields", sels(CPf, [0, 1, 0, 1, 1])), cp("every key selected", sels(PP, ALL5)), cp("one key", sels(D, [0, 0, 0, 1, 0, 0])),
          cp("keys with their own interpolation, easing and handle types", sels(setk(setk(with_ip(PP, [4, 0, 1, 9, 2]), 1, ea=2, lt=2, rt=3), 3, ea=1), [1, 1, 1, 1, 0]))]
    g2 = [cp("nothing selected gives an empty buffer", sels(PP, [0] * 5), group=2), cp("a curve without keys", EMPTY, group=2), cp("a single selected key", sels(S1, [1]), group=2)]
    g4 = refusals_curve_inputs("copy", [], lambda c: (req(c), None)[1])
    R.append(dict(id="D8-BLENDER-GRAPH-0011", name="CopyKeys", op="CopySelectedKeys", const="Copy Keyframes", cases=cs + g2 + g4,
        what='returns the selected keys of the curve, in frame order and with every field (frame, value, both handles, interpolation, easing, handle types), as a buffer that can be pasted later, an empty buffer when no key is selected, and changes nothing in the curve; an invalid curve is refused',
        edge="no selection, a curve without keys and a single selected key",
        rest="the clipboard of the reference application (its channel-name matching and the copy of several curves at once) and its text or file form"))
    # ------------------------------------------------ GRAPH-0042 Paste Keyframes
    def pk(label, c, buf, frame, om, mm, group=1, tol=TOL):
        return Case(label, group, K("paste"), f_curve(c), f_keys(buf), [float(frame), float(om), float(mm)], (), f_curve(o_paste(c, buf, frame, om, mm)), (), tol)
    BUF = o_copy(sels(setk(PPf, 3, ip=1), [0, 1, 0, 1, 1]))
    BUF2 = o_copy(sels(PP, [0, 1, 1, 0, 0]))
    tgt = mk([(0, 1), (7, 2), (14, 0), (21, 4), (28, 3), (35, 1), (42, 6)])
    cs = [pk("first copied key onto frame 100, mix", mk([(0, 1), (50, 2)]), BUF, 100, 0, 0), pk("first copied key onto frame 8, mix replaces nothing", tgt, BUF2, 8, 0, 0),
          pk("last copied key onto frame 21, mix replaces the key there", tgt, BUF2, 21, 1, 0), pk("no offset: the keys keep their own frames", tgt, BUF2, 99, 2, 0),
          pk("overwrite: existing keys inside the pasted range go", tgt, BUF2, 10, 0, 1), pk("overwrite with a wider range", tgt, BUF, 3, 0, 1),
          pk("mix keeps keys inside the range", tgt, BUF, 3, 0, 0), pk("pasted keys are selected and existing ones are not", withc(sels(tgt, [1] * 7)), BUF2, 30, 0, 0),
          pk("a paste before the whole curve", tgt, BUF2, -30, 1, 0), pk("two frames land on existing keys", mk([(10, 1), (20, 2), (30, 3)]), BUF2, 10, 0, 0)]
    one = [key(5.0, 3.0, sel=1)]
    g2 = [pk("a single key buffer", tgt, one, 14, 0, 0, group=2), pk("a single key buffer, last-key offset", tgt, one, 14, 1, 0, group=2), pk("a single key buffer, no offset", tgt, one, 14, 2, 0, group=2),
          pk("overwrite with a single key", tgt, one, 14, 0, 1, group=2), pk("into a curve without keys", EMPTY, BUF2, 4, 0, 0, group=2), pk("overwrite includes both ends of the range", mk([(0, 0), (10, 1), (20, 2), (30, 3), (40, 4)]), [key(0.0, 5.0), key(20.0, 6.0)], 10, 0, 1, group=2)]
    ebuf = [key(0, 1, sel=1), key(0, 2, sel=1)]
    badbuf = [key(0, 1), key(0, 2)]
    def prc(label, c, buf, prm, raw=None):
        try:
            o_paste(c, buf, *prm)
        except Refused:
            pass
        else:
            raise AssertionError(label)
        return Case(label, 4, K("paste"), f_curve(c), f_keys(buf), prm)
    g4 = [prc("frame not a number with offset mode 2", tgt, BUF2, [NAN, 2.0, 0.0]), prc("infinite frame with offset mode 2", tgt, BUF2, [INF, 2.0, 1.0]),
          prc("a buffer whose frames run backwards", tgt, [key(9, 1), key(4, 2)], [5.0, 2.0, 0.0]), prc("a buffer with a handle type out of range", tgt, [key(1, 1, lt=6), key(4, 2)], [5.0, 2.0, 0.0]),
          prc("an empty buffer", tgt, [], [5.0, 0.0, 0.0]), prc("offset mode 3", tgt, BUF2, [5.0, 3.0, 0.0]), prc("offset mode -1", tgt, BUF2, [5.0, -1.0, 0.0]), prc("merge mode 2", tgt, BUF2, [5.0, 0.0, 2.0]),
          prc("merge mode -1", tgt, BUF2, [5.0, 0.0, -1.0]), prc("frame not a number", tgt, BUF2, [NAN, 0.0, 0.0]), prc("a buffer with two keys on one frame", tgt, badbuf, [5.0, 0.0, 0.0]),
          prc("a buffer key with an invalid mode", tgt, [bad_enum(IP, 12)["keys"][0]], [5.0, 0.0, 0.0])] + [rc("curve with equal key frames", "paste", bad_unsorted(), [5.0, 0.0, 0.0], lambda c, a, b, d: o_paste(c, BUF2, a, b, d))]
    for g in g4[-1:]:
        g.aux = f_keys(BUF2)
    R.append(dict(id="D8-BLENDER-GRAPH-0042", name="PasteKeys", op="PasteKeys", const="Paste Keyframes", cases=cs + g2 + g4,
        what='pastes a buffer of keys into a curve with the first buffered key landing on the frame (offset 0), the last one landing on it (offset 1) or the keys keeping their own frames (offset 2), the handles moving with their key; pasted keys replace existing keys on the same frame (mix) or, in overwrite mode, every existing key from the first to the last pasted frame is removed first; the pasted keys end up selected and all other keys deselected, the keys are sorted by frame, the formula handles recomputed, and an empty or invalid buffer or an invalid mode is refused',
        edge="single-key buffers, a curve without keys, an overwrite range that includes both end frames and a paste before or after the curve",
        rest="the reference application's channel matching of the pasted data, its offset mode 'frame relative' and 'frame current', the flip option, the merge options 'overwrite all' and 'overwrite range' with their own range rules, and the paste of data from other curves and files"))
    # ------------------------------------------------ GRAPH-0023 Euler Discontinuity Filter
    wrap = mk([(0, 0.0), (1, 3.0), (2, -3.0), (3, -2.5), (4, 3.5), (5, 0.1), (6, 6.0)], ip=1)
    cs = [cc("a rotation that jumps across the plus-minus pi line is unwrapped", "euler", wrap, (), o_euler), cc("a smooth curve is unchanged", "euler", mk([(0, 0.0), (1, 1.0), (2, 2.0), (3, 3.0)]), (), o_euler),
          cc("a descending run across the line", "euler", mk([(0, 3.0), (1, -3.0), (2, 3.0), (3, -3.0)], ip=1), (), o_euler),
          cc("two full turns at once", "euler", mk([(0, 0.0), (1, 13.0), (2, 13.2)], ip=1), (), o_euler),
          cc("free handles move with their key", "euler", free_handles([(0.0, 0.0), (1.0, 3.0), (2.0, -3.0), (3.0, -2.5)], [((-0.3, 0), (0.3, 0)), ((-0.3, 0.2), (0.3, -0.2)), ((-0.3, 0.1), (0.3, 0)), ((-0.3, 0), (0.3, 0))]), (), o_euler),
          cc("the filter reads each key against the already corrected previous one", "euler", mk([(0, 0.0), (1, 4.0), (2, 8.0), (3, 12.0)], ip=1), (), o_euler)]
    g2 = [cc("a jump just below pi is kept", "euler", mk([(0, 0.0), (1, PI - 1e-6)], ip=1), (), o_euler, group=2), cc("a jump just above pi is unwrapped", "euler", mk([(0, 0.0), (1, PI + 1e-6)], ip=1), (), o_euler, group=2),
          cc("a drop just below minus pi is kept", "euler", mk([(0, 0.0), (1, -PI + 1e-6)], ip=1), (), o_euler, group=2), cc("a drop just above minus pi is unwrapped", "euler", mk([(0, 0.0), (1, -PI - 1e-6)], ip=1), (), o_euler, group=2),
          cc("a single key", "euler", S1, (), o_euler, group=2), cc("a curve without keys", "euler", EMPTY, (), o_euler, group=2), cc("selection flags are irrelevant", "euler", sels(wrap, [0, 1, 0, 0, 1, 0, 0]), (), o_euler, group=2)]
    g4 = refusals_curve_inputs("euler", [], o_euler)
    R.append(dict(id="D8-BLENDER-GRAPH-0023", name="EulerFilter", op="EulerDiscontinuityFilter", const="Euler Discontinuity Filter", cases=cs + g2 + g4,
        what='goes through the keys of a rotation curve from the first to the last and shifts each key (with its handles) by the whole number of full turns (2 pi) that brings it to within half a turn of the previous, already corrected key, regardless of selection, then recomputes the formula handles; a jump of less than a half turn is kept and one of more than a half turn is unwrapped',
        edge="jumps just below and just above half a turn in both directions, one key, no keys and a curve whose keys are selected or not",
        rest="the grouping of the three rotation curves of one object that the reference application filters together, quaternion curves and its handling of the handle shape after the shift"))
    return R


def rest_mat(loc, euler):
    ax, ay, az = euler
    rx = [[1, 0, 0], [0, math.cos(ax), -math.sin(ax)], [0, math.sin(ax), math.cos(ax)]]
    ry = [[math.cos(ay), 0, math.sin(ay)], [0, 1, 0], [-math.sin(ay), 0, math.cos(ay)]]
    rz = [[math.cos(az), -math.sin(az), 0], [math.sin(az), math.cos(az), 0], [0, 0, 1]]
    r = mat_mul(rz, mat_mul(ry, rx))
    return [r[0][0], r[0][1], r[0][2], loc[0], r[1][0], r[1][1], r[1][2], loc[1], r[2][0], r[2][1], r[2][2], loc[2], 0, 0, 0, 1]


def pc(label, kind, bs, fn, group=1, tol=TOL):
    return Case(label, group, K(kind), f_bones(bs), (), (), (), f_bones(fn(bs)), (), tol)


def prc2(label, kind, bs, fn):
    try:
        fn(bs)
    except Refused:
        pass
    else:
        raise AssertionError("oracle accepted a refusal: " + label)
    return Case(label, 4, K(kind), f_bones(bs), (), ())


def rows_e():
    R = []
    r1 = rest_mat((0, 1, 0), (0.1, 0.2, 0.3))
    r2 = rest_mat((0.5, 2, -1), (-0.4, 0.3, 0.9))
    r3 = rest_mat((-1, 0.5, 2), (0.7, -0.2, 0.1))
    arm = [bone(-1, r1, loc=(1, 2, 3), quat=(0.3, -0.5, 0.7, 0.2), euler=(0.3, 0.4, 0.5), aa=(1.0, 0, 1, 0), mode=0, scale=(2, 3, 4), sel=1),
           bone(0, r2, loc=(-1, 0.5, 2), quat=(0.8, 0.6, 0, 0), euler=(0.1, -0.2, 0.3), aa=(0.7, 1, 1, 0), mode=1, scale=(0.5, 1.5, 2), sel=1),
           bone(1, r3, loc=(4, 5, 6), quat=(0.1, 0.2, 0.3, 0.9), euler=(1.0, 1.1, 1.2), aa=(1.1, 0.3, -0.6, 0.8), mode=2, scale=(1.2, 0.8, 1.1), sel=0),
           bone(0, r3, loc=(7, 8, 9), quat=(1.2, 0.4, -0.9, 0.3), euler=(0.2, 0.2, 0.2), aa=(0.4, 1, 2, 3), mode=0, scale=(3, 3, 3), sel=1)]
    def setb(bs, i, **kw):
        bs = [b[:] for b in bs]
        idx = {"sel": BSEL, "mode": MODE}
        for n, v in kw.items():
            if n in idx: bs[i][idx[n]] = float(v)
            elif n == "ll": bs[i][LLOC:LLOC + 3] = [float(x) for x in v]
            elif n == "lr": bs[i][LROT:LROT + 4] = [float(x) for x in v]
            elif n == "ls": bs[i][LSC:LSC + 3] = [float(x) for x in v]
            elif n == "loc": bs[i][LOC:LOC + 3] = [float(x) for x in v]
            elif n == "quat": bs[i][QUAT:QUAT + 4] = [float(x) for x in v]
            elif n == "parent": bs[i][PARENT] = float(v)
        return bs
    def bad_bones():
        return [("a parent that is the bone itself", setb(arm, 0, parent=0)), ("a parent that comes later", setb(arm, 1, parent=2)), ("a parent below -1", setb(arm, 0, parent=-2)),
                ("rotation mode 3", setb(arm, 1, mode=3)), ("rotation mode -1", setb(arm, 2, mode=-1)), ("a non-finite location", setb(arm, 0, loc=(NAN, 0, 0))),
                ("a non-finite quaternion", setb(arm, 3, quat=(1, INF, 0, 0)))]
    def refs(kind, fn):
        return [prc2(l, kind, b, fn) for l, b in bad_bones()]
    sel_none = [b[:] for b in arm]
    for b in sel_none: b[BSEL] = 0.0
    # ------------------------------------------------ POSE-0015 Clear Pose Location
    cs = [pc("selected bones go to the origin", "clear_loc", arm, o_clear_loc), pc("a locked axis keeps its value", "clear_loc", setb(arm, 0, ll=(0, 1, 0)), o_clear_loc),
          pc("every axis locked", "clear_loc", setb(arm, 1, ll=(1, 1, 1)), o_clear_loc), pc("x and z locked", "clear_loc", setb(arm, 3, ll=(1, 0, 1)), o_clear_loc),
          pc("an unselected bone is untouched", "clear_loc", setb(arm, 0, sel=0), o_clear_loc), pc("only the last bone selected", "clear_loc", setb(sel_none, 3, sel=1), o_clear_loc)]
    g2 = [pc("no bone selected", "clear_loc", sel_none, o_clear_loc, group=2), pc("a list without bones", "clear_loc", [], o_clear_loc, group=2),
          pc("a bone already at the origin", "clear_loc", [bone(-1, sel=1)], o_clear_loc, group=2), pc("rotation, scale and rest are left alone", "clear_loc", [bone(-1, r1, loc=(1, 2, 3), quat=(0.5, 0.5, 0.5, 0.5), scale=(2, 3, 4), sel=1)], o_clear_loc, group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0015", name="ClearPoseLocation", op="ClearPoseLocation", const="Clear Pose Location", model="pose", cases=cs + g2 + refs("clear_loc", o_clear_loc),
        what='sets the pose location of every selected bone to zero on each axis that is not locked and changes nothing else (rotation, scale, rest, unselected bones, locks)',
        edge="no selection, a list without bones, a bone already at the origin and the fields left alone",
        rest="the reference application's own pose-bone location property, the keying of the cleared value, the rule for bones hidden or in hidden bone collections and the evaluation of constraints after the clear"))
    # ------------------------------------------------ POSE-0026 Clear Pose Rotation
    cs = [pc("each rotation mode of a selected bone is reset: quaternion, euler, axis-angle", "clear_rot", [bone(-1, quat=(0.5, 0.5, 0.5, 0.5), euler=(0.3, 0.4, 0.5), aa=(1.0, 0, 1, 0), mode=m, sel=1) for m in (0, 1, 2)], o_clear_rot),
          pc("only the active mode is reset", "clear_rot", arm, o_clear_rot),
          pc("a locked quaternion w component keeps its value while the others reset", "clear_rot", setb(arm, 0, lr=(1, 0, 0, 0)), o_clear_rot),
          pc("locked quaternion x and z", "clear_rot", setb(arm, 3, lr=(0, 1, 0, 1)), o_clear_rot),
          pc("a locked euler axis (the x entry of the lock list) keeps its angle", "clear_rot", setb(arm, 1, lr=(0, 1, 0, 0)), o_clear_rot),
          pc("locked euler y and z", "clear_rot", setb(arm, 1, lr=(0, 0, 1, 1)), o_clear_rot),
          pc("axis-angle with the angle locked", "clear_rot", setb(arm, 2, lr=(1, 0, 0, 0), sel=1), o_clear_rot),
          pc("axis-angle with the y axis component locked", "clear_rot", setb(arm, 2, lr=(0, 0, 1, 0), sel=1), o_clear_rot),
          pc("axis-angle reset gives angle 0 about the y axis", "clear_rot", setb(arm, 2, sel=1), o_clear_rot)]
    g2 = [pc("no bone selected", "clear_rot", sel_none, o_clear_rot, group=2), pc("a list without bones", "clear_rot", [], o_clear_rot, group=2),
          pc("all components locked", "clear_rot", [bone(-1, quat=(0.5, 0.5, 0.5, 0.5), euler=(1, 2, 3), aa=(1, 2, 3, 4), mode=m, sel=1, lr=(1, 1, 1, 1)) for m in (0, 1, 2)], o_clear_rot, group=2),
          pc("a bone already at the identity rotation", "clear_rot", [bone(-1, sel=1)], o_clear_rot, group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0026", name="ClearPoseRotation", op="ClearPoseRotation", const="Clear Pose Rotation", model="pose", cases=cs + g2 + refs("clear_rot", o_clear_rot),
        what='resets the rotation of every selected bone in its own rotation mode: the quaternion to (1, 0, 0, 0), the Euler angles to 0, the axis-angle to angle 0 about the Y axis, each component only when it is not locked (the lock list is w, x, y, z; for Euler angles the x, y, z entries), and changes nothing else, including the other rotation modes\' stored values',
        edge="no selection, a list without bones, every component locked and a bone already at the identity",
        rest="the rotation-mode conversion of the reference application, the keying of the cleared rotation, the per-axis lock behaviour of its four-component locks in Euler mode and the evaluation of constraints after the clear"))
    # ------------------------------------------------ POSE-0028 Clear Pose Scale
    cs = [pc("selected bones go to scale 1", "clear_scale", arm, o_clear_scale), pc("a locked axis keeps its scale", "clear_scale", setb(arm, 0, ls=(0, 0, 1)), o_clear_scale),
          pc("every axis locked", "clear_scale", setb(arm, 1, ls=(1, 1, 1)), o_clear_scale), pc("x locked only", "clear_scale", setb(arm, 3, ls=(1, 0, 0)), o_clear_scale),
          pc("an unselected bone keeps its scale", "clear_scale", setb(arm, 0, sel=0), o_clear_scale), pc("y locked on the second bone", "clear_scale", setb(arm, 1, ls=(0, 1, 0)), o_clear_scale)]
    g2 = [pc("no bone selected", "clear_scale", sel_none, o_clear_scale, group=2), pc("a list without bones", "clear_scale", [], o_clear_scale, group=2),
          pc("a bone already at scale 1", "clear_scale", [bone(-1, sel=1)], o_clear_scale, group=2), pc("a negative and a zero scale reset", "clear_scale", [bone(-1, scale=(-2, 0, 5), sel=1)], o_clear_scale, group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0028", name="ClearPoseScale", op="ClearPoseScale", const="Clear Pose Scale", model="pose", cases=cs + g2 + refs("clear_scale", o_clear_scale),
        what='sets the pose scale of every selected bone to 1 on each axis that is not locked and changes nothing else (location, rotation, rest, unselected bones, locks)',
        edge="no selection, a list without bones, a bone already at scale 1 and negative or zero scales",
        rest="the reference application's own scale property and its keying, the handling of bones with inherited scale options, and the evaluation of constraints after the clear"))
    # ------------------------------------------------ POSE-0023 Flip Quaternions
    cs = [pc("a selected quaternion bone is negated in all four components", "flip_quat", arm, o_flip_quat), pc("an unselected bone is untouched", "flip_quat", setb(arm, 0, sel=0), o_flip_quat),
          pc("euler and axis-angle bones are untouched even when selected", "flip_quat", setb(setb(arm, 2, sel=1), 1, sel=1), o_flip_quat), pc("an identity quaternion becomes minus identity", "flip_quat", [bone(-1, sel=1)], o_flip_quat),
          pc("a quaternion with a zero component", "flip_quat", [bone(-1, quat=(0, 0, 0.6, 0.8), sel=1)], o_flip_quat)]
    g2 = [pc("no bone selected", "flip_quat", sel_none, o_flip_quat, group=2), pc("a list without bones", "flip_quat", [], o_flip_quat, group=2),
          pc("a locked component is flipped anyway", "flip_quat", setb(arm, 0, lr=(1, 1, 1, 1)), o_flip_quat, group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0023", name="FlipQuaternions", op="FlipQuaternions", const="Flip Quaternions", model="pose", cases=cs + g2 + refs("flip_quat", o_flip_quat),
        what='negates all four components of the quaternion of every selected bone whose rotation mode is quaternion (the same rotation by the other path), regardless of rotation locks, and changes nothing else',
        edge="no selection, a list without bones and a bone with locked components",
        rest="the reference application's keyed quaternion channels (flipping the keys of an animation as well), its treatment of bones in other rotation modes and the choice of the nearest equivalent sign"))
    # ------------------------------------------------ POSE-0001 Apply Pose as Rest Pose
    ar = []
    cs = []
    def apc(label, bs, group=1):
        w0 = world_matrices(bs)
        after = o_apply_rest(bs)
        w1 = world_matrices(after)
        for a, b in zip(w0, w1):  # the oracle's own invariant: every bone keeps its world matrix
            assert all(abs(a[i][j] - b[i][j]) < 1e-9 for i in range(4) for j in range(4)), label
        return pc(label, "apply_rest", bs, o_apply_rest, group=group)
    cs = [apc("a three-bone chain: quaternion, euler and axis-angle poses", arm[:3]), apc("all four bones with a branch", arm), apc("a single bone with a pure translation pose", [bone(-1, r1, loc=(1, 2, 3))]),
          apc("a single bone with a pure scale pose", [bone(-1, r2, scale=(2, 3, 4))]), apc("quaternion pose that needs normalising", [bone(-1, r1, quat=(2, 0, 0, 0), loc=(0, 1, 0))]), apc("a quaternion with four different components", [bone(-1, r2, quat=(0.7, -0.2, 0.5, 0.35), loc=(0.5, -1, 2), scale=(1.5, 0.5, 2))]),
          apc("a quaternion that is its own negative twin", [bone(-1, r2, quat=(-0.4, 0.3, -0.8, 0.2))]), apc("an axis-angle pose with three different axis components and a negative angle", [bone(-1, r1, aa=(-0.9, 0.5, -1.5, 2.0), mode=2, loc=(2, 0, 1))]),
          apc("an axis-angle pose of a large angle", [bone(-1, r3, aa=(2.8, -1.0, 0.7, 0.2), mode=2, scale=(2, 1, 0.5))]),
          apc("euler pose with all three angles", [bone(-1, r3, euler=(0.5, -0.4, 0.9), mode=1, loc=(1, 1, 1), scale=(1, 2, 3))]), apc("axis-angle pose about a non-unit axis", [bone(-1, r3, aa=(1.2, 3, 0, 4), mode=2, scale=(1.5, 1, 1))]),
          apc("poses of the inactive rotation modes are reset as well", [bone(-1, r1, quat=(0.5, 0.5, 0.5, 0.5), euler=(0.3, 0.2, 0.1), aa=(1, 1, 0, 0), mode=1, sel=1, ll=(1, 0, 0), lr=(1, 0, 1, 0), ls=(0, 1, 0))])]
    g2 = [apc("a list without bones", [], group=2), apc("a zero quaternion is the identity rotation", [bone(-1, r1, quat=(0, 0, 0, 0), loc=(1, 0, 0))], group=2),
          apc("a zero axis is the identity rotation", [bone(-1, r2, aa=(2.0, 0, 0, 0), mode=2, loc=(0, 3, 0))], group=2), apc("a bone that is already at rest", [bone(-1, r1)], group=2),
          apc("a bone with a negative scale", [bone(-1, r2, scale=(-1, 1, 1), loc=(1, 2, 3))], group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0001", name="ApplyPoseAsRest", op="ApplyPoseAsRest, PoseMatrix", const="Apply Pose as Rest Pose", model="pose", cases=cs + g2 + refs("apply_rest", o_apply_rest),
        what='makes every bone\'s rest matrix (relative to its parent) the product of the old rest matrix and the bone\'s pose matrix (translation, then the rotation of its mode, then scale, applied to column points as translation * rotation * scale; a zero quaternion or axis counts as no rotation) and returns the pose channels of every rotation mode to identity, so that every bone keeps its world matrix; selection, rotation mode and locks are kept and a parent that does not come first is refused',
        edge="a list without bones, zero quaternions and axes, a bone already at rest and a negative scale",
        rest="applying the pose of selected bones only (with the children keeping their world position), the armature object's own transform, bone roll and the bendy-bone properties, and the reference application's undo of the armature edit"))
    # ------------------------------------------------ POSE-0011 Flip Names
    def fn_(label, name, group=1):
        return Case(label, group, K("flip_name"), (), (), (), [name], (), [o_flip_name(name)], TOL)
    cs = [fn_("dot suffix L to R", "Arm.L"), fn_("dot suffix R to L", "Arm.R"), fn_("lower case suffix", "hand.l"), fn_("lower case r", "hand.r"), fn_("underscore separator", "leg_L"), fn_("dash separator", "foot-R"),
          fn_("Left to Right", "Arm.Left"), fn_("Right to Left", "Arm.Right"), fn_("left to right", "arm_left"), fn_("right to left", "arm_right"), fn_("LEFT to RIGHT", "ARM.LEFT"), fn_("RIGHT to LEFT", "ARM.RIGHT"),
          fn_("prefix word Left", "Left_Arm"), fn_("prefix word r", "r.leg"), fn_("a number suffix is kept", "Arm.L.001"), fn_("a number suffix on a prefixed name", "Left_Arm.012"), fn_("deeper name", "spine.upper.arm.L"),
          fn_("the suffix wins over the prefix", "L_arm_R"), fn_("a name with two separators and a side prefix", "Left_hand_01"),
          fn_("number groups with the digits 0 and 9", "Arm.L.100"), fn_("a number group of nines", "Arm.L.909"), fn_("a number group ending in 0", "Arm.R.0"), fn_("a number group of one digit", "Arm.L.9"), fn_("a prefix word with a number group of nines", "Left_Arm.99")]
    g2 = [fn_("a name without a separator is unchanged", "L", group=2), fn_("a name with no side word", "spine.001", group=2), fn_("a number only", ".5", group=2), fn_("an empty name", "", group=2),
          fn_("a side word that is only part of a word", "Cool.Lamp", group=2), fn_("mixed case Left is not a side word", "Arm.lEFT", group=2), fn_("a side letter in the middle", "a.L.b", group=2),
          fn_("a leading separator then the side letter", ".L", group=2), fn_("a trailing separator after a prefix side letter", "L.", group=2), fn_("a prefix side word with a number suffix only", "L.001", group=2),
          fn_("a trailing dot and digits that are not a number group", "Arm.L5", group=2), fn_("digits glued to the name", "Arm5", group=2), fn_("two number groups", "Arm.L.001.002", group=2), fn_("a trailing dot without digits", "Arm.L.", group=2), fn_("digits only", "123", group=2), fn_("two characters ending in a side letter, no separator", "xL", group=2),
          fn_("two characters ending in a right-hand letter, no separator", "aR", group=2), fn_("a trailing dot after a name", "Arm.", group=2), fn_("a side letter first, no separator", "Lx", group=2), fn_("a right-hand letter first, no separator", "rb", group=2), fn_("a side word first, no separator", "Leftie", group=2), fn_("a side prefix word and a bare number group", "Left.001", group=2), fn_("a side prefix with a number group", "L.arm.001", group=2), fn_("a suffix side word after a prefix side word", "Left.Arm.Right", group=2),
          fn_("a number group joined by an underscore is not a number group", "arm.L_001", group=2), fn_("a number group joined by a dash is not a number group", "arm.L-5", group=2), fn_("a right-hand word before a dash number", "arm.R-12", group=2), fn_("a left word before an underscore number", "arm.Left_007", group=2)]
    R.append(dict(id="D8-BLENDER-POSE-0011", name="FlipNames", op="FlipName", const="Flip Names", model="name", cases=cs + g2,
        what='turns the side of a bone name: after setting aside a trailing number group (a dot and digits), the word after the last separator (dot, underscore or dash) is flipped when it is one of L, l, Left, left, LEFT and their right-hand counterparts, otherwise the word before the first separator is flipped by the same rule, and a name with no such word is returned unchanged',
        edge="names without separators, with no side word, with number groups, with side words that are only part of a word or have another case, and the empty name",
        rest="the reference application's other side markers (letters in the middle of a word, the numeric postfix of duplicates beyond one group, names in other scripts), the renaming of the bone's constraint and driver targets and its option to flip only the selected bones"))
    # ------------------------------------------------ ANIM-0013 Move Channels
    def mc(label, chs, d, group=1, fn=o_move_channels):
        return Case(label, group, K("move_channels"), f_chans(chs), (), [float(d)], (), f_chans(fn(chs, d)), (), TOL)
    def chs_(sel_flags, kinds=None, groups=None):
        return [(i + 1, (kinds[i] if kinds else 0), (groups[i] if groups else -1), sel_flags[i]) for i in range(len(sel_flags))]
    S6 = chs_([0, 1, 1, 0, 1, 0])
    cs = [mc("up: a block of two selected channels passes one unselected channel above it", S6, 0), mc("down", S6, 1), mc("to top: the selected channels go first, in their order", S6, 2), mc("to bottom", S6, 3),
          mc("up with a run touching the top stays and the run below it moves", chs_([1, 0, 1, 1, 0, 1]), 0), mc("down with a run touching the bottom", chs_([1, 0, 1, 1, 0, 1]), 1),
          mc("up with alternating selection", chs_([0, 1, 0, 1, 0, 1]), 0), mc("down with alternating selection", chs_([1, 0, 1, 0, 1, 0]), 1),
          mc("up with a group channel and members moves them like any other channel", chs_([0, 1, 0, 1], kinds=[1, 0, 0, 0], groups=[-1, 1, 1, 1]), 0), mc("down with a selected group channel moves it like any other channel", chs_([1, 0, 0, 1, 0], kinds=[1, 0, 0, 1, 0], groups=[-1, 1, 1, -1, 4]), 1), mc("up with a selected group channel moves it like any other channel", chs_([0, 1, 0, 0, 1], kinds=[0, 1, 0, 0, 0], groups=[-1, -1, 2, -1, 2]), 0), mc("to top with a mix", chs_([0, 0, 1, 0, 1, 1, 0]), 2), mc("to bottom with a mix", chs_([0, 0, 1, 0, 1, 1, 0]), 3),
          mc("down with three selected in a row", chs_([0, 1, 1, 1, 0, 0]), 1), mc("up with three selected in a row", chs_([0, 0, 1, 1, 1, 0]), 0)]
    g2 = [mc("every channel selected", chs_([1, 1, 1]), 0, group=2), mc("no channel selected", chs_([0, 0, 0]), 1, group=2), mc("a single channel", chs_([1]), 2, group=2), mc("an empty list", [], 3, group=2),
          mc("the first channel selected cannot go up", chs_([1, 0, 0]), 0, group=2), mc("the last channel selected cannot go down", chs_([0, 0, 1]), 1, group=2),
          mc("selected channels already on top stay for to-top", chs_([1, 1, 0, 0]), 2, group=2), mc("selected channels already at the bottom stay for to-bottom", chs_([0, 0, 1, 1]), 3, group=2),
          mc("two channels swap", chs_([0, 1]), 0, group=2), mc("two channels swap downwards", chs_([1, 0]), 1, group=2),
          mc("down with a selected run of two at the bottom stays in order", chs_([0, 1, 1]), 1, group=2), mc("down with every channel selected", chs_([1, 1, 1]), 1, group=2),
          mc("down with a selected run of three at the bottom under an unselected one", chs_([0, 0, 1, 1, 1]), 1, group=2), mc("up with a selected run of two at the top stays in order", chs_([1, 1, 0]), 0, group=2)]
    g4 = [Case("direction 4", 4, K("move_channels"), f_chans(S6), (), [4.0]), Case("direction -1", 4, K("move_channels"), f_chans(S6), (), [-1.0])]
    R.append(dict(id="D8-BLENDER-ANIM-0013", name="MoveChannels", op="MoveChannels", const="Move Channels", model="chan", cases=cs + g2 + g4,
        what='moves the selected channels of a flat channel list up or down by one place past an unselected neighbour (a selected run moves as one block and stays in order, a selected channel at the end of the list stays), or to the top or the bottom of the list (selected channels first or last in their own order, the others keeping theirs), never changes which channels exist or their fields, and refuses a direction outside 0 to 3',
        edge="all or no channel selected, one channel, an empty list, selected channels already at the end they move towards and two-channel lists",
        rest="the reference application's moves within a group and between groups, its treatment of collapsed groups and the order of the underlying curves in the action"))
    # ------------------------------------------------ ANIM-0008 Delete Channels
    def dc(label, chs, group=1):
        return Case(label, group, K("delete_channels"), f_chans(chs), (), (), (), f_chans(o_delete_channels(chs)), (), TOL)
    cs = [dc("selected curve channels are removed", chs_([0, 1, 0, 1, 0])), dc("a selected group takes its members with it", [(1, 1, -1, 1), (2, 0, 1, 0), (3, 0, 1, 0), (4, 0, -1, 0), (5, 1, -1, 0), (6, 0, 5, 0)]),
          dc("a selected member leaves its group and the other members", [(1, 1, -1, 0), (2, 0, 1, 1), (3, 0, 1, 0)]), dc("a group with all members selected but not itself stays", [(1, 1, -1, 0), (2, 0, 1, 1), (3, 0, 1, 1)]),
          dc("two groups, one selected", [(10, 1, -1, 1), (11, 0, 10, 0), (20, 1, -1, 0), (21, 0, 20, 0), (22, 0, 20, 1)]), dc("a selected group and a selected member of another group", [(1, 1, -1, 1), (2, 0, 1, 0), (3, 1, -1, 0), (4, 0, 3, 1), (5, 0, 3, 0)]),
          dc("order of the remaining channels is kept", [(5, 0, -1, 0), (3, 0, -1, 1), (9, 0, -1, 0), (1, 0, -1, 0)])]
    g2 = [dc("an empty list", [], group=2), dc("nothing selected", chs_([0, 0, 0]), group=2), dc("everything selected", chs_([1, 1, 1]), group=2),
          dc("a selected curve channel whose id equals a group id does not remove that group's members", [(1, 1, -1, 0), (2, 0, 1, 0), (1, 0, -1, 1)], group=2),
          dc("a curve channel that names a missing group stays", [(1, 0, 7, 0), (2, 0, -1, 0)], group=2), dc("a selected group without members", [(1, 1, -1, 1), (2, 0, -1, 0)], group=2),
          dc("a group with id 0 takes its members", [(0, 1, -1, 1), (1, 0, 0, 0), (2, 0, -1, 0)], group=2), dc("a group nested in a selected group stays: only curve channels follow their group", [(1, 1, -1, 1), (2, 1, 1, 0), (3, 0, 1, 0), (4, 0, 2, 0)], group=2),
          dc("a member of a group with a negative id is not removed by a selected group", [(5, 1, -1, 1), (6, 0, -1, 0), (7, 0, 5, 0)], group=2)]
    R.append(dict(id="D8-BLENDER-ANIM-0008", name="DeleteChannels", op="DeleteChannels", const="Delete Channels", model="chan", cases=cs + g2,
        what='removes the selected channels from a flat channel list, and with a selected group channel (kind 1) every curve channel (kind 0) that names it as its group, keeps the order and the fields of all other channels, and leaves a group whose members were removed but which is not selected in place',
        edge="an empty list, nothing or everything selected, an id shared by a group and a curve channel, a curve channel naming a missing group and a selected group without members",
        rest="the removal of the animation curves, the empty actions and the animation data itself that the reference application ties to a deleted channel, its confirmation and its undo step, and the rules for locked or protected channels"))
    return R


# ---------------------------------------------------------------- C++ emission
def f17(x):
    x = float(x)
    if math.isnan(x): return "std::numeric_limits<double>::quiet_NaN()"
    if math.isinf(x): return "std::numeric_limits<double>::infinity()" if x > 0 else "-std::numeric_limits<double>::infinity()"
    if x == 0.0: return "0"
    return "%.17g" % x


def vec(v): return "{" + ",".join(f17(x) for x in v) + "}"


def strs(v): return "{" + ",".join('"%s"' % s.replace("\\", "\\\\").replace('"', '\\"') for s in v) + "}"


def emit_case(c):
    return '    {"%s", %d, %d, %s, %s, %s, %s, %s, %s, %s}' % (c.label.replace('"', "'"), c.group, c.kind, vec(c.inp), vec(c.aux), vec(c.prm), strs(c.strs), vec(c.exp), strs(c.expstrs), f17(c.tol))


PREFIX = {
    "curve": "In the kernel's animation operations model (functions of animops_sq29.h: a curve is a frame-sorted list of keys, each with a value, a left and a right handle, an interpolation mode, an easing, a handle type per side and a selected flag; every operation is a pure function that acts on the selected keys)",
    "pose": "In the kernel's animation operations model (functions of animops_sq29.h: a pose bone has a parent, a rest matrix relative to the parent, a location, a rotation in quaternion, Euler XYZ or axis-angle form, a scale, a selected flag and per-component locks; every operation is a pure function of the bone list)",
    "name": "In the kernel's animation operations model (functions of animops_sq29.h: bone names are plain text)",
    "chan": "In the kernel's animation operations model (functions of animops_sq29.h: a channel is an id, a kind (curve channel or group), the id of its group and a selected flag; every operation is a pure function of a flat channel list)",
}
TARGET = {"curve": "operation", "pose": "operation", "name": "operation", "chan": "operation"}


def clauses_of(r):
    cl = [("c1", "the result equals the closed form on every main table case: " + r["what"], 1), ("c2", "the same holds on the edge cases of the table: " + r["edge"], 2)]
    if any(c.group == 4 for c in r["cases"]):
        cl.append(("c3", "every invalid argument of the table is refused with an invalid-argument error and nothing else is returned", 4))
    return cl


def render(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_animops.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (closed forms of each operation), not from the C++ under test.",
            "#pragma once", "#include <limits>", '#include "../fam_animops_types.h"', "", "namespace fam_animops {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_animops.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_animops_data.h through fam_animops_support.h.",
             '#include "data/fam_animops_data.h"', '#include "fam_animops_support.h"', '#include "test_registry.h"', ""]
    for r in R:
        n = r["id"].split("-")[-1]
        var = "k%s_%s" % (n, r["name"])
        data.append("static const std::vector<Case> %s = {" % var)
        data.append(",\n".join(emit_case(c) for c in r["cases"]))
        data += ["};", ""]
        tests.append("D8_EXTRA_TEST(FamAnimops%s) {" % r["name"])
        tests.append("  const std::vector<fam_animops::Case>& cases = fam_animops::%s;" % var)
        for cid, _t, g in clauses_of(r):
            call = "CheckRefused" if g == 4 else ("CheckMain" if g == 1 else "CheckEdge")
            tests += ["  // clause: %s %s" % (r["id"], cid), "  fam_animops::%s(\"%s\", cases);" % (call, r["id"])]
        tests += ["}", ""]
    data.append("}  // namespace fam_animops")
    return "\n".join(data) + "\n", "\n".join(tests)


SPLIT0 = 5501


def tol_text(r):
    ts = sorted({c.tol for c in r["cases"]})
    parts = ["%g absolute on every number of the result" % TOL]
    if any(t > TOL for t in ts):
        parts.append("%s on the cases that come out of the Bezier frame solve or the exponential weights" % ", ".join("%g" % t for t in ts if t > TOL))
    return "; ".join(parts) + "; refusals, counts, flags and names exact"


def row_json(r, k):
    sid = "D8-BLENDER-SPLITB-%d" % (SPLIT0 + k)
    model = r.get("model", "curve")
    stmt = '%s, the "%s" operation %s; every invalid argument is refused with an invalid-argument error.' % (PREFIX[model], r["const"], r["what"])
    if not any(c.group == 4 for c in r["cases"]):
        stmt = '%s, the "%s" operation %s.' % (PREFIX[model], r["const"], r["what"])
    cnt = {g: sum(1 for c in r["cases"] if c.group == g) for g in (1, 2, 4)}
    corpus = "%d table cases (%d main, %d edge%s) on hand-built %s, expected values from tools/xo/family_harness/gen_animops.py" % (
        len(r["cases"]), cnt[1], cnt[2], (", %d refusals" % cnt[4]) if cnt[4] else "", {"curve": "curves", "pose": "bone lists", "name": "names", "chan": "channel lists"}[model])
    return {"id": r["id"], "split_id": sid, "rest": r["rest"], "op": r["op"], "const": r["const"], "test": "extra::FamAnimops" + r["name"], "statement": stmt,
            "clauses": [{"id": a, "text": b} for a, b, _ in clauses_of(r)], "corpus": corpus,
            "tolerance": {"class": "ABS", "threshold": tol_text(r)},
            "notes": "P2 animops 2026-12-24: table-driven family test (tests/extra/fam_animops_tests.cpp, data from tools/xo/family_harness/gen_animops.py) of the kernel function %s in the animation operations model; statement narrowed to that model; equality with the reference application's result is not claimed and lives in %s." % (r["op"], sid)}


def all_rows():
    return rows_a() + rows_b() + rows_c() + rows_d() + rows_e()


def build_outputs():
    R = all_rows()
    ids = [r["id"] for r in R]
    assert len(ids) == len(set(ids)), "duplicate row"
    for r in R:
        for g in (1, 2):
            assert any(c.group == g for c in r["cases"]), (r["id"], g)
    data, tests = render(R)
    return {OUT_DATA: data, OUT_TESTS: tests, OUT_ROWS: json.dumps([row_json(r, k) for k, r in enumerate(R)], indent=1, sort_keys=True) + "\n"}


def main():
    outs = build_outputs()
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p).read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad)); sys.exit(1)
        print("animops outputs up to date"); return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as fh: fh.write(t)
        print("wrote", os.path.relpath(p, ROOT))


if __name__ == "__main__":
    main()
