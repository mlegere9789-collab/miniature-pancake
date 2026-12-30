"""Deterministic generator of modifier cases (own words). Writes cases_modifiers.jsonl next to this file."""
import os, sys, itertools
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
from d8common import write_cases

cases = []
def add(op, args):
    cases.append({"id": "BLENDER-MODI-%04d" % (len(cases) + 1), "family": "modifiers", "op": op, "args": args})

CUBE = ["cube", 2.0]
SPH = ["sphere", 1.0, 8, 4]
SPH2 = ["sphere", 1.0, 16, 8]
CYL = ["cylinder", 1.0, 2.0, 8]
GRID = ["grid", 2.0, 4, 4]
CONE = ["cone", 1.0, 2.0, 8]
TOR = ["torus", 1.0, 0.25, 8, 6]
PRIMS = [CUBE, SPH, CYL, GRID, CONE, TOR]
def scaled(p, s):
    q = list(p)
    if p[0] in ("cube", "grid"): q[1] = p[1] * s
    elif p[0] == "sphere": q[1] = p[1] * s
    elif p[0] in ("cylinder", "cone"): q[1] = p[1] * s; q[2] = p[2] * s
    elif p[0] == "torus": q[1] = p[1] * s; q[2] = p[2] * s
    return q

def M(prim, mods, **kw):
    a = {"prim": prim, "mods": mods}; a.update(kw); add("eval", a)

# census of property sets per modifier type
TYPES = ["SUBSURF","MIRROR","ARRAY","BEVEL","SOLIDIFY","BOOLEAN","DECIMATE","REMESH","WELD","DISPLACE","SCREW",
 "TRIANGULATE","WIREFRAME","EDGE_SPLIT","SMOOTH","SIMPLE_DEFORM","BUILD","MASK","CAST","LATTICE","CURVE","SHRINKWRAP",
 "SKIN","WEIGHTED_NORMAL","CORRECTIVE_SMOOTH","LAPLACIANSMOOTH","VERTEX_WEIGHT_EDIT","VERTEX_WEIGHT_MIX",
 "VERTEX_WEIGHT_PROXIMITY","EXPLODE","OCEAN","MULTIRES","NORMAL_EDIT","DATA_TRANSFER","UV_PROJECT","UV_WARP","WAVE",
 "MESH_CACHE","MESH_SEQUENCE_CACHE","HOOK","ARMATURE","MESH_DEFORM","SURFACE_DEFORM","LAPLACIANDEFORM","DYNAMIC_PAINT",
 "PARTICLE_SYSTEM","PARTICLE_INSTANCE","CLOTH","COLLISION","SOFT_BODY","FLUID","OCEAN","MESH_TO_VOLUME","VOLUME_DISPLACE",
 "VOLUME_TO_MESH","NODES","SUBSURF"]
seen = []
for t in TYPES:
    if t not in seen: seen.append(t)
for t in seen:
    add("census", {"type": t})

# Subsurf
for p in PRIMS:
    for st in ("CATMULL_CLARK", "SIMPLE"):
        for lv in (0, 1, 2, 3):
            M(p, [["SUBSURF", {"subdivision_type": st, "levels": lv, "render_levels": lv}]])
for p in (CUBE, SPH, TOR):
    for lv in (1, 2):
        for kw in ({"use_limit_surface": False}, {"use_creases": False}, {"use_custom_normals": True},
                   {"quality": 1}, {"quality": 6}, {"uv_smooth": "NONE"}, {"boundary_smooth": "PRESERVE_CORNERS"}):
            M(p, [["SUBSURF", dict({"levels": lv}, **kw)]])
for s in (1e-3, 1e3, 1e6):
    for lv in (1, 2): M(scaled(CUBE, s), [["SUBSURF", {"levels": lv}]])

# Mirror
for p in (CUBE, SPH, CYL, CONE, GRID):
    for ax in ([True,False,False],[False,True,False],[False,False,True],[True,True,False],[True,True,True]):
        for mg in (False, True):
            M(p, [["MIRROR", {"use_axis": ax, "use_mirror_merge": mg, "merge_threshold": 0.001}]])
for p in (CUBE, SPH):
    for ax in ([True,False,False],[True,True,True]):
        for kw in ({"use_clip": True}, {"use_bisect_axis": [True,False,False]}, {"use_bisect_flip_axis": [True,False,False], "use_bisect_axis": [True,False,False]},
                   {"use_mirror_vertex_groups": False}, {"use_mirror_u": True}, {"mirror_offset_u": 0.5, "use_mirror_u": True}):
            M(p, [["MIRROR", dict({"use_axis": ax}, **kw)]])
for mt in (0.0, 1e-9, 0.5, 5.0, -1.0):
    M(CUBE, [["MIRROR", {"use_mirror_merge": True, "merge_threshold": mt}]])
M(CUBE, [["MIRROR", {"mirror_object": "@aux"}]], aux={"kind":"empty","loc":[2,0,0]})
M(CUBE, [["MIRROR", {"mirror_object": "@aux"}]], aux={"kind":"empty","loc":[0,0,0],"rot":[0,0,0.7]})

