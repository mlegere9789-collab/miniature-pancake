import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import bpy, bmesh
from mathutils import Vector, Matrix, Quaternion, Euler, Color, noise, geometry, kdtree, bvhtree
from d8common import run, mesh_stats

def V(x): return Vector(x)
def flat(seq): return [round(c, 7) for v in seq for c in v]

def grid_pts(g):
    n, s, o = g["n"], g["step"], g["off"]
    return [Vector((o[0] + i * s, o[1] + j * s, o[2] + k * s)) for i in range(n) for j in range(n) for k in range(n)]

def h_noise(a):
    fn, b, g = a["fn"], a["basis"], a["grid"]
    pts = grid_pts(g); vals = []
    for p in pts:
        if fn == "noise": r = noise.noise(p, noise_basis=b)
        elif fn == "noise_vector": r = list(noise.noise_vector(p, noise_basis=b))
        elif fn == "turbulence": r = noise.turbulence(p, a["octaves"], a["hard"], noise_basis=b, amplitude_scale=a.get("amp", 0.5), frequency_scale=a.get("freq", 2.0))
        elif fn == "turbulence_vector": r = list(noise.turbulence_vector(p, a["octaves"], a["hard"], noise_basis=b))
        elif fn == "fractal": r = noise.fractal(p, a["H"], a["lac"], a["octaves"], noise_basis=b)
        elif fn == "multi_fractal": r = noise.multi_fractal(p, a["H"], a["lac"], a["octaves"], noise_basis=b)
        elif fn == "hetero_terrain": r = noise.hetero_terrain(p, a["H"], a["lac"], a["octaves"], a["offset"], noise_basis=b)
        elif fn == "hybrid_multi_fractal": r = noise.hybrid_multi_fractal(p, a["H"], a["lac"], a["octaves"], a["offset"], a["gain"], noise_basis=b)
        elif fn == "ridged_multi_fractal": r = noise.ridged_multi_fractal(p, a["H"], a["lac"], a["octaves"], a["offset"], a["gain"], noise_basis=b)
        elif fn == "cell": r = noise.cell(p)
        elif fn == "cell_vector": r = list(noise.cell_vector(p))
        elif fn == "voronoi":
            d, pos = noise.voronoi(p, distance_metric=a["metric"], exponent=a["exponent"])
            r = list(d) + [c for q in pos for c in q]
        elif fn == "variable_lacunarity": r = noise.variable_lacunarity(p, a["distortion"], noise_type1=b, noise_type2=a["basis2"])
        elif fn == "seeded_random":
            noise.seed_set(a["seed"]); r = [noise.random(), noise.noise(p, noise_basis=b)]
        else: raise ValueError(fn)
        vals.append(r)
    return {"n": len(vals), "v": vals}

