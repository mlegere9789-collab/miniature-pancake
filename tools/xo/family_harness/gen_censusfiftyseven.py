#!/usr/bin/env python3
"""Oracle generator of the census57 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusfiftyseven_data.h, dino8-kernel/tests/extra/fam_censusfiftyseven_tests.cpp and
tools/xo/family_harness/censusfiftyseven_rows.json. `--check` fails when a committed output differs.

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
P = "D8-REVIT-CENSUS-"
SPLIT0 = 4101
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
SPEC = [
    ("0774", "view.crop_enabled", "b", False, None),
    ("0775", "view.annotation_crop", "b", False, None),
    ("0964", "view.crop_region_hidden", "b", False, None),
    ("0809", "view.analytical_visible", "b", False, None),
    ("0810", "view.parts_visibility", "c", "original", ["parts", "original", "both"]),
    ("0798", "view.temporary_properties", "b", False, None),
    ("0420", "override.halftone", "b", False, None),
    ("0421", "override.transparency", "i", 0, (0, 100)),
    ("0415", "override.foreground_pattern", "c", "solid", ["solid", "horizontal", "vertical", "cross", "diagonal"]),
    ("1350", "schedule.title", "t", "", (128, True)),
    ("1331", "schedule.grid_in_headers", "b", False, None),
    ("1352", "schedule.phase_filter", "c", "show_all", ["show_all", "show_new", "show_existing", "show_demolished"]),
    ("1344", "schedule.column_width_mm", "r", 25.0, (0.0, 1000.0, True)),
    ("1325", "schedule.column_alignment", "c", "left", ["left", "center", "right"]),
    ("1324", "schedule.sort_order", "c", "ascending", ["ascending", "descending"]),
    ("1348", "schedule.totals", "c", "off", ["off", "totals", "titles_and_totals"]),
    ("1243", "param.always_vertical", "b", False, None),
    ("1246", "param.shared_family", "b", False, None),
    ("1249", "param.part_type", "c", "other", ["other", "generic_model", "door", "window", "column"]),
    ("1250", "param.omniclass_number", "t", "", (16, True)),
    ("1251", "param.omniclass_title", "t", "", (64, True)),
    ("1252", "param.assembly_code", "t", "", (16, True)),
    ("0852", "param.type_mark", "t", "", (32, True)),
    ("0814", "param.phase_created", "c", "new_construction", ["existing", "new_construction"]),
    ("0815", "param.phase_demolished", "c", "none", ["none", "existing", "new_construction"]),
    ("1208", "param.visible", "b", True, None),
]
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {}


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
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/revit/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
    return {json.loads(ln)["id"]: json.loads(ln) for ln in text.split("\n") if ln.strip()}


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
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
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


# ------------------------------------------------------------------------------------------------------------------ quantity and percentage oracle
LEN_UNITS = {"mm": 0.001, "cm": 0.01, "m": 1.0, "in": 0.0254, "ft": 0.3048}
AREA_UNITS = {"mm2": 1e-6, "cm2": 1e-4, "m2": 1.0, "in2": 0.0254 * 0.0254, "ft2": 0.3048 * 0.3048}
NUM = re.compile(r"([+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+))((?:[eE][+-]?[0-9]+)?)(.*)", re.S)


def quantity(text, area):
    """(value or None, reason word): number grammar, unit table in SI, from public unit definitions (inch = 25.4 mm, foot = 12 inch)"""
    units = AREA_UNITS if area else LEN_UNITS
    t = text.strip(" \t")
    m = NUM.fullmatch(t)
    if not m:
        return None, "number"
    if m.group(3).startswith("."):  # a second dot inside the number
        return None, "number"
    unit = m.group(3).strip(" \t")
    if unit != "" and unit not in units:
        return None, "unit"
    v = float(m.group(1) + m.group(2)) * (units[unit] if unit else 1.0)
    if math.isinf(v):
        return None, "finite"
    if area and v < 0:
        return None, "negative"
    return (v + 0.0 if v != 0 else 0.0), ""


LEN_TEXTS = ["1", "1 m", "2.5m", "250mm", "250 mm", "  7 cm  ", "12 in", "3ft", "3 ft", "-2 ft", "+4.5 in", ".5 m", "5. m", "1e3 mm", "1E2cm", "2.5e-1 ft", "1e+2 in", "0", "-0 m", "0 ft",
             "1\tm", "\t9 mm", "10 in ", "3.28084 ft", "0.001 mm", "1e308 m", "1e308 ft", "1e309 m", "-1e309", "1e999 mm",
             "", " ", "m", "mm", "ft", ".", "-", "+m", "1 km", "1 M", "1 MM", "5 Ft", "1 yd", "5 m2", "5 mm2", "1e", "1e m", "1 e3 m", "1.2.3 m", "1,5 m", "1 m m", "1m2", "abc", "0x10 m", "1 2 m", "--1 m", "1 mft", "1ftm", "nan", "inf m", "1e0 m", "1e05 mm", "2e-0 ft", "1e9 cm", "7E0in"]
AREA_TEXTS = ["1", "1 m2", "2.5m2", "250mm2", "250 mm2", "  7 cm2  ", "12 in2", "3ft2", "3 ft2", "+4.5 in2", ".5 m2", "5. m2", "1e3 mm2", "1E2cm2", "2.5e-1 ft2", "1e+2 in2", "0", "-0 m2", "0 ft2", "-0", "1\tm2", "10 in2 ", "10.7639 ft2", "0.001 mm2", "1e308 m2", "1e308 ft2", "1e309 m2", "1e999 mm2",
              "-1 m2", "-0.001 mm2", "-3 ft2", "-1e-300 m2", "", " ", "m2", "mm2", ".", "-", "1 km2", "1 M2", "1 m", "1 mm", "5 ft", "1 m3", "1 m^2", "1e", "1e m2", "1 e3 m2", "1.2.3 m2", "1,5 m2", "1 m2 m2", "abc", "0x10 m2", "1 2 m2", "--1 m2", "1 ft22", "nan", "inf m2", "1e0 m2", "1e05 mm2", "2e-0 ft2", "7E0in2"]


def quantity_cases():
    out = []
    for area, texts in ((False, LEN_TEXTS), (True, AREA_TEXTS)):
        for t in texts:
            v, why = quantity(t, area)
            out.append((t, area, v, why))
    return out


PCT_COLUMNS = [[1.0, 1.0], [1.0, 3.0], [25.0, 75.0], [10.0, 20.0, 30.0, 40.0], [3.0, 3.0, 3.0], [5.0], [0.5, 0.25, 0.25], [1e-3, 2e-3, 3e-3], [1e6, 2e6, 7e6], [0.0, 4.0, 0.0, 6.0], [-10.0, 30.0], [-1.0, 3.0, 2.0],
               [7.0, 11.0, 13.0, 17.0, 19.0], [100.0, 0.0], [2.5, 2.5, 5.0, 10.0],
               [-1.0, -3.0], [-5.0, -5.0], [-1e-9, -3e-9], [1e-9, 3e-9], [1e-9], [4e-7, 4e-7], [-2.5e-4, 7.5e-4, -1e-4], [1e-300, 3e-300]]
PCT_REFUSED = [([], "no values"), ([0.0], "total is zero"), ([0.0, 0.0, 0.0], "total is zero"), ([1.0, -1.0], "total is zero"), ([5.0, -2.0, -3.0], "total is zero"), ([-4.0, 4.0, 0.0], "total is zero")]


def percent_cases():
    out = []
    for col in PCT_COLUMNS:
        total = 0.0
        for v in col:
            total += v
        out.append((col, [v * 100.0 / total for v in col], ""))
    for col, why in PCT_REFUSED:
        out.append((col, None, why))
    return out


def fl(v):
    return repr(float(v)) if not (math.isinf(v) or math.isnan(v)) else "0"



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


def feature(reg, suffix):
    st = reg[P + suffix]["statement"]
    m = re.match(r"Dino 8 provides (.*?),? (?:which|i\.e\.) (.*?)\.?$", st)
    if not m:
        m = re.match(r"Dino 8 provides (.*?)\.?$", st)
        return m.group(1), "no further description"
    return m.group(1), m.group(2)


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
        name, does = feature(reg, suffix)
        tok = TOKEN.get(suffix)
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusFiftySeven" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": P + suffix, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-REVIT-SPLITB-%d" % (SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusfiftyseven_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, and walked through an undo and redo script" % (key, len(load_cases(spec, *offers(spec)))),
        })
    return rows


def build_op_rows(reg):
    out = []
    for suffix, test, kind in (("1183", "FamCensusFiftySevenParameterTypeLength", "L"), ("1184", "FamCensusFiftySevenParameterTypeArea", "A"), ("1336", "FamCensusFiftySevenSchedulePercentage", "P")):
        name, does = feature(reg, suffix)
        if kind in "LA":
            area = kind == "A"
            units = AREA_UNITS if area else LEN_UNITS
            what = "area" if area else "length"
            op = "the typed %s value reader (ParseLength / ParseArea style: number with optional unit %s, result in SI)" % (what, ", ".join(sorted(units, key=lambda u: units[u])))
            cl = {"c1": "a %s text of a decimal number (sign, fraction, exponent) followed by blanks and one of the units %s, or no unit meaning %s, is read into %s as the number times the unit factor (inch = 0.0254 m, foot = 0.3048 m exactly; area units are the squares)" % (what, ", ".join(units), "square metres" if area else "metres", "square metres" if area else "metres"),
                  "c2": "an unknown or upper case unit, a missing or malformed number, a text with a second number, a value that overflows%s is refused with a message that names the quantity and the reason, and the output is left untouched" % (", and a negative area" if area else "")}
            statement = "Dino 8 reads a typed %s value for the %s (%s): a decimal number with blanks and one of the units %s (no unit means %s) becomes %s in SI with inch = 0.0254 m and foot = 0.3048 m exact, and any other text is refused with a message naming the quantity and the reason." % (what, name, does, ", ".join(units), "square metres" if area else "metres", what)
            rest = "how the reference application stores, displays and rounds %s parameters, its unit settings and dialog, and its own file format" % what
            corpus = "fam_censusfiftyseven_tests.cpp: %d typed %s texts (every unit, blanks, signs, exponents, overflow, wrong unit case and malformed numbers) with SI values computed by the Python oracle" % (len([1 for c in quantity_cases() if c[1] == area]), what)
            calls = ("CheckQuantity", '"%s", %s' % (P + suffix, "true" if area else "false"))
        else:
            op = "the schedule column percentage (value times one hundred over the column total)"
            cl = {"c1": "each value of a column is given as a percentage of the column total, computed as value times one hundred divided by the total, negative values and zero values included, and the percentages add up to one hundred",
                  "c2": "an empty column or a column whose total is zero is refused with a message that names the percentage and the reason, and the output is left untouched"}
            statement = "Dino 8 gives the %s (%s) as each value of a schedule column over the column total times one hundred, adding up to one hundred, and refuses an empty column or a column that totals zero with a message naming the percentage and the reason." % (name, does)
            rest = "the reference application's own percentage field (which totals it uses, grouping and sorting effects, display format and rounding), and its file format"
            corpus = "fam_censusfiftyseven_tests.cpp: %d schedule columns, %d accepted with percentages from the Python oracle and %d refused" % (len(percent_cases()), len(PCT_COLUMNS), len(PCT_REFUSED))
            calls = ("CheckPercent", '"%s"' % (P + suffix))
        out.append({"id": P + suffix, "suffix": suffix, "key": "", "token": None, "test": test, "spec": None, "op": op, "name": name, "does": does, "clauses": cl,
                    "split": "D8-REVIT-SPLITB-%d" % (SPLIT0 + len(SPEC) + len(out)), "statement": statement, "rest": rest, "corpus": corpus, "calls": calls})
    return out


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    oprows = build_op_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusfiftyseven.py - do not edit; regenerate with the script.",
         "// Case tables of the census57 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusfiftyseven_types.h"', "", "namespace fam_censusfiftyseven {", ""]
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
    D.append("inline const std::vector<QuantityCase> k_quantities = {")
    for t, area, v, why in quantity_cases():
        D.append("    {%s, %s, %s, %s, %s}," % (q(t), "true" if area else "false", "true" if v is not None else "false", fl(v) if v is not None else "0.0", q(why)))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<PercentCase> k_percents = {")
    for col, pc, why in percent_cases():
        D.append("    {{%s}, %s, {%s}, %s}," % (", ".join(fl(v) for v in col), "true" if pc is not None else "false", ", ".join(fl(v) for v in (pc or [])), q(why)))
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusfiftyseven")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusfiftyseven.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfiftyseven_data.h through fam_censusfiftyseven_support.h.",
         '#include "data/fam_censusfiftyseven_data.h"', '#include "fam_censusfiftyseven_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusfiftyseven::"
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
    for r in oprows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cl in sorted(r["clauses"]):
            T.append("  // clause: %s %s" % (r["id"], cl))
        T.append("  %s%s(%s);" % (ns, r["calls"][0], r["calls"][1]))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows + oprows


def rows_json(rows):
    out = []
    for r in rows:
        if r["spec"] is None:
            oracle = "a Python model: the decimal number grammar, a unit table written from the public unit definitions (inch = 25.4 mm, foot = 12 inch) and IEEE double arithmetic" if r["suffix"] != "1336" else "a Python model: left to right sum of the column and value * 100 / total in IEEE double arithmetic"
            tol = {"class": "EXACT", "threshold": "refusals and their reasons compared exactly; accepted results compared exactly with the oracle's double and within a relative 1e-9 (a 0.1 percent error in any unit factor or in the percentage formula is far outside)"}
        else:
            oracle = "a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal"
            tol = tolerance()
        notes = "P2 census57 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusfiftyseven_tests.cpp, tables from tools/xo/family_harness/gen_censusfiftyseven.py (oracle: %s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], oracle, ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "revit", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tol, "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfiftyseven_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfiftyseven_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusfiftyseven_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
