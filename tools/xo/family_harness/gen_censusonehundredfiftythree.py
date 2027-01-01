#!/usr/bin/env python3
"""Oracle generator of the census153 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfiftythree_data.h, dino8-kernel/tests/extra/fam_censusonehundredfiftythree_tests.cpp and
tools/xo/family_harness/censusonehundredfiftythree_rows.json. `--check` fails when a committed output differs.

Every expected value is computed here with no call into the repository: byte arithmetic with struct, colorsys for lightness and saturation, exact
fractions for colour interpolation, mesh volume and centroid and point-segment distance, decimal half-up rounding, plain text slicing, math.dist for
distances. The specification (names, ranges, messages) is this table's own choice and is no statement about any other program.
"""
import colorsys
import decimal
import json
import math
import os
import struct
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INF = float("inf")
NAN = float("nan")
NS = "fam_censusonehundredfiftythree"
PFX = "FamCensusOneHundredFiftyThree"
DATE = "2027-01-01"
SPLIT_BASE = 704
P64 = 2.0 ** 64
WRAP = [P64 + 1, P64 + 2.0 ** 32, P64 + 2.0 ** 63, 2.0 ** 63 + 1, 2.0 ** 65 + 1]  # 2^64+lo, 2^64+mid, 2^64+hi, 2^63+1, 2^65+1 as the nearest doubles


def d(v):
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    if v == INF:
        return "std::numeric_limits<double>::infinity()"
    if v == -INF:
        return "(-std::numeric_limits<double>::infinity())"
    return repr(float(v))


def dl(xs):
    return "{" + ", ".join(d(x) for x in xs) + "}"


def q(s):
    out = ""
    for ch in (s if isinstance(s, bytes) else s.encode("utf-8")):
        if 32 <= ch < 127 and chr(ch) not in '"\\?':
            out += chr(ch)
        else:
            out += "\\%03o" % ch
    return '"' + out + '"'


def show(v):
    """the text the implementation uses for a number in a message: %.15g when it reads back equal, else %.17g"""
    s = "%.15g" % v
    if v == v and abs(v) != INF and float(s) == v:
        return s
    if v != v or abs(v) == INF:
        return s
    return "%.17g" % v


class Row:
    def __init__(self, rid, program, key, test, fn, name, clauses, tol_class, tol_threshold, rest, statement, kind="num"):
        self.rid, self.program, self.key, self.test, self.fn, self.name = rid, program, key, test, fn, name
        self.clauses, self.tol_class, self.tol_threshold, self.rest, self.statement, self.kind = clauses, tol_class, tol_threshold, rest, statement, kind
        self.cases = []

    def add(self, clause, label, inp, want=None, err="", tol=0.0):
        assert clause in [c for c, _ in self.clauses], (self.rid, clause)
        assert (want is None) == bool(err), (self.rid, label)
        self.cases.append((clause, label, list(inp), err, list(want or []), tol))

    def text(self, clause, label, a, b, n1, n2, want_text=b"", want_num=0.0, err=""):
        assert clause in [c for c, _ in self.clauses], (self.rid, clause)
        self.cases.append((clause, label, a, b, n1, n2, err, want_text, want_num))

    def count(self, clause):
        return sum(1 for c in self.cases if c[0] == clause)


ROWS = []


def rel(vals, r=1e-12, floor=1e-12):
    m = max([abs(v) for v in vals if v == v and abs(v) != INF] + [0.0])
    return max(floor, r * m)


def cnt_msg(what, want, got):
    return "%s needs %d numbers, got %d" % (what, want, got)


def fin_msg(what, v):
    return "%s must be finite numbers, got %s" % (what, show(v))


def whole_msg(what, lo, hi, v):
    if v != v or abs(v) == INF or v != math.floor(v):
        return "%s must be a whole number, got %s" % (what, show(v))
    return "%s must be %s to %s, got %s" % (what, show(float(lo)), show(float(hi)), show(v))


ONE_TOL = ("TOLERANCE", "values within an absolute 1e-12 or a relative 1e-12 of the value; messages equal exactly")
EXACT = ("EXACT", "values equal exactly; messages equal exactly")
MORE = "the reference application's own definition and naming of it, equality of its results with the reference application's, its ports, list and tree handling, and its result type"

# ================================================================ axes
for rid, key, test, fn, nm, vec, ax in [("D8-REVIT-CENSUS-1668", "xaxis", "VectorXAxis", "XAxis", "Vector.XAxis", [1.0, 0.0, 0.0], "x"),
                                       ("D8-REVIT-CENSUS-1669", "yaxis", "VectorYAxis", "YAxis", "Vector.YAxis", [0.0, 1.0, 0.0], "y"),
                                       ("D8-REVIT-CENSUS-1670", "zaxis", "VectorZAxis", "ZAxis", "Vector.ZAxis", [0.0, 0.0, 1.0], "z")]:
    r = Row(rid, "revit", key, test, fn, nm,
            [("c1", "the result is the three numbers of the unit vector along the world %s axis, one 1 and two 0" % ax),
             ("c2", "the function takes no input: any input number, finite or not, is refused with a message that names how many numbers were given, and a pre-filled result is left unchanged")],
            EXACT[0], EXACT[1], MORE,
            "Dino 8 provides %s as the unit vector along the world %s axis, the three numbers %s; the function takes no input and any input number is refused with a message that names how many numbers were given, leaving the result unchanged." % (nm, ax, ", ".join("%g" % x for x in vec)))
    r.add("c1", "no input", [], vec)
    r.add("c2", "one number", [1.0], err=cnt_msg("an axis vector", 0, 1))
    r.add("c2", "three numbers", [1.0, 2.0, 3.0], err=cnt_msg("an axis vector", 0, 3))
    r.add("c2", "a not-a-number", [NAN], err=cnt_msg("an axis vector", 0, 1))
    ROWS.append(r)

# ================================================================ subtract
r = Row("D8-REVIT-CENSUS-1672", "revit", "subtract", "VectorSubtract", "VectorSubtract", "Vector.Subtract",
        [("c1", "the result is the first vector minus the second, component by component"),
         ("c2", "the order matters (a-b is the negative of b-a), subtracting a vector from itself gives zeros and subtracting zeros changes nothing"),
         ("c3", "other than six numbers, or any number not finite, is refused with a message naming the count or the first offending number")],
        ONE_TOL[0], ONE_TOL[1], MORE,
        "Dino 8 provides Vector.Subtract as the component-wise difference of two vectors of three numbers: six numbers in (the first vector, then the second), three out, first minus second; a count other than six or a number that is not finite is refused with a message naming the count or the first offending number and the result is left unchanged.")
for a, b in [([5.0, 7.0, 9.0], [1.0, 2.0, 3.0]), ([0.5, -0.25, 100.0], [0.125, 0.75, -4.0]), ([1e10, -1e10, 3.0], [1e-5, 2.0, 1e10]), ([-3.0, -4.0, -5.0], [-3.0, 4.0, 5.0])]:
    r.add("c1", "%s minus %s" % (a, b), a + b, [x - y for x, y in zip(a, b)], tol=rel([x - y for x, y in zip(a, b)]))
r.add("c2", "reversed order", [1.0, 2.0, 3.0, 5.0, 7.0, 9.0], [-4.0, -5.0, -6.0])
r.add("c2", "itself", [2.5, -3.5, 4.5, 2.5, -3.5, 4.5], [0.0, 0.0, 0.0])
r.add("c2", "zero vector", [2.5, -3.5, 4.5, 0.0, 0.0, 0.0], [2.5, -3.5, 4.5])
for n in (0, 3, 5, 7):
    r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a vector difference", 6, n))
r.add("c3", "infinite first number", [INF, 0.0, 0.0, 0.0, 0.0, 0.0], err=fin_msg("a vector", INF))
r.add("c3", "not a number in the last place", [0.0, 0.0, 0.0, 0.0, 0.0, NAN], err=fin_msg("a vector", NAN))
r.add("c3", "negative infinity in the middle", [0.0, 0.0, 0.0, -INF, 0.0, 0.0], err=fin_msg("a vector", -INF))
ROWS.append(r)

# ================================================================ planes
NORMALS = {"xy": ([1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]), "xz": ([1.0, 0.0, 0.0], [0.0, 0.0, 1.0], [0.0, -1.0, 0.0]), "yz": ([0.0, 1.0, 0.0], [0.0, 0.0, 1.0], [1.0, 0.0, 0.0])}
for rid, key, fn, nm, pl in [("D8-REVIT-CENSUS-1685", "planexy", "PlaneXY", "Plane.XY", "xy"), ("D8-REVIT-CENSUS-1686", "planexz", "PlaneXZ", "Plane.XZ", "xz"), ("D8-REVIT-CENSUS-1687", "planeyz", "PlaneYZ", "Plane.YZ", "yz")]:
    xa, ya, nn = NORMALS[pl]
    r = Row(rid, "revit", key, "World" + fn, fn, nm,
            [("c1", "with no input the result is the twelve numbers origin (0,0,0), x axis %s, y axis %s, normal %s" % (xa, ya, nn)),
             ("c2", "an origin of three numbers moves the plane: the origin is the given point and the axes and normal do not change"),
             ("c3", "an input of any other count than 0 or 3, or an origin with a number that is not finite, is refused with a message naming the count or the offending number")],
            EXACT[0], EXACT[1], MORE,
            "Dino 8 provides %s as the world plane of the %s axes, given as twelve numbers: origin, x axis, y axis, normal, where the x axis is %s, the y axis is %s and the normal is the cross product of the x axis and the y axis, %s; with no input the origin is (0,0,0) and with three numbers it is that point; another count or a number that is not finite is refused with a message naming the count or the number and the result is left unchanged." % (
                nm, pl, tuple(int(v) for v in xa), tuple(int(v) for v in ya), tuple(int(v) for v in nn)))
    r.add("c1", "default origin", [], [0.0, 0.0, 0.0] + xa + ya + nn)
    for o in ([1.0, 2.0, 3.0], [-5.5, 0.0, 1e6]):
        r.add("c2", "origin %s" % o, o, o + xa + ya + nn)
    for n in (1, 2, 4, 6):
        r.add("c3", "%d numbers" % n, [1.0] * n, err="a plane origin needs 3 numbers, got %d" % n)
    r.add("c3", "infinite origin", [0.0, INF, 0.0], err=fin_msg("the origin", INF))
    r.add("c3", "not a number first number of the origin", [NAN, 0.0, 0.0], err=fin_msg("the origin", NAN))
    r.add("c3", "not a number origin", [0.0, 0.0, NAN], err=fin_msg("the origin", NAN))
    ROWS.append(r)

