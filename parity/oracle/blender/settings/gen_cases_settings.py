import sys, os, json
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here); sys.path.insert(0, os.path.join(here, "..", "common"))
import bpy
import d8common as C
import settings_roots as R

bpy.ops.wm.read_factory_settings(use_empty=True)
cases = []
def add(op, args):
    cases.append({"id": "BLENDER-SETT-%04d" % (len(cases) + 1), "family": "settings", "op": op, "args": args})

BIG = 1e30
def numvals(p):
    vals = []
    isint = p.type == "INT"
    lo, hi = p.hard_min, p.hard_max
    slo, shi = p.soft_min, p.soft_max
    def ok(x): return abs(x) < BIG
    for x in (lo, slo, shi, hi):
        if ok(x): vals += [x]
    if ok(lo): vals += [lo - 1 if isint else lo - 0.5]
    if ok(hi): vals += [hi + 1 if isint else hi + 0.5]
    vals += [0, 1, -1, 3, 1000, 1000000, 1e9 if isint else 1e-6]
    if not isint: vals += [-1e6, 0.5]
    out = []
    for v in vals:
        v = int(v) if isint else float(v)
        if isint and abs(v) > 2**31 - 1: continue
        if v not in out: out.append(v)
    return out

props = {}
for rn in R.ROOTS:
    o = R.safe_root(rn)
    if o is None: continue
    lst = []
    for p in o.bl_rna.properties:
        if p.identifier == "rna_type" or p.type in ("POINTER", "COLLECTION"): continue
        lst.append(p)
    props[rn] = lst
    for p in lst:
        add("get-default", {"root": rn, "prop": p.identifier})

# enum item list cases
for rn, lst in props.items():
    for p in lst:
        if p.type == "ENUM":
            add("enum-items", {"root": rn, "prop": p.identifier})

# sweeps
for rn, lst in props.items():
    for p in lst:
        if p.is_readonly: continue
        pid = p.identifier
        if p.type in ("INT", "FLOAT"):
            vs = numvals(p)
            if p.is_array and p.array_length > 0 and p.array_length <= 4:
                vs = vs[:7]
            elif p.is_array: continue
            elif p.type == "FLOAT": vs = vs[:10]
            else: vs = vs[:9]
            for v in vs: add("set-readback", {"root": rn, "prop": pid, "value": v})
        elif p.type == "BOOLEAN":
            if p.is_array: continue
            for v in (True, False): add("set-readback", {"root": rn, "prop": pid, "value": v})
        elif p.type == "ENUM":
            if p.is_enum_flag:
                add("set-readback", {"root": rn, "prop": pid, "value": []})
                continue
            ids = [i.identifier for i in p.enum_items][:10]
            for v in ids + ["NOT_AN_ITEM"]: add("set-readback", {"root": rn, "prop": pid, "value": v})
        elif p.type == "STRING":
            for v in ("", "abc", "x" * 300): add("set-readback", {"root": rn, "prop": pid, "value": v})
        add("set-readback", {"root": rn, "prop": pid, "value": "wrongtype_str"}) if p.type in ("INT", "FLOAT", "BOOLEAN") and not p.is_array else None

# image settings per file format
fmts = [i.identifier for i in bpy.context.scene.render.image_settings.bl_rna.properties["file_format"].enum_items]
for f in fmts:
    add("image-format", {"format": f})
    for cm in ("BW", "RGB", "RGBA"):
        add("image-format", {"format": f, "color_mode": cm})
    for cd in ("8", "10", "12", "16", "32"):
        add("image-format", {"format": f, "color_depth": cd})
    add("image-format", {"format": f, "quality": 0}); add("image-format", {"format": f, "quality": 100}); add("image-format", {"format": f, "quality": 101})
    add("image-format", {"format": f, "compression": 0}); add("image-format", {"format": f, "compression": 100}); add("image-format", {"format": f, "compression": 200})

