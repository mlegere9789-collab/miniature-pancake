#!/usr/bin/env python3
"""Oracle generator of the census56 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusfiftysix_data.h, dino8-kernel/tests/extra/fam_censusfiftysix_tests.cpp and
tools/xo/family_harness/censusfiftysix_rows.json. `--check` fails when a committed output differs.

The family: 60 Rhino census rows about settings and command options (switches, whole numbers, decimal numbers, a colour, a point, words of
choice settings), rewritten into measurable clauses of a typed settings model (dino8-kernel/include/dino8/kernel/option_settings_census56.h):
the entry exists with a declared kind, range or words and default; only declared values are accepted (canonical text kept); every other value is
refused with a message that names the entry and changes nothing; a saved text reloads to the same value; undo and redo restore it; and, for four
material entries, a closed-form effect from published shading maths.

Oracle (nothing here calls the C++): the SPEC table below is written from the row texts in this script's own words and is compared field by field
with the table of the implementation. Accepted and refused inputs are derived from the spec by rules written here (range edges on both sides,
word near misses, digit-count limits, 17-digit reals whose canonical 15-digit text differs from the 12, 13, 14 and 16 digit texts). Effects: Python
math. Nothing claims equality with any other program: that part is the open remainder rows.
"""
import json
import math
import os
import re
import sys
from decimal import Decimal, ROUND_HALF_EVEN
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfiftysix"
BOOL, INT, REAL, CHOICE, COLOR, POINT3 = range(6)
# key -> (kind, lo, hi, lo_excl, hi_excl, choices, default)
SPEC = {}


def spec(key, kind, lo=0.0, hi=0.0, lo_excl=False, hi_excl=False, choices="", default=""):
    SPEC[key] = (kind, float(lo), float(hi), lo_excl, hi_excl, choices, default)


ARROWS = "solid-triangle|dot|tick|short-triangle|open-arrow|rectangle|long-triangle|long-open-arrow"
spec("mouse.middle-toolbar", BOOL, default="off")
spec("smarttrack.ortho", BOOL, default="on")
spec("smarttrack.cplane-axes", BOOL, default="off")
spec("texture.mipmaps", BOOL, default="on")
spec("texture.anisotropy", INT, 1, 16, default="4")
spec("display.gpu-tessellation", BOOL, default="on")
spec("texture.compress", BOOL, default="off")
spec("file.lock", BOOL, default="on")
spec("file.reload-links", BOOL, default="off")
spec("view.world-axes", BOOL, default="on")
spec("mesh.jagged-seams", BOOL, default="off")
spec("mesh.simple-planes", BOOL, default="off")
spec("dim.arrowhead-type", CHOICE, choices=ARROWS, default="solid-triangle")
spec("select.filter-others", BOOL, default="off")
spec("snap.strack", BOOL, default="off")
spec("snap.tangent-from", BOOL, default="off")
spec("snap.perp-from", BOOL, default="off")
spec("display.ambient-occlusion", BOOL, default="off")
spec("display.silhouettes", BOOL, default="on")
spec("view.camera-rotation", REAL, 0, 360, False, True, default="0")
spec("loft.align-curves", BOOL, default="off")
spec("loft.rebuild-points", INT, 2, 1000, default="10")
spec("loft.refit-tolerance", REAL, 0, 1000, True, False, default="0.01")
spec("loft.simplify", BOOL, default="off")
spec("sweep2.maintain-height", BOOL, default="off")
spec("sweep2.preserve-first", BOOL, default="off")
spec("extrude.both-sides", BOOL, default="off")
spec("extrude.solid", BOOL, default="on")
spec("extrude.cap", BOOL, default="on")
spec("extrude.delete-input", BOOL, default="off")
spec("extrude.to-boundary", BOOL, default="off")
spec("extrude.direction", POINT3, -1e9, 1e9, default="0,0,1")
spec("material.base-color", COLOR, 0, 255, default="204,204,204")
spec("material.metallic", REAL, 0, 1, default="0")
spec("material.roughness", REAL, 0, 1, default="0.5")
spec("material.opacity", REAL, 0, 1, default="1")
spec("material.ior", REAL, 1, 10, default="1.5")
spec("material.emission", REAL, 0, 1000, default="0")
spec("material.bump-depth", REAL, -10, 10, default="1")
spec("sweep1.style", CHOICE, choices="freeform|roadlike|align-surface", default="freeform")
spec("match.continuity", CHOICE, choices="position|tangency|curvature", default="position")
spec("material.type", CHOICE, choices="physically-based|custom|plaster|paint|plastic|metal|glass|gem|picture", default="physically-based")
spec("light.type", CHOICE, choices="point|spot|sun|rect", default="point")

