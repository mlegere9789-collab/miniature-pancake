"""Observer runner for meshops: bmesh.ops and headless bpy.ops.mesh on parametrised primitives."""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import bpy, bmesh
from mathutils import Vector, Matrix
from d8common import run, clean

def canon(bm):
    """Rebuild with a canonical element order (primitive creation order is not stable run to run)."""
    key = lambda v: (round(v.co.z, 5), round(v.co.y, 5), round(v.co.x, 5))
    vs = sorted(bm.verts, key=key); idx = {v: i for i, v in enumerate(vs)}
    nb = bmesh.new(); nv = [nb.verts.new(v.co) for v in vs]
    fs = []
    for f in bm.faces:
        ids = [idx[v] for v in f.verts]; k = ids.index(min(ids)); fs.append(ids[k:] + ids[:k])
    for ids in sorted(fs): nb.faces.new([nv[i] for i in ids])
    bm.free(); return nb

def build(pr):
    t = pr["t"]; bm = bmesh.new(); s = pr["s"]
    o = bmesh.ops
    if t == "cube": o.create_cube(bm, size=2.0)
    elif t == "grid": o.create_grid(bm, x_segments=pr["xs"], y_segments=pr["ys"], size=1.0)
    elif t == "uvsphere":
        o.create_uvsphere(bm, u_segments=pr["us"], v_segments=pr["vs"], radius=1.0)
        bm = canon(bm)
    elif t == "icosphere": o.create_icosphere(bm, subdivisions=pr["sub"], radius=1.0)
    elif t == "cone": o.create_cone(bm, cap_ends=True, cap_tris=False, segments=pr["segs"], radius1=1.0, radius2=0.0, depth=2.0)
    elif t == "cylinder": o.create_cone(bm, cap_ends=True, cap_tris=False, segments=pr["segs"], radius1=1.0, radius2=1.0, depth=2.0)
    elif t == "circle": o.create_circle(bm, cap_ends=False, cap_tris=False, segments=pr["segs"], radius=1.0)
    elif t == "circle_ngon": o.create_circle(bm, cap_ends=True, cap_tris=False, segments=pr["segs"], radius=1.0)
    elif t == "monkey": o.create_monkey(bm)
    elif t == "tri":
        vs = [bm.verts.new(c) for c in ((0, 0, 0), (1, 0, 0), (0, 1, 0))]; bm.faces.new(vs)
    elif t == "quad":
        vs = [bm.verts.new(c) for c in ((0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0))]; bm.faces.new(vs)
    elif t == "ngon":
        n = pr["segs"]; vs = [bm.verts.new((math.cos(2 * math.pi * i / n), math.sin(2 * math.pi * i / n), 0)) for i in range(n)]; bm.faces.new(vs)
    elif t == "tangent_quads":
        vs = [bm.verts.new((x, y, 0)) for y in (0, 1) for x in (0, 1, 2)]
        bm.faces.new([vs[0], vs[1], vs[4], vs[3]]); bm.faces.new([vs[1], vs[2], vs[5], vs[4]])
        vs2 = [bm.verts.new((x, 1, z)) for z in (0, 1) for x in (1, 1.0)]
    elif t == "doubles":
        o.create_cube(bm, size=2.0); r = o.duplicate(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces))
        for e in r["geom"]:
            if isinstance(e, bmesh.types.BMVert): e.co.x += pr["eps"]
    elif t == "rings":
        n = pr["segs"]
        for z in (0.0, pr["h"]):
            vs = [bm.verts.new((math.cos(2 * math.pi * i / n), math.sin(2 * math.pi * i / n), z)) for i in range(n)]
            for i in range(n): bm.edges.new((vs[i], vs[(i + 1) % n]))
    elif t == "empty": pass
    if s != 1.0:
        for v in bm.verts: v.co *= s
    for tb in (bm.verts, bm.edges, bm.faces): tb.ensure_lookup_table(); tb.index_update()
    return bm

def ring_edges(bm, e0):
    seen = [e0]; cur = e0; prevf = None
    for _ in range(len(bm.edges)):
        nxt = None
        for l in cur.link_loops:
            f = l.face
            if len(f.verts) != 4 or f is prevf: continue
            c = l.link_loop_next.link_loop_next.edge
            if c not in seen: nxt = c; prevf = f; break
        if nxt is None: break
        seen.append(nxt); cur = nxt
    return seen

