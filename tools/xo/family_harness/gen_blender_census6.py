#!/usr/bin/env python3
"""Independent oracle for the CENSUS6 batch (Blender census rows of the render-anim, mesh-subd-sculpt and direct-modeling factories).

Writes dino8-kernel/tests/extra/data/fam_blender_census6_data.h.  Nothing here calls the repository.  Expected values come from exact rational
arithmetic (fractions.Fraction on the binary doubles the C++ receives), from 60-digit decimal arithmetic (the inset corners, which need square
roots) and from textbook closed forms written out below (cubic Hermite and B-spline bases, line intersection, blend formulas).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_blender_census6.py          # regenerate
    python3 tools/xo/family_harness/gen_blender_census6.py --check  # fail when the committed file differs
"""
import math
import os
import random
import struct
import sys
from decimal import Decimal, getcontext
from fractions import Fraction as F

getcontext().prec = 60
OUT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "fam_blender_census6_data.h")
INF = float("inf")
NAN = float("nan")


def num(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if isinstance(x, (F, Decimal)):
        x = float(x)
    if x != x:
        return "std::numeric_limits<double>::quiet_NaN()"
    if x == INF:
        return "std::numeric_limits<double>::infinity()"
    if x == -INF:
        return "-std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    if r == "-0.0":
        r = "-0.0"
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def esc(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def arr(vals):
    return "{" + ", ".join(num(v) for v in vals) + "}"


def vecs(rows):
    return "{" + ", ".join(arr(r) for r in rows) + "}"


def f32(x):
    return struct.unpack("f", struct.pack("f", float(x)))[0]


TABLES = []


def table(struct_name, var, rows, fields):
    """rows: list of tuples; each field is a conversion function name"""
    TABLES.append((struct_name, var, rows, fields))


# ------------------------------------------------------------------------------------------------------------------------ keyframe channels
# keys: (time, value, mode) with mode 0 constant, 1 linear, 2 smooth.


def tangent(keys, i):
    n = len(keys)
    a = max(i - 1, 0)
    b = min(i + 1, n - 1)
    if a == b:
        return F(0)
    return (keys[b][1] - keys[a][1]) / (keys[b][0] - keys[a][0])


def cubic_coeffs(keys, s):
    """coefficients a, b, c, d of value(u) = a + b u + c u^2 + d u^3 on segment s, u in 0..1, from the end values and the end slopes times the width"""
    t0, v0, _ = keys[s]
    t1, v1, _ = keys[s + 1]
    dt = t1 - t0
    m0 = tangent(keys, s) * dt
    m1 = tangent(keys, s + 1) * dt
    return v0, m0, 3 * (v1 - v0) - 2 * m0 - m1, 2 * (v0 - v1) + m0 + m1


def channel_value(keys, x):
    n = len(keys)
    if n == 0:
        return F(0)
    ts = [k[0] for k in keys]
    if x <= ts[0]:
        return keys[0][1]
    if x >= ts[-1]:
        return keys[-1][1]
    hi = next(i for i in range(1, n) if ts[i] >= x)
    lo = hi - 1
    if ts[hi] == x:
        return keys[hi][1]
    u = (x - ts[lo]) / (ts[hi] - ts[lo])
    mode = keys[lo][2]
    if mode == 0:
        return keys[lo][1]
    if mode == 1:
        return keys[lo][1] + (keys[hi][1] - keys[lo][1]) * u
    a, b, c, d = cubic_coeffs(keys, lo)
    return a + b * u + c * u * u + d * u * u * u


def channel_slope(keys, x):
    n = len(keys)
    if n < 2 or x < keys[0][0] or x > keys[-1][0]:
        return F(0)
    s = max(i for i in range(n) if keys[i][0] <= x)
    s = min(s, n - 2)
    dt = keys[s + 1][0] - keys[s][0]
    u = (x - keys[s][0]) / dt
    mode = keys[s][2]
    if mode == 0:
        return F(0)
    if mode == 1:
        return (keys[s + 1][1] - keys[s][1]) / dt
    a, b, c, d = cubic_coeffs(keys, s)
    return (b + 2 * c * u + 3 * d * u * u) / dt


CHAN = []


def add_chan(label, keys, extra_times=()):
    fk = [(F(t), F(v), m) for t, v, m in keys]
    times = set(F(t) for t in extra_times)
    for i, k in enumerate(fk):
        times.add(k[0])
        if i + 1 < len(fk):
            w = fk[i + 1][0] - k[0]
            for q in (F(1, 4), F(1, 2), F(3, 4)):
                times.add(k[0] + w * q)
    if fk:
        times.add(fk[0][0] - 1)
        times.add(fk[0][0] - F(1, 8))
        times.add(fk[-1][0] + 1)
        times.add(fk[-1][0] + F(1, 8))
    queries = [(t, channel_value(fk, t), channel_slope(fk, t)) for t in sorted(times)]
    tangents = [tangent(fk, i) for i in range(len(fk))]
    CHAN.append((label, [(k[0], k[1], k[2]) for k in fk], queries, tangents))


add_chan("empty channel", [], [-2, 0, 1.5])
add_chan("one key", [(2, 3.5, 2)], [0, 2, 5])
add_chan("two keys, constant", [(0, 1, 0), (4, 5, 0)])
add_chan("two keys, linear", [(0, 1, 1), (4, 5, 1)])
add_chan("two keys, smooth equals the straight line", [(0, 1, 2), (4, 5, 2)])
add_chan("two keys, smooth, falling", [(-2, 3, 2), (6, -1, 2)])
add_chan("three keys, smooth, even spacing", [(0, 0, 2), (1, 1, 2), (2, 0, 2)])
add_chan("three keys, smooth, uneven spacing", [(0, 0, 2), (1, 4, 2), (5, 2, 2)])
add_chan("four keys, smooth, with a flat middle", [(0, 0, 2), (2, 1, 2), (4, 1, 2), (6, 3, 2)])
add_chan("four keys, mode of each left key (constant, linear, smooth)", [(0, 1, 0), (1, 3, 1), (3, 2, 2), (4, 6, 1)])
add_chan("mode of the last key is not used", [(0, 0, 1), (2, 2, 0), (3, 7, 2)])
add_chan("negative times and values", [(-4, -2, 2), (-3, 1.5, 0), (-1, 2.5, 2), (0.5, -3, 1)])
add_chan("five keys, smooth, a steep step", [(0, 0, 2), (1, 0, 2), (2, 10, 2), (3, 10, 2), (4, 10, 2)])
add_chan("keys at eighth-unit spacing", [(0, 0, 2), (0.125, 1, 2), (0.375, 0.5, 2), (1, 2, 2)])
rng = random.Random(6)
for i in range(10):
    n = rng.randint(2, 6)
    ts = sorted(rng.sample(range(-16, 17), n))
    keys = [(ts[j] / 4.0, rng.randint(-32, 32) / 8.0, rng.randint(0, 2)) for j in range(n)]
    add_chan("seeded channel %d (%d keys)" % (i, n), keys, [rng.randint(-20, 20) / 16.0])

# insertion sequences: (time, value, mode or -1 for "no mode given")
INS = []


def add_ins(label, ops):
    keys = {}
    for t, v, m in ops:
        keys[F(t)] = (F(v), 1 if m < 0 else m)
    want = [(t, keys[t][0], keys[t][1]) for t in sorted(keys)]
    INS.append((label, [(F(t), F(v), m) for t, v, m in ops], want))


add_ins("a key without a mode is linear", [(1, 2, -1)])
add_ins("a given mode is kept", [(1, 2, 0), (2, 3, 2), (3, 4, 1)])
add_ins("keys come out in time order", [(5, 1, -1), (1, 2, 0), (3, 3, 2), (-2, 4, -1)])
add_ins("a key at the same time replaces value and mode", [(1, 2, 0), (1, 9, 2)])
add_ins("a replacing key without a mode becomes linear", [(1, 2, 0), (1, 9, -1)])
add_ins("replacing the first and the last key", [(0, 1, 2), (4, 2, 2), (0, 5, 0), (4, 6, -1), (2, 3, 1)])
add_ins("a key one step above an existing time is kept apart", [(1, 2, 0), (1.0000000000000002, 3, 2)])
add_ins("a key one step below an existing time, inserted second, is kept apart", [(1.0000000000000002, 3, 2), (1, 2, 0)])
add_ins("a key one step below an existing time, inserted second, is kept apart (negative times)", [(-0.9999999999999999, 5, 0), (-1, 2, 1)])

# ------------------------------------------------------------------------------------------------------------------------ shape keys


def rel_eval(basis, keys):
    out = [[F(c) for c in p] for p in basis]
    for key in keys:
        if key["mute"]:
            continue
        value = min(max(F(key["value"]), F(key["smin"])), F(key["smax"]))
        ref = basis if key["relative_to"] < 0 else keys[key["relative_to"]]["points"]
        for v in range(len(basis)):
            w = value * (F(key["weights"][v]) if key["weights"] else 1)
            for c in range(3):
                out[v][c] += (F(key["points"][v][c]) - F(ref[v][c])) * w
    return out


REL = []


def add_rel(label, basis, keys, ok=True):
    want = rel_eval(basis, keys) if ok else []
    REL.append((label, basis, keys, ok, want))


def K(points, value, rel=-1, weights=(), smin=0.0, smax=1.0, mute=False):
    return {"points": points, "value": value, "relative_to": rel, "weights": list(weights), "smin": smin, "smax": smax, "mute": mute}


B3 = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 2.0, 0.0)]
UP = [(0.0, 0.0, 1.0), (1.0, 0.0, 3.0), (0.0, 2.0, -1.0)]
SIDE = [(2.0, 1.0, 0.0), (1.0, 1.0, 0.5), (-1.0, 2.0, 0.25)]
add_rel("no keys: the basis comes back", B3, [])
add_rel("one key at 1 reaches its points", B3, [K(UP, 1.0)])
add_rel("one key at 0.25", B3, [K(UP, 0.25)])
add_rel("one key at 0 changes nothing", B3, [K(UP, 0.0)])
add_rel("slider above its maximum is clamped", B3, [K(UP, 1.75)])
add_rel("slider below its minimum is clamped", B3, [K(UP, -0.5)])
add_rel("a wider slider range lets the value through", B3, [K(UP, 1.75, smin=-1.0, smax=2.0)])
add_rel("a wider slider range clamps at its own ends", B3, [K(UP, -3.0, smin=-1.0, smax=2.0), K(SIDE, 5.0, smin=-1.0, smax=2.0)])
add_rel("a slider range of one value", B3, [K(UP, 0.5, smin=0.75, smax=0.75)])
add_rel("two keys add their offsets", B3, [K(UP, 0.5), K(SIDE, 0.25)])
add_rel("a muted key adds nothing", B3, [K(UP, 0.5, mute=True), K(SIDE, 0.25)])
add_rel("vertex weights scale the offset per vertex", B3, [K(UP, 1.0, weights=[1.0, 0.5, 0.0])])
add_rel("vertex weights and the slider multiply", B3, [K(UP, 0.5, weights=[0.25, 1.0, 0.5])])
add_rel("weights of 0 everywhere leave the basis", B3, [K(UP, 1.0, weights=[0.0, 0.0, 0.0])])
add_rel("empty weights mean 1 at every vertex", B3, [K(UP, 0.5, weights=[])])
add_rel("a key measured from another key", B3, [K(UP, 1.0), K(SIDE, 0.5, rel=0)])
add_rel("a key measured from a later key", B3, [K(SIDE, 0.5, rel=1), K(UP, 1.0)])
add_rel("the reference key is not moved by its own slider", B3, [K(UP, 0.0), K(SIDE, 1.0, rel=0)])
add_rel("a key measured from itself adds nothing", B3, [K(UP, 1.0, rel=0)])
add_rel("a muted reference key still serves as the reference", B3, [K(UP, 1.0, mute=True), K(SIDE, 1.0, rel=0)])
add_rel("reference and weights together", B3, [K(UP, 1.0), K(SIDE, 1.0, rel=0, weights=[0.5, 0.25, 1.0])])
add_rel("a single vertex", [(1.0, 2.0, 3.0)], [K([(2.0, 4.0, 6.0)], 0.5)])
add_rel("no vertices", [], [K([], 0.5)])
add_rel("refused: a key with another point count", B3, [K(UP[:2], 1.0)], ok=False)
add_rel("refused: a key with one point more", B3, [K(UP + [(0.0, 0.0, 0.0)], 1.0)], ok=False)
add_rel("refused: weights of another length", B3, [K(UP, 1.0, weights=[1.0, 1.0])], ok=False)
add_rel("refused: weights with one value more", B3, [K(UP, 1.0, weights=[1.0, 1.0, 1.0, 1.0])], ok=False)
add_rel("refused: weights of another length on the second key", B3, [K(UP, 1.0, weights=[1.0, 0.5, 0.25]), K(SIDE, 1.0, weights=[1.0, 1.0])], ok=False)
add_rel("refused: weights with one value more on the third key", B3, [K(UP, 1.0), K(SIDE, 0.5, weights=[]), K(UP, 1.0, weights=[1.0, 1.0, 1.0, 1.0])], ok=False)
add_rel("accepted: weights of the right length on a later key", B3, [K(UP, 1.0), K(SIDE, 0.5, weights=[0.5, 1.0, 0.25])])
add_rel("refused: reference index below -1", B3, [K(UP, 1.0, rel=-2)], ok=False)
add_rel("refused: reference index equal to the key count", B3, [K(UP, 1.0), K(SIDE, 1.0, rel=2)], ok=False)
add_rel("accepted: reference index of the last key", B3, [K(UP, 1.0, rel=1), K(SIDE, 1.0)])
add_rel("refused: slider minimum above maximum", B3, [K(UP, 0.5, smin=0.5, smax=0.25)], ok=False)
add_rel("refused: slider minimum not a number", B3, [K(UP, 0.5, smin=NAN)], ok=False)
add_rel("refused: slider maximum not a number", B3, [K(UP, 0.5, smax=NAN)], ok=False)
add_rel("refused: a bad second key even when the first is fine", B3, [K(UP, 1.0), K(SIDE[:1], 1.0)], ok=False)

