#!/usr/bin/env python3
"""Generator of the census27 family (animation editor selection and channel-state rows): writes dino8-kernel/tests/extra/data/fam_censustwentyseven_data.h,
fam_censustwentyseven_tests.cpp and tools/xo/family_harness/censustwentyseven_rows.json. The oracle below is independent of the C++: exact rational arithmetic and
the model written out in the header comment of census27_sq31.h (selection modes, point spaces, the edge rule of the lasso, the channel flag rules).
Run from the repository root: python3 tools/xo/family_harness/gen_censustwentyseven.py"""
import json
import math
import os
from fractions import Fraction as F

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NAN = float("nan")
INF = float("inf")


# ---------------------------------------------------------------- oracle: keys
def combine(before, hit, mode):
    if mode == 0:
        return hit
    if mode == 1:
        return before or hit
    if mode == 2:
        return before and not hit
    raise ValueError


def pts(curves, space):
    """point of every key: (frame, value) in space 0, (frame, curve index) in space 1"""
    return [[(F(k[0]), F(k[1]) if space == 0 else F(ci)) for k in c] for ci, c in enumerate(curves)]


def hit_apply(curves, hits, mode):
    return [[combine(bool(k[2]), hits[ci][ki], mode) for ki, k in enumerate(c)] for ci, c in enumerate(curves)]


def o_selall(curves, p):
    a = int(p[0])
    if a not in (0, 1, 2, 3):
        raise ValueError
    anysel = any(k[2] for c in curves for k in c)
    f = {0: lambda s: True, 1: lambda s: False, 2: lambda s: not s, 3: lambda s: not anysel}[a]
    return [[f(bool(k[2])) for k in c] for c in curves]


def o_box(curves, p):
    sp, x0, x1, y0, y1, mode = int(p[0]), p[1], p[2], p[3], p[4], int(p[5])
    if sp not in (0, 1) or any(not math.isfinite(v) for v in (x0, x1, y0, y1)) or x0 > x1 or y0 > y1 or mode not in (0, 1, 2):
        raise ValueError
    P = pts(curves, sp)
    hits = [[F(x0) <= x <= F(x1) and F(y0) <= y <= F(y1) for (x, y) in row] for row in P]
    return hit_apply(curves, hits, mode)


def o_circle(curves, p):
    sp, cx, cy, r, mode = int(p[0]), p[1], p[2], p[3], int(p[4])
    if sp not in (0, 1) or any(not math.isfinite(v) for v in (cx, cy, r)) or r < 0 or mode not in (0, 1, 2):
        raise ValueError
    P = pts(curves, sp)
    hits = [[(x - F(cx)) ** 2 + (y - F(cy)) ** 2 <= F(r) ** 2 for (x, y) in row] for row in P]
    return hit_apply(curves, hits, mode)


def inside(poly, x, y):
    """edge rule: an edge counts when exactly one end is strictly above y and the edge meets the line of y strictly right of x"""
    n = 0
    m = len(poly)
    for i in range(m):
        (ax, ay), (bx, by) = poly[i - 1], poly[i]
        if (ay > y) != (by > y):
            t = (y - ay) / (by - ay)
            if x < ax + t * (bx - ax):
                n += 1
    return n % 2 == 1


def o_lasso(curves, p):
    sp, mode = int(p[0]), int(p[1])
    xy = p[2:]
    if sp not in (0, 1) or mode not in (0, 1, 2) or len(xy) < 6 or len(xy) % 2 or any(not math.isfinite(v) for v in xy):
        raise ValueError
    poly = [(F(xy[i]), F(xy[i + 1])) for i in range(0, len(xy), 2)]
    P = pts(curves, sp)
    hits = [[inside(poly, x, y) for (x, y) in row] for row in P]
    return hit_apply(curves, hits, mode)


def o_leftright(curves, p):
    fr, side, mode = p[0], int(p[1]), int(p[2])
    if not math.isfinite(fr) or side not in (0, 1) or mode not in (0, 1, 2):
        raise ValueError
    hits = [[(F(k[0]) < F(fr)) if side == 0 else (F(k[0]) > F(fr)) for k in c] for c in curves]
    return hit_apply(curves, hits, mode)


def o_column(curves, p):
    cm, fr = int(p[0]), p[1]
    if cm not in (0, 1) or not math.isfinite(fr):
        raise ValueError
    if cm == 1:
        return [[F(k[0]) == F(fr) for k in c] for c in curves]
    frames = {F(k[0]) for c in curves for k in c if k[2]}
    return [[bool(k[2]) or F(k[0]) in frames for k in c] for c in curves]


def o_more(curves, p):
    out = []
    for c in curves:
        s = [bool(k[2]) for k in c]
        out.append([s[i] or (i > 0 and s[i - 1]) or (i + 1 < len(s) and s[i + 1]) for i in range(len(s))])
    return out


def o_less(curves, p):
    out = []
    for c in curves:
        s = [bool(k[2]) for k in c]
        out.append([s[i] and all(s[j] for j in (i - 1, i + 1) if 0 <= j < len(s)) for i in range(len(s))])
    return out


def o_linked(curves, p):
    return [[any(k[2] for k in c) for k in c] for c in curves]


# ---------------------------------------------------------------- oracle: channels
# chan = [id, kind, group, name, sel, exp, vis, lock, mute]
def o_csel(ch, p, s):
    a = int(p[0])
    if a not in (0, 1, 2, 3):
        raise ValueError
    anysel = any(c[4] for c in ch)
    new = {0: lambda v: 1, 1: lambda v: 0, 2: lambda v: 1 - v, 3: lambda v: 0 if anysel else 1}[a]
    return [c[:4] + [new(c[4])] + c[5:] for c in ch]


def o_cbox(ch, p, s):
    first, last, mode = int(p[0]), int(p[1]), int(p[2])
    if not (0 <= first <= last < len(ch)) or mode not in (0, 1, 2):
        raise ValueError
    return [c[:4] + [int(combine(bool(c[4]), first <= i <= last, mode))] + c[5:] for i, c in enumerate(ch)]


def o_cexpand(ch, p, s):
    ex, scope = int(p[0]), int(p[1])
    if scope not in (0, 1):
        raise ValueError
    return [c[:5] + [ex] + c[6:] if (c[1] == 1 and (scope == 1 or c[4])) else list(c) for c in ch]


def o_cset(ch, p, s):
    st, mode = int(p[0]), int(p[1])
    if st not in (0, 1, 2) or mode not in (0, 1, 2):
        raise ValueError
    col = {0: 7, 1: 8, 2: 6}[st]
    out = []
    for c in ch:
        c = list(c)
        if c[4]:
            c[col] = (1 - c[col]) if mode == 2 else mode
        out.append(c)
    return out


def o_chide(ch, p, s):
    un = int(p[0])
    out = []
    for c in ch:
        c = list(c)
        if bool(c[4]) != bool(un):
            c[6] = 0
            c[4] = 0
        out.append(c)
    return out


def o_creveal(ch, p, s):
    sel = int(p[0])
    out = []
    for c in ch:
        c = list(c)
        if c[6] == 0 and sel:
            c[4] = 1
        c[6] = 1
        out.append(c)
    return out


def o_crename(ch, p, s):
    cid = int(p[0])
    if not s or len(s.encode()) > 63 or cid not in [c[0] for c in ch]:
        raise ValueError
    return [c[:3] + [s] + c[4:] if c[0] == cid else list(c) for c in ch]


def o_cgroup(ch, p, s):
    nid = int(p[0])
    if not s or nid in [c[0] for c in ch]:
        raise ValueError
    pick = [c for c in ch if c[1] == 0 and c[4]]
    if not pick:
        raise ValueError
    rest = [c for c in ch if not (c[1] == 0 and c[4])]
    first = next(i for i, c in enumerate(ch) if c[1] == 0 and c[4])
    pos = sum(1 for c in ch[:first] if not (c[1] == 0 and c[4]))
    g = [nid, 1, -1, s, 0, 1, 1, 0, 0]
    moved = [c[:2] + [nid] + c[3:] for c in pick]
    return rest[:pos] + [g] + moved + rest[pos:]


def o_cungroup(ch, p, s):
    return [c[:2] + [-1] + c[3:] if (c[1] == 0 and c[4]) else list(c) for c in ch]


