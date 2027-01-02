#!/usr/bin/env python3
"""Oracle generator of the census13 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusthirteen_data.h, dino8-kernel/tests/extra/fam_censusthirteen_tests.cpp and
tools/xo/family_harness/censusthirteen_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test):
  * rectangles and slab quantities: coordinates by min/max and by complex rotation, area w*h, perimeter 2(w+h), elevations by the plane rule;
  * composite skins: a small Python model written from the clause texts below (list insertion and removal, the 48 skin limit);
  * field of view: 2 atan(sensor / (2 focal)) and tan(v/2) = tan(h/2) / aspect;
  * wall inclination: tangent geometry of two leaning faces;
  * sun: the low-precision formulas of the Astronomical Almanac (a different model from the one in the kernel), tolerance 0.015 degrees
    (the largest disagreement measured against the kernel on the probe set was 0.006 degrees) and 0.04 minutes for the equation of time.
"""
import cmath
import json
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NAN = float("nan")


def d(v):
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    s = repr(float(v))
    if s in ("inf", "-inf"):
        raise ValueError("no infinities in tables")
    return s


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


# ------------------------------------------------------------------------------------------------------------------ slab outlines
def rect_vertices(x0, y0, x1, y1):
    lx, hx, ly, hy = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
    return [(lx, ly), (hx, ly), (hx, hy), (lx, hy)]


def rot_vertices(cx, cy, w, h, ang):
    r = cmath.exp(1j * math.radians(ang))
    out = []
    for lx, ly in [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]:
        z = complex(cx, cy) + complex(lx, ly) * r
        out.append((z.real, z.imag))
    return out


def a5(*v):
    return list(v) + [0.0] * (5 - len(v))


RECT_CASES = [  # (label, clause, kind, args)
    ("lower left to upper right", "c1", 0, a5(0, 0, 4, 3)),
    ("upper right to lower left", "c1", 0, a5(4, 3, 0, 0)),
    ("upper left to lower right", "c1", 0, a5(0, 3, 4, 0)),
    ("lower right to upper left", "c1", 0, a5(4, 0, 0, 3)),
    ("negative and fractional corners", "c1", 0, a5(-2.5, -1.25, 1.5, 2.75)),
    ("far from the origin", "c1", 0, a5(1000000.0, 2000000.0, 1000010.0, 2000005.0)),
    ("same x gives a flat outline", "c1", 0, a5(3, 1, 3, 4)),
]
ROT_CASES = [
    ("angle 0 is the axis aligned rectangle", "c1", 1, a5(5, 4, 6, 2, 0)),
    ("30 degrees", "c1", 1, a5(0, 0, 4, 2, 30)),
    ("45 degrees about an offset centre", "c1", 1, a5(10, -5, 6, 2, 45)),
    ("90 degrees swaps width and height", "c1", 1, a5(0, 0, 6, 2, 90)),
    ("minus 90 degrees turns clockwise", "c1", 1, a5(0, 0, 6, 2, -90)),
    ("180 degrees", "c1", 1, a5(1, 1, 6, 2, 180)),
    ("360 degrees is the same as 0", "c1", 1, a5(1, 1, 6, 2, 360)),
    ("odd angle", "c1", 1, a5(-3.5, 7.25, 5.5, 1.5, 37.5)),
    ("negative odd angle", "c1", 1, a5(2, 2, 3, 9, -123.4)),
]


def slab(kind, a, t, ref, refz):
    if kind == 0:
        w, h = abs(a[2] - a[0]), abs(a[3] - a[1])
    else:
        w, h = a[2], a[3]
    area, per = w * h, 2 * (w + h)
    if ref == 0:
        top, bot = refz, refz - t
    elif ref == 1:
        top, bot = refz + t, refz
    else:
        top, bot = refz + t / 2, refz - t / 2
    return area, per, area * t, top, bot


SLAB_CASES = [  # (label, clause, kind, args, thickness, ref, refz, refuse)
    ("4 by 3 slab top at 3", "c2", 0, a5(0, 0, 4, 3), 0.2, 0, 3.0, False),
    ("corner order does not change the quantities", "c2", 0, a5(4, 3, 0, 0), 0.2, 0, 3.0, False),
    ("negative corners and thickness 0.35", "c2", 0, a5(-2.5, -1.25, 1.5, 2.75), 0.35, 0, 1.0, False),
    ("large slab", "c2", 0, a5(0, 0, 120, 45.5), 0.4, 0, 0.0, False),
    ("rotated rectangle keeps its area and perimeter", "c2", 1, a5(7, -2, 5, 3, 33), 0.25, 0, 3.0, False),
    ("rotated rectangle at 90 degrees", "c2", 1, a5(0, 0, 8, 2.5, 90), 0.3, 0, 0.0, False),
    ("reference plane top", "c3", 0, a5(0, 0, 4, 3), 0.2, 0, 3.0, False),
    ("reference plane bottom", "c3", 0, a5(0, 0, 4, 3), 0.2, 1, 3.0, False),
    ("reference plane middle", "c3", 0, a5(0, 0, 4, 3), 0.2, 2, 3.0, False),
    ("negative elevation top", "c3", 0, a5(0, 0, 4, 3), 0.5, 0, -2.0, False),
    ("negative elevation bottom", "c3", 0, a5(0, 0, 4, 3), 0.5, 1, -2.0, False),
    ("negative elevation middle", "c3", 0, a5(0, 0, 4, 3), 0.5, 2, -2.0, False),
    ("rotated slab with the middle plane", "c3", 1, a5(0, 0, 4, 3, 20), 0.6, 2, 1.5, False),
    ("thickness 0 is refused", "c4", 0, a5(0, 0, 4, 3), 0.0, 0, 0.0, True),
    ("negative thickness is refused", "c4", 0, a5(0, 0, 4, 3), -0.2, 0, 0.0, True),
    ("a thickness that is not a number is refused", "c4", 0, a5(0, 0, 4, 3), NAN, 0, 0.0, True),
    ("an elevation that is not a number is refused", "c4", 0, a5(0, 0, 4, 3), 0.2, 1, NAN, True),
    ("a very thin slab is accepted", "c4", 0, a5(0, 0, 4, 3), 1e-9, 1, 0.0, False),
    ("a refused rotated slab", "c4", 1, a5(0, 0, 4, 3, 10), 0.0, 0, 0.0, True),
    ("a centre x that is not a number is refused", "c4", 1, a5(NAN, 0, 4, 3, 10), 0.2, 0, 0.0, True),
    ("a centre y that is not a number is refused", "c4", 1, a5(0, NAN, 4, 3, 10), 0.2, 0, 0.0, True),
    ("an angle that is not a number is refused", "c4", 1, a5(0, 0, 4, 3, NAN), 0.2, 0, 0.0, True),
    ("a width that is not a number is refused", "c4", 1, a5(0, 0, NAN, 3, 10), 0.2, 0, 0.0, True),
]


def slab_rows():
    out_rect, out_rot, sl = [], [], []
    for lab, cl, kind, a in RECT_CASES:
        out_rect.append((lab, cl, kind, a, rect_vertices(*a[:4])))
    for lab, cl, kind, a in ROT_CASES:
        out_rot.append((lab, cl, kind, a, rot_vertices(*a)))
    for lab, cl, kind, a, t, ref, rz, refuse in SLAB_CASES:
        v = (0, 0, 0, 0, 0) if refuse else slab(kind, a, t, ref, rz)
        sl.append((lab, cl, kind, a, t, ref, rz, refuse, v))
    return out_rect, out_rot, sl


# ------------------------------------------------------------------------------------------------------------------ composite model
class Model:
    """The clause texts as code: ordered skins (at most 48), one separator line above every skin and one below the last."""

    def __init__(self):
        self.skins, self.lines = [], []

    def add(self, mat, t, typ, index):
        n = len(self.skins)
        if n >= 48 or mat == "" or not (t > 0):
            return False
        at = n if index < 0 else index
        if at > n:
            return False
        self.skins.insert(at, [mat, t, 2 if typ < 0 else typ])
        self.lines.insert(at, ["solid", 1])
        if len(self.lines) == len(self.skins):
            self.lines.append(["solid", 1])
        return True

    def remove(self, i):
        if i < 0 or i >= len(self.skins):
            return False
        del self.skins[i]
        del self.lines[i]
        if not self.skins:
            self.lines = []
        return True

    def settype(self, i, typ):
        if i < 0 or i >= len(self.skins):
            return False
        self.skins[i][2] = typ
        return True

    def setline(self, i, lt, pen):
        if i < 0 or i >= len(self.lines) or lt == "" or pen < 1:
            return False
        self.lines[i] = [lt, pen]
        return True


