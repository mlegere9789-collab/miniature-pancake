"""Deterministic case generator for the nodes family (closed-form sweeps). Needs bpy only to list node idnames/enums."""
import os, sys, json, itertools
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import d8common as C
import bpy

cases = []
def add(op, args):
    cases.append({"id": "BLENDER-NODE-%04d" % (len(cases) + 1), "family": "nodes", "op": op, "args": args})

def enum_items(idname, prop, tree="GeometryNodeTree"):
    t = bpy.data.node_groups.new("x", tree); n = t.nodes.new(idname)
    r = [i.identifier for i in n.bl_rna.properties[prop].enum_items]
    bpy.data.node_groups.remove(t); return r

def val(typ, props, inputs, **k):
    add("gn_value", dict(nodes=[dict(id="n", type=typ, props=props, inputs=inputs)], auto_store="n", **k))

# ---- Math
F3 = [(0, 0, 0), (1, 2, 3), (-1.5, 2.5, 0.5), (0.5, 0.25, 0.75), (1000, 0.001, 1e6), (-7, 3, 2), (0, 0, 1),
      (1e-6, 1e6, 0.5), (2, -3, 0), (3.14159265, 1.5707963, 0.1), (-0.0, 1, -1), (100, 3, 1e-3), (4, 0.5, 1), (-8, 1/3, 5)]
for op in enum_items("ShaderNodeMath", "operation"):
    for i, (a, b, c) in enumerate(F3):
        val("ShaderNodeMath", {"operation": op}, {0: a, 1: b, 2: c})
    for cl in (True,):
        for (a, b, c) in F3[1:4]:
            val("ShaderNodeMath", {"operation": op, "use_clamp": cl}, {0: a * 3, 1: b, 2: c})
# ---- Vector math
V = [((1, 2, 3), (4, -5, 6), (0.5, 0.5, 0.5), 2.0), ((0, 0, 0), (0, 0, 0), (1, 1, 1), 0.0), ((1, 0, 0), (0, 1, 0), (0, 0, 1), 1.5707963),
     ((-1.5, 2.5, 0.25), (3, 0, -2), (1, 2, 3), -0.5), ((1e3, -1e3, 1e6), (1e-3, 2, 1e-6), (0.1, 0.2, 0.3), 1e3),
     ((0.3, 0.4, 0), (0.3, 0.4, 0), (2, 2, 2), 0.1), ((2, 4, 8), (3, 0, -1), (1, 1, 1), 3.0), ((-3, -4, 0), (1, 1, 0), (0.5, 1, 2), 1.0)]
for op in enum_items("ShaderNodeVectorMath", "operation"):
    for a, b, c, s in V:
        val("ShaderNodeVectorMath", {"operation": op}, {0: a, 1: b, 2: c, 3: s})
# ---- Compare
CP = [(1.0, 2.0), (2.0, 2.0), (2.0, 1.0), (-1.0, -1.0000001), (0.0, 0.0), (1e6, 1e6 + 1), (1e-6, 0.0), (0.5, 0.5000004)]
def cmp_ops(dt, mode=None):
    t = bpy.data.node_groups.new("x", "GeometryNodeTree"); n = t.nodes.new("FunctionNodeCompare"); n.data_type = dt
    if mode: n.mode = mode
    r = []
    for i in n.bl_rna.properties["operation"].enum_items:
        try: n.operation = i.identifier; r.append(i.identifier)
        except TypeError: pass
    bpy.data.node_groups.remove(t); return r
for dt in ("FLOAT", "INT", "VECTOR", "RGBA", "STRING"):
    for mode in (["ELEMENT", "LENGTH", "AVERAGE", "DOT_PRODUCT", "DIRECTION"] if dt == "VECTOR" else [None]):
        for op in cmp_ops(dt, mode):
            for k, (x, y) in enumerate(CP):
                props = {"data_type": dt}
                if mode: props["mode"] = mode
                props["operation"] = op
                if dt == "FLOAT": inp = {"A": x, "B": y}
                elif dt == "INT": inp = {"A": int(x * 3), "B": int(y * 3)}
                elif dt == "VECTOR": inp = {"A": (x, y, 1), "B": (y, x, 2)}
                elif dt == "RGBA": inp = {"A": (x, y, 0.5, 1), "B": (y, x, 0.5, 1)}
                else:
                    if k > 2: break
                    inp = {"A": "a" if x < y else "b", "B": "a"}
                if op in ("EQUAL", "NOT_EQUAL") and dt in ("FLOAT", "VECTOR", "RGBA"): inp["Epsilon"] = 0.001
                if mode == "DIRECTION": inp["Angle"] = 0.5
                val("FunctionNodeCompare", props, inp)