# resolution derived
for x in (1, 2, 7, 640, 1920, 4096, 16384, 65536, 0, -5):
    for y in (1, 3, 480, 1080, 2160, 65536, 0):
        for pct in (1, 50, 100, 200, 10000):
            if (x, y, pct) in () : continue
            if (x * 31 + y * 17 + pct) % 3 == 0 or (x, y) in ((1920, 1080), (640, 480)):
                add("resolution", {"x": x, "y": y, "pct": pct, "ax": 1.0, "ay": 1.0})
for ax, ay in ((1, 1), (2, 1), (1, 2), (0.1, 200), (200, 0.1), (0, 1), (-1, 1), (1e3, 1), (1, 1e3), (10.7, 11.3)):
    add("resolution", {"x": 1920, "y": 1080, "pct": 100, "ax": ax, "ay": ay})
for b in ((0, 0, 1, 1), (0.25, 0.25, 0.75, 0.75), (0.5, 0.5, 0.5, 0.5), (0.8, 0.8, 0.2, 0.2), (-1, -1, 2, 2), (0, 0, 0, 0), (0.1, 0.3, 0.9, 0.7)):
    for crop in (False, True):
        add("border", {"x": 1920, "y": 1080, "pct": 100, "border": list(b), "crop": crop})
        add("border", {"x": 7, "y": 5, "pct": 50, "border": list(b), "crop": crop})

# fps
for fps in (1, 6, 12, 23, 24, 25, 30, 48, 50, 60, 120, 240, 1000, 0, -1, 32768, 40000):
    for base in (1.0, 1.001, 0.5, 2.0, 0.0, 1e-6, 100.0, 120.0, -1.0):
        if base in (1.0, 1.001) or fps in (24, 30):
            add("fps", {"fps": fps, "base": base})
for fr in ((1, 250), (0, 0), (-10, 10), (10, 5), (1, 1), (1, 500000), (1, 1048574), (1048574, 1048575), (-1048574, 5), (1, 2147483647), (-2147483648, 0)):
    for step in (1, 2, 0, -1, 100):
        add("frame-range", {"start": fr[0], "end": fr[1], "step": step})
for fr in (0, 1, 24, 25, 100, -5, 1048574, 1048575, 2000000, 2.5):
    add("frame-current", {"frame": fr, "subframe": 0.5})
    add("frame-current", {"frame": fr, "subframe": 1.5})
    add("frame-current", {"frame": fr, "subframe": -0.5})

# unit scale
for system in ("NONE", "METRIC", "IMPERIAL"):
    for sc in (1.0, 0.01, 0.001, 1e-6, 1000.0, 1e6, 0.0, -1.0, 0.3048, 1e-9, 1e9, 1e30):
        for val in (1.0, 2.5, 0.0, -3.0, 1e-4, 1e4):
            add("unit-scale", {"system": system, "scale": sc, "value": val})
for rot in ("DEGREES", "RADIANS"):
    for lu in ("ADAPTIVE", "KILOMETERS", "METERS", "CENTIMETERS", "MILLIMETERS", "MICROMETERS", "MILES", "FEET", "INCHES", "THOU"):
        for mu in ("ADAPTIVE", "KILOGRAMS", "GRAMS", "POUNDS", "OUNCES"):
            if (lu + mu).__hash__() is not None and (len(lu) + len(mu)) % 2 == 0:
                add("unit-systems", {"rot": rot, "length_unit": lu, "mass_unit": mu})
for s in ("1m", "1 cm", "2.5mm", "3ft", "12in", "1km", "1e3 m", "5", "abc", "", "1 m + 2 cm", "10 ft 3 in", "-1m", "1mi", "0"):
    for system in ("METRIC", "IMPERIAL", "NONE"):
        add("unit-parse", {"text": s, "system": system})
for v in (0, 1, 0.001, 1000, 1e6, 1e-6, -2.5, 12345.6789, 0.3048):
    for system in ("METRIC", "IMPERIAL"):
        for dim in (1, 2, 3):
            add("unit-format", {"value": v, "system": system, "dim": dim, "kind": "LENGTH"})
        add("unit-format", {"value": v, "system": system, "dim": 1, "kind": "MASS"})
        add("unit-format", {"value": v, "system": system, "dim": 1, "kind": "ROTATION"})
        add("unit-format", {"value": v, "system": system, "dim": 1, "kind": "TIME"})