def h_geo(a):
    fn = a["fn"]; g = geometry
    def vv(k): return [V(x) for x in a[k]]
    if fn == "intersect_line_plane":
        r = g.intersect_line_plane(V(a["a"]), V(a["b"]), V(a["co"]), V(a["no"]), a["noflip"])
        return {"hit": r is not None, "p": list(r) if r else None}
    if fn == "intersect_ray_tri":
        t = vv("tri"); r = g.intersect_ray_tri(t[0], t[1], t[2], V(a["ray"]), V(a["orig"]), a["clip"])
        return {"hit": r is not None, "p": list(r) if r else None}
    if fn == "intersect_point_tri":
        t = vv("tri"); r = g.intersect_point_tri(V(a["p"]), *t); return {"hit": r is not None, "p": list(r) if r else None}
    if fn == "closest_point_on_tri":
        t = vv("tri"); return {"p": list(g.closest_point_on_tri(V(a["p"]), *t))}
    if fn == "intersect_line_line":
        r = g.intersect_line_line(*vv("v")); return {"hit": r is not None, "p": [list(x) for x in r] if r else None}
    if fn == "intersect_line_line_2d":
        r = g.intersect_line_line_2d(*[Vector(x) for x in a["v"]]); return {"hit": r is not None, "p": list(r) if r else None}
    if fn == "intersect_sphere_sphere_2d":
        r = g.intersect_sphere_sphere_2d(V(a["pa"]), a["ra"], V(a["pb"]), a["rb"])
        return {"hit": r[0] is not None, "r": [list(x) if x is not None else None for x in r]}
    if fn == "intersect_line_sphere":
        r = g.intersect_line_sphere(V(a["a"]), V(a["b"]), V(a["c"]), a["r"], a["clip"]); return {"r": [list(x) if x is not None else None for x in r]}
    if fn == "area_tri": return {"v": g.area_tri(*vv("v"))}
    if fn == "normal": return {"v": list(g.normal(*vv("v")))}
    if fn == "distance_point_to_plane": return {"v": g.distance_point_to_plane(V(a["p"]), V(a["co"]), V(a["no"]))}
    if fn == "volume_tetrahedron": return {"v": g.volume_tetrahedron(*vv("v"))}
    if fn == "barycentric_transform": return {"v": list(g.barycentric_transform(V(a["p"]), *[V(x) for x in a["a"]], *[V(x) for x in a["b"]]))}
    if fn == "intersect_point_line":
        r = g.intersect_point_line(V(a["p"]), V(a["a"]), V(a["b"])); return {"p": list(r[0]), "t": r[1]}
    if fn == "intersect_plane_plane":
        r = g.intersect_plane_plane(V(a["a_co"]), V(a["a_no"]), V(a["b_co"]), V(a["b_no"])); return {"r": [list(x) for x in r] if r[0] is not None else None}
    if fn == "intersect_point_quad_2d": return {"v": g.intersect_point_quad_2d(Vector(a["p"]), *[Vector(x) for x in a["q"]])}
    if fn == "intersect_tri_tri_2d": return {"v": g.intersect_tri_tri_2d(*[Vector(x) for x in a["a"]], *[Vector(x) for x in a["b"]])}
    if fn == "interpolate_bezier":
        r = g.interpolate_bezier(V(a["k1"]), V(a["h1"]), V(a["h2"]), V(a["k2"]), a["res"]); return {"n": len(r), "pts": flat(r)}
    if fn == "tessellate_polygon":
        r = g.tessellate_polygon([[V(p) for p in poly] for poly in a["polys"]]); return {"n": len(r), "tris": [list(t) for t in r]}
    if fn == "convex_hull_2d":
        r = g.convex_hull_2d([Vector(p) for p in a["pts"]]); return {"idx": list(r)}
    if fn == "box_pack_2d":
        bl = [[0.0, 0.0, b[0], b[1]] for b in a["boxes"]]
        r = g.box_pack_2d(bl); return {"w": r[0], "h": r[1], "boxes": [[round(c, 6) for c in b] for b in bl]}
    if fn == "box_fit_2d": return {"angle": g.box_fit_2d([Vector(p) for p in a["pts"]])}
    if fn == "delaunay_2d_cdt":
        r = g.delaunay_2d_cdt([Vector(p) for p in a["pts"]], a["edges"], a["faces"], a["otype"], a["eps"])
        return {"nv": len(r[0]), "ne": len(r[1]), "nf": len(r[2]), "faces": [list(f) for f in r[2]][:40], "verts": flat(r[0])[:60]}
    if fn == "points_in_planes":
        r = g.points_in_planes([list(p) for p in a["planes"]]); return {"nv": len(r[0]), "nidx": len(r[1]), "pts": flat(r[0])}
    raise ValueError(fn)

def h_kd(a):
    n, s = a["n"], a["spacing"]
    pts = [Vector((i * s, j * s, k * s)) for i in range(n) for j in range(n) for k in range(n)]
    kd = kdtree.KDTree(len(pts))
    for i, p in enumerate(pts): kd.insert(p, i)
    kd.balance()
    q = V(a["q"])
    f = kd.find(q); fn_ = kd.find_n(q, a["k"]); fr = kd.find_range(q, a["rad"])
    return {"find": [list(f[0]), f[1], f[2]], "n": [[x[1], x[2]] for x in fn_], "range": sorted([[x[1], x[2]] for x in fr])}

