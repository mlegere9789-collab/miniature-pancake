#!/usr/bin/env python3
"""Oracle generator of the census43 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusfortythree_data.h, dino8-kernel/tests/extra/fam_censusfortythree_tests.cpp and
tools/xo/family_harness/censusfortythree_rows.json. `--check` fails when a committed output differs.

The family: 60 Rhino census rows about settings and command options, rewritten into measurable clauses of a typed settings model
(dino8-kernel/include/dino8/kernel/option_settings_census43.h): the entry exists with a declared kind, range or words and default;
only declared values are accepted (canonical text kept); every other value is refused with a message that names the entry and changes nothing;
a saved text reloads to the same value; undo and redo restore it; and, for some entries, a closed-form effect.

Oracle (nothing here calls the C++): the SPEC table below is written from the row texts in this script's own words and is compared field by field
with the table of the implementation. Accepted and refused inputs are derived from the spec by rules written here (range edges on both sides,
word near misses, digit-count limits ...). Effects: Python math (pow, tan, sin, cos, hypot), fractions.Fraction and decimal.Decimal for the
distance text, a plain product for pixel counts. Nothing claims equality with any other program: that part is the open remainder rows.
"""
import json
import math
import os
import re
import sys
from decimal import Decimal, ROUND_HALF_EVEN
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfortythree"
BOOL, INT, REAL, CHOICE, COLOR, TEXT, INTPAIR, REALLIST, POINT3 = range(9)
KIND_NAME = {BOOL: "a switch", INT: "a whole number", REAL: "a decimal number", CHOICE: "a word", COLOR: "a colour", TEXT: "a text",
             INTPAIR: "a pair of whole numbers", REALLIST: "a list of lengths", POINT3: "a point"}

# key -> (kind, lo, hi, lo_excl, hi_excl, choices, default)
SPEC = {}


def spec(key, kind, lo=0.0, hi=0.0, lo_excl=False, hi_excl=False, choices="", default=""):
    SPEC[key] = (kind, float(lo), float(hi), lo_excl, hi_excl, choices, default)


spec("app.language", CHOICE, choices="en|de|fr|es|it|pt|ja|zh|ko|ru", default="en")
spec("view.background", COLOR, 0, 255, default="255,255,255")
spec("select.color", COLOR, 0, 255, default="255,255,0")
spec("view.crosshair.color", COLOR, 0, 255, default="255,0,0")
spec("mouse.doubleclick", CHOICE, choices="properties|edit|select-similar|none", default="properties")
spec("smarttrack.tangent-perp", BOOL, default="on")
spec("view.autopan", BOOL, default="off")
spec("file.save-small", BOOL, default="off")
spec("tolerance.relative", REAL, 0, 1, True, False, default="0.0001")
spec("distance.display", CHOICE, choices="decimal|fractional|feet-inches", default="decimal")
spec("distance.precision", INT, 0, 8, default="3")
spec("site.north", REAL, 0, 360, False, True, default="0")
spec("site.latitude", REAL, -90, 90, default="0")
spec("site.longitude", REAL, -180, 180, default="0")
spec("site.elevation", REAL, -12000, 9000, default="0")
spec("grid.minor", INT, 1, 100, default="5")
spec("grid.axes", BOOL, default="on")
spec("mesh.min-edge", REAL, 0, 1000, default="0.0001")
spec("dim.text-height", REAL, 0, 1000, True, False, default="1")
spec("dim.arrow-size", REAL, 0, 1000, True, False, default="1")
spec("dim.ext-extension", REAL, 0, 1000, default="0.125")
spec("dim.ext-offset", REAL, 0, 1000, default="0.0625")
spec("dim.baseline-spacing", REAL, 0, 1000, True, False, default="3")
spec("dim.text-align", CHOICE, choices="above-line|in-line|horizontal", default="above-line")
spec("dim.tolerance", CHOICE, choices="none|symmetric|deviation|limits", default="none")
spec("dim.mask", BOOL, default="off")
spec("dim.font", TEXT, default="Sans")
spec("dim.text-color", COLOR, 0, 255, default="0,0,0")
spec("dim.mask-offset", REAL, 0, 1000, default="0.25")
spec("hatch.rotation", REAL, 0, 360, False, True, default="0")
spec("linetype.segments", REALLIST, 0, 1000000, True, False, default="4,2")
spec("render.resolution", INTPAIR, 1, 16384, default="1920,1080")
spec("render.exposure", REAL, -10, 10, default="0")
spec("render.gamma", REAL, 0, 10, True, False, default="2.2")
spec("display.backface", CHOICE, choices="show|hide|wireframe|tinted", default="show")
spec("camera.location", POINT3, -1e9, 1e9, default="0,0,10")
spec("camera.target", POINT3, -1e9, 1e9, default="0,0,0")
spec("offset.corner", CHOICE, choices="sharp|round|smooth|chamfer", default="sharp")
spec("extrude.taper", REAL, -90, 90, True, True, default="0")
spec("loft.style", CHOICE, choices="normal|loose|tight|straight|developable|uniform", default="normal")
spec("hatch.pattern", CHOICE, choices="solid|hatch1|hatch2|hatch3|dash|grid|grid60|plus|squares", default="solid")
spec("dim.arrowhead", CHOICE, choices="solid-triangle|dot|tick|short-triangle|open-arrow|rectangle|long-triangle|long-open-arrow",
     default="solid-triangle")