# ================================================================ bounding box
for rid, key, fn, nm, hi in [("D8-REVIT-CENSUS-1696", "bboxmin", "BoundingBoxMin", "BoundingBox.MinPoint", False), ("D8-REVIT-CENSUS-1697", "bboxmax", "BoundingBoxMax", "BoundingBox.MaxPoint", True)]:
    word = "highest" if hi else "lowest"
    r = Row(rid, "revit", key, "Box" + ("Max" if hi else "Min") + "Point", fn, nm,
            [("c1", "the result is the %s corner of the axis-aligned box of the points: for each of x, y and z the %s value over all points" % (word, "largest" if hi else "smallest")),
             ("c2", "a single point is its own box, and the result does not depend on the order of the points or on which point supplies each coordinate"),
             ("c3", "a list of no numbers, a length that is not a multiple of 3, or a number that is not finite is refused with a message naming the count or the number")],
            EXACT[0], EXACT[1], MORE,
            "Dino 8 provides %s as the %s corner of the axis-aligned bounding box of a list of points (3 numbers per point, at least one point): the %s x, y and z over all the points; an empty list, a count that is not a multiple of three or a number that is not finite is refused with a message naming the count or the number and the result is left unchanged." % (nm, word, "largest" if hi else "smallest"))
    f = max if hi else min
    pts = [[1.0, 5.0, -2.0], [4.0, -1.0, 0.5], [-3.0, 2.0, 9.0], [0.0, 0.0, 0.0]]
    flat = [v for p in pts for v in p]
    r.add("c1", "four points", flat, [f(p[i] for p in pts) for i in range(3)])
    pts2 = [[-1.5, -1.5, -1.5], [-1.5, -1.5, -1.5]]
    r.add("c1", "equal points", [v for p in pts2 for v in p], [-1.5] * 3)
    r.add("c1", "large and small", [1e9, -1e9, 1e-9, -1e9, 1e9, -1e-9], [f(1e9, -1e9), f(-1e9, 1e9), f(1e-9, -1e-9)])
    r.add("c2", "single point", [7.0, -8.0, 9.0], [7.0, -8.0, 9.0])
    r.add("c2", "reordered points", [v for p in reversed(pts) for v in p], [f(p[i] for p in pts) for i in range(3)])
    r.add("c2", "each coordinate from another point", [1.0, 9.0, 5.0, 9.0, 5.0, 1.0, 5.0, 1.0, 9.0], [f(1.0, 9.0, 5.0), f(9.0, 5.0, 1.0), f(5.0, 1.0, 9.0)])
    r.add("c3", "empty", [], err="a point list needs 3 numbers per point and at least one point, got 0 numbers")
    for n in (1, 2, 4, 5, 7):
        r.add("c3", "%d numbers" % n, [1.0] * n, err="a point list needs 3 numbers per point and at least one point, got %d numbers" % n)
    r.add("c3", "infinite in the second point", [0.0, 0.0, 0.0, 0.0, INF, 0.0], err=fin_msg("a point", INF))
    r.add("c3", "not a number in the first point", [NAN, 0.0, 0.0], err=fin_msg("a point", NAN))
    r.add("c3", "infinite last number", [0.0, 0.0, 0.0, 1.0, 1.0, INF], err=fin_msg("a point", INF))
    ROWS.append(r)

# ================================================================ colours
def argb(a, rr, g, b):
    return float(struct.unpack(">I", bytes([a, rr, g, b]))[0])


COLS = [(255, 0, 0, 0), (0, 0, 0, 0), (255, 255, 255, 255), (128, 255, 0, 0), (1, 2, 3, 4), (200, 10, 200, 90), (17, 254, 255, 128), (255, 37, 99, 200), (64, 0, 128, 0), (255, 7, 7, 7), (9, 250, 251, 252)]
BADCOL = [(-1.0, "-1"), (4294967296.0, "one past the largest"), (4294967297.0, "one more"), (1.5, "fraction"), (-0.5, "negative fraction"), (INF, "infinite"), (-INF, "negative infinite"), (NAN, "not a number"), (1e30, "huge")] + [(w, "wrap-around candidate %g" % w) for w in WRAP] + [(4294967295.5, "largest plus half")]
COLMSG = lambda v: ("the colour must be a whole number, got %s" % show(v)) if (v != v or abs(v) == INF or v != math.floor(v)) else ("the colour must be 0 to 4294967295, got %s" % show(v))


def color_row(rid, key, fn, nm, clauses, statement, fnout, tolc, cname):
    r = Row(rid, "revit", key, cname, fn, nm, clauses, tolc[0], tolc[1], MORE + "; the colour model of the reference application is not claimed" if False else MORE, statement)
    for c in COLS:
        r.add("c1", "colour %s" % (c,), [argb(*c)], fnout(c), tol=1e-12 if tolc[0] == "TOLERANCE" else 0.0)
    return r


CH = [("D8-REVIT-CENSUS-1724", "alpha", "ColorAlpha", "Color.Alpha", 0, "alpha (the top byte)"), ("D8-REVIT-CENSUS-1725", "red", "ColorRed", "Color.Red", 1, "red (the second byte)"),
      ("D8-REVIT-CENSUS-1726", "green", "ColorGreen", "Color.Green", 2, "green (the third byte)"), ("D8-REVIT-CENSUS-1727", "blue", "ColorBlue", "Color.Blue", 3, "blue (the lowest byte)")]
for rid, key, fn, nm, idx, what in CH:
    cl = [("c1", "a colour is one whole number from 0 to 4294967295 whose four bytes from the top are alpha, red, green and blue, and the result is its %s byte as a number from 0 to 255" % what),
          ("c2", "the bytes 0 and 255 in that place, the other bytes being any value, and the smallest and largest colour give the exact byte, so no other byte leaks into the result"),
          ("c3", "a number that is not whole, not finite, below 0 or above 4294967295 (including values that would wrap around in 32 or 64 bits) is refused with a message naming the value, and a count other than one number is refused; the result is left unchanged")]
    r = Row(rid, "revit", key, "Color" + fn[5:], fn, nm, cl, EXACT[0], EXACT[1], MORE + "; colour management and gamma",
            "Dino 8 provides %s as the %s of a colour given as one whole number 0 to 4294967295 whose four bytes from the top are alpha, red, green and blue: the result is that byte as a number 0 to 255; a number that is not whole, not finite, below 0 or above 4294967295, or a count other than one number, is refused with a message naming the value or the count and the result is left unchanged." % (nm, what))
    for c in COLS:
        r.add("c1", "colour %s" % (c,), [argb(*c)], [float(c[idx])])
    for v in (0, 255):
        for other in (0, 255, 77):
            c = [other] * 4
            c[idx] = v
            r.add("c2", "byte %d among %d" % (v, other), [argb(*c)], [float(v)])
    r.add("c2", "smallest colour", [0.0], [0.0])
    r.add("c2", "largest colour", [4294967295.0], [255.0])
    r.add("c2", "a colour past 2^31", [2147483648.0 + 5], [float([128, 0, 0, 5][idx])])
    for v, lab in BADCOL:
        r.add("c3", lab, [v], err=COLMSG(v))
    for n in (0, 2):
        r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a colour", 1, n))
    ROWS.append(r)


def hsl(c):
    h, l, s = colorsys.rgb_to_hls(c[1] / 255.0, c[2] / 255.0, c[3] / 255.0)
    return l, s


