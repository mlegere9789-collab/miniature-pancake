#!/usr/bin/env python3
"""Oracle generator of the census159 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfiftynine_data.h, dino8-kernel/tests/extra/fam_censusonehundredfiftynine_tests.cpp and
tools/xo/family_harness/censusonehundredfiftynine_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 6131
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-BLENDER-CENSUS-2198', 'gp.layer.use_lights', 'b', False, None, 'Grease Pencil Layer Use Lights', 'whether a drawing layer is lit by the scene lights'),
    ('D8-BLENDER-CENSUS-2199', 'gp.onion.frames_before', 'i', 1, (0, 120), 'Grease Pencil Onion Skinning', 'the number of ghost frames shown before the current frame'),
    ('D8-BLENDER-CENSUS-2200', 'gp.multiframe.enabled', 'b', False, None, 'Grease Pencil Multiframe Editing', 'whether editing acts on several frames at once'),
    ('D8-BLENDER-CENSUS-2201', 'gp.interpolation.easing', 'c', 'linear', ['linear', 'sine', 'quad', 'cubic', 'quart', 'quint', 'expo', 'circ', 'back', 'bounce', 'elastic'], 'Grease Pencil Interpolation', 'the easing curve used between two keyed drawings'),
    ('D8-BLENDER-CENSUS-2206', 'gp.drawing_plane', 'c', 'view', ['view', 'front', 'side', 'top', 'cursor'], 'Grease Pencil Drawing Plane', 'the plane that new strokes are drawn on'),
    ('D8-BLENDER-CENSUS-2208', 'gp.stabilizer.radius_px', 'i', 35, (0, 200), 'Grease Pencil Stabilizer', 'the distance in pixels that the pen may travel before the smoothed stroke follows'),
    ('D8-BLENDER-CENSUS-2215', 'gp.autofill.gap_px', 'i', 0, (0, 50), 'Grease Pencil Strokes Auto-Fill', 'the widest gap in pixels that automatic filling closes'),
    ('D8-BLENDER-CENSUS-2216', 'gp.autolock.enabled', 'b', False, None, 'Grease Pencil Autolock Layers', 'whether every layer except the active one is locked'),
    ('D8-BLENDER-CENSUS-2219', 'gp.smooth.iterations', 'i', 1, (0, 100), 'Grease Pencil Smooth Strokes', 'the number of smoothing passes over a stroke'),
    ('D8-BLENDER-CENSUS-2220', 'gp.simplify.error', 'r', 0.01, (0.0, 10.0, True), 'Grease Pencil Simplify Strokes', 'the largest distance a simplified stroke may move from the original stroke'),
    ('D8-BLENDER-CENSUS-2227', 'gp.eraser.mode', 'c', 'soft', ['point', 'hard', 'soft', 'stroke'], 'Grease Pencil Eraser Modes', 'how the eraser removes stroke material'),
    ('D8-BLENDER-CENSUS-2202', 'gp.stroke_placement', 'c', 'origin', ['origin', 'cursor', 'surface', 'stroke'], 'Grease Pencil Stroke Placement Origin', 'where new strokes are placed in depth'),
    ('D8-BLENDER-CENSUS-2203', 'gp.stroke_placement', 'c', 'origin', ['origin', 'cursor', 'surface', 'stroke'], 'Grease Pencil Stroke Placement 3D Cursor', 'where new strokes are placed in depth'),
    ('D8-BLENDER-CENSUS-2204', 'gp.stroke_placement', 'c', 'origin', ['origin', 'cursor', 'surface', 'stroke'], 'Grease Pencil Stroke Placement Surface', 'where new strokes are placed in depth'),
    ('D8-BLENDER-CENSUS-2205', 'gp.stroke_placement', 'c', 'origin', ['origin', 'cursor', 'surface', 'stroke'], 'Grease Pencil Stroke Placement Stroke', 'where new strokes are placed in depth'),
    ('D8-BLENDER-CENSUS-2228', 'gp.canvas.grid_lines', 'i', 10, (1, 100), 'Grease Pencil Canvas Grid', 'the number of lines of the drawing grid on each side'),
    ('D8-BLENDER-CENSUS-2229', 'gp.layer.isolated', 'b', False, None, 'Grease Pencil Isolate Layer', 'whether only the chosen layer is shown'),
    ('D8-BLENDER-CENSUS-2230', 'gp.layer.locked', 'b', False, None, 'Grease Pencil Lock Layer', 'whether the layer is protected from editing'),
    ('D8-BLENDER-CENSUS-2231', 'gp.layer.hidden', 'b', False, None, 'Grease Pencil Hide Layer', 'whether the layer is hidden from the view'),
    ('D8-BLENDER-CENSUS-2237', 'sequencer.channel_count', 'i', 32, (1, 128), 'Sequencer Channels', 'the number of channels of the editing timeline'),
    ('D8-BLENDER-CENSUS-2245', 'sequencer.fade.seconds', 'r', 1.0, (0.0, 60.0, False), 'Sequencer Strip Fades', 'the length in seconds of a fade in or fade out'),
    ('D8-BLENDER-CENSUS-2246', 'sequencer.strip.scale', 'r', 1.0, (0.0, 100.0, True), 'Sequencer Strip Transform', 'the size factor of a strip in the output image'),
    ('D8-BLENDER-CENSUS-2247', 'sequencer.strip.crop_px', 'i', 0, (0, 16384), 'Sequencer Strip Crop', 'the number of pixels trimmed from each edge of a strip'),
    ('D8-BLENDER-CENSUS-2248', 'sequencer.strip.blend_type', 'c', 'replace', ['replace', 'cross', 'add', 'subtract', 'multiply', 'screen', 'overlay', 'alpha_over'], 'Sequencer Strip Blend Mode', 'how a strip is blended with the strips below it'),
    ('D8-BLENDER-CENSUS-2249', 'sequencer.strip.color_tag', 'c', 'none', ['none', 'color_01', 'color_02', 'color_03', 'color_04', 'color_05', 'color_06', 'color_07', 'color_08', 'color_09'], 'Sequencer Strip Color Tag', 'the colour label of a strip'),
    ('D8-BLENDER-CENSUS-2250', 'sequencer.strip.speed', 'r', 1.0, (0.01, 100.0, False), 'Sequencer Strip Speed', 'the playback speed factor of a strip, from one hundredth to one hundred'),
    ('D8-BLENDER-CENSUS-2251', 'sequencer.strip.show_waveform', 'b', False, None, 'Sequencer Strip Sound Waveform', 'whether the waveform of an audio strip is drawn'),
    ('D8-BLENDER-CENSUS-2253', 'sequencer.multicam.source_channel', 'i', 1, (1, 128), 'Sequencer Multicam', 'the channel that a multi-camera strip currently shows'),
    ('D8-BLENDER-CENSUS-2255', 'sequencer.scope.kind', 'c', 'none', ['none', 'histogram', 'waveform', 'vectorscope', 'parade'], 'Sequencer Scopes Histogram', 'which analysis scope the preview shows'),
    ('D8-BLENDER-CENSUS-2256', 'sequencer.scope.kind', 'c', 'none', ['none', 'histogram', 'waveform', 'vectorscope', 'parade'], 'Sequencer Scopes Waveform', 'which analysis scope the preview shows'),
    ('D8-BLENDER-CENSUS-2257', 'sequencer.scope.kind', 'c', 'none', ['none', 'histogram', 'waveform', 'vectorscope', 'parade'], 'Sequencer Scopes Vectorscope', 'which analysis scope the preview shows'),
    ('D8-BLENDER-CENSUS-2258', 'sequencer.scope.kind', 'c', 'none', ['none', 'histogram', 'waveform', 'vectorscope', 'parade'], 'Sequencer Scopes Parade', 'which analysis scope the preview shows'),
    ('D8-BLENDER-CENSUS-2259', 'sequencer.preview.show_frame_overlay', 'b', False, None, 'Sequencer Frame Overlay', 'whether a reference frame is drawn over the preview'),
    ('D8-BLENDER-CENSUS-2260', 'sequencer.preview.show_safe_areas', 'b', False, None, 'Sequencer Safe Areas', 'whether the safe title and action areas are drawn over the preview'),
    ('D8-BLENDER-CENSUS-2261', 'sequencer.channel.muted', 'b', False, None, 'Sequencer Channel Mute', 'whether a channel is silent and invisible'),
    ('D8-BLENDER-CENSUS-2262', 'sequencer.channel.locked', 'b', False, None, 'Sequencer Channel Lock', 'whether a channel is protected from editing'),
    ('D8-BLENDER-CENSUS-2264', 'sequencer.snapping.enabled', 'b', True, None, 'Sequencer Snapping', 'whether moved strips snap to frames and to other strips'),
    ('D8-BLENDER-CENSUS-2271', 'sequencer.cache.location', 'c', 'memory', ['memory', 'disk'], 'Sequencer Video Cache Settings', 'where cached frames are kept'),
    ('D8-BLENDER-CENSUS-2272', 'sequencer.proxy.size', 'c', 'quarter', ['quarter', 'half', 'three_quarter', 'full'], 'Sequencer Proxy Build', 'the size of the proxy copies relative to the source'),
    ('D8-BLENDER-CENSUS-2276', 'sequencer.timeline.show_overlays', 'b', True, None, 'Sequencer Timeline Overlays', 'whether strip overlays are drawn on the timeline'),
    ('D8-BLENDER-CENSUS-2287', 'clip.distortion_model', 'c', 'polynomial', ['polynomial', 'division', 'nuke', 'brown'], 'Movie Clip Distortion Model', 'the lens distortion model of a tracked clip'),
    ('D8-BLENDER-CENSUS-1678', 'view.camera.passepartout_alpha', 'r', 0.5, (0.0, 1.0, False), 'Camera Passepartout', 'how strongly the area outside the camera frame is dimmed'),
    ('D8-BLENDER-CENSUS-1670', 'view.material_preview.scene_lights', 'b', False, None, 'Scene Lights', 'whether the scene lights are used in the material preview'),
    ('D8-BLENDER-CENSUS-1672', 'view.material_preview.show_hdri_spheres', 'b', False, None, 'HDRI Preview Spheres', 'whether reference spheres are shown in the material preview'),
    ('D8-BLENDER-CENSUS-1675', 'view.xray_alpha', 'r', 0.5, (0.0, 1.0, False), 'X-Ray Mode', 'how transparent solid surfaces become in see-through mode'),
    ('D8-BLENDER-CENSUS-1709', 'view.smooth_view_ms', 'i', 200, (0, 1000), 'Smooth View', 'the duration in milliseconds of an animated view change'),
    ('D8-BLENDER-CENSUS-1666', 'view.shading.cavity', 'b', False, None, 'Cavity', 'whether creases are shaded in solid mode'),
    ('D8-BLENDER-CENSUS-1842', 'mesh.mirror_topology', 'b', False, None, 'Mirror Topology', 'whether mirroring follows the mesh connectivity'),
    ('D8-BLENDER-CENSUS-1849', 'transform.sticky_selection', 'b', False, None, 'Sticky Selection Mode', 'whether the selection mode is kept while transforming'),
    ('D8-BLENDER-CENSUS-1810', 'transform.pivot', 'c', 'median_point', ['median_point', 'bounding_box_center', 'cursor', 'individual_origins', 'active_element'], 'Pivot 3D Cursor', 'the point that a rotation or scale turns about'),
    ('D8-BLENDER-CENSUS-1811', 'transform.pivot', 'c', 'median_point', ['median_point', 'bounding_box_center', 'cursor', 'individual_origins', 'active_element'], 'Pivot Individual Origins', 'the point that a rotation or scale turns about'),
    ('D8-BLENDER-CENSUS-1813', 'transform.pivot', 'c', 'median_point', ['median_point', 'bounding_box_center', 'cursor', 'individual_origins', 'active_element'], 'Pivot Active Element', 'the point that a rotation or scale turns about'),
    ('D8-BLENDER-CENSUS-1814', 'transform.pivot_only_locations', 'b', False, None, 'Pivot Only Locations', 'whether a transform moves only the locations of the origins'),
    ('D8-BLENDER-CENSUS-1818', 'transform.orientation', 'c', 'global', ['global', 'local', 'normal', 'gimbal', 'view', 'cursor', 'custom'], 'Orientation Gimbal', 'the axes that a transform works along'),
    ('D8-BLENDER-CENSUS-1819', 'transform.orientation', 'c', 'global', ['global', 'local', 'normal', 'gimbal', 'view', 'cursor', 'custom'], 'Orientation View', 'the axes that a transform works along'),
    ('D8-BLENDER-CENSUS-1820', 'transform.orientation', 'c', 'global', ['global', 'local', 'normal', 'gimbal', 'view', 'cursor', 'custom'], 'Orientation Cursor', 'the axes that a transform works along'),
    ('D8-BLENDER-CENSUS-1822', 'transform.orientation', 'c', 'global', ['global', 'local', 'normal', 'gimbal', 'view', 'cursor', 'custom'], 'Orientation Custom', 'the axes that a transform works along'),
    ('D8-BLENDER-CENSUS-1830', 'proportional.falloff', 'c', 'smooth', ['smooth', 'sphere', 'root', 'inverse_square', 'sharp', 'linear', 'constant', 'random'], 'Proportional Falloff Inverse Square', 'the curve by which the influence falls off with distance'),
    ('D8-BLENDER-CENSUS-1834', 'proportional.falloff', 'c', 'smooth', ['smooth', 'sphere', 'root', 'inverse_square', 'sharp', 'linear', 'constant', 'random'], 'Proportional Falloff Random', 'the curve by which the influence falls off with distance'),
    ('D8-BLENDER-CENSUS-2110', 'node_editor.snap_to_grid', 'b', True, None, 'Node Editor Snapping', 'whether moved nodes snap to a grid'),
]
TOKEN = {'D8-BLENDER-CENSUS-2202': 'origin', 'D8-BLENDER-CENSUS-2203': 'cursor', 'D8-BLENDER-CENSUS-2204': 'surface', 'D8-BLENDER-CENSUS-2205': 'stroke', 'D8-BLENDER-CENSUS-2255': 'histogram', 'D8-BLENDER-CENSUS-2256': 'waveform', 'D8-BLENDER-CENSUS-2257': 'vectorscope', 'D8-BLENDER-CENSUS-2258': 'parade', 'D8-BLENDER-CENSUS-1810': 'cursor', 'D8-BLENDER-CENSUS-1811': 'individual_origins', 'D8-BLENDER-CENSUS-1813': 'active_element', 'D8-BLENDER-CENSUS-1818': 'gimbal', 'D8-BLENDER-CENSUS-1819': 'view', 'D8-BLENDER-CENSUS-1820': 'cursor', 'D8-BLENDER-CENSUS-1822': 'custom', 'D8-BLENDER-CENSUS-1830': 'inverse_square', 'D8-BLENDER-CENSUS-1834': 'random'}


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
        test = "FamCensusOneHundredFiftyNine" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": ("Dino 8 keeps the %s setting (%s) as the model setting %s, %s:" % (name, does, key, type_text(spec))) + (" the word %s is one of its declared words;" % tok if tok else "") + " it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change.",
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredfiftynine_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftynine.py - do not edit; regenerate with the script.",
         "// Case tables of the census159 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredfiftynine_types.h"', "", "namespace fam_censusonehundredfiftynine {", ""]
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
    D.append("}  // namespace fam_censusonehundredfiftynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfiftynine_data.h through fam_censusonehundredfiftynine_support.h.",
         '#include "data/fam_censusonehundredfiftynine_data.h"', '#include "fam_censusonehundredfiftynine_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredfiftynine::"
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
        notes = "P2 census159 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredfiftynine_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfiftynine.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def registry_lines():
    """the Mk... lines of BuildRegistry in the header, one per SPEC entry in SPEC order"""
    out = []
    seen = set()
    for s in SPEC:
        key, kind, d, par = s[1], s[2], s[3], s[4]
        if key in seen:
            continue
        seen.add(key)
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
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfiftynine_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfiftynine_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfiftynine_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    hp = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "blender_limit_settings_censusonehundredfiftynine.h")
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
