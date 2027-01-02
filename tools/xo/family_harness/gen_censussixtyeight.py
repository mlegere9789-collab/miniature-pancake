#!/usr/bin/env python3
"""Oracle generator of the census68 family: typed scene settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtyeight_data.h, dino8-kernel/tests/extra/fam_censussixtyeight_tests.cpp and
tools/xo/family_harness/censussixtyeight_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 301
PROGRAM = "blender"
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
SPEC = [
    ("0991", "light.type", "c", "point", ["point", "sun", "spot", "area"]),
    ("0992", "light.type", "c", "point", ["point", "sun", "spot", "area"]),
    ("0993", "light.type", "c", "point", ["point", "sun", "spot", "area"]),
    ("0994", "light.type", "c", "point", ["point", "sun", "spot", "area"]),
    ("0996", "light.power", "r", 1000.0, (0.0, 1000000000.0, False)),
    ("0997", "light.radius", "r", 0.1, (0.0, 1000000.0, False)),
    ("0998", "light.soft_falloff", "b", True, None),
    ("1001", "light.volume_factor", "r", 1.0, (0.0, 1000000.0, False)),
    ("1002", "light.spot_size", "r", 45.0, (0.0, 180.0, True)),
    ("1004", "light.area_shape", "c", "square", ["square", "rectangle", "disk", "ellipse"]),
    ("1005", "light.area_size", "r", 1.0, (0.0, 1000000.0, True)),
    ("1006", "light.sun_strength", "r", 1.0, (0.0, 1000000.0, False)),
    ("1007", "light.sun_angle", "r", 0.5, (0.0, 180.0, False)),
    ("1008", "light.shadow", "b", True, None),
    ("1009", "light.multiple_importance", "b", True, None),
    ("1010", "light.is_portal", "b", False, None),
    ("1012", "camera.lens_type", "c", "perspective", ["perspective", "orthographic", "panoramic"]),
    ("1013", "camera.focal_length", "r", 50.0, (0.0, 5000.0, True)),
    ("1017", "camera.shift_x", "r", 0.0, (-10.0, 10.0, False)),
    ("1019", "camera.clip_end", "r", 1000.0, (0.0, 1000000.0, True)),
    ("1020", "camera.depth_of_field", "b", False, None),
    ("1021", "camera.focus_object", "t", "", (64, True)),
    ("1022", "camera.focus_distance", "r", 10.0, (0.0, 1000000.0, False)),
    ("1026", "camera.aperture_ratio", "r", 1.0, (0.0, 100.0, True)),
    ("1027", "camera.panorama_type", "c", "equirectangular", ["equirectangular", "fisheye", "mirror_ball"]),
    ("1028", "camera.fisheye_lens", "r", 10.5, (0.0, 5000.0, True)),
    ("1030", "camera.stereoscopy", "b", False, None),
    ("1032", "camera.interocular_distance", "r", 0.065, (0.0, 100.0, False)),
    ("1033", "camera.show_limits", "b", False, None),
    ("1034", "camera.show_mist", "b", False, None),
    ("1035", "camera.show_sensor", "b", False, None),
    ("0945", "world.use_surface_shader", "b", True, None),
    ("0946", "world.use_volume_shader", "b", False, None),
    ("0947", "world.viewport_colour", "k", "#050505", None),
    ("0949", "world.ambient_occlusion", "b", False, None),
    ("0950", "world.sun_light", "b", False, None),
    ("0952", "world.sun_angle", "r", 0.5, (0.0, 180.0, False)),
    ("0953", "world.sun_shadow", "b", True, None),
    ("0954", "world.probe_resolution", "c", "1024", ["128", "256", "512", "1024", "2048"]),
    ("0956", "world.importance_sampling", "c", "automatic", ["off", "automatic", "on"]),
    ("0957", "world.map_resolution", "i", 1024, (64, 4096)),
    ("0959", "world.caustics_light", "b", False, None),
    ("0960", "world.ray_visibility", "i", 31, (0, 31)),
    ("0923", "scene.camera", "t", "Camera", (64, False)),
    ("0924", "scene.background_scene", "t", "", (64, True)),
    ("0925", "scene.active_clip", "t", "", (64, True)),
    ("0928", "scene.separate_units", "b", False, None),
    ("0937", "scene.active_keying_set", "t", "", (64, True)),
    ("0940", "scene.audio_doppler_speed", "r", 343.3, (0.0, 1000000.0, True)),
    ("0941", "scene.audio_doppler_factor", "r", 1.0, (0.0, 100.0, False)),
    ("0942", "scene.rigid_body_world", "b", False, None),
    ("0840", "output.time_stretch_new", "i", 100, (1, 1000000)),
    ("0855", "output.container", "c", "mpeg4", ["mpeg4", "matroska", "webm", "ogg", "avi"]),
    ("0856", "output.video_codec", "c", "h264", ["h264", "vp9", "av1", "prores", "none"]),
    ("0857", "output.audio_codec", "c", "none", ["none", "aac", "opus", "flac", "pcm"]),
    ("0858", "output.audio_channels", "c", "stereo", ["mono", "stereo", "surround4", "surround51", "surround71"]),
    ("0868", "output.metadata_lens", "b", False, None),
    ("0870", "output.metadata_marker", "b", False, None),
    ("0871", "output.metadata_filename", "b", False, None),
    ("0876", "output.post_sequencer", "b", False, None),
]
# declared settings that no row of this family is about (needed by a derived value)
EXTRA_DECLARED = [("camera.sensor_width", "r", "36")]
# sensor width and focal length -> field of view in degrees, from the closed form 2 atan(w / 2f) (the oracle is math.atan, nothing is read from C++)
FOV_CASES = [(36.0, 50.0), (36.0, 24.0), (36.0, 35.0), (24.0, 50.0), (36.0, 5000.0), (1000.0, 0.001), (36.0, 18.0), (36.0, 72.0), (35.0, 50.0), (0.5, 0.25), (36.0, 1e-9)]
FOV_ZERO_CASES = [(0.0, 50.0), (36.0, 0.0), (-1.0, 50.0), (36.0, -5.0), (0.0, 0.0)]
# rows whose own word of the choice is pinned by an extra clause
TOKEN = {"0991": "point", "0992": "sun", "0993": "spot", "0994": "area"}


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


def fov(w, f):
    return math.degrees(2.0 * math.atan(w / (2.0 * f)))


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
        for v in (lo, hi, mid, lo + 0.001 * span, hi - 0.001 * span, lo - 0.001 * span, hi + 0.001 * span, lo - 1e-9 * span, hi + 1e-9 * span, lo - 5e-4, hi + 5e-4, lo + 1e-9 * span, hi - 1e-9 * span):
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


def feature(reg, suffix):
    st = reg[P + suffix]["statement"]
    m = re.match(r'Dino 8 provides the setting "(.*?)" \(.*?\) that lets a user do the following: (.*?)\.?$', st)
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
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        if suffix == "1013":
            cl["c7"] = "the field of view of the held camera settings is the angle two times the arctangent of the sensor width over twice the focal length, in degrees, and is zero for a sensor width or focal length that is not positive"
        test = "FamCensusSixtyEight" + camel(key) + (camel(tok) if tok else "")
        op = "the scene setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": P + suffix, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-BLENDER-SPLITB-%04d" % (SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the scene setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censussixtyeight_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from seventeen settings texts, and walked through an undo and redo script" % key,
        })
    for r in rows:
        if r["suffix"] == "1013":
            r["statement"] = r["statement"][:-1] + ", and, from the held camera.sensor_width and this focal length, gives the field of view in degrees as two times the arctangent of the sensor width over twice the focal length."
        if r["token"]:
            r["statement"] = r["statement"][:-1] + ", and the word %s is one of its declared words." % r["token"]
    return rows


def tolerance(spec):
    kind = spec[2]
    base = "canonical text and refusal of every offer compared exactly; "
    tail = {
        "b": "the canonical spelling of a switch is true or false; both truth values and the refused spellings are offered",
        "c": "the canonical spelling of a word is the declared one; every declared word in several letter cases and words just outside the set are offered",
        "i": "whole numbers are compared as exact text; both sides of each bound are offered",
        "r": "canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered",
        "k": "the canonical colour is #RRGGBB in capitals; texts with and without the leading # and texts of the wrong length or digits are offered",
    }.get(kind, "text is compared exactly after the blanks around it are removed; texts at and just over the byte limit, control characters and an empty text are offered")
    return {"class": "EXACT", "threshold": base + tail}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censussixtyeight.py - do not edit; regenerate with the script.",
         "// Case tables of the census68 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censussixtyeight_types.h"', "", "namespace fam_censussixtyeight {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    decl = [(s[1], s[2], default_text(s)) for s in SPEC] + EXTRA_DECLARED
    for key_, kind_, def_ in sorted(set(decl)):
        D.append("    {%s, '%s', %s}," % (q(key_), kind_, q(def_)))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<FovCase> k_fov = {")
    for w, f in FOV_CASES:
        D.append("    {%r, %r, %s, %s, %.17g}," % (w, f, q(g12(w)), q(g12(f)), fov(w, f)))
    for w, f in FOV_ZERO_CASES:
        D.append("    {%r, %r, %s, %s, 0.0}," % (w, f, q(g12(w)), q(g12(f))))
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
    D.append("}  // namespace fam_censussixtyeight")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtyeight.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censussixtyeight_data.h through fam_censussixtyeight_support.h.",
         '#include "data/fam_censussixtyeight_data.h"', '#include "fam_censussixtyeight_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censussixtyeight::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["token"]:
            calls.append(("c7", "CheckWord"))
        if r["suffix"] == "1013":
            calls.append(("c7", "CheckFieldOfView"))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census68 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtyeight_tests.cpp, tables from tools/xo/family_harness/gen_censussixtyeight.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": PROGRAM, "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r["spec"]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtyeight_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtyeight_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtyeight_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
