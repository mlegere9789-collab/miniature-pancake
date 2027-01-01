#!/usr/bin/env python3
"""Oracle generator of the census135 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthirtyfive_data.h, dino8-kernel/tests/extra/fam_censusonehundredthirtyfive_tests.cpp and
tools/xo/family_harness/censusonehundredthirtyfive_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 6422
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    # Blender rows
    ('D8-BLENDER-CENSUS-0981', 'object_display.show_name', 'b', False, None, 'Object Viewport Display Show Name', 'an object in the viewport drawn with its name beside it'),
    ('D8-BLENDER-CENSUS-0982', 'object_display.show_axes', 'b', False, None, 'Object Viewport Display Show Axes', 'an object in the viewport drawn with its local axes'),
    ('D8-BLENDER-CENSUS-0983', 'object_display.show_wire', 'b', False, None, 'Object Viewport Display Show Wire', 'an object in the viewport drawn with its wire over the shading'),
    ('D8-BLENDER-CENSUS-0984', 'object_display.show_texture_space', 'b', False, None, 'Object Viewport Display Show Texture Space', 'an object in the viewport drawn with the box of its texture space'),
    ('D8-BLENDER-CENSUS-0986', 'object_display.show_in_front', 'b', False, None, 'Object Viewport Display Show In Front', 'an object in the viewport drawn in front of the others'),
    ('D8-BLENDER-CENSUS-1117', 'copy_preferences.duplicate_metaball', 'b', False, None, 'Preference Duplicate Metaball Data', 'a copy of an object that also copies its metaball data'),
    ('D8-BLENDER-CENSUS-1119', 'copy_preferences.duplicate_surface', 'b', False, None, 'Preference Duplicate Surface Data', 'a copy of an object that also copies its surface data'),
    ('D8-BLENDER-CENSUS-1120', 'copy_preferences.duplicate_text', 'b', False, None, 'Preference Duplicate Text Data', 'a copy of an object that also copies its text data'),
    ('D8-BLENDER-CENSUS-1122', 'copy_preferences.duplicate_camera', 'b', True, None, 'Preference Duplicate Camera Data', 'a copy of an object that also copies its camera data'),
    ('D8-BLENDER-CENSUS-1757', 'overlay_paint.mask_opacity', 'r', 0.75, (0, 1, False), 'Overlay Texture Paint Mask Opacity', 'the paint mask overlay drawn with an opacity'),
    ('D8-BLENDER-CENSUS-1773', 'gizmo_light.size', 'i', 75, (10, 200), 'Gizmo Light Size', 'the light gizmo drawn at a size in percent'),
    ('D8-BLENDER-CENSUS-1914', 'sculpt_dyntopo.detail_size', 'r', 12, (0.5, 1000, False), 'Sculpt Brush Dynamic Topology Detail Size', 'a sculpt brush that refines the mesh to a detail size'),
    ('D8-BLENDER-CENSUS-1826', 'proportional_edit.locked_only', 'b', False, None, 'Proportional Editing Locked', 'proportional editing that acts on the locked parts only'),
    ('D8-BLENDER-CENSUS-1835', 'transform_merge.auto_vertices', 'b', False, None, 'Auto Merge Vertices', 'vertices that touch while moving being merged'),
    ('D8-BLENDER-CENSUS-1977', 'auto_key.only_insert_needed', 'b', False, None, 'Auto Keying Only Insert Needed', 'automatic keys inserted only when the value changed'),
    ('D8-BLENDER-CENSUS-2197', 'pencil_layer.opacity', 'r', 1, (0, 1, False), 'Grease Pencil Layer Opacity', 'a layer of pencil strokes drawn with an opacity'),
    ('D8-BLENDER-CENSUS-2434', 'performance_overlay.show_frame_rate', 'b', False, None, 'Performance Overlay Frame Rate', 'the playback speed shown in the performance overlay'),
    ('D8-BLENDER-CENSUS-1754', 'overlay_weight.show_contours', 'b', False, None, 'Overlay Weight Paint Contours', 'weights drawn with contour lines'),
    ('D8-BLENDER-CENSUS-1755', 'overlay_weight.zero_weights', 'c', 'none', ['none', 'active', 'inverted'], 'Overlay Weight Paint Zero Weights', 'the vertices with no weight highlighted for none, for the active group or for the inverse'),
    ('D8-BLENDER-CENSUS-1756', 'overlay_vertex_paint.show_wire', 'b', False, None, 'Overlay Vertex Paint Show Wireframe', 'the wire shown in vertex paint'),
    ('D8-BLENDER-CENSUS-1749', 'overlay_edit_mesh.show_statistics', 'b', False, None, 'Overlay Mesh Edit Mode Statistics', 'counts of the elements shown in mesh edit'),
    ('D8-BLENDER-CENSUS-1748', 'overlay_edit_mesh.show_retopology', 'b', False, None, 'Overlay Mesh Edit Mode Retopology', 'a retopology overlay shown in mesh edit'),
    ('D8-BLENDER-CENSUS-1759', 'overlay_camera.show_frustum', 'b', True, None, 'Overlay Camera Frustum', 'the view volume of a camera drawn'),
    ('D8-BLENDER-CENSUS-1761', 'overlay_light.show_gizmo', 'b', True, None, 'Overlay Light Gizmo', 'the handles of a light drawn'),
    ('D8-BLENDER-CENSUS-1784', 'snap_target.edge', 'b', False, None, 'Snap To Edge', 'snapping that targets edges'),
    ('D8-BLENDER-CENSUS-1785', 'snap_target.face', 'b', False, None, 'Snap To Face', 'snapping that targets faces'),
    ('D8-BLENDER-CENSUS-1786', 'snap_target.volume', 'b', False, None, 'Snap To Volume', 'snapping that targets the inside of objects'),
    ('D8-BLENDER-CENSUS-1789', 'snap_target.face_project', 'b', False, None, 'Snap To Face Project', 'snapping that projects onto faces'),
    ('D8-BLENDER-CENSUS-1791', 'snap_source.closest', 'b', False, None, 'Snap With Closest', 'snapping that uses the nearest point of the moved items'),
    ('D8-BLENDER-CENSUS-1794', 'snap_source.active', 'b', False, None, 'Snap With Active', 'snapping that uses the active element'),
    ('D8-BLENDER-CENSUS-1798', 'snap_rotation.align_to_target', 'b', False, None, 'Snap Align Rotation To Target', 'snapping that turns the moved item to the snap target'),
    ('D8-BLENDER-CENSUS-1800', 'snap_project.individual', 'b', False, None, 'Snap Project Individual Elements', 'snapping that projects each element by itself'),
    ('D8-BLENDER-CENSUS-1807', 'snap_peel.object', 'b', False, None, 'Snap Peel Object', 'snapping that sticks to the nearest surface along the view'),
    ('D8-BLENDER-CENSUS-1808', 'snap_rotation.use_face', 'b', False, None, 'Snap Use Rotation', 'snapping that turns the item to the target face'),
    # Revit rows
    ('D8-REVIT-CENSUS-1148', 'wheel_navigation.size', 'i', 64, (16, 256), 'Navigation Wheel Size', 'a navigation wheel drawn at a size in pixels'),
    ('D8-REVIT-CENSUS-1149', 'wheel_navigation.opacity', 'r', 0.8, (0, 1, False), 'Navigation Wheel Opacity', 'a navigation wheel drawn with an opacity'),
    ('D8-REVIT-CENSUS-0405', 'repeating_detail.maximum_spacing', 'r', 300, (0, 100000, True), 'Repeating Detail Maximum Spacing', 'a repeated detail laid out with a largest gap between copies'),
    ('D8-REVIT-CENSUS-0404', 'repeating_detail.fixed_number', 'i', 5, (1, 1000), 'Repeating Detail Fixed Number', 'a repeated detail laid out as a fixed count of copies'),
    ('D8-REVIT-CENSUS-0400', 'repeating_detail.layout_rule', 'c', 'fixed_distance', ['fixed_distance', 'fixed_number', 'maximum_spacing', 'fill_available'], 'Repeating Detail Layout Rule', 'the rule that spaces the copies of a repeated detail'),
    ('D8-REVIT-CENSUS-0781', 'plan_view.cut_plane_height', 'r', 1.2, (-100, 100, False), 'Plan View Cut Plane Height', 'the height at which a plan view cuts the elements'),
    ('D8-REVIT-CENSUS-0883', 'split_gap.joint_width', 'r', 0, (0, 1000, False), 'Split With Gap Joint Width', 'a split that leaves a gap of a width'),
    ('D8-REVIT-CENSUS-0471', 'analytical_view.show_model', 'b', False, None, 'Show Analytical Model', 'the analytical elements shown in the view'),
    ('D8-REVIT-CENSUS-0461', 'stair_annotation.tread_numbers', 'b', False, None, 'Stair Tread Number Annotation', 'the tread numbers written along a stair run'),
    # Archicad rows
    ('D8-ARCHICAD-CENSUS-0611', 'snap_points.intersection', 'b', True, None, 'Intersection Snap', 'a snap to the crossing of two edges'),
    ('D8-ARCHICAD-CENSUS-0615', 'snap_points.gravity', 'b', True, None, 'Gravity Snap', 'a snap of the cursor to the nearest hot edge or node'),
    ('D8-ARCHICAD-CENSUS-0197', 'dashed_line.dash_length', 'r', 4, (0, 1000, True), 'Dashed Line Dash Length', 'a dashed line type built from dashes of a length'),
    ('D8-ARCHICAD-CENSUS-0210', 'surface_preview.shape', 'c', 'sphere', ['sphere', 'cube', 'plane'], 'Surface Preview Shape', 'the shape on which the look of a material is previewed'),
    # AutoCAD rows
    ('D8-AUTOCAD-CENSUS-0171', 'regen.automatic', 'b', True, None, 'Automatic Regeneration', 'the drawing regenerated automatically after a change'),
    ('D8-AUTOCAD-CENSUS-0141', 'mtext_editor.auto_capitals', 'b', False, None, 'Multiline Text Auto Capitals', 'the text editor that types capitals by itself'),
    ('D8-AUTOCAD-CENSUS-0166', 'raster_import.display_quality', 'i', 0, (0, 100), 'Imported Page Display Quality', 'an imported page description shown with a display quality'),
    ('D8-AUTOCAD-CENSUS-0182', 'polysolid.justify', 'c', 'left', ['left', 'centre', 'right'], 'Polysolid Justification', 'a polysolid whose path sits at the left, centre or right of its width'),
    ('D8-AUTOCAD-CENSUS-1197', 'layer_dialog.dim_unused_names', 'b', False, None, 'Layer Dialog Dim Unused Names', 'the names of unused layers shown dimmed'),
    ('D8-AUTOCAD-CENSUS-0995', 'tooltip_appearance.background_colour', 'k', '#FFFFE0', None, 'Tooltip Appearance Colour', 'a tooltip drawn with a background colour'),
    ('D8-AUTOCAD-CENSUS-1407', 'ucs_icon.colour', 'k', '#00FF00', None, 'Coordinate Icon Colour', 'the coordinate system icon drawn in a colour'),
    ('D8-REVIT-CENSUS-2371', 'element_owner.label', 't', '', (32, True), 'Edited By Label', 'the label of the user who owns an element, empty when no one does'),
    # SketchUp rows
    ('D8-SKETCHUP-CENSUS-0113', 'modifier_copy.toggle', 'b', False, None, 'Copy Toggle', 'a modifier that switches copy mode on in move and rotate'),
    ('D8-SKETCHUP-CENSUS-0115', 'modifier_scale.uniform', 'b', False, None, 'Uniform Scale Toggle', 'a modifier that switches proportional scaling on a grip'),
    ('D8-SKETCHUP-CENSUS-0140', 'modifier_orbit.constrain', 'b', False, None, 'Orbit Constrain Toggle', 'a modifier that switches the gravity of the orbit'),
    ('D8-SKETCHUP-CENSUS-0139', 'modifier_tape.guide_creation', 'b', False, None, 'Tape Guide Creation Toggle', 'a modifier that switches the tape between measuring and drawing a guide'),
    ('D8-SKETCHUP-CENSUS-0600', 'layout_layer.default_name', 't', 'Default', (64, False), 'Default Layer Name', 'the layer of a page document that is called by a default name'),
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
        # one and a few units in the last place around both bounds: the bound comparison is exact double precision, not a tolerance
        for b in (lo, hi):
            up, dn = b, b
            for _ in range(4):
                up, dn = math.nextafter(up, math.inf), math.nextafter(dn, -math.inf)
                cands += [repr(up), repr(dn)]
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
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
        test = "FamCensusOneHundredThirtyFive" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredthirtyfive_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def mk_line(s):
    kind, par = s[2], s[4]
    if kind == "b":
        return '      ms::MkSwitch("%s", %s),' % (s[1], "true" if s[3] else "false")
    if kind == "c":
        return '      ms::MkChoice("%s", {%s}, "%s"),' % (s[1], ", ".join('"%s"' % w for w in par), s[3])
    if kind == "i":
        return '      ms::MkWhole("%s", %d, %d, %d),' % (s[1], s[3], par[0], par[1])
    if kind == "r":
        return '      ms::MkReal("%s", %s, %s, %s, %s),' % (s[1], g12(s[3]), g12(par[0]), g12(par[1]), "true" if par[2] else "false")
    if kind == "k":
        return '      ms::MkColour("%s", "%s"),' % (s[1], s[3])
    return '      ms::MkText("%s", "%s", %d, %s),' % (s[1], s[3], par[0], "true" if par[1] else "false")


def header_text():
    p = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "model_family_settings_censusonehundredthirtyfive.h")
    h = open(p, encoding="utf-8").read()
    a = h.index("  return {\n") + len("  return {\n")
    b = h.index("\n  };\n}", a)
    return p, h[:a] + "\n".join(mk_line(s) for s in SPEC) + h[b:]


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyfive.py - do not edit; regenerate with the script.",
         "// Case tables of the census135 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredthirtyfive_types.h"', "", "namespace fam_censusonehundredthirtyfive {", ""]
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
    D.append("}  // namespace fam_censusonehundredthirtyfive")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthirtyfive.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredthirtyfive_data.h through fam_censusonehundredthirtyfive_support.h.",
         '#include "data/fam_censusonehundredthirtyfive_data.h"', '#include "fam_censusonehundredthirtyfive_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredthirtyfive::"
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
        notes = "P2 census135 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredthirtyfive_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthirtyfive.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    hp, ht = header_text()
    outs = {
        hp: ht,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthirtyfive_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthirtyfive_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredthirtyfive_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
