#!/usr/bin/env python3
"""Generator of the censusnineteen family (Blender compositor-node pixel maths rows, L1 render-anim).

Writes dino8-kernel/tests/extra/data/fam_censusnineteen_data.h, dino8-kernel/tests/extra/fam_censusnineteen_tests.cpp and
tools/xo/family_harness/censusnineteen_rows.json. Expected values come from the independent oracles below (written from the
published definitions: the standard colorsys HSV conversion, Rec. 709 luma and chroma, the sRGB transfer function, discrete
convolution, arithmetic mean and population standard deviation; nothing calls the C++ under test). Standard library only.
Run from the repository root:  python3 tools/xo/family_harness/gen_censusnineteen.py
"""
import colorsys
import json
import math
import os
import random

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusnineteen"
TOL = 1e-12


def lit(v):
    return "%r" % float(v)


# ------------------------------------------------------------------------------------------------------------- image helpers (lists of rows)
def mkimg(w, h, c, seed, lo=0.0, hi=1.0):
    rnd = random.Random(seed)
    return [[[round(lo + (hi - lo) * rnd.random(), 4) for _ in range(c)] for _ in range(w)] for _ in range(h)]


def flat(img):
    return [v for row in img for px in row for v in px]


def dims(img):
    return len(img[0]), len(img), len(img[0][0])


