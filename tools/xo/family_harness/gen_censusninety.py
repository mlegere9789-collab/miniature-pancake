#!/usr/bin/env python3
"""Oracle generator of the census90 family: typed render quality settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusninety_data.h, dino8-kernel/tests/extra/fam_censusninety_tests.cpp and
tools/xo/family_harness/censusninety_rows.json. `--check` fails when a committed output differs.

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
P = "D8-BLENDER-CENSUS-"
SPLIT0 = 4440
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
SPEC = [
    ("0737", "render.perf.build_mode", "c", "balanced", ["fast_build", "balanced", "fast_trace"]),
    ("0754", "render.bake.pass_filter", "c", "combined", ["combined", "direct", "indirect", "color"]),
    ("0755", "render.bake.multires_kind", "c", "normals", ["displacement", "normals"]),
    ("0882", "render.layer.world_override", "b", False, None),
    ("0974", "render.object.visibility_holdout", "b", False, None),
    ("2126", "render.stills.current_frame_only", "b", False, None),
    ("2127", "render.slots.count", "i", 8, (1, 32)),
    ("2128", "render.result.window_mode", "c", "image_editor", ["new_window", "full_screen", "image_editor"]),
    ("2130", "render.border.enabled", "b", False, None),
    ("2133", "render.stamp.metadata", "b", False, None),
    ("2136", "render.shadow_catcher", "b", False, None),
    ("2137", "render.holdout", "b", False, None),
    ("2138", "render.indirect_only", "b", False, None),
    ("2140", "render.denoise.passes", "b", False, None),
    ("2141", "render.fast_gi", "b", False, None),
    ("2142", "render.sampling.adaptive", "b", True, None),
    ("2143", "render.time_limit_seconds", "r", 0.0, (0.0, 86400.0, False)),
    ("2144", "render.persistent_data", "b", False, None),
    ("2155", "render.subsurface.method", "c", "random_walk", ["random_walk", "burley"]),
    ("2156", "render.hair.model", "c", "chiang", ["chiang", "huang"]),
    ("2157", "render.displacement.method", "c", "bump", ["bump", "displacement", "both"]),
    ("2158", "render.shadow_terminator.offset", "r", 0.0, (0.0, 1.0, False)),
    ("2159", "render.hair.shape", "c", "ribbon", ["ribbon", "thick"]),
    ("2160", "render.volume.sampling", "c", "distance", ["distance", "equiangular", "multiple"]),
    ("2161", "render.light_portal", "b", False, None),
    ("2163", "render.denoise.data", "b", False, None),
    ("2164", "render.texture_cache", "b", False, None),
    ("2165", "render.adaptive_subdivision", "b", False, None),
    ("2166", "render.dicing.rate", "r", 1.0, (0.1, 1000.0, False)),
    ("2167", "render.motion_blur.camera", "b", False, None),
    ("2168", "render.motion_blur.object", "b", False, None),
    ("2169", "render.motion_blur.deformation", "b", False, None),
    ("2176", "render.eevee.screen_space_tracing", "b", False, None),
    ("2177", "render.eevee.horizon_scan", "b", False, None),
    ("2178", "render.eevee.volumetrics", "b", False, None),
    ("2181", "render.eevee.subsurface", "b", True, None),
    ("2182", "render.eevee.transparency_mode", "c", "hashed", ["blend", "hashed", "clip"]),
    ("2183", "render.eevee.displacement_mode", "c", "bump", ["bump", "displacement", "both"]),
    ("2184", "render.eevee.shadow_method", "c", "map", ["map", "ray_traced"]),
    ("2185", "render.eevee.film_filter_width", "r", 1.5, (0.0, 10.0, False)),
    ("2186", "render.eevee.overscan_percent", "r", 0.0, (0.0, 50.0, False)),
    ("2187", "render.eevee.legacy_bloom", "b", False, None),
    ("2188", "render.eevee.legacy_contact_shadows", "b", False, None),
    ("2189", "render.eevee.legacy_soft_shadows", "b", False, None),
    ("2190", "render.eevee.legacy_indirect_lighting", "b", False, None),
    ("2191", "render.eevee.legacy_reflections", "b", False, None),
    ("1393", "render.output.image_format", "c", "png", ["png", "jpeg", "tiff", "exr", "bmp"]),
    ("1424", "render.output.stereo_format", "c", "side_by_side", ["side_by_side", "top_bottom", "interlace", "anaglyph"]),
    ("2062", "render.metadata_display", "b", False, None),
    ("2162", "render.bake.type", "c", "combined", ["combined", "ao", "shadow", "normal", "uv", "roughness", "emit"]),
    ("2170", "render.lightgroups.count", "i", 0, (0, 32)),
    ("2171", "render.debug_passes", "b", False, None),
    ("2131", "render.passes.lighting_components", "b", False, None),
    ("2132", "render.multiview", "b", False, None),
    ("2134", "render.freestyle_lines", "b", False, None),
    ("2135", "render.line_art", "b", False, None),
    ("2139", "render.light_linking", "b", False, None),
    ("2147", "render.engine", "c", "cycles", ["cycles", "eevee", "workbench"]),
    ("2148", "render.engine", "c", "cycles", ["cycles", "eevee", "workbench"]),
    ("2149", "render.engine", "c", "cycles", ["cycles", "eevee", "workbench"]),
]
TOKEN = {"2147": "cycles", "2148": "eevee", "2149": "workbench"}
EFFECT = {"2143": "time", "2186": "pad"}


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
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/blender/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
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
        # foreign words: generic ones and the words of every other choice row (a word list that grew by one of them must be caught)
        cands += ["auto", "none", "default"] + [w for s2 in SPEC if s2[2] == "c" for w in s2[4] if w not in par]
    elif kind == "i":
        lo, hi = par
        mid = (lo + hi) // 2
        for v in (lo, hi, mid, lo + 1, hi - 1):
            cands += [str(v)]
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
                  "+", "-", " ", "5-", "٣", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
        # a stray last character after digits (its value as a digit would land the sum inside a small range if the digit check skipped it)
        for p in (1, 2, 3, 4, 5, 6, 9):
            for ch in (".", "-", "+", "/", ",", ":"):
                cands.append("%d%s" % (p, ch))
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
    # the later line must differ from the first one (else a first-line-wins Load would pass): a distinct canonical value, the default for two-valued settings
    a2 = next((c for _, c in acc if c != a1 and c != d), d)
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
    texts = ["", "%s=%s\n" % (key, a1), "%s=%s\n%s=%s\n" % (key, a1, key, a2), "%s=%s\n%s=%s\n" % (key, a1, key, d), "nosuch.key=1\n%s=%s\n" % (key, a1), "%s %s\n" % (key, a1), "  %s = %s  \r\n# comment\n\n%s\n" % (key, a1, "   "),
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


def feature(reg, suffix):
    st = reg[P + suffix]["statement"]
    m = re.match(r'Dino 8 provides the (?:setting|feature|data-API type) (".*?") \(.*?\) that lets a user do the following: (.*?)\.?$', st)
    assert m, st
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
        _acc, _rej = offers(spec)
        nload = len(load_cases(spec, _acc, _rej))
        if spec[2] == "c":
            cl["c1"] = CL["c1"] + ", and the declared word list is exactly " + ", ".join(spec[4]) + " in that order"
        eff = EFFECT.get(suffix)
        if eff == "time":
            cl["c8"] = "the time limit effect: a limit of zero never stops a render, any positive limit stops it once the elapsed seconds reach the limit (equal counts) and not before, the limit read from the stored setting"
        if eff == "pad":
            cl["c8"] = "the padded film size: each side is padded by the stored percent of the film width (left and right) and of the film height (top and bottom), each margin rounded up to a whole pixel, so the padded size is the size plus twice the margin"
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusNinety" + camel(key) + (camel(tok) if tok else "")
        op = "the render quality setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": P + suffix, "suffix": suffix, "effect": eff, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-BLENDER-SPLITB-%d" % (SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s option (%s) as the render quality setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does to a rendered image (%s), the reference application\'s own panel, values, ranges, defaults and file format, and equality of any rendered result with it" % does,
            "corpus": "fam_censusninety_tests.cpp: %s offered the oracle's accepted and refused texts%s, saved and reloaded, loaded from %d settings texts (including two lines for the key with distinct values, the later one wanted, and a refused later line), and walked through an undo and redo script%s%s" % (
                key, " (for a word list: foreign words from the other word rows, auto, none and default, are refused)" if spec[2] == "c" else "", nload, "; the declared word list compared word for word" if spec[2] == "c" else "", "" if not eff else "; effect cases of the stored setting" ),
        })
    return rows


def tolerance(spec):
    kind = spec[2]
    base = "canonical text and refusal of every offer compared exactly"
    if kind == "r":
        return {"class": "EXACT", "threshold": base + "; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}
    if kind == "i":
        return {"class": "EXACT", "threshold": base + "; whole numbers are compared as exact text and both sides of each bound are offered"}
    if kind == "c":
        return {"class": "EXACT", "threshold": base + "; the declared word list is compared word for word and in order, and words outside it are refused"}
    return {"class": "EXACT", "threshold": base + "; the two switch spellings groups (true, 1, on and false, 0, off) are compared as exact text"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusninety.py - do not edit; regenerate with the script.",
         "// Case tables of the census90 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusninety_types.h"', "", "namespace fam_censusninety {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    for s in sorted(SPEC, key=lambda s: s[1]):
        if s[1] in done:
            continue
        done.add(s[1])
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<TimeCase> k_time_cases = {")
    for e, lim, stop in time_cases():
        D.append("    {%s, %s, %s}," % (repr(e), q(lim), "true" if stop else "false"))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<PadCase> k_pad_cases = {")
    for w, h, pct, ow, oh in pad_cases():
        D.append("    {%d, %d, %s, %d, %d}," % (w, h, q(pct), ow, oh))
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
        words = "{" + ", ".join(q(w) for w in spec[4]) + "}" if spec[2] == "c" else "{}"
        D.append("    {%s, %s, '%s', %s, %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or ""), words))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusninety")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusninety.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusninety_data.h through fam_censusninety_support.h.",
         '#include "data/fam_censusninety_data.h"', '#include "fam_censusninety_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusninety::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["token"]:
            calls.append(("c7", "CheckWord"))
        if r["effect"] == "time":
            calls.append(("c8", "CheckTimeLimit"))
        if r["effect"] == "pad":
            calls.append(("c8", "CheckPaddedFilm"))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def time_cases():
    """(elapsed seconds, limit text, stops): zero means no limit, otherwise stop once elapsed >= limit (Fractions, exact)"""
    from fractions import Fraction
    out = []
    for e, lim in [(0.0, "0"), (1.0e6, "0"), (0.0, "0.0"), (59.9, "60"), (60.0, "60"), (60.1, "60"), (0.0, "60"), (0.49, "0.5"), (0.5, "0.5"), (0.51, "0.5"), (86400.0, "86400"),
                   (86399.5, "86400"), (999.0, "1000"), (1000.0, "1000"), (1001.0, "1000"), (3599.999, "3600"), (1.0, "0.001"), (0.0009, "0.001"), (0.001, "0.001"), (5.0, "+5"), (4.9, " 5 ")]:
        limit = Fraction(canon(("", "render.time_limit_seconds", "r", 0.0, (0.0, 86400.0, False)), lim))
        stop = limit > 0 and Fraction(e) >= limit
        out.append((e, lim, stop))
    return out


def pad_cases():
    """(width, height, percent text, padded width, padded height): margin = ceil(side * percent / 100) on each side, in exact rational arithmetic;
    a case is kept only when double arithmetic gives the same margin as the exact value"""
    from fractions import Fraction
    out = []
    for w, h in [(1920, 1080), (1001, 999), (7, 13), (1, 1), (4096, 2160), (100, 50), (640, 480)]:
        for pct in ["0", "10", "12.5", "25", "50", "0.5", "33.3", "1", "7", "49.9", "0.1"]:
            fr = Fraction(pct)
            mx, my = math.ceil(w * fr / 100), math.ceil(h * fr / 100)
            if math.ceil(w * float(pct) / 100.0) != mx or math.ceil(h * float(pct) / 100.0) != my:
                continue
            out.append((w, h, pct, w + 2 * mx, h + 2 * my))
    return out


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census90 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusninety_tests.cpp, tables from tools/xo/family_harness/gen_censusninety.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "blender", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r["spec"]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusninety_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusninety_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusninety_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
