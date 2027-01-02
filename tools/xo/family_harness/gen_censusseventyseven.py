#!/usr/bin/env python3
"""Oracle generator of the census77 family: typed render, view and output settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusseventyseven_data.h, dino8-kernel/tests/extra/fam_censusseventyseven_tests.cpp and
tools/xo/family_harness/censusseventyseven_rows.json. `--check` fails when a committed output differs.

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
SPLIT_NUMBERS = [2300, 2302, 2303, 2304, 2305, 2306, 2307, 2308, 2309, 2310, 2311, 2312, 2313, 2314, 2315, 2316, 2317, 2318, 2319, 2320, 2321, 2322, 2323, 2324, 2325, 2326, 2327, 2328, 2329, 2330, 2331, 2332, 2333, 2334, 2335, 2336, 2337, 2338, 2339, 2340, 2341, 2342, 2343, 2344, 2345, 2346, 2347, 2348, 2349, 2350, 2351, 2352, 2353, 2354, 2355, 2356, 2357, 2358, 2359, 2360]  # the free four-digit block of this family (grepped over every origin/w0-* branch and the base)
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row suffix, key, kind, default, params)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# (row id, key, kind, default, params, program, name, does, token)
SIZES = ["64", "128", "256", "512", "1024", "2048", "4096"]
BG = ["none", "sky", "gradient", "image"]
SPEC = [
    # --- Blender render, colour management and output settings
    ("D8-BLENDER-CENSUS-0677", "cycles.denoise_input_passes", "c", "rgb_albedo_normal", ["rgb", "rgb_albedo", "rgb_albedo_normal"], "blender", "Cycles Denoising Passes", "which feature passes the denoiser reads", None),
    ("D8-BLENDER-CENSUS-0722", "motion_blur.shutter_curve", "c", "linear", ["linear", "smooth", "sharp", "custom"], "blender", "Motion Blur Shutter Curve", "shape of the shutter opening", None),
    ("D8-BLENDER-CENSUS-0758", "color.look", "c", "none", ["none", "low_contrast", "medium_contrast", "high_contrast"], "blender", "Color Look", "creative look applied after the view transform", None),
    ("D8-BLENDER-CENSUS-0761", "color.sequencer_space", "c", "srgb", ["srgb", "linear", "raw"], "blender", "Color Sequencer Colour Space", "colour space of the video sequencer", None),
    ("D8-BLENDER-CENSUS-0763", "color.white_balance_kelvin", "r", 6500.0, (1000.0, 40000.0, False), "blender", "Color White Balance", "colour temperature of the image white point", None),
    ("D8-BLENDER-CENSUS-0782", "eevee.volume_distribution", "c", "exponential", ["exponential", "linear"], "blender", "EEVEE Volumes Distribution", "how volume samples are spread in depth", None),
    ("D8-BLENDER-CENSUS-0804", "eevee.bloom", "b", False, None, "blender", "EEVEE Bloom", "glow around bright pixels", None),
    ("D8-BLENDER-CENSUS-0805", "eevee.ambient_occlusion", "b", False, None, "blender", "EEVEE Ambient Occlusion", "darkening in creases", None),
    ("D8-BLENDER-CENSUS-0806", "eevee.screen_space_reflections", "b", False, None, "blender", "EEVEE Screen Space Reflections", "reflections traced in the picture", None),
    ("D8-BLENDER-CENSUS-0807", "eevee.soft_shadows", "b", True, None, "blender", "EEVEE Soft Shadows", "blurred shadow edges", None),
    ("D8-BLENDER-CENSUS-0808", "eevee.shadow_cube_size", "c", "512", SIZES, "blender", "EEVEE Shadow Cube Size", "side of a point-light shadow map in pixels", None),
    ("D8-BLENDER-CENSUS-0809", "eevee.shadow_cascade_size", "c", "1024", SIZES, "blender", "EEVEE Shadow Cascade Size", "side of a sun shadow map in pixels", None),
    ("D8-BLENDER-CENSUS-0810", "workbench.lighting", "c", "studio", ["flat", "studio", "matcap"], "blender", "Workbench Lighting Flat", "unshaded flat lighting", "flat"),
    ("D8-BLENDER-CENSUS-0811", "workbench.lighting", "c", "studio", ["flat", "studio", "matcap"], "blender", "Workbench Lighting Studio", "studio light shading", "studio"),
    ("D8-BLENDER-CENSUS-0812", "workbench.lighting", "c", "studio", ["flat", "studio", "matcap"], "blender", "Workbench Lighting MatCap", "shading taken from a material capture", "matcap"),
    ("D8-BLENDER-CENSUS-0813", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Material", "use the material viewport colour", "material"),
    ("D8-BLENDER-CENSUS-0814", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Object", "use the object colour", "object"),
    ("D8-BLENDER-CENSUS-0815", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Attribute", "use a colour attribute", "attribute"),
    ("D8-BLENDER-CENSUS-0816", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Single", "use one colour for all", "single"),
    ("D8-BLENDER-CENSUS-0817", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Random", "a random colour per object", "random"),
    ("D8-BLENDER-CENSUS-0818", "workbench.color_source", "c", "material", ["material", "object", "attribute", "single", "random", "texture"], "blender", "Workbench Color Texture", "use the texture", "texture"),
    ("D8-BLENDER-CENSUS-0821", "workbench.shadow", "b", False, None, "blender", "Workbench Shadow", "cast a shadow", None),
    ("D8-BLENDER-CENSUS-0823", "workbench.depth_of_field", "b", False, None, "blender", "Workbench Depth of Field", "blur outside the focus distance in the viewport", None),
    ("D8-BLENDER-CENSUS-0824", "workbench.outline", "b", False, None, "blender", "Workbench Outline", "draw an outline around objects", None),
    ("D8-BLENDER-CENSUS-0842", "output.stereo_views_format", "c", "stereo_3d", ["stereo_3d", "multiview"], "blender", "Stereoscopy Views Format", "stereo pair or several views", None),
    ("D8-BLENDER-CENSUS-0854", "output.video_codec", "c", "h264", ["mpeg4", "h264", "vp9", "av1", "lossless"], "blender", "Output Codec", "video codec of the movie output", None),
    ("D8-BLENDER-CENSUS-0860", "output.encoding_preset", "c", "good", ["best", "good", "realtime"], "blender", "Output Encoding Preset", "speed against size of the movie encoder", None),
    ("D8-BLENDER-CENSUS-0881", "view_layer.material_override", "t", "", (64, True), "blender", "View Layer Material Override", "name of the material that replaces all materials", None),
    ("D8-BLENDER-CENSUS-0885", "view_layer.use_hair", "b", True, None, "blender", "View Layer Use Hair", "render hair", None),
    ("D8-BLENDER-CENSUS-0886", "view_layer.use_volumes", "b", True, None, "blender", "View Layer Use Volumes", "render volumes", None),
    ("D8-BLENDER-CENSUS-0887", "view_layer.use_motion_blur", "b", True, None, "blender", "View Layer Use Motion Blur", "render motion blur", None),
    ("D8-BLENDER-CENSUS-0888", "view_layer.use_sky", "b", True, None, "blender", "View Layer Use Sky", "render the sky", None),
    ("D8-BLENDER-CENSUS-0896", "view_layer.pass_denoising_data", "b", False, None, "blender", "View Layer Pass Denoising Data", "write the denoising feature passes", None),
    ("D8-BLENDER-CENSUS-0899", "view_layer.pass_sample_count", "b", False, None, "blender", "View Layer Pass Sample Count", "write a samples-per-pixel pass", None),
    ("D8-BLENDER-CENSUS-0919", "view_layer.shader_aov_name", "t", "AOV", (64, False), "blender", "View Layer Shader AOV", "name of the custom shader output pass", None),
    ("D8-BLENDER-CENSUS-0972", "object.show_in_renders", "b", True, None, "blender", "Object Visibility Show in Renders", "the object appears in renders", None),
    ("D8-BLENDER-CENSUS-1668", "viewport.depth_of_field", "b", False, None, "blender", "Depth of Field in Viewport", "show depth of field in solid mode", None),
    ("D8-BLENDER-CENSUS-2129", "render.preview_scale_percent", "c", "100", ["25", "50", "100", "200"], "blender", "Render Preview Resolution", "scale of viewport rendering as a percentage", None),
    ("D8-BLENDER-CENSUS-2153", "cycles.denoiser_kind", "c", "none", ["none", "cpu_ai", "gpu_ai"], "blender", "Cycles OpenImageDenoise", "a learned denoiser run on the processor", "cpu_ai"),
    ("D8-BLENDER-CENSUS-2154", "cycles.denoiser_kind", "c", "none", ["none", "cpu_ai", "gpu_ai"], "blender", "Cycles OptiX Denoiser", "a learned denoiser run on the graphics card", "gpu_ai"),
    ("D8-BLENDER-CENSUS-2175", "eevee.shadow_mode", "c", "classic", ["classic", "virtual"], "blender", "EEVEE Virtual Shadow Maps", "high resolution shadows from a virtual shadow map", "virtual"),
    ("D8-BLENDER-CENSUS-2179", "world.sun_extraction", "b", False, None, "blender", "EEVEE Sunlight Extraction", "a sun taken from the world lighting", None),
    ("D8-BLENDER-CENSUS-2180", "eevee.depth_of_field", "b", False, None, "blender", "EEVEE Depth of Field", "lens blur", None),
    # --- Revit view and render settings
    ("D8-REVIT-CENSUS-0693", "render.quality_preset", "c", "medium", ["draft", "low", "medium", "high", "best"], "revit", "Rendering Dialog", "quality of the render", None),
    ("D8-REVIT-CENSUS-0696", "render.sun_mode", "c", "still", ["still", "single_day", "multi_day", "lighting_only"], "revit", "Render: Sun Setting", "sun options for the render", None),
    ("D8-REVIT-CENSUS-0698", "render.image_exposure_stops", "i", 0, (-10, 10), "revit", "Render: Image Exposure", "exposure of the render in whole stops", None),
    ("D8-REVIT-CENSUS-0675", "view.photographic_exposure", "b", False, None, "revit", "Photographic Exposure", "exposure control in a view", None),
    ("D8-REVIT-CENSUS-0670", "view.sun_azimuth", "r", 180.0, (0.0, 360.0, False), "revit", "Sun Azimuth", "compass direction of the sun in degrees", None),
    ("D8-REVIT-CENSUS-0671", "view.sun_altitude", "r", 45.0, (-90.0, 90.0, False), "revit", "Sun Altitude", "angle of the sun above the horizon in degrees", None),
    ("D8-REVIT-CENSUS-0672", "view.sun_intensity", "r", 50.0, (0.0, 100.0, True), "revit", "Sun Intensity", "brightness of the sun light as a percentage", None),
    ("D8-REVIT-CENSUS-0678", "view.background", "c", "none", BG, "revit", "Background: Sky", "view background showing sky", "sky"),
    ("D8-REVIT-CENSUS-0668", "view.lighting_scheme", "c", "sun_and_artificial", ["sun_only", "artificial_only", "sun_and_artificial"], "revit", "Lighting", "which lights a view uses", None),
    ("D8-REVIT-CENSUS-0963", "view.sun_path_visible", "b", False, None, "revit", "Sun Path", "show the path of the sun in the view", None),
    ("D8-REVIT-CENSUS-2451", "export.image_long_edge_pixels", "i", 1920, (16, 16384), "revit", "Image Export: Pixel Size", "image resolution by pixels", None),
    # --- Archicad photo-render settings
    ("D8-ARCHICAD-CENSUS-0634", "photorender.ambient_occlusion", "b", False, None, "archicad", "Ambient Occlusion", "darkening in creases and contacts", None),
    ("D8-ARCHICAD-CENSUS-0639", "photorender.background", "c", "none", ["none", "sky", "image"], "archicad", "Sky Background", "procedural sky behind the model", "sky"),
    ("D8-ARCHICAD-CENSUS-0640", "photorender.background", "c", "none", ["none", "sky", "image"], "archicad", "Image Background", "picture used behind the model", "image"),
    ("D8-ARCHICAD-CENSUS-0638", "photorender.engine", "c", "basic", ["basic", "raytraced", "physical"], "archicad", "Physical Renderer", "engine simulating a real camera and light", "physical"),
    # --- AutoCAD visual style and sky variables
    ("D8-AUTOCAD-CENSUS-0533", "acad.skystatus", "c", "off", ["off", "background", "background_and_light"], "autocad", "SKYSTATUS", "sky background and illumination", None),
    ("D8-AUTOCAD-CENSUS-0612", "acad.vslightingquality", "c", "normal", ["coarse", "normal", "fine"], "autocad", "VSLIGHTINGQUALITY", "lighting quality of visual styles", None),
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


def load_register():
    """every Register row of the base, by id (the rows named in SPEC must exist and still carry their placeholder acceptance)"""
    out = {}
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "-r", "--name-only", BASE_REF, "parity/register"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
    for n in names:
        if not n.endswith("CENSUS.jsonl"):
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
        suffix = rid.rsplit("-", 1)[1]
        program, name, does, tok = spec[5], spec[6], spec[7], spec[8]
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusSeventySeven" + camel(key) + (camel(tok) if tok else "")
        op = "the render setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program": program, "suffix": suffix, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (program.upper(), SPLIT_NUMBERS[idx]),
            "statement": "Dino 8 keeps the %s setting (%s) as the render setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does to the rendered image (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusseventyseven_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from nineteen settings texts (seventeen fixed and two conditional), and walked through an undo and redo script" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusseventyseven.py - do not edit; regenerate with the script.",
         "// Case tables of the census77 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusseventyseven_types.h"', "", "namespace fam_censusseventyseven {", ""]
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
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(q(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusseventyseven")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusseventyseven.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventyseven_data.h through fam_censusseventyseven_support.h.",
         '#include "data/fam_censusseventyseven_data.h"', '#include "fam_censusseventyseven_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusseventyseven::"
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
        notes = "P2 census77 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusseventyseven_tests.cpp, tables from tools/xo/family_harness/gen_censusseventyseven.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventyseven_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventyseven_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyseven_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