# absolute keys: mode 0 linear, 1 Catmull-Rom, 2 B-spline


def abs_eval(keys, time, mode):
    last = len(keys) - 1
    t = min(max(F(time), F(0)), F(last))
    i = min(math.floor(t), max(last - 1, 0))
    f = t - i if last > 0 else F(0)

    def P(j):
        return keys[min(max(j, 0), last)]

    out = []
    for v in range(len(keys[0])):
        comp = []
        for c in range(3):
            p = [F(P(i + d)[v][c]) for d in (-1, 0, 1, 2)]
            if mode == 0:
                val = p[1] * (1 - f) + p[2] * f
            elif mode == 1:
                m1 = (p[2] - p[0]) / 2
                m2 = (p[3] - p[1]) / 2
                val = (2 * f**3 - 3 * f**2 + 1) * p[1] + (f**3 - 2 * f**2 + f) * m1 + (-2 * f**3 + 3 * f**2) * p[2] + (f**3 - f**2) * m2
            else:
                basis = [[1, 4, 1, 0], [-3, 0, 3, 0], [3, -6, 3, 0], [-1, 3, -3, 1]]
                val = sum(F(1, 6) * sum(basis[k][d] * f**k for k in range(4)) * p[d] for d in range(4))
            comp.append(val)
        out.append(comp)
    return out


