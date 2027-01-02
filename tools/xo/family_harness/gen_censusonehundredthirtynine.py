#!/usr/bin/env python3
"""Oracle generator of the census139 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthirtynine_data.h, dino8-kernel/tests/extra/fam_censusonehundredthirtynine_tests.cpp and
tools/xo/family_harness/censusonehundredthirtynine_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 7340
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-SKETCHUP-PAIN-0003', 'costview.seeded_rank_max', 'i', 3, (1, 100), 'Cost View Rank', 'the lowest rank in the per-object cost view at which a seeded heavy group must appear'),
    ('D8-SKETCHUP-PAIN-0007', 'drawing.refresh_return_ms', 'i', 1000, (1, 60000), 'Drawing Refresh Return Time', 'the time in milliseconds within which a background refresh of drawing viewports returns control to the user'),
    ('D8-SKETCHUP-PAIN-0008', 'orbit.dense_mesh_fps', 'i', 60, (1, 240), 'Dense Mesh Orbit Rate', 'the median frame rate orbiting a very dense mesh is meant to hold'),
    ('D8-SKETCHUP-PAIN-0010', 'recovery.lost_seconds_max', 'i', 60, (0, 3600), 'Recovery Loss Window', 'the most seconds of editing that may be lost when a session is killed and recovered'),
    ('D8-SKETCHUP-PAIN-0011', 'sheetset.generate_seconds', 'i', 60, (1, 3600), 'Sheet Generation Time', 'the time in seconds within which a set of plan, section and elevation sheets is generated from a model'),
    ('D8-SKETCHUP-PAIN-0012', 'sheetlink.update_seconds', 'r', 2, (0, 60, True), 'Sheet Link Update Time', 'the time in seconds within which a model edit reaches its linked sheet viewport'),
    ('D8-SKETCHUP-PAIN-0015', 'renewal.in_term_increase_max', 'i', 0, (0, 100), 'In-Term Price Increase', 'the most price increases allowed inside a paid term'),
    ('D8-SKETCHUP-PAIN-0016', 'licence.modules_min', 'i', 3, (1, 50), 'Licensed Module Count', 'the smallest number of modules that the licence matrix lists for separate purchase'),
    ('D8-SKETCHUP-PAIN-0017', 'edition.install_minutes', 'i', 5, (1, 120), 'Free Edition Install Time', 'the longest time in minutes that installing the free edition is meant to take'),
    ('D8-SKETCHUP-PAIN-0018', 'extension.idle_flag_months', 'i', 12, (1, 120), 'Idle Add-on Flag Age', 'the number of idle months after which an add-on is flagged as unmaintained'),
    ('D8-SKETCHUP-PAIN-0019', 'extension.isolate_seconds', 'r', 1, (0, 60, True), 'Faulting Extension Isolation', 'the time in seconds within which a faulting extension is isolated without ending the application'),
    ('D8-SKETCHUP-PAIN-0020', 'update.rollback_seconds', 'i', 10, (1, 600), 'Failed Update Rollback', 'the time in seconds within which a failed extension update is rolled back with a reason code'),
    ('D8-SKETCHUP-PAIN-0022', 'repair.valid_percent_min', 'i', 95, (0, 100), 'One Click Repair Share', 'the smallest share in percent of broken solids that one click repairs to valid solids'),
    ('D8-SKETCHUP-PAIN-0027', 'mac.frame_gap_percent', 'i', 15, (0, 100), 'Mac Frame Rate Gap', 'the largest gap in percent between the median frame rate on an Apple-silicon Mac and on equal Windows hardware'),
    ('D8-SKETCHUP-PAIN-0028', 'release.frame_drop_percent', 'i', 5, (0, 100), 'Release Frame Rate Drop', 'the largest drop in percent of the frame rate of a release compared with the previous release'),
    ('D8-SKETCHUP-PAIN-0029', 'graphics.image_diff_percent', 'r', 1, (0, 100, True), 'Graphics Interface Image Difference', 'the largest image difference in percent between the same test drawn through different graphics interfaces'),
    ('D8-SKETCHUP-PAIN-0032', 'request.status_days', 'i', 14, (1, 365), 'Request Status Time', 'the most days before a feature request receives a public status'),
    ('D8-SKETCHUP-PAIN-0036', 'scan.georef_tolerance_cm', 'r', 1, (0, 1000, True), 'Scan Georeference Tolerance', 'the largest distance in centimetres between an imported scan and its stated origin'),
    ('D8-SKETCHUP-PAIN-0037', 'dwg.spline_deviation_mm', 'r', 0.01, (0, 10, True), 'Imported Spline Deviation', 'the largest distance in millimetres between an imported spline and its source'),
    ('D8-SKETCHUP-PAIN-0041', 'texture.density_deviation_percent', 'r', 5, (0, 100, True), 'Texel Density Deviation', 'the largest deviation in percent of texel density across a textured curved surface'),
    ('D8-SKETCHUP-PAIN-0050', 'print.pixel_diff_percent', 'r', 0.1, (0, 100, True), 'Sheet Export Pixel Difference', 'the largest share of pixels in percent that an exported sheet may differ from the on-screen render'),
    ('D8-SKETCHUP-PAIN-0059', 'support.first_reply_days', 'i', 1, (1, 30), 'First Human Reply Time', 'the most business days before a support case gets its first human reply'),
    ('D8-SKETCHUP-PAIN-0060', 'terrain.height_error_m', 'r', 1, (0, 1000, True), 'Imported Terrain Height Error', 'the largest error in metres of imported terrain height against surveyed points'),
    ('D8-SKETCHUP-REQ-0008', 'collab.propagation_ms', 'i', 500, (1, 60000), 'Co-editing Propagation Time', 'the time in milliseconds within which an edit of one editor shows for the other editors'),
    ('D8-SKETCHUP-REQ-0012', 'bundle.install_seconds', 'i', 60, (1, 3600), 'Bundle Install Time', 'the time in seconds within which an extension bundle installs in one step'),
    ('D8-SKETCHUP-REQ-0017', 'schedule.refresh_seconds', 'r', 1, (0, 60, True), 'Schedule Refresh Time', 'the time in seconds within which a live schedule follows a change of a model element'),
    ('D8-SKETCHUP-REQ-0018', 'curve.deviation_mm', 'r', 0.001, (0, 1, True), 'Curve Deviation After Booleans', 'the largest distance in millimetres between a circle kept as an exact curve and the true curve after many boolean operations'),
    ('D8-SKETCHUP-REQ-0031', 'symbol.update_ms', 'i', 500, (1, 60000), 'Symbol Update Time', 'the time in milliseconds within which editing one symbol instance updates all its instances'),
    ('D8-SKETCHUP-REQ-0036', 'step.surface_deviation_mm', 'r', 0.01, (0, 10, True), 'Step Surface Deviation', 'the largest distance in millimetres between an imported STEP or IGES surface and its source'),
    ('D8-SKETCHUP-UX-0102', 'novice.first_task_minutes', 'i', 15, (1, 240), 'Novice First Task Time', 'the median time in minutes to a first completed task for a newcomer'),
    ('D8-SKETCHUP-UX-0104', 'dialog.block_ms', 'i', 250, (1, 10000), 'Dialog Block Limit', 'the longest time in milliseconds that a dialog may block input'),
    ('D8-SKETCHUP-UX-0105', 'frame.budget_ms', 'r', 16.7, (1, 100, False), 'Frame Time Budget', 'the time in milliseconds within which ninety-nine percent of frames are drawn while orbiting and panning'),
    ('D8-SKETCHUP-UX-0110', 'workspace.switch_ms', 'i', 500, (1, 60000), 'Workspace Switch Time', 'the time in milliseconds within which switching between the simple and the full workspace completes'),
    ('D8-SKETCHUP-UX-0130', 'sheet.text_edit_ms', 'i', 50, (1, 10000), 'Sheet Text Edit Time', 'the time in milliseconds within which a text edit shows on a large sheet'),
    ('D8-AUTOCAD-PAIN-0002', 'origin.relative_error', 'r', 1e-9, (0, 1, True), 'Far Origin Relative Error', 'the largest relative error of a boolean result for a solid placed very far from the world origin'),
    ('D8-AUTOCAD-PAIN-0008', 'hatch.boundary_seconds', 'i', 1, (1, 60), 'Pick Point Hatch Time', 'the time in seconds within which a pick-point hatch returns its boundary on a large plan'),
    ('D8-AUTOCAD-PAIN-0009', 'publish.sheetset_minutes', 'i', 5, (1, 240), 'Sheet Set Publish Time', 'the time in minutes within which a large sheet set publishes on a reference machine'),
    ('D8-AUTOCAD-PAIN-0026', 'font.pixel_diff_percent', 'r', 0.1, (0, 100, True), 'Missing Font Pixel Difference', 'the largest share of pixels in percent that a drawing with missing fonts may differ from the author machine'),
    ('D8-AUTOCAD-PAIN-0027', 'pdf.editable_text_percent', 'i', 98, (0, 100), 'Editable PDF Text Share', 'the smallest share in percent of imported PDF text strings that arrive as editable text'),
    ('D8-AUTOCAD-PAIN-0030', 'pdf.lineweight_mm', 'r', 0.02, (0, 1, True), 'PDF Line Width Tolerance', 'the largest difference in millimetres between a specified lineweight and the printed PDF line width'),
    ('D8-AUTOCAD-PAIN-0040', 'boolean.success_percent', 'r', 99.9, (0, 100, False), 'Boolean Success Share', 'the smallest share in percent of hard boolean pairs that must succeed with valid solids'),
    ('D8-AUTOCAD-PAIN-0041', 'section.slice_tolerance', 'r', 0.001, (0, 1, True), 'Section Slice Tolerance', 'the largest distance in drawing units between a section and a reference slice'),
    ('D8-AUTOCAD-PAIN-0053', 'help.load_ms', 'i', 500, (1, 60000), 'Offline Help Load Time', 'the time in milliseconds within which an offline help page loads'),
    ('D8-AUTOCAD-REQ-0001', 'parallel.speedup_min', 'r', 6, (1, 64, False), 'Parallel Open Speedup', 'the smallest speedup of open and save on sixteen cores compared with one core'),
    ('D8-AUTOCAD-REQ-0018', 'gpu.frame_ms', 'i', 8, (1, 100), 'GPU Frame Time', 'the time in milliseconds under which the graphics processor draws a million visible entities'),
    ('D8-AUTOCAD-UX-0003', 'alias.apply_seconds', 'i', 1, (1, 60), 'Alias Change Time', 'the time in seconds within which a changed command alias takes effect without a restart'),
    ('D8-AUTOCAD-UX-0008', 'dpi.relayout_ms', 'i', 200, (1, 10000), 'Monitor Move Relayout Time', 'the time in milliseconds within which a window dragged between monitors of different scale is laid out again'),
    ('D8-AUTOCAD-UX-0016', 'start.cold_seconds', 'i', 3, (1, 120), 'Cold Start Time', 'the time in seconds within which a cold start reaches an interactive window'),
    ('D8-AUTOCAD-REQ-0014', 'licence.offline_years', 'i', 10, (1, 100), 'Offline Licence Years', 'the number of years a purchased version stays usable without an online check'),
    ('D8-BLENDER-PAIN-0016', 'navigation.input_latency_ms', 'i', 50, (1, 1000), 'Navigation Input Latency', 'the time in milliseconds from a zoom or pan input to the first updated frame'),
    ('D8-BLENDER-PAIN-0029', 'progress.min_operation_seconds', 'i', 1, (1, 3600), 'Progress Display Threshold', 'the length in seconds above which an operation shows progress with a cancel control'),
    ('D8-BLENDER-PAIN-0026', 'autosave.intact_generations_min', 'i', 3, (1, 50), 'Intact Autosave Generations', 'the smallest number of intact autosave generations left after an interrupted write'),
    ('D8-BLENDER-REQ-0050', 'autosave.kept_generations', 'i', 5, (1, 100), 'Kept Autosave Generations', 'the number of rolling autosave generations that are kept'),
    ('D8-BLENDER-PAIN-0062', 'attribute.transfer_interpolation', 'c', 'linear', ['nearest', 'linear', 'cubic', 'smooth'], 'Attribute Transfer Interpolation', 'how attribute values are interpolated when they are transferred between geometries'),
    ('D8-BLENDER-REQ-0035', 'resample.interpolation', 'c', 'linear', ['nearest', 'linear', 'cubic', 'smooth'], 'Resample Interpolation', 'how attribute values are interpolated when a resampling operation creates new points'),
    ('D8-BLENDER-REQ-0040', 'palette.vision_mode', 'c', 'standard', ['standard', 'protanopia', 'deuteranopia', 'tritanopia'], 'Colour Vision Palette', 'which colour-vision safe palette the interface uses'),
    ('D8-BLENDER-REQ-0044', 'icons.category_colour', 'b', False, None, 'Category Coloured Icons', 'whether icons are drawn in a colour that depends on their category'),
    ('D8-BLENDER-REQ-0001', 'selection.through_solids', 'b', False, None, 'Select Through Solids', 'whether box and lasso selection also picks hidden elements, independent of the display style'),
    ('D8-BLENDER-REQ-0045', 'navigation.preset', 'c', 'native', ['native', 'cad', 'dcc'], 'Navigation Preset', 'which navigation style the orbit, pan and zoom controls follow'),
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
        test = "FamCensusOneHundredThirtyNine" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredthirtynine_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtynine.py - do not edit; regenerate with the script.",
         "// Case tables of the census139 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredthirtynine_types.h"', "", "namespace fam_censusonehundredthirtynine {", ""]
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
    D.append("}  // namespace fam_censusonehundredthirtynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredthirtynine_data.h through fam_censusonehundredthirtynine_support.h.",
         '#include "data/fam_censusonehundredthirtynine_data.h"', '#include "fam_censusonehundredthirtynine_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredthirtynine::"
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
        notes = "P2 census139 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredthirtynine_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthirtynine.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthirtynine_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthirtynine_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredthirtynine_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
