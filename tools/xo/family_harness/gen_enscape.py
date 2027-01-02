#!/usr/bin/env python3
"""Generator of the enscape family (wave 29, lane enscape): the oracle tables, the registered tests and the Register edit data of 16 open remainder rows of the
Enscape/Outscape renderer (decal pass, host units, photometric opening and lamp pose, per-pixel haze, ray-marched shafts, frame metering, texture sampling,
height texture normals, two-sided shading, clip planes and depth buffer, EXR/TGA tags, output path), each modelled by a function of
dino8-kernel/include/dino8/kernel/outscape_sq29.h.

Expected values come from this script only: every model below is written again here in plain Python from the statement (closed forms: projection, bilinear
reads, Moller-Trumbore, Beer-Lambert, Koschmieder, Henyey-Greenstein, central differences, matrix products, byte layouts of the EXR header and the TGA 2.0
extension area). Nothing is read back from the C++ under test, and no C++ function is called. The rows model the maths of the renderer stage only; nothing
here claims what a graphics card produces.

    python3 tools/xo/family_harness/gen_enscape.py

writes dino8-kernel/tests/extra/data/fam_enscape_data.h, dino8-kernel/tests/extra/fam_enscape_tests.cpp and tools/xo/family_harness/enscape_rows.json.
Python 3.9, standard library only."""
import json
import math
import os
import random
import struct

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INF = float("inf")
NAN = float("nan")
PI = math.pi
CASES = {}


def tolof(want, rel=1e-12):
    m = 1.0
    for w in want:
        if w == w and abs(w) != INF:
            m = max(m, abs(w))
    return rel * m


def case(row, label, group, want, tol=None, p=(), a=(), b=(), c=(), d=(), s=""):
    if tol is None:
        tol = tolof(want)
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, want=list(want), p=list(p), a=list(a), b=list(b), c=list(c), d=list(d), s=s))


# ----------------------------------------------------------------------------------------------------------------- vectors
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a):
    n = norm(a)
    return mul(a, 1.0 / n) if n > 0 else (0.0, 0.0, 0.0)
def clamp01(v): return 0.0 if v != v else min(max(v, 0.0), 1.0)
def flat(*pts): return [x for p in pts for x in p]


# ----------------------------------------------------------------------------------------------------------------- shared: units
UNITS = [("mm", 0.001), ("cm", 0.01), ("m", 1.0), ("km", 1000.0), ("in", 0.0254), ("ft", 0.3048), ("yd", 0.9144), ("mi", 1609.344)]
UNIT_NAMES = {"mm": 0, "millimetre": 0, "millimetres": 0, "millimeter": 0, "millimeters": 0, "cm": 1, "centimetre": 1, "centimetres": 1, "centimeter": 1,
              "centimeters": 1, "m": 2, "metre": 2, "metres": 2, "meter": 2, "meters": 2, "km": 3, "kilometre": 3, "kilometres": 3, "kilometer": 3,
              "kilometers": 3, "in": 4, "inch": 4, "inches": 4, "ft": 5, "foot": 5, "feet": 5, "yd": 6, "yard": 6, "yards": 6, "mi": 7, "mile": 7, "miles": 7}


# ================================================================================================================ decal pass
def decal_project(fr, p):
    c, r, u, d, w, h, dp = fr[0:3], fr[3:6], fr[6:9], fr[9:12], fr[12], fr[13], fr[14]
    if not (w > 0 and h > 0 and dp > 0) or not all(math.isfinite(x) for x in (w, h, dp)):
        return None
    if not all(math.isfinite(x) for x in p):
        return None
    q = sub(p, c)
    x, y, z = dot(q, r), dot(q, u), dot(q, d)
    if abs(x) > w / 2 or abs(y) > h / 2 or abs(z) > dp / 2:
        return None
    return (x / w + 0.5, 0.5 - y / h)


def read_image(b, adrop=0, cdrop=0):
    iw, ih = int(b[0]), int(b[1])
    texels = [tuple(b[2 + 4 * k:2 + 4 * k + 4]) for k in range(iw * ih)] if (len(b) - 2 == 4 * max(iw, 0) * max(ih, 0) and adrop == 0 and cdrop == 0) else []
    return iw, ih, texels


def sample_image(iw, ih, texels, u, v, bilinear):
    if iw < 1 or ih < 1 or len(texels) != iw * ih or not (math.isfinite(u) and math.isfinite(v)):
        return (0.0, 0.0, 0.0, 0.0)
    cl = lambda i, n: min(max(i, 0), n - 1)
    if not bilinear:
        i = cl(math.floor(u * iw), iw)
        j = cl(math.floor(v * ih), ih)
        return texels[j * iw + i]
    fx, fy = u * iw - 0.5, v * ih - 0.5
    x0, y0 = math.floor(fx), math.floor(fy)
    ax, ay = fx - x0, fy - y0
    out = []
    for ch in range(4):
        t = lambda x, y: texels[cl(y, ih) * iw + cl(x, iw)][ch]
        out.append((t(x0, y0) * (1 - ax) + t(x0 + 1, y0) * ax) * (1 - ay) + (t(x0, y0 + 1) * (1 - ax) + t(x0 + 1, y0 + 1) * ax) * ay)
    return tuple(out)


def decal_pass(surface, buf, fr, b, opacity, bilinear, fade_cos, adrop=0, cdrop=0):
    out = list(surface)
    n = len(surface) // 3
    if len(buf) // 7 != n:
        return out
    iw, ih, texels = read_image(b, adrop, cdrop)
    for i in range(n):
        px = buf[7 * i:7 * i + 7]
        if px[6] == 0:
            continue
        uv = decal_project(fr, tuple(px[0:3]))
        if uv is None:
            continue
        r, g, bl, al = sample_image(iw, ih, texels, uv[0], uv[1], bilinear)
        if fade_cos > 0:
            cosv = -dot(px[3:6], fr[9:12])
            fade = clamp01(cosv / min(fade_cos, 1.0))
        else:
            fade = 1.0
        k = clamp01(al * fade) * clamp01(opacity)
        for ch, dc in enumerate((r, g, bl)):
            out[3 * i + ch] = surface[3 * i + ch] + (dc - surface[3 * i + ch]) * k
    return out


WALL = [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 2.0, 1.0, 0.5]  # centre, right, up, dir, width, height, depth: a wall decal projected along +y
IMG2 = [2, 2, 1, 0, 0, 1.0, 0, 1, 0, 1.0, 0, 0, 1, 1.0, 1, 1, 1, 0.0]  # red, green / blue, white with alpha 0
IMG2B = [2, 2, 1, 0, 0, 1.0, 0, 1, 0, 0.5, 0, 0, 1, 1.0, 1, 1, 1, 0.25]  # alpha mix


def px(x, y, z, n=(0, -1, 0), cov=1):
    return [x, y, z, n[0], n[1], n[2], cov]


def run_decal(row, label, group, fr, img, surface, buf, opacity=1.0, bil=0, fade=0.0, adrop=0, cdrop=0):
    want = decal_pass(surface, buf, fr, img, opacity, bil, fade, adrop, cdrop)
    case(row, label, group, want, tol=1e-12, p=[opacity, bil, fade, adrop, cdrop], a=fr, b=img, c=surface, d=buf)


def gen_decal():
    rng = random.Random(610)
    surf = lambda n: [round(rng.uniform(0.05, 0.95), 3) for _ in range(3 * n)]
    # --- 0610: the decal drawn on the surfaces of the scene
    row = "D8-ENSCAPE-SPLITB-0610"
    pts = [(-0.75, 0.1, 0.25), (-0.25, 0.1, 0.25), (0.25, 0.1, 0.25), (0.75, 0.1, 0.25), (-0.75, 0.1, -0.25), (-0.25, 0.1, -0.25), (0.25, 0.1, -0.25), (0.75, 0.1, -0.25)]
    buf = [v for p_ in pts for v in px(*p_)]
    buf8 = list(buf)
    run_decal(row, "grid of 8 pixels on the wall, 2x2 image", 1, WALL, IMG2, surf(8), buf)
    pts2 = [(1.0, 0.25, 0.5), (-1.0, -0.25, -0.5), (1.0000001, 0.0, 0.2), (-0.5, 0.0, 0.2), (0.0, 0.0, 0.5000001), (-0.5, 0.2500001, 0.2), (0.5, 0.1, 0.2), (-0.5, -0.2500001, 0.2), (-1.5, 0.1, 0.2), (0.5, 0.0, -0.2)]
    buf = [v for p_ in pts2 for v in px(*p_)]
    run_decal(row, "box edges are inside, a hair beyond is outside", 1, WALL, IMG2, surf(10), buf)
    rot = [0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 1.0, 2.0, 1.0]  # a wall seen along +x: right = +y, up = +z, size 1 x 2
    pts3 = [(0.3, -0.25, 0.5), (0.3, 0.25, 0.5), (0.3, -0.25, -0.5), (0.3, 0.25, -0.5), (-0.4, 0.0, 0.0), (0.51, 0.0, 0.0), (0.2, 0.6, 0.0)]
    buf = [v for p_ in pts3 for v in px(*p_, n=(-1, 0, 0))]
    run_decal(row, "decal turned to project along +x, 1 wide and 2 high", 1, rot, IMG2, surf(7), buf)
    shifted = [2, 3, 1, 1, 0, 0, 0, 0, 1, 0, 1, 0, 2.0, 2.0, 2.0]
    buf = [v for p_ in [(2.5, 3.5, 1.4), (1.2, 3.0, 0.7), (2.9, 3.9, 2.0), (0.9, 3.0, 1.0), (2.0, 4.1, 1.0)] for v in px(*p_)]
    run_decal(row, "decal centred away from the origin", 1, shifted, IMG2, surf(5), buf)
    cov = [v for p_ in [(0.5, 0.0, 0.2), (0.5, 0.0, 0.2), (-0.5, 0.0, -0.2)] for v in px(*p_)]
    cov[6] = 0  # the first pixel is background
    run_decal(row, "a pixel that sees no surface keeps its colour", 2, WALL, IMG2, surf(3), cov)
    buf = [v for p_ in pts[:4] for v in px(*p_)]
    run_decal(row, "buffer shorter than the image: input unchanged", 2, WALL, IMG2, surf(8), buf)
    run_decal(row, "buffer longer than the image: input unchanged", 2, WALL, IMG2, surf(8), buf8 + px(0.1, 0.1, 0.1) + px(-0.1, 0.1, 0.0))
    run_decal(row, "buffer with one pixel more than the image: input unchanged", 2, WALL, IMG2, surf(8), buf8 + px(0.0, 0.1, 0.0))
    run_decal(row, "empty buffer and image", 2, WALL, [0, 0], [], [])
    OP = [2, 2, 1, 0, 0, 1.0, 0, 1, 0, 1.0, 0, 0, 1, 1.0, 1, 1, 0, 1.0]  # four opaque texels
    on_axis = {12: (0.0, 0.1, 0.2), 13: (-0.5, 0.1, 0.0), 14: (-0.5, 0.0, 0.2)}
    for idx, nm in ((12, "width"), (13, "height"), (14, "depth")):
        for val, vn in ((0.0, "0"), (-1.0, "negative"), (NAN, "NaN"), (INF, "infinite")):
            bad = list(WALL)
            bad[idx] = val
            run_decal(row, "box %s %s draws nothing" % (nm, vn), 2, bad, OP, surf(2), px(*on_axis[idx]) + px(-0.5, 0.1, 0.2))
    inside_ok = px(-0.5, 0.1, 0.2)
    run_decal(row, "the same pixel inside a sound box is drawn", 1, WALL, OP, surf(1), inside_ok)
    for k, nm in ((0, "x"), (1, "y"), (2, "z")):
        for val, vn in ((NAN, "NaN"), (INF, "infinite"), (-INF, "minus infinity")):
            p3 = [-0.5, 0.1, 0.2]
            p3[k] = val
            run_decal(row, "position %s %s draws nothing (wall frame)" % (nm, vn), 2, WALL, OP, surf(1), px(*p3))
            run_decal(row, "position %s %s draws nothing (turned frame)" % (nm, vn), 2, rot, OP, surf(1), px(*[(0.3 if i == 0 else 0.25) if i != k else val for i in range(3)]))
    two = [v for p_ in pts[:2] for v in px(*p_)]
    run_decal(row, "image with a wrong texel count draws nothing", 2, WALL, [2, 2, 1, 0, 0, 1.0], surf(2), two)
    run_decal(row, "an alpha plane one entry short draws nothing", 2, WALL, IMG2, surf(2), two, adrop=1)
    run_decal(row, "a colour plane one entry short draws nothing", 2, WALL, IMG2, surf(2), two, cdrop=1)
    run_decal(row, "an alpha plane one entry long draws nothing", 2, WALL, IMG2, surf(2), two, adrop=-1)
    run_decal(row, "a colour plane one entry long draws nothing", 2, WALL, IMG2, surf(2), two, cdrop=-1)
    run_decal(row, "both planes longer draw nothing", 2, WALL, IMG2, surf(2), two, adrop=-3, cdrop=-3)
    run_decal(row, "an image of width 0 draws nothing", 2, WALL, [0, 3], surf(2), two)
    run_decal(row, "an image of height 0 draws nothing", 2, WALL, [3, 0], surf(2), two)
    run_decal(row, "an image of 1 x 1 texel is read everywhere", 1, WALL, [1, 1, 0.3, 0.6, 0.9, 0.75], surf(2), two)
    run_decal(row, "an image of 1 x 3 texels", 1, WALL, [1, 3, 1, 0, 0, 1.0, 0, 1, 0, 1.0, 0, 0, 1, 1.0], surf(8), buf8)
    run_decal(row, "position not finite draws nothing", 2, WALL, IMG2, surf(2), px(NAN, 0.1, 0.0) + px(0.0, INF, 0.0))
    # --- 0601: the opacity on screen
    row = "D8-ENSCAPE-SPLITB-0601"
    pts = [(-0.75, 0.1, 0.25), (-0.25, 0.1, 0.25), (0.25, 0.1, 0.25), (0.75, 0.1, 0.25), (-0.75, 0.1, -0.25), (0.25, 0.1, -0.25)]
    buf = [v for p_ in pts for v in px(*p_)]
    s6 = surf(6)
    for op in (0.0, 1.0, 0.5, 0.25, 0.9):
        run_decal(row, "opacity %g over 6 pixels, image alpha 1, 0.5, 1 and 0.25" % op, 1, WALL, IMG2B, s6, buf, opacity=op)
    for op, lab in ((NAN, "NaN"), (2.0, "2"), (-1.0, "-1"), (INF, "infinity")):
        run_decal(row, "opacity %s counts as the nearest of 0 and 1 (NaN as 0)" % lab, 2, WALL, IMG2B, s6, buf, opacity=op)
    case(row, "opacity 0 image identical", 2, s6, tol=0.0, p=[0.0, 0, 0.0], a=WALL, b=IMG2B, c=s6, d=buf)
    # pixels the pass must leave alone: outside the box (along the width, the height and the depth), that see no surface, and a buffer of another length
    mixed = [(-0.25, 0.1, 0.25), (1.5, 0.1, 0.0), (0.75, 0.1, -0.25), (0.0, 0.4, 0.0), (-0.5, 0.1, 0.8), (-0.5, 0.1, 0.1), (0.0, -0.4, 0.2), (0.25, 0.1, -0.1)]
    mbuf = [v for p_ in mixed for v in px(*p_)]
    mbuf[6 + 7 * 5] = 0  # the sixth pixel is inside the box but sees no surface
    s8 = surf(8)
    for op in (1.0, 0.5):
        run_decal(row, "pixels outside the box or without a surface keep their colour, opacity %g" % op, 3, WALL, IMG2B, s8, mbuf, opacity=op)
    run_decal(row, "a buffer with fewer pixels than the image leaves it as it was", 3, WALL, IMG2B, s8, mbuf[:7 * 5], opacity=1.0)
    run_decal(row, "a buffer with more pixels than the image leaves it as it was", 3, WALL, IMG2B, s8[:18], mbuf[:7 * 7] + px(0.0, 0.1, 0.0), opacity=1.0)
    # --- 0617: bilinear reading and the grazing fade on a cylinder
    row = "D8-ENSCAPE-SPLITB-0617"
    cyl = [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0, 2.0, 2.0, 2.4]
    img = [3, 2] + [round(rng.uniform(0, 1), 3) for _ in range(6 * 4)]
    for k in range(6):
        img[2 + 4 * k + 3] = round(rng.uniform(0.4, 1.0), 3)
    angs = [-90, -60, -30, 0, 30, 60, 89, 90, 120, 180]
    buf = []
    for ang in angs:
        t = math.radians(ang)
        buf += px(math.sin(t), math.cos(t), 0.2, n=(math.sin(t), math.cos(t), 0.0))
    s10 = surf(10)
    run_decal(row, "cylinder, nearest, no fade", 1, cyl, img, s10, buf)
    run_decal(row, "cylinder, bilinear, no fade", 1, cyl, img, s10, buf, bil=1)
    for fc in (1.0, 0.5, 0.25, 2.0):
        run_decal(row, "cylinder, bilinear, fade cosine %g" % fc, 2, cyl, img, s10, buf, bil=1, fade=fc)
    run_decal(row, "cylinder, nearest, fade cosine 0.8, opacity 0.6", 2, cyl, img, s10, buf, opacity=0.6, bil=0, fade=0.8)
    buf2 = list(buf)
    buf2[3], buf2[4], buf2[5] = NAN, 0.0, 0.0
    run_decal(row, "a normal that is not a number fades to nothing", 2, cyl, img, s10, buf2, bil=1, fade=0.5)
    run_decal(row, "negative fade cosine counts as off", 2, cyl, img, s10, buf, bil=1, fade=-0.5)
    run_decal(row, "NaN fade cosine counts as off", 2, cyl, img, s10, buf, bil=1, fade=NAN)
    one = [1, 1, 0.2, 0.4, 0.6, 0.5]
    run_decal(row, "one texel image: every point reads it", 1, cyl, one, s10, buf, bil=1)
    # bilinear at texel centres, between texels and beyond the outermost centres on a flat wall
    img4 = [4, 3] + [round(rng.uniform(0, 1), 3) for _ in range(12 * 4)]
    xs = [-0.99, -0.875, -0.6, -0.375, 0.0, 0.2, 0.4, 0.99]
    zs = [0.45, 0.25, -0.25]
    buf = [v for z in zs for x in xs for v in px(x, 0.0, z)]
    run_decal(row, "bilinear on a flat wall over 24 points, 4x3 image", 1, [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 2.0, 1.0, 0.5], img4, surf(24), buf, bil=1)
    run_decal(row, "nearest on the same 24 points", 1, [0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 2.0, 1.0, 0.5], img4, surf(24), buf, bil=0)


# ================================================================================================================ 0611 typed size
def typed_size(iw, ih, tw, th, ui):
    if iw < 1 or ih < 1:
        w = h = 0.0
    else:
        aspect = iw / ih
        hw = math.isfinite(tw) and tw > 0
        hh = math.isfinite(th) and th > 0
        if hw and hh:
            w, h = tw, th
        elif hw:
            w, h = tw, tw / aspect
        elif hh:
            w, h = th * aspect, th
        else:
            w, h = 1.0, 1.0 / aspect
    f = UNITS[ui][1]
    return [w * f, h * f]


