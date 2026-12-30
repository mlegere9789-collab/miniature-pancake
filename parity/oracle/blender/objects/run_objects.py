"""Observer runner for the objects family. Run: python3 -I run_objects.py (env D8_CASES, D8_OUT, D8_LIMIT, D8_ONLY)."""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import bpy
from mathutils import Vector, Matrix, Euler, Quaternion
import d8common

D = math.radians
def mflat(m): return [m[i][j] for i in range(4) for j in range(4)]
def link(o): bpy.context.scene.collection.objects.link(o); return o
def upd(): bpy.context.view_layer.update()

def make_mesh(kind, name="m"):
    me = bpy.data.meshes.new(name)
    if kind == "cube":
        v = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        f = [(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]
        me.from_pydata(v, [], f)
    elif kind == "tri":
        me.from_pydata([(0,0,0),(1,0,0),(0,1,0)], [], [(0,1,2)])
    elif kind == "plane":
        me.from_pydata([(-1,-1,0),(1,-1,0),(1,1,0),(-1,1,0)], [], [(0,1,2,3)])
    me.update(); return me

def set_t(o, t):
    o.location = t["loc"]; o.rotation_euler = [D(a) for a in t["rot"]]; o.scale = t["scale"]

def new_obj(name, t, kind="empty"):
    if kind == "empty": o = bpy.data.objects.new(name, None)
    elif kind == "curve":
        cu = bpy.data.curves.new(name, "CURVE"); cu.dimensions = "3D"
        sp = cu.splines.new("POLY"); sp.points.add(3)
        for i, p in enumerate([(0,0,0,1),(2,0,0,1),(2,2,0,1),(4,2,3,1)]): sp.points[i].co = p
        o = bpy.data.objects.new(name, cu)
    else: o = bpy.data.objects.new(name, make_mesh(kind, name))
    link(o); set_t(o, t); return o

def fcurve_for(obj, path="location", idx=0):
    ad = obj.animation_data
    a = ad.action
    cb = a.layers[0].strips[0].channelbag(a.slots[0])
    return cb.fcurves.find(path, index=idx)

def build_fc(pts, interp="BEZIER", extrap="CONSTANT"):
    o = new_obj("o", {"loc":[0,0,0],"rot":[0,0,0],"scale":[1,1,1]})
    for f, v in pts:
        o.location[0] = v; o.keyframe_insert("location", index=0, frame=f)
    fc = fcurve_for(o)
    for k in fc.keyframe_points: k.interpolation = interp
    fc.extrapolation = extrap
    return o, fc

def ev(fc, frames): return [fc.evaluate(f) for f in frames]

# ---------- handlers
def h_fc_eval(a):
    o, fc = build_fc([[a["f0"], a["v0"]], [a["f1"], a["v1"]]], a["interp"], a["extrap"])
    for k in fc.keyframe_points:
        k.easing = a["easing"]
        if "back" in a: k.back = a["back"]
        if "amplitude" in a: k.amplitude = a["amplitude"]
        if "period" in a: k.period = a["period"]
    fc.update()
    return {"v": ev(fc, a["frames"])}

def h_fc_handles(a):
    o, fc = build_fc(a["pts"], "BEZIER", a["extrap"])
    kp = fc.keyframe_points
    for i, k in enumerate(kp):
        t = a["h_first"] if i == 0 else a["h_other"]
        k.handle_left_type = t; k.handle_right_type = t
    fc.update()
    return {"v": ev(fc, a["frames"]), "h": [[k.handle_left[0], k.handle_left[1], k.handle_right[0], k.handle_right[1]] for k in kp]}

def h_fc_extrap(a):
    o, fc = build_fc(a["pts"], a["interp"], a["extrap"])
    for k in fc.keyframe_points:
        k.handle_left_type = a["handle"]; k.handle_right_type = a["handle"]
    fc.update()
    return {"v": ev(fc, a["frames"])}

def h_fc_mod(a):
    o, fc = build_fc(a["pts"], "BEZIER", "CONSTANT")
    for k in fc.keyframe_points: k.interpolation = "LINEAR"
    m = fc.modifiers.new(a["mod"])
    for k, v in a["props"].items(): setattr(m, k, v)
    if "coef" in a:
        for i, c in enumerate(a["coef"]): m.coefficients[i] = c
    if "env" in a:
        for f, lo, hi in a["env"]:
            p = m.control_points.add(f); p.min = lo; p.max = hi
    return {"v": ev(fc, a["frames"]), "n": len(fc.modifiers)}

def h_kf_insert(a):
    o = new_obj("o", {"loc":[0,0,0],"rot":[0,0,0],"scale":[1,1,1]})
    p = a["prop"]; cur = getattr(o, p)
    try: n = len(cur)
    except TypeError: n = 1
    if n > 1:
        if a["index"] < 0:
            for i in range(n): cur[i] = a["value"] + i
        else: cur[a["index"]] = a["value"]
    else:
        val = bool(a["value"]) if isinstance(cur, bool) else (int(a["value"]) if isinstance(cur, int) else a["value"])
        setattr(o, p, val)
    ok = o.keyframe_insert(p, index=a["index"], frame=a["frame"])
    for f_ in o.animation_data.action.layers[0].strips[0].channelbag(o.animation_data.action.slots[0]).fcurves:
        for k_ in f_.keyframe_points: k_.type = a["type"]
    fcs = o.animation_data.action.layers[0].strips[0].channelbag(o.animation_data.action.slots[0]).fcurves
    out = {"ok": bool(ok), "nfc": len(fcs), "idx": sorted(f.array_index for f in fcs)}
    f0 = fcs[0]; k = f0.keyframe_points[0]
    out["co"] = [k.co[0], k.co[1]]; out["ktype"] = k.type; out["interp"] = k.interpolation
    out["hl"] = [k.handle_left[0], k.handle_left[1]]; out["hr"] = [k.handle_right[0], k.handle_right[1]]
    return out

def h_kf_insert_multi(a):
    o = new_obj("o", {"loc":[0,0,0],"rot":[0,0,0],"scale":[1,1,1]})
    for f, v in zip(a["frames"], a["values"]):
        o.location[0] = v; getattr(o, a["prop"])[0] = v
        o.keyframe_insert(a["prop"], index=0, frame=f)
    fc = fcurve_for(o, a["prop"], 0)
    return {"n": len(fc.keyframe_points), "cos": [[k.co[0], k.co[1]] for k in fc.keyframe_points]}

def mk_target(a, tk):
    return new_obj("t", a["target"], tk)

def h_constraint(a):
    own = new_obj("own", a["owner"])
    tk = a["tkind"]
    tg = new_obj("tg", a["target"], tk) if a["target"] is not None else None
    c = own.constraints.new(a["ctype"])
    if tg is not None and hasattr(c, "target"): c.target = tg
    if a["ctype"] == "CHILD_OF":
        pass
    extra = {}
    for k, v in a["props"].items():
        if k == "set_inverse_pending": c.set_inverse_pending = True; continue
        if k == "inverse_matrix_from_target":
            upd(); extra["inv_singular"] = abs(tg.matrix_world.determinant()) < 1e-12
            if not extra["inv_singular"]: c.inverse_matrix = tg.matrix_world.inverted()
            continue
        setattr(c, k, v)
    upd()
    return dict({"mw": mflat(own.matrix_world), "valid": bool(c.is_valid)}, **extra)

def h_constraint_stack(a):
    own = new_obj("own", a["owner"]); tg = new_obj("tg", a["target"])
    for ty in a["types"]:
        c = own.constraints.new(ty)
        if hasattr(c, "target"): c.target = tg
        if ty == "LIMIT_ROTATION": c.use_limit_z = True; c.max_z = 0.2; c.min_z = -0.2
    own.constraints[-1].influence = a["infl"]
    upd(); return {"mw": mflat(own.matrix_world)}

def h_euler_conv(a):
    e = Euler([D(x) for x in a["deg"]], a["order"])
    m = e.to_matrix(); q = e.to_quaternion()
    aa = q.to_axis_angle()
    return {"m": [m[i][j] for i in range(3) for j in range(3)], "q": list(q), "aa": [list(aa[0]), aa[1]], "back": list(m.to_euler(a["order"]))}

def h_euler_to_order(a):
    e = Euler([D(x) for x in a["deg"]], a["order"])
    e2 = e.to_matrix().to_euler(a["to"]); e3 = e.to_matrix().to_euler(a["to"], Euler([D(10), D(20), D(30)], a["to"]))
    return {"e": list(e2), "e_comp": list(e3)}

def h_quat_conv(a):
    q = Quaternion(a["q"]); n = q.normalized()
    out = {"norm": list(n), "mag": q.magnitude, "m": [n.to_matrix()[i][j] for i in range(3) for j in range(3)],
           "e": list(n.to_euler("XYZ")), "inv": list(q.inverted()) if q.magnitude > 0 else None, "conj": list(q.conjugated()), "angle": q.angle}
    return out

def h_quat_ops(a):
    p = Quaternion(a["a"]); q = Quaternion(a["b"])
    return {"mul": list(p @ q), "slerp": list(p.slerp(q, a["t"])), "diff": list(p.rotation_difference(q)), "dot": p.dot(q), "vec": list(p @ Vector((1, 2, 3)))}

def h_axis_angle(a):
    q = Quaternion(Vector(a["axis"]), a["angle"]) if Vector(a["axis"]).length else Quaternion((1, 0, 0, 0))
    m = Matrix.Rotation(a["angle"], 3, Vector(a["axis"])) if Vector(a["axis"]).length else Matrix.Identity(3)
    aa = m.to_quaternion().to_axis_angle()
    return {"q": list(q), "m": [m[i][j] for i in range(3) for j in range(3)], "aa": [list(aa[0]), aa[1]]}

def h_rotmode(a):
    o = new_obj("o", {"loc": a["loc"], "rot": [0,0,0], "scale": a["scale"]})
    v = a["vals"]; o.rotation_mode = a["rmode"]
    if a["rmode"] == "QUATERNION": o.rotation_quaternion = v
    elif a["rmode"] == "AXIS_ANGLE": o.rotation_axis_angle = [v[3], v[0], v[1], v[2]]
    else: o.rotation_euler = v[:3]
    upd()
    return {"mw": mflat(o.matrix_world), "mb": mflat(o.matrix_basis)}

def h_matrix_compose(a):
    o = new_obj("o", {"loc": a["loc"], "rot": a["deg"], "scale": a["scale"]}); o.rotation_mode = a["order"]
    o.rotation_euler = Euler([D(x) for x in a["deg"]], a["order"]); upd()
    m = o.matrix_world; l, q, s = m.decompose()
    out = {"m": mflat(m), "loc": list(l), "q": list(q), "s": list(s), "det": m.determinant(), "neg": m.is_negative}
    try: out["inv"] = mflat(m.inverted())
    except ValueError: out["inv"] = "singular"
    return out

def h_parent(a):
    p = new_obj("p", a["parent"]); c = new_obj("c", a["child"]); upd()
    c.parent = p
    sing = False
    if a["mode"] in ("inverse", "keep_world_after"):
        try: c.matrix_parent_inverse = p.matrix_world.inverted()
        except ValueError: sing = True
    if a["mode"] == "keep_world_after" and not sing:
        c.matrix_world = Matrix.Translation((1, 1, 1)) @ c.matrix_world
    upd()
    return {"mw": mflat(c.matrix_world), "loc": list(c.location), "mpi": mflat(c.matrix_parent_inverse), "singular": sing}

def select_only(objs):
    for o in bpy.context.view_layer.objects: o.select_set(False)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[-1]

def h_parent_op(a):
    c = new_obj("c", a["child"]); p = new_obj("p", a["parent"]); upd()
    select_only([c, p])
    r = bpy.ops.object.parent_set(type=a["ptype"], keep_transform=a["keep"]); upd()
    return {"r": list(r)[0], "par": c.parent.name if c.parent else None, "mw": mflat(c.matrix_world), "mpi": mflat(c.matrix_parent_inverse)}

def h_parent_clear(a):
    p = new_obj("p", a["parent"]); c = new_obj("c", a["child"]); c.parent = p; c.matrix_parent_inverse = p.matrix_world.inverted(); upd()
    select_only([c]); bpy.ops.object.parent_clear(type=a["clear"]); upd()
    return {"par": c.parent.name if c.parent else None, "mw": mflat(c.matrix_world), "mpi": mflat(c.matrix_parent_inverse), "loc": list(c.location)}

def bbox_of(me):
    vs = [v.co[:] for v in me.vertices]
    if not vs: return [[0,0,0],[0,0,0]]
    return [[min(v[i] for v in vs) for i in range(3)], [max(v[i] for v in vs) for i in range(3)]]

def h_apply_transform(a):
    o = new_obj("o", a["t"], a["mesh"]); select_only([o]); upd()
    mw0 = mflat(o.matrix_world)
    r = bpy.ops.object.transform_apply(location=a["loc"], rotation=a["rot"], scale=a["scale"]); upd()
    me = o.data; n0 = me.polygons[0].normal
    return {"r": list(r)[0], "bb": bbox_of(me), "loc": list(o.location), "rot": list(o.rotation_euler), "sc": list(o.scale), "mw_same": all(abs(x - y) < 1e-4 * (1 + abs(y)) for x, y in zip(mw0, mflat(o.matrix_world))) , "n0": list(n0)}

def h_join(a):
    objs = []
    for i in range(a["n"]):
        o = new_obj("o%d" % i, {"loc": [a["off"][0]*i, a["off"][1]*i, a["off"][2]*i], "rot": a["rot"] if i % 2 else [0,0,0], "scale": [1,1,1]}, a["kind"]); objs.append(o)
    select_only(objs); r = bpy.ops.object.join(); upd()
    ao = bpy.context.view_layer.objects.active
    me = ao.data
    return {"r": list(r)[0], "nobj": len(bpy.data.objects), "nv": len(me.vertices), "nf": len(me.polygons), "ne": len(me.edges), "bb": bbox_of(me), "loc": list(ao.location)}

def h_duplicate(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, a["kind"]); cur = o
    for i in range(a["n"]):
        select_only([cur]); bpy.ops.object.duplicate(linked=a["linked"])
        cur = bpy.context.view_layer.objects.active
        cur.location = [cur.location[j] + a["move"][j] for j in range(3)]
    upd()
    meshes = len(bpy.data.meshes)
    return {"nobj": len(bpy.data.objects), "nmesh": meshes, "x": cur.location[0], "name_len": len(cur.name)}

def h_origin_set(a):
    o = new_obj("o", a["t"], "cube")
    for v in o.data.vertices: v.co = v.co + Vector(a["offset"])
    bpy.context.scene.cursor.location = a["cursor"]; select_only([o]); upd()
    mw0 = o.matrix_world.copy() @ o.data.vertices[0].co
    ty = a["otype"]
    r = bpy.ops.object.origin_set(type=ty, center=a["center"]); upd()
    w1 = o.matrix_world @ o.data.vertices[0].co
    return {"r": list(r)[0], "loc": list(o.location), "bb": bbox_of(o.data), "world_same": (mw0 - w1).length < 1e-4 * (1 + mw0.length)}

def h_driver(a):
    src = new_obj("src", {"loc": [a["src"], 1, 2], "rot": [10, 20, 30], "scale": [1, 1, 1]})
    src2 = new_obj("src2", {"loc": [a["src"] + 1, 0, 0], "rot": [0, 0, 90], "scale": [1, 1, 1]})
    dst = new_obj("dst", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    fcd = dst.driver_add("location", 0); d = fcd.driver; d.type = a["dtype"]
    for i in range(a["nvars"]):
        v = d.variables.new(); v.type = a["vtype"]; v.name = "v%d" % i
        s = (src, src2)[i]
        if a["vtype"] == "SINGLE_PROP":
            t = v.targets[0]; t.id_type = "OBJECT"; t.id = s; t.data_path = "location[0]"
        elif a["vtype"] == "TRANSFORMS":
            t = v.targets[0]; t.id = s; t.transform_type = "LOC_X" if i == 0 else "LOC_Y"; t.transform_space = "WORLD_SPACE"
        else:
            v.targets[0].id = src; v.targets[1].id = src2
    upd(); bpy.context.scene.frame_set(1)
    return {"val": dst.location[0], "valid": bool(d.is_valid), "nv": len(d.variables)}

def h_driver_transform(a):
    p = new_obj("p", a["parent"]); s = new_obj("s", a["src"]); s.parent = p; upd()
    dst = new_obj("dst", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    fcd = dst.driver_add("location", 0); d = fcd.driver; d.type = "SUM"
    v = d.variables.new(); v.name = "a"; v.type = "TRANSFORMS"; t = v.targets[0]; t.id = s; t.transform_type = a["ttype"]; t.transform_space = a["space"]
    upd(); bpy.context.scene.frame_set(1)
    return {"val": dst.location[0]}

def h_driver_curve(a):
    src = new_obj("src", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    dst = new_obj("dst", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    fcd = dst.driver_add("location", 0); d = fcd.driver; d.type = "SUM"
    v = d.variables.new(); v.name = "a"; v.targets[0].id = src; v.targets[0].data_path = "location[0]"
    for f, val in a["pts"]:
        k = fcd.keyframe_points.insert(f, val); k.interpolation = "LINEAR"
    out = []
    for x in a["x"]:
        src.location[0] = x; upd(); bpy.context.scene.frame_set(1); out.append(dst.location[0])
    return {"v": out}

def h_driver_count_vars(a):
    dst = new_obj("dst", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    fcd = dst.driver_add("location", 0); d = fcd.driver; d.type = a.get("dtype", "SUM")
    srcs = []
    for i in range(a["n"]):
        s = new_obj("s%d" % i, {"loc": [i + 1.0, 0, 0], "rot": [0,0,0], "scale": [1,1,1]}); srcs.append(s)
        v = d.variables.new(); v.name = "v%d" % i; v.targets[0].id = s; v.targets[0].data_path = "location[0]"
    upd(); bpy.context.scene.frame_set(1)
    return {"val": dst.location[0], "valid": bool(d.is_valid)}

def get_cb(o):
    ad = o.animation_data; act = ad.action
    return act, act.layers[0].strips[0].channelbag(act.slots[0])

def make_anim_obj(base_val, name="o"):
    o = new_obj(name, {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    return o

def make_action(name, v0, v1, f0, f1):
    o = bpy.data.objects.new("tmp_" + name, None); bpy.context.scene.collection.objects.link(o)
    o.location[0] = v0; o.keyframe_insert("location", index=0, frame=f0)
    o.location[0] = v1; o.keyframe_insert("location", index=0, frame=f1)
    act = o.animation_data.action; act.name = name
    for k in get_cb(o)[1].fcurves[0].keyframe_points: k.interpolation = "LINEAR"
    slot = act.slots[0]
    o.animation_data.action = None
    return act, slot

def h_nla(a):
    o = new_obj("o", {"loc": [a["base"], 0, 0], "rot": [0,0,0], "scale": [1,1,1]})
    act, slot = make_action("A", 1.0, 5.0, 1, 11)
    ad = o.animation_data_create()
    tr = ad.nla_tracks.new(); s = tr.strips.new("s", a["strip_start"], act)
    s.action_slot = slot
    s.blend_type = a["blend"]; s.influence = a["influence"]; s.use_animated_influence = False
    s.scale = a["scale"]; s.repeat = a["repeat"]; s.extrapolation = a["extrap"]
    s.blend_in = a.get("blend_in", 0); s.blend_out = a.get("blend_out", 0)
    s.use_reverse = a.get("reverse", False); s.mute = a.get("mute", False)
    out = []
    for f in a["frames"]:
        o.location[0] = a["base"]; bpy.context.scene.frame_set(f); upd(); out.append(o.location[0])
    return {"v": out, "fs": s.frame_start, "fe": s.frame_end}

def h_nla_two(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]})
    a1, s1 = make_action("A", 1.0, 5.0, 1, 11); a2, s2 = make_action("B", 2.0, 3.0, 1, 11)
    ad = o.animation_data_create()
    for i, (act, slot, bt, inf) in enumerate([(a1, s1, a["b1"], 1.0), (a2, s2, a["b2"], a["infl2"])]):
        tr = ad.nla_tracks.new(); s = tr.strips.new("s%d" % i, 1, act); s.action_slot = slot
        s.blend_type = bt; s.influence = inf; s.use_animated_influence = False
    out = []
    for f in a["frames"]:
        bpy.context.scene.frame_set(f); upd(); out.append(o.location[0])
    return {"v": out}

def build_arm(chain, arm_loc, arm_rot, connected=True):
    ad = bpy.data.armatures.new("arm"); ao = bpy.data.objects.new("arm", ad); link(ao)
    ao.location = arm_loc; ao.rotation_euler = [D(x) for x in arm_rot]
    bpy.context.view_layer.objects.active = ao; ao.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    prev = None; head = Vector((0, 0, 0))
    for i, d in enumerate(chain):
        eb = ad.edit_bones.new("b%d" % i); eb.head = head; eb.tail = head + Vector(d)
        if prev is not None: eb.parent = prev; eb.use_connect = connected
        head = eb.tail.copy(); prev = eb
    bpy.ops.object.mode_set(mode="OBJECT")
    return ao

def h_armature(a):
    ao = build_arm(a["chain"], a["arm_loc"], a["arm_rot"], a.get("connected", True))
    n = len(a["chain"]); wi = a["which"] % n
    pb = ao.pose.bones["b%d" % wi]
    pb.rotation_mode = a["rmode"]
    if a["rmode"] == "QUATERNION": pb.rotation_quaternion = Euler([D(x) for x in a["rot"]]).to_quaternion()
    else: pb.rotation_euler = [D(x) for x in a["rot"]]
    if "pscale" in a: pb.scale = a["pscale"]
    if "ploc" in a: pb.location = a["ploc"]
    for b in ao.pose.bones:
        if "inh_rot" in a: b.bone.use_inherit_rotation = a["inh_rot"]; b.bone.inherit_scale = a["inh_scale"]
    upd()
    last = ao.pose.bones["b%d" % (n - 1)]
    return {"tail_w": list((ao.matrix_world @ last.tail)), "head_w": list(ao.matrix_world @ last.head), "pm": mflat(last.matrix), "ppm": mflat(ao.pose.bones["b%d" % wi].matrix), "nb": n, "blen": [b.length for b in ao.pose.bones]}

def h_armature_ik(a):
    ao = build_arm([[0, 0, 1]] * a["nb"], [0, 0, 0], [0, 0, 0])
    pb = ao.pose.bones["b%d" % (a["nb"] - 1)]
    t = new_obj("t", {"loc": a["target"], "rot": [0,0,0], "scale": [1,1,1]})
    c = pb.constraints.new("IK"); c.target = t; c.chain_count = a["chain_len"]; upd()
    return {"tail": list(ao.matrix_world @ pb.tail), "valid": bool(c.is_valid)}

def h_shape_key(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    o.shape_key_add(name="Basis")
    ks = []
    for i in range(a["n"]):
        k = o.shape_key_add(name="K%d" % i, from_mix=False)
        for j, v in enumerate(k.data): v.co = v.co + Vector((0.5 * (i + 1), 0, 0.25 * (j % 2)))
        k.slider_min = a["smin"]; k.slider_max = a["smax"]; k.value = a["val"]
        if a["rel_to_first"] and i > 0: k.relative_key = ks[0]
        ks.append(k)
    if "vgw" in a:
        vg = o.vertex_groups.new(name="g"); vg.add([1], a["vgw"], "REPLACE"); ks[0].vertex_group = "g"
    upd()
    dg = bpy.context.evaluated_depsgraph_get(); e = o.evaluated_get(dg); me = e.to_mesh()
    vs = [list(me.vertices[i].co) for i in (0, 1, 7)]
    e.to_mesh_clear()
    return {"v": vs, "val": ks[0].value, "n": len(o.data.shape_keys.key_blocks)}

def h_shape_key_interp(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    o.shape_key_add(name="Basis"); key = o.data.shape_keys; key.use_relative = not a["absolute"]
    for i in range(a["n"]):
        k = o.shape_key_add(name="K%d" % i, from_mix=False)
        for v in k.data: v.co = v.co * (1 + i)
        if not a["absolute"]: k.value = a["vals"][i]
    if a["absolute"]:
        for kb in key.key_blocks: kb.interpolation = a["interp"]
    out = []
    for e in a["evals"]:
        if a["absolute"]: key.eval_time = e
        upd(); dg = bpy.context.evaluated_depsgraph_get(); ob = o.evaluated_get(dg); me = ob.to_mesh()
        out.append(me.vertices[7].co[0]); ob.to_mesh_clear()
    return {"v": out}

def h_vgroup(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    vg = o.vertex_groups.new(name="g"); vg.add([0], a["w0"], "REPLACE"); vg.add([0], a["w1"], a["mode"])
    try: w = vg.weight(0)
    except RuntimeError: w = "absent"
    return {"w": w, "n": len(o.data.vertices[0].groups)}

def h_vgroup_multi(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    for i, w in enumerate(a["weights"]):
        vg = o.vertex_groups.new(name="g%d" % i); vg.add([0, 1], w, "REPLACE")
    v = o.data.vertices[0]
    return {"ng": len(o.vertex_groups), "ws": [g.weight for g in v.groups], "idx": [g.group for g in v.groups], "active": o.vertex_groups.active_index}

def h_vgroup_mask(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    vg = o.vertex_groups.new(name="g"); vg.add([0, 1, 2, 3], a["w"], "REPLACE")
    m = o.modifiers.new("m", "MASK"); m.mode = "VERTEX_GROUP"; m.vertex_group = "g"; m.invert_vertex_group = a["invert"]; m.threshold = 0.5
    upd(); e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); me = e.to_mesh()
    r = {"nv": len(me.vertices), "nf": len(me.polygons)}; e.to_mesh_clear(); return r

def h_vgroup_ops(a):
    o = new_obj("o", {"loc": [0,0,0], "rot": [0,0,0], "scale": [1,1,1]}, "cube")
    g1 = o.vertex_groups.new(name="g1"); g2 = o.vertex_groups.new(name="g2")
    g1.add([0, 1], a["w"], "REPLACE"); g2.add([0], 0.3, "REPLACE")
    select_only([o]); o.vertex_groups.active_index = 0
    k = a["kind"]
    if k == "normalize": bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
    elif k == "invert": bpy.ops.object.vertex_group_invert()
    elif k == "clean": bpy.ops.object.vertex_group_clean(group_select_mode="ACTIVE", limit=0.25)
    elif k == "levels": bpy.ops.object.vertex_group_levels(group_select_mode="ACTIVE", offset=0.1, gain=2.0)
    v = o.data.vertices
    return {"v0": [(g.group, g.weight) for g in v[0].groups], "v1": [(g.group, g.weight) for g in v[1].groups]}

H = {k[2:]: v for k, v in globals().items() if k.startswith("h_")}
def handler(c): return H[c["op"]](c["args"])

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    os.environ.setdefault("D8_CASES", os.path.join(here, "cases_objects.jsonl"))
    os.environ.setdefault("D8_OUT", os.path.join(here, "out_objects.jsonl"))
    d8common.run(handler, "objects")
