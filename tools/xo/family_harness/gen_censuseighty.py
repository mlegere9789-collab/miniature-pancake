#!/usr/bin/env python3
"""Oracle generator of the census80 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseighty_data.h, dino8-kernel/tests/extra/fam_censuseighty_tests.cpp and
tools/xo/family_harness/censuseighty_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 7240
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, name, does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, kinds, bounds, words and defaults are my own definitions from the row texts, not values of any other program.
R = "D8-REVIT-CENSUS-"
LEN = ["mm", "cm", "m", "in", "ft"]
SPEC = [
    (R + "0436", "revision.issued", "b", False, None, "Issue Revision", "marks a revision as issued and locks its clouds"),
    (R + "0437", "revision.numbering", "c", "per_project", ["per_project", "per_sheet"], "Revision Numbering", "sets per-project or per-sheet numbering of revisions"),
    (R + "0438", "revision.date", "t", "", (40, True), "Revision Date", "the date shown for a revision"),
    (R + "0439", "revision.description", "t", "", (256, True), "Revision Description", "the text describing a revision"),
    (R + "0440", "revision.show", "c", "cloud_and_tag", ["none", "cloud", "cloud_and_tag"], "Revision Show", "shows a revision as none, cloud or cloud and tag"),
    (R + "0446", "textnote.leader_style", "c", "none", ["none", "straight", "arc"], "Text Note Leader", "adds an attached leader to a text note"),
    (R + "0449", "textnote.type", "t", "Text", (40, False), "Text Type", "the system type for text notes"),
    (R + "0451", "textnote.width_factor", "r", 1.0, (0.1, 10.0, False), "Text Width Factor", "the stretch factor of text"),
    (R + "0452", "textnote.leader_arrow", "c", "arrow", ["none", "arrow", "dot", "tick"], "Text Leader Arrowhead", "the arrowhead used on a text leader"),
    (R + "0453", "textnote.leader_attach", "c", "middle", ["top", "middle", "bottom"], "Leader Attachment", "where a leader meets the text"),
    (R + "0454", "textnote.align", "c", "left", ["left", "centre", "right"], "Text Alignment", "left, centre and right alignment"),
    (R + "0455", "textnote.valign", "c", "top", ["top", "middle", "bottom"], "Text Vertical Alignment", "top, middle and bottom alignment"),
    (R + "0456", "textnote.justify", "c", "left", ["left", "centre", "right"], "Text Justification", "the alignment of text lines within the note"),
    (R + "0458", "textnote.size_mm", "r", 2.5, (0.0, 1000.0, True), "Text Size", "the height of text"),
    (R + "0380", "dimension.eq_display", "c", "value", ["eq", "value"], "EQ Display", "switches dimension equality display between EQ and value"),
    (R + "0381", "dimension.locked", "b", False, None, "Lock Dimension", "locks a dimension value as a constraint"),
    (R + "0385", "dimension.prefix", "t", "", (40, True), "Dimension Text Fields", "adds a prefix to the dimension text"),
    (R + "0386", "dimension.replace_text", "t", "", (40, True), "Replace With Text", "overrides the dimension value by custom text"),
    (R + "0387", "dimension.leader", "b", True, None, "Dimension Leader", "a leader line displayed with a moved dimension text"),
    (R + "0389", "dimension.tick_mark", "c", "arrow", ["arrow", "tick", "dot", "slash"], "Tick Mark", "the arrowhead style used for dimension ends"),
    (R + "1134", "dimension.temp_text_size", "r", 2.0, (0.5, 100.0, False), "Temporary Dimension Text Appearance", "the text size of temporary dimensions"),
    (R + "0735", "sheet.number", "t", "A101", (40, False), "Sheet Number", "the identifier of a sheet"),
    (R + "0737", "sheet.reference", "b", False, None, "Reference Sheet", "a sheet that is not included in the sheet list"),
    (R + "0738", "sheet.placeholder", "b", False, None, "Placeholder Sheet", "a sheet that has no views and is used for planning"),
    (R + "0739", "viewport.rotation_degrees", "r", 0.0, (-180.0, 180.0, False), "Rotation on Sheet", "the rotation of a viewport on a sheet"),
    (R + "0729", "viewport.title_shown", "b", True, None, "Viewport Title", "the label displayed beneath a viewport"),
    (R + "0730", "viewport.label", "t", "", (40, True), "Viewport Label", "the label showing view name and number"),
    (R + "0733", "sheet.guide_grid_offset_mm", "i", 0, (-1000, 1000), "Guide Grid", "a sheet alignment grid"),
    (R + "0776", "view.crop_size", "c", "view", ["view", "annotation"], "Crop Region Size", "sizes the crop to the view or the annotation"),
    (R + "1328", "schedule.blank_lines", "i", 1, (0, 5), "Schedule: Header Footer Blank Line", "the options for header, footer and blank lines"),
    (R + "1335", "schedule.calculated_formula", "t", "", (128, True), "Schedule: Calculated Value", "a formula-based schedule field"),
    (R + "1340", "schedule.column_hidden", "b", False, None, "Schedule: Hide Column", "hides a column in a schedule"),
    (R + "1345", "schedule.header_group", "t", "", (40, True), "Schedule: Group Headers", "groups column headers under a parent header"),
    (R + "1354", "schedule.is_key", "b", False, None, "Key Schedule", "a schedule that defines keys for other schedules"),
    (R + "1355", "schedule.key_name", "t", "Key 1", (40, False), "Key Name", "the name of a row in a key schedule"),
    (R + "1356", "schedule.category", "t", "Walls", (40, False), "Building Component Schedule", "a schedule of components in a category"),
    (R + "1357", "schedule.multi_category", "b", False, None, "Multi-Category Schedule", "a schedule that lists several categories"),
    (R + "1358", "schedule.material_takeoff", "b", False, None, "Material Takeoff Schedule", "a schedule of materials with quantities"),
    (R + "1202", "param.scope", "c", "type", ["instance", "type"], "Instance Parameter", "a parameter whose value varies per instance"),
    (R + "1203", "param.scope", "c", "type", ["instance", "type"], "Type Parameter", "a parameter whose value is shared by type"),
    (R + "1205", "param.formula", "t", "", (128, True), "Parameter Formula", "a formula that drives a parameter by others"),
    (R + "1014", "param.shared", "b", False, None, "Shared Parameters", "a parameter shared among projects and families"),
    (R + "0434", "param.label", "t", "", (40, True), "Label (Family Editor)", "adds a parameter-driven label to a tag or annotation family"),
    (R + "0430", "keynote.table_file", "t", "", (120, True), "Keynote Table", "a text file listing keynote entries"),
    (R + "1030", "keynote.numbering", "c", "by_keynote", ["by_keynote", "by_sheet"], "Keynoting", "defines the keynote file and numbering"),
    (R + "1083", "export.pdf_paper", "c", "a4", ["a4", "a3", "letter", "tabloid"], "Export: PDF Options", "the settings for PDF export"),
    (R + "2450", "export.image_path", "t", "", (120, True), "Image Export: Output Path", "the folder for image output"),
    (R + "2452", "export.image_zoom", "i", 100, (10, 400), "Image Export: Zoom to", "the image export zoom setting"),
    (R + "2453", "export.image_format", "c", "png", ["png", "jpg", "bmp", "tif"], "Image Export: Format", "the image file format"),
    (R + "2454", "export.image_scope", "c", "current_view", ["current_view", "visible_views", "selected_views"], "Image Export: View/Sheet to Export", "selects the views for image export"),
    (R + "2457", "export.nwc_convert_properties", "b", False, None, "NWC Export: Convert Element Properties", "converts parameters to properties"),
    (R + "2458", "export.nwc_convert_links", "b", False, None, "NWC Export: Convert Linked Files", "converts linked models"),
    (R + "2459", "export.nwc_coordinates", "c", "shared", ["shared", "internal"], "NWC Export: Coordinates", "the coordinate system for export"),
    (R + "2460", "export.nwc_divide_levels", "b", False, None, "NWC Export: Divide File into Levels", "splits the export by level"),
    (R + "2461", "export.nwc_room_geometry", "b", False, None, "NWC Export: Export Room Geometry", "exports room geometry"),
    (R + "2462", "export.nwc_parts", "b", False, None, "NWC Export: Export Parts", "exports parts"),
    (R + "1099", "print.range", "c", "current_window", ["current_window", "visible_portion", "selected_views"], "Print Range", "selects the current window, the visible portion or selected views"),
    (R + "1100", "print.to_file", "b", False, None, "Print to File", "prints to a file rather than a printer"),
    (R + "1101", "print.combine", "b", False, None, "Combine Multiple Selected Views/Sheets Into a Single File", "the print option for combined files"),
    (R + "1095", "print.raster_quality", "c", "high", ["low", "medium", "high", "presentation"], "Print Setup: Appearance", "the raster quality and colour of a print"),
]
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {R + "1202": "instance", R + "1203": "type"}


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
        cands += ["-" + str(mid), "-" + str(lo), "+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "1/", "0:", "0/", "1:", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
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
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " ", "ctl\037", "\037", "a\037b", "   " + "a" * mx + "   ", "\t " + "a" * mx + " \t", "a" * mx + "   ", "   " + "a" * (mx + 1) + "   "]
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
        test = "FamCensusEighty" + camel(key) + (camel(tok) if tok else "") + ("Row" + suffix.split("-")[-1] if shared else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": suffix, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-REVIT-SPLITB-%d" % (SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censuseighty_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, and walked through an undo and redo script" % (key, len(load_cases(spec, *offers(spec)))),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censuseighty.py - do not edit; regenerate with the script.",
         "// Case tables of the census80 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censuseighty_types.h"', "", "namespace fam_censuseighty {", ""]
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
    D.append("}  // namespace fam_censuseighty")
    T = ["// GENERATED by tools/xo/family_harness/gen_censuseighty.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censuseighty_data.h through fam_censuseighty_support.h.",
         '#include "data/fam_censuseighty_data.h"', '#include "fam_censuseighty_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censuseighty::"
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
        notes = "P2 census80 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censuseighty_tests.cpp, tables from tools/xo/family_harness/gen_censuseighty.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "revit", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseighty_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseighty_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseighty_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