def clampi(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def px(img, x, y):
    w, h, _ = dims(img)
    return img[clampi(y, 0, h - 1)][clampi(x, 0, w - 1)]


def luma(r, g, b):
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


# ------------------------------------------------------------------------------------------------------------------------------ oracles
def ramp(v, lo, hi):
    return min(1.0, max(0.0, (v - lo) / (hi - lo)))


def o_channel(i):
    model, ch, r, g, b, lo, hi = i
    if hi <= lo or ch not in (0, 1, 2):
        return []
    if model == 0:
        v = (r, g, b)
    elif model == 1:
        v = colorsys.rgb_to_hsv(r, g, b)
    else:
        y = luma(r, g, b)
        v = (y, (b - y) / (2 * (1 - 0.0722)) + 0.5, (r - y) / (2 * (1 - 0.2126)) + 0.5)
    return [ramp(v[int(ch)], lo, hi)]


def o_luma(i):
    r, g, b, lo, hi = i
    return [] if hi <= lo else [ramp(luma(r, g, b), lo, hi)]


def chroma(r, g, b):
    y = luma(r, g, b)
    return (b - y) / (2 * (1 - 0.0722)), (r - y) / (2 * (1 - 0.2126))


def ramp2(d, tol, fall):
    if tol < 0 or fall < 0:
        return []
    if fall == 0:
        return [1.0 if d > tol else 0.0]
    return [min(1.0, max(0.0, (d - tol) / fall))]


def o_chroma(i):
    r, g, b, kr, kg, kb, tol, fall = i
    a = chroma(r, g, b)
    k = chroma(kr, kg, kb)
    return ramp2(math.sqrt((a[0] - k[0]) ** 2 + (a[1] - k[1]) ** 2), tol, fall)


def o_diff(i):
    r, g, b, kr, kg, kb, tol, fall = i
    return ramp2(max(abs(r - kr), abs(g - kg), abs(b - kb)), tol, fall)


def o_colorkey(i):
    r, g, b, kr, kg, kb, th, ts, tv = i
    if min(th, ts, tv) < 0:
        return []
    a = colorsys.rgb_to_hsv(r, g, b)
    k = colorsys.rgb_to_hsv(kr, kg, kb)
    dh = abs(a[0] - k[0])
    dh = min(dh, 1 - dh)
    return [0.0 if (dh <= th + 1e-9 and abs(a[1] - k[1]) <= ts + 1e-9 and abs(a[2] - k[2]) <= tv + 1e-9) else 1.0]


def o_spill(i):
    r, g, b, ch, mode, k = i
    if ch not in (0, 1, 2) or mode not in (0, 1) or k < 0:
        return []
    v = [r, g, b]
    others = [v[(int(ch) + 1) % 3], v[(int(ch) + 2) % 3]]
    ref = (others[0] + others[1]) / 2 if mode == 0 else max(others)
    v[int(ch)] = v[int(ch)] - k * max(0.0, v[int(ch)] - ref)
    return v


def srgb(v):
    if v <= 0:
        return 0.0
    return 12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055


def o_display(i):
    w, h, c = int(i[0]), int(i[1]), int(i[2])
    d = i[3:]
    if w < 1 or h < 1 or c != 4 or len(d) != 4 * w * h:
        return []
    return [w, h] + [v if k % 4 == 3 else srgb(v) for k, v in enumerate(d)]


def unflat(w, h, c, d):
    return [[[d[(y * w + x) * c + k] for k in range(c)] for x in range(w)] for y in range(h)]


def o_convolve(i):
    w, h, c, kl = int(i[0]), int(i[1]), int(i[2]), int(i[3])
    ker = i[4:4 + kl]
    d = i[4 + kl:]
    if len(ker) != 9 or len(d) != w * h * c:
        return []
    img = unflat(w, h, c, d)
    out = []
    for y in range(h):
        for x in range(w):
            for k in range(c):
                s = 0.0
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        # true convolution: kernel entry for offset (dx, dy) multiplies the pixel at (x - dx, y - dy)
                        s += ker[(dy + 1) * 3 + (dx + 1)] * px(img, x - dx, y - dy)[k]
                out.append(s)
    return [w, h] + out


def o_dirblur(i):
    w, h, c, dx, dy, n = [int(v) for v in i[:6]]
    d = i[6:]
    if n < 0:
        return []
    img = unflat(w, h, c, d)
    out = []
    for y in range(h):
        for x in range(w):
            for k in range(c):
                out.append(sum(px(img, x + j * dx, y + j * dy)[k] for j in range(n + 1)) / (n + 1))
    return [w, h] + out


def o_despeckle(i):
    w, h, c = int(i[0]), int(i[1]), int(i[2])
    thr = i[3]
    d = i[4:]
    if thr < 0:
        return []
    img = unflat(w, h, c, d)
    out = []
    for y in range(h):
        for x in range(w):
            mean = [sum(px(img, x + dx, y + dy)[k] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if (dx, dy) != (0, 0)) / 8.0 for k in range(c)]
            cur = px(img, x, y)
            out += mean if any(abs(cur[k] - mean[k]) > thr for k in range(c)) else list(cur)
    return [w, h] + out


def cyc(ys, x):
    n = len(ys)
    t = (x % 1.0) * n
    j = int(math.floor(t))
    f = t - j
    return ys[j % n] + (ys[(j + 1) % n] - ys[j % n]) * f


def o_hue(i):
    r, g, b, fac, n = i[0], i[1], i[2], i[3], int(i[4])
    if n < 2:
        return []
    hc, sc, vc = i[5:5 + n], i[5 + n:5 + 2 * n], i[5 + 2 * n:5 + 3 * n]
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    h2 = (h + (cyc(hc, h) - 0.5)) % 1.0
    s2 = min(1.0, max(0.0, s * cyc(sc, h)))
    v2 = v * cyc(vc, h)
    o = colorsys.hsv_to_rgb(h2, s2, v2)
    return [a + fac * (q - a) for a, q in zip((r, g, b), o)]


def o_idmask(i):
    w, h, c, idx = int(i[0]), int(i[1]), int(i[2]), int(i[3])
    if c != 1 or len(i[4:]) != w * h:
        return []
    return [w, h] + [1.0 if math.floor(v + 0.5) == idx else 0.0 for v in i[4:]]


def o_levels(i):
    w, h, c, ch = int(i[0]), int(i[1]), int(i[2]), int(i[3])
    if c < 3 or ch not in (0, 1, 2, 3):
        return []
    d = i[4:]
    vals = [(luma(*d[k * c:k * c + 3]) if ch == 3 else d[k * c + ch]) for k in range(w * h)]
    m = sum(vals) / len(vals)
    return [m, math.sqrt(sum((v - m) ** 2 for v in vals) / len(vals))]


def o_normal(i):
    vx, vy, vz, nx, ny, nz = i
    ln = math.sqrt(vx * vx + vy * vy + vz * vz)
    if ln == 0:
        return []
    u = (vx / ln, vy / ln, vz / ln)
    return [u[0], u[1], u[2], u[0] * nx + u[1] * ny + u[2] * nz]


def o_pixelate(i):
    w, h, c, s = [int(v) for v in i[:4]]
    if s < 1:
        return []
    img = unflat(w, h, c, i[4:])
    out = [[None] * w for _ in range(h)]
    for by in range(0, h, s):
        for bx in range(0, w, s):
            cells = [(x, y) for y in range(by, min(by + s, h)) for x in range(bx, min(bx + s, w))]
            m = [sum(img[y][x][k] for x, y in cells) / len(cells) for k in range(c)]
            for x, y in cells:
                out[y][x] = m
    return [w, h] + flat(out)


def o_rotate(i):
    w, h, c, t = [int(v) for v in i[:4]]
    img = unflat(w, h, c, i[4:])
    t %= 4
    for _ in range(t):  # one clockwise quarter turn: new row j is old column j read from bottom to top
        nw, nh = len(img), len(img[0])
        img = [[img[nw - 1 - r][j] for r in range(nw)] for j in range(nh)]
    return [len(img[0]), len(img)] + flat(img)


def o_scale(i):
    w, h, c, dw, dh = [int(v) for v in i[:5]]
    if dw < 1 or dh < 1:
        return []
    img = unflat(w, h, c, i[5:])
    out = []
    for y in range(dh):
        for x in range(dw):
            sx = int(math.floor((x + 0.5) * w / dw))
            sy = int(math.floor((y + 0.5) * h / dh))
            out += img[sy][sx]
    return [dw, dh] + out


def o_split(i):
    """in = wa, ha, ca, wb, hb, cb, axis, pos, la, A (la values), B (the rest)"""
    wa, ha, ca, wb, hb, cb = [int(v) for v in i[:6]]
    axis, pos, la = int(i[6]), i[7], int(i[8])
    A, B = i[9:9 + la], i[9 + la:]
    if (wa, ha, ca) != (wb, hb, cb) or min(wa, ha, ca) < 1 or len(A) != wa * ha * ca or len(B) != wb * hb * cb:
        return []
    if axis not in (0, 1) or pos < 0 or pos > 1:
        return []
    a = unflat(wa, ha, ca, A)
    b = unflat(wb, hb, cb, B)
    out = []
    for y in range(ha):
        for x in range(wa):
            first = (x + 0.5) < pos * wa if axis == 0 else (y + 0.5) < pos * ha
            out += (a if first else b)[y][x]
    return [wa, ha] + out


def o_switch(i):
    """in = wa, ha, ca, wb, hb, cb, flag, la, A (la values), B (the rest)"""
    wa, ha, ca, wb, hb, cb, flag, la = [int(v) for v in i[:8]]
    A, B = i[8:8 + la], i[8 + la:]
    if (wa, ha, ca) != (wb, hb, cb) or min(wa, ha, ca) < 1 or len(A) != wa * ha * ca or len(B) != wb * hb * cb:
        return []
    return [wa, ha] + list(B if flag else A)


def o_depth(i):
    """in = (w, h, c) of colour a, depth a, colour b, depth b (12 numbers), then the four data runs, each of its own size"""
    sh = [tuple(int(v) for v in i[3 * k:3 * k + 3]) for k in range(4)]
    pos = 12
    runs = []
    for (w, h, c) in sh:
        n = max(w, 0) * max(h, 0) * max(c, 0)
        runs.append(i[pos:pos + n])
        pos += n
    ok = sh[0] == sh[2] and sh[1] == sh[3] and sh[0][2] == 4 and sh[1][2] == 1 and sh[1][:2] == sh[0][:2] and min(sh[0][:2]) >= 1
    ok = ok and all(len(r) == w * h * c for r, (w, h, c) in zip(runs, sh)) and pos == len(i)
    if not ok:
        return []
    w, h = sh[0][:2]
    ca, za, cb, zb = runs
    col, dep = [], []
    for k in range(w * h):
        if zb[k] < za[k]:
            col += cb[4 * k:4 * k + 4]
            dep.append(zb[k])
        else:
            col += ca[4 * k:4 * k + 4]
            dep.append(za[k])
    return [w, h] + col + dep


def o_rel(i):
    rx, ry, w, h = i
    if w < 1 or h < 1:
        return []
    return [rx * w, ry * h]


# ------------------------------------------------------------------------------------------------------------------------------- cases
class Case:
    def __init__(self, label, inp, want, tol=None):
        self.label, self.inp, self.want = label, [float(v) for v in inp], [float(v) for v in want]
        self.tol = tol if tol is not None else TOL * max([1.0] + [abs(v) for v in self.want])


def exact_tol(d, slack=1e-9):
    """a threshold t with fl(t + slack) == d exactly (d is the double difference the C++ computes)"""
    t = d - slack
    for _ in range(64):
        if t + slack == d:
            return t
        t = math.nextafter(t, math.inf if t + slack < d else -math.inf)
    raise SystemExit("no exact threshold")


def below_tol(d, slack=1e-9):
    """the largest threshold t with fl(t + slack) < d"""
    t = exact_tol(d, slack)
    while t + slack >= d:
        t = math.nextafter(t, -math.inf)
    return t


def mk(oracle, label, inp):
    return Case(label, inp, oracle(inp))


def cl(cid, text, kind, cases):
    return dict(id=cid, text=text, kind=kind, cases=cases)


ROWS = []


def row(rid, test, op, statement, rest, clauses):
    ROWS.append(dict(id=rid, test=test, op=op, statement=statement, rest=rest, clauses=clauses))


def conv(label, img, *ker):
    return mk(o_convolve, label, plane_in(img, len(ker), *ker))


def plane_in(img, *pre):
    w, h, c = dims(img)
    return [w, h, c] + list(pre) + flat(img)


# ---- keys
def exactkey():
    out = []
    # value: key grey 0.25, pixel grey 0.25 + 2^-29: the difference of the two maxima is the double 2^-29 itself
    d = 2.0 ** -29
    t = exact_tol(d)
    v = 0.25 + d
    out.append(Case("value difference exactly at threshold plus slack", [v, v, v, 0.25, 0.25, 0.25, 1.0, 1.0, t], [0.0]))
    out.append(Case("value difference one step over", [v, v, v, 0.25, 0.25, 0.25, 1.0, 1.0, below_tol(d)], [1.0]))
    # saturation: key white (s = 0, v = 1), pixel (1, 1 - 2^-29, 1 - 2^-29): s = 2^-29, v = 1, hue 0
    d = 2.0 ** -29
    t = exact_tol(d)
    g = 1.0 - d
    out.append(Case("saturation difference exactly at threshold plus slack", [1.0, g, g, 1, 1, 1, 1.0, t, 1.0], [0.0]))
    out.append(Case("saturation difference one step over", [1.0, g, g, 1, 1, 1, 1.0, below_tol(d), 1.0], [1.0]))
    # hue: key red (hue 0), pixel (1, gg, 0): hue = fl(gg / 6)
    gg = 0.3
    d = gg / 6.0
    t = exact_tol(d)
    out.append(Case("hue difference exactly at threshold plus slack", [1.0, gg, 0.0, 1, 0, 0, t, 1.0, 1.0], [0.0]))
    out.append(Case("hue difference one step over", [1.0, gg, 0.0, 1, 0, 0, below_tol(d), 1.0, 1.0], [1.0]))
    return out


def keycases(oracle, lst):
    return [mk(oracle, lab, inp) for lab, inp in lst]


row("D8-BLENDER-CMPNODE-0010", "ChannelKey", "ChannelKey",
    "The Channel Key compositor node, modelled by cmpnineteen::ChannelKey: the matte is a linear ramp of one chosen channel of the colour in a chosen model, 0 at or below the low limit, 1 at or above the high limit and (v - low) / (high - low) between; the models are RGB, HSV (hue in turns) and Rec. 709 YCbCr (full range, Cb and Cr offset by 0.5); a high limit not above the low limit or a channel outside 0..2 is refused.",
    "the reference application's own channel and model list, its limit semantics for inverted ranges, the colour-management of the input and the node's alpha handling",
    [cl("c1", "RGB model: each of the three channels of one colour at values below, at, inside and above the limits", "channelkey",
        keycases(o_channel, [("red channel inside the ramp", [0, 0, 0.4, 0.2, 0.9, 0.2, 0.6]), ("green channel inside", [0, 1, 0.4, 0.3, 0.9, 0.2, 0.6]),
                             ("blue channel inside", [0, 2, 0.4, 0.2, 0.7, 0.2, 0.6]), ("value at the low limit", [0, 0, 0.2, 0.5, 0.5, 0.2, 0.6]),
                             ("value at the high limit", [0, 0, 0.6, 0.5, 0.5, 0.2, 0.6]), ("value below the low limit", [0, 0, 0.1, 0.5, 0.5, 0.2, 0.6]),
                             ("value above the high limit", [0, 0, 0.9, 0.5, 0.5, 0.2, 0.6]), ("quarter of the way", [0, 1, 0.1, 0.35, 0.1, 0.2, 0.6])])),
     cl("c2", "HSV model: hue in turns, saturation and value of saturated, pastel and grey colours", "channelkey",
        keycases(o_channel, [("hue of green", [1, 0, 0.0, 1.0, 0.0, 0.0, 0.5]), ("hue of cyan", [1, 0, 0.0, 1.0, 1.0, 0.0, 0.5]), ("hue of magenta ramp", [1, 0, 1.0, 0.0, 1.0, 0.5, 1.0]),
                             ("saturation of a pastel", [1, 1, 0.8, 0.6, 0.6, 0.0, 0.5]), ("value of a dark colour", [1, 2, 0.2, 0.1, 0.05, 0.0, 0.5]),
                             ("hue of a grey is 0", [1, 0, 0.5, 0.5, 0.5, 0.0, 0.5]), ("hue of pure red is 0, not 1", [1, 0, 1.0, 0.0, 0.0, 0.0, 0.5]), ("saturation of black is 0", [1, 1, 0.0, 0.0, 0.0, 0.0, 0.5]), ("value of black is 0", [1, 2, 0.0, 0.0, 0.0, 0.0, 0.5]), ("saturation of white is 0", [1, 1, 1.0, 1.0, 1.0, 0.0, 0.5]), ("hue of a pink-red", [1, 0, 1.0, 0.0, 0.25, 0.5, 1.0]), ("hue from a red-blue mix", [1, 0, 0.9, 0.1, 0.5, 0.5, 1.0])])),
     cl("c3", "YCbCr 709 model: Y, Cb and Cr of coloured and grey pixels (grey gives Cb = Cr = 0.5)", "channelkey",
        keycases(o_channel, [("Y of a colour", [2, 0, 0.9, 0.3, 0.2, 0.0, 1.0]), ("Cb of a bluish colour", [2, 1, 0.2, 0.3, 0.9, 0.0, 1.0]),
                             ("Cr of a reddish colour", [2, 2, 0.9, 0.3, 0.2, 0.0, 1.0]), ("Cb of grey", [2, 1, 0.4, 0.4, 0.4, 0.4, 0.6]), ("Cr of grey", [2, 2, 0.4, 0.4, 0.4, 0.45, 0.55]),
                             ("Y of white", [2, 0, 1.0, 1.0, 1.0, 0.5, 1.0])])),
     cl("c4", "refusals: a ramp whose high limit is not above its low limit (equal and reversed) and a channel index outside 0..2", "channelkey",
        keycases(o_channel, [("equal limits", [0, 0, 0.5, 0.5, 0.5, 0.4, 0.4]), ("reversed limits", [0, 0, 0.5, 0.5, 0.5, 0.6, 0.2]), ("channel 3", [0, 3, 0.5, 0.5, 0.5, 0.2, 0.6]),
                             ("channel -1", [1, -1, 0.5, 0.5, 0.5, 0.2, 0.6]), ("tiny positive width is accepted", [0, 0, 0.5, 0.5, 0.5, 0.5 - 1e-6, 0.5 + 1e-6])]))])

row("D8-BLENDER-CMPNODE-0055", "LuminanceKey", "LuminanceKey",
    "The Luminance Key compositor node, modelled by cmpnineteen::LuminanceKey: the matte is the linear ramp (0 at or below the low limit, 1 at or above the high limit) of the Rec. 709 luma 0.2126 R + 0.7152 G + 0.0722 B; a high limit not above the low limit is refused.",
    "the reference application's luminance weights for other working spaces, its inverted-range behaviour and its alpha handling",
    [cl("c1", "each primary and white at fixed limits: the luma weights 0.2126, 0.7152 and 0.0722 are each told apart by a pure-primary case", "lumakey",
        keycases(o_luma, [("pure red", [1, 0, 0, 0.0, 0.5]), ("pure green", [0, 1, 0, 0.0, 1.0]), ("pure blue", [0, 0, 1, 0.0, 0.1]), ("white", [1, 1, 1, 0.5, 1.0]), ("black", [0, 0, 0, 0.0, 1.0]),
                          ("mixed colour", [0.3, 0.6, 0.2, 0.2, 0.6])])),
     cl("c2", "both sides of both limits: luma below, at and above the low limit and the high limit, and the quarter and three-quarter points", "lumakey",
        keycases(o_luma, [("grey below the low limit", [0.1, 0.1, 0.1, 0.2, 0.6]), ("grey at the low limit", [0.2, 0.2, 0.2, 0.2, 0.6]), ("grey just above the low limit", [0.21, 0.21, 0.21, 0.2, 0.6]),
                          ("grey quarter", [0.3, 0.3, 0.3, 0.2, 0.6]), ("grey three quarters", [0.5, 0.5, 0.5, 0.2, 0.6]), ("grey just below the high limit", [0.59, 0.59, 0.59, 0.2, 0.6]),
                          ("grey at the high limit", [0.6, 0.6, 0.6, 0.2, 0.6]), ("grey above the high limit", [0.9, 0.9, 0.9, 0.2, 0.6]), ("hdr value above 1", [3.0, 3.0, 3.0, 0.2, 0.6])])),
     cl("c3", "refusals: equal limits and reversed limits", "lumakey", keycases(o_luma, [("equal limits", [0.5, 0.5, 0.5, 0.3, 0.3]), ("reversed limits", [0.5, 0.5, 0.5, 0.7, 0.3])]))])

row("D8-BLENDER-CMPNODE-0011", "ChromaKey", "ChromaKey",
    "The Chroma Key compositor node, modelled by cmpnineteen::ChromaKey: with Rec. 709 chroma Cb = (B - Y) / 1.8556 and Cr = (R - Y) / 1.5748, the matte is 0 while the distance of the pixel's (Cb, Cr) from the key colour's is at most the tolerance, then rises linearly to 1 over the falloff width (a falloff of 0 gives a hard edge: 0 up to the tolerance, 1 beyond); a negative tolerance or falloff is refused.",
    "the reference application's own angle-and-threshold chroma test, its despill, its shadow handling and its alpha handling",
    [cl("c1", "the key colour itself and greys give distance 0 and a pixel of the opposite hue gives a large distance, hard edge", "chromakey",
        keycases(o_chroma, [("key colour itself", [0.1, 0.8, 0.2, 0.1, 0.8, 0.2, 0.1, 0.0]), ("brighter shade of the key hue", [0.2, 1.0, 0.4, 0.1, 0.8, 0.2, 0.1, 0.0]),
                            ("grey against a green key", [0.5, 0.5, 0.5, 0.1, 0.8, 0.2, 0.05, 0.0]), ("opposite hue", [0.9, 0.2, 0.8, 0.1, 0.8, 0.2, 0.1, 0.0]),
                            ("red against a blue key", [1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.5, 0.0])])),
     cl("c2", "falloff ramp: distance below the tolerance, inside the ramp and beyond it, the quarter and three-quarter points", "chromakey",
        keycases(o_chroma, [("below the tolerance", [0.3, 0.7, 0.3, 0.2, 0.8, 0.2, 0.2, 0.3]), ("inside the ramp", [0.4, 0.6, 0.4, 0.2, 0.8, 0.2, 0.05, 0.3]),
                            ("another point inside the ramp", [0.5, 0.5, 0.4, 0.2, 0.8, 0.2, 0.05, 0.4]), ("beyond the ramp", [1.0, 0.2, 0.2, 0.2, 0.8, 0.2, 0.05, 0.1]),
                            ("zero tolerance and a wide ramp", [0.3, 0.6, 0.3, 0.2, 0.8, 0.2, 0.0, 1.0])])),
     cl("c3", "hard-edge boundary: a pixel at distance just under and just over the tolerance (matte 0 then 1), and refusal of a negative tolerance or falloff", "chromakey",
        keycases(o_chroma, [("just inside the tolerance", [0.2, 0.8 - 0.015, 0.2, 0.2, 0.8, 0.2, 0.01, 0.0]), ("just outside the tolerance", [0.2, 0.8 - 0.0185, 0.2, 0.2, 0.8, 0.2, 0.01, 0.0]),
                            ("negative tolerance", [0.2, 0.8, 0.2, 0.2, 0.8, 0.2, -0.1, 0.0]), ("negative falloff", [0.2, 0.8, 0.2, 0.2, 0.8, 0.2, 0.1, -0.1])]))])

row("D8-BLENDER-CMPNODE-0014", "ColorKey", "ColorKey",
    "The Color Key compositor node, modelled by cmpnineteen::ColorKey: the matte is 0 when the circular hue difference (in turns), the saturation difference and the value difference of the pixel from the key colour in HSV are each at most their threshold (with 1e-9 slack), and 1 otherwise; a negative threshold is refused.",
    "the reference application's soft edges, its colour-space conversion for the comparison and its alpha handling",
    [cl("c1", "pixels equal to the key, differing in one component only inside the thresholds and in each component beyond its threshold", "colorkey",
        keycases(o_colorkey, [("equal to the key", [0.2, 0.7, 0.3, 0.2, 0.7, 0.3, 0.05, 0.1, 0.1]), ("value differs inside", [0.2, 0.7, 0.35, 0.2, 0.7, 0.3, 0.05, 0.1, 0.1]),
                              ("value differs beyond", [0.2, 0.7, 0.3, 0.2, 0.7, 0.5, 0.05, 0.1, 0.1]), ("saturation differs beyond", [0.2, 0.7, 0.3, 0.6, 0.7, 0.6, 0.05, 0.1, 0.1]),
                              ("hue differs beyond", [0.7, 0.2, 0.3, 0.2, 0.7, 0.3, 0.05, 1.0, 1.0]), ("big thresholds accept everything", [0.9, 0.1, 0.5, 0.2, 0.7, 0.3, 0.5, 1.0, 1.0])])),
     cl("c2", "the hue difference is circular: hues 0.02 and 0.98 are 0.04 apart", "colorkey",
        keycases(o_colorkey, [("identical pixels with zero thresholds", [1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0]),
                              ("hue 0.98 against hue 0.02, tolerance 0.05", [*colorsys.hsv_to_rgb(0.98, 0.8, 0.8), *colorsys.hsv_to_rgb(0.02, 0.8, 0.8), 0.05, 0.1, 0.1]),
                              ("hue 0.98 against hue 0.02, tolerance 0.03", [*colorsys.hsv_to_rgb(0.98, 0.8, 0.8), *colorsys.hsv_to_rgb(0.02, 0.8, 0.8), 0.03, 0.1, 0.1]),
                              ("hue 0.3 against hue 0.5", [*colorsys.hsv_to_rgb(0.3, 0.8, 0.8), *colorsys.hsv_to_rgb(0.5, 0.8, 0.8), 0.15, 0.1, 0.1]),
                              ("hue 0.3 against hue 0.5, wide", [*colorsys.hsv_to_rgb(0.3, 0.8, 0.8), *colorsys.hsv_to_rgb(0.5, 0.8, 0.8), 0.25, 0.1, 0.1])])),
     cl("c3", "both sides of each threshold within the 1e-9 slack: 5e-10 over a threshold still keys, 2e-9 over does not (hue, saturation, value in turn)", "colorkey",
        keycases(o_colorkey, [("hue 5e-10 over", [*colorsys.hsv_to_rgb(0.1 + 5e-10, 0.8, 0.8), *colorsys.hsv_to_rgb(0.0, 0.8, 0.8), 0.1, 0.5, 0.5]),
                              ("hue 2e-9 over", [*colorsys.hsv_to_rgb(0.1 + 2e-9, 0.8, 0.8), *colorsys.hsv_to_rgb(0.0, 0.8, 0.8), 0.1, 0.5, 0.5]),
                              ("hue 5e-10 under", [*colorsys.hsv_to_rgb(0.1 - 5e-10, 0.8, 0.8), *colorsys.hsv_to_rgb(0.0, 0.8, 0.8), 0.1, 0.5, 0.5]),
                              ("saturation 5e-10 over", [*colorsys.hsv_to_rgb(0.0, 0.5 + 5e-10, 0.8), *colorsys.hsv_to_rgb(0.0, 0.2, 0.8), 0.1, 0.3, 0.5]),
                              ("saturation 2e-9 over", [*colorsys.hsv_to_rgb(0.0, 0.5 + 2e-9, 0.8), *colorsys.hsv_to_rgb(0.0, 0.2, 0.8), 0.1, 0.3, 0.5]),
                              ("value 5e-10 over", [*colorsys.hsv_to_rgb(0.0, 0.8, 0.5 + 5e-10), *colorsys.hsv_to_rgb(0.0, 0.8, 0.25), 0.1, 0.5, 0.25]),
                              ("value 2e-9 over", [*colorsys.hsv_to_rgb(0.0, 0.8, 0.5 + 2e-9), *colorsys.hsv_to_rgb(0.0, 0.8, 0.25), 0.1, 0.5, 0.25])])),
     cl("c5", "a difference exactly at threshold plus slack still keys (0) and one step under the threshold does not (1), hue, saturation and value in turn", "colorkey",
        exactkey()),
     cl("c4", "refusal of a negative hue, saturation or value threshold", "colorkey",
        keycases(o_colorkey, [("negative hue threshold", [0.5, 0.5, 0.5, 0.5, 0.5, 0.5, -0.1, 0.1, 0.1]), ("negative saturation threshold", [0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.1, -0.1, 0.1]),
                              ("negative value threshold", [0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.1, 0.1, -0.1]), ("zero thresholds accept an equal pixel", [0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.0, 0.0, 0.0])]))])

row("D8-BLENDER-CMPNODE-0030", "DifferenceKey", "DifferenceKey",
    "The Difference Key compositor node, modelled by cmpnineteen::DifferenceKey: with d the largest absolute difference of the red, green and blue channels between the pixel and the key image's pixel, the matte is 0 for d at most the tolerance, then rises linearly to 1 over the falloff width (falloff 0 gives a hard edge); a negative tolerance or falloff is refused.",
    "the reference application's channel weighting, its colour-space handling, its alpha handling and the sizes at which two images are compared",
    [cl("c1", "the difference is the largest channel difference: a change in each single channel, in several channels, and none", "diffkey",
        keycases(o_diff, [("identical pixels", [0.3, 0.4, 0.5, 0.3, 0.4, 0.5, 0.1, 0.2]), ("red differs", [0.6, 0.4, 0.5, 0.3, 0.4, 0.5, 0.1, 0.4]), ("green differs", [0.3, 0.1, 0.5, 0.3, 0.4, 0.5, 0.1, 0.4]),
                          ("blue differs", [0.3, 0.4, 0.9, 0.3, 0.4, 0.5, 0.1, 0.4]), ("all differ, the largest decides", [0.4, 0.2, 0.5, 0.3, 0.4, 0.5, 0.0, 1.0]),
                          ("the sign of the difference does not matter", [0.1, 0.4, 0.5, 0.3, 0.4, 0.5, 0.0, 1.0])])),
     cl("c2", "falloff ramp and hard edge: at, just over, inside, at the end of and beyond the ramp", "diffkey",
        keycases(o_diff, [("inside the tolerance", [0.4, 0.5, 0.5, 0.3, 0.5, 0.5, 0.125, 0.25]), ("difference 0.2 inside a ramp", [0.5, 0.5, 0.5, 0.3, 0.5, 0.5, 0.1, 0.2]),
                          ("end of the ramp", [0.6, 0.5, 0.5, 0.3, 0.5, 0.5, 0.1, 0.2]), ("beyond the ramp", [0.9, 0.5, 0.5, 0.3, 0.5, 0.5, 0.1, 0.2]),
                          ("hard edge at the tolerance", [0.5, 0.5, 0.5, 0.25, 0.5, 0.5, 0.25, 0.0]), ("hard edge just over", [0.5, 0.5, 0.5, 0.2499, 0.5, 0.5, 0.25, 0.0])])),
     cl("c3", "refusal of a negative tolerance or falloff", "diffkey",
        keycases(o_diff, [("negative tolerance", [0.5, 0.5, 0.5, 0.2, 0.5, 0.5, -0.25, 0.0]), ("negative falloff", [0.5, 0.5, 0.5, 0.2, 0.5, 0.5, 0.25, -0.5])]))])

row("D8-BLENDER-CMPNODE-0015", "ColorSpill", "ColorSpill",
    "The Color Spill compositor node, modelled by cmpnineteen::ColorSpill: for a chosen limit channel the reference is the mean (mode 0) or the maximum (mode 1) of the other two channels, and that channel alone is reduced by strength times the amount it exceeds the reference (nothing changes when it does not exceed it); a channel outside 0..2, a mode other than 0 or 1 or a negative strength is refused.",
    "the reference application's own limit-ratio controls, its unspill ratio per channel and its alpha handling",
    [cl("c1", "mean reference on each of the three channels, with a spill on that channel", "spill",
        keycases(o_spill, [("green spill by mean", [0.4, 0.8, 0.2, 1, 0, 1.0]), ("red spill by mean", [0.9, 0.3, 0.2, 0, 0, 1.0]), ("blue spill by mean", [0.2, 0.3, 0.9, 2, 0, 1.0]),
                           ("half strength", [0.4, 0.8, 0.2, 1, 0, 0.5]), ("strength above 1 overshoots", [0.4, 0.8, 0.2, 1, 0, 1.5])])),
     cl("c2", "maximum reference, and a channel that does not exceed its reference stays as it is", "spill",
        keycases(o_spill, [("green spill by max", [0.4, 0.8, 0.2, 1, 1, 1.0]), ("red spill by max", [0.9, 0.3, 0.5, 0, 1, 1.0]), ("no excess by mean", [0.5, 0.2, 0.4, 1, 0, 1.0]),
                           ("channel exactly at the reference", [0.5, 0.3, 0.1, 1, 0, 1.0]), ("no excess by max", [0.5, 0.45, 0.1, 1, 1, 1.0]), ("zero strength", [0.4, 0.8, 0.2, 1, 0, 0.0])])),
     cl("c3", "refusals: channel 3 or -1, mode 2, negative strength", "spill",
        keycases(o_spill, [("channel 3", [0.4, 0.8, 0.2, 3, 0, 1.0]), ("channel -1", [0.4, 0.8, 0.2, -1, 0, 1.0]), ("mode 2", [0.4, 0.8, 0.2, 1, 2, 1.0]), ("negative strength", [0.4, 0.8, 0.2, 1, 0, -0.1])]))])


# ---- convert / filters
def img_case(oracle, label, img, *pre_extra, post=()):
    return mk(oracle, label, plane_in(img, *pre_extra))


disp_img = [[[0.0, 0.5, 1.0, 0.25], [0.0031308, 0.002, 0.004, 0.5]], [[0.18, 0.5, 2.0, 1.0], [-0.5, 0.01, 0.9, 0.0]]]
row("D8-BLENDER-CMPNODE-0018", "ConvertToDisplay", "ConvertToDisplay",
    "The Convert to Display compositor node, modelled by cmpnineteen::ConvertToDisplay: on a 4-channel image each red, green and blue value goes through the sRGB transfer function (negative or zero values give 0, values up to 0.0031308 are multiplied by 12.92, larger ones give 1.055 v^(1/2.4) - 0.055 with no upper clamp) and alpha is unchanged; an image that is not 4-channel or whose data does not match its size is refused.",
    "the reference application's view and look transforms, exposure and gamma controls, display devices other than sRGB and dithering",
    [cl("c1", "values around the linear segment: zero, a value below, at and above the 0.0031308 knee, mid-grey, white and an HDR value", "display",
        [mk(o_display, "knee, mid and HDR values", [2, 2, 4] + flat([[[0.0, 0.002, 0.0031308, 0.7], [0.0031309, 0.18, 0.5, 0.2]], [[1.0, 2.0, 0.0001, 1.0], [0.01, 0.9, 0.04, 0.0]]])),
         mk(o_display, "negative values clamp to zero", [1, 1, 4, -0.5, -0.0001, 0.3, 0.6]), mk(o_display, "a 3x1 strip", [3, 1, 4] + flat([[[0.1, 0.2, 0.3, 1.0], [0.4, 0.5, 0.6, 0.5], [0.7, 0.8, 0.9, 0.25]]]))]),
     cl("c2", "alpha is copied unchanged (including values outside 0..1) and refusals: a 3 or 5 channel image, wrong data length, zero width, height or channel count", "display",
        [mk(o_display, "alpha outside the unit range", [1, 1, 4, 0.2, 0.2, 0.2, 3.5]), mk(o_display, "alpha zero", [1, 1, 4, 0.5, 0.5, 0.5, 0.0]), Case("data too short", [2, 1, 4, 0.1, 0.2, 0.3, 1.0], [], 0.0),
         Case("zero width", [0, 2, 4, 0.1, 0.2, 0.3, 1.0], [], 0.0), Case("zero height", [2, 0, 4, 0.1, 0.2, 0.3, 1.0], [], 0.0), Case("zero channels", [1, 1, 0], [], 0.0),
         mk(o_display, "three channels", [1, 1, 3, 0.1, 0.2, 0.3]), mk(o_display, "five channels", [1, 1, 5, 0.1, 0.2, 0.3, 0.4, 0.5])])])

ker_id = [0, 0, 0, 0, 1, 0, 0, 0, 0]
ker_shift = [0, 0, 0, 0, 0, 1, 0, 0, 0]  # puts the pixel from the left (x - 1) ... convolution semantic checked in the oracle
cimg = mkimg(4, 3, 1, 11)
cimg3 = mkimg(3, 3, 2, 12)
row("D8-BLENDER-CMPNODE-0019", "Convolve", "Convolve3x3",
    "The Convolve compositor node, modelled by cmpnineteen::Convolve3x3: every channel of the output pixel at (x, y) is the sum over the 3x3 offsets (dx, dy) of kernel[(dy + 1) * 3 + (dx + 1)] times the input at (x - dx, y - dy) (true convolution, the kernel is not mirrored back), coordinates outside the image repeat the nearest edge pixel; a kernel that does not have nine entries or an image whose data does not match its size is refused.",
    "kernels of other sizes, kernel normalisation, the reference application's own colour and alpha treatment and its sampling at fractional offsets",
    [cl("c1", "the identity kernel and a single-entry kernel in each of the nine positions shift the image the way the formula says (an asymmetric image tells a flipped kernel apart)", "convolve",
        [conv("identity kernel", cimg, *ker_id)] +
        [conv("unit entry at position %d" % p, cimg, *[1.0 if k == p else 0.0 for k in range(9)]) for p in range(9)]),
     cl("c2", "box, sharpen and Sobel-like kernels on one- and two-channel images", "convolve",
        [conv("box blur", cimg, *[1 / 9.0] * 9), conv("sharpen", cimg, 0, -1, 0, -1, 5, -1, 0, -1, 0), conv("Sobel x", cimg, -1, 0, 1, -2, 0, 2, -1, 0, 1),
         conv("two channels, asymmetric kernel", cimg3, 1, 2, 3, 4, 5, 6, 7, 8, 9), conv("two channels, negative kernel", cimg3, -0.5, 0.25, 0, 0.125, -1, 2, 0, 0.5, -0.25)]),
     cl("c3", "small images: a 1x1 image (all neighbours are the pixel itself), a 1xN column and an Nx1 row; and refusals of a kernel with 8 or 10 entries and of a short data run", "convolve",
        [mk(o_convolve, "single pixel", [1, 1, 1, 9] + [1, 2, 3, 4, 5, 6, 7, 8, 9] + [0.5]), mk(o_convolve, "a column", [1, 3, 1, 9] + [1, 2, 3, 4, 5, 6, 7, 8, 9] + [0.1, 0.2, 0.4]),
         mk(o_convolve, "a row", [3, 1, 1, 9] + [1, 2, 3, 4, 5, 6, 7, 8, 9] + [0.1, 0.2, 0.4]), mk(o_convolve, "kernel with 8 entries", [1, 1, 1, 8] + [1] * 8 + [0.5]), mk(o_convolve, "kernel with 10 entries", [1, 1, 1, 10] + [1] * 10 + [0.5]),
         mk(o_convolve, "data too short", [2, 2, 1, 9] + [1] * 9 + [0.1, 0.2, 0.3])])])

dimg = mkimg(5, 4, 1, 21)
dimg2 = mkimg(3, 3, 3, 22)
row("D8-BLENDER-CMPNODE-0026", "DirectionalBlur", "DirectionalBlur",
    "The Directional Blur compositor node, modelled by cmpnineteen::DirectionalBlur: every channel of the output pixel at (x, y) is the mean of the n + 1 input samples at (x + k dx, y + k dy) for k = 0 to n (integer step vector, coordinates clamped to the nearest edge pixel); n = 0 returns the image, a negative n is refused.",
    "sub-pixel and angular steps, the reference application's spin, zoom and centre controls and its interpolation",
    [cl("c1", "horizontal, vertical and diagonal steps of several lengths and counts", "dirblur",
        [img_case(o_dirblur, "n = 0 returns the image", dimg, 1, 0, 0), img_case(o_dirblur, "horizontal step 1, 2 steps", dimg, 1, 0, 2), img_case(o_dirblur, "vertical step 1, 3 steps", dimg, 0, 1, 3),
         img_case(o_dirblur, "diagonal step", dimg, 1, 1, 2), img_case(o_dirblur, "negative direction", dimg, -1, -1, 2), img_case(o_dirblur, "step of 2 pixels", dimg, 2, 0, 2),
         img_case(o_dirblur, "step (2,-1)", dimg, 2, -1, 3)]),
     cl("c2", "clamping at the edges: samples running far past the border repeat the edge pixel; three colour channels", "dirblur",
        [img_case(o_dirblur, "long run past the edge", dimg, 3, 0, 5), img_case(o_dirblur, "three channels", dimg2, 1, 0, 2), img_case(o_dirblur, "three channels, vertical", dimg2, 0, -1, 2),
         img_case(o_dirblur, "zero step with samples", dimg, 0, 0, 4)]),
     cl("c3", "refusal of a negative sample count; a count of 1 is accepted", "dirblur",
        [Case("n = -1", plane_in(dimg, 1, 0, -1), [], 0.0), img_case(o_dirblur, "n = 1", dimg, 1, 0, 1), Case("data too short", plane_in(dimg, 1, 0, 1)[:-1], [], 0.0), Case("zero channels", [2, 2, 0, 1, 0, 1], [], 0.0)])])

simg = [[[0.5], [0.5], [0.5], [0.5]], [[0.5], [0.9], [0.5], [0.5]], [[0.5], [0.5], [0.5], [0.1]], [[0.5], [0.5], [0.5], [0.5]]]
simg3 = mkimg(4, 4, 3, 31)
row("D8-BLENDER-CMPNODE-0029", "Despeckle", "Despeckle",
    "The Despeckle compositor node, modelled by cmpnineteen::Despeckle: with the mean of the eight neighbours of a pixel (edge pixels repeated), the pixel is replaced in all channels by that mean when any channel differs from its neighbour mean by strictly more than the threshold, and is kept otherwise; a negative threshold is refused.",
    "the reference application's neighbour-count threshold, the fraction-of-neighbours control and any other neighbourhood shape",
    [cl("c1", "an isolated bright and an isolated dark pixel in a flat image are replaced, flat pixels stay", "despeckle",
        [img_case(o_despeckle, "bright and dark specks, threshold 0.2", simg, 0.2), img_case(o_despeckle, "threshold above the speck", simg, 0.5), img_case(o_despeckle, "threshold zero touches every non-flat pixel", simg, 0.0)]),
     cl("c2", "the comparison is strict: a difference equal to the threshold keeps the pixel, one more ulp-sized step replaces it; every channel counts", "despeckle",
        [mk(o_despeckle, "difference equal to the threshold", [3, 3, 1, 0.25] + [0.0] * 4 + [0.25] + [0.0] * 4), mk(o_despeckle, "difference just over the threshold", [3, 3, 1, 0.25] + [0.0] * 4 + [0.25 + 1e-9] + [0.0] * 4),
         mk(o_despeckle, "only one channel exceeds", [3, 3, 2, 0.2] + [0.0, 0.0] * 4 + [0.1, 0.5] + [0.0, 0.0] * 4), mk(o_despeckle, "random three-channel image", [4, 4, 3, 0.3] + flat(simg3))]),
     cl("c3", "edge pixels use replicated neighbours; refusal of a negative threshold", "despeckle",
        [mk(o_despeckle, "bright corner", [3, 3, 1, 0.12, 0.9, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1]), mk(o_despeckle, "single pixel image", [1, 1, 1, 0.1, 0.7]),
         Case("negative threshold", [2, 2, 1, -0.1, 0.1, 0.2, 0.3, 0.4], [], 0.0), Case("data too short", [2, 2, 1, 0.1, 0.1, 0.2, 0.3], [], 0.0), mk(o_despeckle, "zero threshold accepted", [2, 1, 1, 0.0, 0.1, 0.2])])])

# ---- hue correct
lin = [0.5, 0.5, 0.5, 0.5]
row("D8-BLENDER-CMPNODE-0042", "HueCorrect", "HueCorrect",
    "The Hue Correct compositor node, modelled by cmpnineteen::HueCorrect: in HSV the three cyclic piecewise-linear curves of n >= 2 samples at x = i / n (wrapping from the last sample to the first) are read at the pixel's hue h, giving hue' = h + (hueCurve - 0.5) taken modulo 1, saturation' = clamp(saturation * satCurve, 0, 1) and value' = value * valCurve; the result is mixed from the input colour by the factor; fewer than two samples is refused.",
    "the reference application's curve editor (control points, handles, extend modes), its range of hue shift and its alpha handling",
    [cl("c1", "flat curves (hue 0.5, saturation 1, value 1) leave colours unchanged and a flat scale of the value or saturation curve scales them", "huecorrect",
        keycases(o_hue, [("identity curves", [0.8, 0.3, 0.2, 1.0, 4, *lin, 1, 1, 1, 1, 1, 1, 1, 1]), ("value halved", [0.8, 0.3, 0.2, 1.0, 4, *lin, 1, 1, 1, 1, 0.5, 0.5, 0.5, 0.5]),
                         ("saturation halved", [0.8, 0.3, 0.2, 1.0, 4, *lin, 0.5, 0.5, 0.5, 0.5, 1, 1, 1, 1]), ("saturation doubled and clamped", [0.8, 0.3, 0.2, 1.0, 4, *lin, 2, 2, 2, 2, 1, 1, 1, 1]),
                         ("grey stays grey under hue shifts", [0.4, 0.4, 0.4, 1.0, 4, 0.9, 0.9, 0.9, 0.9, 1, 1, 1, 1, 1, 1, 1, 1])])),
     cl("c2", "a constant hue-curve value shifts the hue by that value minus one half, wrapping around 1", "huecorrect",
        keycases(o_hue, [("hue shift +0.25", [0.8, 0.3, 0.2, 1.0, 2, 0.75, 0.75, 1, 1, 1, 1]), ("hue shift -0.25", [0.8, 0.3, 0.2, 1.0, 2, 0.25, 0.25, 1, 1, 1, 1]),
                         ("hue shift past 1 wraps", [0.2, 0.3, 0.9, 1.0, 2, 0.9, 0.9, 1, 1, 1, 1]), ("hue shift below 0 wraps", [0.9, 0.2, 0.3, 1.0, 2, 0.1, 0.1, 1, 1, 1, 1]),
                         ("a third of a turn", [1.0, 0.0, 0.0, 1.0, 3, 0.5 + 1 / 3.0, 0.5 + 1 / 3.0, 0.5 + 1 / 3.0, 1, 1, 1, 1, 1, 1])])),
     cl("c3", "the curves vary with the hue: samples read by linear interpolation between neighbours and across the wrap from the last sample to the first", "huecorrect",
        keycases(o_hue, [("hue 0.125 on a four-sample curve", [*colorsys.hsv_to_rgb(0.125, 0.8, 0.9), 1.0, 4, 0.5, 0.5, 0.5, 0.5, 1.0, 0.0, 1.0, 0.0, 1, 1, 1, 1]),
                         ("hue 0.9 interpolates last to first", [*colorsys.hsv_to_rgb(0.9, 0.8, 0.9), 1.0, 4, 0.5, 0.5, 0.5, 0.5, 1.0, 0.2, 0.4, 0.0, 1, 1, 1, 1]),
                         ("hue exactly on a sample", [*colorsys.hsv_to_rgb(0.5, 0.8, 0.9), 1.0, 4, 0.5, 0.5, 0.5, 0.5, 1.0, 0.2, 0.4, 0.8, 1, 1, 1, 1]),
                         ("value curve varying", [*colorsys.hsv_to_rgb(0.3, 0.8, 0.9), 1.0, 3, 0.5, 0.5, 0.5, 1, 1, 1, 1.0, 0.2, 0.7]),
                         ("hue curve varying", [*colorsys.hsv_to_rgb(0.3, 0.8, 0.9), 1.0, 3, 0.2, 0.9, 0.4, 1, 1, 1, 1, 1, 1])])),
     cl("c4", "the factor mixes from the input: 0, 0.25 and 1; and refusal of fewer than two samples", "huecorrect",
        keycases(o_hue, [("factor 0", [0.8, 0.3, 0.2, 0.0, 2, 0.75, 0.75, 1, 1, 0.5, 0.5]), ("factor 0.25", [0.8, 0.3, 0.2, 0.25, 2, 0.75, 0.75, 1, 1, 0.5, 0.5]),
                         ("factor 1", [0.8, 0.3, 0.2, 1.0, 2, 0.75, 0.75, 1, 1, 0.5, 0.5]), ("one sample", [0.8, 0.3, 0.2, 1.0, 1, 0.5, 1, 1]),
                         ("no samples", [0.8, 0.3, 0.2, 1.0, 0])]))])

# ---- id mask, levels, normal
idimg = [[[1.0], [2.0], [2.4], [2.5]], [[3.0], [1.6], [-1.0], [2.49]]]
row("D8-BLENDER-CMPNODE-0044", "IdMask", "IdMask",
    "The ID Mask compositor node, modelled by cmpnineteen::IdMask: on a single-channel id plane the output is 1 where the id rounded to the nearest integer (halves upward) equals the chosen index and 0 elsewhere; a plane with more than one channel or whose data does not match its size is refused.",
    "the reference application's anti-aliased id masks, its coverage-based cryptomatte relatives and its object or material id sources",
    [cl("c1", "exact ids, ids that round to the index, ids on both sides of the .5 boundary, negative ids and index 0", "idmask",
        [mk(o_idmask, "index 2", [4, 2, 1, 2] + flat(idimg)), mk(o_idmask, "index 3", [4, 2, 1, 3] + flat(idimg)), mk(o_idmask, "index 1", [4, 2, 1, 1] + flat(idimg)), mk(o_idmask, "index -1", [4, 2, 1, -1] + flat(idimg)),
         mk(o_idmask, "index 0 on zeros", [2, 1, 1, 0, 0.0, 0.4]), mk(o_idmask, "index 7, no match", [4, 2, 1, 7] + flat(idimg))]),
     cl("c2", "the .5 rule: 2.5 rounds up to 3, 2.4999 down to 2; and a one-pixel plane", "idmask",
        [mk(o_idmask, "2.5 is index 3", [2, 1, 1, 3, 2.5, 2.4999]), mk(o_idmask, "2.4999 is index 2", [2, 1, 1, 2, 2.5, 2.4999]), mk(o_idmask, "-0.5 is index 0", [1, 1, 1, 0, -0.5]), mk(o_idmask, "-0.6 is index -1", [1, 1, 1, -1, -0.6])]),
     cl("c3", "refusals: a two-channel plane and a short data run", "idmask", [Case("data shorter than the size", [2, 1, 1, 2, 2.0], [], 0.0), mk(o_idmask, "two-channel plane", [1, 1, 2, 2, 2.0, 2.0]), Case("zero channels", [1, 1, 0, 2], [], 0.0), mk(o_idmask, "single channel is accepted", [1, 1, 1, 2, 2.0])])])

limg = mkimg(3, 2, 3, 41)
row("D8-BLENDER-CMPNODE-0054", "Levels", "Levels",
    "The Levels compositor node, modelled by cmpnineteen::Levels: for one chosen channel (red, green, blue or the Rec. 709 luma of the colour channels) over all pixels it gives the arithmetic mean and the population standard deviation (division by the pixel count); a channel outside 0..3 or a plane with fewer than three channels is refused.",
    "the reference application's combined-channel mode, its alpha treatment and its use of a mask",
    [cl("c1", "mean and deviation of each of the four channel choices on a random image, with a four-channel image whose alpha does not take part", "levels",
        [mk(o_levels, "red", [3, 2, 3, 0] + flat(limg)), mk(o_levels, "green", [3, 2, 3, 1] + flat(limg)), mk(o_levels, "blue", [3, 2, 3, 2] + flat(limg)), mk(o_levels, "luma", [3, 2, 3, 3] + flat(limg)),
         mk(o_levels, "luma of RGBA", [2, 2, 4, 3] + flat(mkimg(2, 2, 4, 42))), mk(o_levels, "red of RGBA", [2, 2, 4, 0] + flat(mkimg(2, 2, 4, 42)))]),
     cl("c2", "constant images give zero deviation; two values give half the spread; one pixel", "levels",
        [mk(o_levels, "constant plane", [2, 2, 3, 1] + [0.3, 0.5, 0.7] * 4), mk(o_levels, "two values 0 and 1", [2, 1, 3, 0, 0.0, 0, 0, 1.0, 0, 0]), mk(o_levels, "one pixel", [1, 1, 3, 3, 0.2, 0.4, 0.6]),
         mk(o_levels, "negative and large values", [2, 1, 3, 0, -2.0, 0, 0, 6.0, 0, 0])]),
     cl("c3", "refusals: channel 4 and -1, a one-channel plane", "levels",
        [Case("channel 4", [1, 1, 3, 4, 0.1, 0.2, 0.3], [], 0.0), Case("channel -1", [1, 1, 3, -1, 0.1, 0.2, 0.3], [], 0.0), Case("one-channel plane", [2, 1, 1, 0, 0.1, 0.2], [], 0.0),
         Case("two-channel plane", [1, 1, 2, 0, 0.1, 0.2], [], 0.0), Case("data too short", [2, 1, 3, 0, 0.1, 0.2, 0.3, 0.4, 0.5], [], 0.0)]),
     cl("c4", "values far from zero: the deviation is that of the spread, not of the offset (cancellation would show), mean and deviation to 1e-11", "levels",
        [Case("six values near 1e6", [3, 2, 3, 0] + [x for k in range(6) for x in (1e6 + [0.3, 0.9, 0.1, 0.5, 0.7, 0.2][k], 0.0, 0.0)], o_levels([3, 2, 3, 0] + [x for k in range(6) for x in (1e6 + [0.3, 0.9, 0.1, 0.5, 0.7, 0.2][k], 0.0, 0.0)]), 1e-11)])])

row("D8-BLENDER-CMPNODE-0061", "NormalNode", "NormalNode",
    "The Normal compositor node, modelled by cmpnineteen::NormalNode: the output vector is the input vector divided by its length and the dot output is the dot product of that unit vector with the node's own fixed vector (not itself normalised); a zero-length input is refused.",
    "the reference application's normal-widget editing of the fixed vector, vector-image inputs and negative-zero conventions",
    [cl("c1", "axis, diagonal and long vectors against several fixed vectors", "normal",
        keycases(o_normal, [("x axis", [5, 0, 0, 1, 0, 0]), ("negative z axis", [0, 0, -2, 0, 0, 1]), ("3-4-0 triangle", [3, 4, 0, 1, 0, 0]), ("1-2-2 triangle", [1, 2, 2, 0, 1, 0]),
                            ("fixed vector of length 2 is not normalised", [0, 3, 4, 0, 2, 0]), ("tiny vector", [1e-8, 2e-8, 2e-8, 0, 0, 1]), ("huge vector", [3e6, 0, 4e6, 1, 0, 1]), ("general", [-1.5, 0.25, 2.0, 0.3, -0.4, 0.5])])),
     cl("c2", "refusal of the zero vector; a tiny non-zero vector is accepted", "normal", keycases(o_normal, [("zero vector", [0, 0, 0, 0, 0, 1]), ("tiny vector 1e-300 on one axis", [1e-300, 0, 0, 1, 0, 0])]))])

# ---- geometry-like
pimg = mkimg(5, 4, 1, 51)
pimg3 = mkimg(3, 3, 3, 52)
row("D8-BLENDER-CMPNODE-0064", "Pixelate", "Pixelate",
    "The Pixelate compositor node, modelled by cmpnineteen::Pixelate: the image is cut into s x s blocks anchored at the top-left corner (smaller at the right and bottom edges when the size is not a multiple of s) and every pixel of a block takes the channel-wise mean of the pixels of that block; a block size below 1 is refused.",
    "the reference application's pixel-size units, its sampling position inside a block and its handling of the dimensions of other nodes' inputs",
    [cl("c1", "block sizes 1, 2, 3 and larger than the image on an image whose sides are not multiples", "pixelate",
        [img_case(o_pixelate, "block 1 leaves the image", pimg, 1), img_case(o_pixelate, "block 2", pimg, 2), img_case(o_pixelate, "block 3", pimg, 3), img_case(o_pixelate, "block 4", pimg, 4),
         img_case(o_pixelate, "block 9 covers the image", pimg, 9)]),
     cl("c2", "three channels pixelated independently; a one-pixel image; an exact multiple", "pixelate",
        [img_case(o_pixelate, "three channels, block 2", pimg3, 2), img_case(o_pixelate, "one pixel", [[[0.3]]], 5), img_case(o_pixelate, "exact multiple", mkimg(4, 4, 1, 53), 2)]),
     cl("c3", "refusals: block size 0 and -3", "pixelate", [Case("block 0", plane_in(pimg, 0), [], 0.0), Case("block -3", plane_in(pimg, -3), [], 0.0), Case("data too short", plane_in(pimg, 2)[:-1], [], 0.0),
                                      Case("zero width", [0, 2, 1, 2], [], 0.0), Case("zero height", [2, 0, 1, 2], [], 0.0), Case("zero channels", [2, 2, 0, 2], [], 0.0)])])

rimg = mkimg(3, 2, 2, 61)
row("D8-BLENDER-CMPNODE-0072", "Rotate", "RotateQuarter",
    "The Rotate compositor node restricted to quarter turns, modelled by cmpnineteen::RotateQuarter: the image turns clockwise by the given number of quarter turns (any integer, taken modulo 4, negative counts turning the other way), the output having the width and height swapped for an odd count, so that a pixel at (x, y) of a w x h image lands at (h - 1 - y, x) after one turn.",
    "rotation by arbitrary angles, the interpolation filter, the centre of rotation and the sizing of the output canvas",
    [cl("c1", "each of 0, 1, 2 and 3 quarter turns of a non-square, non-symmetric image", "rotate",
        [img_case(o_rotate, "0 turns", rimg, 0), img_case(o_rotate, "1 turn", rimg, 1), img_case(o_rotate, "2 turns", rimg, 2), img_case(o_rotate, "3 turns", rimg, 3)]),
     cl("c2", "turn counts reduced modulo 4: 4, 5, -1, -2, -3, 6 and 101", "rotate",
        [img_case(o_rotate, "4 turns", rimg, 4), img_case(o_rotate, "5 turns", rimg, 5), img_case(o_rotate, "-1 turn", rimg, -1), img_case(o_rotate, "-2 turns", rimg, -2),
         img_case(o_rotate, "-3 turns", rimg, -3), img_case(o_rotate, "6 turns", rimg, 6), img_case(o_rotate, "101 turns", rimg, 101)]),
     cl("c3", "a square image, a single row and a single column", "rotate",
        [img_case(o_rotate, "square, 1 turn", mkimg(3, 3, 1, 62), 1), img_case(o_rotate, "row, 1 turn", mkimg(4, 1, 1, 63), 1), img_case(o_rotate, "column, 3 turns", mkimg(1, 4, 1, 64), 3),
         img_case(o_rotate, "one pixel", [[[0.2, 0.4]]], 1), Case("data too short", plane_in(rimg, 1)[:-1], [], 0.0)])])

row("D8-BLENDER-CMPNODE-0073", "Scale", "ScaleNearest",
    "The Scale compositor node restricted to nearest-pixel resampling, modelled by cmpnineteen::ScaleNearest: the output pixel (x, y) of a dw x dh image takes the source pixel at (floor((2x + 1) sw / (2 dw)), floor((2y + 1) sh / (2 dh))) (the source pixel containing the centre of the output pixel); a target size below 1 in either direction is refused.",
    "bilinear and higher-order filters, the relative, absolute and render-size scaling modes and the aspect-ratio fitting modes",
    [cl("c1", "enlarging by whole factors, by fractional factors and in one direction only", "scale",
        [img_case(o_scale, "double size", mkimg(3, 2, 1, 71), 6, 4), img_case(o_scale, "x only", mkimg(3, 2, 1, 71), 5, 2), img_case(o_scale, "y only", mkimg(3, 2, 1, 71), 3, 5),
         img_case(o_scale, "fractional 3 to 5", mkimg(3, 3, 1, 72), 5, 5), img_case(o_scale, "same size", mkimg(3, 2, 2, 73), 3, 2)]),
     cl("c2", "reducing by whole and fractional factors, to a single pixel, and a three-channel image", "scale",
        [img_case(o_scale, "half size", mkimg(6, 4, 1, 74), 3, 2), img_case(o_scale, "fractional 7 to 3", mkimg(7, 5, 1, 75), 3, 2), img_case(o_scale, "to one pixel", mkimg(5, 5, 1, 76), 1, 1),
         img_case(o_scale, "three channels", mkimg(4, 4, 3, 77), 3, 5), img_case(o_scale, "5 to 4 (rounding at the centre)", mkimg(5, 1, 1, 78), 4, 1)]),
     cl("c3", "refusals: width 0, height 0, negative size", "scale",
        [Case("width 0", plane_in(mkimg(2, 2, 1, 79), 0, 2), [], 0.0), Case("height 0", plane_in(mkimg(2, 2, 1, 79), 2, 0), [], 0.0), Case("negative width", plane_in(mkimg(2, 2, 1, 79), -2, 2), [], 0.0), Case("data too short", plane_in(mkimg(2, 2, 1, 79), 2, 2)[:-1], [], 0.0)])])

sa = mkimg(4, 3, 1, 81)
sb = mkimg(4, 3, 1, 82)
row("D8-BLENDER-CMPNODE-0078", "Split", "SplitAt",
    "The Split compositor node, modelled by cmpnineteen::SplitAt: along a vertical (axis 0) or horizontal (axis 1) dividing line at fraction pos of the width or height, a pixel whose centre (x + 0.5 or y + 0.5) lies before the line takes the first image and every other pixel the second; the two images must have the same size and channel count, an axis other than 0 or 1 or a position outside [0, 1] is refused.",
    "the reference application's percentage units, the line's drawing in the viewer and sizes of the two inputs that differ",
    [cl("c1", "vertical split at positions 0, 0.25, 0.5, 0.75 and 1", "split",
        [mk(o_split, "vertical at %s" % p, [4, 3, 1, 4, 3, 1, 0, p, 12] + flat(sa) + flat(sb)) for p in (0.0, 0.25, 0.5, 0.75, 1.0)]),
     cl("c2", "horizontal split at the same positions and at 1/3; and a position between pixel centres", "split",
        [mk(o_split, "horizontal at %s" % p, [4, 3, 1, 4, 3, 1, 1, p, 12] + flat(sa) + flat(sb)) for p in (0.0, 0.25, 0.5, 1 / 3.0, 0.75, 1.0)] + [mk(o_split, "vertical at 0.4 (between centres)", [4, 3, 1, 4, 3, 1, 0, 0.4, 12] + flat(sa) + flat(sb))]),
     cl("c3", "a three-channel pair, and refusals of axis 2, position 1.0001 and -0.0001, of images that differ in width, height or channel count and of a short second image", "split",
        [mk(o_split, "three channels", [3, 2, 3, 3, 2, 3, 0, 0.5, 18] + flat(mkimg(3, 2, 3, 83)) + flat(mkimg(3, 2, 3, 84))), mk(o_split, "axis 2", [1, 1, 1, 1, 1, 1, 2, 0.5, 1, 0.1, 0.2]),
         mk(o_split, "position over 1", [1, 1, 1, 1, 1, 1, 0, 1.0001, 1, 0.1, 0.2]), mk(o_split, "position under 0", [1, 1, 1, 1, 1, 1, 0, -0.0001, 1, 0.1, 0.2]),
         mk(o_split, "widths differ", [2, 2, 1, 3, 2, 1, 0, 0.5, 4] + flat(mkimg(2, 2, 1, 85)) + flat(mkimg(3, 2, 1, 86))), mk(o_split, "heights differ", [2, 2, 1, 2, 3, 1, 0, 0.5, 4] + flat(mkimg(2, 2, 1, 85)) + flat(mkimg(2, 3, 1, 86))),
         mk(o_split, "channel counts differ", [2, 2, 1, 2, 2, 2, 0, 0.5, 4] + flat(mkimg(2, 2, 1, 85)) + flat(mkimg(2, 2, 2, 86))), mk(o_split, "second image short", [2, 2, 1, 2, 2, 1, 0, 0.5, 4] + flat(mkimg(2, 2, 1, 85)) + [0.1, 0.2, 0.3])])])

row("D8-BLENDER-CMPNODE-0081", "Switch", "SwitchImage",
    "The Switch compositor node, modelled by cmpnineteen::SwitchImage: the output is the first image while the switch is off and the second while it is on, unchanged value for value; the two images must have the same size and channel count.",
    "the reference application's behaviour with differently sized inputs, its missing-input fallbacks and the switch socket's animation",
    [cl("c1", "the switch off and on for a four-channel and a one-channel pair", "switch",
        [mk(o_switch, "off", [3, 2, 4, 3, 2, 4, 0, 24] + flat(mkimg(3, 2, 4, 91)) + flat(mkimg(3, 2, 4, 92))), mk(o_switch, "on", [3, 2, 4, 3, 2, 4, 1, 24] + flat(mkimg(3, 2, 4, 91)) + flat(mkimg(3, 2, 4, 92))),
         mk(o_switch, "one channel off", [2, 2, 1, 2, 2, 1, 0, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(2, 2, 1, 94))), mk(o_switch, "one channel on", [2, 2, 1, 2, 2, 1, 1, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(2, 2, 1, 94)))]),
     cl("c2", "refusal of images that differ in width, height or channel count, of a short first image and of a short second image", "switch",
        [mk(o_switch, "widths differ", [2, 2, 1, 3, 2, 1, 0, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(3, 2, 1, 94))), mk(o_switch, "heights differ", [2, 2, 1, 2, 3, 1, 0, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(2, 3, 1, 94))),
         mk(o_switch, "channel counts differ", [2, 2, 1, 2, 2, 2, 1, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(2, 2, 2, 94))), mk(o_switch, "first image short", [2, 2, 1, 2, 2, 1, 0, 3] + flat(mkimg(2, 2, 1, 93))[:3] + flat(mkimg(2, 2, 1, 94))),
         mk(o_switch, "second image short", [2, 2, 1, 2, 2, 1, 1, 4] + flat(mkimg(2, 2, 1, 93)) + flat(mkimg(2, 2, 1, 94))[:3]), mk(o_switch, "zero width", [0, 2, 1, 0, 2, 1, 0, 0])])])

def dcase(label, w, h, cA, zA, cB, zB, cc=4, zc=1, zw=None, zh=None, bcw=None, bzh=None):
    """a depth-combine case; the keyword arguments change the shape numbers of one plane while the data stays as given"""
    shapes = [(w, h, cc), (zw or w, zh or h, zc), (bcw or w, h, cc), (zw or w, bzh or zh or h, zc)]
    data = flat(cA) + flat(zA) + flat(cB) + flat(zB)
    return mk(o_depth, label, [v for t in shapes for v in t] + data)


za = [[[3.0], [1.0]], [[2.0], [5.0]]]
zb = [[[2.0], [1.0]], [[4.0], [0.5]]]
ca = mkimg(2, 2, 4, 101)
cb = mkimg(2, 2, 4, 102)
row("D8-BLENDER-CMPNODE-0090", "DepthCombine", "DepthCombine",
    "The Depth Combine compositor node, modelled by cmpnineteen::DepthCombine: for every pixel the second input's colour and depth replace the first's when the second depth is strictly smaller, otherwise the first input's colour and depth are kept (equal depths keep the first); colours must be 4-channel, depths single-channel and all four inputs of the same pixel size.",
    "the reference application's alpha-over compositing of non-opaque pixels, its anti-aliasing at depth edges and its multi-input form",
    [cl("c1", "a pixel each for: second nearer, equal depth (first kept), second farther, and second nearer by a hair", "depth",
        [dcase("mixed depths", 2, 2, ca, za, cb, zb), dcase("all second nearer", 2, 1, ca[:1], [[[4.0], [4.0]]], cb[:1], [[[3.0], [1.0]]]),
         dcase("second nearer by 1e-12", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[1.0 - 1e-12]]]), dcase("second farther by 1e-12", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[1.0 + 1e-12]]]),
         dcase("negative and large depths", 2, 1, [[[0.1, 0.2, 0.3, 0.4], [0.1, 0.2, 0.3, 0.4]]], [[[-5.0], [1e9]]], [[[0.9, 0.8, 0.7, 0.6], [0.9, 0.8, 0.7, 0.6]]], [[[-6.0], [2e9]]])]),
     cl("c2", "refusals: a colour input with three channels, a depth input with two channels, depth of another size than the colour, the two colours or the two depths differing in size, a zero size and short data", "depth",
        [dcase("colour with three channels", 1, 1, [[[0.1, 0.2, 0.3]]], [[[1.0]]], [[[0.5, 0.6, 0.7]]], [[[0.5]]], cc=3), dcase("depth with two channels", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0, 1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[0.5, 0.5]]], zc=2),
         dcase("depth wider than the colour", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0], [1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[0.5], [0.5]]], zw=2), dcase("depth taller than the colour", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0]], [[1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[0.5]], [[0.5]]], zh=2),
         dcase("colours differ in width", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0]]], [[[0.5, 0.6, 0.7, 0.8], [0.5, 0.6, 0.7, 0.8]]], [[[0.5]]], bcw=2),
         dcase("depths differ in height", 1, 1, [[[0.1, 0.2, 0.3, 0.4]]], [[[1.0]]], [[[0.5, 0.6, 0.7, 0.8]]], [[[0.5]], [[0.5]]], bzh=2),
         mk(o_depth, "short data", [1, 1, 4, 1, 1, 1, 1, 1, 4, 1, 1, 1, 0.1, 0.2, 0.3, 0.4, 1.0, 0.5, 0.6, 0.7, 0.8]), mk(o_depth, "zero size", [0, 1, 4, 0, 1, 1, 0, 1, 4, 0, 1, 1])])])