# ---------------------------------------------------------------- scenes
# key scenes: list of curves, a key is (frame, value, selected)
K_BASE = [[(1, 0, 0), (2, 3, 1), (3, 6, 0), (4, 3, 0), (5, 0, 1)],
          [(1, 5, 0), (3, 5, 1), (5, 5, 0)],
          [(2, -2, 0), (4, -2, 0)],
          [],
          [(3, 1, 0)]]
K_NONE = [[(1, 1, 0), (2, 2, 0)], [(3, 3, 0)], []]
K_ALL = [[(1, 1, 1), (2, 2, 1)], [(3, 3, 1)], []]
K_EMPTY = []
K_CIRC = [[(3, 4, 0), (4, 3, 1), (0, 5, 0), (-5, 0, 0), (6, 8, 0)], [(0, 0, 1), (3, -4, 0), (5.5, 0, 0)]]
K_PAT = [[(1, 0, 0), (2, 0, 1), (3, 0, 0), (4, 0, 0), (5, 0, 1), (6, 0, 1)],
         [(1, 0, 1), (2, 0, 0)],
         [(1, 0, 1)],
         [(1, 0, 0)],
         [],
         [(1, 0, 1), (2, 0, 1), (3, 0, 1)],
         [(1, 0, 1), (2, 0, 1), (3, 0, 0), (4, 0, 1)]]
K_COL = [[(1, 0, 0), (2, 3, 1), (3, 6, 0), (4, 3, 0)],
         [(2, 5, 0), (3, 5, 0), (4, 5, 1)],
         [(1.5, 0, 0), (2, -2, 0)],
         [(1, 2, 0)]]
K_LR = [[(1, 0, 0), (2, 3, 1), (3, 6, 0), (4, 3, 0), (5, 0, 1)],
        [(3, 5, 0), (3.5, 5, 1), (2.5, 1, 0)],
        [(0, 0, 0)]]

C_BASE = [[10, 1, -1, "Loc", 0, 0, 1, 0, 0], [11, 0, 10, "X", 0, 0, 1, 0, 0], [12, 0, 10, "Y", 1, 0, 1, 0, 0],
          [13, 1, -1, "Rot", 0, 1, 1, 0, 0], [14, 0, 13, "W", 1, 0, 1, 1, 0], [15, 0, -1, "Solo", 0, 0, 0, 0, 1]]
C_SEL = [[10, 1, -1, "Loc", 1, 0, 1, 0, 0], [11, 0, 10, "X", 1, 0, 1, 1, 1], [12, 0, 10, "Y", 0, 0, 0, 0, 0],
         [13, 1, -1, "Rot", 1, 1, 1, 0, 0], [14, 0, 13, "W", 1, 1, 0, 1, 0], [15, 0, -1, "Solo", 1, 0, 0, 0, 1]]
C_NONE = [[1, 1, -1, "A", 0, 0, 1, 0, 0], [2, 0, 1, "B", 0, 0, 1, 0, 0]]
C_ALL = [[1, 1, -1, "A", 1, 1, 0, 1, 1], [2, 0, 1, "B", 1, 0, 0, 1, 0], [3, 0, -1, "C", 1, 0, 1, 0, 1]]
C_GRP = [[20, 0, -1, "a", 0, 0, 1, 0, 0], [21, 0, -1, "b", 1, 0, 1, 0, 0], [22, 1, -1, "G", 1, 1, 1, 0, 0],
         [23, 0, 22, "c", 0, 0, 1, 0, 0], [24, 0, 22, "d", 1, 0, 0, 1, 0], [25, 0, -1, "e", 0, 0, 1, 0, 0], [26, 0, -1, "f", 1, 0, 1, 0, 1]]
C_GRP1 = [[30, 0, -1, "only", 1, 0, 1, 0, 0]]
C_GRPSEL = [[40, 1, -1, "g", 1, 1, 1, 0, 0], [41, 0, 40, "h", 0, 0, 1, 0, 0]]
C_HID = [[1, 0, -1, "p", 1, 0, 1, 0, 0], [2, 0, -1, "q", 0, 0, 0, 0, 0], [3, 0, -1, "r", 1, 0, 0, 0, 0], [4, 0, -1, "s", 0, 0, 1, 0, 0]]

# ---------------------------------------------------------------- case tables: (label, group, scene, params[, string])
QK = {}
QC = {}


def add(tab, name, label, grp, scene, p, s=""):
    tab.setdefault(name, []).append((label, grp, scene, list(p), s))


for name, sp in (("box0", 0), ("box1", 1)):
    sc = K_BASE
    add(QK, name, "rectangle over the middle", "c1", sc, [sp, 1.5, 4.5, -1, 4.5 if sp == 0 else 1.5, 0])
    add(QK, name, "rectangle over everything", "c1", sc, [sp, 0, 6, -3, 7, 0])
    add(QK, name, "rectangle over nothing", "c1", sc, [sp, 10, 11, 10, 11, 0])
    add(QK, name, "single key by a degenerate rectangle", "c1", sc, [sp, 3, 3, 6 if sp == 0 else 0, 6 if sp == 0 else 0, 0])
    add(QK, name, "empty curve list", "c1", K_EMPTY, [sp, 0, 1, 0, 1, 0])
    add(QK, name, "no keys at all", "c1", K_NONE, [sp, 0, 5, -5, 5, 0])
    add(QK, name, "left edge exactly on a key frame", "c2", sc, [sp, 2, 5, -9, 9, 0])
    add(QK, name, "right edge exactly on a key frame", "c2", sc, [sp, 0, 4, -9, 9, 0])
    add(QK, name, "left edge just past a key frame", "c2", sc, [sp, 2.001, 5, -9, 9, 0])
    add(QK, name, "right edge just short of a key frame", "c2", sc, [sp, 0, 3.999, -9, 9, 0])
    add(QK, name, "bottom edge exactly on a key row", "c2", sc, [sp, 0, 6, 3 if sp == 0 else 1, 9, 0])
    add(QK, name, "top edge exactly on a key row", "c2", sc, [sp, 0, 6, -9, 3 if sp == 0 else 1, 0])
    add(QK, name, "bottom edge just above a key row", "c2", sc, [sp, 0, 6, 3.001 if sp == 0 else 1.001, 9, 0])
    add(QK, name, "top edge just below a key row", "c2", sc, [sp, 0, 6, -9, 2.999 if sp == 0 else 0.999, 0])
    add(QK, name, "extend adds to the selection", "c2", sc, [sp, 3, 3.5, -9, 9, 1])
    add(QK, name, "subtract removes from the selection", "c2", sc, [sp, 1.5, 3.5, -9, 9, 2])
    add(QK, name, "set replaces the selection", "c2", sc, [sp, 1.5, 3.5, -9, 9, 0])
    add(QK, name, "extend with no hit keeps the selection", "c2", sc, [sp, 10, 11, 0, 1, 1])
    add(QK, name, "subtract with no hit keeps the selection", "c2", sc, [sp, 10, 11, 0, 1, 2])
    add(QK, name, "set with no hit clears the selection", "c2", sc, [sp, 10, 11, 0, 1, 0])
    add(QK, name, "rectangle x low above x high refused", "c3", sc, [sp, 4, 1, 0, 1, 0])
    add(QK, name, "rectangle y low above y high refused", "c3", sc, [sp, 1, 4, 5, 1, 0])
    add(QK, name, "not a number refused", "c3", sc, [sp, NAN, 4, 0, 1, 0])
    add(QK, name, "infinite bound refused", "c3", sc, [sp, 0, INF, 0, 1, 0])
    add(QK, name, "not a number in y refused", "c3", sc, [sp, 0, 4, 0, NAN, 0])
    add(QK, name, "mode 3 refused", "c3", sc, [sp, 0, 4, 0, 1, 3])
    add(QK, name, "mode 3 refused on an empty list", "c3", K_EMPTY, [sp, 0, 4, 0, 1, 3])
    add(QK, name, "not a number in y low refused", "c3", sc, [sp, 0, 4, NAN, 1, 0])
    add(QK, name, "mode -1 refused", "c3", sc, [sp, 0, 4, 0, 1, -1])
    add(QK, name, "space 2 refused", "c3", sc, [2, 0, 4, 0, 1, 0])
    add(QK, name, "space -1 refused", "c3", sc, [-1, 0, 4, 0, 1, 0])
    add(QK, name, "mode 4 refused", "c3", sc, [sp, 0, 4, 0, 1, 4])
    for pos, pn in ((1, "x low"), (2, "x high"), (3, "y low"), (4, "y high")):
        for sgn, sn in ((1, "plus"), (-1, "minus")):
            q = [sp, 0, 4, 0, 1, 0]
            q[pos] = sgn * INF
            add(QK, name, "%s infinity in %s refused" % (sn, pn), "c3", sc, q)
            q = [sp, 0, 4, 0, 1, 0]
            q[pos] = NAN
            add(QK, name, "not a number in %s refused" % pn, "c3", sc, q)