# ---- Boolean/Integer/Bit math
for op in enum_items("FunctionNodeBooleanMath", "operation"):
    for a, b in itertools.product((False, True), repeat=2):
        val("FunctionNodeBooleanMath", {"operation": op}, {0: a} if op == "NOT" else {0: a, 1: b})
for op in enum_items("FunctionNodeIntegerMath", "operation"):
    for a, b, c in [(0, 0, 0), (7, 3, 2), (-7, 3, 2), (100, -7, 5), (2**30, 2, 3), (-1, 0, 1), (13, 13, 0), (5, 2, 9)]:
        val("FunctionNodeIntegerMath", {"operation": op}, {0: a, 1: b, 2: c})
try:
    for op in enum_items("FunctionNodeBitMath", "operation"):
        for a, b in [(0, 0), (12, 10), (-1, 5), (255, 8), (1, 31)]:
            val("FunctionNodeBitMath", {"operation": op}, {0: a, 1: b})
except Exception: pass
# ---- Map range
MR = [(0, 1, 0, 1), (0, 1, 10, 20), (1, 0, 0, 1), (2, 2, 0, 1), (0, 10, 5, 5), (-1, 1, 100, -100), (0, 1e6, 0, 1), (0, 1e-6, 0, 1)]
VAL = [-1, 0, 0.25, 0.5, 1, 2, 1e3, 7.5]
for it in enum_items("ShaderNodeMapRange", "interpolation_type"):
    for cl in (False, True):
        for (fmn, fmx, tmn, tmx) in MR:
            for v in (VAL if it != "STEPPED" else VAL[:6]):
                inp = {"Value": v, "From Min": fmn, "From Max": fmx, "To Min": tmn, "To Max": tmx}
                if it == "STEPPED": inp["Steps"] = 4.0
                val("ShaderNodeMapRange", {"data_type": "FLOAT", "interpolation_type": it, "clamp": cl}, inp)
for it in ("LINEAR", "STEPPED", "SMOOTHSTEP", "SMOOTHERSTEP"):
    for cl in (False, True):
        for v in [(0.5, 0.5, 0.5), (-1, 2, 0.1), (3, 0, 1e3)]:
            val("ShaderNodeMapRange", {"data_type": "FLOAT_VECTOR", "interpolation_type": it, "clamp": cl},
                {"Vector": v, "From_Min_FLOAT3": (0, 0, 0), "From_Max_FLOAT3": (1, 2, 3), "To_Min_FLOAT3": (0, -1, 10), "To_Max_FLOAT3": (10, 1, 20), "Steps_FLOAT3": (2, 3, 4)})
for dt in ("FLOAT",):
    for v in (0, 0.5, 1, 0.1):
        val("ShaderNodeMapRange", {"data_type": dt, "interpolation_type": "STEPPED", "clamp": True}, {"Value": v, "Steps": 0.0})
# ---- Mix
CA, CB = (0.2, 0.5, 0.8, 1.0), (0.9, 0.1, 0.4, 0.5)
FAC = [0, 0.3, 1, 1.5, -0.5]
for bt in enum_items("ShaderNodeMix", "blend_type"):
    for f in FAC:
        for cr in (False, True):
            val("ShaderNodeMix", {"data_type": "RGBA", "blend_type": bt, "clamp_factor": True, "clamp_result": cr},
                {"Factor_Float": f, "A_Color": CA, "B_Color": CB})
    val("ShaderNodeMix", {"data_type": "RGBA", "blend_type": bt, "clamp_factor": False, "clamp_result": False},
        {"Factor_Float": 1.5, "A_Color": (2.0, -0.5, 0.0, 1.0), "B_Color": (0.0, 3.0, 0.5, 1.0)})