ABS = []


def add_abs(label, keys, time, mode, ok=True):
    want = abs_eval(keys, time, mode) if ok else []
    ABS.append((label, keys, time, mode, ok, want))


A0 = [(0.0, 0.0, 0.0), (1.0, 2.0, 0.0)]
A1 = [(1.0, 0.0, 1.0), (2.0, 4.0, 0.0)]
A2 = [(3.0, 1.0, 1.0), (2.0, 2.0, 2.0)]
A3 = [(2.0, -1.0, 0.0), (5.0, 3.0, -1.0)]
A4 = [(0.0, 1.0, 2.0), (4.0, 4.0, 4.0)]
KEYS5 = [A0, A1, A2, A3, A4]
for mode, mname in ((0, "linear"), (1, "Catmull-Rom"), (2, "B-spline")):
    for time in (0.0, 0.25, 0.5, 1.0, 1.5, 2.0, 2.75, 3.0, 3.5, 4.0):
        add_abs("%s, five keys, time %g" % (mname, time), KEYS5, time, mode)
    add_abs("%s, time below the first key is clamped" % mname, KEYS5, -3.5, mode)
    add_abs("%s, time above the last key is clamped" % mname, KEYS5, 99.0, mode)
    add_abs("%s, two keys, time 0.5" % mname, KEYS5[:2], 0.5, mode)
    add_abs("%s, two keys, time 1" % mname, KEYS5[:2], 1.0, mode)
    add_abs("%s, three keys, time 1.5" % mname, KEYS5[:3], 1.5, mode)
    add_abs("%s, one key" % mname, KEYS5[:1], 0.7, mode)
    add_abs("%s, one key at time 0" % mname, KEYS5[:1], 0.0, mode)
add_abs("Catmull-Rom, a single moving vertex", [[(0.0, 0.0, 0.0)], [(1.0, 3.0, 0.0)], [(3.0, 3.0, 2.0)], [(4.0, 0.0, 2.0)]], 1.25, 1)
add_abs("B-spline, a single moving vertex", [[(0.0, 0.0, 0.0)], [(1.0, 3.0, 0.0)], [(3.0, 3.0, 2.0)], [(4.0, 0.0, 2.0)]], 1.25, 2)
add_abs("refused: no keys", [], 0.0, 0, ok=False)
add_abs("refused: keys with different point counts", [A0, A1[:1]], 0.5, 0, ok=False)
add_abs("refused: keys with different point counts, later key", [A0, A1, A2[:1]], 0.5, 1, ok=False)
add_abs("refused: time not a number", KEYS5, NAN, 0, ok=False)
add_abs("refused: time plus infinity", KEYS5, INF, 1, ok=False)
add_abs("refused: time minus infinity", KEYS5, -INF, 2, ok=False)

# ------------------------------------------------------------------------------------------------------------------------ vertex group lock
# a vertex is a list of (group, weight); weights are float32 values


def lock_eval(verts, locked):
    out = []
    for v in verts:
        locked_sum = sum(F(w) for g, w in v if g in locked)
        free_sum = sum(F(w) for g, w in v if g not in locked)
        if not (free_sum > 0):
            out.append([(g, w) for g, w in v])
            continue
        scale = max(F(0), 1 - locked_sum) / free_sum
        out.append([(g, w) if g in locked else (g, f32(min(F(1), F(w) * scale))) for g, w in v])
    return out


LOCK = []


def add_lock(label, groups, verts, locked, ok=True):
    want = lock_eval(verts, set(locked)) if ok else []
    LOCK.append((label, groups, verts, locked, ok, want))


add_lock("nothing locked, one group: the weight becomes 1", 2, [[(0, 0.25)], [(1, 0.5)], [(0, 1.0)]], [])
add_lock("nothing locked, two groups: they add up to 1", 3, [[(0, 0.25), (1, 0.25)], [(0, 0.5), (1, 0.25), (2, 0.25)]], [])
add_lock("nothing locked, unequal weights keep their ratio", 2, [[(0, 0.75), (1, 0.25)], [(0, 0.125), (1, 0.5)]], [])
add_lock("one group locked: its weight stays and the others fill up to 1", 3, [[(0, 0.25), (1, 0.5), (2, 0.5)]], [0])
add_lock("a locked weight that is the only one stays as it is", 2, [[(0, 0.25)], [(1, 0.5)]], [0])
add_lock("locked weights adding up to 1 give the others 0", 3, [[(0, 0.5), (1, 0.5), (2, 0.25)]], [0, 1])
add_lock("locked weights adding up above 1 give the others 0", 3, [[(0, 0.75), (1, 0.75), (2, 0.5)]], [0, 1])
add_lock("free weights all 0 while the locked ones are under 1 stay as they are", 3, [[(0, 0.25), (1, 0.0), (2, 0.0)]], [0])
add_lock("a vertex in no group", 2, [[], [(0, 0.5), (1, 0.5)]], [])
add_lock("a vertex whose weights are all 0 keeps its membership", 2, [[(0, 0.0), (1, 0.0)]], [])
add_lock("each vertex is scaled on its own", 3, [[(0, 0.5), (1, 0.25)], [(0, 0.125), (2, 0.125)], [(1, 0.5)]], [])
add_lock("lock on a group that a vertex is not in", 3, [[(1, 0.25), (2, 0.25)]], [0])
add_lock("two locked groups, one free", 4, [[(0, 0.125), (1, 0.125), (2, 0.5), (3, 0.25)]], [0, 1])
add_lock("a locked group listed twice", 3, [[(0, 0.25), (1, 0.5)]], [0, 0])
add_lock("a free weight that scales to exactly 1", 2, [[(0, 0.25), (1, 0.5)], [(1, 0.125)]], [0])
add_lock("refused: locked group index below 0", 2, [[(0, 0.5)]], [-1], ok=False)
add_lock("refused: locked group index equal to the group count", 2, [[(0, 0.5)]], [2], ok=False)
add_lock("refused: a bad locked group index after a good one", 3, [[(0, 0.5), (1, 0.25)]], [0, 5], ok=False)
add_lock("refused: a negative locked group index after two good ones", 3, [[(0, 0.5), (1, 0.25)]], [1, 2, -1], ok=False)
add_lock("accepted: every locked index in range, the last one is the last group", 3, [[(0, 0.125), (1, 0.25), (2, 0.5)]], [0, 2])
add_lock("accepted: locked group index of the last group", 2, [[(0, 0.5), (1, 0.25)]], [1])

# ------------------------------------------------------------------------------------------------------------------------ inset of a face
# Polygons live in a plane given by an orthonormal frame (e1, e2, e3); the 3D vertices are exact (integers, or multiples of 1/3 that a float32 holds to 1e-7).


def D(x):
    x = F(x)
    return Decimal(x.numerator) / Decimal(x.denominator)


