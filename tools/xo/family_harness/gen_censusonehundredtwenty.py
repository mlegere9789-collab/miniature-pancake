#!/usr/bin/env python3
"""Oracle generator of the census120 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwenty_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwenty_tests.cpp and
tools/xo/family_harness/censusonehundredtwenty_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 7640
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-RHINO-CENSUS-0002', 'divide_along_curve.object_count', 'i', 10, (2, 1000), 'Divide Along Curve', 'objects placed at equal steps along a curve, with a count'),
    ('D8-RHINO-CENSUS-0003', 'developable.ruling_count', 'i', 20, (2, 500), 'Developable Rulings', 'a surface made developable from straight rulings, with a count of rulings'),
    ('D8-RHINO-CENSUS-0004', 'sporph.blend_fraction', 'r', 0.5, (0, 1, False), 'Sporph Blend', 'one surface morphed toward another by a fraction'),
    ('D8-RHINO-CENSUS-0084', 'spell_check.ignore_upper_case', 'b', False, None, 'Spell Check Upper Case', 'text checked for spelling, with words in capitals skipped or not'),
    ('D8-RHINO-CENSUS-0352', 'file_format.skp.import_unit', 'c', 'model', ['model', 'millimetres', 'centimetres', 'metres', 'inches'], 'SKP Import Unit', 'a sketch model file read into the document in a chosen unit'),
    ('D8-RHINO-CENSUS-0366', 'file_format.ghx.indent_width', 'i', 2, (0, 8), 'GHX Indent Width', 'a definition written as an xml text file, with an indent per level'),
    ('D8-RHINO-CENSUS-0367', 'file_format.gh.compress', 'b', True, None, 'GH Compression', 'a definition written as a binary file, compressed or not'),
    ('D8-RHINO-CENSUS-0368', 'file_format.rhp.load_at_start', 'b', True, None, 'RHP Load At Start', 'a plug-in file loaded when the application starts'),
    ('D8-RHINO-CENSUS-0369', 'file_format.rhi.confirm_install', 'b', True, None, 'RHI Confirm Install', 'an installer package asks before it installs'),
    ('D8-RHINO-CENSUS-0370', 'file_format.rui.merge_mode', 'c', 'ask', ['replace', 'merge', 'ask'], 'RUI Merge Mode', 'an interface customisation file replaces, merges into or asks about the current layout'),
    ('D8-RHINO-CENSUS-0371', 'file_format.rmtl.preview_size', 'i', 128, (16, 512), 'RMTL Preview Size', 'a material file with a preview picture of a chosen size'),
    ('D8-RHINO-CENSUS-0372', 'file_format.renv.backdrop_colour', 'k', '#87CEEB', None, 'RENV Backdrop Colour', 'an environment file with a backdrop colour'),
    ('D8-RHINO-CENSUS-0373', 'file_format.gha.folder_name', 't', 'Libraries', (64, False), 'GHA Folder Name', 'an assembly file found in a named folder'),
    ('D8-RHINO-CENSUS-0374', 'file_format.ghpy.timeout_seconds', 'r', 30, (0, 3600, True), 'GHPY Timeout', 'a python component file whose run is limited to a number of seconds'),
    ('D8-RHINO-CENSUS-0169', 'point3d.display_decimals', 'i', 3, (0, 15), 'Point3d Display Decimals', 'a double precision 3D point shown with a count of decimals'),
    ('D8-RHINO-CENSUS-0170', 'point3f.compare_tolerance', 'r', 0.000001, (0, 1, True), 'Point3f Compare Tolerance', 'a single precision 3D point compared within a tolerance'),
    ('D8-RHINO-CENSUS-0171', 'point2d.display_decimals', 'i', 4, (0, 12), 'Point2d Display Decimals', 'a 2D point shown with a count of decimals'),
    ('D8-RHINO-CENSUS-0172', 'point4d.minimum_weight', 'r', 0.000000001, (0, 1, True), 'Point4d Minimum Weight', 'a homogeneous 4D point whose weight may not fall below a minimum'),
    ('D8-RHINO-CENSUS-0173', 'vector3d.unitize_tolerance', 'r', 0.00000001, (0, 1, True), 'Vector3d Unitize Tolerance', 'a 3D vector scaled to unit length unless it is shorter than a tolerance'),
    ('D8-RHINO-CENSUS-0175', 'vector2d.angle_unit', 'c', 'degrees', ['degrees', 'radians', 'gradians'], 'Vector2d Angle Unit', 'a 2D vector whose direction is reported in a chosen angle unit'),
    ('D8-RHINO-CENSUS-0176', 'plane_surface.grid_spacing', 'r', 1, (0, 100000, True), 'Plane Surface Grid Spacing', 'a planar surface drawn with a grid of a chosen spacing'),
    ('D8-RHINO-CENSUS-0177', 'interval.swap_reversed_ends', 'b', False, None, 'Interval Swap Ends', 'a numeric interval whose reversed ends are swapped on entry'),
    ('D8-RHINO-CENSUS-0178', 'transform.matrix_layout', 'c', 'row_major', ['row_major', 'column_major'], 'Transform Matrix Layout', 'a 4x4 matrix written row by row or column by column'),
    ('D8-RHINO-CENSUS-0179', 'quaternion.normalise_on_set', 'b', True, None, 'Quaternion Normalise', 'a rotation quaternion scaled to unit length when set'),
    ('D8-RHINO-CENSUS-0180', 'nurbs_curve.new_degree', 'i', 3, (1, 11), 'NURBS Curve Degree', 'a NURBS curve created with a chosen degree'),
    ('D8-RHINO-CENSUS-0181', 'polyline_curve.simplify_angle_degrees', 'r', 2, (0, 180, False), 'Polyline Simplify Angle', 'a polyline treated as one curve, corners flatter than an angle removed'),
    ('D8-RHINO-CENSUS-0182', 'poly_curve.join_gap', 'r', 0.001, (0, 1000, False), 'Poly Curve Join Gap', 'joined curve segments that may leave a small gap'),
    ('D8-RHINO-CENSUS-0184', 'nurbs_surface.new_degree_u', 'i', 3, (1, 11), 'NURBS Surface Degree U', 'a NURBS surface created with a chosen degree in its first direction'),
    ('D8-RHINO-CENSUS-0185', 'rev_surface.sweep_degrees', 'r', 360, (0, 360, True), 'Revolution Sweep Angle', 'a surface of revolution swept through an angle'),
    ('D8-RHINO-CENSUS-0187', 'extrusion.cap_mode', 'c', 'both', ['none', 'bottom', 'top', 'both'], 'Extrusion Cap Mode', 'an extrusion object closed at none, one or both ends'),
    ('D8-RHINO-CENSUS-0188', 'brep.merge_coplanar_faces', 'b', False, None, 'Brep Merge Coplanar Faces', 'a boundary representation whose coplanar faces are merged'),
    ('D8-RHINO-CENSUS-0195', 'mesh_ngon.max_sides', 'i', 8, (5, 1000), 'Mesh Ngon Maximum Sides', 'a mesh polygon with more than four sides, up to a largest count'),
    ('D8-RHINO-CENSUS-0203', 'mesh_texture.channel_count', 'i', 1, (1, 8), 'Mesh Texture Channels', 'texture coordinates of a mesh kept in a number of channels'),
    ('D8-RHINO-CENSUS-0204', 'mesh_vertex_colour.fill', 'k', '#FFFFFF', None, 'Mesh Vertex Colour Fill', 'vertex colours of a mesh started from a fill colour'),
    ('D8-RHINO-CENSUS-0210', 'dimension.text_height', 'r', 2.5, (0, 1000, True), 'Dimension Text Height', 'a dimension whose text has a chosen height'),
    ('D8-RHINO-CENSUS-0211', 'linear_dimension.end_mark', 'c', 'arrow', ['arrow', 'tick', 'dot', 'none'], 'Linear Dimension End Mark', 'a linear dimension closed with a mark at each end'),
    ('D8-RHINO-CENSUS-0212', 'angular_dimension.decimals', 'i', 1, (0, 8), 'Angular Dimension Decimals', 'an angular dimension shown with a count of decimals'),
    ('D8-RHINO-CENSUS-0213', 'radial_dimension.prefix', 't', 'R', (16, True), 'Radial Dimension Prefix', 'a radial dimension whose text starts with a prefix'),
    ('D8-RHINO-CENSUS-0214', 'ordinate_dimension.axis', 'c', 'x', ['x', 'y', 'auto'], 'Ordinate Dimension Axis', 'an ordinate dimension measuring along one axis'),
    ('D8-RHINO-CENSUS-0215', 'text_entity.font_name', 't', 'Sans', (64, False), 'Text Entity Font', 'text annotation geometry set in a named font'),
    ('D8-RHINO-CENSUS-0216', 'text_3d.depth', 'r', 0.1, (0, 1000, False), 'Text 3D Depth', 'text drawn in 3D with a thickness'),
    ('D8-RHINO-CENSUS-0220', 'clipping_plane.show_edge', 'b', True, None, 'Clipping Plane Edge', 'a clipping plane drawn with a visible edge'),
    ('D8-RHINO-CENSUS-0223', 'area_mass.accuracy', 'c', 'normal', ['coarse', 'normal', 'fine'], 'Area Mass Accuracy', 'area, centroid and moments computed at a chosen accuracy'),
    ('D8-RHINO-CENSUS-0224', 'volume_mass.use_moments', 'b', False, None, 'Volume Mass Moments', 'volume and centroid computed with moments or without'),
    ('D8-RHINO-CENSUS-0225', 'intersection.tolerance', 'r', 0.001, (0, 1, True), 'Intersection Tolerance', 'intersection routines that use a tolerance'),
    ('D8-RHINO-CENSUS-0228', 'rtree.node_capacity', 'i', 8, (2, 64), 'Search Tree Node Capacity', 'a spatial search tree with a number of entries per node'),
    ('D8-RHINO-CENSUS-0230', 'flow_morph.keep_structure', 'b', False, None, 'Flow Morph Keep Structure', 'a morph flowing objects along a curve, keeping their structure or not'),
    ('D8-RHINO-CENSUS-0231', 'twist_morph.angle_degrees', 'r', 90, (-3600, 3600, False), 'Twist Morph Angle', 'a morph that twists about an axis by an angle'),
    ('D8-RHINO-CENSUS-0232', 'bend_morph.angle_degrees', 'r', 45, (-360, 360, False), 'Bend Morph Angle', 'a morph that bends along a spine by an angle'),
    ('D8-RHINO-CENSUS-0233', 'taper_morph.end_scale', 'r', 0.5, (0, 100, True), 'Taper Morph End Scale', 'a morph that tapers an object to a scale at its far end'),
    ('D8-RHINO-CENSUS-0234', 'stretch_morph.factor', 'r', 2, (0, 1000, True), 'Stretch Morph Factor', 'a morph that stretches an object along an axis by a factor'),
    ('D8-RHINO-CENSUS-0235', 'maelstrom_morph.turns', 'r', 1, (-100, 100, False), 'Maelstrom Morph Turns', 'a morph that swirls an object around a centre for some turns'),
    ('D8-RHINO-CENSUS-0247', 'rhino_list.initial_capacity', 'i', 16, (0, 1000000), 'List Initial Capacity', 'a list class with fast access, created with a capacity'),
    ('D8-RHINO-CENSUS-0248', 'archivable_dictionary.case_sensitive', 'b', True, None, 'Dictionary Key Case', 'a dictionary storable in a file whose keys are case sensitive or not'),
    ('D8-RHINO-CENSUS-0251', 'rhino_math.zero_tolerance', 'r', 0.00000000002, (0, 1, True), 'Math Zero Tolerance', 'math helpers that treat numbers below a tolerance as zero'),
    ('D8-RHINO-CENSUS-0268', 'object_attributes.default_name', 't', '', (64, True), 'Object Default Name', 'the attributes of a document object, with a default name'),
    ('D8-RHINO-CENSUS-0270', 'font.default_family', 't', 'Sans', (64, False), 'Default Font Family', 'a font definition with a default family name'),
    ('D8-RHINO-CENSUS-0299', 'option_integer.default_value', 'i', 0, (-1000000, 1000000), 'Integer Option Default', 'an integer option with a default value'),
    ('D8-RHINO-CENSUS-0300', 'option_colour.default_value', 'k', '#000000', None, 'Colour Option Default', 'a colour option with a default colour'),
    ('D8-RHINO-CENSUS-0307', 'colour4f.default_alpha', 'r', 1, (0, 1, False), 'Floating Colour Alpha', 'a floating point colour with an opacity'),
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
        test = "FamCensusOneHundredTwenty" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredtwenty_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwenty.py - do not edit; regenerate with the script.",
         "// Case tables of the census120 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredtwenty_types.h"', "", "namespace fam_censusonehundredtwenty {", ""]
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
    D.append("}  // namespace fam_censusonehundredtwenty")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwenty.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwenty_data.h through fam_censusonehundredtwenty_support.h.",
         '#include "data/fam_censusonehundredtwenty_data.h"', '#include "fam_censusonehundredtwenty_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredtwenty::"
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
        notes = "P2 census120 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredtwenty_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredtwenty.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwenty_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwenty_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwenty_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