for f in FAC:
    for cf in (False, True):
        for (a, b) in [(0, 10), (-5, 5), (1e6, -1e6), (3, 3)]:
            val("ShaderNodeMix", {"data_type": "FLOAT", "clamp_factor": cf}, {"Factor_Float": f, "A_Float": a, "B_Float": b})
        for fm in ("UNIFORM", "NON_UNIFORM"):
            val("ShaderNodeMix", {"data_type": "VECTOR", "factor_mode": fm, "clamp_factor": cf},
                {"Factor_Float": f, "Factor_Vector": (f, 1 - f, 0.5), "A_Vector": (0, 1, 2), "B_Vector": (10, -1, 4)})
for f in FAC:
    val("ShaderNodeMix", {"data_type": "ROTATION", "clamp_factor": True}, {"Factor_Float": f})
# ---- Clamp
for ct in ("MINMAX", "RANGE"):
    for v in (-5, 0, 0.5, 1, 7, 1e6):
        for (mn, mx) in [(0, 1), (2, 5), (5, 2), (-1, -1), (-1e3, 1e3)]:
            val("ShaderNodeClamp", {"clamp_type": ct}, {"Value": v, "Min": mn, "Max": mx})
# ---- Float curve & Color ramp & other color nodes
CURVES = [[(0, 0), (1, 1)], [(0, 0), (0.5, 1), (1, 0)], [(0, 1), (1, 0)], [(0, 0.2), (0.3, 0.9), (0.7, 0.1), (1, 0.8)]]
for ci, cv in enumerate(CURVES):
    for v in (-0.5, 0, 0.1, 0.25, 0.5, 0.75, 1, 1.5):
        for fac in (1.0, 0.5):
            add("gn_value", dict(nodes=[dict(id="n", type="ShaderNodeFloatCurve", props={}, inputs={"Factor": fac, "Value": v}, curve=cv)], auto_store="n"))
RAMPS = [[(0, (0, 0, 0, 1)), (1, (1, 1, 1, 1))], [(0.2, (1, 0, 0, 1)), (0.8, (0, 0, 1, 1))], [(0, (1, 0, 0, 1)), (0.5, (0, 1, 0, 0.5)), (1, (0, 0, 1, 1))], [(0.5, (0.3, 0.6, 0.9, 1))]]
for it in enum_items("ShaderNodeValToRGB", "color_ramp.interpolation") if False else ["LINEAR", "EASE", "CONSTANT", "B_SPLINE", "CARDINAL"]:
    for ri, rp in enumerate(RAMPS):
        for f in (-0.2, 0, 0.1, 0.25, 0.5, 0.75, 0.9, 1, 1.2):
            if it in ("B_SPLINE", "CARDINAL") and ri == 3: continue
            add("gn_value", dict(nodes=[dict(id="n", type="ShaderNodeValToRGB", props={}, inputs={"Fac": f}, ramp=rp, interp=it)], auto_store="n"))
for T in (-100, 0, 500, 1000, 1500, 2000, 3000, 4000, 5000, 6500, 8000, 10000, 12000, 20000, 1e6):
    val("ShaderNodeBlackbody", {}, {"Temperature": T})
for g in (0.1, 0.5, 1, 2.2, 5, 0, -1):
    for col in ((0.5, 0.5, 0.5, 1), (0.1, 0.9, 0.3, 1), (0, 0, 0, 1), (2, 1, 0.5, 1)):
        val("ShaderNodeGamma", {}, {"Gamma": g, "Color": col})
for col in [(0.1, 0.2, 0.3, 1), (1, 1, 1, 1), (0, 0, 0, 1), (0.8, 0.2, 0.2, 1), (0.5, 0.5, 0.5, 0.5), (2, -1, 0.5, 1), (0.2, 0.9, 0.4, 1)]:
    for mode in enum_items("FunctionNodeSeparateColor", "mode"):
        val("FunctionNodeSeparateColor", {"mode": mode}, {"Color": col})
    for mode in enum_items("FunctionNodeCombineColor", "mode"):
        val("FunctionNodeCombineColor", {"mode": mode}, {"Red": col[0], "Green": col[1], "Blue": col[2], "Alpha": col[3]})
for v in [(1, 2, 3), (0, 0, 0), (-1, 5, 1e6)]:
    val("ShaderNodeSeparateXYZ", {}, {"Vector": v})
    val("ShaderNodeCombineXYZ", {}, {"X": v[0], "Y": v[1], "Z": v[2]})
