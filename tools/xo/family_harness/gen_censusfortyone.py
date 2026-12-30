#!/usr/bin/env python3
"""Generator of the censusfortyone family: 60 census rows of drafting system variables, dimension style settings, building tool parameters and user
interface preferences, each rewritten into the measurable clause set of one typed setting of the Dino 8 settings model (kernel census41_settings.h).

Writes dino8-kernel/tests/extra/data/fam_censusfortyone_data.h, dino8-kernel/tests/extra/fam_censusfortyone_tests.cpp and
tools/xo/family_harness/censusfortyone_rows.json.  The spec table below is written from the row texts in this script's own words (names, kinds, ranges,
names of choices and defaults are Dino 8's own declarations, no values of any reference application); the oracle (regular expressions, decimal text,
a list based undo model) is a separate Python implementation that never calls or reads the C++.  Standard library only.
Run from the repository root:  python3 tools/xo/family_harness/gen_censusfortyone.py
"""
import json
import math
import os
import re
from decimal import Decimal

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfortyone"

# --------------------------------------------------------------------------------------------------------- the spec table
# (row id, key, kind, lo, hi, names, default, what the row's setting is for, in our own words)
B, I, R, A, E, T = "bool", "int", "real", "angle", "enum", "text"
AC, AR, BL = "D8-AUTOCAD-CENSUS-", "D8-ARCHICAD-CENSUS-", "D8-BLENDER-CENSUS-"
SPEC = [
    (AC + "0210", "AUTOCOMPLETEDELAY", R, 0, 10, None, "0.3", "waiting time before the command completion list shows"),
    (AC + "0238", "CLIPROMPTUPDATELINES", I, 1, 50, None, "3", "number of lines shown when the prompt refreshes"),
    (AC + "0242", "CMDINPUTHISTORYMAX", I, 0, 200, None, "20", "most entries kept in the command input history"),
    (AC + "0275", "DIMALTTD", I, 0, 8, None, "2", "decimal places of the alternate tolerance"),
    (AC + "0279", "DIMANNO", B, 0, 0, None, "false", "whether the dimension style scales with the annotation scale"),
    (AC + "0283", "DIMATFIT", E, 0, 0, ["text_and_arrows", "arrows_first", "text_first", "best_fit"], "best_fit", "where text and arrows go when there is too little room"),
    (AC + "0285", "DIMAZIN", E, 0, 0, ["keep_all", "drop_leading", "drop_trailing", "drop_both"], "keep_all", "which zeros of angular dimension values are dropped"),
    (AC + "0298", "DIMJOGANG", R, 5, 90, None, "45", "angle of the jog of a radius dimension"),
    (AC + "0308", "DIMSD1", B, 0, 0, None, "false", "whether the first dimension line half is hidden"),
    (AC + "0309", "DIMSD2", B, 0, 0, None, "false", "whether the second dimension line half is hidden"),
    (AC + "0310", "DIMSE1", B, 0, 0, None, "false", "whether the first extension line is hidden"),
    (AC + "0311", "DIMSE2", B, 0, 0, None, "false", "whether the second extension line is hidden"),
    (AC + "0316", "DIMTIX", B, 0, 0, None, "false", "whether text is forced between the extension lines"),
    (AC + "0318", "DIMTOLJ", E, 0, 0, ["bottom", "middle", "top"], "middle", "vertical justification of tolerance values"),
    (AC + "0319", "DIMTSZ", R, 0, 100, None, "0", "size of the oblique tick strokes"),
    (AC + "0320", "DIMTVP", R, -10, 10, None, "0", "vertical offset of the dimension text"),
    (AC + "0322", "DIMTXTDIRECTION", E, 0, 0, ["left_to_right", "right_to_left"], "left_to_right", "reading direction of the dimension text"),
    (AC + "0286", "DIMBLK", T, 31, 0, None, "arrow", "name of the arrowhead block"),
    (AC + "0321", "DIMTXSTY", T, 31, 0, None, "standard", "name of the text style of the dimension text"),
    (AC + "0392", "HPBOUNDRETAIN", B, 0, 0, None, "false", "whether boundary objects are kept for new hatches"),
    (AC + "0399", "HPSPACE", R, 0.001, 1000, None, "1", "spacing of the lines of a user-defined hatch"),
    (AC + "0394", "HPISLANDDETECTION", E, 0, 0, ["normal", "outer", "ignore"], "normal", "the island detection style of hatching"),
    (AC + "0422", "LISPINIT", B, 0, 0, None, "true", "whether script variables persist between drawings"),
    (AC + "0472", "PALETTEOPAQUE", I, 0, 100, None, "100", "opacity of the palettes in percent"),
    (AC + "0482", "PLOTTRANSPARENCYOVERRIDE", E, 0, 0, ["object_value", "always_plot", "never_plot"], "object_value", "whether the transparency of objects is plotted"),
    (AC + "0511", "RIBBONDOCKEDHEIGHT", I, 100, 1000, None, "200", "height of the docked horizontal ribbon"),
    (AC + "0568", "TOOLTIPTRANSPARENCY", I, 0, 100, None, "0", "transparency of the tooltips in percent"),
    (AC + "0578", "TSPACEFAC", R, 0.25, 4, None, "1", "line spacing factor of text"),
    (AC + "0579", "TSPACETYPE", E, 0, 0, ["at_least", "exactly"], "at_least", "line spacing type of multiline text"),
    (AC + "0580", "TSTACKALIGN", E, 0, 0, ["bottom", "centre", "top"], "centre", "vertical alignment of stacked text"),
    (AC + "0636", "WSCURRENT", T, 63, 0, None, "drafting", "name of the current workspace"),
    (AC + "1000", "suppress_dimension_line_1", B, 0, 0, None, "false", "whether the first dimension line half is suppressed"),
    (AC + "1017", "round_off", R, 0, 1000, None, "0", "rounding increment of dimension values"),
    (AC + "1013", "overall_scale", R, 0.0001, 10000, None, "1", "manual overall scale factor of a dimension style"),
    (AC + "1011", "offset_from_dim_line", R, 0, 100, None, "0.625", "gap between the text and the dimension line"),
    (AC + "1010", "fraction_height_scale", R, 0.1, 10, None, "1", "scale of the fraction text against the text height"),
    (AR + "0059", "wall_structure", E, 0, 0, ["basic", "composite", "complex"], "basic", "construction type of a wall"),
    (AR + "0060", "wall_height", R, 0.01, 1000, None, "3", "vertical extent of a wall"),
    (AR + "0061", "wall_thickness", R, 0.001, 100, None, "0.2", "width of a wall"),
    (AR + "0063", "reference_line_offset", R, -100, 100, None, "0", "offset of a wall from its drawn line"),
    (AR + "0079", "column_cross_section", E, 0, 0, ["rectangular", "circular", "profile"], "rectangular", "shape of the column section"),
    (AR + "0080", "column_orientation", A, -1000000, 1000000, None, "0", "rotation of a column in plan"),
    (AR + "0082", "slab_thickness", R, 0.001, 100, None, "0.25", "vertical depth of a slab"),
    (AR + "0085", "slab_edge_type", E, 0, 0, ["vertical", "perpendicular", "custom"], "vertical", "the angle type of the slab edge"),
    (AR + "0092", "roof_eaves_overhang", R, 0, 100, None, "0.5", "distance a roof reaches beyond the wall"),
    (AR + "0094", "roof_structure", E, 0, 0, ["basic", "composite", "profile"], "basic", "construction type of a roof"),
    (AR + "0099", "shell_thickness", R, 0.001, 100, None, "0.15", "thickness of a shell"),
    (AR + "0101", "shell_contour_edge_angle", R, 0, 90, None, "0", "angle of the shell edge cut"),
    (BL + "1065", "display_tooltips", B, 0, 0, None, "true", "whether tooltips show"),
    (BL + "1067", "developer_extras", B, 0, 0, None, "false", "whether the developer menus are enabled"),
    (BL + "1069", "translate_interface", B, 0, 0, None, "true", "whether the interface text is translated"),
    (BL + "1071", "language", E, 0, 0, ["english", "french", "german", "spanish"], "english", "language of the interface"),
    (BL + "1076", "temporary_windows", E, 0, 0, ["popup", "window"], "popup", "how temporary windows open"),
    (BL + "1078", "header_menu_collapse", E, 0, 0, ["never", "always", "automatic"], "never", "when header menus collapse into one button"),
    (BL + "1082", "mini_axis_size", I, 10, 64, None, "25", "size of the axis gizmo"),
    (BL + "1063", "resolution_scale", R, 0.25, 4, None, "1", "scale of the interface"),
    (BL + "1092", "viewport_gizmo_size", I, 10, 200, None, "75", "size of the viewport gizmos"),
    (BL + "1096", "undo_steps", I, 0, 256, None, "32", "number of undo steps kept"),
    (BL + "1100", "vertex_merge_distance", R, 0, 1, None, "0.0001", "distance under which vertices merge"),
    (BL + "1103", "drag_threshold", I, 3, 1024, None, "5", "drag distance before a tweak starts"),
]
assert len(SPEC) == 60 and len({s[0] for s in SPEC}) == 60 and len({s[1] for s in SPEC}) == 60


