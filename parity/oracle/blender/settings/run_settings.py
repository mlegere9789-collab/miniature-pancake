import sys, os, math
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here); sys.path.insert(0, os.path.join(here, "..", "common"))
import bpy
import d8common as C
import settings_roots as R

def pinfo(p):
    d = {"type": p.type, "ro": p.is_readonly, "arr": getattr(p, "array_length", 0)}
    if p.type in ("INT", "FLOAT"):
        d.update(hmin=p.hard_min, hmax=p.hard_max, smin=p.soft_min, smax=p.soft_max)
        if p.type == "FLOAT": d["prec"] = p.precision; d["unit"] = p.unit; d["sub"] = p.subtype
    if p.type == "STRING": d["maxlen"] = p.length_max
    if p.type == "ENUM": d["nitems"] = len(p.enum_items); d["flag"] = p.is_enum_flag
    return d

def val(v):
    if isinstance(v, (set, frozenset)): return sorted(v)
    if isinstance(v, str): return v
    if hasattr(v, "__len__") and not isinstance(v, str):
        try: return [val(x) for x in v]
        except Exception: return str(v)
    return v

def getp(o, name):
    try: return val(getattr(o, name))
    except Exception as e: return "ERR:" + type(e).__name__

def h_get_default(a):
    o = R.root(a["root"]); p = o.bl_rna.properties[a["prop"]]
    d = pinfo(p); d["value"] = getp(o, a["prop"])
    if p.type in ("INT", "FLOAT", "BOOLEAN", "ENUM", "STRING"):
        try:
            if p.type == "ENUM":
                d["default"] = val(p.default_flag) if p.is_enum_flag else p.default
            elif getattr(p, "array_length", 0): d["default"] = val(p.default_array)
            else: d["default"] = p.default
        except Exception as e: d["default"] = "ERR:" + type(e).__name__
    return d

def h_enum_items(a):
    o = R.root(a["root"]); p = o.bl_rna.properties[a["prop"]]
    ids = [i.identifier for i in p.enum_items]
    return {"n": len(ids), "ids": ",".join(ids)[:180], "first": ids[0] if ids else "", "default": p.default if not p.is_enum_flag else sorted(p.default_flag)}

def h_set(a):
    o = R.root(a["root"]); name = a["prop"]; p = o.bl_rna.properties[name]; v = a["value"]
    if p.type in ("INT", "FLOAT") and p.is_array and isinstance(v, (int, float)) and not isinstance(v, bool):
        v = [v] * p.array_length
    if p.type == "ENUM" and p.is_enum_flag: v = set(v)
    before = getp(o, name)
    setattr(o, name, v)
    after = getp(o, name)
    out = {"before": before, "after": after}
    if p.type == "STRING": out = {"len_after": len(after) if isinstance(after, str) else -1, "after": after[:40] if isinstance(after, str) else after}
    return out

def err(f):
    try: return {"ok": f()}
    except Exception as e: return {"err": type(e).__name__}

def h_image_format(a):
    s = bpy.context.scene.render.image_settings
    out = {}
    try: s.file_format = a["format"]
    except Exception as e: return {"err": type(e).__name__}
    for k in ("color_mode", "color_depth", "quality", "compression"):
        if k in a:
            try: setattr(s, k, a[k]); out["set_" + k] = "ok"
            except Exception as e: out["set_" + k] = type(e).__name__
    for k in ("file_format", "color_mode", "color_depth", "quality", "compression", "use_preview", "exr_codec", "tiff_codec", "jpeg2k_codec", "use_zbuffer", "views_format"):
        out[k] = getp(s, k)
    for k in ("color_mode", "color_depth"):
        out[k + "_items"] = ",".join(i.identifier for i in s.bl_rna.properties[k].enum_items)[:150]
    out["ext"] = bpy.context.scene.render.file_extension
    return out

def setres(a):
    r = bpy.context.scene.render
    for k, n in (("x", "resolution_x"), ("y", "resolution_y"), ("pct", "resolution_percentage"), ("ax", "pixel_aspect_x"), ("ay", "pixel_aspect_y")):
        if k in a: setattr(r, n, a[k])
    return r

