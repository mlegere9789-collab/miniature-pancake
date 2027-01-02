#!/usr/bin/env python3
"""Oracle generator of the census138 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthirtyeight_data.h, dino8-kernel/tests/extra/fam_censusonehundredthirtyeight_tests.cpp and
tools/xo/family_harness/censusonehundredthirtyeight_rows.json. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below, typed here from the Register row texts (what each setting is, its kind, default and bounds are my own
definitions, not values of any other program). All expected values come from the small Python model in this file: a regular-expression
grammar for each kind present in this batch (switch words, a word list, a whole number, a decimal real), the bounds, the canonical spelling,
the "key=value" line format, and a journal model for undo and redo. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 1000
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-REVIT-PAIN-0054', 'graph.memory_limit_mb', 'i', 2048, (64, 65536), 'Graph Memory Limit', 'the most memory in megabytes that one run of a visual graph may use before it stops itself'),
    ('D8-REVIT-PAIN-0059', 'link.tree_depth_max', 'i', 8, (1, 32), 'Link Tree Depth', 'the deepest level of nested links that the single link tree lists'),
    ('D8-REVIT-PAIN-0060', 'import.estimate_error_percent', 'r', 10, (0, 100, True), 'Import Cost Estimate Error', 'how far in percent the import cost shown before an import may differ from the measured cost'),
    ('D8-REVIT-PAIN-0061', 'profiler.top_list_length', 'i', 20, (1, 1000), 'Profiler List Length', 'how many of the costliest links, families, views, warnings and add-ons the model profiler lists'),
    ('D8-REVIT-REQ-0002', 'pattern.preview_scale', 'r', 1, (0.01, 100, False), 'Pattern Preview Scale', 'the scale factor at which the live preview of a hatch pattern is drawn'),
    ('D8-REVIT-REQ-0004', 'parallel.worker_count', 'i', 8, (1, 256), 'Parallel Worker Count', 'the number of cores that regeneration, schedule updates and exports use in parallel'),
    ('D8-REVIT-REQ-0005', 'theme.menu_contrast', 'r', 4.5, (1, 21, False), 'Menu Contrast Floor', 'the smallest contrast ratio between text and background that menus and dialogs of a theme must reach'),
    ('D8-REVIT-REQ-0006', 'workspace.saved_max', 'i', 16, (1, 100), 'Saved Workspace Limit', 'the most role-based workspaces a user may save'),
    ('D8-REVIT-REQ-0007', 'wall.tilt_limit_degrees', 'r', 30, (0, 90, True), 'Wall Tilt Limit', 'the largest angle in degrees from the vertical to which a wall may be sloped or tilted'),
    ('D8-REVIT-REQ-0008', 'railing.baluster_spacing_mm', 'r', 100, (1, 1000, False), 'Baluster Spacing', 'the distance in millimetres between balusters along a railing path'),
    ('D8-REVIT-REQ-0009', 'stair.stringer_count', 'i', 2, (0, 6), 'Stair Stringer Count', 'the number of stringers a parametric stair carries'),
    ('D8-REVIT-REQ-0010', 'format.rules_per_column_max', 'i', 8, (1, 64), 'Format Rules Per Column', 'the most conditional format rules that one schedule column may carry'),
    ('D8-REVIT-REQ-0011', 'schedule.formula_chain_max', 'i', 5, (1, 32), 'Schedule Formula Chain', 'the longest chain of schedule formulas in which one result drives the next'),
    ('D8-REVIT-REQ-0012', 'legend.rotation_step_degrees', 'i', 15, (1, 90), 'Legend Rotation Step', 'the angle step in degrees at which a component in a legend is rotated'),
    ('D8-REVIT-REQ-0013', 'filter.override_source', 'c', 'filter', ['filter', 'template', 'view'], 'Filter Override Source', 'where the graphic overrides of a filter are stored: on the filter itself, in the template or in the view'),
    ('D8-REVIT-REQ-0014', 'linked.override_scope', 'c', 'element', ['model', 'element'], 'Linked Override Scope', 'whether a filter override on a linked model acts on the whole linked model or on the elements inside it'),
    ('D8-REVIT-REQ-0015', 'template.multi_edit_max', 'i', 10, (1, 100), 'Multi Template Edit Limit', 'the most view templates that may be edited together in one step'),
    ('D8-REVIT-REQ-0016', 'leader.snap_angle_degrees', 'i', 15, (1, 90), 'Leader Snap Angle', 'the angle step in degrees to which a tag leader snaps'),
    ('D8-REVIT-REQ-0017', 'tag.min_gap_mm', 'r', 2, (0, 50, False), 'Tag Minimum Gap', 'the smallest gap in millimetres that automatic tag placement leaves between two tags'),
    ('D8-REVIT-REQ-0019', 'option.concurrent_editors_max', 'i', 10, (1, 100), 'Option Editor Limit', 'the most people who may edit elements inside one design option at the same time'),
    ('D8-REVIT-REQ-0021', 'export.remember_scope', 'c', 'project', ['project', 'user', 'none'], 'Export Memory Scope', 'whether the export dialog remembers its settings per project, per user or not at all'),
    ('D8-REVIT-REQ-0022', 'dwg.sheets_per_file', 'i', 1, (1, 500), 'Sheets Per DWG File', 'the number of sheets written into one multi-sheet DWG file'),
    ('D8-REVIT-REQ-0023', 'linked.sheet_export_enabled', 'b', True, None, 'Linked Sheet Export', 'whether sheets that live in a linked model may be printed and exported from the host project'),
    ('D8-REVIT-REQ-0024', 'rebar.split_length_mm', 'i', 12000, (1000, 24000), 'Bar Split Length', 'the length in millimetres at which automatic bar splitting cuts a bar'),
    ('D8-REVIT-REQ-0025', 'rebar.shape_library', 'c', 'metric', ['metric', 'imperial', 'custom'], 'Bar Shape Library', 'which national shape-code library the bar shape list is taken from: metric, imperial or a user-defined one'),
    ('D8-REVIT-REQ-0026', 'curtain.mullion_segments', 'i', 16, (2, 512), 'Curved Mullion Segments', 'the number of segments that approximate a truly curved mullion or panel edge'),
    ('D8-REVIT-REQ-0027', 'wall.independent_faces', 'b', False, None, 'Independent Curved Wall Faces', 'whether the top and bottom faces of a curved wall may slope independently of each other'),
    ('D8-REVIT-REQ-0028', 'sweep.path_chain_max', 'i', 32, (1, 1000), 'Sweep Path Chain Length', 'the most curves that one chained sweep or blend path may consist of'),
    ('D8-REVIT-REQ-0029', 'family.types_editor_modal', 'b', False, None, 'Modal Types Editor', 'whether the family types editor blocks the rest of the interface while it is open'),
    ('D8-REVIT-REQ-0030', 'family.type_choices_max', 'i', 20, (1, 500), 'Family Type Choices', 'the most nested families that one family-type parameter may offer'),
    ('D8-REVIT-REQ-0031', 'parameter.help_text_max_chars', 'i', 200, (0, 2000), 'Parameter Help Length', 'the most characters of help text that one family parameter may carry'),
    ('D8-REVIT-REQ-0033', 'parameter.family_only_warnings', 'b', False, None, 'Family Only Binding Warnings', 'whether a family-only parameter raises a warning about project binding'),
    ('D8-REVIT-REQ-0036', 'dimension.override_policy', 'c', 'keep', ['keep', 'clear', 'ask'], 'Dimension Override Policy', 'what happens to a dimension text override when its reference changes: it is kept, cleared or the user is asked'),
    ('D8-REVIT-REQ-0037', 'dimension.snap_tolerance_px', 'i', 8, (1, 50), 'Dimension Snap Distance', 'the distance in pixels within which a dimension pick snaps to a candidate point'),
    ('D8-REVIT-REQ-0038', 'constraint.equality_always', 'b', True, None, 'Equality Toggle Always Offered', 'whether the equality constraint is offered on every temporary dimension'),
    ('D8-REVIT-REQ-0041', 'linked.select_similar_enabled', 'b', True, None, 'Linked Select Similar', 'whether multi-select and select-similar work on elements inside a linked model'),
    ('D8-REVIT-REQ-0042', 'browser.dock_count_max', 'i', 4, (1, 16), 'Docked Browser Limit', 'the most browsers that may be docked in one window'),
    ('D8-REVIT-REQ-0044', 'tier.entry_filter_overrides', 'b', True, None, 'Entry Tier Filter Overrides', 'whether the entry-level tier allows view filter overrides'),
    ('D8-REVIT-REQ-0046', 'ifc.extrusion_tolerance_mm', 'r', 0.01, (0, 10, True), 'Extrusion Export Tolerance', 'the largest deviation in millimetres with which a solid may still be exported as an extrusion instead of a boundary representation'),
    ('D8-REVIT-UX-0001', 'workspace.command_groups_max', 'i', 12, (1, 100), 'Command Group Limit', 'the most command groups that one role-based workspace may hold'),
    ('D8-REVIT-UX-0002', 'theme.tone_step', 'i', 3, (0, 10), 'Theme Tone Step', 'the step from 0 to 10 of the user setting for the tone of a theme'),
    ('D8-REVIT-UX-0006', 'browser.saved_organisations_max', 'i', 20, (1, 200), 'Saved Browser Organisations', 'the most saved organisations of the project browser'),
    ('D8-REVIT-UX-0007', 'request.release_link_days', 'i', 30, (1, 365), 'Release Link Time', 'the most days after a request ships until its release link is shown'),
    ('D8-REVIT-UX-0008', 'properties.pinned_max', 'i', 10, (0, 100), 'Pinned Property Limit', 'the most properties that may be pinned to the top of a properties list'),
    ('D8-REVIT-UX-0009', 'selection.filter_bar_mode', 'c', 'compact', ['off', 'compact', 'full'], 'Selection Filter Bar', 'how much of the selection filter bar is shown: none, a compact form or the full form'),
    ('D8-REVIT-UX-0010', 'types_editor.live_link', 'b', True, None, 'Types Editor Live Link', 'whether the family types editor follows the family view live while it stays open'),
    ('D8-REVIT-UX-0011', 'interface.scale_percent', 'i', 100, (50, 400), 'Interface Scale', 'the user-set scale of the interface in percent'),
    ('D8-REVIT-UX-0012', 'warning.words_max', 'i', 25, (1, 200), 'Warning Wording Length', 'the most words of a warning message before its detail text begins'),
    ('D8-REVIT-UX-0013', 'routing.failure_report', 'c', 'cause', ['cause', 'fix', 'manual'], 'Routing Failure Report', 'what a routing failure message leads with: the cause, a proposed fix or the manual fallback'),
    ('D8-REVIT-UX-0014', 'visibility.source_display', 'b', True, None, 'Visibility Source Display', 'whether each visibility item shows which template or view controls it'),
    ('D8-REVIT-UX-0015', 'schedule.header_rotation_degrees', 'i', 0, (0, 90), 'Schedule Header Rotation', 'the angle in degrees at which schedule column headers are rotated'),
    ('D8-REVIT-UX-0016', 'export.dialog_remember', 'b', True, None, 'Export Dialog Memory', 'whether the single export dialog remembers all of its settings per project'),
    ('D8-REVIT-UX-0020', 'annotation.snap_distance_mm', 'r', 2, (0, 100, True), 'Annotation Snap Distance', 'the distance in millimetres within which an annotation snaps to an alignment guide'),
    ('D8-REVIT-UX-0023', 'context_menu.scope_default', 'c', 'type', ['category', 'family', 'type', 'instance'], 'Context Menu Scope', 'which level the context menu acts on first: category, family, type or instance'),
    ('D8-REVIT-UX-0024', 'ribbon.reset_enabled', 'b', True, None, 'Ribbon Reset Offered', 'whether a single reset action for the ribbon state is offered'),
    ('D8-REVIT-UX-0025', 'icons.set', 'c', 'line', ['line', 'solid', 'duotone'], 'Icon Set', 'which of the skinnable icon sets the interface draws'),
    ('D8-REVIT-UX-0026', 'parameter.groups_max', 'i', 30, (1, 200), 'Parameter Group Limit', 'the most groups that a family author may sort parameters into'),
    ('D8-REVIT-UX-0028', 'teamwork.presence_seconds', 'i', 5, (1, 300), 'Presence Refresh Time', 'the seconds between refreshes of the presence and ownership display'),
    ('D8-REVIT-UX-0030', 'dimension.text_offset_mm', 'r', 3, (0, 500, False), 'Dimension Text Offset', 'the distance in millimetres at which small dimension text may be placed away from its line'),
    ('D8-REVIT-UX-0031', 'feedback.vote_limit', 'i', 10, (1, 1000), 'Votes Per User', 'the most votes that one user may hold on requests at the same time'),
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
        test = "FamCensusOneHundredThirtyEight" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredthirtyeight_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance_of(kind):
    base = "canonical text and refusal of every offer compared exactly"
    if kind == "r":
        return {"class": "EXACT", "threshold": base + "; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}
    if kind == "i":
        return {"class": "EXACT", "threshold": base + "; both sides of every bound are offered"}
    return {"class": "EXACT", "threshold": base}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyeight.py - do not edit; regenerate with the script.",
         "// Case tables of the census138 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredthirtyeight_types.h"', "", "namespace fam_censusonehundredthirtyeight {", ""]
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
    D.append("}  // namespace fam_censusonehundredthirtyeight")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyeight.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredthirtyeight_data.h through fam_censusonehundredthirtyeight_support.h.",
         '#include "data/fam_censusonehundredthirtyeight_data.h"', '#include "fam_censusonehundredthirtyeight_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredthirtyeight::"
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
        notes = "P2 census138 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredthirtyeight_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthirtyeight.py (oracle: a Python model of the setting kinds: switch, word list, whole number, decimal real, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance_of(r["spec"][2]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthirtyeight_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthirtyeight_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredthirtyeight_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