for rm in enum_items("FunctionNodeFloatToInt", "rounding_mode"):
    for v in (-2.5, -1.5, -0.5, -0.2, 0, 0.2, 0.5, 1.5, 2.5, 2.7, 1e6 + 0.5, -1e9):
        val("FunctionNodeFloatToInt", {"rounding_mode": rm}, {"Float": v})
for v in (0.2, 0.5, 0.8, 1.0, 0.0, 1e-9):
    val("ShaderNodeVectorCurve", {}, {"Fac": v, "Vector": (v, v * 2, -v)})
for v in [(0.2, 0.5, 0.8, 1), (0, 0, 0, 1), (1, 1, 1, 1), (2, -1, 0.3, 1)]:
    for fac in (0, 0.5, 1):
        val("ShaderNodeRGBCurve", {}, {"Fac": fac, "Color": v})
# ---- Rotations
EUL = [(0, 0, 0), (1.5707963, 0, 0), (0, 1.5707963, 0), (0, 0, 3.14159265), (0.3, -0.5, 0.9), (1, 2, 3), (-3, 4, 7), (1e3, 0, 0), (0.1, 1.5707963, 0.2), (6.2831853, 6.2831853, 6.2831853)]
for e in EUL:
    val("FunctionNodeEulerToRotation", {}, {"Euler": e})
    val("FunctionNodeRotateEuler", {"rotation_type": "EULER", "space": "OBJECT"}, {"Rotation": (0.1, 0.2, 0.3), "Rotate By": e})
    val("FunctionNodeRotateEuler", {"rotation_type": "AXIS_ANGLE", "space": "LOCAL"}, {"Rotation": (0.1, 0.2, 0.3), "Axis": (0, 0, 1), "Angle": e[0]})
    val("FunctionNodeRotateVector", {}, {"Vector": (1, 2, 3), "Rotation": e})
    val("FunctionNodeAxisAngleToRotation", {}, {"Axis": (0, 1, 0), "Angle": e[2]})
    val("FunctionNodeAxisAngleToRotation", {}, {"Axis": e, "Angle": 1.0})
for q in EUL:
    val("FunctionNodeRotationToEuler", {}, {"Rotation": q})
    val("FunctionNodeInvertRotation", {}, {"Rotation": q})
    val("FunctionNodeRotationToAxisAngle", {}, {"Rotation": q})
    val("FunctionNodeRotationToQuaternion", {}, {"Rotation": q})
    if q != (0, 0, 0): val("FunctionNodeAlignEulerToVector", {}, {"Vector": q})
for a in [(1, 0, 0, 0), (0.5, 0.5, 0.5, 0.5), (0, 1, 0, 0), (0.3, 0.1, 0.2, 0.9)]:
    val("FunctionNodeQuaternionToRotation", {}, {"W": a[0], "X": a[1], "Y": a[2], "Z": a[3]})
    val("FunctionNodeCombineMatrix", {}, {}) if False else None
# ---- Textures / random (deterministic hashes)
RV = {"FLOAT": {"Min": -5.0, "Max": 5.0}, "INT": {"Min": 0, "Max": 100}, "FLOAT_VECTOR": {"Min": (-1, -1, -1), "Max": (1, 2, 3)}, "BOOLEAN": {"Probability": 0.5}}
for dt, ex in RV.items():
    for seed in (0, 1, 2, 42, -1, 1000):
        for idv in (0, 1, 7):
            val("FunctionNodeRandomValue", {"data_type": dt}, dict(ex, ID=idv, Seed=seed))
for nd in ("ShaderNodeTexWhiteNoise",):
    for dim in ("1D", "2D", "3D", "4D"):
        for v in [(0, 0, 0), (1, 2, 3), (0.5, -0.5, 100.25)]:
            val(nd, {"noise_dimensions": dim}, {"Vector": v, "W": 0.5})
for dim in ("1D", "2D", "3D", "4D"):
    for v in [(0, 0, 0), (0.3, 0.7, 0.1), (5.5, -2.25, 9)]:
        val("ShaderNodeTexNoise", {"noise_dimensions": dim}, {"Vector": v, "W": 0.25, "Scale": 2.0, "Detail": 2.0, "Roughness": 0.5, "Lacunarity": 2.0, "Distortion": 0.0})
