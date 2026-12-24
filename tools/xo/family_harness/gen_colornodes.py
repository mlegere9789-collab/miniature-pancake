#!/usr/bin/env python3
"""Oracle generator of the colornodes family (compositor and shader node maths, wave 29).

Every expected value is computed here in pure Python from the public definition each row states (Porter-Duff over, colorsys
HSV / HLS, exact-fraction YCbCr matrices from the published luma weights, ASC CDL, W3C separable blend formulas, Reinhard 2002,
piecewise-linear curves, tangent-space normal mapping) and never by calling the C++ under test.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_colornodes_data.h   tables
  dino8-kernel/tests/extra/fam_colornodes_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/colornodes_rows.json          Register edits (statement, acceptance, notes, clauses, remainder text)
`--check` fails if a committed output differs.  python3.9, standard library only.

Case layout (p = parameters, a = first input, b = second input, want = flat result; images are [w, h, r, g, b, a, ...] in want):
see the runner of each row in dino8-kernel/tests/extra/fam_colornodes_support.h; group 1 = value cases (clause c1), group 2 = edge
and refusal cases (clause c2)."""
import colorsys
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_colornodes_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_colornodes_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/colornodes_rows.json")


class Rng:
    """64-bit LCG so the tables do not depend on the python version"""
    def __init__(self, seed):
        self.s = seed & 0xFFFFFFFFFFFFFFFF

    def u(self):
        self.s = (self.s * 6364136223846793005 + 1442695040888963407) & 0xFFFFFFFFFFFFFFFF
        return (self.s >> 11) / float(1 << 53)

    def r(self, lo, hi):
        return lo + (hi - lo) * self.u()

    def i(self, lo, hi):  # inclusive
        return lo + int(self.u() * (hi - lo + 1))


def img(rng, w, h, hi=1.0, alphas=None):
    out = []
    for k in range(w * h):
        out += [rng.r(0, hi), rng.r(0, hi), rng.r(0, hi)]
        out.append(alphas[k] if alphas else rng.r(0.05, 1.0))
    return out


def pix(img_, w, x, y):
    k = 4 * (y * w + x)
    return img_[k:k + 4]


def cl(i, n):
    return min(max(i, 0), n - 1)


def lerp(a, b, t):
    return a + (b - a) * t


def clamp01(v):
    return min(max(v, 0.0), 1.0)


def luma(r, g, b):
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def im(w, h, data):
    return [float(w), float(h)] + list(data)


CASES = {}   # row id -> list of case dicts
ROWS = []    # row specs in order


def case(row, label, group, tol, p, a, b, want, refuse=False):
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, p=[float(x) for x in p], a=[float(x) for x in a],
                                          b=[float(x) for x in b], want=[float(x) for x in want], refuse=refuse))


def add_row(**kw):
    ROWS.append(kw)


TOL = 1e-12

