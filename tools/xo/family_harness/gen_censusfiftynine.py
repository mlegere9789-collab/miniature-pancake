#!/usr/bin/env python3
"""Oracle generator of the census59 family: typed render, review and collaboration settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusfiftynine_data.h, dino8-kernel/tests/extra/fam_censusfiftynine_tests.cpp and
tools/xo/family_harness/censusfiftynine_rows.json. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below, typed here from the Register row texts (what each setting is, its kind, default and bounds are my own
definitions, not values of any other program). All expected values come from the small Python model in this file: a regular-expression
grammar for each kind (switch words, a decimal integer, a decimal real, six hex digits, printable text), the bounds, the canonical spelling,
the "key=value" line format, a journal model for undo and redo, and a dictionary model of groups and named presets. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 2000
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, program, name, does, rest)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
E, F = "enscape", "forma"
SPEC = [
    ("D8-ENSCAPE-REQ-0022", "camera.focus_distance", "r", 5.0, (0.0, 1000000.0, True), E, "the focus distance of a camera", "the focus distance a saved view carries, in model units, above zero",
     "the other per-scene camera values (aperture, field of view, aspect ratio), storing each value per scene, and the live focus plane"),
    ("D8-ENSCAPE-UX-0010", "camera.link_host_to_render", "b", True, None, E, "the link from the host camera to the render camera", "whether the render camera follows the host camera",
     "the opposite direction of the link, the visible switch on screen and the two windows driving each other"),
    ("D8-ENSCAPE-REQ-0003", "material.bevel_radius", "r", 0.0, (0.0, 100.0, False), E, "the bevel radius of a material", "the edge rounding radius of a material at render time, zero for none",
     "the rendering of the rounded edge, that the model is not changed, and the per-material storage"),
    ("D8-ENSCAPE-REQ-0007", "sky.hdri_rotation", "r", 0.0, (-360.0, 360.0, False), E, "the rotation of an HDRI background", "the turn of a photo backdrop about the vertical axis in degrees",
     "the scale and height of the backdrop and its ground projection, and how the backdrop is drawn"),
    ("D8-ENSCAPE-REQ-0005", "foliage.grass_density", "i", 40, (0, 100), E, "the density of painted grass", "the density of painted grass and ground cover as a per cent",
     "the height and edge falloff controls, the painting and masking by area, and the look of the result"),
    ("D8-ENSCAPE-REQ-0006", "environment.preset", "c", "exterior", ["interior", "exterior", "night", "studio"], E, "the one-click environment", "which of the interior, exterior, night and studio environments is chosen",
     "what each environment tunes (sky, exposure, lights) and saving a user's own environment"),
    ("D8-ENSCAPE-REQ-0008", "weather.mode", "c", "auto", ["auto", "clear", "rain", "snow", "fog"], E, "the weather mode", "whether weather follows the location and date or is set by hand to clear, rain, snow or fog",
     "the simulation of weather from a location and date and the look of wet surfaces"),
    ("D8-ENSCAPE-REQ-0026", "export.id_pass", "c", "off", ["off", "flat_colours", "layered"], E, "the ID pass mode", "whether an ID pass is off, flat unique colours or one multi-layer image",
     "the unique and stable colours themselves, the named channels and the written image"),
    ("D8-ENSCAPE-REQ-0023", "video.draft_scale", "r", 0.25, (0.05, 1.0, False), E, "the draft video size scale", "the fraction of full size at which a draft video is rendered",
     "the time saved compared with the final render and the rendering itself"),
    ("D8-ENSCAPE-REQ-0018", "enhance.strength", "r", 0.5, (0.0, 1.0, False), E, "the strength of local enhancement", "how strongly local, offline enhancement is applied, from none to full",
     "the enhancement itself, the region masks and the guarantee that geometry is not changed"),
    ("D8-ENSCAPE-UX-0011", "grade.bloom", "r", 0.1, (0.0, 1.0, False), E, "the bloom of the grading panel", "how much bloom the grading of a scene adds, from none to full",
     "the other grading controls (exposure, tone curve, colour balance, film), the saving per scene and the bloom image itself"),
    ("D8-ENSCAPE-REQ-0013", "capture.refine_in_background", "b", True, None, E, "background refinement of a capture", "whether a quick screen-quality capture is refined to full quality in the background",
     "the instant capture, the refinement process and the quality it reaches"),
    ("D8-ENSCAPE-REQ-0020", "viewer.allow_scene_save", "b", False, None, E, "scene saving in web viewers", "whether a visitor of a web viewer may save scenes",
     "the saving and sharing itself, the web viewer and that nothing needs installing"),
    ("D8-ENSCAPE-REQ-0021", "sound.master_volume", "r", 1.0, (0.0, 1.0, False), E, "the master volume of scene sound", "the overall volume of the sound mix of a scene, from silence to full",
     "attaching sound sources to scenes and cameras, the mix and audio following the view"),
    ("D8-ENSCAPE-CENSUS-0017", "general.interface_language", "t", "en", (16, False), E, "the interface language", "the language code of the program-wide interface language",
     "navigation controls, graphics adapter, the other program-wide options and the translated interface itself"),
    ("D8-ENSCAPE-REQ-0009", "water.wave_height", "r", 0.5, (0.0, 50.0, False), E, "the wave height of the water horizon", "the height of waves of an ocean or lake horizon in model units",
     "depth colour, reflections, the material of the horizon plane and the look of the waves"),
    ("D8-ENSCAPE-REQ-0012", "effects.wind_speed", "r", 2.0, (0.0, 100.0, False), E, "the wind speed of effects", "the wind speed that fire, smoke and waterfall effects react to",
     "the effects themselves, their reaction to light and wind and the look of them"),
    ("D8-ENSCAPE-REQ-0025", "queue.output_format", "c", "png", ["png", "jpeg", "exr", "mp4"], E, "the output format of the render queue", "the format a queued job writes: png, jpeg, exr or mp4",
     "the queue itself, the scripting interface and command line and running jobs overnight"),
    ("D8-ENSCAPE-REQ-0004", "decal.opacity", "r", 1.0, (0.0, 1.0, False), E, "the opacity of a decal", "how opaque a projected decal is, from clear to solid",
     "normal and roughness, the projection onto a surface and following the host object"),
    ("D8-ENSCAPE-UX-0009", "share.upload_limit_mb", "i", 100, (1, 2000), E, "the upload size limit", "the largest upload accepted when sharing, in megabytes",
     "progress display, the specific reasons and retry for failures and the upload itself"),
    ("D8-ENSCAPE-REQ-0027", "review.participant_role", "c", "viewer", ["viewer", "commenter", "editor"], E, "the role of a review participant", "what a person in a shared review may do: view, comment or edit",
     "seeing the same view, the comment threads, screenshots and the live sharing itself"),
    ("D8-FORMA-REQ-0003", "sun.study_first_day", "i", 172, (1, 366), F, "the first day of a sun study", "the first day of the year of a sun and shadow study",
     "the last day, the date range, the cumulative hours map and the sun position itself"),
    ("D8-FORMA-REQ-0020", "export.png_include_legend", "b", True, None, F, "the legend in a PNG export", "whether an exported analysis image carries its legend",
     "the image, the legend drawing and the written settings"),
    ("D8-FORMA-UX-0003", "export.stamp_settings", "b", True, None, F, "the settings stamp of an exported image", "whether an exported image is stamped with the settings shown",
     "the stamp text, slider and image staying in sync and the image itself"),
    ("D8-FORMA-UX-0005", "palette.function_colour", "k", "#4F81BD", None, F, "a function colour", "the colour of a function in the palette, any hex colour",
     "imported palettes, unit types and keeping colours across exports"),
    ("D8-FORMA-UX-0004", "legend.scale", "r", 1.0, (0.25, 4.0, False), F, "the legend scale", "the size factor of the legend",
     "moving and styling the legend and presentation-ready export"),
    ("D8-FORMA-REQ-0012", "street.curve_radius", "r", 50.0, (0.0, 100000.0, True), F, "the radius of a road arc", "the typed radius of an arc of a road, above zero",
     "true arcs and splines themselves, building edges and the geometry drawn"),
    ("D8-FORMA-REQ-0010", "building.terrain_step_rule", "c", "none", ["none", "per_floor", "per_building"], F, "the terrain stepping rule of a line building", "how a line building steps its floor levels with the terrain: none, per floor or per building",
     "the stated rules themselves and the floor levels they give"),
    ("D8-FORMA-CENSUS-0023", "proposal.name", "t", "Proposal 1", (80, False), F, "the name of a proposal", "the displayed name of a proposal, never empty",
     "propagation of the name to the list, comparison tables and exports and keeping the old name in history"),
    ("D8-FORMA-CENSUS-0013", "element.custom_name", "t", "", (80, True), F, "the custom name of an element", "the custom name of a drawn element, empty for none",
     "use of the name in tables, reports and the layer list"),
    ("D8-FORMA-CENSUS-0003", "site.name", "t", "Site 1", (80, False), F, "the name of a site", "the displayed name of a site, never empty",
     "updating every list, link title and report that shows the name"),
    ("D8-FORMA-CENSUS-0044", "collab.member_role", "c", "viewer", ["viewer", "commenter", "editor", "admin"], F, "the role of a project member", "the role of a project member: viewer, commenter, editor or admin",
     "adding and removing members, companies and what each role is allowed to do in the program"),
    ("D8-FORMA-CENSUS-0045", "collab.company_name", "t", "", (80, True), F, "the company of a member", "the name of the firm a member belongs to, empty for none",
     "grouping members by firm and addressing a whole company in permissions and reports"),
    ("D8-FORMA-CENSUS-0029", "share.link_access", "c", "none", ["none", "view", "comment", "edit"], F, "the access of a copied link", "what people who open a copied link may do: nothing, view, comment or edit",
     "copying the link, opening the file or folder directly and checking who has access"),
    ("D8-FORMA-CENSUS-0030", "issue.status", "c", "open", ["open", "in_progress", "resolved", "closed"], F, "the status of an issue", "the status of an issue: open, in progress, resolved or closed",
     "the title, type, assignee and due date, the links to files and model locations and the issues tool"),
    ("D8-FORMA-CENSUS-0032", "issue.type", "t", "General", (48, False), F, "the type of an issue", "the name of the type an issue is filed under, never empty",
     "subtypes, filtering and reports by type and configuring the list of types"),
    ("D8-FORMA-REQ-0002", "export.table_format", "c", "csv", ["csv", "xlsx"], F, "the table export format", "the file format of an exported statistics table: csv or xlsx",
     "writing the files, the units in them and exporting every analysis result"),
    ("D8-FORMA-UX-0002", "analysis.run_mode", "c", "rapid", ["rapid", "detailed"], F, "the analysis run mode", "whether an analysis runs in rapid or detailed mode",
     "one settings panel applying to both modes, showing changes before a run and the analyses themselves"),
    ("D8-FORMA-CENSUS-0028", "share.inherit_permissions", "b", True, None, F, "permission inheritance when files move", "whether moved or copied files keep the permissions of the folder they land in",
     "moving and copying files and folders, keeping versions and the permission checks themselves"),
    ("D8-FORMA-CENSUS-0051", "exchange.access_follows_project", "b", True, None, F, "exchange access following the project", "whether access to an exchange container follows the access of its project",
     "the container, exchanges, collections and revisions and the access checks themselves"),
    ("D8-FORMA-CENSUS-0035", "review.step_count", "i", 1, (1, 12), F, "the number of steps of a review workflow", "the number of ordered steps of a review workflow, from one to twelve",
     "naming the reviewers, reusing a workflow across files and recording each decision"),
    ("D8-FORMA-REQ-0007", "analysis.daylight_target", "r", 2.0, (0.0, 100.0, False), F, "the daylight factor target", "the target daylight factor in per cent",
     "computing the factor and the standard's metrics and documenting the assumptions"),
]
PRESET_ROWS = {"preset": "D8-ENSCAPE-CENSUS-0001", "reset": "D8-ENSCAPE-CENSUS-0002", "groups": "D8-ENSCAPE-CENSUS-0003"}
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
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
    elif kind == "t":
        mx, empty = par
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "ctl\037", "\037lead", "del\177", "\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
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
    do_undo()  # nothing to undo yet
    do_redo()  # nothing to redo
    setv(v1)
    setv(v1)  # same value again: accepted, no journal entry
    if v2:
        setv(v2)
    do_undo()
    do_undo()
    do_undo()  # past the start
    do_redo()
    do_redo()
    do_redo()  # past the end
    do_undo()
    setv(v2 if v2 else v1)  # a new change after an undo clears the redo list (for two-valued settings it equals the undone value)
    if not v2:
        do_undo()
        setv(v1)
    do_redo()
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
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
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1)]
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[2] != "t" else "a\001"))
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    return cs


OTHER_KEYS = {s[1]: s for s in SPEC}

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



def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))



# ------------------------------------------------------------------------------------------------------------------ groups, resets, presets
WATCH = ["camera.focus_distance", "camera.link_host_to_render", "weather.mode", "grade.bloom", "share.link_access", "share.upload_limit_mb",
         "proposal.name", "export.stamp_settings", "export.table_format", "sun.study_first_day", "legend.scale"]


def group_of(key):
    return key.split(".")[0]


def groups_model():
    out = []
    for s in SPEC:
        g = group_of(s[1])
        if g not in [x[0] for x in out]:
            out.append((g, []))
    res = []
    for g, _ in out:
        res.append((g, ",".join(s[1] for s in SPEC if group_of(s[1]) == g)))
    return res


class PyStore:
    """dictionary model of the store: values, journal of steps, presets"""

    def __init__(self):
        self.v = {s[1]: default_text(s) for s in SPEC}
        self.j = []
        self.cur = 0
        self.presets = {}

    def push(self, step):
        self.j = self.j[:self.cur]
        self.j.append(step)
        self.cur = len(self.j)

    def apply(self, target):
        step = [(k, self.v[k], t) for k, t in target.items() if self.v[k] != t]
        for k, _, t in step:
            self.v[k] = t
        if step:
            self.push(step)

    def op(self, o, a="", b=""):
        """returns (ok, text that the message must contain)"""
        spec = {s[1]: s for s in SPEC}
        if o == "S":
            c = canon(spec[a], b)
            assert c is not None
            self.apply({a: c})
            return True, ""
        if o == "U":
            if self.cur == 0:
                return False, ""
            self.cur -= 1
            for k, bef, _ in self.j[self.cur]:
                self.v[k] = bef
            return True, ""
        if o == "R":
            if self.cur >= len(self.j):
                return False, ""
            for k, _, aft in self.j[self.cur]:
                self.v[k] = aft
            self.cur += 1
            return True, ""
        if o == "g":  # reset group
            keys = [s for s in SPEC if group_of(s[1]) == a]
            if not keys:
                return False, a
            self.apply({s[1]: default_text(s) for s in keys})
            return True, ""
        if o == "a":
            self.apply({s[1]: default_text(s) for s in SPEC})
            return True, ""
        name = a.strip(" \t")
        bad = (not name) or len(name.encode("utf-8")) > 32 or any(ord(c) < 0x20 or ord(c) == 0x7F or c == "=" for c in name)
        if o == "s":  # save preset
            if bad:
                return False, "preset name"
            if name in self.presets:
                return False, name
            self.presets[name] = dict(self.v)
            return True, ""
        if o == "l":  # load preset
            if name not in self.presets:
                return False, name
            self.apply(self.presets[name])
            return True, ""
        if o == "d":
            if name not in self.presets:
                return False, name
            del self.presets[name]
            return True, ""
        if o == "n":  # rename
            new = b.strip(" \t")
            nbad = (not new) or len(new.encode("utf-8")) > 32 or any(ord(c) < 0x20 or ord(c) == 0x7F or c == "=" for c in new)
            if name not in self.presets:
                return False, name
            if nbad:
                return False, "preset name"
            if new in self.presets:
                return False, new
            self.presets[new] = self.presets.pop(name)
            return True, ""
        raise ValueError(o)

    def snapshot(self):
        names = "|".join(sorted(self.presets))
        watch = "|".join(self.v[k] for k in WATCH)
        nd = sum(1 for s in SPEC if self.v[s[1]] != default_text(s))
        return names, watch, nd, self.cur, len(self.j) - self.cur


PRESET_SCRIPT = [
    ("U",), ("R",),
    ("s", ""), ("s", "   "), ("s", "a=b"), ("s", "x" * 33), ("s", "ctl\001"), ("s", "tab\tin"), ("s", "del\177"), ("s", "us\037x"), ("s", "\037"), ("s", "\177"), ("s", "tilde~ok"), ("s", "caf\u00e9" * 8), ("s", "\u00e9" * 17),
    ("s", "x" * 32), ("d", "x" * 32), ("s", "a b"), ("s", "a b"), ("l", "a b"), ("d", "a b"),
    ("s", "Base"),
    ("S", "camera.focus_distance", "12.5"), ("S", "weather.mode", "rain"), ("S", "proposal.name", "Alpha"), ("S", "share.upload_limit_mb", "7"),
    ("s", "  Mine  "), ("s", "Mine"), ("s", "mine"), ("l", "Mine "),
    ("S", "grade.bloom", "0.9"),
    ("l", "Base"), ("U",), ("R",), ("l", "Base"), ("U",), ("U",), ("R",),
    ("l", "Nope"), ("l", ""), ("l", "base"),
    ("n", "Mine", "Beta"), ("n", "Mine", "Gamma"), ("n", "Beta", "Base"), ("n", "Beta", ""), ("n", "Beta", "a=b"), ("n", "Beta", "del\177"), ("n", "Beta", "us\037x"), ("n", "Beta", "\037"), ("n", "Beta", "\177"), ("n", "Beta", "Beta"), ("n", "Nope", ""), ("n", "Nope", "Beta"),
    ("n", "Beta", "  Gamma  "), ("n", "Beta", "Zed"), ("n", "  Gamma ", "Gamma2"), ("n", "Gamma2", "Gamma"),
    ("l", "Gamma"), ("U",), ("S", "export.stamp_settings", "off"), ("R",), ("l", "mine"),
    ("d", "Gamma"), ("d", "Gamma"), ("l", "Gamma"), ("d", "  mine  "), ("d", ""), ("d", "Base"),
    ("s", "Gamma"), ("l", "Gamma"),
]
RESET_SCRIPT = [
    ("a",), ("g", "camera"), ("U",),
    ("S", "camera.focus_distance", "12.5"), ("S", "camera.link_host_to_render", "off"), ("S", "export.stamp_settings", "off"), ("S", "export.table_format", "xlsx"),
    ("S", "share.link_access", "edit"), ("S", "share.upload_limit_mb", "7"), ("S", "proposal.name", "X"), ("S", "sun.study_first_day", "10"), ("S", "legend.scale", "2"),
    ("g", "camera"), ("U",), ("R",), ("U",), ("R",),
    ("g", "export"), ("g", "export"), ("U",), ("U",), ("R",), ("R",),
    ("g", "nosuch"), ("g", ""), ("g", "Export"), ("g", "exp"), ("g", "export."), ("g", "camera.focus_distance"), ("g", "camera "),
    ("g", "sun"), ("g", "legend"), ("g", "proposal"), ("g", "share"), ("g", "sun"),
    ("U",), ("U",), ("U",), ("U",), ("R",),
    ("a",), ("a",), ("U",), ("U",), ("R",), ("R",),
    ("S", "camera.focus_distance", "3"), ("U",), ("S", "weather.mode", "fog"), ("R",), ("a",), ("U",),
]


def run_script(script):
    st = PyStore()
    out = []
    for s in script:
        o = s[0]
        a = s[1] if len(s) > 1 else ""
        b = s[2] if len(s) > 2 else ""
        ok, mh = st.op(o, a, b)
        names, watch, nd, u, r = st.snapshot()
        out.append((o, a, b, ok, mh, names, watch, nd, u, r))
    return out


def check_script_sanity():
    for sc in (PRESET_SCRIPT, RESET_SCRIPT):
        res = run_script(sc)
        assert any(not x[3] for x in res) and any(x[3] for x in res)
    # every opcode exercised
    assert {s[0] for s in PRESET_SCRIPT} >= set("sldnSUR") and {s[0] for s in RESET_SCRIPT} >= set("gaSUR")


# ------------------------------------------------------------------------------------------------------------------ rows
def build_rows():
    rows = []
    CL = {
        "c1": "the setting is declared with its kind and default, listed with all the other declared settings in the saved text in key order, and the default is what a new store holds",
        "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value and the undo list stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a store loading that text holds the same value",
        "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
    }
    for idx, spec in enumerate(SPEC):
        rid, key, prog, name, does, rest = spec[0], spec[1], spec[5], spec[6], spec[7], spec[8]
        op = "the render and collaboration setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "key": key, "token": None, "test": "FamCensusFiftyNine" + camel(key), "spec": spec, "program": prog,
            "op": op, "clauses": dict(CL), "split": "D8-%s-SPLITB-%d" % (prog.upper(), SPLIT0 + idx), "kind": "table",
            "statement": "Dino 8 keeps %s (%s) as the render and collaboration setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format; only: %s" % (does, rest),
            "corpus": "fam_censusfiftynine_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from several settings texts, and walked through an undo and redo script" % key,
        })
    n = len(SPEC)
    PC = {
        "p1": "a preset saved under a name (blanks around it removed, 1 to 32 bytes, no control character and no equals sign, case significant) holds a snapshot of every setting; saving under a name that is invalid or already used is refused with a message and changes nothing",
        "p2": "loading a preset puts every setting back to the snapshot as one undoable step (a load that changes nothing adds no step), the snapshot is not changed by later edits, and a name that does not exist is refused with a message naming it",
        "p3": "renaming moves the snapshot to a new valid unused name (blanks removed) and refuses a missing old name, an invalid new name and a name already used, each with a message",
        "p4": "deleting removes the preset and refuses a name that does not exist with a message naming it, and the list of names stays sorted",
    }
    RC = {
        "r1": "resetting a named group returns exactly the settings whose key begins with that group and a dot to their defaults and leaves every other setting unchanged",
        "r2": "resetting a group is one undoable step: undo restores every value it changed and redo applies it again; a reset that changes nothing adds no step and clears no redo list",
        "r3": "a group name that is not declared (a prefix of one, another letter case, a whole key) is refused with a message naming it and nothing changes",
        "r4": "resetting all returns every setting to its default as one undoable step",
    }
    GC = {
        "g1": "the declared groups are the parts of the keys before the first dot, listed in the order of their first setting",
        "g2": "every declared setting belongs to exactly one group and each group's settings are those keys, in declaration order",
    }
    rows.append({"id": PRESET_ROWS["preset"], "key": "", "token": None, "test": "FamCensusFiftyNinePresets", "program": "enscape", "kind": "preset", "clauses": PC,
                 "op": "named presets of the typed render and collaboration settings",
                 "statement": "Dino 8 keeps named presets of its typed render and collaboration settings: a preset is saved from the current values under a name of 1 to 32 bytes without control characters or an equals sign (blanks around it removed, an existing name refused), loaded as one undoable step, renamed to an unused valid name and deleted, and a missing name is refused with a message naming it.",
                 "rest": "the presets of the application's other visual settings, keeping presets in a saved file, and the look of a loaded preset",
                 "split": "D8-ENSCAPE-SPLITB-%d" % (SPLIT0 + n), "corpus": "fam_censusfiftynine_tests.cpp: a %d step script of saving, loading, renaming and deleting presets with invalid names, repeated names and undo and redo, checked against a dictionary model" % len(PRESET_SCRIPT)})
    rows.append({"id": PRESET_ROWS["reset"], "key": "", "token": None, "test": "FamCensusFiftyNineResets", "program": "enscape", "kind": "reset", "clauses": RC,
                 "op": "reset of the typed render and collaboration settings",
                 "statement": "Dino 8 provides a reset of its typed render and collaboration settings that returns either one named group (the keys sharing the part before the first dot) or all of them to their defaults as one undoable step, and refuses a group name that is not declared with a message naming it.",
                 "rest": "the reset of settings that are not in the typed table, the confirmation dialog and the look of the reset window",
                 "split": "D8-ENSCAPE-SPLITB-%d" % (SPLIT0 + n + 1), "corpus": "fam_censusfiftynine_tests.cpp: a %d step script of group resets, resets of all, refused group names and undo and redo, checked against a dictionary model" % len(RESET_SCRIPT)})
    rows.append({"id": PRESET_ROWS["groups"], "key": "", "token": None, "test": "FamCensusFiftyNineGroups", "program": "enscape", "kind": "groups", "clauses": GC,
                 "op": "the grouping of the typed render and collaboration settings",
                 "statement": "Dino 8 gathers its typed render and collaboration settings in named groups, the part of each key before its first dot, listed in the order of their first setting, with every setting in exactly one group.",
                 "rest": "the settings window itself and its layout, the groups of the application's other controls and the controls shown in each group",
                 "split": "D8-ENSCAPE-SPLITB-%d" % (SPLIT0 + n + 2), "corpus": "fam_censusfiftynine_tests.cpp: the %d groups and their keys listed from the spec table" % len(groups_model())})
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit():
    check_spec_defaults()
    check_script_sanity()
    rows = build_rows()
    keys = [s[1] for s in SPEC]
    assert len(keys) == len(set(keys))
    assert len({s[0] for s in SPEC}) == len(SPEC)
    D = ["// GENERATED by tools/xo/family_harness/gen_censusfiftynine.py - do not edit; regenerate with the script.",
         "// Case tables of the census59 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <utility>", "#include <vector>", "", '#include "../fam_censusfiftynine_types.h"', "", "namespace fam_censusfiftynine {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    for s in sorted(SPEC, key=lambda s: s[1]):
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for r in rows:
        if r["kind"] != "table":
            continue
        spec = r["spec"]
        acc, rej = offers(spec)
        assert len(acc) >= 4 and len(rej) >= 4, (r["id"], len(acc), len(rej))
        vals = [c for _, c in acc if c != default_text(spec)]
        assert vals
        script = undo_script(spec, acc)
        lc = load_cases(spec, acc, rej)
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q("")))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("inline const std::vector<GroupCase> k_groups = {")
    for g, ks in groups_model():
        D.append("    {%s, %s}," % (q(g), q(ks)))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<std::pair<const char*, const char*>> k_groupof = {" + ", ".join("{%s, %s}" % (q(k), q(group_of(k))) for k in ("a.b", "a.b.c", "a..b", "nodot", "", ".x", "x.", "ab.cd.ef.gh")) + "};")
    D.append("")
    D.append("inline const std::vector<const char*> k_watch = {" + ", ".join(q(k) for k in WATCH) + "};")
    D.append("")
    for nm, sc in (("k_preset_script", PRESET_SCRIPT), ("k_reset_script", RESET_SCRIPT)):
        D.append("inline const std::vector<StoreStep> %s = {" % nm)
        for o, a, b, ok, mh, names, watch, nd, u, r in run_script(sc):
            D.append("    {'%s', %s, %s, %s, %s, %s, %s, %d, %d, %d}," % (o, q(a), q(b), "true" if ok else "false", q(mh), q(names), q(watch), nd, u, r))
        D.append("};")
        D.append("")
    D.append("}  // namespace fam_censusfiftynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusfiftynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfiftynine_data.h through fam_censusfiftynine_support.h.",
         '#include "data/fam_censusfiftynine_data.h"', '#include "fam_censusfiftynine_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusfiftynine::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        if r["kind"] == "table":
            calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        elif r["kind"] == "preset":
            calls = [(c, "CheckPresets") for c in ("p1", "p2", "p3", "p4")]
        elif r["kind"] == "reset":
            calls = [(c, "CheckResets") for c in ("r1", "r2", "r3", "r4")]
        else:
            calls = [(c, "CheckGroups") for c in ("g1", "g2")]
        done = set()
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            if fn in done:
                continue
            done.add(fn)
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census59 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusfiftynine_tests.cpp, tables from tools/xo/family_harness/gen_censusfiftynine.py (oracle: a Python model of the setting kinds, groups, presets and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    data, tests, rows = emit()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfiftynine_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfiftynine_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusfiftynine_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