for rid, key, fn, nm, pick, what, test in [("D8-REVIT-CENSUS-1728", "brightness", "ColorBrightness", "Color.Brightness", 0, "lightness, (largest channel + smallest channel) / 2 over 255 (the HSL lightness, 0 for black and 1 for white)", "ColorBrightness"),
                                           ("D8-REVIT-CENSUS-1729", "saturation", "ColorSaturation", "Color.Saturation", 1, "HSL saturation: 0 for a grey, otherwise (largest - smallest) over 255 - |largest + smallest - 255|", "ColorSaturation")]:
    cl = [("c1", "the result is the %s, for the red, green and blue bytes of the colour and ignoring alpha" % what),
          ("c2", "alpha does not change the result, greys, black and white, pure primaries and the smallest step between two channels give the exact value"),
          ("c3", "a number that is not whole, not finite, below 0 or above 4294967295 (including wrap-around values) is refused with a message naming the value, and a count other than one number is refused; the result is left unchanged")]
    r = Row(rid, "revit", key, test, fn, nm, cl, ONE_TOL[0], ONE_TOL[1], MORE + "; other colour models",
            "Dino 8 provides %s of a colour given as one whole number 0 to 4294967295 (bytes from the top alpha, red, green, blue) as the %s; alpha is ignored; a number that is not whole, not finite, below 0 or above 4294967295, or a count other than one number, is refused with a message naming the value or the count and the result is left unchanged." % (nm, what))
    for c in COLS:
        r.add("c1", "colour %s" % (c,), [argb(*c)], [hsl(c)[pick]], tol=1e-12)
    for c in [(0, 40, 80, 120), (255, 40, 80, 120), (13, 40, 80, 120)]:
        r.add("c2", "alpha %d" % c[0], [argb(*c)], [hsl(c)[pick]], tol=1e-12)
    for c in [(255, 0, 0, 0), (255, 255, 255, 255), (255, 100, 100, 100), (255, 255, 0, 0), (255, 0, 255, 0), (255, 0, 0, 255), (255, 255, 254, 254), (255, 254, 255, 255), (255, 1, 0, 0), (255, 255, 255, 0), (255, 255, 1, 1), (255, 254, 0, 0), (255, 200, 54, 54), (255, 128, 127, 127), (255, 128, 128, 127)]:
        r.add("c2", "special %s" % (c,), [argb(*c)], [hsl(c)[pick]], tol=1e-12)
    for v, lab in BADCOL:
        r.add("c3", lab, [v], err=COLMSG(v))
    for n in (0, 2):
        r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a colour", 1, n))
    ROWS.append(r)

r = Row("D8-REVIT-CENSUS-1731", "revit", "components", "ColorComponents", "ColorComponents", "Color.Components",
        [("c1", "the result is the four numbers alpha, red, green, blue, each a byte 0 to 255, in that order"),
         ("c2", "the four numbers rebuilt as alpha*2^24 + red*2^16 + green*2^8 + blue give the colour back, including the smallest and largest colour"),
         ("c3", "a number that is not whole, not finite, below 0 or above 4294967295 (including wrap-around values) is refused with a message naming the value, and a count other than one number is refused; the result is left unchanged")],
        EXACT[0], EXACT[1], MORE,
        "Dino 8 provides Color.Components of a colour given as one whole number 0 to 4294967295 as the four bytes from the top in the order alpha, red, green, blue, each a number 0 to 255; a number that is not whole, not finite, below 0 or above 4294967295, or a count other than one number, is refused with a message naming the value or the count and the result is left unchanged.")
for c in COLS:
    r.add("c1", "colour %s" % (c,), [argb(*c)], [float(x) for x in c])
for v in (0.0, 4294967295.0, 2147483647.0, 2147483648.0, 16777216.0, 16777215.0, 65536.0, 256.0, 255.0):
    b = struct.pack(">I", int(v))
    r.add("c2", "colour %d" % int(v), [v], [float(x) for x in b])
for v, lab in BADCOL:
    r.add("c3", lab, [v], err=COLMSG(v))
for n in (0, 2):
    r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a colour", 1, n))
ROWS.append(r)

# ================================================================ colour range
def range_at(t, stops):
    t = Fraction(t)
    ps = [Fraction(p) for p, _ in stops]
    t = min(max(t, ps[0]), ps[-1])
    k = max(i for i in range(len(stops) - 1) if ps[i] <= t) if t < ps[-1] else len(stops) - 2
    u = (t - ps[k]) / (ps[k + 1] - ps[k])
    out = []
    for i in range(4):
        a = struct.pack(">I", int(stops[k][1]))[i]
        b = struct.pack(">I", int(stops[k + 1][1]))[i]
        x = a + (b - a) * u
        frac = x - math.floor(x)
        assert abs(frac - Fraction(1, 2)) > Fraction(1, 10 ** 9) or frac == Fraction(1, 2), (t, stops)
        out.append(math.floor(x + Fraction(1, 2)))
    return float(struct.unpack(">I", bytes(out))[0])


def rng(t, stops):
    flat = [t, float(len(stops))]
    for p, c in stops:
        flat += [p, c]
    return flat


BK, WH, RD, BL = argb(255, 0, 0, 0), argb(255, 255, 255, 255), argb(255, 255, 0, 0), argb(255, 0, 0, 255)
r = Row("D8-REVIT-CENSUS-1733", "revit", "colorrange", "ColorRangeAtParameter", "ColorAtParameter", "ColorRange.GetColorAtParameter",
        [("c1", "between two stops every channel (alpha, red, green, blue) is the straight-line blend of the two stop channels at the fraction (t - p0) / (p1 - p0), rounded to the nearest whole number with halves upward, and the result is one colour number"),
         ("c2", "at a stop parameter the result is exactly that stop's colour, a parameter below the first stop or above the last gives the first or last colour, and with more than two stops the blend uses the pair of stops that encloses the parameter"),
         ("c3", "a stop count that is not whole or outside 2 to 32, a number count that does not fit the stops, a parameter not finite, stop parameters outside 0 to 1 or not strictly increasing, or a stop colour that is not a whole number 0 to 4294967295 is refused with a message naming the value; the result is left unchanged")],
        ONE_TOL[0], "results equal exactly (whole colour numbers); messages equal exactly", MORE + "; its own interpolation space and rounding",
        "Dino 8 provides ColorRange.GetColorAtParameter as the sampling of a colour range of 2 to 32 stops (a parameter from 0 to 1, strictly increasing, and a colour number 0 to 4294967295 each): the parameter t is first clamped into the range of the first to the last stop, then every channel of alpha, red, green and blue is the straight-line blend between the two stops that enclose t, rounded to the nearest whole number with halves upward, and the result is one colour number; a parameter that is not finite, a stop count that is not whole or outside 2 to 32, a number count that does not fit, stop parameters outside 0 to 1 or not strictly increasing, or a colour that is not a whole number 0 to 4294967295 is refused with a message naming the value and the result is left unchanged.")
S2 = [(0.0, BK), (1.0, WH)]
for t in (0.5, 0.25, 0.75, 0.125, 0.2, 0.6, 0.8, 0.05):
    r.add("c1", "black to white at %g" % t, rng(t, S2), [range_at(t, S2)])
S2b = [(0.0, argb(0, 200, 100, 50)), (1.0, argb(255, 10, 250, 0))]
for t in (0.2, 0.4, 0.6, 0.8, 0.5):
    r.add("c1", "two colours at %g" % t, rng(t, S2b), [range_at(t, S2b)])
S2c = [(0.25, RD), (0.75, BL)]
for t in (0.5, 0.375, 0.625, 0.35):
    r.add("c1", "inner stops at %g" % t, rng(t, S2c), [range_at(t, S2c)])
r.add("c1", "half step rounds up", rng(0.5, [(0.0, argb(0, 0, 0, 0)), (1.0, argb(255, 1, 3, 255))]), [range_at(0.5, [(0.0, argb(0, 0, 0, 0)), (1.0, argb(255, 1, 3, 255))])])
S3 = [(0.0, RD), (0.5, argb(255, 0, 255, 0)), (1.0, BL)]
for t in (0.25, 0.75, 0.5, 0.1, 0.6, 0.9):
    r.add("c2" if t in (0.5,) else "c1", "three stops at %g" % t, rng(t, S3), [range_at(t, S3)])
for t in (0.0, 1.0):
    r.add("c2", "at the end stop %g" % t, rng(t, S3), [S3[0][1] if t == 0 else S3[2][1]])
r.add("c2", "below the first stop", rng(-3.0, S2c), [RD])
r.add("c2", "below the first stop but inside the range", rng(0.1, S2c), [RD])
r.add("c2", "above the last stop", rng(7.5, S2c), [BL])
r.add("c2", "above the last stop but inside the range", rng(0.9, S2c), [BL])
r.add("c2", "at the middle stop of three", rng(0.5, S3), [argb(255, 0, 255, 0)])
S4 = [(0.0, BK), (0.2, RD), (0.4, BL), (1.0, WH)]
for t in (0.05, 0.35, 0.55, 0.2, 0.4, 0.999):
    r.add("c2", "four stops at %g" % t, rng(t, S4), [range_at(t, S4)])
r.add("c3", "parameter infinite", rng(INF, S2), err="the parameter must be a finite number, got inf")
r.add("c3", "parameter not a number", rng(NAN, S2), err="the parameter must be a finite number, got nan")
r.add("c3", "no numbers", [], err=cnt_msg("a colour range sample", 2, 0))
r.add("c3", "one number", [0.5], err=cnt_msg("a colour range sample", 2, 1))
for v in [1.0, 33.0, 2.5, -2.0, NAN, INF] + WRAP:
    r.add("c3", "stop count %g" % v, [0.5, v, 0.0, BK, 1.0, WH], err=whole_msg("the stop count", 2, 32, v))
r.add("c3", "number count too short", [0.5, 2.0, 0.0, BK, 1.0], err="a range of 2 stops needs 6 numbers, got 5")
r.add("c3", "number count too long", [0.5, 2.0, 0.0, BK, 1.0, WH, 0.0], err="a range of 2 stops needs 6 numbers, got 7")
r.add("c3", "thirty-two stops accepted", rng(0.5, [(i / 31.0, BK) for i in range(32)]), [BK])
r.add("c3", "thirty-three stops", [0.5, 33.0] + [0.0] * 66, err=whole_msg("the stop count", 2, 32, 33.0))
for p, lab in ((-0.5, "below 0"), (1.5, "above 1"), (INF, "infinite"), (NAN, "not a number")):
    r.add("c3", "stop parameter %s" % lab, [0.5, 2.0, p, BK, 1.0, WH], err="stop parameter 0 must be 0 to 1, got %s" % show(p))
