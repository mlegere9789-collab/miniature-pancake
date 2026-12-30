"""Deterministic generator for the meshops case family (closed-form parameter sweeps)."""
import json, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
from d8common import write_cases

SC = [1.0, 1.0, 1.0, 2.5, 1e-3, 1e-6, 1e3, 1e6, -1.0, 0.0]
def P(t, s=1.0, **k): d = {"t": t, "s": s}; d.update(k); return d
PRIMS = [
    P("cube"), P("cube", 1e3), P("cube", 1e-3), P("cube", 1e6), P("cube", -1.0),
    P("grid", xs=2, ys=2), P("grid", 1.0, xs=4, ys=4), P("grid", 1e3, xs=8, ys=3), P("grid", 1e-6, xs=3, ys=3), P("grid", 1.0, xs=1, ys=1),
    P("uvsphere", us=8, vs=4), P("uvsphere", 1.0, us=16, vs=8), P("uvsphere", 1e3, us=5, vs=3), P("uvsphere", 0.0, us=6, vs=4),
    P("icosphere", sub=1), P("icosphere", 1.0, sub=2), P("icosphere", 1e-3, sub=1),
    P("cone", segs=6), P("cone", 1.0, segs=3), P("cone", 1.0, segs=32), P("cylinder", segs=8), P("cylinder", 1.0, segs=4),
    P("circle", segs=8), P("circle", 1.0, segs=3), P("circle_ngon", segs=12),
    P("monkey"), P("tri"), P("quad"), P("ngon", segs=7), P("tangent_quads"),
    P("doubles", eps=0.0), P("doubles", eps=1e-6), P("doubles", eps=1e-3), P("doubles", 1e3, eps=1e-3),
    P("rings", segs=8, h=1.0), P("rings", segs=5, h=2.0), P("rings", 1e3, segs=12, h=0.5), P("rings", segs=4, h=0.0),
    P("empty"),
]
SELS = ["all", "none", "face0", "facemid", "edge0", "edgering", "vert0", "loop0"]
BASE = [p for p in PRIMS if p["t"] not in ("rings", "empty")]
RINGS = [p for p in PRIMS if p["t"] == "rings"]
TRIS = [p for p in PRIMS if p["t"] in ("tri", "quad", "ngon", "circle_ngon", "cube", "grid", "monkey", "icosphere", "uvsphere", "cone")]

def sweep(**kw):
    import itertools
    keys = list(kw); out = []
    for vals in itertools.product(*[kw[k] for k in keys]): out.append(dict(zip(keys, vals)))
    return out

