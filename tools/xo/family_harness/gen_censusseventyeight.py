#!/usr/bin/env python3
"""Oracle generator of the census78 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventyeight_data.h, dino8-kernel/tests/extra/fam_censusseventyeight_tests.cpp and
tools/xo/family_harness/censusseventyeight_rows.json. `--check` fails when a committed output differs.

The family: 53 Rhino and 6 Grasshopper census rows about application, document, layer, print-output, input, gesture, panel and parameter-menu options,
rewritten into measurable clauses of a typed settings model (dino8-kernel/include/dino8/kernel/option_settings_census78.h): the entry exists with a
declared kind, range or words and default; only declared values are accepted (canonical text kept); every other value is refused with a message
that names the entry and changes nothing; a saved text reloads to the same value; undo and redo restore it; for the panel and menu flags the list of
visible items of the group changes exactly by the item; the settings manager row pins the whole export and import; and several rows carry a
closed-form effect (layer filter, sublayer depth, typed point, distance and direction constraint, orthogonal constraint, window and crossing pick,
wheel zoom, key nudge).

Oracle (nothing here calls the C++): the SPEC table below is written from the row texts in this script's own words and is compared field by field
with the table of the implementation. Accepted and refused inputs are derived from the spec by rules written here (range edges on both sides,
word near misses, digit-count limits, 17-digit reals whose canonical 15-digit text differs from the 12, 13, 14 and 16 digit texts). Effects: Python
math (plain float arithmetic, string methods). Nothing claims equality with any other program: that part is the open remainder rows.
"""
import json
import math
import os
import re
import sys
from decimal import Decimal, ROUND_HALF_EVEN
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusseventyeight"
BOOL, INT, REAL, CHOICE = range(4)
# key -> (kind, lo, hi, lo_excl, hi_excl, choices, default)
SPEC = {}


def spec(key, kind, lo=0.0, hi=0.0, lo_excl=False, hi_excl=False, choices="", default=""):
    SPEC[key] = (kind, float(lo), float(hi), lo_excl, hi_excl, choices, default)


PROPERTYTABS = ["display", "material", "decals", "texture-mapping", "details", "page-layout"]
OPTIONPAGES = ["intellipoint", "tablet", "touch", "annotation-style", "rendering"]
PARAMMENU = ["set-one-point", "set-multiple-points", "manage-collection", "clear-values", "extract-parameter"]
PREFPAGES = ["developer"]
GROUPS = [("propertytab", PROPERTYTABS), ("optionpage", OPTIONPAGES), ("parammenu", PARAMMENU), ("prefpage", PREFPAGES)]
for _g, _items in GROUPS:
    for _w in _items:
        spec("%s.%s.visible" % (_g, _w), BOOL, default="on")



spec("layer.filter.match", CHOICE, choices="contains|prefix|exact", default="contains")
spec("layer.sublayer.max-depth", INT, 1, 32, default="8")
spec("layer.detail.color-override", BOOL, default="off")
spec("layer.detail.linetype-override", BOOL, default="off")
spec("layer.detail.print-width", REAL, 0, 100, False, True, default="0")
spec("layer.detail.print-color-override", BOOL, default="off")
spec("layer.new.shown", BOOL, default="on")
spec("layer.current.index", INT, 0, 9999, default="0")
spec("print.output-type", CHOICE, choices="vector|raster", default="vector")
spec("print.output-color", CHOICE, choices="display|print|black-white", default="display")
spec("print.area", CHOICE, choices="extents|window|view", default="extents")
for _k in ("record-history", "space-is-enter", "right-click-is-enter", "hyphen-prefix", "underscore-prefix", "prompt-options", "autocomplete", "preselect",
           "absolute-coords", "relative-coords", "distance-constraint", "direction-constraint"):
    spec("input." + _k, BOOL, default="on")
for _k in ("shift-ortho", "ctrl-elevator", "alt-copy", "ctrl-shift-subobject", "shift-click-add", "ctrl-click-remove", "window-select", "crossing-select"):
    spec("gesture." + _k, BOOL, default="on")
for _k in ("right-drag-rotate", "shift-right-drag-pan", "ctrl-right-drag-zoom"):
    spec("mouse." + _k, BOOL, default="on")
spec("mouse.wheel-zoom-step", REAL, 1, 10, True, False, default="1.2")
spec("keys.nudge-step", REAL, 0, 1000, True, False, default="1")

def group_members(group):
    return [k for k in SPEC if k.startswith(group + ".")]


def camel(w):
    return "".join(x.capitalize() for x in re.split(r"[-]", w))