r.add("c3", "last stop parameter above 1", [0.5, 2.0, 0.0, BK, 1.000001, WH], err="stop parameter 1 must be 0 to 1, got %s" % show(1.000001))
r.add("c3", "stop parameter exactly 1 accepted", [0.5, 2.0, 0.0, BK, 1.0, WH], [range_at(0.5, S2)])
r.add("c3", "stop parameter exactly 0 accepted", [0.0, 2.0, 0.0, BK, 1.0, WH], [BK])
r.add("c3", "stops equal", [0.5, 2.0, 0.5, BK, 0.5, WH], err="stop parameters must increase, got 0.5 after 0.5")
r.add("c3", "stops decreasing", [0.5, 3.0, 0.0, BK, 0.8, WH, 0.4, RD], err="stop parameters must increase, got 0.4 after 0.8")
for v, lab in ((-1.0, "negative"), (4294967296.0, "past the largest"), (1.5, "fraction"), (INF, "infinite"), (NAN, "not a number")) + tuple((w, "wrap-around %g" % w) for w in WRAP):
    r.add("c3", "stop colour %s" % lab, [0.5, 2.0, 0.0, BK, 1.0, v], err=(("a stop colour must be a whole number, got %s" % show(v)) if (v != v or abs(v) == INF or v != math.floor(v)) else ("a stop colour must be 0 to 4294967295, got %s" % show(v))))
r.add("c3", "largest stop colour accepted", [0.0, 2.0, 0.0, 4294967295.0, 1.0, 4294967295.0], [4294967295.0])
r.add("c3", "bad parameter named before bad count", [INF, 1.0], err="the parameter must be a finite number, got inf")
ROWS.append(r)

# ================================================================ solids
def cube(o, s):
    x0, y0, z0 = o
    vs = [[x0 + s[0] * (i & 1), y0 + s[1] * ((i >> 1) & 1), z0 + s[2] * ((i >> 2) & 1)] for i in range(8)]
    quads = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    tris = []
    for a, b, c, dd in quads:
        tris += [(a, b, c), (a, c, dd)]
    return vs, tris


def signed6(vs, tris):
    t = Fraction(0)
    for a, b, c in tris:
        p, qq, rr = [[Fraction(x) for x in vs[i]] for i in (a, b, c)]
        t += p[0] * (qq[1] * rr[2] - qq[2] * rr[1]) - p[1] * (qq[0] * rr[2] - qq[2] * rr[0]) + p[2] * (qq[0] * rr[1] - qq[1] * rr[0])
    return t


def outward(vs, tris):
    return [t if signed6(vs, [t]) is not None else t for t in tris]


def orient(vs, tris):
    """flip whole solid so its signed volume is positive"""
    return tris if signed6(vs, tris) > 0 else [(a, c, b) for a, b, c in tris]


def inward(tris):
    return [(a, c, b) for a, b, c in tris]


def pack(vs, tris):
    return [float(len(vs)), float(len(tris))] + [float(x) for v in vs for x in v] + [float(i) for t in tris for i in t]


def vol_cent(vs, tris):
    v6 = Fraction(0)
    c = [Fraction(0)] * 3
    for a, b, cc in tris:
        p, qq, rr = [[Fraction(x) for x in vs[i]] for i in (a, b, cc)]
        det = p[0] * (qq[1] * rr[2] - qq[2] * rr[1]) - p[1] * (qq[0] * rr[2] - qq[2] * rr[0]) + p[2] * (qq[0] * rr[1] - qq[1] * rr[0])
        v6 += det
        for k in range(3):
            c[k] += det * (p[k] + qq[k] + rr[k])
    vol = abs(v6) / 6
    cen = None if v6 == 0 else [float(c[k] / v6 / 4) for k in range(3)]
    return float(vol), cen


TET = ([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]], [(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)])
OCT = ([[1.0, 0.0, 0.0], [-1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, -1.0, 0.0], [0.0, 0.0, 1.0], [0.0, 0.0, -1.0]],
       [(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)])
PRISM = ([[0.0, 0.0, 0.0], [2.0, 0.0, 0.0], [0.0, 3.0, 0.0], [0.0, 0.0, 5.0], [2.0, 0.0, 5.0], [0.0, 3.0, 5.0]],
         [(0, 2, 1), (3, 4, 5), (0, 1, 4), (0, 4, 3), (1, 2, 5), (1, 5, 4), (2, 0, 3), (2, 3, 5)])
FLAT = ([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [1.0, 1.0, 0.0], [0.0, 1.0, 0.0]], [(0, 1, 2), (0, 2, 3), (0, 3, 1), (1, 3, 2)])
CUBE = cube((0.0, 0.0, 0.0), (1.0, 1.0, 1.0))
SOLIDS = {"unit cube": (CUBE[0], orient(*CUBE)), "box 2x3x4": None, "tetrahedron": (TET[0], orient(*TET)), "octahedron": (OCT[0], orient(*OCT)), "prism": (PRISM[0], orient(*PRISM))}
b = cube((-1.0, 2.0, 0.5), (2.0, 3.0, 4.0))
SOLIDS["box 2x3x4"] = (b[0], orient(*b))
b = cube((10.0, -20.0, 30.0), (0.5, 0.25, 8.0))
SOLIDS["offset thin box"] = (b[0], orient(*b))
b = cube((0.1, 0.2, 0.3), (0.7, 1.1, 0.3))
SOLIDS["cube with decimals"] = (b[0], orient(*b))
for nm_, (vs, tr) in SOLIDS.items():
    assert signed6(vs, tr) > 0, nm_

BAD = {}


def mesh_errors():
    tv, tt = SOLIDS["tetrahedron"]
    out = {}
    # an open surface: drop the last triangle of the tetrahedron; smallest directed edge without an opposite one is (1,2)? computed below
    opn = tt[:3]
    edges = sorted((t[k], t[(k + 1) % 3]) for t in opn for k in range(3))
    missing = [e for e in edges if (e[1], e[0]) not in edges]
    out["open"] = (pack(tv, opn), "edge %d to %d has no opposite edge, the surface is not closed" % missing[0])
    # a triangle flipped: two triangles use an edge in the same direction
    flip = list(tt)
    flip[3] = (tt[3][0], tt[3][2], tt[3][1])
    seen = {}
    msg = None
    for t in flip:
        for k in range(3):
            e = (t[k], t[(k + 1) % 3])
            seen[e] = seen.get(e, 0) + 1
            if seen[e] > 1 and msg is None:
                msg = "edge %d to %d is used twice in the same direction" % e
    out["flip"] = (pack(tv, flip), msg)
    dup = list(tt) + [tt[0]]
    seen = {}
    msg = None
    for t in dup:
        for k in range(3):
            e = (t[k], t[(k + 1) % 3])
            seen[e] = seen.get(e, 0) + 1
            if seen[e] > 1 and msg is None:
                msg = "edge %d to %d is used twice in the same direction" % e
    out["dup"] = (pack(tv, dup), msg)
    return out


ME = mesh_errors()


def mesh_refusals(r, vol):
    tv, tt = SOLIDS["tetrahedron"]
    good = pack(tv, tt)
    r.add("c3", "no numbers", [], err=cnt_msg("a solid", 2, 0))
    r.add("c3", "one number", [4.0], err=cnt_msg("a solid", 2, 1))
    r.add("c3", "two numbers only", [4.0, 4.0], err="a solid of 4 vertices and 4 triangles needs 26 numbers, got 2")
    r.add("c3", "three numbers only", [4.0, 4.0, 0.0], err="a solid of 4 vertices and 4 triangles needs 26 numbers, got 3")
    bad = list(good)
    bad[2] = NAN
    r.add("c3", "not a number first coordinate", bad, err=fin_msg("a vertex", NAN))
    bad = list(good)
    bad[2 + 11] = INF
    r.add("c3", "infinite last coordinate", bad, err=fin_msg("a vertex", INF))
    bad = list(good)
    bad[2 + 12] = NAN
    r.add("c3", "not a number first index", bad, err=whole_msg("a vertex index", 0, 3, NAN))
    bad = list(good)
    bad[2 + 12] = INF
    r.add("c3", "infinite first index", bad, err=whole_msg("a vertex index", 0, 3, INF))
    for v in [3.0, 10001.0, 4.5, -4.0, NAN, INF] + WRAP:
        r.add("c3", "vertex count %s" % show(v), [v, 4.0] + good[2:], err=whole_msg("the vertex count", 4, 10000, v))
    for v in [3.0, 20001.0, 4.5, -4.0, NAN, INF] + WRAP:
        r.add("c3", "triangle count %s" % show(v), [4.0, v] + good[2:], err=whole_msg("the triangle count", 4, 20000, v))
    r.add("c3", "one number too few", good[:-1], err="a solid of 4 vertices and 4 triangles needs 26 numbers, got 25")
    r.add("c3", "one number too many", good + [0.0], err="a solid of 4 vertices and 4 triangles needs 26 numbers, got 27")
    bad = list(good)
    bad[2 + 4] = INF
    r.add("c3", "infinite vertex coordinate", bad, err=fin_msg("a vertex", INF))
    bad = list(good)
    bad[2 + 11] = NAN
    r.add("c3", "not a number coordinate", bad, err=fin_msg("a vertex", NAN))
    for v in [-1.0, 4.0, 1.5, NAN, INF] + WRAP:
        bad = list(good)
        bad[2 + 12 + 5] = v
        r.add("c3", "vertex index %s" % show(v), bad, err=whole_msg("a vertex index", 0, 3, v))
    bad = list(good)
    bad[2 + 12 + 1] = bad[2 + 12]
    r.add("c3", "a triangle using a vertex twice (first and second)", bad, err="triangle 0 uses a vertex twice")
    bad = list(good)
    bad[2 + 12 + 5] = bad[2 + 12 + 3]
    r.add("c3", "a triangle using a vertex twice (first and third)", bad, err="triangle 1 uses a vertex twice")
    bad = list(good)
    bad[2 + 12 + 8] = bad[2 + 12 + 7]
    r.add("c3", "a triangle using a vertex twice (second and third)", bad, err="triangle 2 uses a vertex twice")
    ov, ot = SOLIDS["octahedron"]
    hole = ot[:-1]
    e2 = sorted((t[k], t[(k + 1) % 3]) for t in hole for k in range(3))
    assert len(set(e2)) == len(e2)
    miss = [e for e in e2 if (e[1], e[0]) not in e2]
    r.add("c3", "an octahedron with one face missing", pack(ov, hole), err="edge %d to %d has no opposite edge, the surface is not closed" % miss[0])
    r.add("c3", "one triangle flipped", ME["flip"][0], err=ME["flip"][1])
    r.add("c3", "one triangle listed twice", ME["dup"][0], err=ME["dup"][1])