def h_resolution(a):
    r = setres(a)
    return {"x": r.resolution_x, "y": r.resolution_y, "pct": r.resolution_percentage, "ax": r.pixel_aspect_x, "ay": r.pixel_aspect_y,
            "out_w": r.resolution_x * r.resolution_percentage // 100, "out_h": r.resolution_y * r.resolution_percentage // 100,
            "aspect": (r.resolution_x * r.pixel_aspect_x) / (r.resolution_y * r.pixel_aspect_y) if r.resolution_y * r.pixel_aspect_y else "div0"}

def h_border(a):
    r = setres(a); r.use_border = True; r.use_crop_to_border = a["crop"]
    b = a["border"]
    out = {}
    for n, v in zip(("border_min_x", "border_min_y", "border_max_x", "border_max_y"), b):
        try: setattr(r, n, v)
        except Exception as e: out["e_" + n] = type(e).__name__
    out["b"] = [r.border_min_x, r.border_min_y, r.border_max_x, r.border_max_y]
    out["w"] = (r.border_max_x - r.border_min_x) * r.resolution_x * r.resolution_percentage / 100.0
    out["h"] = (r.border_max_y - r.border_min_y) * r.resolution_y * r.resolution_percentage / 100.0
    return out

def h_fps(a):
    r = bpy.context.scene.render
    out = {}
    for k, n in (("fps", "fps"), ("base", "fps_base")):
        try: setattr(r, n, a[k]); out["e_" + k] = "ok"
        except Exception as e: out["e_" + k] = type(e).__name__
    out["fps"] = r.fps; out["base"] = r.fps_base
    out["effective"] = r.fps / r.fps_base if r.fps_base else "div0"
    s = bpy.context.scene
    out["sec_of_frame_100"] = 100 * r.fps_base / r.fps if r.fps else "div0"
    out["frame_of_1s"] = r.fps / r.fps_base if r.fps_base else "div0"
    return out

def h_frame_range(a):
    s = bpy.context.scene; out = {}
    for k, n in (("start", "frame_start"), ("end", "frame_end"), ("step", "frame_step")):
        try: setattr(s, n, a[k]); out["e_" + k] = "ok"
        except Exception as e: out["e_" + k] = type(e).__name__
    out.update(start=s.frame_start, end=s.frame_end, step=s.frame_step)
    return out

def h_frame_current(a):
    s = bpy.context.scene; out = {}
    try: s.frame_current = a["frame"]; out["e_f"] = "ok"
    except Exception as e: out["e_f"] = type(e).__name__
    try: s.frame_subframe = a["subframe"]; out["e_s"] = "ok"
    except Exception as e: out["e_s"] = type(e).__name__
    out.update(frame=s.frame_current, sub=s.frame_subframe, float_frame=s.frame_float if hasattr(s, "frame_float") else None)
    return out

def h_unit_scale(a):
    u = bpy.context.scene.unit_settings; out = {}
    try: u.system = a["system"]
    except Exception as e: out["e_sys"] = type(e).__name__
    try: u.scale_length = a["scale"]; out["e"] = "ok"
    except Exception as e: out["e"] = type(e).__name__
    out["scale"] = u.scale_length; out["system"] = u.system
    out["length_unit"] = u.length_unit; out["mass_unit"] = u.mass_unit
    out["bu_in_m"] = u.scale_length if u.system != "NONE" else 1.0
    out["scaled_value"] = a["value"] * u.scale_length
    return out

def h_unit_systems(a):
    u = bpy.context.scene.unit_settings; out = {}
    u.system = "METRIC" if a["length_unit"] in ("KILOMETERS", "METERS", "CENTIMETERS", "MILLIMETERS", "MICROMETERS", "ADAPTIVE") and a["mass_unit"] in ("KILOGRAMS", "GRAMS", "ADAPTIVE") else "IMPERIAL"
    out["system"] = u.system
    for k, n in (("rot", "system_rotation"), ("length_unit", "length_unit"), ("mass_unit", "mass_unit")):
        try: setattr(u, n, a[k]); out["e_" + k] = "ok"
        except Exception as e: out["e_" + k] = type(e).__name__
    out.update(rot=u.system_rotation, lu=u.length_unit, mu=u.mass_unit)
    return out