# ------------------------------------------------------------------------------------------------------------------ rows
# (id, test suffix, keys, effect names, short name)  effect names: tol dist north grid hatchrot pattern pixels exposure gamma taper camera
SETTING_ROWS = [
    ("0005", "Language", ["app.language"], []),
    ("0007", "BackgroundColor", ["view.background"], []),
    ("0009", "SelectionColor", ["select.color"], []),
    ("0011", "CrosshairColor", ["view.crosshair.color"], []),
    ("0012", "DoubleClickAction", ["mouse.doubleclick"], []),
    ("0015", "SmartTrackTangentPerpendicular", ["smarttrack.tangent-perp"], []),
    ("0018", "AutoPan", ["view.autopan"], []),
    ("0023", "SaveSmall", ["file.save-small"], []),
    ("0033", "RelativeTolerance", ["tolerance.relative"], ["tol"]),
    ("0034", "DistanceDisplayMode", ["distance.display", "distance.precision"], ["dist"]),
    ("0036", "NorthDirection", ["site.north"], ["north"]),
    ("0037", "ModelLatitude", ["site.latitude"], []),
    ("0038", "ModelLongitude", ["site.longitude"], []),
    ("0039", "ModelElevation", ["site.elevation"], []),
    ("0040", "MinorGridLines", ["grid.minor"], ["grid"]),
    ("0042", "GridAxes", ["grid.axes"], []),
    ("0046", "MeshMinimumEdge", ["mesh.min-edge"], []),
    ("0052", "DimTextHeight", ["dim.text-height"], []),
    ("0053", "DimArrowSize", ["dim.arrow-size"], []),
    ("0055", "DimExtensionLength", ["dim.ext-extension"], []),
    ("0056", "DimExtensionOffset", ["dim.ext-offset"], []),
    ("0057", "DimBaselineSpacing", ["dim.baseline-spacing"], []),
    ("0058", "DimTextAlignment", ["dim.text-align"], []),
    ("0063", "DimTolerance", ["dim.tolerance"], []),
    ("0065", "DimTextMask", ["dim.mask"], []),
    ("0066", "DimFont", ["dim.font"], []),
    ("0067", "DimTextColor", ["dim.text-color"], []),
    ("0070", "DimMaskOffset", ["dim.mask-offset"], []),
    ("0071", "HatchRotation", ["hatch.rotation"], ["hatchrot"]),
    ("0072", "LinetypeSegments", ["linetype.segments"], ["pattern"]),
    ("0073", "RenderResolution", ["render.resolution"], ["pixels"]),
    ("0076", "RenderExposure", ["render.exposure"], ["exposure"]),
    ("0077", "RenderGamma", ["render.gamma"], ["gamma"]),
    ("0405", "BackfaceDisplay", ["display.backface"], []),
    ("0421", "CameraLocation", ["camera.location"], ["camera"]),
    ("0422", "CameraTarget", ["camera.target"], ["camera"]),
    ("0442", "OffsetCornerStyle", ["offset.corner"], []),
    ("0468", "ExtrudeTaperAngle", ["extrude.taper"], ["taper"]),
]
# (id, test suffix, key, word, effect)
VALUE_ROWS = [
    ("0550", "DistanceDecimal", "distance.display", "decimal", "dist"),
    ("0551", "DistanceFractional", "distance.display", "fractional", "dist"),
    ("0552", "DistanceFeetInches", "distance.display", "feet-inches", "dist"),
    ("0444", "LoftNormal", "loft.style", "normal", None),
    ("0445", "LoftLoose", "loft.style", "loose", None),
    ("0446", "LoftTight", "loft.style", "tight", None),
    ("0447", "LoftStraight", "loft.style", "straight", None),
    ("0448", "LoftDevelopable", "loft.style", "developable", None),
    ("0449", "LoftUniform", "loft.style", "uniform", None),
    ("0553", "HatchSolid", "hatch.pattern", "solid", None),
    ("0554", "HatchHatch1", "hatch.pattern", "hatch1", None),
    ("0555", "HatchHatch2", "hatch.pattern", "hatch2", None),
    ("0556", "HatchHatch3", "hatch.pattern", "hatch3", None),
    ("0557", "HatchDash", "hatch.pattern", "dash", None),
    ("0558", "HatchGrid", "hatch.pattern", "grid", None),
    ("0559", "HatchGrid60", "hatch.pattern", "grid60", None),
    ("0560", "HatchPlus", "hatch.pattern", "plus", None),
    ("0561", "HatchSquares", "hatch.pattern", "squares", None),
    ("0562", "ArrowSolidTriangle", "dim.arrowhead", "solid-triangle", None),
    ("0563", "ArrowDot", "dim.arrowhead", "dot", None),
    ("0564", "ArrowTick", "dim.arrowhead", "tick", None),
    ("0565", "ArrowShortTriangle", "dim.arrowhead", "short-triangle", None),
]