def make_bm(kind, sc):
    bm = bmesh.new()
    if kind == "grid": bmesh.ops.create_grid(bm, x_segments=4, y_segments=4, size=sc)
    elif kind == "cube": bmesh.ops.create_cube(bm, size=2 * sc)
    elif kind == "uvsphere": bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=sc)
    elif kind == "cone": bmesh.ops.create_cone(bm, segments=12, radius1=sc, radius2=0, depth=2 * sc, cap_ends=True)
    return bm

def h_bvh(a):
    bm = make_bm(a["kind"], a["scale"]); t = bvhtree.BVHTree.FromBMesh(bm)
    r = t.ray_cast(V(a["orig"]), V(a["ray"]))
    nr = t.find_nearest(V(a["near"]), a["dist"])
    t2 = bvhtree.BVHTree.FromBMesh(bm)
    ov = t.overlap(t2)
    out = {"ray": [list(r[0]) if r[0] else None, list(r[1]) if r[1] else None, r[2], r[3]], "near": [list(nr[0]) if nr[0] else None, nr[2], nr[3]], "overlap": len(ov), "nf": len(bm.faces)}
    bm.free(); return out

def h_color(a):
    c = Color(a["rgb"]); r = {"hsv": list(c.hsv), "h": c.h, "s": c.s, "v": c.v}
    yiq = __import__("colorsys").rgb_to_yiq(*a["rgb"])
    r["yiq"] = list(yiq)
    r["lin2srgb"] = list(c.from_scene_linear_to_srgb()) if hasattr(c, "from_scene_linear_to_srgb") else None
    r["srgb2lin"] = list(c.from_srgb_to_scene_linear()) if hasattr(c, "from_srgb_to_scene_linear") else None
    r["lin2gamma"] = list(c.from_scene_linear_to_srgb_gamma()) if hasattr(c, "from_scene_linear_to_srgb_gamma") else None
    return r
def h_color_hsv(a):
    c = Color(); c.hsv = a["hsv"]; return {"rgb": list(c)}
def h_color_yiq(a):
    import colorsys
    return {"rgb": list(colorsys.yiq_to_rgb(*a["yiq"]))}

def h_matrix(a):
    e = Euler(a["eul"], a["order"]); m = Matrix.LocRotScale(V(a["loc"]), e, V(a["scale"]))
    out = {"det": m.determinant(), "m": flat(m)}
    l, q, s = m.decompose(); out["dec"] = [list(l), list(q), list(s)]
    out["to_euler"] = list(m.to_euler(a["order"])); out["to_euler_def"] = list(m.to_euler())
    try: out["inv"] = flat(m.inverted())
    except ValueError: out["inv"] = "singular"
    out["inv_safe"] = flat(m.inverted_safe())
    out["tr"] = flat(m.transposed()); out["norm"] = flat(m.normalized()) if abs(m.determinant()) > 1e-30 else None
    out["to_scale"] = list(m.to_scale()); out["to_quat"] = list(m.to_quaternion()); out["is_neg"] = m.is_negative; out["is_ortho"] = m.is_orthogonal
    out["to3"] = flat(m.to_3x3())
    return out

def h_euler(a):
    e = Euler(a["eul"], a["order"]); q = e.to_quaternion(); m = e.to_matrix()
    e2 = q.to_euler(a["order"]); e3 = m.to_euler(a["order"], e)
    return {"q": list(q), "m": flat(m), "back_q": list(e2), "back_m": list(e3)}

def h_quat(a):
    A = Quaternion(a["a"]); B = Quaternion(a["b"]); t = a["t"]
    out = {"rotdiff": list(A.rotation_difference(B)), "dot": A.dot(B), "mul": list(A @ B)}
    try: out["slerp"] = list(A.slerp(B, t))
    except ValueError: out["slerp"] = "ValueError"
    An = A.normalized(); out["norm"] = list(An); out["inv"] = list(A.inverted()) if A.magnitude > 0 else None
    out["angle"] = A.angle; out["axis"] = list(A.axis); out["conj"] = list(A.conjugated()); out["mat"] = flat(An.to_matrix()) if A.magnitude > 0 else None
    return out