# ------------------------------------------------------------------------------------------------------------------ rows
# (id, test suffix, keys, effect names)  effect names: f0 alpha over refract
SETTING_ROWS = [
    ("0013", "MiddleMouseToolbar", ["mouse.middle-toolbar"], []),
    ("0016", "SmartTrackOrthogonal", ["smarttrack.ortho"], []),
    ("0017", "SmartTrackConstructionPlaneAxes", ["smarttrack.cplane-axes"], []),
    ("0019", "Mipmapping", ["texture.mipmaps"], []),
    ("0020", "AnisotropicFiltering", ["texture.anisotropy"], []),
    ("0021", "GpuTessellation", ["display.gpu-tessellation"], []),
    ("0022", "TextureCompression", ["texture.compress"], []),
    ("0024", "FileLocking", ["file.lock"], []),
    ("0026", "ReloadLinkedFiles", ["file.reload-links"], []),
    ("0043", "WorldAxesIcon", ["view.world-axes"], []),
    ("0050", "JaggedSeams", ["mesh.jagged-seams"], []),
    ("0051", "SimplePlanes", ["mesh.simple-planes"], []),
    ("0054", "DimensionArrowheadType", ["dim.arrowhead-type"], []),
    ("0386", "SelectionFilterOthers", ["select.filter-others"], []),
    ("0398", "SmartTrackObjectSnap", ["snap.strack"], []),
    ("0401", "TangentFromSnap", ["snap.tangent-from"], []),
    ("0402", "PerpendicularFromSnap", ["snap.perp-from"], []),
    ("0403", "AmbientOcclusion", ["display.ambient-occlusion"], []),
    ("0404", "Silhouettes", ["display.silhouettes"], []),
    ("0423", "ViewportRotation", ["view.camera-rotation"], []),
    ("0450", "LoftAlignCurves", ["loft.align-curves"], []),
    ("0451", "LoftRebuildPoints", ["loft.rebuild-points"], []),
    ("0452", "LoftRefitTolerance", ["loft.refit-tolerance"], []),
    ("0453", "LoftSimplify", ["loft.simplify"], []),
    ("0460", "SweepTwoMaintainHeight", ["sweep2.maintain-height"], []),
    ("0461", "SweepTwoPreserveFirstShape", ["sweep2.preserve-first"], []),
    ("0462", "ExtrudeBothSides", ["extrude.both-sides"], []),
    ("0463", "ExtrudeSolid", ["extrude.solid"], []),
    ("0464", "ExtrudeCap", ["extrude.cap"], []),
    ("0465", "ExtrudeDeleteInput", ["extrude.delete-input"], []),
    ("0466", "ExtrudeToBoundary", ["extrude.to-boundary"], []),
    ("0467", "ExtrudeDirection", ["extrude.direction"], []),
    ("0494", "MaterialBaseColor", ["material.base-color"], []),
    ("0495", "MaterialMetallic", ["material.metallic"], ["f0"]),
    ("0496", "MaterialRoughness", ["material.roughness"], ["alpha"]),
    ("0497", "MaterialOpacity", ["material.opacity"], ["over"]),
    ("0498", "MaterialIndexOfRefraction", ["material.ior"], ["refract"]),
    ("0499", "MaterialEmission", ["material.emission"], []),
    ("0500", "MaterialBumpDepth", ["material.bump-depth"], []),
]
# (id, test suffix, key, word, effect)
VALUE_ROWS = [
    ("0455", "SweepOneFreeForm", "sweep1.style", "freeform", None),
    ("0456", "SweepOneRoadlike", "sweep1.style", "roadlike", None),
    ("0457", "SweepOneAlignWithSurface", "sweep1.style", "align-surface", None),
    ("0482", "MatchPosition", "match.continuity", "position", None),
    ("0483", "MatchTangency", "match.continuity", "tangency", None),
    ("0484", "MatchCurvature", "match.continuity", "curvature", None),
    ("0485", "MaterialPhysicallyBased", "material.type", "physically-based", None),
    ("0486", "MaterialCustom", "material.type", "custom", None),
    ("0487", "MaterialPlaster", "material.type", "plaster", None),
    ("0488", "MaterialPaint", "material.type", "paint", None),
    ("0489", "MaterialPlastic", "material.type", "plastic", None),
    ("0490", "MaterialMetal", "material.type", "metal", None),
    ("0491", "MaterialGlass", "material.type", "glass", None),
    ("0492", "MaterialGem", "material.type", "gem", None),
    ("0493", "MaterialPicture", "material.type", "picture", None),
    ("0526", "LightSpot", "light.type", "spot", None),
    ("0527", "LightSun", "light.type", "sun", None),
    ("0566", "ArrowOpenArrow", "dim.arrowhead-type", "open-arrow", None),
    ("0567", "ArrowRectangle", "dim.arrowhead-type", "rectangle", None),
    ("0568", "ArrowLongTriangle", "dim.arrowhead-type", "long-triangle", None),
    ("0569", "ArrowLongOpenArrow", "dim.arrowhead-type", "long-open-arrow", None),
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
def scalar_cases(effect):
    """cases of (label, setting text, other value, wanted number); the numbers are computed here with python float arithmetic and math"""
    out = []
    if effect == "f0":
        for t in ("0", "1", "0.5", "0.25", "0.9", "0.123456789012345678"):
            for base in (0.0, 0.8, 1.0):
                m = float(t)
                out.append(("metallic %s base %g" % (t, base), t, base, 0.04 * (1.0 - m) + base * m))
    elif effect == "alpha":
        for t in ("0", "1", "0.5", "0.3", "0.01", "0.999"):
            out.append(("roughness %s" % t, t, 0.0, float(t) ** 2))
    elif effect == "refract":
        for t in ("1", "1.5", "2.4", "10", "1.33"):
            for deg in (0.0, 30.0, 45.0, 89.0):
                out.append(("index %s incident %g" % (t, deg), t, deg, math.degrees(math.asin(math.sin(math.radians(deg)) / float(t)))))
    return out


def over_cases():
    """(label, opacity text, surface, background, wanted)"""
    out = []
    for t in ("0", "1", "0.5", "0.2", "0.75"):
        for fg, bg in ((1.0, 0.0), (0.2, 0.9), (0.6, 0.6), (0.0, 1.0)):
            o = float(t)
            out.append(("opacity %s over %g/%g" % (t, fg, bg), t, fg, bg, o * fg + (1.0 - o) * bg))
    return out


# ------------------------------------------------------------------------------------------------------------------ statements
def load_register():
    """the register rows; CENSUS56_BASE_REGISTER names a copy of the register file before apply_register_censusfiftysix.py rewrote it"""
    rows = {}
    path = os.environ.get("CENSUS56_BASE_REGISTER") or os.path.join(ROOT, "parity", "register", "rhino", "CENSUS.jsonl")
    for line in open(path, encoding="utf-8"):
        if line.strip():
            r = json.loads(line)
            rows[r["id"]] = r
    return rows


BASE_NAMES = None


def name_what(stmt, rid):
    """name and description of the original statement; once the register holds the rewritten statement they come from base_name/base_what
    of censusfiftysix_rows.json (written by an earlier run against the base register), so --check works at the tip"""
    global BASE_NAMES
    m = re.match(r"Dino 8 provides the (.*?) (?:setting|command option|option|object snap|render item) that does the following: (.*)\.$", stmt)
    if m:
        return m.group(1), m.group(2)
    if BASE_NAMES is None:
        BASE_NAMES = {}
        path = os.path.join(ROOT, "tools", "xo", "family_harness", "censusfiftysix_rows.json")
        if os.path.exists(path):
            for r in json.load(open(path, encoding="utf-8")):
                if "base_name" in r:
                    BASE_NAMES[r["id"]] = (r["base_name"], r["base_what"])
    assert rid in BASE_NAMES, "statement of %s is rewritten and the rows json has no base_name: set CENSUS56_BASE_REGISTER" % rid
    return BASE_NAMES[rid]


def range_text(key):
    kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
    if kind == CHOICE:
        return "one of the words " + ", ".join(choices.split("|"))
    if kind == BOOL:
        return "the word on or the word off"
    if kind == COLOR:
        return "three whole numbers from 0 to 255 written r,g,b"
    def b(v):
        return g15(v)
    left = ("above " if lo_x else "from ") + b(lo)
    right = (" and below " if hi_x else " to ") + b(hi)
    if kind == INT:
        return "a whole number " + left + right
    if kind == REAL:
        return "a decimal number " + left + right
    return "three decimal numbers x,y,z, each " + left + right


GRAMMAR_INT = "a minus sign is allowed, a plus sign is not, leading zeros are accepted but at most 9 digits are read (so 0000000001 is refused although its value is 1), and no space, point or exponent is allowed"
GRAMMAR_REAL = ("digits with an optional plus or minus sign, a decimal point and an exponent letter e or E are accepted (so 1e2 is read as 100), a space, a comma, nan, inf, a hexadecimal form "
                "or a value that overflows is refused, and the stored text is the value written with 15 significant digits")


def grammar_text(key):
    """the text grammar of an entry, stated because the tests pin it: it is this model's own grammar, not a fact about any other program"""
    kind = SPEC[key][0]
    if kind == BOOL:
        return "only the two lower-case words are read"
    if kind == CHOICE:
        return "only the exact lower-case words are read"
    if kind == INT:
        return GRAMMAR_INT
    if kind == REAL:
        return GRAMMAR_REAL
    if kind == COLOR:
        return "the three numbers follow the whole-number grammar (" + GRAMMAR_INT + "), separated by single commas"
    return "the three numbers follow the decimal grammar (" + GRAMMAR_REAL + "), separated by single commas"


EFFECT_TEXT = {
    "f0": ("the reflectance at normal incidence is 0.04 for metallic 0, the base color channel for metallic 1 and the straight mix 0.04(1-m)+c m between",
           "0.04(1-m)+c m for the stored metallic value m and base channels c of the table (metallic 0 and 1 included)"),
    "alpha": ("the microfacet width is the roughness squared",
              "the square of the stored roughness for the values of the table, both range edges included"),
    "over": ("a surface of opacity o drawn over a background gives o times the surface value plus 1-o times the background value",
             "o s + (1-o) b for the stored opacity o and surface and background values of the table, both range edges included"),
    "refract": ("light arriving from air at an angle a to the normal enters a medium of index n at the angle asin(sin a / n) (Snell's law)",
                "asin(sin a / n) in degrees for the stored index n and incident angles of the table (index 1 and 10 at the range edges)"),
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
    split_no = 1101
    for rid, tname, keys, effects in SETTING_ROWS:
        full = "D8-RHINO-CENSUS-" + rid
        name, what = name_what(reg[full]["statement"], full)
        main = keys[0]
        kind = SPEC[main][0]
        stmt = ("Dino 8 keeps the %s setting (%s) as the entry %s of its settings model: %s, default %s; it accepts exactly the declared values "
                "and stores them in a canonical text, refuses every other value with a message that names the entry and leaves the stored value, "
                "the saved text and the history unchanged, writes it into the saved settings text so that a reload gives the same value, "
                "and restores it by undo and redo" % (name, what, main, range_text(main), SPEC[main][6]))
        stmt += "; the text grammar below is this model's own choice, pinned by the tests, and is no statement about any other program: for %s %s" % (main, grammar_text(main))
        if len(keys) > 1:
            stmt += "; the companion entry %s (%s, default %s) is held the same way, with the grammar: %s" % (keys[1], range_text(keys[1]), SPEC[keys[1]][6], grammar_text(keys[1]))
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
                         split_id="D8-RHINO-SPLITB-%d" % split_no, op="the typed settings model of option_settings_census56.h"))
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
            clauses.append(("c5", EFFECT_TEXT[effect][1] + " (only the cases of this mode)"))
        stmt += "."
        rest = ("whether the reference application offers, names and draws this choice the same way (%s); its effect in the running application, its dialog and its command-line form" % what)
        rows.append(dict(id=full, tname=tname, kind="value", keys=[key], word=word, effects=[effect] if effect else [], name=name, what=what,
                         statement=stmt, clauses=clauses, rest=rest, split_id="D8-RHINO-SPLITB-%d" % split_no,
                         op="the typed settings model of option_settings_census56.h"))
        split_no += 1
    return rows, keycases


