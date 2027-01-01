#!/usr/bin/env python3
"""Oracle generator of the census65 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtyfive_data.h, dino8-kernel/tests/extra/fam_censussixtyfive_tests.cpp and
tools/xo/family_harness/censussixtyfive_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 2201
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, name, does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, kinds, bounds, words and defaults are my own definitions from the row texts, not values of any other program.
R = "D8-REVIT-CENSUS-"
LEN = ["mm", "cm", "m", "in", "ft"]
SPEC = [
    (R + "0391", "dimension.override_project_units", "b", False, None, "Unit Format", "overrides the project unit format for dimension text"),
    (R + "0392", "linestyle.detail_default", "c", "thin", ["thin", "medium", "wide", "hidden", "centre"], "Detail Line", "draws 2D lines in a view with a line style"),
    (R + "0397", "linestyle.weight", "i", 1, (1, 16), "Line Style", "sets the line weight, colour and pattern of a style"),
    (R + "0398", "linework.override_style", "t", "", (40, True), "Linework", "overrides the line style of a model edge in a view"),
    (R + "0408", "linestyle.invisible_not_printed", "b", True, None, "Invisible Lines", "line style for lines not shown in prints"),
    (R + "0538", "workset.active", "t", "Workset 1", (40, False), "Active Workset", "the workset that receives newly created elements"),
    (R + "0555", "workset.owner", "t", "", (40, True), "Workset Owner", "the user who owns the workset"),
    (R + "0556", "workset.opened", "b", True, None, "Workset Opened", "whether the workset is loaded"),
    (R + "0557", "workset.visible_all_views", "b", True, None, "Workset Visible in All Views", "the display state of a workset for all views"),
    (R + "0558", "workset.shared_levels_grids", "t", "Levels and grids", (40, False), "Shared Levels and Grids", "the default workset for levels and grids"),
    (R + "0559", "workset.default_user_name", "t", "Workset 1", (40, False), "Default Workset Name", "the default name of a user-created workset"),
    (R + "0560", "workset.view", "t", "Views", (40, False), "View Workset", "the workset assigned to views"),
    (R + "0561", "workset.delete_elements", "c", "move_to_other", ["move_to_other", "delete_with_workset"], "Delete Workset", "deletes a workset with element handling options"),
    (R + "0562", "workset.name", "t", "Workset 1", (40, False), "Rename Workset", "renames a workset"),
    (R + "0597", "viewtemplate.name", "t", "", (40, True), "Apply Template Properties", "applies a view template to the current view"),
    (R + "0657", "linestyle.hidden_pattern", "c", "dash", ["dash", "dot", "dash_dot", "solid"], "Hidden Line Style", "the line style for hidden lines"),
    (R + "0659", "linestyle.silhouette_weight", "i", 4, (1, 16), "Silhouette Edges", "the line style for edges drawn at the silhouette"),
    (R + "0790", "filter.hide_in_view", "b", False, None, "Hide by Filter", "hides elements by filter in the view"),
    (R + "0797", "viewtemplate.temporary", "b", False, None, "Temporary View Properties", "applies a view template or properties temporarily"),
    (R + "0799", "viewtemplate.temporary", "b", False, None, "Temporary View Template", "applies a view template temporarily"),
    (R + "0822", "phase.filter", "c", "show_all", ["show_all", "show_new", "show_existing", "show_demolished"], "Phase Filter: None", "the built-in phase filter that shows everything"),
    (R + "0824", "phase.demolish_mode", "b", False, None, "Demolish", "marks elements as demolished in the current phase"),
    (R + "0937", "snap.enabled", "b", True, None, "Snaps", "defines snap points for endpoints, midpoints, centres and more"),
    (R + "0938", "snap.increment", "r", 10.0, (0.0, 100000.0, True), "Snap Settings", "the snap increments and snap types"),
    (R + "0939", "snap.endpoints", "b", True, None, "Snap Endpoints", "snap to endpoints"),
    (R + "0940", "snap.midpoints", "b", True, None, "Snap Midpoints", "snap to midpoints"),
    (R + "0941", "snap.centres", "b", True, None, "Snap Centers", "snap to centres"),
    (R + "0942", "snap.intersections", "b", True, None, "Snap Intersections", "snap to intersections"),
    (R + "0943", "snap.perpendicular", "b", False, None, "Snap Perpendicular", "snap to perpendicular"),
    (R + "0944", "snap.tangents", "b", False, None, "Snap Tangents", "snap to tangents"),
    (R + "0945", "snap.nearest", "b", False, None, "Snap Nearest", "snap to nearest"),
    (R + "0946", "snap.grid", "b", False, None, "Snap Work Plane Grid", "snap to the work plane grid"),
    (R + "0947", "snap.quadrants", "b", True, None, "Snap Quadrants", "snap to quadrants"),
    (R + "0948", "snap.points", "b", True, None, "Snap Points", "snap to points"),
    (R + "0949", "snap.remote_objects", "b", False, None, "Snap to Remote Objects", "snap to objects not under the cursor"),
    (R + "0957", "workset.status_bar_shown", "b", True, None, "Worksets Drop-Down", "the status bar control for the active workset"),
    (R + "1021", "units.mass_density", "c", "kg_m3", ["kg_m3", "g_cm3", "lb_ft3"], "Units: Mass Density", "the density unit setting"),
    (R + "1022", "units.number_layout", "c", "dot_comma", ["dot_comma", "comma_dot", "comma_space"], "Decimal Symbol / Digit Grouping", "the symbols used for digits in numbers"),
    (R + "1033", "phase.view_phase", "i", 1, (1, 99), "Phasing", "the phases, phase filters and graphic overrides of a view"),
    (R + "1066", "save.open_workset", "c", "last_viewed", ["all", "editable", "last_viewed", "ask"], "Save Options: Open Default Workset", "the default workset on open"),
    (R + "1847", "scaling.geometry", "c", "medium", ["small", "medium", "large"], "Geometry Scaling: Small", "the scale for geometry smaller than ten units"),
    (R + "1848", "scaling.geometry", "c", "medium", ["small", "medium", "large"], "Geometry Scaling: Medium", "the scale for geometry in the hundreds of units"),
    (R + "1849", "scaling.geometry", "c", "medium", ["small", "medium", "large"], "Geometry Scaling: Large", "the scale for geometry in the thousands of units"),
    (R + "1859", "scaling.render_precision", "i", 3, (1, 6), "Visual Settings", "the geometry scaling, render precision and rendering tab"),
    (R + "1975", "units.length", "c", "mm", LEN, "Units", "the project unit settings"),
    (R + "1976", "units.length_decimals", "i", 2, (0, 8), "FormatOptions", "the formatting of unit display"),
    (R + "1991", "workset.filter_inverted", "b", False, None, "ElementWorksetFilter", "filters elements by workset"),
    (R + "1992", "phase.status_filter", "c", "new", ["new", "existing", "demolished", "temporary"], "ElementPhaseStatusFilter", "filters elements by phase status"),
    (R + "2110", "linepattern.name", "t", "Pattern 1", (40, False), "LinePatternElement", "the line pattern element"),
    (R + "2322", "objectstyle.model_weight", "i", 1, (1, 16), "Object Styles: Model Objects", "the tab listing line weight of model categories"),
    (R + "2329", "linepattern.dash_length", "r", 3.0, (0.0, 1000.0, True), "Line Pattern: Dash", "the line pattern element drawn as a stroke"),
    (R + "2330", "linepattern.dot_length", "r", 0.5, (0.01, 1000.0, False), "Line Pattern: Dot", "the line pattern element drawn as a dot"),
    (R + "2331", "linepattern.space_length", "r", 1.5, (0.0, 1000.0, False), "Line Pattern: Space", "the line pattern element drawn as a gap"),
    (R + "2427", "dwgexport.units", "c", "mm", LEN, "DWG Export: Units", "the unit basis of a drawing export"),
    ("D8-REVIT-PAIN-0058", "phase.name", "t", "Phase 1", (40, False), "Phase and demolition naming", "makes phases and demolition states renameable"),
    ("D8-REVIT-REQ-0020", "workset.workgroup", "t", "", (40, True), "Workgroup ownership of worksets", "lets a workgroup own worksets and elements"),
    ("D8-REVIT-REQ-0035", "viewtemplate.script_access", "b", True, None, "Script access to view templates", "lets scripts apply, clear and read view templates and their settings"),
]
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {R + "0822": "show_all", R + "1847": "small", R + "1848": "medium", R + "1849": "large"}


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
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "--name-only", BASE_REF, "parity/register/revit/"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
    for n in names:
        if n.endswith("SPLIT.jsonl") or not n.endswith(".jsonl"):
            continue
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":" + n], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                out[r["id"]] = r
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
    elif kind == "i":
        lo, hi = par
        mid = (lo + hi) // 2
        for v in (lo, hi, mid, lo + 1, hi - 1):
            cands += [str(v)]
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "1/", "0:", "0/", "1:", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
                  "+", "-", " ", "5-", "٣", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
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
    elif kind == "t":
        mx, empty = par
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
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


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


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
        suffix, key = spec[0], spec[1]
        assert suffix in reg, suffix
        name, does = spec[5], spec[6]
        tok = TOKEN.get(suffix)
        shared = sum(1 for x in SPEC if x[1] == key) > 1 and not tok
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusSixtyFive" + camel(key) + (camel(tok) if tok else "") + ("Row" + suffix.split("-")[-1] if shared else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": suffix, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-REVIT-SPLITB-%d" % (SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censussixtyfive_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, and walked through an undo and redo script" % (key, len(load_cases(spec, *offers(spec)))),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censussixtyfive.py - do not edit; regenerate with the script.",
         "// Case tables of the census65 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censussixtyfive_types.h"', "", "namespace fam_censussixtyfive {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    for s in sorted(SPEC, key=lambda s: s[1]):
        if s[1] in done:
            continue
        done.add(s[1])
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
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
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censussixtyfive")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtyfive.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censussixtyfive_data.h through fam_censussixtyfive_support.h.",
         '#include "data/fam_censussixtyfive_data.h"', '#include "fam_censussixtyfive_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censussixtyfive::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["token"]:
            calls.append(("c7", "CheckWord"))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census65 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtyfive_tests.cpp, tables from tools/xo/family_harness/gen_censussixtyfive.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "revit", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtyfive_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtyfive_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtyfive_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