def add(m, t, typ=-1, idx=-1):
    return (0, m, t, typ, idx, "", 0)


def addunset(m):
    """kind 4: a skin with a material whose thickness is left at its default"""
    return (4, m, 0.0, -1, -1, "", 0)


def rem(i):
    return (1, "", 0.0, 0, i, "", 0)


def stype(i, typ):
    return (2, "", 0.0, typ, i, "", 0)


def sline(i, lt, pen):
    return (3, "", 0.0, 0, i, lt, pen)


CORE, FINISH, OTHER = 0, 1, 2


def run(ops):
    m = Model()
    res = []
    for k, mat, t, typ, idx, lt, pen in ops:
        if k == 4:
            res.append(m.add(mat, 0.0, typ, idx))  # the default thickness is 0, so the skin is refused
        elif k == 0:
            res.append(m.add(mat, t, typ, idx))
        elif k == 1:
            res.append(m.remove(idx))
        elif k == 2:
            res.append(m.settype(idx, typ))
        else:
            res.append(m.setline(idx, lt, pen))
    return res, m


COMPOSITES = {
    "D8-ARCHICAD-CENSUS-0201": [  # skin thickness
        ("three skins sum to their thickness", "c1", [add("brick", 0.1), add("air", 0.05), add("concrete", 0.2)]),
        ("one skin", "c1", [add("plaster", 0.0125)]),
        ("five skins of different sizes", "c1", [add("a", 0.012), add("b", 0.1), add("c", 0.3), add("d", 0.0005), add("e", 2.5)]),
        ("an empty composite has thickness 0", "c1", []),
        ("a skin whose thickness was never set is refused", "c3", [addunset("raw"), add("A", 0.1), addunset("raw2")]),
        ("a skin inserted at index 1 keeps the order", "c2", [add("A", 0.1), add("B", 0.2), add("C", 0.3, -1, 1)]),
        ("a skin inserted at the front", "c2", [add("A", 0.1), add("B", 0.2), add("C", 0.3, -1, 0)]),
        ("thickness 0 is refused and changes nothing", "c3", [add("A", 0.1), add("B", 0.0), add("C", 0.2)]),
        ("negative thickness is refused", "c3", [add("A", 0.1), add("B", -0.05), add("C", 0.2)]),
        ("a thickness that is not a number is refused", "c3", [add("A", 0.1), add("B", NAN), add("C", 0.2)]),
        ("a very thin skin is accepted", "c3", [add("A", 1e-9), add("B", 0.1)]),
        ("removing the middle skin takes its thickness away", "c4", [add("A", 0.1), add("B", 0.2), add("C", 0.4), rem(1)]),
        ("removing outside the list is refused", "c4", [add("A", 0.1), add("B", 0.2), rem(-1), rem(2), rem(5)]),
        ("removing the only skin leaves thickness 0", "c4", [add("A", 0.1), rem(0)]),
        ("48 skins are accepted and the 49th is refused", "c5", [add("s%d" % i, 0.01) for i in range(48)] + [add("extra", 0.01)]),
        ("after a removal one more skin fits", "c5", [add("s%d" % i, 0.01) for i in range(48)] + [rem(10), add("again", 0.02), add("one more", 0.02)]),
    ],
    "D8-ARCHICAD-CENSUS-0202": [  # skin building material
        ("each skin keeps the material it was given, in order", "c1", [add("brick", 0.1), add("insulation", 0.05), add("concrete", 0.2), add("plaster", 0.015)]),
        ("a material with spaces and digits", "c1", [add("Gypsum board 12.5", 0.0125), add("Mineral wool 140", 0.14)]),
        ("an inserted skin gets its own material", "c1", [add("A", 0.1), add("B", 0.2), add("X", 0.3, -1, 1)]),
        ("an empty material is refused", "c2", [add("A", 0.1), add("", 0.2), add("B", 0.3)]),
        ("an empty material is refused in an empty composite", "c2", [add("", 0.2)]),
        ("the same material may be used by several skins", "c3", [add("brick", 0.1), add("air", 0.05), add("brick", 0.1)]),
        ("insertion at the end index is accepted", "c4", [add("A", 0.1), add("B", 0.2), add("C", 0.3, -1, 2)]),
        ("insertion past the end is refused", "c4", [add("A", 0.1), add("B", 0.2), add("C", 0.3, -1, 3)]),
        ("insertion at index 0 of an empty composite is accepted", "c4", [add("A", 0.1, -1, 0)]),
        ("insertion at index 1 of an empty composite is refused", "c4", [add("A", 0.1, -1, 1)]),
        ("insertion at the front", "c4", [add("A", 0.1), add("B", 0.2), add("F", 0.3, -1, 0)]),
    ],
    "D8-ARCHICAD-CENSUS-0203": [  # separator line
        ("no skin has no line", "c1", []),
        ("one skin has a line above and below", "c1", [add("A", 0.1)]),
        ("three skins have four lines, all solid with pen 1", "c1", [add("A", 0.1), add("B", 0.1), add("C", 0.1)]),
        ("every line can be set", "c2", [add("A", 0.1), add("B", 0.1), add("C", 0.1), sline(0, "dash", 3), sline(1, "dot", 2), sline(2, "long dash", 7), sline(3, "solid", 12)]),
        ("setting one line leaves the others", "c2", [add("A", 0.1), add("B", 0.1), sline(1, "dash", 4)]),
        ("the line below the last skin is index 2 for two skins", "c2", [add("A", 0.1), add("B", 0.1), sline(2, "dot", 5)]),
        ("a line index below 0 is refused", "c3", [add("A", 0.1), sline(-1, "dash", 2)]),
        ("a line index past the last line is refused", "c3", [add("A", 0.1), add("B", 0.1), sline(3, "dash", 2)]),
        ("an empty line type is refused", "c3", [add("A", 0.1), sline(0, "", 2)]),
        ("pen 0 is refused", "c3", [add("A", 0.1), sline(0, "dash", 0)]),
        ("a negative pen is refused", "c3", [add("A", 0.1), sline(1, "dash", -3)]),
        ("pen 1 is accepted", "c3", [add("A", 0.1), sline(1, "dash", 1)]),
        ("an empty composite has no line to set", "c3", [sline(0, "dash", 2)]),
        ("a skin inserted in the middle brings a new line above it", "c4", [add("A", 0.1), add("B", 0.1), sline(0, "dash", 3), sline(1, "dot", 2), sline(2, "solid", 5), add("X", 0.1, -1, 1)]),
        ("a skin added at the end keeps the bottom line at the bottom", "c4", [add("A", 0.1), sline(0, "dash", 3), sline(1, "dot", 2), add("B", 0.1)]),
        ("a skin inserted at the front", "c4", [add("A", 0.1), sline(0, "dash", 3), sline(1, "dot", 2), add("F", 0.1, -1, 0)]),
        ("removing a skin removes the line above it", "c5", [add("A", 0.1), add("B", 0.1), add("C", 0.1), sline(0, "l0", 2), sline(1, "l1", 3), sline(2, "l2", 4), sline(3, "l3", 5), rem(1)]),
        ("removing the last skin keeps the bottom line", "c5", [add("A", 0.1), add("B", 0.1), sline(0, "l0", 2), sline(1, "l1", 3), sline(2, "l2", 4), rem(1)]),
        ("removing the only skin removes every line", "c5", [add("A", 0.1), sline(0, "dash", 3), rem(0)]),
        ("a new first skin after emptying gets default lines", "c5", [add("A", 0.1), sline(0, "dash", 3), rem(0), add("B", 0.2)]),
    ],
    "D8-ARCHICAD-CENSUS-0204": [  # finish skin
        ("a skin created as finish keeps it", "c1", [add("core", 0.2, CORE), add("plaster", 0.015, FINISH)]),
        ("setting the type of one skin to finish leaves the others", "c1", [add("A", 0.1), add("B", 0.1), add("C", 0.1), stype(1, FINISH)]),
        ("two finish skins on both faces", "c1", [add("in", 0.015, FINISH), add("core", 0.2, CORE), add("out", 0.02, FINISH)]),
        ("a skin type at index below 0 is refused", "c2", [add("A", 0.1), stype(-1, FINISH)]),
        ("a skin type at the count is refused", "c2", [add("A", 0.1), add("B", 0.1), stype(2, FINISH)]),
        ("an empty composite has no skin to flag", "c2", [stype(0, FINISH)]),
        ("a finish skin can be set back", "c3", [add("A", 0.1), stype(0, FINISH), stype(0, CORE)]),
        ("the flag moves with the skin when another is inserted before it", "c3", [add("A", 0.1, FINISH), add("B", 0.2), add("N", 0.3, -1, 0)]),
        ("the flag moves with the skin when an earlier skin is removed", "c3", [add("A", 0.1), add("B", 0.2, FINISH), rem(0)]),
        ("the last skin as finish", "c3", [add("A", 0.1), add("B", 0.2), add("C", 0.3), stype(2, FINISH)]),
        ("a finish skin counts in the total thickness", "c4", [add("A", 0.1, CORE), add("B", 0.05, FINISH)]),
    ],
    "D8-ARCHICAD-CENSUS-0205": [  # other skin
        ("a skin added without a type is other", "c1", [add("A", 0.1)]),
        ("every skin added without a type is other", "c1", [add("A", 0.1), add("B", 0.2), add("C", 0.3)]),
        ("a core skin set to other", "c2", [add("A", 0.1, CORE), stype(0, OTHER)]),
        ("a finish skin set to other", "c2", [add("A", 0.1, FINISH), stype(0, OTHER)]),
        ("other set on a skin that is already other", "c2", [add("A", 0.1), stype(0, OTHER)]),
        ("a skin created as other with the type given", "c2", [add("A", 0.1, OTHER)]),
        ("core, finish and other side by side", "c3", [add("A", 0.1, CORE), add("B", 0.1, FINISH), add("C", 0.1, OTHER), add("D", 0.1)]),
        ("setting one skin to other leaves a core and a finish skin", "c3", [add("A", 0.1, CORE), add("B", 0.1, FINISH), add("C", 0.1, CORE), stype(2, OTHER)]),
        ("a skin type at index below 0 is refused", "c4", [add("A", 0.1, CORE), stype(-1, OTHER)]),
        ("a skin type at the count is refused", "c4", [add("A", 0.1, CORE), stype(1, OTHER)]),
        ("other is not a core skin", "c3", [add("A", 0.1, OTHER), stype(0, CORE), stype(0, OTHER)]),
    ],
}