def gen_size():
    row = "D8-ENSCAPE-SPLITB-0611"
    for ui in range(8):
        case(row, "width 3 typed in %s on a 2:1 image" % UNITS[ui][0], 1, typed_size(200, 100, 3.0, 0.0, ui), p=[200, 100, 3.0, 0.0, ui])
    case(row, "height only, 4:3 image, feet", 1, typed_size(640, 480, -1.0, 6.0, 5), p=[640, 480, -1.0, 6.0, 5])
    case(row, "both given are used as given (inches)", 1, typed_size(200, 100, 5.0, 7.0, 4), p=[200, 100, 5.0, 7.0, 4])
    case(row, "neither given: 1 unit wide (feet)", 1, typed_size(300, 100, 0.0, 0.0, 5), p=[300, 100, 0.0, 0.0, 5])
    case(row, "neither given, metres", 1, typed_size(300, 100, 0.0, 0.0, 2), p=[300, 100, 0.0, 0.0, 2])
    case(row, "a tall image, width given in centimetres", 1, typed_size(100, 400, 25.0, 0.0, 1), p=[100, 400, 25.0, 0.0, 1])
    for lab, tw, th in (("width NaN", NAN, 2.0), ("width infinite", INF, 2.0), ("height negative", 2.0, -3.0), ("both zero", 0.0, 0.0), ("width negative, height NaN", -1.0, NAN)):
        case(row, "not given: " + lab, 2, typed_size(200, 100, tw, th, 5), p=[200, 100, tw, th, 5])
    case(row, "a width of 0.5 is given (below 1)", 1, typed_size(200, 100, 0.5, 0.0, 2), p=[200, 100, 0.5, 0.0, 2])
    case(row, "a height of 0.25 is given (below 1)", 1, typed_size(200, 100, 0.0, 0.25, 2), p=[200, 100, 0.0, 0.25, 2])
    case(row, "a tiny width 1e-9 is given", 1, typed_size(200, 100, 1e-9, 0.0, 2), p=[200, 100, 1e-9, 0.0, 2])
    case(row, "image width 0 gives a 0 x 0 decal", 2, typed_size(0, 100, 1.0, 1.0, 5), p=[0, 100, 1.0, 1.0, 5])
    case(row, "image height 0 gives a 0 x 0 decal", 2, typed_size(100, 0, 1.0, 1.0, 5), p=[100, 0, 1.0, 1.0, 5])
    case(row, "image 1 x 1 pixel is square", 2, typed_size(1, 1, 2.0, 0.0, 2), p=[1, 1, 2.0, 0.0, 2])


# ================================================================================================================ 0603 host units
def gen_units():
    row = "D8-ENSCAPE-SPLITB-0603"
    for name in ["mm", "MM", "Millimetre", "millimeters", "cm", "Centimetres", "centimeter", "m", "Metre", "metres", "METER", "meters", "km", "kilometre", "Kilometers",
                 "in", "Inch", "inches", "ft", "Foot", "FEET", "yd", "yard", "Yards", "YARD", "YARDS", "mi", "Mile", "miles", "  ft ", "\tInches\t", "kilometers", " ft", "ft ", " \t m \t ", "\t\tcm"]:
        key = name.strip(" \t").lower()
        case(row, "unit name '%s'" % name.replace("\t", "<tab>"), 1, [1.0, float(UNIT_NAMES[key])], tol=0.0, s=name)
    for name in ["", " ", " \t ", "furlong", "Z", "ZZ", "ft x", "x ft", "fe et", "meterss", "millimetre s", "feetx", "x", "inchs", "mile s", "kms", "mm.", "metre\n", "1", "cm2"]:
        case(row, "refused text '%s'" % name.replace("\n", "<nl>"), 1, [0.0, -1.0], tol=0.0, s=name)
    rng = random.Random(603)
    for ui, (nm, f) in enumerate(UNITS):
        mat = [round(rng.uniform(0.1, 9), 3) for _ in range(6)] + [round(rng.uniform(-180, 180), 1)]
        snd = [round(rng.uniform(-9, 9), 3) for _ in range(3)] + [round(rng.uniform(0.5, 4), 3), round(rng.uniform(5, 40), 3), round(rng.uniform(-30, 5), 1)]
        want = [m * f for m in mat[:6]] + [mat[6]] + [snd[0] * f, snd[1] * f, snd[2] * f, snd[3] * f, snd[4] * f, snd[5]]
        case(row, "material and sound lengths in %s" % nm, 2, want, p=[ui], a=mat, b=snd)
    want = [0.0] * 7 + [0.0] * 6
    case(row, "all zero stays zero", 2, want, tol=0.0, p=[5], a=[0.0] * 7, b=[0.0] * 6)
    case(row, "angle and level are not lengths (feet)", 2, [0.3048, 0.6096, 0.0, 0.0, 0.0, 0.0, -720.5] + [0.0, 0.0, 0.0, 0.0, 0.0, -12.25], p=[5], a=[1.0, 2.0, 0, 0, 0, 0, -720.5], b=[0, 0, 0, 0, 0, -12.25])


# ================================================================================================================ photometric
IES_V = [0, 30, 60, 90, 120, 150, 180]
IES_H = [0, 90, 180, 270, 360]


def make_table(seed, scale=1000.0):
    rng = random.Random(seed)
    t = []
    first = [round(rng.uniform(0.6, 1.0) * scale, 1)]
    for hi in range(len(IES_H)):
        row = [0.0] * len(IES_V)
        for vi in range(len(IES_V)):
            row[vi] = round(rng.uniform(0.0, 1.0) * scale, 1)
        t.append(row)
    for vi in (0, len(IES_V) - 1):
        for hi in range(len(IES_H)):
            t[hi][vi] = t[0][vi]
    t[4] = list(t[0])  # 360 = 0
    return t


def layout_fold(h, H):
    """Type C layouts by the first and last horizontal angle (range ends within 1e-9 degrees): 0 to 90 mirrors about the 0-180 and the 90-270 planes, 0 to 180 about the 0-180 plane,
    90 to 270 about the 90-270 plane; a single angle or any other range is read as it stands. h is in [0, 360). Written with remainders, not with the branches of the code."""
    if len(H) < 2:
        return h
    def at(a, b):
        return abs(H[0] - a) <= 1e-9 and abs(H[-1] - b) <= 1e-9
    dist0 = abs(((h + 180.0) % 360.0) - 180.0)  # angular distance from the 0 degree direction, 0 to 180
    if at(0, 90):
        return min(dist0, 180.0 - dist0)
    if at(0, 180):
        return dist0
    if at(90, 270):
        return h if 90.0 <= h <= 270.0 else (180.0 - h) % 360.0
    return h


def candela_at(table, v, h, V=None, H=None):
    """A type C table over horizontal angles H (rows) and vertical angles V (columns): bilinear, h folded into [0, 360), then by the layout the first and last horizontal angle declare (layout_fold) and then limited
    to the first and last horizontal angle, nothing outside the vertical range (a tolerance of 1e-9 degrees at both ends)."""
    V = IES_V if V is None else V
    H = IES_H if H is None else H
    if len(V) == 0 or len(H) == 0:
        return 0.0
    if v < V[0] - 1e-9 or v > V[-1] + 1e-9:
        return 0.0
    hh = math.fmod(h, 360.0)
    if hh < 0:
        hh += 360.0
    hh = layout_fold(hh, H)
    hh = min(max(hh, H[0]), H[-1])
    h1 = 0
    while h1 + 1 < len(H) - 1 and H[h1 + 1] < hh:
        h1 += 1
    h2 = min(h1 + 1, len(H) - 1)
    th = 0.0 if H[h2] == H[h1] else (hh - H[h1]) / (H[h2] - H[h1])
    v1 = 0
    while v1 + 1 < len(V) - 1 and V[v1 + 1] < v:
        v1 += 1
    v2 = min(v1 + 1, len(V) - 1)
    tv = 0.0 if V[v2] == V[v1] else (v - V[v1]) / (V[v2] - V[v1])
    a = table[h1][v1] * (1 - tv) + table[h1][v2] * tv
    b = table[h2][v1] * (1 - tv) + table[h2][v2] * tv
    return a * (1 - th) + b * th


def ies_p(ok, units, w, l, hgt):
    return [1.0 if ok else 0.0, units, w, l, hgt]


def ies_cd(table):
    return [x for row in table for x in row]


def opening_metres(ok, units, w, l, hgt):
    if not ok or units not in (1, 2):
        return None
    f = 0.3048 if units == 1 else 1.0
    return (w * f, l * f, hgt * f)


def opening_area(ok, units, w, l, hgt):
    o = opening_metres(ok, units, w, l, hgt)
    if o is None:
        return NAN
    mx = lambda a: a if (a != a or a > 0.0) else 0.0
    return mx(o[0]) * mx(o[1])


LAYOUT_SYM = [(0, 90), (1e-9, 90), (1e-9, 180), (0, 180), (90, 270), (0, 90 + 5e-10), (5e-10, 90), (0, 180 + 5e-10), (90 - 5e-10, 270), (90, 270 + 5e-10), (0, 90 - 5e-10)]
LAYOUT_NEAR = [(0, 89),
               (0, 90 + 2e-9), (2e-9, 90), (0, 180 + 2e-9), (2e-9, 180), (90 - 2e-9, 270), (90, 270 + 2e-9), (0, 91), (1, 90), (0, 90 + 5e-7), (5e-7, 90), (0, 179), (0, 181), (1, 180), (0, 180 + 5e-7), (5e-7, 180), (90, 269), (90, 271), (89, 270), (91, 270),
               (90, 270 + 5e-7), (90 - 5e-7, 270), (-90, 270), (0, 359), (1, 360)]


def gen_opening():
    row = "D8-ENSCAPE-SPLITB-0606"
    tab = make_table(606)
    qs = [(0.0, 0.0), (30.0, 45.0), (45.0, 100.0), (60.0, 270.0), (75.0, 400.0), (89.9, 10.0), (90.0, 10.0), (100.0, 10.0), (15.0, -80.0), (59.9, 359.0), (0.0, 123.0)]
    def run(label, group, ok, units, w, l, hgt, qlist, t=tab, V=None, H=None):
        V = IES_V if V is None else V
        H = IES_H if H is None else H
        area = opening_area(ok, units, w, l, hgt)
        om = opening_metres(ok, units, w, l, hgt) or (NAN, NAN, NAN)
        want = [om[0], om[1], om[2], area]
        for v, h in qlist:
            if not (area > 0) or not math.isfinite(v) or not math.isfinite(h):
                want.append(NAN)
                continue
            want.append(0.0 if v >= 90.0 else candela_at(t, v, h, V, H) / (area * math.cos(math.radians(v))))
        case(row, label, group, want, tol=tolof([x for x in want if x == x and abs(x) != INF], 1e-12), p=ies_p(ok, units, w, l, hgt), a=V, b=H, c=ies_cd(t), d=[x for q in qlist for x in q])
    run("opening in feet 2 x 3", 1, True, 1, 2.0, 3.0, 0.5, qs)
    run("opening in metres 0.6 x 0.6", 1, True, 2, 0.6, 0.6, 0.0, qs)
    run("one foot square is 0.09290304 square metres", 1, True, 1, 1.0, 1.0, 0.0, qs[:3])
    run("opening 3.280839895 ft x 1 ft", 1, True, 1, 3.280839895, 1.0, 0.0, qs[:3])
    run("a side of 0 (point source) gives area 0 and no luminance", 2, True, 2, 0.0, 0.5, 0.0, qs[:3])
    run("the other side 0", 2, True, 2, 0.5, 0.0, 0.0, qs[:3])
    run("negative sides count as no rectangle", 2, True, 2, -0.5, -0.5, 0.0, qs[:3])
    run("another unit type gives NaN", 2, True, 3, 1.0, 1.0, 0.0, qs[:3])
    run("units type 0 gives NaN", 2, True, 0, 1.0, 1.0, 0.0, qs[:3])
    run("a profile that did not parse gives NaN", 2, False, 2, 1.0, 1.0, 0.0, qs[:3])
    run("direction not finite gives NaN", 2, True, 2, 1.0, 1.0, 0.0, [(NAN, 0.0), (0.0, NAN), (INF, 0.0), (10.0, INF), (-INF, 3.0), (10.0, -INF)])
    run("a side that is not a number gives NaN", 2, True, 2, NAN, 0.5, 0.0, qs[:3])
    run("the other side not a number gives NaN", 2, True, 2, 0.5, NAN, 0.0, qs[:3])
    run("a side that is negative infinity counts as 0", 2, True, 2, -INF, 0.5, 0.0, qs[:3])
    run("directions at and around 90 degrees and below 0", 2, True, 2, 0.6, 0.6, 0.0, [(89.5, 20.0), (89.999, 20.0), (90.0, 20.0), (90.001, 20.0), (91.0, 20.0), (-10.0, 20.0), (-0.001, 20.0), (180.0, 0.0), (0.0, 0.0), (30.0, 0.0), (30.0, 360.0), (30.0, -360.0), (30.0, 720.0)])
    run("a very wide opening 4 x 0.01 feet", 1, True, 1, 4.0, 0.01, 0.0, qs[:4])
    rng = random.Random(6060)
    def rtab(nh, nv):
        return [[round(rng.uniform(5, 900), 1) for _ in range(nv)] for _ in range(nh)]
    # tables of other shapes: two angles each way, irregular spacing, a horizontal range that does not start at 0, and 80 degrees as the last vertical angle
    T2V, T2H = [0, 80], [0, 360]
    t2 = rtab(2, 2)
    T3V, T3H = [0, 40, 80], [10, 100, 300]
    t3 = rtab(3, 3)
    T4V, T4H = [0, 20, 50, 80], [0, 45, 360]
    t4 = rtab(3, 4)
    T5V, T5H = [0, 25, 50, 75, 80], [0, 72, 144, 216, 288, 360]
    t5 = rtab(6, 5)
    def grid(V, H):
        qs_ = [(v, h) for v in V for h in H]
        qs_ += [((V[i] + V[i + 1]) / 2.0, (H[j] + H[j + 1]) / 2.0) for i in range(len(V) - 1) for j in range(len(H) - 1)]
        qs_ += [(V[0], 0.0), (V[-1], 0.0), (V[0], -0.0), (V[-1] / 3.0, 0.5), (V[-1] / 3.0, 359.5), (V[-1] / 3.0, -0.5), (V[-1] / 3.0, 360.0), (V[-1] / 3.0, 720.0), (V[-1] / 3.0, 725.0),
                (V[-1] / 2.0, 1.0), (V[-1] / 2.0, 5.0), (V[-1] / 2.0, 355.0), (V[-1] / 2.0, 100.0), (V[-1] / 2.0, 180.0), (V[-1] / 2.0, 270.0), (V[-1] * 0.9, 33.3)]
        return qs_
    for nm, V, H, tt in (("2 x 2 table", T2V, T2H, t2), ("3 x 3 table with h from 10 to 300", T3V, T3H, t3), ("3 x 4 table", T4V, T4H, t4), ("6 x 5 table", T5V, T5H, t5)):
        run("table reads: " + nm, 3, True, 2, 0.6, 0.6, 0.0, grid(V, H), t=tt, V=V, H=H)
    # tables with a single angle in one direction (one column: a lamp read at one vertical angle; one row: rotationally symmetric) and with a repeated angle (a hard step)
    def qgrid(V, H):
        hs = sorted(set([h for h in H] + [0.0, 17.0, 90.0, 123.4, 359.0, 360.0, -45.0]))
        vs = sorted(set([v for v in V] + [(V[0] + V[-1]) / 2.0]))
        return [(v, h) for v in vs for h in hs]
    for nm, V, H in (("one vertical angle", [0], [0, 180, 360]), ("one horizontal angle", [0, 40, 80], [0]), ("one angle each way", [0], [0]),
                     ("a repeated horizontal angle", [0, 40, 80], [0, 90, 90, 360]), ("a repeated vertical angle", [0, 40, 40, 80], [0, 120, 360]),
                     ("a repeated angle each way", [0, 30, 30, 80], [0, 90, 90, 200, 360]),
                     ("a repeated first horizontal angle", [0, 40, 80], [0, 0, 360]), ("a repeated first vertical angle", [0, 0, 40, 80], [0, 180, 360]), ("two angles close together", [0, 40, 40.5, 80], [0, 100, 100.25, 360])):
        tt = rtab(len(H), len(V))
        run("table reads: " + nm, 3, True, 2, 0.6, 0.6, 0.0, qgrid(V, H), t=tt, V=V, H=H)
    # the first two horizontal angles equal (a hard step at the start); the range 0 to 50 is none of the symmetric layouts, so the table is read as it stands
    lrng2 = random.Random(6062)  # an own generator: the tables of the cases above and below stay as they were
    def ltab(nh, nv):
        return [[round(lrng2.uniform(5, 900), 1) for _ in range(nv)] for _ in range(nh)]
    # the horizontal ranges next to the three symmetric layouts (0 to 90, 0 to 180, 90 to 270) and the tolerance at their ends: each is read as it stands, held between its
    # first and last angle; a range that starts below 0 and a type C table whose vertical angles run from -90 to 90 are read the same way
    lq = [(v, h) for v in (20.0, 50.0) for h in (0.0, 30.0, 60.0, 89.5, 100.0, 150.0, 179.5, 200.0, 250.0, 269.5, 300.0, 330.0, 359.5, -20.0)]
    # the symmetric layouts of a type C table: the horizontal angle is mirrored into the stored range; read over the whole circle and beyond, at the mirror planes and next to them
    sq = [(v, h) for v in (0.0, 20.0, 50.0, 80.0) for h in (0.0, 15.0, 45.0, 89.0, 90.0, 91.0, 135.0, 165.0, 179.0, 180.0, 181.0, 225.0, 269.0, 270.0, 271.0, 300.0, 345.0, 359.0, 360.0, 450.0, -15.0, -100.0, -200.0)]
    for lo, hi in LAYOUT_SYM:
        for nh in (2, 3, 5):
            Hs = [lo + (hi - lo) * i / (nh - 1.0) for i in range(nh)]
            run("a type C table with horizontal angles %g to %g, %d angles" % (lo, hi, nh), 3, True, 2, 0.6, 0.6, 0.0, sq, t=ltab(nh, 3), V=[0, 40, 80], H=Hs)
    for lo, hi in LAYOUT_NEAR:
        mid = (lo + hi) / 2.0
        run("a table with horizontal angles %g, %g, %g is read as it stands" % (lo, mid, hi), 3, True, 2, 0.6, 0.6, 0.0, lq, t=ltab(3, 3), V=[0, 40, 80], H=[lo, mid, hi])
    run("a table with horizontal angles 0 and 89 only", 3, True, 2, 0.6, 0.6, 0.0, lq, t=ltab(2, 3), V=[0, 40, 80], H=[0, 89])
    run("a table with horizontal angles 90 and 271 only", 3, True, 2, 0.6, 0.6, 0.0, lq, t=ltab(2, 3), V=[0, 40, 80], H=[90, 271])
    run("a table with vertical angles -90, 0, 90 and horizontal angles -90, 0, 90", 3, True, 2, 0.6, 0.6, 0.0,
        [(v, h) for v in (-60.0, -10.0, 0.0, 45.0, 89.0) for h in (0.0, 45.0, 90.0, 120.0, 200.0, 350.0, -30.0)], t=ltab(3, 3), V=[-90, 0, 90], H=[-90, 0, 90])
    t0 = [[100.0, 200.0, 300.0, 400.0], [10.0, 20.0, 30.0, 40.0], [500.0, 600.0, 700.0, 800.0]]
    run("a table whose first two horizontal angles are equal, read at and between them", 3, True, 2, 0.6, 0.6, 0.0,
        [(v, h) for v in (0.0, 15.0, 40.0, 75.0) for h in (0.0, 10.0, 25.0, 50.0, 60.0, 360.0)], t=t0, V=[0, 20, 50, 80], H=[0, 0, 50])
    run("a table whose first two horizontal angles are 20 and equal, read below, at and above them", 3, True, 2, 0.6, 0.6, 0.0,
        [(v, h) for v in (10.0, 60.0) for h in (-5.0, 5.0, 20.0, 30.0, 45.0, 60.0)], t=[[100.0, 200.0, 300.0], [1.0, 2.0, 3.0], [50.0, 70.0, 90.0]], V=[0, 30, 60], H=[20, 20, 60])
    run("a table whose first two horizontal angles are equal, read between two vertical angles of different rows", 3, True, 2, 0.6, 0.6, 0.0,
        [(5.0, 0.0), (10.0, 0.0), (5.0, 25.0)], t=[[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]], V=[0, 10], H=[0, 0, 45])
    run("a table whose last two vertical angles are equal, read just beyond them (inside the 1e-9 tolerance)", 3, True, 2, 0.6, 0.6, 0.0, [(80.0 + 5e-10, 20.0), (80.0 + 5e-10, 200.0), (80.0, 20.0), (79.0, 20.0), (80.0 + 2e-9, 20.0)], t=rtab(3, 4), V=[0, 40, 80, 80], H=[0, 180, 360])
    run("a table read at its repeated angles exactly", 3, True, 2, 0.6, 0.6, 0.0, [(40.0, 90.0), (40.0, 100.0), (30.0, 90.0), (30.0, 200.0), (0.0, 90.0)], t=rtab(5, 4), V=[0, 30, 30, 80], H=[0, 90, 90, 200, 360])
    edges = [(-1e-9, 20.0), (-5e-10, 20.0), (-5e-8, 20.0), (-2e-9, 20.0), (80.0 + 1e-9, 20.0), (80.0 + 5e-10, 20.0), (80.0 + 5e-8, 20.0), (80.0 + 2e-9, 20.0), (-1e-3, 20.0), (80.001, 20.0), (0.0, 20.0), (80.0, 20.0)]
    run("vertical range tolerance of 1e-9 degrees at both ends", 3, True, 2, 0.6, 0.6, 0.0, edges, t=t3, V=T3V, H=T3H)
    run("horizontal angles below the first and above the last are held at them", 3, True, 2, 0.6, 0.6, 0.0, [(40.0, 5.0), (40.0, 9.999), (40.0, 10.0), (40.0, 300.0), (40.0, 305.0), (40.0, 359.0), (40.0, 0.0), (40.0, -50.0)], t=t3, V=T3V, H=T3H)
    run("a slender opening 0.1 x 2 feet", 1, True, 1, 0.1, 2.0, 0.0, qs[:5])


