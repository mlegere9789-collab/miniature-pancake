#!/usr/bin/env python3
"""Oracle generator of the census79 family: typed drafting, dimension, text, layer and system-variable settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventynine_data.h, dino8-kernel/tests/extra/fam_censusseventynine_tests.cpp and
tools/xo/family_harness/censusseventynine_rows.json. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below, typed here from the Register row texts (what each setting is, its kind, default and bounds are my own
definitions, not values of any other program). All expected values come from the small Python model in this file: a regular-expression
grammar for each kind (switch words, a decimal integer, a decimal real, six hex digits, printable text), the bounds, the canonical spelling,
the "key=value" line format, and a journal model for undo and redo. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 1930
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Every key, kind, default and bound below is this table's own choice, made from the wording of the Register row.
def _r(n):
    return "D8-AUTOCAD-CENSUS-%04d" % n


SPEC = [
    (_r(211), "sysvar.autocompletemode", "i", 3, (0, 7)),
    (_r(251), "sysvar.constraintnameformat", "c", "name_and_value", ["name", "value", "name_and_value"]),
    (_r(262), "sysvar.defaultgizmo", "c", "none", ["none", "move", "rotate", "scale"]),
    (_r(265), "sysvar.defaultlayerzeroplotstyle", "t", "Normal", (255, False)),
    (_r(332), "sysvar.draworderctl", "i", 3, (0, 3)),
    (_r(346), "sysvar.exportpagesetup", "c", "current", ["current", "prompt", "default"]),
    (_r(365), "sysvar.geolatlongformat", "c", "decimal", ["decimal", "degrees_minutes_seconds"]),
    (_r(382), "sysvar.gripmultifunctional", "i", 3, (0, 3)),
    (_r(385), "sysvar.gtauto", "b", True, None),
    (_r(386), "sysvar.gtdefault", "b", False, None),
    (_r(403), "sysvar.inputhistorymode", "i", 15, (0, 15)),
    (_r(406), "sysvar.insunitsdeftarget", "i", 1, (0, 20)),
    (_r(412), "sysvar.intersectiondisplay", "b", False, None),
    (_r(415), "sysvar.layerevalctl", "i", 1, (0, 2)),
    (_r(416), "sysvar.layerfilteralert", "i", 2, (0, 3)),
    (_r(429), "sysvar.loftparam", "i", 7, (0, 15)),
    (_r(440), "sysvar.menuctl", "b", True, None),
    (_r(441), "sysvar.menuecho", "i", 0, (0, 15)),
    (_r(450), "sysvar.navswheelmode", "c", "full", ["full", "mini_full", "mini_view_object", "mini_tour_building"]),
    (_r(506), "sysvar.recoverymode", "i", 2, (0, 2)),
    (_r(519), "sysvar.selectionarea", "b", True, None),
    (_r(524), "sysvar.selectsimilarmode", "i", 130, (0, 255)),
    (_r(525), "sysvar.setbylayermode", "i", 127, (0, 255)),
    (_r(540), "sysvar.sortents", "i", 127, (0, 127)),
    (_r(541), "sysvar.splframe", "b", False, None),
    (_r(546), "sysvar.ssmautoopen", "b", False, None),
    (_r(548), "sysvar.ssmsheetstatus", "i", 2, (0, 2)),
    (_r(556), "sysvar.tableindicator", "b", True, None),
    (_r(562), "sysvar.tempprefix", "t", "", (260, True)),
    (_r(563), "sysvar.texted", "c", "internal", ["internal", "external"]),
    (_r(571), "sysvar.trackpath", "i", 0, (0, 3)),
    (_r(575), "sysvar.treedepth", "i", 3020, (-32767, 32767)),
    (_r(576), "sysvar.treemax", "i", 10000000, (0, 99999999)),
    (_r(607), "sysvar.vshideprecision", "c", "single", ["single", "double"]),
    (_r(638), "sysvar.xfadectl", "i", 70, (0, 90)),
    (_r(639), "sysvar.xloadpath", "t", "", (260, True)),
    (_r(883), "options.inplace_edit_fade", "i", 50, (0, 90)),
    (_r(903), "options.keep_layout_paper_size", "b", True, None),
    (_r(904), "options.use_plot_device_paper_size", "b", False, None),
    (_r(918), "options.regen_on_layout_switch", "b", False, None),
    (_r(946), "options.autotrack_full_screen_vector", "b", True, None),
    (_r(962), "options.press_and_drag_window", "b", False, None),
    (_r(965), "options.window_selection_color", "k", "#3366FF", None),
    (_r(998), "dimstyle.dimension_line_color", "k", "#000000", None),
    (_r(999), "dimstyle.tick_extension", "r", 0.0, (0.0, 1000.0, False)),
    (_r(1001), "dimstyle.suppress_dimension_line_2", "b", False, None),
    (_r(1002), "dimstyle.extension_line_color", "k", "#000000", None),
    (_r(1003), "dimstyle.extension_line_1_linetype", "t", "ByBlock", (255, False)),
    (_r(1004), "dimstyle.extension_line_2_linetype", "t", "ByBlock", (255, False)),
    (_r(1005), "dimstyle.suppress_extension_line_1", "b", False, None),
    (_r(1006), "dimstyle.suppress_extension_line_2", "b", False, None),
    (_r(1007), "dimstyle.extension_beyond_dimension_line", "r", 1.25, (0.0, 1000.0, False)),
    (_r(1008), "dimstyle.radius_jog_angle", "r", 45.0, (5.0, 90.0, False)),
    (_r(1009), "dimstyle.linear_jog_height_factor", "r", 1.5, (0.0, 100.0, True)),
    (_r(1014), "dimstyle.place_text_manually", "b", False, None),
    (_r(1015), "dimstyle.force_dimension_line_inside", "b", False, None),
    (_r(1020), "dimstyle.scale_layout_dimensions_only", "b", False, None),
    (_r(1024), "dimstyle.tolerance_vertical_position", "c", "middle", ["top", "middle", "bottom"]),
    (_r(1185), "layers.invert_filter", "b", False, None),
    (_r(1183), "layers.new_viewport_frozen", "b", False, None),
]
PROG = {"AUTOCAD": "autocad"}
# rows that also carry a closed-form effect: row id -> effect name
EFFECT = {_r(1185): "invert", _r(1005): "extvis", _r(1006): "extvis", _r(1007): "extend"}


def q(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\r":
            out.append("\\r")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def load_register():
    out = {}
    for prog in PROG.values():
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/%s/CENSUS.jsonl" % prog], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        out.update({json.loads(ln)["id"]: json.loads(ln) for ln in text.split("\n") if ln.strip()})
    return out


# ------------------------------------------------------------------------------------------------------------------ the model
def g12(v):
    return "%.10g" % v


def canon(spec, raw):
    """canonical text or None (refused)"""
    kind, default, par = spec[2], spec[3], spec[4]
    t = raw.strip(" \t")
    if kind == "b":
        w = t.lower()
        if w in ("true", "1", "on"):
            return "true"
        if w in ("false", "0", "off"):
            return "false"
        return None
    if kind == "c":
        w = t.lower()
        return w if w in par else None
    if kind == "i":
        if not re.fullmatch(r"[+-]?[0-9]+", t):
            return None
        v = int(t)
        return str(v) if par[0] <= v <= par[1] else None
    if kind == "r":
        if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
            return None
        v = float(t)
        if math.isinf(v) or math.isnan(v):
            return None
        lo, hi, excl = par
        if v < lo or (excl and v == lo) or v > hi:
            return None
        return g12(v + 0.0 if v != 0 else 0.0)
    if kind == "k":
        m = re.fullmatch(r"#?([0-9A-Fa-f]{6})", t)
        return "#" + m.group(1).upper() if m else None
    if kind == "t":
        mx, empty = par
        if any(ord(c) < 0x20 or ord(c) == 0x7F for c in t):
            return None
        if not t and not empty:
            return None
        if len(t.encode("utf-8")) > mx:
            return None
        return t
    raise ValueError(kind)


def default_text(spec):
    kind, d = spec[2], spec[3]
    if kind == "b":
        return "true" if d else "false"
    if kind == "i":
        return str(d)
    if kind == "r":
        return g12(d)
    return d


def check_spec_defaults():
    for s in SPEC:
        assert canon(s, default_text(s)) == default_text(s), s


# ------------------------------------------------------------------------------------------------------------------ case lists
def offers(spec):
    """(accepted [(input, canonical)], refused [input]) from the model"""
    kind, par = spec[2], spec[4]
    cands = []
    if kind == "b":
        cands = ["true", "TRUE", " True ", "1", "on", "ON", "false", "0", "off", "Off\t", "False", "tRuE"]
        cands += ["", "yes", "no", "2", "-1", "tru", "truee", "on off", "t", "01", "00", "y", "of", "onn", " ", "true false"]
    elif kind == "c":
        for w in par:
            cands += [w, w.upper(), "  " + w.capitalize() + " ", w + "x", w[:-1] if len(w) > 1 else w + "0", w + " " + w, "x" + w]
        cands += ["", "other", " ", "-1", "9"]
        # one word more than the declared list: a word that is not declared is refused, whichever it is
        cands += [x for x in ("auto", "all", "both", "custom", "off", "on", "yes", "triple", "inherit") if x not in par]
    elif kind == "i":
        lo, hi = par
        mid = (lo + hi) // 2
        for v in (lo, hi, mid, lo + 1, hi - 1):
            cands += [str(v)]
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
                  "+", "-", " ", "5-", "٣", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
        # a trailing character just below or above the digits that a sloppy digit sum would read as a small digit
        for p in range(0, 10):
            for ch in "/.,+-:;<=>?@":
                cands.append("%d%s" % (p, ch))
        cands += ["%d%s" % (p, ch) for p in (1, 2) for ch in "x!"]
        # wrap-around digit strings above the upper bound (2^64 plus a bound, 2^63 + 1, 2^65 + 1): the model refuses every value above hi
        for big in (2 ** 64 + lo, 2 ** 64 + mid, 2 ** 64 + hi, 2 ** 63 + 1, 2 ** 65 + 1):
            if big > hi:
                cands.append(str(big))
        if lo >= 1:
            cands.append("0")
        if lo <= 0:
            cands.append("-0")
    elif kind == "r":
        lo, hi, excl = par
        mid = (lo + hi) / 2.0
        span = max(abs(lo), abs(hi), 1.0)
        for v in (lo, hi, mid, lo + 0.001 * span, hi - 0.001 * span, lo - 0.001 * span, hi + 0.001 * span, lo - 1e-9 * span, hi + 1e-9 * span, lo + 1e-9 * span, hi - 1e-9 * span):
            cands += [repr(v)]
        # nearest doubles around each bound, printed with repr (17 significant digits) so each text parses to exactly that double; the model compares the parsed value to the bounds
        # exactly, so the neighbour inside a bound is accepted (canonical text from the model) and the neighbour outside is refused, and an excluded lower bound itself is refused;
        # a bound of 0 also gets the smallest positive double and 1e-300, a bound away from 0 also gets offsets of 5e-13 of its magnitude on both sides
        edge = [lo, hi, math.nextafter(lo, -math.inf), math.nextafter(lo, math.inf), math.nextafter(hi, math.inf), math.nextafter(hi, -math.inf), lo * (1 - 5e-13), hi * (1 + 5e-13)]
        for b in (lo, hi):
            if b == 0:
                edge += [5e-324, -5e-324, 1e-300, -1e-300]
            else:
                edge += [b - 5e-13 * abs(b), b + 5e-13 * abs(b)]
        cands += [repr(v) for v in edge]
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
        # three, four, eight and nine digits, with and without the #
        cands += ["123", "#123", "1234", "#1234", "12345678", "#12345678", "123456789", "#123456789", "1234567890", "aBcDeF12", "#aBcDeF12"]
    elif kind == "t":
        mx, empty = par
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
        # the control-character bounds: 0x1f is refused (also first, inside, last), 0x20 and 0x7e are accepted, 0x7f is refused (also inside)
        cands += ["\x1f", "a\x1fb", "a\x1f", "\x1fa", "a\x01b", "a\x20b", "a~b", "~", "a\x7eb", "a\x7fb", "\x7f", "a\x7f", "a\x1e", "a\x0b", "a\x0c"]
    acc, rej, seen = [], [], set()
    for c in cands:
        if c in seen:
            continue
        seen.add(c)
        r = canon(spec, c)
        (acc.append((c, r)) if r is not None else rej.append(c))
    return acc, rej


def undo_script(spec, acc):
    """ops [(op, text, ok, value, undo_depth, redo_depth)] simulated by a journal model; values are distinct canonical spellings"""
    d = default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)
    v1 = vals[0]
    v2 = vals[1] if len(vals) > 1 else None
    cur, undo, redo = d, [], []
    out = []

    def rec(op, text, ok):
        out.append((op, text, ok, cur, len(undo), len(redo)))

    def setv(text):
        nonlocal cur, redo
        c = canon(spec, text)
        assert c is not None
        if c != cur:
            undo.append((cur, c))
            redo = []
            cur = c
        rec("S", text, True)

    def do_undo():
        nonlocal cur
        if not undo:
            rec("U", "", False)
            return
        b, a = undo.pop()
        redo.append((b, a))
        cur = b
        rec("U", "", True)

    def do_redo():
        nonlocal cur
        if not redo:
            rec("R", "", False)
            return
        b, a = redo.pop()
        undo.append((b, a))
        cur = a
        rec("R", "", True)
    do_undo()  # nothing to undo yet
    do_redo()  # nothing to redo
    setv(v1)
    setv(v1)  # same value again: accepted, no journal entry
    if v2:
        setv(v2)
    do_undo()
    do_undo()
    do_undo()  # past the start
    do_redo()
    do_redo()
    do_redo()  # past the end
    do_undo()
    setv(v2 if v2 else v1)  # a new change after an undo clears the redo list (for two-valued settings it equals the undone value)
    if not v2:
        do_undo()
        setv(v1)
    do_redo()
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
    key, d = spec[1], default_text(spec)
    vals = [c for _, c in acc if c != d]
    a1 = vals[0]
    a2 = vals[1] if len(vals) > 1 else a1
    bad_value = rej[0] if rej else None
    cs = []

    def model(text):
        val, bad = d, 0
        for ln in text.split("\n"):
            ln = ln.rstrip("\r").strip(" \t")
            if not ln or ln.startswith("#"):
                continue
            if "=" not in ln:
                bad += 1
                continue
            k, v = ln.split("=", 1)
            sp = spec if k.strip(" \t") == key else None
            other = k.strip(" \t") in OTHER_KEYS
            if sp is None:
                if not other:
                    bad += 1
                else:
                    c = canon(OTHER_KEYS[k.strip(" \t")], v)
                    if c is None:
                        bad += 1
                continue
            c = canon(spec, v)
            if c is None:
                bad += 1
            else:
                val = c
        return val, bad
    texts = ["", "%s=%s\n" % (key, a1), "%s=%s\n%s=%s\n" % (key, a1, key, a2), "nosuch.key=1\n%s=%s\n" % (key, a1), "%s %s\n" % (key, a1), "  %s = %s  \r\n# comment\n\n%s\n" % (key, a1, "   "),
             "%s=%s\nx" % (key, a1), "%s=%s\n\n\n" % (key, a1), "\n%s=%s" % (key, a1), "x", "%s=%s\r\n%s=zz\r\n" % (key, a1, key), "junk\n%s=%s\n" % (key, a1), "%s=%s\njunk\n" % (key, a1),
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1)]
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[2] != "t" else "a\001"))
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    return cs


OTHER_KEYS = {s[1]: s for s in SPEC}


# ------------------------------------------------------------------------------------------------------------------ rows
def type_text(spec):
    kind, par = spec[2], spec[4]
    d = default_text(spec)
    if kind == "b":
        return "a switch (true, false, 1, 0, on or off in any letter case), default %s" % d
    if kind == "c":
        return "one of the words %s (any letter case), default %s" % (", ".join(par), d)
    if kind == "i":
        return "a whole number from %d to %d, default %s" % (par[0], par[1], d)
    if kind == "r":
        return "a decimal number %s %s up to %s, default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)
    if kind == "k":
        return "a colour of six hexadecimal digits with or without a leading #, kept as #RRGGBB in capitals, default %s" % d
    mx, empty = par
    return "text of at most %d bytes with blanks around it removed, no control characters, %s, default \"%s\"" % (mx, "an empty text is accepted" if empty else "an empty text is refused", d)


def feature(reg, rid):
    r = reg[rid]
    name = r["source"]["ref"]
    st = r["statement"]
    assert ": " in st, st
    does = st.split(": ", 1)[1].rstrip(".")
    return name, does


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


def kind_word(spec):
    return {"b": "switch", "c": "word", "i": "whole number", "r": "decimal number", "k": "colour", "t": "text"}[spec[2]]


# ------------------------------------------------------------------------------------------------------------------ effects
def pt_case(label, text, ins, want):
    return (label, text, [float(x) for x in ins], [float(x) for x in want])


def effect_cases(effect):
    """(label, setting text, inputs, wanted numbers): python arithmetic only"""
    out = []
    if effect == "invert":
        # inputs: [matches 1/0]; wanted: [shown 1/0]; the model: a layer is shown when it matches the filter xor the invert switch is on
        for t in ("true", "false", "ON", "off", "1", "0"):
            on = t.lower() in ("true", "on", "1")
            for m in (0, 1):
                out.append(pt_case("invert %s matches %d" % (t, m), t, [m], [1 if (bool(m) != on) else 0]))
    elif effect == "extvis":
        # inputs: []; wanted: [drawn 1/0]; the extension line is drawn unless its suppress switch is on
        for t in ("true", "false", "on", "OFF", "1", "0"):
            on = t.lower() in ("true", "on", "1")
            out.append(pt_case("suppress %s" % t, t, [], [0 if on else 1]))
    elif effect == "extend":
        # inputs: origin x, y, dimension line point x, y; wanted: end point x, y = q + e * (q - p) / |q - p| (q itself when p equals q)
        pts = [((0.0, 0.0), (0.0, 10.0)), ((0.0, 0.0), (3.0, 4.0)), ((1.0, 1.0), (1.0, 1.0)), ((-2.0, 5.0), (-2.0, -1.0)), ((10.0, 10.0), (4.0, 2.0)),
               ((0.5, -0.25), (0.5, -0.25000001)), ((100.0, 200.0), (-50.0, 75.5)), ((0.0, 0.0), (-1e-3, 0.0))]
        for t in ("0", "1.25", "10", "0.001", "1000", "2.5e1"):
            e = float(t)
            for p, q in pts:
                dx, dy = q[0] - p[0], q[1] - p[1]
                n = math.hypot(dx, dy)
                want = (q[0], q[1]) if n == 0 else (q[0] + e * dx / n, q[1] + e * dy / n)
                out.append(pt_case("extend %s from %s to %s" % (t, p, q), t, [p[0], p[1], q[0], q[1]], want))
    return out


EFFECT_CLAUSE = {
    "invert": "a layer is shown by the filter exactly when it matches the filter text and the invert switch is off, or it does not match and the switch is on; all four combinations are pinned for every accepted spelling of the switch",
    "extvis": "the extension line is drawn exactly when its suppress switch is off, for every accepted spelling of the switch",
    "extend": "the end of the extension line lies on the ray from its origin through the dimension line point, beyond that point by the stored extension length (the dimension line point itself when the origin coincides with it), checked for several lengths and point pairs including the vertical, diagonal and zero-length cases",
}
EFFECT_FN = {"invert": "CheckEffectInvert", "extvis": "CheckEffectExtVis", "extend": "CheckEffectExtend"}


def type_text(spec):
    kind, par = spec[2], spec[4]
    d = default_text(spec)
    if kind == "b":
        return "a switch (true, false, 1, 0, on or off in any letter case), default %s" % d
    if kind == "c":
        return "one of the words %s (any letter case), default %s" % (", ".join(par), d)
    if kind == "i":
        return "a whole number from %d to %d, default %s" % (par[0], par[1], d)
    if kind == "r":
        return "a decimal number %s %s up to %s, default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)
    if kind == "k":
        return "a colour of six hexadecimal digits with or without a leading #, kept as #RRGGBB in capitals, default %s" % d
    mx, empty = par
    return "text of at most %d bytes with blanks around it removed, no control characters, %s, default \"%s\"" % (mx, "an empty text is accepted" if empty else "an empty text is refused", d)


def build_rows(reg):
    rows = []
    CL = {
        "c1": "the setting is declared with its kind and default, listed with all the other declared settings in the saved text in key order, and the default is what a new model holds",
        "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value and the undo list stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a model loading that text holds the same value",
        "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
    }
    for idx, spec in enumerate(SPEC):
        rid0, key = spec[0], spec[1]
        n_load = len(load_cases(spec, *offers(spec)))
        name, does = feature(reg, rid0)
        cl = dict(CL)
        if spec[2] == "b":
            cl["c2"] = "every accepted word (true, false, 1, 0, on, off) in any letter case and with blanks around it is accepted and stored as true or false"
            cl["c3"] = "every other text (a near miss of a word, another number, empty, blanks only, two words) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        elif spec[2] == "c":
            cl["c2"] = "every declared word in any letter case and with blanks around it is accepted and stored in its lower-case spelling"
            cl["c3"] = "every other text (a near miss of a declared word, another word, a number, empty, blanks only) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        elif spec[2] == "k":
            cl["c2"] = "six hexadecimal digits, with or without a leading # and in either letter case, are accepted and stored as # followed by six capital digits"
            cl["c3"] = "every other text (five or seven digits, a character that is not a hexadecimal digit, a doubled #, empty, another notation) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        elif spec[2] == "i":
            cl["c2"] = "every whole number inside the range, with an optional sign and leading zeros, is accepted and stored without sign or zeros, including both ends of the range"
            cl["c3"] = "every other text (one outside either end, empty, a point or exponent, a second sign, a letter, a character next to a digit, far too many digits) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        elif spec[2] == "r":
            cl["c2"] = "every decimal number inside the range (digits, optional sign, point and exponent) is accepted and stored as the value written with ten significant digits, including the ends of the range that the range includes"
            cl["c3"] = "every other text (just outside either end, an end that the range excludes, empty, malformed, not finite) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        elif spec[2] == "t":
            cl["c2"] = "every text within the length limit without control characters is accepted with the blanks and tabs around it removed, an empty text only where declared"
            cl["c3"] = "every other text (too long in bytes, a control character inside, empty where that is refused) is refused with a message that names the setting, and the stored value and the undo list stay as they were"
        eff = EFFECT.get(rid0)
        if eff:
            cl["c7"] = EFFECT_CLAUSE[eff]
        test = "FamCensusSeventyNine" + camel(key)
        op = "the drafting and system option %s as %s" % (key, type_text(spec))
        extra = {"invert": "; and its effect on a layer filter result", "extvis": "; and its effect on whether the extension line is drawn", "extend": "; and its effect on the end point of the extension line"}.get(eff, "")
        rows.append({
            "id": rid0, "program": PROG[rid0.split("-")[1]], "key": key, "effect": eff, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%d" % (rid0.split("-")[1], SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the drafting and system option %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change%s." % (name, does, key, type_text(spec), (" (" + EFFECT_CLAUSE[eff] + ")") if eff else ""),
            "rest": "what the setting does in the application (%s)%s, the reference application's own panel, values, ranges and defaults, and its own file format" % (does, "" if not eff else " beyond the single closed-form effect pinned here"),
            "corpus": "fam_censusseventynine_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, and walked through an undo and redo script%s" % (key, n_load, ("; plus %d effect cases" % len(effect_cases(eff))) if eff else ""),
        })
    return rows


def tolerance(spec, eff):
    kind = spec[2]
    head = "canonical text and refusal of every offered text compared exactly"
    if kind == "b":
        tail = "the six accepted words are offered in several letter cases and with blanks, and near misses of each word (one character added, removed or doubled, other digits, empty) are offered and refused"
    elif kind == "c":
        tail = "each declared word is offered in several letter cases and with blanks, and near misses of each word (one character added, removed, doubled or prefixed, empty, a number) are offered and refused"
    elif kind == "k":
        tail = "six hexadecimal digits with and without a leading # in both letter cases are accepted and kept as #RRGGBB in capitals, and texts with five or seven digits, a non-hexadecimal character, a doubled # or a different notation are refused"
    elif kind == "i":
        tail = "both ends of the range and the values one inside and one outside each end are offered, with sign, leading zeros, blanks, a point, an exponent, a letter beside a digit and far too many digits"
    elif kind == "r":
        tail = "both ends of the range and values 0.1 percent of the range inside and outside each end are offered, an excluded end is refused, the stored text is the number printed with ten significant digits so inputs with more digits are rounded as the oracle says"
    else:
        tail = "texts of exactly the length limit and one byte more (in bytes, with multi-byte letters), with blanks and tabs around, a control character inside and the empty text are offered"
    if eff == "extend":
        tail += "; effect numbers equal the oracle's within 1e-12 relative to the larger of 1 and the magnitude, so an error of 0.1 percent of the extension length is caught"
    elif eff:
        tail += "; the effect (a layer shown or hidden, an extension line drawn or not) is a yes or no per case, compared exactly with the oracle's"
    return {"class": "EXACT", "threshold": "%s; %s" % (head, tail)}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len(SPEC)
    D = ["// GENERATED by tools/xo/family_harness/gen_censusseventynine.py - do not edit; regenerate with the script.",
         "// Case tables of the census79 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusseventynine_types.h"', "", "namespace fam_censusseventynine {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    for s in sorted(SPEC, key=lambda s: s[1]):
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    for eff in ("invert", "extvis", "extend"):
        D.append("inline const std::vector<NumCase> k_effect_%s = {" % eff)
        for label, text, ins, want in effect_cases(eff):
            D.append("    {%s, %s, {%s}, {%s}}," % (q(label), q(text), ", ".join(repr(x) for x in ins), ", ".join(repr(x) for x in want)))
        D.append("};")
        D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for r in rows:
        spec = r["spec"]
        acc, rej = offers(spec)
        assert len(acc) >= 4 and len(rej) >= 4, (r["id"], len(acc), len(rej))
        vals = [c for _, c in acc if c != default_text(spec)]
        assert vals
        script = undo_script(spec, acc)
        lc = load_cases(spec, acc, rej)
        D.append("    {%s, %s, '%s', %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec))))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "},")
        D.append("     {" + (", ".join(q(w) for w in spec[4]) if spec[2] == "c" else "") + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusseventynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusseventynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventynine_data.h through fam_censusseventynine_support.h.",
         '#include "data/fam_censusseventynine_data.h"', '#include "fam_censusseventynine_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusseventynine::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["effect"]:
            calls.append(("c7", EFFECT_FN[r["effect"]]))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census79 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusseventynine_tests.cpp, tables from tools/xo/family_harness/gen_censusseventynine.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal%s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", closed-form effect tables" if r["effect"] else "", ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r["spec"], r["effect"]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventynine_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventynine_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventynine_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
    print("rows", len(rows))
    sys.exit(bad)


if __name__ == "__main__":
    main()