# ------------------------------------------------------------------------------------------------------------------ helpers
def cstr(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif 0x20 <= o <= 0x7E:
            out.append(ch)
        else:
            for b in ch.encode("utf-8"):
                out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def dbl(v):
    s = repr(float(v))
    if s in ("inf", "-inf", "nan"):
        raise ValueError("no non-finite numbers in tables")
    return s


def g15(v):
    v = float(v)
    if v == 0:
        v = 0.0
    return "%.15g" % v


def step(b):
    return 1e-6 if abs(b) < 1e4 else abs(b) * 1e-3


JUNK_REAL = ["", "abc", "1e999", "nan", "inf", "0x10", " 1", "1 ", "1,5", "--1", "1e", "1.5.2", "+", "."]


def real_ok(s, sp):
    """independent validator written for the oracle: the accepted form is digits, sign, point and exponent only"""
    kind, lo, hi, lo_x, hi_x = sp[:5]
    if not re.fullmatch(r"[-+0-9.eE]+", s):
        return None
    try:
        v = float(s)
    except ValueError:
        return None
    if math.isinf(v) or math.isnan(v):
        return None
    if v < lo or (lo_x and v == lo) or v > hi or (hi_x and v == hi):
        return None
    return g15(v)


def samples(key):
    kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
    sp = SPEC[key]
    valid, invalid = [], []

    def add_valid(text, canon=None):
        if canon is None:
            canon = text
        valid.append((text, canon))

    if kind == BOOL:
        add_valid("on")
        add_valid("off")
        invalid += ["On", "ON", "true", "1", "", "on ", "yes", "off,on", "0"]
    elif kind == INT:
        a, b = int(lo), int(hi)
        for v in sorted({a, b, (a + b) // 2, a + 1, b - 1}):
            add_valid(str(v))
        add_valid("%09d" % (a + 1 if a + 1 <= b else a), str(a + 1 if a + 1 <= b else a))
        if a <= 0 <= b:
            add_valid("-0", "0")
        invalid += [str(a - 1), str(b + 1), "", "-", "+1", "1.0", "1e2", " 1", "1 ", "0x1", "1234567890", "abc"]
        if a <= 1 <= b:
            invalid.append("0000000001")
        elif a <= 0 <= b:
            invalid.append("0000000000")
    elif kind == REAL:
        mid = (lo + hi) / 2.0
        inside = [mid, lo + (hi - lo) * 0.1, lo + (hi - lo) * 0.9, lo + step(lo), hi - step(hi)]
        if not lo_x:
            inside.append(lo)
        if not hi_x:
            inside.append(hi)
        seen = set()
        for v in inside:
            c = real_ok(g15(v), sp)
            assert c is not None, (key, v)
            if c not in seen:
                seen.add(c)
                add_valid(g15(v), c)
        pos = [v for v in (mid, lo + (hi - lo) * 0.9, hi - step(hi)) if v > 0][0]
        add_valid("+" + g15(pos), real_ok(g15(pos), sp))
        for fr in (0.1234, 0.7777):
            lt, lc = long_text(sp, fr)
            add_valid(lt, lc)
        add_valid("%.6e" % mid, real_ok("%.6e" % mid, sp))
        if lo <= 0 <= hi and not (lo_x and lo == 0) and not (hi_x and hi == 0):
            add_valid("-0", "0")
            add_valid("-0.0", "0")
        invalid += [g15(lo - step(lo)), g15(hi + step(hi))]
        if lo_x:
            invalid.append(g15(lo))
        if hi_x:
            invalid.append(g15(hi))
        invalid += JUNK_REAL
    elif kind == CHOICE:
        words = choices.split("|")
        for w in words:
            add_valid(w)
        extra = [words[0].upper(), words[0] + " ", words[0][:-1], "", "x-unknown", words[0] + "|" + words[1], words[1] + "x", " " + words[1]]
        invalid += [e for e in extra if e not in words]
    elif kind == COLOR:
        for t, c in [("0,0,0", None), ("255,255,255", None), ("12,34,56", None), ("007,8,9", "7,8,9"), ("-0,0,0", "0,0,0"), ("0,255,0", None),
                     ("0,0,255", None)]:
            add_valid(t, c)
        invalid += ["256,0,0", "0,256,0", "0,0,256", "-1,0,0", "1,2", "1,2,3,4", "a,b,c", "1,2,", "", ",,", "1.5,2,3", " 1,2,3", "1, 2,3",
                    "0000000000,0,0"]
    elif kind == TEXT:
        for t in ["A", "Sans", "x" * 64, "a=b c", "~", " ", "Arial Narrow"]:
            add_valid(t)
        invalid += ["", "x" * 65, "tab\t", "del\x7f", "line\nfeed", "caf\u00e9", "\x1f", "ctl\x01"]
    elif kind == INTPAIR:
        a, b = int(lo), int(hi)
        for t, c in [("%d,%d" % (a, a), None), ("%d,%d" % (b, b), None), ("1920,1080", None), ("640,480", None), ("007,8", "7,8"),
                     ("%d,%d" % (a, b), None), ("%d,%d" % (b, a), None)]:
            add_valid(t, c)
        invalid += ["%d,1" % (a - 1), "1,%d" % (a - 1), "%d,1" % (b + 1), "1,%d" % (b + 1), "5", "1,2,3", "a,b", "1,", ",1", "1.5,2", "1234567890,1", "-1,5", ""]
    elif kind == REALLIST:
        for t in ["4,2", "1,2,3,4", "0.5,0.25", "1000000,1", "1e-6,1e-6", ",".join(["1"] * 16), "007,2", "10,1,0.5,2.5"]:
            parts = t.split(",")
            add_valid(t, ",".join(real_ok(p, sp) for p in parts))
        lts = [long_text(sp, fr) for fr in (0.1234, 0.5678, 0.9012, 0.3456)]
        add_valid(",".join(t for t, _ in lts), ",".join(c for _, c in lts))
        invalid += ["4", "1,2,3", "", ",".join(["1"] * 18), "0,1", "1,0", "-1,2", "1000001,1", "1,x", "1,2,", ",1", " 1,2", "1,2,3,4,5"]
    elif kind == POINT3:
        for t in ["0,0,0", "1.5,-2,3", "1000000000,-1000000000,0", "-0,0,0", "1e9,-1e9,0.5", "3,4,0", "-1,2,-3"]:
            add_valid(t, ",".join(real_ok(p, sp) for p in t.split(",")))
        lts = [long_text(sp, fr) for fr in (0.1234, 0.5678, 0.9012)]
        add_valid(",".join(t for t, _ in lts), ",".join(c for _, c in lts))
        invalid += ["1001000000,0,0", "0,-1001000000,0", "1,2", "1,2,3,4", "a,0,0", "1,2,nan", "1,2,", "", ",,", "1,2,inf"]
    # the first two valid samples differ from each other and from the default
    first = []
    seen = {default}
    for t, c in valid:
        if c not in seen:
            seen.add(c)
            first.append((t, c))
        if len(first) == 2:
            break
    if len(first) == 1 and kind == BOOL:
        first.append((default, default))  # a switch has one other word only: the second sample is the default itself
    assert len(first) == 2, key
    rest = [x for x in valid if x not in first]
    # drop refused texts that the independent validator would in fact accept
    return first + rest, invalid


def long_text(sp, frac):
    """a text of 17 significant digits inside the range of a real entry whose canonical 15-digit text differs from the 12, 13, 14 and 16 digit
    texts of the same number (so a canonical form of any other digit count is told apart); the canonical text comes from the independent validator"""
    kind, lo, hi, lo_x, hi_x = sp[:5]
    for k in range(40):
        f = frac + k * 0.6180339887498949 + 0.1234567890123456 * math.sqrt(2)
        v = lo + (hi - lo) * (f - math.floor(f))
        t = "%.17g" % v
        canon = real_ok(t, sp)
        if canon is None or "e" in t:
            continue
        x = float(t)
        if all("%%.%dg" % n % x != canon for n in (12, 13, 14, 16, 17)) and len(canon.replace("-", "").replace(".", "").lstrip("0")) == 15:
            return t, canon
    raise AssertionError(("no long-digit sample", lo, hi, frac))


def near_misses(key, word):
    words = SPEC[key][5].split("|")
    cand = [word.upper(), word + " ", " " + word, word[:-1], word + "s", word[0].upper() + word[1:], word + ",x"]
    out = []
    for c in cand:
        if c not in words and c != word and c not in out:
            out.append(c)
    return out


# ------------------------------------------------------------------------------------------------------------------ effects
def dist_text(inches, mode, p):
    if mode == "decimal":
        q = Decimal(inches).quantize(Decimal(1).scaleb(-p), rounding=ROUND_HALF_EVEN)
        return format(q, "f")
    denom = 2 ** p
    units = math.floor(abs(Fraction(inches)) * denom + Fraction(1, 2))
    sign = "-" if inches < 0 and units > 0 else ""
    whole, rem = divmod(units, denom)
    frac = Fraction(rem, denom)
    ftxt = "%d/%d" % (frac.numerator, frac.denominator)
    if mode == "fractional":
        if rem == 0:
            return "%s%d" % (sign, whole)
        if whole == 0:
            return sign + ftxt
        return "%s%d %s" % (sign, whole, ftxt)
    feet, inch = divmod(whole, 12)
    return "%s%d'-%d%s\"" % (sign, feet, inch, "" if rem == 0 else " " + ftxt)


def dist_cases():
    out = []
    vals = [(0.0, "zero"), (0.5, "half"), (1.5, "one and a half"), (3.25, "quarter"), (12.0, "one foot"), (13.5, "foot and a half"),
            (24.75, "two feet"), (100.3, "long"), (-2.75, "negative"), (-0.001, "negative rounding to zero"), (11.99, "carry to a foot"),
            (0.125, "tie at 1/4"), (0.375, "tie at 3/4 of 1/2"), (-0.125, "negative tie"), (0.0625, "sixteenth"), (35.9375, "just under three feet"),
            (12.03125, "foot and a thirty-second")]
    for mode in ("decimal", "fractional", "feet-inches"):
        for p in (0, 2, 4, 8):
            for v, name in vals:
                if mode == "decimal" and abs((abs(v) * 10 ** p) % 1 - 0.5) < 1e-9:
                    continue  # a decimal tie depends on the C library's rounding of exact halves; the fraction modes pin ties instead
                out.append(("%s %s p%d" % (mode, name, p), v, mode, str(p), dist_text(v, mode, p)))
    return out


def scalar_cases(effect):
    out = []
    if effect == "tol":
        for t in ("0.0001", "1", "0.5", "1e-6", "0.00125"):
            for size in (1000.0, 0.37, 25.4):
                out.append(("rel %s size %g" % (t, size), t, size, float(g15(float(t))) * size))
    elif effect == "exposure":
        for t in ("-10", "-1", "0", "0.5", "2", "10"):
            out.append(("stops %s" % t, t, 0.0, 2.0 ** float(t)))
    elif effect == "gamma":
        for t in ("2.2", "1", "0.45", "10", "0.1"):
            for lin in (0.0, 0.18, 0.5, 1.0):
                out.append(("gamma %s linear %g" % (t, lin), t, lin, lin ** (1.0 / float(t))))
    elif effect == "taper":
        for t in ("0", "15", "-30", "44.999", "-89.5"):
            for h in (10.0, 2.5):
                out.append(("angle %s height %g" % (t, h), t, h, h * math.tan(math.radians(float(t)))))
    return out


def angle_cases(effect):
    out = []
    if effect == "north":
        for t in ("0", "90", "180", "270", "359.9", "45"):
            a = math.radians(float(t))
            out.append(("north %s" % t, t, math.sin(a), math.cos(a)))
    else:
        for t in ("0", "30", "90", "135", "359.999"):
            a = math.radians(float(t))
            out.append(("rotation %s" % t, t, math.cos(a), math.sin(a)))
    return out


def grid_cases():
    out = []
    for d in (1, 5, 10, 4):
        for cells in (1, 3, 6):
            count = cells * d + 1
            major = [i * d for i in range(cells + 1)]
            minor = [i for i in range(1, min(count, 2 * d + 2)) if i % d != 0][:5]
            out.append(("divisions %d cells %d" % (d, cells), str(d), cells, count, major[:5], minor))
    return out


def list_cases():
    out = []
    for t in ("4,2", "1,2,3,4", "0.5,0.25", "10,1,0.5,2.5", "1e-3,1e-3", "007,2"):
        nums = [float(p) for p in t.split(",")]
        out.append(("segments %s" % t, t, ",".join(g15(n) for n in nums), math.fsum(nums)))
    return out


def pixel_cases():
    out = []
    for t in ("1920,1080", "1,1", "16384,16384", "640,480", "007,0008", "1,16384"):
        w, h = [int(p) for p in t.split(",")]
        out.append(("resolution %s" % t, t, w * h))
    return out


def camera_cases():
    out = []
    for loc, tgt in (("0,0,10", "0,0,0"), ("3,4,0", "0,0,0"), ("1.5,-2,3", "-1,2,-3"), ("0,0,0", "0,0,0"), ("1e9,0,0", "-1e9,0,0")):
        a = [float(p) for p in loc.split(",")]
        b = [float(p) for p in tgt.split(",")]
        out.append(("%s to %s" % (loc, tgt), loc, tgt, math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))))
    return out


# ------------------------------------------------------------------------------------------------------------------ statements
def load_register():
    """the register rows; CENSUS43_BASE_REGISTER names a copy of the register file before apply_register_censusfortythree.py rewrote it"""
    rows = {}
    path = os.environ.get("CENSUS43_BASE_REGISTER") or os.path.join(ROOT, "parity", "register", "rhino", "CENSUS.jsonl")
    for line in open(path, encoding="utf-8"):
        if line.strip():
            r = json.loads(line)
            rows[r["id"]] = r
    return rows


BASE_NAMES = None


def name_what(stmt, rid):
    """name and description of the original statement; once the register holds the rewritten statement they come from base_name/base_what
    of censusfortythree_rows.json (written by an earlier run against the base register), so --check works at the tip"""
    global BASE_NAMES
    m = re.match(r"Dino 8 provides the (.*?) (?:setting|command option|option) that does the following: (.*)\.$", stmt)
    if m:
        return m.group(1), m.group(2)
    if BASE_NAMES is None:
        BASE_NAMES = {}
        path = os.path.join(ROOT, "tools", "xo", "family_harness", "censusfortythree_rows.json")
        if os.path.exists(path):
            for r in json.load(open(path, encoding="utf-8")):
                if "base_name" in r:
                    BASE_NAMES[r["id"]] = (r["base_name"], r["base_what"])
    assert rid in BASE_NAMES, "statement of %s is rewritten and the rows json has no base_name: set CENSUS43_BASE_REGISTER" % rid
    return BASE_NAMES[rid]


def range_text(key):
    kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
    if kind == CHOICE:
        return "one of the words " + ", ".join(choices.split("|"))
    if kind == BOOL:
        return "the word on or the word off"
    if kind == COLOR:
        return "three whole numbers from 0 to 255 written r,g,b"
    if kind == TEXT:
        return "1 to 64 printable ASCII characters"

    def b(v):
        return g15(v)
    left = ("above " if lo_x else "from ") + b(lo)
    right = (" and below " if hi_x else " to ") + b(hi)
    if kind == INT:
        return "a whole number " + left + right
    if kind == REAL:
        return "a decimal number " + left + right
    if kind == INTPAIR:
        return "two whole numbers written w,h, each " + left + right
    if kind == REALLIST:
        return "an even count of 2 to 16 lengths, each " + left + right
    return "three decimal numbers x,y,z, each " + left + right


EFFECT_TEXT = {
    "tol": ("the absolute tolerance is the setting times the object size",
            "for relative tolerances and object sizes of the table the absolute tolerance is the stored relative value times the size"),
    "dist": ("a length in inches is written by the display mode and precision settings: decimal with that many places, fractional to the nearest 1/2^precision inch with the fraction reduced, or feet and inches",
             "a length in inches is written in the three display modes at precisions 0, 2, 4 and 8; decimal mode follows the C library's printf rule for that many places (the exact binary value rounded to nearest, so a small negative length gives -0 or -0.00, and no exact tie is pinned there); the fractional and feet-inches modes round half away from zero to the nearest 1/2^precision inch (exact ties pinned), carry into feet and write a minus sign only when the rounded value is not zero; an unknown mode and the precisions 9 and -1 give no text while 0 and 8 give text"),
    "north": ("the north direction vector is (sin a, cos a) for the angle a in degrees",
              "the compass direction vector (sin a, cos a) of the stored angle for the angles of the table"),
    "grid": ("a span of c major cells has c times d plus 1 grid lines for d minor lines per major cell, and the lines whose index is a multiple of d are the major lines",
             "the line count and the major and minor lines of spans of 1, 3 and 6 major cells for 1, 4, 5 and 10 divisions"),
    "hatchrot": ("the hatch direction is (cos a, sin a) for the angle a in degrees",
                 "the direction vector (cos a, sin a) of the stored angle for the angles of the table"),
    "pattern": ("the length of one pattern repeat is the sum of its segments",
                "the repeat length of six dash lists, summed exactly"),
    "pixels": ("the pixel count is width times height",
               "the pixel count of six resolutions including both edges 1 and 16384"),
    "exposure": ("the exposure scale is 2 to the power of the stops",
                 "the factor 2^stops for the stops of the table including both range edges"),
    "gamma": ("encoding a linear value v gives v to the power 1/gamma",
              "v^(1/gamma) for the gammas and linear values of the table"),
    "taper": ("the sideways offset of a taper over a height h is h times tan of the angle",
              "h tan(angle) for the angles and heights of the table"),
    "camera": ("the viewing distance is the distance between the camera location and target points",
               "the distance of five location and target pairs, including equal points and points 2e9 apart"),
}


def build():
    reg = load_register()
    keycases = {}
    for _, _, keys, _ in SETTING_ROWS:
        for k in keys:
            keycases[k] = samples(k)
    for _, _, key, _, _ in VALUE_ROWS:
        keycases.setdefault(key, samples(key))
    rows = []
    split_no = 9701
    for rid, tname, keys, effects in SETTING_ROWS:
        full = "D8-RHINO-CENSUS-" + rid
        name, what = name_what(reg[full]["statement"], full)
        main = keys[0]
        kind = SPEC[main][0]
        stmt = ("Dino 8 keeps the %s setting (%s) as the entry %s of its settings model: %s, default %s; it accepts exactly the declared values "
                "and stores them in a canonical text, refuses every other value with a message that names the entry and leaves the stored value, "
                "the saved text and the history unchanged, writes it into the saved settings text so that a reload gives the same value, "
                "and restores it by undo and redo" % (name, what, main, range_text(main), SPEC[main][6]))
        if len(keys) > 1:
            stmt += "; the companion entry %s (%s, default %s) is held the same way" % (keys[1], range_text(keys[1]), SPEC[keys[1]][6])
        clauses = [("c1", "the entry exists with the declared kind, range or words and default, the default is a valid canonical value and a fresh store holds it"),
                   ("c2", "every accepted input is stored in its canonical text and changes no other entry, at both range edges and just inside them"),
                   ("c3", "every refused input (just outside both edges, wrong shapes, wrong digit counts, other letter case) is refused with a message that starts with the entry name and leaves value, saved text and history unchanged"),
                   ("c4", "the saved text reloads to the same value and the same whole text, a loaded document has no history, and a bad text (no equals sign, unknown entry, invalid value) is refused with its line number and leaves the target unchanged"),
                   ("c5", "undo restores the previous value and then the default, redo returns them, setting the same value adds no history, and a new change clears redo")]
        if effects:
            stmt += "; closed form: %s" % EFFECT_TEXT[effects[0]][0]
            clauses.append(("c6", EFFECT_TEXT[effects[0]][1]))
        stmt += "."
        rest = ("whether the reference application stores, names, ranges and defaults this setting the same way; its settings page, its effect in the running application, its command-line option and the exact message wording")
        rows.append(dict(id=full, tname=tname, kind="setting", keys=keys, effects=effects, name=name, what=what, statement=stmt, clauses=clauses, rest=rest,
                         split_id="D8-RHINO-SPLITB-%d" % split_no, op="the typed settings model of option_settings_census43.h"))
        split_no += 1
    for rid, tname, key, word, effect in VALUE_ROWS:
        full = "D8-RHINO-CENSUS-" + rid
        name, what = name_what(reg[full]["statement"], full)
        stmt = ("Dino 8 keeps the word %s as a declared value of its %s entry (%s): the word is accepted from another start value and stored as given, "
                "the saved settings text holds the line %s=%s and reloads to it, undo restores the start word and redo returns the word, and its near "
                "misses (other letter case, a space before or after, a shortened or extended spelling) are refused with a message that names the entry "
                "and leave the stored word unchanged" % (word, key, what, key, word))
        clauses = [("c1", "the entry is declared with these words and default and the word is accepted from a different start word and stored as given"),
                   ("c2", "the saved text holds the line key=word and reloading it gives the word and the same whole text"),
                   ("c3", "undo restores the start word, redo returns the word, and then nothing is left to redo"),
                   ("c4", "near misses of the word are refused with a message that starts with the entry name and change neither the value nor the history")]
        if effect:
            stmt += "; closed form: %s" % EFFECT_TEXT[effect][0]
            if effect == "dist" and word == "decimal":
                clauses.append(("c5", "a length in inches is written in decimal mode at precisions 0, 2, 4 and 8 by the C library's printf rule for that many places (the exact binary value rounded to nearest, so a small negative length gives -0 or -0.00, and no exact tie is pinned); an unknown mode and the precisions 9 and -1 give no text while 0 and 8 give text, and the other two declared modes give some text (only the cases of this mode)"))
            elif effect == "dist":
                clauses.append(("c5", "a length in inches is written in the three display modes at precisions 0, 2, 4 and 8 (round half away from zero for fractions, carry into feet, sign only when the rounded value is not zero), and an unknown mode or a precision outside 0 to 8 gives no text (only the cases of this mode)"))
            else:
                clauses.append(("c5", EFFECT_TEXT[effect][1] + " (only the cases of this mode)"))
        stmt += "."
        rest = ("whether the reference application offers, names and draws this choice the same way (%s); its effect in the running application, its dialog and its command-line form" % what)
        rows.append(dict(id=full, tname=tname, kind="value", keys=[key], word=word, effects=[effect] if effect else [], name=name, what=what,
                         statement=stmt, clauses=clauses, rest=rest, split_id="D8-RHINO-SPLITB-%d" % split_no,
                         op="the typed settings model of option_settings_census43.h"))
        split_no += 1
    return rows, keycases


# ------------------------------------------------------------------------------------------------------------------ emit
def emit_data(rows, keycases):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusfortythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census43 family. Every expected value comes from the Python oracle named in the generator (spec table, decimal and fraction arithmetic, math).",
         "#pragma once", "", "#include <cstddef>", "#include <vector>", "", '#include "../fam_censusfortythree_types.h"', "", "namespace %s {" % NS, "",
         "inline constexpr std::size_t k_spec_count = %d;" % len(SPEC), "", "inline const std::vector<KeyCase> k_keys = {"]
    for key in sorted(keycases):
        kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
        valid, invalid = keycases[key]
        L.append("    {%s, %d, %s, %s, %s, %s, %s, %s," % (cstr(key), kind, dbl(lo), dbl(hi), str(lo_x).lower(), str(hi_x).lower(), cstr(choices), cstr(default)))
        L.append("     {" + ", ".join("{%s, %s}" % (cstr(a), cstr(b)) for a, b in valid) + "},")
        L.append("     {" + ", ".join(cstr(x) for x in invalid) + "}},")
    L += ["};", "", "inline const std::vector<ValueCase> k_values = {"]
    for rid, tname, key, word, effect in VALUE_ROWS:
        words = SPEC[key][5].split("|")
        start = [w for w in words if w != word][0]
        L.append("    {%s, %s, %s, {%s}}," % (cstr(key), cstr(word), cstr(start), ", ".join(cstr(x) for x in near_misses(key, word))))
    L += ["};", "", "inline const std::vector<DistCase> k_dist = {"]
    for label, v, mode, p, want in dist_cases():
        L.append("    {%s, %s, %s, %s, %s}," % (cstr(label), dbl(v), cstr(mode), cstr(p), cstr(want)))
    L += ["};", ""]
    for name, eff in (("k_tol", "tol"), ("k_exposure", "exposure"), ("k_gamma", "gamma"), ("k_taper", "taper")):
        L.append("inline const std::vector<ScalarCase> %s = {" % name)
        for label, t, other, want in scalar_cases(eff):
            L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(t), dbl(other), dbl(want)))
        L += ["};", ""]
    L.append("inline const std::vector<GridCase> k_grid = {")
    for label, d, cells, count, major, minor in grid_cases():
        L.append("    {%s, %s, %d, %d, {%s}, {%s}}," % (cstr(label), cstr(d), cells, count, ", ".join(str(x) for x in major), ", ".join(str(x) for x in minor)))
    L += ["};", ""]
    for name, eff in (("k_north", "north"), ("k_hatchrot", "hatchrot")):
        L.append("inline const std::vector<AngleCase> %s = {" % name)
        for label, t, x, y in angle_cases(eff):
            L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(t), dbl(x), dbl(y)))
        L += ["};", ""]
    L.append("inline const std::vector<ListCase> k_pattern = {")
    for label, t, canon, want in list_cases():
        L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(t), cstr(canon), dbl(want)))
    L += ["};", "", "inline const std::vector<PixelCase> k_pixels = {"]
    for label, t, px in pixel_cases():
        L.append("    {%s, %s, %dL}," % (cstr(label), cstr(t), px))
    L += ["};", "", "inline const std::vector<ParseCase> k_parse = {"]
    for t in ("0", "7", "-7", "123456789", "-123456789", "1234567890", "-1234567890", "", "-", "+5", "1.5", "12a", "-0", "000000001", "0000000001"):
        ok = re.fullmatch(r"-?[0-9]{1,9}", t) is not None
        L.append("    {%s, %s, %dL}," % (cstr(t), str(ok).lower(), int(t) if ok else 0))
    L += ["};", "", "inline const std::vector<PointCase> k_camera = {"]
    for label, loc, tgt, want in camera_cases():
        L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(loc), cstr(tgt), dbl(want)))
    L += ["};", "", "}  // namespace %s" % NS, ""]
    return "\n".join(L)