def rotmat(yaw, pitch, roll):
    def rz(a): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); return [[c, -s, 0], [s, c, 0], [0, 0, 1]]
    def ry(a): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
    def rx(a): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); return [[1, 0, 0], [0, c, -s], [0, s, c]]
    def mm(A, B): return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return mm(rz(yaw), mm(ry(pitch), rx(roll)))


def lamp_candela(t, ang, d, V=None, H=None):
    if not all(math.isfinite(x) for x in d):
        return 0.0
    n = norm(d)
    if not n > 0:
        return 0.0
    d = mul(d, 1.0 / n)
    yaw, pitch, roll = [x if math.isfinite(x) else 0.0 for x in ang]
    R = rotmat(yaw, pitch, roll)
    loc = [sum(R[i][j] * d[i] for i in range(3)) for j in range(3)]  # R^T d
    v = math.degrees(math.atan2(math.hypot(loc[0], loc[1]), -loc[2]))
    h = math.degrees(math.atan2(loc[1], loc[0]))
    return candela_at(t, v, h, V, H)


def gen_pose():
    row = "D8-ENSCAPE-SPLITB-0607"
    tab = make_table(607)
    s2 = math.sqrt(0.5)
    dirs = [(0, 0, -1), (0, 0, -5), (1, 0, -1), (0, 1, -1), (-1, 0, -1), (0, -1, -1), (1, 1, -0.3), (-0.4, 0.8, -0.2), (1, 0, 0), (0, 1, 0), (0, 0, 1), (0.2, -0.9, -0.5), (-1, -1, -1)]
    def run(label, group, ang, ds):
        want = [lamp_candela(tab, ang, d) for d in ds]
        case(row, label, group, want, p=[1.0, 2, 0.5, 0.5, 0.0] + list(ang), a=IES_V, b=IES_H, c=ies_cd(tab), d=[x for d in ds for x in d])
    run("no rotation", 1, (0.0, 0.0, 0.0), dirs)
    for yaw in (30.0, 90.0, 180.0, 270.0, 450.0, -90.0, 45.0, 359.0):
        run("yaw %g about the vertical axis" % yaw, 1, (yaw, 0.0, 0.0), dirs)
    run("pitch 90: the lamp axis lies along the horizon", 1, (0.0, 90.0, 0.0), dirs)
    run("pitch -90", 1, (0.0, -90.0, 0.0), dirs)
    run("pitch 35", 1, (0.0, 35.0, 0.0), dirs)
    run("roll 90", 1, (0.0, 0.0, 90.0), dirs)
    run("roll -40", 1, (0.0, 0.0, -40.0), dirs)
    run("yaw 25, pitch 15, roll -60", 1, (25.0, 15.0, -60.0), dirs)
    run("yaw 200, pitch -70, roll 130", 1, (200.0, -70.0, 130.0), dirs)
    run("pitch 180: the lamp upside down", 1, (0.0, 180.0, 0.0), dirs)
    run("angles that are not finite count as 0", 2, (NAN, INF, -INF), dirs)
    run("directions that are zero or not finite give 0", 2, (30.0, 0.0, 0.0), [(0, 0, 0), (NAN, 0, -1), (0, INF, 0), (0, 0, -INF), (0, 0, -1)])
    run("a full turn restores the pattern", 2, (360.0, 0.0, 0.0), dirs)
    for lab, okf, vv, hh in (("a profile that did not parse gives 0 everywhere", 0.0, IES_V, IES_H), ("a profile without vertical angles gives 0", 1.0, [], IES_H), ("a profile without horizontal angles gives 0", 1.0, IES_V, [])):
        want = [0.0 for d in dirs]
        case(row, lab, 2, want, p=[okf, 2, 0.5, 0.5, 0.0, 0.0, 0.0, 0.0], a=vv, b=hh, c=ies_cd(tab) if (vv and hh) else ies_cd(tab), d=[x for d in dirs for x in d])
    t2 = [[300.0, 700.0], [450.0, 100.0]]
    for ang in ((0.0, 0.0, 0.0), (40.0, 0.0, 0.0), (0.0, 20.0, 0.0), (-130.0, 35.0, 80.0)):
        ds = [(0, 0, -1), (1, 0, -1), (-1, 0, -1), (0, 1, -2), (0, -1, -2), (1, 1, -3), (-1, 2, -4), (0.2, -0.1, -1), (1, 0, 0), (0, 0, 1)]
        want = [lamp_candela(t2, ang, d, [0, 180], [0, 360]) for d in ds]
        case(row, "a 2 x 2 table whose last row differs from the first, pose %s" % (ang,), 1, want, p=[1.0, 2, 0.5, 0.5, 0.0] + list(ang), a=[0, 180], b=[0, 360], c=ies_cd(t2), d=[x for d in ds for x in d])
    # a table whose first horizontal angle is repeated, read exactly at it (the direction along the lamp's own x axis has the horizontal angle 0)
    t3r, V3r, H3r = [[300.0, 520.0, 700.0], [300.0, 140.0, 700.0], [300.0, 910.0, 700.0]], [0, 90, 180], [0, 0, 360]
    for ang in ((0.0, 0.0, 0.0), (40.0, 0.0, 0.0), (0.0, 0.0, 25.0)):
        ds = [(1, 0, -1), (1, 0, 0), (2, 0, -1), (0, 1, -1), (-1, 0, -1), (1, 0.2, -3), (0.5, 0, -0.1)]
        want = [lamp_candela(t3r, ang, d, V3r, H3r) for d in ds]
        case(row, "a table whose first horizontal angle is repeated, pose %s" % (ang,), 1, want, p=[1.0, 2, 0.5, 0.5, 0.0] + list(ang), a=V3r, b=H3r, c=ies_cd(t3r), d=[x for d in ds for x in d])
    # tables whose horizontal range is next to a symmetric layout are read as they stand (columns at the lamp axis equal, so its horizontal angle does not matter)
    lv = [0, 60, 120, 180]
    ldirs = [(1, 0, -1), (0, 1, -1), (-1, 0, -1), (0, -1, -1), (1, 1, -0.3), (-0.4, 0.8, -0.2), (1, 0, 0), (0, 0, -1), (0, 0, 1), (0.2, -0.9, 0.5), (-1, -1, 1), (1.3, 0.4, 0.2)]
    lrng = random.Random(6070)
    for lo, hi in LAYOUT_NEAR + LAYOUT_SYM:
        mid = (lo + hi) / 2.0
        lt = [[round(lrng.uniform(5, 900), 1) for _ in lv] for _ in range(3)]
        for r in range(3):
            lt[r][0] = lt[0][0]
            lt[r][-1] = lt[0][-1]
        for ang in ((0.0, 0.0, 0.0), (75.0, 0.0, 0.0), (-130.0, 0.0, 0.0)):
            want = [lamp_candela(lt, ang, d, lv, [lo, mid, hi]) for d in ldirs]
            case(row, "a table with horizontal angles %g, %g, %g, yaw %g" % (lo, mid, hi, ang[0]), 1, want, p=[1.0, 2, 0.5, 0.5, 0.0] + list(ang), a=lv, b=[lo, mid, hi], c=ies_cd(lt), d=[x for d in ldirs for x in d])
    run("a lamp pitched 180 degrees sees the table backwards", 2, (0.0, 180.0, 0.0), [(0, 0, 1), (0.3, 0, 1), (0, 0, -1)])


# ================================================================================================================ 0608 haze
def haze(img, depth, enabled, V, density, air):
    out = list(img)
    if not enabled or len(depth) != len(img) // 3:
        return out
    if not (V > 0 and math.isfinite(V) and density > 0 and math.isfinite(density)):
        return out
    sigma = math.log(50.0) / V * density
    for i, d in enumerate(depth):
        if not math.isfinite(d):
            continue
        t = math.exp(-sigma * max(d, 0.0))
        for ch in range(3):
            out[3 * i + ch] = img[3 * i + ch] * t + air[ch] * (1 - t)
    return out


def gen_haze():
    row = "D8-ENSCAPE-SPLITB-0608"
    air = (0.55, 0.7, 0.95)
    img = [0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 0.8, 0.2, 0.1, 0.1, 0.4, 0.2, 0.9, 0.9, 0.3, 0.02, 0.5, 0.7]
    def run(label, group, depth, enabled=1, V=1000.0, dens=1.0, im=img, ai=air):
        want = haze(im, depth, enabled, V, dens, ai)
        case(row, label, group, want, p=[enabled, V, dens, ai[0], ai[1], ai[2]], a=im, b=depth)
    run("depths 0, 10, 100, 500, 2000, 8000 m, visibility 1000 m", 1, [0.0, 10.0, 100.0, 500.0, 2000.0, 8000.0])
    run("depth equal to the visibility keeps 2 percent", 1, [1000.0] * 6)
    run("a black and a white target at 250 m", 1, [250.0, 250.0, 0.0, 0.0, 0.0, 0.0])
    run("visibility 50 km", 1, [100.0, 1000.0, 5000.0, 20000.0, 50000.0, 150000.0], V=50000.0)
    run("visibility 200 m (dense haze)", 1, [5.0, 50.0, 200.0, 400.0, 800.0, 1600.0], V=200.0)
    run("density 2 doubles the extinction", 1, [10.0, 100.0, 300.0, 500.0, 700.0, 900.0], dens=2.0)
    run("density 0.5", 1, [10.0, 100.0, 300.0, 500.0, 700.0, 900.0], dens=0.5)
    run("visibility 1 m", 1, [0.1, 0.5, 1.0, 2.0, 3.0, 10.0], V=1.0)
    run("visibility 0.5 m", 1, [0.1, 0.5, 1.0, 2.0, 3.0, 10.0], V=0.5)
    run("a tiny density 1e-6 at 500 m", 1, [10.0, 100.0, 300.0, 500.0, 700.0, 900.0], dens=1e-6)
    run("another air colour", 1, [10.0, 100.0, 300.0, 500.0, 700.0, 900.0], ai=(1.0, 0.8, 0.2))
    run("background pixels keep their colour (infinite depth)", 2, [INF, 10.0, INF, 100.0, -INF, 500.0])
    run("depth not a number keeps the colour", 2, [NAN, NAN, 100.0, NAN, 10.0, 0.0])
    run("negative depth counts as 0", 2, [-5.0, -100.0, 0.0, 10.0, -0.001, 1.0])
    run("haze switched off", 2, [100.0, 200.0, 300.0, 400.0, 500.0, 600.0], enabled=0)
    for V in (0.0, -10.0, NAN, INF):
        run("visibility %s means no haze" % V, 2, [100.0, 200.0, 300.0, 400.0, 500.0, 600.0], V=V)
    for dn in (0.0, -1.0, NAN, INF):
        run("density %s means no haze" % dn, 2, [100.0, 200.0, 300.0, 400.0, 500.0, 600.0], dens=dn)
    run("depth buffer of another length", 2, [100.0, 200.0, 300.0])
    run("a depth buffer one entry longer than the image leaves it unchanged", 2, [100.0, 200.0, 300.0, 400.0, 500.0, 600.0, 700.0])
    run("a depth buffer twice as long as the image leaves it unchanged", 2, [50.0 * k for k in range(1, 13)])
    run("empty image", 2, [], im=[])


# ================================================================================================================ 0620 shaft
def lit_through_slit(w, sun, p):
    wp, wn, sc, sa, hw = w[0:3], w[3:6], w[6:9], w[9:12], w[12]
    sp = dot(sub(p, wp), wn)
    sd = dot(sun, wn)
    if sd == 0.0:
        return True
    t = -sp / sd
    if t < 0.0:
        return True
    hit = add(p, mul(sun, t))
    return abs(dot(sub(hit, sc), sa)) <= hw


def hg(g, cs):
    d = 1.0 + g * g - 2.0 * g * cs
    return (1.0 - g * g) / (4.0 * PI * d ** 1.5)


def march(fog, wall, sun, E, o, d, length, steps, dens=1.0):
    sS, sT, g = fog
    if steps < 1 or not (length > 0) or not (sS > 0) or not (sT > 0) or not (E > 0) or not (dens > 0) or not math.isfinite(dens):
        return 0.0
    sT, sS, dt = sT * dens, sS * dens, length / steps
    s = 0.0
    for k in range(steps):
        t = (k + 0.5) * dt
        if lit_through_slit(wall, sun, add(o, mul(d, t))):
            s += math.exp(-sT * t) * dt
    return sS * hg(g, dot(sun, d)) * E * s


SUNA = unit((0.3, 0.8, 0.5))
WALLA = [1.0, 0.5, 2.0, 0.0, 1.0, 0.0, 0.3, 0.5, 0.7, 1.0, 0.0, 0.0, 0.5]  # point, normal (0,1,0), slit centre, slit axis (1,0,0), half width
WALLB = [0.0, 0.5, 0.0, 0.0, 1.0, 0.0, 0.25, 0.5, 0.0, 1.0, 0.0, 0.0, 0.5]  # for the vertical sun: exact binary numbers


def lit_origin_x(t_mid, oy, d, wall=WALLA, sun=SUNA):
    """ox such that the sample at ray parameter t_mid lies exactly on the edge-free centre of the lit strip behind the wall."""
    y = oy + t_mid * d[1]
    ts = (wall[4] * 0 + wall[7] - y) / sun[1]
    hit_x_wanted = wall[6]
    x = hit_x_wanted - sun[0] * ts
    return round(x - t_mid * d[0], 3)