# the two spaces differ: dope rows use the curve index, graph rows the value
add(QK, "box0", "space 0 uses values", "c1", K_BASE, [0, 0, 6, 4.5, 6.5, 0])
add(QK, "box1", "space 1 uses the curve index (empty curve counts)", "c1", K_BASE, [1, 0, 6, 3.5, 4.5, 0])
add(QK, "box1", "space 1 ignores values", "c1", K_BASE, [1, 0, 6, 0, 0, 0])

K_R5 = [[(5.003, 0, 0), (4.997, 0, 1), (0, 0, 0)], [(-5.003, 1, 1), (-4.997, 1, 0), (0, 1, 0)]]
for name, sp in (("circle0", 0), ("circle1", 1)):
    sc = K_CIRC if sp == 0 else K_BASE
    if sp == 0:
        add(QK, name, "radius 5 reaches the keys exactly 5 away", "c1", sc, [0, 0, 0, 5, 0])
        add(QK, name, "radius 6 around a far key", "c1", sc, [0, 6, 8, 0.5, 0])
        add(QK, name, "radius 0 hits a key on the centre", "c2", sc, [0, 0, 0, 0, 0])
        add(QK, name, "radius 4.995 misses keys 5 away", "c2", sc, [0, 0, 0, 4.995, 0])
        add(QK, name, "radius 5.005 reaches keys 5 away", "c2", sc, [0, 0, 0, 5.005, 0])
        add(QK, name, "extend", "c2", sc, [0, 0, 0, 4.0, 1])
        add(QK, name, "subtract", "c2", sc, [0, 0, 0, 5.0, 2])
        add(QK, name, "centre far from every key", "c1", sc, [0, 100, 100, 1, 0])
        add(QK, name, "radius 0 off every key clears under set", "c2", sc, [0, 0.5, 0.5, 0, 0])
        add(QK, name, "x offset alone", "c2", sc, [0, 5.5, 0, 0.5, 0])
        add(QK, name, "x offset just outside", "c2", sc, [0, 5.5, 0, 0.499, 0])
        add(QK, name, "y offset alone", "c2", sc, [0, 3, -4, 0, 0])
        add(QK, name, "y offset just outside", "c2", sc, [0, 3, -3.999, 0, 0])
    else:
        add(QK, name, "centre on a curve row with radius 1", "c1", sc, [1, 3, 0, 1, 0])
        add(QK, name, "radius 2 around row 1", "c1", sc, [1, 3, 1, 2, 0])
        add(QK, name, "values play no part", "c1", sc, [1, 2, 4, 0.5, 0])
        add(QK, name, "exactly one frame and one row away", "c2", sc, [1, 2, 1, 1, 0])
        add(QK, name, "just short of one frame and one row", "c2", sc, [1, 2, 1, 1.4, 0])
        add(QK, name, "diagonal reach of sqrt 2", "c2", sc, [1, 2, 1, 1.4142135623730951, 0])
        add(QK, name, "extend", "c2", sc, [1, 3, 2, 1, 1])
        add(QK, name, "subtract", "c2", sc, [1, 3, 0, 5, 2])
    add(QK, name, "negative radius refused", "c3", sc, [sp, 0, 0, -1, 0])
    add(QK, name, "not a number radius refused", "c3", sc, [sp, 0, 0, NAN, 0])
    add(QK, name, "infinite centre refused", "c3", sc, [sp, INF, 0, 1, 0])
    add(QK, name, "not a number centre y refused", "c3", sc, [sp, 0, NAN, 1, 0])
    add(QK, name, "mode 3 refused", "c3", sc, [sp, 0, 0, 1, 3])
    add(QK, name, "mode 3 refused on an empty list", "c3", K_EMPTY, [sp, 0, 0, 1, 3])
    add(QK, name, "space 2 refused", "c3", sc, [2, 0, 0, 1, 0])
    add(QK, name, "space -1 refused", "c3", sc, [-1, 0, 0, 1, 0])
    add(QK, name, "mode -1 refused", "c3", sc, [sp, 0, 0, 1, -1])
    add(QK, name, "mode 4 refused", "c3", sc, [sp, 0, 0, 1, 4])
    add(QK, name, "plus infinite radius refused", "c3", sc, [sp, 0, 0, INF, 0])
    add(QK, name, "minus infinite radius refused", "c3", sc, [sp, 0, 0, -INF, 0])
    add(QK, name, "minus infinite centre x refused", "c3", sc, [sp, -INF, 0, 1, 0])
    add(QK, name, "infinite centre y refused", "c3", sc, [sp, 0, INF, 1, 0])
    add(QK, name, "not a number centre x refused", "c3", sc, [sp, NAN, 0, 1, 0])
    add(QK, name, "key 5.003 away is outside radius 5", "c2", K_R5, [sp, 0, 0, 5, 0])
    add(QK, name, "key 4.997 away is inside radius 5", "c2", K_R5, [sp, 0, 0, 4.997, 0])
    add(QK, name, "keys 5.003 and 4.997 away under radius 5.0", "c2", K_R5, [sp, 0, 0, 5.0, 1])
    add(QK, name, "radius 5.004 reaches the key 5.003 away", "c2", K_R5, [sp, 0, 0, 5.004, 0])

SQ = [0, 0, 4, 0, 4, 4, 0, 4]
TRI = [0, 0, 6, 0, 3, 6]
LSH = [0, 0, 6, 0, 6, 2, 2, 2, 2, 6, 0, 6]
K_LAS = [[(1, 1, 0), (2, 3, 1), (5, 1, 0), (5, 5, 0), (3, 3, 1)],
         [(2, 0, 0), (4, 2, 0), (0, 2, 0), (4, 4, 0), (2, 4, 0)],
         [(-1, 2, 0), (3, 0, 0), (1, 5, 1), (4, 1.0, 0)]]
for name, sp in (("lasso0", 0), ("lasso1", 1)):
    sc = K_LAS if sp == 0 else K_BASE
    add(QK, name, "square, strictly inside and outside", "c1", sc, [sp, 0] + SQ)
    add(QK, name, "triangle", "c1", sc, [sp, 0] + TRI)
    add(QK, name, "concave L shape", "c1", sc, [sp, 0] + LSH)
    add(QK, name, "winding order reversed", "c1", sc, [sp, 0] + [0, 4, 4, 4, 4, 0, 0, 0])
    add(QK, name, "polygon holding no key", "c1", sc, [sp, 0, 100, 100, 101, 100, 101, 101])
    add(QK, name, "empty curve list", "c1", K_EMPTY, [sp, 0] + SQ)
    add(QK, name, "points on the bottom edge", "c2", sc, [sp, 0, 0, 0, 4, 0, 4, 4, 0, 4])
    add(QK, name, "points on the top edge", "c2", sc, [sp, 0, 0, 1, 4, 1, 4, 3, 0, 3])
    add(QK, name, "points on the left and right edges", "c2", sc, [sp, 0, 0, 2, 4, 2, 4, 5, 0, 5])
    add(QK, name, "vertex level with a key", "c2", sc, [sp, 0, 1, 0, 5, 0, 3, 4])
    add(QK, name, "extend", "c2", sc, [sp, 1] + SQ)
    add(QK, name, "subtract", "c2", sc, [sp, 2] + SQ)
    add(QK, name, "polygon of two points refused", "c3", sc, [sp, 0, 0, 0, 1, 1])
    add(QK, name, "odd coordinate count refused", "c3", sc, [sp, 0, 0, 0, 1, 1, 0, 2, 1])
    add(QK, name, "not a number refused", "c3", sc, [sp, 0, 0, 0, NAN, 1, 1, 0, 2])
    add(QK, name, "mode 3 refused", "c3", sc, [sp, 3] + SQ)
    add(QK, name, "mode 3 refused on an empty list", "c3", K_EMPTY, [sp, 3] + SQ)
    add(QK, name, "space 2 refused", "c3", sc, [2, 0] + SQ)
    add(QK, name, "space -1 refused", "c3", sc, [-1, 0] + SQ)
    add(QK, name, "mode -1 refused", "c3", sc, [sp, -1] + SQ)
    add(QK, name, "mode 4 refused", "c3", sc, [sp, 4] + SQ)
    for pos in (0, 3, 7):
        for sgn, sn in ((1, "plus"), (-1, "minus")):
            q = list(SQ)
            q[pos] = sgn * INF
            add(QK, name, "%s infinity at coordinate %d refused" % (sn, pos), "c3", sc, [sp, 0] + q)