K = "dino8::kernel::optionsettings43"
EFFECT_CALL = {
    "tol": 'CheckScalar(R, "tolerance.relative", fam_censusfortythree::k_tol, +[](double r, double s) { return %s::AbsoluteTolerance(r, s); });' % K,
    "exposure": 'CheckScalar(R, "render.exposure", fam_censusfortythree::k_exposure, +[](double e, double) { return %s::ExposureScale(e); });' % K,
    "gamma": 'CheckScalar(R, "render.gamma", fam_censusfortythree::k_gamma, +[](double g, double v) { return %s::GammaEncode(v, g); });' % K,
    "taper": 'CheckScalar(R, "extrude.taper", fam_censusfortythree::k_taper, +[](double a, double h) { return %s::TaperOffset(h, a); });' % K,
    "grid": "CheckGrid(R, fam_censusfortythree::k_grid);",
    "north": 'CheckAngle(R, "site.north", fam_censusfortythree::k_north, true);',
    "hatchrot": 'CheckAngle(R, "hatch.rotation", fam_censusfortythree::k_hatchrot, false);',
    "pattern": "CheckList(R, fam_censusfortythree::k_pattern);",
    "pixels": "CheckPixels(R, fam_censusfortythree::k_pixels);",
    "camera": "CheckCamera(R, fam_censusfortythree::k_camera);",
}


