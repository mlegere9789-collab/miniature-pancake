import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import bpy, mathutils
from mathutils import Vector, Matrix, Quaternion, Euler, Color
import d8common
from d8common import run

# Reflection cases are read-only: skip the per-case factory reset except where data state matters.
_real_reset = d8common.reset
d8common.reset = lambda: None

def val(v):
    if hasattr(v, "__len__") and not isinstance(v, str):
        try: return [val(x) for x in v]
        except Exception: return str(v)[:100]
    return v

def pinfo(p):
    d = {"t": p.type, "st": p.subtype, "ro": p.is_readonly, "req": p.is_required, "al": getattr(p, "array_length", 0),
         "ds": len(p.array_dimensions) if p.type in ("FLOAT","INT","BOOLEAN") else 0, "dyn": p.is_array if hasattr(p, "is_array") else None,
         "out": p.is_output, "hid": p.is_hidden, "ani": p.is_animatable, "ovr": p.is_library_editable,
         "unit": p.unit, "name": p.name[:60]}
    if p.type in ("INT", "FLOAT"):
        d.update(hmin=p.hard_min, hmax=p.hard_max, smin=p.soft_min, smax=p.soft_max, step=p.step)
        if p.type == "FLOAT": d["prec"] = p.precision
    if p.type in ("INT", "FLOAT", "BOOLEAN"):
        try: d["def"] = val(p.default_array) if p.array_length else p.default
        except Exception: d["def"] = "?"
    elif p.type == "STRING":
        d["def"] = p.default; d["maxlen"] = p.length_max
    elif p.type == "ENUM":
        items = [i.identifier for i in p.enum_items]
        d["nitems"] = len(items); d["items"] = items[:60]; d["def"] = p.default; d["flag"] = p.is_enum_flag
        d["defflag"] = sorted(p.default_flag) if p.is_enum_flag else None
    elif p.type in ("POINTER", "COLLECTION"):
        d["fixed"] = p.fixed_type.identifier if p.fixed_type else None
    return d

def h_struct(a):
    t = getattr(bpy.types, a["name"]); r = t.bl_rna
    cnt = {}
    for p in r.properties: cnt[p.type] = cnt.get(p.type, 0) + 1
    names = sorted(p.identifier for p in r.properties)
    base = r.base.identifier if r.base else None
    return {"id": r.identifier, "base": base, "nprops": len(names), "bytype": cnt, "nfuncs": len(r.functions),
            "funcs": sorted(f.identifier for f in r.functions)[:20], "namelen_sum": sum(map(len, names)),
            "ro": sum(1 for p in r.properties if p.is_readonly), "req": sum(1 for p in r.properties if p.is_required),
            "nested": r.nested.identifier if r.nested else None, "is_id": issubclass(t, bpy.types.ID),
            "nlabel": len(r.name), "ndesc": len(r.description), "translation_ctx": r.translation_context[:40]}

def h_prop(a):
    return pinfo(getattr(bpy.types, a["struct"]).bl_rna.properties[a["prop"]])

def h_func(a):
    f = getattr(bpy.types, a["struct"]).bl_rna.functions[a["func"]]
    return {"nparams": len(f.parameters), "params": [(p.identifier, p.type, p.subtype, p.is_required, p.is_output,
            p.fixed_type.identifier if p.type in ("POINTER", "COLLECTION") and p.fixed_type else None) for p in f.parameters][:30],
            "use_self": bool(getattr(f, "use_self", False)), "use_ctx": bool(getattr(f, "use_context", False))}

def h_bpyop(a):
    r = getattr(getattr(bpy.ops, a["mod"]), a["name"]).get_rna_type()
    props = [p for p in r.properties if p.identifier != "rna_type"]
    return {"idname": r.identifier, "nprops": len(props), "label_len": len(r.name), "props": [dict(id=p.identifier, **pinfo(p)) for p in props][:40],
            "pids": [p.identifier for p in props][:80]}

def h_opmod(a):
    m = getattr(bpy.ops, a["mod"]); ns = [x for x in dir(m) if not x.startswith("_")]
    return {"n": len(ns), "first": ns[:3], "last": ns[-3:]}

def h_data(a):
    _real_reset()
    v = getattr(bpy.data, a["attr"])
    out = {"type": type(v).__name__}
    try: out["len"] = len(v)
    except TypeError: out["val"] = v if isinstance(v, (int, float, bool, str)) else str(type(v).__name__)
    return out

def h_data_list(a):
    _real_reset()
    cols = []
    for d in sorted(x for x in dir(bpy.data) if not x.startswith("_")):
        try: v = getattr(bpy.data, d)
        except Exception: continue
        if hasattr(v, "rna_type") and hasattr(v, "new") and hasattr(v, "__len__"): cols.append((d, len(v)))
    return {"n": len(cols), "nonempty": [c for c in cols if c[1]], "names": [c[0] for c in cols]}

def vec(a): return Vector(a)
def h_vec1(a):
    v = vec(a["v"]); f = a["f"]
    if f == "length": return {"r": v.length}
    if f == "normalized": return {"r": list(v.normalized())}
    if f == "length_squared": return {"r": v.length_squared}
    if f == "to_tuple": return {"r": list(v.to_tuple(3))}
    if f == "negated": return {"r": list(-v)}
    if f == "orthogonal": return {"r": list(v.orthogonal())}
    if f == "to_2d": return {"r": list(v.to_2d())}
    if f == "to_4d": return {"r": list(v.to_4d())}
    if f == "copy_abs": return {"r": [abs(x) for x in v]}
