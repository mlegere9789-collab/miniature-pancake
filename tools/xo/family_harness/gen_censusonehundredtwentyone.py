#!/usr/bin/env python3
"""Oracle generator of the census121 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwentyone_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwentyone_tests.cpp and
tools/xo/family_harness/censusonehundredtwentyone_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 3430
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-GH-PAIN-0003', 'embed.warn_megabytes', 'i', 10, (1, 1000), 'Embedded Data Warning', 'a warning shown when the data embedded in a graph grows above a size in megabytes'),
    ('D8-GH-PAIN-0029', 'comment.max_chars', 'i', 2000, (2000, 100000), 'Comment Length', 'the longest comment a node or wire accepts, counted in characters'),
    ('D8-GH-REQ-0006', 'comment.attach_target', 'c', 'node', ['node', 'wire', 'group'], 'Comment Target', 'the kind of item a new comment is attached to'),
    ('D8-GH-PAIN-0001', 'canvas.min_frames_per_second', 'i', 60, (1, 240), 'Canvas Frame Rate', 'the frame rate the node canvas is meant to hold while panning and zooming'),
    ('D8-GH-PAIN-0002', 'autosave.recovery_window_seconds', 'i', 5, (1, 3600), 'Autosave Recovery Window', 'how many seconds before a crash an edit is still recovered'),
    ('D8-GH-PAIN-0013', 'instance.bytes_each', 'i', 64, (1, 4096), 'Instance Memory Budget', 'the bytes one extra instance of a shared definition may cost'),
    ('D8-GH-PAIN-0026', 'node.label_mode', 'c', 'name', ['name', 'icon', 'name_and_icon'], 'Node Label Mode', 'whether a node shows its name, its icon or both'),
    ('D8-GH-UX-0022', 'node.density', 'c', 'comfortable', ['compact', 'comfortable', 'spacious'], 'Node Density', 'how tightly nodes are drawn on the canvas'),
    ('D8-GH-PAIN-0027', 'layout.crossing_cut_percent', 'i', 60, (0, 100), 'Tidy Crossing Reduction', 'the share of wire crossings a one-click tidy is meant to remove'),
    ('D8-GH-PAIN-0008', 'solver.cancel_deadline_ms', 'i', 250, (1, 250), 'Cancel Deadline', 'the longest time in milliseconds a running solve may take to stop after a cancel'),
    ('D8-GH-REQ-0032', 'progress.show_after_seconds', 'r', 1, (0, 3600, False), 'Progress Threshold', 'the running time in seconds after which a node shows progress'),
    ('D8-GH-REQ-0003', 'solver.time_budget_seconds', 'r', 5, (0, 86400, True), 'Solve Time Budget', 'the time in seconds a solve may run before it is stopped with the last good result kept'),
    ('D8-GH-UX-0028', 'ui.min_frames_during_solve', 'i', 30, (1, 240), 'Frame Rate During a Solve', 'the frame rate the interface is meant to hold while a solve runs'),
    ('D8-GH-REQ-0009', 'search.result_count', 'i', 5, (1, 50), 'Search Result Count', 'how many ranked results the node search shows'),
    ('D8-GH-UX-0009', 'search.popup_deadline_ms', 'i', 100, (1, 1000), 'Search Popup Deadline', 'the time in milliseconds within which the search popup is meant to open'),
    ('D8-GH-REQ-0010', 'theme.min_contrast_ratio', 'r', 4.5, (1, 21, False), 'Theme Contrast Ratio', 'the smallest contrast ratio between text and background a theme must reach'),
    ('D8-GH-UX-0023', 'align_control.min_target_px', 'i', 24, (1, 512), 'Alignment Control Size', 'the smallest side in pixels of an alignment control that can be hit'),
    ('D8-GH-UX-0018', 'hover.explainer_deadline_ms', 'i', 300, (1, 5000), 'Hover Explainer Delay', 'the time in milliseconds within which a hover explainer appears'),
    ('D8-GH-UX-0002', 'wire.badge_deadline_ms', 'i', 100, (1, 1000), 'Wire Badge Delay', 'the time in milliseconds within which a wire value badge appears on hover'),
    ('D8-GH-REQ-0048', 'connection.check_deadline_ms', 'i', 50, (1, 1000), 'Connection Check Deadline', 'the time in milliseconds within which an invalid connection is refused or flagged at drop'),
    ('D8-GH-REQ-0036', 'timeline.frame_count', 'i', 300, (1, 100000), 'Timeline Frame Count', 'the number of frames of an animation the timeline exports'),
    ('D8-GH-UX-0021', 'slider.smallest_value', 'r', 1e-12, (1e-300, 1, False), 'Slider Smallest Value', 'the smallest non-zero value a slider displays exactly'),
    ('D8-GH-REQ-0041', 'bar_schedule.mass_tolerance_percent', 'r', 1, (0, 100, True), 'Bar Schedule Mass Tolerance', 'how far in percent the total steel mass of a bar schedule may differ from a hand calculation'),
    ('D8-GH-REQ-0030', 'library.search_deadline_ms', 'i', 200, (1, 5000), 'Library Search Deadline', 'the time in milliseconds within which a library search answers'),
    ('D8-GH-PAIN-0069', 'rename.update_deadline_seconds', 'r', 1, (0, 60, True), 'Rename Update Deadline', 'the time in seconds within which a rename across a graph updates all references'),
    ('D8-RHINO-PAIN-0049', 'print.line_weight_mm', 'r', 0.25, (0.01, 2, False), 'Print Line Weight', 'the weight in millimetres of a printed line, from the finest to a heavy one'),
    ('D8-RHINO-PAIN-0048', 'print.weight_accuracy_mm', 'r', 0.01, (0, 1, True), 'Print Weight Accuracy', 'how far in millimetres an exported stroke width may differ from the specified weight'),
    ('D8-RHINO-REQ-0011', 'selection_history.depth', 'i', 100, (1, 10000), 'Selection History Depth', 'the number of selections kept in the separate selection history'),
    ('D8-RHINO-PAIN-0060', 'history.exclude_view_and_layer', 'b', False, None, 'History Exclusion', 'view and layer changes left out of the undo history'),
    ('D8-RHINO-REQ-0014', 'snap.dwell_ms', 'i', 150, (0, 5000), 'Snap Dwell Time', 'the time in milliseconds a snap candidate must stay before it changes'),
    ('D8-RHINO-PAIN-0061', 'snap.max_error_px', 'r', 0.5, (0, 10, True), 'Snap Error Limit', 'the largest error in pixels a resolved snap may have'),
    ('D8-RHINO-PAIN-0062', 'snap.see_through', 'b', False, None, 'See-through Snapping', 'snapping to geometry hidden behind other geometry'),
    ('D8-RHINO-PAIN-0053', 'annotation.paper_height_tolerance_mm', 'r', 0.05, (0, 5, True), 'Annotation Paper Height Tolerance', 'how far in millimetres an imported annotation may differ from its paper height'),
    ('D8-RHINO-PAIN-0043', 'network_surface.continuity', 'c', 'g1', ['g0', 'g1', 'g2', 'g3'], 'Network Surface Continuity', 'the edge continuity a network surface is built to'),
    ('D8-RHINO-REQ-0049', 'sweep_surface.continuity', 'c', 'g1', ['g0', 'g1', 'g2', 'g3'], 'Sweep Surface Continuity', 'the edge continuity a sweep surface is built to'),
    ('D8-RHINO-PAIN-0042', 'blend.control_point_limit', 'i', 150, (2, 10000), 'Blend Control Point Limit', 'the number of control points a blend surface may use'),
    ('D8-RHINO-REQ-0003', 'sketch.solve_tolerance', 'r', 1e-9, (1e-15, 1e-3, False), 'Sketch Solve Tolerance', 'how closely a constrained sketch must satisfy its constraints'),
    ('D8-RHINO-REQ-0023', 'sheet_metal.flat_pattern_tolerance_mm', 'r', 0.1, (0, 10, True), 'Flat Pattern Tolerance', 'how far in millimetres a flat pattern may differ from its reference'),
    ('D8-RHINO-REQ-0018', 'maker_tier.price_cap_percent', 'i', 25, (1, 100), 'Maker Tier Price Cap', 'the highest price of a low-cost tier as a percentage of the full price'),
    ('D8-RHINO-PAIN-0077', 'command_bar.min_letters', 'i', 3, (1, 10), 'Command Search Letters', 'the number of typed letters after which the command bar lists matches'),
    ('D8-RHINO-PAIN-0028', 'curve.operation_budget_seconds', 'r', 2, (0, 3600, True), 'Curve Operation Budget', 'the time in seconds a curve operation may run before it gives a fallback result'),
    ('D8-RHINO-REQ-0001', 'outliner.search_deadline_ms', 'i', 100, (1, 5000), 'Outliner Search Deadline', 'the time in milliseconds within which an outliner name search answers'),
    ('D8-BLENDER-PAIN-0017', 'outliner.virtual_objects', 'i', 100000, (1000, 100000000), 'Scene Tree Object Count', 'the number of objects the scene tree is meant to stay interactive with'),
    ('D8-BLENDER-PAIN-0022', 'sculpt.interactive_polygons', 'i', 10000000, (1000, 1000000000), 'Sculpt Polygon Count', 'the polygon count up to which sculpting is meant to stay interactive'),
    ('D8-BLENDER-PAIN-0014', 'viewport.target_triangles', 'i', 50000000, (1000, 1000000000), 'Viewport Triangle Target', 'the triangle count the viewport is meant to hold at frame rate'),
    ('D8-BLENDER-UX-0030', 'layout.mode', 'c', 'beginner', ['beginner', 'expert'], 'Interface Layout Mode', 'the interface layout, labelled for beginners or compact for experts'),
    ('D8-BLENDER-UX-0033', 'layout.legacy', 'b', False, None, 'Legacy Layout Option', 'the earlier interface layout kept behind an option'),
    ('D8-BLENDER-UX-0017', 'sidebar.multiple_sections', 'b', True, None, 'Sidebar Sections Together', 'several sidebar sections open at the same time'),
    ('D8-BLENDER-REQ-0043', 'workspace.tab_set', 'c', 'workspace_default', ['workspace_default', 'all', 'custom'], 'Workspace Tab Set', 'which properties tabs a workspace shows'),
    ('D8-BLENDER-UX-0031', 'ux.common_actions_count', 'i', 20, (1, 200), 'Common Actions Count', 'the number of most common actions whose click count is reduced'),
    ('D8-BLENDER-UX-0028', 'accessibility.min_text_contrast', 'r', 4.5, (3, 21, False), 'Accessible Text Contrast', 'the smallest text contrast ratio of the accessible themes'),
    ('D8-BLENDER-PAIN-0025', 'autosave.interval_minutes', 'i', 2, (1, 120), 'Autosave Interval', 'the minutes between autosaves of the live document'),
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
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        eh = int(math.floor(math.log10(hi))) if hi > 0 else 0  # exponents just below the top of the range, so long inputs are accepted for ranges far from 1
        for e in sorted({-2, -1, 0, 1, 2, 4, 5, eh - 1, eh - 2}):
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
        test = "FamCensusOneHundredTwentyOne" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredtwentyone_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentyone.py - do not edit; regenerate with the script.",
         "// Case tables of the census121 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredtwentyone_types.h"', "", "namespace fam_censusonehundredtwentyone {", ""]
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
    D.append("}  // namespace fam_censusonehundredtwentyone")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentyone.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwentyone_data.h through fam_censusonehundredtwentyone_support.h.",
         '#include "data/fam_censusonehundredtwentyone_data.h"', '#include "fam_censusonehundredtwentyone_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredtwentyone::"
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
        notes = "P2 census121 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredtwentyone_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredtwentyone.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwentyone_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwentyone_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwentyone_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