# Array
for p in (CUBE, SPH, GRID, CYL):
    for cnt in (0, 1, 2, 3, 5, 10, -1):
        for rel in ([1,0,0],[1.1,0,0],[0.5,0.5,0],[0,0,0],[-1,0,0]):
            M(p, [["ARRAY", {"count": cnt, "use_relative_offset": True, "relative_offset_displace": rel, "use_merge_vertices": False}]])
for cnt in (2, 4):
    for const in ([0.5,0,0],[2,0,0],[0,0,0],[-3,1,2]):
        M(CUBE, [["ARRAY", {"count": cnt, "use_relative_offset": False, "use_constant_offset": True, "constant_offset_displace": const}]])
        M(CUBE, [["ARRAY", {"count": cnt, "use_relative_offset": True, "use_constant_offset": True, "constant_offset_displace": const, "use_merge_vertices": True}]])
for mt in (0.0, 0.001, 0.1, 1.0):
    for cap in (False, True):
        M(CUBE, [["ARRAY", {"count": 3, "relative_offset_displace": [1,0,0], "use_merge_vertices": True, "merge_threshold": mt, "use_merge_vertices_cap": cap}]])
for ln in (0.0, 1.0, 5.0, 7.3, 1e3, -2.0):
    M(CUBE, [["ARRAY", {"fit_type": "FIT_LENGTH", "fit_length": ln}]])
for p in (SPH, CYL):
    M(p, [["ARRAY", {"fit_type": "FIT_LENGTH", "fit_length": 9.0}]])
for ln in (3.0, 10.0):
    for ct in (False, True):
        M(CUBE, [["ARRAY", {"fit_type": "FIT_CURVE", "curve": "@aux"}]], aux={"kind":"curve","length":ln})
M(CUBE, [["ARRAY", {"count": 3, "use_object_offset": True, "offset_object": "@aux", "use_relative_offset": False}]], aux={"kind":"empty","loc":[2.5,0,0]})
M(CUBE, [["ARRAY", {"count": 4, "use_object_offset": True, "offset_object": "@aux", "use_relative_offset": False}]], aux={"kind":"empty","loc":[2.5,0,0],"rot":[0,0,0.5]})
M(CUBE, [["ARRAY", {"count": 3, "start_cap": "@aux", "end_cap": "@aux"}]], aux={"kind":"sphere","size":0.5,"loc":[0,0,5]})
M(CUBE, [["ARRAY", {"count": 3, "offset_u": 0.25, "offset_v": 0.5}]])
for s in (1e-3, 1e3, 1e6):
    M(scaled(CUBE, s), [["ARRAY", {"count": 3, "use_merge_vertices": True, "merge_threshold": 0.001}]])

# Bevel
for p in (CUBE, CYL, CONE, TOR, GRID):
    for w in (0.0, 0.05, 0.2, 0.5, 1.5, -0.1):
        for seg in (1, 2, 4):
            M(p, [["BEVEL", {"width": w, "segments": seg}]])
for p in (CUBE, CYL, CONE):
    for aff in ("VERTICES", "EDGES"):
        for lm in ("NONE", "ANGLE", "WEIGHT", "VGROUP"):
            for ang in (0.5236, 1.2):
                if lm != "ANGLE" and ang == 1.2: continue
                M(p, [["BEVEL", {"affect": aff, "limit_method": lm, "angle_limit": ang, "width": 0.1, "segments": 2}]], vg=0.5)
for pr in (0.0, 0.25, 0.5, 0.9, 1.0, -0.5):
    M(CUBE, [["BEVEL", {"profile": pr, "segments": 4, "width": 0.2}]])
for ot in ("OFFSET", "WIDTH", "DEPTH", "PERCENT", "ABSOLUTE"):
    for w in (0.1, 0.4):
        M(CUBE, [["BEVEL", {"offset_type": ot, "width": w if ot != "PERCENT" else w * 100, "segments": 2}]])
for kw in ({"miter_outer": "MITER_ARC"}, {"miter_inner": "MITER_ARC"}, {"use_clamp_overlap": False, "width": 2.0}, {"loop_slide": False},
           {"harden_normals": True}, {"mark_seam": True}, {"mark_sharp": True}, {"profile_type": "CUSTOM"}, {"vmesh_method": "CUTOFF"}, {"face_strength_mode": "FSTR_ALL"},
           {"spread": 0.3, "miter_outer": "MITER_PATCH"}, {"width_pct": 20.0, "offset_type": "PERCENT"}, {"material": 0}, {"segments": 100}, {"segments": 0}, {"segments": -1}):
    M(CUBE, [["BEVEL", dict({"width": 0.2, "segments": 3}, **kw)]])
for s in (1e-3, 1e3, 1e6):
    M(scaled(CUBE, s), [["BEVEL", {"width": 0.1 * s, "segments": 2}]])

