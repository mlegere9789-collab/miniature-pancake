#!/usr/bin/env python3
"""Oracle generator of the census102 family: closed-form editing operations of the modeller and its page-layout tool (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censushundredtwo_data.h, dino8-kernel/tests/extra/fam_censushundredtwo_tests.cpp and
tools/xo/family_harness/censushundredtwo_rows.json. `--check` fails when a committed output differs.

Oracle: every operation below is defined here in my own words from the row text and computed with exact rational arithmetic (fractions.Fraction) or by
sorting, set algebra and list surgery written independently of the C++ (a different formulation: the colour pickers use the chroma form instead of the
hue-channel form; the plane and line locks use the exact rational dot product; the stacking operations are written by "remove, then insert"). Nothing
reads a C++ table and no value of any other program is used.
"""
import json
import math
import os
import random
import re
import subprocess
import sys
from fractions import Fraction as Fr

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
SPLIT0 = 5100
PI = math.pi
SNAP = Fr(1, 64)


def F(x):
    return Fr(x)


def fl(x):
    return float(x)


# ------------------------------------------------------------------------------------------------------------------ the operations (oracle)
def rects(v):
    return [v[i:i + 4] for i in range(0, len(v), 4)]


def flat(rs):
    return [x for r in rs for x in r]


def ext(rs):
    return (min(F(r[0]) for r in rs), min(F(r[1]) for r in rs), max(F(r[0]) + F(r[2]) for r in rs), max(F(r[1]) + F(r[3]) for r in rs))


def rect_ok(v):
    if len(v) == 0 or len(v) % 4:
        return False
    return all(math.isfinite(x) for x in v) and all(r[2] >= 0 and r[3] >= 0 for r in rects(v))


def op_align(v, kind):
    rs = [[F(x) for x in r] for r in rects(v)]
    l, b, r_, t = ext([[F(x) for x in r] for r in rects(v)])
    out = []
    for x, y, w, h in rs:
        if kind == "left":
            x = l
        elif kind == "right":
            x = r_ - w
        elif kind == "top":
            y = t - h
        elif kind == "bottom":
            y = b
        elif kind == "hc":
            x = (l + r_) / 2 - w / 2
        elif kind == "vc":
            y = (b + t) / 2 - h / 2
        elif kind == "fliph":
            x = l + r_ - (x + w)
        elif kind == "flipv":
            y = b + t - (y + h)
        out.append([x, y, w, h])
    return [fl(x) for x in flat(out)]


def op_distribute(v, axis):
    rs = [[F(x) for x in r] for r in rects(v)]
    n = len(rs)
    if n < 3:
        return [fl(x) for x in flat(rs)]
    idx = sorted(range(n), key=lambda i: (rs[i][axis], i))
    span = rs[idx[-1]][axis] + rs[idx[-1]][2 + axis] - rs[idx[0]][axis]
    gap = (span - sum(r[2 + axis] for r in rs)) / (n - 1)
    pos = rs[idx[0]][axis] + rs[idx[0]][2 + axis] + gap
    for k in idx[1:-1]:
        rs[k][axis] = pos
        pos += rs[k][2 + axis] + gap
    return [fl(x) for x in flat(rs)]


def parse_stack(v):
    """(ids, moved) or None"""
    if not v or v[0] != math.floor(v[0]) or v[0] < 1:
        return None
    n = int(v[0])
    if len(v) < n + 2 or v[n + 1] != math.floor(v[n + 1]) or v[n + 1] < 0:
        return None
    m = int(v[n + 1])
    if len(v) != n + 2 + m:
        return None
    ids = v[1:1 + n]
    if any(abs(x) >= 1e9 or x != math.floor(x) for x in ids) or len(set(ids)) != n:
        return None
    mv = v[n + 2:]
    if any(x not in ids for x in mv):
        return None
    return ids, set(mv)


def op_stack(v, kind):
    ids, mv = parse_stack(v)
    if kind == "front":
        return [x for x in ids if x not in mv] + [x for x in ids if x in mv]
    if kind == "back":
        return [x for x in ids if x in mv] + [x for x in ids if x not in mv]
    out = list(ids)
    if kind == "forward":
        # take selected ones out from the top down and put each one place higher unless the place above is selected
        for i in range(len(out) - 2, -1, -1):
            if out[i] in mv and out[i + 1] not in mv:
                out[i], out[i + 1] = out[i + 1], out[i]
        return out
    for i in range(1, len(out)):
        if out[i] in mv and out[i - 1] not in mv:
            out[i], out[i - 1] = out[i - 1], out[i]
    return out


def op_select(v, kind):
    c, cur = v[0], set(v[1:])
    if kind == "add":
        cur.add(c)
    elif kind == "remove":
        cur.discard(c)
    else:
        cur ^= {c}
    return sorted(cur)


def op_axis(v, axis):
    a, p = [F(x) for x in v[:3]], [F(x) for x in v[3:6]]
    return [fl(p[i]) if i == axis else fl(a[i]) for i in range(3)]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def op_edge(v):
    a, b, p = [F(x) for x in v[0:3]], [F(x) for x in v[3:6]], [F(x) for x in v[6:9]]
    d = sub(b, a)
    if dot(d, d) == 0:
        return None
    t = dot(sub(p, a), d) / dot(d, d)
    return [fl(a[i] + t * d[i]) for i in range(3)]


def cross(u, v):
    return [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]


def op_face(v):
    a, b, c, p = [[F(x) for x in v[i:i + 3]] for i in (0, 3, 6, 9)]
    n = cross(sub(b, a), sub(c, a))
    if dot(n, n) == 0:
        return None
    t = dot(sub(p, a), n) / dot(n, n)
    return [fl(p[i] - t * n[i]) for i in range(3)]


ARROW = {0: 2, 1: 1, 2: 0, 3: 3}


def op_arrow(v):
    k = v[0]
    return [float(ARROW[int(k)])] if k in ARROW else None


def op_half(v):
    return [PI if abs(F(v[0]) - F(PI)) <= SNAP else v[0]]


def op_rect_centre(v):
    cx, cy, px, py = [F(x) for x in v]
    dx, dy = abs(px - cx), abs(py - cy)
    return [fl(cx - dx), fl(cy - dy), fl(2 * dx), fl(2 * dy)]


def op_ellipse(v):
    cx, cy, px, py = [F(x) for x in v]
    return [fl(cx), fl(cy), fl(abs(px - cx)), fl(abs(py - cy))]


def op_square(v):
    x0, y0, x1, y1 = [F(x) for x in v]
    dx, dy = x1 - x0, y1 - y0
    s = max(abs(dx), abs(dy))
    return [fl(x0), fl(y0), fl(x0 + (-s if dx < 0 else s)), fl(y0 + (-s if dy < 0 else s))]


def rnd(x):
    return int(math.floor(x * 255 + Fr(1, 2)))