def h_unit_parse(a):
    from bpy.utils import units
    s = bpy.context.scene; s.unit_settings.system = a["system"]
    try: v = bpy.utils.units.to_value(a["system"], "LENGTH", a["text"]) if a["system"] != "NONE" else "skip"
    except Exception as e: v = "E:" + type(e).__name__
    return {"v": v}

def h_unit_format(a):
    try:
        s = bpy.utils.units.to_string(a["system"], a["kind"], a["value"], precision=5, split_unit=False, compatible_unit=False)
    except Exception as e: return {"err": type(e).__name__}
    return {"s": s}

def h_camera_fov(a):
    c = bpy.data.cameras.new("C"); out = {}
    for k, v in (("sensor_width", a["sensor"]), ("sensor_height", a["sensor"]), ("lens", a["lens"]), ("sensor_fit", a["fit"])):
        try: setattr(c, k, v)
        except Exception as e: out["e_" + k] = type(e).__name__
    r = bpy.context.scene.render; r.resolution_x = a["x"]; r.resolution_y = a["y"]
    out.update(lens=c.lens, sw=c.sensor_width, sh=c.sensor_height, angle=c.angle, ax=c.angle_x, ay=c.angle_y)
    sw = c.sensor_width
    out["fov_formula"] = 2 * math.atan(sw / (2 * c.lens)) if c.lens else "div0"
    return out

def h_camera_angle_set(a):
    c = bpy.data.cameras.new("C"); c.sensor_width = a["sensor"]; out = {}
    try: c.angle = a["angle"]; out["e"] = "ok"
    except Exception as e: out["e"] = type(e).__name__
    out.update(lens=c.lens, angle=c.angle, ax=c.angle_x, ay=c.angle_y)
    return out

def h_camera_lens_unit(a):
    c = bpy.data.cameras.new("C"); out = {}
    try: c.lens_unit = a["unit"]; out["e"] = "ok"
    except Exception as e: out["e"] = type(e).__name__
    c.lens = a["lens"]
    out.update(unit=c.lens_unit, lens=c.lens, angle=c.angle)
    return out

def setmany(o, items):
    out = {}
    for k, v in items:
        try: setattr(o, k, v); out["e_" + k] = "ok"
        except Exception as e: out["e_" + k] = type(e).__name__
    return out

def h_camera_type(a):
    c = bpy.data.cameras.new("C"); out = setmany(c, [("type", a["type"]), (a["prop"], a["value"])])
    out.update(type=c.type, v=getp(c, a["prop"]), cs=c.clip_start, ce=c.clip_end, os=c.ortho_scale)
    return out

def h_camera_dof(a):
    c = bpy.data.cameras.new("C"); d = c.dof
    out = setmany(d, [("use_dof", True), ("focus_distance", a["distance"]), ("aperture_fstop", a["fstop"]), ("aperture_blades", a["blades"])])
    out.update(dist=d.focus_distance, f=d.aperture_fstop, blades=d.aperture_blades, rot=d.aperture_rotation, ratio=d.aperture_ratio)
    return out

def h_light_energy(a):
    l = bpy.data.lights.new("L", a["type"]); out = {"default": l.energy}
    out.update(setmany(l, [("energy", a["energy"])])); out["energy"] = l.energy
    out["color"] = val(l.color); out["use_shadow"] = l.use_shadow
    return out

def h_light_shape(a):
    l = bpy.data.lights.new("L", a["type"]); out = setmany(l, [(a["prop"], a["value"])])
    out["v"] = getp(l, a["prop"]); return out

def h_light_area(a):
    l = bpy.data.lights.new("L", "AREA"); out = setmany(l, [("shape", a["shape"]), ("size", a["size"]), ("size_y", a["size_y"])])
    out.update(shape=l.shape, size=l.size, sy=l.size_y, sx=getp(l, "size"), spread=l.spread); return out

def h_light_spot(a):
    l = bpy.data.lights.new("L", "SPOT"); out = setmany(l, [("spot_size", a["size"]), ("spot_blend", a["blend"])])
    out.update(size=l.spot_size, blend=l.spot_blend, show_cone=l.show_cone); return out

