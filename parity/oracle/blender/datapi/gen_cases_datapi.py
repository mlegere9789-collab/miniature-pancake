"""Deterministic generator for the datapi family. Needs bpy only to enumerate names (sorted)."""
import bpy, os, itertools
sys_path = os.path.dirname(os.path.abspath(__file__))
import sys; sys.path.insert(0, os.path.join(sys_path, "..", "common"))
from d8common import write_cases

CORE = ["Object","Mesh","Scene","Material","Camera","Light","World","Image","Curve","Armature","Bone","EditBone",
        "PoseBone","Action","FCurve","Keyframe","NodeTree","Node","NodeSocket","Collection","Text","Modifier","Constraint",
        "ID","RenderSettings","ToolSettings","MeshVertex","MeshEdge","MeshPolygon","Texture","Lattice","Key","ShapeKey",
        "Driver","DriverVariable","Spline","BezierSplinePoint","NlaTrack","AnimData","ViewLayer","Brush","Sound","Speaker"]
cases = []
def add(op, **args):
    cases.append({"id": "BLENDER-DAPI-%04d" % (len(cases) + 1), "family": "datapi", "op": op, "args": args})

def rnas():
    return sorted(n for n in dir(bpy.types) if hasattr(getattr(bpy.types, n), "bl_rna"))
S = rnas()
def subclasses_of(base):
    b = getattr(bpy.types, base)
    return [n for n in S if n != base and issubclass(getattr(bpy.types, n), b)]
core = set(c for c in CORE if c in S)
core |= set(subclasses_of("Modifier")) | set(subclasses_of("Constraint")) | set(subclasses_of("ID"))
core = sorted(core)

for n in S: add("struct", name=n)
for n in core:
    t = getattr(bpy.types, n)
    for p in t.bl_rna.properties: add("prop", struct=n, prop=p.identifier)
    for f in t.bl_rna.functions: add("func", struct=n, func=f.identifier)
mods = sorted(m for m in dir(bpy.ops) if not m.startswith("_"))
for m in mods:
    for n in sorted(x for x in dir(getattr(bpy.ops, m)) if not x.startswith("_")):
        add("bpyop", mod=m, name=n)
for m in mods: add("opmod", mod=m)
dcols = sorted(d for d in dir(bpy.data) if not d.startswith("_") and not callable(getattr(bpy.data, d, None)))
for d in dcols: add("data", attr=d)
add("data_list")
# mathutils sweeps
V = [[0,0,0],[1,0,0],[0,1,0],[0,0,1],[1,2,3],[-1,2,-3],[1e3,1e3,1e3],[1e6,-1e6,1e6],[1e-6,2e-6,3e-6],[3,4,0]]
V2 = [[1,0,0],[0,1,0],[1,1,0],[-1,0,0],[2,4,6],[0,0,0],[1e6,0,0]]
for a in V:
    for u in ("length","normalized","length_squared","to_tuple","negated","orthogonal","to_2d","to_4d","copy_abs"):
        add("mu_vec1", v=a, f=u)
for a in V:
    for b in V2:
        for u in ("add","sub","dot","cross","angle","project","reflect","lerp5","mul_scalar2","rotation_difference","distance","cos_between"):
            add("mu_vec2", a=a, b=b, f=u)
Q = [[1,0,0,0],[0,1,0,0],[0.7071068,0.7071068,0,0],[0.5,0.5,0.5,0.5],[2,0,0,0],[0,0,0,0],[1e3,0,0,0],[1,1e-6,0,0],[-1,0,0,0]]
for q in Q:
    for u in ("normalized","inverted","conjugated","to_matrix","to_euler","to_euler_xzy","angle","axis","magnitude","to_axis_angle","negated"):
        add("mu_quat1", q=q, f=u)
for q in Q:
    for r in Q[:6]:
        for u in ("mul","slerp5","rotation_difference","dot","cross","rotate_vec"):
            add("mu_quat2", a=q, b=r, f=u)
ANG = [0,1e-9,0.5,1.5707963,3.1415927,-2.0,6.2831853,100.0,1e6]
for a in ANG:
    for ax in ("X","Y","Z"):
        for o in ("XYZ","ZYX","YXZ"):
            add("mu_euler", ang=a, ax=ax, order=o)
for a in ANG:
    for sz in (2,3,4):
        for ax in ("X","Y","Z",[1,1,1],[0,0,0]):
            add("mu_rot", ang=a, size=sz, ax=ax)
SC = [[1,1,1],[2,3,4],[0,1,1],[-1,1,1],[1e3,1e3,1e3],[1e-6,1e-6,1e-6],[1e6,1,1]]
for s in SC:
    for u in ("scale_det","scale_inv","scale_decomp","scale_inv_fail","trs_decomp","transpose_t"):
        add("mu_mat", s=s, f=u)
for a in (0,0.3,1.0):
    for u in ("lerp","identity_eq"):
        add("mu_matlerp", t=a, f=u)
C = [[0,0,0],[1,1,1],[0.5,0.25,0.75],[1,0,0],[0.04045,0.04045,0.04045],[0.0031308]*3,[2,-1,0.5]]
for c in C:
    for u in ("hsv","s2l","l2s","v","s","h","add","mul2"):
        add("mu_col", c=c, f=u)
n = write_cases(os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_datapi.jsonl"), cases)
print("cases", n)
