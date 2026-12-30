"""Observer runner for the modifiers family. Runner env: D8_CASES, D8_OUT, D8_LIMIT, D8_ONLY."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import bpy, bmesh, math
import d8common as C

def make_prim(spec):
    k = spec[0]
    if k == "cube": bpy.ops.mesh.primitive_cube_add(size=spec[1])
    elif k == "sphere": bpy.ops.mesh.primitive_uv_sphere_add(radius=spec[1], segments=spec[2], ring_count=spec[3])
    elif k == "cylinder": bpy.ops.mesh.primitive_cylinder_add(radius=spec[1], depth=spec[2], vertices=spec[3])
    elif k == "grid": bpy.ops.mesh.primitive_grid_add(size=spec[1], x_subdivisions=spec[2], y_subdivisions=spec[3])
    elif k == "cone": bpy.ops.mesh.primitive_cone_add(radius1=spec[1], depth=spec[2], vertices=spec[3])
    elif k == "torus": bpy.ops.mesh.primitive_torus_add(major_radius=spec[1], minor_radius=spec[2], major_segments=spec[3], minor_segments=spec[4])
    elif k == "profile_line":
        me = bpy.data.meshes.new("pl")
        me.from_pydata([(spec[1], 0, 0), (spec[1], 0, spec[2])], [(0, 1)], [])
        ob = bpy.data.objects.new("pl", me); bpy.context.scene.collection.objects.link(ob)
        bpy.context.view_layer.objects.active = ob
        return ob
    else: raise ValueError(k)
    return bpy.context.object

def make_aux(a):
    k = a["kind"]; loc = a.get("loc", [0, 0, 0]); sz = a.get("size", 1.0)
    if k == "cube": bpy.ops.mesh.primitive_cube_add(size=sz, location=loc)
    elif k == "sphere": bpy.ops.mesh.primitive_uv_sphere_add(radius=sz, location=loc)
    elif k == "cylinder": bpy.ops.mesh.primitive_cylinder_add(radius=sz, location=loc)
    elif k == "plane": bpy.ops.mesh.primitive_plane_add(size=sz, location=loc)
    elif k == "empty": bpy.ops.object.empty_add(location=loc)
    elif k == "collection":
        col = bpy.data.collections.new("c"); bpy.context.scene.collection.children.link(col)
        bpy.ops.mesh.primitive_cube_add(size=sz, location=(0.5, 0.5, 0.5)); o = bpy.context.object
        for c in list(o.users_collection): c.objects.unlink(o)
        col.objects.link(o)
        return col
    elif k == "curve":
        cu = bpy.data.curves.new("cv", "CURVE"); cu.dimensions = "3D"
        sp = cu.splines.new("BEZIER"); sp.bezier_points.add(1)
        L = a.get("length", 4.0); b = a.get("bend", 0.0)
        for i, p in enumerate(sp.bezier_points):
            p.co = (i * L, i * b, 0); p.handle_left_type = p.handle_right_type = "VECTOR"
        o = bpy.data.objects.new("cv", cu); bpy.context.scene.collection.objects.link(o)
        return o
    elif k == "lattice":
        la = bpy.data.lattices.new("lt"); d = a["dims"]
        la.points_u, la.points_v, la.points_w = d
        o = bpy.data.objects.new("lt", la); bpy.context.scene.collection.objects.link(o)
        o.scale = [a.get("scale", 2.0)] * 3
        mv = a.get("move", 0.0)
        if mv: la.points[0].co_deform.x += mv
        return o
    else: raise ValueError(k)
    o = bpy.context.object
    if "rot" in a: o.rotation_euler = a["rot"]
    return o

def conv(v, aux):
    if v == "@aux": return aux
    if isinstance(v, list):
        try: return tuple(v)
        except Exception: return v
    return v

def setp(m, k, v, aux):
    v = conv(v, aux)
    try: setattr(m, k, v)
    except TypeError:
        if isinstance(v, tuple) and all(isinstance(x, str) for x in v): setattr(m, k, set(v))
        else: raise

def census(t):
    import bpy
    o = bpy.data.objects.new("c", bpy.data.meshes.new("c"))
    bpy.context.scene.collection.objects.link(o)
    m = o.modifiers.new("m", t)
    out = {"_class": type(m).__name__}
    for p in m.bl_rna.properties:
        n = p.identifier
        if n in ("rna_type", "name", "type", "persistent_uid"): continue
        s = p.type
        arr = getattr(p, "array_length", 0)
        if arr: s += "[%d]" % arr
        try: val = getattr(m, n)
        except Exception: val = "?"
        if p.type == "ENUM":
            items = ",".join(i.identifier for i in p.enum_items)
            s += "|%s|%s" % ("+".join(sorted(val)) if isinstance(val, set) else val, items)
        elif p.type in ("INT", "FLOAT"):
            try: dv = val if not hasattr(val, "__len__") else list(val)
            except Exception: dv = val
            s += "|%s|%s..%s" % (C.clean(dv), p.hard_min, p.hard_max)
        elif p.type == "BOOLEAN":
            s += "|%s" % (list(val) if hasattr(val, "__len__") else val)
        elif p.type == "STRING": s += "|%r" % val
        elif p.type == "POINTER": s += "|%s" % (p.fixed_type.identifier if p.fixed_type else "")
        out[n] = s
    return out

def ev(a):
    sc = bpy.context.scene
    if "frame" in a: sc.frame_set(a["frame"])
    ob = make_prim(a["prim"])
    if "obj_scale" in a: ob.scale = a["obj_scale"]
    if "rot" in a: ob.rotation_euler = a["rot"]
    aux = None
    if "aux" in a:
        aux = make_aux(a["aux"])
        bpy.context.view_layer.objects.active = ob
    if "vg" in a:
        g = ob.vertex_groups.new(name="g"); n = len(ob.data.vertices)
        g.add([i for i in range(n) if i < a["vg"] * n], 1.0, "REPLACE")
    errs = 0
    for t, props in a["mods"]:
        m = ob.modifiers.new("m", t)
        for k, v in props.items():
            setp(m, k, v, aux)
    bpy.context.view_layer.update()
    st = C.mesh_stats(ob)
    st["nmods"] = len(ob.modifiers)
    return st

def handler(c):
    if c["op"] == "census": return census(c["args"]["type"])
    if c["op"] == "eval": return ev(c["args"])
    raise ValueError(c["op"])

if __name__ == "__main__":
    C.run(handler, "modifiers")
