#!/usr/bin/env python3
"""Independent oracle for the SPLITCAD batch (eight residual drafting rows of the cad-2d split family).

Writes dino8-kernel/tests/extra/data/sq28_splitcad_data.h.  Nothing here calls the repository: every expected value is
computed from textbook closed forms (rotation, arc length, Green's theorem moment sums of a polygon, exact rational
arithmetic for the selection geometry, the polyline offset by line intersection).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_splitcad.py          # regenerate
    python3 tools/xo/family_harness/gen_splitcad.py --check  # fail when the committed file differs
"""
import math
import os
import random
import sys
from fractions import Fraction as F

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "sq28_splitcad_data.h")


# ----------------------------------------------------------------------------------------------------------- formatting
def num(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if isinstance(x, F):
        x = float(x)
    r = repr(float(x))
    if r in ("inf", "-inf", "nan"):
        raise ValueError(r)
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def vec(xs):
    return "{" + ", ".join(num(x) for x in xs) + "}"


def vecs(xss):
    return "{" + ", ".join(vec(x) for x in xss) + "}"


def s(label):
    return '"' + label + '"'


# ----------------------------------------------------------------------------------------------------- rectangular array
def rect_items(bx, by, rows, cols, rd, cd, ang):
    if rows < 1 or cols < 1:
        return []
    a = math.radians(ang)
    ax, ay = math.cos(a), math.sin(a)  # along a column step
    px, py = -ay, ax  # the same axis turned 90 degrees: along a row step
    out = []
    for r in range(rows):
        for k in range(cols):
            out += [bx + k * cd * ax + r * rd * px, by + k * cd * ay + r * rd * py]
    return out


RECT = []
for label, bx, by, rows, cols, rd, cd, ang in [
    ("3 x 2 unit cell 4 x 5 at the origin", 0, 0, 2, 3, 5, 4, 0),
    ("base point (10,-7), separate row and column spacing 2.5 and 1.25", 10, -7, 3, 4, 2.5, 1.25, 0),
    ("negative spacings go left and down", 1, 1, 2, 3, -3, -2, 0),
    ("row spacing only: one column", 0, 0, 4, 1, 3, 9, 0),
    ("column spacing only: one row", 0, 0, 1, 5, 9, 3, 0),
    ("array axis at 90 degrees", 2, 3, 2, 3, 1, 2, 90),
    ("array axis at 30 degrees, base (1,2)", 1, 2, 3, 3, 2, 3, 30),
    ("array axis at -60 degrees", 0, 0, 2, 2, 4, 5, -60),
    ("array axis at 180 degrees", 0, 0, 2, 2, 4, 5, 180),
    ("array axis at 405 degrees equals 45", 0, 0, 2, 3, 1, 1, 405),
    ("one row one column: the original only", 7, 8, 1, 1, 100, 100, 17),
    ("zero spacing stacks every item on the base point", 3, 4, 2, 2, 0, 0, 0),
    ("zero rows: no items", 0, 0, 0, 3, 1, 1, 0),
    ("zero columns: no items", 0, 0, 3, 0, 1, 1, 0),
    ("negative rows: no items", 0, 0, -1, 3, 1, 1, 0),
    ("negative columns: no items", 0, 0, 3, -2, 1, 1, 0),
]:
    RECT.append((label, bx, by, rows, cols, rd, cd, ang, rect_items(bx, by, rows, cols, rd, cd, ang)))


def rect3d(sel, ucs, rows, cols, levels, rd, cd, ld):
    ox, oy, oz = ucs[3:6], ucs[6:9], ucs[9:12]
    if not sel or rows < 1 or cols < 1 or levels < 1:
        return []
    out = []
    for l in range(levels):
        for r in range(rows):
            for c in range(cols):
                sh = [c * cd * ox[i] + r * rd * oy[i] + l * ld * oz[i] for i in range(3)]
                out += [[p[i] + sh[i] for i in range(3)] for p in sel]
    return out


RECT3D = []
ident = [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1]
rot90 = [5, 5, 5, 0, 1, 0, -1, 0, 0, 0, 0, 1]  # origin (5,5,5) is irrelevant to the displacement
tilt = [0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 0]  # x -> Z, y -> X, z -> Y
sel2 = [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]
for label, sel, ucs, rows, cols, levels, rd, cd, ld in [
    ("world UCS 2 x 3 x 2: levels step the elevation", sel2, ident, 2, 3, 2, 10, 20, 100),
    ("a single level of one cell is the original", sel2, ident, 1, 1, 1, 7, 7, 7),
    ("levels only, negative level distance goes down", sel2, ident, 1, 1, 4, 1, 1, -2.5),
    ("UCS turned 90 degrees about Z, origin elsewhere", sel2, rot90, 2, 2, 2, 3, 5, 7),
    ("UCS with permuted axes", sel2, tilt, 2, 2, 2, 3, 5, 7),
    ("zero levels: nothing", sel2, ident, 2, 2, 0, 1, 1, 1),
    ("zero rows: nothing", sel2, ident, 0, 2, 2, 1, 1, 1),
    ("zero columns: nothing", sel2, ident, 2, 0, 2, 1, 1, 1),
    ("empty selection: nothing", [], ident, 2, 2, 2, 1, 1, 1),
]:
    RECT3D.append((label, sel, ucs, rows, cols, levels, rd, cd, ld, rect3d(sel, ucs, rows, cols, levels, rd, cd, ld)))


# ------------------------------------------------------------------------------------------------------------ path array
def exact_len(dx, dy):
    """exact length of a rational displacement whose length is rational (axis aligned or a scaled Pythagorean triple)"""
    sq = F(dx) ** 2 + F(dy) ** 2
    n, d = math.isqrt(sq.numerator), math.isqrt(sq.denominator)
    assert n * n == sq.numerator and d * d == sq.denominator
    return F(n, d)


def path_polyline(pts, closed, count, align):
    """pts: integer points whose pieces have exact lengths (axis aligned or 3-4-5); returns [x,y,rot]*count or []."""
    n = len(pts)
    is_closed = closed and n > 2
    segs = []
    for i in range(n if is_closed else n - 1):
        a, b = pts[i], pts[(i + 1) % n]
        dx, dy = F(b[0]) - F(a[0]), F(b[1]) - F(a[1])
        l = exact_len(dx, dy)
        segs.append((a, b, l, math.degrees(math.atan2(float(dy), float(dx)))))
    total = sum(sg[2] for sg in segs)
    if count < 1 or total <= 0:
        return []
    step = F(0) if count == 1 else (F(total, count) if is_closed else F(total, count - 1))
    out = []
    t0 = segs[0][3]
    for k in range(count):
        st = k * step
        acc = F(0)
        for i, (a, b, l, ang) in enumerate(segs):
            # a station on a vertex belongs to the piece that ends there, except the very first station
            if st <= acc + l or i == len(segs) - 1:
                f = min((st - acc) / l, F(1)) if l else F(0)
                out += [float(F(a[0]) + f * (F(b[0]) - F(a[0]))), float(F(a[1]) + f * (F(b[1]) - F(a[1]))), (ang - t0) if align else 0.0]
                break
            acc += l
    return out


def path_arc(cx, cy, r, a0, sweep, count, align):
    if count < 1 or not (r > 0) or not (sweep > 0):
        return []
    closed = sweep >= 360.0
    step = 0.0 if count == 1 else (sweep / count if closed else sweep / (count - 1))
    out = []
    for k in range(count):
        a = a0 + k * step
        out += [cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)), (k * step) if align else 0.0]
    return out


PATH = []  # (label, kind, pts, closed, cx, cy, r, a0, sweep, count, align, items)
L10 = [(0, 0), (10, 0), (10, 10)]
SQ8 = [(0, 0), (8, 0), (8, 8), (0, 8)]
Z345 = [(0, 0), (3, 4), (3, 14), (-3, 14)]
for label, pts, closed, count, align in [
    ("open L of length 20, 5 items aligned: the middle station is the corner", L10, False, 5, True),
    ("open L of length 20, 5 items translated only", L10, False, 5, False),
    ("open L of length 20, 3 items: the last is at the end", L10, False, 3, True),
    ("open L, 4 items: stations 0, 20/3, 40/3, 20", L10, False, 4, True),
    ("open L, 2 items: both ends", L10, False, 2, True),
    ("open L, one item stays at the start with no turn", L10, False, 1, True),
    ("closed square of side 8, 4 items: stations on the corners", SQ8, True, 4, True),
    ("closed square, 8 items: spacing 4 round the loop, last short of the start", SQ8, True, 8, True),
    ("closed square, 3 items", SQ8, True, 3, True),
    ("a closed flag on two points is ignored: an open path", [(0, 0), (6, 8)], True, 3, True),
    ("two points open: a straight line of length 10", [(0, 0), (6, 8)], False, 6, True),
    ("pieces of lengths 5, 10, 6 with 3-4-5 slope", Z345, False, 5, True),
    ("open with 3 points flagged open stays open even when it returns to the start", [(0, 0), (4, 0), (0, 0)], False, 3, True),
    ("short pieces of 0.5 and 1.5 (a piece under one unit): 6 items", [(0, 0), (0.5, 0), (0.5, 1.5), (3.5, 1.5)], False, 6, True),
    ("a piece of 0.5 holds the middle stations", [(0, 0), (0.5, 0), (0.5, 0.5)], False, 5, False),
    ("a repeated vertex gives a piece of no length, 4 items", [(0, 0), (4, 0), (4, 0), (4, 3)], False, 4, True),
    ("closed square of side 8 with its first vertex at (5,3), 4 items", [(5, 3), (13, 3), (13, 11), (5, 11)], True, 4, True),
    ("closed square at (5,3), 6 items translated only", [(5, 3), (13, 3), (13, 11), (5, 11)], True, 6, False),
    ("closed 3-4-5 triangle with its first vertex at (1,1), 5 items", [(1, 1), (4, 5), (4, 1)], True, 5, True),
    ("closed skew polygon: a rhombus of side 5 with its first vertex at (2,2), 7 items", [(2, 2), (5, 6), (8, 2), (5, -2)], True, 7, True),
    ("closed rhombus, 10 items translated only", [(2, 2), (5, 6), (8, 2), (5, -2)], True, 10, False),
    ("count 0: no items", L10, False, 0, True),
    ("negative count: no items", L10, False, -2, True),
    ("a path of one point: no items", [(2, 2)], False, 3, True),
    ("a path of repeated points has no length: no items", [(2, 2), (2, 2)], False, 3, True),
]:
    PATH.append((label, 0, [float(c) for p in pts for c in p], closed, 0.0, 0.0, 0.0, 0.0, 0.0, count, align, path_polyline(pts, closed, count, align)))