def gen_shaft():
    row = "D8-ENSCAPE-SPLITB-0620"
    d0 = unit((1.0, 0.05, 0.0))
    ox = lit_origin_x(5.0, -3.0, d0)
    ox_short = lit_origin_x(0.25, -3.0, d0)
    base = dict(fog=(0.02, 0.025, 0.6), wall=WALLA, sun=SUNA, E=80000.0, o=(ox, -3.0, 0.0), d=d0, length=10.0)
    def run(label, group, steps, tol=None, **kw):
        a = dict(base)
        a.update(kw)
        dens = a.pop("dens", 1.0)
        want = [march(a["fog"], a["wall"], a["sun"], a["E"], a["o"], a["d"], a["length"], steps, dens)]
        p = list(a["fog"]) + list(a["wall"]) + list(a["sun"]) + [a["E"]] + list(a["o"]) + list(a["d"]) + [a["length"], steps, dens]
        case(row, label, group, want, p=p, tol=tol)
        return want[0]
    for st in (1, 2, 3, 7, 16, 50, 333):
        run("march with %d steps" % st, 1, st)
    run("dense fog", 1, 40, fog=(0.2, 0.25, 0.0))
    run("density 2", 1, 40, dens=2.0)
    run("density 0.4", 1, 40, dens=0.4)
    run("density 3e-3 (below 1)", 1, 40, dens=3e-3)
    run("strongly forward scattering g = 0.9", 1, 40, fog=(0.02, 0.025, 0.9))
    run("backward scattering g = -0.7", 1, 40, fog=(0.02, 0.025, -0.7))
    run("sun brighter: radiance is proportional", 1, 40, E=160000.0)
    run("a sun of 0.5 lux (below 1)", 1, 40, E=0.5)
    run("a fog of scattering 0.3 and extinction 0.4", 1, 40, fog=(0.3, 0.4, 0.0))
    run("a thin fog of scattering 5e-4", 1, 40, fog=(5e-4, 6e-4, 0.0))
    run("camera ray in the lit half space in front of the wall", 1, 40, o=(-2.0, 2.0, 0.0), d=unit((1.0, -0.1, 0.0)), length=6.0)
    run("a narrower slit", 1, 60, wall=WALLA[:12] + [0.1])
    run("a ray that misses the beam is dark", 1, 40, o=(30.0, -3.0, 0.0), d=unit((1.0, 0.0, 0.0)), length=5.0, wall=WALLA[:12] + [0.01])
    run("a sun parallel to the wall is not blocked", 1, 20, sun=(1.0, 0.0, 0.0))
    run("a short ray of 0.5 m inside the beam", 1, 10, o=(ox_short, -3.0, 0.0), length=0.5)
    run("a ray of 0.9 m inside the beam", 1, 10, o=(ox_short, -3.0, 0.0), length=0.9)
    # a sample exactly on the wall plane (its distance to the sun side is 0) and one 0.25 m behind it, with the slit far away
    for lab, oy in (("a sample exactly on the wall plane", -2.0), ("a sample 0.25 m behind the wall", -2.25)):
        run(lab, 1, 5, o=(2.0, oy, 0.0), d=(0.0, 1.0, 0.0), length=5.0)
    # a vertical sun and exact binary numbers: a sample exactly at the edge of the slit is lit
    run("a sample exactly at the edge of the slit is lit", 1, 4, wall=WALLB, sun=(0.0, 1.0, 0.0), o=(0.5, -1.0, 0.0), d=(1.0, 0.0, 0.0), length=2.0, E=1000.0)
    run("the same ray moved a hair outside the slit edge", 1, 4, wall=WALLB, sun=(0.0, 1.0, 0.0), o=(0.5000001, -1.0, 0.0), d=(1.0, 0.0, 0.0), length=2.0, E=1000.0)
    run("the same ray moved a hair inside", 1, 4, wall=WALLB, sun=(0.0, 1.0, 0.0), o=(0.4999999, -1.0, 0.0), d=(1.0, 0.0, 0.0), length=2.0, E=1000.0)
    # the guards: every refusal on a geometry whose result would not be 0
    assert run("steps 0 gives 0", 2, 0) == 0.0
    run("steps negative gives 0", 2, -4)
    short = dict(o=(ox_short, -3.0, 0.0))
    nz = run("the same short-ray geometry with 20 steps is not 0", 1, 20, o=(ox_short, -3.0, 0.0), length=0.5)
    assert nz > 0
    for lab, kw in (("length 0", dict(length=0.0)), ("negative length", dict(length=-0.5)), ("negative length 5", dict(length=-5.0))):
        kw = dict(kw, o=(ox_short, -3.0, 0.0))
        run(lab + " gives 0", 2, 40, **kw)
    run("no scattering gives 0", 2, 40, fog=(0.0, 0.025, 0.0))
    run("negative scattering gives 0", 2, 40, fog=(-0.02, 0.025, 0.0))
    run("no extinction gives 0", 2, 40, fog=(0.02, 0.0, 0.0))
    run("negative extinction gives 0", 2, 40, fog=(0.02, -0.025, 0.0))
    run("no sun gives 0", 2, 40, E=0.0)
    run("negative sun gives 0", 2, 40, E=-5.0)
    run("density 0 gives 0", 2, 40, dens=0.0)
    run("negative density gives 0", 2, 40, dens=-1.0)
    run("density NaN gives 0", 2, 40, dens=NAN)
    run("density infinite gives 0", 2, 40, dens=INF)
    # a phase function that is 0 / 0 when the sun lies along (or against) the ray with g = 1 (or -1): every refusal must still give 0, not NaN
    for gv, sd, rd, nm in ((1.0, (0.0, 1.0, 0.0), (0.0, 1.0, 0.0), "g = 1, sun along the ray"), (-1.0, (0.0, 1.0, 0.0), (0.0, -1.0, 0.0), "g = -1, sun against the ray")):
        ob = dict(o=(ox_short, -3.0, 0.0), d=rd, sun=sd, length=0.5)
        run("%s: steps 0 gives 0" % nm, 2, 0, fog=(0.02, 0.025, gv), **ob)
        run("%s: length 0 gives 0" % nm, 2, 40, fog=(0.02, 0.025, gv), **dict(ob, length=0.0))
        run("%s: no scattering gives 0" % nm, 2, 40, fog=(0.0, 0.025, gv), **ob)
        run("%s: no extinction gives 0" % nm, 2, 40, fog=(0.02, 0.0, gv), **ob)
        run("%s: no sun gives 0" % nm, 2, 40, fog=(0.02, 0.025, gv), E=0.0, **ob)
        run("%s: density 0 gives 0" % nm, 2, 40, fog=(0.02, 0.025, gv), dens=0.0, **ob)
    lit1 = march(base["fog"], base["wall"], base["sun"], base["E"], base["o"], base["d"], base["length"], 1)
    assert lit1 > 0
    for st in (4000, 1500):
        ref = march(base["fog"], base["wall"], base["sun"], base["E"], base["o"], base["d"], base["length"], 300000)
        p = list(base["fog"]) + list(base["wall"]) + list(base["sun"]) + [base["E"]] + list(base["o"]) + list(base["d"]) + [base["length"], st, 1.0]
        case(row, "%d steps are within half a percent of a 300000-step reference" % st, 3, [ref], p=p, tol=5e-3 * ref)


# ================================================================================================================ 1804 frame metering
def lamp_frame(w, h, pitch, lumens, height, albedo):
    out = []
    ok = lambda v: v > 0 and math.isfinite(v)
    if w < 1 or h < 1 or not (ok(pitch) and ok(lumens) and ok(height)):
        return out
    I = lumens / (4.0 * PI)
    for y in range(h):
        for x in range(w):
            px_, py_ = (x + 0.5 - w / 2.0) * pitch, (y + 0.5 - h / 2.0) * pitch
            d = math.sqrt(px_ * px_ + py_ * py_ + height * height)
            L = albedo * (I * height / d ** 3) / PI
            out += [L, L, L]
    return out


def rec709(r, g, b): return 0.2126 * r + 0.7152 * g + 0.0722 * b


def auto_expose(frame, key=0.18):
    n = len(frame) // 3
    if n == 0:
        return 0.0, 1.0, list(frame)
    s = 0.0
    for i in range(n):
        s += math.log(1e-4 + max(rec709(*frame[3 * i:3 * i + 3]), 0.0))
    la = math.exp(s / n)
    scale = key / la if la > 0 else 1.0
    return la, scale, [x * scale for x in frame]


def mean_display(frame):
    n = len(frame) // 3
    tot = 0.0
    for i in range(n):
        l = rec709(*frame[3 * i:3 * i + 3])
        tot += l / (1.0 + l) if l > 0 else 0.0
    return tot / n


def gen_meter():
    row = "D8-ENSCAPE-SPLITB-1804"
    for lab, args in (("night room, one 800 lumen lamp", (5, 4, 0.5, 800.0, 2.5, 0.5)), ("a daylit-bright frame (100000 lumens)", (5, 4, 0.5, 100000.0, 2.5, 0.5)),
                      ("a thin 1 x 7 strip", (1, 7, 0.25, 1500.0, 3.0, 0.8)), ("a single pixel", (1, 1, 1.0, 300.0, 2.0, 0.3)), ("a wide 9 x 2 frame", (9, 2, 0.4, 60.0, 1.8, 0.9))):
        want = lamp_frame(*args)
        case(row, "lamp-lit floor: " + lab, 1, want, p=list(args))
    for lab, args in (("width 0", (0, 4, 0.5, 800.0, 2.5, 0.5)), ("height 0", (4, 0, 0.5, 800.0, 2.5, 0.5)), ("pitch 0", (4, 4, 0.0, 800.0, 2.5, 0.5)),
                      ("lumens 0", (4, 4, 0.5, 0.0, 2.5, 0.5)), ("lamp height negative", (4, 4, 0.5, 800.0, -2.5, 0.5)), ("lumens infinite", (4, 4, 0.5, INF, 2.5, 0.5)),
                      ("pitch NaN", (4, 4, NAN, 800.0, 2.5, 0.5))):
        case(row, "lamp-lit floor refused: " + lab, 2, lamp_frame(*args), p=list(args))
    def meter(label, group, frame, key=0.18):
        la, sc, ex = auto_expose(frame, 0.18 if key == -12345.0 else key)
        case(row, label, group, [la, sc] + ex, p=[key], a=frame, tol=tolof([la, sc] + ex, 1e-12))
    meter("grey frame 0.18 stays", 3, [0.18, 0.18, 0.18] * 4)
    meter("coloured pixels with the Rec.709 weights", 3, [0.5, 0.1, 0.02, 0.01, 0.2, 0.9, 0.3, 0.3, 0.3, 2.0, 1.0, 0.5])
    meter("black pixels stay finite (offset 1e-4)", 3, [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.4, 0.4, 0.4])
    meter("an all black frame", 3, [0.0] * 9)
    meter("negative luminances count as 0", 3, [-1.0, -1.0, -1.0, 0.3, 0.3, 0.3])
    meter("the default key 0.18 when none is given", 3, [0.4, 0.2, 0.1, 0.05, 0.3, 0.2, 2.0, 1.0, 0.5], key=-12345.0)
    meter("a custom key 0.5", 3, [0.05, 0.1, 0.02, 0.2, 0.2, 0.2], key=0.5)
    meter("a custom key 0.09", 3, [3.0, 2.0, 1.0, 0.5, 0.5, 0.5, 0.1, 0.2, 0.3], key=0.09)
    meter("one pixel", 3, [7.0, 3.0, 1.0])
    meter("an empty frame keeps scale 1", 3, [])
    # the night and the daylit frame come to the same display brightness; the darker one needs the larger scale
    night = lamp_frame(5, 4, 0.5, 800.0, 2.5, 0.5)
    day = lamp_frame(5, 4, 0.5, 100000.0, 2.5, 0.5)
    ln, sn, en = auto_expose(night)
    ld, sd, ed = auto_expose(day)
    dm = mean_display(ed) - mean_display(en)
    assert abs(dm) < 1e-5 and sn > sd
    case(row, "night and daylit frames: each mean display value and scale, the difference of the two means and the larger scale of the darker frame", 4, [mean_display(en), mean_display(ed), sn, sd, dm, 1.0], p=[800.0, 100000.0], tol=1e-9)


# ================================================================================================================ 1807 texture
def rot_inv_point(su, sv, rot, fu, fv):
    # surface point -> image point: undo the rotation about (1/2, 1/2) (counter-clockwise by rot with v up), then undo the flips
    th = math.radians(rot if math.isfinite(rot) else 0.0)
    r = (rot if math.isfinite(rot) else 0.0) % 360.0
    if r == 90.0: c, s = 0.0, 1.0
    elif r == 180.0: c, s = -1.0, 0.0
    elif r == 270.0: c, s = 0.0, -1.0
    else: c, s = math.cos(math.radians(r)), math.sin(math.radians(r))
    du, dv = su - 0.5, sv - 0.5
    ru, rv = c * du + s * dv, -s * du + c * dv
    if fu: ru = -ru
    if fv: rv = -rv
    return 0.5 + ru, 0.5 + rv


def wrapi(i, n, mode):
    if mode == 1: return min(max(i, 0), n - 1)
    if mode == 0: return i % n
    p = 2 * n
    m = i % p
    return m if m < n else p - 1 - m


def tex_read(tex, tw, th, u, v, mode, bil):
    if not bil:
        return tex[wrapi(math.floor(v * th), th, mode) * tw + wrapi(math.floor(u * tw), tw, mode)]
    fx, fy = u * tw - 0.5, v * th - 0.5
    x0, y0 = math.floor(fx), math.floor(fy)
    ax, ay = fx - x0, fy - y0
    t = lambda x, y: tex[wrapi(y, th, mode) * tw + wrapi(x, tw, mode)]
    return (t(x0, y0) * (1 - ax) + t(x0 + 1, y0) * ax) * (1 - ay) + (t(x0, y0 + 1) * (1 - ax) + t(x0 + 1, y0 + 1) * ax) * ay


def quad(tex, tw, th, ow, oh, rot, fu, fv, mode, bil, check=True):
    out = []
    if tw < 1 or th < 1 or len(tex) != tw * th:
        return out
    for y in range(oh):
        for x in range(ow):
            iu, iv = rot_inv_point((x + 0.5) / ow, 1.0 - (y + 0.5) / oh, rot, fu, fv)
            u, v = iu, 1.0 - iv
            if check and not bil:
                for val, n in ((u * tw, tw), (v * th, th)):
                    assert abs(val - round(val)) > 1e-6, "nearest read on a texel edge"
            if check and bil:
                pass
            out.append(tex_read(tex, tw, th, u, v, mode, bil))
    return out


def gen_texture():
    row = "D8-ENSCAPE-SPLITB-1807"
    rng = random.Random(1807)
    tex4 = [round(rng.uniform(0, 1), 3) for _ in range(16)]
    tex32 = [round(rng.uniform(0, 1), 3) for _ in range(6)]
    def run(label, group, tex, tw, th, ow, oh, rot=0.0, fu=0, fv=0, mode=1, bil=0):
        want = quad(tex, tw, th, ow, oh, rot, fu, fv, mode, bil)
        case(row, label, group, want, p=[tw, th, ow, oh, rot, fu, fv, mode, bil], a=tex, tol=1e-12)
    run("identity, 4x4 nearest", 1, tex4, 4, 4, 4, 4)
    run("identity, 4x4 bilinear", 1, tex4, 4, 4, 4, 4, bil=1)
    run("flip u", 1, tex4, 4, 4, 4, 4, fu=1)
    run("flip v", 1, tex4, 4, 4, 4, 4, fv=1)
    run("flip both", 1, tex4, 4, 4, 4, 4, fu=1, fv=1)
    for rot in (90.0, 180.0, 270.0, 450.0, -90.0, 720.0):
        run("rotate %g degrees, nearest" % rot, 1, tex4, 4, 4, 4, 4, rot=rot)
    run("rotate 90 and flip u", 1, tex4, 4, 4, 4, 4, rot=90.0, fu=1)
    run("rotate 90 and flip v, bilinear", 1, tex4, 4, 4, 4, 4, rot=90.0, fv=1, bil=1)
    run("rotate 270 and flip both", 1, tex4, 4, 4, 4, 4, rot=270.0, fu=1, fv=1)
    run("a 3x2 texture on a 6x4 quad", 1, tex32, 3, 2, 6, 4)
    run("a 3x2 texture rotated 90 on a 4x6 quad", 1, tex32, 3, 2, 4, 6, rot=90.0, bil=1)
    for mode, nm in ((0, "repeat"), (1, "clamp"), (2, "mirror")):
        run("rotate 30, nearest, %s" % nm, 2, tex4, 4, 4, 8, 8, rot=30.0, mode=mode)
        run("rotate 30, bilinear, %s" % nm, 2, tex4, 4, 4, 8, 8, rot=30.0, mode=mode, bil=1)
    run("rotate -50.5 and flip u, bilinear mirror", 2, tex4, 4, 4, 7, 5, rot=-50.5, fu=1, mode=2, bil=1)
    run("rotate 135 with flip v, nearest repeat", 2, tex32, 3, 2, 8, 7, rot=135.0, fv=1, mode=0)
    run("a 1 x 1 texture on a 3 x 3 quad", 1, [0.7], 1, 1, 3, 3, rot=33.0, mode=0, bil=1)
    run("a 1 x 1 texture on a 1 x 1 quad", 1, [0.7], 1, 1, 1, 1)
    run("a 1 x 3 texture on a 3 x 3 quad, nearest", 1, [0.1, 0.5, 0.9], 1, 3, 3, 3, rot=90.0)
    run("a 3 x 1 texture on a 3 x 3 quad, bilinear, mirror", 1, [0.1, 0.5, 0.9], 3, 1, 3, 3, rot=90.0, mode=2, bil=1)
    run("a quad of 1 x 4 pixels", 1, tex32, 3, 2, 1, 4, mode=0)
    run("a quad of 4 x 1 pixels", 1, tex32, 3, 2, 4, 1, mode=0, bil=1)
    run("angle NaN counts as 0", 2, tex4, 4, 4, 4, 4, rot=NAN)
    run("angle infinite counts as 0", 2, tex4, 4, 4, 4, 4, rot=INF, fu=1)
    case(row, "texture of the wrong size gives nothing", 2, [], p=[4, 4, 4, 4, 0.0, 0, 0, 1, 0], a=tex4[:15])
    case(row, "texture one entry too long gives nothing", 2, [], p=[4, 4, 4, 4, 0.0, 0, 0, 1, 0], a=tex4 + [0.5])
    case(row, "output of width 0 gives nothing", 2, [], p=[4, 4, 0, 4, 0.0, 0, 0, 1, 0], a=tex4)
    case(row, "output of height 0 gives nothing", 2, [], p=[4, 4, 4, 0, 0.0, 0, 0, 1, 0], a=tex4)
    case(row, "texture of height 0 gives nothing", 2, [], p=[4, 0, 4, 4, 0.0, 0, 0, 1, 0], a=[])
    case(row, "texture of width 0 gives nothing", 2, [], p=[0, 4, 4, 4, 0.0, 0, 0, 1, 0], a=[])
    case(row, "texture of width 0 and a stray entry gives nothing", 2, [], p=[0, 1, 4, 4, 0.0, 0, 0, 1, 0], a=[])


# ================================================================================================================ 1808 height texture
def htex_normals(codes, w, h, pitch, scale):
    if w < 1 or h < 1:
        return []
    n = w * h
    out = []
    ok = len(codes) == n and pitch > 0 and math.isfinite(pitch) and math.isfinite(scale)
    hts = [min(max(c, 0), 255) / 255.0 for c in codes] if len(codes) == n else []
    for y in range(h):
        for x in range(w):
            if not ok:
                out += [0.0, 0.0, 1.0]
                continue
            xm, xp, ym, yp = max(x - 1, 0), min(x + 1, w - 1), max(y - 1, 0), min(y + 1, h - 1)
            dx = (hts[y * w + xp] - hts[y * w + xm]) / ((xp - xm) * pitch) if xp > xm else 0.0
            dy = (hts[yp * w + x] - hts[ym * w + x]) / ((yp - ym) * pitch) if yp > ym else 0.0
            sx, sy = dx * scale, dy * scale
            ln = math.sqrt(sx * sx + sy * sy + 1.0)
            out += [-sx / ln, -sy / ln, 1.0 / ln]
    return out