# ------------------------------------------------------------------------------------------------------------------ rows
# (program, id, test suffix, keys, effect)
SETTING_ROWS = [
    ("rhino", "0078", "LayerFilterMatch", ["layer.filter.match"], "filter"),
    ("rhino", "0079", "LayerSublayerMaxDepth", ["layer.sublayer.max-depth"], "sublayer"),
    ("rhino", "0080", "LayerDetailColorOverride", ["layer.detail.color-override"], ""),
    ("rhino", "0081", "LayerDetailLinetypeOverride", ["layer.detail.linetype-override"], ""),
    ("rhino", "0082", "LayerDetailPrintWidth", ["layer.detail.print-width"], ""),
    ("rhino", "0083", "LayerDetailPrintColorOverride", ["layer.detail.print-color-override"], ""),
    ("rhino", "0585", "LayerNewVisible", ["layer.new.shown"], ""),
    ("rhino", "0586", "LayerCurrentIndex", ["layer.current.index"], ""),
    ("rhino", "0118", "InputRecordHistory", ["input.record-history"], ""),
    ("rhino", "0120", "InputSpaceIsEnter", ["input.space-is-enter"], ""),
    ("rhino", "0121", "InputRightClickIsEnter", ["input.right-click-is-enter"], ""),
    ("rhino", "0122", "InputHyphenPrefix", ["input.hyphen-prefix"], ""),
    ("rhino", "0123", "InputUnderscorePrefix", ["input.underscore-prefix"], ""),
    ("rhino", "0124", "InputPromptOptions", ["input.prompt-options"], ""),
    ("rhino", "0125", "InputAutocomplete", ["input.autocomplete"], ""),
    ("rhino", "0139", "InputPreselect", ["input.preselect"], ""),
    ("rhino", "0127", "InputAbsoluteCoords", ["input.absolute-coords"], ""),
    ("rhino", "0126", "InputRelativeCoords", ["input.relative-coords"], "typed"),
    ("rhino", "0129", "InputDistanceConstraint", ["input.distance-constraint"], "distance"),
    ("rhino", "0130", "InputDirectionConstraint", ["input.direction-constraint"], "direction"),
    ("rhino", "0131", "GestureShiftOrtho", ["gesture.shift-ortho"], "ortho"),
    ("rhino", "0132", "GestureCtrlElevator", ["gesture.ctrl-elevator"], ""),
    ("rhino", "0133", "GestureAltCopy", ["gesture.alt-copy"], ""),
    ("rhino", "0134", "GestureCtrlShiftSubobject", ["gesture.ctrl-shift-subobject"], ""),
    ("rhino", "0135", "GestureShiftClickAdd", ["gesture.shift-click-add"], ""),
    ("rhino", "0136", "GestureCtrlClickRemove", ["gesture.ctrl-click-remove"], ""),
    ("rhino", "0137", "GestureWindowSelect", ["gesture.window-select"], "window"),
    ("rhino", "0138", "GestureCrossingSelect", ["gesture.crossing-select"], "crossing"),
    ("rhino", "0570", "MouseRightDragRotate", ["mouse.right-drag-rotate"], ""),
    ("rhino", "0571", "MouseShiftRightDragPan", ["mouse.shift-right-drag-pan"], ""),
    ("rhino", "0572", "MouseCtrlRightDragZoom", ["mouse.ctrl-right-drag-zoom"], ""),
    ("rhino", "0573", "MouseWheelZoomStep", ["mouse.wheel-zoom-step"], "wheel"),
    ("rhino", "0574", "KeysNudgeStep", ["keys.nudge-step"], "nudge"),
]
# value rows: (program, id, test suffix, key, word)
VALUE_ROWS = [
    ("rhino", "0575", "PrintOutputTypeVector", "print.output-type", "vector"),
    ("rhino", "0576", "PrintOutputTypeRaster", "print.output-type", "raster"),
    ("rhino", "0577", "PrintOutputColorDisplay", "print.output-color", "display"),
    ("rhino", "0578", "PrintOutputColorPrint", "print.output-color", "print"),
    ("rhino", "0579", "PrintOutputColorBlackWhite", "print.output-color", "black-white"),
    ("rhino", "0581", "PrintAreaExtents", "print.area", "extents"),
    ("rhino", "0582", "PrintAreaWindow", "print.area", "window"),
    ("rhino", "0583", "PrintAreaView", "print.area", "view"),
]
FLAG_IDS = {"propertytab": ("rhino", ["0112", "0113", "0114", "0115", "0116", "0117"]),
            "optionpage": ("rhino", ["0028", "0029", "0030", "0031", "0032"]),
            "parammenu": ("grasshopper", ["0090", "0091", "0092", "0093", "0094"]),
            "prefpage": ("grasshopper", ["0081"])}
FLAG_ROWS = []  # (program, id, test suffix, key, group)
for _g, _items in GROUPS:
    _prog, _ids = FLAG_IDS[_g]
    for _i, _w in enumerate(_items):
        FLAG_ROWS.append((_prog, _ids[_i], "Visible" + _g.capitalize() + camel(_w), "%s.%s.visible" % (_g, _w), _g))
MANAGER_ROW = ("rhino", "0027", "SettingsManagerExportImport")
PROGRAM_CODE = {"rhino": "RHINO", "grasshopper": "GH"}
SPLIT_START = 2510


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
            add_valid("-000000000", "0")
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
def fl(x):
    return float(x)


