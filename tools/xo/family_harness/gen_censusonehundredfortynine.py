#!/usr/bin/env python3
"""Oracle generator of the census149 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfortynine_data.h, dino8-kernel/tests/extra/fam_censusonehundredfortynine_tests.cpp and
tools/xo/family_harness/censusonehundredfortynine_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 9850
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-BLENDER-PAIN-0001', 'snap.move_error_units', 'r', 1e-06, (0, 1, True), 'Exact Move Error Limit', 'the largest position error in model units that a numeric move between picked points may show'),
    ('D8-BLENDER-PAIN-0002', 'coordinates.roundtrip_error_m', 'r', 1e-09, (0, 1, True), 'Coordinate Round Trip Error', 'the largest error in metres of a model coordinate after it is stored and read back'),
    ('D8-BLENDER-PAIN-0006', 'sheet.dimension_error_mm', 'r', 0.1, (0, 10, True), 'Sheet Dimension Error', 'the largest error in millimetres of a dimension on a scaled drawing sheet'),
    ('D8-BLENDER-PAIN-0015', 'edit.frame_time_ms', 'r', 16.7, (1, 1000, True), 'Edit Frame Time', 'the largest time in milliseconds of one frame while a selection is being edited'),
    ('D8-BLENDER-PAIN-0019', 'edit.extra_memory_gb', 'r', 1, (0, 256, False), 'Edit Extra Memory', 'the most additional memory in gigabytes that editing a dense mesh may use'),
    ('D8-BLENDER-PAIN-0021', 'benchmark.regression_percent', 'r', 10, (0, 100, False), 'Benchmark Regression Limit', 'the largest slowdown in percent of an edit-mode benchmark that a release may show'),
    ('D8-BLENDER-PAIN-0023', 'platform.spread_percent', 'r', 20, (0, 100, False), 'Platform Spread Limit', 'the largest spread in percent of the results of one benchmark across the supported platforms'),
    ('D8-BLENDER-PAIN-0024', 'lowspec.min_fps', 'i', 30, (1, 240), 'Low Spec Frame Rate', 'the lowest frame rate per second that a low-specification machine must keep'),
    ('D8-BLENDER-PAIN-0028', 'cancel.latency_ms', 'i', 500, (1, 60000), 'Cancel Latency', 'the longest time in milliseconds between a cancel request and the stop of a long operation'),
    ('D8-BLENDER-PAIN-0033', 'gpu.device_error_max', 'i', 0, (0, 64), 'Render Device Error Limit', 'the most device errors that the graphics devices of a mixed-vendor two-GPU rig may report while they render'),
    ('D8-BLENDER-PAIN-0035', 'pen.pressure_error_percent', 'r', 2, (0, 100, False), 'Pen Pressure Error', 'the largest error in percent of a reported pen pressure'),
    ('D8-BLENDER-PAIN-0036', 'pen.stroke_deviation_px', 'r', 0.5, (0, 50, True), 'Stroke Deviation', 'the largest deviation in pixels of a smoothed pen stroke from the raw stroke'),
    ('D8-BLENDER-PAIN-0038', 'addon.pass_percent', 'r', 95, (0, 100, False), 'Add-on Pass Share', 'the least share in percent of the add-ons of a test set that must keep working after an interface version step'),
    ('D8-BLENDER-PAIN-0041', 'interchange.transform_error', 'r', 0.0001, (0, 1, True), 'Interchange Transform Error', 'the largest error in model units of an object transform after an interchange round trip'),
    ('D8-BLENDER-PAIN-0043', 'normal.error_degrees', 'r', 1, (0, 180, False), 'Normal Error', 'the largest angle in degrees between a normal before and after an interchange round trip'),
    ('D8-BLENDER-PAIN-0046', 'override.resync_seconds', 'r', 2, (0, 3600, True), 'Override Resync Time', 'the longest time in seconds for an override to take over an edit of its source'),
    ('D8-BLENDER-PAIN-0049', 'coedit.propagation_ms', 'i', 500, (1, 60000), 'Co-edit Propagation Time', 'the longest time in milliseconds for an edit to reach the other editors of a shared document'),
    ('D8-BLENDER-PAIN-0050', 'onboarding.success_percent', 'i', 90, (0, 100), 'Onboarding Success Share', 'the least share in percent of new users who finish the first-hour tasks'),
    ('D8-BLENDER-PAIN-0051', 'search.find_seconds', 'i', 10, (1, 600), 'Command Find Time', 'the longest median time in seconds to find a command by searching'),
    ('D8-BLENDER-PAIN-0053', 'keymap.coverage_percent', 'i', 95, (0, 100), 'Keymap Preset Coverage', 'the least share in percent of the commands that a competing-program keymap preset must cover'),
    ('D8-BLENDER-PAIN-0059', 'node.update_ms', 'i', 100, (1, 60000), 'Node Update Time', 'the longest time in milliseconds to re-evaluate the changed branch of a node graph'),
    ('D8-BLENDER-PAIN-0060', 'node.abort_seconds', 'r', 2, (0, 3600, True), 'Node Abort Time', 'the time in seconds after which a node evaluation is aborted and a warning is shown'),
    ('D8-BLENDER-PAIN-0065', 'animation.mix_error', 'r', 1e-06, (0, 1, True), 'Layer Mix Error', 'the largest error of the mixed value of several animation layers against the closed-form blend'),
    ('D8-BLENDER-PAIN-0067', 'cloth.sim_fps', 'i', 24, (1, 240), 'Cloth Simulation Rate', 'the lowest number of simulated frames per second that a cloth run must reach'),
    ('D8-BLENDER-PAIN-0072', 'material.furnace_ratio', 'r', 1.001, (1, 2, True), 'Furnace Energy Ratio', 'the largest ratio of reflected to incoming energy that a layered closure may show in a furnace test'),
    ('D8-BLENDER-PAIN-0073', 'uv.pack_efficiency_percent', 'i', 90, (0, 100), 'UV Pack Efficiency', 'the least share in percent of the unit square that a packing of islands must cover'),
    ('D8-BLENDER-PAIN-0074', 'text.glyph_error_em', 'r', 0.01, (0, 1, True), 'Glyph Position Error', 'the largest error in em of a glyph position after shaping and kerning'),
    ('D8-BLENDER-PAIN-0076', 'pointcloud.nav_fps', 'i', 30, (1, 240), 'Point Cloud Navigation Rate', 'the lowest frame rate per second while navigating a streamed point cloud'),
    ('D8-BLENDER-REQ-0002', 'snap.position_error_units', 'r', 1e-06, (0, 1, True), 'Snap Position Error', 'the largest position error in model units of a midpoint, perpendicular or tangent snap'),
    ('D8-BLENDER-REQ-0003', 'measure.error_units', 'r', 1e-06, (0, 1, True), 'Measure Error', 'the largest error in model units of a length, angle, area or volume measure'),
    ('D8-BLENDER-REQ-0004', 'import.volume_deviation_percent', 'r', 0.01, (0, 100, True), 'Import Volume Deviation', 'the largest deviation in percent of a solid volume after a solid exchange import'),
    ('D8-BLENDER-REQ-0005', 'export.volume_deviation_percent', 'r', 0.01, (0, 100, True), 'Export Volume Deviation', 'the largest deviation in percent of a solid volume after a solid exchange export'),
    ('D8-BLENDER-REQ-0006', 'sketch.residual', 'r', 1e-09, (0, 1, True), 'Sketch Constraint Residual', 'the largest residual of a solved sketch constraint'),
    ('D8-BLENDER-REQ-0007', 'trim.position_error_units', 'r', 1e-06, (0, 1, True), 'Trim Position Error', 'the largest position error in model units of a trim, extend or split result'),
    ('D8-BLENDER-REQ-0008', 'section.update_ms', 'i', 100, (1, 60000), 'Section Update Time', 'the longest time in milliseconds to update a section box after a change'),
    ('D8-BLENDER-REQ-0011', 'sync.latency_seconds', 'r', 2, (0, 600, True), 'Host Sync Latency', 'the longest time in seconds for a change to reach a synchronised host application'),
    ('D8-BLENDER-REQ-0013', 'surface.deviation_mm', 'r', 0.01, (0, 10, True), 'Surface Tessellation Deviation', 'the largest deviation in millimetres of a tessellated trimmed surface from the exact surface'),
    ('D8-BLENDER-REQ-0015', 'rig.min_fps', 'i', 60, (1, 240), 'Rig Frame Rate', 'the lowest frame rate per second of a posed node-based rig'),
    ('D8-BLENDER-REQ-0017', 'texture.blend_error_percent', 'r', 1, (0, 100, False), 'Texture Blend Error', 'the largest error in percent of a layered texture blend against the closed-form blend'),
    ('D8-BLENDER-REQ-0019', 'retopo.quad_percent', 'i', 90, (0, 100), 'Retopology Quad Share', 'the least share in percent of quadrilateral faces in a retopology result'),
    ('D8-BLENDER-REQ-0020', 'uv.distortion_percent', 'r', 5, (0, 100, False), 'UV Distortion Limit', 'the largest distortion in percent that an unwrapped chart may show'),
    ('D8-BLENDER-REQ-0021', 'proxy.scrub_fps', 'i', 24, (1, 240), 'Footage Scrub Rate', 'the lowest frame rate per second while scrubbing footage through proxies'),
    ('D8-BLENDER-REQ-0022', 'multicam.sync_frames', 'i', 1, (0, 100), 'Multicam Sync Error', 'the largest error in frames of the synchronisation of two camera tracks'),
    ('D8-BLENDER-REQ-0024', 'audio.loudness_error_lu', 'r', 0.5, (0, 10, True), 'Loudness Error', 'the largest error in loudness units of the metered loudness of a mix'),
    ('D8-BLENDER-REQ-0026', 'pointcloud.coordinate_error_mm', 'r', 1, (0, 1000, True), 'Scan Coordinate Error', 'the largest error in millimetres of a coordinate after a scan file import with georeferencing'),
    ('D8-BLENDER-REQ-0027', 'hair.sim_fps', 'i', 24, (1, 240), 'Hair Simulation Rate', 'the lowest number of simulated frames per second of a curve-based hair run'),
    ('D8-BLENDER-REQ-0029', 'hair.density_error_percent', 'r', 5, (0, 100, False), 'Hair Density Error', 'the largest error in percent of the density of generated child hair against the requested density'),
    ('D8-BLENDER-REQ-0030', 'asset.search_ms', 'i', 100, (1, 60000), 'Asset Search Time', 'the longest time in milliseconds for an asset search by tag or saved filter'),
    ('D8-BLENDER-REQ-0052', 'loft.error_units', 'r', 0.0001, (0, 1, True), 'Loft Error', 'the largest distance in model units of a lofted surface from its section curves'),
    ('D8-BLENDER-UX-0001', 'layout.actions_per_task', 'i', 3, (1, 20), 'Layout Task Actions', 'the most actions that rearranging or saving a workspace layout may take'),
    ('D8-BLENDER-UX-0002', 'pie.action_ms', 'i', 400, (50, 5000), 'Pie Action Time', 'the longest time in milliseconds from the start of a pie gesture to its action'),
    ('D8-BLENDER-UX-0003', 'pie.discovery_percent', 'i', 80, (0, 100), 'Pie Discovery Share', 'the least share in percent of new users who find the pie menus from the first-use hint'),
    ('D8-BLENDER-UX-0004', 'menu.build_minutes', 'i', 2, (1, 60), 'Menu Build Time', 'the longest time in minutes to build a custom menu or pie from scratch'),
    ('D8-BLENDER-UX-0006', 'usability.score', 'i', 80, (0, 100), 'Usability Score', 'the least usability survey score on a scale of zero to one hundred'),
    ('D8-BLENDER-UX-0012', 'ui.polish_score', 'i', 4, (1, 5), 'Polish Score', 'the least rating of visual consistency on a scale of one to five'),
    ('D8-BLENDER-UX-0019', 'toolopts.time_delta_percent', 'r', 5, (0, 100, False), 'Tool Options Time Change', 'the largest increase in percent of the task time after the tool options move to a fixed place'),
    ('D8-BLENDER-UX-0020', 'workspace.tabs_max', 'i', 8, (1, 64), 'Tabs Per Workspace', 'the most tabs that a workspace shows by default'),
    ('D8-BLENDER-UX-0027', 'ui.frame_ms_p95', 'i', 50, (1, 1000), 'Interface Frame Time', 'the longest time in milliseconds of the ninety-fifth percentile interface frame during a long operation'),
    ('D8-BLENDER-UX-0037', 'uv.sync_frames', 'i', 1, (0, 60), 'Editor Sync Lag', 'the most frames that the UV editor may lag behind a viewport selection'),
    ('D8-BLENDER-UX-0038', 'unwrap.seconds', 'r', 2, (0, 600, True), 'Unwrap Time', 'the longest time in seconds of a live unwrap preview'),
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
        # digit strings that wrap a 64-bit unsigned value (2^64 + lo, + mid, + hi, 2^63 + 1, 2^65 + 1), plain, with leading zeros and with a plus sign
        for big in (2 ** 64 + lo, 2 ** 64 + mid, 2 ** 64 + hi, 2 ** 63 + 1, 2 ** 65 + 1, 2 ** 64, 2 ** 32 + mid):
            cands += [str(big), "+" + str(big), "0" * 5 + str(big), "+" + "0" * 5 + str(big), "-" + str(big)]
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
        # neighbouring doubles of every bound (the bound, one step inside, one step outside) and, for an exclusive zero bound, the smallest positive double and 1e-300:
        # a bound that is loosened or tightened by a single unit in the last place, or by a relative 1e-12, is caught
        for b in (lo, hi):
            for v in (b, math.nextafter(b, math.inf), math.nextafter(b, -math.inf), math.nextafter(math.nextafter(b, math.inf), math.inf), math.nextafter(math.nextafter(b, -math.inf), -math.inf)):
                cands.append(repr(v))
        if lo == 0:
            cands += [repr(5e-324), repr(-5e-324), repr(1e-300), repr(-1e-300), repr(1e-12), repr(-1e-12)]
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
        test = "FamCensusOneHundredFortyNine" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredfortynine_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortynine.py - do not edit; regenerate with the script.",
         "// Case tables of the census149 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredfortynine_types.h"', "", "namespace fam_censusonehundredfortynine {", ""]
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
    D.append("}  // namespace fam_censusonehundredfortynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfortynine_data.h through fam_censusonehundredfortynine_support.h.",
         '#include "data/fam_censusonehundredfortynine_data.h"', '#include "fam_censusonehundredfortynine_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredfortynine::"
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
        notes = "P2 census149 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredfortynine_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfortynine.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def registry_lines():
    """the Mk... lines of BuildRegistry in the header, one per SPEC entry in SPEC order"""
    out = []
    for s in SPEC:
        key, kind, d, par = s[1], s[2], s[3], s[4]
        if kind == "b":
            out.append('      ms::MkSwitch("%s", %s),' % (key, "true" if d else "false"))
        elif kind == "c":
            out.append('      ms::MkChoice("%s", {%s}, "%s"),' % (key, ", ".join('"%s"' % w for w in par), d))
        elif kind == "i":
            out.append('      ms::MkWhole("%s", %d, %d, %d),' % (key, d, par[0], par[1]))
        elif kind == "r":
            out.append('      ms::MkReal("%s", %r, %r, %r, %s),' % (key, float(d), float(par[0]), float(par[1]), "true" if par[2] else "false"))
        elif kind == "k":
            out.append('      ms::MkColour("%s", "%s"),' % (key, d))
        elif kind == "t":
            out.append('      ms::MkText("%s", "%s", %d, %s),' % (key, d, par[0], "true" if par[1] else "false"))
        else:
            raise ValueError(kind)
    return out


def header_text(path):
    """the registry header with its BuildRegistry body regenerated from SPEC"""
    src = open(path, encoding="utf-8").read()
    a = src.index("inline std::vector<Spec> BuildRegistry() {\n  return {\n") + len("inline std::vector<Spec> BuildRegistry() {\n  return {\n")
    b = src.index("  };\n}\n", a)
    return src[:a] + "\n".join(registry_lines()) + "\n" + src[b:]


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfortynine_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfortynine_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfortynine_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    hp = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "blender_limit_settings_censusonehundredfortynine.h")
    outs[hp] = header_text(hp)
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