r = Row("D8-REVIT-CENSUS-1635", "revit", "solidvolume", "SolidVolume", "SolidVolume", "Solid.Volume",
        [("c1", "for a closed triangle mesh the result is the sum over all triangles of the determinant of its three vertices divided by 6, taken as an absolute value: the volume of the solid"),
         ("c2", "the result does not depend on the orientation (outward or inward), on the position of the solid or on the order of the triangles, and a closed mesh that encloses no space gives 0"),
         ("c3", "a vertex count outside 4 to 10000 or a triangle count outside 4 to 20000 or not a whole number (including wrap-around values), a length that does not fit the counts, a coordinate not finite, a vertex index that is not a whole number inside the list, a triangle using a vertex twice, or triangles that do not form a closed, consistently oriented surface (an edge without its opposite edge or an edge used twice in one direction) is refused with a message naming the value or the edge; the result is left unchanged")],
        ONE_TOL[0], ONE_TOL[1], MORE + "; solids with curved faces, holes or several shells",
        "Dino 8 provides Solid.Volume for a closed triangle mesh given as vertex count nv (4 to 10000), triangle count nt (4 to 20000), then 3*nv coordinates and 3*nt vertex indices: the volume is the absolute value of the sum over the triangles of the determinant of its three vertices divided by 6, so it does not depend on whether the triangles face outward or inward or on where the solid is, and a closed mesh enclosing no space gives 0; a count outside its range or not whole, a length that does not fit, a coordinate that is not finite, a vertex index that is not a whole number inside the list, a triangle with a repeated vertex, or triangles that are not a closed, consistently oriented surface (an edge without its opposite edge, or an edge used twice in the same direction) is refused with a message naming the value or the edge and the result is left unchanged.")
for nm_, (vs, tr) in SOLIDS.items():
    v, _ = vol_cent(vs, tr)
    r.add("c1", nm_, pack(vs, tr), [v], tol=rel([v], 1e-11))
r.add("c1", "octahedron exact closed form 4/3", pack(*SOLIDS["octahedron"]), [4.0 / 3.0], tol=1e-12)
r.add("c1", "box exact closed form 24", pack(*SOLIDS["box 2x3x4"]), [24.0], tol=1e-12)
for nm_ in ("box 2x3x4", "tetrahedron", "prism"):
    vs, tr = SOLIDS[nm_]
    r.add("c2", "%s turned inside out" % nm_, pack(vs, inward(tr)), [vol_cent(vs, tr)[0]], tol=rel([vol_cent(vs, tr)[0]], 1e-11))
    r.add("c2", "%s with reversed triangle order" % nm_, pack(vs, list(reversed(tr))), [vol_cent(vs, tr)[0]], tol=rel([vol_cent(vs, tr)[0]], 1e-11))
vs, tr = SOLIDS["box 2x3x4"]
vs2 = [[x + 100.0, y - 50.0, z + 75.0] for x, y, z in vs]
r.add("c2", "box moved far away", pack(vs2, tr), [24.0], tol=1e-8)
r.add("c2", "closed mesh enclosing no space", pack(*FLAT), [0.0], tol=0.0)
mesh_refusals(r, True)
ROWS.append(r)

r = Row("D8-REVIT-CENSUS-1636", "revit", "solidcentroid", "SolidCentroid", "SolidCentroid", "Solid.Centroid",
        [("c1", "for a closed triangle mesh the result is the volume-weighted centre: the sum over triangles of (determinant / 6) times the mean of the tetrahedron corners (origin and the three vertices) divided by the signed volume"),
         ("c2", "the result does not depend on orientation (outward or inward) or triangle order, moves with the solid when it is moved, and equals the box centre for a box"),
         ("c3", "every refusal of the volume function (counts, lengths, coordinates, indices, repeated vertices, open or inconsistently oriented surfaces) is refused here with the same message, and a closed mesh that encloses no space is refused with the message 'the solid has no volume'; the result is left unchanged")],
        ONE_TOL[0], ONE_TOL[1], MORE + "; solids with curved faces, holes or several shells",
        "Dino 8 provides Solid.Centroid for the same closed triangle mesh input as its volume function: the centre of volume, the sum over the triangles of (determinant / 6) times the mean of the four tetrahedron corners (the origin and the triangle's three vertices) divided by the signed volume, which does not depend on orientation or triangle order and moves with the solid; every refusal of the volume function applies with the same message, and a closed mesh that encloses no space is refused with the message 'the solid has no volume' and the result is left unchanged.")
for nm_, (vs, tr) in SOLIDS.items():
    v, cen = vol_cent(vs, tr)
    r.add("c1", nm_, pack(vs, tr), cen, tol=rel(cen, 1e-11, 1e-11))
r.add("c1", "tetrahedron exact closed form 1/4", pack(*SOLIDS["tetrahedron"]), [0.25, 0.25, 0.25], tol=1e-12)
r.add("c1", "octahedron centre is the origin", pack(*SOLIDS["octahedron"]), [0.0, 0.0, 0.0], tol=1e-12)
for nm_ in ("box 2x3x4", "tetrahedron", "prism", "offset thin box"):
    vs, tr = SOLIDS[nm_]
    cen = vol_cent(vs, tr)[1]
    r.add("c2", "%s turned inside out" % nm_, pack(vs, inward(tr)), cen, tol=rel(cen, 1e-11, 1e-11))
    r.add("c2", "%s with reversed triangle order" % nm_, pack(vs, list(reversed(tr))), cen, tol=rel(cen, 1e-11, 1e-11))
vs, tr = SOLIDS["box 2x3x4"]
r.add("c2", "box centre", pack(vs, tr), [0.0, 3.5, 2.5], tol=1e-12)
vs2 = [[x + 100.0, y - 50.0, z + 75.0] for x, y, z in vs]
r.add("c2", "box moved far away", pack(vs2, tr), [100.0, -46.5, 77.5], tol=1e-8)
mesh_refusals(r, False)
r.add("c3", "closed mesh enclosing no space", pack(*FLAT), err="the solid has no volume")
ROWS.append(r)

# ================================================================ distance
def dist_seg(p, a, bb):
    P, A, B = [[Fraction(x) for x in v] for v in (p, a, bb)]
    ab = [B[i] - A[i] for i in range(3)]
    l2 = sum(x * x for x in ab)
    if l2 == 0:
        t = Fraction(0)
    else:
        t = sum((P[i] - A[i]) * ab[i] for i in range(3)) / l2
        t = min(max(t, Fraction(0)), Fraction(1))
    d2 = sum((P[i] - (A[i] + t * ab[i])) ** 2 for i in range(3))
    return math.sqrt(float(d2))


r = Row("D8-REVIT-CENSUS-1658", "revit", "distance", "GeometryDistance", "DistancePointSegment", "Geometry.DistanceTo",
        [("c1", "the result is the shortest distance from the point to the segment: to the foot of the perpendicular when it falls inside the segment, otherwise to the nearer end"),
         ("c2", "a point on the segment gives 0, a point beyond either end gives the distance to that end, a segment of zero length is a point, and swapping the two ends changes nothing"),
         ("c3", "other than nine numbers, or a number not finite, is refused with a message naming the count or the number")],
        ONE_TOL[0], ONE_TOL[1], MORE + "; distances between other kinds of geometry (curves, surfaces, solids)",
        "Dino 8 provides Geometry.DistanceTo for a point and a straight segment (nine numbers: the point, the segment start, the segment end): the shortest distance from the point to any point of the segment, to the foot of the perpendicular when it lies within the segment and otherwise to the nearer end, a zero-length segment counting as a point; a count other than nine or a number that is not finite is refused with a message naming the count or the number and the result is left unchanged.")
for p, a, bb, lab in [([0.0, 3.0, 0.0], [-5.0, 0.0, 0.0], [5.0, 0.0, 0.0], "above the middle"), ([1.0, 1.0, 1.0], [0.0, 0.0, 0.0], [4.0, 2.0, 2.0], "oblique segment"),
                      ([2.0, -3.0, 4.0], [-1.0, 5.0, 2.0], [7.0, -1.0, -6.0], "space segment"), ([0.5, 0.25, 9.0], [0.0, 0.0, 0.0], [0.0, 0.0, 1.0], "beside a short vertical segment")]:
    r.add("c1", lab, p + a + bb, [dist_seg(p, a, bb)], tol=1e-12)