for ft in ("F1", "F2", "SMOOTH_F1", "DISTANCE_TO_EDGE", "N_SPHERE_RADIUS"):
    for fn in ("EUCLIDEAN", "MANHATTAN", "CHEBYCHEV", "MINKOWSKI"):
        if ft in ("DISTANCE_TO_EDGE", "N_SPHERE_RADIUS") and fn != "EUCLIDEAN": continue
        for v in [(0.3, 0.7, 0.1), (2.5, -1, 4)]:
            val("ShaderNodeTexVoronoi", {"feature": ft, "distance": fn, "voronoi_dimensions": "3D"}, {"Vector": v, "Scale": 3.0, "Smoothness": 0.5, "Randomness": 1.0, "Exponent": 1.5})
for gt in enum_items("ShaderNodeTexGradient", "gradient_type"):
    for v in [(0.25, 0.5, 0), (-1, 2, 3), (0, 0, 0)]:
        val("ShaderNodeTexGradient", {"gradient_type": gt}, {"Vector": v})
for wt in ("BANDS", "RINGS"):
    for v in [(0.25, 0.5, 0), (1, 1, 1)]:
        val("ShaderNodeTexWave", {"wave_type": wt}, {"Vector": v, "Scale": 5.0, "Distortion": 0.0, "Detail": 0.0})
for v in [(0.1, 0.2, 0.3), (1.5, 1.5, 1.5), (0, 0, 0), (0.55, 0.05, 0.9)]:
    val("ShaderNodeTexChecker", {}, {"Vector": v, "Scale": 2.0, "Color1": (1, 1, 1, 1), "Color2": (0, 0, 0, 1)})
    val("ShaderNodeTexBrick", {}, {"Vector": v, "Scale": 2.0})
    val("ShaderNodeTexMagic", {}, {"Vector": v, "Scale": 2.0})
# ---- Mesh primitives (stats)
def prim(typ, props, inputs, **extra):
    add("gn", dict(nodes=[dict(id="n", type=typ, props=props, inputs=inputs)], links=[["n", 0, "OUT", 0]], stats=True, base="empty", **extra))
for s in [(1, 1, 1), (2, 3, 4), (1e3, 1e3, 1e3), (1e6, 1, 1), (1e-3, 1e-3, 1e-3), (0, 1, 1), (-1, 2, 2), (1, 1, 0)]:
    prim("GeometryNodeMeshCube", {}, {"Size": s})
for vv in [(2, 2, 2), (3, 3, 3), (4, 2, 5), (1, 1, 1), (10, 10, 10), (0, 2, 2), (2, 2, 20)]:
    prim("GeometryNodeMeshCube", {}, {"Size": (1, 1, 1), "Vertices X": vv[0], "Vertices Y": vv[1], "Vertices Z": vv[2]})
for sx, sy, vx, vy in [(1, 1, 2, 2), (2, 3, 4, 5), (1e3, 1e3, 3, 3), (1e6, 1e6, 2, 2), (1e-3, 1, 3, 3), (0, 1, 3, 3), (-2, 2, 3, 3), (1, 1, 1, 1), (1, 1, 1, 5), (1, 1, 50, 50), (1, 1, 0, 3)]:
    prim("GeometryNodeMeshGrid", {}, {"Size X": sx, "Size Y": sy, "Vertices X": vx, "Vertices Y": vy})
for ft in ("NONE", "NGON", "TRIANGLE_FAN"):
    for v, r, d, ss, fs in [(8, 1, 2, 1, 1), (3, 1, 1, 1, 1), (32, 2, 0.5, 3, 2), (4, 1e3, 1e3, 1, 1), (16, 0, 1, 1, 1), (2, 1, 1, 1, 1), (64, 1e-3, 1e-3, 2, 1), (8, -1, 2, 1, 1), (8, 1, -2, 1, 1), (100, 1, 1, 1, 1)]:
        prim("GeometryNodeMeshCylinder", {"fill_type": ft}, {"Vertices": v, "Radius": r, "Depth": d, "Side Segments": ss, "Fill Segments": fs})
        prim("GeometryNodeMeshCone", {"fill_type": ft}, {"Vertices": v, "Radius Top": r / 2, "Radius Bottom": r, "Depth": d, "Side Segments": ss, "Fill Segments": fs})
for rt in (0, 1e-3):
    for v in (3, 8, 32):
        prim("GeometryNodeMeshCone", {"fill_type": "NGON"}, {"Vertices": v, "Radius Top": rt, "Radius Bottom": 1.0, "Depth": 2.0})