for label, cx, cy, r, a0, sweep, count, align in [
    ("quarter arc r 5 from 30 degrees, 4 items aligned", 1, 2, 5, 30, 90, 4, True),
    ("quarter arc translated only", 1, 2, 5, 30, 90, 4, False),
    ("circle r 3 from 15 degrees, 6 items: every 60 degrees round, none at the end", 0, 0, 3, 15, 360, 6, True),
    ("circle, 4 items from the top", -2, 1, 2, 90, 360, 4, False),
    ("sweep just under a full turn stays open: items span the whole sweep", 0, 0, 2, 0, 359.9, 3, True),
    ("sweep of exactly 360 closes the loop", 0, 0, 2, 0, 360, 3, True),
    ("half circle 5 items", 4, -4, 2, 180, 180, 5, True),
    ("one item on an arc", 4, -4, 2, 180, 180, 1, True),
    ("arc of radius 0.5 from 10 degrees, 3 items", 1, 2, 0.5, 10, 90, 3, True),
    ("arc of radius 0.25, translated only", 0, 0, 0.25, 0, 180, 4, False),
    ("arc count 0: no items", 0, 0, 2, 0, 90, 0, True),
    ("arc of radius 0: no items", 0, 0, 0, 0, 90, 3, True),
    ("arc of negative radius: no items", 0, 0, -1, 0, 90, 3, True),
    ("arc of zero sweep: no items", 0, 0, 2, 0, 0, 3, True),
    ("arc of negative sweep: no items", 0, 0, 2, 0, -90, 3, True),
]:
    PATH.append((label, 1, [], False, cx, cy, r, a0, sweep, count, align, path_arc(cx, cy, r, a0, sweep, count, align)))


# ---------------------------------------------------------------------------------------------------------- polar array
def polar2(bx, by, cx, cy, count, fill, rotate):
    if count < 1:
        return []
    if count == 1:
        step = 0.0
    elif abs(abs(fill) - 360.0) < 1e-9:
        step = fill / count
    else:
        step = fill / (count - 1)
    out = []
    for k in range(count):
        a = math.radians(k * step)
        dx, dy = bx - cx, by - cy
        out += [cx + dx * math.cos(a) - dy * math.sin(a), cy + dx * math.sin(a) + dy * math.cos(a), (k * step) if rotate else 0.0]
    return out


POLAR2 = []
for label, bx, by, cx, cy, count, fill, rotate in [
    ("6 items round the origin from (4,0)", 4, 0, 0, 0, 6, 360, True),
    ("6 items round the origin, not rotated", 4, 0, 0, 0, 6, 360, False),
    ("centre (10,-5), base (13,-1): 5 items over 360", 13, -1, 10, -5, 5, 360, True),
    ("5 items over 180 degrees: first to last", 4, 0, 0, 0, 5, 180, True),
    ("3 items over 90 degrees", 0, 6, 0, 0, 3, 90, True),
    ("clockwise: 4 items over -90 degrees", 3, 4, 0, 0, 4, -90, True),
    ("clockwise full turn: 4 items over -360 degrees", 3, 4, 0, 0, 4, -360, True),
    ("fill 360 + 5e-10 is still a full turn", 4, 0, 0, 0, 4, 360 + 5e-10, True),
    ("fill 360 + 2e-9 is no longer a full turn", 4, 0, 0, 0, 4, 360 + 2e-9, True),
    ("fill 360 - 5e-10 is still a full turn", 4, 0, 0, 0, 4, 360 - 5e-10, True),
    ("fill 720 is not a full turn: spread first to last", 4, 0, 0, 0, 3, 720, True),
    ("fill 270 with 4 items", 2, 2, 1, 1, 4, 270, True),
    ("one item stays on the base point", 4, 0, 0, 0, 1, 90, True),
    ("two items over 360 are opposite", 4, 0, 0, 0, 2, 360, True),
    ("base at the centre: every item there, the turn still counted", 1, 1, 1, 1, 3, 120, True),
    ("count 0: no items", 4, 0, 0, 0, 0, 360, True),
    ("negative count: no items", 4, 0, 0, 0, -3, 360, True),
]:
    POLAR2.append((label, bx, by, cx, cy, count, fill, rotate, polar2(bx, by, cx, cy, count, fill, rotate)))


def rodrigues(p, a, u, deg):
    t = math.radians(deg)
    c, sn = math.cos(t), math.sin(t)
    v = [p[i] - a[i] for i in range(3)]
    cr = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    d = sum(u[i] * v[i] for i in range(3))
    return [a[i] + v[i] * c + cr[i] * sn + u[i] * d * (1 - c) for i in range(3)]


def polar3(base, centre, use_axis, ax, bx_, count, fill, has_between, between, rows, rowd, levels, leveld, rotate):
    """returns None for a refusal, else flat [x,y,z,rot,k,row,level]*n"""
    if count < 1 or rows < 1 or levels < 1:
        return None
    ap, au = centre, [0.0, 0.0, 1.0]
    if use_axis:
        d = [bx_[i] - ax[i] for i in range(3)]
        ln = math.sqrt(sum(x * x for x in d))
        if ln < 1e-12:
            return None
        ap, au = ax, [x / ln for x in d]
    step = 0.0
    if count > 1:
        if has_between:
            step = between
        elif abs(abs(fill) - 360.0) < 1e-9:
            step = fill / count
        else:
            step = fill / (count - 1)
        if step == 0:
            return None
    rel = [base[i] - ap[i] for i in range(3)]
    dp = sum(au[i] * rel[i] for i in range(3))
    rad = [rel[i] - dp * au[i] for i in range(3)]
    rl = math.sqrt(sum(x * x for x in rad))
    ru = [x / rl for x in rad] if rl > 1e-14 else [0.0, 0.0, 0.0]
    if rows > 1 and rl < 1e-14:
        return None
    out = []
    for l in range(levels):
        for r in range(rows):
            for k in range(count):
                b = [base[i] + r * rowd * ru[i] + l * leveld * au[i] for i in range(3)]
                p = rodrigues(b, ap, au, k * step)
                out += [p[0], p[1], p[2], (k * step) if rotate else 0.0, k, r, l]
    return out


POLAR3 = []
for label, base, centre, use_axis, ax, bx_, count, fill, hb, bt, rows, rowd, levels, leveld, rotate in [
    ("about the Z axis through (1,1): 4 items over 360", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, 360, False, 0, 1, 0, 1, 0, True),
    ("angle between items 25 with 4 items", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, 360, True, 25, 1, 0, 1, 0, True),
    ("negative angle between items", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, True, -40, 1, 0, 1, 0, True),
    ("3 rows 1.5 apart outward and 2 levels 4 apart", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 180, False, 0, 3, 1.5, 2, 4, True),
    ("not rotated", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, 360, False, 0, 1, 0, 1, 0, False),
    ("two-point axis parallel to X at y = 1", [0, 3, 0], [0, 0, 0], True, [-1, 1, 0], [5, 1, 0], 4, 270, False, 0, 1, 0, 2, 3, True),
    ("two-point oblique axis (1,1,1) through (1,0,0)", [3, 0, 0], [0, 0, 0], True, [1, 0, 0], [2, 1, 1], 3, 360, False, 0, 1, 0, 1, 0, True),
    ("two-point axis with rows and levels, not through the origin", [3, 1, 1], [0, 0, 0], True, [1, -1, 2], [1, 2, 6], 5, 200, False, 0, 2, 0.5, 2, 1.5, True),
    ("two items over 360 are opposite", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 2, 360, False, 0, 1, 0, 1, 0, True),
    ("two items over 180 are first and last", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 2, 180, False, 0, 1, 0, 1, 0, True),
    ("3-D fill 360 + 5e-10 is a full turn", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, 360 + 5e-10, False, 0, 1, 0, 1, 0, True),
    ("3-D fill 360 + 2e-9 is not a full turn", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, 360 + 2e-9, False, 0, 1, 0, 1, 0, True),
    ("3-D fill -360 - 5e-10 is a full turn", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 4, -360 - 5e-10, False, 0, 1, 0, 1, 0, True),
    ("one item", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 1, 90, False, 0, 1, 0, 1, 0, True),
    ("count 0 refused", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 0, 360, False, 0, 1, 0, 1, 0, True),
    ("rows 0 refused", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 0, 0, 1, 0, True),
    ("levels 0 refused", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 1, 0, 0, 0, True),
    ("axis points 0.9e-12 apart count as coincident: refused", [3, 1, 0], [1, 1, 0], True, [2, 2, 2], [2, 2, 2.0 + 0.9e-12], 3, 360, False, 0, 1, 0, 1, 0, True),
    ("axis points 1.1e-12 apart make an axis", [3, 1, 2], [1, 1, 0], True, [2, 2, 2], [2, 2, 2.0 + 1.1e-12], 3, 360, False, 0, 1, 0, 1, 0, True),
    ("coincident axis points refused", [3, 1, 0], [1, 1, 0], True, [2, 2, 2], [2, 2, 2], 3, 360, False, 0, 1, 0, 1, 0, True),
    ("zero angle between items refused", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, True, 0, 1, 0, 1, 0, True),
    ("zero fill with several items refused", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 0, False, 0, 1, 0, 1, 0, True),
    ("zero fill with one item is fine", [3, 1, 0], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 1, 0, False, 0, 1, 0, 1, 0, True),
    ("rows on the axis have no direction: refused", [1, 1, 5], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 2, 1, 1, 0, True),
    ("original 5e-12 from the axis still has a direction for rows", [1 + 5e-12, 1, 5], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 2, 1, 1, 0, True),
    ("original 5e-15 from the axis has no direction for rows: refused", [1 + 5e-15, 1, 5], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 2, 1, 1, 0, True),
    ("one row on the axis is fine", [1, 1, 5], [1, 1, 0], False, [0, 0, 0], [0, 0, 0], 3, 360, False, 0, 1, 1, 1, 0, True),
]:
    res = polar3(base, centre, use_axis, ax, bx_, count, fill, hb, bt, rows, rowd, levels, leveld, rotate)
    POLAR3.append((label, base, centre, use_axis, ax, bx_, count, fill, hb, bt, rows, rowd, levels, leveld, rotate, res is not None, res or []))


# ------------------------------------------------------------------------------------------------------------------ area
def poly_area_exact(p):
    """exact doubled signed area, area, perimeter, centroid of a polygon with exact rational vertices"""
    n = len(p)
    a2 = F(0)
    cx = F(0)
    cy = F(0)
    per = 0.0
    for i in range(n):
        q, r = p[i], p[(i + 1) % n]
        cr = q[0] * r[1] - r[0] * q[1]
        a2 += cr
        cx += (q[0] + r[0]) * cr
        cy += (q[1] + r[1]) * cr
        per += math.hypot(float(q[0] - r[0]), float(q[1] - r[1]))
    return a2, per, cx, cy


def fp(pts):
    return [(F(x), F(y)) for x, y in pts]


def area_poly(pts):
    p = fp(pts)
    if len(p) < 3:
        return None
    a2, per, cx, cy = poly_area_exact(p)
    if abs(float(a2)) < 1e-14:  # the threshold is the double 1e-14, compared with the doubled area as a double
        return None
    return float(abs(a2) / 2), per, float(cx / (3 * a2)), float(cy / (3 * a2))


def area_region(outer, islands):
    o = area_poly(outer)
    if o is None:
        return None
    a, per = F(o[0]), o[1]
    mx, my = F(o[0]) * F(o[2]), F(o[0]) * F(o[3])
    for isl in islands:
        f = area_poly(isl)
        if f is None:
            return None
        a -= F(f[0])
        per += f[1]
        mx -= F(f[0]) * F(f[2])
        my -= F(f[0]) * F(f[3])
    if not (a > 0):
        return None
    return float(a), per, float(mx / a), float(my / a)