for p, a, bb, lab in [([3.0, 0.0, 0.0], [0.0, 0.0, 0.0], [2.0, 0.0, 0.0], "beyond the end"), ([-3.0, 4.0, 0.0], [0.0, 0.0, 0.0], [2.0, 0.0, 0.0], "beyond the start"),
                      ([1.0, 0.0, 0.0], [0.0, 0.0, 0.0], [2.0, 0.0, 0.0], "on the segment"), ([2.0, 0.0, 0.0], [0.0, 0.0, 0.0], [2.0, 0.0, 0.0], "on the end"),
                      ([3.0, 4.0, 0.0], [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], "zero-length segment"), ([1.0, 2.0, 3.0], [5.0, 5.0, 5.0], [5.0, 5.0, 5.0], "zero-length segment elsewhere")]:
    r.add("c2", lab, p + a + bb, [dist_seg(p, a, bb)], tol=1e-12)
r.add("c2", "ends swapped", [0.0, 3.0, 1.0] + [4.0, 0.0, 0.0] + [-1.0, 0.0, 0.0], [dist_seg([0.0, 3.0, 1.0], [4.0, 0.0, 0.0], [-1.0, 0.0, 0.0])], tol=1e-12)
r.add("c2", "ends in the original order", [0.0, 3.0, 1.0] + [-1.0, 0.0, 0.0] + [4.0, 0.0, 0.0], [dist_seg([0.0, 3.0, 1.0], [-1.0, 0.0, 0.0], [4.0, 0.0, 0.0])], tol=1e-12)
for n in (0, 6, 8, 10):
    r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a point and a segment", 9, n))
r.add("c3", "infinite point", [INF] + [0.0] * 8, err=fin_msg("a coordinate", INF))
r.add("c3", "not a number end", [0.0] * 8 + [NAN], err=fin_msg("a coordinate", NAN))
ROWS.append(r)

# ================================================================ polyline
def poly(*pts):
    return [v for p in pts for v in p]


r = Row("D8-REVIT-CENSUS-1604", "revit", "isclosed", "CurveIsClosed", "PolylineIsClosed", "Curve.IsClosed",
        [("c1", "a polyline of at least three points whose last point lies within 1e-9 of its first (distance at most 1e-9) is closed and gives 1, otherwise it gives 0"),
         ("c2", "both sides of the limit: a gap of exactly 1e-9 is closed, a gap just above it is open; a two-point polyline is never closed, even when both points coincide; the gap is the distance in all three directions"),
         ("c3", "a list of fewer than two points or a length that is not a multiple of 3, or a number that is not finite, is refused with a message naming the count or the number")],
        EXACT[0], EXACT[1], MORE + "; curves other than polylines and their own tolerance",
        "Dino 8 provides Curve.IsClosed for a polyline (three numbers per point, at least two points): 1 when the polyline has at least three points and the distance from its last point to its first is at most 1e-9, otherwise 0, so a two-point polyline is never closed; fewer than two points, a length that is not a multiple of three or a number that is not finite is refused with a message naming the count or the number and the result is left unchanged.")
sq = poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [1.0, 1.0, 0.0], [0.0, 0.0, 0.0])
r.add("c1", "triangle returning to its start", sq, [1.0])
r.add("c1", "open L shape", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [1.0, 1.0, 0.0]), [0.0])
r.add("c1", "square with a gap of 1", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [1.0, 1.0, 0.0], [0.0, 1.0, 0.0], [0.0, 1.0, 0.0]), [0.0])
r.add("c1", "closed in space", poly([1.0, 2.0, 3.0], [4.0, 5.0, 6.0], [7.0, 8.0, 0.0], [1.0, 2.0, 3.0]), [1.0])
r.add("c1", "closed far from the origin", poly([1e6, 1e6, 1e6], [1e6 + 1, 1e6, 1e6], [1e6, 1e6 + 1, 1e6], [1e6, 1e6, 1e6]), [1.0])
nx = math.nextafter(1e-9, 1.0) if hasattr(math, "nextafter") else 1.0000000000000002e-9
r.add("c2", "gap exactly 1e-9 along x", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [1e-9, 0.0, 0.0]), [1.0])
r.add("c2", "gap just above 1e-9 along x", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [nx, 0.0, 0.0]), [0.0])
r.add("c2", "gap exactly 1e-9 along y", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 1e-9, 0.0]), [1.0])
r.add("c2", "gap just above 1e-9 along z", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, nx]), [0.0])
r.add("c2", "gap of 1e-9 along z", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1e-9]), [1.0])
r.add("c2", "gap in y only, far", poly([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 1e-6, 0.0]), [0.0])
r.add("c2", "two points that coincide", poly([2.0, 2.0, 2.0], [2.0, 2.0, 2.0]), [0.0])
r.add("c2", "two points apart", poly([0.0, 0.0, 0.0], [5.0, 0.0, 0.0]), [0.0])
r.add("c2", "three points all at one place", poly([2.0, 2.0, 2.0], [2.0, 2.0, 2.0], [2.0, 2.0, 2.0]), [1.0])
r.add("c3", "empty", [], err="a polyline needs 3 numbers per point and at least 2 points, got 0 numbers")
for n in (1, 3, 4, 5, 7, 8):
    r.add("c3", "%d numbers" % n, [1.0] * n, err="a polyline needs 3 numbers per point and at least 2 points, got %d numbers" % n)
r.add("c3", "infinite coordinate", poly([0.0, 0.0, 0.0], [0.0, INF, 0.0]), err=fin_msg("a point", INF))
r.add("c3", "not a number in the last point", poly([0.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, NAN]), err=fin_msg("a point", NAN))
r.add("c3", "not a number first number", poly([NAN, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 0.0]), err=fin_msg("a point", NAN))
ROWS.append(r)


def divide(k, pts):
    cum = [0.0]
    for i in range(1, len(pts)):
        cum.append(cum[-1] + math.dist(pts[i - 1], pts[i]))
    tot = cum[-1]
    res = []
    for j in range(k + 1):
        s = tot * j / k
        if j == k:
            res += pts[-1]
            continue
        i = max(m for m in range(len(pts) - 1) if cum[m] <= s)
        u = (s - cum[i]) / (cum[i + 1] - cum[i])
        res += [pts[i][a] + u * (pts[i + 1][a] - pts[i][a]) for a in range(3)]
    return res


r = Row("D8-REVIT-CENSUS-1610", "revit", "divide", "CurveDivideEqually", "PolylineDivideEqually", "Curve.DivideEqually",
        [("c1", "the result is k+1 points (first number k, 1 to 1000, then the polyline) at equal distances measured along the polyline from its start, the first being the start point and the last the end point"),
         ("c2", "a point that falls on a corner of the polyline is that corner, one part gives just the two end points, and a polyline with repeated points is treated as its distinct path"),
         ("c3", "a part count that is not a whole number, outside 1 to 1000 (including wrap-around values), a polyline of fewer than two points or a length that is not a multiple of 3, a number that is not finite, or a polyline of no length is refused with a message naming the value or the count")],
        ONE_TOL[0], ONE_TOL[1], MORE + "; curves other than polylines and the parameter spacing of curved segments",
        "Dino 8 provides Curve.DivideEqually for a polyline as k equal parts by length (k a whole number from 1 to 1000 given first, then the points, three numbers each, at least two): the result is the k+1 points at distances 0, L/k, 2L/k, up to L along the polyline, L being its total length, so the first is the start and the last is the end; a part count that is not whole or outside 1 to 1000, fewer than two points, a length that is not a multiple of three, a number that is not finite, or a polyline of no length is refused with a message naming the value or the count and the result is left unchanged.")
P1 = [[0.0, 0.0, 0.0], [10.0, 0.0, 0.0]]
P2 = [[0.0, 0.0, 0.0], [3.0, 4.0, 0.0], [3.0, 4.0, 12.0]]
P3 = [[1.0, 1.0, 1.0], [2.0, 3.0, 4.0], [-1.0, 5.0, 0.0], [6.0, -2.0, 2.0]]
for k_, pts in [(4, P1), (3, P1), (5, P2), (7, P2), (6, P3), (10, P3), (2, P2)]:
    e = divide(k_, pts)
    r.add("c1", "%d parts of %d points" % (k_, len(pts)), [float(k_)] + poly(*pts), e, tol=rel(e, 1e-11, 1e-11))
P4 = [[0.0, 0.0, 0.0], [4.0, 0.0, 0.0], [4.0, 4.0, 0.0]]
for k_ in (2, 4, 8, 1):
    e = divide(k_, P4)
    r.add("c2", "corner at %d parts" % k_ if k_ == 2 else "%d parts of an L" % k_, [float(k_)] + poly(*P4), e, tol=1e-12)