def inset_corners(ring, dist):
    """ring: 2D vertices (Decimals) of a convex polygon in either winding.  Returns the corners of the polygon bounded by lines parallel to the edges and dist inside them, and the winding sign (+1 counter-clockwise)."""
    n = len(ring)
    area2 = sum(ring[i][0] * ring[(i + 1) % n][1] - ring[(i + 1) % n][0] * ring[i][1] for i in range(n))
    sign = 1 if area2 > 0 else -1
    lines = []  # (point on the moved line, unit direction, unit inward normal)
    for i in range(n):
        p, q = ring[i], ring[(i + 1) % n]
        dx, dy = q[0] - p[0], q[1] - p[1]
        ln = (dx * dx + dy * dy).sqrt()
        ux, uy = dx / ln, dy / ln
        inward = (-uy * sign, ux * sign)
        lines.append(((p[0] + inward[0] * dist, p[1] + inward[1] * dist), (ux, uy), inward))
    out = []
    for i in range(n):
        (p0, d0, _n0), (p1, d1, n1) = lines[(i - 1) % n], lines[i]
        det = d0[0] * (-d1[1]) - d0[1] * (-d1[0])
        if abs(det) < Decimal("1e-40"):
            out.append((ring[i][0] + n1[0] * dist, ring[i][1] + n1[1] * dist))  # two parallel edges: the corner just moves in by dist
            continue
        rx, ry = p1[0] - p0[0], p1[1] - p0[1]
        s = (rx * (-d1[1]) - ry * (-d1[0])) / det
        out.append((p0[0] + d0[0] * s, p0[1] + d0[1] * s))
    return out, sign


FRAMES = {
    "z": ((1, 0, 0), (0, 1, 0), (0, 0, 1)),
    "x": ((0, 1, 0), (0, 0, 1), (1, 0, 0)),
    "tilt": ((F(1, 3), F(2, 3), F(2, 3)), (F(2, 3), F(1, 3), F(-2, 3)), (F(-2, 3), F(2, 3), F(-1, 3))),
}
INSET = []


def add_inset(label, frame, poly, distance, depth=0.0, ok=True, face=None, origin=(0, 0, 0), before=(), after=()):
    """The mesh holds the polygons of `before`, then `poly` (the face that is inset unless `face` overrides the index), then those of `after`, all in one plane."""
    fr = FRAMES[frame]
    verts, faces = [], []
    for pl in list(before) + [poly] + list(after):
        idx = []
        for (a, b) in pl:
            verts.append(tuple(F(origin[c]) + F(fr[0][c]) * a + F(fr[1][c]) * b for c in range(3)))
            idx.append(len(verts) - 1)
        faces.append(idx + ([idx[-1]] if len(idx) == 3 else []))
    fi = len(before) if face is None else face
    want_new, want_faces = [], []
    if ok:
        corners, sign = inset_corners([(D(a), D(b)) for a, b in poly], D(distance))
        for (a, b) in corners:
            want_new.append(tuple(float(D(origin[c]) + D(fr[0][c]) * a + D(fr[1][c]) * b + D(fr[2][c]) * sign * D(depth)) for c in range(3)))
        n = len(poly)
        base = len(verts)
        idx = faces[fi][:n]
        frames_ = [[idx[i], idx[(i + 1) % n], base + (i + 1) % n, base + i] for i in range(n)]
        inner = [base, base + 1, base + 2, base + 3 if n == 4 else base + 2]
        want_faces = [f for i, f in enumerate(faces) if i != fi] + frames_ + [inner]
    INSET.append((label, [tuple(float(x) for x in v) for v in verts], faces, fi, distance, depth, ok, want_new, want_faces))


SQ = [(0, 0), (8, 0), (8, 4), (0, 4)]
TRI = [(0, 0), (4, 0), (0, 3)]
add_inset("rectangle 8 by 4 in the XY plane, inset 1", "z", SQ, 1.0)
add_inset("rectangle, inset a quarter", "z", SQ, 0.25)
add_inset("rectangle, just below the collapse (inset 1.9 of half-width 2)", "z", SQ, 1.9)
add_inset("rectangle, inset 1 with depth 1.5 along the face normal", "z", SQ, 1.0, 1.5)
add_inset("rectangle, inset 1 with depth -2", "z", SQ, 1.0, -2.0)
add_inset("rectangle listed clockwise: the depth goes the other way", "z", SQ[::-1], 1.0, 1.5)
add_inset("rectangle in the YZ plane (normal along X)", "x", SQ, 1.0, 1.0)
add_inset("rectangle in a tilted plane", "tilt", [(0, 0), (6, 0), (6, 3), (0, 3)], 1.0, 0.5)
add_inset("rectangle away from the origin", "z", [(10, -4), (14, -4), (14, 2), (10, 2)], 1.0, 0.0, origin=(1, 2, 3))
add_inset("right triangle 3-4-5, inset 0.5", "z", TRI, 0.5)
add_inset("right triangle 3-4-5, just below the inradius (0.9 of 1)", "z", TRI, 0.9)
add_inset("right triangle 3-4-5, with depth 0.75", "z", TRI, 0.5, 0.75)
add_inset("triangle listed clockwise, with depth 1", "z", TRI[::-1], 0.5, 1.0)
add_inset("scalene triangle", "z", [(0, 0), (6, 0), (3, 4)], 0.5)
add_inset("parallelogram with a 3-4-5 slanted side", "z", [(0, 0), (8, 0), (11, 4), (3, 4)], 0.75)
add_inset("trapezoid in the tilted plane with depth", "tilt", [(0, 0), (9, 0), (6, 3), (3, 3)], 0.5, 0.25)
add_inset("a quad with one straight corner (cross product 0)", "z", [(0, 0), (4, 0), (4, 4), (2, 2)], 0.5)
add_inset("a face with a face before and a face after it", "z", SQ, 1.0, 0.5, before=[[(10, 0), (12, 0), (12, 2), (10, 2)]], after=[[(20, 0), (22, 0), (21, 2)]])
add_inset("the first face of three: the other two come first in the result", "z", SQ, 1.0, 0.5, after=[[(10, 0), (12, 0), (12, 2), (10, 2)], [(20, 0), (22, 0), (21, 2)]])
add_inset("the last face of two", "z", TRI, 0.5, 0.0, before=[SQ])
add_inset("refused: face index below 0", "z", SQ, 1.0, ok=False, face=-1)
add_inset("refused: face index equal to the face count", "z", SQ, 1.0, ok=False, face=1)
add_inset("refused: distance 0", "z", SQ, 0.0, ok=False)
add_inset("refused: negative distance", "z", SQ, -1.0, ok=False)
add_inset("refused: distance not a number", "z", SQ, NAN, ok=False)
add_inset("refused: infinite distance", "z", SQ, INF, ok=False)
add_inset("refused: depth not a number", "z", SQ, 1.0, NAN, ok=False)
add_inset("refused: infinite depth", "z", SQ, 1.0, INF, ok=False)
add_inset("refused: distance equal to the half-width of the rectangle (the short edge vanishes)", "z", SQ, 2.0, ok=False)
add_inset("refused: distance beyond the half-width of the rectangle", "z", SQ, 2.5, ok=False)
add_inset("refused: distance equal to the inradius of the 3-4-5 triangle", "z", TRI, 1.0, ok=False)
add_inset("refused: distance beyond the inradius of the triangle", "z", TRI, 1.5, ok=False)
add_inset("refused: a concave quad (arrow head)", "z", [(0, 0), (4, 0), (1, 1), (0, 4)], 0.1, ok=False)


def failing_edges(poly, dist):
    ring = [(D(a), D(b)) for a, b in poly]
    corners, _ = inset_corners(ring, D(dist))
    n = len(ring)
    bad = []
    for i in range(n):
        ex, ey = corners[(i + 1) % n][0] - corners[i][0], corners[(i + 1) % n][1] - corners[i][1]
        dx, dy = ring[(i + 1) % n][0] - ring[i][0], ring[(i + 1) % n][1] - ring[i][1]
        if ex * dx + ey * dy <= 0:
            bad.append(i)
    return bad


# a concave quad (arrow head) with its reflex corner at every list position, in both windings
ARROW = [(0, 0), (4, 0), (1, 1), (0, 4)]
for r in range(4):
    add_inset("refused: concave quad, reflex corner at list position %d" % ((2 - r) % 4), "z", ARROW[r:] + ARROW[:r], 0.1, ok=False)