def num(x):  # C and Python agree on %g
    return "%g" % x


def describe(s):
    _, key, kind, lo, hi, names, de, _ = s
    d = "kind=%s;default=%s" % (kind, de)
    if kind in (I, R, A):
        d += ";lo=%s;hi=%s" % (num(lo), num(hi))
    if kind == T:
        d += ";max=%s" % num(lo)
    if kind == E:
        d += ";names=" + "|".join(names)
    return d


# ---------------------------------------------------------------------------------------------------------------- the oracle
def refuse(s, got):
    _, key, kind, lo, hi, names, de, _ = s
    k = "%s: expected " % key
    if kind == B:
        return k + "true, false, 1 or 0, got '%s'" % got
    if kind == I:
        return k + "a whole number from %s to %s, got '%s'" % (num(lo), num(hi), got)
    if kind in (R, A):
        return k + "a number from %s to %s, got '%s'" % (num(lo), num(hi), got)
    if kind == E:
        return k + "one of: %s; got '%s'" % (", ".join(names), got)
    return k + "1 to %s characters without control characters" % num(lo)


def shortest(v):
    for places in range(0, 18):
        t = "%.*f" % (places, v)
        if float(t) == v:
            return t
    return t


def canon(s, text):
    """-> (True, canonical) or (False, message)"""
    _, key, kind, lo, hi, names, de, _ = s
    if kind == B:
        if text in ("true", "1"):
            return True, "true"
        if text in ("false", "0"):
            return True, "false"
    elif kind == I:
        if re.fullmatch(r"-?[0-9]{1,15}", text):
            v = int(text)
            if lo <= v <= hi:
                return True, str(v)
    elif kind in (R, A):
        if re.fullmatch(r"-?[0-9]{1,15}(\.[0-9]{1,15})?", text):
            v = float(text)
            if lo <= v <= hi:
                if kind == A:
                    v = math.fmod(v, 360.0)
                    if v < 0:
                        v += 360.0
                    v = math.floor(v * 1e9 + 0.5) / 1e9
                    if v >= 360.0:
                        v = 0.0
                if v == 0:
                    v = 0.0
                return True, shortest(v)
    elif kind == E:
        if text in names:
            return True, text
    else:
        if 1 <= len(text) <= lo and all(0x20 <= ord(c) != 0x7F for c in text):
            return True, text
    return False, refuse(s, text)