def h_vec2(a):
    p, q, f = vec(a["a"]), vec(a["b"]), a["f"]
    if f == "add": return {"r": list(p + q)}
    if f == "sub": return {"r": list(p - q)}
    if f == "dot": return {"r": p.dot(q)}
    if f == "cross": return {"r": list(p.cross(q))}
    if f == "angle": return {"r": p.angle(q)}
    if f == "project": return {"r": list(p.project(q))}
    if f == "reflect": return {"r": list(p.reflect(q))}
    if f == "lerp5": return {"r": list(p.lerp(q, 0.5))}
    if f == "mul_scalar2": return {"r": list(p * 2.0), "m": list(p @ q) if False else p.dot(q) * 2.0}
    if f == "rotation_difference": return {"r": list(p.rotation_difference(q))}
    if f == "distance": return {"r": (p - q).length}
    if f == "cos_between": return {"r": math.cos(p.angle(q))}
def h_quat1(a):
    q = Quaternion(a["q"]); f = a["f"]
    if f == "normalized": return {"r": list(q.normalized())}
    if f == "inverted": return {"r": list(q.inverted())}
    if f == "conjugated": return {"r": list(q.conjugated())}
    if f == "to_matrix": return {"r": [list(r) for r in q.to_matrix()]}
    if f == "to_euler": return {"r": list(q.to_euler())}
    if f == "to_euler_xzy": return {"r": list(q.to_euler("XZY"))}
    if f == "angle": return {"r": q.angle}
    if f == "axis": return {"r": list(q.axis)}
    if f == "magnitude": return {"r": q.magnitude}
    if f == "to_axis_angle": ax, an = q.to_axis_angle(); return {"ax": list(ax), "an": an}
    if f == "negated": return {"r": list(-q)}
def h_quat2(a):
    p, q, f = Quaternion(a["a"]), Quaternion(a["b"]), a["f"]
    if f == "mul": return {"r": list(p @ q)}
    if f == "slerp5": return {"r": list(p.slerp(q, 0.5))}
    if f == "rotation_difference": return {"r": list(p.rotation_difference(q))}
    if f == "dot": return {"r": p.dot(q)}
    if f == "cross": return {"r": list(p.cross(q))}
    if f == "rotate_vec": return {"r": list(p @ Vector((1, 2, 3)))}
def h_euler(a):
    e = Euler((a["ang"], 0.0, 0.0), a["order"])
    ax = {"X": 0, "Y": 1, "Z": 2}[a["ax"]]
    e = Euler([a["ang"] if i == ax else 0.0 for i in range(3)], a["order"])
    m = e.to_matrix(); q = e.to_quaternion()
    e2 = m.to_euler(a["order"])
    e.rotate_axis("Z", 0.5)
    return {"m": [list(r) for r in m], "q": list(q), "back": list(e2), "rot": list(e)}
def h_rot(a):
    ax = a["ax"]; ax = Vector(ax) if isinstance(ax, list) else ax
    m = Matrix.Rotation(a["ang"], a["size"], ax)
    return {"m": [list(r) for r in m], "det": m.determinant()}
def h_mat(a):
    s = a["s"]; f = a["f"]
    m = Matrix.Diagonal(Vector((*s, 1.0)))
    if f == "scale_det": return {"r": m.determinant()}
    if f in ("scale_inv", "scale_inv_fail"): return {"r": [list(r) for r in m.inverted()]}
    if f == "scale_decomp": t, r, sc = m.decompose(); return {"t": list(t), "r": list(r), "s": list(sc)}
    if f == "trs_decomp":
        mm = Matrix.Translation((1, 2, 3)) @ Euler((0.3, 0.2, 0.1)).to_matrix().to_4x4() @ m
        t, r, sc = mm.decompose(); return {"t": list(t), "r": list(r), "s": list(sc)}
    if f == "transpose_t": return {"r": [list(r) for r in (Matrix.Translation(s).transposed())]}
def h_matlerp(a):
    m1 = Matrix.Translation((1, 2, 3)); m2 = Matrix.Rotation(1.0, 4, "Z") @ Matrix.Diagonal((2, 2, 2, 1))
    if a["f"] == "lerp": return {"r": [list(r) for r in m1.lerp(m2, a["t"])]}
    return {"r": Matrix.Identity(4) == Matrix.Identity(4)}
def h_col(a):
    c = Color(a["c"]); f = a["f"]
    if f == "hsv": return {"r": list(c.hsv)}
    if f == "s2l": return {"r": list(c.from_srgb_to_scene_linear())}
    if f == "l2s": return {"r": list(c.from_scene_linear_to_srgb())}
    if f == "v": return {"r": c.v}
    if f == "s": return {"r": c.s}
    if f == "h": return {"r": c.h}
    if f == "add": return {"r": list(c + Color((0.1, 0.2, 0.3)))}
    if f == "mul2": return {"r": list(c * 2.0)}

H = {"struct": h_struct, "prop": h_prop, "func": h_func, "bpyop": h_bpyop, "opmod": h_opmod, "data": h_data,
     "data_list": h_data_list, "mu_vec1": h_vec1, "mu_vec2": h_vec2, "mu_quat1": h_quat1, "mu_quat2": h_quat2,
     "mu_euler": h_euler, "mu_rot": h_rot, "mu_mat": h_mat, "mu_matlerp": h_matlerp, "mu_col": h_col}

def handler(c):
    return H[c["op"]](c["args"])

if __name__ == "__main__":
    run(handler, "datapi")