def htex_diffuse(codes, w, h, pitch, scale, light):
    nm = htex_normals(codes, w, h, pitch, scale)
    if not all(math.isfinite(x) for x in light):
        l = (0.0, 0.0, 0.0)
    else:
        l = unit(light)
    return [max(0.0, nm[3 * i] * l[0] + nm[3 * i + 1] * l[1] + nm[3 * i + 2] * l[2]) for i in range(len(nm) // 3)]


def gen_height():
    row = "D8-ENSCAPE-SPLITB-1808"
    rng = random.Random(1808)
    ramp = [0, 85, 170, 255] * 3
    rampy = [c for c in (0, 128, 255) for _ in range(4)]
    rnd = [rng.randrange(0, 256) for _ in range(20)]
    def norm_case(label, group, codes, w, h, pitch, scale):
        case(row, label, group, htex_normals(codes, w, h, pitch, scale), p=[w, h, pitch, scale, 0, 0, 1], a=codes, tol=1e-12)
    norm_case("ramp along x, pitch 0.5, height 1", 1, ramp, 4, 3, 0.5, 1.0)
    norm_case("ramp along y", 1, rampy, 4, 3, 0.25, 0.4)
    norm_case("random 5 x 4", 1, rnd, 5, 4, 0.1, 0.03)
    norm_case("random 5 x 4, other pitch and scale", 1, rnd, 5, 4, 2.0, 7.5)
    norm_case("scale 0 is flat", 1, rnd, 5, 4, 0.1, 0.0)
    norm_case("negative scale tilts the other way", 1, rnd, 5, 4, 0.1, -0.03)
    norm_case("a single row", 1, [0, 255, 0, 255, 100], 5, 1, 1.0, 1.0)
    norm_case("a single column", 1, [0, 255, 10, 90], 1, 4, 1.0, 1.0)
    norm_case("one pixel", 1, [200], 1, 1, 1.0, 5.0)
    norm_case("codes outside 0..255 are limited", 3, [-30, 300, 128, 255, 0, 999], 3, 2, 1.0, 1.0)
    norm_case("a texture of the wrong size is flat", 3, rnd[:19], 5, 4, 0.1, 0.03)
    norm_case("pitch 0 is flat", 3, rnd, 5, 4, 0.0, 0.03)
    norm_case("pitch negative is flat", 3, rnd, 5, 4, -1.0, 0.03)
    norm_case("pitch NaN is flat", 3, rnd, 5, 4, NAN, 0.03)
    norm_case("pitch infinite is flat", 3, rnd, 5, 4, INF, 0.03)
    norm_case("scale NaN is flat", 3, rnd, 5, 4, 0.1, NAN)
    norm_case("scale infinite is flat", 3, rnd, 5, 4, 0.1, INF)
    norm_case("width 0 gives nothing", 3, [], 0, 4, 0.1, 1.0)
    norm_case("height 0 gives nothing", 3, [], 4, 0, 0.1, 1.0)
    for lab, lt in (("light overhead", (0, 0, 1)), ("light from +x, 45 degrees", (1, 0, 1)), ("light from -x low", (-1, 0, 0.2)), ("light from +y, unnormalised", (0, 3, 3)), ("zero light", (0, 0, 0)),
                    ("light NaN", (NAN, 0, 1)), ("light below the surface", (0, 0, -1)), ("light infinite", (INF, 0, 1))):
        case(row, "diffuse: " + lab, 2, htex_diffuse(rnd, 5, 4, 0.1, 0.5, lt), p=[5, 4, 0.1, 0.5, lt[0], lt[1], lt[2]], a=rnd, tol=1e-12)
    case(row, "diffuse of a ramp", 2, htex_diffuse(ramp, 4, 3, 0.5, 1.0, (1, 0, 1)), p=[4, 3, 0.5, 1.0, 1, 0, 1], a=ramp, tol=1e-12)


# ================================================================================================================ 1809 two-sided frame
def tri_hit(o, d, tri):
    a, b, c = tri
    e1, e2 = sub(b, a), sub(c, a)
    pv = cross(d, e2)
    det = dot(e1, pv)
    if det == 0.0:
        return None
    inv = 1.0 / det
    tv = sub(o, a)
    u = dot(tv, pv) * inv
    if u < 0.0 or u > 1.0:
        return None
    qv = cross(tv, e1)
    v = dot(d, qv) * inv
    if v < 0.0 or u + v > 1.0:
        return None
    t = dot(e2, qv) * inv
    if not (t > 1e-9):
        return None
    return t, min(u, v, 1 - u - v)


def render2(tris, cam, hfov, w, h, sun, E, alb, shadows, margins):
    pos, fw, rt, up = cam
    tx = math.tan(hfov / 2)
    ty = tx * h / w
    sun = unit(sun)
    depth, rad = [], []
    for y in range(h):
        for x in range(w):
            nx, ny = 2.0 * (x + 0.5) / w - 1.0, 1.0 - 2.0 * (y + 0.5) / h
            d = add(add(fw, mul(rt, nx * tx)), mul(up, ny * ty))
            best, hit = INF, None
            for tri in tris:
                r = tri_hit(pos, d, tri)
                if r and r[0] < best:
                    best, hit, mg = r[0], tri, r[1]
            if hit is None:
                depth.append(INF)
                rad.append(0.0)
                continue
            margins.append(mg)
            P = add(pos, mul(d, best))
            depth.append(dot(sub(P, pos), fw))
            n = unit(cross(sub(hit[1], hit[0]), sub(hit[2], hit[0])))
            tv = mul(d, -1.0)
            sn = mul(n, -1.0) if dot(n, tv) < 0 else n
            f = max(0.0, dot(sn, sun))
            blocked = False
            if shadows:
                for tri in tris:
                    r = tri_hit(P, sun, tri)
                    if r:
                        margins.append(r[1])
                        blocked = True
                        break
            rad.append(0.0 if blocked else alb / PI * E * f)
    return depth + rad


def gen_twosided():
    row = "D8-ENSCAPE-SPLITB-1809"
    margins = []
    def quadtris(y, x0, x1, z0, z1, flip=False):
        a, b, c, d = (x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)
        return [(a, c, b), (a, d, c)] if flip else [(a, b, c), (a, c, d)]
    front = ((0.13, -5.0, 0.07), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0))
    back = ((0.13, 5.0, 0.07), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0))
    def run(label, group, tris, cam, sun, E=3.0, alb=0.6, shadows=0, w=7, h=5, hfov=1.0, edge=False):
        mg = [] if edge else margins
        want = render2(tris, cam, hfov, w, h, sun, E, alb, shadows, mg)
        flatt = [c for t in tris for p in t for c in p]
        p = [hfov, w, h, sun[0], sun[1], sun[2], E, alb, shadows] + list(cam[0]) + list(cam[1]) + list(cam[2]) + list(cam[3])
        case(row, label, group, want, p=p, a=flatt, tol=1e-12)
    plane = quadtris(0.0, -2, 2, -2, 2)
    plane_flipped = quadtris(0.0, -2, 2, -2, 2, flip=True)
    sun_front = unit((0.2, -0.9, 0.35))
    sun_back = unit((0.2, 0.9, 0.35))
    run("plane seen from the front, sun in front", 1, plane, front, sun_front)
    run("same plane with the other winding gives the same picture", 1, plane_flipped, front, sun_front)
    run("plane seen from behind, sun behind (the mirror configuration)", 1, plane, back, sun_back)
    run("front view, sun directly in front", 1, plane, front, (0.0, -1.0, 0.0), E=10.0, alb=0.5)
    run("behind view, sun on the viewer's side, flipped winding", 1, plane_flipped, back, sun_back)
    run("sun on the other side of the surface from the viewer gives no light", 1, plane, front, sun_back)
    run("sun on the other side, viewer behind", 1, plane, back, sun_front)
    run("sun grazing the plane is dark", 1, plane, front, (1.0, 0.0, 0.0))
    run("a larger image 11 x 9", 1, plane, front, sun_front, w=11, h=9, hfov=0.9)
    tilted = [((-2.0, -0.5, -2.0), (2.0, 0.5, -2.0), (2.0, 0.5, 2.0)), ((-2.0, -0.5, -2.0), (2.0, 0.5, 2.0), (-2.0, -0.5, 2.0))]
    run("a plane turned about the vertical axis (its normal has a component along x)", 1, tilted, front, unit((0.5, -0.8, 0.3)), w=9, h=7)
    run("the same plane seen from behind", 1, tilted, back, unit((0.5, 0.8, 0.3)), w=9, h=7)
    inclined = [((-2.0, -0.5, -2.0), (2.0, -0.5, -2.0), (2.0, 0.5, 2.0)), ((-2.0, -0.5, -2.0), (2.0, 0.5, 2.0), (-2.0, 0.5, 2.0))]
    run("a plane tilted about the x axis", 1, inclined, front, unit((0.2, -0.8, 0.5)), w=9, h=7)
    run("an image 1 pixel wide", 1, plane, front, sun_front, w=1, h=6)
    run("an image 1 pixel high", 1, plane, front, sun_front, w=6, h=1)
    run("a wide field of view 3.1 radians", 1, plane, front, sun_front, w=5, h=3, hfov=3.1)
    run("a tiny field of view 0.01 radians", 1, plane, front, sun_front, w=5, h=3, hfov=0.01)
    occ = [((-0.5, -1.0, -0.4), (0.7, -1.0, -0.4), (0.1, -1.0, 0.8))]
    sun_s = unit((0.3, -0.9, 0.3))
    run("a shadow of a triangle in front of the plane", 2, plane + occ, front, sun_s, shadows=1, w=11, h=9)
    run("the same scene without shadows", 2, plane + occ, front, sun_s, shadows=0, w=11, h=9)
    occ_back = [((-0.5, 1.0, -0.4), (0.7, 1.0, -0.4), (0.1, 1.0, 0.8))]
    run("shadow seen from behind: an occluder between the plane and the sun behind it", 2, plane + occ_back, back, unit((0.3, 0.9, 0.3)), shadows=1, w=11, h=9)
    run("nothing hit: all background", 2, plane, ((0.13, -5.0, 0.07), (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0)), sun_front)
    run("a degenerate triangle is never hit", 2, [((0, 0, 0), (1, 0, 0), (2, 0, 0))] + plane, front, sun_front)
    run("a triangle behind the camera is not hit", 2, quadtris(-9.0, -2, 2, -2, 2), front, sun_front)
    run("nearer of two planes wins", 2, plane + quadtris(-1.0, -1, 1, -1, 1), front, sun_front, w=9, h=7)
    tri1 = [((0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0))]
    def edge_cam(px_, py_=-5.0, pz_=0.0): return ((px_, py_, pz_), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0))
    def edge(label, px_, pz_, py_=-5.0):
        run(label, 2, tri1, edge_cam(px_, py_, pz_), (0.0, -1.0, 0.0), w=1, h=1, edge=True)
    edge("a ray through the first vertex hits", 0.0, 0.0)
    edge("a ray through the second vertex hits", 1.0, 0.0)
    edge("a ray through the third vertex hits", 0.0, 1.0)
    edge("a ray along the first edge hits", 0.5, 0.0)
    edge("a ray along the second edge hits", 0.0, 0.5)
    edge("a ray along the third edge hits", 0.5, 0.5)
    edge("a ray inside hits", 0.25, 0.25)
    edge("a ray beyond the first edge misses", 0.5, -0.001)
    edge("a ray beyond the second edge misses", -0.001, 0.5)
    edge("a ray beyond the third edge misses", 0.5, 0.501)
    edge("a ray beyond the second vertex misses", 1.001, 0.0)
    edge("a camera 5e-8 in front of the triangle sees it", 0.25, 0.25, py_=-5e-8)
    edge("a camera 5e-10 in front of the triangle does not see it", 0.25, 0.25, py_=-5e-10)
    edge("a camera exactly on the triangle does not see it", 0.25, 0.25, py_=0.0)
    edge("a camera exactly 1e-9 in front of the triangle does not see it", 0.25, 0.25, py_=-1e-9)
    edge("a camera 2e-9 in front of the triangle sees it", 0.25, 0.25, py_=-2e-9)
    case(row, "width 0 gives empty buffers", 2, [], p=[1.0, 0, 5, 0, -1, 0, 3.0, 0.6, 0] + list(front[0]) + list(front[1]) + list(front[2]) + list(front[3]), a=[c for t in plane for p_ in t for c in p_])
    case(row, "height 0 gives empty buffers", 2, [], p=[1.0, 7, 0, 0, -1, 0, 3.0, 0.6, 0] + list(front[0]) + list(front[1]) + list(front[2]) + list(front[3]), a=[c for t in plane for p_ in t for c in p_])
    case(row, "field of view 0 gives empty buffers", 2, [], p=[0.0, 7, 5, 0, -1, 0, 3.0, 0.6, 0] + list(front[0]) + list(front[1]) + list(front[2]) + list(front[3]), a=[c for t in plane for p_ in t for c in p_])
    case(row, "field of view 180 degrees gives empty buffers", 2, [], p=[3.14159265358979, 7, 5, 0, -1, 0, 3.0, 0.6, 0] + list(front[0]) + list(front[1]) + list(front[2]) + list(front[3]), a=[c for t in plane for p_ in t for c in p_])
    mg = min(margins)
    print("1809 smallest barycentric margin: %.3g" % mg)
    assert mg > 1e-5
    for lab_, v_ in (("1.0", 1.0),):
        pass


# ================================================================================================================ 2601 clip planes
def corners(lo, hi):
    return [(x, y, z) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]


def clip_scene(boxes, pos, dr, min_near):
    usable = [b for b in boxes if all(math.isfinite(v) for v in b) and b[0] <= b[3] and b[1] <= b[4] and b[2] <= b[5]]
    L = norm(dr)
    if not usable or not (L > 0) or not (min_near > 0):
        return None
    lo = [min(b[i] for b in usable) for i in range(3)]
    hi = [max(b[i + 3] for b in usable) for i in range(3)]
    dep = [dot(sub(c, pos), dr) / L for c in corners(lo, hi)]
    dmax, dmin = max(dep), min(dep)
    if not dmax > 0:
        return None
    nd = max(dmin, min_near)
    return nd, max(dmax, nd), lo, hi


def depth_value(z, n, f):
    if not (n > 0 and f > n and z > 0):
        return NAN
    return f * (z - n) / (z * (f - n))


def depth_dist(d, n, f):
    if not (n > 0 and f > n and math.isfinite(f) and math.isfinite(d)):
        return NAN
    den = f - d * (f - n)
    return n * f / den if den > 0 else INF


def gen_clip():
    row = "D8-ENSCAPE-SPLITB-2601"
    pos, dr = (0.0, -10.0, 1.5), (0.0, 1.0, 0.0)
    boxA = (-3.0, 0.0, 0.0, 3.0, 8.0, 4.0)
    boxB = (10.0, 20.0, 0.0, 12.0, 30.0, 40.0)
    boxC = (-1.0, -12.0, 0.0, 1.0, -11.0, 2.0)
    def planes(label, group, boxes, pos=pos, dr=dr, mn=0.01):
        r = clip_scene(boxes, pos, dr, 0.01 if mn == -12345.0 else mn)
        want = [0.0, 0.0, 0.0] if r is None else [1.0, r[0], r[1]]
        case(row, label, group, want, p=list(pos) + list(dr) + [mn], a=[x for b in boxes for x in b])
    def corner_values(label, group, boxes, pos=pos, dr=dr, mn=0.01):
        r = clip_scene(boxes, pos, dr, mn)
        L = norm(dr)
        want = []
        if r is not None:
            lo = [min(b[i] for b in boxes if all(math.isfinite(v) for v in b) and b[0] <= b[3] and b[1] <= b[4] and b[2] <= b[5]) for i in range(3)]
            hi = [max(b[i + 3] for b in boxes if all(math.isfinite(v) for v in b) and b[0] <= b[3] and b[1] <= b[4] and b[2] <= b[5]) for i in range(3)]
            for c in corners(lo, hi):
                z = dot(sub(c, pos), dr) / L
                want.append(depth_value(z, r[0], r[1]))
        case(row, label, group, want, p=list(pos) + list(dr) + [mn], a=[x for b in boxes for x in b], tol=1e-12)
    planes("one box in front of the camera", 1, [boxA])
    planes("two boxes: the union reaches farther", 1, [boxA, boxB])
    planes("after the second box is deleted the far plane comes back", 1, [boxA])
    planes("a third, tall box added", 1, [boxA, boxB, (-1.0, 4.0, 5.0, 1.0, 5.0, 60.0)])
    planes("a box moved 100 m farther moves the far plane", 1, [(-3.0, 100.0, 0.0, 3.0, 108.0, 4.0)])
    planes("camera inside the box gets the minimum near distance", 1, [(-5.0, -20.0, -5.0, 5.0, 20.0, 5.0)])
    planes("minimum near distance 0.5", 1, [(-5.0, -10.2, -5.0, 5.0, 20.0, 5.0)], mn=0.5)
    planes("a viewing direction of length 2 is normalised", 1, [boxA], dr=(0.0, 2.0, 0.0))
    planes("oblique view", 1, [boxA, boxB], pos=(-8.0, -8.0, 6.0), dr=(1.0, 1.0, -0.2))
    planes("camera looking down the z axis", 1, [boxA, boxB], pos=(0.0, 0.0, 100.0), dr=(0.0, 0.0, -1.0))
    planes("a box partly behind the camera still gets its far distance", 1, [(-1.0, -15.0, 0.0, 1.0, -5.0, 2.0)])
    wide = (-50.0, -50.0, -50.0, 50.0, 50.0, -60.0)  # z corners reversed: would stretch the union if it were used
    planes("an unusable box in the list is ignored", 2, [boxA, (5.0, 5.0, 5.0, 1.0, 1.0, 1.0), (NAN, 0.0, 0.0, 1.0, 1.0, 1.0)])
    planes("unusable boxes before a usable one are skipped", 2, [wide, (NAN, -50.0, -50.0, 50.0, 50.0, 50.0), boxA])
    planes("a box with a reversed first axis is unusable", 2, [boxA, (60.0, -50.0, -50.0, -60.0, 50.0, 50.0)])
    planes("a box with a reversed second axis is unusable", 2, [boxA, (-50.0, 60.0, -50.0, 50.0, -60.0, 50.0)])
    planes("a box with a lower corner that is not a number in each axis is unusable", 2, [boxA, (-50.0, NAN, -50.0, 50.0, 50.0, 50.0), (-50.0, -50.0, NAN, 50.0, 50.0, 50.0)])
    planes("a box with an upper corner that is not a number in each axis is unusable", 2, [boxA, (-50.0, -50.0, -50.0, NAN, 50.0, 50.0), (-50.0, -50.0, -50.0, 50.0, NAN, 50.0), (-50.0, -50.0, -50.0, 50.0, 50.0, NAN)])
    planes("boxes with an infinite corner in each place are unusable", 2, [boxA, (-INF, -50.0, -50.0, 50.0, 50.0, 50.0), (-50.0, -INF, -50.0, 50.0, 50.0, 50.0), (-50.0, -50.0, -INF, 50.0, 50.0, 50.0), (-50.0, -50.0, -50.0, INF, 50.0, 50.0), (-50.0, -50.0, -50.0, 50.0, INF, 50.0), (-50.0, -50.0, -50.0, 50.0, 50.0, INF)])
    planes("a flat box (a point) is usable", 1, [(2.0, 3.0, 1.0, 2.0, 3.0, 1.0)])
    planes("a flat box (a plane) among others", 1, [boxA, (-1.0, 20.0, 0.0, 1.0, 20.0, 5.0)])
    planes("the default minimum near distance is 0.01", 1, [(-5.0, -20.0, -5.0, 5.0, 20.0, 5.0)], mn=-12345.0)
    planes("the default minimum near distance with a box ahead", 1, [boxA], mn=-12345.0)
    planes("the third axis decides the far plane", 1, [(-1.0, -1.0, 0.0, 1.0, 1.0, 300.0)], pos=(0.0, 0.0, -10.0), dr=(0.0, 0.0, 1.0))
    planes("only unusable boxes are refused", 2, [(5.0, 5.0, 5.0, 1.0, 1.0, 1.0)])
    planes("no box is refused", 2, [])
    planes("a box wholly behind the camera is refused", 2, [boxC])
    planes("the far end of the box 0.5 m ahead still counts as ahead", 1, [(-1.0, -10.4, 0.0, 1.0, -9.5, 2.0)])
    planes("a box ending 0.001 m ahead is accepted", 1, [(-1.0, -12.0, 0.0, 1.0, -9.999, 2.0)])
    planes("a box ending exactly at the camera is refused", 2, [(-1.0, -12.0, 0.0, 1.0, -10.0, 2.0)])
    planes("a zero viewing direction is refused", 2, [boxA], dr=(0.0, 0.0, 0.0))
    planes("a minimum near of 0 is refused", 2, [boxA], mn=0.0)
    planes("a negative minimum near is refused", 2, [boxA], mn=-1.0)
    planes("a box with a corner below its opposite corner is refused", 2, [(1.0, 0.0, 0.0, 0.0, 8.0, 4.0)])
    corner_values("every corner of the scene lies between the planes (0 to 1)", 3, [boxA, boxB])
    corner_values("corners after the second box is deleted", 3, [boxA])
    corner_values("camera inside the box: the corners behind the camera give NaN", 3, [(-5.0, -20.0, -5.0, 5.0, 20.0, 5.0)])
    corner_values("oblique view with three boxes", 3, [boxA, boxB, boxC], pos=(-8.0, -8.0, 6.0), dr=(1.0, 1.0, -0.2))
    for z, n, f, lab in ((1.0, 1.0, 100.0, "z at the near plane"), (100.0, 1.0, 100.0, "z at the far plane"), (10.0, 1.0, 100.0, "z = 10"), (2.0, 1.0, 100.0, "z = 2"), (50.0, 0.1, 500.0, "z = 50, planes 0.1 and 500"),
                         (0.5, 1.0, 100.0, "z in front of the near plane is below 0"), (200.0, 1.0, 100.0, "z beyond the far plane is above 1"), (7.5, 0.01, 12.0, "small near")):
        case(row, "depth value: " + lab, 4, [depth_value(z, n, f), depth_dist(depth_value(z, n, f), n, f)], p=[z, n, f, 0.0], tol=1e-12)
    for z, n, f, lab in ((0.0, 1.0, 100.0, "z 0"), (-1.0, 1.0, 100.0, "z negative"), (NAN, 1.0, 100.0, "z NaN"), (INF, 1.0, 100.0, "z infinite"), (5.0, 0.0, 100.0, "near 0"), (5.0, -1.0, 100.0, "near negative"),
                         (5.0, 10.0, 10.0, "near equal to far"), (5.0, 10.0, 2.0, "far below near"), (5.0, 1.0, INF, "far infinite")):
        case(row, "depth value refused: " + lab, 4, [NAN, NAN], p=[z, n, f, 0.0], tol=0.0)
    for d, n, f, lab in ((0.0, 1.0, 100.0, "d 0 is the near plane"), (1.0, 1.0, 100.0, "d 1 is the far plane"), (0.5, 1.0, 100.0, "d 0.5"), (0.99, 1.0, 100.0, "d 0.99"), (1.0101010101, 1.0, 100.0, "d past the limit is infinite"),
                         (2.0, 1.0, 100.0, "d 2 is infinite"), (-0.2, 1.0, 100.0, "d below 0 is in front of the near plane")):
        case(row, "depth distance: " + lab, 5, [depth_dist(d, n, f)], p=[d, n, f, 1.0], tol=1e-9 * (1 + (abs(depth_dist(d, n, f)) if depth_dist(d, n, f) != INF else 0)))
    for d, n, f, lab in ((NAN, 1.0, 100.0, "d NaN"), (INF, 1.0, 100.0, "d infinite"), (0.5, 0.0, 100.0, "near 0"), (0.5, 5.0, 5.0, "near = far"), (0.5, 1.0, INF, "far infinite")):
        case(row, "depth distance refused: " + lab, 5, [NAN], p=[d, n, f, 1.0], tol=0.0)


