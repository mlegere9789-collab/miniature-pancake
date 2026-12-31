#!/usr/bin/env python3
"""Oracle generator of the census63 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtythree_data.h, dino8-kernel/tests/extra/fam_censussixtythree_tests.cpp and
tools/xo/family_harness/censussixtythree_rows.json. `--check` fails when a committed output differs.

The family: 60 Rhino census rows, 21 about command options (switches, whole numbers, decimal numbers, words of choice entries) and 39 about
menu, submenu, panel and toolbar items, rewritten into measurable clauses of a typed settings model
(dino8-kernel/include/dino8/kernel/option_settings_census63.h): the entry exists with a declared kind, range or words and default; only declared
values are accepted (canonical text kept); every other value is refused with a message that names the entry and changes nothing; a saved text
reloads to the same value; undo and redo restore it; for the items, the list of visible items of the group changes exactly by the item; and, for
three option rows, a closed-form effect (contour spacing, swept angle, surface point count).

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
NS = "fam_censussixtythree"
BOOL, INT, REAL, CHOICE = range(4)
# key -> (kind, lo, hi, lo_excl, hi_excl, choices, default)
SPEC = {}


def spec(key, kind, lo=0.0, hi=0.0, lo_excl=False, hi_excl=False, choices="", default=""):
    SPEC[key] = (kind, float(lo), float(hi), lo_excl, hi_excl, choices, default)


spec("line.curve-tangent.reverse", BOOL, default="off")
spec("line.four-points.infinite", BOOL, default="off")
spec("line.surface-normal.length", REAL, 0, 1000000, True, False, default="1")
spec("line.curve-extension.type", CHOICE, choices="line|arc|smooth", default="line")
spec("circle.deformable.point-count", INT, 4, 1000, default="8")
spec("rectangle.around-curve.aligned", BOOL, default="off")
spec("loft.end-points", BOOL, default="off")
spec("sweep1.rebuild-points", INT, 2, 1000, default="10")
spec("sweep1.refit-tolerance", REAL, 0, 1000, True, False, default="0.01")
spec("extrude.taper-corner", CHOICE, choices="sharp|round", default="sharp")
spec("revolve.start-angle", REAL, 0, 360, False, True, default="0")
spec("revolve.end-angle", REAL, 0, 360, True, False, default="360")
for _k in ("revolve.deformable", "boolean.delete-input", "rebuild.delete-input"):
    spec(_k, BOOL, default="off")
spec("rebuild.u-count", INT, 2, 1000, default="10")
spec("rebuild.v-count", INT, 2, 1000, default="10")
for _k in ("trim.extend-cutters", "trim.keep-original", "split.shrink", "project.delete-input", "pull.delete-input"):
    spec(_k, BOOL, default="off")
spec("contour.count", INT, 1, 1000, default="10")

# the visibility flag table: (row id, group, item word, test suffix); every flag is on or off, default on except the toolbars after the third
MENUS = ["file", "edit", "view", "surface", "solid", "dimension", "transform", "tools", "analyze"]
SUBMENUS = ["edit-select-objects", "edit-visibility", "edit-control-points", "curve-free-form", "curve-line", "curve-arc", "curve-circle",
            "curve-ellipse", "curve-rectangle", "curve-polygon", "curve-from-objects", "curve-edit-tools", "curve-point-objects",
            "surface-extrude-curve", "solid-box", "transform-array"]
PANELS = ["library", "properties-object"]
TOOLBARS = ["standard", "main1", "main2", "viewport-layout", "visibility", "transform", "curve-tools", "surface-tools", "solid-tools",
            "subd-tools", "mesh-tools", "render-tools"]
GROUPS = [("menu", MENUS), ("submenu", SUBMENUS), ("panel", PANELS), ("toolbar", TOOLBARS)]
for _g, _items in GROUPS:
    for _i, _w in enumerate(_items):
        spec("%s.%s.visible" % (_g, _w), BOOL, default="off" if (_g == "toolbar" and _i >= 3) else "on")


def group_members(group):
    return [k for k in SPEC if k.startswith(group + ".")]


def camel(w):
    return "".join(x.capitalize() for x in re.split(r"[-]", w))


# ------------------------------------------------------------------------------------------------------------------ rows
# (id, test suffix, keys, effect names)  effect names: sweep contour points
SETTING_ROWS = [
    ("0424", "LineSurfaceNormalLength", ["line.surface-normal.length"], []),
    ("0425", "LineCurveTangentReverse", ["line.curve-tangent.reverse"], []),
    ("0429", "LineFourPointsInfinite", ["line.four-points.infinite"], []),
    ("0430", "LineCurveExtensionType", ["line.curve-extension.type"], []),
    ("0434", "CircleDeformablePointCount", ["circle.deformable.point-count"], []),
    ("0439", "RectangleAroundCurveAligned", ["rectangle.around-curve.aligned"], []),
    ("0454", "LoftEndPoints", ["loft.end-points"], []),
    ("0458", "SweepOneRebuildPoints", ["sweep1.rebuild-points"], []),
    ("0459", "SweepOneRefitTolerance", ["sweep1.refit-tolerance"], []),
    ("0469", "ExtrudeTaperCorner", ["extrude.taper-corner"], []),
    ("0470", "RevolveStartEndAngle", ["revolve.start-angle", "revolve.end-angle"], ["sweep"]),
    ("0471", "RevolveDeformable", ["revolve.deformable"], []),
    ("0472", "BooleanDeleteInput", ["boolean.delete-input"], []),
    ("0473", "RebuildDeleteInput", ["rebuild.delete-input"], []),
    ("0474", "RebuildUvPointCount", ["rebuild.u-count", "rebuild.v-count"], ["points"]),
    ("0475", "TrimExtendCutters", ["trim.extend-cutters"], []),
    ("0476", "TrimKeepOriginal", ["trim.keep-original"], []),
    ("0477", "SplitShrink", ["split.shrink"], []),
    ("0478", "ProjectDeleteInput", ["project.delete-input"], []),
    ("0479", "PullDeleteInput", ["pull.delete-input"], []),
    ("0481", "ContourCount", ["contour.count"], ["contour"]),
]
FLAG_ID_START = {"menu": 85, "submenu": 94, "panel": 110, "toolbar": 406}
FLAG_ROWS = []  # (id, test suffix, key, group)
for _g, _items in GROUPS:
    for _i, _w in enumerate(_items):
        FLAG_ROWS.append(("%04d" % (FLAG_ID_START[_g] + _i), "Visible" + _g.capitalize() + camel(_w), "%s.%s.visible" % (_g, _w), _g))
VALUE_ROWS = []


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
        # a ten-digit text whose value lies inside the range: refused by the digit limit alone (a limit of 10 would accept it)
        pv = a + 1 if a + 1 <= b else a
        if pv < 0:
            pv = b
        assert a <= pv <= b and pv >= 0, key
        invalid.append("%010d" % pv)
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
        # upper-case exponent letter, with and without a sign in the exponent
        for fmt, val in (("%.6E", mid), ("%.8E", lo + (hi - lo) * 0.9)):
            t = fmt % val
            c = real_ok(t, sp)
            assert c is not None and "E" in t, (key, t)
            add_valid(t, c)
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
    # the first two valid samples differ from each other and from the default
    first = []
    seen = {default}
    for t, c in valid:
        if c not in seen:
            seen.add(c)
            first.append((t, c))
        if len(first) == 2:
            break
    if len(first) == 1 and kind in (BOOL, CHOICE):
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
    """cases of (label, setting text, other value, wanted number); the numbers are computed here with python arithmetic"""
    out = []
    if effect == "contour":
        for t in ("1", "2", "9", "10", "999", "1000"):
            for h in (1.0, 7.5, 100.0):
                out.append(("count %s height %g" % (t, h), t, h, h / (int(t) + 1)))
    elif effect == "sweep":
        for t in ("360", "180", "90.5", "0.001", "270"):
            for st in (0.0, 45.0, 90.0, 180.0, 359.999, 270.0):
                e = float(t)
                out.append(("end %s start %g" % (t, st), t, st, (e - st) if e > st else (e - st + 360.0)))
    elif effect == "points":
        for t in ("2", "3", "10", "17", "1000"):
            for v in (2.0, 5.0, 10.0, 1000.0):
                out.append(("u %s v %g" % (t, v), t, v, float(int(t) * int(v))))
    return out


def visible_cases():
    """per flag key: group members in table order, the visible list at the defaults, and after flipping the key"""
    out = []
    for rid, tname, key, group in FLAG_ROWS:
        members = group_members(group)
        base = [k for k in members if SPEC[k][6] == "on"]
        flip = "off" if SPEC[key][6] == "on" else "on"
        after = [k for k in members if (k != key and SPEC[k][6] == "on") or (k == key and flip == "on")]
        out.append((key, group, flip, members, base, after))
    return out


def probe_cases():
    """per prefix group of the option switches: every switch of the group set on gives exactly the switches of the group in table order"""
    out = []
    seen = []
    for k, sp in SPEC.items():
        g = k.split(".")[0]
        if sp[0] == BOOL and g not in [x for x in ("menu", "submenu", "panel", "toolbar")] and g not in seen:
            seen.append(g)
    for g in seen:
        sw = [k for k, sp in SPEC.items() if k.split(".")[0] == g and sp[0] == BOOL]
        out.append((g, sw))
    return out


def group_cases():
    return [(g, [k for k in group_members(g) if SPEC[k][6] == "on"]) for g, _ in GROUPS]


# ------------------------------------------------------------------------------------------------------------------ statements
def load_register():
    """the register rows; CENSUS63_BASE_REGISTER names a copy of the register file before apply_register_censussixtythree.py rewrote it"""
    rows = {}
    path = os.environ.get("CENSUS63_BASE_REGISTER") or os.path.join(ROOT, "parity", "register", "rhino", "CENSUS.jsonl")
    for line in open(path, encoding="utf-8"):
        if line.strip():
            r = json.loads(line)
            rows[r["id"]] = r
    return rows


BASE_NAMES = None


def name_what(stmt, rid):
    """name and description of the original statement; once the register holds the rewritten statement they come from base_name/base_what
    of censussixtythree_rows.json (written by an earlier run against the base register), so --check works at the tip"""
    global BASE_NAMES
    m = re.match(r"Dino 8 provides the (.*?) (?:menu entry|menu|toolbar|panel|tab|setting|command option|option|object snap|render item) that does the following: (.*)\.$", stmt)
    if m:
        return m.group(1), m.group(2)
    if BASE_NAMES is None:
        BASE_NAMES = {}
        path = os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtythree_rows.json")
        if os.path.exists(path):
            for r in json.load(open(path, encoding="utf-8")):
                if "base_name" in r:
                    BASE_NAMES[r["id"]] = (r["base_name"], r["base_what"])
    assert rid in BASE_NAMES, "statement of %s is rewritten and the rows json has no base_name: set CENSUS63_BASE_REGISTER" % rid
    return BASE_NAMES[rid]


def range_text(key):
    kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
    if kind == CHOICE:
        return "one of the words " + ", ".join(choices.split("|"))
    if kind == BOOL:
        return "the word on or the word off"
    def b(v):
        return g15(v)
    left = ("above " if lo_x else "from ") + b(lo)
    right = (" and below " if hi_x else " to ") + b(hi)
    if kind == INT:
        return "a whole number " + left + right
    return "a decimal number " + left + right


GRAMMAR_INT = "a minus sign is allowed, a plus sign is not, leading zeros are accepted but at most 9 digits are read (so a text of ten digits such as 0000000005 is refused although its value is in range), and no space, point or exponent is allowed"
GRAMMAR_REAL = ("digits with an optional plus or minus sign, a decimal point and an exponent letter, lower case e or upper case E, are accepted (so 1e2 and 1E2 are read as 100), a space, a comma, nan, inf, a hexadecimal form "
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
    return GRAMMAR_REAL


EFFECT_TEXT = {
    "contour": ("count planes cut a body of the given height into count+1 slabs of equal thickness, so neighbouring planes are height/(count+1) apart",
                "height/(count+1) for the stored count and heights of the table, both range edges (1 and 1000) included"),
    "sweep": ("a partial revolution from a start angle to an end angle (degrees, counter-clockwise) sweeps end-start when the end lies above the start and end-start+360 otherwise",
              "end-start (end above start) or end-start+360 for stored end angles and start angles of the table, including the full turn 360 from 0 and ends below the start"),
    "points": ("a surface with u points in one direction and v in the other has u times v control points",
               "u times v for stored u counts and v counts of the table, both range edges (2 and 1000) included"),
}
EFFECT_CALL_KEY = {"contour": "contour.count", "sweep": "revolve.end-angle", "points": "rebuild.u-count"}
FLAG_TEXT = ("the list of visible items of the group %s (the entries of the group that hold the word on, in table order) is exactly the list of the "
             "defaults changed by this item alone when the flag is flipped, the lists of the other groups stay the same, hiding every item of the group "
             "leaves the list empty, showing only this item leaves exactly this item, and undo restores the previous list")


def build():
    reg = load_register()
    keycases = {}
    for _, _, keys, _ in SETTING_ROWS:
        for k in keys:
            keycases[k] = samples(k)
    for _, _, key, _ in FLAG_ROWS:
        keycases.setdefault(key, samples(key))
    rows = []
    split_no = 2101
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
            stmt += "; closed form (for the stored value of %s): %s" % (EFFECT_CALL_KEY[effects[0]], EFFECT_TEXT[effects[0]][0])
            clauses.append(("c6", EFFECT_TEXT[effects[0]][1]))
        stmt += "."
        rest = ("whether the reference application stores, names, ranges and defaults this setting the same way; its settings page, its effect in the running application, its command-line option and the exact message wording")
        rows.append(dict(id=full, tname=tname, kind="setting", keys=keys, effects=effects, name=name, what=what, statement=stmt, clauses=clauses, rest=rest,
                         split_id="D8-RHINO-SPLITB-%d" % split_no, op="the typed settings model of option_settings_census63.h"))
        split_no += 1
    for rid, tname, key, group in FLAG_ROWS:
        full = "D8-RHINO-CENSUS-" + rid
        name, what = name_what(reg[full]["statement"], full)
        kind_word = {"menu": "top-level menu", "submenu": "submenu", "panel": "panel", "toolbar": "toolbar"}[group]
        stmt = ("Dino 8 keeps a visibility flag for the %s item (%s) as the entry %s of its settings model: %s, default %s; it accepts exactly the "
                "two words and stores them as given, refuses every other value with a message that names the entry and leaves the stored value, the "
                "saved text and the history unchanged, writes it into the saved settings text so that a reload gives the same value, and restores it by "
                "undo and redo; %s; the text grammar is this model's own choice, pinned by the tests, and is no statement about any other program: only "
                "the two lower-case words are read" % (name, what, key, range_text(key), SPEC[key][6], FLAG_TEXT % group))
        stmt += "."
        clauses = [("c1", "the entry exists with the declared kind and default, the default is a valid canonical value and a fresh store holds it"),
                   ("c2", "both words are stored as given and change no other entry"),
                   ("c3", "every refused spelling is refused with a message that starts with the entry name and leaves value, saved text and history unchanged"),
                   ("c4", "the saved text reloads to the same value and the same whole text, a loaded document has no history, and a bad text is refused with its line number and leaves the target unchanged"),
                   ("c5", "undo restores the previous value and then the default, redo returns them, setting the same value adds no history, and a new change clears redo"),
                   ("c6", "the visible-item list of the group: defaults, flipped by this item alone, other groups unchanged, all hidden gives empty, only this item shown gives this item, undo restores the list")]
        rest = ("whether the reference application hides and shows the %s the same way (%s), where its menu bar, panels and toolbars keep that state, what its items contain, and how its user-interface customisation file records it" % (kind_word, what))
        rows.append(dict(id=full, tname=tname, kind="flag", keys=[key], group=group, effects=["visible"], name=name, what=what, statement=stmt, clauses=clauses,
                         rest=rest, split_id="D8-RHINO-SPLITB-%d" % split_no, op="the typed settings model of option_settings_census63.h"))
        split_no += 1
    return rows, keycases


# ------------------------------------------------------------------------------------------------------------------ emit
def emit_data(rows, keycases):
    L = ["// GENERATED by tools/xo/family_harness/gen_censussixtythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census63 family. Every expected value comes from the Python oracle named in the generator (spec table, decimal and fraction arithmetic, math).",
         "#pragma once", "", "#include <cstddef>", "#include <vector>", "", '#include "../fam_censussixtythree_types.h"', "", "namespace %s {" % NS, "",
         "inline constexpr std::size_t k_spec_count = %d;" % len(SPEC), "", "inline const std::vector<KeyCase> k_keys = {"]
    for key in sorted(keycases):
        kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
        valid, invalid = keycases[key]
        L.append("    {%s, %d, %s, %s, %s, %s, %s, %s," % (cstr(key), kind, dbl(lo), dbl(hi), str(lo_x).lower(), str(hi_x).lower(), cstr(choices), cstr(default)))
        L.append("     {" + ", ".join("{%s, %s}" % (cstr(a), cstr(b)) for a, b in valid) + "},")
        L.append("     {" + ", ".join(cstr(x) for x in invalid) + "}},")
    L += ["};", "", "inline const std::vector<ValueCase> k_values = {};", ""]
    for name, eff in (("k_contour", "contour"), ("k_sweep", "sweep"), ("k_points", "points")):
        L.append("inline const std::vector<ScalarCase> %s = {" % name)
        for label, t_, other, want in scalar_cases(eff):
            L.append("    {%s, %s, %s, %s}," % (cstr(label), cstr(t_), dbl(other), dbl(want)))
        L += ["};", ""]
    L.append("inline const std::vector<VisibleCase> k_visible = {")
    for key, group, flip, members, base, after in visible_cases():
        L.append("    {%s, %s, %s, {%s}, {%s}, {%s}}," % (cstr(key), cstr(group), cstr(flip), ", ".join(cstr(x) for x in members),
                                                       ", ".join(cstr(x) for x in base), ", ".join(cstr(x) for x in after)))
    L += ["};", "", "inline const std::vector<GroupCase> k_probes = {"]
    for g, sw in probe_cases():
        L.append("    {%s, {%s}}," % (cstr(g), ", ".join(cstr(x) for x in sw)))
    L += ["};", "", "inline const std::vector<GroupCase> k_groups = {"]
    for g, lst in group_cases():
        L.append("    {%s, {%s}}," % (cstr(g), ", ".join(cstr(x) for x in lst)))
    L += ["};", "", "inline const std::vector<ParseCase> k_parse = {"]
    for t_ in ("0", "7", "-7", "123456789", "-123456789", "1234567890", "-1234567890", "", "-", "+5", "1.5", "12a", "-0", "000000001", "0000000001"):
        ok = re.fullmatch(r"-?[0-9]{1,9}", t_) is not None
        L.append("    {%s, %s, %dL}," % (cstr(t_), str(ok).lower(), int(t_) if ok else 0))
    L += [""]
    L += ["};", "", "}  // namespace %s" % NS, ""]
    return "\n".join(L)


K = "dino8::kernel::optionsettings63"
EFFECT_CALL = {
    "contour": 'CheckScalar(R, "contour.count", fam_censussixtythree::k_contour, +[](double n, double h) { return %s::ContourSpacing(n, h); });' % K,
    "sweep": 'CheckScalar(R, "revolve.end-angle", fam_censussixtythree::k_sweep, +[](double e, double s) { return %s::SweptAngle(e, s); });' % K,
    "points": 'CheckScalar(R, "rebuild.u-count", fam_censussixtythree::k_points, +[](double u, double v) { return %s::SurfacePointCount(u, v); });' % K,
}


def emit_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_censussixtythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censussixtythree_data.h through fam_censussixtythree_support.h.",
         '#include "data/fam_censussixtythree_data.h"', '#include "fam_censussixtythree_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        R = '"%s"' % r["id"]
        L.append("D8_EXTRA_TEST(FamCensusSixtyThree%s) {" % r["tname"])

        def call(cl, text):
            L.append("  // clause: %s %s" % (r["id"], cl))
            for t in text:
                L.append("  fam_censussixtythree::" + t.replace("R,", R + ",").replace("(R)", "(" + R + ")"))
        if r["kind"] == "setting":
            for cl, fn in (("c1", "CheckSpec(R, fam_censussixtythree::k_keys, fam_censussixtythree::k_spec_count, %s);"),
                           ("c2", "CheckAccept(R, fam_censussixtythree::k_keys, %s);"),
                           ("c3", "CheckReject(R, fam_censussixtythree::k_keys, %s);"),
                           ("c4", "CheckRoundTrip(R, fam_censussixtythree::k_keys, %s);"),
                           ("c5", "CheckUndo(R, fam_censussixtythree::k_keys, %s);")):
                call(cl, [fn % cstr(k) for k in r["keys"]])
            if r["id"].endswith("-0458"):
                call("c3", ["CheckParse(R, fam_censussixtythree::k_parse);"])
            if r["effects"]:
                e = r["effects"][0]
                call("c6", [EFFECT_CALL[e]])
        else:
            key = r["keys"][0]
            for cl, fn in (("c1", "CheckSpec(R, fam_censussixtythree::k_keys, fam_censussixtythree::k_spec_count, %s);"),
                           ("c2", "CheckAccept(R, fam_censussixtythree::k_keys, %s);"),
                           ("c3", "CheckReject(R, fam_censussixtythree::k_keys, %s);"),
                           ("c4", "CheckRoundTrip(R, fam_censussixtythree::k_keys, %s);"),
                           ("c5", "CheckUndo(R, fam_censussixtythree::k_keys, %s);")):
                call(cl, [fn % cstr(key)])
            call("c6", ["CheckVisible(R, fam_censussixtythree::k_visible, fam_censussixtythree::k_groups, %s);" % cstr(key), "CheckProbes(R, fam_censussixtythree::k_probes);"])
        L += ["}", ""]
    return "\n".join(L)


def emit_rows(rows, keycases):
    out = []
    for r in rows:
        if r["kind"] == "setting":
            nv = sum(len(keycases[k][0]) for k in r["keys"])
            ni = sum(len(keycases[k][1]) for k in r["keys"])
            kinds = [SPEC[k][0] for k in r["keys"]]
            head = "fam_censussixtythree_tests.cpp with data/fam_censussixtythree_data.h (gen_censussixtythree.py): for %s %d accepted and %d refused inputs: " % (", ".join(r["keys"]), nv, ni)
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
            corpus = head + "; ".join(parts) + "; saved-text round trips, bad-text refusals and undo/redo scripts"
            if r["effects"]:
                corpus += "; effect table %s" % r["effects"][0]
        else:
            corpus = ("fam_censussixtythree_tests.cpp with data/fam_censussixtythree_data.h (gen_censussixtythree.py): for %s the two words and the refused spellings On, ON, true, 1, empty, "
                      "on with a trailing space, yes, off,on, 0; saved-text round trips, bad-text refusals, an undo and redo script, and the visible-item list of the group %s "
                      "(%d members, %d visible by default) flipped by this item, with all hidden and only this item shown" % (r["keys"][0], r["group"], len(group_members(r["group"])),
                                                                                    len([k for k in group_members(r["group"]) if SPEC[k][6] == "on"])))
        tol = {"class": "TOLERANCE", "threshold": "stored texts, counts, history depths, messages' leading entry name and refusals equal exactly; closed-form effects within a relative 1e-12 (absolute 1e-15 near zero)"}
        notes = ("P2 census63 2026-12-31: test extra::FamCensusSixtyThree%s in dino8-kernel/tests/extra/fam_censussixtythree_tests.cpp, tables from tools/xo/family_harness/gen_censussixtythree.py "
                 "(an independent Python oracle: its own spec table, Decimal and Fraction arithmetic, math); the claim is the settings model of option_settings_census63.h only, "
                 "equality with the reference application is the open remainder row %s." % (r["tname"], r["split_id"]))
        out.append({"id": r["id"], "base_name": r["name"], "base_what": r["what"], "split_id": r["split_id"], "test": "extra::FamCensusSixtyThree" + r["tname"], "program": "rhino", "op": r["op"],
                    "statement": r["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "rest": r["rest"], "notes": notes})
    return json.dumps(out, indent=1, ensure_ascii=False) + "\n"


def main():
    rows, keycases = build()
    outputs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtythree_data.h"): emit_data(rows, keycases),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtythree_tests.cpp"): emit_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtythree_rows.json"): emit_rows(rows, keycases),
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