# camera relations
for lens in (1, 10, 18, 35, 50, 85, 200, 5000, 0, -5):
    for sensor in (36, 24, 8.8, 1, 100, 0, -3, 1e6):
        for fit in ("AUTO", "HORIZONTAL", "VERTICAL"):
            if (lens * 7 + int(sensor * 3)) % 3 != 0 and not (lens == 50 and sensor == 36): continue
            add("camera-fov", {"lens": lens, "sensor": sensor, "fit": fit, "x": 1920, "y": 1080})
for ang in (0.1, 0.5, 1.0, 1.5707963, 3.0, 0.0, -1.0, 0.00174, 3.14159):
    add("camera-angle-set", {"angle": ang, "sensor": 36.0})
    add("camera-angle-set", {"angle": ang, "sensor": 24.0})
for lu in ("MILLIMETERS", "FOV"):
    for lens in (35, 50):
        add("camera-lens-unit", {"unit": lu, "lens": lens})
for t in ("PERSP", "ORTHO", "PANO"):
    for cl in (("clip_start", 0.0), ("clip_start", 1e-6), ("clip_end", 1e6), ("clip_end", 1e10), ("clip_start", -1), ("clip_end", 0.0)):
        add("camera-type", {"type": t, "prop": cl[0], "value": cl[1]})
    for sc in (0.0, 1e-6, 6.0, 1e3, 1e6, -1.0):
        add("camera-type", {"type": t, "prop": "ortho_scale", "value": sc})
for df in (0.0, 1.0, 1e-3, 10.0, 1e6, -1.0):
    add("camera-dof", {"distance": df, "fstop": 2.8, "blades": 0})
for fs in (0.0, 0.1, 1.0, 2.8, 22.0, 128.0, 1e3):
    add("camera-dof", {"distance": 10.0, "fstop": fs, "blades": 6})
for b in (0, 2, 3, 4, 16, 100):
    add("camera-dof", {"distance": 10.0, "fstop": 2.8, "blades": b})

# lights
for lt in ("POINT", "SUN", "SPOT", "AREA"):
    for e in (0, 1, 10, 1000, 1e6, -1, 1e-6, 1e12):
        add("light-energy", {"type": lt, "energy": e})
    for r in (0, 0.1, 1, 100, 1e6, -1):
        add("light-shape", {"type": lt, "prop": "shadow_soft_size" if lt != "SUN" else "angle", "value": r})
for sh in ("SQUARE", "RECTANGLE", "DISK", "ELLIPSE", "NOPE"):
    for sz in (0.0, 0.1, 1.0, 1e3, -1.0):
        add("light-area", {"shape": sh, "size": sz, "size_y": sz * 2})
for sa in (0.0, 0.01, 0.5, 1.0, 1.5707963, 3.14159, 3.2, 6.3, -1.0):
    for bl in (0.0, 0.15, 1.0, 1.5):
        add("light-spot", {"size": sa, "blend": bl})
for k in (0.0, 0.5, 1.0, 1.5, 100.0, -1.0):
    add("light-color", {"color": [k, k, k]})
add("light-color", {"color": [1, 0, 0]}); add("light-color", {"color": [2, 0.5, -1]})
for t in (500, 1000, 1899, 1900, 6500, 12000, 20000, 0, -1, 1e6):
    add("light-temperature", {"temp": t})

# colour management
for nm in ("view_settings", "display_settings", "sequencer_colorspace"):
    pass
add("colormgmt-lists", {})
for vt in ("Standard", "Khronos PBR Neutral", "AgX", "Filmic", "False Color", "Raw", "ACES", "Nope"):
    for look in ("None", "AgX - Punchy", "Nope"):
        add("colormgmt-view", {"view": vt, "look": look})