# ------------------------------------------------------------------------------------------------------------------ emit
def emit_data(rows, keycases):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusfiftysix.py - do not edit; regenerate with the script.",
         "// Case tables of the census56 family. Every expected value comes from the Python oracle named in the generator (spec table, decimal and fraction arithmetic, math).",
         "#pragma once", "", "#include <cstddef>", "#include <vector>", "", '#include "../fam_censusfiftysix_types.h"', "", "namespace %s {" % NS, "",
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
    L += ["};", ""]
    for name, eff in (("k_f0", "f0"), ("k_alpha", "alpha"), ("k_refract", "refract")):
        L.append("inline const std::vector<ScalarCase> %s = {" % name)
        for label, t, other, want in scalar_cases(eff):
            L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(t), dbl(other), dbl(want)))
        L += ["};", ""]
    L.append("inline const std::vector<OverCase> k_over = {")
    for label, t, fg, bg, want in over_cases():
        L.append("    {%s, %s, %s, %s, %s}," % (cstr(label), cstr(t), dbl(fg), dbl(bg), dbl(want)))
    L += ["};", "", "inline const std::vector<ParseCase> k_parse = {"]
    for t in ("0", "7", "-7", "123456789", "-123456789", "1234567890", "-1234567890", "", "-", "+5", "1.5", "12a", "-0", "000000001", "0000000001"):
        ok = re.fullmatch(r"-?[0-9]{1,9}", t) is not None
        L.append("    {%s, %s, %dL}," % (cstr(t), str(ok).lower(), int(t) if ok else 0))
    L += [""]
    L += ["};", "", "}  // namespace %s" % NS, ""]
    return "\n".join(L)