for name, base in (("leftright", K_LR),):
    add(QK, name, "left of frame 3", "c1", base, [3, 0, 0])
    add(QK, name, "right of frame 3", "c1", base, [3, 1, 0])
    add(QK, name, "frame before every key", "c1", base, [-10, 1, 0])
    add(QK, name, "frame before every key, left side", "c1", base, [-10, 0, 0])
    add(QK, name, "frame after every key", "c1", base, [10, 0, 0])
    add(QK, name, "frame after every key, right side", "c1", base, [10, 1, 0])
    add(QK, name, "key exactly on the frame is not hit (left)", "c2", base, [3, 0, 0])
    add(QK, name, "frame just above a key", "c2", base, [2.001, 0, 0])
    add(QK, name, "frame just below a key", "c2", base, [2.999, 1, 0])
    add(QK, name, "extend left", "c2", base, [2.5, 0, 1])
    add(QK, name, "subtract right", "c2", base, [2.5, 1, 2])
    add(QK, name, "extend right", "c2", base, [3.2, 1, 1])
    add(QK, name, "subtract left", "c2", base, [3.2, 0, 2])
    add(QK, name, "empty list", "c1", K_EMPTY, [3, 0, 0])
    add(QK, name, "not a number frame refused", "c3", base, [NAN, 0, 0])
    add(QK, name, "side 2 refused", "c3", base, [3, 2, 0])
    add(QK, name, "mode 3 refused", "c3", base, [3, 0, 3])
    add(QK, name, "mode 3 refused on an empty list", "c3", K_EMPTY, [3, 0, 3])
    add(QK, name, "mode -1 refused", "c3", base, [3, 0, -1])
    add(QK, name, "side -1 refused", "c3", base, [3, -1, 0])
    add(QK, name, "mode 4 refused", "c3", base, [3, 1, 4])
    add(QK, name, "plus infinite frame refused", "c3", base, [INF, 0, 0])
    add(QK, name, "minus infinite frame refused", "c3", base, [-INF, 1, 0])

for name in ("column",):
    add(QK, name, "frames of the selected keys", "c1", K_COL, [0, 0])
    add(QK, name, "nothing selected selects nothing", "c1", K_NONE, [0, 0])
    add(QK, name, "all selected stays selected", "c1", K_ALL, [0, 0])
    add(QK, name, "keys on the given frame", "c2", K_COL, [1, 3])
    add(QK, name, "given frame with no key clears the selection", "c2", K_COL, [1, 2.5])
    add(QK, name, "given frame of a selected key", "c2", K_COL, [1, 2])
    add(QK, name, "fractional frames match exactly", "c2", K_COL, [0, 0])
    NEAR = [[(3.0 - 1e-12, 0, 1), (3.0, 1, 0), (3.0 + 1e-12, 2, 0), (math.nextafter(3.0, 4.0) if hasattr(math, "nextafter") else 3.0 + 4.440892098500626e-16, 3, 0), (3.0 - 4.440892098500626e-16, 4, 0)]]
    add(QK, name, "keys one trillionth or one ulp off the frame are not on it (mode 1)", "c2", NEAR, [1, 3.0])
    add(QK, name, "keys one trillionth or one ulp off a selected key frame are not on it (mode 0)", "c2", [[(3.0, 0, 1), (3.0 - 1e-12, 1, 0), (3.0 + 1e-12, 2, 0), (3.0 + 4.440892098500626e-16, 3, 0), (3.0 - 4.440892098500626e-16, 4, 0), (3.0, 5, 0)]], [0, 0])
    add(QK, name, "empty list", "c1", K_EMPTY, [0, 0])
    add(QK, name, "column mode 2 refused", "c3", K_COL, [2, 0])
    add(QK, name, "not a number frame refused", "c3", K_COL, [1, NAN])
    add(QK, name, "column mode -1 refused", "c3", K_COL, [-1, 0])
    add(QK, name, "plus infinite frame refused", "c3", K_COL, [1, INF])
    add(QK, name, "minus infinite frame refused", "c3", K_COL, [1, -INF])
    add(QK, name, "not a number frame refused in mode 0", "c3", K_COL, [0, NAN])
    add(QK, name, "plus infinite frame refused in mode 0", "c3", K_COL, [0, INF])
    add(QK, name, "minus infinite frame refused in mode 0", "c3", K_COL, [0, -INF])

for tab in ("more", "less", "linked"):
    add(QK, tab, "mixed patterns", "c1", K_PAT, [])
    add(QK, tab, "nothing selected", "c1", K_NONE, [])
    add(QK, tab, "everything selected", "c1", K_ALL, [])
    add(QK, tab, "empty list", "c1", K_EMPTY, [])
    add(QK, tab, "a lone selected key", "c2", [[(1, 0, 1)]], [])
    add(QK, tab, "a lone unselected key", "c2", [[(1, 0, 0)]], [])
    add(QK, tab, "selected first key", "c2", [[(1, 0, 1), (2, 0, 0), (3, 0, 0)]], [])
    add(QK, tab, "selected last key", "c2", [[(1, 0, 0), (2, 0, 0), (3, 0, 1)]], [])
    add(QK, tab, "selected middle key", "c2", [[(1, 0, 0), (2, 0, 1), (3, 0, 0), (4, 0, 0)]], [])
    add(QK, tab, "selection does not cross curves", "c3", [[(1, 0, 0), (2, 0, 1)], [(1, 0, 0), (2, 0, 0)], [(1, 0, 1), (2, 0, 0)]], [])
    add(QK, tab, "run of two at the end", "c2", [[(1, 0, 0), (2, 0, 1), (3, 0, 1)]], [])
    add(QK, tab, "run of two at the start", "c2", [[(1, 0, 1), (2, 0, 1), (3, 0, 0)]], [])
    add(QK, tab, "two selected keys one apart", "c2", [[(1, 0, 1), (2, 0, 0), (3, 0, 1), (4, 0, 0)]], [])

for name in ("selall",):
    for a, an in ((0, "select all"), (1, "deselect all"), (2, "invert"), (3, "toggle")):
        add(QK, name, an + " on a mixed selection", "c1", K_BASE, [a])
        add(QK, name, an + " with nothing selected", "c1", K_NONE, [a])
        add(QK, name, an + " with everything selected", "c1", K_ALL, [a])
    add(QK, name, "toggle with a single selected key anywhere", "c2", [[(1, 0, 0)], [(1, 0, 0), (2, 0, 1)]], [3])
    add(QK, name, "toggle with a single unselected key", "c2", [[(1, 0, 0)]], [3])
    add(QK, name, "invert flips each key on its own", "c2", [[(1, 0, 1), (2, 0, 0)]], [2])
    add(QK, name, "empty list", "c1", K_EMPTY, [0])
    add(QK, name, "action 4 refused", "c3", K_BASE, [4])
    add(QK, name, "action -1 refused", "c3", K_BASE, [-1])