for seg, rings, r in [(3, 2, 1), (8, 4, 1), (32, 16, 1), (4, 3, 1e3), (16, 8, 1e6), (16, 8, 1e-3), (16, 8, 0), (16, 8, -1), (3, 3, 1), (64, 32, 2), (2, 2, 1), (8, 2, 1)]:
    prim("GeometryNodeMeshUVSphere", {}, {"Segments": seg, "Rings": rings, "Radius": r})
for r, sub in [(1, 1), (1, 2), (1, 3), (1, 4), (2, 5), (1e3, 2), (1e6, 1), (1e-3, 2), (0, 2), (-1, 2), (1, 0)]:
    prim("GeometryNodeMeshIcoSphere", {}, {"Radius": r, "Subdivisions": sub})
for ft in ("NONE", "NGON", "TRIANGLE_FAN"):
    for v, r in [(3, 1), (4, 1), (8, 1), (32, 2), (100, 1e3), (8, 0), (8, -1), (2, 1), (3, 1e6), (16, 1e-3)]:
        prim("GeometryNodeMeshCircle", {"fill_type": ft}, {"Vertices": v, "Radius": r})
for cnt in (1, 2, 5, 10, 100, 0, -3):
    prim("GeometryNodeMeshLine", {"mode": "OFFSET"}, {"Count": cnt, "Start Location": (0, 0, 0), "Offset": (1, 0, 0)})
    prim("GeometryNodeMeshLine", {"mode": "END_POINTS"}, {"Count": cnt, "Start Location": (0, 0, 0), "Offset": (0, 0, 10)})
for res in (0.25, 1, 0.1, 0):
    prim("GeometryNodeMeshLine", {"mode": "END_POINTS", "count_mode": "RESOLUTION"}, {"Resolution": res, "Start Location": (0, 0, 0), "Offset": (0, 0, 1)})
for c in [(8, 1), (6, 2.5), (3, 1e3)]:
    pass
# ---- Geometry operations on base meshes (stats)
def op1(typ, props, inputs, base="cube", geo_in=0, geo_out=0, **extra):
    add("gn", dict(nodes=[dict(id="n", type=typ, props=props, inputs=inputs)], links=[["GI", 0, "n", geo_in], ["n", geo_out, "OUT", 0]], stats=True, base=base, **extra))
for base in ("cube", "quad", "tri"):
    for lv in (0, 1, 2, 3, 4):
        op1("GeometryNodeSubdivideMesh", {}, {"Level": lv}, base)
    for lv in (0, 1, 2, 3):
        op1("GeometryNodeSubdivisionSurface", {}, {"Level": lv}, base)
        op1("GeometryNodeSubdivisionSurface", {}, {"Level": lv, "Edge Crease": 1.0, "Limit Surface": False}, base) if lv else None
    op1("GeometryNodeDualMesh", {}, {}, base)
    op1("GeometryNodeDualMesh", {}, {"Keep Boundaries": True}, base)
    for qm in ("Beauty", "Fixed", "Fixed Alternate", "Shortest Diagonal", "Longest Diagonal"):
        op1("GeometryNodeTriangulate", {}, {"Quad Method": qm}, base)
    op1("GeometryNodeFlipFaces", {}, {}, base)
    op1("GeometryNodeConvexHull", {}, {}, base)
    op1("GeometryNodeSplitEdges", {}, {}, base)
    op1("GeometryNodeMeshToPoints", {"mode": "VERTICES"}, {}, base)
    for m in ("EDGES", "FACES", "CORNERS"):
        op1("GeometryNodeMeshToPoints", {"mode": m}, {}, base)
    for mode in ("VERTICES", "EDGES", "FACES"):
        for off in (0, 1, 0.5, -1, 1e3):
            op1("GeometryNodeExtrudeMesh", {"mode": mode}, {"Offset Scale": off}, base)
    for dist in (0, 1e-6, 0.5, 1.9, 2.1, 1e3):
        op1("GeometryNodeMergeByDistance", {}, {"Mode": "All", "Distance": dist}, base)
        op1("GeometryNodeMergeByDistance", {}, {"Mode": "Connected", "Distance": dist}, base)
    for sc in (0, 0.5, 1, 2, -1, 1e3):
        for mode in ("FACE", "EDGE"):
            op1("GeometryNodeScaleElements", {"domain": mode}, {"Scale Mode": "Uniform", "Scale": sc}, base)
    for dom in ("POINT", "EDGE", "FACE"):
        op1("GeometryNodeDeleteGeometry", {"domain": dom, "mode": "ALL"}, {"Selection": True}, base)
        op1("GeometryNodeDeleteGeometry", {"domain": dom, "mode": "ALL"}, {"Selection": False}, base)