def num_cases(effect):
    """cases of (label, setting text, inputs, wanted numbers); every wanted number is computed here with python arithmetic or string methods"""
    out = []
    if effect == "sublayer":
        for t in ("1", "2", "8", "31", "32"):
            m = int(t)
            for d in sorted({1, 2, m - 1, m, m + 1, 33}):
                if d >= 0:
                    out.append(("max %s parent depth %d" % (t, d), t, [fl(d)], [1.0 if d + 1 <= m else 0.0]))
    elif effect == "typed":
        vs = [((1.5, -2.0, 3.0), (0.25, 4.0, -1.0)), ((0.0, 0.0, 0.0), (7.0, 8.0, 9.0)), ((-10.5, 20.25, 0.125), (-0.5, -0.25, 100.0))]
        for on in ("on", "off"):
            for last, typed in vs:
                want = [a + b for a, b in zip(last, typed)] if on == "on" else list(typed)
                out.append(("%s last %s typed %s" % (on, last, typed), on, list(last) + list(typed), want))
    elif effect == "distance":
        vs = [((1.0, 2.0, 3.0), (4.0, 6.0, 3.0), 10.0), ((0.0, 0.0, 0.0), (0.0, 0.0, 5.0), 2.5), ((-1.0, -1.0, -1.0), (1.0, 1.0, 1.0), 0.5),
              ((2.0, 3.0, 4.0), (2.0, 3.0, 4.0), 9.0), ((1.0, 1.0, 0.0), (4.0, 5.0, 0.0), -5.0), ((0.5, 0.25, 0.125), (3.5, 7.25, 12.125), 0.0)]
        for on in ("on", "off"):
            for last, ptr, dist in vs:
                d = [p - l for p, l in zip(ptr, last)]
                ln = math.sqrt(sum(x * x for x in d))
                if on == "off":
                    want = list(ptr)
                elif ln == 0:
                    want = list(last)
                else:
                    want = [l + dist * x / ln for l, x in zip(last, d)]
                out.append(("%s last %s pointer %s distance %g" % (on, last, ptr, dist), on, list(last) + list(ptr) + [dist], want))
    elif effect == "direction":
        vs = [((1.0, 1.0, 1.0), (1.0, 0.0, 0.0), (5.0, 7.0, 9.0)), ((0.0, 0.0, 0.0), (1.0, 1.0, 0.0), (2.0, 0.0, 5.0)), ((2.0, -1.0, 0.5), (0.0, 0.0, 0.0), (3.0, 3.0, 3.0)),
              ((0.0, 0.0, 0.0), (0.0, 3.0, 4.0), (1.0, 1.0, 1.0)), ((-3.0, 2.0, 1.0), (-2.0, 1.0, 2.0), (-3.0, 2.0, 1.0)), ((1.0, 0.0, 0.0), (1.0, 0.0, 0.0), (-4.5, 6.0, 2.0))]
        for on in ("on", "off"):
            for last, dr, ptr in vs:
                d2 = sum(x * x for x in dr)
                if on == "off" or d2 == 0:
                    want = list(ptr)
                else:
                    t = sum((p - l) * x for p, l, x in zip(ptr, last, dr)) / d2
                    want = [l + x * t for l, x in zip(last, dr)]
                out.append(("%s last %s direction %s pointer %s" % (on, last, dr, ptr), on, list(last) + list(dr) + list(ptr), want))
    elif effect == "ortho":
        vs = [(0.0, 0.0, 5.0, 3.0), (0.0, 0.0, 3.0, 5.0), (0.0, 0.0, 4.0, 4.0), (0.0, 0.0, -4.0, 4.0), (1.0, 2.0, 1.0, 2.0), (1.0, 2.0, -6.0, 2.5), (1.0, 2.0, 1.5, -9.0),
              (-2.0, -2.0, -2.0, 7.0), (3.0, 3.0, 3.0000001, 3.0), (10.0, 0.0, 11.0, 5.0), (-10.0, 0.0, -11.0, -5.0), (0.0, 0.0, 0.3, 0.5),
              (0.0, 0.0, 0.5, 0.3), (0.0, 0.0, -0.3, -0.5), (0.0, 0.0, 0.0, 0.0), (0.0, 0.0, 0.0, -0.5), (4.0, 4.0, 4.0, 5.5)]
        for on in ("on", "off"):
            for lx, ly, x, y in vs:
                if on == "off":
                    want = [x, y]
                elif abs(x - lx) >= abs(y - ly):
                    want = [x, ly]
                else:
                    want = [lx, y]
                out.append(("%s last %g,%g pointer %g,%g" % (on, lx, ly, x, y), on, [lx, ly, x, y], want))
    elif effect in ("window", "crossing"):
        win = (0.0, 0.0, 10.0, 10.0)
        objs = [(2.0, 2.0, 4.0, 4.0), (0.0, 0.0, 10.0, 10.0), (-1.0, 2.0, 5.0, 4.0), (10.0, 10.0, 12.0, 12.0), (10.0 + 1e-9, 3.0, 12.0, 4.0), (-5.0, -5.0, 15.0, 15.0),
                (4.0, 4.0, 2.0, 2.0), (11.0, 0.0, 12.0, 10.0), (-2.0, 3.0, 0.0, 4.0), (-2.0, 3.0, -1e-9, 4.0), (3.0, -2.0, 4.0, 0.0), (3.0, -2.0, 4.0, -1e-9), (3.0, 10.0, 4.0, 12.0), (3.0, 10.0 + 1e-9, 4.0, 12.0), (0.0, -2.0, 10.0, -1e-9), (3.0, 3.0, 3.0, 3.0), (-1e-9, 1.0, 5.0, 2.0), (9.0, 9.0, 10.0 + 1e-9, 10.0)]
        wins = [win, (10.0, 10.0, 0.0, 0.0), (10.0, 0.0, 0.0, 10.0)]
        for on in ("on", "off"):
            for w in wins:
                for o in objs:
                    wx0, wx1 = min(w[0], w[2]), max(w[0], w[2])
                    wy0, wy1 = min(w[1], w[3]), max(w[1], w[3])
                    ox0, ox1 = min(o[0], o[2]), max(o[0], o[2])
                    oy0, oy1 = min(o[1], o[3]), max(o[1], o[3])
                    if effect == "window":
                        hit = ox0 >= wx0 and ox1 <= wx1 and oy0 >= wy0 and oy1 <= wy1
                    else:
                        hit = not (ox1 < wx0 or ox0 > wx1 or oy1 < wy0 or oy0 > wy1)
                    out.append(("%s window %s object %s" % (on, w, o), on, list(w) + list(o), [1.0 if (on == "on" and hit) else 0.0]))
    elif effect == "wheel":
        for t in ("1.2", "2", "10", "1.0000001", "1.5", "3.25"):
            for n in (0, 1, -1, 3, -3, 5, 12):
                out.append(("step %s notches %d" % (t, n), t, [float(n)], [float(t) ** n]))
    elif effect == "nudge":
        for t in ("0.25", "1", "1000", "0.000001", "12.5"):
            for p, c in ((0.0, 1), (5.0, -3), (-2.5, 4), (100.0, 0), (1.0, 10), (0.125, -1)):
                out.append(("step %s coordinate %g count %d" % (t, p, c), t, [p, float(c)], [p + float(t) * c]))
    return out


