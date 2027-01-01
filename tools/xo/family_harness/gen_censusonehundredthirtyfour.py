#!/usr/bin/env python3
"""Oracle generator of the census134 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthirtyfour_data.h, dino8-kernel/tests/extra/fam_censusonehundredthirtyfour_tests.cpp and
tools/xo/family_harness/censusonehundredthirtyfour_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 4830
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-RHINO-CENSUS-0264', 'instance_object.nesting_depth_limit', 'i', 8, (1, 64), 'Instance Object Nesting Depth Limit', 'a block instance in the document whose nested instances are followed to a largest depth'),
    ('D8-RHINO-CENSUS-0273', 'object_table.undelete_history', 'i', 20, (0, 1000), 'Object Table Undelete History', 'the table of document objects that keeps a count of deleted objects available for restoring'),
    ('D8-RHINO-CENSUS-0275', 'material_table.default_transparency', 'r', 0, (0, 1, False), 'Material Table Default Transparency', 'the table of document materials giving a new material a transparency fraction'),
    ('D8-RHINO-CENSUS-0276', 'block_table.name_max_length', 'i', 64, (1, 255), 'Block Table Name Maximum Length', 'the table of block definitions that limits the length of a block name'),
    ('D8-RHINO-CENSUS-0277', 'view_table.default_projection', 'c', 'perspective', ['parallel', 'perspective', 'two_point'], 'View Table Default Projection', 'the table of document views giving a new view a projection kind'),
    ('D8-RHINO-CENSUS-0278', 'named_view_table.name_prefix', 't', 'View', (32, False), 'Named View Table Name Prefix', 'the table of saved views that starts the name of a new saved view with a prefix'),
    ('D8-RHINO-CENSUS-0279', 'named_cplane_table.grid_spacing', 'r', 1, (0, 1000000, True), 'Named Construction Plane Table Grid Spacing', 'the table of saved construction planes that stores a grid spacing with each plane'),
    ('D8-RHINO-CENSUS-0280', 'linetype_table.pattern_scale', 'r', 1, (0, 1000, True), 'Linetype Table Pattern Scale', 'the table of line styles whose dash patterns are scaled by a factor'),
    ('D8-RHINO-CENSUS-0281', 'hatch_pattern_table.default_angle_degrees', 'r', 0, (-360, 360, False), 'Hatch Pattern Table Default Angle', 'the table of hatch patterns that starts a new hatch at an angle'),
    ('D8-RHINO-CENSUS-0282', 'dim_style_table.arrow_size', 'r', 1, (0, 1000, True), 'Dimension Style Table Arrow Size', 'the table of dimension styles that gives the arrow heads a size'),
    ('D8-RHINO-CENSUS-0283', 'group_table.name_prefix', 't', 'Group', (32, False), 'Group Table Name Prefix', 'the table of object groups that starts the name of a new group with a prefix'),
    ('D8-RHINO-CENSUS-0284', 'font_table.default_size', 'i', 12, (1, 1000), 'Font Table Default Size', 'the table of fonts that gives a new text a point size'),
    ('D8-RHINO-CENSUS-0285', 'bitmap_table.max_dimension', 'i', 4096, (16, 65536), 'Bitmap Table Maximum Dimension', 'the table of bitmaps that accepts a picture up to a largest width or height in pixels'),
    ('D8-RHINO-CENSUS-0286', 'string_table.max_value_length', 'i', 4096, (1, 1000000), 'String Table Maximum Value Length', 'the table of key and value strings that limits the length of a stored value'),
    ('D8-RHINO-CENSUS-0287', 'texture_mapping_table.default_kind', 'c', 'planar', ['planar', 'box', 'sphere', 'cylinder'], 'Texture Mapping Table Default Kind', 'the table of texture mappings giving a new mapping a shape'),
    ('D8-RHINO-CENSUS-0288', 'light_table.default_colour', 'k', '#FFFFFF', None, 'Light Table Default Colour', 'the table of lights giving a new light a colour'),
    ('D8-RHINO-CENSUS-0290', 'rhino_get.prompt_text', 't', 'Select', (80, False), 'Input Helper Prompt Text', 'static input helper functions that show a prompt line to the person'),
    ('D8-RHINO-CENSUS-0291', 'get_object.sub_object_selection', 'b', False, None, 'Get Object Sub Object Selection', 'a prompt that selects objects and may also offer the parts of an object'),
    ('D8-RHINO-CENSUS-0295', 'get_option.display_style', 'c', 'inline', ['inline', 'dialog', 'menu'], 'Get Option Display Style', 'a prompt that offers a list of options shown in a chosen style'),
    ('D8-RHINO-CENSUS-0297', 'option_toggle.initial_state', 'b', False, None, 'Option Toggle Initial State', 'a toggle option that starts on or off'),
    ('D8-RHINO-CENSUS-0298', 'option_double.default_value', 'r', 0, (-1000000, 1000000, False), 'Option Double Default Value', 'a numeric option that starts with a value'),
    ('D8-RHINO-CENSUS-0301', 'display_pipeline.frame_rate_limit', 'i', 60, (1, 240), 'Display Pipeline Frame Rate Limit', 'the drawing pipeline of a viewport that draws at most a count of frames each second'),
    ('D8-RHINO-CENSUS-0302', 'display_conduit.draw_overlay', 'b', True, None, 'Display Conduit Draw Overlay', 'a conduit that adds custom graphics to a viewport, drawn over the scene or not'),
    ('D8-RHINO-CENSUS-0303', 'display_material.transparency', 'r', 0, (0, 1, False), 'Display Material Transparency', 'a material used for display with a transparency fraction'),
    ('D8-RHINO-CENSUS-0304', 'display_bitmap.max_texture_size', 'i', 2048, (64, 16384), 'Display Bitmap Maximum Texture Size', 'a bitmap for drawing that is cut to a largest side length in pixels'),
    ('D8-RHINO-CENSUS-0305', 'display_mode_description.name', 't', 'Shaded', (48, False), 'Display Mode Description Name', 'the definition of a display mode carrying a name'),
    ('D8-RHINO-CENSUS-0306', 'display_attributes.line_width', 'r', 1, (0, 100, True), 'Display Attributes Line Width', 'the attributes of a display mode holding a line width'),
    ('D8-RHINO-CENSUS-0308', 'render_material.roughness', 'r', 0.5, (0, 1, False), 'Render Material Roughness', 'a render material with a roughness fraction'),
    ('D8-RHINO-CENSUS-0309', 'render_environment.background_colour', 'k', '#C8D8F0', None, 'Render Environment Background Colour', 'a render environment with a background colour'),
    ('D8-RHINO-CENSUS-0310', 'render_texture.repeat_count', 'i', 1, (1, 1000), 'Render Texture Repeat Count', 'a render texture that repeats a count of times across a surface'),
    ('D8-RHINO-CENSUS-0311', 'render_plugin.quality', 'c', 'normal', ['draft', 'normal', 'high'], 'Render Plug-in Quality', 'a renderer plug-in that renders at a chosen quality level'),
    ('D8-RHINO-CENSUS-0312', 'render_pipeline.sample_count', 'i', 16, (1, 65536), 'Render Pipeline Sample Count', 'a render run that takes a count of samples for each pixel'),
    ('D8-RHINO-CENSUS-0313', 'file_import_plugin.unit_scale', 'r', 1, (0, 1000000, True), 'File Import Plug-in Unit Scale', 'a file import plug-in that scales what it reads by a factor'),
    ('D8-RHINO-CENSUS-0314', 'file_export_plugin.precision_digits', 'i', 6, (1, 17), 'File Export Plug-in Precision Digits', 'a file export plug-in that writes numbers with a count of digits'),
    ('D8-RHINO-CENSUS-0315', 'digitizer_plugin.sample_rate', 'i', 60, (1, 1000), 'Digitizer Plug-in Sample Rate', 'a digitizer plug-in that reads positions a count of times each second'),
    ('D8-RHINO-CENSUS-0316', 'utility_plugin.load_mode', 'c', 'on_demand', ['at_start', 'on_demand', 'disabled'], 'Utility Plug-in Load Mode', 'a utility plug-in that loads at start, when asked, or never'),
    ('D8-RHINO-CENSUS-0317', 'plug_in_info.version_text', 't', '1.0', (32, False), 'Plug-in Info Version Text', 'the description of an installed plug-in carrying a version text'),
    ('D8-RHINO-CENSUS-0318', 'file3dm.chunk_size_kilobytes', 'i', 64, (1, 65536), 'Model File Chunk Size', 'a class that reads and writes model files in chunks of a size in kilobytes'),
    ('D8-RHINO-CENSUS-0319', 'file3dm_object.name', 't', '', (64, True), 'Model File Object Name', 'an object record inside a model file that may carry a name'),
    ('D8-RHINO-CENSUS-0320', 'file3dm_write_options.compress', 'b', True, None, 'Model File Write Options Compress', 'options for writing a model file that pack the content or not'),
    ('D8-RHINO-CENSUS-0321', 'file_read_options.import_units', 'c', 'millimetres', ['millimetres', 'centimetres', 'metres', 'inches', 'feet'], 'File Read Options Import Units', 'options for reading a file that take its numbers in a chosen length unit'),
    ('D8-RHINO-CENSUS-0322', 'file_write_options.selected_only', 'b', False, None, 'File Write Options Selected Only', 'options for writing a file that write only the selected objects or all'),
    ('D8-RHINO-CENSUS-0323', 'python_script.timeout_seconds', 'r', 30, (0, 3600, True), 'Script Host Timeout', 'a scripting host that stops a script after a number of seconds'),
    ('D8-RHINO-CENSUS-0324', 'host_utils.log_level', 'c', 'warning', ['error', 'warning', 'info', 'debug'], 'Host Helper Log Level', 'runtime host helpers that write log lines of a chosen level and above'),
    ('D8-RHINO-CENSUS-0584', 'layer_name.default_text', 't', 'Layer', (64, False), 'Layer Default Name', 'the text that names a layer, offered for a new layer'),
]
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


def sq(s):
    """a C++ std::string expression for s (explicit length when it holds a NUL byte)"""
    b = s.encode("utf-8")
    return "std::string(%s, %d)" % (q(s), len(b)) if b"\x00" in b else q(s)


def load_register():
    """the Register rows at the base revision: {id: (row, directory name under parity/register)}"""
    out = {}
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "-r", "--name-only", BASE_REF, "parity/register"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
    for n in names:
        if not n.endswith(".jsonl"):
            continue
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":" + n], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                out[r["id"]] = (r, n.split("/")[2])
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
        for v in (lo, hi, mid, lo + 0.001 * span, hi - 0.001 * span, lo - 0.001 * span, hi + 0.001 * span, lo - 1e-9 * span, hi + 1e-9 * span, lo + 1e-9 * span, hi - 1e-9 * span, lo - 1e-3, lo - 1e-6, hi + 1e-3, hi + 1e-6):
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
        # one and a few units in the last place around both bounds: the bound comparison is exact double precision, not a tolerance
        for b in (lo, hi):
            up, dn = b, b
            for _ in range(4):
                up, dn = math.nextafter(up, math.inf), math.nextafter(dn, -math.inf)
                cands += [repr(up), repr(dn)]
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#12345678", "12345678", "#1f1f1f1", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
    elif kind == "t":
        mx, empty = par
        # texts with an equals sign and with a leading hash come first: the first accepted text that differs from the default is the alternative
        # value of the save and reload and the undo scripts, so a saved line "key=a=b" must come back whole and "key=#h" must not read as a comment
        cands = ["a=b", "x=", "=x", "#h", "x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
    base = next((c for c in cands if canon(spec, c) not in (None, "")), None) or "x"
    for pad in ("\r", "\x0c", "\x0b", "\n", "\x00", "\xa0", "\x1f"):
        cands += [pad + base, base + pad, pad + base + pad]
    if kind == "t":
        cands += ["a\x1fb", "a\x20b", "a\x7fb", "a\x00b", "a\x80b", "\x1f", "a\x1f"]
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
    alt = v2 if v2 else d
    do_undo()  # nothing to undo yet
    do_redo()  # nothing to redo
    setv(v1)
    setv(v1)  # same value again: accepted, no journal entry
    setv(alt)
    setv(v1)
    setv(alt)  # four journal entries for every setting, two-valued ones included
    do_undo()
    do_undo()
    do_undo()  # cursor 1 of 4: three redo entries pending
    assert len(undo) == 1 and len(redo) == 3
    setv(alt)  # a new change in the middle of the list discards the three pending redo entries
    assert len(undo) == 2 and len(redo) == 0
    do_undo()
    do_undo()
    do_undo()  # past the start
    do_redo()
    do_redo()
    do_redo()  # past the end
    do_undo()
    do_redo()
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
    key, d = spec[1], default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)
    a1 = vals[0]
    a2 = vals[1] if len(vals) > 1 else a1  # distinct canonical values wherever the kind has two non-default values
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
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1),
             "%s=%s\n%s=%s\n" % (key, a1, key, d)]  # alternative value then the default: the later line, the default, must win
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[2] != "t" else "a\001"))
    bv = next((x for x in rej if "\n" not in x and "\r" not in x), "zz" if spec[2] != "t" else "a\001")
    mixed3 = "junk\nnosuch.key=1\n%s=%s\n%s=%s\n" % (key, bv, key, a1)  # no equals sign, unknown key, refused value, then a good line
    mixed5 = "=x\nnoequals\nnosuch.key=1\n%s=%s\n%s=%s\n%s=%s\n" % (key, bv, key, a1, key, bv)  # five lines it cannot apply, one good line between
    texts += [mixed3, mixed5]
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    assert cs[-2][1] == 3 and cs[-2][2] == a1 and cs[-1][1] == 5 and cs[-1][2] == a1
    if spec[2] == "t":
        # values that carry an equals sign or start with a hash: only the first equals sign of a line splits key from value
        for t in ["%s=a=b\n" % key, "%s==x\n" % key, "%s=x=\n" % key, "%s=#h\n" % key, "  %s = a=b = c  \n" % key, "a=b\n%s=#h\n" % key]:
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
        return "a decimal number %s %s up to %s (bounds compared to double precision), default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)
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
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value, the undo list and the redo list (also while redo entries are pending, which a later redo still applies) stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a model loading that text holds the same value",
        "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
    }
    for idx, spec in enumerate(SPEC):
        rid, key = spec[0], spec[1]
        name, does = spec[5], spec[6]
        par, pdir = reg[rid]
        assert par["status"] == "open" and all(a["test_id"].startswith(("T-", "acc.")) for a in par["acceptance"]), rid
        code = rid.split("-")[1]
        tok = TOKEN.get(rid)
        assert tok is None or tok in spec[4], rid
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusOneHundredThirtyFour" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredthirtyfour_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyfour.py - do not edit; regenerate with the script.",
         "// Case tables of the census134 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredthirtyfour_types.h"', "", "namespace fam_censusonehundredthirtyfour {", ""]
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
        assert len(lc) == (28 if spec[2] == 't' else 22), (r["id"], len(lc))  # the corpus text says so
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join(q(w) for w in (spec[4] if spec[2] == "c" else [])) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(sq(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredthirtyfour")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyfour.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredthirtyfour_data.h through fam_censusonehundredthirtyfour_support.h.",
         '#include "data/fam_censusonehundredthirtyfour_data.h"', '#include "fam_censusonehundredthirtyfour_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredthirtyfour::"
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
        notes = "P2 census134 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredthirtyfour_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthirtyfour.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthirtyfour_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthirtyfour_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredthirtyfour_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