for tr in [(0, 0, 0), (1, 2, 3), (1e3, -1e3, 1e6), (1e-6, 0, 0)]:
    for rot in [(0, 0, 0), (1.5707963, 0, 0), (0.3, 0.6, 0.9), (0, 0, 3.14159265)]:
        for sc in [(1, 1, 1), (2, 2, 2), (1, -1, 1), (0, 1, 1), (1e3, 1e3, 1e3), (1e-3, 1, 1)]:
            if (tr, rot) not in [((0, 0, 0), (0, 0, 0)), ((1, 2, 3), (0.3, 0.6, 0.9))] and sc not in [(1, 1, 1), (2, 2, 2)]: continue
            op1("GeometryNodeTransform", {}, {"Translation": tr, "Rotation": rot, "Scale": sc})
for off in [(0, 0, 0), (1, 1, 1), (0, 0, 1e6), (-1, 0.5, 2), (1e-6, 1e-6, 1e-6)]:
    for base in ("cube", "quad", "point"):
        op1("GeometryNodeSetPosition", {}, {"Offset": off}, base)
for base in ("cube", "quad"):
    for mode in ("VERTICES", "EDGES", "FACES", "CORNERS"):
        pass
# domain size
for base in ("cube", "quad", "tri", "point", "empty"):
    add("gn", dict(nodes=[dict(id="n", type="GeometryNodeAttributeDomainSize", props={"component": "MESH"}, inputs={})], links=[["GI", 0, "n", 0]], auto_store="n", base=base, nread=1))
    add("gn", dict(nodes=[dict(id="n", type="GeometryNodeAttributeDomainSize", props={"component": "POINTCLOUD"}, inputs={})], links=[["GI", 0, "n", 0]], auto_store="n", base=base, nread=1))
# instance on points -> realize
for base in ("cube", "quad", "tri", "point"):
    for sc in [(1, 1, 1), (0.5, 2, 3), (1e3, 1e3, 1e3)]:
        add("gn", dict(nodes=[dict(id="p", type="GeometryNodeMeshCube", inputs={"Size": (0.5, 0.5, 0.5)}), dict(id="i", type="GeometryNodeInstanceOnPoints", inputs={"Scale": sc}), dict(id="r", type="GeometryNodeRealizeInstances")],
                       links=[["GI", 0, "i", 0], ["p", 0, "i", 2], ["i", 0, "r", 0], ["r", 0, "OUT", 0]], stats=True, base=base))
for base in ("cube", "quad"):
    for ot in ("INTERSECT", "UNION", "DIFFERENCE"):
        add("gn", dict(nodes=[dict(id="p", type="GeometryNodeMeshCube", inputs={"Size": (1, 1, 1)}), dict(id="t", type="GeometryNodeTransform", inputs={"Translation": (0.5, 0.5, 0.5)}), dict(id="b", type="GeometryNodeMeshBoolean", props={"operation": ot, "solver": "EXACT"})],
                       links=[["p", 0, "t", 0], ["GI", 0, "b", 0], ["t", 0, "b", 1], ["b", 0, "OUT", 0]], stats=True, base=base)) if base == "cube" else None
for op in ("UNION", "INTERSECT", "DIFFERENCE"):
    for tr in [(0.5, 0.5, 0.5), (0, 0, 0), (5, 0, 0), (1, 0, 0)]:
        add("gn", dict(nodes=[dict(id="p", type="GeometryNodeMeshCube", inputs={"Size": (1, 1, 1)}), dict(id="t", type="GeometryNodeTransform", inputs={"Translation": tr}), dict(id="b", type="GeometryNodeMeshBoolean", props={"operation": op, "solver": "EXACT"})],
                       links=[["p", 0, "t", 0], ["GI", 0, "b", 0], ["t", 0, "b", 1] if op != "DIFFERENCE" else ["t", 0, "b", 1], ["b", 0, "OUT", 0]], stats=True, base="cube"))