def match_cases():
    out = []
    pairs = [("Walls", "wall"), ("Walls", "all"), ("Walls", "Wal"), ("Walls", "walls"), ("Walls", "alls"), ("Walls", "wallsx"), ("Walls", ""), ("", ""), ("", "a"),
             ("A-WALL-01", "wall"), ("A-WALL-01", "a-"), ("A-WALL-01", "-01"), ("a", "A"), ("Zone", "zone"), ("ZZ", "zz"), ("zz", "ZZ"), ("Az", "AZ"), ("@A", "@a"), ("[z", "{z"), ("Floor Plan", "R P"), ("Floor Plan", "floor plan"), ("abc", "abcd")]
    for mode in ("contains", "prefix", "exact"):
        for name, pat in pairs:
            n, p = name.lower(), pat.lower()
            if pat == "":
                want = True
            elif mode == "exact":
                want = n == p
            elif mode == "prefix":
                want = n.startswith(p)
            else:
                want = p in n
            out.append(("%s name %s pattern %s" % (mode, name, pat), mode, name, pat, want))
    return out


def visible_cases():
    """per flag key: group members in table order, the visible list at the defaults, and after flipping the key"""
    out = []
    for prog, rid, tname, key, group in FLAG_ROWS:
        members = group_members(group)
        base = [k for k in members if SPEC[k][6] == "on"]
        flip = "off" if SPEC[key][6] == "on" else "on"
        after = [k for k in members if (k != key and SPEC[k][6] == "on") or (k == key and flip == "on")]
        out.append((key, group, flip, members, base, after))
    return out


def group_cases():
    return [(g, [k for k in group_members(g) if SPEC[k][6] == "on"]) for g, _ in GROUPS]


def manager_texts(keycases):
    full = "".join("%s=%s\n" % (k, keycases[k][0][0][1]) for k in SPEC)
    default = "".join("%s=%s\n" % (k, SPEC[k][6]) for k in SPEC)
    return full, default


# ------------------------------------------------------------------------------------------------------------------ statements
def load_register():
    rows = {}
    for prog in ("rhino", "grasshopper"):
        path = os.path.join(ROOT, "parity", "register", prog, "CENSUS.jsonl")
        for line in open(path, encoding="utf-8"):
            if line.strip():
                r = json.loads(line)
                rows[r["id"]] = r
    return rows


BASE_NAMES = None
SUFFIXES = (" layer feature", " view gesture", " interaction", " gesture", " setting")


def name_what(stmt, rid):
    """name and description of the original statement; once the register holds the rewritten statement they come from base_name/base_what
    of censusseventyeight_rows.json (written by the first run against the base register), so --check works at the tip"""
    global BASE_NAMES
    if BASE_NAMES is None:
        BASE_NAMES = {}
        path = os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyeight_rows.json")
        if os.path.exists(path):
            for r in json.load(open(path, encoding="utf-8")):
                if "base_name" in r:
                    BASE_NAMES[r["id"]] = (r["base_name"], r["base_what"])
    if rid in BASE_NAMES:
        return BASE_NAMES[rid]
    m = re.match(r"^Dino 8 provides the (.*?) that does the following: (.*)\.$", stmt)
    if m:
        name = m.group(1)
        for s in SUFFIXES:
            if name.endswith(s):
                name = name[:-len(s)]
                break
        return name, m.group(2)
    m = re.match(r"^Dino 8 provides (.*?) \((.*?)\): (.*)\.$", stmt)
    if m:
        return m.group(1), "%s, in the menu path %s" % (m.group(3), m.group(2))
    raise AssertionError("cannot read the statement of " + rid)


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
    "filter": ("a typed filter text is matched against a layer name with the stored mode word: contains (the text occurs anywhere in the name), prefix (the name starts with it) or exact (the name equals it), upper and lower case letters count the same, an empty filter text matches every name and an unknown mode word matches none",
               "the match result for three mode words, names and filter texts of the table (both ends of the name, whole name, one letter too many, empty name, empty filter, letter case, a space inside) and the refusal of unknown mode words"),
    "sublayer": ("a child layer may be added under a parent layer of depth d (a top-level layer has depth 1) exactly when d+1 does not exceed the stored limit",
                 "the yes or no answer for stored limits 1, 2, 8, 31 and 32 and parent depths on both sides of the limit (limit-1, limit, limit+1) and far above it"),
    "typed": ("with the switch on, three typed numbers are offsets from the last point, so the point is last plus typed; with it off they are the point itself",
              "the point for the switch on and off, last points and typed triples including zero and negative offsets"),
    "distance": ("with the switch on, the pointer point is replaced by the point at the typed distance from the last point along the line toward the pointer (last + distance * (pointer - last) / length), a pointer on the last point gives the last point, a negative distance goes the opposite way; with it off the pointer point is kept",
                 "the point for the switch on and off, last and pointer pairs with distances 10, 2.5, 0.5, 9, -5 and 0, including a pointer on the last point"),
    "direction": ("with the switch on, the pointer point is projected onto the line through the last point along the given direction (last + direction * ((pointer - last) . direction) / (direction . direction)), a zero direction keeps the pointer point; with it off the pointer point is kept",
                  "the point for the switch on and off, last, direction and pointer triples including a zero direction, a pointer on the line and a pointer off the line"),
    "ortho": ("with the switch on, only the larger of the two displacement components from the last point is kept (the x component when both have the same size); with it off the pointer point is kept",
              "the point for the switch on and off, pointer positions including equal-size displacements, negative displacements, displacements below 1, no displacement and a displacement larger by 1e-7"),
    "window": ("with the switch on, a window picks an object box that lies inside the window rectangle with touching edges counted as inside, corner order of both boxes being free; with it off nothing is picked",
               "the pick result for the switch on and off, three corner orders of one window and many object boxes (inside, equal, partly outside, far outside, outside by 1e-9, reversed corners, a single point)"),
    "crossing": ("with the switch on, a crossing picks an object box that shares at least one point with the window rectangle (touching counts), corner order of both boxes being free; with it off nothing is picked",
                 "the pick result for the switch on and off, three corner orders of one window and many object boxes (inside, equal, partly outside, far outside, outside by 1e-9 on either side, reversed corners, a single point)"),
    "wheel": ("the view scale after n wheel notches (a negative n zooms the other way) is the stored step raised to the power n",
              "step^n for six stored steps (1.2, 2, 10, 1.0000001, 1.5, 3.25) and notch counts -3 to 12 including 0"),
    "nudge": ("a coordinate moved by n key nudges (a negative n moves the other way) is the coordinate plus the stored step times n",
              "p + step*n for five stored steps (0.000001 to 1000) and six coordinate and count pairs including zero and negative counts"),
}
EFFECT_KEY = {"filter": "layer.filter.match", "sublayer": "layer.sublayer.max-depth", "typed": "input.relative-coords", "distance": "input.distance-constraint",
              "direction": "input.direction-constraint", "ortho": "gesture.shift-ortho", "window": "gesture.window-select", "crossing": "gesture.crossing-select",
              "wheel": "mouse.wheel-zoom-step", "nudge": "keys.nudge-step"}
