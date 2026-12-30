"""Observer runner for the nodes family. Handlers per op; contract via common.run."""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import d8common as C
import bpy

STORE_TYPE = {"VALUE": "FLOAT", "INT": "INT", "BOOLEAN": "BOOLEAN", "VECTOR": "FLOAT_VECTOR",
              "RGBA": "FLOAT_COLOR", "ROTATION": "QUATERNION", "MATRIX": "FLOAT4X4"}

def new_gn_tree():
    t = bpy.data.node_groups.new("g", "GeometryNodeTree")
    t.interface.new_socket("Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
    t.interface.new_socket("Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")
    return t

def base_mesh(kind, p=None):
    me = bpy.data.meshes.new("m")
    if kind == "point":
        me.from_pydata([(0, 0, 0)], [], [])
    elif kind == "cube":
        h = 1.0
        vs = [(x, y, z) for x in (-h, h) for y in (-h, h) for z in (-h, h)]
        fs = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
        me.from_pydata(vs, [], fs)
    elif kind == "quad":
        me.from_pydata([(-1, -1, 0), (1, -1, 0), (1, 1, 0), (-1, 1, 0)], [], [(0, 1, 2, 3)])
    elif kind == "tri":
        me.from_pydata([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [], [(0, 1, 2)])
    elif kind == "dup":  # two coincident-ish points
        e = p or 1e-4
        me.from_pydata([(0, 0, 0), (e, 0, 0), (1, 0, 0)], [], [])
    elif kind == "empty":
        pass
    else:
        raise ValueError(kind)
    me.update()
    return me

def set_val(sock, v):
    if isinstance(v, list): v = tuple(v)
    sock.default_value = v

def get_in(node, key):
    if isinstance(key, int) or (isinstance(key, str) and key.lstrip("#").isdigit()):
        return node.inputs[int(str(key).lstrip("#"))]
    for s in node.inputs:
        if s.identifier == key: return s
    return node.inputs[key]

def attr_vals(a, n=8):
    out = []
    for i, d in enumerate(a.data):
        if i >= n: break
        for nm in ("value", "vector", "color"):
            if hasattr(d, nm):
                v = getattr(d, nm)
                try: v = [list(r) if hasattr(r, "__len__") else r for r in v]
                except TypeError: pass
                out.append(v); break
    return out

def build_and_eval(c):
    a = c["args"]
    t = new_gn_tree()
    gi = t.nodes.new("NodeGroupInput"); go = t.nodes.new("NodeGroupOutput")
    nodes = {"GI": gi}
    for nd in a["nodes"]:
        n = t.nodes.new(nd["type"])
        for k, v in nd.get("props", {}).items(): setattr(n, k, v)
        nodes[nd["id"]] = n
    # curve-ish settings
    for nd in a["nodes"]:
        n = nodes[nd["id"]]
        for k, v in nd.get("inputs", {}).items(): set_val(get_in(n, k), v)
        if "ramp" in nd:
            el = n.color_ramp.elements
            while len(el) > len(nd["ramp"]): el.remove(el[-1])
            while len(el) < len(nd["ramp"]): el.new(0.5)
            for e, (pos, col) in zip(el, nd["ramp"]): e.position = pos; e.color = col
            if "interp" in nd: n.color_ramp.interpolation = nd["interp"]
        if "curve" in nd:
            cv = n.mapping.curves[0]
            pts = nd["curve"]
            while len(cv.points) < len(pts): cv.points.new(0.5, 0.5)
            for p, (x, y) in zip(cv.points, pts): p.location = (x, y)
            n.mapping.update()
    for l in a.get("links", []):
        s = nodes[l[0]].outputs[l[1]] if not isinstance(l[1], str) else [x for x in nodes[l[0]].outputs if x.identifier == l[1]][0]
        d = get_in(nodes[l[2]], l[3]) if l[2] != "OUT" else go.inputs[0]
        t.links.new(s, d)
    geo = gi.outputs[0]
    for i, g in enumerate(a.get("geo_chain", [])):
        # g: [node_id, in_idx, out_idx]
        n = nodes[g[0]]
        t.links.new(geo, n.inputs[g[1]]); geo = n.outputs[g[2]]
    reads = []
    if a.get("auto_store"):
        n = nodes[a["auto_store"]]
        if not a.get("geo_chain"): geo = gi.outputs[0]
        for oi, s in enumerate(n.outputs):
            if not s.enabled or s.type not in STORE_TYPE: continue
            st = t.nodes.new("GeometryNodeStoreNamedAttribute")
            st.data_type = STORE_TYPE[s.type]; st.domain = a.get("domain", "POINT")
            st.inputs["Name"].default_value = "o%d" % oi
            t.links.new(geo, st.inputs["Geometry"]); geo = st.outputs[0]
            t.links.new(s, st.inputs["Value"]); reads.append("o%d" % oi)
    t.links.new(geo, go.inputs[0])
    me = base_mesh(a.get("base", "point"), a.get("base_p"))
    ob = bpy.data.objects.new("o", me); bpy.context.scene.collection.objects.link(ob)
    md = ob.modifiers.new("n", "NODES"); md.node_group = t
    bpy.context.view_layer.update()
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()); m = ev.to_mesh()
    out = {}
    for r in reads + a.get("read", []):
        at = m.attributes.get(r)
        out[r] = attr_vals(at, a.get("nread", 8)) if at else None
    if a.get("stats", False):
        ev.to_mesh_clear()
        out["s"] = C.mesh_stats(ob)
    else:
        out["n"] = [len(m.vertices), len(m.edges), len(m.polygons), len(m.loops)]
        ev.to_mesh_clear()
    return out

def census(c):
    a = c["args"]; kind = a["tree"]
    tt = {"geometry": "GeometryNodeTree", "shader": "ShaderNodeTree", "compositor": "CompositorNodeTree"}[kind]
    t = bpy.data.node_groups.new("c", tt) if kind != "shader" else bpy.data.node_groups.new("c", tt)
    n = t.nodes.new(a["idname"])
    def sock(s):
        d = {"n": s.name, "id": s.identifier, "t": s.type, "en": bool(s.enabled)}
        if hasattr(s, "default_value"):
            v = s.default_value
            try: v = [x for x in v]
            except TypeError: pass
            if isinstance(v, list) and v and hasattr(v[0], "__len__"): v = [list(x) for x in v]
            d["d"] = v
        if hasattr(s, "min_value"): d["min"] = s.min_value; d["max"] = s.max_value
        if getattr(s, "is_multi_input", False): d["multi"] = True
        if s.hide_value: d["hv"] = True
        return d
    out = {"nin": len(n.inputs), "nout": len(n.outputs), "label": n.bl_label,
           "in": [sock(s) for s in n.inputs], "out": [sock(s) for s in n.outputs]}
    enums = {}
    for p in n.bl_rna.properties:
        if p.identifier in ("rna_type", "type", "location", "width", "height", "dimensions", "name", "label", "select", "show_options", "show_preview", "hide", "mute", "show_texture", "width_hidden", "use_custom_color", "color", "bl_idname", "bl_label", "bl_description", "bl_icon", "bl_static_type", "bl_width_default", "bl_width_min", "bl_width_max", "bl_height_default", "bl_height_min", "bl_height_max"): continue
        if p.type == "ENUM":
            enums[p.identifier] = [i.identifier for i in p.enum_items][:60]
    out["enums"] = enums
    props = {}
    for p in n.bl_rna.properties:
        if p.identifier in enums or p.type not in ("BOOLEAN", "INT", "FLOAT", "STRING") or p.identifier in ("select","show_options","show_preview","hide","mute","show_texture","width_hidden","use_custom_color","name","label","width","height","bl_idname","bl_label","bl_description","bl_icon","bl_static_type") or p.identifier.startswith("bl_"): continue
        if p.type == "STRING": continue
        v = getattr(n, p.identifier)
        try: v = list(v)
        except TypeError: pass
        props[p.identifier] = v
    out["props"] = props
    return out

def census_enum(c):
    """enum items of a node property with identifiers only"""
    return census(c)

def handler(c):
    op = c["op"]
    if op in ("gn", "gn_value"): return build_and_eval(c)
    if op == "census": return census(c)
    raise ValueError(op)

if __name__ == "__main__":
    C.run(handler, "nodes")