# channels
for name in ("csel",):
    for a, an in ((0, "select all"), (1, "deselect all"), (2, "invert"), (3, "toggle")):
        add(QC, name, an + " on a mixed selection", "c1", C_BASE, [a])
        add(QC, name, an + " with nothing selected", "c1", C_NONE, [a])
        add(QC, name, an + " with everything selected", "c1", C_ALL, [a])
    add(QC, name, "other flags and names are kept", "c2", C_SEL, [2])
    add(QC, name, "empty list", "c1", [], [0])
    add(QC, name, "action 4 refused", "c3", C_BASE, [4])
    add(QC, name, "action -1 refused", "c3", C_BASE, [-1])
add(QC, "cbox", "rows 1 to 3 under set", "c1", C_BASE, [1, 3, 0])
add(QC, "cbox", "a single row", "c1", C_BASE, [4, 4, 0])
add(QC, "cbox", "all rows", "c1", C_BASE, [0, 5, 0])
add(QC, "cbox", "first row only", "c2", C_BASE, [0, 0, 0])
add(QC, "cbox", "last row only", "c2", C_BASE, [5, 5, 0])
add(QC, "cbox", "extend", "c2", C_BASE, [0, 1, 1])
add(QC, "cbox", "subtract", "c2", C_BASE, [1, 2, 2])
add(QC, "cbox", "subtract of an unselected range keeps the rest", "c2", C_BASE, [0, 1, 2])
add(QC, "cbox", "other flags are kept", "c2", C_SEL, [1, 2, 0])
add(QC, "cbox", "first above last refused", "c3", C_BASE, [3, 1, 0])
add(QC, "cbox", "negative first refused", "c3", C_BASE, [-1, 2, 0])
add(QC, "cbox", "last beyond the list refused", "c3", C_BASE, [0, 6, 0])
add(QC, "cbox", "mode 3 refused", "c3", C_BASE, [0, 1, 3])
add(QC, "cbox", "mode -1 refused", "c3", C_BASE, [0, 1, -1])
add(QC, "cbox", "mode 4 refused", "c3", C_BASE, [0, 1, 4])
add(QC, "cbox", "empty list refused", "c3", [], [0, 0, 0])
for nm, ex in (("cexpand", 1), ("ccollapse", 0)):
    add(QC, nm, "selected groups only", "c1", C_SEL, [ex, 0])
    add(QC, nm, "every group", "c1", C_SEL, [ex, 1])
    add(QC, nm, "every group including unselected ones", "c1", C_BASE, [ex, 1])
    add(QC, nm, "no selected group changes nothing", "c1", C_BASE, [ex, 0])
    add(QC, nm, "every group of a list with one group", "c2", C_GRPSEL, [ex, 1])
    add(QC, nm, "a selected curve channel is not expanded", "c2", C_ALL, [ex, 0])
    add(QC, nm, "empty list", "c2", [], [ex, 1])
    add(QC, nm, "scope 2 refused", "c3", C_SEL, [ex, 2])
    add(QC, nm, "scope -1 refused", "c3", C_SEL, [ex, -1])
for nm, mode in (("cdisable", 0), ("cenable", 1), ("ctoggle", 2)):
    for st, sn in ((0, "locked"), (1, "muted"), (2, "visible")):
        add(QC, nm, sn + " on a mixed list", "c1", C_SEL, [st, mode])
        add(QC, nm, sn + " with nothing selected", "c2", C_NONE, [st, mode])
        add(QC, nm, sn + " with everything selected", "c2", C_ALL, [st, mode])
    add(QC, nm, "unselected channels keep every flag", "c2", C_BASE, [0, mode])
    add(QC, nm, "setting 3 refused", "c3", C_SEL, [3, mode])
    add(QC, nm, "setting -1 refused", "c3", C_SEL, [-1, mode])
for nm in ("cdisable", "cenable", "ctoggle"):
    for bad in (-1, 3, 4):
        add(QC, nm, "mode %d refused" % bad, "c3", C_SEL, [0, bad])
        add(QC, nm, "mode %d refused with nothing selected" % bad, "c3", C_NONE, [2, bad])
add(QC, "chide", "hide the selected", "c1", C_HID, [0])
add(QC, "chide", "hide the unselected", "c1", C_HID, [1])
add(QC, "chide", "nothing selected under hide selected", "c2", C_NONE, [0])
add(QC, "chide", "nothing selected under hide unselected", "c2", C_NONE, [1])
add(QC, "chide", "everything selected under hide unselected", "c2", C_ALL, [1])
add(QC, "chide", "everything selected under hide selected", "c2", C_ALL, [0])
add(QC, "chide", "a hidden channel stays hidden", "c2", C_HID, [0])
add(QC, "chide", "empty list", "c2", [], [0])
add(QC, "chide", "other flags and names are kept (hide selected)", "c3", C_SEL, [0])
add(QC, "chide", "other flags and names are kept (hide unselected)", "c3", C_SEL, [1])
add(QC, "creveal", "reveal with select", "c1", C_HID, [1])
add(QC, "creveal", "reveal without select", "c1", C_HID, [0])
add(QC, "creveal", "nothing hidden changes nothing (select)", "c2", C_NONE, [1])
add(QC, "creveal", "nothing hidden changes nothing", "c2", C_NONE, [0])
add(QC, "creveal", "selected hidden channel stays selected", "c2", [[1, 0, -1, "z", 1, 0, 0, 0, 0], [2, 0, -1, "y", 0, 0, 1, 0, 0]], [0])
add(QC, "creveal", "empty list", "c2", [], [1])
add(QC, "creveal", "other flags and names are kept", "c3", C_SEL, [1])
add(QC, "creveal", "other flags and names are kept without select", "c3", C_SEL, [0])
add(QC, "crename", "rename a curve channel", "c1", C_BASE, [12], "Renamed")
add(QC, "crename", "rename a group", "c1", C_BASE, [13], "Rot Group")
add(QC, "crename", "same name again", "c2", C_BASE, [10], "Loc")
add(QC, "crename", "name of 63 bytes", "c2", C_BASE, [11], "n" * 63)
add(QC, "crename", "a rename keeps selection of other channels", "c2", C_BASE, [14], "w")
add(QC, "crename", "name of 64 bytes refused", "c3", C_BASE, [11], "n" * 64)
add(QC, "crename", "empty name refused", "c3", C_BASE, [11], "")
add(QC, "crename", "unknown id refused", "c3", C_BASE, [99], "x")
add(QC, "crename", "empty list refused", "c3", [], [1], "x")
add(QC, "cgroup", "two separated curve channels", "c1", C_GRP, [50], "Grp")
add(QC, "cgroup", "one curve channel", "c1", C_GRP1, [51], "Solo group")
add(QC, "cgroup", "a selected group is left alone", "c2", C_GRP, [50], "Grp")
add(QC, "cgroup", "channels in a group are re-grouped", "c2", [[1, 1, -1, "g", 0, 1, 1, 0, 0], [2, 0, 1, "a", 1, 0, 1, 0, 0], [3, 0, 1, "b", 0, 0, 1, 0, 0], [4, 0, -1, "c", 1, 0, 1, 0, 0]], [60], "N")
add(QC, "cgroup", "selected channels first in the list", "c2", [[1, 0, -1, "a", 1, 0, 1, 0, 0], [2, 0, -1, "b", 0, 0, 1, 0, 0], [3, 0, -1, "c", 1, 0, 1, 0, 0]], [7], "N")
add(QC, "cgroup", "selected channels last in the list", "c2", [[1, 0, -1, "a", 0, 0, 1, 0, 0], [2, 0, -1, "b", 1, 0, 1, 0, 0]], [7], "N")
add(QC, "cgroup", "no selected curve channel refused", "c3", C_GRPSEL[:1] + [[41, 0, 40, "h", 0, 0, 1, 0, 0]], [9], "N")
add(QC, "cgroup", "only a selected group refused", "c3", C_GRPSEL, [9], "N")
add(QC, "cgroup", "id already used refused", "c3", C_GRP, [24], "N")
add(QC, "cgroup", "id of a group already used refused", "c3", C_GRP, [22], "N")
add(QC, "cgroup", "empty name refused", "c3", C_GRP, [70], "")
add(QC, "cgroup", "empty list refused", "c3", [], [70], "N")
add(QC, "cungroup", "selected members leave", "c1", C_GRP, [])
add(QC, "cungroup", "unselected members stay", "c1", C_BASE, [])
add(QC, "cungroup", "nothing selected", "c2", C_NONE, [])
add(QC, "cungroup", "a selected group keeps its own group value", "c2", [[1, 1, 7, "g", 1, 0, 1, 0, 0], [2, 0, 1, "a", 1, 0, 1, 0, 0]], [])
add(QC, "cungroup", "empty list", "c2", [], [])
add(QC, "cungroup", "order, names and flags are unchanged", "c3", C_SEL, [])
add(QC, "cungroup", "channels without a group stay", "c2", [[1, 0, -1, "a", 1, 0, 1, 0, 0]], [])