for r in range(4):
    add_inset("refused: concave quad listed clockwise, reflex corner at list position %d" % r, "z", (ARROW[::-1])[r:] + (ARROW[::-1])[:r], 0.1, ok=False)
# a corner that is only a little reflex: cross product 2.4e-7 (above the 1e-9 limit), and one of 4.7e-10 (below it)
add_inset("refused: a slightly reflex corner (cross product 2.4e-7)", "z", [(0, 0), (4, 0), (4, 4), (2, 2 - 2.0 ** -21)], 0.1, ok=False)
add_inset("a reflex corner far below the limit counts as straight (cross product 4.7e-10)", "z", [(-4, 0), (0, 0), (4, -2.0 ** -29), (0, 3)], 0.5)
# a thin triangle: the sharp corner folds back (denominator 3e-10) or only almost (5e-9)
add_inset("refused: a very thin triangle whose sharp corner folds back", "z", [(0, 0), (10, 0), (0, 2.0 ** -12)], 2.0 ** -13, ok=False)
add_inset("a thin triangle that is just thick enough", "z", [(0, 0), (10, 0), (0, 2.0 ** -10)], 2.0 ** -13)
# a right trapezoid where exactly one edge turns around first: every list position of that edge
TRAP = [(0, 0), (10, 0), (2, 4), (0, 4)]
first = None
dd = 0.01
while dd < 4.0:
    bad = failing_edges(TRAP, dd)
    if bad and first is None:
        first = dd
        assert len(bad) == 1, bad
        bad_edge = bad[0]
    if len(failing_edges(TRAP, dd)) > 1:
        break
    dd = round(dd + 0.01, 2)
D_ONE = round(first + 0.02, 2)
D_OK = round(first - 0.04, 2)
assert len(failing_edges(TRAP, D_ONE)) == 1 and failing_edges(TRAP, D_OK) == [] and failing_edges(TRAP, first - 0.01) == []
for r in range(4):
    add_inset("refused: trapezoid, only the edge at list position %d turns around" % ((bad_edge - r) % 4), "z", TRAP[r:] + TRAP[:r], D_ONE, ok=False)
add_inset("trapezoid just below the distance where an edge turns around", "z", TRAP, D_OK)
add_inset("trapezoid, rotated list, just below the distance where an edge turns around", "z", TRAP[2:] + TRAP[:2], D_OK, 0.5)

# ------------------------------------------------------------------------------------------------------------------------ colour and texture nodes
# Mix blend modes (number = position in the kernel's enumeration): 0 mix, 1 darken, 2 multiply, 3 lighten, 4 screen, 5 overlay, 6 add, 7 subtract, 8 difference, 9 divide
MODE_NAMES = ["mix", "darken", "multiply", "lighten", "screen", "overlay", "add", "subtract", "difference", "divide"]


def mix_channel(mode, fac, a, b):
    facm = 1 - fac
    if mode == 0:
        return a * facm + b * fac
    if mode == 1:
        return min(a, b * fac)
    if mode == 2:
        return facm * a + fac * a * b
    if mode == 3:
        return max(a, b * fac)
    if mode == 4:
        return 1 - (facm + fac * (1 - b)) * (1 - a)
    if mode == 5:
        return a * (facm + 2 * fac * b) if a < F(1, 2) else 1 - (facm + 2 * fac * (1 - b)) * (1 - a)
    if mode == 6:
        return a + fac * b
    if mode == 7:
        return a - fac * b
    if mode == 8:
        return facm * a + fac * abs(a - b)
    return facm * a + fac * a / b if b != 0 else a


MIX = []


def add_mix(label, mode, fac, a, b, clamp=False):
    want = [mix_channel(mode, F(fac), F(a[i]), F(b[i])) for i in range(3)]
    if clamp:
        want = [min(max(x, F(0)), F(1)) for x in want]
    MIX.append((label, mode, fac, a, b, clamp, want))


PAIRS = [((0.25, 0.5, 0.75), (0.5, 0.125, 0.875)), ((0.75, 0.25, 0.5), (0.25, 1.0, 0.0)), ((0.5, 0.375, 0.625), (0.75, 0.5, 0.25)),
         ((1.5, -0.25, 0.4375), (0.5, 2.0, -0.5))]
for mode in range(10):
    for fac in (0.0, 0.25, 0.5, 1.0):
        for k, (a, b) in enumerate(PAIRS):
            add_mix("%s, factor %g, pair %d" % (MODE_NAMES[mode], fac, k), mode, fac, a, b)
    add_mix("%s, factor 0.75, results limited to 0..1" % MODE_NAMES[mode], mode, 0.75, PAIRS[3][0], PAIRS[3][1], True)
    add_mix("%s, factor 0.75, results inside 0..1 are not changed by the limit" % MODE_NAMES[mode], mode, 0.75, PAIRS[0][0], PAIRS[0][1], True)
add_mix("divide by 0 keeps the first colour", 9, 1.0, (0.5, 0.25, 0.75), (0.0, 0.0, 0.0))
add_mix("divide, only the red divisor is 0", 9, 0.5, (0.5, 0.25, 0.75), (0.0, 0.5, 0.25))
add_mix("overlay at exactly 0.5 takes the upper branch", 5, 1.0, (0.5, 0.5, 0.5), (0.25, 0.5, 0.75))
add_mix("overlay just below 0.5 takes the lower branch", 5, 1.0, (0.4999999, 0.4999999, 0.4999999), (0.25, 0.5, 0.75))
add_mix("overlay just above 0.5 takes the upper branch", 5, 1.0, (0.5000001, 0.5000001, 0.5000001), (0.25, 0.75, 0.125))
add_mix("overlay just above 0.5, factor 0.5", 5, 0.5, (0.5000001, 0.5000001, 0.5000001), (0.25, 0.75, 0.125))
add_mix("overlay at 0.55, 0.59 and 0.625 takes the upper branch", 5, 1.0, (0.55, 0.59, 0.625), (0.25, 0.75, 0.125))
add_mix("overlay at 0.55, 0.59 and 0.625 takes the upper branch, factor 0.25", 5, 0.25, (0.55, 0.59, 0.625), (0.125, 0.25, 0.75))
add_mix("overlay at 0.45, 0.49 and 0.4999 takes the lower branch", 5, 1.0, (0.45, 0.49, 0.4999), (0.25, 0.75, 0.125))

# Checker: (u, v, repeat u, repeat v, first colour?)
CHECK = []


def add_check(label, u, v, ru, rv):
    i = math.floor(F(u) * max(ru, 1))
    j = math.floor(F(v) * max(rv, 1))
    CHECK.append((label, u, v, ru, rv, (i + j) % 2 == 0))


add_check("origin cell", 0.0, 0.0, 1, 1)
for u, v in ((0.25, 0.25), (0.75, 0.25), (0.25, 0.75), (0.75, 0.75)):
    add_check("one repeat, point (%g, %g)" % (u, v), u, v, 1, 1)
for u, v in ((0.125, 0.125), (0.375, 0.125), (0.625, 0.125), (0.875, 0.125), (0.125, 0.375), (0.375, 0.375), (0.875, 0.875), (0.625, 0.875)):
    add_check("four by four, point (%g, %g)" % (u, v), u, v, 4, 4)