def chroma_rgb(h, c, m):
    """h degrees (Fraction) in [0,360], chroma c, offset m: the six-sector chroma construction"""
    if h == 360:
        h = F(0)
    h6 = h / 60
    sector = int(math.floor(h6))
    xx = c * (1 - abs(h6 - 2 * (sector // 2) - 1)) if True else 0
    rgb = [(c, xx, 0), (xx, c, 0), (0, c, xx), (0, xx, c), (xx, 0, c), (c, 0, xx)][sector]
    return [r + m for r in rgb]


def op_hls(v):
    h, l, s = [F(x) for x in v]
    if not (0 <= h <= 360 and 0 <= l <= 1 and 0 <= s <= 1):
        return None
    c = (1 - abs(2 * l - 1)) * s
    rgb = chroma_rgb(h, c, l - c / 2)
    return [float(rnd(x)) for x in rgb]


def op_hsb(v):
    h, s, b = [F(x) for x in v]
    if not (0 <= h <= 360 and 0 <= s <= 1 and 0 <= b <= 1):
        return None
    c = b * s
    rgb = chroma_rgb(h, c, b - c)
    return [float(rnd(x)) for x in rgb]


def near_tie(vals):
    return any(abs((x * 255) % 1 - Fr(1, 2)) < Fr(1, 10 ** 7) for x in vals)


def op_pack(v):
    if any(x != math.floor(x) or x < 0 or x > 255 for x in v):
        return None
    return [float(int(v[0]) * 65536 + int(v[1]) * 256 + int(v[2]))]


def op_grid(v):
    g, x, y = [F(t) for t in v]
    if g <= 0:
        return None
    return [fl(math.floor(x / g + Fr(1, 2)) * g), fl(math.floor(y / g + Fr(1, 2)) * g)]


def op_fit(v):
    pw, ph, ww, wh = [F(t) for t in v]
    if min(pw, ph, ww, wh) <= 0:
        return None
    s = min(ww / pw, wh / ph)
    return [fl(s), fl((ww - pw * s) / 2), fl((wh - ph * s) / 2)]


def op_area(v):
    if not v or v[0] != math.floor(v[0]) or v[0] < 1:
        return None
    at, tot = 1, F(0)
    for _ in range(int(v[0])):
        if at >= len(v) or v[at] != math.floor(v[at]) or v[at] < 3 or at + 1 + 2 * int(v[at]) > len(v):
            return None
        k = int(v[at])
        pts = [(F(v[at + 1 + 2 * i]), F(v[at + 2 + 2 * i])) for i in range(k)]
        tw = sum(pts[i][0] * pts[(i + 1) % k][1] - pts[(i + 1) % k][0] * pts[i][1] for i in range(k))
        tot += abs(tw) / 2
        at += 1 + 2 * k
    if at != len(v):
        return None
    return [fl(tot)]


def op_window(v):
    if len(v) < 5 or v[4] != math.floor(v[4]) or v[4] < 0 or len(v) != 5 + 5 * int(v[4]):
        return None
    x0, x1 = sorted([v[0], v[2]])
    y0, y1 = sorted([v[1], v[3]])
    out = []
    for i in range(int(v[4])):
        i_d, x, y, w, h = v[5 + 5 * i:10 + 5 * i]
        if i_d != math.floor(i_d) or abs(i_d) >= 1e9 or w < 0 or h < 0:
            return None
        if F(x) >= F(x0) and F(x) + F(w) <= F(x1) and F(y) >= F(y0) and F(y) + F(h) <= F(y1):
            out.append(i_d)
    return out


def op_reverse(v):
    if v[0] == 0 and v[1] == 0 and v[2] == 0:
        return None
    return [-x for x in v]


def op_texture(v):
    a, u, w = v[0], F(v[1]), F(v[2])
    if a == 90:
        return [fl(1 - w), fl(u)]
    if a == 180:
        return [fl(1 - u), fl(1 - w)]
    if a == 270:
        return [fl(w), fl(1 - u)]
    return None


# (name, function, arity or None, finite-required handled by the harness)
OPS = {
    "arrange.align_left": lambda v: op_align(v, "left") if rect_ok(v) else None,
    "arrange.align_right": lambda v: op_align(v, "right") if rect_ok(v) else None,
    "arrange.align_top": lambda v: op_align(v, "top") if rect_ok(v) else None,
    "arrange.align_bottom": lambda v: op_align(v, "bottom") if rect_ok(v) else None,
    "arrange.align_centres_across": lambda v: op_align(v, "hc") if rect_ok(v) else None,
    "arrange.align_centres_up": lambda v: op_align(v, "vc") if rect_ok(v) else None,
    "arrange.distribute_across": lambda v: op_distribute(v, 0) if rect_ok(v) else None,
    "arrange.distribute_up": lambda v: op_distribute(v, 1) if rect_ok(v) else None,
    "arrange.flip_left_right": lambda v: op_align(v, "fliph") if rect_ok(v) else None,
    "arrange.flip_top_bottom": lambda v: op_align(v, "flipv") if rect_ok(v) else None,
    "stack.to_front": lambda v: [float(x) for x in op_stack(v, "front")] if parse_stack(v) else None,
    "stack.forward": lambda v: [float(x) for x in op_stack(v, "forward")] if parse_stack(v) else None,
    "stack.backward": lambda v: [float(x) for x in op_stack(v, "backward")] if parse_stack(v) else None,
    "stack.to_back": lambda v: [float(x) for x in op_stack(v, "back")] if parse_stack(v) else None,
    "select.add": lambda v: [float(x) for x in op_select(v, "add")] if v and all(x == math.floor(x) and abs(x) < 1e9 for x in v) else None,
    "select.toggle": lambda v: [float(x) for x in op_select(v, "toggle")] if v and all(x == math.floor(x) and abs(x) < 1e9 for x in v) else None,
    "select.remove": lambda v: [float(x) for x in op_select(v, "remove")] if v and all(x == math.floor(x) and abs(x) < 1e9 for x in v) else None,
    "lock.axis_red": lambda v: op_axis(v, 0),
    "lock.axis_green": lambda v: op_axis(v, 1),
    "lock.axis_blue": lambda v: op_axis(v, 2),
    "lock.edge": op_edge,
    "lock.face": op_face,
    "lock.arrow_key": op_arrow,
    "snap.half_circle": op_half,
    "draw.rectangle_from_centre": op_rect_centre,
    "draw.ellipse_from_centre": op_ellipse,
    "draw.square_from_corner": op_square,
    "colour.from_hls": op_hls,
    "colour.from_hsb": op_hsb,
    "colour.pack_rgb": op_pack,
    "snap.grid": op_grid,
    "view.fit_page": op_fit,
    "measure.area_sum": op_area,
    "select.window": op_window,
    "section.reverse": op_reverse,
    "texture.rotate_quarter": op_texture,
}
ARITY = {"lock.axis_red": 6, "lock.axis_green": 6, "lock.axis_blue": 6, "lock.edge": 9, "lock.face": 12, "lock.arrow_key": 1, "snap.half_circle": 1,
         "draw.rectangle_from_centre": 4, "draw.ellipse_from_centre": 4, "draw.square_from_corner": 4, "colour.from_hls": 3, "colour.from_hsb": 3,
         "colour.pack_rgb": 3, "snap.grid": 3, "view.fit_page": 4, "section.reverse": 4, "texture.rotate_quarter": 3}


def oracle(op, v):
    if not all(math.isfinite(x) for x in v):
        return None
    if op in ARITY and len(v) != ARITY[op]:
        return None
    return OPS[op](v)


# ------------------------------------------------------------------------------------------------------------------ rows
# (row suffix, op, family, words)
ROWS = [
    ("0523", "arrange.align_left", "arrange", "moves every rectangle sideways so that its left edge sits at the leftmost left edge of the set (y, width and height stay)"),
    ("0524", "arrange.align_right", "arrange", "moves every rectangle sideways so that its right edge sits at the rightmost right edge of the set"),
    ("0525", "arrange.align_top", "arrange", "moves every rectangle up or down so that its top edge sits at the highest top edge of the set (y points up)"),
    ("0526", "arrange.align_bottom", "arrange", "moves every rectangle up or down so that its bottom edge sits at the lowest bottom edge of the set"),
    ("0527", "arrange.align_centres_across", "arrange", "moves every rectangle sideways so that its centre sits on the vertical line through the middle of the set's bounding box"),
    ("0528", "arrange.align_centres_up", "arrange", "moves every rectangle up or down so that its centre sits on the horizontal line through the middle of the set's bounding box"),
    ("0529", "arrange.distribute_across", "arrange", "keeps the leftmost and rightmost rectangles where they are (bit for bit when every number involved is a small dyadic rational, otherwise to within 1e-12 relative) and spaces the others, in order of their left edges (ties by list order), so that all gaps between neighbours are equal; fewer than three rectangles stay as they are"),
    ("0530", "arrange.distribute_up", "arrange", "keeps the lowest and highest rectangles where they are (bit for bit when every number involved is a small dyadic rational, otherwise to within 1e-12 relative) and spaces the others, in order of their bottom edges (ties by list order), so that all vertical gaps between neighbours are equal; fewer than three rectangles stay as they are"),
    ("0521", "arrange.flip_left_right", "arrange", "mirrors every rectangle about the vertical line through the middle of the set's bounding box (the set keeps its bounding box)"),
    ("0522", "arrange.flip_top_bottom", "arrange", "mirrors every rectangle about the horizontal line through the middle of the set's bounding box"),
    ("0517", "stack.to_front", "stack", "moves the chosen identifiers to the top of the stacking list (the end), keeping their order and the order of the others"),
    ("0518", "stack.forward", "stack", "moves the chosen identifiers one place towards the top: a run of chosen identifiers next to each other moves together as a block (so [1,2,3,4,5] with {1,2} chosen gives [3,1,2,4,5]), and a chosen run already at the top stays there"),
    ("0519", "stack.backward", "stack", "moves the chosen identifiers one place towards the bottom: a run of chosen identifiers next to each other moves together as a block, and a chosen run already at the bottom stays there"),
    ("0520", "stack.to_back", "stack", "moves the chosen identifiers to the bottom of the stacking list (the start), keeping their order and the order of the others"),
    ("0095", "select.add", "select", "adds the clicked identifier to the current selection (already present stays), the result listed in ascending order without repeats"),
    ("0096", "select.toggle", "select", "adds the clicked identifier when it is not in the selection and removes it when it is, the result listed in ascending order without repeats"),
    ("0097", "select.remove", "select", "removes the clicked identifier from the selection (absent stays absent), the result listed in ascending order without repeats"),
    ("0177", "lock.axis_red", "lock", "moves a point onto the line through an anchor point along the x axis, so that only its x stays and y, z come from the anchor"),
    ("0178", "lock.axis_green", "lock", "moves a point onto the line through an anchor point along the y axis, so that only its y stays and x, z come from the anchor"),
    ("0179", "lock.axis_blue", "lock", "moves a point onto the line through an anchor point along the z axis, so that only its z stays and x, y come from the anchor"),
    ("0190", "lock.edge", "lock", "moves a point to the nearest point of the infinite line through the two end points of an edge"),
    ("0191", "lock.face", "lock", "moves a point to the nearest point of the plane through three corners of a face"),
    ("0114", "lock.arrow_key", "lock", "maps the arrow key (0 up, 1 left, 2 right, 3 down) to the locked direction (2 blue, 1 green, 0 red, 3 parallel)"),
    ("0193", "lock.arrow_key", "lock", "maps the arrow key (0 up, 1 left, 2 right, 3 down) to the locked direction (2 blue, 1 green, 0 red, 3 parallel)"),
    ("0180", "snap.half_circle", "snap", "gives exactly half a turn (pi radians) for a sweep within 1/64 radian of it (the difference may equal 1/64) and the sweep unchanged for any other"),
    ("0109", "draw.rectangle_from_centre", "draw", "turns the first click (the centre) and the drag point into the rectangle x, y, w, h that extends the same distance on both sides of the centre"),
    ("0567", "draw.ellipse_from_centre", "draw", "turns the first click (the centre) and the drag point into the centre and the two half axes of an axis-parallel ellipse"),
    ("0568", "draw.square_from_corner", "draw", "turns the first corner and the drag point into the second corner of the square whose side is the longer of the two drag distances, keeping the drag direction on each axis (a zero distance counts as the positive direction)"),
    ("0325", "colour.from_hls", "colour", "turns hue (0 to 360 degrees), lightness and saturation (0 to 1) into red, green, blue whole values from 0 to 255 rounded half up"),
    ("0326", "colour.from_hsb", "colour", "turns hue (0 to 360 degrees), saturation and brightness (0 to 1) into red, green, blue whole values from 0 to 255 rounded half up"),
    ("0327", "colour.pack_rgb", "colour", "turns red, green, blue whole values from 0 to 255 into the one number red*65536 + green*256 + blue"),
    ("0601", "snap.grid", "snap", "moves a point to the nearest grid line crossing of a grid with the given spacing above 0, half way going to the larger coordinate"),
    ("0533", "view.fit_page", "view", "gives the zoom (the smaller of window width over page width and window height over page height) and the offsets that centre the scaled page in the window"),
    ("0134", "measure.area_sum", "measure", "adds up the areas of polygons (the absolute value of the shoelace sum halved, each polygon of three or more corners)"),
    ("0100", "select.window", "select", "lists, in input order, the entities that lie fully inside the box dragged between two corners (touching its edges counts as inside)"),
    ("0162", "section.reverse", "section", "flips the cut side of a plane given as normal and offset by negating all four numbers, a zero normal is refused"),
    ("0656", "texture.rotate_quarter", "texture", "turns a texture point (u, v) by 90, 180 or 270 degrees anticlockwise about the middle of the image (0.5, 0.5), other angles refused"),
]
FAMILY_NAMES = ["arrange.align_left", "arrange.align_right", "arrange.align_top", "arrange.align_bottom", "arrange.align_centres_across",
                "arrange.align_centres_up", "arrange.distribute_across", "arrange.distribute_up", "arrange.flip_left_right", "arrange.flip_top_bottom",
                "stack.to_front", "stack.forward", "stack.backward", "stack.to_back", "select.add", "select.toggle", "select.remove",
                "lock.axis_red", "lock.axis_green", "lock.axis_blue", "lock.edge", "lock.face", "lock.arrow_key", "snap.half_circle",
                "draw.rectangle_from_centre", "draw.ellipse_from_centre", "draw.square_from_corner", "colour.from_hls", "colour.from_hsb", "colour.pack_rgb",
                "snap.grid", "view.fit_page", "measure.area_sum", "select.window", "section.reverse", "texture.rotate_quarter"]
assert sorted(FAMILY_NAMES) == sorted(OPS)

ROWSHAPE = {  # the number of input numbers described in the statement
    "arrange": "a list of rectangles x, y, w, h (y points up, w and h not below 0)",
    "stack": "the list length n, n distinct whole identifiers from the bottom to the top, the count m, then m identifiers that are in the list",
    "select": "",
}


# ------------------------------------------------------------------------------------------------------------------ case generation
R = random.Random(1020)


def eighth(lo, hi):
    return R.randint(lo * 8, hi * 8) / 8.0


def rand_rects(n, signed=True):
    out = []
    for _ in range(n):
        out += [eighth(-20, 20), eighth(-20, 20), eighth(0, 12), eighth(0, 12)]
    return out


def stack_in(ids, mv):
    return [float(len(ids))] + [float(x) for x in ids] + [float(len(mv))] + [float(x) for x in mv]


def cases_for(op):
    """(ok list of inputs, refusal list of inputs)"""
    ok, bad = [], []
    fam = op.split(".")[0]
    if fam == "arrange":
        fixed = [
            [0, 0, 4, 2], [3, 5, 2, 2], [-6, 1, 1, 7], [2, -3, 5, 0], [0, 0, 0, 0],
            [0, 0, 2, 2, 5, 0, 2, 2], [0, 0, 2, 2, 3, 0, 2, 2, 9, 0, 2, 2],
            [0, 0, 1, 1, 10, 3, 4, 2, 2, 8, 3, 1], [5, 5, 1, 1, 0, 0, 1, 1, 3, 9, 1, 1],
            [0, 0, 1, 1, 0, 0, 3, 1, 8, 0, 1, 1, 2, 0, 1, 1],
            [0, 0, 1, 1, 0, 0, 2, 1, 0, 0, 3, 1, 9, 0, 1, 1], [0.5, 0.25, 1.5, 0.75, -2.5, 3.125, 0.25, 4],
            [1, 1, 2, 2, 4, 1, 2, 2, 7, 1, 2, 2], [0, 0, 3, 3, 1, 1, 1, 1, 0.5, 0.5, 2, 2, 7, 7, 1, 1],
            [0, 0, 1, 3, 0, 5, 1, 1, 0, 2, 1, 2], [0, 10, 1, 1, 0, 0, 1, 1, 0, 4, 1, 2, 0, 6, 1, 3],
        ]
        ok += [[float(x) for x in c] for c in fixed]
        for n in (1, 2, 3, 4, 5, 6, 7):
            for _ in range(3):
                ok.append(rand_rects(n))
        bad += [[], [1, 2, 3], [1, 2, 3, 4, 5], [0, 0, -1, 1], [0, 0, 1, -0.125], [0, 0, 1, 1, 2, 2, -3, 1], [0, 0, 1, 1, 0, 0, 1, -1e-9], [0.0, 0.0, 2.0, 2.0, 1.0, 1.0, 2.0, 2.0, 5.0, 5.0, 2.0]]
    elif fam == "stack":
        fixed = [
            ([5], []), ([5], [5]), ([1, 2], [1]), ([1, 2], [2]), ([1, 2], [1, 2]), ([1, 2, 3], [1]), ([1, 2, 3], [3]), ([1, 2, 3], [2]),
            ([1, 2, 3, 4, 5], [2, 4]), ([1, 2, 3, 4, 5], [1, 2]), ([1, 2, 3, 4, 5], [4, 5]), ([1, 2, 3, 4, 5], [1, 3, 5]), ([1, 2, 3, 4, 5], [5, 1]),
            ([1, 2, 3, 4, 5], [2, 3, 4]), ([1, 2, 3, 4, 5], [1, 2, 3, 4, 5]), ([1, 2, 3, 4, 5], [3, 3]), ([7, 3, 9, 1, 4, 8], [9, 4]), ([7, 3, 9, 1, 4, 8], [7, 3, 9]),
            ([7, 3, 9, 1, 4, 8], [1, 8]), ([-4, 0, 4], [0]), ([-4, 0, 4], [4, -4]), ([10, 20, 30, 40, 50, 60, 70], [20, 30, 60]), ([10, 20, 30, 40, 50, 60, 70], [10, 70]),
            ([2, 1, 4, 3], [1, 3]), ([2, 1, 4, 3], [2, 1]), ([6, 5, 4, 3, 2, 1], [5, 3, 1]), ([6, 5, 4, 3, 2, 1], [6, 5, 3, 2]),
        ]
        ok += [stack_in(i, m) for i, m in fixed]
        bad += [[], [0], [0, 0], [1.5, 1, 0], [-1, 0], [2, 1, 2], [2, 1, 2, 0, 5], [2, 1, 1, 0], [2, 1, 2, 1, 3], [2, 1, 2.5, 0], [1, 1, 1, 1, 1.5], [2, 1, 2, 1.5, 1],
                [1, 1e9, 0], [1, 5, -1], [3, 1, 2, 3, 1], [3, 1, 1, 2, 1, 1], [2, 4, 4, 0], [1, 7, 1, 8]]
    elif fam == "select" and op != "select.window":
        fixed = [[3], [3, 3], [3, 1, 2], [3, 1, 3], [3, 1, 2, 3, 4], [3, 4, 2, 1], [3, 5, 4, 1, 4, 1], [0, 0], [0, 5, 0, -5], [-2, -2, -1, 0, 1],
                 [7, 7, 7, 7], [1, 3, 3, 2, 2], [9, 1, 2, 3, 4, 5, 6, 7, 8], [2, 8, 6, 4, 2, 0], [5, 9, 7, 5, 3, 1], [-1, -3, -2, -1]]
        ok += [[float(x) for x in c] for c in fixed]
        bad += [[], [1.5], [1, 2.5], [1, 2, 0.5], [1e9], [1, -1e9], [float("1e300")], [0.5, 1, 2]]
    elif fam == "lock" and op in ("lock.axis_red", "lock.axis_green", "lock.axis_blue"):
        fixed = [[0, 0, 0, 1, 2, 3], [1, 2, 3, 4, 5, 6], [-1, 0.5, 2, 0.25, -8, 3], [1, 1, 1, 1, 1, 1], [0, 0, 0, 0, 0, 0], [10, -20, 30, -1, 2, -3], [2.5, 3.5, 4.5, -2.5, -3.5, -4.5]]
        ok += [[float(x) for x in c] for c in fixed]
        for _ in range(8):
            ok.append([eighth(-9, 9) for _ in range(6)])
        bad += [[], [1, 2, 3, 4, 5], [1, 2, 3, 4, 5, 6, 7]]
    elif op == "lock.edge":
        fixed = [[0, 0, 0, 1, 0, 0, 2, 3, 4], [0, 0, 0, 0, 2, 0, 5, 1, 7], [1, 1, 1, 1, 1, 4, -3, 2, 9], [0, 0, 0, 1, 1, 0, 0, 1, 0], [0, 0, 0, 3, 4, 0, 6, 8, 5],
                 [2, 0, 0, 0, 2, 0, 0, 0, 0], [-1, -2, -3, 1, 2, 3, 0, 0, 0], [1, 2, 3, 2, 4, 6, 0, 0, 0], [0, 0, 0, 0, 0, 1, 7, 7, 3], [4, 4, 4, 2, 2, 2, 4, 4, 5],
                 # very short but non-zero edges (squared length 1e-12 and smaller): accepted and projected like any other
                 [0, 0, 0, 1e-6, 0, 0, 3e-7, 2, 5], [1, 2, 3, 1, 2, 3 + 1e-6, 4, 5, 6], [0, 0, 0, 1e-6, 1e-6, 0, 1e-6, 0, 7], [-2, 1, 0, -2, 1 + 1e-5, 0, 3, 3, 3], [0, 0, 0, 0, 0, 1e-8, 2, 2, 5e-9]]
        ok += [[float(x) for x in c] for c in fixed]
        for _ in range(8):
            ok.append([eighth(-9, 9) for _ in range(9)])
        bad += [[], [1] * 8, [1] * 10, [1, 2, 3, 1, 2, 3, 5, 5, 5], [0, 0, 0, 0, 0, 0, 0, 0, 0]]
    elif op == "lock.face":
        fixed = [[0, 0, 0, 1, 0, 0, 0, 1, 0, 3, 4, 5], [0, 0, 0, 1, 0, 0, 0, 0, 1, 2, 3, 4], [0, 0, 0, 0, 1, 0, 0, 0, 1, -2, 3, 4], [0, 0, 1, 1, 0, 1, 0, 1, 1, 5, 6, 7],
                 [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0], [1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1], [0, 0, 0, 2, 0, 0, 0, 2, 0, 1, 1, 1], [0, 0, 0, 0, 2, 0, 2, 0, 0, 1, 1, 1],
                 [0, 0, 0, 1, 1, 0, 1, 0, 1, 2, -1, 0.5],
                 # faces with a tiny but non-zero normal (squared length 1e-12 and smaller): accepted and projected like any other
                 [0, 0, 0, 1, 0, 0, 2, 1e-6, 0, 0.5, 0.5, 3], [0, 0, 0, 1e-4, 0, 0, 0, 1e-4, 0, 3, 4, 5], [1, 1, 1, 1, 1 + 1e-5, 1, 1 + 1e-5, 1, 1, 0, 2, 0.5], [0, 0, 0, 1e-6, 0, 0, 0, 0, 1e-6, -1, 2, 3]]
        ok += [[float(x) for x in c] for c in fixed]
        for _ in range(8):
            ok.append([eighth(-6, 6) for _ in range(12)])
        bad += [[], [1] * 11, [1] * 13, [0, 0, 0, 1, 1, 1, 2, 2, 2, 5, 5, 5], [0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6], [1, 2, 3, 1, 2, 3, 4, 5, 6, 7, 8, 9]]
    elif op == "lock.arrow_key":
        ok += [[0.0], [1.0], [2.0], [3.0]]
        bad += [[], [4.0], [-1.0], [0.5], [2.5], [1.0, 2.0], [1e9]]
    elif op == "snap.half_circle":
        ok += [[PI], [PI + 0.015625], [PI - 0.015625], [PI + 0.0156250001], [PI - 0.0156255], [PI + 0.01], [PI - 0.01], [0.0], [PI / 2], [2 * PI], [-PI], [3.2], [3.1], [3.17], [3.12], [1.0e-9], [100.0], [PI + 0.0000001], [PI - 0.0000001], [3.141], [3.1416]]
        bad += [[], [1.0, 2.0]]
    elif op in ("draw.rectangle_from_centre", "draw.ellipse_from_centre", "draw.square_from_corner"):
        fixed = [[0, 0, 3, 2], [0, 0, -3, 2], [0, 0, 3, -2], [0, 0, -3, -2], [1, 1, 1, 1], [1, 2, 1, 5], [1, 2, 4, 2], [5, 5, 2, 9], [5, 5, 9, 2], [-4, 3, -4.5, 3.25],
                 [0, 0, 2, 2], [0, 0, -2, 2], [0, 0, 2, -2], [0, 0, -2, -2], [3, 3, 0, 0], [0, 0, 0.5, -0.25]]
        ok += [[float(x) for x in c] for c in fixed]
        for _ in range(8):
            ok.append([eighth(-9, 9) for _ in range(4)])
        bad += [[], [1, 2, 3], [1, 2, 3, 4, 5]]
    elif op in ("colour.from_hls", "colour.from_hsb"):
        hs = [0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330, 360, 15, 45, 75, 100, 200, 359, 0.5, 10, 20, 40, 50, 70, 80, 110, 130, 170, 190, 220, 250, 280, 310, 340, 5, 55, 65, 125, 185, 245, 305, 355]
        for h in hs:
            for a, b in ((0.5, 1), (0.25, 0.5), (0.75, 0.75), (1, 1), (0, 0.5), (0.5, 0), (1, 0.25), (0.125, 0.875)):
                v = [float(h), a, b]
                out = oracle(op, v)
                if out is not None and tie_in(op, v) in (None, "exact"):
                    ok.append(v)
        # exact rounding ties (a channel value of exactly one half, 127.5 levels): the double arithmetic is exact there, so half must round up
        for h in (0, 15, 30, 45, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330, 360):
            for a, b in TIE_PAIRS:
                v = [float(h), a, b]
                if tie_in(op, v) == "exact" and v not in ok:
                    ok.append(v)
        ok += near_boundary_cases(op)
        bad += [[], [1, 0.5], [1, 0.5, 0.5, 0.5], [-0.125, 0.5, 0.5], [360.125, 0.5, 0.5], [0, -0.125, 0.5], [0, 1.125, 0.5], [0, 0.5, -0.125], [0, 0.5, 1.125], [1e9, 0, 0]]
    elif op == "colour.pack_rgb":
        ok += [[0.0, 0.0, 0.0], [255.0, 255.0, 255.0], [1.0, 2.0, 3.0], [255.0, 0.0, 0.0], [0.0, 255.0, 0.0], [0.0, 0.0, 255.0], [128.0, 64.0, 32.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0], [1.0, 0.0, 0.0], [10.0, 20.0, 30.0]]
        bad += [[], [1, 2], [1, 2, 3, 4], [256, 0, 0], [0, 256, 0], [0, 0, 256], [-1, 0, 0], [0, -1, 0], [0, 0, -1], [0.5, 0, 0], [0, 0.5, 0], [0, 0, 0.5]]
    elif op == "snap.grid":
        ok += [[0.25, 0.0, 0.0], [0.25, 0.125, 0.375], [0.25, 0.124, -0.126], [0.5, 1.25, 1.75], [0.5, -1.25, -1.75], [2.0, 3.0, 5.0], [2.0, -3.0, -5.0], [10.0, 4.0, 6.0], [10.0, 5.0, -5.0], [1.0, 0.5, -0.5],
               [1.0, 2.49, 2.51], [8.0, 100.0, -100.0], [0.125, 7.0, 7.0625], [4.0, 1.99, 2.01], [4.0, -1.99, -2.01], [1.0, 1e5 + 0.5, -1e5 - 0.5]]
        bad += [[], [1, 2], [1, 2, 3, 4], [0, 1, 1], [-1, 1, 1], [-0.0, 1, 1]]
    elif op == "view.fit_page":
        ok += [[4.0, 2.0, 8.0, 8.0], [2.0, 4.0, 8.0, 8.0], [4.0, 4.0, 8.0, 8.0], [8.5, 11.0, 17.0, 11.0], [11.0, 8.5, 5.0, 20.0], [1.0, 1.0, 0.5, 0.25], [3.0, 2.0, 12.0, 12.0], [100.0, 50.0, 10.0, 10.0], [0.5, 4.0, 2.0, 2.0], [16.0, 9.0, 32.0, 18.0]]
        bad += [[], [1, 1, 1], [1, 1, 1, 1, 1], [0, 1, 1, 1], [1, 0, 1, 1], [1, 1, 0, 1], [1, 1, 1, 0], [-1, 1, 1, 1], [1, -1, 1, 1], [1, 1, -1, 1], [1, 1, 1, -1]]
    elif op == "measure.area_sum":
        ok += [[1, 3, 0, 0, 4, 0, 0, 3], [1, 4, 0, 0, 2, 0, 2, 2, 0, 2], [1, 4, 0, 0, 0, 2, 2, 2, 2, 0], [1, 3, 0, 0, 0, 0, 0, 0], [1, 4, 0, 0, 4, 0, 4, 4, 0, 4], [1, 5, 0, 0, 2, 0, 2, 2, 1, 3, 0, 2],
               [2, 3, 0, 0, 2, 0, 0, 2, 4, 0, 0, 3, 0, 3, 3, 0, 3], [1, 4, 0, 0, 2, 2, 2, 0, 0, 2], [1, 3, -1, -1, 1, -1, 0, 1], [3, 3, 0, 0, 1, 0, 0, 1, 3, 0, 0, 2, 0, 0, 2, 3, 5, 5, 6, 5, 5, 6],
               [1, 6, 0, 0, 2, 0, 3, 1, 2, 2, 0, 2, -1, 1], [1, 3, 0.5, 0.25, 4.5, 0.25, 0.5, 2.75]]
        ok = [[float(x) for x in c] for c in ok]
        bad += [[], [0], [0.5], [1], [1, 2, 0, 0, 1, 1], [1, 3, 0, 0, 1, 0], [1, 3, 0, 0, 1, 0, 0, 1, 7], [2, 3, 0, 0, 1, 0, 0, 1], [1, 2.5, 0, 0, 1, 0, 0, 1], [1, 1e9, 0, 0, 1, 0, 0, 1], [-1, 3, 0, 0, 1, 0, 0, 1]]
    elif op == "select.window":
        ok += [[0, 0, 10, 10, 0], [0, 0, 10, 10, 1, 1, 1, 1, 2, 2], [10, 10, 0, 0, 1, 1, 1, 1, 2, 2], [0, 10, 10, 0, 1, 1, 1, 1, 2, 2], [10, 0, 0, 10, 1, 1, 1, 1, 2, 2],
               [0, 0, 10, 10, 1, 1, 0, 0, 10, 10], [0, 0, 10, 10, 1, 1, -0.125, 0, 2, 2], [0, 0, 10, 10, 1, 1, 0, -0.125, 2, 2], [0, 0, 10, 10, 1, 1, 9, 0, 1.125, 2], [0, 0, 10, 10, 1, 1, 0, 9, 2, 1.125],
               [0, 0, 10, 10, 1, 1, 8, 8, 2, 2], [0, 0, 10, 10, 1, 1, 8.125, 8, 2, 2], [0, 0, 10, 10, 1, 1, 8, 8.125, 2, 2],
               [0, 0, 10, 10, 4, 7, 1, 1, 2, 2, 3, 9, 9, 3, 3, 5, 0, 0, 10, 10, 9, 4, 4, 1, 1], [-5, -5, 5, 5, 3, 2, -4, -4, 1, 1, 1, 4, 4, 2, 2, 3, -6, -6, 3, 3],
               [2, 2, 4, 4, 2, 6, 3, 3, 0, 0, 5, 2, 2, 2, 2], [3, 1, 3, 1, 1, 8, 3, 1, 0, 0]]
        ok = [[float(x) for x in c] for c in ok]
        bad += [[], [0, 0, 1, 1], [0, 0, 1, 1, 1], [0, 0, 1, 1, 0, 5], [0, 0, 1, 1, 1.5], [0, 0, 1, 1, -1], [0, 0, 1, 1, 1, 1.5, 0, 0, 1, 1], [0, 0, 1, 1, 1, 1, 0, 0, -1, 1], [0, 0, 1, 1, 1, 1, 0, 0, 1, -1], [0, 0, 1, 1, 1, 1e9, 0, 0, 1, 1], [0, 0, 9, 9, 2, 1, 1, 1, 2, 2, 2, 1, 1, -1, 2], [0, 0, 9, 9, 2, 1, 1, 1, 2, 2, 2.5, 1, 1, 2, 2], [0, 0, 9, 9, 2, 1, 1, 1, 2, 2, 3, 1, 1], [0, 0, 9, 9, 1, 1, 1, 1, 2, 2, 7], [0, 0, 9, 9, 3, 1, 1, 1, 2, 2]]
    elif op == "section.reverse":
        ok += [[0.0, 0.0, 1.0, 5.0], [1.0, 0.0, 0.0, 0.0], [0.0, -2.0, 0.0, 3.5], [1.0, 2.0, 3.0, -4.0], [0.0, 0.0, 0.0001, 0.0], [0.0001, 0.0, 0.0, 1.0], [0.0, 0.0001, 0.0, 1.0], [-1.0, -1.0, -1.0, 7.0]]
        bad += [[], [0, 0, 0, 5], [0.0, 0.0, 0.0, 0.0], [1, 2, 3], [1, 2, 3, 4, 5], [-0.0, -0.0, 0.0, 1.0]]
    elif op == "texture.rotate_quarter":
        for a in (90.0, 180.0, 270.0):
            for u, v in ((0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (0.5, 0.5), (0.25, 0.75), (0.125, 0.625), (2.0, -1.0)):
                ok.append([a, u, v])
        bad += [[], [90, 0], [90, 0, 0, 0], [0, 0.5, 0.5], [360, 0.5, 0.5], [45, 0.5, 0.5], [-90, 0.5, 0.5], [91, 0.5, 0.5], [89.5, 0.5, 0.5], [450, 0.5, 0.5], [180.5, 0.5, 0.5]]
    else:
        raise ValueError(op)
    ok = [[float(x) for x in c] for c in ok]
    bad = [[float(x) for x in c] for c in bad]
    return ok, bad


TIE_PAIRS = [(a / 8.0, b / 8.0) for a in range(9) for b in range(9)]


def terms(op, v):
    """(chroma, secondary, offset, sector-position) exact values of the colour construction"""
    h, s2, s3 = [F(x) for x in v]
    if op == "colour.from_hls":
        c = (1 - abs(2 * s2 - 1)) * s3
        m = s2 - c / 2
    else:
        c = s2 * s3
        m = s3 - c
    hh = (h if h != 360 else F(0)) / 60
    sector = int(math.floor(hh))
    xx = c * (1 - abs(hh - 2 * (sector // 2) - 1))
    return c, xx, m, hh


def tie_in(op, v):
    """None when no channel value is near a rounding tie; 'exact' when a channel is exactly a tie and every intermediate value is a small dyadic rational
    (double arithmetic is then exact, so the result must be the rounded-up value); 'near' for a near-tie that is not exact (dropped from the corpus)"""
    c, xx, m, hh = terms(op, v)
    vals = [c + m, xx + m, m]
    hit = [x for x in vals if abs((x * 255) % 1 - Fr(1, 2)) < Fr(1, 10 ** 7)]
    if not hit:
        return None
    exact_tie = all((x * 255) % 1 == Fr(1, 2) or abs((x * 255) % 1 - Fr(1, 2)) >= Fr(1, 10 ** 7) for x in vals)
    if exact_tie and all(dyadic(t) for t in (c, xx, m, hh)) and all(dyadic(F(x)) for x in v[1:]) and dyadic(F(v[0]) / 60):
        return "exact"
    return "near"


def boundary_margins(op, v):
    """channel values (exact) under perturbations of 0.1 percent of one term: list of (kind, sign, [three channel levels])"""
    c, xx, m, hh = terms(op, v)
    out = []
    for sg in (1, -1):
        k = 1 + sg * Fr(1, 1000)
        sector = int(math.floor(hh if F(v[0]) != 360 else 0))
        base = [(c, xx, 0), (xx, c, 0), (0, c, xx), (0, xx, c), (xx, 0, c), (c, 0, xx)][sector]
        sec = [(1, 0), (0, 1), (0, 1), (1, 0), (1, 0), (0, 1)]
        def chans(cc, xs, mm):
            rgb = [(cc, xs, 0), (xs, cc, 0), (0, cc, xs), (0, xs, cc), (xs, 0, cc), (cc, 0, xs)][sector]
            return [r + mm for r in rgb]
        out.append(("chroma", sg, chans(c * k, xx * k, m)))
        if op == "colour.from_hls":
            cp = c * k
            out.append(("chroma_offset", sg, chans(cp, xx * k, F(v[1]) - cp / 2)))
        else:
            cp = c * k
            out.append(("chroma_offset", sg, chans(cp, xx * k, F(v[2]) - cp)))
        out.append(("offset", sg, chans(c, xx, m * k)))
        out.append(("secondary", sg, chans(c, xx * k, m)))
    return out


def near_boundary_cases(op):
    """inputs whose channels lie 0.01 to 0.2 levels from a rounding boundary, chosen so that each single 0.1 percent error of the chroma, the
    chroma with its dependent offset, the offset or the secondary term, in either direction, changes a whole channel value; three per kind and direction"""
    need = {(k, sg): 0 for k in ("chroma", "chroma_offset", "offset", "secondary") for sg in (1, -1)}
    chosen = []
    cand = []
    for h in (0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330, 15, 45, 75, 105, 135, 165, 195, 225, 255, 285, 315, 345):
        for a in range(1, 101):
            for b in range(1, 101):
                cand.append([float(h), a / 100.0, b / 100.0])
    for v in cand:
        if min(need.values()) >= 3:
            break
        if tie_in(op, v) is not None or oracle(op, v) is None:
            continue
        base = oracle(op, v)
        got = False
        for kind, sg, ch in boundary_margins(op, v):
            if need[(kind, sg)] >= 3:
                continue
            if [float(int(math.floor(x * 255 + Fr(1, 2)))) for x in ch] == base:
                continue
            need[(kind, sg)] += 1
            got = True
        if got:
            chosen.append(v)
    assert min(need.values()) >= 3, (op, need)
    return chosen


EXACT_OPS = {"arrange.align_left", "arrange.align_right", "arrange.align_top", "arrange.align_bottom", "arrange.align_centres_across", "arrange.align_centres_up",
             "arrange.distribute_across", "arrange.distribute_up", "arrange.flip_left_right", "arrange.flip_top_bottom", "stack.to_front", "stack.forward", "stack.backward",
             "stack.to_back", "select.add", "select.toggle", "select.remove", "lock.axis_red", "lock.axis_green", "lock.axis_blue", "lock.arrow_key", "snap.half_circle",
             "draw.rectangle_from_centre", "draw.ellipse_from_centre", "draw.square_from_corner", "colour.pack_rgb", "measure.area_sum", "select.window", "section.reverse",
             "texture.rotate_quarter", "view.fit_page", "snap.grid"}


def dyadic(x):
    f = Fr(x)
    d = f.denominator
    return d & (d - 1) == 0 and d <= 2 ** 12 and abs(f) < 2 ** 20


def exact_case(op, v, out):
    """True when every number involved is a small dyadic rational, so double arithmetic with +, -, * and halving is exact and the result must equal the oracle bit for bit"""
    if op not in EXACT_OPS or not all(dyadic(x) for x in list(v) + list(out)):
        return False
    if op.startswith("arrange.distribute"):
        rs = rects(v)
        n = len(rs)
        if n >= 3:
            axis = 0 if op.endswith("across") else 1
            idx = sorted(range(n), key=lambda i: (rs[i][axis], i))
            span = F(rs[idx[-1]][axis]) + F(rs[idx[-1]][2 + axis]) - F(rs[idx[0]][axis])
            gap = (span - sum(F(r[2 + axis]) for r in rs)) / (n - 1)
            if not dyadic(gap):
                return False
    if op == "view.fit_page":
        if not (dyadic(F(v[2]) / F(v[0])) and dyadic(F(v[3]) / F(v[1]))):
            return False
    if op == "snap.grid":
        if not (dyadic(F(v[1]) / F(v[0])) and dyadic(F(v[2]) / F(v[0]))):
            return False
    return True


def again_for(op, v, out):
    """a second input made from the first result for operations where that is meaningful, else None"""
    fam = op.split(".")[0]
    if fam == "arrange":
        return list(out)
    if fam == "stack":
        n = int(v[0])
        m = int(v[n + 1])
        return [v[0]] + list(out) + [v[n + 1]] + list(v[n + 2:])
    if fam == "select":
        if op == "select.window":
            return None
        return [v[0]] + list(out)
    if op in ("lock.axis_red", "lock.axis_green", "lock.axis_blue"):
        return list(v[:3]) + list(out)
    if op == "lock.edge":
        return list(v[:6]) + list(out)
    if op == "lock.face":
        return list(v[:9]) + list(out)
    if op == "snap.half_circle":
        return list(out)
    if op == "snap.grid":
        return [v[0]] + list(out)
    if op == "draw.rectangle_from_centre":
        return [out[0] + out[2] / 2, out[1] + out[3] / 2, out[0] + out[2], out[1] + out[3]]
    if op == "section.reverse":
        return list(out)
    if op == "texture.rotate_quarter":
        return [v[0], out[0], out[1]]
    return None


def build_cases(op):
    ok, bad = cases_for(op)
    cs = []
    for v in ok:
        out = oracle(op, v)
        assert out is not None, (op, v)
        v2 = again_for(op, v, out)
        out2 = oracle(op, v2) if v2 is not None else None
        if v2 is not None:
            assert out2 is not None, (op, v, v2)
        cs.append((v, True, out, v2 or [], out2 or [], exact_case(op, v, out) and (v2 is None or exact_case(op, v2, out2))))
    for v in bad:
        assert oracle(op, v) is None, (op, v)
        cs.append((v, False, [], [], [], False))
    assert len(ok) >= 4 and len(bad) >= 2
    return cs


# ------------------------------------------------------------------------------------------------------------------ rows and emitted text
def lit(x):
    if x == int(x) and abs(x) < 1e15:
        return "%d.0" % int(x) if not (x == 0 and math.copysign(1, x) < 0) else "-0.0"
    return "%.17g" % x


def vec(v):
    return "{" + ", ".join(lit(x) for x in v) + "}"


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def load_register():
    rows = {}
    for prog in ("sketchup", "rhino", "grasshopper", "forma", "enscape"):
        text = subprocess.run(["git", "-C", ROOT, "show", "%s:parity/register/%s/CENSUS.jsonl" % (BASE_REF, prog)], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                rows[r["id"]] = r
    return rows


def feature(reg, rid):
    st = reg[rid]["statement"]
    m = re.match(r"Dino 8 provides (.*?) \((.*?)\) that does this: (.*?)\.?$", st)
    assert m, st
    return m.group(1), m.group(3)


def camel(s):
    return "".join(w.capitalize() for w in re.split(r"[._]", s))


CLAUSES = {
    "c1": "the operation is declared in the table of editing operations (the whole declared list is compared name by name), and a name outside the list is refused",
    "c2": "for every offered input the operation gives exactly the result of the closed form named in the statement (computed outside the program with exact rational arithmetic), including the edge cases of the list",
    "c3": "an input that is empty, of the wrong length, with a number that is not finite, outside the declared range or otherwise malformed is refused with a message that starts with the operation's name, and the result stays empty",
    "c4": "the closed form is applied again to its own result where that is meaningful (an idempotent, involutive or order-preserving relation named by the oracle) and gives the oracle's second result",
}


def row_objs(reg):
    out = []
    for i, (suf, op, fam, words) in enumerate(ROWS):
        rid = None
        for k in reg:
            if k.endswith("CENSUS-" + suf) and (("SKETCHUP" in k)):
                rid = k
        assert rid, suf
        name, does = feature(reg, rid)
        shape = {"arrange": "a list of rectangles x, y, w, h (y points up, w and h not below 0)",
                 "stack": "the list length n, n distinct whole identifiers from bottom to top, the count m and m moved identifiers that are in the list",
                 "select": "numbers that are whole identifiers: the clicked one first, then the current selection" if op != "select.window" else "two box corners x, y, x, y, the entity count and id, x, y, w, h of each entity",
                 }.get(fam, "its fixed list of numbers")
        statement = ("Dino 8 keeps the closed-form core of %s (%s) as the editing operation %s of its layout editing table: on %s it %s; it declares the operation by name, refuses malformed input (empty, wrong length, not finite or out of range) with a message that starts with the operation's name and an empty result, and gives the same answer as an exact rational computation for every offered input." % (
            name, does, op, shape, words))
        out.append({"id": rid, "suffix": suf, "op": op, "fam": fam, "name": name, "does": does, "words": words, "test": "FamCensusHundredTwo" + camel(op) + ("Key" + suf if op == "lock.arrow_key" else ""),
                    "split": "D8-SKETCHUP-SPLITB-%d" % (SPLIT0 + i), "statement": statement})
    return out


def emit(reg):
    rows = row_objs(reg)
    D = ["// GENERATED by tools/xo/family_harness/gen_censushundredtwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census102 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censushundredtwo_types.h"', "", "namespace fam_censushundredtwo {", ""]
    D.append("inline const std::vector<const char*> k_names = {" + ", ".join(q(n) for n in FAMILY_NAMES) + "};")
    D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    counts = {}
    for r in rows:
        cs = build_cases(r["op"])
        counts[r["id"]] = (sum(1 for c in cs if c[1]), sum(1 for c in cs if not c[1]), sum(1 for c in cs if c[3]))
        D.append("    {%s, %s, {" % (q(r["id"]), q(r["op"])))
        for v, ok, out, v2, out2, ex in cs:
            D.append("        {%s, %s, %s, %s, %s, %s}," % (vec(v), "true" if ok else "false", vec(out), vec(v2), vec(out2), "true" if ex else "false"))
        D.append("    }},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censushundredtwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censushundredtwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censushundredtwo_data.h through fam_censushundredtwo_support.h.",
         '#include "data/fam_censushundredtwo_data.h"', '#include "fam_censushundredtwo_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cl, fn in (("c1", "CheckDeclared"), ("c2", "CheckResults"), ("c3", "CheckRefusals"), ("c4", "CheckAgain")):
            T.append("  // clause: %s %s" % (r["id"], cl))
            T.append('  fam_censushundredtwo::%s("%s");' % (fn, r["id"]))
        T.append("}")
        T.append("")
    for r in rows:
        r["counts"] = counts[r["id"]]
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        okn, badn, againn = r["counts"]
        corpus = "fam_censushundredtwo_tests.cpp: %s offered %d inputs with the oracle's exact result, %d refused inputs, %d second applications to its own result (results of exactly representable inputs compared bit for bit), and for every accepted input one copy per position with a non-finite number and copies of the wrong length" % (r["op"], okn, badn, againn)
        notes = "P2 census102 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censushundredtwo_tests.cpp, tables from tools/xo/family_harness/gen_censushundredtwo.py (oracle: exact rational arithmetic, set algebra and list surgery written independently of the C++); clauses c1, c2, c3, c4 all asserted; narrowed to the closed form %s, remainder in open row %s" % (r["test"], r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "sketchup", "op": r["op"], "statement": r["statement"], "corpus": corpus,
                    "tolerance": {"class": "TOLERANCE", "threshold": "every result number within 1e-12 relative (absolute 1e-12 below 1) of the exact rational result; whole-number results (identifiers, colour channels, packed colour), result lengths and every result computed from small dyadic rationals exactly; a 0.1 percent change of any term of a closed form is far outside this"},
                    "clauses": [{"id": c, "text": CLAUSES[c]} for c in sorted(CLAUSES)],
                    "rest": "what the operation does in the application beyond this closed form (%s), the reference application's own behaviour, panel, shortcuts and file format, and equality of any displayed or edited result with it" % r["does"],
                    "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censushundredtwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censushundredtwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censushundredtwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT))
    print("rows", len(rows))
    sys.exit(bad)


if __name__ == "__main__":
    main()