KORACLE = {"box0": o_box, "box1": o_box, "circle0": o_circle, "circle1": o_circle, "lasso0": o_lasso, "lasso1": o_lasso,
           "leftright": o_leftright, "column": o_column, "more": o_more, "less": o_less, "linked": o_linked, "selall": o_selall}
KOP = {"box": 0, "circle": 1, "lasso": 2, "leftright": 3, "column": 4, "more": 5, "less": 6, "linked": 7, "selall": 8}
COP = {"csel": 0, "cbox": 1, "cexpand": 2, "ccollapse": 2, "cdisable": 3, "cenable": 3, "ctoggle": 3, "chide": 4, "creveal": 5,
       "crename": 6, "cgroup": 7, "cungroup": 8}
CORACLE = {"csel": o_csel, "cbox": o_cbox, "cexpand": o_cexpand, "ccollapse": o_cexpand, "cdisable": o_cset, "cenable": o_cset, "ctoggle": o_cset,
           "chide": o_chide, "creveal": o_creveal, "crename": o_crename, "cgroup": o_cgroup, "cungroup": o_cungroup}


# ---------------------------------------------------------------- rows
KEYP = ("In the kernel's selection model (census27_sq31.h: a key has a frame, a value and a selected flag, a curve is a list of keys, every operation is a pure "
        "function that returns the changed list of curves and moves no key), ")
CHP = ("In the kernel's channel model (census27_sq31.h: a channel has an id, a kind (curve channel or group), the id of its group, a name and the flags selected, "
       "expanded, visible, locked and muted; every operation is a pure function of a flat channel list), ")