add_check("cell edge in u belongs to the next cell (u = 0.5, two repeats)", 0.5, 0.25, 2, 2)
add_check("cell edge in v belongs to the next cell (v = 0.5, two repeats)", 0.25, 0.5, 2, 2)
add_check("both on cell edges", 0.5, 0.5, 2, 2)
add_check("unit edge in u", 1.0, 0.25, 1, 1)
add_check("unit edge in v", 0.25, 1.0, 1, 1)
add_check("odd count swaps colours from one unit to the next (3 repeats, u = 1.125)", 1.125, 0.125, 3, 3)
add_check("odd count, u = 0.125", 0.125, 0.125, 3, 3)
add_check("different counts in the two directions", 0.625, 0.625, 2, 5)
add_check("different counts, second point", 0.625, 0.125, 5, 2)
add_check("negative u", -0.25, 0.25, 2, 2)
add_check("negative u, one repeat", -0.25, 0.25, 1, 1)
add_check("negative v", 0.25, -0.25, 2, 2)
add_check("both negative", -0.25, -0.25, 1, 1)
add_check("negative edge value", -0.5, 0.25, 2, 2)
add_check("far from the origin", 37.375, -12.625, 3, 2)
add_check("repeat 0 counts as 1 (u)", 1.25, 0.25, 0, 1)
add_check("repeat 0 counts as 1 (v)", 0.25, 1.25, 1, 0)
add_check("negative repeat counts as 1 (u)", 1.25, 0.25, -3, 1)
add_check("negative repeat counts as 1 (v)", 0.25, 1.25, 1, -7)
add_check("repeat -1 and 1 agree at a point of the second unit cell", 1.25, 0.25, -1, 1)

# vectors for combine/separate XYZ and the distance from the origin
VECS = [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-1.5, 0.25, 7.0), (1e-3, -2e3, 0.5), (3.0, 4.0, 0.0), (0.0, -5.0, 12.0), (1.0, 1.0, 1.0), (-0.0, 2.0, -4.0), (1e100, 0.0, 0.0), (2.0, 3.0, 6.0)]
DIST = [(v, float(math.sqrt(D(v[0]) ** 2 + D(v[1]) ** 2 + D(v[2]) ** 2))) for v in VECS]

# RGBA values: (r, g, b, a)
RGBA = [(0.0, 0.0, 0.0, 0.0), (0.25, 0.5, 0.75, 1.0), (1.0, 0.0, 0.5, 0.25), (-0.5, 1.5, 2.0, -1.0), (0.125, 0.25, 0.375, 0.5), (1e-9, 1e9, -1e-9, 0.9999999)]

# piecewise-linear curves: x values strictly increasing
CURVES = {
    "empty": [],
    "one point": [(0.5, 0.25)],
    "two points": [(0.0, 0.0), (1.0, 0.5)],
    "three points": [(0.0, 0.0), (0.25, 0.75), (1.0, 0.5)],
    "four points, uneven": [(-1.0, 2.0), (0.0, -1.0), (0.5, 3.0), (2.0, 3.0)],
    "steep step": [(0.5, 0.0), (0.5625, 1.0)],
    "two points one step apart": [(0.5, 0.0), (0.5000000000000001, 1.0)],
    "three points, the last two one step apart": [(0.0, 0.0), (1.0, 1.0), (1.0000000000000002, 3.0)],
    "four points, the first two and the last two one step apart": [(-1.0000000000000002, 2.0), (-1.0, -1.0), (0.5, 3.0), (0.5000000000000001, 0.25)],
}


def curve_value(pts, x):
    x = F(x)
    if not pts:
        return x
    p = [(F(a), F(b)) for a, b in pts]
    if x <= p[0][0]:
        return p[0][1]
    if x >= p[-1][0]:
        return p[-1][1]
    for i in range(len(p) - 1):
        if p[i][0] <= x <= p[i + 1][0]:
            return p[i][1] + (p[i + 1][1] - p[i][1]) * (x - p[i][0]) / (p[i + 1][0] - p[i][0])
    raise AssertionError


CURVE_Q = [-2.0, -1.0000000000000002, -1.0, -0.5, 0.0, 0.125, 0.25, 0.375, 0.5, 0.5000000000000001, 0.53125, 0.5625, 0.75, 1.0, 1.0000000000000002, 1.5, 2.0, 3.0]
CURVE_CASES = []
for name, pts in CURVES.items():
    CURVE_CASES.append((name, pts, [(x, curve_value(pts, x)) for x in CURVE_Q]))
BAD_CURVES = [("equal x values", [(0.0, 0.0), (0.0, 1.0)]), ("decreasing x values", [(1.0, 0.0), (0.5, 1.0)]), ("a later point goes back", [(0.0, 0.0), (1.0, 1.0), (0.5, 2.0)]),
              ("x not a number", [(NAN, 0.0)]), ("y not a number", [(0.0, NAN), (1.0, 1.0)]), ("x infinite", [(0.0, 0.0), (INF, 1.0)]), ("y infinite", [(0.0, -INF)])]

RGBC = []


def add_rgbc(label, comb, r, g, b, col, fac):
    cc = [curve_value(comb, x) for x in col]
    curved = [curve_value(r, cc[0]), curve_value(g, cc[1]), curve_value(b, cc[2])]
    want = [F(col[i]) * (1 - F(fac)) + curved[i] * F(fac) for i in range(3)]
    RGBC.append((label, comb, r, g, b, col, fac, want))


C2 = CURVES["two points"]
C3 = CURVES["three points"]
C4 = CURVES["four points, uneven"]
add_rgbc("all curves empty: identity", [], [], [], [], (0.25, 0.5, 0.75), 1.0)
add_rgbc("only the combined curve", C3, [], [], [], (0.125, 0.25, 0.5), 1.0)
add_rgbc("only the red curve", [], C3, [], [], (0.125, 0.25, 0.5), 1.0)
add_rgbc("only the green curve", [], [], C3, [], (0.125, 0.25, 0.5), 1.0)
add_rgbc("only the blue curve", [], [], [], C3, (0.125, 0.25, 0.5), 1.0)
add_rgbc("combined first, then each channel", C2, C3, C4, CURVES["steep step"], (0.25, 0.5, 0.75), 1.0)
add_rgbc("the order of the two stages matters", C3, C2, C2, C2, (0.125, 0.5, 1.0), 1.0)
add_rgbc("factor 0 returns the input", C3, C2, C4, C3, (0.25, 0.5, 0.75), 0.0)
add_rgbc("factor 0.25", C3, C2, C4, C3, (0.25, 0.5, 0.75), 0.25)
add_rgbc("factor 0.5", C3, C2, C4, C3, (0.25, 0.5, 0.75), 0.5)
add_rgbc("channels outside the curve ends", C3, C2, C4, C3, (-0.5, 1.5, 3.0), 1.0)
add_rgbc("each channel uses its own curve", [], C2, C3, C4, (0.5, 0.5, 0.5), 1.0)

VECC = []


def add_vecc(label, cx, cy, cz, v, fac):
    curved = [curve_value(cx, v[0]), curve_value(cy, v[1]), curve_value(cz, v[2])]
    want = [F(v[i]) * (1 - F(fac)) + curved[i] * F(fac) for i in range(3)]
    VECC.append((label, cx, cy, cz, v, fac, want))


add_vecc("all curves empty: identity", [], [], [], (0.25, -3.0, 7.5), 1.0)
add_vecc("only the x curve", C4, [], [], (0.25, -3.0, 7.5), 1.0)
add_vecc("only the y curve", [], C4, [], (0.25, -3.0, 7.5), 1.0)
add_vecc("only the z curve", [], [], C4, (0.25, -3.0, 7.5), 1.0)
add_vecc("three different curves", C2, C3, C4, (0.5, 0.125, -0.5), 1.0)
add_vecc("factor 0 returns the input", C2, C3, C4, (0.5, 0.125, -0.5), 0.0)
add_vecc("factor 0.25", C2, C3, C4, (0.5, 0.125, -0.5), 0.25)
add_vecc("factor 0.75, components outside the curves", C2, C3, C4, (-4.0, 2.5, 9.0), 0.75)