# ================================================================================================================ 2603 file tags
def exr_attr(name, typ, value):
    return name.encode() + b"\0" + typ.encode() + b"\0" + struct.pack("<i", len(value)) + value


SRGB32 = struct.pack("<8f", 0.64, 0.33, 0.30, 0.60, 0.15, 0.06, 0.3127, 0.3290)


def exr_file(attrs, version=2, flags=0, magic=b"v/1\x01", tail=b"\x01\x02\x03\x04" * 3, terminator=True):
    h = magic + bytes([version, flags, 0, 0])
    for a in attrs:
        h += a
    if terminator:
        h += b"\0"
    return h + tail


STD_ATTRS = [exr_attr("channels", "chlist", b"R\0" + struct.pack("<iBBBBii", 2, 0, 0, 0, 0, 1, 1) + b"\0"),
             exr_attr("compression", "compression", b"\x03"),
             exr_attr("dataWindow", "box2i", struct.pack("<4i", 0, 0, 7, 3)),
             exr_attr("displayWindow", "box2i", struct.pack("<4i", 0, 0, 7, 3)),
             exr_attr("lineOrder", "lineOrder", b"\0"),
             exr_attr("pixelAspectRatio", "float", struct.pack("<f", 1.0)),
             exr_attr("screenWindowCenter", "v2f", struct.pack("<2f", 0.0, 0.0)),
             exr_attr("screenWindowWidth", "float", struct.pack("<f", 1.0))]


def big(row):
    body_ = tga_file(footer=False)
    P = 1 << 24
    gen_tags_big(row, 1, body_, P, b"", label="a TGA of over 16 MiB without footer: the new footer points past 2^24")
    gen_tags_big(row, 1, body_, P, struct.pack("<II", 0, 0) + b"TRUEVISION-XFILE.\0", label="a TGA of over 16 MiB with a footer and no area: the area goes in front of it")
    gen_tags_big(row, 1, body_, P, ext_area() + struct.pack("<II", len(body_) + P, 0) + b"TRUEVISION-XFILE.\0", label="a TGA of over 16 MiB whose extension area lies past 2^24 is updated in place")
    attrs_ = STD_ATTRS[:2]
    head_ = b"v/1\x01\x02\0\0\0" + b"".join(attrs_) + b"big\0blob\0" + struct.pack("<I", P + 84)
    gen_tags_big(row, 0, head_, P + 84, b"".join(STD_ATTRS[2:]) + b"\0" + b"\x01\x02\x03\x04", label="an EXR with an attribute of over 16 MiB is walked correctly")


def exr_tag_expect(data):
    """From the file layout alone: returns (ok, bytes)."""
    if len(data) < 9 or data[0:4] != b"v/1\x01" or data[4] != 2 or (data[5] & 0x10):
        return False, data
    pos, found = 8, None
    while True:
        if pos >= len(data):
            return False, data
        if data[pos] == 0:
            break
        ne = data.find(b"\0", pos)
        if ne < 0:
            return False, data
        te = data.find(b"\0", ne + 1)
        if te < 0 or te + 4 >= len(data):
            return False, data
        size = struct.unpack("<I", data[te + 1:te + 5])[0]
        val = te + 5
        if size > len(data) - val:
            return False, data
        name, typ = data[pos:ne], data[ne + 1:te]
        if name == b"chromaticities":
            if typ != b"chromaticities" or size != 32:
                return False, data
            found = val
        pos = val + size
    if found is not None:
        return True, data[:found] + SRGB32 + data[found + 32:]
    return True, data[:pos] + exr_attr("chromaticities", "chromaticities", SRGB32) + data[pos:]


def tga_file(imgtype=2, ext=None, dev=0, footer=True, extdata=None, w=2, h=2, idlen=0):
    hdr = bytes([idlen, 0, imgtype]) + b"\0" * 5 + struct.pack("<HHHHBB", 0, 0, w, h, 24, 0)
    body = hdr + bytes(range(1, 1 + 12))
    ex = b""
    if extdata is not None:
        ex = extdata
    out = body + ex
    if footer:
        out += struct.pack("<II", (len(body) if extdata is not None else 0) if ext is None else ext, dev) + b"TRUEVISION-XFILE.\0"
    return out


def ext_area(author=b"Pat", gamma=(1, 1), size=495):
    a = bytearray(495)
    a[0:2] = struct.pack("<H", size)
    a[2:2 + len(author)] = author
    a[478:482] = struct.pack("<HH", gamma[0], gamma[1])
    a[482:486] = b"\x55\x66\x77\x88"
    a[490:494] = b"\x07\x08\x09\x0a"
    return bytes(a)


def tga_expect(d, num, den):
    if len(d) < 18 or d[2] not in (1, 2, 3, 9, 10, 11):
        return False, d
    if num < 0 or num > 65535 or den < 1 or den > 65535:
        return False, d
    sig = b"TRUEVISION-XFILE.\0"
    if len(d) >= 44 and d[-18:] == sig:
        foot = len(d) - 26
        ext = struct.unpack("<I", d[foot:foot + 4])[0]
        if ext != 0:
            if ext > foot or foot - ext < 495 or struct.unpack("<H", d[ext:ext + 2])[0] != 495:
                return False, d
            out = bytearray(d)
            out[ext + 478:ext + 482] = struct.pack("<HH", num, den)
            return True, bytes(out)
        area = bytearray(495)
        area[0:2] = struct.pack("<H", 495)
        area[478:482] = struct.pack("<HH", num, den)
        newfoot = struct.pack("<II", foot, struct.unpack("<I", d[foot + 4:foot + 8])[0]) + sig
        return True, d[:foot] + bytes(area) + newfoot
    area = bytearray(495)
    area[0:2] = struct.pack("<H", 495)
    area[478:482] = struct.pack("<HH", num, den)
    return True, d + bytes(area) + struct.pack("<II", len(d), 0) + sig


def summary(ok, data):
    import re as _re
    w = 0
    for m in _re.finditer(rb"[^\x00]+", data):
        o = m.start()
        for k, b_ in enumerate(m.group(0)):
            w += (o + k + 1) * b_
    return [1.0 if ok else 0.0, float(len(data)), float(w)]


def gen_tags_big(row, kind, prefix, pad, suffix, num=22, den=10, label=""):
    data = prefix + b"\0" * pad + suffix
    if kind == 0:
        ok, out = exr_tag_expect(data)
    else:
        ok, out = tga_expect(data, num, den)
    case(row, label, 5, summary(ok, out), tol=0.0, p=[float(kind), num, den, float(pad)], a=list(prefix), b=list(suffix))


def gen_tags():
    row = "D8-ENSCAPE-SPLITB-2603"
    gen_tags_big.row = row
    def exr_case(label, group, data):
        ok, out = exr_tag_expect(data)
        case(row, label, group, [1.0 if ok else 0.0] + list(out), tol=0.0, p=[0.0, 22, 10], a=list(data))
    def tga_case(label, group, data, num=22, den=10):
        ok, out = tga_expect(data, 22 if num == -12345 else num, 10 if den == -12345 else den)
        case(row, label, group, [1.0 if ok else 0.0] + list(out), tol=0.0, p=[1.0, num, den], a=list(data))
    exr_case("a plain header gets the attribute before the terminating zero", 1, exr_file(STD_ATTRS))
    old = struct.pack("<8f", 0.7, 0.3, 0.2, 0.7, 0.1, 0.05, 0.33, 0.33)
    attrs = STD_ATTRS[:3] + [exr_attr("chromaticities", "chromaticities", old)] + STD_ATTRS[3:]
    exr_case("an existing chromaticities attribute in the middle is replaced in place", 1, exr_file(attrs))
    exr_case("an existing chromaticities attribute as the last one", 1, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", old)]))
    exr_case("the attribute already holds the sRGB values", 1, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", SRGB32)]))
    exr_case("a header with one attribute only", 1, exr_file(STD_ATTRS[:1]))
    exr_case("an empty header (only the terminator) and no pixel data", 1, exr_file([], tail=b""))
    exr_case("a tiled file (flag 0x02) is tagged as well", 1, exr_file(STD_ATTRS, flags=0x02))
    exr_case("long names flag (0x04) with a long attribute name", 1, exr_file(STD_ATTRS + [exr_attr("a" * 60, "float", struct.pack("<f", 2.0))], flags=0x04))
    exr_case("a custom attribute of the same name prefix is not the chromaticities attribute", 1, exr_file(STD_ATTRS + [exr_attr("chromaticitiesX", "float", struct.pack("<f", 1.0))]))
    exr_case("a multi-part file (flag 0x10) is refused", 2, exr_file(STD_ATTRS, flags=0x10))
    exr_case("a file that does not start with the magic number is refused", 2, exr_file(STD_ATTRS, magic=b"v/1\x02"))
    exr_case("version 1 is refused", 2, exr_file(STD_ATTRS, version=1))
    exr_case("version 3 is refused", 2, exr_file(STD_ATTRS, version=3))
    exr_case("a header without the terminating zero is refused", 2, exr_file(STD_ATTRS, terminator=False, tail=b""))
    exr_case("an attribute running past the end is refused", 2, exr_file([], tail=b"")[:-1] + b"x\0t\0" + struct.pack("<i", 100) + b"abcd")
    exr_case("a chromaticities attribute of another type is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "float", SRGB32)]))
    exr_case("a chromaticities attribute of 16 bytes is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", SRGB32[:16])]))
    exr_case("a chromaticities attribute of 36 bytes is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", SRGB32 + b"\0\0\0\0")]))
    exr_case("an attribute size with the high byte set runs past the end", 2, exr_file(STD_ATTRS[:2], tail=b"")[:-1] + b"x\0t\0" + struct.pack("<I", 0x01000010) + b"0123456789abcdef" + b"\0")
    exr_case("a size field cut off after three bytes", 2, exr_file(STD_ATTRS[:2], tail=b"")[:-1] + b"x\0t\0\x01\x02\x03")
    exr_case("a size field of exactly four bytes at the end", 2, exr_file(STD_ATTRS[:2], tail=b"")[:-1] + b"x\0t\0" + struct.pack("<I", 0))
    exr_case("a name running to the end of the buffer", 2, exr_file(STD_ATTRS[:2], tail=b"")[:-1] + b"abc")
    exr_case("an attribute with a 300 byte value is skipped correctly", 1, exr_file(STD_ATTRS[:2] + [exr_attr("big", "blob", bytes(range(256)) + bytes(44))] + STD_ATTRS[2:]))
    exr_case("a chromaticities attribute of 31 bytes is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", SRGB32[:31])]))
    exr_case("a chromaticities attribute of 33 bytes is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticities", SRGB32 + b"\0")]))
    exr_case("a type named like the attribute plus a letter is refused", 2, exr_file(STD_ATTRS + [exr_attr("chromaticities", "chromaticitiesX", SRGB32)]))
    exr_case("a name that differs in case is another attribute", 1, exr_file(STD_ATTRS + [exr_attr("Chromaticities", "chromaticities", old)]))
    exr_case("a name that is a prefix is another attribute", 1, exr_file(STD_ATTRS + [exr_attr("chromaticitie", "chromaticities", old)]))
    for fl in (0x01, 0x02, 0x04, 0x08, 0x0E, 0x20, 0xE0):
        exr_case("flags %#04x do not stop the tagging" % fl, 1, exr_file(STD_ATTRS, flags=fl))
    for fl in (0x10, 0x11, 0x1E, 0xFF):
        exr_case("flags %#04x (multi-part bit) are refused" % fl, 2, exr_file(STD_ATTRS, flags=fl))
    exr_case("byte 6 and 7 of the version field are not looked at", 1, exr_file(STD_ATTRS)[:6] + b"\xff\xff" + exr_file(STD_ATTRS)[8:])
    good = exr_file(STD_ATTRS)
    for i, nm in enumerate(("first", "second", "third", "fourth", "fifth (version)")):
        bad = bytearray(good)
        bad[i] ^= 0x40
        exr_case("a wrong %s byte of the magic number and version is refused" % nm, 2, bytes(bad))
    exr_case("an attribute with a one-character name and type is skipped correctly", 1, exr_file(STD_ATTRS[:2] + [exr_attr("a", "t", b"\1\2\3\4")] + STD_ATTRS[2:]))
    exr_case("an attribute with an empty type name is skipped correctly", 1, exr_file(STD_ATTRS[:2] + [exr_attr("e", "", b"\1\2\3\4")] + STD_ATTRS[2:]))
    exr_case("a short buffer is refused", 2, b"v/1\x01\x02\0\0\0")
    exr_case("an empty buffer is refused", 2, b"")
    exr_case("the header ends exactly at the end of the buffer", 2, exr_file(STD_ATTRS, tail=b""))
    exr_case("a type name running to the end of the buffer is refused", 2, b"v/1\x01\x02\0\0\0" + b"abc\0defg")
    body = tga_file(footer=False)
    tga_case("a file without footer gets an extension area and a footer", 3, body)
    tga_case("a file with a footer and no extension area gets one in front of it", 3, tga_file(ext=0, dev=0, extdata=None))
    tga_case("a footer with a developer offset keeps it", 3, tga_file(ext=0, dev=77, extdata=None))
    ex = ext_area()
    tga_case("an extension area is updated in place, the other fields stay", 3, tga_file(extdata=ex))
    tga_case("gamma 18/10", 3, tga_file(extdata=ext_area(gamma=(5, 6))), num=18, den=10)
    tga_case("gamma 1/1 in a file without footer", 3, body, num=1, den=1)
    tga_case("numerator 0 is allowed", 3, body, num=0, den=7)
    tga_case("largest numbers 65535/65535", 3, body, num=65535, den=65535)
    tga_case("image type 10 (run-length true colour)", 3, tga_file(imgtype=10, footer=False))
    tga_case("image type 1 (colour mapped)", 3, tga_file(imgtype=1, footer=False))
    tga_case("image type 3 (grey)", 3, tga_file(imgtype=3, footer=False))
    tga_case("image type 9", 3, tga_file(imgtype=9, footer=False))
    tga_case("image type 11", 3, tga_file(imgtype=11, footer=False))
    tga_case("a footer-like file that is too short for a footer gets a new one", 3, body[:20] + b"TRUEVISION-XFILE.\0"[:10])
    tga_case("image type 0 is refused", 4, tga_file(imgtype=0, footer=False))
    tga_case("image type 4 is refused", 4, tga_file(imgtype=4, footer=False))
    tga_case("image type 12 is refused", 4, tga_file(imgtype=12, footer=False))
    tga_case("denominator 0 is refused", 4, body, num=22, den=0)
    tga_case("denominator 65536 is refused", 4, body, num=22, den=65536)
    tga_case("numerator 65536 is refused", 4, body, num=65536, den=10)
    tga_case("negative numerator is refused", 4, body, num=-1, den=10)
    tga_case("negative denominator is refused", 4, body, num=22, den=-5)
    tga_case("a buffer shorter than the header is refused", 4, body[:17])
    tga_case("an empty buffer is refused", 4, b"")
    tga_case("an extension area of another size is refused", 4, tga_file(extdata=ext_area(size=494)))
    tga_case("an extension area whose size field is 496 is refused", 4, tga_file(extdata=ext_area(size=496)))
    tga_case("an extension area whose size field is 65535 is refused", 4, tga_file(extdata=ext_area(size=65535)))
    tga_case("an extension area whose size field is 0 is refused", 4, tga_file(extdata=ext_area(size=0)))
    tga_case("an extension area whose size field is 256 (low byte 0, high byte 1) is refused", 4, tga_file(extdata=ext_area(size=256)))
    tga_case("an extension offset that leaves no room for the area is refused", 4, tga_file(ext=500, extdata=ex))
    f3 = bytearray(tga_file(extdata=ex))
    f3[-26:-22] = struct.pack("<I", 30 + (1 << 24))
    tga_case("an extension offset with the high byte set is refused", 4, bytes(f3))
    f4 = bytearray(tga_file(extdata=ex))
    f4[-26:-22] = struct.pack("<I", 31)
    tga_case("an extension area with exactly 494 bytes before the footer is refused", 4, bytes(f4))
    f5 = bytearray(tga_file(extdata=ex))
    f5[-26:-22] = struct.pack("<I", 30 + 65536)
    tga_case("an extension offset with the third byte set is refused", 4, bytes(f5))
    tga_case("image type 8 is refused", 4, tga_file(imgtype=8, footer=False))
    f2 = tga_file(extdata=ex)
    tga_case("an extension area that does not fit before the footer is refused", 4, f2[:-26 - 300] + f2[-26:])
    big(row)
    tga_case("exactly 18 bytes and no footer gets one", 3, body[:18])
    tga_case("a header and an empty footer (44 bytes) gets an area", 3, body[:18] + struct.pack("<II", 0, 0) + b"TRUEVISION-XFILE.\0")
    tga_case("43 bytes ending like a footer have no footer", 3, body[:25] + b"TRUEVISION-XFILE.\0")
    tga_case("45 bytes with a footer", 3, body[:19] + struct.pack("<II", 0, 0) + b"TRUEVISION-XFILE.\0")
    tga_case("gamma 4660 / 2571 in a file without footer", 3, body, num=4660, den=2571)
    tga_case("gamma 4660 / 2571 set in place", 3, tga_file(extdata=ext_area()), num=4660, den=2571)
    tga_case("gamma 255 / 256 and 256 / 255", 3, body, num=255, den=256)
    tga_case("gamma 256 / 255", 3, body, num=256, den=255)
    tga_case("the default gamma 22 / 10 when no numbers are given", 3, body, num=-12345, den=-12345)
    tga_case("the default gamma set in place", 3, tga_file(extdata=ext_area()), num=-12345, den=-12345)
    tga_case("denominator 1 is allowed", 3, body, num=5, den=1)
    tga_case("numerator 65535 with denominator 1", 3, body, num=65535, den=1)
    tga_case("a file whose last bytes only look like a signature has no footer", 3, body + b"TRUEVISION-XFILE.\1")