def pts_flat(pts):
    return [c for p in pts for c in p]


AREA = []  # (label, outer, islands, ok, area, per, cx, cy)
for label, outer, islands in [
    ("right triangle legs 6 and 8", [(0, 0), (6, 0), (0, 8)], []),
    ("the same triangle clockwise", [(0, 8), (6, 0), (0, 0)], []),
    ("L shape of area 27", [(0, 0), (6, 0), (6, 3), (3, 3), (3, 6), (0, 6)], []),
    ("rectangle 7 x 3 far from the origin", [(1000, -2000), (1007, -2000), (1007, -1997), (1000, -1997)], []),
    ("concave arrow", [(0, 0), (4, 2), (8, 0), (4, 8)], []),
    ("pentagon with fractional vertices", [(0.5, 0.25), (3.75, 0.5), (4.5, 2.125), (2.0, 3.5), (-0.5, 2.0)], []),
    ("repeated vertex adds nothing", [(0, 0), (5, 0), (5, 0), (5, 4), (0, 4)], []),
    ("square with a square hole", [(0, 0), (10, 0), (10, 10), (0, 10)], [[(2, 2), (4, 2), (4, 4), (2, 4)]]),
    ("square with an off-centre hole and a second hole", [(0, 0), (10, 0), (10, 10), (0, 10)], [[(1, 1), (3, 1), (3, 5), (1, 5)], [(6, 6), (9, 6), (9, 9), (6, 9)]]),
    ("hole larger than the outer loop: refused", [(0, 0), (2, 0), (2, 2), (0, 2)], [[(-5, -5), (5, -5), (5, 5), (-5, 5)]]),
    ("hole equal to the outer loop leaves no area: refused", [(0, 0), (2, 0), (2, 2), (0, 2)], [[(0, 0), (2, 0), (2, 2), (0, 2)]]),
    ("a hole without area: refused", [(0, 0), (4, 0), (4, 4), (0, 4)], [[(1, 1), (2, 2), (3, 3)]]),
    ("a hole with two points: refused", [(0, 0), (4, 0), (4, 4), (0, 4)], [[(1, 1), (2, 2)]]),
    ("two points: refused", [(0, 0), (4, 0)], []),
    ("one point: refused", [(1, 1)], []),
    ("collinear points: refused", [(0, 0), (1, 1), (2, 2), (3, 3)], []),
    ("doubled area 2e-14 is accepted", [(0, 0), (1, 0), (0, 2e-14)], []),
    ("doubled area exactly 1e-14 is accepted", [(0, 0), (1, 0), (0, 1e-14)], []),
    ("doubled area 5e-15 is refused", [(0, 0), (1, 0), (0, 5e-15)], []),
]:
    r = area_region(outer, islands) if islands else area_poly(outer)
    AREA.append((label, pts_flat(outer), [pts_flat(i) for i in islands], r is not None, r or (0, 0, 0, 0)))

CIRCLE = [(0.0, 0.0, 1.0), (3.0, -4.0, 2.5), (-7.5, 12.25, 0.125), (0.0, 0.0, 100.0)]
CIRCLE = [(cx, cy, r, math.pi * r * r, 2 * math.pi * r) for cx, cy, r in CIRCLE]

# running totals of the AREA command: (+|-, value) steps and the total after each
TOTALS = [
    ("add 24, add 18, subtract 6", [("+", 24.0), ("+", 18.0), ("-", 6.0)]),
    ("subtract first: the total goes negative", [("-", 10.0), ("+", 4.0)]),
    ("subtract everything", [("+", 3.5), ("-", 3.5), ("-", 0.5)]),
    ("nothing yet", []),
]
TOTALS_OUT = []
for label, steps in TOTALS:
    t = F(0)
    seq = []
    for sg, v in steps:
        t += F(v) if sg == "+" else -F(v)
        seq.append(float(t))
    TOTALS_OUT.append((label, [(1 if sg == "+" else 0, v) for sg, v in steps], seq))


# ------------------------------------------------------------------------------------------------------------------ mass
def arc_geom(p, q, b):
    """centre, radius, start angle, sweep of the arc from p to q with bulge b (tan of a quarter of the sweep)"""
    sweep = 4.0 * math.atan(b)
    chord = math.hypot(q[0] - p[0], q[1] - p[1])
    r = chord / (2.0 * math.sin(abs(sweep) / 2.0))
    mx, my = (p[0] + q[0]) / 2.0, (p[1] + q[1]) / 2.0
    lx, ly = -(q[1] - p[1]) / chord, (q[0] - p[0]) / chord  # left of the chord
    dist = math.copysign(1.0, b) * r * math.cos(abs(sweep) / 2.0)
    cx, cy = mx + dist * lx, my + dist * ly
    return cx, cy, r, math.atan2(p[1] - cy, p[0] - cx), sweep


def simpson(f, n=4000):
    h = 1.0 / n
    acc = f(0.0) + f(1.0)
    for i in range(1, n):
        acc += (4 if i % 2 else 2) * f(i * h)
    return acc * h / 3.0


def loop_sums(loop):
    """Green's theorem sums of a loop of (x, y, bulge): area, ∫x dA, ∫y dA, ∫x² dA, ∫y² dA, ∫xy dA, perimeter; positive area"""
    n = len(loop)
    A = mx = my = xx = yy = xy = per = 0.0
    for i in range(n):
        x0, y0, b = loop[i]
        x1, y1, _ = loop[(i + 1) % n]
        chord = math.hypot(x1 - x0, y1 - y0)
        if chord == 0:
            continue
        if b == 0:
            def pt(u):
                return x0 + u * (x1 - x0), y0 + u * (y1 - y0), x1 - x0, y1 - y0
            per += chord
        else:
            cx, cy, r, a0, sw = arc_geom((x0, y0), (x1, y1), b)
            per += r * abs(sw)

            def pt(u, cx=cx, cy=cy, r=r, a0=a0, sw=sw):
                th = a0 + sw * u
                return cx + r * math.cos(th), cy + r * math.sin(th), -r * math.sin(th) * sw, r * math.cos(th) * sw
        A += simpson(lambda u: 0.5 * (pt(u)[0] * pt(u)[3] - pt(u)[1] * pt(u)[2]))
        mx += simpson(lambda u: 0.5 * pt(u)[0] ** 2 * pt(u)[3])
        my += simpson(lambda u: -0.5 * pt(u)[1] ** 2 * pt(u)[2])
        xx += simpson(lambda u: pt(u)[0] ** 3 * pt(u)[3] / 3.0)
        yy += simpson(lambda u: -pt(u)[1] ** 3 * pt(u)[2] / 3.0)
        xy += simpson(lambda u: 0.5 * pt(u)[0] ** 2 * pt(u)[1] * pt(u)[3])
    if A < 0:
        A, mx, my, xx, yy, xy = -A, -mx, -my, -xx, -yy, -xy
    return A, mx, my, xx, yy, xy, per


def poly_sums_exact(loop):
    """exact polygon sums (no arcs) from the vertex formulas; the vertices are exact rationals of the given doubles"""
    p = [(F(x), F(y)) for x, y, _ in loop]
    n = len(p)
    a2 = ix = iy = ixy = F(0)
    mx = my = F(0)
    per = 0.0
    for i in range(n):
        (x0, y0), (x1, y1) = p[i], p[(i + 1) % n]
        c = x0 * y1 - x1 * y0
        a2 += c
        mx += (x0 + x1) * c
        my += (y0 + y1) * c
        iy += (x0 * x0 + x0 * x1 + x1 * x1) * c
        ix += (y0 * y0 + y0 * y1 + y1 * y1) * c
        ixy += (x0 * y1 + 2 * x0 * y0 + 2 * x1 * y1 + x1 * y0) * c
        per += math.hypot(float(x1 - x0), float(y1 - y0))
    sg = 1 if a2 > 0 else -1
    return float(sg * a2 / 2), float(sg * mx / 6), float(sg * my / 6), float(sg * iy / 12), float(sg * ix / 12), float(sg * ixy / 24), per


def mass_from_sums(S):
    A, mx, my, xx, yy, xy, per = S  # xx = ∫x² dA, yy = ∫y² dA
    cx, cy = mx / A, my / A
    ix, iy, ixy = yy, xx, xy  # moment "about the X axis" is the integral of y²
    ixc, iyc, ixyc = ix - A * cy * cy, iy - A * cx * cx, ixy - A * cx * cy
    mid = 0.5 * (ixc + iyc)
    rad = math.sqrt(0.25 * (ixc - iyc) ** 2 + ixyc ** 2)
    return [A, per, cx, cy, ix, iy, ixy, math.sqrt(ix / A), math.sqrt(iy / A), ixc, iyc, ixyc, math.sqrt(ixc / A), math.sqrt(iyc / A), ixc + iyc, mid + rad, mid - rad]


def region_sums(outer, islands, exact):
    f = poly_sums_exact if exact else loop_sums
    o = f(outer)
    t = list(o)
    for h in islands:
        s2 = f(h)
        for i in range(6):
            t[i] -= s2[i]
        t[6] += s2[6]
    return t


def straight(pts):
    return [(x, y, 0.0) for x, y in pts]


def rot(pts, deg, ox=0.0, oy=0.0):
    c, sn = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [(ox + c * x - sn * y, oy + sn * x + c * y) for x, y in pts]