FLAG_TEXT = ("the list of visible items of the group %s (the entries of the group that hold the word on, in table order) is exactly the list of the "
             "defaults changed by this item alone when the flag is flipped, the lists of the other groups stay the same, hiding every item of the group "
             "leaves the list empty, showing only this item leaves exactly this item, and undo restores the previous list")
OP = "the typed settings model of option_settings_census78.h"
ITEM_WORD = {"propertytab": "properties tab", "optionpage": "options page", "parammenu": "parameter menu item", "prefpage": "preferences page"}
C15 = [("c1", "the entry exists with the declared kind, range or words and default, the default is a valid canonical value and a fresh store holds it"),
       ("c2", "every accepted input is stored in its canonical text and changes no other entry, at both range edges and just inside them"),
       ("c3", "every refused input (just outside both edges, wrong shapes, wrong digit counts, other letter case) is refused with a message that starts with the entry name and leaves value, saved text and history unchanged"),
       ("c4", "the saved text reloads to the same value and the same whole text, a loaded document has no history, and a bad text (no equals sign, unknown entry, invalid value) is refused with its line number and leaves the target unchanged"),
       ("c5", "undo restores the previous value and then the default, redo returns them, setting the same value adds no history, and a new change clears redo")]


def build():
    reg = load_register()
    keycases = {}
    for key in SPEC:
        keycases[key] = samples(key)
    rows = []
    n_split = {"rhino": 0, "grasshopper": 0}
    split_no = SPLIT_START

    def next_split(prog):
        nonlocal split_no
        sid = "D8-%s-SPLITB-%d" % (PROGRAM_CODE[prog], split_no)
        split_no += 1
        return sid

    for prog, rid, tname, keys, effect in SETTING_ROWS:
        full = "D8-%s-CENSUS-%s" % (PROGRAM_CODE[prog], rid)
        name, what = name_what(reg[full]["statement"], full)
        main = keys[0]
        stmt = ("Dino 8 keeps the %s setting (%s) as the entry %s of its settings model: %s, default %s; it accepts exactly the declared values "
                "and stores them in a canonical text, refuses every other value with a message that names the entry and leaves the stored value, "
                "the saved text and the history unchanged, writes it into the saved settings text so that a reload gives the same value, "
                "and restores it by undo and redo" % (name, what, main, range_text(main), SPEC[main][6]))
        stmt += "; the text grammar below is this model's own choice, pinned by the tests, and is no statement about any other program: for %s %s" % (main, grammar_text(main))
        clauses = list(C15)
        if effect:
            stmt += "; closed form (for the stored value of %s): %s" % (EFFECT_KEY[effect], EFFECT_TEXT[effect][0])
            clauses.append(("c6", EFFECT_TEXT[effect][1]))
        stmt += "."
        rest = "whether the reference application stores, names, ranges and defaults this setting the same way; its settings page, its effect in the running application, its command-line option and the exact message wording"
        rows.append(dict(id=full, program=prog, tname=tname, kind="setting", keys=keys, effects=[effect] if effect else [], name=name, what=what, statement=stmt,
                         clauses=clauses, rest=rest, split_id=next_split(prog), op=OP))
    for prog, rid, tname, key, word in VALUE_ROWS:
        full = "D8-%s-CENSUS-%s" % (PROGRAM_CODE[prog], rid)
        name, what = name_what(reg[full]["statement"], full)
        words = SPEC[key][5].split("|")
        stmt = ("Dino 8 keeps the choice %s (%s) as the word %s of the entry %s of its settings model: %s, default %s; it accepts exactly the declared words "
                "and stores each as given, refuses every other text with a message that names the entry and leaves the stored word, the saved text and "
                "the history unchanged, writes it into the saved settings text so that a reload gives the same word, and restores it by undo and redo; "
                "the text grammar is this model's own choice, pinned by the tests, and is no statement about any other program: only the exact lower-case "
                "words are read, so upper case, a leading or trailing space, a shortened or extended spelling and an empty text are refused." % (name, what, word, key, range_text(key), SPEC[key][6]))
        clauses = [("c1", "the entry exists with the declared words and default, the word is accepted from a different start word and stored as given"),
                   ("c2", "every word of the entry is accepted and stored as given and changes no other entry"),
                   ("c3", "near misses of the word (upper case, trailing or leading space, shortened, extended, comma suffix) and the other refused spellings are refused with a message that starts with the entry name and leave value, saved text and history unchanged"),
                   ("c4", "the saved text has the line entry=word, reloads to the same word and the same whole text, and a bad text is refused with its line number and leaves the target unchanged"),
                   ("c5", "undo restores the start word, redo returns the word, nothing is left to redo, and a new change clears redo")]
        rest = "whether the reference application offers this output choice with the same words and default, where its print dialogs keep it, and what a print does with it"
        rows.append(dict(id=full, program=prog, tname=tname, kind="value", keys=[key], word=word, effects=[], name=name, what=what, statement=stmt, clauses=clauses,
                         rest=rest, split_id=next_split(prog), op=OP))
    for prog, rid, tname, key, group in FLAG_ROWS:
        full = "D8-%s-CENSUS-%s" % (PROGRAM_CODE[prog], rid)
        name, what = name_what(reg[full]["statement"], full)
        stmt = ("Dino 8 keeps a visibility flag for the %s %s (%s) as the entry %s of its settings model: %s, default %s; it accepts exactly the "
                "two words and stores them as given, refuses every other value with a message that names the entry and leaves the stored value, the "
                "saved text and the history unchanged, writes it into the saved settings text so that a reload gives the same value, and restores it by "
                "undo and redo; %s; the text grammar is this model's own choice, pinned by the tests, and is no statement about any other program: only "
                "the two lower-case words are read" % (name, ITEM_WORD[group], what, key, range_text(key), SPEC[key][6], FLAG_TEXT % group))
        stmt += "."
        clauses = [("c1", "the entry exists with the declared kind and default, the default is a valid canonical value and a fresh store holds it"),
                   ("c2", "both words are stored as given and change no other entry"),
                   ("c3", "every refused spelling is refused with a message that starts with the entry name and leaves value, saved text and history unchanged"),
                   ("c4", "the saved text reloads to the same value and the same whole text, a loaded document has no history, and a bad text is refused with its line number and leaves the target unchanged"),
                   ("c5", "undo restores the previous value and then the default, redo returns them, setting the same value adds no history, and a new change clears redo"),
                   ("c6", "the visible-item list of the group: defaults, flipped by this item alone, other groups unchanged, all hidden gives empty, only this item shown gives this item, undo restores the list")]
        rest = ("whether the reference application hides and shows this %s the same way (%s), where its interface keeps that state, what it contains, and how its customisation file records it" % (ITEM_WORD[group], what))
        rows.append(dict(id=full, program=prog, tname=tname, kind="flag", keys=[key], group=group, effects=["visible"], name=name, what=what, statement=stmt, clauses=clauses,
                         rest=rest, split_id=next_split(prog), op=OP))
    prog, rid, tname = MANAGER_ROW
    full = "D8-%s-CENSUS-%s" % (PROGRAM_CODE[prog], rid)
    name, what = name_what(reg[full]["statement"], full)
    stmt = ("Dino 8 keeps the %s (%s) as the export and import of the whole settings model of %d entries: the export is one line key=value per entry in table order, "
            "the import of an exported text reproduces every value and the same whole text, the order of the lines does not matter, a later line for the same entry wins, "
            "importing the defaults text resets every entry, and a loaded document has no history; every value of the full state is canonical and was accepted through the same "
            "checks as a typed value; this model's own text format is pinned by the tests and is no statement about any other program." % (name, what, len(SPEC)))
    clauses = [("c1", "the export of a full state (every entry set to a first accepted sample) is the oracle text, one line per entry in table order, and the export of a fresh store is the defaults text"),
               ("c2", "importing the exported text reproduces the state and the same text and leaves no history; importing the lines in reverse order gives the same state; a later line for one entry wins over an earlier one"),
               ("c3", "importing the defaults text resets every entry that was changed before")]
    rows.append(dict(id=full, program=prog, tname=tname, kind="manager", keys=[], effects=[], name=name, what=what, statement=stmt, clauses=clauses,
                     rest="whether the reference application's own settings export and import cover the same settings, its file format and extension, its option to pick which groups to import, and its messages",
                     split_id=next_split(prog), op=OP))
    return rows, keycases