def h_vec(a):
    A, B, N = V(a["a"]), V(a["b"]), V(a["n"]); t = a["t"]
    out = {"dot": A.dot(B), "cross": list(A.cross(B)), "len": A.length, "lerp": list(A.lerp(B, t))}
    for k, f in (("angle", lambda: A.angle(B)), ("angle_def", lambda: A.angle(B, -1.0)), ("project", lambda: list(A.project(B))), ("reflect", lambda: list(A.reflect(N.normalized()))),
                 ("refract", lambda: list(A.refract(N.normalized(), a["eta"]))), ("slerp", lambda: list(A.slerp(B, t))), ("norm", lambda: list(A.normalized())),
                 ("rotdiff", lambda: list(A.rotation_difference(B))), ("orth", lambda: list(A.orthogonal()))):
        try: out[k] = f()
        except Exception as e: out[k] = "ERR:" + type(e).__name__
    return out

def mk_obj(kind, sub):
    if kind == "sphere": bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8)
    elif kind == "cube": bpy.ops.mesh.primitive_cube_add()
    elif kind == "torus": bpy.ops.mesh.primitive_torus_add(major_segments=12, minor_segments=6)
    else: bpy.ops.mesh.primitive_grid_add(x_subdivisions=sub, y_subdivisions=sub)
    return bpy.context.active_object

def h_decimate(a):
    o = mk_obj(a.get("kind", "grid"), a["sub"])
    if a.get("kind", "grid") == "cube" or a["sub"] == 0 and a.get("kind") == "cube": pass
    m = o.modifiers.new("d", "DECIMATE"); m.decimate_type = a["mode"]
    if a["mode"] == "COLLAPSE": m.ratio = a["ratio"]; m.use_collapse_triangulate = a["tri"]
    elif a["mode"] == "UNSUBDIV": m.iterations = a["iterations"]
    else: m.angle_limit = a["angle"]
    s = mesh_stats(o); s["face_count_prop"] = m.face_count
    return s

def h_curve(a):
    cu = bpy.data.curves.new("c", "CURVE"); cu.dimensions = "3D"; cu.resolution_u = a["res"]
    cu.bevel_depth = a["bevel"]; cu.extrude = a["extrude"]; cu.bevel_resolution = a["bres"]; cu.fill_mode = "HALF" if a["fill"] == "BOTH" else a["fill"]
    if "twist" in a: cu.twist_mode = a["twist"]
    sp = cu.splines.new(a["ctype"]); n = a["npts"]
    pts = [(i * 1.0, math.sin(i * 0.9), 0.2 * i) for i in range(n)]
    if a["ctype"] == "BEZIER":
        sp.bezier_points.add(n - 1)
        for p, c in zip(sp.bezier_points, pts):
            p.co = c; p.handle_left_type = p.handle_right_type = "AUTO"
    else:
        sp.points.add(n - 1)
        for p, c in zip(sp.points, pts): p.co = (c[0], c[1], c[2], 1.0)
        if a["ctype"] == "NURBS":
            sp.order_u = min(a.get("order", 4), n)
            sp.use_endpoint_u = True
    sp.use_cyclic_u = a["cyclic"]
    o = bpy.data.objects.new("c", cu); bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    s = mesh_stats(o); s["resolved_order"] = sp.order_u if a["ctype"] == "NURBS" else 0
    return s

def h_curve2d(a):
    cu = bpy.data.curves.new("c", "CURVE"); cu.dimensions = a["dim"]; cu.resolution_u = a["res"]; cu.fill_mode = a["fill"] if a["dim"] == "2D" else {"NONE": "FULL", "BOTH": "HALF"}.get(a["fill"], a["fill"]); cu.extrude = a["ext"]
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(3)
    for p, c in zip(sp.bezier_points, [(0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0)]):
        p.co = c; p.handle_left_type = p.handle_right_type = "AUTO"
    sp.use_cyclic_u = True
    o = bpy.data.objects.new("c", cu); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.objects.active = o
    return mesh_stats(o)

H = {"noise": h_noise, "geo": h_geo, "kd": h_kd, "bvh": h_bvh, "color": h_color, "color_hsv": h_color_hsv, "color_yiq": h_color_yiq, "matrix": h_matrix,
     "euler": h_euler, "quat": h_quat, "vec": h_vec, "decimate": h_decimate, "curve": h_curve, "curve2d": h_curve2d}

def handler(c): return H[c["op"]](c["args"])

if __name__ == "__main__":
    run(handler, "algos")
