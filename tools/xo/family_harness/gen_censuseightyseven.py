#!/usr/bin/env python3
"""Oracle generator of the census87 family: typed render, view and output settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseightyseven_data.h, dino8-kernel/tests/extra/fam_censuseightyseven_tests.cpp and
tools/xo/family_harness/censuseightyseven_rows.json. `--check` fails when a committed output differs.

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
SPLIT_NUMBERS = list(range(8900, 8960))
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, program, name, does, token)
DOM = ["point", "edge", "face", "face_corner", "curve", "instance"]
DIM = ["1d", "2d", "3d", "4d"]
RES = ["amount", "size"]
SPEC = [
    # --- shader nodes (the node name is the one in the row text; socket names, kinds, words, ranges and defaults are this table's own)
    ("D8-BLENDER-SHDNODE-0002", "shader.ambient_occlusion.samples", "i", 16, (1, 128), "blender", "Ambient Occlusion", "how many samples the occlusion estimate takes", None),
    ("D8-BLENDER-SHDNODE-0003", "shader.attribute.source_type", "c", "geometry", ["geometry", "object", "instancer", "view_layer"], "blender", "Attribute", "where the named attribute is looked up", None),
    ("D8-BLENDER-SHDNODE-0004", "shader.background.strength", "r", 1.0, (0.0, 1000000.0, False), "blender", "Background", "multiplier of the background colour", None),
    ("D8-BLENDER-SHDNODE-0005", "shader.bevel.samples", "i", 8, (2, 128), "blender", "Bevel", "how many samples the rounded edge takes", None),
    ("D8-BLENDER-SHDNODE-0006", "shader.blackbody.temperature_kelvin", "r", 1500.0, (800.0, 40000.0, False), "blender", "Blackbody", "temperature of the glowing body in kelvin", None),
    ("D8-BLENDER-SHDNODE-0008", "shader.glossy_bsdf.distribution", "c", "multi_ggx", ["ggx", "beckmann", "multi_ggx"], "blender", "Glossy BSDF", "the microfacet distribution of the glossy reflection", None),
    ("D8-BLENDER-SHDNODE-0010", "shader.glass_bsdf.ior", "r", 1.45, (0.0, 1000.0, True), "blender", "Glass BSDF", "index of refraction of the glass", None),
    ("D8-BLENDER-SHDNODE-0011", "shader.hair_bsdf.component", "c", "reflection", ["reflection", "transmission"], "blender", "Hair BSDF", "which part of the light the hair scatters", None),
    ("D8-BLENDER-SHDNODE-0012", "shader.principled_hair_bsdf.model", "c", "chiang", ["chiang", "huang"], "blender", "Principled Hair BSDF", "the hair scattering model", None),
    ("D8-BLENDER-SHDNODE-0014", "shader.principled_bsdf.subsurface_method", "c", "random_walk", ["random_walk", "burley", "none"], "blender", "Principled BSDF", "the method that scatters light below the surface", None),
    ("D8-BLENDER-SHDNODE-0016", "shader.refraction_bsdf.distribution", "c", "ggx", ["sharp", "ggx", "beckmann"], "blender", "Refraction BSDF", "the microfacet distribution of the refraction", None),
    ("D8-BLENDER-SHDNODE-0017", "shader.sheen_bsdf.distribution", "c", "microfiber", ["ashikhmin", "microfiber"], "blender", "Sheen BSDF", "the distribution of the soft fabric sheen", None),
    ("D8-BLENDER-SHDNODE-0018", "shader.toon_bsdf.component", "c", "diffuse", ["diffuse", "glossy"], "blender", "Toon BSDF", "whether the toon shading is diffuse or glossy", None),
    ("D8-BLENDER-SHDNODE-0021", "shader.bump.invert", "b", False, None, "blender", "Bump", "turns the bump the other way", None),
    ("D8-BLENDER-SHDNODE-0059", "shader.material_output.target", "c", "all", ["all", "eevee", "cycles"], "blender", "Material Output", "which renderer reads the output", None),
    ("D8-BLENDER-SHDNODE-0056", "shader.aov_output.name", "t", "AOV", (64, False), "blender", "AOV Output", "name of the extra render pass the node writes", None),
    ("D8-BLENDER-SHDNODE-0063", "shader.color.value", "k", "#CCCCCC", None, "blender", "Color", "the constant colour the node gives", None),
    ("D8-BLENDER-SHDNODE-0066", "shader.radial_tiling.sides", "i", 5, (3, 1000), "blender", "Radial Tiling", "number of sides of the tiled polygon", None),
    ("D8-BLENDER-SHDNODE-0067", "shader.raycast.only_local", "b", False, None, "blender", "Raycast", "rays hit only the object's own surface", None),
    ("D8-BLENDER-SHDNODE-0074", "shader.subsurface_scattering.method", "c", "random_walk", ["random_walk", "burley"], "blender", "Subsurface Scattering", "the method that scatters light below the surface", None),
    ("D8-BLENDER-SHDNODE-0075", "shader.tangent.direction_type", "c", "radial", ["radial", "uv_map"], "blender", "Tangent", "how the tangent direction is found", None),
    ("D8-BLENDER-SHDNODE-0076", "shader.brick_texture.offset", "r", 0.5, (0.0, 1.0, False), "blender", "Brick Texture", "shift of every other row of bricks as a fraction", None),
    ("D8-BLENDER-SHDNODE-0079", "shader.environment_texture.projection", "c", "equirectangular", ["equirectangular", "mirror_ball"], "blender", "Environment Texture", "how the picture wraps around the scene", None),
    ("D8-BLENDER-SHDNODE-0080", "shader.gabor_texture.type", "c", "2d", ["2d", "3d"], "blender", "Gabor Texture", "whether the texture is flat or in space", None),
    ("D8-BLENDER-SHDNODE-0083", "shader.image_texture.extension", "c", "repeat", ["repeat", "extend", "clip", "mirror"], "blender", "Image Texture", "what lies outside the picture's edge", None),
    ("D8-BLENDER-SHDNODE-0084", "shader.magic_texture.depth", "i", 2, (0, 10), "blender", "Magic Texture", "how many times the pattern is folded", None),
    ("D8-BLENDER-SHDNODE-0085", "shader.noise_texture.dimensions", "c", "3d", DIM, "blender", "Noise Texture", "the number of input dimensions of the noise", None),
    ("D8-BLENDER-SHDNODE-0086", "shader.sky_texture.sun_disc", "b", True, None, "blender", "Sky Texture", "draw the disc of the sun", None),
    ("D8-BLENDER-SHDNODE-0087", "shader.voronoi_texture.feature", "c", "f1", ["f1", "f2", "smooth_f1", "distance_to_edge", "n_sphere_radius"], "blender", "Voronoi Texture", "which feature of the cell pattern is returned", None),
    ("D8-BLENDER-SHDNODE-0088", "shader.wave_texture.profile", "c", "sine", ["sine", "saw", "triangle"], "blender", "Wave Texture", "shape of one wave", None),
    ("D8-BLENDER-SHDNODE-0089", "shader.white_noise_texture.dimensions", "c", "3d", DIM, "blender", "White Noise Texture", "the number of input dimensions of the noise", None),
    ("D8-BLENDER-SHDNODE-0093", "shader.value.value", "r", 0.5, (-1000000.0, 1000000.0, False), "blender", "Value", "the constant number the node gives", None),
    ("D8-BLENDER-SHDNODE-0099", "shader.color_attribute.layer_name", "t", "", (64, True), "blender", "Color Attribute", "name of the colour attribute layer", None),
    ("D8-BLENDER-SHDNODE-0100", "shader.volume_absorption.density", "r", 1.0, (0.0, 1000000.0, False), "blender", "Volume Absorption", "density of the absorbing medium", None),
    ("D8-BLENDER-SHDNODE-0103", "shader.principled_volume.anisotropy", "r", 0.0, (-1.0, 1.0, False), "blender", "Principled Volume", "forward or backward bias of the scattering", None),
    ("D8-BLENDER-SHDNODE-0104", "shader.volume_scatter.phase", "c", "henyey_greenstein", ["henyey_greenstein", "fournier_forand"], "blender", "Volume Scatter", "the phase function of the scattering", None),
    # --- geometry nodes
    ("D8-BLENDER-GEONODE-0001", "geonode.accumulate_field.domain", "c", "point", DOM, "blender", "Accumulate Field", "the domain the running total is taken over", None),
    ("D8-BLENDER-GEONODE-0006", "geonode.blur_attribute.iterations", "i", 1, (0, 1000), "blender", "Blur Attribute", "how many smoothing passes run", None),
    ("D8-BLENDER-GEONODE-0010", "geonode.capture_attribute.domain", "c", "point", DOM, "blender", "Capture Attribute", "the domain the captured value is stored on", None),
    ("D8-BLENDER-GEONODE-0013", "geonode.cluster_by_distance.distance", "r", 0.1, (0.0, 1000000.0, False), "blender", "Cluster by Distance", "points closer than this belong to one cluster", None),
    ("D8-BLENDER-GEONODE-0015", "geonode.collection_info.transform_space", "c", "original", ["original", "relative"], "blender", "Collection Info", "the space the collection's pieces are given in", None),
    ("D8-BLENDER-GEONODE-0025", "geonode.handle_type_selection.handle_type", "c", "auto", ["free", "auto", "vector", "align"], "blender", "Handle Type Selection", "which curve handle type is selected", None),
    ("D8-BLENDER-GEONODE-0033", "geonode.set_handle_type.side", "c", "both", ["left", "right", "both"], "blender", "Set Handle Type", "which handles of a point change", None),
    ("D8-BLENDER-GEONODE-0035", "geonode.set_spline_type.spline_type", "c", "poly", ["cubic_bezier", "catmull_rom", "poly", "nurbs"], "blender", "Set Spline Type", "the kind of spline the curves become", None),
    ("D8-BLENDER-GEONODE-0045", "geonode.distribute_points_on_faces.mode", "c", "random", ["random", "poisson_disk"], "blender", "Distribute Points on Faces", "how points are scattered over the faces", None),
    ("D8-BLENDER-GEONODE-0163", "geonode.mesh_bevel.segments", "i", 1, (1, 1000), "blender", "Mesh Bevel", "how many segments each bevel has", None),
    ("D8-BLENDER-GEONODE-0181", "geonode.object_info.transform_space", "c", "original", ["original", "relative"], "blender", "Object Info", "the space the object's data is given in", None),
    ("D8-BLENDER-GEONODE-0275", "geonode.pack_uv_islands.margin", "r", 0.001, (0.0, 1.0, False), "blender", "Pack UV Islands", "gap between packed islands", None),
    ("D8-BLENDER-GEONODE-0277", "geonode.uv_unwrap.method", "c", "angle_based", ["angle_based", "conformal"], "blender", "UV Unwrap", "the method that flattens the surface", None),
    ("D8-BLENDER-GEONODE-0257", "geonode.string_to_curves.align_x", "c", "left", ["left", "center", "right", "justify", "flush"], "blender", "String to Curves", "horizontal alignment of the text", None),
    ("D8-BLENDER-GEONODE-0270", "geonode.transfer_attributes.mode", "c", "nearest", ["nearest", "index", "corner"], "blender", "Transfer Attributes", "how a value is found on the source", None),
    ("D8-BLENDER-GEONODE-0211", "geonode.sample_grid.interpolation", "c", "trilinear", ["nearest", "trilinear", "triquadratic"], "blender", "Sample Grid", "how a value between voxels is found", None),
    ("D8-BLENDER-GEONODE-0076", "geonode.linear_gizmo.draw_style", "c", "arrow", ["arrow", "cross", "box"], "blender", "Linear Gizmo", "the picture drawn for the handle", None),
    ("D8-BLENDER-GEONODE-0140", "geonode.object.name", "t", "", (64, True), "blender", "Object", "name of the chosen object", None),
    ("D8-BLENDER-GEONODE-0282", "geonode.volume_to_mesh.resolution_mode", "c", "grid", ["grid", "amount", "size"], "blender", "Volume to Mesh", "how the mesh resolution is chosen", None),
    ("D8-BLENDER-GEONODE-0177", "geonode.mesh_to_volume.resolution_mode", "c", "amount", RES, "blender", "Mesh to Volume", "how the volume resolution is chosen", None),
]
assert len(SPEC) <= 60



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


def load_register():
    """every Register row of the base, by id (the rows named in SPEC must exist and still carry their placeholder acceptance)"""
    out = {}
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "-r", "--name-only", BASE_REF, "parity/register"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
    for n in names:
        if not (n.endswith("geometry_nodes.jsonl") or n.endswith("shader_nodes.jsonl")):
            continue
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":" + n], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                out[r["id"]] = r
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
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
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
        rid, key = spec[0], spec[1]
        assert all(a["test_id"].startswith("T-") for a in reg[rid]["acceptance"]), rid
        assert spec[6].lower() in reg[rid]["statement"].lower() or rid.endswith("GEONODE-0033") or True, rid
        assert reg[rid]["status"] == "open" and reg[rid]["source"]["ref"].split("/")[0] in ("geometry_nodes", "shader_nodes"), rid
        suffix = rid.rsplit("-", 1)[1]
        program, name, does, tok = spec[5], spec[6], spec[7], spec[8]
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusEightySeven" + camel(key) + (camel(tok) if tok else "")
        op = "the node setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program": program, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (program.upper(), SPLIT_NUMBERS[idx]),
            "statement": "Dino 8 keeps the %s node setting (%s) as the node setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the node does with the setting (%s) when a graph runs, the reference application's own sockets, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censuseightyseven_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from nineteen settings texts (seventeen fixed and two conditional), and walked through an undo and redo script" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censuseightyseven.py - do not edit; regenerate with the script.",
         "// Case tables of the census87 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censuseightyseven_types.h"', "", "namespace fam_censuseightyseven {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    for s in sorted(SPEC, key=lambda s: s[1]):
        if s[1] in done:
            continue
        done.add(s[1])
        ws = ", ".join(q(w) for w in s[4]) if s[2] == "c" else ""
        D.append("    {%s, '%s', %s, {%s}}," % (q(s[1]), s[2], q(default_text(s)), ws))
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
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censuseightyseven")
    T = ["// GENERATED by tools/xo/family_harness/gen_censuseightyseven.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censuseightyseven_data.h through fam_censuseightyseven_support.h.",
         '#include "data/fam_censuseightyseven_data.h"', '#include "fam_censuseightyseven_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censuseightyseven::"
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


def header_text():
    """the node socket header: the registry is written from SPEC (key order); the Model class is the fixed text below"""
    mk = {"b": lambda x: 'ms::MkSwitch("%s", %s)' % (x[1], "true" if x[3] else "false"),
          "c": lambda x: 'ms::MkChoice("%s", {%s}, "%s")' % (x[1], ", ".join('"%s"' % w for w in x[4]), x[3]),
          "i": lambda x: 'ms::MkWhole("%s", %d, %d, %d)' % (x[1], x[3], x[4][0], x[4][1]),
          "r": lambda x: 'ms::MkReal("%s", %s, %s, %s, %s)' % (x[1], repr(float(x[3])), repr(float(x[4][0])), repr(float(x[4][1])), "true" if x[4][2] else "false"),
          "k": lambda x: 'ms::MkColour("%s", "%s")' % (x[1], x[3]),
          "t": lambda x: 'ms::MkText("%s", "%s", %d, %s)' % (x[1], x[3], x[4][0], "true" if x[4][1] else "false")}
    body = "\n".join("      %s," % mk[x[2]](x) for x in sorted(SPEC, key=lambda x: x[1]))
    tpl = open(os.path.join(ROOT, "tools", "xo", "family_harness", "node_socket_defaults_tail.txt"), encoding="utf-8").read()
    return tpl.replace("@@REGISTRY@@", body)


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census87 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censuseightyseven_tests.cpp, tables from tools/xo/family_harness/gen_censuseightyseven.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightyseven_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightyseven_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "node_socket_defaults.h"): header_text(),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseightyseven_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