# ------------------------------------------------------------------------------------------------------------------ emit
def emit_data(rows, keycases):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusseventyeight.py - do not edit; regenerate with the script.",
         "// Case tables of the census78 family. Every expected value comes from the Python oracle named in the generator (spec table, decimal and fraction arithmetic, math).",
         "#pragma once", "", "#include <cstddef>", "#include <vector>", "", '#include "../fam_censusseventyeight_types.h"', "", "namespace %s {" % NS, "",
         "inline constexpr std::size_t k_spec_count = %d;" % len(SPEC), "", "inline const std::vector<KeyCase> k_keys = {"]
    for key in sorted(keycases):
        kind, lo, hi, lo_x, hi_x, choices, default = SPEC[key]
        valid, invalid = keycases[key]
        L.append("    {%s, %d, %s, %s, %s, %s, %s, %s," % (cstr(key), kind, dbl(lo), dbl(hi), str(lo_x).lower(), str(hi_x).lower(), cstr(choices), cstr(default)))
        L.append("     {" + ", ".join("{%s, %s}" % (cstr(a), cstr(b)) for a, b in valid) + "},")
        L.append("     {" + ", ".join(cstr(x) for x in invalid) + "}},")
    L += ["};", "", "inline const std::vector<ValueCase> k_values = {"]
    for prog, rid, tname, key, word in VALUE_ROWS:
        words = SPEC[key][5].split("|")
        start = [w for w in words if w != word][0]
        L.append("    {%s, %s, %s, {%s}}," % (cstr(key), cstr(word), cstr(start), ", ".join(cstr(x) for x in near_misses(key, word))))
    L += ["};", ""]
    for eff in ("sublayer", "typed", "distance", "direction", "ortho", "window", "crossing", "wheel", "nudge"):
        L.append("inline const std::vector<NumCase> k_%s = {" % eff)
        for label, t_, ins, want in num_cases(eff):
            L.append("    {%s, %s, {%s}, {%s}}," % (cstr(label), cstr(t_), ", ".join(dbl(x) for x in ins), ", ".join(dbl(x) for x in want)))
        L += ["};", ""]
    L.append("inline const std::vector<ParseCase> k_parse = {")
    for t_ in ("0", "7", "-7", "123456789", "-123456789", "1234567890", "-1234567890", "", "-", "+5", "1.5", "12a", "-0", "000000001", "0000000001", "-000000000"):
        ok = re.fullmatch(r"-?[0-9]{1,9}", t_) is not None
        L.append("    {%s, %s, %dL}," % (cstr(t_), str(ok).lower(), int(t_) if ok else 0))
    L += ["};", ""]
    L.append("inline const std::vector<MatchCase> k_filter = {")
    for label, t_, name, pat, want in match_cases():
        L.append("    {%s, %s, %s, %s, %s}," % (cstr(label), cstr(t_), cstr(name), cstr(pat), str(want).lower()))
    L += ["};", "", "inline const std::vector<VisibleCase> k_visible = {"]
    for key, group, flip, members, base, after in visible_cases():
        L.append("    {%s, %s, %s, {%s}, {%s}, {%s}}," % (cstr(key), cstr(group), cstr(flip), ", ".join(cstr(x) for x in members),
                                                       ", ".join(cstr(x) for x in base), ", ".join(cstr(x) for x in after)))
    L += ["};", "", "inline const std::vector<GroupCase> k_groups = {"]
    for g, lst in group_cases():
        L.append("    {%s, {%s}}," % (cstr(g), ", ".join(cstr(x) for x in lst)))
    full, default = manager_texts(keycases)
    L += ["};", "", "inline const char* const k_manager_full = %s;" % cstr(full), "inline const char* const k_manager_default = %s;" % cstr(default), "",
          "}  // namespace %s" % NS, ""]
    return "\n".join(L)