# ================================================================================================================ 1803 output path
def srgb8(x):
    x = min(max(x, 0.0), 1.0)
    e = x * 12.92 if x <= 0.0031308 else 1.055 * x ** (1.0 / 2.4) - 0.055
    return int(math.floor(e * 255.0 + 0.5))


def output_path(scene, w, h, expo, sat, vig, file_):
    if w < 1 or h < 1 or len(scene) != 3 * w * h:
        return []
    out, codes = [], []
    for y in range(h):
        for x in range(w):
            i = y * w + x
            c = list(scene[3 * i:3 * i + 3])
            if vig > 0:
                s = min(max(vig, 0.0), 1.0)
                dx = (x + 0.5 - 0.5 * w) / (0.5 * w)
                dy = (y + 0.5 - 0.5 * h) / (0.5 * h)
                g = 1.0 - s * 0.5 * (dx * dx + dy * dy)
                c = [v * g for v in c]
            c = [v * expo for v in c]
            yl = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
            c = [yl + (v - yl) * sat for v in c]
            c = [v / (1.0 + v) if v > 0 else 0.0 for v in c]
            out += c
            codes += [srgb8(v) for v in c]
    return out + (codes if file_ else [])


def gen_outpath():
    row = "D8-ENSCAPE-SPLITB-1803"
    rng = random.Random(1803)
    scene = [round(rng.uniform(0.0, 12.0), 3) for _ in range(3 * 12)]
    def run(label, group, sc, w, h, expo=1.0, sat=1.0, vig=0.0, file_=0, tol=1e-12):
        want = output_path(sc, w, h, expo, sat, vig, file_)
        case(row, label, group, want, tol=tol, p=[w, h, expo, sat, vig, file_, 6500.0, 0.0], a=sc)
    run("every control neutral: the plain tone-mapped image (live window)", 1, scene, 4, 3, tol=1e-14)
    run("every control neutral: the plain tone-mapped image and its file codes", 1, scene, 4, 3, file_=1, tol=1e-14)
    run("a single pixel, neutral", 1, [0.25, 1.5, 0.0], 1, 1, tol=1e-14, file_=1)
    run("a single column of two pixels, neutral", 1, [0.25, 1.5, 0.0, 2.0, 0.1, 0.01], 1, 2, tol=1e-14, file_=1)
    run("black stays black", 1, [0.0] * 6, 2, 1, tol=0.0, file_=1)
    run("exposure scale 2", 2, scene, 4, 3, expo=2.0, file_=1)
    run("exposure scale 0.25", 2, scene, 4, 3, expo=0.25)
    run("saturation 0 gives the Rec.709 luminance in every channel", 2, scene, 4, 3, sat=0.0)
    run("saturation 1.6", 2, scene, 4, 3, sat=1.6, file_=1)
    run("exposure 3 and saturation 0.5 together", 2, scene, 4, 3, expo=3.0, sat=0.5)
    run("vignette 0.6 darkens toward the corners before the tone curve", 3, [round(rng.uniform(0.2, 8.0), 3) for _ in range(3 * 20)], 5, 4, vig=0.6, file_=1)
    run("vignette 1 with exposure 2", 3, [round(rng.uniform(0.2, 8.0), 3) for _ in range(3 * 15)], 5, 3, vig=1.0, expo=2.0)
    run("a negative vignette strength is off", 3, scene, 4, 3, vig=-0.5, tol=1e-14)
    case(row, "a buffer of the wrong size gives an empty frame", 3, [], p=[4, 3, 1.0, 1.0, 0.0, 1, 6500.0, 0.0], a=scene[:35])
    case(row, "a width of 0 gives an empty frame", 3, [], p=[0, 3, 1.0, 1.0, 0.0, 1, 6500.0, 0.0], a=[])
    case(row, "a height of 0 gives an empty frame", 3, [], p=[3, 0, 1.0, 1.0, 0.0, 1, 6500.0, 0.0], a=[])
    case(row, "a buffer one pixel too long gives an empty frame", 3, [], p=[4, 3, 1.0, 1.0, 0.0, 1, 6500.0, 0.0], a=scene + [0.1, 0.1, 0.1])
    case(row, "a buffer of three numbers too few gives an empty frame", 3, [], p=[4, 3, 1.0, 1.0, 0.0, 0, 6500.0, 0.0], a=scene[:33])
    # the codes of neutral cases must not sit near a rounding boundary of the 8-bit conversion
    for cs in CASES[row]:
        if cs["p"][5] and cs["want"]:
            n = 3 * int(cs["p"][0]) * int(cs["p"][1])
            for v in cs["want"][:n]:
                x = min(max(v, 0.0), 1.0)
                e = (x * 12.92 if x <= 0.0031308 else 1.055 * x ** (1 / 2.4) - 0.055) * 255.0
                assert abs((e - math.floor(e)) - 0.5) > 1e-6, cs["label"]


# ================================================================================================================ rows
ROWS = []


def row(rid, suffix, op, statement, clauses, rest, corpus, threshold):
    ROWS.append(dict(id=rid, test="extra::FamEnscape%s" % suffix, short="FamEnscape%s" % suffix, op=op, statement=statement, clauses=clauses, rest=rest, corpus=corpus, threshold=threshold))


def describe_rows():
    row("D8-ENSCAPE-SPLITB-0601", "DecalOpacityOnScreen", "DecalPass with the opacity control (outscape_sq29.h)",
        "Over a rendered image with a position and normal buffer, the decal pass blends the decal into every pixel inside the decal box as surface + (decal - surface) x (image alpha x opacity), with the opacity limited to 0..1 and counted as 0 when it is not a number: opacity 0 returns every pixel bit for bit as it was, opacity 1 shows the decal texel where its alpha is 1, 0.5 gives the mean, and the weight is the product of the image alpha and the opacity; pixels outside the box keep their colour.",
        [("c1", "opacity values 0, 0.25, 0.5, 0.9 and 1 give surface + (decal - surface) x alpha x opacity at every pixel"), ("c2", "opacity NaN counts as 0, opacity above 1 or infinite as 1, negative as 0, and opacity 0 leaves the image bit for bit"), ("c3", "pixels outside the box along the width, the height and the depth, pixels that see no surface and a buffer with fewer or more pixels than the image keep their colour (at opacity 0.5 and 1)")],
        "the opacity control in the settings window and the renderer blending the decal on a graphics card (equality with the reference application's screen output)",
        "Table k0601c of dino8-kernel/tests/extra/data/fam_enscape_data.h: cases of a 6-pixel wall image with a 2x2 decal image of alpha 1, 0.5, 0.25 and 0 at opacities 0, 0.25, 0.5, 0.9, 1, NaN, 2, -1 and infinity, written by tools/xo/family_harness/gen_enscape.py (independent Python oracle).",
        "each blended value within 1e-12 of the oracle; opacity 0 bit for bit")
    row("D8-ENSCAPE-SPLITB-0603", "HostUnitNamesAndLengths", "ParseModelUnitName and HostToMetres (outscape_sq29.h)",
        "A host unit setting given as text is read into the model unit (mm, cm, m, km, in, ft, yd, mi, also written out in full in either spelling and in singular or plural, in any letter case and with spaces or tabs around it; any other text is refused), and the other lengths a host passes are converted to metres with the same exact factors (1 in = 0.0254 m, 1 ft = 0.3048 m, 1 yd = 0.9144 m, 1 mile = 1609.344 m): the tile size, offsets, bevel radius and relief height of a material and the position and the near and far distances of a sound source, while the texture rotation angle and the sound level in decibels are not lengths and pass unchanged.",
        [("c1", "every unit name in its accepted spellings reads into its unit and every other text (empty, misspelt, with extra characters) is refused"), ("c2", "material and sound lengths convert with the factor of each of the eight units and angles and levels do not change")],
        "the host bridges actually reading the unit setting from the model document and passing materials, textures and sound through this conversion in every host (equality with the reference application's behaviour)",
        "Table k0603c: 56 text cases (36 accepted spellings, 20 refused) and 9 conversion cases (one per unit and a zero case, and the angle and level case) from gen_enscape.py.",
        "unit index and ok flag exact; converted lengths within 1e-12 relative")
    row("D8-ENSCAPE-SPLITB-0606", "OpeningAreaLight", "IesOpeningArea and IesOpeningLuminance (outscape_sq29.h)",
        "The luminous opening of a photometric file becomes an area light: its width, length and height in metres follow from the unit type (a file in feet is converted with 1 ft = 0.3048 m, so a square foot is 0.09290304 square metres; a file in metres keeps its numbers) and its area in square metres is width x length with a side that is not above 0 counted as 0 (a point source has area 0 and no luminance, NaN), while a profile that did not parse, has a unit type other than feet or metres or a side that is not a number gives NaN; the luminance seen from a direction at vertical angle v is the candela of the table divided by the area times cos v, and is 0 from 90 degrees up; the candela is read from a table over horizontal angles (rows) and vertical angles (columns) bilinearly, with the horizontal angle folded into one turn, then mirrored by the layout the first and last horizontal angle of a type C table declare (a single angle: that angle; 0 to 90 degrees: into the first quarter turn about the 0-180 and 90-270 planes; 0 to 180: about the 0-180 plane; 90 to 270: about the 90-270 plane; each end of the range within 1e-9 degrees; any other range: as it stands) and then held between the first and the last horizontal angle of the table (the layouts of type A and B tables are left to the remainder row), a repeated horizontal or vertical angle being a hard step, and nothing (0) outside the vertical range of the table with a tolerance of 1e-9 degrees at both ends.",
        [("c1", "area in square metres for files in feet and in metres, and luminance = candela / (area cos v) at several directions"), ("c2", "point sources, negative sides, other unit types, unparsed profiles, non-finite directions and directions from 90 degrees up"), ("c3", "the table read on 2 x 2, 3 x 3, 3 x 4 and 6 x 5 tables at and between the grid angles, with horizontal angles folded, held at the first and last angle, and the 1e-9 degree tolerance of the vertical range")],
        "the unit handling of photometric files inside the renderer's light loader and the area light being drawn from the opening (equality with the reference application's lights), and the reading of type A and B tables (the front-mirrored and front-signed layouts, where the horizontal angle is mirrored or signed into the stored range)",
        "Table k0606c: 59 cases with a 7 x 5 full-turn candela table (vertical 0 to 180, horizontal 0 to 360) of 11 query directions each, openings in feet and metres, point sources, negative sides, unit types 0 and 3 and an unparsed file, from gen_enscape.py.",
        "each area and luminance within 1e-12 relative of the oracle; NaN where the oracle has NaN")
    row("D8-ENSCAPE-SPLITB-0607", "LampPoseTurnsPattern", "LampPoseFromYawPitchRoll and IesCandelaTowardWorld (outscape_sq29.h)",
        "A photometric lamp placed with a pose turns its pattern with it: the pose is the rotation Rz(yaw) Ry(pitch) Rx(roll) in degrees (angles that are not finite count as 0), the candela sent toward a world direction is the table value (a type C table, read as in the opening row) at the vertical angle from the lamp's own nadir and the horizontal angle atan2(local y, local x) of that direction in the lamp's frame (on the lamp's axis the horizontal angle does not matter when the table's first and last vertical columns are equal over all horizontal angles, as the planes of a lamp meet there), so a yaw turns the pattern about the vertical axis, a pitch or roll tips the lamp, a full turn restores the pattern, and a zero or non-finite direction, a profile that did not parse or a table without angles gives 0.",
        [("c1", "candela toward 13 world directions for yaw, pitch, roll and combined poses equals the table read in the lamp's frame"), ("c2", "non-finite angles count as 0, zero and non-finite directions give 0, a full turn restores the pattern, a lamp pitched 180 degrees reads the table upside down")],
        "the rotation control of the light in the settings window and the transform of the light following its lamp asset in the scene (equality with the reference application), and lamps whose table is of type A or B",
        "Table k0607c: 20 cases with a 7 x 5 candela table whose first and last vertical columns are equal for all horizontal angles, 13 directions each, for poses with yaw 0, 30, 90, 180, 270, 450, -90, 45 and 359, pitch 90, -90, 35 and 180, roll 90 and -40, two combined poses, non-finite angles and degenerate directions, from gen_enscape.py (matrix product written out in Python).",
        "each candela within 1e-12 relative of the oracle")
    row("D8-ENSCAPE-SPLITB-0608", "DistanceHazePerPixel", "ApplyDepthHaze (outscape_sq29.h)",
        "Distance haze is applied per pixel from the depth buffer: a pixel at finite depth d (metres) becomes surface x t + air x (1 - t) with t = exp(-sigma d) and sigma = ln(50) / visibility x density, so a black and a white target lose contrast by the factor t (0.02 at the visibility with density 1); a pixel without a finite depth (background) keeps its colour, a negative depth counts as 0, and haze that is switched off, a visibility or density that is not a positive finite number, or a depth buffer of another length leaves the image unchanged.",
        [("c1", "the haze values for depths between 0 and 150000 m at visibilities 200 m, 1 km and 50 km, densities 0.5, 1 and 2 and two air colours, and the 2 percent contrast at the visibility"), ("c2", "background and non-numeric depths, negative depth, switched off, visibility and density that are 0, negative, NaN or infinite, buffers of another length and an empty image")],
        "the clear-air haze controls in the settings window and the renderer applying the haze inside its image pipeline on a graphics card (equality with the reference application)",
        "Table k0608c: 8 value cases and 18 edge cases of a 6-pixel image (black, white and four colours) with depths from 0 to 150000 m, from gen_enscape.py.",
        "each channel within 1e-12 relative of the oracle")
    row("D8-ENSCAPE-SPLITB-0610", "DecalDrawnOnSurfaces", "DecalPass (outscape_sq29.h)",
        "The decal pass draws the projected image on the scene: for every pixel of a position buffer that sees a surface inside the decal's box, the image is read at the projected coordinates (u = across / width + 1/2, v = 1/2 - up / height, the nearest texel, the far edges belonging to the last texel) and laid over the surface colour with the texel's alpha; pixels outside the closed box (also by a hair), pixels that see no surface, a box of unusable size or a point that is not finite keep their colour bit for bit, and a buffer or image of the wrong size draws nothing.",
        [("c1", "pixels inside the box take the image texel (image orientation, box edges closed, a turned and a shifted decal)"), ("c2", "background pixels, pixels outside the box, unusable boxes, non-finite positions and mismatching buffers keep the surface")],
        "the placement tool of the decal and the renderer drawing the decal on a graphics card for the real scene geometry (equality with the reference application's picture)",
        "Table k0610c: 4 cases with 8, 8, 7 and 5 pixels (a wall decal, box edges, a decal projected along +x, a shifted decal) and 7 edge cases from gen_enscape.py.",
        "each channel within 1e-12 of the oracle")
    row("D8-ENSCAPE-SPLITB-0611", "DecalTypedSize", "DecalSizeFromTypedLengths (outscape_sq29.h)",
        "The size typed for a decal in a host length unit is turned into metres with the proportions of the image kept: both sizes given are used as given, one given sets the other from the pixel aspect of the image, neither given makes the decal 1 unit of the typed unit wide, a size that is not a finite number above 0 counts as not given, and an image with a side below 1 pixel gives 0 x 0; the factors of the eight units are the exact ones (1 in = 0.0254 m, 1 ft = 0.3048 m).",
        [("c1", "width only, height only, both and neither, in every unit, on wide, tall and square images"), ("c2", "sizes that are NaN, infinite, zero or negative count as not given, and images with a side of 0 give 0 x 0")],
        "the size fields of the decal tool in the settings window and the host bridge handing the typed text and its unit over (equality with the reference application)",
        "Table k0611c: 14 value cases (width 3 in each of the 8 units on a 2:1 image and 6 mixed cases) and 8 edge cases from gen_enscape.py.",
        "each size within 1e-12 relative of the oracle")
    row("D8-ENSCAPE-SPLITB-0617", "DecalConformsToCurves", "DecalPass with bilinear reading and the grazing fade (outscape_sq29.h)",
        "The decal pass follows a curved surface by its normals and filters the image: on a cylinder of radius 1 seen by a projector along -y the surface points inside the box take u = sin(angle) / 2 + 1/2; the image is read nearest or bilinear (texel centres at (i + 1/2) / width, the edge texels repeating beyond the outermost centres, colour and alpha alike); with a fade cosine c in (0, 1] (values above 1 count as 1, 0, negative or NaN switch the fade off) the weight of the decal is multiplied by clamp(cos / c) where cos is the cosine between the surface normal and the direction back to the projector, so surfaces turned away from the projector or with a normal that is not a number get nothing and surfaces seen edge-on fade out.",
        [("c1", "bilinear and nearest reading at texel centres, between texels and beyond the outermost centres of 4x3 and 3x2 images, and on the cylinder without fade"), ("c2", "the grazing fade for fade cosines 0.25, 0.5, 1 and 2, off for 0, negative and NaN, and the NaN normal")],
        "the renderer wrapping the decal over real meshes with texture filtering on a graphics card, and the rule of the reference application for the grazing-angle fade (equality with its picture)",
        "Table k0617c: 8 cylinder and flat-wall cases with 10, 10 and 24 pixels from gen_enscape.py (angles -90 to 180 degrees on the cylinder, 4x3 and 3x2 random images).",
        "each channel within 1e-12 of the oracle")
    row("D8-ENSCAPE-SPLITB-0620", "FogShaftsRayMarched", "MarchShaftRadiance (outscape_sq29.h)",
        "The light shaft of a lit slit in fog is found by ray marching: a camera ray is cut into equal pieces, the midpoint of each is tested for sun light through the slit, and the lit pieces add exp(-sigma_t t) dt along the ray; the sum times sigma_s x Henyey-Greenstein phase x illuminance is the in-scattered radiance, a density multiplier scales both coefficients, a sun parallel to the wall is not blocked, a sample exactly on the wall plane is lit only when it lies in the slit, a sample exactly at the slit edge is lit, and fewer than 1 step, a ray length, scattering, extinction, illuminance or density that is not above 0 (or not finite for the density) gives exactly 0; with 1500 or 4000 steps the value is within half a percent of a 300000-step march of the same model.",
        [("c1", "march values for 1 to 333 steps, fog densities and phase asymmetries, slit widths, a ray in the open half space and a ray that misses the beam"), ("c2", "zero results for steps below 1, ray length 0, no scattering, no extinction, no sun, density 0, NaN or infinite"), ("c3", "1500 and 4000 steps against the 300000-step reference within half a percent")],
        "the shadow maps and the volumetric pass of the renderer on a graphics card, and the fog density controls in the settings window (equality with the reference application)",
        "Table k0620c: 21 cases of the geometry of a slit wall in the plane y = 0 with the sun at (0.3, 0.8, 0.5) normalised and a camera ray from (-4, -3, 0), plus two convergence cases, from gen_enscape.py.",
        "exact-model cases within 1e-12 relative; the two convergence cases within 0.5 percent")
    row("D8-ENSCAPE-SPLITB-1803", "OutputPathIsNeutral", "RenderOutputPath (outscape_sq29.h)",
        "One frame through the whole output path (lens stage, then exposure scale, white balance, saturation and the tone curve, then for an image file the sRGB encoding to 8-bit codes) with every control neutral (exposure 1, white balance at 6500 K with tint 0, saturation 1, lens effects off) equals the plain Reinhard tone-mapped image x / (1 + x) in every channel, and its file codes are the 8-bit sRGB codes of that image; exposure scale and saturation act as multiplication by the scale and mixing with the Rec.709 luminance, the artistic vignette (gain 1 - s x (dx^2 + dy^2) / 2) acts before them, and a frame of the wrong size or without pixels gives an empty frame.",
        [("c1", "neutral controls give x / (1 + x) in the live values and the 8-bit sRGB codes in the file"), ("c2", "exposure scale 0.25, 2 and 3 and saturation 0, 0.5 and 1.6 give the oracle's values"), ("c3", "vignette strengths 0.6 and 1 act before exposure, a negative strength is off, and frames of the wrong size are empty")],
        "the output path through the real render window and the export commands of the application with white balance away from the reference temperature and the other lens effects on (equality with the reference application's output)",
        "Table k1803c: 14 cases of 4 x 3, 5 x 4, 5 x 3, 2 x 1 and 1 x 1 frames of random scene values from 0 to 12 with the 8-bit codes not near a rounding boundary, from gen_enscape.py.",
        "linear values within 1e-14 (neutral) or 1e-12 of the oracle; codes exact")
    row("D8-ENSCAPE-SPLITB-1804", "FrameMeteringAndScale", "AutoExposeFrame and LampLitFloorFrame (outscape_sq29.h)",
        "A rendered frame is metered and scaled: the pixel luminance is the Rec.709 weighting 0.2126 R + 0.7152 G + 0.0722 B, the log average is exp(mean ln(1e-4 + max(L, 0))), the scale is the key (0.18 unless set) over that log average and every pixel is multiplied by it (a frame without pixels keeps scale 1); a floor frame lit by one isotropic lamp (illuminance I H / d^3 with I = lumens / (4 pi), luminance albedo x E / pi) at 800 lumens and one at 100000 lumens, each metered and scaled, have mean display values x / (1 + x) that match the model to 1e-9 and differ from each other by under 1e-5, and the darker frame gets the larger scale.",
        [("c1", "the luminance of a rendered lamp-lit floor frame over several sizes"), ("c2", "floor frames with a size, pitch, lumens or height that is not usable are empty"), ("c3", "the log average, scale and scaled pixels of coloured, black, negative, single-pixel, custom-key and empty frames"), ("c4", "the night frame (800 lumens) and the daylit frame (100000 lumens): each mean display value and scale matches the model within 1e-9, the two means differ by under 1e-5 (the difference itself is pinned), and the darker frame gets the larger scale")],
        "metering a frame really rendered by the path tracer and applying the scale in the render window (equality with the reference application)",
        "Table k1804c: 5 floor frames (5x4, 1x7, 1x1, 9x2), 7 refused frame cases, 9 metering cases and the night/day pair from gen_enscape.py.",
        "each value within 1e-12 relative (1e-9 for the night and day pair)")
    row("D8-ENSCAPE-SPLITB-1807", "TextureSampledThroughTransform", "RenderTextureOnQuad (outscape_sq29.h)",
        "A renderer sampling an image through the rotate and flip: each output pixel centre of a quad is a surface point (u to the right, v up), its image point is found by undoing the counter-clockwise rotation about the centre (1/2, 1/2) and then the flips, and the texture is read there (v measured downwards) nearest or bilinear with the wrap mode repeat, clamp or mirror, so that quarter turns are exact permutations of the texels (90 degrees turns the picture counter-clockwise), flips mirror it, other angles sample between texels with the wrap mode filling the corners, an angle that is not finite counts as 0, and a texture of the wrong size or an output below 1 x 1 gives nothing.",
        [("c1", "identity, flips, quarter turns and their combinations on 4x4 and 3x2 textures, nearest and bilinear"), ("c2", "angles 30, -50.5 and 135 with each wrap mode, non-finite angles and empty results")],
        "the rotation and flip controls of the material editor and the renderer sampling images this way on a graphics card (equality with the reference application)",
        "Table k1807c: 34 cases from gen_enscape.py (independent index mapping and wrap arithmetic).",
        "each texel within 1e-12 of the oracle")
    row("D8-ENSCAPE-SPLITB-1808", "HeightTextureNormals", "HeightTextureNormals and HeightTextureDiffuse (outscape_sq29.h)",
        "An 8-bit height texture perturbs the shading normal: a code c (limited to 0..255) is the height c / 255, the slope at a texel is the central difference of its neighbours (one sided at an edge) divided by the texel pitch and multiplied by the height scale, the tangent-space normal is (-sx, -sy, 1) / length, and the diffuse factor is max(0, n . l) for the normalised light direction (0 for a zero or non-finite light); a texture of the wrong size, a pitch that is not positive and finite or a scale that is not finite gives flat normals (0, 0, 1) and a size below 1 gives nothing.",
        [("c1", "normals of ramps along x and y, random 5x4 maps, single rows, columns and pixels, scale 0 and negative scale"), ("c2", "diffuse factors for eight light directions including zero, non-finite and below the surface"), ("c3", "codes out of range, wrong size, pitch and scale that are unusable, and empty sizes")],
        "the height-scale control in the settings window and the renderer reading a height texture from the material on a graphics card (equality with the reference application)",
        "Table k1808c: 10 normal cases, 8 light cases and a ramp case, and 10 refusal and limiting cases from gen_enscape.py.",
        "each normal component and factor within 1e-12 of the oracle")
    row("D8-ENSCAPE-SPLITB-1809", "TwoSidedShadingWithShadows", "RenderTwoSidedFrame (outscape_sq29.h)",
        "Surfaces without a closed volume are shaded from both sides in a small ray-cast frame: for each pixel of a pinhole camera the nearest hit at a distance above 1e-9 in a closed triangle (edges and vertices count) is found without back-face culling (a triangle is hit from either side), the shading normal is its normal turned toward the viewer, the radiance is albedo / pi x illuminance x max(0, n . toSun), a plane seen from behind and lit from behind gives the same picture as the mirror configuration in front, light on the other side of the surface from the viewer gives 0, the winding of the triangles does not change the picture, and with shadows on a shadow ray toward the sun that meets any triangle takes the light away; pixels that hit nothing have depth +infinity and radiance 0.",
        [("c1", "planes seen from the front and behind with different sun directions, windings and image sizes"), ("c2", "shadow of an occluder with shadows on and off, nothing hit, a degenerate triangle, triangle behind the camera, nearer of two planes, and unusable sizes")],
        "the renderer shading every open surface this way in its path-traced and raster paths on a graphics card (equality with the reference application's picture)",
        "Table k1809c: 9 value cases and 10 shadow and edge cases of 7 x 5, 11 x 9 and 9 x 7 pixels from gen_enscape.py (Moller-Trumbore written again in Python); primary-ray barycentric margins are above 1e-5.",
        "depth and radiance within 1e-12 of the oracle")
    row("D8-ENSCAPE-SPLITB-2601", "ClipPlanesOfTheScene", "ClipPlanesForScene and DepthBufferValue (outscape_sq29.h)",
        "The clip planes follow the whole scene: the boxes of the model that are usable (finite, no corner below its opposite corner) are united and the near and far distances are the least (not below the minimum near distance, 0.01 by default) and greatest depth of a corner of that union along the viewing direction, so adding, moving or deleting a box moves the planes, and a scene with no usable box, a box wholly behind the camera, a zero viewing direction or a minimum near that is not above 0 is refused; the depth buffer value of a point at distance z is f (z - n) / (z (f - n)) (0 at the near plane, 1 at the far plane, NaN unless 0 < n < f and z > 0), a flat box (a point or a plane) is usable, every corner of the scene that lies from the near to the far distance in front of the camera gets a value between 0 and 1 and a corner at or behind the camera gets NaN, and the inverse n f / (f - d (f - n)) gives back the distance (+infinity where the denominator is not above 0).",
        [("c1", "planes for one box, two boxes, a deleted box, a moved box, camera inside the box, oblique views and unit and non-unit view directions"), ("c2", "unusable boxes ignored, empty and behind-the-camera scenes, zero direction and unusable minimum refused"), ("c3", "the corners of the scene in front of the camera between 0 and 1 in the depth buffer, and NaN for corners at or behind the camera"), ("c4", "depth value at the planes and between, and its refusals"), ("c5", "depth distance as the inverse, infinite beyond the limit, and its refusals")],
        "the renderer taking these planes for its depth buffer on a graphics card, and the scene bounds being tracked as the model is edited in the host (equality with the reference application)",
        "Table k2601c: 19 plane cases, 4 corner cases, 17 depth value cases and 12 distance cases from gen_enscape.py (corner enumeration written out in Python).",
        "planes and depth values within 1e-12 relative of the oracle")
    row("D8-ENSCAPE-SPLITB-2603", "ExrAndTgaTags", "ExrTagSrgbChromaticities and TgaTagGamma (outscape_sq29.h)",
        "Exported EXR and TGA files carry a colour tag by their file layout: an OpenEXR (version 2, not multi-part) header gets the attribute named chromaticities of type chromaticities with the 32 bytes of eight little-endian floats 0.64, 0.33, 0.30, 0.60, 0.15, 0.06 (red, green, blue) and 0.3127, 0.3290 (white), replaced in place when the attribute exists (only with that type and size) and otherwise added after the last attribute just before the header's terminating zero; a TGA file (image type 1, 2, 3, 9, 10 or 11) gets the gamma field of the version 2 extension area (two 16-bit numbers at offset 478 of the 495-byte area, 22 and 10 by default), set in place when the footer points at an area, inserted as a new area in front of the footer when the footer has none, and with a new area and footer appended when there is no footer; everything else stays byte for byte and refused files (bad magic or version, multi-part, cut-off header, wrong attribute type or size, other image types, area of another size or beyond the footer, a denominator below 1 or numbers above 65535) are left unchanged.",
        [("c1", "EXR: insertion, replacement in the middle and at the end, already tagged, tiled and long-name files"), ("c2", "EXR refusals: multi-part, magic, versions, unterminated header, attribute past the end, wrong type or size, short and empty buffers"), ("c3", "TGA: no footer, footer without area, footer with a developer offset, update in place, other gamma numbers and the allowed image types"), ("c4", "TGA refusals: image types 0, 4 and 12, bad numerators and denominators, short buffers, an area of another size or not fitting"), ("c5", "files of more than 16 MiB: offsets and attribute sizes with the high byte set are read and written whole")],
        "the export commands writing these tags into the files they save, the EXR and TGA tags in the stereo and cube-face exports, and the rule of the reference application for what these tags mean for its readers",
        "Table k2603c: 22 EXR cases and 28 TGA cases of complete small files built byte by byte from the OpenEXR header layout and the TGA 2.0 extension area layout in gen_enscape.py.",
        "output bytes exact")