def select(bm, sel):
    for tb in (bm.verts, bm.edges, bm.faces): tb.ensure_lookup_table()
    V = E = F = []
    if sel == "all": V, E, F = list(bm.verts), list(bm.edges), list(bm.faces)
    elif sel in ("face0", "facemid"):
        if bm.faces:
            f = bm.faces[0 if sel == "face0" else len(bm.faces) // 2]
            V, E, F = list(f.verts), list(f.edges), [f]
    elif sel == "edge0":
        if bm.edges: e = bm.edges[0]; V, E = list(e.verts), [e]
    elif sel == "edgering":
        if bm.edges:
            E = ring_edges(bm, bm.edges[0]); V = list(dict.fromkeys(v for e in E for v in e.verts))
    elif sel == "vert0":
        if bm.verts: V = [bm.verts[0]]
    elif sel == "loop0":
        if bm.faces:
            f = bm.faces[0]; E = list(f.edges); V = list(f.verts)
    bm.select_flush_mode() if False else None
    for tb in (bm.verts, bm.edges, bm.faces):
        for x in tb: x.select_set(False)
    for x in V + E + F: x.select_set(True)
    return V, E, F

def stats(bm):
    nv, ne, nf = len(bm.verts), len(bm.edges), len(bm.faces)
    area = 0.0; vol = 0.0
    for f in bm.faces:
        area += f.calc_area(); vs = [l.vert.co for l in f.loops]
        for i in range(1, len(vs) - 1): vol += vs[0].dot(vs[i].cross(vs[i + 1])) / 6.0
    if nv:
        mn = [min(v.co[i] for v in bm.verts) for i in range(3)]; mx = [max(v.co[i] for v in bm.verts) for i in range(3)]
    else: mn = mx = [0, 0, 0]
    return {"v": nv, "e": ne, "f": nf, "tris": sum(len(f.verts) - 2 for f in bm.faces), "area": area, "vol": vol,
            "bmin": mn, "bmax": mx, "manifold": (all(e.is_manifold for e in bm.edges) if ne else False),
            "euler": nv - ne + nf, "loose_v": sum(1 for v in bm.verts if not v.link_edges),
            "loose_e": sum(1 for e in bm.edges if not e.link_faces), "sel_v": sum(1 for v in bm.verts if v.select),
            "sel_f": sum(1 for f in bm.faces if f.select)}

def retinfo(res):
    out = {}
    if not isinstance(res, dict): return out
    for k, v in res.items():
        if isinstance(v, list):
            c = {"v": 0, "e": 0, "f": 0, "o": 0}
            for x in v:
                if isinstance(x, bmesh.types.BMVert): c["v"] += 1
                elif isinstance(x, bmesh.types.BMEdge): c["e"] += 1
                elif isinstance(x, bmesh.types.BMFace): c["f"] += 1
                else: c["o"] += 1
            out["r_" + k] = {a: b for a, b in c.items() if b}
        elif isinstance(v, (int, float, bool)): out["r_" + k] = v
        elif isinstance(v, dict): out["r_" + k] = len(v)
    return out

def axis_mat(ax, ang): return Matrix.Rotation(ang, 3, ax)

def do_bmesh(bm, op, p, V, E, F):
    o = bmesh.ops; g = V + E + F
    if op == "bevel":
        geom = (E + V) if p["affect"] == "EDGES" else V
        if p["affect"] == "EDGES": geom = E
        return o.bevel(bm, geom=geom, offset=p["offset"], offset_type=["OFFSET", "WIDTH", "DEPTH", "PERCENT", "ABSOLUTE"][p["offset_type"]],
                       profile_type="SUPERELLIPSE", segments=p["segments"], profile=p["profile"], affect=p["affect"])
    if op == "subdivide_edges":
        return o.subdivide_edges(bm, edges=E, cuts=p["cuts"], smooth=p["smooth"], use_grid_fill=p["grid"], fractal=p["fractal"], along_normal=0.0, use_single_edge=False, use_only_quads=False, use_smooth_even=False)
    if op == "bisect_plane":
        return o.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), dist=p["dist"], plane_co=p["co"], plane_no=p["no"], clear_inner=p["clear"] == 1, clear_outer=p["clear"] == 2)
    if op == "extrude_face_region":
        r = o.extrude_face_region(bm, geom=g, use_keep_orig=p["dup"])
        vs = [x for x in r["geom"] if isinstance(x, bmesh.types.BMVert)]
        o.translate(bm, verts=vs, vec=p["move"]); return r
    if op == "extrude_edge_only":
        r = o.extrude_edge_only(bm, edges=E)
        vs = [x for x in r["geom"] if isinstance(x, bmesh.types.BMVert)]
        o.translate(bm, verts=vs, vec=p["move"]); return r
    if op == "extrude_vert_indiv":
        r = o.extrude_vert_indiv(bm, verts=V); o.translate(bm, verts=r["verts"], vec=p["move"]); return r
    if op == "extrude_discrete_faces":
        r = o.extrude_discrete_faces(bm, faces=F)
        o.translate(bm, verts=list(dict.fromkeys(v for f in r["faces"] for v in f.verts)), vec=p["move"]); return r
    if op == "inset_individual":
        return o.inset_individual(bm, faces=F, thickness=p["thickness"], depth=p["depth"], use_even_offset=p["even"], use_interpolate=p["use_interpolate"], use_relative_offset=False)
    if op == "inset_region":
        return o.inset_region(bm, faces=F, thickness=p["thickness"], depth=p["depth"], use_boundary=p["boundary"], use_even_offset=p["even"], use_outset=p["outset"], use_interpolate=True, use_relative_offset=False)
    if op == "triangulate":
        return o.triangulate(bm, faces=F, quad_method=["BEAUTY", "FIXED", "ALTERNATE", "SHORT_EDGE", "LONG_EDGE"][p["quad_method"]], ngon_method=["BEAUTY", "EAR_CLIP"][p["ngon_method"]])
    if op == "dissolve_verts": return o.dissolve_verts(bm, verts=V, use_face_split=p["face_split"], use_boundary_tear=p["boundary_tear"])
    if op == "dissolve_edges": return o.dissolve_edges(bm, edges=E, use_verts=p["use_verts"], use_face_split=p["face_split"])
    if op == "dissolve_faces": return o.dissolve_faces(bm, faces=F, use_verts=p["use_verts"])
    if op == "dissolve_limit":
        return o.dissolve_limit(bm, angle_limit=p["angle"], use_dissolve_boundaries=p["boundaries"], verts=V, edges=E, delimit={"MATERIAL"} if p["delimit"] else set())
    if op == "remove_doubles": return o.remove_doubles(bm, verts=V, dist=p["dist"])
    if op == "bridge_loops": return o.bridge_loops(bm, edges=E, use_pairs=p["pairs"], use_cyclic=p["cyclic"], use_merge=p["merge"], merge_factor=p["factor"], twist_offset=p["twist"])
    if op == "grid_fill": return o.grid_fill(bm, edges=E, use_smooth=p["smooth"], use_interp_simple=p["simple"])
    if op == "holes_fill": return o.holes_fill(bm, edges=E, sides=p["sides"])
    if op == "contextual_create": return o.contextual_create(bm, geom=g)
    if op == "edgenet_fill": return o.edgenet_fill(bm, edges=E, mat_nr=0, use_smooth=bool(p["m"]), sides=0)
    if op == "poke": return o.poke(bm, faces=F, offset=p["offset"], center_mode=p["center_mode"], use_relative_offset=p["relative"])
    if op == "wireframe":
        return o.wireframe(bm, faces=F, thickness=p["thickness"], offset=p["offset"], use_replace=p["replace"], use_boundary=p["boundary"], use_even_offset=p["even"], use_crease=p["crease"], crease_weight=0.01, use_relative_offset=p["relative"])
    if op == "spin":
        return o.spin(bm, geom=g, cent=(0, 0, 0), axis=p["axis"], dvec=p["dvec"], angle=p["angle"], steps=p["steps"], use_merge=p["merge"], use_normal_flip=False, use_duplicate=p["dup"])
    if op == "solidify": return o.solidify(bm, geom=F, thickness=p["thickness"])
    if op == "rotate": return o.rotate(bm, cent=p["cent"], matrix=axis_mat(p["axis"], p["angle"]), verts=V)
    if op == "scale": return o.scale(bm, vec=p["vec"], verts=V)
    if op == "translate": return o.translate(bm, vec=p["vec"], verts=V)
    if op == "mirror":
        m = Matrix.Translation([p["offset"] * (i == p["axis"]) for i in range(3)])
        return o.mirror(bm, geom=g, matrix=m, merge_dist=p["merge"], axis=["X", "Y", "Z"][p["axis"]])
    if op == "delete": return o.delete(bm, geom=V if p["context"] == "VERTS" else (E if p["context"] in ("EDGES", "EDGES_FACES") else F), context=p["context"])
    if op == "split_edges": return o.split_edges(bm, edges=E, verts=V if p["use_verts"] else [], use_verts=p["use_verts"])
    if op == "connect_verts": return o.connect_verts(bm, verts=V, check_degenerate=p["check_degenerate"])
    if op == "connect_vert_pair": return o.connect_vert_pair(bm, verts=V[:2])
    if op == "dissolve_degenerate": return o.dissolve_degenerate(bm, edges=E, dist=p["dist"])
    if op == "unsubdivide": return o.unsubdivide(bm, verts=V, iterations=p["iterations"])
    if op == "convex_hull": return o.convex_hull(bm, input=V + E + F, use_existing_faces=p["use_existing_faces"])
    if op == "subdivide_edgering":
        return o.subdivide_edgering(bm, edges=E, interp_mode=["LINEAR", "PATH", "SURFACE"][p["interp_mode"]], smooth=p["smooth"], cuts=p["cuts"], profile_shape=["SMOOTH", "SPHERE", "ROOT"][p["shape"]], profile_shape_factor=0.0)
    if op == "rotate_edges": return o.rotate_edges(bm, edges=E, use_ccw=p["ccw"])
    if op == "smooth_vert": return o.smooth_vert(bm, verts=V, factor=p["factor"], mirror_clip_x=p["mirror_clip"], mirror_clip_y=p["mirror_clip"], mirror_clip_z=p["mirror_clip"], clip_dist=0.0001, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    if op == "join_triangles":
        return o.join_triangles(bm, faces=F, angle_face_threshold=p["angle_face"], angle_shape_threshold=p["angle_shape"], cmp_uvs=p["uvs"], cmp_vcols=False, cmp_sharp=False, cmp_materials=False)
    if op == "beautify_fill": return o.beautify_fill(bm, faces=F, edges=E, method=["AREA", "ANGLE"][p["method"]])
    if op == "reverse_faces": return o.reverse_faces(bm, faces=F, flip_multires=p["flip_multires"])
    if op == "recalc_face_normals": return o.recalc_face_normals(bm, faces=F)
    if op == "triangle_fill": return o.triangle_fill(bm, use_beauty=p["use_beauty"], edges=E, normal=(0, 0, 1))
    if op == "duplicate": return o.duplicate(bm, geom=g)
    if op == "vert_slide":
        n = 0
        for v in V:
            if v.link_edges:
                e = v.link_edges[0]; w = e.other_vert(v); v.co = v.co.lerp(w.co, p["factor"]); n += 1
        return {"slid": n}
    if op == "bevel_vert_profile":
        return o.bevel(bm, geom=V, offset=p["offset"], offset_type="OFFSET", profile_type="SUPERELLIPSE", segments=p["segments"], profile=p["profile"], affect="VERTICES")
    raise ValueError(op)

def do_create(p):
    bm = bmesh.new(); o = bmesh.ops; k = p["kind"]; r = p["res"]; sz = p["size"]
    if k == "cube": res = o.create_cube(bm, size=sz)
    elif k == "grid": res = o.create_grid(bm, x_segments=r, y_segments=r, size=sz)
    elif k == "uvsphere": res = o.create_uvsphere(bm, u_segments=max(r, 3), v_segments=max(r, 2), radius=sz)
    elif k == "icosphere": res = o.create_icosphere(bm, subdivisions=min(r, 4), radius=sz)
    elif k == "cone": res = o.create_cone(bm, cap_ends=True, cap_tris=False, segments=max(r, 3), radius1=sz, radius2=0.0, depth=sz * 2)
    elif k == "circle": res = o.create_circle(bm, cap_ends=True, cap_tris=True, segments=max(r, 3), radius=sz)
    else: res = o.create_monkey(bm)
    return bm, res

def do_bpy(case_args, bm_src):
    p = case_args["p"]; name = p["name"]; s = p["s"]
    me = bpy.data.meshes.new("m"); bm_src.to_mesh(me); bm_src.free()
    ob = bpy.data.objects.new("o", me); bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob; ob.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    sel = case_args["sel"]; b = bmesh.from_edit_mesh(me)
    V, E, F = select(b, sel)
    bpy.ops.mesh.select_mode(type='VERT' if sel in ("vert0", "all", "none") else ('FACE' if "face" in sel else 'EDGE'))
    b = bmesh.from_edit_mesh(me)
    for x in list(b.verts) + list(b.edges) + list(b.faces): x.select_set(False)
    V, E, F = select(b, sel)
    b.select_flush_mode(); bmesh.update_edit_mesh(me)
    m = bpy.ops.mesh; ret = None
    table = {
        "subdivide": lambda: m.subdivide(number_cuts=s, smoothness=0.0 if s < 3 else 0.5),
        "bevel": lambda: m.bevel(offset=0.1 * s, segments=s),
        "inset": lambda: m.inset(thickness=0.1 * s, depth=0.0),
        "dissolve_verts": lambda: m.dissolve_verts(), "dissolve_edges": lambda: m.dissolve_edges(), "dissolve_faces": lambda: m.dissolve_faces(),
        "delete": lambda: m.delete(type=['VERT', 'EDGE', 'FACE'][s - 1]),
        "triangulate": lambda: m.quads_convert_to_tris(quad_method='BEAUTY'),
        "remove_doubles": lambda: m.remove_doubles(threshold=0.1 * s),
        "poke": lambda: m.poke(offset=0.1 * s), "wireframe": lambda: m.wireframe(thickness=0.05 * s),
        "solidify": lambda: m.solidify(thickness=0.1 * s),
        "extrude_region": lambda: m.extrude_region(), "duplicate": lambda: m.duplicate(),
        "split": lambda: m.split(), "normals_make_consistent": lambda: m.normals_make_consistent(inside=(s == 2)),
        "flip_normals": lambda: m.flip_normals(), "quads_convert_to_tris": lambda: m.quads_convert_to_tris(quad_method='SHORTEST_DIAGONAL'),
        "tris_convert_to_quads": lambda: m.tris_convert_to_quads(), "unsubdivide": lambda: m.unsubdivide(iterations=s),
        "edge_split": lambda: m.edge_split(), "fill": lambda: m.fill(), "fill_holes": lambda: m.fill_holes(sides=4 * s),
        "select_all": lambda: m.select_all(action=['SELECT', 'DESELECT', 'INVERT'][s - 1]),
        "mark_sharp": lambda: m.mark_sharp(), "loopcut_analog": lambda: m.subdivide(number_cuts=s),
        "rip_analog": lambda: m.edge_split(), "dissolve_limited": lambda: m.dissolve_limited(angle_limit=0.1 * s),
        "bisect": lambda: m.bisect(plane_co=(0, 0, 0.1 * (s - 1)), plane_no=(0, 0, 1)),
        "spin": lambda: m.spin(steps=4 * s, angle=3.14159265, center=(0, 0, 0), axis=(0, 0, 1)),
        "bridge_edge_loops": lambda: m.bridge_edge_loops(number_cuts=s - 1),
        "convex_hull": lambda: m.convex_hull(), "delete_loose": lambda: m.delete_loose(),
        "face_make_planar": lambda: m.face_make_planar(), "vertices_smooth": lambda: m.vertices_smooth(factor=0.5, repeat=s),
    }
    ret = table[name]()
    bpy.ops.object.mode_set(mode='OBJECT')
    b2 = bmesh.new(); b2.from_mesh(me); st = stats(b2); b2.free()
    st["ret"] = sorted(ret)[0] if ret else "NONE"
    return st

def handler(c):
    a = c["args"]; op = c["op"]
    if op == "create_prim":
        bm, res = do_create(a["p"]); out = stats(bm); out.update(retinfo(res)); bm.free(); return out
    bm = build(a["prim"])
    if op == "bpy_ops": return do_bpy(a, bm)
    pre = stats(bm)
    V, E, F = select(bm, a["sel"])
    out = {"pre_v": pre["v"], "pre_e": pre["e"], "pre_f": pre["f"], "pre_area": pre["area"], "in_v": len(V), "in_e": len(E), "in_f": len(F)}
    try:
        res = do_bmesh(bm, op, a["p"], V, E, F)
        out.update(retinfo(res))
        for tb in (bm.verts, bm.edges, bm.faces): tb.ensure_lookup_table()
        out.update(stats(bm))
    finally:
        bm.free()
    return out

if __name__ == "__main__":
    run(handler, "meshops")