# fields: accumulate, sample index, attribute statistic, evaluate on domain
def fld(src):
    return dict(id="s", type={"idx": "GeometryNodeInputIndex", "pos": "GeometryNodeInputPosition", "nrm": "GeometryNodeInputNormal"}[src])
for base in ("cube", "quad", "tri"):
    for dt in ("FLOAT", "INT", "FLOAT_VECTOR"):
        for src in ("idx", "pos"):
            if dt != "FLOAT_VECTOR" and src == "pos": continue
            if dt == "FLOAT_VECTOR" and src == "idx": continue
            soc = 0
            add("gn", dict(nodes=[fld(src), dict(id="n", type="GeometryNodeAccumulateField", props={"data_type": dt, "domain": "POINT"})], links=[["s", 0, "n", soc], ["GI", 0, "n", 0] if False else ["s", 0, "n", soc]], auto_store="n", base=base, nread=8))
    for src in ("idx", "pos"):
        for dt in ("FLOAT", "FLOAT_VECTOR"):
            if (src == "pos") != (dt == "FLOAT_VECTOR"): continue
            add("gn", dict(nodes=[fld(src), dict(id="n", type="GeometryNodeAttributeStatistic", props={"data_type": dt, "domain": "POINT"})],
                           links=[["GI", 0, "n", 0], ["s", 0, "n", 2]], auto_store="n", base=base, nread=1))
    for src, dt in (("idx", "FLOAT"), ("pos", "FLOAT_VECTOR")):
        for ix in (0, 1, 3, 7, -1, 100):
            soc = 1
            add("gn", dict(nodes=[fld(src), dict(id="n", type="GeometryNodeSampleIndex", props={"data_type": dt, "domain": "POINT", "clamp": False}, inputs={"Index": ix})],
                           links=[["GI", 0, "n", 0], ["s", 0, "n", soc]], auto_store="n", base=base, nread=1))
            add("gn", dict(nodes=[fld(src), dict(id="n", type="GeometryNodeSampleIndex", props={"data_type": dt, "domain": "POINT", "clamp": True}, inputs={"Index": ix})],
                           links=[["GI", 0, "n", 0], ["s", 0, "n", soc]], auto_store="n", base=base, nread=1))
for base in ("cube", "quad", "tri"):
    for dom in ("POINT", "EDGE", "FACE", "CORNER"):
        add("gn", dict(nodes=[dict(id="n", type="GeometryNodeAttributeDomainSize", props={"component": "MESH"})], links=[["GI", 0, "n", 0]], auto_store="n", base=base, nread=1))
        break
# mesh topology/input nodes as stored fields
for nd, props in [("GeometryNodeInputMeshEdgeAngle", {}), ("GeometryNodeInputMeshFaceArea", {}), ("GeometryNodeInputMeshEdgeVertices", {}), ("GeometryNodeInputMeshVertexNeighbors", {}), ("GeometryNodeInputMeshFaceIsPlanar", {}), ("GeometryNodeInputMeshIsland", {}), ("GeometryNodeInputNormal", {}), ("GeometryNodeInputMeshEdgeNeighbors", {}), ("GeometryNodeInputMeshFaceNeighbors", {})]:
    for base in ("cube", "quad", "tri"):
        for dom in ("POINT", "FACE", "EDGE"):
            add("gn", dict(nodes=[dict(id="n", type=nd, props=props)], auto_store="n", domain=dom, base=base, nread=8))
# ---- Social census
def idnames(prefix_ok, tree):
    t = bpy.data.node_groups.new("x", tree); res = []
    for c in sorted(dir(bpy.types)):
        cl = getattr(bpy.types, c)
        if isinstance(cl, type) and issubclass(cl, bpy.types.Node) and prefix_ok(c):
            try: t.nodes.new(c); res.append(c)
            except Exception: pass
    bpy.data.node_groups.remove(t); return res
CEN = {
    "geometry": idnames(lambda c: c.startswith(("GeometryNode", "FunctionNode", "ShaderNode")), "GeometryNodeTree"),
    "shader": idnames(lambda c: c.startswith("ShaderNode"), "ShaderNodeTree"),
    "compositor": idnames(lambda c: c.startswith(("CompositorNode", "ShaderNode", "FunctionNode")), "CompositorNodeTree"),
}
for tree, ids in CEN.items():
    for i in ids: add("census", {"tree": tree, "idname": i})

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_nodes.jsonl")
    n = C.write_cases(out, cases)
    print("cases", n)