OPS = {}  # op -> (params, n, prims)
OPS["bevel"] = (sweep(affect=["EDGES", "VERTICES"], offset_type=[0, 1, 2, 3, 4], segments=[1, 2, 5], profile=[0.5, 0.2, 1.0], offset=[0.1, 0.25, 0.0, -0.1, 5.0, 1e-6]), 140, BASE)
OPS["subdivide_edges"] = (sweep(cuts=[0, 1, 2, 3, 6], smooth=[0.0, 0.5, 1.0], grid=[False, True], fractal=[0.0, 0.3], falloff=[0, 1]), 90, BASE)
OPS["bisect_plane"] = (sweep(no=[[0, 0, 1], [1, 0, 0], [1, 1, 1], [0, 0, 0], [0, 0, -1]], co=[[0, 0, 0], [0, 0, 0.5], [0, 0, 1.0], [0, 0, 100.0], [0.3, 0.2, -0.4]], dist=[0.0, 1e-4, 0.1], clear=[0, 1, 2]), 90, BASE)
OPS["extrude_face_region"] = (sweep(move=[[0, 0, 0], [0, 0, 1], [0.5, 0, -2]], dup=[False, True]), 50, BASE)
OPS["extrude_edge_only"] = (sweep(move=[[0, 0, 0], [0, 0, 1], [0.3, 0.3, 0.3]]), 40, BASE)
OPS["extrude_vert_indiv"] = (sweep(move=[[0, 0, 0], [0, 0, 1]]), 30, BASE)
OPS["extrude_discrete_faces"] = (sweep(move=[[0, 0, 0], [0, 0, 1]]), 30, BASE)
OPS["inset_individual"] = (sweep(thickness=[0.0, 0.05, 0.2, 0.5, 2.0, -0.1, 1e-6], depth=[0.0, 0.1, -0.2], even=[False, True], use_interpolate=[True]), 70, BASE)
OPS["inset_region"] = (sweep(thickness=[0.0, 0.05, 0.2, 0.5, 2.0, -0.1], depth=[0.0, 0.1, -0.2], boundary=[False, True], even=[False, True], outset=[False, True]), 90, BASE)
OPS["triangulate"] = (sweep(quad_method=[0, 1, 2, 3, 4], ngon_method=[0, 1]), 50, TRIS)
OPS["dissolve_verts"] = (sweep(face_split=[False, True], boundary_tear=[False, True]), 45, BASE)
OPS["dissolve_edges"] = (sweep(use_verts=[False, True], face_split=[False, True]), 45, BASE)
OPS["dissolve_faces"] = (sweep(use_verts=[False, True]), 40, BASE)
OPS["dissolve_limit"] = (sweep(angle=[0.0, 0.0175, 0.3, 0.7854, 1.5708, 3.1416], boundaries=[False, True], delimit=[0, 1]), 70, BASE)
OPS["remove_doubles"] = (sweep(dist=[0.0, 1e-6, 1e-4, 1e-3, 0.01, 0.1, 0.6, 5.0, -1.0, 1e6]), 100, BASE)
OPS["bridge_loops"] = (sweep(pairs=[False, True], cyclic=[False, True], merge=[False, True], factor=[0.0, 0.5, 1.0], twist=[0, 1, 3]), 60, RINGS)
OPS["grid_fill"] = (sweep(smooth=[False, True], simple=[False, True]), 30, RINGS + [P("circle", segs=8), P("circle", segs=12), P("grid", xs=4, ys=4)])
OPS["holes_fill"] = (sweep(sides=[0, 3, 4, 8, 100]), 40, RINGS + [P("circle", segs=6), P("grid", xs=3, ys=3), P("cube")])
OPS["contextual_create"] = (sweep(m=[0]), 30, BASE + RINGS)
OPS["edgenet_fill"] = (sweep(m=[0, 1]), 20, RINGS + [P("circle", segs=6), P("grid", xs=3, ys=3)])
OPS["poke"] = (sweep(offset=[0.0, 0.1, -0.3, 2.0], center_mode=["MEAN", "MEAN_WEIGHTED", "BOUNDS"], relative=[False, True]), 60, BASE)
OPS["wireframe"] = (sweep(thickness=[0.01, 0.1, 0.5, 0.0, 1e-4], offset=[0.0, 0.5, -1.0], replace=[True, False], boundary=[False, True], even=[False, True], crease=[False, True], relative=[False, True]), 90, BASE)
OPS["spin"] = (sweep(angle=[6.283185307, 3.14159265, 1.0, 0.0, -2.0], steps=[1, 4, 12], axis=[[0, 0, 1], [1, 0, 0], [0, 1, 0]], merge=[False, True], dup=[False, True], dvec=[[0, 0, 0], [0, 0, 0.5]]), 90, RINGS + [P("circle", segs=6), P("quad"), P("tri"), P("grid", xs=2, ys=2), P("cube")])
OPS["solidify"] = (sweep(thickness=[0.0, 0.1, -0.1, 1.0, 1e-5, 1e3]), 40, BASE)
OPS["rotate"] = (sweep(angle=[0.0, 0.5236, 1.5708, 3.14159265, -2.0, 6.2831853], axis=["X", "Y", "Z"], cent=[[0, 0, 0], [1, 1, 1]]), 55, BASE)
OPS["scale"] = (sweep(vec=[[1, 1, 1], [2, 2, 2], [0, 1, 1], [-1, 1, 1], [1e3, 1, 1], [1e-6, 1e-6, 1e-6], [0.5, 2, 3]]), 55, BASE)
OPS["translate"] = (sweep(vec=[[0, 0, 0], [1, 2, 3], [-1e6, 0, 0], [1e-7, 0, 0], [1e3, -1e3, 1e3]]), 40, BASE)
OPS["mirror"] = (sweep(axis=[0, 1, 2], merge=[0.0, 1e-4, 0.1, 1.0], offset=[0.0, 0.5]), 55, BASE)
OPS["delete"] = (sweep(context=["VERTS", "EDGES", "FACES_ONLY", "EDGES_FACES", "FACES", "FACES_KEEP_BOUNDARY"]), 80, BASE)
OPS["split_edges"] = (sweep(use_verts=[False, True]), 40, BASE)
OPS["connect_verts"] = (sweep(check_degenerate=[False, True]), 40, BASE)
OPS["connect_vert_pair"] = (sweep(m=[0]), 20, BASE)
OPS["dissolve_degenerate"] = (sweep(dist=[0.0, 1e-6, 1e-3, 0.1, 0.9, 5.0]), 45, BASE)
OPS["unsubdivide"] = (sweep(iterations=[0, 1, 2, 3]), 40, [p for p in BASE if p["t"] in ("grid", "uvsphere", "cube", "icosphere", "circle", "cone")])
OPS["convex_hull"] = (sweep(use_existing_faces=[False, True]), 40, BASE)
OPS["subdivide_edgering"] = (sweep(cuts=[1, 2, 4], smooth=[0.0, 1.0], interp_mode=[0, 1, 2], shape=[0, 1, 2]), 40, BASE + RINGS)
OPS["rotate_edges"] = (sweep(ccw=[False, True]), 25, BASE)
OPS["smooth_vert"] = (sweep(factor=[0.0, 0.5, 1.0, -1.0, 2.0], mirror_clip=[False, True]), 40, BASE)
OPS["join_triangles"] = (sweep(angle_face=[0.0, 0.5, 3.14159], angle_shape=[0.0, 0.5, 3.14159], uvs=[False, True]), 40, [p for p in BASE if p["t"] in ("icosphere", "uvsphere", "grid", "cone", "monkey", "cube")])
OPS["beautify_fill"] = (sweep(method=[0, 1]), 20, BASE)
OPS["reverse_faces"] = (sweep(flip_multires=[False, True]), 20, BASE)
OPS["recalc_face_normals"] = (sweep(m=[0]), 20, BASE)
OPS["triangle_fill"] = (sweep(use_beauty=[False, True]), 25, RINGS + [P("circle", segs=8), P("grid", xs=3, ys=3)])
OPS["duplicate"] = (sweep(m=[0]), 25, BASE)
OPS["create_prim"] = (sweep(kind=["cube", "grid", "uvsphere", "icosphere", "cone", "circle", "monkey"], res=[1, 2, 3, 5, 9, 17], size=[1.0, 1e-3, 1e3, 1e6, 0.0]), 80, [P("empty")])
OPS["vert_slide"] = (sweep(factor=[-1.0, 0.0, 0.3, 1.0, 2.0]), 25, BASE)
OPS["bevel_vert_profile"] = (sweep(segments=[1, 3, 8, 16], profile=[0.0, 0.5, 1.0], offset=[0.1, 0.4]), 30, [p for p in BASE if p["t"] in ("cube", "grid", "cone", "cylinder")])
# bpy.ops.mesh (edit-mode, headless)
BPY = ["subdivide", "bevel", "inset", "dissolve_verts", "dissolve_edges", "dissolve_faces", "delete", "triangulate", "remove_doubles", "poke", "wireframe", "solidify", "extrude_region", "duplicate", "split", "normals_make_consistent", "flip_normals", "quads_convert_to_tris", "tris_convert_to_quads", "unsubdivide", "edge_split", "fill", "fill_holes", "select_all", "mark_sharp", "loopcut_analog", "rip_analog", "dissolve_limited", "bisect", "spin", "bridge_edge_loops", "convex_hull", "delete_loose", "face_make_planar", "vertices_smooth"]
OPS["bpy_ops"] = (sweep(name=BPY, s=[1, 2, 3]), 105, [p for p in BASE if p["t"] in ("cube", "grid", "uvsphere", "icosphere", "cylinder", "cone")] + RINGS[:2])

def main():
    cases = []; n = 0
    for op, (params, count, prims) in OPS.items():
        combos = [(p, s) for p in prims for s in SELS]
        for k in range(count):
            pa = params[(k * 7) % len(params)] if len(params) > 1 else params[0]
            if len(params) > 1 and k < len(params): pa = params[k] if k % 2 == 0 else pa
            pr, sel = combos[(k * 13 + 3) % len(combos)]
            n += 1
            cases.append({"id": "BLENDER-MESH-%04d" % n, "family": "meshops", "op": op,
                          "args": {"prim": pr, "sel": sel, "p": pa}})
    here = os.path.dirname(os.path.abspath(__file__))
    print(write_cases(os.path.join(here, "cases_meshops.jsonl"), cases))
main()