MASS = []  # (label, [loops], ok, values17, tol)
rect = [(0, 0), (10, 0), (10, 5), (0, 5)]
for label, outer, islands, exact, tol in [
    ("triangle 6 x 8 with its principal moments", straight([(0, 0), (6, 0), (0, 8)]), [], True, 1e-10),
    ("L shape of area 27", straight([(0, 0), (6, 0), (6, 3), (3, 3), (3, 6), (0, 6)]), [], True, 1e-10),
    ("rectangle 10 x 5 turned by 30 degrees: product of inertia, same principal moments", straight(rot(rect, 30)), [], True, 1e-10),
    ("rectangle 10 x 5 turned by 30 degrees, centre moved to (100,-40)", straight(rot(rect, 30, 100, -40)), [], True, 1e-9),
    ("concave arrow", straight([(0, 0), (4, 2), (8, 0), (4, 8)]), [], True, 1e-10),
    ("pentagon with fractional vertices, clockwise", straight(list(reversed([(0.5, 0.25), (3.75, 0.5), (4.5, 2.125), (2.0, 3.5), (-0.5, 2.0)]))), [], True, 1e-10),
    ("a repeated vertex with a bulge on the zero side changes nothing", [(0, 0, 0.0), (6, 0, 0.5), (6, 0, 0.0), (6, 4, 0.0), (0, 4, 0.0)], [], True, 1e-10),
    ("square with a square hole", straight([(0, 0), (10, 0), (10, 10), (0, 10)]), [straight([(2, 2), (4, 2), (4, 4), (2, 4)])], True, 1e-10),
    ("square with a hole and a second hole, holes clockwise", straight([(0, 0), (10, 0), (10, 10), (0, 10)]), [straight(list(reversed([(1, 1), (3, 1), (3, 5), (1, 5)]))), straight([(6, 6), (9, 6), (9, 9), (6, 9)])], True, 1e-10),
    ("full circle of radius 3 from two bulge-1 sides", [(-3, 0, 1.0), (3, 0, 1.0)], [], False, 1e-9),
    ("circle of radius 2 centred at (5,-3) by two bulge-1 sides", [(3, -3, 1.0), (7, -3, 1.0)], [], False, 1e-9),
    ("semicircle: bulge 1 and a straight diameter", [(-3, 0, 1.0), (3, 0, 0.0)], [], False, 1e-9),
    ("clockwise semicircle: bulge -1", [(3, 0, -1.0), (-3, 0, 0.0)], [], False, 1e-9),
    ("quarter disc: centre, two points and a bulge of tan(pi/8)", [(0, 0, 0.0), (4, 0, math.tan(math.pi / 8)), (0, 4, 0.0)], [], False, 1e-9),
    ("rectangle with a bulged side (minor arc)", [(0, 0, 0.0), (8, 0, 0.0), (8, 4, 0.5), (0, 4, 0.0)], [], False, 1e-9),
    ("rectangle with a notch: negative bulge", [(0, 0, 0.0), (8, 0, 0.0), (8, 4, -0.5), (0, 4, 0.0)], [], False, 1e-9),
    ("major arc: bulge 2.5 on a short chord", [(0, 0, 2.5), (2, 0, 0.0)], [], False, 1e-9),
    ("annulus: circle r 5 with an off-centre circular hole r 2", [(-5, 0, 1.0), (5, 0, 1.0)], [[(0.0, 0.0, 1.0), (4.0, 0.0, 1.0)]], False, 1e-9),
    ("small rectangle 0.5 x 0.25: area below one", straight([(0, 0), (0.5, 0), (0.5, 0.25), (0, 0.25)]), [], True, 1e-10),
    ("small circle of radius 0.3: area below one", [(-0.3, 0, 1.0), (0.3, 0, 1.0)], [], False, 1e-9),
]:
    S = region_sums(outer, islands, exact)
    MASS.append((label, [outer] + islands, True, mass_from_sums(S), tol))

# generator self-checks against textbook closed forms (the shapes above), so the numerical oracle is itself verified
c = MASS[9][3]  # circle r 3
assert abs(c[0] - math.pi * 9) < 1e-8 and abs(c[1] - 6 * math.pi) < 1e-8 and abs(c[9] - math.pi * 81 / 4) < 1e-6, c
sc = MASS[11][3]  # semicircle: A pi r²/2, centroid y 4r/(3 pi), Ix about the diameter pi r^4/8
assert abs(sc[0] - math.pi * 9 / 2) < 1e-8 and abs(sc[3] + 4 * 3 / (3 * math.pi)) < 1e-7 and abs(sc[4] - math.pi * 81 / 8) < 1e-5, sc
tri = MASS[0][3]
assert abs(tri[0] - 24) < 1e-12 and abs(tri[9] - 6 * 512 / 36) < 1e-9 and abs(tri[11] + 32) < 1e-9, tri
assert abs(MASS[2][3][15] - 10 * 5 ** 3 / 12 * 0 - max(10 * 125 / 12, 5 * 1000 / 12)) < 1e-9 and abs(MASS[2][3][16] - 10 * 125 / 12) < 1e-9

MASS_REFUSE = [
    ("no vertices", []),
    ("one vertex", [(0, 0, 0.0)]),
    ("two coincident vertices", [(1, 1, 0.0), (1, 1, 0.0)]),
    ("two vertices with a straight side: no area", [(0, 0, 0.0), (4, 0, 0.0)]),
    ("collinear vertices: no area", [(0, 0, 0.0), (1, 1, 0.0), (2, 2, 0.0)]),
]


# -------------------------------------------------------------------------------------------------------- offset of a polyline
def offset_open(pts, dist, side, gap):
    """returns None for a refusal, else [x,y,bulge]*n"""
    if len(pts) < 2 or not (dist >= 0) or side not in (1, -1) or gap not in (0, 1, 2):
        return None
    ns = len(pts) - 1
    dirs, a, b, ln = [], [], [], []
    for i in range(ns):
        dx, dy = pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]
        l = math.hypot(dx, dy)
        if l < 1e-12:
            return None
        ux, uy = dx / l, dy / l
        nx, ny = -uy * side * dist, ux * side * dist  # the normal on the chosen side, scaled
        dirs.append((ux, uy))
        ln.append(l)
        a.append((pts[i][0] + nx, pts[i][1] + ny))
        b.append((pts[i + 1][0] + nx, pts[i + 1][1] + ny))
    out = [(a[0][0], a[0][1], 0.0)]
    for j in range(1, ns):
        d0, d1 = dirs[j - 1], dirs[j]
        cross = d0[0] * d1[1] - d0[1] * d1[0]
        dot = d0[0] * d1[0] + d0[1] * d1[1]
        if abs(cross) < 1e-12:
            if dot < 0:
                return None
            out.append((b[j - 1][0], b[j - 1][1], 0.0))
            continue
        rx, ry = a[j][0] - a[j - 1][0], a[j][1] - a[j - 1][1]
        t = (rx * d1[1] - ry * d1[0]) / cross
        u = (rx * d0[1] - ry * d0[0]) / cross
        x = (a[j - 1][0] + t * d0[0], a[j - 1][1] + t * d0[1])
        if side * cross > 0:  # the inside of the turn: the offset pieces meet
            if t < -1e-9 or t > ln[j - 1] + 1e-9 or u < -1e-9 or u > ln[j] + 1e-9:
                return None
            out.append((x[0], x[1], 0.0))
        elif gap == 0:
            out.append((x[0], x[1], 0.0))
        elif gap == 1:
            turn = math.atan2(abs(cross), dot)
            bulge = math.copysign(math.tan(turn / 4.0), cross)
            out.append((b[j - 1][0], b[j - 1][1], bulge))
            out.append((a[j][0], a[j][1], 0.0))
            # sanity: the arc about the corner point has radius dist
            sweep = 4 * math.atan(bulge)
            chord = math.hypot(a[j][0] - b[j - 1][0], a[j][1] - b[j - 1][1])
            if dist > 0 and turn > 1e-3:
                assert abs(chord / (2 * math.sin(abs(sweep) / 2)) - dist) < 1e-9
        else:
            out.append((b[j - 1][0], b[j - 1][1], 0.0))
            out.append((a[j][0], a[j][1], 0.0))
    out.append((b[ns - 1][0], b[ns - 1][1], 0.0))
    return out


def second_leg_ratio(pts, side):
    """distance along the second offset piece per unit of offset distance for an inside corner (u is linear in the distance)"""
    r = offset_open_u(pts, side)
    return r


def offset_open_u(pts, side):
    d0 = (pts[1][0] - pts[0][0], pts[1][1] - pts[0][1])
    l0 = math.hypot(*d0)
    d0 = (d0[0] / l0, d0[1] / l0)
    d1 = (pts[2][0] - pts[1][0], pts[2][1] - pts[1][1])
    l1 = math.hypot(*d1)
    d1 = (d1[0] / l1, d1[1] / l1)
    cross = d0[0] * d1[1] - d0[1] * d1[0]
    a0 = (-d0[1] * side, d0[0] * side)
    a1 = (-d1[1] * side, d1[0] * side)
    rx = (pts[1][0] + a1[0]) - (pts[0][0] + a0[0])
    ry = (pts[1][1] + a1[1]) - (pts[0][1] + a0[1])
    return (rx * d0[1] - ry * d0[0]) / cross


