#!/usr/bin/env python3
"""Oracle generator of the census66 family: typed document and tool settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtysix_data.h, dino8-kernel/tests/extra/fam_censussixtysix_tests.cpp and
tools/xo/family_harness/censussixtysix_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 2900
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
SK = "D8-SKETCHUP-CENSUS-"
YN = ["visible", "dimmed", "hidden"]
SPEC = [
    (SK + "0031", "view.edges", "b", True, None),
    (SK + "0032", "view.back_edges", "b", False, None),
    (SK + "0033", "view.monochrome", "b", False, None),
    (SK + "0034", "context.rest_of_model", "c", "visible", YN),
    (SK + "0035", "context.similar_instances", "c", "visible", YN),
    (SK + "0050", "view.photo_overlay", "b", True, None),
    (SK + "0137", "texture.projected", "b", False, None),
    (SK + "0144", "dimension.text_align", "c", "screen", ["screen", "line"]),
    (SK + "0145", "dimension.text_align", "c", "screen", ["screen", "line"]),
    (SK + "0146", "dimension.highlight_unanchored", "b", False, None),
    (SK + "0150", "dimension.text_position", "c", "above", ["above", "centered", "outside"]),
    (SK + "0151", "leader.anchor", "c", "pushpin", ["pushpin", "view_based"]),
    (SK + "0152", "leader.anchor", "c", "pushpin", ["pushpin", "view_based"]),
    (SK + "0155", "text3d.height", "r", 1.0, (0.0, 1000000.0, True)),
    (SK + "0156", "text3d.extruded", "b", False, None),
    (SK + "0157", "text3d.filled", "b", True, None),
    (SK + "0158", "text3d.align", "c", "left", ["left", "center", "right"]),
    (SK + "0164", "section.plane_symbol", "t", "", (8, True)),
    (SK + "0169", "photo.opacity", "r", 0.5, (0.0, 1.0, False)),
    (SK + "0111", "draw.click_drag_release", "b", False, None),
    (SK + "0112", "draw.continue_line", "b", False, None),
    (SK + "0626", "print.fit_to_page", "b", True, None),
    (SK + "0627", "print.use_model_extents", "b", False, None),
    (SK + "0628", "print.scale", "r", 1.0, (0.0, 1000000.0, True)),
    (SK + "0630", "print.high_accuracy_lines", "b", False, None),
    (SK + "0631", "print.quality", "c", "normal", ["draft", "normal", "high"]),
    (SK + "0632", "print.paper_size", "c", "a4", ["a4", "a3", "letter", "legal", "tabloid"]),
    (SK + "0633", "print.orientation", "c", "portrait", ["portrait", "landscape"]),
    (SK + "0634", "animation.width", "i", 1280, (16, 8192)),
    (SK + "0635", "animation.loop_to_start", "b", False, None),
    (SK + "0636", "animation.smooth_frames", "b", True, None),
    (SK + "0637", "animation.ask_each_time", "b", True, None),
    (SK + "0534", "layout.show_grid", "b", False, None),
    (SK + "0535", "layout.snap_to_grid", "b", True, None),
    (SK + "0536", "layout.show_margins", "b", True, None),
    (SK + "0576", "viewport.keep_scale", "b", True, None),
    (SK + "0577", "viewport.resolution", "c", "medium", ["draft", "low", "medium", "high", "custom"]),
    (SK + "0581", "viewport.fog", "b", False, None),
    (SK + "0583", "shape.fill_color", "k", "#FFFFFF", None),
    (SK + "0584", "shape.stroke_color", "k", "#000000", None),
    (SK + "0587", "text.font", "t", "Sans", (64, False)),
    (SK + "0588", "text.size", "r", 12.0, (0.0, 1000.0, True)),
    (SK + "0589", "text.bold", "b", False, None),
    (SK + "0590", "text.italic", "b", False, None),
    (SK + "0591", "text.underline", "b", False, None),
    (SK + "0592", "text.alignment", "c", "left", ["left", "center", "right"]),
    (SK + "0594", "layout.dimension_digits", "i", 2, (0, 8)),
    (SK + "0595", "layout.dimension_offset", "r", 0.25, (0.0, 1000.0, False)),
    (SK + "0612", "text.line_spacing", "r", 1.0, (0.1, 10.0, False)),
    (SK + "0616", "shape.dash_scale", "r", 1.0, (0.0, 100.0, True)),
    (SK + "0618", "shape.arrow_size", "r", 1.0, (0.0, 100.0, True)),
    (SK + "0619", "shape.opacity", "r", 100.0, (0.0, 100.0, False)),
    (SK + "0605", "export.cad_version", "c", "2018", ["2000", "2004", "2010", "2018"]),
    (SK + "0606", "export.cad_units", "c", "millimeters", ["inches", "feet", "millimeters", "centimeters", "meters"]),
    (SK + "0608", "layer.shared", "b", False, None),
    (SK + "0609", "layer.visible", "b", True, None),
    (SK + "0610", "layer.locked", "b", False, None),
    ("D8-GH-CENSUS-0089", "parameter.unitize", "b", False, None),
    ("D8-GH-CENSUS-0088", "object.display_name", "t", "Component", (64, False)),
]
PROG = {"GH": "grasshopper", "SKETCHUP": "sketchup"}
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {SK + "0144": "screen", SK + "0145": "line", SK + "0151": "pushpin", SK + "0152": "view_based"}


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
    st = reg[rid]["statement"]
    m = re.match(r"Dino 8 provides (.*?) \((.*?)\)(?: that does this)?: (.*?)\.?$", st)
    assert m, st
    return m.group(1), m.group(3)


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
        rid0, key = spec[0], spec[1]
        n_load = len(load_cases(spec, *offers(spec)))
        name, does = feature(reg, rid0)
        tok = TOKEN.get(rid0)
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
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusSixtySix" + camel(key) + (camel(tok) if tok else "")
        op = "the document setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid0, "program": PROG[rid0.split("-")[1]], "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%d" % (rid0.split("-")[1], SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the document setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change.%s" % (name, does, key, type_text(spec), (" The word %s is one of its declared words and stands for this row." % tok) if tok else ""),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censussixtysix_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, and walked through an undo and redo script" % (key, n_load),
        })
    return rows


def tolerance(spec):
    kind = spec[2]
    head = "canonical text and refusal of every offered text compared exactly"
    if kind == "b":
        tail = "the six accepted words are offered in several letter cases and with blanks, and near misses of each word (one character added, removed or doubled, other digits, empty) are offered and refused"
    elif kind == "c":
        tail = "each declared word is offered in several letter cases and with blanks, and near misses of each word (one character added, removed, doubled or prefixed, empty, a number) are offered and refused"
    elif kind == "k":
        tail = "six hexadecimal digits with and without a leading # in both letter cases are accepted and kept as #RRGGBB in capitals, and texts with five or seven digits, a non-hexadecimal character, a doubled # or a different notation are refused"
    elif kind == "t":
        tail = "texts with blanks around them are trimmed, texts of exactly the longest allowed length in bytes (also with multi-byte characters) are accepted and one byte more is refused, control characters (tab, newline, escape, delete) inside are refused, and the empty and blank-only texts are accepted or refused as declared"
    elif kind == "i":
        tail = "both bounds and the values just inside and just outside them are offered (also with a sign, leading zeros and blanks), and fractions, exponents, empty, sign-only and overlong digit strings are offered and refused"
    elif kind == "r":
        tail = "both bounds, values a thousandth of the span inside and outside each bound and a billionth of the span outside them are offered, the canonical text is the number printed with ten significant digits (so offers with more digits lose the rest), an excluded lower bound itself is refused, and text that is not a finite decimal number is refused"
    else:
        raise ValueError(kind)
    return {"class": "EXACT", "threshold": "%s; %s" % (head, tail)}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censussixtysix.py - do not edit; regenerate with the script.",
         "// Case tables of the census66 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censussixtysix_types.h"', "", "namespace fam_censussixtysix {", ""]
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
    D.append("}  // namespace fam_censussixtysix")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censussixtysix_data.h through fam_censussixtysix_support.h.",
         '#include "data/fam_censussixtysix_data.h"', '#include "fam_censussixtysix_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censussixtysix::"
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
        notes = "P2 census66 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtysix_tests.cpp, tables from tools/xo/family_harness/gen_censussixtysix.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r["spec"]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtysix_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtysix_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtysix_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