def composite_cases(row):
    out = []
    for lab, cl, ops in COMPOSITES[row]:
        res, m = run(ops)
        tot = sum(s[1] for s in m.skins)
        out.append((lab, cl, ops, res, m, tot))
    return out


# ------------------------------------------------------------------------------------------------------------------ field of view
def fov_cases():
    c = []
    for f in (14.0, 18.0, 24.0, 35.0, 50.0, 85.0, 135.0, 200.0):
        c.append(("%g mm lens, 36 mm sensor" % f, "c1", 0, f, 36.0, 1.0, 0.0, 2 * math.atan(36.0 / (2 * f))))
    for f, s in ((12.0, 24.0), (24.0, 24.89), (50.0, 17.3), (6.0, 6.4), (100.0, 70.0)):
        c.append(("%g mm lens, %g mm sensor" % (f, s), "c2", 0, f, s, 1.0, 0.0, 2 * math.atan(s / (2 * f))))
    for f, a in ((24.0, 16 / 9), (24.0, 3 / 2), (35.0, 4 / 3), (35.0, 1.0), (50.0, 21 / 9), (50.0, 16 / 9), (85.0, 5 / 4)):
        h = 2 * math.atan(36.0 / (2 * f))
        c.append(("%g mm lens, aspect %.4f, vertical" % (f, a), "c3", 1, f, 36.0, a, 0.0, 2 * math.atan(math.tan(h / 2) / a)))
    for h, a in ((1.0, 16 / 9), (1.5, 4 / 3), (0.5, 1.0), (2.0, 2.0), (0.1, 0.5)):
        c.append(("vertical from horizontal %g rad, aspect %.4f" % (h, a), "c4", 2, 24.0, 36.0, a, h, 2 * math.atan(math.tan(h / 2) / a)))
    for v, a in ((1.0, 16 / 9), (0.8, 4 / 3), (0.5, 1.0), (1.2, 2.0), (0.1, 0.5)):
        c.append(("horizontal from vertical %g rad, aspect %.4f" % (v, a), "c5", 3, 24.0, 36.0, a, v, 2 * math.atan(math.tan(v / 2) * a)))
    return c


# ------------------------------------------------------------------------------------------------------------------ sun
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sun_oracle_censusthirteen import noaa as solar, sun as almanac  # noqa: E402


def sun_case(label, clause, y, m, dd, clock, tz, dst, lat, lon, north):
    o = solar(y, m, dd, clock, tz + (1.0 if dst else 0.0), lat, lon)
    az = math.radians(o["az"] + north)
    el = math.radians(o["el"])
    dirv = [math.sin(az) * math.cos(el), math.cos(az) * math.cos(el), math.sin(el)]
    alm = almanac(y, m, dd, clock, tz + (1.0 if dst else 0.0), lat, lon)
    return (label, clause, y, m, dd, clock, tz, dst, lat, lon, north, o, dirv, alm)


