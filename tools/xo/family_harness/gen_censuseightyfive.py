#!/usr/bin/env python3
"""Oracle generator of the census85 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseightyfive_data.h, dino8-kernel/tests/extra/fam_censuseightyfive_tests.cpp and
tools/xo/family_harness/censuseightyfive_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 5050
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, name, what the setting holds, program, function group)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Every key, kind, range and default below is my own definition for a Dino 8 asset, material, camera, view, lens, video or output option;
# none is a value of another program. The last field names the closed-form helper group (see FUNCS) the row's feature also drives, or None.
SPEC = [
    ("D8-ENSCAPE-VIEWS-0001", "view.fov_degrees", "r", 60.0, (1.0, 170.0, False), "view field of view", "the horizontal opening angle of the camera a saved view stores, in degrees", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0002", "view.name", "t", "View", (64, False), "view name", "the name a saved view is listed under", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0004", "view.ortho_scale", "r", 100.0, (0.0, 100000.0, True), "orthographic view scale", "the drawing scale denominator of a plan, elevation or section view", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0006", "view.follow_host_camera", "b", True, None, "camera following", "whether the render window follows the camera of the host program", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0007", "view.layer_override", "b", False, None, "view layer override", "whether a saved view carries its own layer visibility", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0008", "view.fog_density", "r", 0.0, (0.0, 1.0, False), "view fog density", "how thick the fog stored with a saved view is", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0009", "view.time_of_day", "r", 12.0, (0.0, 24.0, False), "view time of day", "the hour of the day stored with a saved view", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0010", "view.transition_seconds", "r", 2.0, (0.1, 60.0, False), "view transition time", "how many seconds the camera takes to fly from one saved view to the next", "enscape", None),
    ("D8-ENSCAPE-VIEWS-0012", "view.startup_source", "c", "host_camera", ["host_camera", "first_view"], "start-up view source", "which camera the render window starts from when it opens", "enscape", None),
    ("D8-ENSCAPE-CAMERA-0012", "camera.motion_blur", "b", False, None, "motion blur switch", "whether motion blur is switched on", "enscape", "blur"),
    ("D8-ENSCAPE-CAMERA-0014", "camera.eye_height", "r", 1.6, (0.1, 10.0, False), "camera eye height", "the height of a walking camera above the ground, in metres", "enscape", None),
    ("D8-ENSCAPE-CAMERA-0015", "camera.lens_preset", "c", "normal", ["wide", "normal", "telephoto"], "lens preset", "which lens preset sets the focal length of the camera in one step", "enscape", "lens"),
    ("D8-ENSCAPE-CAMERA-0021", "camera.dof_f_number", "r", 4.0, (0.7, 64.0, False), "depth of field aperture number", "the aperture number the depth of field of stills, clips and panoramas uses", "enscape", None),
    ("D8-ENSCAPE-CAMERA-0022", "camera.roll_degrees", "r", 0.0, (-180.0, 180.0, False), "camera roll", "the roll of the camera about its viewing direction, in degrees", "enscape", None),
    ("D8-ENSCAPE-VIDEO-0010", "video.quality", "i", 75, (1, 100), "video quality", "the quality setting of a compressed video file, from 1 to 100", "enscape", None),
    ("D8-ENSCAPE-VIDEO-0015", "video.panoramic", "b", False, None, "panoramic video switch", "whether a clip is written as a panoramic video", "enscape", None),
    ("D8-ENSCAPE-VIDEO-0017", "video.preview_fraction", "r", 0.25, (0.05, 1.0, False), "preview size fraction", "the fraction of full size at which the real-time preview of a clip plays", "enscape", None),
    ("D8-ENSCAPE-VIDEO-0019", "video.shutter_angle", "r", 180.0, (0.0, 360.0, False), "shutter angle", "the part of a turn, in degrees, the shutter stays open during one frame of a clip", "enscape", "shutter"),
    ("D8-ENSCAPE-EXPORT-0001", "output.width", "i", 1920, (16, 16384), "image width", "the width in pixels of a saved image", "enscape", None),
    ("D8-ENSCAPE-EXPORT-0004", "output.all_views", "b", False, None, "render all views switch", "whether one run renders every saved view to its own file", "enscape", None),
    ("D8-ENSCAPE-EXPORT-0006", "output.id_unique_colours", "b", True, None, "identifier colour switch", "whether identifier images give each object a unique flat colour", "enscape", "idcolour"),
    ("D8-ENSCAPE-EXPORT-0007", "output.alpha_mode", "c", "straight", ["straight", "premultiplied"], "alpha mode", "whether the colour channels of an image with alpha are kept straight or multiplied by the alpha", "enscape", "alpha"),
    ("D8-ENSCAPE-EXPORT-0020", "output.report", "b", True, None, "export report switch", "whether a short report of files, sizes and settings follows an export", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0002", "asset.search_text", "t", "", (64, True), "asset search text", "the text an asset name is searched for in the library", "enscape", "filter"),
    ("D8-ENSCAPE-ASSETS-0003", "asset.align_to_normal", "b", True, None, "asset surface alignment", "whether an asset set on a surface takes its up axis from the surface normal", "enscape", "frame"),
    ("D8-ENSCAPE-ASSETS-0004", "asset.scale", "r", 1.0, (0.001, 1000.0, False), "asset scale", "the uniform scale factor of a placed asset", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0005", "asset.display", "c", "proxy", ["proxy", "full"], "asset display detail", "whether a placed asset is shown as a light proxy or in full while modelling", "enscape", "detail"),
    ("D8-ENSCAPE-ASSETS-0006", "asset.library_id", "t", "unset", (64, False), "asset library identifier", "the identifier of the library entry a placed asset was made from", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0008", "asset.snap_to_ground", "b", False, None, "asset ground snapping", "whether an asset snaps down so its lowest point sits on the ground", "enscape", "snap"),
    ("D8-ENSCAPE-ASSETS-0009", "asset.variant", "i", 0, (0, 63), "asset variant", "which variant, for example a colour set, a placed asset uses", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0010", "asset.motion_loop", "b", True, None, "asset motion loop", "whether the motion of an animated asset repeats", "enscape", "loop"),
    ("D8-ENSCAPE-ASSETS-0012", "asset.growth_stage", "i", 1, (1, 8), "plant growth stage", "which of the growth stages of a plant asset is shown", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0013", "asset.lod_fade_width", "r", 2.0, (0.0, 1000.0, False), "detail fade width", "the distance range over which an asset blends between its simpler and detailed forms", "enscape", "lod"),
    ("D8-ENSCAPE-ASSETS-0017", "asset.import_scale", "r", 1.0, (0.0001, 10000.0, False), "import scale", "the scale factor applied to an asset imported from a mesh exchange file", "enscape", "meshfmt"),
    ("D8-ENSCAPE-ASSETS-0018", "asset.person_height", "r", 1.7, (1.0, 2.5, False), "adult person height", "the height in metres of the adult person asset", "enscape", None),
    ("D8-ENSCAPE-ASSETS-0019", "asset.hidden_in_view", "b", False, None, "asset hidden in view", "whether an asset is hidden in one view", "enscape", None),
    ("D8-ENSCAPE-MATERIAL-0001", "material.roughness", "r", 0.5, (0.0, 1.0, False), "material roughness", "how rough a physically based surface is, from mirror smooth to fully rough", "enscape", None),
    ("D8-ENSCAPE-MATERIAL-0015", "material.projection", "c", "uv", ["uv", "box", "triplanar"], "texture projection", "how a texture is projected onto geometry that has no coordinates of its own", "enscape", "tri"),
    ("D8-ENSCAPE-MATERIAL-0017", "material.emission_luminance", "r", 0.0, (0.0, 100000.0, False), "emission luminance", "how bright a self-illuminating material is", "enscape", None),
    ("D8-ENSCAPE-MATERIAL-0019", "material.emission_source", "c", "colour", ["colour", "texture"], "emission source", "whether the emitted colour is one colour or comes from a texture", "enscape", None),
    ("D8-ENSCAPE-MATERIAL-0026", "material.metallic", "r", 0.0, (0.0, 1.0, False), "metallic amount", "how metallic a surface is, with the declared default standing for what the host assigned", "enscape", "reset"),
    ("D8-ENSCAPE-MATERIAL-0030", "material.preset", "c", "none", ["none", "wood", "stone", "metal", "fabric"], "material preset", "which preset material class is applied", "enscape", None),
    ("D8-ENSCAPE-LENS-0004", "lens.glare_rays", "i", 6, (2, 32), "glare ray count", "how many rays a bright point throws as glare streaks", "enscape", None),
    ("D8-ENSCAPE-LENS-0014", "lens.skip_in_panorama", "b", True, None, "panorama lens effect skipping", "whether vignette, flare and glare are left out of panoramas", "enscape", "lenseffects"),
]
TOKEN = {}
# helper groups stated as independent closed forms: the helper does not take the option as an input, so no claim says the option drives it
STANDALONE = {"lenseffects", "frame", "snap", "loop", "meshfmt", "alpha", "tri", "idcolour"}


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
SIBLINGS = {"view.startup_source": ["host", "first", "hostcamera"], "camera.lens_preset": ["tele", "standard", "wide_angle"], "asset.display": ["proxy_full", "low", "fullproxy"], "material.projection": ["planar", "triplane", "uvw"], "material.emission_source": ["color", "image", "colour_texture"], "material.preset": ["wood_dark", "metals", "stones"], "output.alpha_mode": ["premultiply", "premult", "straight_alpha"]}


def neighbour_words(spec):
    """words next to the declared list of a choice setting that must be refused: for numeric words the powers of two (and 0 and 3) around the
    list, past both ends (next doubling, previous halving) and in gaps; for plain words a few sibling words (all computed, none declared)"""
    par = spec[4]
    nums = [int(w) for w in par if w.isdigit()]
    out = []
    if nums:
        top = max(nums) * 2
        chain = {0, 3, top}
        v = 1
        while v <= top:
            chain.add(v)
            v *= 2
        out = [str(n) for n in sorted(chain) if str(n) not in par]
    out += [w for w in SIBLINGS.get(spec[1], []) if w not in par]
    return out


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
        cands += ["", "other", " ", "-1", "9", "zz"] + neighbour_words(spec)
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
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9",
                "//fonts/a.b", "C:\\x", "~", "a=b", "=", "#lead", "a;b,c", "!\"$%&'()*+-./:<>?@[]^_`{|}", "x\037y", "\037", "a\037", "\037a", "x\036y", "x y", "~~", "a~", "x~", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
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
    if spec[2] == "t":
        texts += ["%s=a=b\n" % key, "%s==\n" % key, "%s=#x=y\n" % key]
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[2] != "t" else "a\001"))
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    return cs


OTHER_KEYS = {s[1]: s for s in SPEC}

# ------------------------------------------------------------------------------------------------------------------ closed-form oracles
# Each helper is the standard formula or definition stated in the Register clause text, written here independently of the C++.
def nt(x):
    return "n:%.17g" % x


def rp(x):
    return repr(float(x))


def f_shutter():
    out = []
    for a in (0.0, 1.0, 45.0, 90.0, 120.0, 180.0, 270.0, 359.5, 360.0):
        for fps in (1.0, 12.0, 24.0, 25.0, 29.97, 30.0, 48.0, 60.0, 120.0, 240.0):
            out.append(("shutter", [rp(a), rp(fps)], [nt(a / (360.0 * fps))]))
    return out


LENS_MM = {"wide": 18.0, "normal": 35.0, "telephoto": 85.0}


def f_lens():
    out = []
    for w in ("wide", "normal", "telephoto", "", "Wide", "tele", "normal ", "standard"):
        out.append(("focal", [w], [nt(LENS_MM.get(w, 0.0))]))
    for f in (18.0, 35.0, 85.0, 24.0, 50.0, 200.0, 8.0):
        for sensor in (36.0, 24.0, 17.3):
            out.append(("fov", [rp(f), rp(sensor)], [nt(2.0 * math.degrees(math.atan(sensor / (2.0 * f))))]))
    return out


def f_blur():
    out = []
    for e in (0, 1):
        for c in (0, 1):
            for cm in (0, 1):
                for am in (0, 1):
                    out.append(("blur", [str(e), str(c), str(cm), str(am)], [str(int(bool(e and c and (cm or am))))]))
    return out


def idcol(i):
    return ((i + 1) * 2654435761) & 0xFFFFFF


def f_idcolour():
    out = []
    for i in (0, 1, 2, 3, 5, 7, 255, 256, 4095, 65535, 65536, 123456, 16777213, 16777214, 16777215, 16777216, 16777221, 33554431, 4294967294, 4294967295):
        out.append(("idcolour", [str(i)], ["%06X" % idcol(i)]))
    for first, count in ((0, 50000), (16776900, 315), (1000000, 20000)):
        cols = [idcol(i) for i in range(first, first + count)]
        assert len(set(cols)) == count and 0 not in cols
        out.append(("idunique", [str(first), str(count)], ["1"]))
    return out


def f_alpha():
    out = []
    for c in (0.0, 0.25, 0.5, 0.8, 1.0):
        for a in (0.0, 0.1, 0.5, 0.75, 1.0):
            out.append(("premul", [rp(c), rp(a)], [nt(c * a)]))
            out.append(("unpremul", [rp(c), rp(a)], [nt(c / a if a > 0 else 0.0)]))
    return out


LIBRARY = [("Oak tree", "plants"), ("Palm tree", "plants"), ("Office chair", "furniture"), ("Round table", "furniture"), ("Sedan car", "vehicles"), ("Standing person", "people"),
           ("Walking person", "people"), ("Floor lamp", "lamps"), ("Fern", "Plants"), ("Tree stump", "furniture"), ("Delivery van", "vehicles"), ("Person on bench", "people")]


def f_filter():
    out = []
    for qy in ("", "tree", "TREE", "person", "er", "x", "Oak", "oak tree", "oak  tree", "a", "n"):
        for cat in ("", "plants", "PLANTS", "furniture", "people", "vehicles", "lamps", "boats"):
            idx = [i for i, (nm, ct) in enumerate(LIBRARY) if (not cat or ct.lower() == cat.lower()) and (not qy or qy.lower() in nm.lower())]
            out.append(("filter", [qy, cat], [",".join(str(i) for i in idx)]))
    return out


def rodrigues_frame(n):
    """smallest rotation from +z to the unit vector n, by axis and angle, as three columns (independent of the closed form used in C++)"""
    x, y, z = n
    c = z
    ax = (-y, x, 0.0)  # z cross n
    s = math.sqrt(ax[0] ** 2 + ax[1] ** 2)
    if s == 0.0:  # exactly along the up axis: identity, or a half turn about x
        return [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)] if c > 0 else [(1.0, 0.0, 0.0), (0.0, -1.0, 0.0), (0.0, 0.0, -1.0)]
    u = (ax[0] / s, ax[1] / s, 0.0)
    th = math.atan2(s, c)
    ct, st = math.cos(th), math.sin(th)

    def rot(v):
        d = u[0] * v[0] + u[1] * v[1] + u[2] * v[2]
        cr = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        return tuple(v[i] * ct + cr[i] * st + u[i] * d * (1 - ct) for i in range(3))
    return [rot((1.0, 0.0, 0.0)), rot((0.0, 1.0, 0.0)), rot((0.0, 0.0, 1.0))]


def f_frame():
    out = []
    pts = [(0.0, 0.0, 0.0), (1.5, -2.25, 3.0)]
    for nvec in ((0, 0, 1), (0, 0, 2), (1, 0, 0), (0, 1, 0), (0, -1, 0), (-1, 0, 0), (1, 1, 1), (-1, 2, 0.5), (0.3, -0.4, 0.5), (3, 4, 12), (0, 0, -1), (0, 0, -3), (1, 0, -1), (0.2, 0.1, -2), (5, -5, -0.5), (1e-7, 0, -1), (1e-4, 2e-4, -1), (0, 3e-6, -1), (1e-9, 1e-9, 1), (0, 0, 0)):
        for pt in pts[: (2 if nvec in ((0, 0, 1), (1, 1, 1), (0, 0, -1)) else 1)]:
            ln = math.sqrt(sum(v * v for v in nvec))
            if ln == 0:
                out.append(("frame", [rp(v) for v in pt + tuple(nvec)], ["fail"]))
                continue
            un = tuple(v / ln for v in nvec)
            cols = rodrigues_frame(un)
            out.append(("frame", [rp(v) for v in pt + tuple(nvec)], [nt(v) for v in pt] + [nt(v) for col in cols for v in col]))
    return out


def f_detail():
    out = []
    for d in ("proxy", "full", "weird"):
        for r in (0, 1):
            out.append(("detail", [d, str(r)], ["full" if r else d]))
    return out


def f_snap():
    return [("snap", [rp(a), rp(b)], [nt(b - a)]) for a, b in ((0.0, 0.0), (-1.5, 0.0), (2.0, 0.5), (0.25, -3.0), (10.0, 10.0), (-0.125, 4.5))]


def f_loop():
    out = []
    for t, ln in ((0.0, 2.0), (1.0, 2.0), (2.0, 2.0), (2.5, 2.0), (7.25, 2.0), (0.0, 0.5), (3.3, 1.1), (100.0, 7.0), (5.0, 0.0), (5.0, -1.0), (0.75, 10.0), (0.3, 0.5), (1.2, 0.5), (0.3, 1.0), (1.0, 1.0)):
        out.append(("loop", [rp(t), rp(ln)], [nt(0.0 if ln <= 0 else t - ln * math.floor(t / ln))]))
    return out


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3.0 - 2.0 * t)


def f_lod():
    out = []
    sw = 50.0
    for fade in (0.0, 0.001, 0.5, 1.0, 2.0, 10.0, 40.0, -3.0):
        for d in (0.0, 10.0, 29.9, 30.0, 35.0, 44.0, 45.0, 48.0, 49.0, 50.0, 51.0, 55.0, 60.0, 70.0, 100.0):
            if fade > 0:
                v = smooth((d - (sw - fade / 2.0)) / fade)
            else:
                v = 0.0 if d < sw else 1.0
            out.append(("lod", [rp(d), rp(sw), rp(fade)], [nt(v)]))
    out.append(("lod", ["3.0", "3.0", "0.0"], [nt(1.0)]))
    out.append(("lod", ["7.5", "10.0", "5.0"], [nt(smooth((7.5 - 7.5) / 5.0))]))
    return out


def mesh_fmt(name):
    if "." not in name or name.rfind(".") == 0:
        return ""
    ext = name[name.rfind(".") + 1:].lower()
    return {"obj": "obj", "fbx": "fbx", "gltf": "gltf", "glb": "gltf"}.get(ext, "")


def f_meshfmt():
    names = ["a.obj", "A.OBJ", "model.Fbx", "x.gltf", "x.GLB", "scene.glb", "a.b.obj", "obj", ".obj", "a.objx", "a.ob", "a.tar.gz", "a.", "noext", "chair.fbx.bak", "x.stl", "x.3ds", "dir.fbx/name", "a.gltf2", "z.OBJ ", ".fbx", "..glb", "q.FBX"]
    return [("meshfmt", [nm], [mesh_fmt(nm)]) for nm in names]


def f_lenseffects():
    out = []
    for k in ("still", "clip", "panorama", "video", "", "Panorama"):
        for e in ("vignette", "flare", "glare", "bloom", "grain", "", "Vignette"):
            ok = k in ("still", "clip", "panorama") and ((e in ("vignette", "flare", "glare") and k != "panorama") or e == "bloom")
            out.append(("lens", [k, e], [str(int(ok))]))
    return out


def f_tri():
    out = []
    for nvec in ((0, 0, 1), (1, 0, 0), (0, -1, 0), (1, 1, 1), (0.6, 0.8, 0), (1, 2, 3), (-0.3, 0.4, -0.5), (0.2, 0.2, 0.9), (0, 0, 0), (-1, 0, 0)):
        for k in (1.0, 2.0, 4.0, 0.5, 8.0, 0.001, 0.0, -0.5, -1.0, -4.0):
            ws = [abs(v) ** k for v in nvec] if k > 0 else [0.0, 0.0, 0.0]
            sm = sum(ws)
            out.append(("tri", [rp(v) for v in nvec] + [rp(k)], ["fail"] if sm <= 0 else [nt(w / sm) for w in ws]))
    return out


RESET_KEY = "material.metallic"


def f_reset(spec):
    out = []
    d = default_text(spec)
    for text in ("0.75", "1", " 0.25 ", "0", "0.0", "2"):
        c = canon(spec, text)
        cur, depth = d, 0
        stack = []
        toks = []
        if c is None:
            out.append(("reset", [RESET_KEY, text], ["refused"]))
            continue
        if c != cur:
            stack.append((cur, c)); cur = c
        toks += [cur, str(len(stack))]
        if cur != d:
            stack.append((cur, d)); cur = d
        toks += [cur, str(len(stack))]
        redo = []
        if stack:
            b, a = stack.pop(); redo.append((b, a)); cur = b
        toks.append(cur)
        if redo:
            b, a = redo.pop(); stack.append((b, a)); cur = a
        toks.append(cur)
        out.append(("reset", [RESET_KEY, text], toks))
    out.append(("reset", ["nosuch.key", "1"], ["unknown"]))
    return out


FUNCS = {
    "shutter": (f_shutter, "the exposure time of one frame, the shutter angle over 360 times the frame time",
                "the shutter exposure time of a frame equals the shutter angle divided by 360 times the frame rate, at every angle and rate offered (a 0.1 per cent error in any term changes the result beyond the tolerance of 1e-9 relative)"),
    "lens": (f_lens, "the focal length of each lens preset (18, 35 and 85 millimetres on a 36 millimetre wide sensor) and the horizontal field of view of a pinhole camera, twice the arctangent of half the sensor width over the focal length",
             "the focal length of each preset is 18, 35 or 85 millimetres (0 for any other word) and the field of view equals twice the arctangent of half the sensor width over the focal length, to 1e-9 relative"),
    "blur": (f_blur, "whether motion blur is drawn: only when switched on, for a clip, and when the camera or an asset moves",
             "motion blur is drawn exactly when it is switched on, the output is a clip and the camera or an asset moves, over all sixteen combinations"),
    "idcolour": (f_idcolour, "the flat identifier colour of the object with a given 32-bit index, the index plus one times 2654435761 modulo 2 to the 24th (as the multiplier is odd, the colours of the indices below 16777215 are all different and never black; from index 16777215 on the colours wrap, index 16777215 itself and index 4294967295 give black, and index i plus 16777216 gives the colour of index i)",
                 "the identifier colour of an index is the index plus one times 2654435761 modulo 2 to the 24th for every 32-bit index, checked at the wrap points (16777215 and 4294967295 give black, 16777216 and 16777221 repeat the colours of 0 and 5), and runs of consecutive indices below 16777215 give all distinct colours and never black"),
    "alpha": (f_alpha, "the conversion between straight and premultiplied colour, the colour channel times the alpha and back (zero where the alpha is zero)",
              "premultiplying multiplies the channel by the alpha and unpremultiplying divides by it, giving zero where the alpha is zero"),
    "filter": (f_filter, "the library search: the entries whose category equals the chosen category and whose name contains the search text, in library order, letter case ignored",
               "the search returns the library indices whose category equals the chosen one (empty chooses all) and whose name contains the text (empty matches all), letter case ignored, in library order"),
    "frame": (f_frame, "the frame of an asset set on a surface, with its origin at the hit point and its up axis along the unit surface normal, reached from the world up axis by the smallest rotation (a normal of zero length is refused; for a normal exactly against the world up axis, where no rotation is the smallest, the frame is the half turn about the x axis, which is the choice made here)",
              "the placement frame has its origin at the hit point and its up axis along the unit normal, the other two axes orthonormal and reached by the smallest rotation from the world up axis (axis and angle form) except that a normal exactly against the up axis gets the half turn about the x axis by choice, and a zero normal fails"),
    "detail": (f_detail, "the representation used, the full asset when rendering and the displayed choice otherwise",
               "the representation used is full when rendering and the display choice otherwise"),
    "snap": (f_snap, "the shift that puts the lowest point of an asset on the ground height",
             "the ground snapping shift is the ground height minus the lowest point"),
    "loop": (f_loop, "the position inside a looping motion, the time modulo the loop length (zero for a loop length of zero or less)",
             "the position in a loop is the time modulo the loop length, zero when the length is not positive"),
    "lod": (f_lod, "the weight of the detailed form at a distance, a smooth step across the fade width centred on the switch distance, and a hard switch for a fade width of zero or less",
            "the detail weight is 0 up to half a fade width before the switch distance, 1 from half a fade width after it and a smooth step between, continuous across the whole range, a hard switch for no fade width"),
    "meshfmt": (f_meshfmt, "the exchange format named by a file extension (obj, fbx, gltf or glb in any letter case) and none for any other name",
                "the mesh format of a file name comes from its last extension in any letter case: obj, fbx, gltf or glb (as gltf), and is empty for anything else including a name with nothing before the dot"),
    "tri": (f_tri, "the three projection weights of a surface normal, each absolute component raised to a sharpness power over their sum for a sharpness above zero (refused for a zero normal and for a sharpness of zero or less)",
            "the three weights are the absolute components raised to the sharpness over their sum, summing to one, for a sharpness above zero; a zero normal is refused, and so is a sharpness of zero or less"),
    "reset": (None, "a reset of the setting to its declared default as one undoable change that undo and redo walk back and forth",
              "a reset puts the setting back at its declared default as one journaled change (none when it already is), undo restores the earlier value and redo the default again, and an unknown key is refused"),
    "lenseffects": (f_lenseffects, "which lens effects are drawn for each output kind: vignette, flare and glare are skipped in panoramas, bloom is not, and an unknown kind or effect is not drawn",
                    "vignette, flare and glare are drawn for stills and clips but skipped for panoramas, bloom is drawn for all three, and an unknown kind or effect is not drawn"),
}


def func_cases(group, spec):
    fn = FUNCS[group][0]
    return f_reset(spec) if group == "reset" else fn()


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


def build_rows():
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
        rid, key, name, does, prog, grp = spec[0], spec[1], spec[5], spec[6], spec[7], spec[8]
        cl = dict(CL)
        fdesc = ""
        if grp:
            cl["c7"] = FUNCS[grp][2]
            fdesc = FUNCS[grp][1]
        test = "FamCensusEightyFive" + camel(key)
        op = "the asset, material, camera, view and output option %s as %s" % (key, type_text(spec))
        stmt = "Dino 8 keeps the %s (%s) as the typed option setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change" % (name, does, key, type_text(spec))
        if fdesc and grp in STANDALONE:
            stmt += "; separately from the option, and not wired to it, the kernel also provides as a stand-alone closed form %s" % fdesc
        elif fdesc:
            stmt += "; the option also drives %s" % fdesc
        stmt += "."
        rest = "what the setting does in the renderer and the host (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does
        if grp:
            rest += "; for the helper, the full renderer-level behaviour beyond the closed form stated"
            if grp in STANDALONE:
                rest += ", and the connection between the option and the helper (what the setting switches or scales in the renderer)"
        rows.append({
            "id": rid, "program": prog, "key": key, "group": grp, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%d" % (prog.upper(), SPLIT0 + idx),
            "statement": stmt, "rest": rest,
            "corpus": "fam_censuseightyfive_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from its list of settings texts (each load made with a second setting already moved off its default), and walked through an undo and redo script%s" % (key, ("; and the %s helper cases computed by the Python oracle" % grp) if grp else ""),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered; helper results compared to 1e-9 relative (1e-12 absolute), text and flag results exactly"}


def emit():
    check_spec_defaults()
    rows = build_rows()
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censuseightyfive.py - do not edit; regenerate with the script.",
         "// Case tables of the census85 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censuseightyfive_types.h"', "", "namespace fam_censuseightyfive {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    for s in sorted(SPEC, key=lambda s: s[1]):
        if s[1] in done:
            continue
        done.add(s[1])
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<LibraryItem> k_library = {" + ", ".join("{%s, %s}" % (q(a), q(b)) for a, b in LIBRARY) + "};")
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
        D.append("    {%s, %s, '%s', %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec))))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("inline const std::vector<FuncCase> k_funcs = {")
    nfunc = 0
    for r in rows:
        if not r["group"]:
            continue
        cases = func_cases(r["group"], r["spec"])
        assert len(cases) >= 4, r["id"]
        for fn, ins, outs in cases:
            nfunc += 1
            D.append("    {%s, %s, {%s}, {%s}}," % (q(r["id"]), q(fn), ", ".join(q(x) for x in ins), ", ".join(q(x) for x in outs)))
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censuseightyfive")
    T = ["// GENERATED by tools/xo/family_harness/gen_censuseightyfive.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censuseightyfive_data.h through fam_censuseightyfive_support.h.",
         '#include "data/fam_censuseightyfive_data.h"', '#include "fam_censuseightyfive_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censuseightyfive::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["group"]:
            calls.append(("c7", "CheckFuncs"))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census85 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censuseightyfive_tests.cpp, tables from tools/xo/family_harness/gen_censuseightyfive.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal%s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join([]) if False else "", ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        if r["group"]:
            notes = notes.replace("an undo journal", "an undo journal, and independently written closed-form formulas for the %s helper" % r["group"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    data, tests, rows = emit()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightyfive_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightyfive_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseightyfive_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
