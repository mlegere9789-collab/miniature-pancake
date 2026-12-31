#!/usr/bin/env python3
"""Oracle generator of the census71 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventyone_data.h, dino8-kernel/tests/extra/fam_censusseventyone_tests.cpp and
tools/xo/family_harness/censusseventyone_rows.json. `--check` fails when a committed output differs.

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
BASE_REF = "4b27cddc29c34d29a111729a1433cd1d0dc79618"  # the Register at the branch point, before census71 narrowed any row

# (row id, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# The setting names, kinds, words, ranges and defaults are my own definitions for Dino 8, written from the row texts; none is a value of another program.
A = "D8-ARCHICAD-CENSUS-"
C = "D8-AUTOCAD-CENSUS-"
BL = "D8-BLENDER-CENSUS-"
R = "D8-REVIT-CENSUS-"
RH = "D8-RHINO-CENSUS-"
SK = "D8-SKETCHUP-CENSUS-"
SPLIT_NOTE = 0
SPEC = [
    (A + "0013", "cad.translator_setup_name", "t", "Default", (64, False)),
    (A + "0014", "ifc.scheme_name", "t", "Default scheme", (64, False)),
    (A + "0278", "ifc.reference_import_mode", "c", "reference", ["reference", "editable"]),
    (A + "0280", "ifc.property_mapping_mode", "c", "by_name", ["none", "by_name", "custom_table"]),
    (A + "0281", "ifc.type_mapping_mode", "c", "automatic", ["automatic", "custom_table"]),
    (A + "0283", "ifc.custom_property_set_name", "t", "", (64, True)),
    (A + "0290", "dwg.translator_layer_table_name", "t", "Layers", (64, False)),
    (A + "0293", "dwg.linetype_scale", "r", 1.0, (0.0, 1000.0, True)),
    (A + "0294", "dwg.fallback_font", "t", "Sans", (64, False)),
    (A + "0295", "dwg.block_import_mode", "c", "component", ["group", "component", "explode"]),
    (A + "0298", "dwg.export_3d_mode", "c", "mesh", ["none", "mesh", "solid"]),
    (A + "0300", "dxf.layer_name_case", "c", "keep", ["keep", "upper", "lower"]),
    (A + "0301", "cad.xref_mode", "c", "link", ["ignore", "link", "bind"]),
    (A + "0305", "obj.export_group_vertex_limit", "i", 65535, (1, 100000)),
    (A + "0307", "stl.export_encoding", "c", "binary", ["binary", "ascii"]),
    (A + "0320", "obj.import_as_part", "b", True, None),
    (A + "0338", "ifc.link_read_only", "b", True, None),
    (A + "0339", "dwg.link_reference_mode", "c", "overlay", ["overlay", "attach"]),
    (C + "0161", "dxf.import_encoding", "c", "auto", ["auto", "utf8", "ansi1252"]),
    (C + "0162", "dxf.export_version", "c", "2018", ["r12", "2000", "2004", "2007", "2010", "2013", "2018"]),
    (C + "1420", "ifc.import_unit_source", "c", "file", ["file", "model"]),
    (C + "1421", "ifc.export_schema", "c", "ifc4", ["ifc2x3", "ifc4", "ifc4x3"]),
    (BL + "2301", "stl.import_unit", "c", "mm", ["mm", "cm", "m", "inch"]),
    (R + "0334", "cad.link_positioning", "c", "origin_to_origin", ["origin_to_origin", "center_to_center", "shared_coordinates"]),
    (R + "1055", "ifc.open_mapping_file", "t", "", (260, True)),
    (R + "2125", "dwg.import_unit", "c", "auto", ["auto", "mm", "cm", "m", "inch", "foot"]),
    (R + "2126", "dwg.export_file_version", "c", "2018", ["2000", "2004", "2007", "2010", "2013", "2018"]),
    (R + "2128", "ifc.export_file_format", "c", "ifc", ["ifc", "ifcxml", "ifczip"]),
    (R + "2129", "ifc.import_keep_properties", "b", True, None),
    (R + "2135", "dwg.export_setup_name", "t", "Default", (64, False)),
    (R + "2136", "ifc.export_base_point", "c", "project_base", ["project_base", "survey_point", "shared_site"]),
    (R + "2421", "dwg.export_layer_mapping", "c", "keep", ["keep", "by_category", "custom_table"]),
    (R + "2422", "dwg.export_line_scale", "r", 1.0, (0.01, 100.0, False)),
    (R + "2423", "dwg.export_hatch_mode", "c", "native", ["native", "lines", "none"]),
    (R + "2424", "dwg.export_text_mode", "c", "multiline", ["single_line", "multiline"]),
    (R + "2425", "dwg.export_default_colour", "k", "#FFFFFF", None),
    (R + "2426", "dwg.export_solid_mode", "c", "polymesh", ["polymesh", "acis"]),
    (R + "2428", "dwg.export_rounding_digits", "i", 3, (-3, 8)),
    (R + "2432", "dwg.export_layer_standard_file", "t", "", (260, True)),
    (RH + "0332", "dwg.read_recover_errors", "b", False, None),
    (RH + "0355", "stl.export_header_text", "t", "", (79, True)),
    (SK + "0463", "dwg.import_merge_coplanar", "b", True, None),
    (SK + "0464", "dwg.export_geometry_kind", "c", "both", ["faces", "edges", "both"]),
    (SK + "0465", "dxf.export_geometry_kind", "c", "both", ["faces", "edges", "both"]),
    (SK + "0468", "stl.export_weld_tolerance", "r", 0.0001, (0.0, 10.0, False)),
    (SK + "0469", "obj.export_write_normals", "b", True, None),
    (SK + "0607", "cad.insert_layer_handling", "c", "keep", ["keep", "merge_to_current"]),
]
TOKEN = {}
SPLIT0 = 101


def q(s):
    out = ['"']
    for b in s.encode("utf-8", "surrogateescape"):  # a lone surrogate U+DC80..U+DCFF stands for the raw byte 0x80..0xFF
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


def qs(s):
    """C++ std::string expression of s: a text holding a NUL byte is given its length, because a bare literal would stop at the NUL"""
    n = len(s.encode("utf-8", "surrogateescape"))
    return "std::string(%s, %d)" % (q(s), n) if "\0" in s else q(s)


def load_register():
    out = {}
    for prog in ("archicad", "autocad", "blender", "revit", "rhino", "sketchup"):
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/%s/CENSUS.jsonl" % prog], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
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
        if len(t.encode("utf-8", "surrogateescape")) > mx:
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
        cands += ["falsee", "offf", "off off", "11", "1x", "xon", "xtrue", "x1", "x0"]  # a word run on, doubled, or with a stray character before or after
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
        # blanks interior stay as typed, the length limit counts the trimmed text, a unit separator (0x1f) is a control character
        cands += ["a  b", "a   b", " a  b ", "a" * mx + " ", " " + "a" * mx, "\t" + "a" * mx + "\t ", "\u00e9" * (mx // 2) + " ", "ctl\037", "\037", "\037x", "x\037", "a=b", " a = b "]
    # blank handling: tab padding on both sides is accepted (switch, choice, colour; the others carry tab cases above), a vertical tab is not a blank
    if kind == "b":
        cands += ["\ttrue\t", "\t0\t", "\t On \t"]
    elif kind == "c":
        cands += ["\t" + w + "\t" for w in par]
    elif kind == "k":
        cands += ["\t#a1B2c3\t", "\t123456\t"]
    sample = default_text(spec) if (default_text(spec) and kind != "t") else "x"
    cands += ["\v" + sample, sample + "\v", "\v" + sample + "\v"]
    # other characters that are not blanks: carriage return, form feed, newline, NUL, a raw 0xA0 byte (not for text, which takes any byte above 0x1F) and a no-break space (two bytes) around a good text
    for pad in ("\r", "\f", "\n", "\0", "\udca0", "\u00a0", "\x7f", "\x1b", "\x1f"):
        if pad == "\udca0" and kind == "t":
            continue
        cands += [pad + sample, sample + pad, pad + sample + pad]
    acc, rej, seen = [], [], set()
    for c in cands:
        if c in seen:
            continue
        seen.add(c)
        r = canon(spec, c)
        (acc.append((c, r)) if r is not None else rej.append(c))
    return acc, rej


def undo_script(spec, acc, rej):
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

    nul_free = [x for x in rej if "\0" not in x]
    r1, r2 = nul_free[0], nul_free[len(nul_free) // 2]

    def refuse(text):
        assert canon(spec, text) is None
        rec("S", text, False)  # a refused text: nothing changes, both lists stay

    def unknown():
        rec("K", v1, False)  # a key that is not declared
        rec("L", v1, False)  # the row's key with a letter more

    def probe():
        """refused texts, a same-value set and unknown keys with entries pending (the value and both depths are pinned after each)"""
        refuse(r1)
        setv(cur)  # accepted, nothing journaled, the redo list stays
        unknown()
        refuse(r2)
        setv(cur)
        refuse(r1)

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
    if v2 is None:
        # two-valued setting: two successive effective changes, then both undone and both redone (pins that Set keeps the earlier entries)
        if cur != d:
            setv(d)
        setv(v1)
        setv(d)
        do_undo()
        do_undo()
        do_redo()
        do_redo()
    # a Set while the cursor stands inside the journal (some entries undone, some not): for every setting, with 1, 2 and 3 entries pending,
    # in front of the change and further in; the values alternate over the default and the non-default values (a two-valued setting alternates
    # between its two), every depth is pinned and the whole journal is walked back and forth afterwards
    pool = [d] + vals[:2]

    def pick(skip):
        i = pool.index(cur)
        return pool[(i + (2 if (skip and len(pool) > 2) else 1)) % len(pool)]

    def to_start():
        while undo:
            do_undo()
        do_undo()  # at the start

    def chain(n):
        for _ in range(n):
            setv(pick(False))

    def walk(n):
        for _ in range(n + 1):
            do_undo()
        for _ in range(n + 1):
            do_redo()
    # A: set Y, set X, undo (cursor 1 of 2, one redo pending), set again, then walk
    to_start()
    chain(2)
    do_undo()
    setv(pick(False))
    do_undo()
    do_undo()
    do_redo()
    do_redo()
    walk(2)
    # B: cursor 2 of 3 (one pending), the new value differs from the undone one where the setting has three values
    to_start()
    chain(3)
    do_undo()
    setv(pick(True))
    walk(3)
    # C: cursor 2 of 4 (two pending)
    to_start()
    chain(4)
    do_undo()
    do_undo()
    setv(pick(True))
    walk(3)
    # E: cursor 1 of 3 (two pending)
    to_start()
    chain(3)
    do_undo()
    do_undo()
    setv(pick(False))
    walk(2)
    # D: cursor 0 of 3 (three pending)
    to_start()
    chain(3)
    do_undo()
    do_undo()
    do_undo()
    setv(pick(True))
    walk(1)
    # F: two changes after a mid-journal set, then undo and redo across the join
    to_start()
    chain(3)
    do_undo()
    setv(pick(False))
    chain(2)
    walk(4)
    # G: refused texts, same-value sets and unknown keys with one, two, three and four entries pending (cursor inside the journal and at its start)
    to_start()
    chain(4)
    do_undo()
    probe()  # one pending
    do_undo()
    probe()  # two pending
    do_undo()
    probe()  # three pending
    do_undo()
    probe()  # four pending, cursor at the start
    walk(4)
    to_start()
    chain(1)
    do_undo()
    probe()  # the only entry pending
    do_redo()
    probe()  # none pending
    walk(1)
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
    key, d = spec[1], default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)  # distinct canonical values only, so a2 differs from a1 whenever the setting has two non-default values
    a1 = vals[0]
    a2 = vals[1] if len(vals) > 1 else d  # one non-default value: the second line restores the default, so first-wins and last-wins differ
    bad_value = rej[0] if rej else None
    cs = []

    def model(text):
        val, bad = d, 0
        for ln in text.split("\n"):
            if ln.endswith("\r"):
                ln = ln[:-1]  # one carriage return at the end of a line is dropped, no more
            ln = ln.strip(" \t")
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
    texts.append("%s=%s\n%s=%s\n" % (key, a1, key, d))  # non-default first, default second: the later default line must win
    # two to five lines that cannot be applied, of every kind (no equals sign, unknown key, refused value), with good lines between them
    bv = None
    for r in rej:
        if "\n" not in r and "\r" not in r and r.strip(" \t") and "\0" not in r:
            bv = r
            break
    assert bv is not None
    k = key
    texts += ["junk\nnosuch.key=1\n", "junk\n%s=%s\nnosuch.key=1\n" % (k, a1), "nosuch.key=1\n%s=%s\n%s=%s\n" % (k, a1, k, bv),
              "junk\n%s=%s\n%s=%s\nnosuch.key=1\n" % (k, a1, k, bv), "%s=%s\njunk\n%s=%s\n%s\n" % (k, bv, k, a1, k),
              "x\n%s=%s\ny\n%s=%s\nz.w=2\n%s=%s\nv" % (k, a1, k, bv, k, a2), "%s=%s\n%s=%s\n" % (k, bv, k, bv), "junk\nmore junk\n", "a.b=1\nc.d=2\n",
              "%s=%s\n\n# note\n%s=%s\n  \n%s=%s\n" % (k, bv, k, a1, k, bv), "%s=%s\n%s=%s\n%s=%s\n%s=%s\n" % (k, bv, k, bv, k, bv, k, a1),
              "q\n%s=%s\nr\ns\nt\n" % (k, a1), "q\n%s=%s\nr\ns\n" % (k, a1), "%s=%s\r\nj\r\n%s=%s\r\n" % (k, a1, k, bv)]
    # a carriage return, form feed, NUL, raw 0xA0 byte or no-break space is not a blank: around a line, a key or a value it makes the line a bad one
    texts += ["\f\n", "\r\r\n", "\0\n", "\udca0\n", "\f# c\n", "\t# c=1\n"]
    for pad in ("\r", "\f", "\0", "\udca0", "\u00a0"):
        texts += ["%s=%s%s\n" % (k, a1, pad), "%s=%s%s\n" % (k, pad, a1), "%s%s=%s\n" % (pad, k, a1), "%s%s=%s\n" % (k, pad, a1), "%s=%s\n%s=%s%s\n" % (k, a1, k, a2, pad)]
    texts.append("%s=%s\r\r\n" % (k, a1))
    # many unusable lines (nine and twelve), with good lines after the fifth, the sixth and the eighth of them: the count is not capped and reading goes on
    texts += ["j1\nj2\nj3\nj4\nj5\n%s=%s\nj6\nj7\nj8\nj9\n" % (k, a1),
              "junk\nnosuch.key=1\n%s=%s\nj3\na.b=c\n%s=%s\nj7\n%s=%s\nq.r=1\nj10\n%s=%s\nj12\nj13\nj14\n" % (k, bv, k, a1, k, bv, k, a2),
              "%s\n" % k * 8 + "%s=%s\n" % (k, a1) + "z\n" * 2,
              "j1\nj2\nj3\nj4\nj5\nj6\nj7\nj8\n%s=%s\nj9\n" % (k, a1)]
    # a second equals sign belongs to the value, a doubled blank inside a value stays, a unit separator in a line is a bad line
    texts += ["%s=a=b\n" % k, "%s=%s=%s\n" % (k, a1, a1), "%s= a  b \n" % k, "%s=a  b\n" % k, "%s=a\037b\n" % k, "%s=%s\n%s=a=b\n" % (k, a1, k), "a=b=c\n%s=%s\n" % (k, a1)]
    seen = set()
    for t in texts:
        if t in seen:
            continue
        seen.add(t)
        v, b = model(t)
        cs.append((t, b, v))
    assert {b for _, b, _ in cs} >= {0, 1, 2, 3, 4, 5} and max(b for _, b, _ in cs) >= 12, (key, sorted({b for _, b, _ in cs}))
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
    st = reg[rid]["statement"]
    assert st.startswith("Dino 8 provides "), st
    return st[len("Dino 8 provides "):].rstrip("."), st[len("Dino 8 provides "):].rstrip(".")


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


def load_count_range():
    n = []
    for sp in SPEC:
        acc, rej = offers(sp)
        n.append(len(load_cases(sp, acc, rej)))
    return min(n), max(n)


def build_rows(reg):
    rows = []
    lo_n, hi_n = load_count_range()
    CL = {
        "c1": "the setting is declared with its kind and default, listed with all the other declared settings in the saved text in key order, and the default is what a new model holds",
        "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value and both lists, undo and redo, stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a model loading that text holds the same value",
        "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry and keeps the redo list, a refused text or an unknown key changes nothing, and a new change after an undo discards the redo list",
    }
    for idx, spec in enumerate(SPEC):
        rid, key = spec[0], spec[1]
        name, does = feature(reg, rid)
        tok = TOKEN.get(rid)
        prog = rid.split("-")[1].lower()
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusSeventyOne" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program": prog, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (prog.upper(), SPLIT0 + idx),
            "statement": "Dino 8 models the exchange feature described as \"%s\" by one typed option, the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusseventyone_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from a set of settings texts (%d to %d per setting, including repeated lines for one key and up to twelve lines that cannot be applied, of every kind), and walked through an undo and redo script" % (key, lo_n, hi_n),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusseventyone.py - do not edit; regenerate with the script.",
         "// Case tables of the census71 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusseventyone_types.h"', "", "namespace fam_censusseventyone {", ""]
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
        script = undo_script(spec, acc, rej)
        lc = load_cases(spec, acc, rej)
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join("{%s, %s}" % (qs(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(qs(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (qs(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusseventyone")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusseventyone.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventyone_data.h through fam_censusseventyone_support.h.",
         '#include "data/fam_censusseventyone_data.h"', '#include "fam_censusseventyone_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusseventyone::"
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
        notes = "P2 census71 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusseventyone_tests.cpp, tables from tools/xo/family_harness/gen_censusseventyone.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventyone_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventyone_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyone_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