OFFSET = []
Lp = [(0, 0), (10, 0), (10, 10)]  # left turn at the corner
Rp = [(0, 0), (10, 0), (10, -10)]  # right turn
Zp = [(0, 0), (10, 0), (10, 10), (20, 10)]
Sp = [(0, 0), (6, 0), (6, 8)]  # legs 6 and 8
C30 = (10 + 3 * math.cos(math.radians(30)), 3 * math.sin(math.radians(30)))
OBL = [(0, 0), (10, 0), C30]  # legs 10 and 3, a bend of 30 degrees
T345 = [(0, 0), (10, 0), (13, 4)]  # legs 10 and 5
OBL_K = offset_open_u(OBL, 1)
T345_K = offset_open_u(T345, 1)
for label, pts, dist, side, gap in [
    ("single segment, left by 2", [(0, 0), (10, 0)], 2, 1, 0),
    ("single segment, right by 2", [(0, 0), (10, 0)], 2, -1, 0),
    ("single oblique segment, left by 5", [(0, 0), (6, 8)], 5, 1, 0),
    ("distance 0 gives the polyline itself", Lp, 0, 1, 0),
    ("left turn, left side (inside): corner trimmed", Lp, 3, 1, 0),
    ("left turn, right side (outside), extended to the crossing", Lp, 3, -1, 0),
    ("left turn, right side, joined by an arc", Lp, 3, -1, 1),
    ("left turn, right side, joined by a chamfer line", Lp, 3, -1, 2),
    ("right turn, left side (outside), extended", Rp, 3, 1, 0),
    ("right turn, left side, arc: bulge is negative", Rp, 3, 1, 1),
    ("right turn, left side, chamfer", Rp, 3, 1, 2),
    ("right turn, right side (inside)", Rp, 3, -1, 0),
    ("S shaped polyline, left, extended", Zp, 2, 1, 0),
    ("S shaped polyline, left, arcs", Zp, 2, 1, 1),
    ("S shaped polyline, right, chamfers", Zp, 2, -1, 2),
    ("inside offset by exactly the shorter leg: zero-length piece accepted", Sp, 6, 1, 0),
    ("inside offset 5e-10 over the shorter leg: still accepted", Sp, 6 + 5e-10, 1, 0),
    ("inside offset 2e-9 over the shorter leg: refused", Sp, 6 + 2e-9, 1, 0),
    ("inside offset beyond both legs: refused", Sp, 9, 1, 0),
    ("outside offset may be as large as wanted", Sp, 40, -1, 0),
    ("obtuse turn, outside, arc: bulge = tan(turn/4)", [(0, 0), (10, 0), (15, 5)], 2, -1, 1),
    ("acute turn, outside, extended", [(0, 0), (10, 0), (0, 5)], 1, -1, 0),
    ("straight continuation through a vertex", [(0, 0), (5, 0), (10, 0)], 2, 1, 0),
    ("a bend of 1e-13 radians is treated as straight", [(0, 0), (10, 0), (20, 1e-12)], 2, 1, 0),
    ("obtuse left turn, inside offset 1", [(0, 0), (10, 0), (14, 3)], 1, 1, 0),
    ("acute left turn, inside offset 1", [(0, 0), (10, 0), (2, 6)], 1, 1, 0),
    ("obtuse left turn, inside offset 2.5", [(0, 0), (10, 0), (14, 3)], 2.5, 1, 0),
    ("acute left turn, inside offset 2.5", [(0, 0), (10, 0), (2, 6)], 2.5, 1, 0),
    ("obtuse left turn, inside offset 4", [(0, 0), (10, 0), (14, 3)], 4, 1, 0),
    ("acute left turn, inside offset 4", [(0, 0), (10, 0), (2, 6)], 4, 1, 0),
    ("obtuse left turn, inside offset 6", [(0, 0), (10, 0), (14, 3)], 6, 1, 0),
    ("acute left turn, inside offset 6", [(0, 0), (10, 0), (2, 6)], 6, 1, 0),
    ("obtuse left turn, inside offset 9", [(0, 0), (10, 0), (14, 3)], 9, 1, 0),
    ("acute left turn, inside offset 9", [(0, 0), (10, 0), (2, 6)], 9, 1, 0),
    ("obtuse left turn, inside offset 12", [(0, 0), (10, 0), (14, 3)], 12, 1, 0),
    ("acute left turn, inside offset 12", [(0, 0), (10, 0), (2, 6)], 12, 1, 0),
    ("oblique inside corner, legs 10 and 3 at 30 degrees: well inside", OBL, 1, 1, 0),
    ("oblique inside corner: the second leg just inside the limit (+5e-10) is accepted", OBL, (3 + 5e-10) / OBL_K, 1, 0),
    ("oblique inside corner: the second leg just past the limit (+2e-9) is refused", OBL, (3 + 2e-9) / OBL_K, 1, 0),
    ("oblique inside corner: the second leg 1e-9 under the limit is accepted", OBL, (3 - 1e-9) / OBL_K, 1, 0),
    ("3-4-5 corner, legs 10 and 5: second leg +5e-10 accepted", T345, (5 + 5e-10) / T345_K, 1, 0),
    ("3-4-5 corner: second leg +2e-9 refused", T345, (5 + 2e-9) / T345_K, 1, 0),
    ("3-4-5 corner: second leg 0.5 under the limit accepted", T345, (5 - 0.5) / T345_K, 1, 0),
    ("a straight continuation followed by a turn keeps the later vertices", [(0, 0), (5, 0), (10, 0), (10, 10)], 2, 1, 0),
    ("a straight continuation followed by an outside turn with a chamfer", [(0, 0), (5, 0), (10, 0), (10, 10)], 2, -1, 2),
    ("inside offset beyond the second leg only (legs 10 and 4, distance 5): refused", [(0, 0), (10, 0), (10, 4)], 5, 1, 0),
    ("inside offset equal to the second leg (distance 4)", [(0, 0), (10, 0), (10, 4)], 4, 1, 0),
    ("inside offset 5e-10 over the second leg", [(0, 0), (10, 0), (10, 4)], 4 + 5e-10, 1, 0),
    ("inside offset 2e-9 over the second leg: refused", [(0, 0), (10, 0), (10, 4)], 4 + 2e-9, 1, 0),
    ("a bend of 5e-11 on the outside (right side) with arcs keeps a real corner", [(0, 0), (10, 0), (20, 5e-10)], 1, -1, 1),
    ("a bend of 5e-11 on the outside with a chamfer keeps a real corner", [(0, 0), (10, 0), (20, 5e-10)], 1, -1, 2),
    ("a bend of 5e-10 on the outside with arcs keeps a real corner", [(0, 0), (10, 0), (20, 5e-9)], 3, -1, 1),
    ("a bend of 1e-13 on the outside with arcs is straight", [(0, 0), (10, 0), (20, 1e-12)], 3, -1, 1),
    ("a reversal is refused", [(0, 0), (10, 0), (0, 0)], 1, 1, 0),
    ("a diagonal reversal is refused", [(0, 0), (6, 8), (0, 0)], 1, 1, 0),
    ("a diagonal straight continuation", [(0, 0), (6, 8), (12, 16)], 2, 1, 0),
    ("a piece of 5e-10 is long enough", [(0, 0), (5e-10, 0), (10, 0)], 1, 1, 0),
    ("a piece of exactly 1e-12 is long enough", [(0, 0), (1e-12, 0), (10, 0)], 1, 1, 0),
    ("a piece of 0.9e-12 is refused", [(0, 0), (0.9e-12, 0), (10, 0)], 1, 1, 0),
    ("a zero-length piece is refused", [(0, 0), (0, 0), (5, 5)], 1, 1, 0),
    ("one point is refused", [(0, 0)], 1, 1, 0),
    ("negative distance is refused", Lp, -1, 1, 0),
    ("side 0 is refused", Lp, 1, 0, 0),
    ("side 2 is refused", Lp, 1, 2, 0),
    ("gap type 3 is refused", Lp, 1, 1, 3),
    ("gap type -1 is refused", Lp, 1, 1, -1),
]:
    res = offset_open(pts, dist, side, gap)
    OFFSET.append((label, pts_flat(pts), dist, side, gap, res is not None, pts_flat(res) if res else []))


def nearest(pts, q):
    if len(pts) < 2:
        return None
    best, side = None, 0
    for i in range(len(pts) - 1):
        (ax_, ay_), (bx_, by_) = pts[i], pts[i + 1]
        dx, dy = bx_ - ax_, by_ - ay_
        l2 = dx * dx + dy * dy
        t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((q[0] - ax_) * dx + (q[1] - ay_) * dy) / l2))
        d = math.hypot(q[0] - (ax_ + t * dx), q[1] - (ay_ + t * dy))
        if best is None or d < best:
            best = d
            cr = dx * (q[1] - ay_) - dy * (q[0] - ax_)
            side = 1 if cr > 1e-12 else (-1 if cr < -1e-12 else 0)
    return best, side


NEAR = []
for label, pts, q in [
    ("left of a single segment", [(0, 0), (10, 0)], (4, 3)),
    ("right of a single segment", [(0, 0), (10, 0)], (4, -3)),
    ("on the line of the segment", [(0, 0), (10, 0)], (4, 0)),
    ("beyond the end: nearest is the end point, side from the line", [(0, 0), (10, 0)], (13, 4)),
    ("beyond the start on the line: distance only, side 0", [(0, 0), (10, 0)], (-2, 0)),
    ("second piece is nearer", [(0, 0), (10, 0), (10, 10)], (12, 6)),
    ("inside the corner, equally near both pieces: the first piece decides", [(0, 0), (10, 0), (10, 10)], (8, 2)),
    ("outside the corner, equally near both ends: the first piece decides", [(0, 0), (10, 0), (10, 10)], (13, -3)),
    ("a zero-length piece", [(0, 0), (0, 0), (4, 0)], (2, 3)),
    ("one point: refused", [(0, 0)], (1, 1)),
    ("equally near the end of the first piece and the start of the second, on opposite sides: the first decides", [(0, 0), (10, 0), (2, 6)], (12, 1)),
    ("far beyond the end of a 3-4-5 piece: the side comes from its line (cross product -4)", [(0, 0), (8, 6)], (10, 7)),
    ("beyond the end of a piece away from the origin (cross product -4)", [(2, 2), (10, 8)], (12, 9)),
    ("a short piece of length 0.5, query above its middle", [(0, 0), (0.5, 0)], (0.25, 2)),
    ("a short oblique piece of length 0.5", [(1, 1), (1.3, 1.4)], (1.4, 1.1)),
    ("a through point 5e-11 above a piece of length 10 (cross product 5e-10) is on the left", [(0, 0), (10, 0)], (5, 5e-11)),
    ("a through point 5e-14 above a piece of length 10 (cross product 5e-13) is on its line", [(0, 0), (10, 0)], (5, 5e-14)),
    ("a through point 5e-11 below a piece of length 10 (cross product -5e-10) is on the right", [(0, 0), (10, 0)], (5, -5e-11)),
    ("a through point 2e-10 below a piece of length 10 (cross product -2e-9) is on the right", [(0, 0), (10, 0)], (5, -2e-10)),
    ("a through point 5e-14 below a piece of length 10 (cross product -5e-13) is on its line", [(0, 0), (10, 0)], (5, -5e-14)),
    ("upward piece away from the origin, query to its left", [(2, 3), (2, 13)], (-1, 8)),
    ("upward piece away from the origin, query to its right", [(2, 3), (2, 13)], (6, 8)),
    ("downward piece away from the origin, query to its left", [(-4, 9), (-4, -1)], (-9, 4)),
    ("oblique piece away from the origin", [(5, -2), (11, 6)], (3, 4)),
]:
    r = nearest(pts, q)
    NEAR.append((label, pts_flat(pts), q[0], q[1], r is not None, r[0] if r else 0.0, r[1] if r else 0))


# ---------------------------------------------------------------------------------------------------------------- selection
def cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def on_seg(p, a, b):
    return cross(a, b, p) == 0 and min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])


def segs_meet(a, b, c, d):
    d1, d2, d3, d4 = cross(a, b, c), cross(a, b, d), cross(c, d, a), cross(c, d, b)
    if ((d1 > 0 > d2) or (d1 < 0 < d2)) and ((d3 > 0 > d4) or (d3 < 0 < d4)):
        return True
    return on_seg(c, a, b) or on_seg(d, a, b) or on_seg(a, c, d) or on_seg(b, c, d)


def pt_in_poly(p, poly):
    n = len(poly)
    for i in range(n):
        if on_seg(p, poly[i], poly[(i + 1) % n]):
            return True
    inside = False  # even-odd rule: a ray towards +x crosses an odd number of edges
    for i in range(n):
        a, b = poly[i], poly[(i + 1) % n]
        if (a[1] > p[1]) != (b[1] > p[1]):
            xi = F(a[0]) + (F(p[1]) - F(a[1])) * (F(b[0]) - F(a[0])) / (F(b[1]) - F(a[1]))
            if F(p[0]) < xi:
                inside = not inside
    return inside


def seg_params(a, b, c, d):
    """parameters t in [0,1] on a-b where it meets the closed segment c-d (endpoint of overlap when collinear)"""
    ts = []
    r = (b[0] - a[0], b[1] - a[1])
    sv = (d[0] - c[0], d[1] - c[1])
    den = r[0] * sv[1] - r[1] * sv[0]
    if den != 0:
        t = F((c[0] - a[0]) * sv[1] - (c[1] - a[1]) * sv[0]) / den
        u = F((c[0] - a[0]) * r[1] - (c[1] - a[1]) * r[0]) / den
        if 0 <= t <= 1 and 0 <= u <= 1:
            ts.append(t)
    elif cross(a, b, c) == 0:
        l2 = r[0] ** 2 + r[1] ** 2
        if l2 > 0:
            for q in (c, d):
                t = F((q[0] - a[0]) * r[0] + (q[1] - a[1]) * r[1], l2)
                if 0 <= t <= 1:
                    ts.append(t)
    return ts


def seg_inside_poly(a, b, poly):
    """the closed segment lies in the closed polygon: split at every meeting with the boundary, test each piece's midpoint"""
    ts = {F(0), F(1)}
    for i in range(len(poly)):
        ts.update(seg_params(a, b, poly[i], poly[(i + 1) % len(poly)]))
    ts = sorted(ts)
    for t0, t1 in zip(ts, ts[1:]):
        m = (t0 + t1) / 2
        if not pt_in_poly((a[0] + m * (b[0] - a[0]), a[1] + m * (b[1] - a[1])), poly):
            return False
    return pt_in_poly(a, poly) and pt_in_poly(b, poly)