# texture coordinate changes
COORD_P = [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-0.5, 0.25, 4.0), (3.0, -1.0, 0.5)]
TRANS = [(p, o, tuple(float(F(p[i]) + F(o[i])) for i in range(3))) for p in COORD_P for o in ((0.0, 0.0, 0.0), (1.0, -2.0, 0.5), (0.25, 0.5, -4.0))]
SCALE = [(p, s, tuple(float(F(p[i]) * F(s[i])) for i in range(3))) for p in COORD_P for s in ((1.0, 1.0, 1.0), (2.0, 0.5, -1.0), (0.0, 3.0, 0.25), (-1.0, -1.0, -1.0))]
def cos_sin(angle):
    """cosine and sine of a double angle to 60 digits (Taylor series)"""
    a = Decimal(angle)
    cosv, sinv, term = Decimal(0), Decimal(0), Decimal(1)
    for k in range(0, 90):
        if k % 2 == 0:
            cosv += term * (1 if (k // 2) % 2 == 0 else -1)
        else:
            sinv += term * (1 if ((k - 1) // 2) % 2 == 0 else -1)
        term = term * a / (k + 1)
    return cosv, sinv


ROT = []
for p in COORD_P:
    for ang in (0.0, math.pi / 6, math.pi / 4, math.pi / 2, math.pi, -math.pi / 3, 2.5, 6.283185307179586):
        cosv, sinv = cos_sin(ang)
        x, y, z = (D(p[i]) for i in range(3))
        ROT.append((p, ang, (float(cosv * x - sinv * y), float(sinv * x + cosv * y), float(z))))

# centres of point sets
CENTERS = []


def add_center(label, pts):
    fp = [tuple(F(c) for c in p) for p in pts]
    n = len(fp)
    median = tuple(float(sum(p[c] for p in fp) / n) for c in range(3))
    bounds = tuple(float((min(p[c] for p in fp) + max(p[c] for p in fp)) / 2) for c in range(3))
    CENTERS.append((label, pts, median, bounds))


add_center("one point", [(1.0, 2.0, 3.0)])
add_center("two points", [(0.0, 0.0, 0.0), (2.0, 4.0, 6.0)])
add_center("three points, median and bounds centre differ", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (8.0, 4.0, 2.0)])
add_center("four corners of a box", [(0.0, 0.0, 0.0), (4.0, 0.0, 0.0), (4.0, 2.0, 6.0), (0.0, 2.0, 6.0)])
add_center("negative coordinates", [(-3.0, -1.0, 2.0), (-1.0, -5.0, -2.0), (5.0, 1.0, 0.5)])
add_center("clustered points and one far away", [(0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), (10.0, -10.0, 5.0)])
add_center("order does not matter, first order", [(1.0, 5.0, -2.0), (4.0, -1.0, 3.0), (-2.0, 2.0, 8.0), (7.0, 0.0, 1.0)])
add_center("order does not matter, second order", [(7.0, 0.0, 1.0), (-2.0, 2.0, 8.0), (1.0, 5.0, -2.0), (4.0, -1.0, 3.0)])
add_center("five points with a maximum in the middle", [(0.0, 1.0, 0.0), (1.0, 9.0, 1.0), (9.0, 2.0, 5.0), (2.0, 0.0, 2.0), (3.0, 3.0, 3.0)])

# align: side 0 negative, 1 centre, 2 positive; target 0 selection, 1 active, 2 cursor
ALIGN = []


def add_align(label, items, side, target, active=0, cursor=0.0, ok=True):
    want = []
    if ok:
        it = [(F(a), F(b)) for a, b in items]

        def own(v):
            return v[0] if side == 0 else (v[1] if side == 2 else (v[0] + v[1]) / 2)

        if target == 1:
            place = own(it[active])
        elif target == 2:
            place = F(cursor)
        else:
            whole = (min(v[0] for v in it), max(v[1] for v in it))
            place = own(whole)
        want = [place - own(v) for v in it]
    ALIGN.append((label, items, side, target, active, cursor, ok, want))


ITEMS = [(0.0, 2.0), (3.0, 7.0), (-4.0, -3.0), (10.0, 10.5)]
for side, sn in ((0, "low ends"), (1, "middles"), (2, "high ends")):
    add_align("selection, %s" % sn, ITEMS, side, 0)
    add_align("active object 1, %s" % sn, ITEMS, side, 1, active=1)
    add_align("active object 3, %s" % sn, ITEMS, side, 1, active=3)
    add_align("cursor at 2.5, %s" % sn, ITEMS, side, 2, cursor=2.5)
add_align("one object, selection", [(1.0, 3.0)], 1, 0)
add_align("an object of zero length", [(2.0, 2.0), (0.0, 4.0)], 1, 0)
add_align("active index 0 is the first object", ITEMS, 0, 1, active=0)
add_align("the active index is not used for the selection target", ITEMS, 0, 0, active=99)
add_align("the cursor is not used for the active target", ITEMS, 2, 1, active=1, cursor=float("nan"))
add_align("the cursor is not used for the active target (infinite)", ITEMS, 1, 1, active=2, cursor=INF)
add_align("the cursor is not used for the selection target (not a number)", ITEMS, 1, 0, cursor=NAN)
add_align("the cursor is not used for the selection target (infinite)", ITEMS, 2, 0, cursor=-INF)
add_align("the active index is not used for the cursor target (past the end)", ITEMS, 0, 2, active=99, cursor=2.5)
add_align("the active index is not used for the cursor target (just past the end)", ITEMS, 2, 2, active=4, cursor=-1.0)
add_align("the active index is not used for the cursor target (in range)", ITEMS, 1, 2, active=2, cursor=0.5)
add_align("refused: no objects", [], 0, 0, ok=False)
add_align("refused: interval with low above high", [(0.0, 1.0), (3.0, 2.0)], 0, 0, ok=False)
add_align("refused: interval with a low end not a number", [(NAN, 1.0)], 0, 0, ok=False)
add_align("refused: interval with an infinite high end", [(0.0, INF)], 1, 0, ok=False)
add_align("refused: interval with an infinite low end", [(-INF, 1.0), (0.0, 2.0)], 0, 0, ok=False)
add_align("refused: interval with an infinite low end, cursor target", [(0.0, 2.0), (-INF, 1.0)], 1, 2, cursor=1.0, ok=False)
add_align("refused: interval with an infinite low end, active target", [(-INF, 1.0)], 2, 1, ok=False)
add_align("refused: active index equal to the object count", ITEMS, 0, 1, active=4, ok=False)
add_align("refused: cursor not a number", ITEMS, 0, 2, cursor=NAN, ok=False)
add_align("refused: cursor infinite", ITEMS, 0, 2, cursor=INF, ok=False)

# ------------------------------------------------------------------------------------------------------------------------ output


def emit():
    o = []
    w = o.append
    w("// GENERATED by tools/xo/family_harness/gen_blender_census6.py - do not edit; regenerate with the script.")
    w("// Expected values computed outside the C++ (exact rationals, 60-digit decimals, closed forms written in the generator).")
    w("#pragma once")
    w("")
    w("#include <array>")
    w("#include <limits>")
    w("#include <vector>")
    w("")
    w("namespace fam_blender_censussix {")
    w("")
    w("using P3 = std::array<double, 3>;")
    w("struct ChanCase { const char* label; std::vector<std::array<double, 3>> keys; std::vector<std::array<double, 3>> queries; std::vector<double> tangents; };")
    w("struct InsertCase { const char* label; std::vector<std::array<double, 3>> ops; std::vector<std::array<double, 3>> want; };")
    w("struct RelKey { std::vector<P3> points; double value; int relative_to; std::vector<double> weights; double smin; double smax; bool mute; };")
    w("struct RelCase { const char* label; std::vector<P3> basis; std::vector<RelKey> keys; bool ok; std::vector<P3> want; };")
    w("struct AbsCase { const char* label; std::vector<std::vector<P3>> keys; double time; int mode; bool ok; std::vector<P3> want; };")
    w("struct LockCase { const char* label; int groups; std::vector<std::vector<std::array<double, 2>>> verts; std::vector<int> locked; bool ok; std::vector<std::vector<std::array<double, 2>>> want; };")
    w("struct InsetCase { const char* label; std::vector<P3> verts; std::vector<std::array<int, 4>> faces; int face; double distance; double depth; bool ok; std::vector<P3> want_new; std::vector<std::array<int, 4>> want_faces; };")
    w("struct MixCase { const char* label; int mode; double fac; double a[3]; double b[3]; bool clamp; double want[3]; };")
    w("struct CheckCase { const char* label; double u; double v; int ru; int rv; bool first; };")
    w("struct VecCase { P3 v; double length; };")
    w("struct CurveCase { const char* label; std::vector<std::array<double, 2>> pts; std::vector<std::array<double, 2>> queries; };")
    w("struct BadCurve { const char* label; std::vector<std::array<double, 2>> pts; };")
    w("struct RgbCurveCase { const char* label; std::vector<std::array<double, 2>> comb, r, g, b; double col[3]; double fac; double want[3]; };")
    w("struct VecCurveCase { const char* label; std::vector<std::array<double, 2>> x, y, z; double v[3]; double fac; double want[3]; };")
    w("struct CoordCase { P3 p; P3 arg; P3 want; };")
    w("struct RotCase { P3 p; double angle; P3 want; };")
    w("struct CenterCase { const char* label; std::vector<P3> pts; P3 median; P3 bounds; };")
    w("struct AlignCase { const char* label; std::vector<std::array<double, 2>> items; int side; int target; int active; double cursor; bool ok; std::vector<double> want; };")
    w("")

    def i3(v):
        return "{" + ", ".join(str(int(x)) for x in v) + "}"

    w("static const std::vector<ChanCase> kChan = {")
    for label, keys, queries, tang in CHAN:
        w("  {%s, %s, %s, %s}," % (esc(label), vecs(keys), vecs(queries), arr(tang)))
    w("};")
    w("static const std::vector<InsertCase> kInsert = {")
    for label, ops, want in INS:
        w("  {%s, %s, %s}," % (esc(label), vecs(ops), vecs(want)))
    w("};")
    w("static const std::vector<RelCase> kRel = {")
    for label, basis, keys, ok, want in REL:
        ks = ", ".join("{%s, %s, %d, %s, %s, %s, %s}" % (vecs(k["points"]), num(k["value"]), k["relative_to"], arr(k["weights"]), num(k["smin"]), num(k["smax"]), num(k["mute"])) for k in keys)
        w("  {%s, %s, {%s}, %s, %s}," % (esc(label), vecs(basis), ks, num(ok), vecs(want)))
    w("};")
    w("static const std::vector<AbsCase> kAbs = {")
    for label, keys, time, mode, ok, want in ABS:
        w("  {%s, {%s}, %s, %d, %s, %s}," % (esc(label), ", ".join(vecs(k) for k in keys), num(time), mode, num(ok), vecs(want)))
    w("};")
    w("static const std::vector<LockCase> kLock = {")
    for label, groups, verts, locked, ok, want in LOCK:
        vs = ", ".join("{" + ", ".join("{%d, %s}" % (g, num(wt)) for g, wt in v) + "}" for v in verts)
        ws = ", ".join("{" + ", ".join("{%d, %s}" % (g, num(wt)) for g, wt in v) + "}" for v in want)
        w("  {%s, %d, {%s}, {%s}, %s, {%s}}," % (esc(label), groups, vs, ", ".join(str(g) for g in locked), num(ok), ws))
    w("};")
    w("static const std::vector<InsetCase> kInset = {")
    for label, verts, faces, fi, dist, depth, ok, wn, wf in INSET:
        w("  {%s, %s, {%s}, %d, %s, %s, %s, %s, {%s}}," % (esc(label), vecs(verts), ", ".join(i3(f) for f in faces), fi, num(dist), num(depth), num(ok), vecs(wn), ", ".join(i3(f) for f in wf)))
    w("};")
    w("static const std::vector<MixCase> kMix = {")
    for label, mode, fac, a, b, clamp, want in MIX:
        w("  {%s, %d, %s, %s, %s, %s, %s}," % (esc(label), mode, num(fac), arr(a), arr(b), num(clamp), arr(want)))
    w("};")
    w("static const std::vector<CheckCase> kCheck = {")
    for label, u, v, ru, rv, first in CHECK:
        w("  {%s, %s, %s, %d, %d, %s}," % (esc(label), num(u), num(v), ru, rv, num(first)))
    w("};")
    w("static const std::vector<VecCase> kVec = {")
    for v, ln in DIST:
        w("  {%s, %s}," % (arr(v), num(ln)))
    w("};")
    w("static const std::vector<std::array<double, 4>> kRgba = {")
    for c in RGBA:
        w("  %s," % arr(c))
    w("};")
    w("static const std::vector<CurveCase> kCurve = {")
    for label, pts, qs in CURVE_CASES:
        w("  {%s, %s, %s}," % (esc(label), vecs(pts), vecs(qs)))
    w("};")
    w("static const std::vector<BadCurve> kBadCurve = {")
    for label, pts in BAD_CURVES:
        w("  {%s, %s}," % (esc(label), vecs(pts)))
    w("};")
    w("static const std::vector<RgbCurveCase> kRgbCurve = {")
    for label, comb, r, g, b, col, fac, want in RGBC:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s}," % (esc(label), vecs(comb), vecs(r), vecs(g), vecs(b), arr(col), num(fac), arr(want)))
    w("};")
    w("static const std::vector<VecCurveCase> kVecCurve = {")
    for label, cx, cy, cz, v, fac, want in VECC:
        w("  {%s, %s, %s, %s, %s, %s, %s}," % (esc(label), vecs(cx), vecs(cy), vecs(cz), arr(v), num(fac), arr(want)))
    w("};")
    w("static const std::vector<CoordCase> kTranslate = {")
    for p, a, want in TRANS:
        w("  {%s, %s, %s}," % (arr(p), arr(a), arr(want)))
    w("};")
    w("static const std::vector<CoordCase> kScale = {")
    for p, a, want in SCALE:
        w("  {%s, %s, %s}," % (arr(p), arr(a), arr(want)))
    w("};")
    w("static const std::vector<RotCase> kRotate = {")
    for p, ang, want in ROT:
        w("  {%s, %s, %s}," % (arr(p), num(ang), arr(want)))
    w("};")
    w("static const std::vector<CenterCase> kCenter = {")
    for label, pts, med, bnd in CENTERS:
        w("  {%s, %s, %s, %s}," % (esc(label), vecs(pts), arr(med), arr(bnd)))
    w("};")
    w("static const std::vector<AlignCase> kAlign = {")
    for label, items, side, target, active, cursor, ok, want in ALIGN:
        w("  {%s, %s, %d, %d, %d, %s, %s, %s}," % (esc(label), vecs(items), side, target, active, num(cursor), num(ok), arr(want)))
    w("};")
    w("")
    w("}  // namespace fam_blender_censussix")
    return "\n".join(o) + "\n"


def main():
    text = emit()
    if "--check" in sys.argv:
        old = open(OUT).read() if os.path.exists(OUT) else ""
        if old != text:
            print("data header differs")
            return 1
        print("data header is current")
        return 0
    with open(OUT, "w") as f:
        f.write(text)
    print("wrote %s: %d chan, %d insert, %d rel, %d abs, %d lock, %d inset, %d mix, %d check" % (OUT, len(CHAN), len(INS), len(REL), len(ABS), len(LOCK), len(INSET), len(MIX), len(CHECK)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