# ------------------------------------------------------------------ CMP 0001 Alpha Over
def over_ref(bg, fg, fac):
    fac = min(max(fac, 0.0), 1.0)
    out = []
    for k in range(len(bg) // 4):
        fr, fgc, fb, fa = fg[4 * k:4 * k + 4]
        br, bgc, bb, ba = bg[4 * k:4 * k + 4]
        fa *= fac
        pr, pg, pb = fr * fa + br * ba * (1 - fa), fgc * fa + bgc * ba * (1 - fa), fb * fa + bb * ba * (1 - fa)  # premultiplied sum
        ao = fa + ba * (1 - fa)
        out += [pr / ao, pg / ao, pb / ao, ao] if ao > 0 else [0.0, 0.0, 0.0, 0.0]
    return out


def gen_0001():
    rid = "D8-BLENDER-CMPNODE-0001"
    rng = Rng(101)
    for fac in (1.0, 0.0, 0.3, 0.75, 1.7, -0.4):
        bg, fg = img(rng, 3, 2), img(rng, 3, 2)
        case(rid, "3x2 random images, factor %g" % fac, 1, TOL, [3, 2, 3, 2, fac], bg, fg, im(3, 2, over_ref(bg, fg, fac)))
    bg = [0.2, 0.4, 0.6, 1.0, 0.9, 0.1, 0.3, 0.5, 0.5, 0.5, 0.5, 0.0, 0.7, 0.2, 0.1, 0.25]
    fg = [0.9, 0.8, 0.1, 1.0, 0.1, 0.2, 0.3, 0.0, 0.4, 0.3, 0.2, 0.5, 0.6, 0.6, 0.6, 0.5]
    case(rid, "opaque fg, transparent fg, translucent over transparent bg, both translucent", 1, TOL, [4, 1, 4, 1, 1.0], bg, fg, im(4, 1, over_ref(bg, fg, 1.0)))
    z = [0.5, 0.6, 0.7, 0.0] * 2
    case(rid, "both transparent gives transparent black", 2, TOL, [2, 1, 2, 1, 1.0], z, [0.1, 0.2, 0.3, 0.0] * 2, im(2, 1, [0.0] * 8))
    case(rid, "factor 0 leaves the background", 2, TOL, [4, 1, 4, 1, 0.0], bg, fg, im(4, 1, over_ref(bg, fg, 0.0)))
    case(rid, "factor 1 exactly (not scaled)", 2, TOL, [4, 1, 4, 1, 1.0], bg, fg, im(4, 1, over_ref(bg, fg, 1.0)))
    case(rid, "factor above 1 is clamped to 1", 2, TOL, [4, 1, 4, 1, 3.0], bg, fg, im(4, 1, over_ref(bg, fg, 1.0)))
    case(rid, "negative factor is clamped to 0", 2, TOL, [4, 1, 4, 1, -3.0], bg, fg, im(4, 1, over_ref(bg, fg, 0.0)))
    case(rid, "images of different size refused", 2, TOL, [4, 1, 2, 2, 1.0], bg, fg, [], True)
    case(rid, "data not matching its size refused", 2, TOL, [3, 1, 3, 1, 1.0], bg, fg[:12], [], True)
    case(rid, "zero width refused", 2, TOL, [0, 1, 0, 1, 1.0], [], [], [], True)
    case(rid, "zero height refused", 2, TOL, [1, 0, 1, 0, 1.0], [], [], [], True)
    case(rid, "same width, different height refused", 2, TOL, [2, 2, 2, 1, 1.0], [0.5] * 16, [0.5] * 8, [], True)
    case(rid, "same height, different width refused", 2, TOL, [2, 2, 1, 2, 1.0], [0.5] * 16, [0.5] * 8, [], True)
    case(rid, "foreground data not matching its size refused", 2, TOL, [2, 1, 2, 1, 1.0], [0.5] * 8, [0.5] * 4, [], True)
    case(rid, "zero foreground width refused", 2, TOL, [1, 1, 0, 1, 1.0], [0.5] * 4, [], [], True)
    add_row(id=rid, name="AlphaOver", short="Alpha Over", test="FamColorNodesCmp0001", kind="cmp",
            statement="The Alpha Over compositor node, modelled by colornodes::AlphaOver: for two same-sized straight-alpha RGBA images it returns the Porter-Duff over of the foreground on the background, the foreground alpha first multiplied by the factor clamped to [0, 1]: output alpha fa + ba (1 - fa), colour the alpha-weighted mix divided by it, transparent black where that alpha is 0; images of different size, with a zero dimension, or with data that does not match their size are refused.",
            rest="the node's premultiplied-input option and its convert-to-premultiplied behaviour, input sockets of other sizes or positions, and colour management")


# ------------------------------------------------------------------ CMP 0004 Blank Image
def gen_0004():
    rid = "D8-BLENDER-CMPNODE-0004"
    for (w, h, c) in ((1, 1, (0.25, 0.5, 0.75, 1.0)), (3, 2, (0.0, 0.0, 0.0, 0.0)), (2, 4, (1.5, -0.25, 0.125, 0.5)), (5, 1, (0.9, 0.8, 0.7, 0.6))):
        case(rid, "%dx%d image of (%g,%g,%g,%g)" % ((w, h) + c), 1, 0.0, [w, h] + list(c), [], [], im(w, h, list(c) * (w * h)))
    case(rid, "zero width refused", 2, 0.0, [0, 2, 0, 0, 0, 1], [], [], [], True)
    case(rid, "zero height refused", 2, 0.0, [2, 0, 0, 0, 0, 1], [], [], [], True)
    case(rid, "negative width refused", 2, 0.0, [-1, 2, 0, 0, 0, 1], [], [], [], True)
    case(rid, "1x1 is the smallest accepted size", 2, 0.0, [1, 1, 0.5, 0.5, 0.5, 0.5], [], [], im(1, 1, [0.5] * 4))
    add_row(id=rid, name="BlankImage", short="Blank Image", test="FamColorNodesCmp0004", kind="cmp",
            statement="The Blank Image compositor node, modelled by colornodes::BlankImage: it returns a w x h RGBA image in which every pixel equals the given colour (values outside 0..1 kept as given); a width or height below 1 is refused.",
            rest="the node's size and colour sockets bound to the scene resolution, and its handling of the colour's colour space")


# ------------------------------------------------------------------ CMP 0005 Blur
def blur_ref(data, w, h, rx, ry, tent):
    def wt(r):
        return [float(r + 1 - abs(i)) if tent else 1.0 for i in range(-r, r + 1)]
    wx, wy = wt(rx), wt(ry)
    sx, sy = sum(wx), sum(wy)
    out = []
    for y in range(h):
        for x in range(w):
            for c in range(4):
                s = 0.0
                for j in range(-ry, ry + 1):
                    for i in range(-rx, rx + 1):
                        s += wx[i + rx] * wy[j + ry] * data[4 * (cl(y + j, h) * w + cl(x + i, w)) + c]
                out.append(s / (sx * sy))
    return out


def gen_0005():
    rid = "D8-BLENDER-CMPNODE-0005"
    rng = Rng(105)
    for (w, h, rx, ry, tent) in ((5, 4, 1, 1, 0), (5, 4, 2, 0, 0), (4, 5, 0, 2, 0), (5, 4, 1, 1, 1), (6, 3, 3, 1, 1), (3, 3, 4, 4, 0), (4, 4, 0, 0, 1)):
        d = img(rng, w, h)
        case(rid, "%dx%d radius %d,%d %s" % (w, h, rx, ry, "tent" if tent else "flat"), 1, TOL, [w, h, rx, ry, tent], d, [], im(w, h, blur_ref(d, w, h, rx, ry, tent)))
    d = [0.0] * (4 * 7)
    d[4 * 3:4 * 3 + 4] = [1.0, 1.0, 1.0, 1.0]
    case(rid, "impulse in the middle of a 7x1 row, flat radius 1", 2, TOL, [7, 1, 1, 0, 0], d, [], im(7, 1, blur_ref(d, 7, 1, 1, 0, 0)))
    case(rid, "impulse, tent radius 2 (weights 1 2 3 2 1 over 9)", 2, TOL, [7, 1, 2, 0, 1], d, [], im(7, 1, blur_ref(d, 7, 1, 2, 0, 1)))
    case(rid, "radius 0 leaves the image", 2, TOL, [7, 1, 0, 0, 0], d, [], im(7, 1, d))
    case(rid, "negative x radius refused", 2, TOL, [7, 1, -1, 0, 0], d, [], [], True)
    case(rid, "negative y radius refused", 2, TOL, [7, 1, 0, -1, 0], d, [], [], True)
    case(rid, "data not matching its size refused", 2, TOL, [7, 2, 1, 1, 0], d, [], [], True)
    add_row(id=rid, name="Blur", short="Blur", test="FamColorNodesCmp0005", kind="cmp",
            statement="The Blur compositor node, modelled by colornodes::Blur with its flat and triangular filters: each of the four channels is averaged over a (2rx + 1) x (2ry + 1) window with separable weights (all equal for flat, r + 1 - |i| for triangular, each axis normalised to sum 1), pixels beyond the image edge repeating the edge pixel; radius 0 on an axis leaves it unchanged and a negative radius is refused.",
            rest="the node's Gaussian, quadratic, cubic, Catmull-Rom, Mitchell and fast Gaussian filters, size given as a factor of the image, variable-size (bokeh and gamma-corrected) options and the extend-bounds option")


# ------------------------------------------------------------------ masks 0008 / 0035
def mask_ref(w, h, cx, cy, sx, sy, rot, val, inm, op, ellipse):
    out = []
    cs, sn = math.cos(rot), math.sin(rot)
    hx, hy = sx / 2.0, sy / 2.0
    for y in range(h):
        for x in range(w):
            dx, dy = (x + 0.5) / w - cx, (y + 0.5) / h - cy
            lx, ly = dx * cs + dy * sn, -dx * sn + dy * cs
            if ellipse:
                ins = (lx / hx) * (lx / hx) + (ly / hy) * (ly / hy) <= 1.0
            else:
                ins = abs(lx) <= hx and abs(ly) <= hy
            m = val if ins else 0.0
            i = inm[y * w + x]
            out.append(min(i + m, 1.0) if op == 0 else (max(i - m, 0.0) if op == 1 else i * m))
    return out


def gen_mask(rid, ellipse, name, short, test):
    rng = Rng(108 if not ellipse else 135)
    w, h = 8, 6
    inm = [rng.r(0, 1) for _ in range(w * h)]
    zero = [0.0] * (w * h)
    for (cx, cy, sx, sy, rot, val, op) in ((0.5, 0.5, 0.5, 0.5, 0.0, 1.0, 0), (0.3, 0.6, 0.4, 0.3, 0.0, 0.8, 0), (0.5, 0.5, 0.6, 0.4, 0.6, 1.0, 0), (0.45, 0.4, 0.7, 0.5, -0.9, 0.5, 1), (0.5, 0.5, 0.9, 0.7, 0.3, 0.7, 2), (0.6, 0.5, 0.5, 0.5, 2.2, 1.0, 1)):
        case(rid, "8x6 centre (%g,%g) size (%g,%g) rotation %g value %g op %d" % (cx, cy, sx, sy, rot, val, op), 1, TOL, [w, h, cx, cy, sx, sy, rot, val, op], inm,
             [], mask_ref(w, h, cx, cy, sx, sy, rot, val, inm, op, ellipse))
    # exact pixel-centre boundaries on a 4x1 grid: centres 0.125 0.375 0.625 0.875
    z4 = [0.0] * 4
    for (sx, label) in ((0.75, "half width 0.375 puts the centre at 0.125 exactly on the edge: included"), (0.74, "half width 0.37: that centre is outside")):
        case(rid, "4x1, " + label, 2, TOL, [4, 1, 0.5, 0.5, sx, 4.0, 0.0, 1.0, 0], z4, [], mask_ref(4, 1, 0.5, 0.5, sx, 4.0, 0.0, 1.0, z4, 0, ellipse))
    case(rid, "value 0.5 with add clamps the sum at 1", 2, TOL, [4, 1, 0.5, 0.5, 4.0, 4.0, 0.0, 0.5, 0], [0.75, 0.25, 0.0, 1.0], [], [1.0, 0.75, 0.5, 1.0])
    case(rid, "subtract floors at 0", 2, TOL, [4, 1, 0.5, 0.5, 4.0, 4.0, 0.0, 0.5, 1], [0.75, 0.25, 0.0, 1.0], [], [0.25, 0.0, 0.0, 0.5])
    case(rid, "multiply by the shape", 2, TOL, [4, 1, 0.5, 0.5, 0.5, 4.0, 0.0, 1.0, 2], [0.75, 0.25, 0.5, 1.0], [], [0.0, 0.25, 0.5, 0.0])
    case(rid, "zero width refused", 2, TOL, [4, 1, 0.5, 0.5, 0.0, 1.0, 0.0, 1.0, 0], z4, [], [], True)
    case(rid, "zero height refused", 2, TOL, [4, 1, 0.5, 0.5, 1.0, 0.0, 0.0, 1.0, 0], z4, [], [], True)
    case(rid, "negative size refused", 2, TOL, [4, 1, 0.5, 0.5, -1.0, 1.0, 0.0, 1.0, 0], z4, [], [], True)
    case(rid, "input mask of wrong length refused", 2, TOL, [4, 1, 0.5, 0.5, 1.0, 1.0, 0.0, 1.0, 0], [0.0, 0.0, 0.0], [], [], True)
    case(rid, "1x1 image is the smallest accepted size", 2, TOL, [1, 1, 0.5, 0.5, 0.5, 0.5, 0.0, 0.75, 0], [0.125], [], mask_ref(1, 1, 0.5, 0.5, 0.5, 0.5, 0.0, 0.75, [0.125], 0, ellipse))
    case(rid, "1x3 image (width 1) accepted", 2, TOL, [1, 3, 0.5, 0.5, 0.5, 0.3, 0.0, 1.0, 0], [0.0, 0.25, 0.0], [], mask_ref(1, 3, 0.5, 0.5, 0.5, 0.3, 0.0, 1.0, [0.0, 0.25, 0.0], 0, ellipse))
    case(rid, "zero image width refused", 2, TOL, [0, 1, 0.5, 0.5, 1.0, 1.0, 0.0, 1.0, 0], [], [], [], True)
    case(rid, "zero image height refused", 2, TOL, [1, 0, 0.5, 0.5, 1.0, 1.0, 0.0, 1.0, 0], [], [], [], True)
    shape = "ellipse (x / hx)^2 + (y / hy)^2 <= 1" if ellipse else "rectangle |x| <= hx and |y| <= hy"
    add_row(id=rid, name=name, short=short, test=test, kind="cmp",
            statement="The %s compositor node, modelled by colornodes::%s: for each pixel centre ((x + 0.5) / w, (y + 0.5) / h) the offset from the node centre is turned by minus the rotation, and the pixel gets the node value when it lies inside the %s of the half sizes (size / 2), edge inclusive, else 0; the result is combined with the input mask by add (min(in + m, 1)), subtract (max(in - m, 0)) or multiply; a size not above 0 or an input mask that does not match the image size is refused." % (short, name, shape),
            rest="the node's aspect-ratio-correct sizing in pixel space, its not-in-mask option and mask-type semantics, antialiasing and the node's size bound to the scene resolution")


# ------------------------------------------------------------------ CMP 0009 Brightness/Contrast
def gen_0009():
    rid = "D8-BLENDER-CMPNODE-0009"
    rng = Rng(109)
    for (b, c) in ((0.0, 0.0), (0.2, 0.0), (0.0, 0.5), (-0.3, 1.5), (0.1, -0.4), (0.25, -1.0), (-0.6, 3.0)):
        d = img(rng, 3, 2, 1.5)
        want = []
        for k in range(6):
            r, g, bl, a = d[4 * k:4 * k + 4]
            want += [(v - 0.5) * (1 + c) + 0.5 + b for v in (r, g, bl)] + [a]
        case(rid, "3x2 random colours, brightness %g contrast %g" % (b, c), 1, TOL, [3, 2, b, c], d, [], im(3, 2, want))
    d = [0.5, 0.5, 0.5, 0.3, 0.0, 1.0, 0.25, 0.9]
    case(rid, "mid grey is fixed by contrast and shifted by brightness only; alpha untouched", 2, TOL, [2, 1, 0.125, 2.0], d, [], im(2, 1, [(v - 0.5) * 3.0 + 0.5 + 0.125 for v in d[:3]] + [0.3] + [(v - 0.5) * 3.0 + 0.5 + 0.125 for v in d[4:7]] + [0.9]))
    case(rid, "data not matching its size refused", 2, TOL, [2, 2, 0.0, 0.0], d, [], [], True)
    add_row(id=rid, name="BrightnessContrast", short="Brightness/Contrast", test="FamColorNodesCmp0009", kind="cmp",
            statement="The Brightness/Contrast compositor node, modelled by colornodes::BrightnessContrast: each colour channel becomes (c - 0.5) (1 + contrast) + 0.5 + brightness with no clamping, alpha is unchanged, and image data that does not match its size is refused.",
            rest="the reference application's own brightness and contrast curve (which is not this formula), its premultiplied-alpha handling and its clamping of the result")


# ------------------------------------------------------------------ CMP 0012 Color Balance
def gen_0012():
    rid = "D8-BLENDER-CMPNODE-0012"
    rng = Rng(112)
    def ref(d, mode, fac, p0, p1, p2):
        out = []
        for k in range(len(d) // 4):
            px = d[4 * k:4 * k + 4]
            for c in range(3):
                v = px[c]
                if mode == 0:  # lift gamma gain
                    t = max(p2[c] * (v + p0[c] * (1.0 - v)), 0.0) ** (1.0 / p1[c])
                else:           # ASC CDL slope offset power
                    t = max(v * p0[c] + p1[c], 0.0) ** p2[c]
                out.append(v + (t - v) * fac)
            out.append(px[3])
        return out
    for (mode, fac, p0, p1, p2) in ((0, 1.0, (0.1, 0.0, -0.1), (1.0, 1.0, 1.0), (1.0, 1.0, 1.0)), (0, 1.0, (0.0, 0.0, 0.0), (2.2, 1.8, 0.5), (1.0, 1.0, 1.0)),
                                    (0, 1.0, (0.05, 0.1, 0.0), (1.2, 0.8, 1.0), (1.5, 0.9, 1.1)), (0, 0.4, (0.1, 0.2, 0.3), (1.5, 1.5, 1.5), (0.8, 1.2, 1.0)),
                                    (1, 1.0, (1.2, 0.9, 1.0), (0.05, -0.02, 0.0), (1.0, 1.0, 1.0)), (1, 1.0, (1.0, 1.0, 1.0), (0.0, 0.0, 0.0), (2.0, 0.5, 1.0)),
                                    (1, 1.0, (0.8, 1.1, 1.3), (0.1, 0.0, -0.1), (1.1, 0.9, 1.4)), (1, 0.25, (1.5, 1.5, 1.5), (0.1, 0.1, 0.1), (0.7, 0.7, 0.7))):
        d = img(rng, 3, 2)
        case(rid, "%s 3x2, fac %g, sets %s %s %s" % ("lift gamma gain" if mode == 0 else "slope offset power", fac, p0, p1, p2), 1, TOL, [3, 2, mode, fac] + list(p0) + list(p1) + list(p2), d, [],
             im(3, 2, ref(d, mode, fac, p0, p1, p2)))
    d = [0.0, 0.5, 1.0, 0.7, 0.25, 0.75, 0.125, 0.2]
    case(rid, "factor 0 returns the input", 2, TOL, [2, 1, 0, 0.0, 0.1, 0.1, 0.1, 2.0, 2.0, 2.0, 1.0, 1.0, 1.0], d, [], im(2, 1, d))
    case(rid, "lift gamma gain: negative base floors at 0", 2, TOL, [2, 1, 0, 1.0, -0.5, -0.5, -0.5, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0], d, [], im(2, 1, ref(d, 0, 1.0, (-0.5,) * 3, (1.0,) * 3, (1.0,) * 3)))
    case(rid, "CDL: negative base floors at 0", 2, TOL, [2, 1, 1, 1.0, 1.0, 1.0, 1.0, -0.6, -0.6, -0.6, 2.0, 2.0, 2.0], d, [], im(2, 1, ref(d, 1, 1.0, (1.0,) * 3, (-0.6,) * 3, (2.0,) * 3)))
    case(rid, "lift gamma gain: gamma 0 refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "lift gamma gain: negative green gamma refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 1.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "lift gamma gain: negative blue gamma refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, -1.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "lift gamma gain: zero green gamma refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "lift gamma gain: zero blue gamma refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "CDL: data not matching its size refused", 2, TOL, [3, 1, 1, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "lift gamma gain: zero red gamma refused", 2, TOL, [2, 1, 0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0], d, [], [], True)
    case(rid, "CDL accepts a zero power", 2, TOL, [2, 1, 1, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0], d, [], im(2, 1, ref(d, 1, 1.0, (1.0,) * 3, (0.0,) * 3, (0.0,) * 3)))
    case(rid, "data not matching its size refused", 2, TOL, [3, 1, 0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0], d, [], [], True)
    add_row(id=rid, name="ColorBalance", short="Color Balance", test="FamColorNodesCmp0012", kind="cmp",
            statement="The Color Balance compositor node, modelled by colornodes::ColorBalanceLgg and ColorBalanceCdl: per colour channel the lift/gamma/gain mode gives (gain (c + lift (1 - c))) ^ (1 / gamma) with the base floored at 0, and the slope/offset/power mode gives the ASC colour decision list max(c slope + offset, 0) ^ power; the result is blended from the input by the factor (c + (t - c) fac), alpha is unchanged, a gamma of 0 or below in the first mode and data that does not match its size are refused.",
            rest="the reference application's own lift, gamma and gain curves (including its colour-wheel parametrisation and its 0..2 slider ranges), the power-offset-slope wheels' reference scaling, and the input mask socket")


# ------------------------------------------------------------------ colour models 0016 / 0075
def F(x):
    return Fraction(str(x))


def ycc_matrix(kr, kb):
    kr, kb = F(kr), F(kb)
    kg = 1 - kr - kb
    one = Fraction(1)
    return [[kr, kg, kb], [-kr / (2 * (one - kb)), -kg / (2 * (one - kb)), one / 2], [one / 2, -kg / (2 * (one - kr)), -kb / (2 * (one - kr))]]


def yuv_matrix():
    y = [F(0.299), F(0.587), F(0.114)]
    u = [-F(0.492) * y[0], -F(0.492) * y[1], F(0.492) * (1 - y[2])]
    v = [F(0.877) * (1 - y[0]), -F(0.877) * y[1], -F(0.877) * y[2]]
    return [y, u, v]


def inv3(m):
    a, b, c = m[0]
    d, e, f = m[1]
    g, h, i = m[2]
    det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g)
    return [[(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det],
            [(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det],
            [(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det]]


def mv(m, v):
    return [float(sum(m[r][c] * Fraction(v[c]) for c in range(3))) for r in range(3)]


MODELS = ["rgb", "hsv", "hsl", "ycc601", "ycc709", "yuv"]
M601, M709, MYUV = ycc_matrix("0.299", "0.114"), ycc_matrix("0.2126", "0.0722"), yuv_matrix()


def sep_ref(model, px):
    r, g, b, a = px
    if model == 0:
        return [r, g, b, a]
    if model == 1:
        h, s, v = colorsys.rgb_to_hsv(r, g, b)
        return [h, s, v, a]
    if model == 2:
        h, l, s = colorsys.rgb_to_hls(r, g, b)
        return [h, s, l, a]
    if model in (3, 4):
        y, cb, cr = mv(M601 if model == 3 else M709, [r, g, b])
        return [y, cb + 0.5, cr + 0.5, a]
    return mv(MYUV, [r, g, b]) + [a]


def comb_ref(model, px):
    c0, c1, c2, a = px
    if model == 0:
        return [c0, c1, c2, a]
    if model == 1:
        return list(colorsys.hsv_to_rgb(c0 - math.floor(c0), c1, c2)) + [a]
    if model == 2:
        return list(colorsys.hls_to_rgb(c0 - math.floor(c0), c2, c1)) + [a]
    if model in (3, 4):
        return mv(inv3(M601 if model == 3 else M709), [c0, c1 - 0.5, c2 - 0.5]) + [a]
    return mv(inv3(MYUV), [c0, c1, c2]) + [a]


def gen_models(rid, is_sep, name, short, test):
    rng = Rng(116 if not is_sep else 175)
    ref = sep_ref if is_sep else comb_ref
    base = [0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.5, 1.0, 0.0, 0.0, 0.2, 0.0, 1.0, 0.0, 0.3, 0.0, 0.0, 1.0, 0.4, 0.5, 0.25, 0.75, 0.9,
            0.8, 0.6, 0.6, 1.0, 0.2, 0.7, 0.3, 0.6, 0.6, 0.6, 0.6, 0.1, 1.0, 1.0, 0.0, 0.8, 0.0, 1.0, 1.0, 0.7]
    for m in range(6):
        d = list(base) + img(rng, 4, 1)
        case(rid, "%s: primaries, secondaries, greys and four random colours" % MODELS[m], 1, 1e-12, [m], d, [], [x for k in range(len(d) // 4) for x in ref(m, d[4 * k:4 * k + 4])])
    if is_sep:
        case(rid, "HSV of a colour above 1 (v = 2)", 2, 1e-12, [1], [2.0, 1.0, 0.5, 1.0], [], sep_ref(1, [2.0, 1.0, 0.5, 1.0]))
        case(rid, "hue of red with blue above green is near 5/6, with green above blue near 1/12", 2, 1e-12, [1], [1.0, 0.0, 0.5, 1.0, 1.0, 0.5, 0.0, 1.0], [], sep_ref(1, [1.0, 0.0, 0.5, 1.0]) + sep_ref(1, [1.0, 0.5, 0.0, 1.0]))
        case(rid, "HSL of a light and of a dark colour", 2, 1e-12, [2], [0.9, 0.7, 0.8, 1.0, 0.2, 0.05, 0.1, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0], [], [x for px in ([0.9, 0.7, 0.8, 1.0], [0.2, 0.05, 0.1, 1.0], [0.0, 0.0, 0.0, 1.0], [1.0, 1.0, 1.0, 1.0]) for x in sep_ref(2, px)])
        case(rid, "greys give zero hue and saturation, black zero value", 2, 1e-12, [1], [0.3, 0.3, 0.3, 0.5, 0.0, 0.0, 0.0, 1.0], [], [0.0, 0.0, 0.3, 0.5, 0.0, 0.0, 0.0, 1.0])
        case(rid, "blue and green maxima sectors of hue", 2, 1e-12, [1], [0.2, 0.9, 0.1, 1.0, 0.1, 0.2, 0.9, 1.0, 0.9, 0.2, 0.1, 1.0], [], [x for px in ([0.2, 0.9, 0.1, 1.0], [0.1, 0.2, 0.9, 1.0], [0.9, 0.2, 0.1, 1.0]) for x in sep_ref(1, px)])
    else:
        hs = []
        for hue in (1.25, -0.25, 0.0, 1.0, 0.999, 0.5 / 6, 2.0 / 6, 4.0 / 6, 5.5 / 6):
            hs += [hue, 0.8, 0.6, 0.5]
        case(rid, "HSV hues outside [0, 1) wrap by turns and sector edges", 2, 1e-12, [1], hs, [], [x for k in range(len(hs) // 4) for x in comb_ref(1, hs[4 * k:4 * k + 4])])
        case(rid, "HSL hues outside [0, 1) wrap by turns", 2, 1e-12, [2], hs, [], [x for k in range(len(hs) // 4) for x in comb_ref(2, hs[4 * k:4 * k + 4])])
        case(rid, "HSL: zero saturation gives grey, lightness 0.9 above one half", 2, 1e-12, [2], [0.3, 0.0, 0.4, 1.0, 0.3, 0.5, 0.9, 1.0, 0.3, 0.5, 0.1, 1.0], [], [x for px in ([0.3, 0.0, 0.4, 1.0], [0.3, 0.5, 0.9, 1.0], [0.3, 0.5, 0.1, 1.0]) for x in comb_ref(2, px)])
    what = "model channels (c0, c1, c2) and alpha to the colour" if not is_sep else "colour to the model channels"
    add_row(id=rid, name=name, short=short, test=test, kind="cmp",
            statement=("The %s compositor node, modelled by colornodes::%s, converts %s, alpha passing through, in six models: RGB (identity), HSV and HSL (hue in turns, wrapping, as the standard hexagon conversions), YCbCr with the BT.601 and the BT.709 luma weights (full range, Cb and Cr offset by 0.5, from Y = Kr R + Kg G + Kb B, Cb = (B - Y) / (2 (1 - Kb)), Cr = (R - Y) / (2 (1 - Kr))) and analog YUV (U = 0.492 (B - Y), V = 0.877 (R - Y), Y of BT.601)." % (short, "SeparateColor" if is_sep else "CombineColor", what)),
            rest="the node's limited-range ITU and JPEG YCbCr variants, the colour-space handling of the reference application's scene-linear to display conversion, and the node's four separate scalar sockets")


# ------------------------------------------------------------------ CMP 0021 Crop
def gen_0021():
    rid = "D8-BLENDER-CMPNODE-0021"
    rng = Rng(121)
    w, h = 5, 4
    d = img(rng, w, h)
    def ref(x0, y0, x1, y1):
        out = []
        for y in range(y0, y1):
            for x in range(x0, x1):
                out += pix(d, w, x, y)
        return im(x1 - x0, y1 - y0, out)
    for (x0, y0, x1, y1) in ((1, 1, 4, 3), (0, 0, 5, 4), (2, 0, 3, 4), (0, 3, 5, 4), (4, 2, 5, 3), (0, 0, 1, 1)):
        case(rid, "5x4 crop [%d,%d) x [%d,%d)" % (x0, x1, y0, y1), 1, 0.0, [w, h, x0, y0, x1, y1], d, [], ref(x0, y0, x1, y1))
    for lab, r in (("negative x0", (-1, 0, 3, 3)), ("negative y0", (0, -1, 3, 3)), ("x1 beyond the width", (0, 0, 6, 3)), ("y1 beyond the height", (0, 0, 3, 5)),
                   ("empty in x (x0 == x1)", (2, 0, 2, 3)), ("empty in y (y0 == y1)", (0, 2, 3, 2)), ("reversed in x", (3, 0, 2, 3)), ("reversed in y", (0, 3, 3, 2))):
        case(rid, "refused: " + lab, 2, 0.0, [w, h] + list(r), d, [], [], True)
    case(rid, "refused: data not matching its size", 2, 0.0, [w, 3, 0, 0, 1, 1], d, [], [], True)
    add_row(id=rid, name="Crop", short="Crop", test="FamColorNodesCmp0021", kind="cmp",
            statement="The Crop compositor node (size-changing mode), modelled by colornodes::Crop: it returns the sub-rectangle [x0, x1) x [y0, y1) of the image as an image of size (x1 - x0) x (y1 - y0) with pixels copied unchanged; a rectangle that is empty, reversed, or outside the image, or data that does not match the size, is refused.",
            rest="the node's keep-size mode that blanks the outside, its relative (fractional) rectangle option and its origin convention (bottom row first) in the reference application")


# ------------------------------------------------------------------ curves 0024 / shader 0064 / shader 0030
def curve_ref(pts, x):
    xs = [q[0] for q in pts]
    ys = [q[1] for q in pts]
    if x <= xs[0]:
        return ys[0]
    if x >= xs[-1]:
        return ys[-1]
    for i in range(1, len(xs)):
        if x <= xs[i]:
            t = (x - xs[i - 1]) / (xs[i] - xs[i - 1])
            return ys[i - 1] + (ys[i] - ys[i - 1]) * t


def flat(pts):
    return [v for q in pts for v in q]


def gen_curves_rgb(rid, name, short, test, kind, seed):
    rng = Rng(seed)
    ident = [(0.0, 0.0), (1.0, 1.0)]
    sets = [([(0.0, 0.0), (0.5, 0.25), (1.0, 1.0)], ident, ident, ident),
            (ident, [(0.0, 0.1), (1.0, 0.9)], [(0.0, 0.0), (0.25, 0.5), (0.75, 0.5), (1.0, 1.0)], [(0.0, 1.0), (1.0, 0.0)]),
            ([(0.0, 0.2), (0.3, 0.1), (0.6, 0.9), (1.0, 0.8)], [(0.0, 0.0), (0.5, 0.7), (1.0, 1.0)], ident, [(0.2, 0.2), (0.4, 0.6)])]
    for si, (al, rc, gc, bc) in enumerate(sets):
        for fac in ((1.0, 0.5) if si == 0 else (1.0,)):
            d = img(rng, 3, 2, 1.2)
            want = []
            for k in range(6):
                px = d[4 * k:4 * k + 4]
                for c, cv in enumerate((rc, gc, bc)):
                    v = curve_ref(cv, curve_ref(al, px[c]))
                    want.append(px[c] + (v - px[c]) * fac)
                want.append(px[3])
            case(rid, "curve set %d, factor %g, values up to 1.2" % (si, fac), 1, TOL, [3, 2, fac, len(al), len(rc), len(gc), len(bc)], d, flat(al) + flat(rc) + flat(gc) + flat(bc), im(3, 2, want))
    d = [0.0, 0.5, 1.0, 0.7, -0.5, 0.25, 2.0, 0.3]
    al, rc, gc, bc = [(0.0, 0.1), (0.5, 0.6), (1.0, 0.4)], [(0.25, 0.3)], ident, ident
    want = []
    for k in range(2):
        px = d[4 * k:4 * k + 4]
        for c, cv in enumerate((rc, gc, bc)):
            want.append(curve_ref(cv, curve_ref(al, px[c])))
        want.append(px[3])
    case(rid, "points exactly on control points, outside the range, a single-point curve", 2, TOL, [2, 1, 1.0, 3, 1, 2, 2], d, flat(al) + flat(rc) + flat(gc) + flat(bc), im(2, 1, want))
    case(rid, "factor 0 returns the input", 2, TOL, [2, 1, 0.0, 3, 1, 2, 2], d, flat(al) + flat(rc) + flat(gc) + flat(bc), im(2, 1, d))
    case(rid, "refused: combined curve with equal x values", 2, TOL, [2, 1, 1.0, 2, 2, 2, 2], d, [0.5, 0.0, 0.5, 1.0] + flat(ident) * 3, [], True)
    case(rid, "refused: red curve with decreasing x", 2, TOL, [2, 1, 1.0, 2, 2, 2, 2], d, flat(ident) + [0.8, 0.0, 0.2, 1.0] + flat(ident) * 2, [], True)
    case(rid, "refused: empty blue curve", 2, TOL, [2, 1, 1.0, 2, 2, 2, 0], d, flat(ident) * 3, [], True)
    case(rid, "refused: data not matching its size", 2, TOL, [3, 1, 1.0, 2, 2, 2, 2], d, flat(ident) * 4, [], True)
    surface = "compositor" if kind == "cmp" else "shader"
    add_row(id=rid, name="CurvesRgb", short="RGB Curves", test=test, kind=kind,
            statement="The RGB Curves %s node, modelled by colornodes::CurvesRgb: each colour channel c becomes curveChannel(curveCombined(c)), each curve being piecewise linear through its control points (x strictly increasing, value constant beyond the first and last point, a single point giving a constant), blended from the input by the factor, alpha unchanged; a curve with no points or with x values that do not increase, and data that does not match the size, are refused." % surface,
            rest="the node's smooth (Bezier-style) curve interpolation, the extrapolation modes of the curve handles, black and white level inputs and its tone-curve modes, and the node's curve widgets saved with the node")


def gen_0030():
    rid = "D8-BLENDER-SHDNODE-0030"
    cvs = [[(0.0, 0.0), (1.0, 1.0)], [(0.0, 0.5)], [(-1.0, 2.0), (0.0, -1.0), (0.5, 0.0), (3.0, 4.0)], [(0.25, 1.0), (0.75, 3.0)]]
    qs = [-2.0, -1.0, -0.5, 0.0, 0.1, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0, 5.0]
    for ci, cv in enumerate(cvs):
        case(rid, "curve %d at %d inputs inside, on and outside its range" % (ci, len(qs)), 1, TOL, [len(cv)], qs, flat(cv), [curve_ref(cv, q) for q in qs])
    kn = [(0.0, 0.2), (1.0, 0.9)]
    case(rid, "the value at the last control point is its value exactly (bit for bit)", 2, 0.0, [2], [1.0], flat(kn), [0.9])
    case(rid, "the value at the first control point is its value exactly", 2, 0.0, [2], [0.0], flat(kn), [0.2])
    kn3 = [(0.0, 0.7), (0.5, 0.1), (1.0, 0.3)]
    case(rid, "the value at an interior control point is its y within 1e-12 (the curve is continuous there)", 2, TOL, [3], [0.5], flat(kn3), [0.1])
    case(rid, "values at the first and last control points of a three-point curve are their y exactly", 2, 0.0, [3], [0.0, 1.0], flat(kn3), [0.7, 0.3])
    case(rid, "midpoint of a segment is the mean of its ends", 2, TOL, [3], [0.5, 1.5], flat([(0.0, 10.0), (1.0, 20.0), (2.0, 0.0)]), [15.0, 10.0])
    case(rid, "refused: no points", 2, TOL, [0], qs, [], [], True)
    case(rid, "refused: equal x values", 2, TOL, [3], qs, flat([(0.0, 0.0), (1.0, 1.0), (1.0, 2.0)]), [], True)
    case(rid, "refused: decreasing x values", 2, TOL, [2], qs, flat([(1.0, 0.0), (0.5, 1.0)]), [], True)
    add_row(id=rid, name="CurveEval", short="Float Curve", test="FamColorNodesShd0030", kind="shd",
            statement="The Float Curve shader node, modelled by colornodes::CurveEval: it returns the piecewise-linear interpolation through the control points (x strictly increasing), the first value below the first point, the last value above the last point, a single point giving a constant; no points, or x values that do not strictly increase, are refused.",
            rest="the node's smooth curve interpolation and handle types, its extend-extrapolated option, its factor input and the curve widget state saved with the node")


# ------------------------------------------------------------------ CMP 0031 Dilate/Erode
def gen_0031():
    rid = "D8-BLENDER-CMPNODE-0031"
    rng = Rng(131)
    def ref(d, w, h, erode, dist):
        out = []
        for y in range(h):
            for x in range(w):
                for c in range(4):
                    vals = [d[4 * (cl(y + j, h) * w + cl(x + i, w)) + c] for j in range(-dist, dist + 1) for i in range(-dist, dist + 1)]
                    out.append(min(vals) if erode else max(vals))
        return out
    for (w, h, er, ds) in ((5, 4, 0, 1), (5, 4, 1, 1), (6, 5, 0, 2), (6, 5, 1, 2), (4, 3, 0, 4), (4, 3, 1, 3), (5, 4, 0, 0), (5, 4, 1, 0)):
        d = img(rng, w, h)
        case(rid, "%dx%d %s distance %d" % (w, h, "erode" if er else "dilate", ds), 1, 0.0, [w, h, er, ds], d, [], im(w, h, ref(d, w, h, er, ds)))
    d = [0.0] * 4 * 9
    d[4 * 4:4 * 4 + 4] = [1.0, 0.5, 0.25, 1.0]
    case(rid, "a single bright pixel in a 3x3 grows to the full image under dilate 1", 2, 0.0, [3, 3, 0, 1], d, [], im(3, 3, [1.0, 0.5, 0.25, 1.0] * 9))
    case(rid, "the same pixel disappears under erode 1", 2, 0.0, [3, 3, 1, 1], d, [], im(3, 3, [0.0] * 36))
    case(rid, "refused: negative distance", 2, 0.0, [3, 3, 0, -1], d, [], [], True)
    case(rid, "refused: data not matching its size", 2, 0.0, [3, 4, 0, 1], d, [], [], True)
    add_row(id=rid, name="DilateErode", short="Dilate/Erode", test="FamColorNodesCmp0031", kind="cmp",
            statement="The Dilate/Erode compositor node's step mode, modelled by colornodes::DilateErode: each of the four channels becomes the maximum (dilate) or minimum (erode) over the square (2d + 1) x (2d + 1) window of its pixel, edge pixels repeating beyond the image; distance 0 leaves the image unchanged and a negative distance is refused.",
            rest="the node's distance (circular), threshold and feather modes, negative distance meaning the opposite operation, and the edge falloff")


# ------------------------------------------------------------------ CMP 0037 Filter
KER = {0: ([1 / 16.0, 2 / 16.0, 1 / 16.0, 2 / 16.0, 4 / 16.0, 2 / 16.0, 1 / 16.0, 2 / 16.0, 1 / 16.0], None),
       1: ([0, -1, 0, -1, 5, -1, 0, -1, 0], None),
       2: ([-1, -1, -1, -1, 8, -1, -1, -1, -1], None),
       3: ([-1, 0, 1, -2, 0, 2, -1, 0, 1], [-1, -2, -1, 0, 0, 0, 1, 2, 1]),
       4: ([-1, 0, 1, -1, 0, 1, -1, 0, 1], [-1, -1, -1, 0, 0, 0, 1, 1, 1])}


def filter_ref(d, w, h, kind, fac):
    kx, ky = KER[kind]
    out = list(d)
    for y in range(h):
        for x in range(w):
            for c in range(3):
                gx = gy = 0.0
                for j in range(3):
                    for i in range(3):
                        v = d[4 * (cl(y + j - 1, h) * w + cl(x + i - 1, w)) + c]
                        gx += kx[3 * j + i] * v
                        if ky:
                            gy += ky[3 * j + i] * v
                t = math.sqrt(gx * gx + gy * gy) if ky else gx
                k = 4 * (y * w + x) + c
                out[k] = d[k] + (t - d[k]) * fac
    return out


def gen_0037():
    rid = "D8-BLENDER-CMPNODE-0037"
    rng = Rng(137)
    for kind, nm in enumerate(("soften", "sharpen", "laplace", "sobel", "prewitt")):
        for fac in (1.0, 0.4):
            d = img(rng, 5, 4)
            case(rid, "5x4 %s, factor %g" % (nm, fac), 1, TOL, [5, 4, kind, fac], d, [], im(5, 4, filter_ref(d, 5, 4, kind, fac)))
    ramp = []
    for x in range(5):
        ramp += [0.25 * x, 0.1 * x, 1.0, 0.8]
    case(rid, "Sobel on a horizontal ramp (all rows equal): edge columns see the repeated border", 2, TOL, [5, 3, 3, 1.0], ramp * 3, [], im(5, 3, filter_ref(ramp * 3, 5, 3, 3, 1.0)))
    case(rid, "Prewitt on the same ramp", 2, TOL, [5, 3, 4, 1.0], ramp * 3, [], im(5, 3, filter_ref(ramp * 3, 5, 3, 4, 1.0)))
    flatimg = [0.3, 0.6, 0.9, 0.5] * 12
    case(rid, "a flat image is a fixed point of soften and sharpen and zero for laplace", 2, TOL, [4, 3, 0, 1.0], flatimg, [], im(4, 3, flatimg))
    case(rid, "sharpen of a flat image", 2, TOL, [4, 3, 1, 1.0], flatimg, [], im(4, 3, flatimg))
    case(rid, "laplace of a flat image: colour 0, alpha kept", 2, TOL, [4, 3, 2, 1.0], flatimg, [], im(4, 3, [0.0, 0.0, 0.0, 0.5] * 12))
    case(rid, "factor 0 returns the input", 2, TOL, [4, 3, 3, 0.0], ramp[:16] * 3, [], im(4, 3, ramp[:16] * 3))
    case(rid, "data not matching its size refused", 2, TOL, [4, 4, 0, 1.0], flatimg, [], [], True)
    add_row(id=rid, name="Filter", short="Filter", test="FamColorNodesCmp0037", kind="cmp",
            statement="The Filter compositor node, modelled by colornodes::Filter for five kernels applied to the colour channels (alpha kept) with edge pixels repeated: soften (1 2 1 / 2 4 2 / 1 2 1 over 16), sharpen (centre 5, the four edge neighbours -1), laplace (centre 8, the eight neighbours -1), and the Sobel and Prewitt gradient magnitudes sqrt(gx^2 + gy^2) with the standard 3x3 kernels; the result is blended from the input by the factor, and data that does not match the size is refused.",
            rest="the node's shadow and Kirsch filters, its own sharpen and soften weights, its premultiplied-alpha handling and its edge handling")


# ------------------------------------------------------------------ CMP 0038 Flip
def gen_0038():
    rid = "D8-BLENDER-CMPNODE-0038"
    rng = Rng(138)
    for (w, h) in ((4, 3), (1, 5), (5, 1), (3, 3)):
        d = img(rng, w, h)
        for fx, fy in ((1, 0), (0, 1), (1, 1), (0, 0)):
            out = []
            for y in range(h):
                for x in range(w):
                    out += pix(d, w, w - 1 - x if fx else x, h - 1 - y if fy else y)
            case(rid, "%dx%d flip x=%d y=%d" % (w, h, fx, fy), 1 if (w, h) in ((4, 3), (3, 3)) else 2, 0.0, [w, h, fx, fy], d, [], im(w, h, out))
    case(rid, "refused: data not matching its size", 2, 0.0, [4, 3, 1, 0], [0.0] * 8, [], [], True)
    case(rid, "refused: zero width", 2, 0.0, [0, 3, 1, 0], [], [], [], True)
    case(rid, "refused: zero height", 2, 0.0, [3, 0, 1, 0], [], [], [], True)
    add_row(id=rid, name="Flip", short="Flip", test="FamColorNodesCmp0038", kind="cmp",
            statement="The Flip compositor node, modelled by colornodes::Flip: it mirrors the image about its vertical axis (x), its horizontal axis (y) or both, each pixel copied unchanged to the mirrored position and no flip returning the image; data that does not match the size, or a zero dimension, is refused.",
            rest="the node's behaviour on images whose bounds do not start at the origin and its handling of the reference application's bottom-row-first pixel order")


# ------------------------------------------------------------------ CMP 0039 Gamma
def gen_0039():
    rid = "D8-BLENDER-CMPNODE-0039"
    rng = Rng(139)
    for g in (0.5, 1.0, 2.0, 2.2, 0.45, 3.0):
        d = img(rng, 3, 2, 1.5)
        want = []
        for k in range(6):
            r, gg, b, a = d[4 * k:4 * k + 4]
            want += [(v ** g if v > 0 else v) for v in (r, gg, b)] + [a]
        case(rid, "3x2 random colours up to 1.5, gamma %g" % g, 1, TOL, [3, 2, g], d, [], im(3, 2, want))
    d = [0.0, -0.5, 0.25, 0.8, 1.0, 0.5, 4.0, 0.1]
    case(rid, "zero and negative channels stay as they are, alpha untouched", 2, TOL, [2, 1, 2.0], d, [], im(2, 1, [0.0, -0.5, 0.0625, 0.8, 1.0, 0.25, 16.0, 0.1]))
    case(rid, "gamma 0 turns every positive channel into 1 and keeps the others", 2, TOL, [2, 1, 0.0], d, [], im(2, 1, [0.0, -0.5, 1.0, 0.8, 1.0, 1.0, 1.0, 0.1]))
    case(rid, "refused: negative gamma", 2, TOL, [2, 1, -0.5], d, [], [], True)
    case(rid, "refused: data not matching its size", 2, TOL, [3, 1, 2.0], d, [], [], True)
    add_row(id=rid, name="Gamma", short="Gamma", test="FamColorNodesCmp0039", kind="cmp",
            statement="The Gamma compositor node, modelled by colornodes::Gamma: each colour channel c > 0 becomes c ^ gamma (gamma 0 giving 1), a channel at or below 0 stays as it is, alpha is unchanged, and a negative gamma or data that does not match the size is refused.",
            rest="the node's behaviour for negative channel values, its image-space (bounds) handling and the colour space in which the reference application applies the power")


# ------------------------------------------------------------------ CMP 0043 Hue/Saturation/Value
def gen_0043():
    rid = "D8-BLENDER-CMPNODE-0043"
    rng = Rng(143)
    def ref(d, hue, sat, val, fac):
        out = []
        for k in range(len(d) // 4):
            r, g, b, a = d[4 * k:4 * k + 4]
            h, s, v = colorsys.rgb_to_hsv(r, g, b)
            h = (h + hue) % 1.0
            s = min(max(s * sat, 0.0), 1.0)
            nr = colorsys.hsv_to_rgb(h, s, v * val)
            out += [r + (nr[0] - r) * fac, g + (nr[1] - g) * fac, b + (nr[2] - b) * fac, a]
        return out
    for (hue, sat, val, fac) in ((0.0, 1.0, 1.0, 1.0), (0.25, 1.0, 1.0, 1.0), (-0.3, 1.0, 1.0, 1.0), (1.4, 1.0, 1.0, 1.0), (0.0, 0.5, 1.0, 1.0), (0.0, 3.0, 1.0, 1.0),
                                 (0.0, 1.0, 0.6, 1.0), (0.0, 1.0, 1.7, 1.0), (0.1, 1.2, 0.9, 0.5), (0.5, 0.0, 1.0, 1.0)):
        d = img(rng, 4, 2)
        case(rid, "4x2 random colours, hue shift %g saturation %g value %g factor %g" % (hue, sat, val, fac), 1, 1e-12, [4, 2, hue, sat, val, fac], d, [], im(4, 2, ref(d, hue, sat, val, fac)))
    d = [1.0, 0.0, 0.0, 0.5, 0.5, 0.5, 0.5, 0.25, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0]
    case(rid, "hue shift of a third turns red to green; greys and black keep their value; alpha untouched", 2, 1e-12, [4, 1, 1.0 / 3.0, 1.0, 1.0, 1.0], d, [], im(4, 1, ref(d, 1.0 / 3.0, 1.0, 1.0, 1.0)))
    case(rid, "factor 0 returns the input", 2, 1e-12, [4, 1, 0.3, 2.0, 2.0, 0.0], d, [], im(4, 1, d))
    case(rid, "saturation scale 4 saturates at 1", 2, 1e-12, [4, 1, 0.0, 4.0, 1.0, 1.0], [0.8, 0.5, 0.4, 1.0] * 4, [], im(4, 1, ref([0.8, 0.5, 0.4, 1.0] * 4, 0.0, 4.0, 1.0, 1.0)))
    case(rid, "refused: data not matching its size", 2, 1e-12, [4, 2, 0.0, 1.0, 1.0, 1.0], d, [], [], True)
    add_row(id=rid, name="HueSaturationValue", short="Hue/Saturation/Value", test="FamColorNodesCmp0043", kind="cmp",
            statement="The Hue/Saturation/Value compositor node, modelled by colornodes::HueSaturationValue: each colour is converted to HSV, the hue is shifted by the given turns and wrapped, the saturation is multiplied and clamped to [0, 1], the value is multiplied, and the result is blended from the input by the factor; alpha is unchanged and data that does not match the size is refused.",
            rest="the node's own hue-centred slider convention (0.5 meaning no shift), its handling of negative and above-one channels, the colour space used for the HSV conversion and the input mask")


# ------------------------------------------------------------------ CMP 0049 Invert
def gen_0049():
    rid = "D8-BLENDER-CMPNODE-0049"
    rng = Rng(149)
    for (rgb, al, fac) in ((1, 0, 1.0), (0, 1, 1.0), (1, 1, 1.0), (0, 0, 1.0), (1, 0, 0.5), (1, 1, 0.25), (1, 0, 0.0), (1, 0, 1.5)):
        d = img(rng, 3, 2, 1.2)
        want = []
        for k in range(6):
            px = d[4 * k:4 * k + 4]
            for c in range(4):
                if (rgb if c < 3 else al):
                    want.append(px[c] + (1 - 2 * px[c]) * fac)
                else:
                    want.append(px[c])
        case(rid, "3x2 random colours, rgb %d alpha %d factor %g" % (rgb, al, fac), 1 if fac in (1.0, 0.5, 0.25) else 2, TOL, [3, 2, rgb, al, fac], d, [], im(3, 2, want))
    case(rid, "an inverted image inverted again is the original", 2, TOL, [2, 1, 1, 1, 1.0], [1.0, 0.75, 0.0, 0.25, 0.5, 0.5, 0.5, 0.5], [], im(2, 1, [0.0, 0.25, 1.0, 0.75, 0.5, 0.5, 0.5, 0.5]))
    case(rid, "refused: data not matching its size", 2, TOL, [3, 1, 1, 1, 1.0], [0.0] * 8, [], [], True)
    add_row(id=rid, name="InvertColor", short="Invert Color", test="FamColorNodesCmp0049", kind="cmp",
            statement="The Invert Color compositor node, modelled by colornodes::InvertColor: each selected group (colour channels, alpha) becomes c + (1 - 2c) fac, i.e. 1 - c at factor 1 and unchanged at factor 0, unselected groups are unchanged, and data that does not match the size is refused.",
            rest="the node's mask socket, its clamping of out-of-range values and the colour space in which the reference application inverts")


# ------------------------------------------------------------------ CMP 0062 Normalize
def gen_0062():
    rid = "D8-BLENDER-CMPNODE-0062"
    rng = Rng(162)
    for n in (2, 5, 9):
        v = [rng.r(-2, 6) for _ in range(n)]
        mn, mx = min(v), max(v)
        case(rid, "%d random values in [-2, 6]" % n, 1, TOL, [], v, [], [(x - mn) / (mx - mn) for x in v])
    case(rid, "0 to 10 maps to 0 to 1", 2, TOL, [], [0.0, 2.5, 5.0, 10.0], [], [0.0, 0.25, 0.5, 1.0])
    case(rid, "negative range [-3, -1]", 2, TOL, [], [-3.0, -2.0, -1.0], [], [0.0, 0.5, 1.0])
    case(rid, "all values equal give all zeros", 2, TOL, [], [4.0, 4.0, 4.0], [], [0.0, 0.0, 0.0])
    case(rid, "single value gives zero", 2, TOL, [], [7.5], [], [0.0])
    case(rid, "empty stays empty", 2, TOL, [], [], [], [])
    case(rid, "values already in 0..1 are stretched", 2, TOL, [], [0.25, 0.5, 0.75], [], [0.0, 0.5, 1.0])
    add_row(id=rid, name="NormalizeValues", short="Normalize", test="FamColorNodesCmp0062", kind="cmp",
            statement="The Normalize compositor node, modelled by colornodes::NormalizeValues on a list of values: each v becomes (v - min) / (max - min) over the list, a list whose values are all equal gives all zeros, and an empty list stays empty.",
            rest="the node's per-pixel handling of multi-channel colour images, of images with non-finite values and of the value range of an input socket in the reference application")


# ------------------------------------------------------------------ CMP 0066 Posterize
def gen_0066():
    rid = "D8-BLENDER-CMPNODE-0066"
    rng = Rng(166)
    def ref(d, s):
        out = []
        for k in range(len(d) // 4):
            px = d[4 * k:4 * k + 4]
            out += [math.floor(min(max(v, 0.0), 1.0) * s) / s for v in px[:3]] + [px[3]]
        return out
    for s in (2, 3, 4, 8, 16, 255, 1024):
        d = img(rng, 4, 2)
        case(rid, "4x2 random colours, %d steps" % s, 1, TOL, [4, 2, s], d, [], im(4, 2, ref(d, s)))
    d = [0.0, 0.249, 0.25, 0.7, 0.5, 0.75, 1.0, 0.3, -0.5, 1.5, 0.999, 0.1]
    case(rid, "4 steps at the bin edges 0, 0.25, 0.5, 0.75, 1 and out-of-range values", 2, TOL, [3, 1, 4], d, [], im(3, 1, ref(d, 4)))
    case(rid, "refused: 1 step", 2, TOL, [3, 1, 1], d, [], [], True)
    case(rid, "refused: 0 steps", 2, TOL, [3, 1, 0], d, [], [], True)
    case(rid, "refused: 1025 steps", 2, TOL, [3, 1, 1025], d, [], [], True)
    case(rid, "refused: data not matching its size", 2, TOL, [4, 1, 4], d, [], [], True)
    add_row(id=rid, name="Posterize", short="Posterize", test="FamColorNodesCmp0066", kind="cmp",
            statement="The Posterize compositor node, modelled by colornodes::Posterize: each colour channel is clamped to [0, 1] and becomes floor(c steps) / steps, alpha unchanged; steps outside 2..1024 and data that does not match the size are refused.",
            rest="the node's rounding rule at bin boundaries in the reference application, its handling of out-of-range channels and its steps socket range")


# ------------------------------------------------------------------ CMP 0067 Alpha Convert
def gen_0067():
    rid = "D8-BLENDER-CMPNODE-0067"
    rng = Rng(167)
    for pre in (1, 0):
        d = img(rng, 3, 2, 1.0, [1.0, 0.5, 0.25, 0.8, 1.0, 0.1])
        want = []
        for k in range(6):
            r, g, b, a = d[4 * k:4 * k + 4]
            want += [r * a, g * a, b * a, a] if pre else [r / a, g / a, b / a, a]
        case(rid, "3x2 random colours, %s" % ("premultiply" if pre else "unpremultiply"), 1, TOL, [3, 2, pre], d, [], im(3, 2, want))
    d = [0.6, 0.4, 0.2, 0.0, 0.6, 0.4, 0.2, 1e-9, 0.9, 0.9, 0.9, 1.0]
    case(rid, "unpremultiply: alpha 0 gives colour 0, a tiny alpha divides, alpha 1 unchanged", 2, TOL, [3, 1, 0], d, [], im(3, 1, [0.0, 0.0, 0.0, 0.0, 0.6 / 1e-9, 0.4 / 1e-9, 0.2 / 1e-9, 1e-9, 0.9, 0.9, 0.9, 1.0]))
    case(rid, "premultiply: alpha 0 gives colour 0, alpha 1 unchanged", 2, TOL, [3, 1, 1], d, [], im(3, 1, [0.0, 0.0, 0.0, 0.0, 6e-10, 4e-10, 2e-10, 1e-9, 0.9, 0.9, 0.9, 1.0]))
    case(rid, "unpremultiply of a colour at alpha 0.5 doubles the colour", 2, TOL, [1, 1, 0], [0.3, 0.2, 0.1, 0.5], [], im(1, 1, [0.6, 0.4, 0.2, 0.5]))
    case(rid, "refused: data not matching its size", 2, TOL, [3, 2, 1], d, [], [], True)
    add_row(id=rid, name="AlphaConvert", short="Alpha Convert", test="FamColorNodesCmp0067", kind="cmp",
            statement="The Alpha Convert compositor node, modelled by colornodes::AlphaConvert: premultiply multiplies each colour channel by the pixel alpha, unpremultiply divides it by the alpha (colour 0 where alpha is 0), alpha itself is unchanged, and data that does not match the size is refused.",
            rest="the node's handling of alpha above one or below zero and the interaction with the reference application's image alpha-mode flags")


# ------------------------------------------------------------------ CMP 0069 RGB to BW
def gen_0069():
    rid = "D8-BLENDER-CMPNODE-0069"
    rng = Rng(169)
    d = img(rng, 4, 2, 1.5)
    want = []
    for k in range(8):
        r, g, b, a = d[4 * k:4 * k + 4]
        y = 0.2126 * r + 0.7152 * g + 0.0722 * b
        want += [y, y, y, a]
    case(rid, "4x2 random colours up to 1.5", 1, TOL, [4, 2], d, [], im(4, 2, want))
    case(rid, "primaries give the BT.709 weights, white gives 1, alpha kept", 1, TOL, [5, 1], [1, 0, 0, 0.1, 0, 1, 0, 0.2, 0, 0, 1, 0.3, 1, 1, 1, 0.4, 0, 0, 0, 0.5], [],
         im(5, 1, [0.2126] * 3 + [0.1] + [0.7152] * 3 + [0.2] + [0.0722] * 3 + [0.3] + [1.0] * 3 + [0.4] + [0.0] * 3 + [0.5]))
    case(rid, "negative channels are weighted like any other (no clamping)", 2, TOL, [1, 1], [-1.0, 0.5, 2.0, 1.0], [], im(1, 1, [-0.2126 + 0.3576 + 0.1444] * 3 + [1.0]))
    case(rid, "refused: data not matching its size", 2, TOL, [2, 2], d[:12], [], [], True)
    add_row(id=rid, name="RgbToBw", short="RGB to BW", test="FamColorNodesCmp0069", kind="cmp",
            statement="The RGB to BW compositor node, modelled by colornodes::RgbToBw: the three colour channels all become 0.2126 R + 0.7152 G + 0.0722 B (the BT.709 luma of linear RGB) with no clamping, alpha is unchanged and data that does not match the size is refused.",
            rest="the luminance weights the reference application takes from its configured scene-linear colour space, and the node's single-value output socket")


# ------------------------------------------------------------------ CMP 0077 Set Alpha
def gen_0077():
    rid = "D8-BLENDER-CMPNODE-0077"
    rng = Rng(177)
    for rep in (1, 0):
        d = img(rng, 3, 2)
        al = [rng.r(0, 1) for _ in range(6)]
        want = []
        for k in range(6):
            r, g, b, a = d[4 * k:4 * k + 4]
            want += [r, g, b, al[k] if rep else a * al[k]]
        case(rid, "3x2 random colours and alphas, %s" % ("replace" if rep else "apply (multiply)"), 1, TOL, [3, 2, rep], d, al, im(3, 2, want))
    d = [0.1, 0.2, 0.3, 0.5, 0.4, 0.5, 0.6, 1.0]
    case(rid, "replace with alpha above 1 and below 0 is kept as given", 2, TOL, [2, 1, 1], d, [2.0, -0.5], im(2, 1, [0.1, 0.2, 0.3, 2.0, 0.4, 0.5, 0.6, -0.5]))
    case(rid, "apply with 0 and 1", 2, TOL, [2, 1, 0], d, [0.0, 1.0], im(2, 1, [0.1, 0.2, 0.3, 0.0, 0.4, 0.5, 0.6, 1.0]))
    case(rid, "refused: one alpha value too few", 2, TOL, [2, 1, 1], d, [0.5], [], True)
    case(rid, "refused: one alpha value too many", 2, TOL, [2, 1, 1], d, [0.5, 0.5, 0.5], [], True)
    case(rid, "refused: data not matching its size", 2, TOL, [3, 1, 1], d, [0.5, 0.5, 0.5], [], True)
    case(rid, "refused: data not matching its size even when the alpha count fits the data", 2, TOL, [3, 1, 1], d, [0.5, 0.5], [], True)
    add_row(id=rid, name="SetAlpha", short="Set Alpha", test="FamColorNodesCmp0077", kind="cmp",
            statement="The Set Alpha compositor node, modelled by colornodes::SetAlpha with one alpha value per pixel: replace mode sets the pixel alpha to that value, apply mode multiplies the pixel alpha by it, the colour channels never change, and an alpha list that does not hold one value per pixel (or data that does not match the size) is refused.",
            rest="the node's alpha socket given as an image or as a single value, its scalar-to-image broadcasting and the premultiplied-colour handling of the reference application")


# ------------------------------------------------------------------ CMP 0084 Tonemap
def gen_0084():
    rid = "D8-BLENDER-CMPNODE-0084"
    rng = Rng(184)
    def ref(d, key, lwhite):
        n = len(d) // 4
        lw = [0.2126 * d[4 * k] + 0.7152 * d[4 * k + 1] + 0.0722 * d[4 * k + 2] for k in range(n)]
        lbar = math.exp(sum(math.log(1e-6 + max(v, 0.0)) for v in lw) / n)  # log-average luminance
        out = []
        for k in range(n):
            lm = key / lbar * max(lw[k], 0.0)
            ld = lm * (1.0 + lm / (lwhite * lwhite)) / (1.0 + lm)
            s = ld / lw[k] if lw[k] > 0 else key / lbar  # Ld / Lw
            out += [d[4 * k] * s, d[4 * k + 1] * s, d[4 * k + 2] * s, d[4 * k + 3]]
        return out
    for (key, lwh) in ((0.18, 1e9), (0.18, 4.0), (0.5, 2.0), (1.0, 10.0), (0.09, 1.5), (0.18, 0.5)):
        d = img(rng, 3, 3, 4.0)
        case(rid, "3x3 random HDR colours up to 4, key %g, white point %g" % (key, lwh), 1, 1e-11, [3, 3, key, lwh], d, [], im(3, 3, ref(d, key, lwh)))
    d = [0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.5, 0.18, 0.18, 0.18, 1.0, 10.0, 5.0, 2.0, 0.2]
    case(rid, "a black pixel stays black and counts as log(1e-6) in the average", 2, 1e-11, [4, 1, 0.18, 4.0], d, [], im(4, 1, ref(d, 0.18, 4.0)))
    d1 = [0.18, 0.18, 0.18, 1.0] * 3
    case(rid, "a uniform image of luminance 0.18 at key 0.18 maps to Lm = 0.18 (close to the white point it tends to 1)", 2, 1e-11, [3, 1, 0.18, 1e9], d1, [], im(3, 1, ref(d1, 0.18, 1e9)))
    dn = [-0.5, -0.2, -0.1, 0.7, -5e-7, 0.0, 0.0, 1.0, 0.5, 0.5, 0.5, 1.0, 2.0, 1.0, 0.3, 0.4]
    case(rid, "negative luminance counts as 0 in the log-average and in Lm (colour scaled by key / Lbar)", 2, 1e-11, [4, 1, 0.18, 4.0], dn, [], im(4, 1, ref(dn, 0.18, 4.0)))
    case(rid, "refused: key 0", 2, 1e-11, [4, 1, 0.0, 4.0], d, [], [], True)
    case(rid, "refused: negative key", 2, 1e-11, [4, 1, -0.1, 4.0], d, [], [], True)
    case(rid, "refused: white point 0", 2, 1e-11, [4, 1, 0.18, 0.0], d, [], [], True)
    case(rid, "refused: negative white point", 2, 1e-11, [4, 1, 0.18, -2.0], d, [], [], True)
    case(rid, "refused: data not matching its size", 2, 1e-11, [5, 1, 0.18, 4.0], d, [], [], True)
    add_row(id=rid, name="TonemapReinhard", short="Tonemap", test="FamColorNodesCmp0084", kind="cmp",
            statement="The Tonemap compositor node's Reinhard mode, modelled by colornodes::TonemapReinhard as the published global operator of Reinhard et al. (2002): with luminance Lw (BT.709 weights), log-average Lbar = exp(mean(ln(1e-6 + Lw))), Lm = key Lw / Lbar and Ld = Lm (1 + Lm / Lwhite^2) / (1 + Lm), a luminance below 0 counting as 0 in Lbar and in Lm, every colour channel is multiplied by Ld / Lw (key / Lbar where Lw is 0 or below), alpha unchanged; a key or white point of 0 or below, and data that does not match the size, are refused.",
            rest="the node's R/D photoreceptor mode, its adaptation, contrast and intensity sliders, its colour-correction and light-adaptation inputs and its per-image luminance handling in the reference application")


# ------------------------------------------------------------------ CMP 0087 Translate
def gen_0087():
    rid = "D8-BLENDER-CMPNODE-0087"
    rng = Rng(187)
    w, h = 4, 3
    d = img(rng, w, h)
    def ref(dx, dy, wx, wy):
        out = []
        for y in range(h):
            for x in range(w):
                sx, sy = x - dx, y - dy
                if wx:
                    sx %= w
                if wy:
                    sy %= h
                out += pix(d, w, sx, sy) if (0 <= sx < w and 0 <= sy < h) else [0.0] * 4
        return out
    for (dx, dy, wx, wy) in ((1, 0, 0, 0), (0, 1, 0, 0), (-2, 1, 0, 0), (2, -1, 0, 0), (1, 1, 1, 0), (-1, 2, 0, 1), (3, -2, 1, 1), (5, 7, 1, 1), (-9, -4, 1, 1), (0, 0, 0, 0), (4, 0, 0, 0), (-4, 3, 0, 0), (1, 1, 1, 1), (2, 1, 1, 0)):
        case(rid, "4x3 shift (%d,%d) wrap x=%d y=%d" % (dx, dy, wx, wy), 1 if (dx, dy) not in ((0, 0), (4, 0), (-4, 3)) else 2, 0.0, [w, h, dx, dy, wx, wy], d, [], im(w, h, ref(dx, dy, wx, wy)))
    case(rid, "refused: data not matching its size", 2, 0.0, [w, 4, 1, 1, 0, 0], d, [], [], True)
    add_row(id=rid, name="Translate", short="Translate", test="FamColorNodesCmp0087", kind="cmp",
            statement="The Translate compositor node (integer offsets), modelled by colornodes::Translate: the output pixel (x, y) is the input pixel (x - dx, y - dy); an axis flagged to wrap takes the source coordinate modulo the size (negative shifts and shifts beyond the size included), an axis not wrapped fills with transparent black where the source lies outside the image; data that does not match the size is refused.",
            rest="the node's fractional (subpixel) offsets with resampling, its relative-offset mode, its bounds-extending behaviour and its origin and y direction in the reference application")


# ------------------------------------------------------------------ SHD 0050 Mix (Legacy)
def blend_ref(mode, a, b):
    if mode == 0:
        return b
    if mode == 1:
        return a + b
    if mode == 2:
        return a * b
    if mode == 3:
        return 1 - (1 - a) * (1 - b)
    if mode == 4:
        return 2 * a * b if a <= 0.5 else 1 - 2 * (1 - a) * (1 - b)
    if mode == 5:
        return a - b
    if mode == 6:
        return a / b if b != 0 else 0.0
    if mode == 7:
        return abs(a - b)
    if mode == 8:
        return min(a, b)
    if mode == 9:
        return max(a, b)
    if mode == 10:
        if a == 0:
            return 0.0
        return 1.0 if b >= 1 else min(1.0, a / (1 - b))
    if mode == 11:
        if a >= 1:
            return 1.0
        return 0.0 if b <= 0 else 1 - min(1.0, (1 - a) / b)
    if mode == 12:
        if b <= 0.5:
            return a - (1 - 2 * b) * a * (1 - a)
        dd = ((16 * a - 12) * a + 4) * a if a <= 0.25 else math.sqrt(a)
        return a + (2 * b - 1) * (dd - a)
    return a + 2 * b - 1


MIXNAMES = ["mix", "add", "multiply", "screen", "overlay", "subtract", "divide", "difference", "darken", "lighten", "dodge", "burn", "soft light", "linear light"]


def mix_ref(mode, fac, a, b, clamp):
    k = min(max(fac, 0.0), 1.0)
    out = []
    for c in range(3):
        v = a[c] + (blend_ref(mode, a[c], b[c]) - a[c]) * k
        out.append(min(max(v, 0.0), 1.0) if clamp else v)
    return out + [a[3]]


def gen_0050():
    rid = "D8-BLENDER-SHDNODE-0050"
    rng = Rng(250)
    for mode in range(14):
        for (fac, clamp) in ((1.0, 0), (0.6, 0), (1.0, 1)):
            for _ in range(2):
                a = [rng.r(0.0, 1.0) for _ in range(3)] + [rng.r(0.1, 1.0)]
                b = [rng.r(0.0, 1.0) for _ in range(3)] + [rng.r(0.1, 1.0)]
                case(rid, "%s, factor %g, clamp %d" % (MIXNAMES[mode], fac, clamp), 1, TOL, [mode, fac, clamp], a, b, mix_ref(mode, fac, a, b, clamp))
    # edge channels on every mode: 0, 0.25, 0.5 (overlay and soft-light switch points), 1, 1.5, -0.5
    vals = [0.0, 0.25, 0.5, 1.0, 1.5, -0.5, 0.75, 2.0]
    for mode in range(14):
        a = [vals[(mode + i) % 8] for i in range(3)] + [0.4]
        b = [vals[(mode * 3 + 2 * i + 1) % 8] for i in range(3)] + [0.9]
        case(rid, "%s on edge channel values" % MIXNAMES[mode], 2, TOL, [mode, 1.0, 0], a, b, mix_ref(mode, 1.0, a, b, 0))
    for mode in (6, 10, 11):
        for (a, b) in (([0.0, 0.5, 1.0, 1.0], [0.0, 0.0, 0.0, 1.0]), ([0.0, 0.5, 1.0, 1.0], [1.0, 1.0, 1.0, 1.0]), ([0.5, 0.5, 0.5, 1.0], [0.0, 1.0, 0.5, 1.0])):
            case(rid, "%s with 0 and 1 operands" % MIXNAMES[mode], 2, TOL, [mode, 1.0, 0], a, b, mix_ref(mode, 1.0, a, b, 0))
    for mode, a, b in ((1 - 1 + 4, [0.5, 0.5, 0.5, 1.0], [0.1, 0.2, 0.3, 1.0]), (10, [0.8, 0.9, 0.7, 1.0], [0.5, 0.2, 0.6, 1.0]), (10, [-0.5, -0.5, -0.5, 1.0], [1.0, 1.0, 1.0, 1.0]),
                       (11, [0.2, 0.1, 0.3, 1.0], [0.5, 0.4, 0.45, 1.0]), (11, [0.5, 0.5, 0.5, 1.0], [0.0, 0.0, 0.0, 1.0]), (6, [0.5, 0.5, 0.5, 1.0], [0.0, 0.5, 0.25, 1.0]),
                       (12, [0.5, 0.25, 0.3, 1.0], [0.5, 0.5, 0.5, 1.0]), (12, [0.25, 0.3, 0.5, 1.0], [0.9, 0.2, 0.3, 1.0])):
        case(rid, "%s: operands at the formula's switch points or beyond its saturation" % MIXNAMES[mode], 2, TOL, [mode, 1.0, 0], a, b, mix_ref(mode, 1.0, a, b, 0))
    case(rid, "colour burn with b = -0 (a < 1) gives 0, as for b = +0", 2, TOL, [11, 1.0, 0], [0.5, 0.25, 0.75, 1.0], [-0.0, -0.0, -0.0, 1.0], mix_ref(11, 1.0, [0.5, 0.25, 0.75, 1.0], [-0.0, -0.0, -0.0, 1.0], 0))
    case(rid, "colour dodge with a = -0 gives 0", 2, TOL, [10, 1.0, 0], [-0.0, -0.0, -0.0, 1.0], [0.5, 0.25, 0.75, 1.0], mix_ref(10, 1.0, [-0.0, -0.0, -0.0, 1.0], [0.5, 0.25, 0.75, 1.0], 0))
    a, b = [0.2, 0.4, 0.6, 0.3], [0.8, 0.6, 0.4, 0.7]
    case(rid, "factor above 1 clamps to 1", 2, TOL, [0, 2.5, 0], a, b, mix_ref(0, 1.0, a, b, 0))
    case(rid, "factor below 0 clamps to 0", 2, TOL, [0, -2.5, 0], a, b, a[:3] + [0.3])
    case(rid, "factor 0 keeps the first colour whatever the mode", 2, TOL, [1, 0.0, 0], a, b, a)
    case(rid, "clamp limits each channel to [0, 1]", 2, TOL, [1, 1.0, 1], [0.9, 0.2, 0.5, 1.0], [0.9, -0.5, 0.5, 1.0], [1.0, 0.0, 1.0, 1.0])
    add_row(id=rid, name="MixLegacy", short="Mix (Legacy)", test="FamColorNodesShd0050", kind="shd",
            statement="The Mix (Legacy) shader node, modelled by colornodes::MixLegacy with first colour a and second colour b: per colour channel the result is a + (blend(a, b) - a) fac with fac clamped to [0, 1], optionally clamped to [0, 1], alpha taken from a, where blend is mix (b), add, multiply, screen, overlay (2ab for a <= 0.5, else 1 - 2(1 - a)(1 - b)), subtract, divide (0 where b = 0), difference, darken, lighten, colour dodge (0 where a = 0, 1 where b >= 1, else min(1, a / (1 - b))), colour burn (1 where a >= 1, 0 where b <= 0, else 1 - min(1, (1 - a) / b)) with those saturation values also applied to operands outside [0, 1], soft light (the W3C formula) and linear light (a + 2b - 1).",
            rest="the hue, saturation, value and colour blend modes, the reference application's own overlay, dodge, burn, soft light, divide and linear light formulas, its alpha result and its use-alpha option")


# ------------------------------------------------------------------ SHD 0073 Squeeze Value
def gen_0073():
    rid = "D8-BLENDER-SHDNODE-0073"
    vs = [-3.0, -1.0, -0.25, 0.0, 0.1, 0.5, 1.0, 2.5, 6.0]
    for (wd, ce) in ((1.0, 0.0), (2.0, 0.5), (0.5, 1.0), (4.0, -1.0), (10.0, 0.3)):
        case(rid, "width %g center %g at nine inputs" % (wd, ce), 1, TOL, [wd, ce], vs, [], [1.0 / (1.0 + math.exp(-(v - ce) * wd)) for v in vs])
    case(rid, "at the centre the result is exactly one half whatever the width", 2, TOL, [7.0, 0.5], [0.5], [], [0.5])
    case(rid, "width 0 gives one half everywhere", 2, TOL, [0.0, 0.0], vs, [], [0.5] * len(vs))
    case(rid, "negative width mirrors the curve", 2, TOL, [-2.0, 0.0], vs, [], [1.0 / (1.0 + math.exp(-(v - 0.0) * -2.0)) for v in vs])
    case(rid, "symmetry: f(c + d) + f(c - d) = 1", 2, TOL, [3.0, 1.0], [1.5, 0.5], [], [1.0 / (1.0 + math.exp(-1.5)), 1.0 / (1.0 + math.exp(1.5))])
    add_row(id=rid, name="SqueezeValue", short="Squeeze Value (Legacy)", test="FamColorNodesShd0073", kind="shd",
            statement="The Squeeze Value (Legacy) shader node, modelled by colornodes::SqueezeValue: the result is the logistic function 1 / (1 + exp(-(v - center) width)), equal to one half at the centre, a width of 0 giving one half everywhere and a negative width mirroring the curve.",
            rest="the reference application's exact constant for the exponential base (a rounded e), its input socket defaults and the node's behaviour for vector inputs")


# ------------------------------------------------------------------ SHD 0054 Normal Map
def nmap_ref(c, n, t, sign, strength):
    def nrm(v):
        l = math.sqrt(sum(q * q for q in v))
        return [q / l for q in v]
    n, t = nrm(n), nrm(t)
    bt = [sign * (n[1] * t[2] - n[2] * t[1]), sign * (n[2] * t[0] - n[0] * t[2]), sign * (n[0] * t[1] - n[1] * t[0])]
    m = [2 * c[0] - 1, 2 * c[1] - 1, 2 * c[2] - 1]
    d = [m[0] * t[i] + m[1] * bt[i] + m[2] * n[i] for i in range(3)]
    r = [n[i] + (d[i] - n[i]) * strength for i in range(3)]
    return nrm(r)


def gen_0054():
    rid = "D8-BLENDER-SHDNODE-0054"
    rng = Rng(254)
    for (n, t, s, st) in (([0, 0, 1], [1, 0, 0], 1.0, 1.0), ([0, 0, 1], [1, 0, 0], -1.0, 1.0), ([0, 1, 0], [0, 0, 1], 1.0, 1.0), ([1, 2, 2], [2, 1, -2], 1.0, 1.0),
                          ([0, 0, 2], [3, 0, 0], 1.0, 0.5), ([0.3, -0.4, 0.5], [0.6, 0.2, -0.1], -1.0, 2.0), ([0, 0, 1], [0, 1, 0], 1.0, 0.0)):
        for _ in range(3):
            c = [rng.r(0, 1) for _ in range(3)]
            case(rid, "normal %s tangent %s sign %g strength %g" % (n, t, s, st), 1, 1e-12, [s, st], c, n + t, nmap_ref(c, n, t, s, st))
    case(rid, "the flat colour (0.5, 0.5, 1) returns the normal at any strength", 2, 1e-12, [1.0, 1.0], [0.5, 0.5, 1.0], [0, 0, 3, 5, 0, 0], [0.0, 0.0, 1.0])
    case(rid, "colour (1, 0.5, 0.5) tilts the +z normal toward the tangent +x", 2, 1e-12, [1.0, 1.0], [1.0, 0.5, 0.5], [0, 0, 1, 1, 0, 0], [1.0, 0.0, 0.0])
    case(rid, "the sign flips the bitangent", 2, 1e-12, [-1.0, 1.0], [0.5, 1.0, 0.5], [0, 0, 1, 1, 0, 0], [0.0, -1.0, 0.0])
    case(rid, "strength 0 returns the (normalised) normal", 2, 1e-12, [1.0, 0.0], [0.9, 0.1, 0.5], [0, 0, 4, 1, 0, 0], [0.0, 0.0, 1.0])
    case(rid, "refused: negative strength", 2, 1e-12, [1.0, -0.5], [0.5, 0.5, 1.0], [0, 0, 1, 1, 0, 0], [], True)
    case(rid, "refused: zero normal", 2, 1e-12, [1.0, 1.0], [0.5, 0.5, 1.0], [0, 0, 0, 1, 0, 0], [], True)
    case(rid, "refused: zero tangent", 2, 1e-12, [1.0, 1.0], [0.5, 0.5, 1.0], [0, 0, 1, 0, 0, 0], [], True)
    case(rid, "refused: the perturbed normal cancels to zero", 2, 1e-12, [1.0, 0.5], [0.5, 0.5, 0.0], [0, 0, 1, 1, 0, 0], [], True)
    add_row(id=rid, name="NormalMap", short="Normal Map", test="FamColorNodesShd0054", kind="shd",
            statement="The Normal Map shader node in tangent space, modelled by colornodes::NormalMap: with unit N and T (the inputs are normalised), bitangent B = sign (N x T) and m = 2 colour - 1, the shading normal is normalise(N + (m.x T + m.y B + m.z N - N) strength); the flat colour (0.5, 0.5, 1) returns N, and a negative strength, a zero normal or tangent, or a result of zero length is refused.",
            rest="the node's object-space, world-space and other coordinate spaces, UV-map tangent generation, the reference application's own strength curve and sign handling")


# ------------------------------------------------------------------ SHD 0077 Checker
def gen_0077c():
    rid = "D8-BLENDER-SHDNODE-0077"
    c1, c2 = [0.8, 0.1, 0.1, 1.0], [0.1, 0.2, 0.9, 0.5]
    pts = [(0.5, 0.5, 0.5), (1.5, 0.5, 0.5), (1.5, 1.5, 0.5), (1.5, 1.5, 1.5), (-0.5, 0.5, 0.5), (-0.5, -0.5, 0.5), (-1.5, -2.5, -3.5), (2.25, 3.75, -0.25), (0.999, 0.0, 0.0), (1.0, 0.0, 0.0), (-0.001, 0.0, 0.0), (0.0, 0.0, 0.0)]
    for sc in (1.0, 2.0, 0.5, 3.7):
        for p in pts:
            par = sum(int(math.floor(v * sc)) for v in p)
            case(rid, "point %s scale %g" % (p, sc), 1 if sc in (1.0, 2.0) else 2, 0.0, [sc], list(p), c1 + c2, c1 if par % 2 == 0 else c2)
    case(rid, "scale 0 puts every point in the even cell", 2, 0.0, [0.0], [5.5, -3.5, 2.0], c1 + c2, c1)
    case(rid, "negative scale mirrors the cells", 2, 0.0, [-1.0], [0.5, 0.5, 0.5], c1 + c2, c2)
    case(rid, "exactly on a cell wall belongs to the upper cell (floor)", 2, 0.0, [1.0], [1.0, 1.0, 1.0], c1 + c2, c2)
    add_row(id=rid, name="CheckerColor", short="Checker Texture", test="FamColorNodesShd0077", kind="shd",
            statement="The Checker Texture shader node, modelled by colornodes::CheckerColor: with cell index floor(p scale) per axis, the result is the first colour when the sum of the three cell indices is even and the second colour when it is odd (negative indices included, a point on a cell wall belonging to the cell above it, scale 0 giving the first colour everywhere).",
            rest="the node's generated, object and camera coordinate inputs and its mapping, the factor output, and the reference application's own cell-parity convention and wall tolerance")


GENS = [gen_0001, gen_0004, gen_0005,
        lambda: gen_mask("D8-BLENDER-CMPNODE-0008", False, "BoxMask", "Box Mask", "FamColorNodesCmp0008"), gen_0009, gen_0012,
        lambda: gen_models("D8-BLENDER-CMPNODE-0016", False, "CombineColor", "Combine Color", "FamColorNodesCmp0016"), gen_0021,
        lambda: gen_curves_rgb("D8-BLENDER-CMPNODE-0024", "CurvesRgb", "RGB Curves", "FamColorNodesCmp0024", "cmp", 124), gen_0031,
        lambda: gen_mask("D8-BLENDER-CMPNODE-0035", True, "EllipseMask", "Ellipse Mask", "FamColorNodesCmp0035"), gen_0037, gen_0038, gen_0039, gen_0043, gen_0049,
        gen_0062, gen_0066, gen_0067, gen_0069,
        lambda: gen_models("D8-BLENDER-CMPNODE-0075", True, "SeparateColor", "Separate Color", "FamColorNodesCmp0075"), gen_0077, gen_0084, gen_0087,
        gen_0030, gen_0050,
        lambda: gen_curves_rgb("D8-BLENDER-SHDNODE-0064", "CurvesRgb", "RGB Curves", "FamColorNodesShd0064", "shd", 264), gen_0073, gen_0054, gen_0077c]


def fnum(v):
    s = repr(float(v))
    if float(v) == 0.0 and math.copysign(1.0, float(v)) < 0:
        return "-0.0"
    return s[:-2] if s.endswith(".0") else s


def vec(v):
    return "{" + ",".join(fnum(x) for x in v) + "}"


def clause_texts(r):
    return [{"id": "c1", "text": "the value cases of the table (random inputs of several sizes and parameter values) equal the result of the stated formula within the stated tolerance, every number of every case compared"},
            {"id": "c2", "text": "the edge cases of the table (thresholds, clamps, degenerate inputs, identities) equal the formula, and each invalid input of the table is refused with std::invalid_argument and no result"}]


def build():
    for g in GENS:
        g()
    order = [r["id"] for r in ROWS]
    assert len(set(order)) == len(order) == 30, len(order)
    data = ["// GENERATED by tools/xo/family_harness/gen_colornodes.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (public definitions of each node), not from the C++ under test.", "#pragma once",
            '#include "../fam_colornodes_types.h"', "", "namespace famcn {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_colornodes.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_colornodes_data.h through fam_colornodes_support.h.",
             '#include "data/fam_colornodes_data.h"', '#include "fam_colornodes_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for n, r in enumerate(ROWS):
        rid = r["id"]
        cs = CASES[rid]
        var = "k" + rid.split("-")[-1] + ("c" if "CMP" in rid else "s")
        r["var"] = var
        data.append("static const std::vector<Case> %s = {" % var)
        for i, c in enumerate(cs):
            data.append('    {"%s", %d, %s, %s, %s, %s, %s, %s}%s' % (c["label"].replace("\\", "\\\\").replace('"', '\\"'), c["group"], fnum(c["tol"]) if c["tol"] else "0",
                                                                     vec(c["p"]), vec(c["a"]), vec(c["b"]), vec(c["want"]), "true" if c["refuse"] else "false", "," if i + 1 < len(cs) else ""))
        data.append("};")
        data.append("")
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        tests.append("  const std::vector<famcn::Case>& cases = famcn::%s;" % var)
        tests.append("  // clause: %s c1" % rid)
        runner = "Run" + r["test"][len("FamColorNodes"):]
        tests.append('  famcn::CheckGroup("%s", cases, famcn::%s, 1);' % (rid, runner))
        tests.append("  // clause: %s c2" % rid)
        tests.append('  famcn::CheckGroup("%s", cases, famcn::%s, 2);' % (rid, runner))
        tests.append("}")
        tests.append("")
        ng1 = sum(1 for c in cs if c["group"] == 1)
        ng2 = sum(1 for c in cs if c["group"] == 2)
        nref = sum(1 for c in cs if c["refuse"])
        assert ng1 >= 1 and ng2 >= 1, rid
        corpus = "%d value cases and %d edge cases (%d of them invalid inputs that must be refused) generated by tools/xo/family_harness/gen_colornodes.py from the stated formula in pure Python; deterministic LCG inputs" % (ng1, ng2, nref)
        rows_json.append({"id": rid, "test": "extra::" + r["test"], "op": "colornodes::" + r["name"], "split_id": "D8-BLENDER-SPLITB-%d" % (4301 + n), "statement": r["statement"],
                          "corpus": corpus, "tolerance": {"class": "TOLERANCE" if max(c["tol"] for c in cs) > 0 else "EXACT", "threshold": ("%s absolute on every compared number" % fnum(max(c["tol"] for c in cs))) if max(c["tol"] for c in cs) > 0 else "numbers equal"},
                          "notes": "P1 colornodes 2026-12-24: statement narrowed to the formula the table pins (own implementation colornodes::%s); equality with the reference application's output is kept in the open remainder row %s." % (r["name"], "D8-BLENDER-SPLITB-%d" % (4301 + n)),
                          "rest": r["rest"], "kind": r["kind"], "clauses": clause_texts(r)})
    data.append("}  // namespace famcn")
    return "\n".join(data) + "\n", "\n".join(tests) + "\n", json.dumps(rows_json, indent=1, ensure_ascii=False) + "\n"


def main():
    d, t, j = build()
    outs = ((OUT_DATA, d), (OUT_TESTS, t), (OUT_ROWS, j))
    if "--check" in sys.argv:
        bad = [p for p, s in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != s]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("colornodes tables identical")
        return
    for p, s in outs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(s)
    print("rows %d, cases %d" % (len(ROWS), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
