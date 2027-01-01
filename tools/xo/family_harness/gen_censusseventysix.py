#!/usr/bin/env python3
"""Oracle generator of the census76 family: SketchUp view, model-info, preference and style option rows (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventysix_data.h, dino8-kernel/tests/extra/fam_censusseventysix_tests.cpp and
tools/xo/family_harness/censusseventysix_rows.json. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below (typed here from the Register row texts: what each option is, its kind, default and bounds are my own
definitions, not values of any other program) and three small Python models written from the row texts and public mathematics:
  1. option kinds: a regular-expression grammar for each kind (switch words, a decimal integer, a decimal real, six hex digits, printable
     text), bounds, the canonical spelling, the key=value line format, a journal of undo steps and a group reset;
  2. the seven standard camera views as unit vectors (look along an axis; the isometric view looks along (-1,1,-1)/sqrt(3) and its up
     vector is the +Z axis with the component along the look direction removed, computed here with math.sqrt), and a visit history;
  3. a dictionary model of named styles (create, update, select, mix of one group, scene assignment, purge of the unused).
Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
P = "D8-SKETCHUP-CENSUS-"
SPLIT0 = 1
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (key, kind, default, params) in declaration order.
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
REG = [
    ("edges.show", "b", True, None),
    ("edges.show_back", "b", False, None),
    ("edges.profiles", "b", True, None),
    ("edges.profile_width", "i", 2, (1, 10)),
    ("edges.depth_cue", "b", False, None),
    ("edges.depth_cue_width", "i", 3, (1, 10)),
    ("edges.extension", "b", False, None),
    ("edges.extension_length", "i", 6, (1, 100)),
    ("edges.endpoints", "b", False, None),
    ("edges.jitter", "b", False, None),
    ("faces.style", "c", "textured", ["wireframe", "hidden_line", "shaded", "textured", "monochrome"]),
    ("faces.front_color", "k", "#FAFAFA", None),
    ("faces.back_color", "k", "#6E7B8B", None),
    ("backdrop.show_sky", "b", True, None),
    ("backdrop.show_ground", "b", True, None),
    ("backdrop.sky_color", "k", "#A0C8F0", None),
    ("backdrop.background_color", "k", "#FFFFFF", None),
    ("backdrop.ground_color", "k", "#A09070", None),
    ("backdrop.ground_opacity", "r", 0.5, (0.0, 1.0, False)),
    ("modeling.show_hidden_geometry", "b", False, None),
    ("modeling.show_hidden_objects", "b", False, None),
    ("modeling.show_guides", "b", True, None),
    ("modeling.show_section_planes", "b", True, None),
    ("modeling.show_section_cuts", "b", True, None),
    ("modeling.show_section_fill", "b", False, None),
    ("modeling.show_axes", "b", True, None),
    ("animation.transitions", "b", True, None),
    ("animation.transition_seconds", "r", 2.0, (0.0, 60.0, True)),
    ("animation.scene_delay_seconds", "r", 1.0, (0.0, 60.0, False)),
    ("geo.latitude", "r", 0.0, (-90.0, 90.0, False)),
    ("geo.longitude", "r", 0.0, (-180.0, 180.0, False)),
    ("geo.elevation", "r", 0.0, (-1000.0, 10000.0, False)),
    ("geo.north_angle", "r", 0.0, (0.0, 360.0, False)),
    ("geo.time_zone_offset", "i", 0, (-12, 14)),
    ("drawing.dynamic_tips", "b", True, None),
    ("drawing.sticky_axes", "b", False, None),
    ("drawing.rubber_band", "b", True, None),
    ("drawing.circle_segments", "i", 24, (3, 360)),
    ("compat.invert_zoom", "b", False, None),
    ("compat.middle_drag", "c", "orbit", ["orbit", "pan"]),
    ("compat.double_click_edit", "b", True, None),
    ("compat.key_repeat_ms", "i", 300, (50, 1000)),
    ("general.autosave", "b", True, None),
    ("general.autosave_interval", "i", 10, (1, 60)),
    ("general.backup_copy", "b", True, None),
    ("general.update_check", "b", True, None),
    ("general.model_check", "b", True, None),
    ("graphics.multisample", "c", "4x", ["off", "2x", "4x", "8x"]),
    ("graphics.max_texture", "c", "2048", ["512", "1024", "2048", "4096"]),
    ("graphics.use_gpu", "b", True, None),
    ("graphics.frame_limit", "i", 60, (15, 240)),
    ("workspace.tray_side", "c", "right", ["left", "right"]),
    ("workspace.large_icons", "b", False, None),
    ("workspace.show_status_bar", "b", True, None),
    ("workspace.tray_width", "i", 300, (200, 800)),
    ("files.project_name", "t", "Untitled", (64, False)),
    ("files.models_dir", "t", "", (260, True)),
    ("files.components_dir", "t", "", (260, True)),
    ("files.materials_dir", "t", "", (260, True)),
    ("files.styles_dir", "t", "", (260, True)),
    ("files.templates_dir", "t", "", (260, True)),
    ("apps.image_editor", "t", "", (260, True)),
    ("template.default", "t", "", (260, True)),
    ("credit.author", "t", "", (64, True)),
    ("credit.show", "b", False, None),
]
SPEC = {k: (k, kind, d, par) for k, kind, d, par in REG}
STYLE_GROUPS = ["edges", "faces", "backdrop", "modeling"]
STYLE_KEYS = [k for k, _, _, _ in REG if k.split(".")[0] in STYLE_GROUPS]

# option-group rows: (row suffix, group, test name part, kind of row)  kind: o full option table row, r group reset row
ROWS_A = [
    ("0362", "edges", "EdgeOptions", "o"), ("0363", "faces", "FaceOptions", "o"), ("0364", "backdrop", "BackdropOptions", "o"),
    ("0366", "modeling", "ModelingOptions", "o"), ("0208", "animation", "AnimationOptions", "o"), ("0221", "geo", "GeoLocationOptions", "o"),
    ("0242", "drawing", "DrawingOptions", "o"), ("0240", "compat", "CompatibilityOptions", "o"), ("0256", "general", "GeneralOptions", "o"),
    ("0262", "graphics", "GraphicsOptions", "o"), ("0275", "workspace", "WorkspaceOptions", "o"), ("0248", "files", "FolderOptions", "o"),
    ("0238", "apps", "ApplicationOptions", "o"), ("0273", "template", "TemplateOptions", "o"),
    ("0277", "workspace", "ResetWorkspace", "r"), ("0216", "credit", "CancelCredit", "r"),
]
# camera rows
VIEW_ROWS = [("0044", "Top"), ("0045", "Bottom"), ("0650", "Front"), ("0651", "Back"), ("0652", "Left"), ("0046", "Right"), ("0047", "Iso")]
HIST_ROWS = [("0042", "Previous"), ("0043", "Next")]
STYLE_ROWS = [("0354", "Create"), ("0355", "Update"), ("0347", "Mix"), ("0359", "Purge"), ("0348", "InModel")]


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
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/sketchup/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
    return {json.loads(ln)["id"]: json.loads(ln) for ln in text.split("\n") if ln.strip()}


# ------------------------------------------------------------------------------------------------------------------ option kinds
def g10(v):
    return "%.10g" % v


def canon(spec, raw):
    """canonical text or None (refused)"""
    kind, par = spec[1], spec[3]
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
        return g10(v + 0.0 if v != 0 else 0.0)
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
    kind, d = spec[1], spec[2]
    if kind == "b":
        return "true" if d else "false"
    if kind == "i":
        return str(d)
    if kind == "r":
        return g10(d)
    return d


def check_defaults():
    for s in SPEC.values():
        assert canon(s, default_text(s)) == default_text(s), s


def offers(spec):
    kind, par = spec[1], spec[3]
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
                  "+", "-", " ", "5-", "\u0663", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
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
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid, "+" + repr(mid), " " + repr(mid) + " ", ".5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "\u0663", g10(mid) + "e0", g10(mid) + "E+0", g10(mid) + "e-0", g10(mid) + "e00", g10(mid / 10.0) + "e1", g10(mid * 10.0) + "e-1", "\t" + g10(mid), g10(mid) + "\t"]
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
    do_undo()
    do_redo()
    setv(v1)
    setv(v1)
    if v2:
        setv(v2)
    do_undo()
    do_undo()
    do_undo()
    do_redo()
    do_redo()
    do_redo()
    do_undo()
    setv(v2 if v2 else v1)
    if not v2:
        do_undo()
        setv(v1)
    do_redo()
    return out


def load_cases(spec, acc, rej):
    key, d = spec[0], default_text(spec)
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
            k = k.strip(" \t")
            if k == key:
                c = canon(spec, v)
                if c is None:
                    bad += 1
                else:
                    val = c
            elif k in SPEC:
                if canon(SPEC[k], v) is None:
                    bad += 1
            else:
                bad += 1
        return val, bad
    texts = ["", "%s=%s\n" % (key, a1), "%s=%s\n%s=%s\n" % (key, a1, key, a2), "nosuch.key=1\n%s=%s\n" % (key, a1), "%s %s\n" % (key, a1), "  %s = %s  \r\n# comment\n\n%s\n" % (key, a1, "   "),
             "%s=%s\nx" % (key, a1), "%s=%s\n\n\n" % (key, a1), "\n%s=%s" % (key, a1), "x", "%s=%s\r\n%s=zz\r\n" % (key, a1, key), "junk\n%s=%s\n" % (key, a1), "%s=%s\njunk\n" % (key, a1),
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1)]
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[1] != "t" else "a\001"))
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    return cs


def type_text(spec):
    kind, par = spec[1], spec[3]
    d = default_text(spec)
    if kind == "b":
        return "a switch (true, false, 1, 0, on or off in any letter case), default %s" % d
    if kind == "c":
        return "one of the words %s (any letter case), default %s" % (", ".join(par), d)
    if kind == "i":
        return "a whole number from %d to %d, default %s" % (par[0], par[1], d)
    if kind == "r":
        return "a decimal number %s %s up to %s, default %s" % ("above" if par[2] else "from", g10(par[0]), g10(par[1]), d)
    if kind == "k":
        return "a colour of six hexadecimal digits with or without a leading #, kept as #RRGGBB in capitals, default %s" % d
    mx, empty = par
    return "text of at most %d bytes with blanks around it removed, no control characters, %s, default \"%s\"" % (mx, "an empty text is accepted" if empty else "an empty text is refused", d)


def group_keys(group):
    return [k for k, _, _, _ in REG if k.split(".")[0] == group]


def alt_of(spec):
    acc, _ = offers(spec)
    d = default_text(spec)
    for t, c in acc:
        if c != d:
            return t, c
    raise AssertionError


# ------------------------------------------------------------------------------------------------------------------ camera model
def v_unit(v):
    n = math.sqrt(sum(c * c for c in v))
    return tuple(c / n for c in v)


def std_view(name, parallel_now):
    """(dir, up, parallel) from the row texts: Top looks straight down, Bottom straight up, Front along the green (+Y) axis, Back opposite,
    Right and Left along the red (X) axis from the right/left side, Iso along (-1,1,-1); side views have +Z up; Top/Bottom have +Y up."""
    z = (0.0, 0.0, 1.0)
    if name == "Top":
        return (0.0, 0.0, -1.0), (0.0, 1.0, 0.0), parallel_now
    if name == "Bottom":
        return (0.0, 0.0, 1.0), (0.0, 1.0, 0.0), parallel_now
    if name == "Front":
        return (0.0, 1.0, 0.0), z, parallel_now
    if name == "Back":
        return (0.0, -1.0, 0.0), z, parallel_now
    if name == "Right":
        return (-1.0, 0.0, 0.0), z, parallel_now
    if name == "Left":
        return (1.0, 0.0, 0.0), z, parallel_now
    if name == "Iso":
        d = v_unit((-1.0, 1.0, -1.0))
        k = sum(a * b for a, b in zip(z, d))
        up = v_unit(tuple(a - k * b for a, b in zip(z, d)))
        return d, up, True
    raise ValueError(name)


VIEWS = ["Top", "Bottom", "Front", "Back", "Left", "Right", "Iso"]


def hist_script(ops):
    """ops: ('V', name, parallel) | ('P',) | ('N',). returns [(op, name, par, ok, count, pos, cur_view_key)] ; cur key is name+parallel flag"""
    views, pos = [], 0
    out = []
    for op in ops:
        ok = True
        if op[0] == "V":
            v = (op[1], std_view(op[1], op[2])[2])
            if views and views[pos] == v:
                pass
            else:
                views = views[:pos + 1] if views else []
                views.append(v)
                pos = len(views) - 1
        elif op[0] == "P":
            if not views or pos == 0:
                ok = False
            else:
                pos -= 1
        else:
            if pos + 1 >= len(views):
                ok = False
            else:
                pos += 1
        cur = views[pos] if views else ("", False)
        out.append((op[0], op[1] if op[0] == "V" else "", op[2] if op[0] == "V" else False, ok, len(views), pos, cur[0], cur[1]))
    return out


PREV_OPS = [("P",), ("N",), ("V", "Top", False), ("P",), ("V", "Top", False), ("V", "Front", False), ("V", "Iso", False), ("P",), ("P",), ("P",), ("N",), ("N",), ("N",), ("P",),
            ("V", "Right", False), ("P",), ("P",), ("V", "Top", True), ("V", "Top", True), ("P",), ("P",), ("P",)]
NEXT_OPS = [("N",), ("V", "Left", False), ("N",), ("V", "Back", False), ("V", "Bottom", False), ("P",), ("N",), ("N",), ("P",), ("P",), ("N",), ("P",), ("V", "Iso", False), ("N",), ("P",), ("N",),
            ("N",), ("P",), ("P",), ("P",), ("N",), ("N",), ("N",)]


# ------------------------------------------------------------------------------------------------------------------ style model
class Opts:
    def __init__(self):
        self.v = {k: default_text(SPEC[k]) for k in SPEC}
        self.journal, self.cur = [], 0

    def set(self, key, text):
        if key not in SPEC:
            return False
        c = canon(SPEC[key], text)
        if c is None:
            return False
        if c != self.v[key]:
            self.push([(key, self.v[key], c)])
            self.v[key] = c
        return True

    def push(self, step):
        self.journal = self.journal[:self.cur] + [step]
        self.cur = len(self.journal)

    def apply(self, kv):
        step = [(k, self.v[k], c) for k, c in kv if self.v[k] != c]
        for k, b, a in step:
            self.v[k] = a
        if step:
            self.push(step)

    def undo(self):
        if self.cur == 0:
            return False
        self.cur -= 1
        for k, b, a in reversed(self.journal[self.cur]):
            self.v[k] = b
        return True

    def redo(self):
        if self.cur >= len(self.journal):
            return False
        for k, b, a in self.journal[self.cur]:
            self.v[k] = a
        self.cur += 1
        return True


class Styles:
    def __init__(self, o):
        self.o = o
        self.styles = {"Default": self.snap()}
        self.cur = "Default"
        self.scene = {}

    def snap(self):
        return {k: self.o.v[k] for k in STYLE_KEYS}

    def find(self, name):
        name = name.strip(" \t")
        for n in self.styles:
            if n.lower() == name.lower():
                return n
        return None

    def create(self, raw):
        name = raw.strip(" \t")
        if not name or len(name.encode("utf-8")) > 64 or any(ord(c) < 0x20 or ord(c) == 0x7F for c in name) or self.find(name):
            return False
        self.styles[name] = self.snap()
        self.cur = name
        return True

    def update(self, raw):
        n = self.find(raw)
        if n is None:
            return False
        self.styles[n] = self.snap()
        self.cur = n
        return True

    def select(self, raw):
        n = self.find(raw)
        if n is None:
            return False
        self.o.apply([(k, self.styles[n][k]) for k in STYLE_KEYS])
        self.cur = n
        return True

    def mix(self, raw, group):
        n = self.find(raw)
        if n is None or group not in STYLE_GROUPS:
            return False
        self.o.apply([(k, self.styles[n][k]) for k in STYLE_KEYS if k.split(".")[0] == group])
        return True

    def assign(self, scene, raw):
        n = self.find(raw)
        if n is None:
            return False
        self.scene[scene] = n
        return True

    def purge(self):
        used = {self.cur} | set(self.scene.values())
        gone = [n for n in self.styles if n not in used]
        for n in gone:
            del self.styles[n]
        return len(gone)


SCENES = ["Scene 1", "Scene 2", "Scene 3"]


def style_script(ops):
    """ops (op, a, b): O key text | C name | U name | S name | M name group | A scene name | P | Z undo | Y redo.
    returns [(op, a, b, ok, count, names, current, scenes, probe, undo_depth)]"""
    o = Opts()
    st = Styles(o)
    out = []
    for op, a, b in ops:
        ok, count = True, 0
        if op == "O":
            ok = o.set(a, b)
        elif op == "C":
            ok = st.create(a)
        elif op == "U":
            ok = st.update(a)
        elif op == "S":
            ok = st.select(a)
        elif op == "M":
            ok = st.mix(a, b)
        elif op == "A":
            ok = st.assign(a, b)
        elif op == "P":
            count = st.purge()
        elif op == "Z":
            ok = o.undo()
        elif op == "Y":
            ok = o.redo()
        names = ",".join(sorted(st.styles))
        scenes = ";".join("%s:%s" % (s, st.scene.get(s, "")) for s in SCENES)
        probe = ";".join("%s=%s" % (k, o.v[k]) for k in STYLE_KEYS)
        out.append((op, a, b, ok, count, names, st.cur, scenes, probe, o.cur))
    return out


ST_COMMON = [("O", "edges.profile_width", "7"), ("O", "faces.style", "Shaded"), ("O", "backdrop.sky_color", "#112233")]
STYLE_OPS = {
    "Create": ST_COMMON + [("C", "Wall", ""), ("C", "wall", ""), ("C", " Roof ", ""), ("C", "", ""), ("C", "   ", ""), ("C", "x" * 64, ""), ("C", "x" * 65, ""), ("C", "ta\tb", ""), ("C", "a\037b", ""), ("C", "a\177b", ""), ("C", "Wall two", ""), ("C", "Default", ""),
                           ("O", "edges.jitter", "on"), ("C", "Night", ""), ("S", "wall", ""), ("S", "Roof", ""), ("Z", "", ""), ("S", "Night", ""), ("C", "Night2", ""), ("C", "NIGHT2", "")],
    "Update": ST_COMMON + [("U", "Missing", ""), ("C", "A", ""), ("O", "edges.profile_width", "9"), ("O", "faces.front_color", "ff0000"), ("U", "a", ""), ("S", "Default", ""), ("S", "A", ""), ("O", "modeling.show_axes", "off"),
                           ("U", " A ", ""), ("S", "Default", ""), ("S", "A", ""), ("U", "Default", ""), ("S", "A", ""), ("S", "Default", ""), ("U", "", ""), ("U", "Nope", "")],
    "Mix": ST_COMMON + [("C", "Dark", ""), ("O", "edges.show", "false"), ("O", "faces.back_color", "#000001"), ("O", "backdrop.ground_opacity", "0.25"), ("O", "modeling.show_guides", "no"), ("O", "modeling.show_guides", "off"),
                        ("U", "Dark", ""), ("S", "Default", ""), ("M", "Dark", "edges"), ("Z", "", ""), ("M", "dark", "faces"), ("M", "Dark", "backdrop"), ("M", "Dark", "modeling"), ("M", "Dark", "edges"),
                        ("M", "Dark", "edge"), ("M", "Dark", "edgesx"), ("M", "Dark", ""), ("M", "Dark", "style"), ("M", "Dark", "geo"), ("M", "Missing", "edges"), ("M", "Dark", "edges"), ("Y", "", ""),
                        ("Z", "", ""), ("Z", "", ""), ("Z", "", ""), ("Z", "", ""), ("Y", "", ""), ("M", "Default", "faces")],
    "Purge": ST_COMMON + [("C", "A", ""), ("C", "B", ""), ("C", "C", ""), ("A", "Scene 1", "a"), ("A", "Scene 2", "B"), ("A", "Scene 3", "Missing"), ("P", "", ""), ("S", "Default", ""), ("P", "", ""), ("P", "", ""),
                          ("A", "Scene 2", "Default"), ("C", "D", ""), ("P", "", ""), ("A", "Scene 1", "D"), ("S", "D", ""), ("P", "", ""), ("C", "E", ""), ("A", "Scene 1", "E"), ("A", "Scene 2", "E"), ("A", "Scene 3", "E"), ("P", "", ""),
                          ("S", "Default", ""), ("P", "", "")],
    "InModel": ST_COMMON + [("C", "Wall", ""), ("C", "Roof", ""), ("C", "alpha", ""), ("A", "Scene 1", "wall"), ("A", "Scene 3", "ROOF"), ("A", "Scene 2", "Missing"), ("A", "Scene 2", "Default"), ("A", "Scene 1", "alpha"),
                            ("S", "Default", ""), ("P", "", ""), ("C", "Zeta", ""), ("S", "alpha", ""), ("P", "", "")],
}


# ------------------------------------------------------------------------------------------------------------------ rows
def feature(reg, suffix):
    st = reg[P + suffix]["statement"]
    m = re.match(r"Dino 8 provides (.*) \((?:setting|panel or dialog|feature|command), .*?\) that does this: (.*?)\.?$", st)
    assert m, st
    return m.group(1), m.group(2)


def fnum(v):
    return "%.17g" % v


def build_rows(reg):
    rows = []
    idx = 0
    CLA = {
        "c1": "each option of the group is declared with its kind and default, listed with all the other declared options in the saved text in key order, and the default is what a new model holds",
        "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the option, and the stored value and the undo list stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other option at its default, and a model loading that text holds the same value",
        "c5": "loading options text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
        "c7": "putting the group back to its defaults is one undo step that reports how many options changed, leaves the options of every other group alone, reports 0 and adds no undo entry when nothing differs, and matches only whole group names",
    }
    for suffix, group, tname, kind in ROWS_A:
        name, does = feature(reg, suffix)
        keys = group_keys(group)
        if suffix == "0366":
            does = "visibility switches for hidden geometry, hidden objects, guides, section planes, section cuts, section fill and axes"
        if kind == "o":
            cl = {k: CLA[k] for k in ("c1", "c2", "c3", "c4", "c5", "c6", "c7")}
            opdesc = "the typed options " + ", ".join(keys)
            body = "; ".join("%s is %s" % (k, type_text(SPEC[k])) for k in keys)
            stmt = "Dino 8 keeps the %s options (%s) as the typed options %s (%s): each takes only values so declared, refuses every other text with a message naming the option and leaves the stored value unchanged, writes it as one line of the saved options text and restores it on reload, undoes and redoes each change, and the whole group can be put back to its defaults as one undo step." % (name, does, ", ".join(keys), body)
            rest = "what the options do in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does
        else:
            cl = {k: CLA[k] for k in ("c1", "c7")}
            opdesc = "the group reset of the typed options " + ", ".join(keys)
            stmt = "Dino 8 provides %s (%s) as a reset of the option group %s (%s): every option of the group returns to its declared default as one undo step that reports how many options changed, options of other groups stay, and nothing is recorded when the group is already at its defaults." % (name, does, group, ", ".join("%s default %s" % (k, default_text(SPEC[k]) or "empty") for k in keys))
            rest = "what the command does in the application (%s) beyond resetting these option values, and the reference application's own confirmation and layout files" % does
        rows.append({"kind": kind, "id": P + suffix, "suffix": suffix, "group": group, "keys": keys, "test": "FamCensusSeventySix" + tname, "op": opdesc, "name": name, "does": does, "clauses": cl,
                     "split": "D8-SKETCHUP-SPLITB-%04d" % (SPLIT0 + idx), "statement": stmt, "rest": rest,
                     "corpus": ("fam_censusseventysix_tests.cpp: group %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from option texts, walked through an undo script and reset as a group" % group) if kind == "o" else ("fam_censusseventysix_tests.cpp: group %s checked against the oracle's declared defaults and keys, then reset as a group (one undo step, other groups untouched, whole-name matching only)" % group)})
        idx += 1
    for suffix, view in VIEW_ROWS:
        name, does = feature(reg, suffix)
        d, up, par = std_view(view, False)
        cl = {
            "c1": "the view looks along the direction %s with screen-up %s (exact unit axis vectors, or the isometric pair within 1e-12)" % (tuple(round(x, 6) for x in d), tuple(round(x, 6) for x in up)),
            "c2": "the look direction and the up direction are unit length and perpendicular within 1e-12",
            "c3": "the projection stays as it was (perspective stays perspective, parallel stays parallel)" if view != "Iso" else "the view is parallel whether the projection was perspective or parallel before",
            "c4": "the view differs from each of the other six standard views, and two requests for it give the same view",
            "c5": "visiting the view after another view and stepping back returns to the other view, stepping forward returns to this one",
        }
        rows.append({"kind": "v", "id": P + suffix, "suffix": suffix, "view": view, "test": "FamCensusSeventySixView" + view, "op": "the standard camera view %s" % view, "name": name, "does": does, "clauses": cl,
                     "split": "D8-SKETCHUP-SPLITB-%04d" % (SPLIT0 + idx),
                     "statement": "Dino 8 provides the %s standard camera view (%s) as a camera that looks along %s with screen-up %s, both unit length and perpendicular, %s, distinct from the other six standard views, and that the camera history steps back from and forward to." % (
                         view, does, tuple(round(x, 6) for x in d), tuple(round(x, 6) for x in up), "parallel in every case" if view == "Iso" else "keeping the projection it had"),
                     "rest": "the reference application's own camera placement for the view (eye position, field of view, framing of the model, the animated move and the camera of scenes)",
                     "corpus": "fam_censusseventysix_tests.cpp: the view requested from perspective and parallel projections, checked against the oracle's vectors, against the other six views, and through a visit history"})
        idx += 1
    for suffix, which in HIST_ROWS:
        name, does = feature(reg, suffix)
        ops = PREV_OPS if which == "Previous" else NEXT_OPS
        if which == "Previous":
            cl = {"c1": "a history with no view, or at its first view, answers Previous with false and stays; otherwise Previous steps back one view and answers true",
                  "c2": "Previous never changes the list of views, only the position; visiting a view after stepping back drops the later views; visiting the view already current adds nothing; a view with the other projection counts as a different view"}
            stmt = "Dino 8 provides the camera Previous command (%s) as a history of visited standard views with a position: Previous steps back one view and answers true, answers false and stays at the first view or when no view was visited, never changes the list, and a visit after stepping back drops the later views." % does
        else:
            cl = {"c1": "a history with no view, or at its last view, answers Next with false and stays; otherwise Next steps forward one view and answers true",
                  "c2": "Next never changes the list of views, only the position; a visit after stepping back drops the later views, so Next is false right after a visit; visiting the view already current adds nothing"}
            stmt = "Dino 8 provides the camera Next command (%s) as a history of visited standard views with a position: Next steps forward one view and answers true, answers false and stays at the last view or when no view was visited, never changes the list, and a visit after stepping back drops the later views." % does
        rows.append({"kind": "h", "id": P + suffix, "suffix": suffix, "which": which, "ops": ops, "test": "FamCensusSeventySixHistory" + which, "op": "the camera view history command %s" % which, "name": name, "does": does, "clauses": cl,
                     "split": "D8-SKETCHUP-SPLITB-%04d" % (SPLIT0 + idx), "statement": stmt,
                     "rest": "which camera moves the reference application records in its history (orbit, pan, zoom, scene changes), its depth limit, and the animated return",
                     "corpus": "fam_censusseventysix_tests.cpp: a script of %d visit, Previous and Next steps compared with the oracle's history model" % len(ops)})
        idx += 1
    SCL = {
        "Create": ({"c1": "a new style takes a copy of the current style options and becomes the selected style; the name has blanks around it removed, is 1 to 64 bytes, has no control character and does not match an existing name in any letter case; otherwise it is refused with a message and nothing changes",
                    "c2": "the styles list is the names in byte order and the selected style is the last created; selecting a style puts its saved values back as one undo step, which undo reverts"},
                   "Dino 8 provides the Create new style command (%s) as a named copy of the style options (edge, face, backdrop and modeling options): the name is trimmed, 1 to 64 bytes, without control characters and not equal to an existing name ignoring letter case; the new style becomes the selected one and keeps the values the options had when it was made."),
        "Update": ({"c1": "updating writes the current style options into the named style (found ignoring letter case and blanks) and selects it; an unknown name is refused with a message and nothing changes",
                    "c2": "selecting a style afterwards restores exactly the updated values, other styles keep their older values"},
                   "Dino 8 provides the Update style command (%s) as writing the current style options (edge, face, backdrop and modeling options) back into a named style, found ignoring letter case and blanks and refused when unknown, so that selecting it later restores the updated values while other styles keep theirs."),
        "Mix": ({"c1": "mixing copies the saved values of one group (edges, faces, backdrop or modeling) of the named style into the current options as one undo step and leaves the selected style and all other options unchanged",
                 "c2": "an unknown style or a group name that is not exactly one of the four is refused with a message and nothing changes; mixing values already equal adds no undo step"},
                "Dino 8 provides the Styles Mix tab (%s) as copying one group (edges, faces, backdrop or modeling) of a named style into the current style options as one undo step, refusing an unknown style or any other group name with a message, and leaving the selected style and the other groups as they were."),
        "Purge": ({"c1": "purging removes every style that is neither the selected style nor used by a scene and answers how many it removed; a second purge removes none",
                   "c2": "a scene assignment names an existing style (found ignoring letter case) or is refused; reassigning a scene releases its old style for the next purge"},
                  "Dino 8 provides the Styles Purge unused command (%s) as removing every style that is neither the selected style nor the style of a scene, answering the number removed, with scene assignments refused for unknown styles."),
        "InModel": ({"c1": "the styles list holds the names in byte order, always including the selected style, with each name as it was created; Default exists in a new model",
                     "c2": "each scene reports the style it was assigned (its stored name, whatever letter case was typed) or an empty name when unassigned"},
                    "Dino 8 provides the Styles In Model list (%s) as the names of the styles held by the model, in byte order, with the style assigned to each scene (its stored name) and the selected style."),
    }
    for suffix, which in STYLE_ROWS:
        name, does = feature(reg, suffix)
        cl, stmt = SCL[which]
        rows.append({"kind": "s", "id": P + suffix, "suffix": suffix, "which": which, "ops": STYLE_OPS[which], "test": "FamCensusSeventySixStyle" + which, "op": "the style set operation %s over the style options" % which, "name": name, "does": does,
                     "clauses": cl, "split": "D8-SKETCHUP-SPLITB-%04d" % (SPLIT0 + idx), "statement": stmt % does,
                     "rest": "the reference application's style files and libraries, the thumbnails, the full list of settings a style holds, and how scenes and styles interact when a scene is shown",
                     "corpus": "fam_censusseventysix_tests.cpp: a script of %d style, option and scene steps compared with the oracle's dictionary model" % len(STYLE_OPS[which])})
        idx += 1
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text, refusals, counts, names and axis vectors compared exactly; canonical real text is the number printed with %.10g; the isometric vectors within 1e-12; both sides of every bound are offered"}


def emit(reg):
    check_defaults()
    rows = build_rows(reg)
    D = ["// GENERATED by tools/xo/family_harness/gen_censusseventysix.py - do not edit; regenerate with the script.",
         "// Case tables of the census76 family. Every expected value comes from the Python models named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusseventysix_types.h"', "", "namespace fam_censusseventysix {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    for k in sorted(SPEC):
        s = SPEC[k]
        D.append("    {%s, '%s', %s}," % (q(k), s[1], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<const char*> k_style_keys = {" + ", ".join(q(k) for k in STYLE_KEYS) + "};")
    D.append("inline const std::vector<const char*> k_scenes = {" + ", ".join(q(s) for s in SCENES) + "};")
    D.append("")
    D.append("inline const std::vector<OptionRow> k_option_rows = {")
    for r in rows:
        if r["kind"] not in ("o", "r"):
            continue
        D.append("    {%s, %s, '%s', {" % (q(r["id"]), q(r["group"]), r["kind"]))
        for k in r["keys"]:
            spec = SPEC[k]
            acc, rej = offers(spec)
            assert len(acc) >= 4 and len(rej) >= 4, (k, len(acc), len(rej))
            alt = alt_of(spec)
            script = undo_script(spec, acc)
            lc = load_cases(spec, acc, rej)
            D.append("     {%s, '%s', %s, %s, %s," % (q(k), spec[1], q(default_text(spec)), q(alt[0]), q(alt[1])))
            D.append("      {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
            D.append("      {" + ", ".join(q(x) for x in rej) + "},")
            D.append("      {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
            D.append("      {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
        # a key of another group, used to see that a group reset leaves it alone
        other = next(k for k, _, _, _ in REG if k.split(".")[0] != r["group"])
        oalt = alt_of(SPEC[other])
        D.append("    }, %s, %s}," % (q(other), q(oalt[1])))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<ViewCase> k_views = {")
    for r in rows:
        if r["kind"] != "v":
            continue
        D.append("    {%s, %s, {" % (q(r["id"]), q(r["view"])))
        for n in VIEWS:
            d, up, _ = std_view(n, False)
            D.append("     {%s, {%s, %s, %s}, {%s, %s, %s}, %s}," % (q(n), fnum(d[0]), fnum(d[1]), fnum(d[2]), fnum(up[0]), fnum(up[1]), fnum(up[2]), "true" if n == "Iso" else "false"))
        D.append("    }},")
    D.append("};")
    D.append("")
    D.append("inline const std::vector<HistoryCase> k_histories = {")
    for r in rows:
        if r["kind"] != "h":
            continue
        sc = hist_script(r["ops"])
        D.append("    {%s, {" % q(r["id"]))
        for op, nm, par, ok, cnt, pos, cur, curp in sc:
            D.append("     {'%s', %s, %s, %s, %d, %d, %s, %s}," % (op, q(nm), "true" if par else "false", "true" if ok else "false", cnt, pos, q(cur), "true" if curp else "false"))
        D.append("    }},")
    D.append("};")
    D.append("")
    D.append("inline const std::vector<StyleCase> k_styles = {")
    for r in rows:
        if r["kind"] != "s":
            continue
        sc = style_script(r["ops"])
        D.append("    {%s, {" % q(r["id"]))
        for op, a, b, ok, cnt, names, cur, scenes, probe, ud in sc:
            D.append("     {'%s', %s, %s, %s, %d, %s, %s, %s, %s, %d}," % (op, q(a), q(b), "true" if ok else "false", cnt, q(names), q(cur), q(scenes), q(probe), ud))
        D.append("    }},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusseventysix")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusseventysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventysix_data.h through fam_censusseventysix_support.h.",
         '#include "data/fam_censusseventysix_data.h"', '#include "fam_censusseventysix_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusseventysix::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        if r["kind"] == "o":
            calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo"), ("c7", "CheckGroupReset")]
        elif r["kind"] == "r":
            calls = [("c1", "CheckDeclared"), ("c7", "CheckGroupReset")]
        elif r["kind"] == "v":
            calls = [("c1", "CheckViewVectors"), ("c2", "CheckViewUnit"), ("c3", "CheckViewProjection"), ("c4", "CheckViewDistinct"), ("c5", "CheckViewHistory")]
        elif r["kind"] == "h":
            calls = [("c1", "CheckHistorySteps"), ("c2", "CheckHistoryList")]
        else:
            calls = [("c1", "CheckStyleScript"), ("c2", "CheckStyleScriptAgain")]
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        if r["kind"] in ("o", "r"):
            orc = "a Python model of the option kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines, an undo journal of steps and a group reset"
        elif r["kind"] in ("v", "h"):
            orc = "a Python model of the seven standard views as unit vectors (axes from the row texts, the isometric pair from math.sqrt) and of a visit history"
        else:
            orc = "a Python dictionary model of named styles over the option journal"
        notes = "P2 census76 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusseventysix_tests.cpp, tables from tools/xo/family_harness/gen_censusseventysix.py (oracle: %s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], orc, ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "sketchup", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventysix_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventysix_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventysix_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
