#!/usr/bin/env python3
"""Oracle generator of the census162 family: description, listing and reset of typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredsixtytwo_data.h, dino8-kernel/tests/extra/fam_censusonehundredsixtytwo_tests.cpp,
tools/xo/family_harness/censusonehundredsixtytwo_rows.json and the BuildRegistry body of the settings header. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below, typed here from the Register row texts (kind, default, words and bounds of each setting are read from the row's own
statement; they are Dino 8's definitions, not values of any other program). All expected values come from the small Python model in this file: a grammar for
each kind (switch words, a decimal integer, a decimal real), the bounds, the canonical spelling, the "key=value" line format, the one-line rule text, the
listing format, and a journal model (one step per change or reset, undo and redo) for the new clauses. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 940
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, what the row says the setting does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl)
SPEC = [
    ('D8-ARCHICAD-SPLITB-9826', 'layout_id.mode', 'c', 'subset_hierarchy', ['subset_hierarchy', 'flat'], 'whether layout IDs follow the subset hierarchy or a flat order'),
    ('D8-BLENDER-SPLITB-2325', 'output.stereo_views_format', 'c', 'stereo_3d', ['stereo_3d', 'multiview'], 'stereo pair or several views'),
    ('D8-REVIT-SPLITB-1843', 'macros.security', 'c', 'ask', ['disabled', 'ask', 'enabled'], 'tab for macro security'),
    ('D8-ARCHICAD-SPLITB-1014', 'door.opening_direction', 'c', 'left_in', ['left_in', 'left_out', 'right_in', 'right_out'], 'hand and swing of the door'),
    ('D8-REVIT-SPLITB-4040', 'boundary.point_support', 'c', 'fixed', ['fixed', 'pinned', 'roller', 'free'], 'places a point support condition'),
    ('D8-REVIT-SPLITB-7292', 'export.nwc_coordinates', 'c', 'shared', ['shared', 'internal'], 'the coordinate system for export'),
    ('D8-BLENDER-SPLITB-6541', 'export.ply_encoding', 'c', 'binary_little_endian', ['ascii', 'binary_little_endian', 'binary_big_endian'], 'mesh and point exchange'),
    ('D8-ARCHICAD-SPLITB-9824', 'drawing.update_mode', 'c', 'auto', ['auto', 'manual'], 'whether a placed drawing updates automatically or only on demand'),
    ('D8-SKETCHUP-SPLITB-9841', 'layout.list_format', 'c', 'none', ['none', 'bullets', 'numbers', 'letters'], 'how list items in text boxes are marked'),
    ('D8-BLENDER-SPLITB-1644', 'object.parent.bone_follow', 'c', 'absolute', ['absolute', 'relative'], 'follow a bone with relative offset'),
    ('D8-RHINO-SPLITB-1370', 'file.kml_altitude_mode', 'c', 'clamp_to_ground', ['clamp_to_ground', 'relative_to_ground', 'absolute'], 'Google Earth markup'),
    ('D8-REVIT-SPLITB-4765', 'link_display.mode', 'c', 'by_host', ['by_host', 'by_linked_view', 'custom'], 'how a linked model is displayed in a view'),
    ('D8-AUTOCAD-SPLITB-1624', 'plot.area', 'c', 'layout', ['display', 'extents', 'layout', 'view', 'window'], 'plots a picked window'),
    ('D8-BLENDER-SPLITB-0317', 'camera.lens_type', 'c', 'perspective', ['perspective', 'orthographic', 'panoramic'], 'choose perspective, orthographic or panoramic'),
    ('D8-AUTOCAD-SPLITB-3952', 'sysvar.visual_style_transparency_quality', 'c', 'medium', ['low', 'medium', 'high'], 'transparency quality in visual styles'),
    ('D8-ARCHICAD-SPLITB-0426', 'saf_export.scope', 'c', 'whole_project', ['whole_project', 'visible', 'selection'], 'exports the analytical model for the whole project, the visible elements or a selection'),
    ('D8-RHINO-SPLITB-1362', 'file.bmp_bit_depth', 'c', '24', ['8', '24', '32'], 'bitmap image format'),
    ('D8-RHINO-SPLITB-4844', 'texture_mapping_table.default_kind', 'c', 'planar', ['planar', 'box', 'sphere', 'cylinder'], 'the table of texture mappings giving a new mapping a shape'),
    ('D8-BLENDER-SPLITB-4496', 'render.light_linking', 'b', False, None, 'limit light effects per object'),
    ('D8-AUTOCAD-SPLITB-3334', 'database_connect.manager_loaded', 'b', False, None, 'whether the database connection manager is loaded'),
    ('D8-ENSCAPE-SPLITB-5059', 'camera.motion_blur', 'b', False, None, 'whether motion blur is switched on'),
    ('D8-REVIT-SPLITB-3151', 'measure.chain', 'b', False, None, 'measure option that adds distances'),
    ('D8-AUTOCAD-SPLITB-1984', 'dimstyle.place_text_manually', 'b', False, None, 'text positioned by cursor'),
    ('D8-SKETCHUP-SPLITB-6480', 'modifier_tape.guide_creation', 'b', False, None, 'a modifier that switches the tape between measuring and drawing a guide'),
    ('D8-RHINO-SPLITB-5450', 'mesh_face_list.split_quads', 'b', False, None, 'the face list of a mesh that can cut quads into triangles'),
    ('D8-BLENDER-SPLITB-7824', 'viewlayer.pass_glossy_indirect', 'b', False, None, 'glossy indirect light pass'),
    ('D8-BLENDER-SPLITB-3704', 'view_layer.pass_material_index', 'b', False, None, 'a render layer that also writes a material index pass'),
    ('D8-BLENDER-SPLITB-3733', 'gizmo_camera.show_focus', 'b', False, None, 'a gizmo for the focus distance of a camera'),
    ('D8-REVIT-SPLITB-3049', 'select.links', 'b', True, None, 'status bar option for selecting linked elements'),
    ('D8-AUTOCAD-SPLITB-3957', 'sysvar.drawing_writable', 'b', True, None, 'read-only status of the drawing file'),
    ('D8-REVIT-SPLITB-2230', 'snap.tangents', 'b', False, None, 'snap to tangents'),
    ('D8-AUTOCAD-SPLITB-3965', 'save.links_index', 'b', True, None, 'saves links index with the drawing'),
    ('D8-BLENDER-SPLITB-1650', 'sculpt.pose.smooth_iterations', 'i', 4, (0, 100), 'smoothing of pose weights'),
    ('D8-BLENDER-SPLITB-9908', 'uv.sync_frames', 'i', 1, (0, 60), 'the most frames that the UV editor may lag behind a viewport selection'),
    ('D8-REVIT-SPLITB-4097', 'flexduct.max_length_mm', 'i', 1800, (100, 20000), 'draws flexible duct between a main and a terminal'),
    ('D8-RHINO-SPLITB-3459', 'snap.dwell_ms', 'i', 150, (0, 5000), 'the time in milliseconds a snap candidate must stay before it changes'),
    ('D8-GH-SPLITB-6973', 'quad_subdivision.levels', 'i', 1, (0, 6), 'the smooth subdivision of a quad mesh repeated a number of times'),
    ('D8-REVIT-SPLITB-4077', 'cabletray.fitting_radius_mm', 'i', 150, (10, 2000), 'settings for cable tray fittings and sizes'),
    ('D8-SKETCHUP-SPLITB-4610', 'instancing.gpu_threshold_count', 'i', 1000, (2, 1000000), 'keeps the viewport interactive on scenes with very many instances through instancing, culling and level of detail'),
    ('D8-ARCHICAD-SPLITB-7170', 'object.build_minutes', 'i', 15, (1, 600), 'the median time in minutes a parametric custom object is meant to take to build visually'),
    ('D8-AUTOCAD-SPLITB-9049', 'hatch.gradient.inverted_spherical.centre_y_percent', 'i', 50, (0, 100), 'spherical gradient with reversed colours'),
    ('D8-SKETCHUP-SPLITB-1342', 'export.webm_bitrate_kbps', 'i', 5000, (100, 100000), 'video export from scenes'),
    ('D8-RHINO-SPLITB-7839', 'remesh.keep_detail_percent', 'i', 50, (0, 100), 'the share in percent of the detail of the source surface that a retopology keeps'),
    ('D8-REVIT-SPLITB-6343', 'shadow.intensity', 'i', 50, (1, 100), 'how dark the shadows are drawn, in per cent'),
    ('D8-AUTOCAD-SPLITB-9728', 'error.dead_ends_max', 'i', 0, (0, 1000), 'the most errors that may end without a stated next step'),
    ('D8-ARCHICAD-SPLITB-7160', 'exchange.incremental_minutes', 'i', 1, (1, 600), 'the longest time in minutes a small incremental model exchange is meant to take'),
    ('D8-GH-SPLITB-7475', 'player.start_ms', 'i', 300, (1, 60000), 'the time in milliseconds within which a saved graph starts as a command'),
    ('D8-REVIT-SPLITB-2239', 'phase.view_phase', 'i', 1, (1, 99), 'the phases, phase filters and graphic overrides of a view'),
    ('D8-ARCHICAD-SPLITB-8137', 'selection.opacity', 'r', 0.5, (0.0, 1.0, False), 'opacity of pre-selected and selected elements'),
    ('D8-BLENDER-SPLITB-6437', 'pencil_layer.opacity', 'r', 1.0, (0.0, 1.0, False), 'a layer of pencil strokes drawn with an opacity'),
    ('D8-BLENDER-SPLITB-9909', 'unwrap.seconds', 'r', 2.0, (0.0, 600.0, True), 'the longest time in seconds of a live unwrap preview'),
    ('D8-RHINO-SPLITB-6560', 'import.lwo_smoothing_angle_deg', 'r', 45.0, (0.0, 180.0, False), 'an object format of a modelling package'),
    ('D8-BLENDER-SPLITB-9879', 'measure.error_units', 'r', 1e-06, (0.0, 1.0, True), 'the largest error in model units of a length, angle, area or volume measure'),
    ('D8-ENSCAPE-SPLITB-5082', 'asset.lod_fade_width', 'r', 2.0, (0.0, 1000.0, False), 'the distance range over which an asset blends between its simpler and detailed forms'),
    ('D8-RHINO-SPLITB-5460', 'instance_reference_geometry.scale_factor', 'r', 1.0, (0.0, 1000.0, True), 'the geometry of a block instance placed at a scale factor'),
    ('D8-SKETCHUP-SPLITB-7350', 'extension.isolate_seconds', 'r', 1.0, (0.0, 60.0, True), 'the time in seconds within which a faulting extension is isolated without ending the application'),
    ('D8-ARCHICAD-SPLITB-8302', 'gdl.param_default_angle', 'r', 0.0, (-360.0, 360.0, False), 'angle value type'),
    ('D8-RHINO-SPLITB-7454', 'image_diff.max_percent', 'r', 0.5, (0.0, 100.0, False), 'the largest percentage by which a display mode image may differ from its reference'),
    ('D8-GH-SPLITB-6959', 'aggregation_connection.angle', 'r', 0.0, (-180.0, 180.0, False), 'a connection that points along a direction turned by an angle in degrees'),
    ('D8-BLENDER-SPLITB-1402', 'cycles.render_noise_threshold', 'r', 0.01, (0.0, 1.0, True), 'adaptive sampling noise level for final render'),
]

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

# ------------------------------------------------------------------------------------------------------------------ the new model: description, listing, reset
def sort_keys():
    return sorted(s[1] for s in SPEC)


def describe(spec):
    """the one-line rule text of a setting"""
    kind, par, key = spec[2], spec[4], spec[1]
    if kind == "b":
        rule = "a switch, true or false"
    elif kind == "c":
        rule = "one of the words " + ", ".join(par)
    elif kind == "i":
        rule = "a whole number from %d to %d" % (par[0], par[1])
    else:
        rule = "a decimal number %s %s up to %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]))
    return "%s: %s, default %s" % (key, rule, default_text(spec))


def list_line(key, value):
    d = default_text(OTHER_KEYS[key])
    return "%s = %s%s\n" % (key, value, "" if value == d else " (default %s)" % d)


class Model:
    """journal model: values, steps (each step a list of (key, before, after)), cursor"""

    def __init__(self):
        self.v = {s[1]: default_text(s) for s in SPEC}
        self.j = []
        self.c = 0

    def push(self, step):
        self.j = self.j[:self.c] + [step]
        self.c = len(self.j)

    def set(self, key, text):
        cn = canon(OTHER_KEYS[key], text)
        assert cn is not None
        if cn != self.v[key]:
            self.push([(key, self.v[key], cn)])
            self.v[key] = cn

    def reset_one(self, key):
        d = default_text(OTHER_KEYS[key])
        if self.v[key] != d:
            self.push([(key, self.v[key], d)])
            self.v[key] = d

    def reset_all(self):
        step = [(k, self.v[k], default_text(OTHER_KEYS[k])) for k in sort_keys() if self.v[k] != default_text(OTHER_KEYS[k])]
        if step:
            for k, b, a in step:
                self.v[k] = a
            self.push(step)
        return len(step)

    def undo(self):
        if self.c == 0:
            return False
        self.c -= 1
        for k, b, a in self.j[self.c]:
            self.v[k] = b
        return True

    def redo(self):
        if self.c >= len(self.j):
            return False
        for k, b, a in self.j[self.c]:
            self.v[k] = a
        self.c += 1
        return True

    def changed(self):
        return "".join(list_line(k, self.v[k]) for k in sort_keys() if self.v[k] != default_text(OTHER_KEYS[k]))

    def listing(self):
        return "".join(list_line(k, self.v[k]) for k in sort_keys())

    def save(self):
        return "".join("%s=%s\n" % (k, self.v[k]) for k in sort_keys())

    def load(self, text):
        self.__init__()
        bad = 0
        for ln in text.split("\n"):
            ln = ln.rstrip("\r").strip(" \t")
            if not ln or ln.startswith("#"):
                continue
            if "=" not in ln:
                bad += 1
                continue
            k, v = ln.split("=", 1)
            k = k.strip(" \t")
            c = canon(OTHER_KEYS[k], v) if k in OTHER_KEYS else None
            if c is None:
                bad += 1
            else:
                self.v[k] = c
        return bad


def alt_values(spec):
    acc, rej = offers(spec)
    d = default_text(spec)
    vals = []
    for a, c in acc:
        if c != d and (c, a) not in [(x, y) for x, y in vals]:
            if c not in [x for x, _ in vals]:
                vals.append((c, a))
    return vals  # [(canonical, offered text)] of distinct non-default values


def many_cases():
    """reset of all with three or more changed settings: every run of three neighbouring keys (key order) and the sweep over all settings,
    each setting set to its first non-default accepted text; expected counts, changed listing and saved text come from the Model above"""
    keys = sort_keys()
    out = []
    groups = [(keys[i], [keys[i], keys[(i + 1) % len(keys)], keys[(i + 2) % len(keys)]]) for i in range(len(keys))] + [("*", keys)]
    for name, ks in groups:
        m = Model()
        items = []
        for k in ks:
            cv, tx = alt_values(OTHER_KEYS[k])[0]
            m.set(k, tx)
            assert m.v[k] == cv
            items.append((k, tx, cv))
        out.append((name, items, m.changed(), m.save()))
    return out


def other_of(idx):
    return SPEC[(idx + 1) % len(SPEC)]


def reset_script(idx):
    """steps [(op, who, text, ok, count, value of K, value of O, undo depth, redo depth, changed listing)]; op S set, O reset one, A reset all, U undo, R redo;
    who K the row's key, O the neighbouring row's key, N a key that is not declared"""
    spec, osp = SPEC[idx], other_of(idx)
    K, O = spec[1], osp[1]
    d, od = default_text(spec), default_text(osp)
    kv = alt_values(spec)
    ov = alt_values(osp)
    a1 = kv[0][1]
    x = kv[1][1] if len(kv) > 1 else d
    o1 = ov[0][1]
    m = Model()
    out = []

    def rec(op, who, text, ok, count):
        out.append((op, who, text, ok, count, m.v[K], m.v[O], m.c, len(m.j) - m.c, m.changed()))

    def pending(lo):
        assert 0 < m.c < len(m.j) and len(m.j) - m.c >= lo, (spec[0], m.c, len(m.j))

    def S(who, text):
        m.set(K if who == "K" else O, text)
        rec("S", who, text, True, 0)

    def O1(who):
        if who == "N":
            rec("O", who, "", False, 0)
            return
        m.reset_one(K if who == "K" else O)
        rec("O", who, "", True, 0)

    def A():
        n = m.reset_all()
        rec("A", "K", "", True, n)

    def U():
        r = m.undo()
        rec("U", "K", "", r, 0)

    def R():
        r = m.redo()
        rec("R", "K", "", r, 0)
    A()       # nothing changed: no step
    O1("K")   # already at the default: no step
    O1("N")   # undeclared key refused
    S("K", a1)
    S("O", o1)
    S("K", x)
    S("O", od)
    S("K", x)  # same value again: no step
    U()
    U()
    U()
    pending(3)
    S("K", x)  # a Set in the middle of the list with three pending redo entries: they are discarded
    S("O", o1)
    S("K", a1)
    U()
    U()
    U()
    pending(3)
    O1("K")    # a reset in the middle of the list with three pending redo entries: they are discarded
    S("K", a1)
    S("O", o1)
    A()        # two settings change in one step
    U()
    R()
    U()
    U()
    pending(2)
    A()        # a reset of all in the middle of the list with two pending redo entries: one setting changes
    for _ in range(5):
        U()    # the last one walks past the start
    for _ in range(5):
        R()    # the last one walks past the end
    assert any(t[0] == "A" and t[4] == 2 for t in out) and any(t[0] == "A" and t[4] == 1 for t in out)
    return out


def reset_loads(idx):
    """texts for Load followed by a reset of K, a reset of all and undo: (text, bad, changed after load, changed after the reset of K, count of the reset of all,
    undo depth after the reset of K, undo depth after the reset of all, changed after all undos)"""
    spec, osp = SPEC[idx], other_of(idx)
    K, O = spec[1], osp[1]
    d = default_text(spec)
    kv, ov = alt_values(spec), alt_values(osp)
    a1, o1 = kv[0][1], ov[0][1]
    texts = [
        "%s=%s\n%s=%s\n" % (K, a1, O, o1),
        "junk\n%s = %s \nnosuch.key=1\n# note\n%s=%s\n%s=zz\n" % (K, a1, O, o1, K),   # three lines it cannot apply, one later line for K refused
        "%s=%s\n%s=%s\n" % (K, a1, K, d),  # the later line wins: K is back at the default
        "%s=%s\n" % (O, o1),
        "",
    ]
    out = []
    for t in texts:
        m = Model()
        bad = m.load(t)
        ch0 = m.changed()
        m.reset_one(K)
        ch1 = m.changed()
        u1 = m.c
        n = m.reset_all()
        assert m.changed() == "" and m.save() == Model().save()
        u2 = m.c
        while m.undo():
            pass
        out.append((t, bad, ch0, ch1, n, u1, u2, m.changed()))
        assert m.changed() == ch0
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
    return "a decimal number %s %s up to %s (bounds compared to double precision), default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


CL = {
    "d1": "the setting has a one-line rule text 'key: rule, default D' built from its kind, its words or bounds and its default (a key that is not declared has an empty text)",
    "d2": "the listing shows every declared setting in key order as 'key = value' with ' (default D)' after a value that differs from the default, the changed listing shows only those settings, and a key that is not declared has no line",
    "d3": "resetting the setting puts it back to its default as one journaled step that undo restores and redo applies again; a setting already at its default records nothing; a key that is not declared is refused with a message naming it and changes nothing; a Set, a reset or a reset of all made while two or more redo entries are pending discards them",
    "d4": "resetting all settings puts every changed setting back to its default as one journaled step and reports how many changed (no step when none), one undo restores all of them at once and one redo resets them again",
    "d5": "after a settings text is loaded (refused lines counted, journal cleared) a reset and a reset of all act on the loaded values, the saved text is then the all-default text, and undo brings the loaded values back",
}


def build_rows(reg):
    rows = []
    for idx, spec in enumerate(SPEC):
        rid, key, does = spec[0], spec[1], spec[5]
        par, pdir = reg[rid]
        assert par["status"] == "open" and par["domain"] == "SPLIT" and all(a["test_id"].startswith("T-") for a in par["acceptance"]), rid
        assert ("modelled with the " in par["statement"]) and (" " + key + " as ") in par["statement"], rid
        code = rid.split("-")[1]
        test = "FamCensusOneHundredSixtyTwo" + camel(key)
        op = "the %s %s as %s" % (re.search(r"modelled with the ([a-z ,]+?) %s as " % re.escape(key), par["statement"]).group(1), key, type_text(spec))
        parent = re.match(r"The part of (D8-[A-Z0-9-]+) not covered", par["statement"]).group(1)
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "test": test, "spec": spec, "op": op, "does": does, "parent": parent, "clauses": dict(CL),
            "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx), "old_statement": par["statement"],
            "statement": ("Dino 8's own handling of the setting %s (%s), a model setting that is %s: it writes the setting's rule as one line of text, shows the value in the settings listing (with the default beside a changed value), puts it back to its default as one undoable step (nothing recorded when it already holds the default, a key that is not declared refused with a message naming it), puts all settings back as one undoable step, and acts on values that a loaded settings text has set." % (key, does, type_text(spec))),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredsixtytwo_tests.cpp: %s described, listed, reset one and all in a 36-step script with pending redo entries (set, reset and reset of all in the middle of the list) and after 5 loaded settings texts; the value rules of the setting are also offered its accepted and refused texts" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "description text, listing text, counts, depths and values compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    assert len({s[1] for s in SPEC}) == len(SPEC)
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredsixtytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census162 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <string>", "#include <vector>", "", '#include "../fam_censusonehundredsixtytwo_types.h"', "", "namespace fam_censusonehundredsixtytwo {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    for s in sorted(SPEC, key=lambda s: s[1]):
        D.append("    {%s, '%s', %s, %s}," % (q(s[1]), s[2], q(default_text(s)), q(describe(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<ManyCase> k_many = {")
    for name, items, ch, sv in many_cases():
        D.append("    {%s, {%s}, %s, %s}," % (q(name), ", ".join("{%s, %s, %s}" % (q(k), q(t), q(c)) for k, t, c in items), q(ch), q(sv)))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for idx, r in enumerate(rows):
        spec = r["spec"]
        osp = other_of(idx)
        acc, rej = offers(spec)
        assert len(acc) >= 4 and len(rej) >= 4, (r["id"], len(acc), len(rej))
        script = undo_script(spec, acc)
        lc = load_cases(spec, acc, rej)
        assert len(lc) == 22
        rs = reset_script(idx)
        assert len(rs) == 36, len(rs)
        rl = reset_loads(idx)
        assert len(rl) == 5
        ov = alt_values(osp)
        D.append("    {%s, %s, '%s', %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec))))
        D.append("     {" + ", ".join(q(w) for w in (spec[4] if spec[2] == "c" else [])) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(sq(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "},")
        D.append("     %s, %s, %s, %s," % (q(describe(spec)), q(osp[1]), q(ov[0][1]), q(ov[0][0])))
        D.append("     {" + ", ".join("{'%s', '%s', %s, %s, %d, %s, %s, %d, %d, %s}" % (o, w, q(t), "true" if ok else "false", n, q(vk), q(vo), u, rd, q(ch)) for o, w, t, ok, n, vk, vo, u, rd, ch in rs) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s, %s, %d, %d, %d, %s}" % (q(t), b, q(c0), q(c1), n, u1, u2, q(cz)) for t, b, c0, c1, n, u1, u2, cz in rl) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredsixtytwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredsixtytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredsixtytwo_data.h through fam_censusonehundredsixtytwo_support.h.",
         '#include "data/fam_censusonehundredsixtytwo_data.h"', '#include "fam_censusonehundredsixtytwo_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredsixtytwo::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        T.append("  // relied on, not claimed: the value rules the reset and the listing are built on (declared table, accepted and refused texts, save and reload, load, undo and redo)")
        for fn in ("CheckDeclared", "CheckAccepts", "CheckRefuses", "CheckSaveReload", "CheckLoad", "CheckUndoRedo"):
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("  // clause: %s d1" % rid)
        T.append('  %sCheckDescribe("%s");' % (ns, rid))
        T.append("  // clause: %s d2" % rid)
        T.append('  %sCheckListing("%s");' % (ns, rid))
        T.append("  // clause: %s d3" % rid)
        T.append("  // clause: %s d4" % rid)
        T.append('  %sCheckResetScript("%s");' % (ns, rid))
        T.append('  %sCheckResetMany("%s", false);' % (ns, rid))
        T.append("  // clause: %s d5" % rid)
        T.append('  %sCheckResetAfterLoad("%s");' % (ns, rid))
        T.append('  %sCheckResetMany("%s", true);' % (ns, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census162 2027-01-02: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredsixtytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredsixtytwo.py (oracle: a Python model of the setting kinds, the rule text, the listing format and a journal of changes, resets and undo); clauses %s all asserted; narrowed to Dino 8's own description, listing and reset of %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["key"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "parent": r["parent"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def registry_lines():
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
    src = open(path, encoding="utf-8").read()
    a = src.index("inline std::vector<Spec> BuildRegistry() {\n  return {\n") + len("inline std::vector<Spec> BuildRegistry() {\n  return {\n")
    b = src.index("  };\n}\n", a)
    return src[:a] + "\n".join(registry_lines()) + "\n" + src[b:]


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredsixtytwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredsixtytwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredsixtytwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    hp = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "settings_reset_censusonehundredsixtytwo.h")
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