MODES = "combined with the selection by mode (0 set: the hit keys selected and all others deselected, 1 extend, 2 subtract)"
DESC = {
    "selall": (KEYP, 'the %s "%s" operation sets every key selected (action 0), deselected (1), flipped (2) or toggled (3: all deselected when any key is selected, else all selected); an action outside 0 to 3 is refused with an invalid-argument error',
               ["select all, deselect all, invert and toggle on mixed, empty-selection and full-selection lists, and an empty list", "toggle follows whether any key is selected, invert flips each key on its own", "an action of 4 or -1 is refused"],
               "the reference application's keyframe, handle and curve selection flags, its toggle default and the active key"),
    "column": (KEYP, 'the %s "%s" operation selects every key that lies on the frame of a selected key (column mode 0; selected keys stay selected) or exactly the keys on a given frame (mode 1; all others deselected); a column mode outside 0 to 1 and a non-finite frame are refused with an invalid-argument error',
               ["mode 0 selects all keys on the frames of selected keys, nothing selected selects nothing, mode 1 selects the keys on the frame", "a frame with no key clears the selection in mode 1, frames compare exactly, an empty list is returned empty", "column modes 2 and -1 and a not-a-number or infinite frame (in both column modes) are refused"],
               "the marker-based and between-marker column modes, the current frame of the scene and the reference application's tolerance on frames"),
    "leftright": (KEYP, 'the %s "%s" operation hits the keys with a frame before (side 0) or after (side 1) the given frame, a key exactly on the frame is not hit, and combines the hit keys with the selection by mode (0 set, 1 extend, 2 subtract); a non-finite frame, a side outside 0 to 1 and a mode outside 0 to 2 are refused with an invalid-argument error',
                  ["both sides, a frame before and after every key and an empty list", "a key on the frame is not hit, frames just either side of a key, and the three modes", "a not-a-number or infinite frame, sides 2 and -1 and modes 3, 4 and -1 are refused"],
                  "the reference application's choice of the frame from the pointer or the current frame, its handling of the key on the frame and its channel filtering"),
    "more": (KEYP, 'the %s "%s" operation selects a key when it or its previous or next key in the same curve is selected', ["mixed patterns, nothing selected, everything selected and an empty list", "lone keys, first, last and middle keys, runs and curves that do not influence one another", "selection never crosses from one curve into another"],
             "the reference application's growth rule across handles, curves and channels, which keys it counts as neighbours when keys are hidden or filtered"),
    "less": (KEYP, 'the %s "%s" operation keeps a selected key selected only when every neighbour it has in its curve (previous and next) is selected, and leaves unselected keys unselected', ["mixed patterns, nothing selected, everything selected and an empty list", "lone selected key stays, first, last and middle keys, runs of two and separated keys", "selection never crosses from one curve into another"],
             "the reference application's shrink rule across handles, curves and channels, which keys it counts as neighbours when keys are hidden or filtered"),
    "linked": (KEYP, 'the %s "%s" operation selects every key of each curve that has at least one selected key and changes no other key', ["mixed patterns, nothing selected, everything selected and an empty list", "lone keys, first, last and middle keys and runs", "other curves are left as they were"],
               "the reference application's linking through handles and through shared channels or groups"),
    "csel": (CHP, 'the %s "%s" operation sets every channel selected (action 0), deselected (1), flipped (2) or toggled (3: all deselected when any channel is selected, else all selected) and changes no other field; an action outside 0 to 3 is refused with an invalid-argument error',
             ["select all, deselect all, invert and toggle on mixed, empty-selection and full-selection lists", "other flags and names are kept and an empty list is returned empty", "an action of 4 or -1 is refused"],
             "the reference application's channel selection side effects on the active channel, on groups and on the keys of the channels"),
    "cbox": (CHP, 'the %s "%s" operation hits the channels whose list index lies in the closed range [first, last] and combines them with the selection by mode (0 set, 1 extend, 2 subtract); a range with first above last, a negative first, a last beyond the list, a mode outside 0 to 2 and an empty list are refused with an invalid-argument error',
             ["ranges in the middle, a single row and all rows", "first and last rows, the three modes and other flags kept", "inverted, negative and too long ranges, modes 3, 4 and -1 and an empty list are refused"],
             "the reference application's pointer-rectangle to row mapping, its group and sub-channel selection rules and the extend/subtract picking by pointer"),
    "cexpand": (CHP, 'the %s "%s" operation sets the expanded flag of the group channels (scope 0 the selected groups, scope 1 every group) and leaves curve channels and every other flag alone; a scope outside 0 to 1 is refused with an invalid-argument error',
                ["selected groups only, every group, and no selected group", "a list with one group, a selected curve channel is not expanded and an empty list", "scope 2 and -1 are refused"],
                "the reference application's expansion of nested groups, of object and data-block channels and its all-or-selected default"),
    "ccollapse": (CHP, 'the %s "%s" operation clears the expanded flag of the group channels (scope 0 the selected groups, scope 1 every group) and leaves curve channels and every other flag alone; a scope outside 0 to 1 is refused with an invalid-argument error',
                  ["selected groups only, every group, and no selected group", "a list with one group, a selected curve channel is untouched and an empty list", "scope 2 and -1 are refused"],
                  "the reference application's collapse of nested groups, of object and data-block channels and its all-or-selected default"),
    "cdisable": (CHP, 'the %s "%s" operation clears the chosen setting (0 locked, 1 muted, 2 visible) of every selected channel and leaves unselected channels and every other field alone; a setting or a mode outside the documented range is refused with an invalid-argument error',
                 ["each of the three settings on a mixed list", "nothing selected, everything selected and unselected channels keep every flag", "setting 3, setting -1 and modes -1, 3 and 4 are refused"],
                 "the reference application's settings list (solo, mute, protect, modifiers, graph-editor visibility), its propagation to children of groups and its type argument"),
    "cenable": (CHP, 'the %s "%s" operation sets the chosen setting (0 locked, 1 muted, 2 visible) of every selected channel and leaves unselected channels and every other field alone; a setting or a mode outside the documented range is refused with an invalid-argument error',
                ["each of the three settings on a mixed list", "nothing selected, everything selected and unselected channels keep every flag", "setting 3, setting -1 and modes -1, 3 and 4 are refused"],
                "the reference application's settings list (solo, mute, protect, modifiers, graph-editor visibility), its propagation to children of groups and its type argument"),
    "ctoggle": (CHP, 'the %s "%s" operation flips the chosen setting (0 locked, 1 muted, 2 visible) of every selected channel on that channel\'s own flag and leaves unselected channels and every other field alone; a setting or a mode outside the documented range is refused with an invalid-argument error',
                ["each of the three settings on a mixed list", "nothing selected, everything selected and unselected channels keep every flag", "setting 3, setting -1 and modes -1, 3 and 4 are refused"],
                "the reference application's settings list (solo, mute, protect, modifiers, graph-editor visibility), its propagation to children of groups, its choice of one common new value for all channels and its type argument"),
    "chide": (CHP, 'the %s "%s" operation makes the selected channels (or, with the unselected option, the unselected ones) invisible and deselects them, leaving all other channels and fields as they were',
              ["hide the selected and hide the unselected", "nothing or everything selected, a hidden channel stays hidden and an empty list", "the other flags and names are kept"],
              "the reference application's curve visibility versus channel visibility, keyframe handle display and the effect on the drawn curves"),
    "creveal": (CHP, 'the %s "%s" operation makes every channel visible and, with the select option, selects the channels that were hidden, leaving the selection of the others unchanged',
                ["reveal with and without selection", "nothing hidden changes nothing, an already selected hidden channel stays selected and an empty list", "the other flags and names are kept"],
                "the reference application's curve visibility versus channel visibility, keyframe handle display and the effect on the drawn curves"),
    "crename": (CHP, 'the %s "%s" operation gives the channel with the given id a new name; an unknown id, an empty name, a name longer than 63 bytes and an empty list are refused with an invalid-argument error and nothing else changes',
                ["a curve channel and a group are renamed", "the same name again, a name of exactly 63 bytes and the other channels untouched", "a name of 64 bytes, an empty name, an unknown id and an empty list are refused"],
                "the reference application's pop-up rename interaction, its limits on name length and characters and its renaming of the underlying curve or group data"),
    "cgroup": (CHP, 'the %s "%s" operation gathers the selected curve channels, in their order, behind a new expanded group channel (given id and name, not selected) placed where the first of them stood and makes it their group; other channels keep their order, a selected group is left alone; no selected curve channel, an id already in use and an empty name are refused with an invalid-argument error',
               ["two separated channels and one channel are grouped under a new group", "a selected group is left alone, members of another group are re-grouped, selected channels at the start and at the end", "no selected curve channel, only a selected group, a used id, an empty name and an empty list are refused"],
               "the reference application's group naming, its handling of channels of several objects or data blocks and its ordering in the underlying action"),
    "cungroup": (CHP, 'the %s "%s" operation sets the group of every selected curve channel to none and changes nothing else (group channels, order, flags)', ["selected members leave their group and unselected members stay", "nothing selected, a selected group keeps its own group value, channels without a group and an empty list", "order, names and flags are unchanged"],
                 "the reference application's removal of emptied groups and of channels of several data blocks"),
}
ROWS = [
    # id, table, key (key table name or channel table), editor phrase, op name, test suffix, extra param description
    ("D8-BLENDER-ACTION-0021", "selall", "selall", "Dope Sheet", "Select All", "ActionSelectAll"),
    ("D8-BLENDER-GRAPH-0049", "selall", "selall", "Graph Editor", "Select All", "GraphSelectAll"),
    ("D8-BLENDER-ACTION-0025", "column", "column", "Dope Sheet", "Select Column", "ActionSelectColumn"),
    ("D8-BLENDER-GRAPH-0052", "column", "column", "Graph Editor", "Select Column", "GraphSelectColumn"),
    ("D8-BLENDER-ACTION-0022", "box", "box1", "Dope Sheet", "Box Select", "ActionBoxSelect"),
    ("D8-BLENDER-GRAPH-0050", "box", "box0", "Graph Editor", "Box Select", "GraphBoxSelect"),
    ("D8-BLENDER-ACTION-0024", "circle", "circle1", "Dope Sheet", "Circle Select", "ActionCircleSelect"),
    ("D8-BLENDER-GRAPH-0051", "circle", "circle0", "Graph Editor", "Circle Select", "GraphCircleSelect"),
    ("D8-BLENDER-ACTION-0026", "lasso", "lasso1", "Dope Sheet", "Lasso Select", "ActionLassoSelect"),
    ("D8-BLENDER-GRAPH-0054", "lasso", "lasso0", "Graph Editor", "Lasso Select", "GraphLassoSelect"),
    ("D8-BLENDER-ACTION-0027", "leftright", "leftright", "Dope Sheet", "Select Left/Right", "ActionSelectLeftRight"),
    ("D8-BLENDER-GRAPH-0055", "leftright", "leftright", "Graph Editor", "Select Left/Right", "GraphSelectLeftRight"),
    ("D8-BLENDER-ACTION-0028", "less", "less", "Dope Sheet", "Select Less", "ActionSelectLess"),
    ("D8-BLENDER-GRAPH-0056", "less", "less", "Graph Editor", "Select Less", "GraphSelectLess"),
    ("D8-BLENDER-ACTION-0029", "linked", "linked", "Dope Sheet", "Select Linked", "ActionSelectLinked"),
    ("D8-BLENDER-GRAPH-0057", "linked", "linked", "Graph Editor", "Select Linked", "GraphSelectLinked"),
    ("D8-BLENDER-ACTION-0030", "more", "more", "Dope Sheet", "Select More", "ActionSelectMore"),
    ("D8-BLENDER-GRAPH-0058", "more", "more", "Graph Editor", "Select More", "GraphSelectMore"),
    ("D8-BLENDER-ANIM-0015", "csel", "csel", "channel list", "Select All Channels", "AnimSelectAllChannels"),
    ("D8-BLENDER-ANIM-0016", "cbox", "cbox", "channel list", "Box Select Channels", "AnimBoxSelectChannels"),
    ("D8-BLENDER-ANIM-0007", "ccollapse", "ccollapse", "channel list", "Collapse Channels", "AnimCollapseChannels"),
    ("D8-BLENDER-ANIM-0010", "cexpand", "cexpand", "channel list", "Expand Channels", "AnimExpandChannels"),
    ("D8-BLENDER-ANIM-0018", "cdisable", "cdisable", "channel list", "Disable Channel Setting", "AnimDisableChannelSetting"),
    ("D8-BLENDER-ANIM-0019", "cenable", "cenable", "channel list", "Enable Channel Setting", "AnimEnableChannelSetting"),
    ("D8-BLENDER-ANIM-0020", "ctoggle", "ctoggle", "channel list", "Toggle Channel Setting", "AnimToggleChannelSetting"),
    ("D8-BLENDER-ANIM-0014", "crename", "crename", "channel list", "Rename Channel", "AnimRenameChannel"),
    ("D8-BLENDER-ANIM-0012", "cgroup", "cgroup", "channel list", "Group Channels", "AnimGroupChannels"),
    ("D8-BLENDER-ANIM-0021", "cungroup", "cungroup", "channel list", "Ungroup Channels", "AnimUngroupChannels"),
    ("D8-BLENDER-GRAPH-0034", "chide", "chide", "Graph Editor", "Hide Curves", "GraphHideCurves"),
    ("D8-BLENDER-GRAPH-0045", "creveal", "creveal", "Graph Editor", "Reveal Curves", "GraphRevealCurves"),
]
SPACEWORD = {"box0": "the graph space (a key's point is its frame and value)", "box1": "the dope-sheet space (a key's point is its frame and the index of its curve in the list)",
             "circle0": "the graph space (a key's point is its frame and value)", "circle1": "the dope-sheet space (a key's point is its frame and the index of its curve in the list)",
             "lasso0": "the graph space (a key's point is its frame and value)", "lasso1": "the dope-sheet space (a key's point is its frame and the index of its curve in the list)"}