def sun_cases():
    S = []
    # position of the sun for a date, place and clock time (zone and daylight saving included)
    S += [
        sun_case("equator at the June solstice noon", "c1", 2026, 6, 21, 12.0, 0.0, False, 0.0, 0.0, 0.0),
        sun_case("Munich on the March equinox at noon", "c1", 2026, 3, 20, 12.0, 1.0, False, 48.1, 11.6, 0.0),
        sun_case("New York in the winter morning", "c1", 2026, 12, 21, 9.5, -5.0, False, 40.7, -74.0, 0.0),
        sun_case("Sydney in the afternoon in spring", "c1", 2026, 9, 22, 15.0, 10.0, False, -33.9, 151.2, 0.0),
        sun_case("Johannesburg in the morning in January", "c1", 2025, 1, 15, 10.0, 2.0, False, -26.2, 28.0, 0.0),
        sun_case("Los Angeles in the evening", "c1", 2027, 7, 4, 17.25, -8.0, False, 34.0, -118.2, 0.0),
        sun_case("Delhi at sunrise with a half hour zone", "c1", 2026, 4, 10, 6.0, 5.5, False, 28.6, 77.2, 0.0),
        sun_case("a tropical place where the noon sun is north of the zenith", "c1", 2026, 6, 21, 12.0, 0.0, False, 10.0, 0.0, 0.0),
        sun_case("a polar summer sun at midnight", "c1", 2026, 6, 21, 0.0, 1.0, False, 78.2, 15.6, 0.0),
        sun_case("Tokyo in a leap year at the end of February", "c1", 2028, 2, 29, 14.0, 9.0, False, 35.7, 139.7, 0.0),
        sun_case("a date in 2040", "c1", 2040, 8, 8, 10.5, 0.0, False, 52.0, 0.0, 0.0),
        # dates far from the year 2000: the published series is evaluated exactly as published, also with negative arguments
        sun_case("a day in January 2000", "c1", 2000, 1, 15, 12.0, 0.0, False, 40.0, 0.0, 0.0),
        sun_case("a day in March 2000", "c1", 2000, 3, 20, 12.0, 0.0, False, 40.0, 0.0, 0.0),
        sun_case("a day in March 2100", "c1", 2100, 3, 1, 10.0, 1.0, False, 45.0, 10.0, 0.0),
        sun_case("a day in June 2090", "c1", 2090, 6, 21, 12.0, 0.0, False, 20.0, 0.0, 0.0),
        sun_case("a day in 1850", "c1", 1850, 3, 21, 12.0, 0.0, False, 51.5, 0.0, 0.0),
        sun_case("a day in 1750", "c1", 1750, 6, 21, 15.0, 1.0, False, 48.0, 11.0, 0.0),
        sun_case("a day in 2300", "c1", 2300, 9, 23, 9.0, 0.0, False, -30.0, 25.0, 0.0),
        sun_case("a day in 2500", "c1", 2500, 6, 21, 12.0, 0.0, False, 35.0, 0.0, 0.0),
        sun_case("a day in 2500 in winter", "c1", 2500, 12, 21, 11.0, 0.0, False, 35.0, 0.0, 0.0),
        sun_case("a day in 3000", "c1", 3000, 3, 20, 13.0, 2.0, False, 10.0, 30.0, 0.0),
        # daylight saving and the zone
        sun_case("daylight saving moves the clock one hour ahead", "c2", 2026, 7, 1, 13.0, 1.0, True, 48.1, 11.6, 0.0),
        sun_case("the same instant with the zone one hour east and no daylight saving", "c2", 2026, 7, 1, 13.0, 2.0, False, 48.1, 11.6, 0.0),
        sun_case("the same instant written in universal time", "c2", 2026, 7, 1, 11.0, 0.0, False, 48.1, 11.6, 0.0),
        sun_case("daylight saving in the southern hemisphere", "c2", 2026, 1, 10, 15.0, 10.0, True, -33.9, 151.2, 0.0),
        sun_case("a negative zone with daylight saving", "c2", 2026, 7, 4, 15.0, -8.0, True, 34.0, -118.2, 0.0),
        sun_case("a clock time that crosses midnight in universal time", "c2", 2026, 6, 21, 22.0, -5.0, False, 40.7, -74.0, 0.0),
        sun_case("a clock time before midnight universal time of the day before", "c2", 2026, 6, 21, 3.0, 10.0, False, -33.9, 151.2, 0.0),
        # the declination, the equation of time and the hour angle
        sun_case("declination near the June solstice", "c3", 2026, 6, 21, 12.0, 0.0, False, 20.0, 0.0, 0.0),
        sun_case("declination near the December solstice", "c3", 2026, 12, 21, 12.0, 0.0, False, 20.0, 0.0, 0.0),
        sun_case("equation of time in early November", "c3", 2026, 11, 3, 12.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("equation of time in mid February", "c3", 2026, 2, 12, 12.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("equation of time near zero in mid April", "c3", 2026, 4, 15, 12.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("equation of time before 2000, positive in November", "c3", 1850, 11, 3, 12.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("equation of time before 2000, negative in February", "c3", 1850, 2, 12, 12.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("equation of time in 1900", "c3", 1900, 8, 1, 14.0, 1.0, False, 52.0, 13.0, 0.0),
        sun_case("hour angle in the morning before 2000", "c3", 1850, 5, 5, 8.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("hour angle in the afternoon before 2000", "c3", 1850, 5, 5, 16.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("hour angle in 2300", "c3", 2300, 5, 5, 8.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("hour angle in the afternoon", "c3", 2026, 5, 5, 16.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("hour angle in the morning", "c3", 2026, 5, 5, 8.0, 0.0, False, 45.0, 0.0, 0.0),
        sun_case("hour angle at local midnight stays inside the half turn", "c3", 2026, 5, 5, 0.0, 0.0, False, 45.0, 170.0, 0.0),
        sun_case("hour angle just past the half turn wraps", "c3", 2026, 5, 5, 23.0, 0.0, False, 45.0, 175.0, 0.0),
    ]
    # the north angle
    S += [
        sun_case("north angle 0 leaves the true frame", "c4", 2026, 6, 21, 15.0, 0.0, False, 50.0, 0.0, 0.0),
        sun_case("north angle 90 puts north on +x", "c4", 2026, 6, 21, 15.0, 0.0, False, 50.0, 0.0, 90.0),
        sun_case("north angle 180", "c4", 2026, 6, 21, 15.0, 0.0, False, 50.0, 0.0, 180.0),
        sun_case("north angle 270", "c4", 2026, 6, 21, 15.0, 0.0, False, 50.0, 0.0, 270.0),
        sun_case("north angle 30", "c4", 2026, 9, 22, 10.0, 2.0, False, 48.1, 11.6, 30.0),
        sun_case("north angle minus 45", "c4", 2026, 9, 22, 10.0, 2.0, False, 48.1, 11.6, -45.0),
        sun_case("north angle 360 equals 0", "c4", 2026, 9, 22, 10.0, 2.0, False, 48.1, 11.6, 360.0),
        sun_case("north angle 123.4 in the southern hemisphere", "c4", 2026, 12, 21, 8.0, 10.0, False, -33.9, 151.2, 123.4),
        sun_case("north angle with daylight saving", "c4", 2026, 7, 1, 13.0, 1.0, True, 48.1, 11.6, 77.0),
        sun_case("the sun below the horizon at night", "c5", 2026, 12, 21, 0.0, 1.0, False, 48.1, 11.6, 25.0),
        sun_case("the sun below the horizon at night with north 180", "c5", 2026, 3, 20, 2.0, 0.0, False, 10.0, 0.0, 180.0),
        sun_case("the sun high overhead at the equator", "c5", 2026, 3, 20, 12.0, 0.0, False, 0.0, 0.0, 40.0),
        sun_case("the sun at the horizon at sunrise", "c5", 2026, 3, 20, 6.0, 0.0, False, 0.0, 0.0, 15.0),
    ]
    # the sun standing exactly overhead (latitude = declination, longitude = right ascension - sidereal angle, found with a scan of the
    # series) and the nadir (the antipode): the raw sine of the elevation lands an ulp outside -1..1 on these, so only a clamp keeps the arcsine real
    ZEN = [(1990, 1, 7, 15.0, -22.353887290222513, -43.420781812397763), (1990, 1, 22, 0.0, -19.784123307808191, -177.13489451468922),
           (1990, 2, 28, 12.0, -7.9557404559699787, 3.1541714663617313), (1990, 3, 13, 9.0, -2.9659269220562905, 47.403318384196609)]
    NAD = [(1990, 1, 7, 15.0, 22.353887290222513, 136.57921818760224), (1990, 1, 22, 0.0, 19.784123307808191, 2.865105485310778),
           (1990, 2, 28, 12.0, 7.9557404559699787, -176.84582853363827), (1990, 3, 13, 9.0, 2.9659269220562905, -132.59668161580339)]
    for y, m, dd, clock, lat, lon in ZEN:
        S.append(sun_case("the sun at the zenith on %d-%02d-%02d at %g h universal time" % (y, m, dd, clock), "c6", y, m, dd, clock, 0.0, False, lat, lon, 20.0))
    for y, m, dd, clock, lat, lon in NAD:
        S.append(sun_case("the sun at the nadir on %d-%02d-%02d at %g h universal time" % (y, m, dd, clock), "c6", y, m, dd, clock, 0.0, False, lat, lon, 20.0))
    return S


# ------------------------------------------------------------------------------------------------------------------ wall inclination
def rad(deg):
    return deg * math.pi / 180.0  # same operation order as the code under test, so both tangents see the identical angle


def slant(length, height, bottom, out, inn):
    to, ti = math.tan(rad(out)), math.tan(rad(inn))
    top = bottom + height * (ti - to)
    area = height * (bottom + top) / 2
    conv = to > ti
    apex = bottom / (to - ti) if conv else 0.0
    return top, area, length * area, conv, apex, bottom * math.cos(rad(out))


SLANTS = [  # (label, clause, L, H, bottom, outside, inside)
    ("vertical wall", "c1", 10, 3, 0.3, 0, 0),
    ("both faces lean 10 degrees inward", "c1", 10, 3, 0.3, 10, 10),
    ("both faces lean 30 degrees inward", "c1", 4.5, 2.8, 0.25, 30, 30),
    ("both faces lean 5 degrees outward", "c1", 8, 3.2, 0.4, -5, -5),
    ("both faces lean 45 degrees inward", "c1", 6, 3, 0.3, 45, 45),
    ("only the outside face leans inward by 5 degrees", "c2", 10, 3, 0.4, 5, 0),
    ("only the outside face leans inward by 12 degrees, short wall", "c2", 3, 2.5, 0.5, 12, 0),
    ("outside inward 8 and inside inward 3", "c2", 7, 3.1, 0.35, 8, 3),
    ("only the inside face leans inward by 5 degrees", "c3", 10, 3, 0.3, 0, 5),
    ("inside inward 15 and outside outward 5", "c3", 6, 2.7, 0.2, -5, 15),
    ("both faces outward with the inside leaning more", "c3", 6, 2.7, 0.3, -10, -2),
    ("the outside face leans outward only", "c3", 5, 3, 0.3, -7, 0),
    ("the faces meet when the outside leans more", "c4", 9, 4, 0.4, 20, 5),
    ("the faces nearly meet at the top", "c4", 10, 4, 0.4, 5.7, 0),
    ("the perpendicular thickness shrinks with the outside lean", "c4", 10, 3, 0.5, 60, 60),
    ("the perpendicular thickness at lean 20 with a different inside", "c4", 10, 3, 0.5, 20, -10),
    ("a short wall of 0.5 is accepted", "c5", 0.5, 3, 0.3, 0, 0),
    ("outside lean of 90 degrees is refused even for a very low wall", "c5", 10, 1e-17, 0.3, 90, 0),
    ("inside lean of minus 90 degrees is refused even for a very low wall", "c5", 10, 1e-17, 0.3, 0, -90),
    ("zero length is refused", "c5", 0, 3, 0.3, 0, 0),
    ("negative length is refused", "c5", -1, 3, 0.3, 0, 0),
    ("zero height is refused", "c5", 10, 0, 0.3, 0, 0),
    ("negative height is refused", "c5", 10, -3, 0.3, 0, 0),
    ("zero bottom thickness is refused", "c5", 10, 3, 0, 0, 0),
    ("negative bottom thickness is refused", "c5", 10, 3, -0.3, 0, 0),
    ("outside lean of 90 degrees is refused", "c5", 10, 3, 0.3, 90, 0),
    ("outside lean of minus 90 degrees is refused", "c5", 10, 3, 0.3, -90, 0),
    ("inside lean of 90 degrees is refused", "c5", 10, 3, 0.3, 0, 90),
    ("inside lean of minus 90 degrees is refused", "c5", 10, 3, 0.3, 0, -90),
    ("89.9 degrees is accepted", "c5", 10, 0.01, 0.3, 0, 89.9),
    ("minus 89.9 degrees of outside lean is accepted", "c5", 10, 0.01, 0.3, -89.9, 0),
    ("a top below zero is refused", "c5", 10, 2, 1.0, 26.6, 0),
    ("a top just above zero is accepted", "c5", 10, 2, 1.0, 26.5, 0),
    ("a top of minus 1e-9 is refused", "c5", 10, 2, 1.0, math.degrees(math.atan(0.5 + 5e-10)), 0),
    ("a top of plus 1e-9 is accepted", "c5", 10, 2, 1.0, math.degrees(math.atan(0.5 - 5e-10)), 0),
    ("a length of 1e-9 is accepted", "c5", 1e-9, 3, 0.3, 0, 0),
    ("a height of 1e-9 is accepted", "c5", 10, 1e-9, 0.3, 0, 0),
    ("a bottom thickness of 1e-9 is accepted", "c5", 10, 3, 1e-9, 0, 0),
    ("both faces at 89.99999 degrees are accepted", "c5", 10, 1e-9, 0.3, 89.99999, 89.99999),
    ("both faces at minus 89.99999 degrees are accepted", "c5", 10, 3, 0.3, -89.99999, -89.99999),
    ("an inside lean of 89.99999 degrees is accepted", "c5", 10, 1e-3, 0.3, 0, 89.99999),
    ("an inside lean of minus 89.99999 degrees is accepted", "c5", 10, 3, 0.3, 0, -89.99999),
    ("an outside lean of minus 89.99999 degrees is accepted", "c5", 10, 3, 0.3, -89.99999, 0),
    ("an outside lean of 89.99999 degrees with the inside leaning as far is accepted", "c5", 10, 3, 0.3, 89.99999, 89.99999),
    ("an outside lean of 89.99999 degrees with a smaller inside lean is refused for the top", "c5", 10, 3, 0.3, 89.99999, 0),
]


def slant_cases():
    out = []
    for lab, cl, L, H, b, o, i in SLANTS:
        top = b + H * (math.tan(rad(i)) - math.tan(rad(o)))
        refuse = not (L > 0 and H > 0 and b > 0 and -90 < o < 90 and -90 < i < 90) or top < 0
        out.append((lab, cl, L, H, b, o, i, refuse, slant(L, H, b, o, i)))
    return out


# ------------------------------------------------------------------------------------------------------------------ rows
A = "D8-ARCHICAD-CENSUS-"
ROWS = {}


def row(rid, **kw):
    ROWS[rid] = kw


row(A + "0087", test="FamCensusThirteenSlabRectangle", split="D8-ARCHICAD-SPLITB-7301", op="the two-corner rectangle outline and the slab quantities of bim10_slab.h",
    claims=["c1", "c2", "c3", "c4"],
    statement="A slab made from two opposite corners (the rectangle method) has the four vertices of the axis-aligned rectangle between them, counter-clockwise from the lower left corner and without arc bulges, whichever of the four corner pairs is given and whatever the order of the two points; its area is width times height, its perimeter 2 (width + height) and its volume the area times a thickness greater than zero; the reference plane (top, bottom or middle) puts the top and bottom faces at the elevation, elevation - thickness, elevation + thickness or elevation +- thickness / 2; a thickness that is zero, negative or not a number and an elevation that is not a number are refused.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): outlines for four corner orders, negative and far corners, quantities and reference planes of rectangles and refusals, from min/max and w x h arithmetic",
    tol="vertex coordinates equal exactly (min/max of the corners); quantities and elevations within 1e-12; refusals equal exactly",
    clauses={"c1": "the four vertices are the corners in counter-clockwise order from the lower left with no bulge, for each of the four corner pairs, negative, fractional and far corners and a flat rectangle",
             "c2": "area is width x height, perimeter 2 (width + height), volume is area x thickness",
             "c3": "the reference plane gives the top and bottom elevations: top (elevation, elevation - t), bottom (elevation + t, elevation), middle (elevation +- t/2), also at negative elevations",
             "c4": "a thickness of 0, a negative thickness, a thickness or an elevation that is not a number are refused, a very thin slab (1e-9) is accepted"},
    rest="slabs with curved edges, the slab edge angle, composite slab structure, the slab's holes and the dialog and cursor behaviour of drawing a rectangle by two clicks",
    notes_oracle="min/max of the corners, w x h and 2 (w + h) arithmetic, elevation +- thickness rules written in Python")
row(A + "0088", test="FamCensusThirteenSlabRotatedRectangle", split="D8-ARCHICAD-SPLITB-7302", op="the rotated-rectangle outline and the slab quantities of bim10_slab.h",
    claims=["c1", "c2", "c3", "c4"],
    statement="A slab made from a rotated rectangle (centre, width along its own x axis, height along its own y axis, angle in degrees counter-clockwise) has four vertices at centre + R(angle) x (+-width / 2, +-height / 2) in the order (-,-), (+,-), (+,+), (-,+) of the unrotated rectangle; angle 0 gives the axis-aligned rectangle, 90 and -90 degrees swap width and height with opposite turning directions, 180 and 360 degrees map to themselves as expected; the area (width x height), the perimeter and the volume do not depend on the angle or the centre, and the reference plane works as for any slab outline; a thickness of zero and a centre, angle or width that is not a number are refused.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): nine rotated rectangles (0, 30, 45, 90, -90, 180, 360, 37.5, -123.4 degrees) and slab quantities, from complex multiplication by exp(i angle)",
    tol="vertex coordinates and quantities within 1e-12 absolute (coordinates up to 10)",
    clauses={"c1": "the four vertices equal centre + rotation by the angle of the four unrotated corners (-,-), (+,-), (+,+), (-,+), at 0, 30, 45, 90, -90, 180, 360, 37.5 and -123.4 degrees and with offset centres, no bulges",
             "c2": "area, perimeter and volume of a rotated slab equal width x height, 2 (width + height) and area x thickness whatever the angle and centre",
             "c3": "the middle reference plane of a rotated slab gives the top and bottom elevations elevation +- thickness / 2",
             "c4": "a rotated slab with thickness 0, or with a centre coordinate, an angle or a width that is not a number, is refused"},
    rest="slabs with curved edges, editing of a rotated rectangle by its handles, the on-screen input of width, height and angle, a rectangle of width or height zero and negative widths or heights",
    notes_oracle="complex rotation by exp(i angle) of the unrotated corners, w x h arithmetic")
row(A + "0201", test="FamCensusThirteenSkinThickness", split="D8-ARCHICAD-SPLITB-7303", op="the skin list of the composite of bim8_misc.h",
    claims=["c1", "c2", "c3", "c4", "c5"],
    statement="A composite's skins have thicknesses; a skin is accepted only with a thickness greater than zero (0, negative, not-a-number and never set thicknesses are refused and leave the composite as it was); the total thickness is the sum of the skin thicknesses (0 for no skin), a skin can be inserted at a position of the list (the thicknesses keep their order), removing a skin takes its thickness out of the total (an index outside the list is refused), and a skin added carries no skin-end lines, a composite holds at most 48 skins, the 49th being refused until one is removed.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 16 skin scripts replayed on a Composite and compared with a Python list model: sums, insertion, refusals, removal and the 48 skin limit",
    tol="thicknesses and totals within 1e-12 (metres); acceptance and refusal flags and counts equal exactly",
    clauses={"c1": "the total thickness is the sum of the skin thicknesses, 0 for an empty composite",
             "c2": "a skin inserted at an index lands there with its thickness and the others keep their order",
             "c3": "thickness 0, negative, not-a-number and never set (a skin left at its default thickness) are refused with no change; 1e-9 is accepted",
             "c4": "removing a skin takes its thickness out; an index outside the list is refused and changes nothing",
             "c5": "48 skins are accepted and the 49th refused; after a removal another one fits"},
    rest="skin thicknesses in the project's length units and their display, the maximum thickness of the wall that uses the composite, skin thickness changes on the wall in a section view, undo and redo",
    notes_oracle="a Python list model written from the clause texts")
row(A + "0202", test="FamCensusThirteenSkinMaterial", split="D8-ARCHICAD-SPLITB-7304", op="the skin list of the composite of bim8_misc.h",
    claims=["c1", "c2", "c3", "c4"],
    statement="Every skin of a composite carries the building material name it was given and keeps it in its place in the list (a name with spaces and digits too, the same material may be used by several skins); a skin with an empty material name is refused and leaves the composite as it was, and a skin is inserted at an index from 0 up to the number of skins (the end index appends, an index beyond it is refused).",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 11 skin scripts replayed on a Composite and compared with a Python list model",
    tol="flags, counts, names and types equal exactly; thicknesses within 1e-12",
    clauses={"c1": "each skin keeps its material name and place in the list, also names with spaces and digits and for an inserted skin",
             "c2": "an empty material name is refused (also in an empty composite) and nothing changes",
             "c3": "the same material may appear in several skins",
             "c4": "insertion at 0, at the end index and with no index (append) is accepted, one past the end is refused"},
    rest="the material catalogue, whether a named material exists in the project, the material's fill, colour and physical properties, and the choice of a material in a dialog",
    notes_oracle="a Python list model written from the clause texts")
row(A + "0203", test="FamCensusThirteenSkinSeparatorLine", split="D8-ARCHICAD-SPLITB-7305", op="the separator lines of the composite of bim8_misc.h",
    claims=["c1", "c2", "c3", "c4", "c5"],
    statement="The skins of a composite are separated by lines, one above every skin and one below the last (n skins have n + 1 lines, none for an empty composite), each with a line type and a pen, a new line being solid with pen 1; a line can be set to another type and pen by its index from 0 to n (other lines stay), an index outside that range, an empty line type and a pen below 1 are refused; inserting a skin at index i adds a default line above it so that the later lines (the bottom one too) move one place down, and removing a skin removes the line above it (the bottom line stays last, and removing the only skin removes all lines).",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 20 scripts replayed on a Composite and compared with a Python list model of skins and lines",
    tol="flags, counts, line types and pens equal exactly",
    clauses={"c1": "n skins have n + 1 lines, none for an empty composite, all solid with pen 1",
             "c2": "every line index 0 to n can be set to a line type and a pen and no other line changes",
             "c3": "an index below 0 or past n, an empty line type, pen 0 and negative pens are refused with no change; pen 1 is accepted",
             "c4": "inserting a skin adds a default line above it and moves the later lines down; appending keeps the bottom line at the bottom",
             "c5": "removing a skin removes the line above it; removing the last skin keeps the bottom line; removing the only skin removes all lines and a later skin gets default lines"},
    rest="the line type catalogue and the pen colours and weights, how the lines are drawn in a plan and section, end lines of skins and the composite's attribute dialog",
    notes_oracle="a Python list model written from the clause texts")
row(A + "0204", test="FamCensusThirteenSkinFinish", split="D8-ARCHICAD-SPLITB-7306", op="the skin type of the composite of bim8_misc.h",
    claims=["c1", "c2", "c3", "c4"],
    statement="A skin of a composite can be flagged as a finish skin (the surface layer, against core and other), when it is added or by setting the type of the skin at an index; the flag stays with its skin when other skins are inserted before it or removed, can be set back to another type, and only the skin at that index changes; an index outside the list is refused and changes nothing; a finish skin counts in the total thickness like any other.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 11 skin scripts replayed on a Composite and compared with a Python list model",
    tol="flags, types and counts equal exactly; thicknesses within 1e-12",
    clauses={"c1": "a skin created as a finish skin keeps the type, setting a skin to finish changes that skin only",
             "c2": "a skin type index below 0, at the count or in an empty composite is refused with no change",
             "c3": "a finish skin can be set back to core, and the flag stays with the skin through insertions and removals of other skins",
             "c4": "a finish skin counts in the total thickness"},
    rest="how a finish skin is treated by quantity take-off, by the intersection priority of walls and in the 3D and section display, and its filling in the plan view",
    notes_oracle="a Python list model written from the clause texts")
row(A + "0205", test="FamCensusThirteenSkinOther", split="D8-ARCHICAD-SPLITB-7307", op="the skin type of the composite of bim8_misc.h",
    claims=["c1", "c2", "c3", "c4"],
    statement="A skin of a composite that is neither core nor finish has the type other, which is the type of every skin added without a type; a core or finish skin can be set to other (other on an other skin changes nothing), the three types can sit side by side in one composite and each skin keeps its own, and an index outside the list is refused and changes nothing.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 11 skin scripts replayed on a Composite and compared with a Python list model",
    tol="flags, types and counts equal exactly; thicknesses within 1e-12",
    clauses={"c1": "a skin added without a type is of the type other",
             "c2": "core and finish skins set to other become other, and an other skin stays other; a skin created with other keeps it",
             "c3": "core, finish and other skins sit side by side and setting one changes that skin only",
             "c4": "a skin type index below 0 or at the count is refused with no change"},
    rest="how the type other is treated by quantity take-off and by the intersection priority, and the display of other skins in plan and section views",
    notes_oracle="a Python list model written from the clause texts")
row(A + "0191", test="FamCensusThirteenCameraFieldOfView", split="D8-ARCHICAD-SPLITB-7308", op="the pinhole camera field of view of outscape_view.h",
    claims=["c1", "c2", "c3", "c4", "c5"],
    statement="The field of view of a perspective camera follows from its focal length and the sensor: the horizontal angle across the sensor width is 2 atan(sensor width / (2 focal length)) (a 24 mm lens on a 36 mm sensor gives 73.74 degrees, 50 mm gives 39.60), a sensor of another width scales it accordingly, the vertical angle follows tan(vertical / 2) = tan(horizontal / 2) / aspect for the image aspect width / height, and the two conversions between the horizontal and vertical angle (in radians) are given by the same relation and are inverse to each other; the angle is in radians.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 8 lenses on a 36 mm sensor, 5 other sensors, 7 aspect ratios and 10 conversions, from the closed form 2 atan",
    tol="angles within 1e-12 rad (a 0.1 percent error of the 1.29 rad of a 24 mm lens is 1.3e-3, so a wrong term is caught)",
    clauses={"c1": "horizontal angle = 2 atan(36 / (2 focal length)) for 14, 18, 24, 35, 50, 85, 135 and 200 mm",
             "c2": "other sensor widths give 2 atan(sensor / (2 focal length))",
             "c3": "the vertical angle of a camera follows the horizontal angle and the aspect ratio (16:9, 3:2, 4:3, 1:1, 21:9, 5:4)",
             "c4": "vertical angle from a horizontal angle and an aspect: 2 atan(tan(h / 2) / aspect)",
             "c5": "horizontal angle from a vertical angle and an aspect: 2 atan(tan(v / 2) x aspect)"},
    rest="the camera settings dialog, the choice of units (degrees and lens presets), the relation to lens shift, roll and cropped sensors, and the view in the 3D window",
    notes_oracle="the closed form 2 atan(sensor / (2 f)) and tan(v/2) = tan(h/2) / aspect")
row(A + "0057", test="FamCensusThirteenSunToolPosition", split="D8-ARCHICAD-SPLITB-7309", op="the sun setting of outscape_sunpath.h and the solar position of outscape_calc.h",
    claims=["c1", "c2", "c3", "c6"],
    statement="The sun setting fixes the sun's position from the date, the clock time, the time zone offset (east positive), the daylight saving flag (one hour ahead of standard time) and the latitude and longitude (east positive): the elevation above the horizon and the azimuth from north clockwise, the declination, the equation of time in minutes and the hour angle equal, within 1e-7 (degrees or minutes), an independent Python implementation of the published low-accuracy solar series (Meeus, Astronomical Algorithms ch. 25) for places in both hemispheres, at sunrise, at night and in a polar summer, and, for dates from 1990 to 2060, agree within 0.015 degrees (on the sky) with a second, different model (the low-precision formulas of the Astronomical Almanac); the series is also evaluated exactly as published far from the year 2000 (1750 to 3000); daylight saving adds one hour to the zone offset and the same instant written in other zones gives the same position; the azimuth lies in 0 to under 360 and the hour angle within the half turn; with the sun exactly overhead or exactly underfoot (latitude equal to the declination, or its negative, at hour angle 0 or a half turn) the elevation is a real number, at least 89.99 or at most -89.99 degrees, however the last bits of the trigonometric functions fall.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): eight places with the sun at the zenith or the nadir, positions of both hemispheres, the far dates 1750 to 3000 and the years around 2000, zone and daylight saving cases, and declination, equation of time and hour angle cases, from sun_oracle_censusthirteen.py: the published series written independently, and the Astronomical Almanac low-precision formulas as a cross-check",
    tol="angles and the equation of time within 1e-7 of the independent implementation of the published series; elevation and azimuth within 0.015 degrees of the almanac model (the two models differ by at most 0.006 degrees on the probe set)",
    clauses={"c1": "elevation and azimuth for dates and places of both hemispheres equal the independent implementation of the published series (1e-7) and, for 1990 to 2060, the almanac model (0.015 degrees); also for dates from 1750 to 3000",
             "c2": "daylight saving adds one hour to the zone offset and the same instant in other zones gives the same position; times that cross midnight in universal time work",
             "c3": "declination, equation of time and hour angle equal the independent implementation; the azimuth stays in 0 to under 360 and the hour angle in the half turn each side of 0",
             "c6": "with the sun at the zenith or the nadir (found where the raw sine of the elevation falls an ulp outside -1..1) the elevation is not NaN and is at least 89.99 or at most -89.99 degrees, and equals the independent implementation"},
    rest="sunlight intensity and colour, the sun's light in the 3D window and in renders, shadows, sunrise and sunset times, refraction near the horizon, accuracy beyond 0.015 degrees and the sun settings dialog",
    notes_oracle="the published low-accuracy solar series written independently in Python, cross-checked with the Astronomical Almanac formulas")
row(A + "0463", test="FamCensusThirteenGlobalNorthDirection", split="D8-ARCHICAD-SPLITB-7310", op="the north angle of the sun setting in outscape_sunpath.h",
    claims=["c4", "c5", "c6"],
    statement="The north direction of a model is an angle, clockwise seen from above, from the model +y axis to true north; the direction of the sun in model space is the unit vector (sin A cos E, cos A cos E, sin E) with E the elevation and A the true azimuth plus the north angle, so that the up component does not depend on the north angle, a north angle of 90 puts north on +x, 180 on -y, 360 is the same as 0, negative angles turn the other way, and the vector has length 1 also for a sun below the horizon (negative up component) and for a sun exactly overhead or underfoot (up component within 1e-9 of 1 or -1, no component a NaN); the true position is an independent Python implementation of the published low-accuracy solar series, direction within 1e-9.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): 9 north angles (0, 90, 180, 270, 30, -45, 360, 123.4, 77 with daylight saving) and 4 sun heights, from the independently written published series, rotated by the angle",
    tol="components within 1e-9 of the independent implementation, length 1 within 1e-12",
    clauses={"c4": "the direction equals (sin(A + north) cos E, cos(A + north) cos E, sin E) for north angles 0, 90, 180, 270, 30, -45, 360, 123.4 and 77 and its length is 1",
             "c5": "a sun below the horizon (night, negative up component), high overhead and at the horizon is given the same way",
             "c6": "a sun exactly at the zenith or the nadir gives a direction without NaN, of length 1 and with up component near 1 or -1, for a north angle of 20 degrees"},
    rest="the north direction in plans and 3D views, its on-screen compass, entry in the project location dialog and the sign convention seen from other programs",
    notes_oracle="the published low-accuracy solar series written independently in Python, rotated by the north angle")
row(A + "0062", test="FamCensusThirteenWallInclination", split="D8-ARCHICAD-SPLITB-7311", op="the leaning wall of sq30_bimarch2_calc.h (DoubleSlantedWall)",
    claims=["c1", "c2", "c3", "c4", "c5"],
    statement="A wall whose faces lean from the vertical by angles (positive towards the inside) has the plan thickness at the top bottom + height x (tan inside - tan outside), the cross-section area height x (bottom + top) / 2 and the volume length x area; with equal angles the faces stay parallel (thickness unchanged, area height x bottom), an outside lean alone thins the wall towards the top and an inside lean alone thickens it, the faces meet at the height bottom / (tan outside - tan inside) when the outside leans more, and the thickness at right angles to the outside face at the bottom is bottom x cos(outside); a length, height or bottom thickness that is not above zero, an angle of 90 degrees or more in size (also for a very low wall) and a top thickness below zero are refused.",
    corpus="fam_censusthirteen_tests.cpp with data/fam_censusthirteen_data.h (gen_censusthirteen.py): walls from tangent geometry: vertical, parallel faces at 10, 30, 45 and -5 degrees, single and double leans, meeting faces, refusals, a length, height and bottom thickness of 1e-9, angles of 89.9 and 89.99999 degrees in both signs on both faces, and tops of about -1e-9 (refused) and +1e-9 (accepted)",
    tol="lengths, areas and volumes within 1e-12 relative to their size (absolute 1e-9)",
    clauses={"c1": "equal lean of both faces keeps the thickness, area = height x bottom and volume = length x area, with 0, 10, 30, 45 and -5 degrees",
             "c2": "an outside lean alone, or larger than the inside lean, thins the wall at the top by height x tan difference, with the meeting height bottom / (tan outside - tan inside)",
             "c3": "an inside lean alone, or an outward lean of the outside face, thickens the wall; the faces do not meet",
             "c4": "meeting faces, and the thickness at right angles to the outside face = bottom x cos(outside)",
             "c5": "length, height or bottom not above 0 and angles of +-90 degrees are refused; 89.9 degrees is accepted; a top below 0 is refused and a top just above 0 accepted"},
    rest="wall inclination in the settings dialog, the display of leaning walls in plan, section and 3D, the junctions with other walls and slabs, composite walls and walls with a curved plan",
    notes_oracle="tangent geometry of two leaning faces")


def tolerance_for(rid):
    return {"class": "TOLERANCE", "threshold": ROWS[rid]["tol"]}


# ------------------------------------------------------------------------------------------------------------------ emit
def emit():
    data, tests = [], []
    D = data.append
    D("// GENERATED by tools/xo/family_harness/gen_censusthirteen.py - do not edit; regenerate with the script.")
    D("// Case tables of the census13 family. Every expected value comes from the Python oracles named in the generator (complex rotation, list model, closed forms, almanac sun model).")
    D("#pragma once")
    D("")
    D("#include <limits>")
    D("#include <vector>")
    D("")
    D('#include "../fam_censusthirteen_types.h"')
    D("")
    D("namespace fam_censusthirteen {")
    D("")
    rect, rot, sl = slab_rows()
    for name, lst in (("k_rect", rect), ("k_rot", rot)):
        D("inline const std::vector<OutlineCase> %s = {" % name)
        for lab, cl, kind, a, v in lst:
            tol = "1e-12"
            D("    {%s, %s, %d, {%s}, {%s}, %s}," % (q(lab), q(cl), kind, ", ".join(d(x) for x in a), ", ".join("{%s, %s}" % (d(p[0]), d(p[1])) for p in v), "0.0" if name == "k_rect" else tol))
        D("};")
        D("")
    D("inline const std::vector<SlabCase> k_slab = {")
    for lab, cl, kind, a, t, ref, rz, refuse, v in sl:
        D("    {%s, %s, %d, {%s}, %s, %d, %s, %s, %s, %s, %s, %s, %s, 1e-12}," % (q(lab), q(cl), kind, ", ".join(d(x) for x in a), d(t), ref, d(rz), "true" if refuse else "false", d(v[0]), d(v[1]), d(v[2]), d(v[3]), d(v[4])))
    D("};")
    D("")
    comp_names = {A + "0201": "k_thick", A + "0202": "k_material", A + "0203": "k_line", A + "0204": "k_finish", A + "0205": "k_other"}
    comp_counts = {}
    for rid, nm in comp_names.items():
        D("inline const std::vector<CompositeCase> %s = {" % nm)
        for lab, cl, ops, res, m, tot in composite_cases(rid):
            ops_s = ", ".join("{%d, %s, %s, %d, %d, %s, %d, %s}" % (k, q(mat), d(t), typ, idx, q(lt), pen, "true" if r else "false") for (k, mat, t, typ, idx, lt, pen), r in zip(ops, res))
            sk = ", ".join("{%s, %s, %d}" % (q(s[0]), d(s[1]), s[2]) for s in m.skins)
            ln = ", ".join("{%s, %d}" % (q(l[0]), l[1]) for l in m.lines)
            D("    {%s, %s, {%s}, {%s}, {%s}, %s}," % (q(lab), q(cl), ops_s, sk, ln, d(tot)))
        D("};")
        D("")
        comp_counts[rid] = len(COMPOSITES[rid])
    D("inline const std::vector<FovCase> k_fov = {")
    for lab, cl, kind, f, s, a, ang, want in fov_cases():
        D("    {%s, %s, %d, %s, %s, %s, %s, %s, 1e-12}," % (q(lab), q(cl), kind, d(f), d(s), d(a), d(ang), d(want)))
    D("};")
    D("")
    D("inline const std::vector<SunCase> k_sun = {")
    for lab, cl, y, m, dd, clock, tz, dst, lat, lon, north, o, dv, alm in sun_cases():
        D("    {%s, %s, %d, %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, {%s}, 1e-7, 1e-7, 1e-9, %s}," % (
            q(lab), q(cl), y, m, dd, d(clock), d(tz), "true" if dst else "false", d(lat), d(lon), d(north), d(o["dec"]), d(o["eot"]), d(o["ha"]), d(o["el"]), d(o["az"]), d(alm["el"]), d(alm["az"]), ", ".join(d(x) for x in dv), "0.015" if 1990 <= y <= 2060 else "-1.0"))
    D("};")
    D("")
    D("inline const std::vector<SlantCase> k_slant = {")
    for lab, cl, L, H, b, o, i, refuse, v in slant_cases():
        D("    {%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, 1e-9}," % (
            q(lab), q(cl), d(L), d(H), d(b), d(o), d(i), "true" if refuse else "false", d(v[0]), d(v[1]), d(v[2]), "true" if v[3] else "false", d(v[4]), d(v[5])))
    D("};")
    D("")
    D("}  // namespace fam_censusthirteen")
    D("")

    T = tests.append
    T("// GENERATED by tools/xo/family_harness/gen_censusthirteen.py - do not edit; regenerate with the script.")
    T("// One registered test per Register row; each runs only its own row's cases from data/fam_censusthirteen_data.h through fam_censusthirteen_support.h.")
    T('#include "data/fam_censusthirteen_data.h"')
    T('#include "fam_censusthirteen_support.h"')
    T('#include "test_registry.h"')
    T("")
    calls = {
        A + "0087": [("c1", "CheckOutline", "k_rect"), ("c2", "CheckSlab", "k_slab"), ("c3", "CheckSlab", "k_slab"), ("c4", "CheckSlab", "k_slab")],
        A + "0088": [("c1", "CheckOutline", "k_rot"), ("c2", "CheckSlab", "k_slab"), ("c3", "CheckSlab", "k_slab"), ("c4", "CheckSlab", "k_slab")],
        A + "0201": [(c, "CheckComposite", "k_thick") for c in ("c1", "c2", "c3", "c4", "c5")],
        A + "0202": [(c, "CheckComposite", "k_material") for c in ("c1", "c2", "c3", "c4")],
        A + "0203": [(c, "CheckComposite", "k_line") for c in ("c1", "c2", "c3", "c4", "c5")],
        A + "0204": [(c, "CheckComposite", "k_finish") for c in ("c1", "c2", "c3", "c4")],
        A + "0205": [(c, "CheckComposite", "k_other") for c in ("c1", "c2", "c3", "c4")],
        A + "0191": [("c1", "CheckFov", "k_fov"), ("c2", "CheckFov", "k_fov"), ("c3", "CheckFov", "k_fov"), ("c4", "CheckFov", "k_fov"), ("c5", "CheckFov", "k_fov")],
        A + "0057": [("c1", "CheckSunPosition", "k_sun"), ("c2", "CheckSunPosition", "k_sun"), ("c3", "CheckSunPosition", "k_sun"), ("c6", "CheckSunPosition", "k_sun"), ("c6", "CheckSunPole", "k_sun")],
        A + "0463": [("c4", "CheckSunDirection", "k_sun"), ("c5", "CheckSunDirection", "k_sun"), ("c6", "CheckSunDirection", "k_sun")],
        A + "0062": [(c, "CheckSlant", "k_slant") for c in ("c1", "c2", "c3", "c4", "c5")],
    }
    # the slab rows share the slab table, so each row gets only the cases of its own kind through a row filter in the case label groups
    for rid, lst in calls.items():
        T("D8_EXTRA_TEST(%s) {" % ROWS[rid]["test"])
        seen_cl = set()
        for cl, fn, tbl in lst:
            if cl not in seen_cl:
                T("  // clause: %s %s" % (rid, cl))
                seen_cl.add(cl)
            if fn == "CheckSlab":
                kind = 0 if rid.endswith("0087") else 1
                T('  fam_censusthirteen::CheckSlabKind("%s", fam_censusthirteen::%s, "%s", %d);' % (rid, tbl, cl, kind))
            elif fn in ("CheckSunPosition", "CheckSunDirection", "CheckSunPole"):
                T('  fam_censusthirteen::%s("%s", fam_censusthirteen::%s, "%s");' % (fn, rid, tbl, cl))
            else:
                T('  fam_censusthirteen::%s("%s", fam_censusthirteen::%s, "%s");' % (fn, rid, tbl, cl))
        T("}")
        T("")
    return "\n".join(data), "\n".join(tests), calls


def rows_json(calls):
    out = []
    _, _, sl = slab_rows()
    counts = {}
    for rid, r in ROWS.items():
        n = None
        groups = {}
        if rid in (A + "0087", A + "0088"):
            kind = 0 if rid.endswith("0087") else 1
            cases = [(lab, cl) for lab, cl, k, a, v in (slab_rows()[0] if kind == 0 else slab_rows()[1])]
            cases += [(lab, cl) for lab, cl, k, a, t, ref, rz, refuse, v in sl if k == kind]
        elif rid.startswith(A + "02"):
            cases = [(lab, cl) for lab, cl, ops in COMPOSITES[rid]]
        elif rid.endswith("0191"):
            cases = [(c[0], c[1]) for c in fov_cases()]
        elif rid.endswith("0057"):
            cases = [(c[0], c[1]) for c in sun_cases() if c[1] in ("c1", "c2", "c3", "c6")]
        elif rid.endswith("0463"):
            cases = [(c[0], c[1]) for c in sun_cases() if c[1] in ("c4", "c5", "c6")]
        else:
            cases = [(c[0], c[1]) for c in slant_cases()]
        for lab, cl in cases:
            groups[cl] = groups.get(cl, 0) + 1
        total = sum(groups.values())
        gtxt = ", ".join("%s %d" % (k, groups[k]) for k in sorted(groups))
        corpus = r["corpus"]
        out.append({
            "id": rid, "split_id": r["split"], "test": "extra::" + r["test"], "program": "archicad", "op": r["op"], "statement": r["statement"],
            "corpus": corpus + " - %d cases in %d clause groups (%s)" % (total, len(groups), gtxt),
            "tolerance": tolerance_for(rid),
            "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
            "rest": r["rest"],
            "notes": "P2 census13 2026-12-30: test extra::%s in dino8-kernel/tests/extra/fam_censusthirteen_tests.cpp, tables from tools/xo/family_harness/gen_censusthirteen.py (oracle: %s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
                r["test"], r["notes_oracle"], ", ".join(sorted(r["clauses"])), r["op"], r["split"]),
        })
    return out


def main():
    data, tests, calls = emit()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusthirteen_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusthirteen_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusthirteen_rows.json"): json.dumps(rows_json(calls), indent=1, ensure_ascii=False) + "\n",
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
    sys.exit(bad)


if __name__ == "__main__":
    main()