def emit_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusfortythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfortythree_data.h through fam_censusfortythree_support.h.",
         '#include "data/fam_censusfortythree_data.h"', '#include "fam_censusfortythree_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        R = '"%s"' % r["id"]
        L.append("D8_EXTRA_TEST(FamCensusFortyThree%s) {" % r["tname"])

        def call(cl, text):
            L.append("  // clause: %s %s" % (r["id"], cl))
            for t in text:
                L.append("  fam_censusfortythree::" + t.replace("R,", R + ",").replace("(R)", "(" + R + ")"))
        if r["kind"] == "setting":
            for cl, fn in (("c1", "CheckSpec(R, fam_censusfortythree::k_keys, fam_censusfortythree::k_spec_count, %s);"),
                           ("c2", "CheckAccept(R, fam_censusfortythree::k_keys, %s);"),
                           ("c3", "CheckReject(R, fam_censusfortythree::k_keys, %s);"),
                           ("c4", "CheckRoundTrip(R, fam_censusfortythree::k_keys, %s);"),
                           ("c5", "CheckUndo(R, fam_censusfortythree::k_keys, %s);")):
                call(cl, [fn % cstr(k) for k in r["keys"]])
            if r["id"].endswith("-0040"):
                call("c3", ["CheckParse(R, fam_censusfortythree::k_parse);"])
            if r["effects"]:
                e = r["effects"][0]
                if e == "dist":
                    call("c6", ["CheckDist(R, fam_censusfortythree::k_dist, nullptr);"])
                else:
                    call("c6", [EFFECT_CALL[e]])
        else:
            key, word = r["keys"][0], r["word"]
            call("c1", ["CheckValueAccept(R, fam_censusfortythree::k_keys, fam_censusfortythree::k_spec_count, fam_censusfortythree::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c2", ["CheckValueSave(R, fam_censusfortythree::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c3", ["CheckValueUndo(R, fam_censusfortythree::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c4", ["CheckValueNear(R, fam_censusfortythree::k_values, %s, %s);" % (cstr(key), cstr(word))])
            if r["effects"]:
                call("c5", ["CheckDist(R, fam_censusfortythree::k_dist, %s);" % cstr(word)])
        L += ["}", ""]
    return "\n".join(L)


def emit_rows(rows, keycases):
    out = []
    ndist = len(dist_cases())
    for r in rows:
        if r["kind"] == "setting":
            nv = sum(len(keycases[k][0]) for k in r["keys"])
            ni = sum(len(keycases[k][1]) for k in r["keys"])
            corpus = ("fam_censusfortythree_tests.cpp with data/fam_censusfortythree_data.h (gen_censusfortythree.py): for %s %d accepted and %d refused inputs from the "
                      "range edges, word near misses and digit-count limits, saved-text round trips, bad-text refusals and undo/redo scripts" % (", ".join(r["keys"]), nv, ni))
            if r["effects"]:
                corpus += "; effect table %s" % r["effects"][0]
        else:
            corpus = ("fam_censusfortythree_tests.cpp with data/fam_censusfortythree_data.h (gen_censusfortythree.py): the word %s of %s, %d near misses, a save and reload, "
                      "an undo and redo script" % (r["word"], r["keys"][0], len(near_misses(r["keys"][0], r["word"]))))
            if r["effects"]:
                corpus += "; the %d distance cases of its mode" % (ndist // 3)
        tol = {"class": "TOLERANCE", "threshold": "stored texts, counts, history depths, messages' leading entry name and refusals equal exactly; closed-form effects within a relative 1e-12 (absolute 1e-15 near zero)"}
        notes = ("P2 census43 2026-12-30: test extra::FamCensusFortyThree%s in dino8-kernel/tests/extra/fam_censusfortythree_tests.cpp, tables from tools/xo/family_harness/gen_censusfortythree.py "
                 "(an independent Python oracle: its own spec table, Decimal and Fraction arithmetic, math); the claim is the settings model of option_settings_census43.h only, "
                 "equality with the reference application is the open remainder row %s." % (r["tname"], r["split_id"]))
        out.append({"id": r["id"], "base_name": r["name"], "base_what": r["what"], "split_id": r["split_id"], "test": "extra::FamCensusFortyThree" + r["tname"], "program": "rhino", "op": r["op"],
                    "statement": r["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "rest": r["rest"], "notes": notes})
    return json.dumps(out, indent=1, ensure_ascii=False) + "\n"


def main():
    rows, keycases = build()
    outputs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfortythree_data.h"): emit_data(rows, keycases),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfortythree_tests.cpp"): emit_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusfortythree_rows.json"): emit_rows(rows, keycases),
    }
    check = "--check" in sys.argv
    bad = False
    for path, text in outputs.items():
        if check:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS: " + path)
                bad = True
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    if check:
        sys.exit(1 if bad else 0)
    print("rows %d, keys %d" % (len(rows), len(keycases)))


if __name__ == "__main__":
    main()