# Solidify
for p in (CUBE, GRID, SPH, CYL, CONE, TOR):
    for mode in ("EXTRUDE", "NON_MANIFOLD"):
        for th in (0.0, 0.1, 0.5, -0.3, 5.0):
            for off in (-1.0, 0.0, 1.0):
                if p[0] not in ("grid", "cube") and off == 0.0 and th != 0.1: continue
                M(p, [["SOLIDIFY", {"solidify_mode": mode, "thickness": th, "offset": off}]])
for p in (GRID, CYL, CUBE):
    for rim in (True, False):
        for fill in (True, False):
            M(p, [["SOLIDIFY", {"thickness": 0.2, "use_rim": rim, "use_rim_only": not fill and rim}]])
for nm in ("EVEN", "FIXED", "CONSTRAINTS"):
    for p in (CUBE, GRID):
        M(p, [["SOLIDIFY", {"solidify_mode": "NON_MANIFOLD", "nonmanifold_thickness_mode": nm, "thickness": 0.2}]])
for bm in ("NONE", "ROUND", "FLAT"):
    M(GRID, [["SOLIDIFY", {"solidify_mode": "NON_MANIFOLD", "nonmanifold_boundary_mode": bm, "thickness": 0.2}]])
for kw in ({"use_even_offset": True}, {"use_flip_normals": True}, {"use_quality_normals": True}, {"thickness_clamp": 0.0}, {"thickness_clamp": 2.0, "use_thickness_angle_clamp": True},
           {"edge_crease_inner": 0.5, "edge_crease_outer": 0.5, "edge_crease_rim": 0.5}, {"material_offset": 1, "material_offset_rim": 2}, {"nonmanifold_merge_threshold": 0.5}):
    M(CUBE, [["SOLIDIFY", dict({"thickness": 0.2}, **kw)]])
for s in (1e-3, 1e3, 1e6):
    M(scaled(GRID, s), [["SOLIDIFY", {"thickness": 0.1 * s}]])
    M(scaled(CUBE, s), [["SOLIDIFY", {"thickness": 0.1 * s, "solidify_mode": "NON_MANIFOLD"}]])

# Boolean
sit = {"overlap": [0.5,0.5,0.5], "tangent": [2.0,0,0], "coincident": [0,0,0], "disjoint": [5,0,0], "contained": [0,0,0], "edgetouch": [2,2,0], "cornertouch": [2,2,2], "shifted_flush": [0,0,1.0]}
for op in ("INTERSECT", "UNION", "DIFFERENCE"):
    for solver in ("EXACT", "MANIFOLD", "FLOAT"):
        for nm, loc in sit.items():
            size = 0.5 if nm == "contained" else 2.0
            for p in (CUBE,) if nm not in ("overlap","tangent","coincident","disjoint") else (CUBE, SPH, CYL):
                M(p, [["BOOLEAN", {"operation": op, "solver": solver, "object": "@aux"}]], aux={"kind":"cube","size":size,"loc":loc})