def dec(x):
    return format(Decimal(repr(float(x))), "f") if isinstance(x, float) else str(x)


def step_text(x, delta):
    """decimal text of x + delta computed in decimal arithmetic (exact)"""
    d = Decimal(dec(x)) + Decimal(delta)
    t = format(d, "f")
    return t


def probes(s):
    """-> (accepts, rejects): lists of (label, input text)"""
    _, key, kind, lo, hi, names, de, _ = s
    acc, rej = [], []
    if kind == B:
        acc = [("true", "true"), ("false", "false"), ("one", "1"), ("zero", "0")]
        rej = [("empty", ""), ("capitalised", "True"), ("upper", "FALSE"), ("yes", "yes"), ("two", "2"), ("leading blank", " true"), ("trailing blank", "false "), ("padded one", "01"), ("on", "on")]
    elif kind == I:
        mid = int((lo + hi) // 2)
        acc = [("lowest", dec(int(lo))), ("highest", dec(int(hi))), ("middle", str(mid)), ("lowest plus one", str(int(lo) + 1)), ("highest minus one", str(int(hi) - 1)),
               ("fifteen digits with zeros", "0" * (15 - len(str(mid))) + str(mid)), ("default", de)]
        if lo <= 0 <= hi:
            acc.append(("minus zero", "-0"))
        if lo < 0:
            acc.append(("negative", str(int(lo) + 1)))
        rej = [("below lowest", str(int(lo) - 1)), ("above highest", str(int(hi) + 1)), ("empty", ""), ("word", "abc"), ("fraction", "%d.5" % mid), ("plus sign", "+%d" % mid),
               ("leading blank", " %d" % mid), ("trailing blank", "%d " % mid), ("exponent", "1e1"), ("lone minus", "-"), ("double minus", "--%d" % mid),
               ("sixteen digits with zeros", "0" * (16 - len(str(mid))) + str(mid)), ("far above", str(int(hi) * 1000 + 7)), ("thousands comma", "1,5")]
        if lo > 0:
            rej.append(("zero", "0"))
    elif kind in (R, A):
        mid = (lo + hi) / 2.0
        midt = dec(mid) if kind == R else "7.25"
        if kind == R:
            acc = [("lowest", dec(lo)), ("highest", dec(hi)), ("middle", midt), ("just above lowest", step_text(lo, "0.000001")), ("just below highest", step_text(hi, "-0.000001")),
                   ("default", de), ("trailing zeros", dec(mid) + ".500" if "." not in dec(mid) else dec(mid) + "000"),
                   ("fifteen fraction digits", "%s.%s" % (str(int(mid)), "0" * 14 + "1") if lo <= int(mid) + 1e-14 <= hi else "%s.%s" % (str(int(mid)), "0" * 15)),
                   ("fifteen integer digits", "0" * (15 - len(str(int(mid)))) + str(int(mid)))]
            if lo <= 0 <= hi:
                acc += [("minus zero", "-0"), ("minus zero point zero", "-0.0")]
            rej = [("below lowest", step_text(lo, "-0.000001")), ("above highest", step_text(hi, "0.000001")), ("far below", step_text(lo, "-1")), ("far above", step_text(hi, "1")),
                   ("empty", ""), ("word", "abc"), ("exponent", "1e1"), ("plus sign", "+1"), ("no integer digits", ".5"), ("no fraction digits", "1."), ("leading blank", " 1"),
                   ("trailing blank", "1 "), ("double minus", "--1"), ("not a number word", "nan"), ("infinity word", "inf"), ("decimal comma", "1,5"),
                   ("sixteen fraction digits", "%s.%s" % (str(int(mid)), "0" * 16)), ("sixteen integer digits", "0" * (16 - len(str(int(mid)))) + str(int(mid)))]
        else:
            acc = [("zero", "0"), ("one half", "0.5"), ("just below one", "0.999999"), ("ninety", "90"), ("a full turn", "360"), ("a full turn and a bit", "450.5"), ("two turns", "720"), ("minus ninety", "-90"), ("minus a full turn", "-360"),
                   ("minus a quarter and a bit", "-0.25"), ("just below a full turn", "359.9999999994"), ("rounds up to a full turn, so to zero", "359.9999999996"), ("digits beyond nine places are rounded", "1.2345678906"), ("lowest", "-1000000"), ("highest", "1000000"),
                   ("minus zero", "-0"), ("tiny negative", "-0.000000000000001"), ("tiny positive", "0.000000000000001"), ("middle", midt), ("default", de)]
            rej = [("below lowest", "-1000000.5"), ("above highest", "1000001"), ("empty", ""), ("word", "abc"), ("exponent", "1e3"), ("plus sign", "+5"), ("no integer digits", ".5"),
                   ("no fraction digits", "5."), ("leading blank", " 5"), ("trailing blank", "5 "), ("sixteen integer digits", "0" * 16)]
    elif kind == E:
        acc = [("name %s" % n, n) for n in names]
        rej = [("empty", ""), ("upper case first letter", names[0].capitalize()), ("all upper case", names[-1].upper()), ("trailing blank", names[0] + " "), ("leading blank", " " + names[0]),
               ("first letters only", names[0][:3]), ("a longer name", names[0] + "x"), ("other word", "unknown"), ("number", "0"), ("two names", names[0] + "," + names[-1])]
    else:
        n = int(lo)
        acc = [("one character", "a"), ("longest", "x" * n), ("with blanks", "my style 2"), ("default", de), ("one short of longest", "y" * (n - 1)), ("with symbols", "A-b_c.d")]
        rej = [("empty", ""), ("one too long", "x" * (n + 1)), ("tab", "a\tb"), ("new line", "a\nb"), ("unit separator", "a\x1fb"), ("delete char", "a\x7fb"), ("only a control", "\x01"),
               ("long with control", "x" * (n - 1) + "\x1f")]
    # drop accepts that the oracle refuses (none expected) and rejects that it accepts (none expected)
    for lab, t in acc:
        assert canon(s, t)[0], (key, lab, t)
    for lab, t in rej:
        assert not canon(s, t)[0], (key, lab, t)
    return acc, rej


def default_save(row_values=None):
    return "".join("%s=%s\n" % (s[1], (row_values or {}).get(s[1], s[6])) for s in SPEC)


def other_key(i):
    return SPEC[(i + 1) % len(SPEC)]


# the undo model: lists, written separately from the C++
def simulate(s, ops):
    ok_, key = None, s[1]
    cur = s[6]
    undo, redo, out = [], [], []
    for op, arg in ops:
        if op == "set" or op == "reset":
            text = s[6] if op == "reset" else arg
            good, c = canon(s, text)
            if not good:
                out.append((False, cur))
                continue
            if c != cur:
                undo.append((cur, c))
                redo = []
                cur = c
            out.append((True, cur))
        elif op == "undo":
            if undo:
                b, a = undo.pop()
                redo.append((b, a))
                cur = b
                out.append((True, cur))
            else:
                out.append((False, cur))
        else:
            if redo:
                b, a = redo.pop()
                undo.append((b, a))
                cur = a
                out.append((True, cur))
            else:
                out.append((False, cur))
    return out


def distinct_values(s, acc):
    seen, res = [], []
    for lab, t in acc:
        c = canon(s, t)[1]
        if c not in seen:
            seen.append(c)
            res.append(t)
    return res, seen


# ---------------------------------------------------------------------------------------------------------------- the rows
def cstr(t):
    out = []
    for ch in t:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif o < 0x20 or o == 0x7F:
            out.append("\\%03o" % o)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


KIND_TEXT = {
    B: "a yes or no setting (true, false, 1 or 0) with the default %s",
    I: "a whole number from %s to %s (at most 15 digits) with the default %s",
    R: "a plain decimal number from %s to %s (at most 15 digits before and after the point) with the default %s",
    A: "an angle in degrees, a plain decimal number from %s to %s with the default %s, stored turned into the range from 0 up to below 360 and rounded to nine places",
    E: "one of the names %s with the default %s",
    T: "a text of 1 to %s characters without control characters with the default %s",
}


def kind_text(s):
    _, key, kind, lo, hi, names, de, _ = s
    if kind == B:
        return KIND_TEXT[B] % de
    if kind == I or kind == R or kind == A:
        return KIND_TEXT[kind] % (num(lo), num(hi), de)
    if kind == E:
        return KIND_TEXT[E] % (", ".join(names), de)
    return KIND_TEXT[T] % (num(lo), de)


def emit():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfortyone.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracle in that script (regular expressions, decimal text, a list based undo model); nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusfortyone_support.h"', "", "namespace %s {" % NS, ""]
    dflt = ["// GENERATED by tools/xo/family_harness/gen_censusfortyone.py - do not edit; regenerate with the script.",
            "// The settings text of a store in which every setting has its declared default (from the spec table of the Python oracle).",
            "#pragma once", "", "namespace %s {" % NS, "", "inline const char* DefaultSaveText() {", "  return"]
    for s_ in SPEC:
        dflt.append("    %s" % cstr("%s=%s\n" % (s_[1], s_[6])))
    dflt[-1] += ";"
    dflt += ["}", "", "}  // namespace %s" % NS]
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortyone_defaults.h"), "w").write("\n".join(dflt) + "\n")
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfortyone.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusfortyone_data.h through fam_censusfortyone_support.h.",
             '#include "data/fam_censusfortyone_data.h"', '#include "fam_censusfortyone_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for idx, s in enumerate(SPEC):
        rid, key, kind, lo, hi, names, de, what = s
        prog = rid.split("-")[1]
        short = prog.lower() + rid.split("-")[3]
        acc, rej = probes(s)
        vals, canons = distinct_values(s, acc)
        nondef = [v for v in vals if canon(s, v)[1] != de]
        nk = other_key(idx)
        npr_acc, _ = probes(nk)
        nvals, _ = distinct_values(nk, npr_acc)
        n_in = [v for v in nvals if canon(nk, v)[1] != nk[6]][0]
        n_can = canon(nk, n_in)[1]
        preset = nondef[0]
        preset_c = canon(s, preset)[1]
        clauses = []
        body = []

        def add(cid, text, func, var):
            clauses.append({"id": cid, "text": text})
            body.append("  // clause: %s %s" % (rid, cid))
            body.append('  %s::%s("%s", "%s", %s::%s);' % (NS, func, rid, cid, NS, var))

        # c1 declaration
        v1 = "k_%s_c1" % short
        data.append("inline const std::vector<DescCase> %s = {" % v1)
        data.append('    {"declaration", "%s", %s},' % (key, cstr(describe(s))))
        data.append("};")
        add("c1", "the setting %s is declared with its kind, default and %s" % (key, "names" if kind == E else ("limit" if kind == T else ("range" if kind != B else "two values"))), "RunDescribe", v1)
        # c2 accepts
        v2 = "k_%s_c2" % short
        data.append("inline const std::vector<AcceptCase> %s = {" % v2)
        for lab, t in acc:
            data.append('    {"%s", "%s", %s, %s},' % (lab, key, cstr(t), cstr(canon(s, t)[1])))
        data.append("};")
        add("c2", "%d accepted spellings give the canonical value, change only this setting and show in the saved text" % len(acc), "RunAccept", v2)
        # c3 refuses
        v3 = "k_%s_c3" % short
        data.append("inline const std::vector<RefuseCase> %s = {" % v3)
        for lab, t in rej:
            data.append('    {"%s", "%s", %s, %s, %s, %s},' % (lab, key, cstr(t), cstr(canon(s, t)[1]), cstr(preset), cstr(preset_c)))
        data.append("};")
        add("c3", "%d refused texts give the message that names the setting and leave the held value and the saved text unchanged" % len(rej), "RunRefuse", v3)
        # c4 save and reload
        v4 = "k_%s_c4" % short
        data.append("inline const std::vector<TripCase> %s = {" % v4)
        trips = []
        for j in range(min(3, len(vals))):
            trips.append((["%s" % vals[j]], vals[j]))
        trips.append((vals[:2] if len(vals) >= 2 else vals[:1], vals[1] if len(vals) >= 2 else vals[0]))
        for k2, (ins, fin) in enumerate(trips):
            ins_c = "{" + ", ".join(cstr(x) for x in ins) + "}"
            data.append('    {"trip %d", "%s", %s, %s, "%s", %s, %s},' % (k2, key, ins_c, cstr(canon(s, fin)[1]), nk[1], cstr(n_in), cstr(n_can)))
        data.append("};")
        add("c4", "after %d change sequences (and a change of another setting) the saved text is the declared lines in order, and loading it into a fresh store gives the same values and the same saved text" % len(trips), "RunTrip", v4)
        # c5 load
        v5 = "k_%s_c5" % short
        data.append("inline const std::vector<LoadCase> %s = {" % v5)
        bad = rej[0][1]
        good_v = nondef[-1]
        goodc = canon(s, good_v)[1]
        lcs = [
            ("bad value", "%s=%s\n" % (key, bad), 0, "line 1: " + canon(s, bad)[1], ""),
            ("no equals sign", "%s\n" % key, 0, "line 1: expected key=value", ""),
            ("unknown key", "NOSUCH=1\n", 0, "line 1: unknown setting 'NOSUCH'", ""),
            ("repeated key", "%s=%s\n%s=%s\n" % (key, good_v, key, good_v), 0, "line 2: duplicate setting '%s'" % key, ""),
            ("unknown key after a good line", "%s=%s\n%s=%s\n" % (nk[1], n_in, "NOSUCH", "1"), 0, "line 2: unknown setting 'NOSUCH'", ""),
            ("empty line", "%s=%s\n\n" % (key, good_v), 0, "line 2: expected key=value", ""),
            ("bad value after a good line", "%s=%s\n%s=%s\n" % (nk[1], n_in, key, bad), 0, "line 2: " + canon(s, bad)[1], ""),
        ]
        if kind == T:
            lcs.append(("equals sign inside the value", "%s=a=b\n" % key, 1, "a=b", nk[1]))
        else:
            lcs.append(("second equals sign belongs to the value", "%s=%s=1\n" % (key, good_v), 0, "line 1: " + canon(s, good_v + "=1")[1], ""))
        lcs += [
            ("named setting only", "%s=%s\n" % (key, good_v), 1, goodc, nk[1]),
            ("no final line break", "%s=%s" % (key, good_v), 1, goodc, nk[1]),
            ("empty text resets all", "", 1, de, nk[1]),
            ("spelling is canonicalised", "%s=%s\n" % (key, vals[0]), 1, canon(s, vals[0])[1], nk[1]),
        ]
        for lab, text, mode, want, nkey in lcs:
            data.append('    {"%s", "%s", %s, %s, %d, %s, "%s", %s},' % (lab, key, cstr(text), cstr(preset_c), mode, cstr(want), nkey, cstr(n_in)))
        data.append("};")
        add("c5", "loading a text with a bad value, no equals sign, an unknown or repeated key or an empty line fails with the line number and changes nothing; a good text replaces all values (unnamed settings take their defaults)", "RunLoad", v5)
        # c6 undo and redo
        v6 = "k_%s_c6" % short
        data.append("inline const std::vector<UndoCase> %s = {" % v6)
        pool = vals + [x for x in vals]
        a1 = nondef[0]
        a2 = [v for v in vals if canon(s, v)[1] != canon(s, a1)[1]][0]
        a3 = ([v for v in vals if canon(s, v)[1] not in (canon(s, a1)[1], canon(s, a2)[1])] or [v for v in vals if canon(s, v)[1] != canon(s, a2)[1]])[0]
        badtext = rej[0][1]
        ops = [("set", a1), ("set", a2), ("set", a2), ("undo", ""), ("undo", ""), ("undo", ""), ("redo", ""), ("redo", ""), ("redo", ""), ("undo", ""), ("set", a3), ("redo", ""),
               ("reset", ""), ("undo", ""), ("set", badtext), ("undo", ""), ("undo", ""), ("undo", "")]
        sim = simulate(s, ops)
        data.append('    {"history", "%s", {%s}, {%s}},' % (key, ", ".join("{%d, %s}" % ({"set": 0, "undo": 1, "redo": 2, "reset": 3}[o], cstr(a)) for o, a in ops),
                                                          ", ".join("{%s, %s}" % ("true" if ok else "false", cstr(v)) for ok, v in sim)))
        # a second history: refused value first, redo first, set to the default is no step
        ops2 = [("set", badtext), ("undo", ""), ("redo", ""), ("set", de), ("undo", ""), ("set", a1), ("reset", ""), ("undo", ""), ("redo", ""), ("undo", ""), ("undo", "")]
        sim2 = simulate(s, ops2)
        data.append('    {"first steps", "%s", {%s}, {%s}},' % (key, ", ".join("{%d, %s}" % ({"set": 0, "undo": 1, "redo": 2, "reset": 3}[o], cstr(a)) for o, a in ops2),
                                                              ", ".join("{%s, %s}" % ("true" if ok else "false", cstr(v)) for ok, v in sim2)))
        data.append("};")
        add("c6", "each accepted change is one undo step (a value equal to the held one and a refused one are not), redo repeats it, a new change drops the redo steps, reset to the default is a step", "RunUndo", v6)
        # c7 closed form for the rounding increment
        if key == "round_off":
            v7 = "k_%s_c7" % short
            data.append("inline const std::vector<RoundCase> %s = {" % v7)
            cases = [(1.234, 0.05), (1.226, 0.05), (-1.234, 0.05), (2.5, 1.0), (-2.5, 1.0), (3.5, 1.0), (0.4999, 1.0), (7.0, 0.25), (7.13, 0.25), (123.456, 0.001), (5.0, 0.0), (5.3, -1.0),
                     (0.0, 0.5), (-0.2, 0.5), (1e6 + 0.3, 0.5), (0.075, 0.1), (0.0750001, 0.1), (1.0, 3.0), (2.0, 3.0), (1.4999999, 3.0)]
            for k3, (v, inc) in enumerate(cases):
                if inc <= 0:
                    want = v
                else:
                    q = abs(v) / inc
                    # half away from zero on the quotient, written without round()
                    r = math.floor(q)
                    if q - r >= 0.5:
                        r += 1
                    want = math.copysign(r, v if v != 0 else 1.0) * inc if r != 0 else 0.0
                data.append('    {"case %d", %r, %r, %r, %s},' % (k3, v, inc, want, "1e-12"))
            data.append("};")
            add("c7", "the value rounded to the nearest multiple of the increment (a half goes away from zero), an increment not above 0 leaves the value as it is", "RunRound", v7)
        data.append("")
        tests.append("D8_EXTRA_TEST(FamCensusFortyOne%s) {" % (prog.capitalize() + rid.split("-")[3]))
        tests += body
        tests.append("}")
        tests.append("")
        ncases = len(acc) + len(rej) + len(trips) + len(lcs) + 2 + (20 if key == "round_off" else 0)
        rows_out.append({"id": rid, "test": "extra::FamCensusFortyOne" + prog.capitalize() + rid.split("-")[3], "key": key, "what": what, "kind": kind,
                         "statement": ("Dino 8 holds the setting %s (%s) in its typed settings model (kernel census41_settings.h): declared as %s; it accepts exactly the declared values (in the spellings the table lists) "
                                       "and refuses every other text with a message that names the setting and what is allowed, leaving the held value unchanged; the settings text (one key=value line per setting) "
                                       "saves and loads back to the same values, a load with a bad, unknown or repeated line fails as a whole with the line number, and every accepted change is one undo step that redo repeats%s. "
                                       "What the setting does to the rest of the program, and equality with the reference application, are not claimed here."
                                       % (key, what, kind_text(s), "; the value is rounded to the nearest multiple of an increment by a closed-form helper (a half goes away from zero)" if key == "round_off" else "")),
                         "rest": "what the %s setting does to the rest of the program (%s), its place in the dialogs, palettes and command line, and the reference application's own range, default and spelling" % (key, what),
                         "clauses": clauses, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusfortyone.py (independent Python oracle: regular expressions, decimal text, list based undo model), grouped into %d clauses" % (ncases, len(clauses)),
                         "tolerance": {"class": "EXACT", "threshold": "texts and messages compared byte for byte; the rounding helper within ABS 1e-12"},
                         "split_id": None, "notes": None})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortyone_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusfortyone_tests.cpp"), "w").write("\n".join(tests) + "\n")
    n = 9501
    for ro in rows_out:
        ro["split_id"] = "D8-BIM-SPLITB-%d" % n
        n += 1
        ro["notes"] = ("P2 census41 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusfortyone_tests.cpp, data from "
                       "tools/xo/family_harness/gen_censusfortyone.py) of the typed settings model in kernel census41_settings.h; statement narrowed to what the table pins; the part not pinned lives in %s; "
                       "comparison with the reference application's own results is not claimed." % ro["split_id"])
    json.dump(rows_out, open(os.path.join(ROOT, "tools/xo/family_harness/censusfortyone_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows_out), sum(r["cases"] for r in rows_out)))


if __name__ == "__main__":
    emit()