P5 = [[0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [6.0, 0.0, 0.0], [6.0, 0.0, 0.0], [6.0, 6.0, 0.0]]
r.add("c2", "repeated points", [3.0] + poly(*P5), divide(3, [[0.0, 0.0, 0.0], [6.0, 0.0, 0.0], [6.0, 6.0, 0.0]]), tol=1e-12)
P6 = [[0.0, 0.0, 0.0], [0.5, 0.0, 0.0]]
r.add("c2", "a polyline shorter than 1", [2.0] + poly(*P6), divide(2, P6), tol=1e-12)
r.add("c2", "a very short polyline", [3.0] + poly([0.0, 0.0, 0.0], [1e-7, 0.0, 0.0]), divide(3, [[0.0, 0.0, 0.0], [1e-7, 0.0, 0.0]]), tol=1e-12)
r.add("c2", "one part", [1.0] + poly(*P3), poly(P3[0], P3[-1]), tol=1e-12)
r.add("c3", "empty", [], err=cnt_msg("a division", 7, 0))
for v in [0.0, 1001.0, 2.5, -1.0, NAN, INF] + WRAP:
    r.add("c3", "part count %s" % show(v), [v] + poly(*P1), err=whole_msg("the part count", 1, 1000, v))
r.add("c3", "thousand parts accepted", [1000.0] + poly(*P1), divide(1000, P1), tol=1e-9)
r.add("c3", "only a count", [4.0], err="a polyline needs 3 numbers per point and at least 2 points, got 0 numbers")
for n in (1, 3, 4, 5, 7):
    r.add("c3", "%d polyline numbers" % n, [4.0] + [1.0] * n, err="a polyline needs 3 numbers per point and at least 2 points, got %d numbers" % n)
r.add("c3", "infinite coordinate", [2.0] + poly([0.0, 0.0, 0.0], [INF, 0.0, 0.0]), err=fin_msg("a point", INF))
r.add("c3", "not a number coordinate", [2.0] + poly([0.0, 0.0, 0.0], [0.0, NAN, 0.0]), err=fin_msg("a point", NAN))
r.add("c3", "not a number first number", [2.0] + poly([NAN, 0.0, 0.0], [0.0, 1.0, 0.0]), err=fin_msg("a point", NAN))
r.add("c3", "infinite last number", [2.0] + poly([0.0, 0.0, 0.0], [0.0, 1.0, INF]), err=fin_msg("a point", INF))
r.add("c3", "polyline of no length", [2.0] + poly([1.0, 1.0, 1.0], [1.0, 1.0, 1.0]), err="the polyline has no length")
r.add("c3", "bad count named before a bad polyline", [0.0, 1.0], err=whole_msg("the part count", 1, 1000, 0.0))
ROWS.append(r)

# ================================================================ almost equal
r = Row("D8-REVIT-CENSUS-1663", "revit", "almostequal", "GeometryAlmostEqual", "PointsAlmostEqual", "Geometry.IsAlmostEqualTo",
        [("c1", "for two points and a tolerance the result is 1 when the straight-line distance between the points is at most the tolerance and 0 otherwise"),
         ("c2", "both sides of the limit: a distance exactly equal to the tolerance gives 1, the next larger distance gives 0, a tolerance of 0 accepts only identical points, and the order of the points does not matter"),
         ("c3", "other than seven numbers, a point number not finite, or a tolerance below 0 or not finite is refused with a message naming the count or the number")],
        EXACT[0], EXACT[1], MORE + "; equality of curves, surfaces and solids",
        "Dino 8 provides Geometry.IsAlmostEqualTo for two points and a tolerance (seven numbers: point, point, tolerance): 1 when the straight-line distance between the points is at most the tolerance, otherwise 0; a count other than seven, a point number that is not finite, or a tolerance that is below 0 or not finite is refused with a message naming the count or the number and the result is left unchanged.")
r.add("c1", "3-4-5 within 6", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0, 6.0], [1.0])
r.add("c1", "3-4-5 beyond 4", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0, 4.0], [0.0])
r.add("c1", "space diagonal 3 in 2.99", [0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.99], [0.0])
r.add("c1", "space diagonal 3 in 3.01", [0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 3.01], [1.0])
r.add("c1", "identical points", [5.0, 6.0, 7.0, 5.0, 6.0, 7.0, 0.5], [1.0])
nx5 = 5.000000000000001
r.add("c2", "distance exactly the tolerance", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0, 5.0], [1.0])
r.add("c2", "tolerance just below the distance", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0, 4.999999999999999], [0.0])
r.add("c2", "tolerance just above the distance", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0, nx5], [1.0])
r.add("c2", "zero tolerance identical", [1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.0], [1.0])
r.add("c2", "zero tolerance apart", [1.0, 1.0, 1.0, 1.0, 1.0, 1.0 + 2.220446049250313e-16 * 2, 0.0], [0.0])
r.add("c2", "points swapped", [3.0, 4.0, 0.0, 0.0, 0.0, 0.0, 5.0], [1.0])
r.add("c2", "difference along z only, tolerance equal", [0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 2.0], [1.0])
r.add("c2", "difference along y only, tolerance below", [0.0, 0.0, 0.0, 0.0, 2.0, 0.0, 1.9], [0.0])
for n in (0, 6, 8):
    r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("two points and a tolerance", 7, n))
r.add("c3", "infinite in the first point", [INF, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0], err=fin_msg("a point", INF))
r.add("c3", "not a number in the second point", [0.0, 0.0, 0.0, 0.0, NAN, 0.0, 1.0], err=fin_msg("a point", NAN))
r.add("c3", "infinite last number of the second point", [0.0, 0.0, 0.0, 0.0, 0.0, INF, 1.0], err=fin_msg("a point", INF))
r.add("c3", "not a number first number", [NAN, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0], err=fin_msg("a point", NAN))
for v in (-1e-12, -1.0, INF, NAN, -1.23456789012, -0.7654321098765, -0.1 - 0.2):
    r.add("c3", "tolerance %s" % show(v), [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, v], err="the tolerance must be a finite number of 0 or more, got %s" % show(v))
ROWS.append(r)

# ================================================================ archicad text and rounding
r = Row("D8-ARCHICAD-CENSUS-0458", "archicad", "roundint", "RoundInt", "RoundInt", "ROUND_INT",
        [("c1", "the result is the whole number nearest to the argument, and a fraction of exactly one half rounds away from zero (2.5 gives 3 and -2.5 gives -3)"),
         ("c2", "values just below and just above one half (0.49999999999999994 and 0.5000000000000001) round down and up, whole numbers are unchanged, and the limits of 9007199254740991 in size are accepted"),
         ("c3", "other than one number, a number not finite, or a number larger than 9007199254740991 in size is refused with a message naming the count or the number")],
        EXACT[0], EXACT[1], MORE,
        "Dino 8 provides ROUND_INT as rounding of one number to the nearest whole number, halves away from zero, for numbers up to 9007199254740991 in size; a count other than one number, a number that is not finite or a number above that size is refused with a message naming the count or the number and the result is left unchanged.")
dec = decimal.Context(prec=60, rounding=decimal.ROUND_HALF_UP)


def hu(x):
    return float(decimal.Decimal(x).quantize(decimal.Decimal(1), rounding=decimal.ROUND_HALF_UP, context=dec))


for v in (0.2, 0.7, 1.4, 1.6, 2.5, 3.5, -2.5, -3.5, 0.5, -0.5, 1.5, -1.5, 100.49, 100.51, -100.49, -100.51, 1e15 + 0.5, 123456.789):
    r.add("c1", "round %s" % show(v), [v], [hu(v)])
for v in (0.49999999999999994, -0.49999999999999994, 0.5000000000000001, -0.5000000000000001, 4503599627370497.0, 0.0, -0.0, 7.0, -7.0, 9007199254740991.0, -9007199254740991.0, 4503599627370495.5):
    r.add("c2", "round %s" % show(v), [v], [hu(v)])
for v in (9007199254740992.0, -9007199254740992.0, 1e300, -1e300) + tuple(WRAP):
    r.add("c3", "size %s" % show(v), [v], err="the number must be within 9007199254740991 of zero, got %s" % show(v))
for v in (INF, -INF, NAN):
    r.add("c3", "not finite %s" % show(v), [v], err="the number must be finite, got %s" % show(v))
for n in (0, 2):
    r.add("c3", "%d numbers" % n, [1.0] * n, err=cnt_msg("a number to round", 1, n))
ROWS.append(r)

LEN_TXT = ["", "a", "GDL", "hello world", "  padded  ", "tab\there", "line\nbreak\r\n", "caf\u00e9", "\u00a0nb", "\x01\x1f control", "x" * 1000, "\u65e5\u672c\u8a9e"]
r = Row("D8-ARCHICAD-CENSUS-0453", "archicad", "strlen", "StrLen", "StrLen", "STRLEN",
        [("c1", "the result is the number of bytes of the text (UTF-8 bytes, so a letter with an accent counts 2 and a character of three bytes counts 3), 0 for the empty text"),
         ("c2", "blanks, tabs, line breaks, control characters and no-break spaces all count as bytes, and the length is the same for a text padded with blanks on either side plus their count")],
        EXACT[0], EXACT[1], MORE + "; character counts of non-ASCII text in the reference application's own encoding",
        "Dino 8 provides STRLEN as the number of bytes of a text (its UTF-8 encoding), 0 for the empty text; blanks, tabs, line breaks and control characters all count as one byte each and a character of more than one byte counts as its bytes; the function never refuses a text.", kind="text")
for s in LEN_TXT:
    r.text("c1", "text %r" % s[:20], s, "", 0.0, 0.0, want_num=float(len(s.encode("utf-8"))))
for pad in (" ", "\t", "\r", "\x0c", "\x00", "\u00a0", "\x1f", "\x7f"):
    r.text("c2", "padded with %r" % pad, pad + "ab" + pad, "", 0.0, 0.0, want_num=float(len((pad + "ab" + pad).encode("utf-8"))))
ROWS.append(r)