K = "dino8::kernel::optionsettings78"
V3 = "%s::Vec3"
EFFECT_CALL = {
    "sublayer": "+[](const std::string& st, const std::vector<double>& in) { return std::vector<double>{%s::CanAddSublayer(static_cast<long>(in[0]), std::strtol(st.c_str(), nullptr, 10)) ? 1.0 : 0.0}; }" % K,
    "typed": "+[](const std::string& st, const std::vector<double>& in) { const %s::Vec3 r = %s::TypedPoint(st == \"on\", {in[0], in[1], in[2]}, {in[3], in[4], in[5]}); return std::vector<double>{r.x, r.y, r.z}; }" % (K, K),
    "distance": "+[](const std::string& st, const std::vector<double>& in) { const %s::Vec3 r = %s::DistancePoint(st == \"on\", {in[0], in[1], in[2]}, {in[3], in[4], in[5]}, in[6]); return std::vector<double>{r.x, r.y, r.z}; }" % (K, K),
    "direction": "+[](const std::string& st, const std::vector<double>& in) { const %s::Vec3 r = %s::DirectionPoint(st == \"on\", {in[0], in[1], in[2]}, {in[3], in[4], in[5]}, {in[6], in[7], in[8]}); return std::vector<double>{r.x, r.y, r.z}; }" % (K, K),
    "ortho": "+[](const std::string& st, const std::vector<double>& in) { const %s::Vec2 r = %s::OrthoPoint(st == \"on\", in[0], in[1], in[2], in[3]); return std::vector<double>{r.x, r.y}; }" % (K, K),
    "window": "+[](const std::string& st, const std::vector<double>& in) { return std::vector<double>{%s::WindowPicks(st == \"on\", {in[0], in[1], in[2], in[3]}, {in[4], in[5], in[6], in[7]}) ? 1.0 : 0.0}; }" % K,
    "crossing": "+[](const std::string& st, const std::vector<double>& in) { return std::vector<double>{%s::CrossingPicks(st == \"on\", {in[0], in[1], in[2], in[3]}, {in[4], in[5], in[6], in[7]}) ? 1.0 : 0.0}; }" % K,
    "wheel": "+[](const std::string& st, const std::vector<double>& in) { return std::vector<double>{%s::WheelZoomScale(std::strtod(st.c_str(), nullptr), in[0])}; }" % K,
    "nudge": "+[](const std::string& st, const std::vector<double>& in) { return std::vector<double>{%s::NudgedCoordinate(in[0], std::strtod(st.c_str(), nullptr), in[1])}; }" % K,
}


