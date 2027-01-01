#!/usr/bin/env python3
"""Oracle generator of the census82 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseightytwo_data.h, dino8-kernel/tests/extra/fam_censuseightytwo_tests.cpp and
tools/xo/family_harness/censuseightytwo_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 1320
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Every key, word list, range and default below is my own definition for this family; none is a value of another program.
SK = "D8-SKETCHUP-CENSUS-"
RH = "D8-RHINO-CENSUS-"
GH = "D8-GH-CENSUS-"
SW = lambda n, k, d: (n, k, "b", d, None)
CH = lambda n, k, d, w: (n, k, "c", d, w)
UNITS = ["inches", "feet", "millimetres", "centimetres", "metres"]
ARROWS = ["none", "open", "filled", "dot", "slash"]
SPEC = [
    CH(SK + "0007", "import.target_kind", "geometry", ["geometry", "image", "cad"]),
    CH(SK + "0008", "export.model_format", "obj", ["obj", "stl", "gltf", "dae", "ifc"]),
    CH(SK + "0009", "export.graphic_kind", "image", ["image", "vector"]),
    CH(SK + "0010", "export.slice_format", "dxf", ["dxf", "dwg"]),
    CH(SK + "0011", "export.animation_output", "video", ["video", "image_sequence"]),
    SW(SK + "0019", "terrain.visible", True),
    SW(SK + "0054", "window.dialogs_hidden", False),
    SW(SK + "0066", "start.welcome_visible", True),
    CH(SK + "0090", "toolbar.placement", "docked", ["docked", "floating"]),
    (SK + "0168", "photo_grid.colour", "k", "#FF0000", None),
    (SK + "0211", "import.classification_file", "t", "", (260, True)),
    CH(SK + "0338", "template.simple_units", "inches", UNITS),
    CH(SK + "0344", "template.engineering_units", "feet", UNITS),
    (SK + "0473", "export.usdz_metres_per_unit", "r", 1.0, (0.0, 1000.0, True)),
    (SK + "0474", "import.dem_vertical_scale", "r", 1.0, (0.0, 1000.0, True)),
    (SK + "0475", "import.ddf_sample_step", "i", 1, (1, 1000)),
    SW(SK + "0478", "export.jpg_progressive", False),
    SW(SK + "0479", "export.png_transparent", False),
    CH(SK + "0480", "export.tif_compression", "lzw", ["none", "lzw", "packbits"]),
    SW(SK + "0482", "import.tga_flip_vertical", False),
    SW(SK + "0483", "import.psd_flatten_layers", True),
    (SK + "0489", "export.mp4_frame_rate", "i", 30, (1, 120)),
    (SK + "0490", "export.webm_bitrate_kbps", "i", 5000, (100, 100000)),
    (SK + "0491", "export.avi_frame_rate", "i", 25, (1, 120)),
    (SK + "0492", "export.mov_frame_rate", "i", 24, (1, 120)),
    (SK + "0503", "export.hidden_line_profile_weight", "r", 1.0, (0.0, 20.0, False)),
    CH(SK + "0545", "layout.paper_orientation", "landscape", ["portrait", "landscape"]),
    (SK + "0549", "layout.grid_major_spacing", "r", 1.0, (0.0, 1000000.0, True)),
    CH(SK + "0552", "layout.document_units", "inches", UNITS),
    (SK + "0563", "layout.image_editor_path", "t", "", (260, True)),
    SW(SK + "0566", "layout.show_start_window", True),
    CH(SK + "0585", "shape.start_arrow", "none", ARROWS),
    CH(SK + "0586", "shape.end_arrow", "none", ARROWS),
    CH(SK + "0593", "dimension.unit_format", "decimal", ["decimal", "fractional", "architectural", "engineering"]),
    CH(SK + "0596", "dimension.end_style", "filled", ARROWS),
    CH(SK + "0597", "dimension.text_position", "centred", ["above", "centred", "outside"]),
    (SK + "0602", "export.pdf_page_range", "t", "all", (128, False)),
    (SK + "0611", "text.colour", "k", "#000000", None),
    SW(SK + "0614", "text.superscript", False),
    SW(SK + "0615", "text.subscript", False),
    (SK + "0617", "shape.arrow_scale", "r", 4.0, (0.0, 100.0, True)),
    (SK + "0629", "print.tile_range", "t", "all", (128, True)),
    CH(RH + "0330", "file.bmp_bit_depth", "24", ["8", "24", "32"]),
    (RH + "0341", "file.jpg_quality", "i", 90, (1, 100)),
    (RH + "0349", "file.png_compression", "i", 6, (0, 9)),
    CH(RH + "0358", "file.tif_compression", "lzw", ["none", "lzw", "packbits"]),
    SW(RH + "0357", "file.tga_rle", False),
    CH(RH + "0347", "file.pdf_page_size", "a4", ["a4", "a3", "letter", "legal"]),
    (RH + "0334", "file.emf_line_scale", "r", 1.0, (0.25, 100.0, False)),
    SW(RH + "0342", "file.kmz_compress", True),
    CH(RH + "0343", "file.kml_altitude_mode", "clamp_to_ground", ["clamp_to_ground", "relative_to_ground", "absolute"]),
    CH(RH + "0354", "file.step_schema", "ap214", ["ap203", "ap214", "ap242"]),
    SW(RH + "0336", "file.fbx_binary", True),
    (RH + "0363", "file.e57_decimal_places", "i", 6, (0, 9)),
    (RH + "0325", "file.model_save_version", "i", 8, (2, 8)),
    (RH + "0326", "file.backup_copies", "i", 1, (1, 99)),
    (RH + "0353", "file.slc_layer_thickness", "r", 0.5, (0.0, 1000.0, True)),
    (GH + "0057", "export.hires_width_px", "i", 4096, (16, 32768)),
    CH(GH + "0056", "file.save_format", "gh", ["gh", "ghx"]),
    (GH + "0061", "files.settings_folder", "t", "", (260, True)),
]
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {}


PROG = {"SKETCHUP": "sketchup", "RHINO": "rhino", "GH": "grasshopper"}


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
    for prog in ("sketchup", "rhino", "grasshopper"):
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
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " ",
                "a=b", "k=v=w", "#hash", "=lead", "trail=", "x=#y", " # spaced hash", "=", "a==b"]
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
    # a deep chain: eight changes that alternate over the default and the distinct accepted values, then undo all, redo all, undo all again
    pool = [d] + vals
    for i in range(8):
        nxt = [p for p in pool if p != cur]
        setv(nxt[i % len(nxt)])
    for _ in range(8):
        do_undo()
    for _ in range(8):
        do_redo()
    for _ in range(8):
        do_undo()
    do_undo()  # past the start after the long walk
    for _ in range(8):
        do_redo()
    do_redo()  # past the end after the long walk
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
    key, d = spec[1], default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)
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
    # the later of two lines for one key wins, whichever of the two is the default or the other value
    texts.append("%s=%s\n%s=%s\n" % (key, a1, key, d))
    texts.append("%s=%s\n%s=%s\n" % (key, d, key, a1))
    if a2 != a1:
        texts.append("%s=%s\n%s=%s\n" % (key, a2, key, a1))
    texts.append("%s=%s\n%s=%s\n%s=%s\n" % (key, a1, key, a2, key, d))
    # values that hold an equals sign or start with a hash: the line is split at the first equals sign and only a line that starts with a hash is a comment
    for v in vals:
        if "=" in v or v.startswith("#"):
            texts.append("%s=%s\n" % (key, v))
            texts.append("  %s = %s  \r\n" % (key, v))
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


def feature(reg, suffix):
    """(name of the thing the row names, what the row says it does) from the three phrasings of the Register rows"""
    st = reg[suffix]["statement"]
    assert st.startswith("Dino 8 provides ") and st.endswith("."), st
    body = st[len("Dino 8 provides "):-1]
    m = re.fullmatch(r"support for the (.+?) file format that does the following: (.+)", body)
    if m:
        return m.group(1) + " file format option", m.group(2)
    m = re.fullmatch(r"(.+?) \(([^()]*(?:\([^()]*\))?[^()]*)\) that does this: (.+)", body)
    if m:
        name, kind = m.group(1), m.group(2).split(",")[0]
        name = name.rstrip(".")
        return (name if kind == "setting" else name + " option"), m.group(3)
    m = re.fullmatch(r"(.+?) \(([^()]*)\): (.+)", body)
    assert m, st
    return m.group(1) + " option", m.group(3)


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
        test = "FamCensusEightyTwo" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": suffix, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%d" % (suffix.split("-")[1], SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censuseightytwo_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from a table of settings texts covering blank, comment, duplicate-key, unknown-key and refused-value lines, and walked through an undo and redo script" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censuseightytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census82 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censuseightytwo_types.h"', "", "namespace fam_censuseightytwo {", ""]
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
    D.append("}  // namespace fam_censuseightytwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censuseightytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censuseightytwo_data.h through fam_censuseightytwo_support.h.",
         '#include "data/fam_censuseightytwo_data.h"', '#include "fam_censuseightytwo_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censuseightytwo::"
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
        notes = "P2 census82 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censuseightytwo_tests.cpp, tables from tools/xo/family_harness/gen_censuseightytwo.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": PROG[r["id"].split("-")[1]], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightytwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightytwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseightytwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