def seg_dist2(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    l2 = dx * dx + dy * dy
    t = F(0) if l2 == 0 else max(F(0), min(F(1), F((p[0] - a[0]) * dx + (p[1] - a[1]) * dy, l2)))
    qx, qy = a[0] + t * dx, a[1] + t * dy
    return (p[0] - qx) ** 2 + (p[1] - qy) ** 2


def circle_meets_seg(c, r, a, b):
    mn = seg_dist2(c, a, b)
    mx = max((c[0] - a[0]) ** 2 + (c[1] - a[1]) ** 2, (c[0] - b[0]) ** 2 + (c[1] - b[1]) ** 2)
    return mn <= r * r <= mx


def obj_in_poly(o, poly):
    k = o[0]
    if k == "P":
        return pt_in_poly(o[1], poly)
    if k == "L":
        return seg_inside_poly(o[1], o[2], poly)
    c, r = o[1], o[2]
    if not pt_in_poly(c, poly):
        return False
    return all(seg_dist2(c, poly[i], poly[(i + 1) % len(poly)]) >= r * r for i in range(len(poly)))


def obj_meets_chain(o, chain, closed):
    n = len(chain)
    segs = [(chain[i], chain[(i + 1) % n]) for i in range(n if closed else n - 1)]
    k = o[0]
    if n == 1:
        return k == "P" and o[1] == chain[0]
    for a, b in segs:
        if k == "P" and on_seg(o[1], a, b):
            return True
        if k == "L" and segs_meet(o[1], o[2], a, b):
            return True
        if k == "C" and circle_meets_seg(o[1], o[2], a, b):
            return True
    return False


def sel_window(objs, poly):
    return [i + 1 for i, o in enumerate(objs) if obj_in_poly(o, poly)]


def sel_cross(objs, poly):
    return [i + 1 for i, o in enumerate(objs) if obj_in_poly(o, poly) or obj_meets_chain(o, poly, True)]


def sel_fence(objs, chain):
    return [i + 1 for i, o in enumerate(objs) if obj_meets_chain(o, chain, False)]


SCENE = [
    ("L", (2, 2), (6, 2)), ("L", (8, 1), (8, 7)), ("L", (1, 8), (5, 12)), ("L", (11, 3), (15, 3)), ("L", (3, 14), (9, 14)),
    ("L", (12, 8), (18, 14)), ("L", (4, 4), (4, 4)),
    ("C", (5, 5), 2), ("C", (14, 12), 3), ("C", (10, 10), 1), ("C", (3, 17), 2),
    ("P", (6, 6)), ("P", (14, 3)), ("P", (0, 0)), ("P", (10, 5)),
    ("L", (1, 8), (9, 8)), ("C", (1, 5), 2), ("L", (1, 4), (9, 4)), ("L", (2, 7), (8, 7)),
    ("L", (1, 8), (18, 8)), ("L", (18, 8), (1, 8)), ("L", (1, 8), (7, 8)), ("L", (7, 8), (1, 8)), ("L", (1, 7), (18, 7)),
]
WIDE = [(0, 0), (20, 0), (20, 10), (17, 10), (17, 3), (13, 3), (13, 10), (0, 10)]  # a wide left arm, a notch 13..17
WIDE2 = [(0, 0), (20, 0), (20, 10), (17, 10), (17, 7), (17, 5), (13, 5), (13, 7), (13, 10), (0, 10)]  # the notch walls have corners on y = 7
UNOTCH = [(0, 0), (10, 0), (10, 10), (7, 10), (7, 3), (3, 3), (3, 10), (0, 10)]
NOTCH = [(0, 0), (10, 0), (10, 10), (6, 10), (6, 7), (6, 5), (4, 5), (4, 7), (4, 10), (0, 10)]
SEL = []  # (label, kind 0 window / 1 crossing / 2 fence, pts, ids)
hand = [
    ("window over the lower left block", 0, [(0, 0), (9, 0), (9, 8), (0, 8)]),
    ("crossing over the lower left block", 1, [(0, 0), (9, 0), (9, 8), (0, 8)]),
    ("window triangle that cuts the circle", 0, [(0, 0), (12, 0), (0, 12)]),
    ("crossing triangle that cuts the circle", 1, [(0, 0), (12, 0), (0, 12)]),
    ("window on a tangent: the circle r 2 at (5,5) fits a square 3..7 exactly", 0, [(3, 3), (7, 3), (7, 7), (3, 7)]),
    ("window 3.. 6.999: the circle no longer fits", 0, [(3, 3), (7, 3), (7, 6), (3, 6)]),
    ("crossing: the square touches the circle from outside at x = 7", 1, [(7, 4), (9, 4), (9, 6), (7, 6)]),
    ("crossing: a square wholly inside the circle misses the curve", 1, [(4, 4), (6, 4), (6, 6), (4, 6)]),
    ("window concave L polygon holding the segment (2,2)-(6,2)", 0, [(0, 0), (8, 0), (8, 3), (3, 3), (3, 9), (0, 9)]),
    ("crossing concave L polygon", 1, [(0, 0), (8, 0), (8, 3), (3, 3), (3, 9), (0, 9)]),
    ("window concave arrow: the segment across the notch is not inside", 0, [(0, 0), (10, 0), (10, 10), (5, 3), (0, 10)]),
    ("crossing concave arrow", 1, [(0, 0), (10, 0), (10, 10), (5, 3), (0, 10)]),
    ("fence along the bottom", 2, [(0, 2), (20, 2)]),
    ("fence stepping through the circles", 2, [(0, 5), (7, 5), (10, 9), (14, 9)]),
    ("fence ending on a point object", 2, [(0, 0), (3, 3), (6, 6)]),
    ("fence entirely inside a circle: curve not touched", 2, [(4, 5), (6, 5)]),
    ("fence tangent to a circle from outside", 2, [(7, 0), (7, 10)]),
    ("fence along the line of a segment but beyond it", 2, [(9, 2), (12, 2)]),
    ("fence of one point on a point object", 2, [(6, 6)]),
    ("fence of one point off every point object", 2, [(6, 7)]),
    ("fence over an overlapping collinear piece", 2, [(0, 3), (3, 3), (5, 3)]),
    ("window on a U shaped polygon: the line across the notch leaves it and is not inside", 0, [(0, 0), (10, 0), (10, 10), (7, 10), (7, 3), (3, 3), (3, 10), (0, 10)]),
    ("crossing on the U shaped polygon", 1, [(0, 0), (10, 0), (10, 10), (7, 10), (7, 3), (3, 3), (3, 10), (0, 10)]),
    ("window on a square whose closing side cuts the circle (1,5) r 2", 0, [(0, 0), (10, 0), (10, 10), (0, 10)]),
    ("window on the same square listed from another corner", 0, [(10, 10), (0, 10), (0, 0), (10, 0)]),
    ("window on a polygon with a reflex vertex touching the line (1,4)-(9,4) from below", 0, [(0, 0), (5, 4), (10, 0), (10, 10), (0, 10)]),
    ("crossing on the same polygon", 1, [(0, 0), (5, 4), (10, 0), (10, 10), (0, 10)]),
    ("window on a notched polygon: the line (2,7)-(8,7) runs through corners of the notch walls and across the notch", 0, NOTCH),
    ("crossing on the notched polygon", 1, NOTCH),
    ("window on the notched polygon, list started at the 4th vertex", 0, NOTCH[3:] + NOTCH[:3]),
    ("window on the notched polygon, list started at the 6th vertex", 0, NOTCH[5:] + NOTCH[:5]),
    ("window on the notched polygon, list started at the last vertex", 0, NOTCH[-1:] + NOTCH[:-1]),
    ("window on the notched polygon, reversed list", 0, NOTCH[::-1]),
    ("window on the notched polygon, reversed and rotated list", 0, NOTCH[::-1][4:] + NOTCH[::-1][:4]),
    ("crossing on the notched polygon, reversed list", 1, NOTCH[::-1]),
    ("window on the wide-armed polygon: the line (1,8)-(18,8) crosses the notch but its middle is inside", 0, WIDE),
    ("window on the wide-armed polygon, reversed list", 0, WIDE[::-1]),
    ("window on the wide-armed polygon, list from the 5th corner", 0, WIDE[4:] + WIDE[:4]),
    ("crossing on the wide-armed polygon", 1, WIDE),
    ("window on the wide polygon with corners on the line y = 7: through the notch walls' corners", 0, WIDE2),
    ("window on the wide polygon with corners on y = 7, reversed", 0, WIDE2[::-1]),
    ("window on the wide polygon with corners on y = 7, from the 6th corner", 0, WIDE2[5:] + WIDE2[:5]),
    ("window on the U polygon: lines ending on the far wall of the notch", 0, UNOTCH),
    ("window on the U polygon reversed", 0, UNOTCH[::-1]),
    ("window on the notch polygon with no corners on the line (the lower half)", 0, [(0, 0), (10, 0), (10, 4), (0, 4)]),
    ("crossing on a square whose closing side cuts the circle", 1, [(0, 0), (10, 0), (10, 10), (0, 10)]),
]
for label, kind, pts in hand:
    objs = SCENE
    ids = sel_window(objs, pts) if kind == 0 else (sel_cross(objs, pts) if kind == 1 else sel_fence(objs, pts))
    SEL.append((label, kind, pts_flat(pts), ids))
rnd = random.Random(2812)
for i in range(60):
    kind = rnd.choice([0, 1, 2])
    if kind == 2:
        pts = [(rnd.randint(0, 20), rnd.randint(0, 20)) for _ in range(rnd.randint(2, 4))]
        ids = sel_fence(SCENE, pts)
        label = "random fence %d" % i
    else:
        x0, y0 = rnd.randint(0, 14), rnd.randint(0, 14)
        w, h = rnd.randint(1, 8), rnd.randint(1, 8)
        shape = rnd.choice(["rect", "tri"])
        pts = [(x0, y0), (x0 + w, y0), (x0 + w, y0 + h), (x0, y0 + h)] if shape == "rect" else [(x0, y0), (x0 + w, y0), (x0, y0 + h)]
        ids = sel_window(SCENE, pts) if kind == 0 else sel_cross(SCENE, pts)
        label = "random %s %s %d" % ("window" if kind == 0 else "crossing", shape, i)
    SEL.append((label, kind, pts_flat(pts), ids))


def star_polygon(rnd):
    cx, cy = rnd.randint(3, 7), rnd.randint(3, 7)
    pts, angs = [], set()
    for _ in range(40):
        x, y = rnd.randint(0, 10), rnd.randint(0, 10)
        if (x, y) == (cx, cy):
            continue
        a = math.atan2(y - cy, x - cx)
        key = (F(x - cx) / (abs(x - cx) + abs(y - cy)), F(y - cy) / (abs(x - cx) + abs(y - cy)))  # same direction from the centre
        if key in angs:
            continue
        angs.add(key)
        pts.append((a, x, y))
        if len(pts) >= rnd.randint(5, 9):
            break
    pts.sort()
    poly = [(x, y) for _, x, y in pts]
    if len(poly) < 4:
        return None
    # no three consecutive corners on one line (a straight corner is legal but keep the table about real shapes), centre strictly inside
    if not pt_in_poly((cx, cy), poly) or any(on_seg((cx, cy), poly[i], poly[(i + 1) % len(poly)]) for i in range(len(poly))):
        return None
    return poly


def lines_for(rnd, poly):
    out = []
    n = len(poly)
    for _ in range(14):
        k = rnd.choice(["any", "edge", "chord", "ext"])
        if k == "any":
            a, b = (rnd.randint(0, 10), rnd.randint(0, 10)), (rnd.randint(0, 10), rnd.randint(0, 10))
        elif k == "edge":  # part of an edge, or along it
            i = rnd.randrange(n)
            c, d = poly[i], poly[(i + 1) % n]
            f0, f1 = sorted((F(rnd.randint(0, 4), 4), F(rnd.randint(0, 4), 4)))
            a = (c[0] + f0 * (d[0] - c[0]), c[1] + f0 * (d[1] - c[1]))
            b = (c[0] + f1 * (d[0] - c[0]), c[1] + f1 * (d[1] - c[1]))
        elif k == "chord":  # between two corners
            a, b = poly[rnd.randrange(n)], poly[rnd.randrange(n)]
        else:  # an edge's line, running past its ends
            i = rnd.randrange(n)
            c, d = poly[i], poly[(i + 1) % n]
            f0, f1 = rnd.randint(-2, 1), rnd.randint(2, 3)
            a = (c[0] + f0 * (d[0] - c[0]), c[1] + f0 * (d[1] - c[1]))
            b = (c[0] + f1 * (d[0] - c[0]), c[1] + f1 * (d[1] - c[1]))
        if a == b:
            continue
        out.append(((float(a[0]), float(a[1])), (float(b[0]), float(b[1])), a, b))
    return out


SEGIN = []  # (label, poly flat, lines flat, ids)
for _lab, _pl, _ln in [("short lines through the notch walls' corners (scaled by 0.05, so the line is shorter than one unit)", WIDE2, [((1, 7), (18, 7)), ((1, 8), (18, 8)), ((1, 5), (19, 5)), ((0, 5), (20, 5))])]:
    for _rev in (0, 1):
        _p = [(0.05 * x, 0.05 * y) for x, y in (_pl[::-1] if _rev else _pl)]
        _l = [((0.05 * a[0], 0.05 * a[1]), (0.05 * b[0], 0.05 * b[1])) for a, b in _ln]
        _ids = [i + 1 for i, (a, b) in enumerate(_l) if seg_inside_poly((F(a[0]), F(a[1])), (F(b[0]), F(b[1])), [(F(x), F(y)) for x, y in _p])]
        SEGIN.append((_lab + (", reversed" if _rev else ""), pts_flat(_p), [c for a, b in _l for c in (a[0], a[1], b[0], b[1])], _ids))
_rnd = random.Random(4412)
while len(SEGIN) < 90:
    poly = star_polygon(_rnd)
    if poly is None:
        continue
    for variant in range(2):
        pl = poly[::-1] if variant else poly
        rot = _rnd.randrange(len(pl))
        pl = pl[rot:] + pl[:rot]
        ls = lines_for(_rnd, poly)
        ids = [i + 1 for i, (_, _, a, b) in enumerate(ls) if seg_inside_poly((F(a[0]), F(a[1])), (F(b[0]), F(b[1])), [(F(x), F(y)) for x, y in pl])]
        SEGIN.append(("random concave polygon %d, %d corners%s, %d lines" % (len(SEGIN), len(pl), ", reversed" if variant else "", len(ls)), pts_flat(pl),
                      [c for l in ls for c in (l[0][0], l[0][1], l[1][0], l[1][1])], ids))


HAND_SEGIN = [
    ("off-centre notch: the line (0,4)-(7,2) crosses the notch walls away from its middle", [(8, 0), (4, 0), (0, 0), (0, 8), (3, 8), (3, 3), (5, 3), (5, 8), (8, 8)], [((0, 4), (7, 2)), ((0, 1), (7, 1)), ((0, 7), (8, 7)), ((1, 6), (7, 4))]),
    ("a six-corner star: the line (4,4)-(7,2)", [(3, 2), (7, 7), (7, 5), (8, 1), (2, 5), (5, 4)], [((4, 4), (7, 2)), ((5, 4), (7, 6)), ((3, 2), (8, 1))]),
    ("an eight-corner shape: the line (5,3)-(8,6) along the boundary", [(8, 8), (4, 4), (4, 1), (5, 3), (8, 6), (4, 3), (0, 6), (5, 2)], [((5, 3), (8, 6)), ((4, 4), (4, 1)), ((0, 6), (8, 8))]),
    ("zero-length lines on a corner, on an edge, inside and outside: (11,1)", [(9, 8), (6, 13), (3, 7), (7, 3), (11, 1)], [((11, 1), (11, 1)), ((6, 13), (6, 13)), ((7, 7), (7, 7)), ((1, 1), (1, 1)), ((5, 5), (5, 5))]),
    ("zero-length lines on the corners of a triangle: (7,5)", [(7, 5), (2, 8), (1, 5)], [((7, 5), (7, 5)), ((2, 8), (2, 8)), ((4.5, 6.5), (4.5, 6.5)), ((0, 0), (0, 0))]),
    ("zero-length lines at the notch corners of the notched polygon", NOTCH, [((6, 7), (6, 7)), ((4, 7), (4, 7)), ((5, 5), (5, 5)), ((5, 7), (5, 7)), ((2, 2), (2, 2))]),
    ("lines leaving the wide-armed polygon through the notch away from their middles", WIDE, [((1, 8), (18, 8)), ((5, 9), (19, 9)), ((12, 9), (18, 9)), ((2, 2), (19, 8)), ((14, 9), (19, 9)), ((0, 9), (19, 4)), ((1, 8), (14, 8)), ((16, 8), (19, 8))]),
    ("lines leaving the U polygon through the notch", UNOTCH, [((1, 8), (9, 8)), ((1, 5), (9, 7)), ((2, 9), (8, 1)), ((0.5, 8), (7, 8)), ((1, 3), (9, 3.5))]),
]
for _lab, _pl, _ln in HAND_SEGIN:
    for _var in range(3):
        _p = list(_pl) if _var == 0 else (_pl[::-1] if _var == 1 else _pl[3:] + _pl[:3])
        _ids = [i + 1 for i, (a, b) in enumerate(_ln) if seg_inside_poly((F(a[0]), F(a[1])), (F(b[0]), F(b[1])), [(F(x), F(y)) for x, y in _p])]
        SEGIN.append((_lab + [", as listed", ", reversed", ", from the 4th corner"][_var], pts_flat(_p), [float(c) for a, b in _ln for c in (a[0], a[1], b[0], b[1])], _ids))


# -------------------------------------------------------------------------------------------------------------- linetype
def lt_layout(pattern, length, scale):
    """returns None for a refusal, else [[from, to, dot]]"""
    if not pattern or not (scale > 0) or not (length > 0):
        return None
    if not (pattern[0] > 0) or not any(e < 0 for e in pattern):
        return None
    p = [F(e) * F(scale) for e in pattern]
    d0 = p[0]
    period = sum(abs(e) for e in p)
    L = F(length)
    if L < d0 + period:
        return [[0.0, float(L), 0]]
    n = int((L - d0) // period)
    if (L - d0) / period - n > 1 - F(1, 10 ** 9):
        n += 1
    pieces = []
    pos = F(0)
    for _ in range(n):
        for e in p:
            if e > 0:
                if pieces and pieces[-1][2] == 0 and pieces[-1][1] == pos:
                    pieces[-1][1] = pos + e
                else:
                    pieces.append([pos, pos + e, 0])
            elif e == 0:
                pieces.append([pos, pos, 1])
            pos += abs(e)
    a = L - d0
    if pieces and pieces[-1][2] == 0 and pieces[-1][1] == a:
        pieces[-1][1] = L
    else:
        pieces.append([a, L, 0])
    return [[float(x), float(y), z] for x, y, z in pieces]


LT = []
for label, pat, length, scale in [
    ("dash 4 space 2, line 20, factor 1: two repeats, a closing dash", [4, -2], 20, 1),
    ("the same, factor 0.5: shorter pattern, more repeats", [4, -2], 20, 0.5),
    ("the same, factor 0.25: still more repeats", [4, -2], 20, 0.25),
    ("the same, factor 2: fewer repeats", [4, -2], 20, 2),
    ("the same, factor 3: a repeat and a closing dash do not fit (12 + 12)", [4, -2], 20, 3),
    ("line exactly one repeat plus closing dash long (10)", [4, -2], 10, 1),
    ("line just shorter than a repeat plus the closing dash: one dash", [4, -2], 9.5, 1),
    ("dash dot space with a dot", [3, 0, -2], 20, 1),
    ("dash dot space with a dot, factor 0.5", [3, 0, -2], 20, 0.5),
    ("pattern ending in a dash joins the next repeat: dash 2 space 1 dash 1", [2, -1, 1], 20, 1),
    ("the same with factor 0.5", [2, -1, 1], 20, 0.5),
    ("leftover widens the last space: line 21", [4, -2], 21, 1),
    ("line of length 5 smaller than the pattern at factor 4: a single dash", [4, -2], 5, 4),
    ("default factor of 1 given explicitly gives the same", [5, -3, 1, -3], 40, 1),
    ("long line with a small factor", [5, -3, 1, -3], 40, 0.125),
    ("a whole repeat short by 5e-10 of a unit is still counted (tolerance 1e-9 of a repeat)", [4, -2], 16 - 3e-9, 1),
    ("a whole repeat short by 5e-7 of a repeat is not counted", [4, -2], 16 - 3e-6, 1),
    ("a whole repeat long by 5e-10 is counted", [4, -2], 16 + 3e-9, 1),
    ("a line 5e-10 short of one repeat and a closing dash is one dash", [4, -2], 10 - 5e-10, 1),
    ("a line shorter than one unit is laid out", [0.1, -0.1], 0.5, 1),
    ("a first dash shorter than one unit is a dash", [0.5, -0.5], 3, 1),
    ("a first element of 0 (a dot) is refused", [0, -2], 20, 1),
    ("factor 0 is refused", [4, -2], 20, 0),
    ("negative factor is refused", [4, -2], 20, -1),
    ("zero length is refused", [4, -2], 0, 1),
    ("a pattern that starts with a space is refused", [-2, 4], 20, 1),
    ("a pattern with no space is refused", [4, 2], 20, 1),
    ("an empty pattern is refused", [], 20, 1),
    ("a dash and a dot with no space is refused", [3, 0], 20, 1),
    ("a gap of 5e-10 between dashes keeps them apart", [4, -5e-10, 2, -1], 20, 1),
]:
    res = lt_layout(pat, length, scale)
    LT.append((label, pat, length, scale, res is not None, [v for pc in (res or []) for v in pc]))


def point_at(poly, cum, d):
    for i in range(1, len(poly)):
        if d <= cum[i] or i == len(poly) - 1:
            l = cum[i] - cum[i - 1]
            t = F(d - cum[i - 1]) / l if l else F(0)
            return (float(poly[i - 1][0] + t * (poly[i][0] - poly[i - 1][0])), float(poly[i - 1][1] + t * (poly[i][1] - poly[i - 1][1])))


LTP = []  # (label, pattern, poly, scale, ok, pieces [(dot, [x,y]...)])
for label, pat, poly, scale in [
    ("dashes run over the corner of an L of length 20", [4, -2], [(0, 0), (10, 0), (10, 10)], 1),
    ("a dash that ends exactly on the corner does not list it twice", [5, -5], [(0, 0), (10, 0), (10, 10)], 1),
    ("factor 0.5 on a three-piece polyline", [4, -2], [(0, 0), (6, 0), (6, 8), (0, 8)], 0.5),
    ("a dot is one point", [3, 0, -2], [(0, 0), (12, 0), (12, 5)], 1),
    ("a dash that ends 5e-10 past a corner lists the corner", [10.0000000005, -3], [(0, 0), (10, 0), (10, 10)], 1),
    ("a dash that starts 5e-10 before a corner lists the corner", [5, -4.9999999995, 3, -2], [(0, 0), (10, 0), (10, 10)], 1),
    ("a straight polyline of two points, factor 0.5", [4, -2], [(0, 0), (10, 0)], 0.5),
    ("a repeated first vertex gives a piece of no length", [4, -2], [(0, 0), (0, 0), (10, 0)], 1),
    ("a polyline of one point: nothing", [4, -2], [(0, 0)], 1),
    ("a polyline of no length: nothing", [4, -2], [(1, 1), (1, 1)], 1),
    ("a refused factor: nothing", [4, -2], [(0, 0), (10, 0)], 0),
]:
    cum = [F(0)]
    for i in range(1, len(poly)):
        dx, dy = poly[i][0] - poly[i - 1][0], poly[i][1] - poly[i - 1][1]
        l = math.isqrt(dx * dx + dy * dy)
        assert l * l == dx * dx + dy * dy
        cum.append(cum[-1] + l)
    res = lt_layout(pat, float(cum[-1]), scale) if len(poly) >= 2 else None
    pieces = []
    if res is not None:
        for pc in res:
            a, b, dot = F(pc[0]), F(pc[1]), pc[2]
            pts = [point_at(poly, cum, a)]
            if not dot:
                for i in range(1, len(poly) - 1):
                    if a < cum[i] < b:
                        pts.append((float(poly[i][0]), float(poly[i][1])))
                pts.append(point_at(poly, cum, b))
            pieces.append((dot, pts))
    LTP.append((label, pat, pts_flat(poly), scale, res is not None, pieces))


# ---------------------------------------------------------------------------------------------------------------- emission
def emit():
    o = []
    w = o.append
    w("// GENERATED by tools/xo/family_harness/gen_splitcad.py - do not edit; regenerate with the script.")
    w("// Expected values of the SPLITCAD batch, computed outside the C++ by closed forms (see the generator).")
    w("#pragma once")
    w("#include <vector>")
    w("")
    w("namespace sq28data {")
    w("using V = std::vector<double>;")
    w("struct RectCase { const char* label; double bx, by; int rows, cols; double rd, cd, ang; V xy; };")
    w("struct Rect3dCase { const char* label; V sel; V ucs; int rows, cols, levels; double rd, cd, ld; V out; };")
    w("struct PathCase { const char* label; bool arc; V pts; bool closed; double cx, cy, r, a0, sweep; int count; bool align; V items; };")
    w("struct Polar2Case { const char* label; double bx, by, cx, cy; int count; double fill; bool rotate; V items; };")
    w("struct Polar3Case { const char* label; V base, centre; bool use_axis; V axa, axb; int count; double fill; bool has_between; double between; int rows; double rowd; int levels; double leveld; bool rotate; bool ok; V items; };")
    w("struct AreaCase { const char* label; V outer; std::vector<V> islands; bool ok; double area, per, cx, cy; };")
    w("struct CircleCase { double cx, cy, r, area, per; };")
    w("struct TotalCase { const char* label; std::vector<int> adds; V values; V totals; };")
    w("struct MassCase { const char* label; std::vector<V> loops; V want; double tol; };")
    w("struct OffsetCase { const char* label; V pts; double dist; int side, gap; bool ok; V out; };")
    w("struct NearCase { const char* label; V pts; double qx, qy; bool ok; double dist; int side; };")
    w("struct ObjCase { int kind; double a, b, c, d, r; };")
    w("struct SelCase { const char* label; int kind; V pts; std::vector<int> ids; };")
    w("struct SegInCase { const char* label; V poly; V lines; std::vector<int> ids; };")
    w("struct LtCase { const char* label; V pattern; double length, scale; bool ok; V pieces; };")
    w("struct LtpCase { const char* label; V pattern; V poly; double scale; bool ok; std::vector<int> dots; std::vector<V> pieces; };")
    w("")
    w("inline const std::vector<RectCase> kRect = {")
    for lab, bx, by, rows, cols, rd, cd, ang, xy in RECT:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s, %s}," % (s(lab), num(bx), num(by), rows, cols, num(rd), num(cd), num(ang), vec(xy)))
    w("};")
    w("inline const std::vector<Rect3dCase> kRect3d = {")
    for lab, sel, ucs, rows, cols, levels, rd, cd, ld, out in RECT3D:
        w("  {%s, %s, %s, %d, %d, %d, %s, %s, %s, %s}," % (s(lab), vec([c for p in sel for c in p]), vec(ucs), rows, cols, levels, num(rd), num(cd), num(ld), vec([c for p in out for c in p])))
    w("};")
    w("inline const std::vector<PathCase> kPath = {")
    for lab, kind, pts, closed, cx, cy, r, a0, sweep, count, align, items in PATH:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s, %s, %d, %s, %s}," % (s(lab), num(bool(kind)), vec(pts), num(closed), num(cx), num(cy), num(r), num(a0), num(sweep), count, num(align), vec(items)))
    w("};")
    w("inline const std::vector<Polar2Case> kPolar2 = {")
    for lab, bx, by, cx, cy, count, fill, rotate, items in POLAR2:
        w("  {%s, %s, %s, %s, %s, %d, %s, %s, %s}," % (s(lab), num(bx), num(by), num(cx), num(cy), count, num(fill), num(rotate), vec(items)))
    w("};")
    w("inline const std::vector<Polar3Case> kPolar3 = {")
    for lab, base, centre, ua, ax, bx_, count, fill, hb, bt, rows, rowd, levels, leveld, rotate, ok, items in POLAR3:
        w("  {%s, %s, %s, %s, %s, %s, %d, %s, %s, %s, %d, %s, %d, %s, %s, %s, %s}," % (s(lab), vec(base), vec(centre), num(ua), vec(ax), vec(bx_), count, num(fill), num(hb), num(bt), rows, num(rowd), levels, num(leveld), num(rotate), num(ok), vec(items)))
    w("};")
    w("inline const std::vector<AreaCase> kArea = {")
    for lab, outer, isl, ok, r in AREA:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s}," % (s(lab), vec(outer), vecs(isl), num(ok), num(r[0]), num(r[1]), num(r[2]), num(r[3])))
    w("};")
    w("inline const std::vector<CircleCase> kCircle = {")
    for cx, cy, r, a, p in CIRCLE:
        w("  {%s, %s, %s, %s, %s}," % (num(cx), num(cy), num(r), num(a), num(p)))
    w("};")
    w("inline const std::vector<TotalCase> kTotal = {")
    for lab, steps, seq in TOTALS_OUT:
        w("  {%s, %s, %s, %s}," % (s(lab), vec([a for a, _ in steps]), vec([v for _, v in steps]), vec(seq)))
    w("};")
    w("inline const std::vector<MassCase> kMass = {")
    for lab, loops, ok, want, tol in MASS:
        w("  {%s, %s, %s, %s}," % (s(lab), "{" + ", ".join(vec([c for v in lp for c in v]) for lp in loops) + "}", vec(want), num(tol)))
    w("};")
    w("inline const std::vector<OffsetCase> kOffset = {")
    for lab, pts, dist, side, gap, ok, out in OFFSET:
        w("  {%s, %s, %s, %d, %d, %s, %s}," % (s(lab), vec(pts), num(dist), side, gap, num(ok), vec(out)))
    w("};")
    w("inline const std::vector<NearCase> kNear = {")
    for lab, pts, qx, qy, ok, d, sd in NEAR:
        w("  {%s, %s, %s, %s, %s, %s, %d}," % (s(lab), vec(pts), num(qx), num(qy), num(ok), num(d), sd))
    w("};")
    w("inline const std::vector<ObjCase> kScene = {")
    for ob in SCENE:
        if ob[0] == "L":
            w("  {0, %s, %s, %s, %s, 0.0}," % (num(ob[1][0]), num(ob[1][1]), num(ob[2][0]), num(ob[2][1])))
        elif ob[0] == "C":
            w("  {1, %s, %s, 0.0, 0.0, %s}," % (num(ob[1][0]), num(ob[1][1]), num(ob[2])))
        else:
            w("  {2, %s, %s, 0.0, 0.0, 0.0}," % (num(ob[1][0]), num(ob[1][1])))
    w("};")
    w("inline const std::vector<SelCase> kSel = {")
    for lab, kind, pts, ids in SEL:
        w("  {%s, %d, %s, {%s}}," % (s(lab), kind, vec(pts), ", ".join(str(i) for i in ids)))
    w("};")
    w("inline const std::vector<SegInCase> kSegIn = {")
    for lab, poly, lines, ids in SEGIN:
        w("  {%s, %s, %s, {%s}}," % (s(lab), vec(poly), vec(lines), ", ".join(str(i) for i in ids)))
    w("};")
    w("inline const std::vector<LtCase> kLt = {")
    for lab, pat, length, scale, ok, pcs in LT:
        w("  {%s, %s, %s, %s, %s, %s}," % (s(lab), vec(pat), num(length), num(scale), num(ok), vec(pcs)))
    w("};")
    w("inline const std::vector<LtpCase> kLtp = {")
    for lab, pat, poly, scale, ok, pcs in LTP:
        dots = "{" + ", ".join(str(d) for d, _ in pcs) + "}"
        pcv = "{" + ", ".join(vec([c for p in pts for c in p]) for _, pts in pcs) + "}"
        w("  {%s, %s, %s, %s, %s, %s, %s}," % (s(lab), vec(pat), vec(poly), num(scale), num(ok), dots, pcv))
    w("};")
    w("}  // namespace sq28data")
    return "\n".join(o) + "\n"


def main():
    text = emit()
    path = os.path.normpath(OUT)
    if "--check" in sys.argv:
        with open(path) as f:
            if f.read() != text:
                print("DIFFERS: " + path)
                sys.exit(1)
        print("ok: " + path)
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)
    print("wrote %s (%d bytes); rect %d rect3d %d path %d polar2 %d polar3 %d area %d mass %d offset %d near %d sel %d lt %d ltp %d" % (
        path, len(text), len(RECT), len(RECT3D), len(PATH), len(POLAR2), len(POLAR3), len(AREA), len(MASS), len(OFFSET), len(NEAR), len(SEL), len(LT), len(LTP)))


if __name__ == "__main__":
    main()