def h_light_color(a):
    l = bpy.data.lights.new("L", "POINT"); out = setmany(l, [("color", a["color"])]); out["c"] = val(l.color); return out

def h_light_temperature(a):
    l = bpy.data.lights.new("L", "POINT"); out = setmany(l, [("use_temperature", True), ("temperature", a["temp"])])
    out["t"] = getp(l, "temperature"); out["col"] = getp(l, "color"); return out

def enum_ids(o, n): return ",".join(i.identifier for i in o.bl_rna.properties[n].enum_items)

def h_colormgmt_lists(a):
    s = bpy.context.scene; v = s.view_settings; d = s.display_settings
    return {"view_transform": enum_ids(v, "view_transform"), "look": enum_ids(v, "look")[:180], "display_device": enum_ids(d, "display_device"),
            "seq_name": enum_ids(s.sequencer_colorspace_settings, "name")[:180],
            "defaults": [v.view_transform, v.look, d.display_device, s.sequencer_colorspace_settings.name, v.exposure, v.gamma, v.use_curve_mapping, v.use_white_balance],
            "n_view": len(v.bl_rna.properties["view_transform"].enum_items), "n_seq": len(s.sequencer_colorspace_settings.bl_rna.properties["name"].enum_items)}

def h_colormgmt_view(a):
    v = bpy.context.scene.view_settings; out = setmany(v, [("view_transform", a["view"]), ("look", a["look"])])
    out.update(vt=v.view_transform, look=v.look, looks=enum_ids(v, "look")[:150]); return out

def h_colormgmt_expgamma(a):
    v = bpy.context.scene.view_settings; out = setmany(v, [("exposure", a["exposure"]), ("gamma", a["gamma"])])
    out.update(e=v.exposure, g=v.gamma); return out

def h_colormgmt_display(a):
    d = bpy.context.scene.display_settings; out = setmany(d, [("display_device", a["display"])])
    out["d"] = d.display_device; out["vt"] = enum_ids(bpy.context.scene.view_settings, "view_transform")[:150]; return out

def h_colormgmt_seq(a):
    q = bpy.context.scene.sequencer_colorspace_settings; out = setmany(q, [("name", a["space"])]); out["n"] = q.name; return out

def h_colormgmt_curve(a):
    v = bpy.context.scene.view_settings; out = setmany(v, [("use_curve_mapping", a["use_curve_mapping"]), ("use_white_balance", a["use_white_balance"])])
    out.update(c=v.use_curve_mapping, w=v.use_white_balance, curve_none=v.curve_mapping is None); return out

def h_colormgmt_wb(a):
    v = bpy.context.scene.view_settings; out = setmany(v, [("use_white_balance", True), ("white_balance_temperature", a["temperature"]), ("white_balance_tint", a["tint"])])
    out.update(t=v.white_balance_temperature, ti=v.white_balance_tint, col=val(v.white_balance_whitepoint)); return out

def h_world_color(a):
    w = bpy.data.worlds.new("W"); out = setmany(w, [("color", a["color"])]); out.update(c=val(w.color), use_nodes=w.use_nodes); return out

def h_material_blend(a):
    m = bpy.data.materials.new("M"); out = {}
    for n in ("blend_method", "surface_render_method"):
        if hasattr(m, n):
            try: setattr(m, n, a["mode"]); out["e_" + n] = "ok"
            except Exception as e: out["e_" + n] = type(e).__name__
            out[n] = getp(m, n)
    return out

def h_material_viewport(a):
    m = bpy.data.materials.new("M"); out = setmany(m, [("metallic", a["metallic"]), ("roughness", a["roughness"])])
    out.update(me=m.metallic, ro=m.roughness, diff=val(m.diffuse_color), spec=m.specular_intensity); return out

def h_material_nodes(a):
    m = bpy.data.materials.new("M"); out = {"before": len(m.node_tree.nodes) if m.node_tree else -1}
    if hasattr(m, "use_nodes"):
        out.update(setmany(m, [("use_nodes", a["use_nodes"])]))
    out["nodes"] = len(m.node_tree.nodes) if m.node_tree else -1
    out["use_nodes"] = getp(m, "use_nodes"); return out

