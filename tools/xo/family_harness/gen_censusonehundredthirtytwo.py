#!/usr/bin/env python3
"""Oracle generator of the census132 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthirtytwo_data.h, dino8-kernel/tests/extra/fam_censusonehundredthirtytwo_tests.cpp and
tools/xo/family_harness/censusonehundredthirtytwo_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 9500
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-REVIT-PAIN-0001', 'navigation.view_switch_seconds', 'i', 2, (1, 60), 'View Switch Time', 'the longest time in seconds, at the 95th percentile, that switching between saved views on a very large model is meant to take'),
    ('D8-REVIT-PAIN-0002', 'model.open_seconds', 'i', 15, (1, 3600), 'Model Open Time', 'the time in seconds within which the active model opens to an interactive view while linked models stream in'),
    ('D8-REVIT-PAIN-0003', 'parallel.min_speedup', 'r', 3, (1, 64, False), 'Parallel Speedup Floor', 'the smallest speedup of a regeneration or export on eight cores compared with one core'),
    ('D8-REVIT-PAIN-0004', 'sync.p95_seconds', 'i', 10, (1, 3600), 'Sync Time', 'the longest time in seconds, at the 95th percentile, that merging one person\'s edits is meant to take'),
    ('D8-REVIT-PAIN-0006', 'option.forced_relinquish_max', 'i', 0, (0, 100), 'Forced Relinquish Limit', 'the most forced relinquish requests allowed when several people edit one design option'),
    ('D8-REVIT-PAIN-0007', 'publish.manual_batches_max', 'i', 0, (0, 100), 'Manual Publish Batches', 'the most manual batches a large sheet set may need to publish'),
    ('D8-REVIT-PAIN-0008', 'save.unrecoverable_files_max', 'i', 0, (0, 100), 'Unrecoverable File Limit', 'the most files that may end up unrecoverable after a failed save'),
    ('D8-REVIT-PAIN-0009', 'session.crashes_max', 'i', 0, (0, 100), 'Session Crash Limit', 'the most session crashes a bad element or add-on may cause'),
    ('D8-REVIT-PAIN-0010', 'warnings.list_open_seconds', 'r', 1, (0, 60, True), 'Warning List Open Time', 'the time in seconds within which the warning list opens however many warnings there are'),
    ('D8-REVIT-PAIN-0011', 'saveas.previous_versions', 'i', 2, (1, 10), 'Save As Previous Versions', 'the number of previous file-format versions that save-as can write'),
    ('D8-REVIT-PAIN-0012', 'upgrade.hangs_max', 'i', 0, (0, 100), 'Upgrade Hang Limit', 'the most hangs allowed while a file is upgraded in a sandbox'),
    ('D8-REVIT-PAIN-0013', 'release.regression_failures_max', 'i', 0, (0, 1000), 'Release Regression Failures', 'the most failing cases of the regression corpus that a release may ship with'),
    ('D8-REVIT-PAIN-0014', 'plugin.stable_releases', 'i', 3, (1, 50), 'Stable Interface Releases', 'the number of releases over which the plugin interface and element identifiers stay stable'),
    ('D8-REVIT-PAIN-0015', 'laptop.orbit_min_fps', 'i', 30, (1, 240), 'Laptop Orbit Frame Rate', 'the lowest frame rate orbiting a typical model is meant to hold on a laptop with integrated graphics'),
    ('D8-REVIT-PAIN-0016', 'mac.suite_failures_max', 'i', 0, (0, 1000), 'Mac Suite Failures', 'the most failing tests of the parity suite allowed on the macOS build'),
    ('D8-REVIT-PAIN-0017', 'dpi.clipped_elements_max', 'i', 0, (0, 1000), 'Clipped Interface Elements', 'the most blurred or clipped interface elements allowed at any monitor scale'),
    ('D8-REVIT-PAIN-0018', 'licence.core_base_percent', 'i', 100, (0, 100), 'Base Licence Core Share', 'the share in percent of the core modelling, documentation and exchange features that the base licence includes'),
    ('D8-REVIT-PAIN-0019', 'roadmap.top_requests_shipped', 'i', 5, (0, 100), 'Top Requests Shipped', 'the number of the twenty most requested modelling tools shipped in a release'),
    ('D8-REVIT-PAIN-0020', 'request.first_status_days', 'i', 14, (1, 365), 'First Status Time', 'the most days before a feature request gets its first public status'),
    ('D8-REVIT-PAIN-0021', 'fabrication.export_deviation_mm', 'r', 0.1, (0, 10, True), 'Fabrication Export Deviation', 'how far in millimetres exported fabrication geometry may differ from the model'),
    ('D8-REVIT-PAIN-0022', 'import.deviation_mm', 'r', 0.01, (0, 10, True), 'Solid Import Deviation', 'how far in millimetres an imported solid or surface may differ from its source'),
    ('D8-REVIT-PAIN-0023', 'freeform.orbit_min_fps', 'i', 30, (1, 240), 'Freeform Orbit Frame Rate', 'the lowest frame rate orbiting imported freeform forms is meant to hold'),
    ('D8-REVIT-PAIN-0024', 'ifc.export_volume_percent', 'r', 0.1, (0, 100, True), 'Export Volume Difference', 'how far in percent an exported element volume may differ from its source element'),
    ('D8-REVIT-PAIN-0025', 'ifc.silent_drops_max', 'i', 0, (0, 1000), 'Silent Property Drops', 'the most property values that may be dropped without a warning when mapping to property sets'),
    ('D8-REVIT-PAIN-0026', 'ifc.import_geometry_percent', 'r', 0.1, (0, 100, True), 'Import Geometry Difference', 'how far in percent imported geometry may differ from its source'),
    ('D8-REVIT-PAIN-0027', 'stair.minutes', 'i', 10, (1, 600), 'Stair Modelling Time', 'the most minutes modelling a stair from rules or a sketch is meant to take'),
    ('D8-REVIT-PAIN-0028', 'railing.post_spacing_mm', 'r', 1, (0, 100, True), 'Railing Post Spacing Error', 'the largest error in millimetres of the spacing of railing posts along a curve'),
    ('D8-REVIT-PAIN-0029', 'wall.workaround_families_max', 'i', 0, (0, 100), 'Sloped Wall Workarounds', 'the most workaround families a sloped or tilted wall may need'),
    ('D8-REVIT-PAIN-0030', 'curtain.sagitta_mm', 'r', 0.5, (0, 100, True), 'Curved Curtain Sagitta', 'the largest sagitta deviation in millimetres of a curved mullion or panel from its curve'),
    ('D8-REVIT-PAIN-0031', 'join.unexplained_failures_max', 'i', 0, (0, 1000), 'Unexplained Join Failures', 'the most join failures that may come without a stated reason'),
    ('D8-REVIT-PAIN-0032', 'family.flex_test_seconds', 'i', 60, (1, 3600), 'Family Flex Test Time', 'the longest time in seconds a family flex test over its parameter ranges is meant to take'),
    ('D8-REVIT-PAIN-0034', 'parameter.duplicate_collisions_max', 'i', 0, (0, 1000), 'Parameter Collisions', 'the most duplicate parameter collisions the registry may hold'),
    ('D8-REVIT-PAIN-0035', 'schedule.export_steps_max', 'i', 0, (0, 50), 'Schedule Export Steps', 'the most steps a schedule needs to be exported to a spreadsheet to compute a value'),
    ('D8-REVIT-PAIN-0036', 'tag.overlaps_max', 'i', 0, (0, 1000), 'Tag Overlap Limit', 'the most overlapping tags left after automatic tag placement'),
    ('D8-REVIT-PAIN-0037', 'filter.propagation_seconds', 'i', 5, (1, 3600), 'Filter Override Propagation', 'the time in seconds within which a changed filter override reaches every view'),
    ('D8-REVIT-PAIN-0038', 'legend.update_seconds', 'i', 2, (1, 3600), 'Legend Update Time', 'the time in seconds within which a legend follows a change of live model data'),
    ('D8-REVIT-PAIN-0039', 'dimension.lost_overrides_max', 'i', 0, (0, 1000), 'Lost Dimension Overrides', 'the most dimension text overrides lost when a reference changes'),
    ('D8-REVIT-PAIN-0040', 'export.text_overflow_cells_max', 'i', 0, (0, 1000), 'Export Text Overflow', 'the most cells whose text overflows when a sheet is exported to PDF'),
    ('D8-REVIT-PAIN-0041', 'dwg.unmapped_layers_max', 'i', 0, (0, 1000), 'Unmapped Export Layers', 'the most layers left without a graphic role mapping in a DWG export'),
    ('D8-REVIT-PAIN-0042', 'selection.actions_max', 'i', 3, (1, 50), 'Selection Task Actions', 'the most actions a filtered selection task may need'),
    ('D8-REVIT-PAIN-0044', 'workspace.switch_seconds', 'r', 1, (0, 60, False), 'Workspace Switch Time', 'the time in seconds within which a switch to another role workspace completes'),
    ('D8-REVIT-PAIN-0045', 'theme.min_contrast', 'r', 4.5, (1, 21, False), 'Theme Contrast Floor', 'the smallest contrast ratio between text and background that every theme must reach'),
    ('D8-REVIT-PAIN-0046', 'onboarding.min_sus_score', 'i', 80, (0, 100), 'Onboarding Usability Score', 'the lowest usability scale score out of one hundred that guided onboarding is meant to reach'),
    ('D8-REVIT-PAIN-0047', 'constraint.dead_ends_max', 'i', 0, (0, 1000), 'Constraint Dead Ends', 'the most tasks that end in a dead end at a constraint with no explanation'),
    ('D8-REVIT-PAIN-0048', 'massing.minutes', 'i', 10, (1, 600), 'Massing Time', 'the most minutes a push-pull massing study is meant to take to convert to elements'),
    ('D8-REVIT-PAIN-0049', 'browser.find_seconds', 'i', 3, (1, 600), 'Browser Find Time', 'the time in seconds within which a view is found in a searchable browser'),
    ('D8-REVIT-PAIN-0051', 'rebar.list_differences_max', 'i', 0, (0, 1000), 'Bar List Differences', 'the most bars whose bar list differs from the model'),
    ('D8-REVIT-PAIN-0052', 'route.success_percent', 'i', 95, (0, 100), 'Auto Route Success', 'the lowest share in percent of duct and pipe routes that the automatic router completes'),
    ('D8-REVIT-PAIN-0053', 'terrain.edit_min_fps', 'i', 20, (1, 240), 'Terrain Edit Frame Rate', 'the lowest frame rate editing a large terrain mesh is meant to hold'),
    ('D8-REVIT-PAIN-0055', 'graph.missing_nodes_max', 'i', 0, (0, 1000), 'Missing Graph Nodes', 'the most nodes that may go missing when an older graph is opened'),
    ('D8-REVIT-PAIN-0056', 'scripting.ui_coverage_percent', 'i', 100, (0, 100), 'Scripting Coverage', 'the share in percent of interface commands that the scripting interface covers'),
    ('D8-REVIT-PAIN-0057', 'walkthrough.min_fps', 'i', 30, (1, 240), 'Walkthrough Frame Rate', 'the lowest frame rate the built-in renderer holds on a walkthrough'),
    ('D8-REVIT-PAIN-0062', 'family.simplified_triangles', 'i', 5000, (1, 1000000), 'Simplified Triangle Budget', 'the most triangles a family may keep after automatic simplification on import'),
    ('D8-REVIT-PAIN-0063', 'tier.excluded_core_features_max', 'i', 10, (0, 1000), 'Entry Tier Exclusions', 'the most core features the entry-level tier may leave out'),
    ('D8-REVIT-REQ-0001', 'mac.cold_start_seconds', 'i', 10, (1, 600), 'Mac Cold Start Time', 'the longest time in seconds a cold start of the macOS build is meant to take'),
    ('D8-REVIT-REQ-0003', 'spelling.flag_latency_ms', 'i', 200, (1, 5000), 'Spelling Flag Latency', 'the time in milliseconds within which a misspelled word is flagged as the user types'),
    ('D8-REVIT-REQ-0018', 'checkout.close_mode', 'c', 'prompt', ['prompt', 'keep', 'release'], 'Modified Checkout On Close', 'what happens to modified checked-out elements when a model closes: the user is asked, they are kept, or they are released'),
    ('D8-REVIT-UX-0003', 'theme.apply_all_surfaces', 'b', True, None, 'Theme All Surfaces', 'whether one theme switch applies to every surface, ribbon, menus, dialogs and the drawing area'),
    ('D8-REVIT-UX-0005', 'command.find_seconds', 'i', 60, (1, 600), 'Command Find Time', 'the most seconds a beginner needs to find a command'),
    ('D8-REVIT-UX-0022', 'visibility.hide_scope', 'c', 'selection', ['selection', 'type'], 'Hide Scope', 'whether hide and isolate act on the selected elements or on all elements of their type'),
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
        test = "FamCensusOneHundredThirtyTwo" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredthirtytwo_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census132 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredthirtytwo_types.h"', "", "namespace fam_censusonehundredthirtytwo {", ""]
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
    D.append("}  // namespace fam_censusonehundredthirtytwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredthirtytwo_data.h through fam_censusonehundredthirtytwo_support.h.",
         '#include "data/fam_censusonehundredthirtytwo_data.h"', '#include "fam_censusonehundredthirtytwo_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredthirtytwo::"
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
        notes = "P2 census132 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredthirtytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthirtytwo.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthirtytwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthirtytwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredthirtytwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