row("D8-BLENDER-CMPNODE-0071", "RelativeToPixel", "RelativeToPixel",
    "The Relative To Pixel compositor node, modelled by cmpnineteen::RelativeToPixel: a relative position (rx, ry) as fractions of the image extent becomes the pixel position (rx * width, ry * height); an image width or height below 1 is refused.",
    "the reference application's per-axis, per-dimension and value-versus-vector socket variants and the node's reverse (pixel to relative) mode",
    [cl("c1", "fractions 0, 0.5, 1, beyond the unit range and negative on several image sizes; width and height are not swapped", "rel",
        keycases(o_rel, [("origin", [0, 0, 640, 480]), ("centre", [0.5, 0.5, 640, 480]), ("far corner", [1, 1, 640, 480]), ("beyond the image", [1.5, -0.25, 200, 100]), ("non-square, unequal fractions", [0.25, 0.75, 8, 2]),
                         ("one pixel image", [0.3, 0.7, 1, 1])])),
     cl("c2", "refusals: width 0 and height 0 and negative", "rel", keycases(o_rel, [("width 0", [0.5, 0.5, 0, 10]), ("height 0", [0.5, 0.5, 10, 0]), ("negative width", [0.5, 0.5, -4, 10])]))])


# -------------------------------------------------------------------------------------------------------------------------------- emit
KINDS = {"channelkey": "RunChannelKey", "lumakey": "RunLumaKey", "chromakey": "RunChromaKey", "colorkey": "RunColorKey", "diffkey": "RunDiffKey", "spill": "RunSpill", "display": "RunDisplay",
         "convolve": "RunConvolve", "dirblur": "RunDirBlur", "despeckle": "RunDespeckle", "huecorrect": "RunHue", "idmask": "RunIdMask", "levels": "RunLevels", "normal": "RunNormal",
         "pixelate": "RunPixelate", "rotate": "RunRotate", "scale": "RunScale", "split": "RunSplit", "switch": "RunSwitch", "depth": "RunDepth", "rel": "RunRel"}
