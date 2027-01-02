#!/usr/bin/env python3
"""Oracle generator of the census126 family: typed render, review and site settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwentysix_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwentysix_tests.cpp and
tools/xo/family_harness/censusonehundredtwentysix_rows.json. `--check` fails when a committed output differs.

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
P = ""
SPLIT0 = 7700
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
SPEC = []
EFFECT = {}
TOKEN = {}

# (row suffix, key, kind, default, params): Dino 8's own definitions taken from the meaning of each row text.
_T = [
    ("D8-ENSCAPE-PAIN-0016", "section.removed_geometry_blocks_light", "b", False, None, "section lighting choice", "whether geometry removed by a section still lights and shadows the scene"),
    ("D8-ENSCAPE-PAIN-0036", "licence.offline_grace_days", "i", 30, (1, 365), "offline grace period", "how many days the program keeps working offline after a sign-in"),
    ("D8-ENSCAPE-PAIN-0030", "licence.renewal_reminder_days", "i", 14, (1, 90), "renewal reminder lead time", "how many days before a renewal the reminder is sent"),
    ("D8-ENSCAPE-PAIN-0031", "support.first_response_hours", "i", 4, (1, 72), "support first-answer target", "the business hours within which a support request is first answered"),
    ("D8-ENSCAPE-PAIN-0028", "licence.perpetual_option", "b", True, None, "perpetual licence option", "whether a perpetual licence is offered next to a subscription"),
    ("D8-ENSCAPE-PAIN-0015", "lighting.quality_level", "c", "medium", ["low", "medium", "high", "converged_reference"], "lighting quality dial", "how many light bounces the lighting quality dial asks for, up to a converged reference"),
    ("D8-ENSCAPE-PAIN-0014", "render.final_mode", "c", "live", ["live", "progressive_reference"], "final image mode", "whether the final image comes from the real-time view or from the progressive reference mode"),
    ("D8-ENSCAPE-PAIN-0001", "navigation.adaptive_resolution", "b", True, None, "adaptive resolution during navigation", "whether the render resolution is lowered gradually while the camera moves"),
    ("D8-ENSCAPE-PAIN-0002", "memory.video_budget_percent", "i", 80, (10, 100), "video memory budget", "the share of video memory, in percent, that textures and geometry may use before they are paged"),
    ("D8-ENSCAPE-UX-0002", "link.update_budget_ms", "i", 500, (1, 999), "live link update budget", "the longest time in milliseconds a model change may take to appear in the render"),
    ("D8-ENSCAPE-UX-0012", "window.layout_mode", "c", "docked", ["docked", "floating", "multi_monitor"], "render window layout", "whether the render window is docked, floating or spread over several monitors"),
    ("D8-ENSCAPE-PAIN-0034", "assets.download_retries", "i", 3, (0, 10), "asset download retries", "how many times a failed asset download is retried in the background before a placeholder is shown"),
    ("D8-ENSCAPE-PAIN-0032", "share.upload_chunk_kb", "i", 1024, (64, 65536), "share upload chunk size", "the size in kilobytes of each resumable chunk of an upload"),
    ("D8-ENSCAPE-PAIN-0035", "wind.animate_imported_plants", "b", True, None, "wind animation of imported plants", "whether imported plants that carry leaf or branch data move in the wind"),
    ("D8-ENSCAPE-REQ-0011", "scatter.max_slope_degrees", "r", 35.0, (0.0, 90.0, True), "scatter slope limit", "the steepest surface slope in degrees (above zero) on which scattered assets are placed"),
    ("D8-ENSCAPE-REQ-0001", "light.dim_level", "r", 1.0, (0.0, 1.0, False), "light dimming level", "the fraction of full brightness a light or emissive object shines with"),
    ("D8-ENSCAPE-PAIN-0010", "window.watchdog_seconds", "i", 30, (5, 600), "render window watchdog", "how many seconds a render window may stay stuck before it is restarted"),
    ("D8-ENSCAPE-PAIN-0003", "runtime.recover_device_loss", "b", True, None, "graphics device loss recovery", "whether the renderer rebuilds its resources after a graphics device loss and keeps the session"),
    ("D8-ENSCAPE-PAIN-0009", "update.channel", "c", "stable", ["stable", "beta", "nightly"], "update channel", "which staged channel the program takes its updates from"),
    ("D8-ENSCAPE-PAIN-0033", "import.optimise_heavy_meshes", "b", True, None, "heavy mesh optimisation on import", "whether heavy meshes are simplified when a third-party model is imported"),
    ("D8-ENSCAPE-UX-0005", "library.auto_optimise", "b", True, None, "library auto optimisation", "whether a model dropped into the custom library is optimised automatically"),
    ("D8-FORMA-PAIN-0005", "traffic.default_volume_per_day", "i", 5000, (0, 1000000), "assumed traffic volume", "the editable vehicles per day assumed for a road whose volume is missing"),
    ("D8-FORMA-PAIN-0002", "wind.comfort_criterion", "c", "lawson", ["nen_8100", "lawson", "davenport"], "wind comfort criterion", "which named wind comfort criterion the analysis applies"),
    ("D8-FORMA-PAIN-0018", "context.flag_estimated_heights", "b", True, None, "estimated height flag", "whether estimated context building heights are flagged"),
    ("D8-FORMA-PAIN-0019", "terrain.reseat_buildings", "b", True, None, "automatic building re-seating", "whether every building is set back onto the terrain after a terrain edit"),
    ("D8-FORMA-PAIN-0020", "streaming.tile_size_m", "i", 500, (50, 5000), "streaming tile size", "the edge length in metres of the tiles used to stream a large site"),
    ("D8-FORMA-PAIN-0022", "memory.limit_mb", "i", 4096, (256, 65536), "project memory bound", "the memory in megabytes a large project may use"),
    ("D8-FORMA-PAIN-0003", "analysis.progressive_refine", "b", True, None, "progressive refinement", "whether an analysis shows a first result within seconds and refines it"),
    ("D8-FORMA-PAIN-0008", "site.location_overwrite", "c", "ask", ["ask", "never", "always"], "location overwrite policy", "what happens when an import would replace the shared location of a file"),
    ("D8-FORMA-PAIN-0016", "import.detect_coordinate_system", "b", True, None, "coordinate system detection", "whether the coordinate system of an imported site file is detected automatically"),
    ("D8-FORMA-UX-0001", "import.mesh_offset_x_m", "r", 0.0, (-1000000.0, 1000000.0, False), "imported mesh offset", "the typed offset along the x axis in metres applied to an imported mesh"),
    ("D8-FORMA-UX-0007", "measure.snapping", "b", True, None, "measure snapping", "whether the measure and typed dimension tools snap to geometry"),
    ("D8-FORMA-REQ-0017", "panel.fullscreen", "b", False, None, "extension panel fullscreen", "whether an extension panel fills the window"),
    ("D8-FORMA-REQ-0015", "board.colour_by_function", "b", False, None, "colouring by function on boards", "whether board items are coloured by their function"),
    ("D8-FORMA-REQ-0019", "archive.include_history", "b", True, None, "archive history", "whether an archive download carries the full version history and comments"),
    ("D8-FORMA-CENSUS-0027", "download.bundle_mode", "c", "bundle", ["single", "bundle"], "project file download mode", "whether selected project files are downloaded one by one or as one bundle that keeps the folder names"),
    ("D8-FORMA-PAIN-0011", "terrain.keep_absolute_elevation", "b", True, None, "absolute elevation on import", "whether contours and absolute elevation are kept on a terrain or sketch import"),
    ("D8-FORMA-CENSUS-0026", "noise.rail_source_enabled", "b", True, None, "railway noise source", "whether railway lines around the site count as noise sources"),
    ("D8-FORMA-PAIN-0024", "collab.show_seat_state_on_invite", "b", True, None, "seat state on invitation", "whether the role and seat state are shown when a collaborator is invited"),
]
NAMES = {}
for _s, _k, _kind, _d, _p, _n, _do in _T:
    SPEC.append((_s, _k, _kind, _d, _p))
    NAMES[_s] = (_n, _do)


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


ROUNDTRIP_GAP = set()  # rows whose texts that round onto the excluded bound are left out of the claim and named in the remainder row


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
        # foreign words: generic ones and the words of every other choice row (a word list that grew by one of them must be caught)
        cands += ["auto", "none", "default"] + [w for s2 in SPEC if s2[2] == "c" for w in s2[4] if w not in par]
    elif kind == "i":
        lo, hi = par
        mid = (lo + hi) // 2
        for v in (lo, hi, mid, lo + 1, hi - 1):
            cands += [str(v)]
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
                  "+", "-", " ", "5-", "٣", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
        # a stray last character after digits (its value as a digit would land the sum inside a small range if the digit check skipped it)
        for p in (1, 2, 3, 4, 5, 6, 9):
            for ch in (".", "-", "+", "/", ",", ":"):
                cands.append("%d%s" % (p, ch))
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
        # fine offers on both sides of each bound (a bound moved by a small amount must change an answer)
        for b in (lo, hi):
            if b == 0:
                fine = [1e-7, -1e-7, 1e-9, -1e-9]
            else:
                fine = [b * 1e-4, -b * 1e-4, b * 1e-3, -b * 1e-3]
            fine += [x * span * 1e-10 for x in (1, -1, 3, -3)]
            for d in fine:
                cands.append(repr(b + d) if b else repr(d))
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        # a number with a stray tail after the exponent digits, and one with two dots in a different place (each must be refused whatever its value as read by a library routine)
        cands += ["1e5x", "1ex", "1e+x", "1e5.5", "1e-5-", "1e5e5", "0.1.2", "0.5.5", ".5.", "1..", "0..5", "0.5x", "0.5e", "0.5e+", "0.5e-x", "0.5e5x"]
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
    elif kind == "t":
        mx, empty = par
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
    # padding that is not a blank or a tab (form feed, carriage return, vertical tab, no-break space, newline) is part of the text and is refused;
    # a NUL byte cannot be written into this table, the test builds those cases itself from the first accepted text
    if kind == "t":
        # control characters at the lower boundary (0x1f refused, 0x20 a blank, 0x7e kept, 0x7f refused) and inside the text
        cands += ["unit\037sep", "edge\037", "\037edge", "tilde~mark", "~", "del\177tail", "\177", "sp ace", "a\fb", "a\rb", "a\vb"]
    if kind in ("b", "c", "r", "i", "t"):
        x = {"b": "true", "c": par[0] if kind == "c" else "", "r": "0.5", "i": "1", "t": "ab"}[kind]
        for pad in ("\f", "\r", "\v", "\n", "\u00a0"):
            cands += [pad + x, x + pad, pad + x + pad]
    acc, rej, seen = [], [], set()
    for c in cands:
        if c in seen:
            continue
        seen.add(c)
        r = canon(spec, c)
        if r is not None and canon(spec, r) is None:
            continue  # unpinned: accepted by the code but its stored spelling is itself refused on reload (rounds onto an excluded bound); see ROUNDTRIP_GAP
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
    a1 = v1
    a2 = v2 if v2 else d  # for a two-valued setting the second value is the default
    do_undo()  # nothing to undo yet
    do_redo()  # nothing to redo
    setv(a1)
    setv(a1)  # same value again: accepted, no journal entry
    setv(a2)
    setv(a1)  # three entries in the list
    do_undo()
    do_undo()  # cursor inside the list, two entries waiting to be redone
    setv(a2)  # a change here discards both waiting entries
    do_redo()  # nothing left to redo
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
    vals = [c for _, c in acc if c != d]
    a1 = vals[0]
    # the later line must differ from the first one (else a first-line-wins Load would pass): a distinct canonical value, the default for two-valued settings
    a2 = next((c for _, c in acc if c != a1 and c != d), d)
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
    texts = ["", "%s=%s\n" % (key, a1), "%s=%s\n%s=%s\n" % (key, a1, key, a2), "%s=%s\n%s=%s\n" % (key, a1, key, d), "nosuch.key=1\n%s=%s\n" % (key, a1), "%s %s\n" % (key, a1), "  %s = %s  \r\n# comment\n\n%s\n" % (key, a1, "   "),
             "%s=%s\nx" % (key, a1), "%s=%s\n\n\n" % (key, a1), "\n%s=%s" % (key, a1), "x", "%s=%s\r\n%s=zz\r\n" % (key, a1, key), "junk\n%s=%s\n" % (key, a1), "%s=%s\njunk\n" % (key, a1),
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1)]
    texts += ["junk\nnosuch.key=1\n%s=%s\n" % (key, a1), "x\n%s=zz\nnosuch.key=1\n%s=%s\n" % (key, key, a1),
              "%s=zz\n=5\nfoo bar\n%s=%s\n# c\n%s %s\n" % (key, key, a1, key, a1), "a\nb=1\n%s=zz\n%s=%s\nc d\n" % (key, key, a2)]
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
    return NAMES[suffix]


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
        _acc, _rej = offers(spec)
        nload = len(load_cases(spec, _acc, _rej))
        if spec[2] == "c":
            cl["c1"] = CL["c1"] + ", and the declared word list is exactly " + ", ".join(spec[4]) + " in that order"
        eff = EFFECT.get(suffix)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusOneHundredTwentySix" + camel(key) + (camel(tok) if tok else "")
        op = "the render and review setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": P + suffix, "suffix": suffix, "effect": eff, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%d" % (suffix.split("-")[1], SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s (%s) as the render and review setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload (for every accepted text offered), and undoes and redoes each change%s." % (name, does, key, type_text(spec), ("; a text that rounds at ten significant digits onto the excluded lower bound is not covered" if suffix in ROUNDTRIP_GAP else "")),
            "rest": ("a text just above the excluded lower bound that the ten-digit rounding moves onto that bound (it is accepted and stored as the bound, and a reload then refuses the saved line), " if suffix in ROUNDTRIP_GAP else "") + "what the setting does to the rest of the program (%s), the reference program\'s own panel, values, ranges, defaults and file format, and equality of any displayed or edited result with it" % does,
            "corpus": "fam_censusonehundredtwentysix_tests.cpp: %s offered the oracle's accepted and refused texts%s, saved and reloaded, loaded from %d settings texts (including two lines for the key with distinct values, the later one wanted, a refused later line, and four texts with two to five bad lines of mixed kinds: no equals sign, unknown key, refused value), and walked through an undo and redo script%s%s" % (
                key, " (for a word list: foreign words from the other word rows, auto, none and default, are refused)" if spec[2] == "c" else "", nload, "; the declared word list compared word for word" if spec[2] == "c" else "", "" if not eff else "; %d blend cases of the stored setting" % len(blend_cases()) ),
        })
    return rows


def tolerance(spec):
    kind = spec[2]
    base = "canonical text and refusal of every offer compared exactly"
    if kind == "r":
        return {"class": "EXACT", "threshold": base + "; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}
    if kind == "i":
        return {"class": "EXACT", "threshold": base + "; whole numbers are compared as exact text and both sides of each bound are offered"}
    if kind == "c":
        return {"class": "EXACT", "threshold": base + "; the declared word list is compared word for word and in order, and words outside it are refused"}
    if kind == "k":
        return {"class": "EXACT", "threshold": base + "; the six hex digit colour is compared as exact text with an optional leading hash, upper case in the canonical form"}
    if kind == "t":
        return {"class": "EXACT", "threshold": base + "; the length bound, control characters and trimming of blanks and tabs are compared exactly"}
    return {"class": "EXACT", "threshold": base + "; the two switch spellings groups (true, 1, on and false, 0, off) are compared as exact text"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentysix.py - do not edit; regenerate with the script.",
         "// Case tables of the census126 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredtwentysix_types.h"', "", "namespace fam_censusonehundredtwentysix {", ""]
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
        words = "{" + ", ".join(q(w) for w in spec[4]) + "}" if spec[2] == "c" else "{}"
        D.append("    {%s, %s, '%s', %s, %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or ""), words))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredtwentysix")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwentysix_data.h through fam_censusonehundredtwentysix_support.h.",
         '#include "data/fam_censusonehundredtwentysix_data.h"', '#include "fam_censusonehundredtwentysix_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredtwentysix::"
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
        notes = "P2 census126 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredtwentysix_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredtwentysix.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["id"].split("-")[1].lower(), "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r["spec"]), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = None
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwentysix_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwentysix_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwentysix_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
