#!/usr/bin/env python3
"""Oracle generator of the census141 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfortyone_data.h, dino8-kernel/tests/extra/fam_censusonehundredfortyone_tests.cpp and
tools/xo/family_harness/censusonehundredfortyone_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 9700
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-AUTOCAD-PAIN-0001', 'largefile.frame_ms', 'i', 33, (1, 1000), 'Large File Frame Time', 'the longest frame time in milliseconds that pan, zoom and selection are meant to hold on a very large file'),
    ('D8-AUTOCAD-PAIN-0005', 'clean.undo_steps', 'i', 1, (1, 10), 'Clean Command Undo Steps', 'the number of undo steps that revert one clean command removing proxies, unused styles, registered applications and hidden data'),
    ('D8-AUTOCAD-PAIN-0010', 'journal.restore_loss_max', 'i', 0, (0, 100), 'Session Restore Loss', 'the most edits that may be lost when the continuous journal restores a session after a fault'),
    ('D8-AUTOCAD-PAIN-0013', 'mac.beta_test_lag_days', 'i', 14, (0, 365), 'Mac Beta Test Lag', 'the most days after a new macOS beta appears before the program is tested against it'),
    ('D8-AUTOCAD-PAIN-0019', 'platform.feature_gap_max', 'i', 0, (0, 1000), 'Platform Feature Gap', 'the most commands that one platform edition may lack compared with the others'),
    ('D8-AUTOCAD-PAIN-0020', 'uninstall.residue_files_max', 'i', 0, (0, 1000), 'Uninstall Residue', 'the most files left on the machine after an uninstall'),
    ('D8-AUTOCAD-PAIN-0021', 'plan.pause_months_max', 'i', 6, (1, 24), 'Plan Pause Length', 'the longest number of months a monthly plan can be paused'),
    ('D8-AUTOCAD-PAIN-0023', 'licence.lapsed_file_access', 'c', 'edit', ('view', 'edit', 'none'), 'Lapsed Licence File Access', 'what a person can still do with their files after a licence term ends'),
    ('D8-AUTOCAD-PAIN-0028', 'import.loose_annotation_max', 'i', 0, (0, 1000), 'Loose Annotation After Import', 'the most dimensions or leaders that may arrive as loose lines and text instead of live annotation'),
    ('D8-AUTOCAD-PAIN-0029', 'extension.compat_releases', 'i', 3, (1, 50), 'Extension Compatibility Span', 'the number of releases over which the scripting and plug-in interface stays compatible'),
    ('D8-AUTOCAD-PAIN-0034', 'leader.reevaluate_on_edit', 'b', True, (), 'Leader Re-evaluation', 'whether a parametric leader is evaluated again on every edit'),
    ('D8-AUTOCAD-PAIN-0036', 'draworder.saved_scope', 'c', 'all', ('model', 'layout', 'block', 'all'), 'Saved Display Order Scope', 'which containers keep an explicit saved display order across save, open, insert and reset'),
    ('D8-AUTOCAD-PAIN-0038', 'defects.fix_window_days', 'i', 90, (1, 365), 'Known Defect Fix Window', 'the most days within which a confirmed defect is fixed or scheduled'),
    ('D8-AUTOCAD-PAIN-0043', 'grip.drift_mm', 'r', 0.01, (0, 10, True), 'Grip Drift Limit', 'the largest distance in millimetres, above zero, that a grip may sit away from the object it belongs to'),
    ('D8-AUTOCAD-PAIN-0048', 'community.lost_posts_max', 'i', 0, (0, 1000), 'Lost Community Posts', 'the most shared solutions that may be lost when posts are removed'),
    ('D8-AUTOCAD-PAIN-0049', 'help.language_gap_max', 'i', 0, (0, 50), 'Help Language Gap', 'the most shipped interface languages that may lack the assistant and help at launch'),
    ('D8-AUTOCAD-PAIN-0050', 'collab.editors_max', 'i', 10, (1, 200), 'Simultaneous Editors', 'the number of people who can edit one drawing at the same time'),
    ('D8-AUTOCAD-REQ-0003', 'ideas.reply_days', 'i', 14, (1, 90), 'Idea Reply Time', 'the most days before the team replies to an idea on the public idea board'),
    ('D8-AUTOCAD-REQ-0006', 'block.visibility_sets_max', 'i', 64, (1, 1000), 'Block Visibility Sets', 'the most independent visibility sets one block may hold'),
    ('D8-AUTOCAD-REQ-0016', 'fonts.embed_mode', 'c', 'used', ('off', 'used', 'all'), 'Font Embedding Mode', 'which fonts a drawing carries with it so that shared drawings look the same everywhere'),
    ('D8-AUTOCAD-REQ-0017', 'installer.shared_downgrade', 'b', False, (), 'Shared Component Downgrade', 'whether an install may replace a shared component by an older version'),
    ('D8-AUTOCAD-UX-0001', 'layout.kept_on_update', 'b', True, (), 'Layout Kept On Update', 'whether the layout a person picked is kept when the program is updated'),
    ('D8-AUTOCAD-UX-0002', 'commandsearch.find_seconds', 'r', 5, (0, 60, False), 'Command Search Time', 'the time in seconds within which a newcomer finds a named command'),
    ('D8-AUTOCAD-UX-0007', 'display.scale_percent_max', 'i', 400, (100, 800), 'Display Scale Ceiling', 'the largest display scale in percent at which the interface stays crisp'),
    ('D8-AUTOCAD-UX-0010', 'workspace.reshape_seconds', 'i', 30, (1, 600), 'Workspace Reshape Time', 'the most seconds a person needs to reshape the interface into a personal workspace'),
    ('D8-AUTOCAD-UX-0011', 'print.preview_first', 'b', True, (), 'Print Preview First', 'whether the print dialog shows the final output before anything is sent'),
    ('D8-AUTOCAD-UX-0017', 'assist.mode', 'c', 'request', ('off', 'request', 'suggest'), 'Assistance Mode', 'whether optional help is off, given on request or offered as suggestions'),
    ('D8-AUTOCAD-UX-0018', 'history.keep_days', 'i', 365, (1, 3650), 'Change History Length', 'the number of days for which the record of who changed what and when is kept'),
    ('D8-AUTOCAD-UX-0021', 'error.dead_ends_max', 'i', 0, (0, 1000), 'Error Dead Ends', 'the most errors that may end without a stated next step'),
    ('D8-AUTOCAD-UX-0024', 'panel.state_remembered', 'b', True, (), 'Panel State Remembered', 'whether a panel remembers its state between sessions'),
    ('D8-AUTOCAD-UX-0025', 'signin.prompts_max', 'i', 1, (0, 10), 'Sign-in Prompt Limit', 'the most sign-in prompts per session when a sign-in already exists'),
    ('D8-AUTOCAD-UX-0026', 'help.search_ms', 'i', 200, (1, 5000), 'Help Search Time', 'the time in milliseconds within which a search of the offline help answers'),
    ('D8-ARCHICAD-PAIN-0021', 'dimension.text_position_kept', 'b', True, (), 'Dimension Text Position Kept', 'whether the position of dimension text persists through model edits and reloads'),
    ('D8-ARCHICAD-PAIN-0031', 'library.verify_before_save', 'b', True, (), 'Library Verify Before Save', 'whether used library content is bundled and verified before a project is saved'),
    ('D8-ARCHICAD-PAIN-0048', 'pricing.published_years', 'i', 3, (1, 10), 'Published Price Years', 'the number of years ahead for which prices are published'),
    ('D8-ARCHICAD-PAIN-0050', 'pricing.median_percent_max', 'i', 100, (1, 200), 'Price Against Median', 'the highest price in percent of the market median for the plan with the full toolset'),
    ('D8-ARCHICAD-PAIN-0052', 'terms.notice_days', 'i', 180, (0, 730), 'Adverse Change Notice', 'the fewest days of notice given before an adverse change of terms'),
    ('D8-ARCHICAD-REQ-0012', 'canvas.colour_independent', 'b', True, (), 'Canvas Colour Independent', 'whether the canvas colours follow their own setting instead of the interface theme'),
    ('D8-ARCHICAD-REQ-0028', 'roadmap.update_days', 'i', 30, (1, 365), 'Roadmap Update Interval', 'the most days between updates of the public roadmap with item status'),
    ('D8-ARCHICAD-REQ-0040', 'label.overlaps_max', 'i', 0, (0, 1000), 'Label Overlap Limit', 'the most overlapping labels left after automatic placement'),
    ('D8-ARCHICAD-REQ-0041', 'dimension.second_unit', 'c', 'none', ('none', 'millimetre', 'centimetre', 'metre', 'inch', 'foot'), 'Second Dimension Unit', 'the second unit shown on a dimension beside the first one'),
    ('D8-ARCHICAD-UX-0006', 'commandbar.autocomplete_chars', 'i', 2, (1, 10), 'Command Bar Autocomplete', 'the number of typed characters after which the command bar offers completions'),
    ('D8-ARCHICAD-UX-0019', 'window.snap_distance_px', 'i', 12, (0, 100), 'Window Snap Distance', 'the distance in pixels within which a floating window snaps to an edge or another window'),
    ('D8-ARCHICAD-UX-0032', 'tips.first_model_minutes', 'i', 30, (1, 240), 'First Model Time', 'the most minutes in which guided tips are meant to bring a new user to a first model'),
    ('D8-SKETCHUP-PAIN-0014', 'licence.update_months', 'i', 12, (0, 120), 'Paid Update Period', 'the number of months of updates that an optional paid update period covers'),
    ('D8-SKETCHUP-PAIN-0034', 'autosave.interval_seconds', 'i', 60, (1, 3600), 'Continuous Save Interval', 'the longest time in seconds between two continuous saves of an open session'),
    ('D8-SKETCHUP-PAIN-0043', 'cloudsave.retry_max', 'i', 3, (0, 20), 'Cloud Save Retries', 'the most automatic retries of a failed cloud save before a message is shown'),
    ('D8-SKETCHUP-PAIN-0046', 'modelling.failed_residue_max', 'i', 0, (0, 100), 'Failed Operation Residue', 'the most changes left in the model after a failed or cancelled modelling operation'),
    ('D8-SKETCHUP-PAIN-0047', 'renderer.frame_drift_percent', 'r', 5, (1, 100, False), 'Frame Time Drift', 'how far in percent, at least one, the frame time of the renderer may grow over the life of a session'),
    ('D8-SKETCHUP-PAIN-0052', 'content.triangles_max', 'i', 1000000, (1000, 100000000), 'Asset Triangle Limit', 'the most triangles an asset from the content library may hold before it is flagged'),
    ('D8-SKETCHUP-UX-0121', 'demo.seconds_max', 'i', 30, (5, 600), 'Demonstration Length', 'the longest length in seconds of a short in-app demonstration of an advanced tool'),
    ('D8-ENSCAPE-PAIN-0005', 'renderer.safe_path_on_fault', 'b', True, (), 'Safe Path On Fault', 'whether the renderer switches to a safe path when a feature misbehaves'),
    ('D8-ENSCAPE-PAIN-0011', 'material.edit_apply_ms', 'i', 100, (1, 5000), 'Material Edit Apply Time', 'the longest time in milliseconds within which a material edit shows in the render window'),
    ('D8-ENSCAPE-PAIN-0012', 'livelink.update_ms', 'i', 1000, (1, 60000), 'Live Link Update Time', 'the longest time in milliseconds within which an edit in the host shows in the render'),
    ('D8-ENSCAPE-REQ-0002', 'actors.min_fps', 'i', 30, (1, 240), 'Animated People Frame Rate', 'the lowest frame rate that scenes with animated people and vehicles are meant to hold'),
    ('D8-ENSCAPE-UX-0001', 'start.clicks_to_image', 'i', 1, (1, 10), 'Clicks To First Image', 'the most clicks from a first start to a first good image'),
    ('D8-ENSCAPE-UX-0004', 'preview.first_frame_ms', 'i', 500, (1, 10000), 'First Preview Frame Time', 'the longest time in milliseconds before the first refinement step of the preview shows'),
    ('D8-FORMA-PAIN-0013', 'install.admin_rights', 'b', False, (), 'Admin Rights For Install', 'whether installing the add-in needs administrator rights'),
    ('D8-FORMA-PAIN-0014', 'layers.nesting_depth_max', 'i', 16, (1, 100), 'Nested Layer Depth', 'the deepest nesting of layers that maps to categories and building types one to one'),
    ('D8-FORMA-PAIN-0028', 'gis.stream_batch', 'i', 10000, (1, 1000000), 'GIS Stream Batch', 'the number of features of one batch when a GIS layer is streamed'),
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
        test = "FamCensusOneHundredFortyOne" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredfortyone_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortyone.py - do not edit; regenerate with the script.",
         "// Case tables of the census141 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredfortyone_types.h"', "", "namespace fam_censusonehundredfortyone {", ""]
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
    D.append("}  // namespace fam_censusonehundredfortyone")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortyone.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfortyone_data.h through fam_censusonehundredfortyone_support.h.",
         '#include "data/fam_censusonehundredfortyone_data.h"', '#include "fam_censusonehundredfortyone_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredfortyone::"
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
        notes = "P2 census141 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredfortyone_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfortyone.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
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
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfortyone_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfortyone_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfortyone_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    hp = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "crossprogram_limit_settings_censusonehundredfortyone.h")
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