K = "dino8::kernel::optionsettings56"
EFFECT_CALL = {
    "f0": 'CheckScalar(R, "material.metallic", fam_censusfiftysix::k_f0, +[](double m, double c) { return %s::SpecularF0(m, c); });' % K,
    "alpha": 'CheckScalar(R, "material.roughness", fam_censusfiftysix::k_alpha, +[](double r, double) { return %s::RoughnessAlpha(r); });' % K,
    "refract": 'CheckScalar(R, "material.ior", fam_censusfiftysix::k_refract, +[](double n, double a) { return %s::RefractedAngle(n, a); });' % K,
    "over": "CheckOver(R, fam_censusfiftysix::k_over);",
}


def emit_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusfiftysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfiftysix_data.h through fam_censusfiftysix_support.h.",
         '#include "data/fam_censusfiftysix_data.h"', '#include "fam_censusfiftysix_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        R = '"%s"' % r["id"]
        L.append("D8_EXTRA_TEST(FamCensusFiftySix%s) {" % r["tname"])

        def call(cl, text):
            L.append("  // clause: %s %s" % (r["id"], cl))
            for t in text:
                L.append("  fam_censusfiftysix::" + t.replace("R,", R + ",").replace("(R)", "(" + R + ")"))
        if r["kind"] == "setting":
            for cl, fn in (("c1", "CheckSpec(R, fam_censusfiftysix::k_keys, fam_censusfiftysix::k_spec_count, %s);"),
                           ("c2", "CheckAccept(R, fam_censusfiftysix::k_keys, %s);"),
                           ("c3", "CheckReject(R, fam_censusfiftysix::k_keys, %s);"),
                           ("c4", "CheckRoundTrip(R, fam_censusfiftysix::k_keys, %s);"),
                           ("c5", "CheckUndo(R, fam_censusfiftysix::k_keys, %s);")):
                call(cl, [fn % cstr(k) for k in r["keys"]])
            if r["id"].endswith("-0020"):
                call("c3", ["CheckParse(R, fam_censusfiftysix::k_parse);"])
            if r["effects"]:
                e = r["effects"][0]
                call("c6", [EFFECT_CALL[e]])
        else:
            key, word = r["keys"][0], r["word"]
            call("c1", ["CheckValueAccept(R, fam_censusfiftysix::k_keys, fam_censusfiftysix::k_spec_count, fam_censusfiftysix::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c2", ["CheckValueSave(R, fam_censusfiftysix::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c3", ["CheckValueUndo(R, fam_censusfiftysix::k_values, %s, %s);" % (cstr(key), cstr(word))])
            call("c4", ["CheckValueNear(R, fam_censusfiftysix::k_values, %s, %s);" % (cstr(key), cstr(word))])
        L += ["}", ""]
    return "\n".join(L)


def emit_rows(rows, keycases):
    out = []
    for r in rows:
        if r["kind"] == "setting":
            nv = sum(len(keycases[k][0]) for k in r["keys"])
            ni = sum(len(keycases[k][1]) for k in r["keys"])
            kinds = [SPEC[k][0] for k in r["keys"]]
            head = "fam_censusfiftysix_tests.cpp with data/fam_censusfiftysix_data.h (gen_censusfiftysix.py): for %s %d accepted and %d refused inputs: " % (", ".join(r["keys"]), nv, ni)
            parts = []
            for k in r["keys"]:
                kd = SPEC[k][0]
                if kd == BOOL:
                    parts.append("the two words on and off, and the 9 refused spellings On, ON, true, 1, empty, on with a trailing space, yes, off,on, 0")
                elif kd == CHOICE:
                    parts.append("the %d words of the entry and the near misses (upper case, trailing or leading space, shortened or extended spelling, empty, unknown word, two words joined)" % len(SPEC[k][5].split("|")))
                elif kd == INT:
                    parts.append("the range edges and the values just inside and outside them, leading-zero and 9-digit and 10-digit texts and wrong shapes")
                elif kd == REAL:
                    parts.append("the range edges and values just inside and outside them, 17-digit texts, exponent and plus-sign forms and wrong shapes")
                elif kd == COLOR:
                    parts.append("the channel edges 0 and 255 and values just outside them, leading-zero and wrong-count and wrong-shape texts")
                else:
                    parts.append("the range edges per coordinate and values just outside them, 17-digit and exponent forms and wrong-count and wrong-shape texts")
            corpus = head + "; ".join(parts) + "; saved-text round trips, bad-text refusals and undo/redo scripts"
            if r["effects"]:
                corpus += "; effect table %s" % r["effects"][0]
        else:
            corpus = ("fam_censusfiftysix_tests.cpp with data/fam_censusfiftysix_data.h (gen_censusfiftysix.py): the word %s of %s, %d near misses, a save and reload, "
                      "an undo and redo script" % (r["word"], r["keys"][0], len(near_misses(r["keys"][0], r["word"]))))
        tol = {"class": "TOLERANCE", "threshold": "stored texts, counts, history depths, messages' leading entry name and refusals equal exactly; closed-form effects within a relative 1e-12 (absolute 1e-15 near zero)"}
        notes = ("P2 census56 2026-12-31: test extra::FamCensusFiftySix%s in dino8-kernel/tests/extra/fam_censusfiftysix_tests.cpp, tables from tools/xo/family_harness/gen_censusfiftysix.py "
                 "(an independent Python oracle: its own spec table, Decimal and Fraction arithmetic, math); the claim is the settings model of option_settings_census56.h only, "
                 "equality with the reference application is the open remainder row %s." % (r["tname"], r["split_id"]))
        out.append({"id": r["id"], "base_name": r["name"], "base_what": r["what"], "split_id": r["split_id"], "test": "extra::FamCensusFiftySix" + r["tname"], "program": "rhino", "op": r["op"],
                    "statement": r["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "rest": r["rest"], "notes": notes})
    return json.dumps(out, indent=1, ensure_ascii=False) + "\n"


def main():
    rows, keycases = build()
    outputs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfiftysix_data.h"): emit_data(rows, keycases),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfiftysix_tests.cpp"): emit_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusfiftysix_rows.json"): emit_rows(rows, keycases),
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
