#!/usr/bin/env python3
"""Oracle generator of the census73 family: interface and input preferences (typed settings) and the keyboard shortcut table
(python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventythree_data.h, dino8-kernel/tests/extra/fam_censusseventythree_tests.cpp and
tools/xo/family_harness/censusseventythree_rows.json. `--check` fails when a committed output differs.

Oracle: the spec tables SETTINGS and DEFAULT_BINDINGS below, typed here from the Register row texts (setting names, kinds, ranges, defaults,
command ids and the default chord of each command are my own definitions, not values of any other program). All expected values come from
the small Python models in this file: a regular-expression grammar for each setting kind, the bounds, the canonical spelling, the key=value
line format and a journal for undo and redo; and a chord grammar (modifiers Ctrl, Alt, Shift in any order then one key), a map of chord to
command with the conflict rule, a text format "chord=command" and a journal. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 2800
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
PROGS = {"blender": "BLENDER", "autocad": "AUTOCAD", "sketchup": "SKETCHUP"}

# (program, row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl)
SETTINGS = [
    ("blender", "1066", "ui.python_tooltips", "b", False, None),
    ("blender", "1068", "ui.translate_tooltips", "b", True, None),
    ("blender", "1070", "ui.translate_new_names", "b", True, None),
    ("blender", "1072", "ui.splash_screen", "b", True, None),
    ("blender", "1073", "ui.status_scene_stats", "b", False, None),
    ("blender", "1074", "ui.status_memory", "b", False, None),
    ("blender", "1075", "ui.status_version", "b", False, None),
    ("blender", "1077", "ui.region_overlap", "b", True, None),
    ("blender", "1079", "ui.color_picker_style", "c", "ring", ["ring", "disc", "square"]),
    ("blender", "1080", "ui.eyedropper_sample_size", "i", 1, (1, 128)),
    ("blender", "1081", "ui.text_rendering", "c", "light", ["none", "light", "full"]),
    ("blender", "1127", "input.emulate_middle_button", "b", False, None),
    ("blender", "1129", "input.continuous_grab", "b", True, None),
    ("blender", "1130", "input.drag_threshold", "i", 3, (0, 200)),
    ("blender", "1131", "input.double_click_ms", "i", 350, (1, 2000)),
    ("blender", "1132", "input.reverse_wheel_zoom", "b", False, None),
    ("blender", "1133", "input.zoom_to_cursor", "b", False, None),
    ("blender", "1134", "input.orbit_around_selection", "b", False, None),
    ("blender", "1135", "input.auto_perspective", "b", True, None),
    ("blender", "1136", "input.orbit_method", "c", "turntable", ["turntable", "trackball"]),
    ("blender", "1137", "input.invert_zoom_drag", "b", False, None),
    ("blender", "1138", "input.tablet_api", "c", "auto", ["native", "ink", "auto"]),
    ("blender", "1139", "input.pressure_threshold", "r", 0.0, (0.0, 1.0, False)),
    ("blender", "1140", "input.pressure_softness", "r", 0.5, (0.0, 1.0, False)),
    ("blender", "1141", "input.ndof_sensitivity", "r", 1.0, (0.0, 10.0, True)),
    ("blender", "1142", "input.ndof_deadzone", "r", 0.1, (0.0, 1.0, False)),
    ("blender", "1143", "input.ndof_navigate_method", "c", "free", ["free", "orbit"]),
    ("blender", "1144", "input.ndof_rotate_method", "c", "trackball", ["turntable", "trackball"]),
    ("blender", "1145", "input.ndof_show_guide", "b", True, None),
    ("blender", "1146", "input.fly_mouse_reverse", "b", False, None),
    ("blender", "1147", "input.walk_mouse_speed", "r", 1.0, (0.0, 100.0, True)),
    ("blender", "1148", "input.walk_speed", "r", 4.0, (0.0, 100.0, True)),
    ("blender", "1149", "input.walk_speed_factor", "r", 5.0, (1.0, 20.0, False)),
    ("blender", "1150", "input.walk_gravity", "r", 9.81, (0.0, 100.0, False)),
    ("blender", "1151", "input.walk_jump_height", "r", 0.4, (0.0, 100.0, False)),
    ("blender", "1152", "input.walk_view_height", "r", 1.6, (0.0, 100.0, True)),
    ("blender", "1153", "input.walk_teleport_time", "r", 0.2, (0.0, 10.0, False)),
    ("blender", "1154", "input.walk_use_gravity", "b", False, None),
    ("blender", "1155", "input.walk_mouse_reverse", "b", False, None),
    ("blender", "1157", "keymap.select_with", "c", "left", ["left", "right"]),
]
# spec tuples as the model functions below want them: (suffix, key, kind, default, params)
SPEC = [(s[1], s[2], s[3], s[4], s[5]) for s in SETTINGS]
KEY_PROGRAM = {s[2]: s[0] for s in SETTINGS}
SUFFIX_PROGRAM = {s[1]: s[0] for s in SETTINGS}

COMMANDS = ["text_window_toggle", "object_snap_toggle", "object_snap_3d_toggle", "isoplane_cycle", "snap_mode_toggle", "markup_manager_toggle",
            "quick_properties_toggle", "infer_constraints_toggle", "paste_as_block", "next_drawing", "prev_layout_tab", "next_layout_tab",
            "tablet_toggle", "cancel_command", "macro_dialog", "script_editor_open", "undo", "redo", "save", "help", "delete_selection",
            "copy", "paste", "zoom_extents", "orbit", "select_all"]
KEYS = ["F%d" % i for i in range(1, 13)] + [chr(c) for c in range(65, 91)] + [str(i) for i in range(10)] + \
    ["Tab", "PageUp", "PageDown", "Escape", "Enter", "Space", "Delete", "Backspace", "Home", "End", "Insert", "Up", "Down", "Left", "Right"]
# default chord of each command (the first sixteen are the autocad rows, in row order), canonical spelling
DEFAULT_BINDINGS = [
    ("F2", "text_window_toggle"), ("F3", "object_snap_toggle"), ("F4", "object_snap_3d_toggle"), ("F5", "isoplane_cycle"),
    ("F9", "snap_mode_toggle"), ("Ctrl+7", "markup_manager_toggle"), ("Ctrl+Shift+P", "quick_properties_toggle"),
    ("Ctrl+Shift+I", "infer_constraints_toggle"), ("Ctrl+Shift+V", "paste_as_block"), ("Ctrl+Tab", "next_drawing"),
    ("Ctrl+PageUp", "prev_layout_tab"), ("Ctrl+PageDown", "next_layout_tab"), ("Ctrl+T", "tablet_toggle"), ("Escape", "cancel_command"),
    ("Alt+F8", "macro_dialog"), ("Alt+F11", "script_editor_open"), ("Ctrl+Z", "undo"), ("Ctrl+Y", "redo"), ("Ctrl+S", "save"),
    ("F1", "help"), ("Delete", "delete_selection"),
]
# the autocad shortcut rows: (row suffix, chord, command); chord and command must match DEFAULT_BINDINGS
SHORT_ROWS = [
    ("1378", "F2", "text_window_toggle"), ("1379", "F3", "object_snap_toggle"), ("1380", "F4", "object_snap_3d_toggle"),
    ("1381", "F5", "isoplane_cycle"), ("1385", "F9", "snap_mode_toggle"), ("1387", "Ctrl+7", "markup_manager_toggle"),
    ("1388", "Ctrl+Shift+P", "quick_properties_toggle"), ("1389", "Ctrl+Shift+I", "infer_constraints_toggle"),
    ("1391", "Ctrl+Shift+V", "paste_as_block"), ("1392", "Ctrl+Tab", "next_drawing"), ("1393", "Ctrl+PageUp", "prev_layout_tab"),
    ("1394", "Ctrl+PageDown", "next_layout_tab"), ("1397", "Ctrl+T", "tablet_toggle"), ("1398", "Escape", "cancel_command"),
    ("1399", "Alt+F8", "macro_dialog"), ("1400", "Alt+F11", "script_editor_open"),
]
# sketchup rows about the shortcut list: (row suffix, kind letter, test name part)
TABLE_ROWS = [("0268", "a", "AddShortcut"), ("0271", "i", "ImportShortcuts"), ("0321", "f", "FilterShortcuts"), ("0322", "s", "AssignedShortcuts")]
FREE_CHORDS = ["Alt+Shift+Q", "Ctrl+Alt+F12", "Shift+F7", "Ctrl+Alt+Shift+Z", "Alt+9", "Ctrl+Home", "Shift+Insert", "Ctrl+Alt+Delete", "Alt+Left",
               "Ctrl+Shift+F1", "Ctrl+Alt+K", "Shift+Space", "Alt+Enter", "Ctrl+Backspace", "Shift+End", "Alt+PageUp"]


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
    reg = {}
    for prog in PROGS:
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/%s/CENSUS.jsonl" % prog], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                reg[r["id"]] = r
    return reg


def rid(prog, suffix):
    return "D8-%s-CENSUS-%s" % (PROGS[prog], suffix)


# ------------------------------------------------------------------------------------------------------------------ settings model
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
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid, "+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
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


OTHER_KEYS = {s[1]: s for s in SPEC}


def load_cases(spec, acc, rej):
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
            kk = k.strip(" \t")
            if kk != key:
                if kk not in OTHER_KEYS or canon(OTHER_KEYS[kk], v) is None:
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
        texts.append("%s=%s\n" % (key, bad_value) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz"))
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    return cs


# ------------------------------------------------------------------------------------------------------------------ shortcut model
def parse_chord(text):
    """(ctrl, alt, shift, key) or None"""
    t = text.strip(" \t")
    if not t:
        return None
    parts = [p.strip(" \t") for p in t.split("+")]
    mods = {"ctrl": False, "alt": False, "shift": False}
    for p in parts[:-1]:
        w = p.lower()
        if w == "control":
            w = "ctrl"
        if w not in mods or mods[w]:
            return None
        mods[w] = True
    low = {k.lower(): k for k in KEYS}
    key = low.get(parts[-1].lower())
    if key is None:
        return None
    return (mods["ctrl"], mods["alt"], mods["shift"], key)


def fmt_chord(c):
    return ("Ctrl+" if c[0] else "") + ("Alt+" if c[1] else "") + ("Shift+" if c[2] else "") + c[3]


def canon_chord(text):
    c = parse_chord(text)
    return fmt_chord(c) if c else None


class Table:
    def __init__(self):
        self.map = dict(DEFAULT_BINDINGS)
        self.journal = []
        self.cur = 0

    def lookup(self, text):
        c = canon_chord(text)
        return self.map.get(c, "") if c else ""

    def chords_of(self, cmd):
        return sorted(c for c, m in self.map.items() if m == cmd)

    def filt(self, qy):
        ql = qy.lower()
        return [(c, m) for c, m in sorted(self.map.items()) if ql in c.lower() or ql in m]

    def _rec(self, chord, before, after):
        del self.journal[self.cur:]
        self.journal.append((chord, before, after))
        self.cur = len(self.journal)

    def bind(self, text, cmd):
        """(ok, [required message fragments])"""
        c = canon_chord(text)
        if c is None:
            return False, [text.strip(" \t")]
        if cmd not in COMMANDS:
            return False, [cmd]
        h = self.map.get(c)
        if h is not None:
            if h == cmd:
                return True, []
            return False, [c, h]
        self._rec(c, "", cmd)
        self.map[c] = cmd
        return True, []

    def unbind(self, text):
        c = canon_chord(text)
        if c is None:
            return False, [text.strip(" \t")]
        if c not in self.map:
            return False, [c]
        self._rec(c, self.map[c], "")
        del self.map[c]
        return True, []

    def _put(self, chord, cmd):
        if cmd == "":
            self.map.pop(chord, None)
        else:
            self.map[chord] = cmd

    def undo(self):
        if self.cur == 0:
            return False, []
        self.cur -= 1
        self._put(self.journal[self.cur][0], self.journal[self.cur][1])
        return True, []

    def redo(self):
        if self.cur >= len(self.journal):
            return False, []
        self._put(self.journal[self.cur][0], self.journal[self.cur][2])
        self.cur += 1
        return True, []

    def save(self):
        return "".join("%s=%s\n" % (c, m) for c, m in sorted(self.map.items()))

    def load(self, text):
        self.map = {}
        self.journal = []
        self.cur = 0
        bad = 0
        for ln in text.split("\n"):
            ln = ln.rstrip("\r").strip(" \t")
            if not ln or ln.startswith("#"):
                continue
            if "=" not in ln:
                bad += 1
                continue
            k, v = ln.split("=", 1)
            c = canon_chord(k)
            cmd = v.strip(" \t")
            if c is None or cmd not in COMMANDS:
                bad += 1
                continue
            if c in self.map and self.map[c] != cmd:
                bad += 1
                continue
            self.map[c] = cmd
        return bad


def variants_of(chord):
    """spellings of a canonical chord that parse to it"""
    c = parse_chord(chord)
    mods = [m for m, on in zip(("Ctrl", "Alt", "Shift"), c[:3]) if on]
    out = [chord, chord.lower(), chord.upper(), " " + chord + " ", "\t" + chord.replace("+", " + ") + "\t"]
    if len(mods) > 1:
        out.append("+".join(reversed(mods)) + "+" + c[3])
        out.append("+".join(m.lower() for m in reversed(mods)) + "+" + c[3].lower())
    if c[0]:
        out.append(chord.replace("Ctrl", "Control", 1))
        out.append(chord.replace("Ctrl", "CONTROL", 1))
    out.append(chord.replace("+", "+  "))
    seen, res = set(), []
    for v in out:
        if v not in seen:
            seen.add(v)
            res.append(v)
    for v in res:
        assert canon_chord(v) == chord, (chord, v)
    return res


GENERIC_REFUSE = ["", " ", "+", "Ctrl", "Ctrl+", "Alt+Shift", "Shift+Ctrl+Alt", "Ctrl+Ctrl+V", "ctrl+CONTROL+V", "Alt+alt+F8", "Shift+SHIFT+Tab", "Ctrl+Shift+V+B", "V+Ctrl",
                  "Ctrl+Shift+", "+V", "Ctrl++V", "Ctrl+Win+V", "Meta+V", "Cmd+V", "Ctrl+F13", "F0", "F13", "Ctrl+10", "Ctrl+AB", "Ctrl+Pg", "Ctrl+PageUpp", "Ctrl+Page Up", "Ctrl V",
                  "Ctrl-V", "Ctrl+Shift+Esc", "Ctrl+Plus", "AA", "Tabs", "ctrl+\u00e9", "Ctrl+V\n", "Ctrl+\nV"]
# note: a text with a newline inside is refused by the grammar above; "Ctrl+V\n" is refused because the trailing newline is not a blank


def bind_msg_texts(frag):
    return frag


# ------------------------------------------------------------------------------------------------------------------ shortcut cases
def step_rec(op, chord, cmd, ok, frags, t, probe=""):
    return {"op": op, "chord": chord, "cmd": cmd, "ok": ok, "has": (frags + ["", ""])[:2], "count": len(t.map), "undo": t.cur, "redo": len(t.journal) - t.cur,
            "probe": probe, "pval": t.lookup(probe) if probe else "", "saved": t.save()}


def run_script(t, ops, probe_of=None):
    out = []
    for op in ops:
        o = op[0]
        if o == "B":
            ok, fr = t.bind(op[1], op[2])
            out.append(step_rec("B", op[1], op[2], ok, fr, t, op[1]))
        elif o == "X":
            ok, fr = t.unbind(op[1])
            out.append(step_rec("X", op[1], "", ok, fr, t, op[1]))
        elif o == "U":
            ok, fr = t.undo()
            out.append(step_rec("U", "", "", ok, fr, t, op[1] if len(op) > 1 else ""))
        elif o == "R":
            ok, fr = t.redo()
            out.append(step_rec("R", "", "", ok, fr, t, op[1] if len(op) > 1 else ""))
        else:
            raise ValueError(o)
    return out


def short_cases(idx, chord, cmd):
    other = COMMANDS[(idx * 5 + 3) % len(COMMANDS)]
    if other == cmd:
        other = COMMANDS[(idx * 5 + 4) % len(COMMANDS)]
    alt = FREE_CHORDS[idx % len(FREE_CHORDS)]
    assert canon_chord(alt) == alt and alt not in dict(DEFAULT_BINDINGS)
    var = variants_of(chord)
    altvar = variants_of(alt)
    t = Table()
    assert t.map[chord] == cmd
    d = {"chord": chord, "cmd": cmd, "other": other, "alt": alt}
    # c1: lookups through every spelling, near misses (valid chords that are not bound) and the commands
    near = []
    c = parse_chord(chord)
    for cand in [fmt_chord((not c[0], c[1], c[2], c[3])), fmt_chord((c[0], not c[1], c[2], c[3])), fmt_chord((c[0], c[1], not c[2], c[3])),
                 fmt_chord((c[0], c[1], c[2], "F6" if c[3] != "F6" else "F7")), fmt_chord((True, True, True, c[3])), alt, "F12", "Ctrl+Alt+Shift+F11"]:
        if cand != chord:
            near.append(cand)
    d["lookups"] = [(v, t.lookup(v)) for v in var] + [(n, t.lookup(n)) for n in near] + [(x, "") for x in GENERIC_REFUSE[:6]]
    d["accept"] = [(v, canon_chord(v)) for v in var]
    d["refuse"] = list(GENERIC_REFUSE) + [chord + "+" + chord.split("+")[-1], chord + "+", "+" + chord, chord.split("+")[-1] + "+" + chord]
    for r in d["refuse"]:
        assert canon_chord(r) is None, r
    d["default_saved"] = t.save()
    d["default_count"] = len(t.map)
    d["chords_of"] = t.chords_of(cmd)
    # c3 conflict script
    t = Table()
    d["conflict"] = run_script(t, [("B", chord, other), ("B", var[1], other), ("B", chord, cmd), ("B", var[2], cmd), ("B", alt, "no_such_command"), ("B", alt, cmd.upper()), ("B", "Ctrl+Ctrl+V", cmd),
                                  ("B", chord, ""), ("B", var[-1], other)])
    # c4 unbind / rebind
    t = Table()
    d["rebind"] = run_script(t, [("X", var[1]), ("X", chord), ("B", chord, other), ("B", chord, cmd), ("X", var[2]), ("B", alt, other), ("B", altvar[1], cmd), ("B", alt, cmd), ("X", "nonsense"), ("X", alt),
                                 ("X", alt), ("B", alt, cmd)])
    # c5 save and reload: table state, load cases
    t = Table()
    t.unbind(chord)
    t.bind(alt, other)
    t.bind(chord, other)
    d["state_saved"] = t.save()
    t2 = Table()
    t2.unbind(chord)
    t2.bind(alt, cmd)
    t2.bind(altvar[1], cmd)
    d["state2_saved"] = t2.save()
    full = Table().save()
    lc = ["", full, full + "\n\n# note\n", "%s=%s\n" % (chord, cmd), "%s = %s \r\n%s=%s\n" % (var[1], cmd, alt, other), "%s=%s\n%s=%s\n" % (chord, cmd, var[1], other), "%s=%s\n%s=%s\n" % (chord, cmd, var[1], cmd),
          "%s %s\n" % (chord, cmd), "%s=nothing\n" % chord, "Ctrl+Ctrl+V=%s\n" % cmd, "=%s\n" % cmd, "%s=\n" % chord, "# %s=%s\n" % (chord, cmd), "%s=%s" % (alt, cmd), "x\n%s=%s\ny\n" % (alt, cmd),
          "%s=%s\n%s=%s\n" % (alt, other, chord, cmd), "\t%s\t=\t%s\t\n" % (altvar[-1].strip(), cmd), "%s=%s\n%s=%s\n%s=%s\n" % (alt, cmd, chord, other, alt, other),
          "%s=%s\nx" % (alt, cmd), "x", "%s=%s\n%s=%s\n%s=%s\n" % (chord, cmd, chord, other, alt, cmd)]
    d["loads"] = []
    for text in lc:
        tt = Table()
        bad = tt.load(text)
        d["loads"].append((text, bad, tt.save()))
    # c6 undo / redo
    t = Table()
    d["undo"] = run_script(t, [("U", chord), ("R", chord), ("X", chord), ("B", alt, cmd), ("B", alt, cmd), ("U", chord), ("U", alt), ("U", chord), ("U", chord), ("R", chord), ("R", chord), ("R", alt), ("U", chord),
                               ("B", chord, other), ("R", chord), ("U", chord), ("U", chord), ("U", chord), ("R", chord), ("X", alt), ("B", alt, other), ("U", alt)])
    return d


def table_cases():
    """data of the four sketchup shortcut-list rows"""
    out = {}
    # a: add
    t = Table()
    ops = [("B", "Alt+Shift+Q", "zoom_extents"), ("B", " ctrl + alt + f12 ", "orbit"), ("B", "Shift+F7", "select_all"), ("B", "Alt+Shift+Q", "zoom_extents"), ("B", "alt+shift+q", "orbit"), ("B", "Shift+Alt+Q", "orbit"),
           ("B", "Ctrl+Shift+V", "copy"), ("B", "Ctrl+Shift+V", "paste_as_block"), ("B", "F2", "copy"), ("B", "Q", "unknown"), ("B", "Q", "Orbit"), ("B", "Q", ""), ("B", "Q+Q", "orbit"), ("B", "Control+Q", "orbit"),
           ("B", "Ctrl+Alt+Shift+Q", "copy"), ("B", "Shift+Ctrl+Alt+Q", "paste"), ("B", "Ctrl+Alt+Shift+q", "paste"), ("U", ""), ("U", ""), ("R", ""), ("B", "Shift+Q", "paste"), ("R", ""), ("U", ""), ("U", ""), ("U", ""), ("U", "")]
    out["add"] = run_script(t, ops)
    # i: import
    texts = ["", Table().save(), "Alt+Shift+Q=orbit\nCtrl+Alt+F12=zoom_extents\n", "Alt+Shift+Q=orbit\nshift+alt+q=orbit\n", "Alt+Shift+Q=orbit\nshift+alt+q=zoom_extents\n", "F9=snap_mode_toggle\nF9=snap_mode_toggle\nF9=undo\n",
             "# header\n\n  F9 = snap_mode_toggle  \r\nCtrl+Z=undo\r\n", "F9 snap_mode_toggle\n", "F9=\n", "=undo\n", "F99=undo\n", "F9=Undo\n", "F9=undo\nnonsense\n\nCtrl+Alt+Shift+F1=help\n", "F9=undo", "\n\n\n", "# F9=undo\n",
             "Ctrl+Ctrl+Z=undo\nCtrl+Z=undo\n", "F1=help\nF2=help\nF3=help\n", "F9=snap_mode_toggle\nF9=undo\nCtrl+Z=undo\n", "Ctrl+Z=undo\nx", "x", "Ctrl+Z=undo\ny"]
    loads = []
    for tx in texts:
        t = Table()
        bad = t.load(tx)
        loads.append((tx, bad, t.save()))
    out["loads"] = loads
    # a load drops earlier bindings and the undo list
    t = Table()
    t.bind("Alt+Shift+Q", "orbit")
    t.unbind("F9")
    out["pre_undo"] = t.cur
    out["drop_text"] = "F9=snap_mode_toggle\n"
    t.load(out["drop_text"])
    out["drop_saved"] = t.save()
    out["drop_depth"] = (t.cur, len(t.journal) - t.cur)
    # f: filter
    t = Table()
    qs = ["", "ctrl", "CTRL", "Shift", "f1", "F1", "tab", "toggle", "TOGGLE", "snap", "layout", "pageup", "Alt+", "+", "undo", "e", "zzz", "ctrl+shift", "Ctrl+Shift+", " ", "7", "f", "_"]
    out["filters"] = [(qy, t.filt(qy)) for qy in qs]
    t.bind("Alt+Shift+Q", "zoom_extents")
    t.unbind("F9")
    t.bind("Ctrl+Alt+Shift+Z", "orbit")
    out["filters_after"] = [(qy, t.filt(qy)) for qy in ["", "snap", "orbit", "zoom", "alt", "f9", "Q"]]
    # s: assigned
    t = Table()
    out["assigned"] = [(c, t.chords_of(c)) for c in COMMANDS + ["nothing", "", "Undo", "undo "]]
    t.bind("Alt+Shift+Q", "zoom_extents")
    t.bind("Ctrl+Alt+Shift+Z", "zoom_extents")
    t.bind("Ctrl+Home", "zoom_extents")
    t.bind("Alt+9", "orbit")
    t.unbind("F2")
    t.bind("F2", "orbit")
    t.unbind("Ctrl+Z")
    out["assigned_after"] = [(c, t.chords_of(c)) for c in ["zoom_extents", "orbit", "undo", "text_window_toggle", "copy"]]
    return out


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
    return "a decimal number %s %s up to %s, default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


S_CL = {
    "c1": "the setting is declared with its kind and default, listed with all the other declared settings in the saved text in key order, and the default is what a new model holds",
    "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
    "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value and the undo list stay as they were",
    "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a model loading that text holds the same value",
    "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
    "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
}
D_CL = {
    "d1": "a new shortcut table binds this chord to this command (the one command holding it), finds it through every spelling of the chord (letter case, blanks, modifier order, Control for Ctrl), finds nothing for chords that differ in a modifier or key, and its saved text lists every default binding in chord order",
    "d2": "a chord text is accepted when it is any order of the modifiers Ctrl, Alt, Shift (each at most once) followed by one declared key, and is then kept as Ctrl+Alt+Shift+Key; every other text (empty, no key, modifier only, repeated modifier, unknown key or modifier, key before a modifier, trailing or leading plus) is refused",
    "d3": "binding this chord to a different command is refused with a message naming the chord and its holder and leaves the table and undo list as they were; binding it to the command it already has is accepted without an undo entry; unknown command ids and bad chords are refused with a message naming them",
    "d4": "unbinding the chord (through any spelling) removes it, a second unbind is refused with a message, the freed chord can then be given to another command, and a command may hold several chords",
    "d5": "the saved text is one chord=command line per binding in chord order and a table loaded from it holds the same bindings and an empty undo list; loading counts the lines it cannot apply (no equals sign, bad chord, unknown command, chord given two different commands) and replaces every earlier binding",
    "d6": "undo restores the binding before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the binding adds no entry, and a new change after an undo discards the redo list",
}
T_CL = {
    "a": {"a1": "binding accepts a chord in any spelling with a declared command, stores the canonical chord, and a chord that is free gains one undo entry",
          "a2": "binding is refused with a message naming the text when the chord is malformed, the command is not declared (command ids are case sensitive and not empty), or the chord already holds a different command (the message names the chord and the holder)",
          "a3": "undo removes the last added binding, redo restores it, both report false at the ends of the list, and a new binding after an undo discards the redo list",
          "a4": "every state reached by adding bindings is written as its chord=command lines in chord order"},
    "i": {"i1": "loading shortcut text replaces every binding (an empty text leaves none) and clears the undo list, and the text a table saved loads back to the same table",
          "i2": "loading counts the lines it cannot apply: no equals sign, bad chord, unknown command, empty command, and a chord already given a different command by an earlier line",
          "i3": "blank lines, comment lines, blanks around the parts, carriage returns and a last line without a newline are accepted; two spellings of one chord with the same command are one binding",
          "i4": "the loaded table saves its bindings in chord order in canonical spelling"},
    "f": {"f1": "an empty query lists every binding in chord order",
          "f2": "a query lists the bindings whose chord or command contains it, letter case ignored, in chord order",
          "f3": "a query nothing contains lists nothing",
          "f4": "the list follows later binds and unbinds"},
    "s": {"s1": "the chords assigned to each declared command are listed in chord order (the default chord for a command with one, none for a command without)",
          "s2": "a command given several chords lists them all in canonical spelling and chord order, and the list follows binds and unbinds",
          "s3": "an unknown, empty or differently spelled command id lists nothing"},
}


def feature_blender(st):
    m = re.match(r'Dino 8 provides the setting "(.*?)" \((.*?)\) that lets a user do the following: (.*?)\.?$', st)
    assert m, st
    return m.group(1), m.group(3), m.group(2)


def feature_sketch(st):
    m = re.match(r"Dino 8 provides (.*) \(setting, SketchUp > Preferences\) that does this: (.*?)\.?$", st)
    assert m, st
    return m.group(1), m.group(2), "SketchUp > Preferences"


def feature_acad(st):
    m = re.match(r"Dino 8 provides the (.+?) keyboard shortcut: (.*?)\.?$", st)
    assert m, st
    return m.group(1), m.group(2), "keyboard shortcuts"


def build_rows(reg):
    rows = []
    idx = 0
    for prog, suffix, key, kind, dflt, par in SETTINGS:
        spec = (suffix, key, kind, dflt, par)
        name, does, where = feature_blender(reg[rid(prog, suffix)]["statement"])
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({"id": rid(prog, suffix), "program": prog, "family": "pref", "suffix": suffix, "key": key, "test": "FamCensusSeventyThree" + camel(key), "spec": spec,
                     "op": op, "name": name, "does": does, "clauses": dict(S_CL), "split": "D8-%s-SPLITB-%d" % (PROGS[prog], SPLIT0 + idx),
                     "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
                     "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
                     "corpus": "fam_censusseventythree_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from ten settings texts, and walked through an undo and redo script" % key})
        idx += 1
    for n, (suffix, chord, cmd) in enumerate(SHORT_ROWS):
        name, does, _ = feature_acad(reg[rid("autocad", suffix)]["statement"])
        op = "the key chord %s bound to the command %s in the shortcut table (chords are Ctrl, Alt and Shift in any order and one declared key)" % (chord, cmd)
        rows.append({"id": rid("autocad", suffix), "program": "autocad", "family": "short", "suffix": suffix, "chord": chord, "cmd": cmd, "n": n,
                     "test": "FamCensusSeventyThreeShortcut" + camel(cmd), "op": op, "name": name, "does": does, "clauses": dict(D_CL),
                     "split": "D8-AUTOCAD-SPLITB-%d" % (SPLIT0 + idx),
                     "statement": "Dino 8 binds the %s key chord by default to its command %s (%s) in a shortcut table that accepts the chord in any letter case, blank and modifier order, refuses a second command on the same chord with a message naming the holder, unbinds and rebinds it, writes it as one chord=command line and restores it on reload, and undoes and redoes each change." % (chord, cmd, does),
                     "rest": "what the command does in the application (%s), the reference application's own key handling, its default key set and its own file format" % does,
                     "corpus": "fam_censusseventythree_tests.cpp: chord %s offered every spelling, bound against %s through conflict, unbind, save and load and undo scripts computed by the Python table model" % (chord, cmd)})
        idx += 1
    for suffix, kind, part in TABLE_ROWS:
        name, does, _ = feature_sketch(reg[rid("sketchup", suffix)]["statement"])
        rows.append({"id": rid("sketchup", suffix), "program": "sketchup", "family": "table", "suffix": suffix, "tkind": kind, "test": "FamCensusSeventyThree" + part,
                     "op": {"a": "the shortcut table operation Bind (chord text, command id)", "i": "the shortcut table operation Load of shortcut text", "f": "the shortcut table operation Filter by a query", "s": "the shortcut table operation ChordsOf a command"}[kind],
                     "name": name, "does": does, "clauses": dict(T_CL[kind]), "split": "D8-SKETCHUP-SPLITB-%d" % (SPLIT0 + idx),
                     "statement": {
                         "a": "Dino 8 lets a person assign a key chord (%s) to a declared command in its shortcut table: the chord is accepted in any spelling and stored in canonical form, a malformed chord, an unknown command or a chord held by another command is refused with a message naming it, and each assignment is one undo step." % does,
                         "i": "Dino 8 loads a saved shortcut text (%s) into its shortcut table: it replaces every binding, counts the lines it cannot apply, accepts blank and comment lines and any spelling of a chord, and the text the table saves loads back to the same bindings." % does,
                         "f": "Dino 8 filters its shortcut list by a query (%s): the bindings whose chord or command contains the query, letter case ignored, in chord order, following later binds and unbinds." % does,
                         "s": "Dino 8 lists the chords assigned to a command in its shortcut table (%s), in canonical spelling and chord order, for any number of chords per command, and nothing for an unknown command." % does}[kind],
                     "rest": "the dialog itself (%s) and the reference application's own shortcut file format, key names and default key set" % does,
                     "corpus": "fam_censusseventythree_tests.cpp: shortcut table scripts and texts computed by the Python table model of this generator"})
        idx += 1
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text, refusal and message fragments of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered; shortcut lists and saved texts compared byte for byte"}


def steps_lit(steps):
    parts = []
    for s in steps:
        parts.append("{'%s', %s, %s, %s, %s, %s, %d, %d, %d, %s, %s, %s}" % (s["op"], q(s["chord"]), q(s["cmd"]), "true" if s["ok"] else "false", q(s["has"][0]), q(s["has"][1]), s["count"], s["undo"], s["redo"],
                                                                         q(s["probe"]), q(s["pval"]), q(s["saved"])))
    return "{" + ", ".join(parts) + "}"


def pairs_lit(ps):
    return "{" + ", ".join("{%s, %s}" % (q(a), q(b)) for a, b in ps) + "}"


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    assert len({s[1] for s in SPEC}) == len(SPEC)
    for sfx, chord, cmd in SHORT_ROWS:
        assert (chord, cmd) in DEFAULT_BINDINGS
    D = ["// GENERATED by tools/xo/family_harness/gen_censusseventythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census73 family. Every expected value comes from the Python models named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusseventythree_types.h"', "", "namespace fam_censusseventythree {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    for s in sorted(SPEC, key=lambda s: s[1]):
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<std::string> k_commands = {" + ", ".join(q(c) for c in COMMANDS) + "};")
    D.append("inline const std::vector<std::string> k_keys = {" + ", ".join(q(c) for c in KEYS) + "};")
    D.append("inline const char* const k_default_saved = %s;" % q(Table().save()))
    D.append("inline const size_t k_default_count = %d;" % len(DEFAULT_BINDINGS))
    D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for r in rows:
        if r["family"] != "pref":
            continue
        spec = r["spec"]
        acc, rej = offers(spec)
        assert len(acc) >= 4 and len(rej) >= 4, (r["id"], len(acc), len(rej))
        vals = [c for _, c in acc if c != default_text(spec)]
        assert vals
        script = undo_script(spec, acc)
        lc = load_cases(spec, acc, rej)
        D.append("    {%s, %s, '%s', %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec))))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("inline const std::vector<ShortRow> k_short_rows = {")
    for r in rows:
        if r["family"] != "short":
            continue
        d = short_cases(r["n"], r["chord"], r["cmd"])
        D.append("    {%s, %s, %s, %s, %s," % (q(r["id"]), q(d["chord"]), q(d["cmd"]), q(d["other"]), q(d["alt"])))
        D.append("     " + pairs_lit(d["lookups"]) + ",")
        D.append("     " + pairs_lit(d["accept"]) + ",")
        D.append("     {" + ", ".join(q(x) for x in d["refuse"]) + "},")
        D.append("     {" + ", ".join(q(x) for x in d["chords_of"]) + "},")
        D.append("     %s," % steps_lit(d["conflict"]))
        D.append("     %s," % steps_lit(d["rebind"]))
        D.append("     %s," % steps_lit(d["undo"]))
        D.append("     %s, %s," % (q(d["state_saved"]), q(d["state2_saved"])))
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in d["loads"]) + "}},")
    D.append("};")
    D.append("")
    tc = table_cases()
    D.append("inline const TableCases k_table = {")
    D.append("    %s," % steps_lit(tc["add"]))
    D.append("    {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in tc["loads"]) + "},")
    D.append("    %d, %s, %s, %d, %d," % (tc["pre_undo"], q(tc["drop_text"]), q(tc["drop_saved"]), tc["drop_depth"][0], tc["drop_depth"][1]))
    D.append("    {" + ", ".join("{%s, %s}" % (q(qy), pairs_lit(res)) for qy, res in tc["filters"]) + "},")
    D.append("    {" + ", ".join("{%s, %s}" % (q(qy), pairs_lit(res)) for qy, res in tc["filters_after"]) + "},")
    D.append("    {" + ", ".join("{%s, {%s}}" % (q(c), ", ".join(q(x) for x in res)) for c, res in tc["assigned"]) + "},")
    D.append("    {" + ", ".join("{%s, {%s}}" % (q(c), ", ".join(q(x) for x in res)) for c, res in tc["assigned_after"]) + "}};")
    D.append("")
    D.append("}  // namespace fam_censusseventythree")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusseventythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventythree_data.h through fam_censusseventythree_support.h.",
         '#include "data/fam_censusseventythree_data.h"', '#include "fam_censusseventythree_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusseventythree::"
    for r in rows:
        rd = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        if r["family"] == "pref":
            calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        elif r["family"] == "short":
            calls = [("d1", "CheckDefault"), ("d2", "CheckParse"), ("d3", "CheckConflict"), ("d4", "CheckRebind"), ("d5", "CheckShortSave"), ("d6", "CheckShortUndo")]
        else:
            calls = {"a": [("a1", "CheckAddAccepted"), ("a2", "CheckAddRefused"), ("a3", "CheckAddUndo"), ("a4", "CheckAddSaved")],
                     "i": [("i1", "CheckImportReplace"), ("i2", "CheckImportBad"), ("i3", "CheckImportTolerant"), ("i4", "CheckImportSaved")],
                     "f": [("f1", "CheckFilterAll"), ("f2", "CheckFilterMatch"), ("f3", "CheckFilterNone"), ("f4", "CheckFilterFollows")],
                     "s": [("s1", "CheckAssignedDefault"), ("s2", "CheckAssignedMany"), ("s3", "CheckAssignedUnknown")]}[r["tkind"]]
        for cl, fn in calls:
            assert cl in r["clauses"]
            T.append("  // clause: %s %s" % (rd, cl))
            T.append('  %s%s("%s");' % (ns, fn, rd))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census73 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusseventythree_tests.cpp, tables from tools/xo/family_harness/gen_censusseventythree.py (oracle: a Python model of the setting kinds, the chord grammar and the shortcut table with its text format and undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventythree_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventythree_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventythree_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