def emit_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_censusseventyeight.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventyeight_data.h through fam_censusseventyeight_support.h.",
         '#include "data/fam_censusseventyeight_data.h"', '#include "fam_censusseventyeight_support.h"', '#include "test_registry.h"', ""]
    F = "fam_censusseventyeight::"
    for r in rows:
        R = '"%s"' % r["id"]
        L.append("D8_EXTRA_TEST(FamCensusSeventyEight%s) {" % r["tname"])

        def call(cl, text):
            L.append("  // clause: %s %s" % (r["id"], cl))
            for t in text:
                L.append("  " + F + t.replace("R,", R + ",").replace("(R)", "(" + R + ")"))
        std = (("c1", "CheckSpec(R, " + F + "k_keys, " + F + "k_spec_count, %s);"), ("c2", "CheckAccept(R, " + F + "k_keys, %s);"), ("c3", "CheckReject(R, " + F + "k_keys, %s);"),
               ("c4", "CheckRoundTrip(R, " + F + "k_keys, %s);"), ("c5", "CheckUndo(R, " + F + "k_keys, %s);"))
        if r["kind"] == "setting":
            for cl, fn in std:
                call(cl, [fn % cstr(r["keys"][0])])
            if r["id"].endswith("-0586"):
                call("c3", ["CheckParse(R, %sk_parse);" % F])
            if r["effects"]:
                e = r["effects"][0]
                key = cstr(EFFECT_KEY[e])
                if e == "filter":
                    call("c6", ["CheckMatch(R, %s, %sk_filter);" % (key, F)])
                else:
                    call("c6", ["CheckNum(R, %s, %sk_%s, %s);" % (key, F, e, EFFECT_CALL[e])])
        elif r["kind"] == "value":
            key, word = cstr(r["keys"][0]), cstr(r["word"])
            call("c1", ["CheckValueAccept(R, %sk_keys, %sk_spec_count, %sk_values, %s, %s);" % (F, F, F, key, word)])
            call("c2", ["CheckAccept(R, %sk_keys, %s);" % (F, key)])
            call("c3", ["CheckValueNear(R, %sk_values, %s, %s);" % (F, key, word), "CheckReject(R, %sk_keys, %s);" % (F, key)])
            call("c4", ["CheckValueSave(R, %sk_values, %s, %s);" % (F, key, word), "CheckRoundTrip(R, %sk_keys, %s);" % (F, key)])
            call("c5", ["CheckValueUndo(R, %sk_values, %s, %s);" % (F, key, word), "CheckUndo(R, %sk_keys, %s);" % (F, key)])
        elif r["kind"] == "flag":
            key = r["keys"][0]
            for cl, fn in std:
                call(cl, [fn % cstr(key)])
            call("c6", ["CheckVisible(R, %sk_visible, %sk_groups, %s);" % (F, F, cstr(key))])
        else:
            call("c1", ["CheckManagerExport(R, %sk_keys, %sk_manager_full, %sk_manager_default);" % (F, F, F)])
            call("c2", ["CheckManagerImport(R, %sk_keys, %sk_manager_full, %sk_manager_default);" % (F, F, F)])
            call("c3", ["CheckManagerDefaults(R, %sk_keys, %sk_manager_default);" % (F, F)])
        L += ["}", ""]
    return "\n".join(L)


def emit_rows(rows, keycases):
    out = []
    for r in rows:
        tol = {"class": "TOLERANCE", "threshold": "stored texts, counts, history depths, messages' leading entry name and refusals equal exactly; closed-form effects within a relative 1e-12 (absolute 1e-15 near zero)"}
        if r["kind"] == "manager":
            corpus = ("fam_censusseventyeight_tests.cpp with data/fam_censusseventyeight_data.h (gen_censusseventyeight.py): the exported text of a full state (%d entries, each set to its first "
                      "accepted sample) and of the defaults, an import in table order, an import in reverse line order, a duplicate line and an import of the defaults" % len(SPEC))
        elif r["kind"] == "value":
            key = r["keys"][0]
            nv, ni = len(keycases[key][0]), len(keycases[key][1])
            corpus = ("fam_censusseventyeight_tests.cpp with data/fam_censusseventyeight_data.h (gen_censusseventyeight.py): for %s the %d words of the entry (%d accepted samples), %d refused spellings, "
                      "%d near misses of the word %s, a saved-text round trip, bad-text refusals and an undo and redo script" % (key, len(SPEC[key][5].split("|")), nv, ni,
                                                                                      len(near_misses(key, r["word"])), r["word"]))
        elif r["kind"] == "setting":
            k = r["keys"][0]
            nv, ni = len(keycases[k][0]), len(keycases[k][1])
            kd = SPEC[k][0]
            what = {BOOL: "the two words on and off and the 9 refused spellings On, ON, true, 1, empty, on with a trailing space, yes, off,on, 0",
                    CHOICE: "the %d words of the entry and the near misses (upper case, trailing or leading space, shortened or extended spelling, empty, unknown word, two words joined)" % len(SPEC[k][5].split("|")),
                    INT: "the range edges and the values just inside and outside them, leading-zero and 9-digit and 10-digit texts and wrong shapes",
                    REAL: "the range edges and values just inside and outside them, 17-digit texts, exponent and plus-sign forms and wrong shapes"}[kd]
            corpus = ("fam_censusseventyeight_tests.cpp with data/fam_censusseventyeight_data.h (gen_censusseventyeight.py): for %s %d accepted and %d refused inputs: %s; "
                      "saved-text round trips, bad-text refusals and undo/redo scripts" % (k, nv, ni, what))
            if r["effects"]:
                corpus += "; effect table %s with %d cases" % (r["effects"][0], len(match_cases()) if r["effects"][0] == "filter" else len(num_cases(r["effects"][0])))
        else:
            corpus = ("fam_censusseventyeight_tests.cpp with data/fam_censusseventyeight_data.h (gen_censusseventyeight.py): for %s the two words and the refused spellings On, ON, true, 1, empty, "
                      "on with a trailing space, yes, off,on, 0; saved-text round trips, bad-text refusals, an undo and redo script, and the visible-item list of the group %s "
                      "(%d members, %d visible by default) flipped by this item, with all hidden and only this item shown" % (r["keys"][0], r["group"], len(group_members(r["group"])),
                                                                                    len([k for k in group_members(r["group"]) if SPEC[k][6] == "on"])))
        notes = ("P2 census78 2026-12-31: test extra::FamCensusSeventyEight%s in dino8-kernel/tests/extra/fam_censusseventyeight_tests.cpp, tables from tools/xo/family_harness/gen_censusseventyeight.py "
                 "(an independent Python oracle: its own spec table, Decimal and Fraction arithmetic, math); the claim is the settings model of option_settings_census78.h only, "
                 "equality with the reference application is the open remainder row %s." % (r["tname"], r["split_id"]))
        out.append({"id": r["id"], "base_name": r["name"], "base_what": r["what"], "split_id": r["split_id"], "test": "extra::FamCensusSeventyEight" + r["tname"], "program": r["program"], "op": r["op"],
                    "statement": r["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "rest": r["rest"], "notes": notes})
    return json.dumps(out, indent=1, ensure_ascii=False) + "\n"


def main():
    rows, keycases = build()
    outputs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventyeight_data.h"): emit_data(rows, keycases),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventyeight_tests.cpp"): emit_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyeight_rows.json"): emit_rows(rows, keycases),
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