r = Row("D8-ARCHICAD-CENSUS-0454", "archicad", "strstr", "StrStr", "StrStr", "STRSTR",
        [("c1", "the result is the position, counting from 1, of the first place where the text to find occurs inside the text, and 0 when it does not occur"),
         ("c2", "the match is by bytes and case sensitive, overlapping occurrences give the first one, a needle as long as the text matches only the whole text, a longer needle gives 0, and a needle with blanks, tabs or control characters is matched literally"),
         ("c3", "an empty text to find is refused with the message 'the text to find must not be empty' and the result is left unchanged")],
        EXACT[0], EXACT[1], MORE + "; wildcard and case rules of the reference application",
        "Dino 8 provides STRSTR as the position, counting from 1 in bytes, of the first occurrence of a non-empty text inside another text, 0 when it does not occur; the match is literal and case sensitive and an empty text to find is refused with the message 'the text to find must not be empty' and the result is left unchanged.", kind="text")
for a, bb in [("hello world", "world"), ("hello world", "o"), ("hello world", "hello"), ("abcabc", "bc"), ("aaaa", "aa"), ("abc", "abc"), ("abc", "abcd"), ("", "a"), ("abc", "d"), ("x" * 50 + "needle", "needle")]:
    r.text("c1", "%r in %r" % (bb[:10], a[:12]), a, bb, 0.0, 0.0, want_num=float(a.encode().find(bb.encode()) + 1))
for a, bb in [("Hello", "hello"), ("a b", " "), ("a\tb", "\t"), ("a\r\nb", "\n"), ("a\x00b", "\x00b"), ("a\x1fb", "\x1f"), ("caf\u00e9!", "\u00e9"), ("\u00a0x", "x"), ("\u00a0x", "\u00a0"), ("aab", "ab"), ("ab", "abc"), ("a", "a")]:
    r.text("c2", "%r in %r" % (bb, a), a, bb, 0.0, 0.0, want_num=float(a.encode("utf-8").find(bb.encode("utf-8")) + 1))
r.text("c3", "empty needle", "abc", "", 0.0, 0.0, err="the text to find must not be empty")
r.text("c3", "empty needle and empty text", "", "", 0.0, 0.0, err="the text to find must not be empty")
ROWS.append(r)

SUB = []


def sub(s, first, cnt):
    bs = s.encode("utf-8")
    f = int(first) - 1
    return b"" if f >= len(bs) else bs[f:f + int(cnt)]


r = Row("D8-ARCHICAD-CENSUS-0455", "archicad", "strsub", "StrSub", "StrSub", "STRSUB",
        [("c1", "the result is the part of the text that starts at the given position (counting bytes from 1) and is as long as the given length, or shorter when the text ends first"),
         ("c2", "a length of 0 or a start beyond the end of the text gives the empty text, the first and last byte can be taken, and the whole text is returned for start 1 and a length of at least its size"),
         ("c3", "a start that is not a whole number or outside 1 to 2147483647, or a length that is not a whole number or outside 0 to 2147483647 (including wrap-around values and values that are not finite), is refused with a message naming the value and the result is left unchanged")],
        EXACT[0], EXACT[1], MORE + "; multi-byte character boundaries in the reference application's own encoding",
        "Dino 8 provides STRSUB as the part of a text that starts at a position (from 1, in bytes) with a given length (0 or more), shorter when the text ends first and empty when the start is beyond the end; a start that is not whole or outside 1 to 2147483647, or a length that is not whole or outside 0 to 2147483647, is refused with a message naming the value and the result is left unchanged.", kind="text")
for s, f, c in [("hello world", 1, 5), ("hello world", 7, 5), ("hello world", 7, 100), ("hello world", 3, 1), ("abc", 2, 2), ("abc", 1, 3), ("a b\tc", 2, 3), ("caf\u00e9", 4, 1), ("caf\u00e9", 4, 2)]:
    r.text("c1", "%r from %d length %d" % (s, f, c), s, "", float(f), float(c), want_text=sub(s, f, c))
for s, f, c in [("hello", 1, 0), ("hello", 5, 0), ("hello", 6, 3), ("hello", 100, 1), ("hello", 5, 1), ("hello", 1, 1), ("hello", 1, 5), ("hello", 1, 2147483647), ("hello", 2147483647, 2147483647), ("", 1, 1), ("hello", 5, 2)]:
    r.text("c2", "%r from %d length %d" % (s, f, c), s, "", float(f), float(c), want_text=sub(s, f, c))
for v in [0.0, -1.0, 1.5, 2147483648.0, INF, NAN] + WRAP:
    r.text("c3", "start %s" % show(v), "hello", "", v, 1.0, err=whole_msg("the first position", 1, 2147483647, v))
for v in [-1.0, 0.5, 2147483648.0, INF, NAN] + WRAP:
    r.text("c3", "length %s" % show(v), "hello", "", 1.0, v, err=whole_msg("the length", 0, 2147483647, v))
r.text("c3", "bad start named before bad length", "hello", "", 0.0, -1.0, err=whole_msg("the first position", 1, 2147483647, 0.0))
ROWS.append(r)

# ================================================================ emit
ADAPT = {r.key: r.fn for r in ROWS}


def case_lit(c):
    clause, label, inp, err, want, tol = c
    return "{%s, %s, %s, %s, %s, %s}" % (q(label), q(clause), dl(inp), q(err), dl(want), d(tol))


def text_lit(c):
    clause, label, a, b, n1, n2, err, wt, wn = c
    wtb = wt if isinstance(wt, bytes) else wt.encode("utf-8")
    return "{%s, %s, std::string(%s, %d), std::string(%s, %d), %s, %s, %s, std::string(%s, %d), %s}" % (
        q(label), q(clause), q(a), len(a.encode("utf-8")), q(b), len(b.encode("utf-8")), d(n1), d(n2), q(err), q(wtb), len(wtb), d(wn))


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftythree.py - do not edit; regenerate with the script.",
            "// Case tables of the census153 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <limits>", "#include <string>", "#include <vector>", "", '#include "../fam_censusonehundredfiftythree_types.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftythree.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfiftythree_data.h through fam_censusonehundredfiftythree_support.h.",
             '#include "data/fam_censusonehundredfiftythree_data.h"', '#include "fam_censusonehundredfiftythree_support.h"', '#include "test_registry.h"', ""]
    rows = []
    seq = {"revit": 0, "archicad": 0}
    for idx, r in enumerate(ROWS):
        if r.kind == "text":
            data.append("inline const std::vector<TextCase> k_%s = {" % r.key)
            for c in r.cases:
                data.append("    " + text_lit(c) + ",")
        else:
            data.append("inline const std::vector<Case> k_%s = {" % r.key)
            for c in r.cases:
                data.append("    " + case_lit(c) + ",")
        data.append("};")
        data.append("")
        tests.append("D8_EXTRA_TEST(%s%s) {" % (PFX, r.test))
        for cid, _ in r.clauses:
            tests.append("  // clause: %s %s" % (r.rid, cid))
            if r.kind == "text":
                fnk = {"StrLen": "kLen", "StrStr": "kStr", "StrSub": "kSub"}[r.fn]
                tests.append('  %s::RunTexts("%s", %s::k_%s, "%s", %s::TextFn::%s);' % (NS, r.rid, NS, r.key, cid, NS, fnk))
            else:
                tests.append('  %s::RunCases("%s", %s::k_%s, "%s", %s::k::%s);' % (NS, r.rid, NS, r.key, cid, NS, r.fn))
        tests.append("}")
        tests.append("")
        counts = ", ".join("%s %d" % (cid, r.count(cid)) for cid, _ in r.clauses)
        refusals = sum(1 for c in r.cases if (c[3] if r.kind == "num" else c[6]))
        corpus = "fam_censusonehundredfiftythree_tests.cpp with data/fam_censusonehundredfiftythree_data.h (gen_censusonehundredfiftythree.py): %d cases (%s), of which %d refusals with an exact message and an unchanged result; expected values from an independent Python oracle" % (len(r.cases), counts, refusals)
        clauses = [{"id": cid, "text": t} for cid, t in r.clauses]
        prog = {"revit": "REVIT", "archicad": "ARCHICAD"}[r.program]
        split_id = "D8-%s-SPLITB-%04d" % (prog, SPLIT_BASE + idx)
        note = "P2 census153 %s: test %s in dino8-kernel/tests/extra/fam_censusonehundredfiftythree_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfiftythree.py (oracle: Python: struct byte arithmetic, colorsys, exact fractions, decimal rounding, math.dist, text slicing); narrowed to the clauses %s; this model's own definition, no equality with any other program claimed; remainder in open row %s" % (
            DATE, "extra::" + PFX + r.test, "; ".join("%s: %s" % (cid, t) for cid, t in r.clauses), split_id)
        rows.append({"id": r.rid, "program": r.program, "test": "extra::" + PFX + r.test, "op": r.name, "clauses": clauses, "corpus": corpus,
                     "tolerance": {"class": r.tol_class, "threshold": r.tol_threshold}, "statement": r.statement, "rest": r.rest, "split_id": split_id, "notes": note})
    data.append("}  // namespace %s" % NS)
    return "\n".join(data) + "\n", "\n".join(tests), rows


def main():
    data, tests, rows = build()
    outs = {os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfiftythree_data.h"): data,
            os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfiftythree_tests.cpp"): tests,
            os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfiftythree_rows.json"): json.dumps(rows, indent=1, sort_keys=True, ensure_ascii=False) + "\n"}
    check = "--check" in sys.argv
    for p, t in outs.items():
        if check:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != t:
                print("DIFFERS", p)
                sys.exit(1)
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(t)
    print("rows %d, cases %d" % (len(ROWS), sum(len(r.cases) for r in ROWS)))


main()