# the order inside the table; kinds are named after the key of the clause
KINDS["huecorrect"] = "RunHue"


def emit():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusnineteen.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracles in that script (colorsys, Rec. 709, sRGB transfer, discrete convolution); nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusnineteen_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusnineteen.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusnineteen_data.h through fam_censusnineteen_support.h.",
             '#include "data/fam_censusnineteen_data.h"', '#include "fam_censusnineteen_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for r in ROWS:
        code = r["id"].split("-")
        short = "cmp" + code[3]
        body, clauses_out, ncases = [], [], 0
        for c in r["clauses"]:
            var = "k_%s_%s" % (short, c["id"])
            data.append("inline const std::vector<Case> %s = {" % var)
            for cs in c["cases"]:
                data.append('    {"%s", {%s}, {%s}, %s},' % (cs.label, ", ".join(lit(x) for x in cs.inp), ", ".join(lit(x) for x in cs.want), lit(cs.tol)))
            data.append("};")
            data.append("")
            ncases += len(c["cases"])
            body.append("  // clause: %s %s" % (r["id"], c["id"]))
            body.append('  %s::%s("%s", "%s", %s::%s);' % (NS, KINDS[c["kind"]], r["id"], c["id"], NS, var))
            clauses_out.append({"id": c["id"], "text": c["text"]})
        tests.append("D8_EXTRA_TEST(FamCensusNineteen%s) {" % r["test"])
        tests += body
        tests.append("}")
        tests.append("")
        rows_out.append({"id": r["id"], "test": "extra::FamCensusNineteen" + r["test"], "op": r["op"], "statement": r["statement"], "rest": r["rest"], "clauses": clauses_out, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusnineteen.py (independent Python oracle), grouped into %d clauses" % (ncases, len(clauses_out)),
                         "tolerance": {"class": "ABS", "threshold": "ABS 1e-12 times the larger of 1 and the largest expected value of the case; sizes, counts and refusals exact"},
                         "split_id": None, "notes": None})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusnineteen_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusnineteen_tests.cpp"), "w").write("\n".join(tests) + "\n")
    for k, ro in enumerate(rows_out):
        ro["split_id"] = "D8-BLENDER-SPLITB-%d" % (8101 + k)
        ro["notes"] = ("P2 census19 2026-12-30: compositor-node row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusnineteen_tests.cpp, data from "
                       "tools/xo/family_harness/gen_censusnineteen.py) of the kernel function %s; statement narrowed to what the table pins; the part not pinned lives in %s; equality with Blender's own output image is not claimed." % (ro["op"], ro["split_id"]))
    json.dump(rows_out, open(os.path.join(ROOT, "tools/xo/family_harness/censusnineteen_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows_out), sum(r["cases"] for r in rows_out)))


if __name__ == "__main__":
    emit()