for op in ("INTERSECT", "UNION", "DIFFERENCE"):
    for kw in ({"use_self": True}, {"use_hole_tolerant": True}, {"double_threshold": 0.1}, {"double_threshold": 0.0}, {"double_threshold": 1e-9}):
        M(CUBE, [["BOOLEAN", dict({"operation": op, "solver": "EXACT", "object": "@aux"}, **kw)]], aux={"kind":"sphere","size":1.3,"loc":[0.5,0.5,0.5]})
    M(CUBE, [["BOOLEAN", {"operation": op, "operand_type": "COLLECTION", "solver": "EXACT"}]], aux={"kind":"collection","size":1.0})
    M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":0.0,"loc":[0,0,0]})
    M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":-2.0,"loc":[0.5,0,0]})
    M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"plane","size":3.0,"loc":[0,0,0]})
    M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT"}]])
    M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":2e3,"loc":[0,0,0]})
    M(scaled(CUBE,1e3), [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":2e3,"loc":[5e2,5e2,5e2]})
    M(scaled(CUBE,1e-3), [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":2e-3,"loc":[5e-4,5e-4,5e-4]})
    for rot in (0.1, 0.7854, 1.5708):
        M(CUBE, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cube","size":2.0,"loc":[0,0,0],"rot":[0,0,rot]})
    M(TOR, [["BOOLEAN", {"operation": op, "solver": "EXACT", "object": "@aux"}]], aux={"kind":"cylinder","size":0.4,"loc":[1,0,0]})

# Decimate
for p in (SPH2, TOR, CYL, GRID, CUBE, CONE):
    for r in (1.0, 0.75, 0.5, 0.25, 0.1, 0.0, -0.5, 2.0):
        M(p, [["DECIMATE", {"decimate_type": "COLLAPSE", "ratio": r}]])
    for it in (0, 1, 2, 3, -1):
        M(p, [["DECIMATE", {"decimate_type": "UNSUBDIV", "iterations": it}]])
    for ang in (0.0, 0.0873, 0.5236, 1.5708, 3.1416):
        M(p, [["DECIMATE", {"decimate_type": "DISSOLVE", "angle_limit": ang}]])
for kw in ({"use_collapse_triangulate": True}, {"use_symmetry": True, "symmetry_axis": "Y"}, {"use_dissolve_boundaries": True, "decimate_type": "DISSOLVE", "angle_limit": 0.3},
           {"delimit": ["MATERIAL","SEAM"], "decimate_type": "DISSOLVE", "angle_limit": 0.3}, {"vertex_group_factor": 2.0}, {"ratio": 0.5, "use_symmetry": True}):
    M(SPH2, [["DECIMATE", dict({"decimate_type": "COLLAPSE", "ratio": 0.5}, **kw)]])
for s in (1e-3, 1e3, 1e6): M(scaled(SPH2, s), [["DECIMATE", {"ratio": 0.5}]])

# Remesh
for p in (CUBE, SPH, TOR):
    for vs in (0.5, 0.25, 0.1, 0.0, -0.1, 3.0):
        M(p, [["REMESH", {"mode": "VOXEL", "voxel_size": vs}]])
    for sm in (False, True):
        M(p, [["REMESH", {"mode": "VOXEL", "voxel_size": 0.2, "adaptivity": 0.5}]])
    for oct_ in (0, 1, 2, 4, 6, 8):
        for sm in (False, True):
            M(p, [["REMESH", {"mode": "BLOCKS", "octree_depth": oct_, "use_smooth_shade": sm, "scale": 0.9}]])
    for oct_ in (2, 4):
        for sh in (0.0, 1.0, 2.0):
            M(p, [["REMESH", {"mode": "SMOOTH", "octree_depth": oct_, "sharpness": sh}]])
        for sc in (0.1, 0.5, 0.99, 1.0):
            M(p, [["REMESH", {"mode": "SHARP", "octree_depth": oct_, "scale": sc}]])
M(CUBE, [["REMESH", {"mode": "VOXEL", "voxel_size": 0.2, "use_remove_disconnected": False}]])
for s in (1e-3, 1e3, 1e6): M(scaled(CUBE, s), [["REMESH", {"mode": "VOXEL", "voxel_size": 0.2 * s}]])
for s in (1e-3, 1e3, 1e6): M(scaled(CUBE, s), [["REMESH", {"mode": "BLOCKS", "octree_depth": 3}]])
M(CUBE, [["REMESH", {"mode": "VOXEL", "voxel_size": 1e-6}]])

# Weld
for p in (CUBE, SPH, CYL, GRID):
    for mode in ("ALL", "CONNECTED"):
        for d in (0.0, 1e-6, 0.001, 0.5, 1.0, 2.0, 10.0, -1.0):
            M(p, [["WELD", {"mode": mode, "merge_threshold": d}]])
M(CUBE, [["ARRAY", {"count": 3, "relative_offset_displace": [1,0,0]}], ["WELD", {"merge_threshold": 0.001}]])
M(CUBE, [["WELD", {"merge_threshold": 0.5, "loose_edges": True}]])
M(SPH, [["WELD", {"merge_threshold": 0.3, "vertex_group": ""}]], vg=0.5)
for s in (1e-3, 1e3, 1e6): M(scaled(SPH, s), [["WELD", {"merge_threshold": 0.3 * s}]])

# Displace
for p in (GRID, CUBE, SPH):
    for st in (0.0, 0.5, 1.0, -1.0, 100.0):
        for mid in (0.0, 0.5, 1.0):
            for d in ("NORMAL", "X", "Y", "Z", "RGB_TO_XYZ"):
                if d != "NORMAL" and (mid != 0.5 or st not in (1.0, -1.0)): continue
                M(p, [["DISPLACE", {"strength": st, "mid_level": mid, "direction": d}]])
for sp in ("LOCAL", "GLOBAL"):
    M(CUBE, [["DISPLACE", {"strength": 1.0, "direction": "X", "space": sp}]], rot=[0, 0.5, 0.5])
M(GRID, [["DISPLACE", {"strength": 1.0, "texture_coords": "OBJECT", "texture_coords_object": "@aux", "mid_level": 0.2}]], aux={"kind":"empty","loc":[1,0,0]})
for s in (1e-3, 1e3, 1e6): M(scaled(GRID, s), [["DISPLACE", {"strength": s, "mid_level": 0.0}]])

# Screw
for p in (["profile_line", 1.0, 2.0], ["profile_line", 0.0, 1.0], ["profile_line", 2.0, 0.0]):
    for ang in (6.2832, 3.1416, 1.5708, 0.0, -6.2832, 12.566, 100.0):
        for steps in (1, 3, 8, 16, 0):
            for ax in ("Z",):
                M(p, [["SCREW", {"angle": ang, "steps": steps, "render_steps": steps, "axis": ax}]])
for p in (["profile_line", 1.0, 2.0],):
    for sc in (0.0, 1.0, -2.0, 5.0):
        M(p, [["SCREW", {"screw_offset": sc, "iterations": 2, "angle": 6.2832, "steps": 8}]])
    for it in (0, 1, 3, -1):
        M(p, [["SCREW", {"iterations": it, "steps": 6}]])
    for ax in ("X", "Y", "Z"):
        M(p, [["SCREW", {"axis": ax, "steps": 6}]])
    for kw in ({"use_merge_vertices": True, "merge_threshold": 0.01}, {"use_normal_flip": True}, {"use_normal_calculate": True}, {"use_object_screw_offset": True}, {"use_stretch_u": True, "use_stretch_v": True},
              {"use_smooth_shade": False}, {"angle": 3.1416, "use_merge_vertices": True}, {"object": "@aux"}):
        M(p, [["SCREW", dict({"steps": 6}, **kw)]], aux={"kind":"empty","loc":[0.5,0,0]})
M(CUBE, [["SCREW", {"steps": 4}]]); M(CYL, [["SCREW", {"steps": 4}]])

# Triangulate
for p in PRIMS + [SPH2]:
    for qm in ("BEAUTY", "FIXED", "FIXED_ALTERNATE", "SHORTEST_DIAGONAL", "LONGEST_DIAGONAL"):
        for nm in ("BEAUTY", "CLIP"):
            M(p, [["TRIANGULATE", {"quad_method": qm, "ngon_method": nm}]])
    for mv in (3, 4, 5, 8, 100, 0):
        M(p, [["TRIANGULATE", {"min_vertices": mv}]])
    M(p, [["TRIANGULATE", {"keep_custom_normals": True}]])

# Wireframe
for p in (CUBE, SPH, CYL, GRID, CONE, TOR):
    for th in (0.0, 0.02, 0.1, 0.5, -0.1, 3.0):
        M(p, [["WIREFRAME", {"thickness": th}]])
    for kw in ({"use_even_offset": False}, {"use_relative_offset": True}, {"use_boundary": True}, {"use_replace": False}, {"use_crease": True, "crease_weight": 0.5},
              {"offset": 0.5}, {"offset": -1.0}, {"offset": 1.0}, {"material_offset": 1}, {"vertex_group": ""}):
        M(p, [["WIREFRAME", dict({"thickness": 0.1}, **kw)]])
for s in (1e-3, 1e3, 1e6): M(scaled(CUBE, s), [["WIREFRAME", {"thickness": 0.1 * s}]])

# Edge split
for p in PRIMS + [SPH2]:
    for ang in (0.0, 0.1, 0.5236, 0.7854, 1.0472, 1.5708, 3.1416):
        for ea in (True, False):
            M(p, [["EDGE_SPLIT", {"split_angle": ang, "use_edge_angle": True, "use_edge_sharp": ea}]])
    M(p, [["EDGE_SPLIT", {"use_edge_angle": False, "use_edge_sharp": False}]])
    M(p, [["EDGE_SPLIT", {"use_edge_angle": False, "use_edge_sharp": True}]])

# Smooth
for p in (CUBE, SPH, GRID, TOR):
    for f in (0.0, 0.5, 1.0, -1.0, 5.0):
        for it in (0, 1, 5, 30):
            M(p, [["SMOOTH", {"factor": f, "iterations": it}]])
    for ax in ([True,False,False],[False,False,True],[False,False,False]):
        M(p, [["SMOOTH", {"use_x": ax[0], "use_y": ax[1], "use_z": ax[2], "iterations": 3}]])
for p in (CUBE, SPH, GRID, TOR):
    for f in (0.0, 0.5, 1.0, -1.0):
        for it in (1, 5):
            for nm in (True, False):
                M(p, [["LAPLACIANSMOOTH", {"lambda_factor": f, "iterations": it, "use_normalized": nm}]])
    for f in (0.0, 0.5, 1.0):
        for it in (1, 5):
            for sm in ("SIMPLE", "LENGTH_WEIGHTED"):
                for rest in ("ORCO", "BIND"):
                    if rest == "BIND": continue
                    M(p, [["CORRECTIVE_SMOOTH", {"factor": f, "iterations": it, "smooth_type": sm, "rest_source": rest}]])

# Simple deform
for p in (CUBE, GRID, CYL, SPH):
    for mode in ("TWIST", "BEND", "TAPER", "STRETCH"):
        for ang_f in (0.0, 0.5236, 1.5708, 3.1416, -1.0, 6.28):
            for ax in ("X", "Y", "Z"):
                if ax != "Z" and ang_f not in (0.5236, 1.5708): continue
                kw = {"deform_method": mode, "deform_axis": ax}
                if mode in ("TWIST", "BEND"): kw["angle"] = ang_f
                else: kw["factor"] = ang_f
                M(p, [["SIMPLE_DEFORM", kw]])
for kw in ({"limits": [0.2, 0.8]}, {"limits": [0.5, 0.5]}, {"lock_x": True}, {"lock_y": True}, {"origin": "@aux"}, {"lock_z": True}, {"angle": 0.0, "deform_method": "BEND"}):
    M(CYL, [["SIMPLE_DEFORM", dict({"deform_method": "TWIST", "angle": 1.0}, **kw)]], aux={"kind":"empty","loc":[0,0,1]})
for s in (1e-3, 1e3, 1e6): M(scaled(CYL, s), [["SIMPLE_DEFORM", {"deform_method": "BEND", "angle": 1.0}]])

# Build
for p in (CUBE, SPH, GRID, CYL):
    for fs in (0, 1, 3, 5, 100, 1000):
        for ln in (1.0, 10.0, 100.0, 0.0, -5.0):
            if fs not in (0, 5, 100) and ln != 10.0: continue
            M(p, [["BUILD", {"frame_start": fs, "frame_duration": ln}]], frame=5)
    for rv in (False, True): M(p, [["BUILD", {"use_reverse": rv, "frame_duration": 10.0}]], frame=5)
    M(p, [["BUILD", {"use_random_order": True, "seed": 3, "frame_duration": 10.0}]], frame=5)
    M(p, [["BUILD", {"use_random_order": True, "seed": 4, "frame_duration": 10.0}]], frame=5)
    M(p, [["BUILD", {"use_reverse": True, "frame_duration": 10.0}]], frame=1)

# Mask
for p in (CUBE, SPH, CYL, GRID):
    for fr in (0.0, 0.25, 0.5, 1.0):
        for inv in (False, True):
            M(p, [["MASK", {"mode": "VERTEX_GROUP", "vertex_group": "g", "invert_vertex_group": inv}]], vg=fr)
    for th in (0.0, 0.5, 0.99, 1.0):
        M(p, [["MASK", {"mode": "VERTEX_GROUP", "vertex_group": "g", "threshold": th}]], vg=0.5)
    M(p, [["MASK", {"mode": "VERTEX_GROUP", "vertex_group": "nonexistent"}]])
    M(p, [["MASK", {"mode": "ARMATURE"}]])
    M(p, [["MASK", {"mode": "VERTEX_GROUP", "vertex_group": "g", "use_smooth": True}]], vg=0.5)

# Cast
for p in (CUBE, SPH, GRID, CYL, TOR):
    for ct in ("SPHERE", "CYLINDER", "CUBOID"):
        for f in (0.0, 0.5, 1.0, -1.0, 3.0):
            for r in (0.0, 1.0):
                if r == 1.0 and f not in (0.5,): continue
                M(p, [["CAST", {"cast_type": ct, "factor": f, "radius": r}]])
        M(p, [["CAST", {"cast_type": ct, "size": 2.0, "use_radius_as_size": True, "factor": 0.5}]])
        M(p, [["CAST", {"cast_type": ct, "use_x": False, "factor": 0.5}]])
        M(p, [["CAST", {"cast_type": ct, "use_transform": True, "object": "@aux", "factor": 0.5}]], aux={"kind":"empty","loc":[1,0,0]})

# Lattice
for p in (CUBE, SPH, GRID):
    for dims in ([2,2,2],[3,3,3],[2,2,4]):
        for mv in (0.0, 0.3, -0.5):
            M(p, [["LATTICE", {"object": "@aux", "strength": 1.0}]], aux={"kind":"lattice","dims":dims,"move":mv})
    for st in (0.0, 0.5, 2.0, -1.0):
        M(p, [["LATTICE", {"object": "@aux", "strength": st}]], aux={"kind":"lattice","dims":[2,2,2],"move":0.5})
    M(p, [["LATTICE", {"object": "@aux"}]], aux={"kind":"lattice","dims":[2,2,2],"move":0.5,"scale":2.0})
M(CUBE, [["LATTICE", {}]])

# Curve
for p in (CUBE, GRID, CYL):
    for ax in ("POS_X", "POS_Y", "POS_Z", "NEG_X", "NEG_Y", "NEG_Z"):
        M(p, [["CURVE", {"object": "@aux", "deform_axis": ax}]], aux={"kind":"curve","length":4.0,"bend":1.0})
M(CUBE, [["CURVE", {}]])
M(CUBE, [["CURVE", {"object": "@aux"}]], aux={"kind":"curve","length":0.0})
M(CUBE, [["CURVE", {"object": "@aux"}]], aux={"kind":"curve","length":1e6})

# Shrinkwrap
for p in (GRID, SPH, CUBE):
    for wm in ("NEAREST_SURFACEPOINT", "PROJECT", "NEAREST_VERTEX", "TARGET_PROJECT"):
        for off in (0.0, 0.1, -0.1, 1.0):
            M(p, [["SHRINKWRAP", {"wrap_method": wm, "target": "@aux", "offset": off}]], aux={"kind":"sphere","size":0.8,"loc":[0,0,0]})
    for wmode in ("ON_SURFACE", "INSIDE", "OUTSIDE", "OUTSIDE_SURFACE", "ABOVE_SURFACE"):
        M(p, [["SHRINKWRAP", {"wrap_method": "NEAREST_SURFACEPOINT", "wrap_mode": wmode, "target": "@aux", "offset": 0.1}]], aux={"kind":"sphere","size":0.8,"loc":[0,0,0]})
    M(p, [["SHRINKWRAP", {}]])
    M(p, [["SHRINKWRAP", {"target": "@aux", "wrap_method": "PROJECT", "use_project_z": True, "use_negative_direction": True, "use_positive_direction": True}]], aux={"kind":"plane","size":4.0,"loc":[0,0,-1]})
    M(p, [["SHRINKWRAP", {"target": "@aux", "wrap_method": "PROJECT", "use_project_z": True, "project_limit": 0.5}]], aux={"kind":"plane","size":4.0,"loc":[0,0,-1]})
    M(p, [["SHRINKWRAP", {"target": "@aux", "wrap_method": "PROJECT", "cull_face": "FRONT"}]], aux={"kind":"plane","size":4.0,"loc":[0,0,-1]})
    M(p, [["SHRINKWRAP", {"target": "@aux", "wrap_method": "PROJECT", "cull_face": "BACK", "subsurf_levels": 1}]], aux={"kind":"plane","size":4.0,"loc":[0,0,-1]})

# Skin
for p in (CUBE, SPH, CYL, GRID):
    for bs in (False, True):
        for sm in (0.0, 0.5, 1.0):
            M(p, [["SKIN", {"use_smooth_shade": bs, "branch_smoothing": sm}]])
    for sx in (True, False): M(p, [["SKIN", {"use_x_symmetry": sx, "use_y_symmetry": not sx}]])
M(CUBE, [["SKIN", {}], ["SUBSURF", {"levels": 1}]])

# Weighted normal
for p in (CUBE, SPH, CYL, CONE):
    for mode in ("FACE_AREA", "CORNER_ANGLE", "FACE_AREA_WITH_ANGLE"):
        for w in (1, 50, 100):
            for th in (0.0, 0.5):
                M(p, [["WEIGHTED_NORMAL", {"mode": mode, "weight": w, "thresh": th, "keep_sharp": False}]])
    M(p, [["WEIGHTED_NORMAL", {"keep_sharp": True, "use_face_influence": True}]])
    M(p, [["WEIGHTED_NORMAL", {"invert_vertex_group": True}]])

# More modifiers: weight edits, explode, wave, ocean, multires, etc
for p in (CUBE, SPH):
    for ex in (False, True):
        for kw in ({"use_edge_cut": ex}, {"use_size": ex}, {"protect": 0.5}, {"use_edge_cut": ex, "show_unborn": True}):
            M(p, [["EXPLODE", kw]])
    for kw in ({"time_offset": 0.0}, {"height": 1.0, "width": 1.5}, {"narrowness": 0.0}, {"speed": 0.5}, {"use_x": False}, {"use_cyclic": False}, {"falloff_radius": 0.5}):
        M(GRID, [["WAVE", kw]], frame=3)
    for kw in ({"levels": 0}, {"levels": 1}, {"sculpt_levels": 1}):
        M(p, [["MULTIRES", kw]])
    for kw in ({"mix_mode": "SET", "mix_set": "ALL"}, {"mix_mode": "ADD"}):
        M(p, [["VERTEX_WEIGHT_MIX", dict({"vertex_group_a": "g"}, **kw)]], vg=0.5)
    M(p, [["VERTEX_WEIGHT_EDIT", {"vertex_group": "g", "default_weight": 0.5}]], vg=0.5)
    M(p, [["VERTEX_WEIGHT_PROXIMITY", {"vertex_group": "g", "target": "@aux", "min_dist": 0.0, "max_dist": 2.0}]], vg=0.5, aux={"kind":"empty","loc":[2,0,0]})
for res in (4, 8, 16):
    for dp in (0.0, 1.0, 5.0):
        for sp in (0.0, 2.0):
            M(GRID, [["OCEAN", {"geometry_mode": "GENERATE", "resolution": res, "depth": dp, "wave_scale": 1.0, "random_seed": 3, "time": sp}]])
for gm in ("GENERATE", "DISPLACE"): M(GRID, [["OCEAN", {"geometry_mode": gm, "resolution": 4}]])
for p in (CUBE, GRID):
    for ang in ((0.0, 0.0), (0.5, 0.1)):
        M(p, [["NORMAL_EDIT", {"mode": "RADIAL", "mix_factor": 0.5}]])
        M(p, [["NORMAL_EDIT", {"mode": "DIRECTIONAL", "target": "@aux"}]], aux={"kind":"empty","loc":[0,0,1]})
    for pm in ("FLAT", "CUBE", "CYLINDER", "SPHERE"):
        pass
M(CUBE, [["UV_PROJECT", {}]]); M(CUBE, [["UV_WARP", {}]]); M(CUBE, [["HOOK", {}]]); M(CUBE, [["ARMATURE", {}]]); M(CUBE, [["MESH_CACHE", {}]])
M(CUBE, [["DATA_TRANSFER", {}]]); M(CUBE, [["MESH_DEFORM", {}]]); M(CUBE, [["SURFACE_DEFORM", {}]]); M(CUBE, [["LAPLACIANDEFORM", {}]])
M(CUBE, [["NODES", {}]]); M(CUBE, [["COLLISION", {}]]); M(CUBE, [["CLOTH", {}]]); M(CUBE, [["MESH_TO_VOLUME", {}]])
M(CUBE, [["DATA_TRANSFER", {"object": "@aux", "use_vert_data": True, "data_types_verts": ["VGROUP_WEIGHTS"]}]], aux={"kind":"sphere","size":1.0,"loc":[0,0,0]})
M(CUBE, [["NO_SUCH_MODIFIER", {}]])
M(CUBE, [["SUBSURF", {"no_such_prop": 1}]])
M(CUBE, [["SUBSURF", {"levels": "abc"}]])
M(CUBE, [["SUBSURF", {"levels": 6}]])
M(CUBE, [["SUBSURF", {"levels": -3}]])

# Stacks and show flags
STACK = [
 [["SUBSURF", {"levels": 1}], ["MIRROR", {}]],
 [["MIRROR", {}], ["SUBSURF", {"levels": 1}]],
 [["ARRAY", {"count": 3}], ["BEVEL", {"width": 0.1}]],
 [["BEVEL", {"width": 0.1}], ["ARRAY", {"count": 3}]],
 [["SOLIDIFY", {"thickness": 0.1}], ["SUBSURF", {"levels": 1}]],
 [["SUBSURF", {"levels": 1}], ["SOLIDIFY", {"thickness": 0.1}]],
 [["TRIANGULATE", {}], ["SUBSURF", {"levels": 1}]],
 [["SUBSURF", {"levels": 2}], ["DECIMATE", {"ratio": 0.3}]],
 [["EDGE_SPLIT", {}], ["SOLIDIFY", {"thickness": 0.1}], ["WIREFRAME", {"thickness": 0.05}]],
 [["MIRROR", {"use_axis": [True,True,True]}], ["WELD", {"merge_threshold": 0.01}]],
 [["DISPLACE", {"strength": 0.5}], ["SMOOTH", {"iterations": 3}]],
 [["SIMPLE_DEFORM", {"angle": 1.0, "deform_method": "BEND"}], ["SUBSURF", {"levels": 1}]],
 [["REMESH", {"mode": "VOXEL", "voxel_size": 0.3}], ["SMOOTH", {"iterations": 2}]],
 [["WELD", {"merge_threshold": 0.5}], ["SUBSURF", {"levels": 2}]],
 [["BUILD", {"frame_duration": 10.0}], ["SUBSURF", {"levels": 1}]],
]
for p in (CUBE, SPH, CYL, GRID):
    for st in STACK: M(p, st, frame=5)
for p in (CUBE, SPH):
    for flag in ("show_viewport", "show_render", "show_on_cage", "show_in_editmode"):
        M(p, [["SUBSURF", {"levels": 2, flag: False}]])
    M(p, [["SUBSURF", {"levels": 1, "show_viewport": False, "render_levels": 3}]], eval_mode="render")
    M(p, [["SUBSURF", {"levels": 1, "render_levels": 3}]], eval_mode="render")
    M(p, [["SUBSURF", {"levels": 1, "render_levels": 3}]], eval_mode="viewport")
    M(p, [["SUBSURF", {"levels": 1}], ["SUBSURF", {"levels": 1}], ["SUBSURF", {"levels": 1}]])
# object scaling and rotation effects (evaluated in local space)
for sc in ([1,1,1],[2,2,2],[1,1,-1],[0,1,1],[1e3,1,1],[1e-3,1e-3,1e-3]):
    M(CUBE, [["MIRROR", {}]], obj_scale=sc)
    M(CUBE, [["BEVEL", {"width": 0.1, "segments": 2}]], obj_scale=sc)
    M(CUBE, [["SOLIDIFY", {"thickness": 0.1}]], obj_scale=sc)
    M(CUBE, [["ARRAY", {"count": 2}]], obj_scale=sc)

# large-scale sweeps of broad types
for s in (1e-3, 1e3, 1e6):
    for p in (SPH, CYL, TOR):
        M(scaled(p, s), [["SUBSURF", {"levels": 1}]])
        M(scaled(p, s), [["TRIANGULATE", {}]])
        M(scaled(p, s), [["MIRROR", {"use_mirror_merge": True}]])
        M(scaled(p, s), [["WELD", {"merge_threshold": 0.01 * s}]])
        M(scaled(p, s), [["EDGE_SPLIT", {"split_angle": 0.5}]])
        M(scaled(p, s), [["CAST", {"factor": 0.5, "radius": 0.5 * s}]])

out = os.environ.get("D8_GEN_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_modifiers.jsonl"))
print(write_cases(out, cases))