# ================================================================================================================ output
def fmt(x):
    if x != x:
        return "kNaN"
    if x == INF:
        return "kInf"
    if x == -INF:
        return "-kInf"
    if x == int(x) and abs(x) < 1e15:
        return "%d.0" % int(x)
    return repr(float(x))


def vec(v):
    return "{" + ",".join(fmt(x) for x in v) + "}"


def write_all():
    out = ["// GENERATED by tools/xo/family_harness/gen_enscape.py - do not edit; regenerate with the script.", "// Oracle tables of the enscape family: expected values come from the Python models in the generator, never from the C++ under test.",
           "#pragma once", "", '#include "../fam_enscape_types.h"', "", "namespace fam_enscape {", ""]
    for r in ROWS:
        suf = r["id"].split("-")[-1]
        out.append("inline const std::vector<Case> k%sc = {" % suf)
        for c in CASES[r["id"]]:
            lab = c["label"].replace("\\", "\\\\").replace('"', '\\"')
            s = "".join(("\\%03o" % ord(ch)) if (ord(ch) < 32 or ord(ch) > 126) else ("\\\\" if ch == "\\" else ('\\"' if ch == '"' else ch)) for ch in c["s"])
            out.append('  {"%s", %d, %r, %s, %s, %s, %s, %s, %s, "%s"},' % (lab, c["group"], float(c["tol"]), vec(c["p"]), vec(c["a"]), vec(c["b"]), vec(c["c"]), vec(c["d"]), vec(c["want"]), s))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_enscape")
    p = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_enscape_data.h")
    open(p, "w").write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_enscape.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_enscape_data.h through fam_enscape_support.h.",
         '#include "data/fam_enscape_data.h"', '#include "fam_enscape_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        suf = r["id"].split("-")[-1]
        t.append("D8_EXTRA_TEST(%s) {" % r["short"])
        t.append("  const std::vector<fam_enscape::Case>& cases = fam_enscape::k%sc;" % suf)
        for cl, _txt in r["clauses"]:
            g = int(cl[1:])
            t.append("  // clause: %s %s" % (r["id"], cl))
            t.append('  fam_enscape::CheckGroup("%s", cases, fam_enscape::Run%s, %d);' % (r["id"], suf, g))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_enscape_tests.cpp"), "w").write("\n".join(t))
    rows_out = []
    for r in ROWS:
        rr = dict(r)
        rr["clauses"] = [{"id": a, "text": b} for a, b in r["clauses"]]
        rr["cases"] = len(CASES[r["id"]])
        rows_out.append(rr)
    json.dump(rows_out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "enscape_rows.json"), "w"), indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(ROWS), sum(len(v) for v in CASES.values())))


CORPUS_DESC = {
    "0601": "a 6-pixel wall image with a 2x2 decal image of alpha 1, 0.5, 1 and 0.25 at opacities 0, 0.25, 0.5, 0.9 and 1 and the edge opacities NaN, 2, -1 and infinity, and an 8-pixel image with pixels outside the box, a pixel that sees no surface and buffers of the wrong length",
    "0603": "36 accepted and 20 refused unit texts, and the material and sound lengths in each of the eight units, a zero case and an angle and level case",
    "0606": "a 7 x 5 full-turn candela table (vertical 0 to 180 degrees, horizontal 0 to 360) with up to 11 query directions, tables whose first two horizontal angles are equal (ranges 0 to 50 and 20 to 60, read at, below, between and above them), openings in feet and metres, point sources, negative sides, unit types 0 and 3, an unparsed file and non-finite directions, 2 x 2, 3 x 3, 3 x 4 and 6 x 5 tables, tables with a single or a repeated horizontal or vertical angle read at and between their angles, 25 three-angle tables and two two-angle tables with a horizontal range next to the three symmetric layouts (0 to 89, 0 to 91, 1 to 90, 0 to 90.0000005, 0 to 90.000000002 and the like for 0 to 180 and 90 to 270, and -90 to 270) read as they stand, and the type C layouts 0 to 90, 0 to 180 and 90 to 270 (11 ranges, ends also 1e-9 and 5e-10 degrees off) with 2, 3 and 5 horizontal angles read over the whole circle, at the mirror planes and next to them, and a table with vertical angles from -90 to 90",
    "0607": "a 7 x 5 candela table whose first and last vertical columns are equal for all horizontal angles, 13 world directions, poses with yaw 0, 30, 90, 180, 270, 450, -90, 45 and 359, pitch 90, -90, 35 and 180, roll 90, -40 and combined poses, non-finite angles and degenerate directions, a 2 x 2 table, and 36 three-row tables whose horizontal range is next to (25) or equal to (11) the layouts 0 to 90, 0 to 180 and 90 to 270 read through three yaw poses each",
    "0608": "a 6-pixel image (black, white and four colours) with depths from 0 to 150000 m at visibilities 200 m, 1 km and 50 km, densities 0.5, 1 and 2, two air colours, background and non-numeric depths, switched-off and unusable settings",
    "0610": "wall, edge, turned, shifted and uncovered-pixel decal cases with a 2x2 image, and unusable boxes, non-finite positions and mismatching buffers",
    "0611": "width 3 typed in each of the eight units on a 2:1 image, height-only, both, neither, tall and square images, and sizes that count as not given",
    "0617": "a cylinder of radius 1 seen along -y at angles -90 to 180 degrees with a 3x2 random image, fade cosines 0.25 to 2, NaN normals, and a flat wall with a 4x3 random image read bilinear and nearest",
    "0620": "a slit wall in the plane y = 0 with the sun at (0.3, 0.8, 0.5) normalised and a camera ray from (-4, -3, 0), step counts 1 to 333, densities, phase asymmetries, slit widths, zero cases, and two convergence cases against a 300000-step reference",
    "1803": "frames of 4 x 3, 5 x 4, 5 x 3, 2 x 1 and 1 x 1 pixels of random scene values from 0 to 12 whose 8-bit codes are not near a rounding boundary, exposure and saturation settings, vignette strengths and unusable sizes",
    "1804": "lamp-lit floor frames of several sizes, refused frame sizes, metering of coloured, black, negative, single-pixel, custom-key and empty frames, and the night and daylit pair",
    "1807": "a 4x4 and a 3x2 random texture on quads of several sizes with identity, flips, quarter turns, angles 30, -50.5 and 135, each wrap mode, both filters and unusable inputs",
    "1808": "ramps, random 5x4 maps, single rows, columns and pixels, scale 0 and negative, eight light directions, codes out of range, and unusable sizes, pitch and scale",
    "1809": "planes seen from the front and behind with three sun directions and both windings, a shadowing triangle with shadows on and off, nothing hit, a degenerate triangle, a triangle behind the camera, two planes and unusable sizes; primary-ray barycentric margins are above 1e-5",
    "2601": "boxes added, deleted and moved, camera inside a box, oblique views, unusable boxes, corner depth values, depth values at and between the planes, and distances with their refusals",
    "2603": "complete small EXR files built byte by byte from the OpenEXR header layout and TGA files built from the TGA 2.0 extension-area layout, with insertion, replacement, other gamma numbers and refusals, and extension areas whose size field is 0, 256, 494, 496 and 65535",
}


def finish_rows():
    ROWS[:] = [r for r in ROWS if r]
    for r in ROWS:
        suf = r["id"].split("-")[-1]
        cs = CASES[r["id"]]
        groups = {}
        for c in cs:
            groups[c["group"]] = groups.get(c["group"], 0) + 1
        gs = ", ".join("group %d: %d" % (g, groups[g]) for g in sorted(groups))
        r["corpus"] = "Table k%sc of dino8-kernel/tests/extra/data/fam_enscape_data.h: %d cases (%s) written by tools/xo/family_harness/gen_enscape.py from an independent Python oracle: %s." % (suf, len(cs), gs, CORPUS_DESC[suf])


if __name__ == "__main__":
    gen_decal()
    gen_size()
    gen_units()
    gen_opening()
    gen_pose()
    gen_haze()
    gen_shaft()
    gen_meter()
    gen_texture()
    gen_height()
    gen_twosided()
    gen_clip()
    gen_tags()
    gen_outpath()
    describe_rows()
    finish_rows()
    for r in ROWS:
        print(r["id"], len(CASES[r["id"]]))
    write_all()
