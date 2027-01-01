#!/usr/bin/env python3
"""Oracle generator of the census142 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfortytwo_data.h, dino8-kernel/tests/extra/fam_censusonehundredfortytwo_tests.cpp and
tools/xo/family_harness/censusonehundredfortytwo_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 7830
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-RHINO-PAIN-0007', 'release.crash_rate_rise_percent', 'r', 0, (0, 100, False), 'Crash Rate Rise Limit', 'the largest rise in percent of the crash rate on any supported operating system over the previous build that a build may show before it is blocked'),
    ('D8-RHINO-PAIN-0015', 'release.slowdown_percent', 'r', 0, (0, 100, False), 'Release Slowdown Limit', 'the largest slowdown in percent of frame rate, transform time or command latency over the previous build that a release may show'),
    ('D8-RHINO-PAIN-0020', 'render.refine_interval_ms', 'i', 250, (10, 10000), 'Preview Refine Interval', 'the time in milliseconds between two refinement updates of the path tracer while the raster preview stays interactive'),
    ('D8-RHINO-PAIN-0025', 'drawing.view_update_seconds', 'i', 5, (1, 600), 'Drawing View Update Time', 'the time in seconds within which a two-dimensional view is updated from the cached hidden-line result'),
    ('D8-RHINO-PAIN-0026', 'reference.load_mode', 'c', 'lazy', ['eager', 'lazy'], 'Reference Load Mode', 'whether referenced files are loaded at once or only when they are needed'),
    ('D8-RHINO-PAIN-0033', 'tolerance.working_mm', 'r', 0.001, (0, 1000, True), 'Working Tolerance', 'the working tolerance in millimetres that an operation uses and reports'),
    ('D8-RHINO-PAIN-0037', 'offset.distance_error_mm', 'r', 0.0001, (0, 1, True), 'Offset Distance Error', 'the largest error in millimetres of the distance of an offset curve from its source'),
    ('D8-RHINO-PAIN-0041', 'loft.seam_alignment', 'c', 'automatic', ['automatic', 'manual', 'off'], 'Loft Seam Alignment', 'whether the seams and directions of the sections of a loft are aligned automatically, by hand or not at all'),
    ('D8-RHINO-PAIN-0046', 'subd.crease_levels', 'i', 3, (1, 10), 'Crease Levels', 'the number of crease sharpness levels a subdivision edge may carry'),
    ('D8-RHINO-PAIN-0047', 'remesh.keep_detail_percent', 'i', 50, (0, 100), 'Remesh Detail Share', 'the share in percent of the detail of the source surface that a retopology keeps'),
    ('D8-RHINO-PAIN-0051', 'pdf.font_embedding', 'c', 'subset', ['subset', 'full', 'none'], 'PDF Font Embedding', 'whether fonts in PDF output are embedded as subsets, as whole fonts or not at all'),
    ('D8-RHINO-PAIN-0054', 'text.shaping_mode', 'c', 'complex', ['simple', 'complex'], 'Text Shaping Mode', 'whether text is laid out glyph by glyph or with full shaping and kerning for every script'),
    ('D8-RHINO-PAIN-0055', 'layerstate.restore_mode', 'c', 'exact', ['exact', 'visibility'], 'Layer State Restore', 'whether applying a layer state restores the whole hierarchy exactly or only the visibility of the layers'),
    ('D8-RHINO-PAIN-0058', 'undo.include_selection', 'b', True, None, 'Selection In Undo', 'whether selection and view changes are recorded in the same undo stack as edits'),
    ('D8-RHINO-PAIN-0059', 'undo.journal_append_only', 'b', True, None, 'Append Only Journal', 'whether the undo journal is append-only so that no command or paste can truncate it'),
    ('D8-RHINO-PAIN-0063', 'selection.visible_only', 'b', False, None, 'Visible Only Selection', 'whether window and crossing selection pick only what is visible in the current display mode'),
    ('D8-RHINO-PAIN-0064', 'gumball.invalid_edit_policy', 'c', 'refuse', ['refuse', 'repair', 'warn'], 'Gumball Invalid Edit', 'what happens to an interactive edit whose result would be invalid: it is refused, repaired or only warned about'),
    ('D8-RHINO-PAIN-0067', 'interface.icon_size_px', 'i', 24, (12, 64), 'Icon Size', 'the edge in pixels of the square interface icons at a scale of one hundred percent'),
    ('D8-RHINO-PAIN-0069', 'workspace.package_version', 'i', 1, (1, 20), 'Workspace Package Version', 'the version number of the portable file in which a complete workspace is exported'),
    ('D8-RHINO-PAIN-0070', 'display.scale_percent', 'i', 100, (50, 400), 'Monitor Scale', 'the scale in percent at which the interface is drawn on one monitor'),
    ('D8-RHINO-PAIN-0072', 'icon.render_dpi', 'i', 96, (72, 600), 'Icon Render Resolution', 'the resolution in dots per inch at which vector icons are rendered'),
    ('D8-RHINO-PAIN-0075', 'layout.platform_style', 'c', 'native', ['native', 'classic', 'unified'], 'Platform Layout Style', 'whether the window layout follows the platform, the older arrangement or one arrangement on every platform'),
    ('D8-RHINO-PAIN-0076', 'panels.group_floating', 'b', True, None, 'Group Floating Panels', 'whether floating panels appear under one application window entry'),
    ('D8-RHINO-PAIN-0078', 'onboarding.hint_level', 'c', 'contextual', ['off', 'contextual', 'guided'], 'Onboarding Hint Level', 'how much help a new user gets: none, hints in context or the full guided first hour'),
    ('D8-RHINO-PAIN-0079', 'command.browser_preview', 'b', True, None, 'Command Browser Preview', 'whether the command browser shows a preview of a command next to its entry'),
    ('D8-RHINO-PAIN-0080', 'aids.status_strip', 'c', 'plain', ['hidden', 'plain', 'detailed'], 'Aid Status Strip', 'how the strip of active drawing aids is shown: hidden, in plain language or with detail'),
    ('D8-RHINO-PAIN-0081', 'units.default_system', 'c', 'metric', ['metric', 'imperial'], 'Default Unit System', 'the unit system in which the units and tolerance guide starts a new file'),
    ('D8-RHINO-PAIN-0085', 'pricing.tier', 'c', 'standard', ['maker', 'standard', 'pro'], 'Pricing Tier', 'which priced tier a user holds: a low-cost maker tier, the standard tier or the professional tier'),
    ('D8-RHINO-PAIN-0087', 'licence.discovery_method', 'c', 'dns', ['dns', 'url', 'broadcast'], 'Licence Server Discovery', 'how a licence server is found: by name lookup, by an address given in advance or by a network broadcast'),
    ('D8-RHINO-PAIN-0089', 'licence.offline_days', 'i', 30, (0, 365), 'Offline Licence Days', 'the number of days that a signed local entitlement keeps the program fully working without a network'),
    ('D8-RHINO-PAIN-0091', 'preview.removal_notice_days', 'i', 90, (0, 730), 'Preview Removal Notice', 'the least number of days of notice given before a preview feature is removed'),
    ('D8-RHINO-PAIN-0092', 'ifc.schema', 'c', 'ifc4', ['ifc2x3', 'ifc4', 'ifc4x3'], 'Exchange Schema', 'the schema edition in which building information is read and written'),
    ('D8-RHINO-PAIN-0093', 'exchange.keep_identity', 'b', True, None, 'Keep Element Identity', 'whether parameters and element identity are carried through an exchange round trip'),
    ('D8-RHINO-PAIN-0094', 'file.save_down_versions', 'i', 2, (1, 10), 'Save Down Versions', 'the number of older file versions that a file can be saved down to'),
    ('D8-RHINO-PAIN-0098', 'install.update_channel', 'c', 'stable', ['stable', 'preview', 'frozen'], 'Update Channel', 'which updates an unattended install takes: stable ones, previews or none at all'),
    ('D8-RHINO-PAIN-0100', 'reference.pin_version', 'b', True, None, 'Pin Reference Version', 'whether a referenced file is pinned to the version that was placed'),
    ('D8-RHINO-PAIN-0101', 'block.nesting_mode', 'c', 'automatic', ['flatten', 'instance', 'automatic'], 'Nested Block Mode', 'whether nested blocks are flattened, kept as instances or chosen automatically by cost'),
    ('D8-RHINO-PAIN-0103', 'retopo.guide_curves_max', 'i', 16, (0, 256), 'Retopology Guide Limit', 'the most edge-flow guide curves that one retopology may use'),
    ('D8-RHINO-PAIN-0104', 'uv.pack_margin_px', 'i', 4, (0, 64), 'UV Pack Margin', 'the margin in pixels that automatic packing leaves between two texture islands'),
    ('D8-RHINO-PAIN-0105', 'render.max_bounces', 'i', 8, (1, 64), 'Path Tracer Bounces', 'the most bounces of a light ray in the production path tracer'),
    ('D8-RHINO-PAIN-0106', 'render.sun_sky_enabled', 'b', True, None, 'Realtime Sun And Sky', 'whether the real-time renderer in the model window draws sun and sky'),
    ('D8-RHINO-PAIN-0108', 'featuretree.rebuild_mode', 'c', 'anywhere', ['anywhere', 'forward'], 'Feature Rebuild Mode', 'whether an edit may be made anywhere in the feature tree or only at the end of it'),
    ('D8-RHINO-PAIN-0110', 'view.override_scope', 'c', 'view', ['view', 'detail', 'layout'], 'Override Scope', 'whether display and section overrides are stored per view, per detail or per layout'),
    ('D8-RHINO-PAIN-0112', 'sheetmetal.bend_factor_percent', 'r', 44, (10, 90, False), 'Bend Factor', 'the share in percent of the sheet thickness at which the neutral line of a bend lies'),
    ('D8-RHINO-PAIN-0113', 'gdt.datum_count_max', 'i', 3, (1, 8), 'Datum Limit', 'the most datum references one geometric tolerance frame may carry'),
    ('D8-RHINO-PAIN-0115', 'accessibility.high_contrast', 'b', False, None, 'High Contrast Theme', 'whether the high-contrast theme is switched on'),
    ('D8-RHINO-PAIN-0117', 'scan.feature_angle_degrees', 'r', 30, (5, 90, True), 'Scan Feature Angle', 'the smallest angle in degrees between two faces of a scan mesh for which a feature edge is detected'),
    ('D8-RHINO-UX-0034', 'snap.active_max', 'i', 1, (1, 8), 'Active Snap Limit', 'the most object snaps that are shown as active at the same time'),
    ('D8-RHINO-UX-0035', 'navigation.scheme', 'c', 'modern', ['classic', 'modern', 'turntable'], 'Navigation Scheme', 'which navigation scheme the viewport uses for orbit, pan and zoom'),
    ('D8-RHINO-UX-0040', 'display.shadow_quality', 'c', 'medium', ['low', 'medium', 'high'], 'Shadow Quality', 'the quality level of the shadows drawn in the viewport'),
    ('D8-RHINO-UX-0043', 'headset.drift_mm', 'r', 1, (0, 100, True), 'Headset Drift Limit', 'the largest drift in millimetres that the tracked motion of a six-degree headset may show'),
    ('D8-RHINO-UX-0051', 'save.recovery_interval_seconds', 'i', 60, (5, 3600), 'Recovery Save Interval', 'the time in seconds between two recovery saves of the open file'),
    ('D8-RHINO-UX-0052', 'update.staged_percent', 'i', 10, (1, 100), 'Staged Rollout Share', 'the share in percent of the users who receive an update in its first stage'),
    ('D8-RHINO-REQ-0013', 'origin.rebase_distance_m', 'i', 10000, (1, 1000000), 'Floating Origin Distance', 'the distance in metres from the origin beyond which display and picking move to a floating origin'),
    ('D8-RHINO-REQ-0020', 'purchase.term', 'c', 'perpetual', ['perpetual', 'annual', 'short'], 'Purchase Term', 'whether a licence is bought for good, for a year or for a short period'),
    ('D8-RHINO-REQ-0022', 'roadmap.release_interval_days', 'i', 30, (7, 365), 'Feature Release Interval', 'the number of days between two feature releases'),
    ('D8-RHINO-REQ-0045', 'layout.preset', 'c', 'default', ['default', 'classic', 'compact'], 'Layout Preset', 'which layout preset the window arrangement starts from'),
    ('D8-RHINO-REQ-0048', 'pointcloud.density_percent', 'i', 100, (1, 100), 'Point Cloud Density', 'the share in percent of the points of a cloud that a view draws'),
    ('D8-RHINO-REQ-0050', 'fillet.kind', 'c', 'constant', ['constant', 'variable', 'setback', 'corner'], 'Fillet Kind', 'which kind of fillet is made: constant radius, variable radius, with a setback or at a corner'),
    ('D8-RHINO-REQ-0051', 'trim.mode', 'c', 'normal', ['normal', 'view', 'planar'], 'Trim Mode', 'whether a trim cuts along the surface normal, along the view direction or along a planar pull'),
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
        test = "FamCensusOneHundredFortyTwo" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredfortytwo_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census142 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredfortytwo_types.h"', "", "namespace fam_censusonehundredfortytwo {", ""]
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
    D.append("}  // namespace fam_censusonehundredfortytwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfortytwo_data.h through fam_censusonehundredfortytwo_support.h.",
         '#include "data/fam_censusonehundredfortytwo_data.h"', '#include "fam_censusonehundredfortytwo_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredfortytwo::"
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
        notes = "P2 census142 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredfortytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfortytwo.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfortytwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfortytwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfortytwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