for ex in (0, 1, -1, 5, -10, 10, 11, -11, 1e3):
    for gm in (1.0, 2.2, 0.0, -1.0, 5.0, 10.0):
        add("colormgmt-expgamma", {"exposure": ex, "gamma": gm})
for dd in ("sRGB", "Display P3", "Rec.1886", "Rec.2020", "XYZ", "Non-Color", "Nope"):
    add("colormgmt-display", {"display": dd})
for cs in ("sRGB", "Linear Rec.709", "Non-Color", "Raw", "ACEScg", "Linear Rec.2020", "Filmic Log", "Nope"):
    add("colormgmt-seq", {"space": cs})
for cv in (True, False):
    for cc in (True, False):
        add("colormgmt-curve", {"use_curve_mapping": cv, "use_white_balance": cc})
for t in (2000, 6500, 12000, 1000, 100000, 0):
    add("colormgmt-wb", {"temperature": t, "tint": 10.0})
add("colormgmt-wb", {"temperature": 6500, "tint": 0.0}); add("colormgmt-wb", {"temperature": 6500, "tint": -150.0}); add("colormgmt-wb", {"temperature": 6500, "tint": 500.0})

# world / material defaults
for c in ([0.05, 0.05, 0.05], [1, 1, 1], [0, 0, 0], [2, 2, 2], [-1, 0, 0]):
    add("world-color", {"color": c})
for md in ("OPAQUE", "CLIP", "HASHED", "BLEND", "NOPE"):
    add("material-blend", {"mode": md})
for v in (0.0, 0.5, 1.0, 2.0, -1.0):
    add("material-viewport", {"metallic": v, "roughness": v})
add("material-nodes", {"use_nodes": True}); add("material-nodes", {"use_nodes": False})
for eng in ("BLENDER_EEVEE", "CYCLES", "BLENDER_WORKBENCH", "NOPE"):
    add("engine", {"engine": eng})
for n in ("render", "cycles", "eevee"):
    pass
for sp in (1, 4, 64, 128, 4096, 1e6, 0, -1):
    add("cycles-samples", {"samples": sp, "adaptive": True}); add("cycles-samples", {"samples": sp, "adaptive": False})

# misc tool settings
for sn in ("INCREMENT", "VERTEX", "EDGE", "FACE", "NOPE"):
    add("snap", {"mode": sn})
for pv in ("BOUNDING_BOX_CENTER", "CURSOR", "INDIVIDUAL_ORIGINS", "MEDIAN_POINT", "ACTIVE_ELEMENT", "NOPE"):
    add("pivot", {"mode": pv})
for u in ("use_snap", "use_proportional_edit", "use_mesh_automerge", "use_uv_select_sync"):
    for v in (True, False): add("set-readback", {"root": "tool_settings", "prop": u, "value": v})
for pe in ("SMOOTH", "SPHERE", "ROOT", "SHARP", "LINEAR", "CONSTANT", "RANDOM", "INVERSE_SQUARE"):
    add("set-readback", {"root": "tool_settings", "prop": "proportional_edit_falloff", "value": pe})
for loc in ((0, 0, 0), (1, 2, 3), (1e6, -1e6, 1e-6)):
    add("cursor", {"loc": list(loc), "rot": [0, 0, 0]})
add("cursor", {"loc": [0, 0, 0], "rot": [1.5707963, 0, 3.14159]})
add("scene-misc", {"op": "gravity", "value": [0, 0, -9.81]}); add("scene-misc", {"op": "gravity", "value": [0, 0, 1e6]})
add("scene-misc", {"op": "name_len", "value": 63}); add("scene-misc", {"op": "name_len", "value": 64}); add("scene-misc", {"op": "name_len", "value": 200})
add("scene-misc", {"op": "datablock_counts", "value": 0})
add("scene-misc", {"op": "camera_none", "value": 0})
add("scene-misc", {"op": "scale_length_default", "value": 0})

out = os.path.join(here, "cases_settings.jsonl")
n = C.write_cases(out, cases)
print("cases", n)