def h_engine(a):
    r = bpy.context.scene.render; before = r.engine; out = setmany(r, [("engine", a["engine"])])
    out.update(before=before, engine=r.engine, items=enum_ids(r, "engine")); return out

def h_cycles_samples(a):
    c = bpy.context.scene.cycles; out = setmany(c, [("use_adaptive_sampling", a["adaptive"]), ("samples", a["samples"])])
    out.update(s=c.samples, ad=c.use_adaptive_sampling, thr=c.adaptive_threshold, prev=c.preview_samples); return out

def h_snap(a):
    t = bpy.context.scene.tool_settings; out = {}
    for n in [p.identifier for p in t.bl_rna.properties if p.identifier.startswith("snap_") and p.type == "ENUM"][:1]:
        pass
    out.update(setmany(t, [("snap_elements", {a["mode"]})])); out["se"] = getp(t, "snap_elements"); return out

def h_pivot(a):
    t = bpy.context.scene.tool_settings; out = setmany(t, [("transform_pivot_point", a["mode"])]); out["p"] = t.transform_pivot_point; return out

def h_cursor(a):
    c = bpy.context.scene.cursor; out = setmany(c, [("location", a["loc"]), ("rotation_euler", a["rot"])])
    out.update(loc=val(c.location), rot=val(c.rotation_euler), mode=c.rotation_mode); return out

def h_scene_misc(a):
    s = bpy.context.scene; op = a["op"]
    if op == "gravity":
        out = setmany(s, [("gravity", a["value"])]); out["g"] = val(s.gravity); return out
    if op == "name_len":
        n = bpy.data.scenes.new("s" * a["value"]); return {"len": len(n.name)}
    if op == "datablock_counts":
        return {"scenes": len(bpy.data.scenes), "objects": len(bpy.data.objects), "cams": len(bpy.data.cameras), "lights": len(bpy.data.lights), "mats": len(bpy.data.materials), "worlds": len(bpy.data.worlds), "name": s.name}
    if op == "camera_none": return {"camera_none": s.camera is None, "world_none": s.world is None, "vl": len(s.view_layers)}
    if op == "scale_length_default": return {"sl": s.unit_settings.scale_length, "sys": s.unit_settings.system, "lu": s.unit_settings.length_unit, "fps": s.render.fps}
    raise KeyError(op)

H = {"get-default": h_get_default, "enum-items": h_enum_items, "set-readback": h_set, "image-format": h_image_format,
     "resolution": h_resolution, "border": h_border, "fps": h_fps, "frame-range": h_frame_range, "frame-current": h_frame_current,
     "unit-scale": h_unit_scale, "unit-systems": h_unit_systems, "unit-parse": h_unit_parse, "unit-format": h_unit_format,
     "camera-fov": h_camera_fov, "camera-angle-set": h_camera_angle_set, "camera-lens-unit": h_camera_lens_unit, "camera-type": h_camera_type,
     "camera-dof": h_camera_dof, "light-energy": h_light_energy, "light-shape": h_light_shape, "light-area": h_light_area, "light-spot": h_light_spot,
     "light-color": h_light_color, "light-temperature": h_light_temperature, "colormgmt-lists": h_colormgmt_lists, "colormgmt-view": h_colormgmt_view,
     "colormgmt-expgamma": h_colormgmt_expgamma, "colormgmt-display": h_colormgmt_display, "colormgmt-seq": h_colormgmt_seq,
     "colormgmt-curve": h_colormgmt_curve, "colormgmt-wb": h_colormgmt_wb, "world-color": h_world_color, "material-blend": h_material_blend,
     "material-viewport": h_material_viewport, "material-nodes": h_material_nodes, "engine": h_engine, "cycles-samples": h_cycles_samples,
     "snap": h_snap, "pivot": h_pivot, "cursor": h_cursor, "scene-misc": h_scene_misc}

def handler(c):
    tr = os.environ.get("D8_TRACE")
    if tr:
        with open(tr, "w") as f: f.write(c["id"])
    return H[c["op"]](c["args"])

if __name__ == "__main__":
    C.run(handler, "settings")