GEOM = {
    "box": ('the %s "%s" operation hits the keys whose point lies in the closed rectangle [x0, x1] x [y0, y1] in %s, ' + MODES + '; a rectangle with x0 above x1 or y0 above y1, a non-finite bound, a mode outside 0 to 2 and a space outside 0 to 1 are refused with an invalid-argument error',
            ["rectangles over the middle, over everything, over nothing, a degenerate rectangle on one key and an empty list", "edges exactly on and just beside a key frame or row, the three modes, and no hit under each mode", "inverted rectangles, not-a-number and plus or minus infinite bounds in each of the four positions, modes 3, 4 and -1 and spaces 2 and -1 are refused"],
            "the reference application's pointer-driven rectangle, its handle selection, its tweak and wait-for-input behaviour and its channel filtering"),
    "circle": ('the %s "%s" operation hits the keys whose point lies at a distance of at most the radius from the centre in %s, ' + MODES + '; a negative or non-finite radius, a non-finite centre, a mode outside 0 to 2 and a space outside 0 to 1 are refused with an invalid-argument error',
               ["a radius that reaches keys exactly on its circle, a far centre and keys in several curves", "radius zero, radii 0.1 percent either side of a key distance (keys 5.003 and 4.997 away under radius 5), offsets along one axis and the extend and subtract modes", "a negative or not-a-number radius, an infinite centre or radius of either sign, modes 3, 4 and -1 and spaces 2 and -1 are refused"],
               "the reference application's brush radius from the pointer, its wheel resizing, its handle selection and its channel filtering"),
    "lasso": ('the %s "%s" operation hits the keys inside a polygon (an edge counts for a point when exactly one of its ends has a value or row strictly above the point and the edge meets that horizontal line strictly right of the point; an odd count is inside) in %s, ' + MODES + '; a polygon of fewer than 3 points, an odd coordinate count, a non-finite coordinate, a mode outside 0 to 2 and a space outside 0 to 1 are refused with an invalid-argument error',
              ["a square, a triangle, an L shape, a reversed winding order, a polygon holding no key and an empty list", "keys on each edge and level with a vertex follow the stated edge rule, and the extend and subtract modes", "two points, an odd coordinate count, a not-a-number or infinite coordinate of either sign at several positions, modes 3, 4 and -1 and spaces 2 and -1 are refused"],
              "the reference application's pointer-driven freehand path, its handle selection, its simplification of the path and its channel filtering"),
}


def statement(row):
    rid, tab, key, editor, opname, suffix = row
    ed = "channel-list" if editor == "channel list" else editor
    if tab in GEOM:
        pre = KEYP
        core, c, rest = GEOM[tab][0], GEOM[tab][1], GEOM[tab][2]
        core = core % (ed, opname, SPACEWORD[key])
    else:
        pre, core, c, rest = DESC[tab][0], DESC[tab][1], DESC[tab][2], DESC[tab][3]
        core = core % (ed, opname)
    return pre + core, c, rest


def clause_texts(c):
    return [{"id": "c%d" % (i + 1), "text": c[i]} for i in range(3)]


# ---------------------------------------------------------------- emission
def f(v):
    if isinstance(v, float) and math.isnan(v):
        return 'std::nan("")'
    if isinstance(v, float) and math.isinf(v):
        return ("-" if v < 0 else "") + "std::numeric_limits<double>::infinity()"
    return repr(float(v))


def cs(s):
    return json.dumps(s)


def keycase(label, grp, scene, p):
    expect, refused = None, False
    return None


def build():
    out = ["// GENERATED by tools/xo/family_harness/gen_censustwentyseven.py - do not edit; regenerate with the script.",
           "// Case tables of the census27 family. Every expected value comes from the Python oracle of the generator (exact rational arithmetic and the model of census27_sq31.h).",
           "#pragma once", "", "#include <cmath>", "#include <limits>", "#include <vector>", "", '#include "../fam_censustwentyseven_types.h"', "", "namespace fam_censustwentyseven {", ""]
    counts = {}
    for name, cases in QK.items():
        out.append("inline const std::vector<KCase> kt_%s = {" % name)
        for (label, grp, scene, p, s) in cases:
            try:
                exp = KORACLE[name](scene, p)
                refused = False
            except ValueError:
                exp, refused = None, True
            cur = "{" + ", ".join("{" + ", ".join("{%s, %s, %d}" % (f(k[0]), f(k[1]), 1 if k[2] else 0) for k in c) + "}" for c in scene) + "}"
            ex = "{}" if refused else "{" + ", ".join("{" + ", ".join("1" if v else "0" for v in c) + "}" for c in exp) + "}"
            out.append("    {%s, %s, %s, {%s}, %s, %s}," % (cs(label), cs(grp), cur, ", ".join(f(v) for v in p), ex, "true" if refused else "false"))
            counts[(name, grp, refused)] = counts.get((name, grp, refused), 0) + 1
        out.append("};\n")
    for name, cases in QC.items():
        out.append("inline const std::vector<CCase> ct_%s = {" % name)
        for (label, grp, scene, p, s) in cases:
            try:
                exp = CORACLE[name](scene, p, s)
                refused = False
            except ValueError:
                exp, refused = None, True

            def enc(lst):
                return "{" + ", ".join("{%d, %d, %d, %s, %d, %d, %d, %d, %d}" % (c[0], c[1], c[2], cs(c[3]), c[4], c[5], c[6], c[7], c[8]) for c in lst) + "}"
            out.append("    {%s, %s, %s, {%s}, %s, %s, %s}," % (cs(label), cs(grp), enc(scene), ", ".join(f(v) for v in p), cs(s), "{}" if refused else enc(exp), "true" if refused else "false"))
        out.append("};\n")
    out.append("}  // namespace fam_censustwentyseven\n")
    return "\n".join(out)


def main():
    rows_json, tests = [], ["// GENERATED by tools/xo/family_harness/gen_censustwentyseven.py - do not edit; regenerate with the script.",
                            "// One registered test per Register row; each runs only its own row's cases from data/fam_censustwentyseven_data.h through fam_censustwentyseven_support.h.",
                            '#include "data/fam_censustwentyseven_data.h"', '#include "fam_censustwentyseven_support.h"', '#include "test_registry.h"', ""]
    for i, row in enumerate(ROWS):
        rid, tab, key, editor, opname, suffix = row
        st, c, rest = statement(row)
        iskey = key in QK
        table = ("kt_" if iskey else "ct_") + key
        cases = (QK if iskey else QC)[key]
        n = {g: sum(1 for x in cases if x[1] == g) for g in ("c1", "c2", "c3")}
        op = KOP[tab] if iskey else COP[key]
        fn = "CheckKeys" if iskey else "CheckChans"
        tname = "FamCensusTwentySeven" + suffix
        tests.append("D8_EXTRA_TEST(%s) {" % tname)
        for g in ("c1", "c2", "c3"):
            tests.append("  // clause: %s %s" % (rid, g))
            tests.append('  fam_censustwentyseven::%s("%s", fam_censustwentyseven::%s, %d, "%s");' % (fn, rid, table, op, g))
        tests.append("}\n")
        sid = "D8-BLENDER-SPLITB-%d" % (8001 + i)
        rows_json.append({"id": rid, "split_id": sid, "test": "extra::" + tname, "program": "blender", "op": "the %s function of census27_sq31.h" % opname,
                          "statement": st, "corpus": "fam_censustwentyseven_tests.cpp with data/fam_censustwentyseven_data.h (gen_censustwentyseven.py): %d cases in 3 clause groups (c1 %d, c2 %d, c3 %d refusals and edges), expected values from an exact-arithmetic Python oracle of the stated model" % (len(cases), n["c1"], n["c2"], n["c3"]),
                          "tolerance": {"class": "EXACT", "threshold": "selection flags, flags, ids, groups and names equal exactly; keys' frames and values unchanged bit for bit; refusals equal exactly"},
                          "clauses": clause_texts(c), "rest": rest,
                          "notes": "P2 census27 2026-12-30: narrowed to the census27 model of census27_sq31.h; the reference application's own behaviour stays in %s." % sid})
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censustwentyseven_data.h"), "w").write(build())
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censustwentyseven_tests.cpp"), "w").write("\n".join(tests))
    json.dump(rows_json, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censustwentyseven_rows.json"), "w"), indent=1)
    print("rows", len(rows_json), "key tables", len(QK), "chan tables", len(QC))


main()
