"""Deterministic generator for the algos family (closed-form grids / parameter sweeps)."""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
cases = []
def add(op, **args):
    cases.append({"id": "BLENDER-ALGO-%04d" % (len(cases) + 1), "family": "algos", "op": op, "args": args})

_s = [12345]
def rnd():
    _s[0] = (_s[0] * 1103515245 + 12345) % 2147483648
    return round(_s[0] / 2147483648.0 * 2 - 1, 3)
def rv(scale=1.0, n=3): return [round(rnd() * scale, 4) for _ in range(n)]

BASES = ["BLENDER", "PERLIN_ORIGINAL", "PERLIN_NEW", "VORONOI_F1", "VORONOI_F2", "VORONOI_F3", "VORONOI_F4", "VORONOI_F2F1", "VORONOI_CRACKLE", "CELLNOISE"]
GRIDS = [{"n": 3, "step": 0.37, "off": [0.11, 0.23, 0.31]}, {"n": 2, "step": 0.9, "off": [1000.5, -2000.25, 30000.125]},
         {"n": 3, "step": 1e-3, "off": [0.5, 0.5, 0.5]}]
# noise family
for b in BASES:
    for g in GRIDS:
        add("noise", fn="noise", basis=b, grid=g)
        add("noise", fn="noise_vector", basis=b, grid=g)
        for hard in (0, 1):
            for octv in (1, 4):
                add("noise", fn="turbulence", basis=b, grid=g, octaves=octv, hard=hard)
        add("noise", fn="turbulence", basis=b, grid=g, octaves=3, hard=1, amp=0.7, freq=3.0)
        add("noise", fn="turbulence_vector", basis=b, grid=g, octaves=2, hard=0)
        for H, lac, octv in ((1.0, 2.0, 3), (0.25, 2.5, 5), (0.0, 1.0, 2)):
            add("noise", fn="fractal", basis=b, grid=g, H=H, lac=lac, octaves=octv)
            add("noise", fn="multi_fractal", basis=b, grid=g, H=H, lac=lac, octaves=octv)
            add("noise", fn="hetero_terrain", basis=b, grid=g, H=H, lac=lac, octaves=octv, offset=0.5)
        for H, lac, octv, off, gain in ((1.0, 2.0, 3, 1.0, 1.0), (0.5, 2.2, 4, 0.0, 2.0)):
            add("noise", fn="hybrid_multi_fractal", basis=b, grid=g, H=H, lac=lac, octaves=octv, offset=off, gain=gain)
            add("noise", fn="ridged_multi_fractal", basis=b, grid=g, H=H, lac=lac, octaves=octv, offset=off, gain=gain)
for g in GRIDS:
    add("noise", fn="cell", basis="", grid=g); add("noise", fn="cell_vector", basis="", grid=g)
    for m in ("DISTANCE", "DISTANCE_SQUARED", "MANHATTAN", "CHEBYCHEV", "MINKOVSKY", "MINKOVSKY_HALF", "MINKOVSKY_FOUR"):
        for ex in (0.5, 2.5, 5.0):
            add("noise", fn="voronoi", basis="", grid=g, metric=m, exponent=ex)
for b1 in BASES:
    for b2 in BASES:
        add("noise", fn="variable_lacunarity", basis=b1, basis2=b2, grid=GRIDS[0], distortion=0.0 if b1 == b2 else 1.5)
        add("noise", fn="variable_lacunarity", basis=b1, basis2=b2, grid=GRIDS[1], distortion=-2.0)
for sd in (0, 1, 7, 12345):
    for b in ("PERLIN_ORIGINAL", "BLENDER"):
        add("noise", fn="seeded_random", basis=b, grid=GRIDS[0], seed=sd)
# geometry
for i in range(40):
    a, b = rv(5), rv(5); co = rv(2); no = rv(1)
    add("geo", fn="intersect_line_plane", a=a, b=b, co=co, no=no, noflip=bool(i % 2))
for no in ([0, 0, 1], [0, 0, 0], [1e-9, 0, 0], [1e3, 0, 0]):
    add("geo", fn="intersect_line_plane", a=[0, 0, 1], b=[0, 0, -1], co=[0, 0, 0], no=no, noflip=False)
add("geo", fn="intersect_line_plane", a=[0, 0, 1], b=[1, 0, 1], co=[0, 0, 0], no=[0, 0, 1], noflip=False)
add("geo", fn="intersect_line_plane", a=[0, 0, 1e6], b=[0, 0, 2e6], co=[0, 0, 0], no=[0, 0, 1], noflip=False)
T = [[0, 0, 0], [1, 0, 0], [0, 1, 0]]
for i in range(40):
    o = rv(2); d = rv(1)
    add("geo", fn="intersect_ray_tri", tri=T, ray=d, orig=o, clip=bool(i % 2))
for s in (1, 1e3, 1e6, 1e-3):
    tri = [[x * s for x in v] for v in T]
    add("geo", fn="intersect_ray_tri", tri=tri, ray=[0, 0, -1], orig=[0.25 * s, 0.25 * s, 3], clip=True)
    add("geo", fn="intersect_ray_tri", tri=tri, ray=[0, 0, -1], orig=[0.5 * s, 0.5 * s, 3], clip=True)  # edge
    add("geo", fn="intersect_ray_tri", tri=tri, ray=[0, 0, -1], orig=[0, 0, 3], clip=True)  # vertex
    add("geo", fn="intersect_ray_tri", tri=tri, ray=[1, 0, 0], orig=[0, 0, 3], clip=False)  # parallel
add("geo", fn="intersect_ray_tri", tri=[[0, 0, 0]] * 3, ray=[0, 0, -1], orig=[0, 0, 1], clip=True)
for i in range(40):
    p = rv(1.5, 3)
    add("geo", fn="intersect_point_tri", p=p, tri=T)
    add("geo", fn="closest_point_on_tri", p=p, tri=[[0, 0, 0], [2, 0, 0], [0, 2, 1]])
for i in range(30):
    add("geo", fn="intersect_line_line", v=[rv(3) for _ in range(4)])
add("geo", fn="intersect_line_line", v=[[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0]])
add("geo", fn="intersect_line_line", v=[[0, 0, 0], [1, 0, 0], [0.5, -1, 0], [0.5, 1, 0]])
add("geo", fn="intersect_line_line", v=[[0, 0, 0], [1, 0, 0], [0.5, -1, 1], [0.5, 1, 1]])
for i in range(20):
    add("geo", fn="intersect_line_line_2d", v=[rv(3, 2) for _ in range(4)])
for (pa, ra, pb, rb) in (([0, 0], 1, [1.5, 0], 1), ([0, 0], 1, [2, 0], 1), ([0, 0], 1, [3, 0], 1), ([0, 0], 1, [0, 0], 1), ([0, 0], 2, [0.5, 0], 1),
                         ([0, 0], 1, [1, 1], 0.5), ([0, 0], 1e3, [1e3, 0], 1e3), ([0, 0], 1e6, [1e6, 1e6], 1e6), ([0, 0], 0, [0, 0], 0), ([0, 0], -1, [1, 0], 1), ([0, 0], 1, [0.001, 0], 1)):
    add("geo", fn="intersect_sphere_sphere_2d", pa=pa, ra=ra, pb=pb, rb=rb)
for i in range(12):
    add("geo", fn="intersect_line_sphere", a=rv(3), b=rv(3), c=rv(1), r=round(abs(rnd()) * 2 + 0.1, 3), clip=bool(i % 2))
for i in range(30):
    add("geo", fn="area_tri", v=[rv(3) for _ in range(3)])
    add("geo", fn="normal", v=[rv(3) for _ in range(3)])
    add("geo", fn="normal", v=[rv(3) for _ in range(4)])
    add("geo", fn="distance_point_to_plane", p=rv(5), co=rv(1), no=rv(1))
    add("geo", fn="volume_tetrahedron", v=[rv(3) for _ in range(4)])
    add("geo", fn="barycentric_transform", p=rv(1, 3), a=[rv(2) for _ in range(3)], b=[rv(2) for _ in range(3)])
for s in (1e-6, 1e3, 1e6):
    v = [[0, 0, 0], [s, 0, 0], [0, s, 0], [0, 0, s]]
    add("geo", fn="volume_tetrahedron", v=v); add("geo", fn="area_tri", v=v[:3]); add("geo", fn="normal", v=v[:3])
add("geo", fn="area_tri", v=[[0, 0, 0], [1, 1, 1], [2, 2, 2]]); add("geo", fn="normal", v=[[0, 0, 0], [1, 1, 1], [2, 2, 2]])
add("geo", fn="distance_point_to_plane", p=[1, 2, 3], co=[0, 0, 0], no=[0, 0, 0])
for i in range(20):
    add("geo", fn="intersect_point_line", p=rv(2), a=rv(1), b=rv(1))
    add("geo", fn="intersect_plane_plane", a_co=rv(1), a_no=rv(1), b_co=rv(1), b_no=rv(1))
    add("geo", fn="intersect_point_quad_2d", p=rv(1.5, 2), q=[[0, 0], [1, 0], [1, 1], [0, 1]])
    add("geo", fn="intersect_tri_tri_2d", a=[rv(1, 2) for _ in range(3)], b=[rv(1, 2) for _ in range(3)])
for res in (1, 2, 3, 4, 8, 16, 33, 0, -1):
    for hs in (0.0, 1.0, -1.0):
        add("geo", fn="interpolate_bezier", k1=[0, 0, 0], h1=[1, hs, 0], h2=[2, hs, 0], k2=[3, 0, 0], res=res)
add("geo", fn="interpolate_bezier", k1=[0, 0, 0], h1=[0, 0, 0], h2=[0, 0, 0], k2=[0, 0, 0], res=4)
add("geo", fn="interpolate_bezier", k1=[0, 0, 0], h1=[1e6, 0, 0], h2=[2e6, 0, 0], k2=[3e6, 0, 0], res=5)
# tessellate
sq = [[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0]]
polys = {"square": [sq], "tri": [T], "ccw_rev": [sq[::-1]], "concaveL": [[[0, 0, 0], [2, 0, 0], [2, 1, 0], [1, 1, 0], [1, 2, 0], [0, 2, 0]]],
         "hole": [[[0, 0, 0], [4, 0, 0], [4, 4, 0], [0, 4, 0]], [[1, 1, 0], [1, 3, 0], [3, 3, 0], [3, 1, 0]]],
         "star5": [[[math.cos(k * math.pi / 5) * (1 if k % 2 == 0 else 0.4), math.sin(k * math.pi / 5) * (1 if k % 2 == 0 else 0.4), 0] for k in range(10)]],
         "degenerate_line": [[[0, 0, 0], [1, 0, 0], [2, 0, 0]]], "two": [sq, [[x + 3, y, z] for x, y, z in sq]],
         "large": [[[x * 1e6, y * 1e6, 0] for x, y, z in sq]], "tiny": [[[x * 1e-6, y * 1e-6, 0] for x, y, z in sq]]}
for k in (5, 8, 16, 64):
    polys["ngon%d" % k] = [[[math.cos(2 * math.pi * j / k), math.sin(2 * math.pi * j / k), 0] for j in range(k)]]
for name, p in polys.items(): add("geo", fn="tessellate_polygon", name=name, polys=p)
for name, n in (("circle", 12), ("line", 5), ("dup", 4), ("grid", 4)):
    if name == "circle": pts = [[math.cos(2 * math.pi * j / n) * (1 + 0.5 * (j % 2)), math.sin(2 * math.pi * j / n) * (1 + 0.5 * (j % 2))] for j in range(n)]
    elif name == "line": pts = [[j, j] for j in range(n)]
    elif name == "dup": pts = [[0, 0], [0, 0], [1, 0], [0, 1]]
    else: pts = [[i, j] for i in range(n) for j in range(n)]
    for s in (1, 1e3, 1e-3):
        add("geo", fn="convex_hull_2d", name=name, pts=[[x * s, y * s] for x, y in pts])
for i in range(10):
    add("geo", fn="convex_hull_2d", name="rand", pts=[rv(2, 2) for _ in range(20)])
for i in range(12):
    add("geo", fn="box_pack_2d", boxes=[[round(abs(rnd()) * 3 + 0.2, 2), round(abs(rnd()) * 3 + 0.2, 2)] for _ in range(3 + i)])
add("geo", fn="box_pack_2d", boxes=[[1, 1]] * 9); add("geo", fn="box_pack_2d", boxes=[[1, 1]]); add("geo", fn="box_pack_2d", boxes=[]); add("geo", fn="box_pack_2d", boxes=[[0, 0], [1, 1]])
for i in range(8):
    add("geo", fn="box_fit_2d", pts=[rv(2, 2) for _ in range(8)])
dpts = {"square_c": [[0, 0], [1, 0], [1, 1], [0, 1], [0.5, 0.5]], "grid3": [[i, j] for i in range(3) for j in range(3)],
        "line": [[0, 0], [1, 0], [2, 0]], "tri": [[0, 0], [1, 0], [0, 1]], "rand12": [rv(1, 2) for _ in range(12)], "cocirc": [[1, 0], [0, 1], [-1, 0], [0, -1]],
        "big": [[x * 1e6, y * 1e6] for x, y in [[0, 0], [1, 0], [0, 1], [1, 1], [0.4, 0.6]]]}
for name, p in dpts.items():
    for ot in range(0, 5):
        add("geo", fn="delaunay_2d_cdt", name=name, pts=p, edges=[], faces=[], otype=ot, eps=1e-6)
add("geo", fn="delaunay_2d_cdt", name="constrained", pts=[[0, 0], [2, 0], [2, 2], [0, 2], [1, 0.1], [1, 1.9]], edges=[[4, 5]], faces=[], otype=1, eps=1e-6)
add("geo", fn="delaunay_2d_cdt", name="face", pts=[[0, 0], [2, 0], [2, 2], [0, 2], [1, 1]], edges=[], faces=[[0, 1, 2, 3]], otype=2, eps=1e-6)
add("geo", fn="points_in_planes", planes=[[1, 0, 0, 1], [-1, 0, 0, 1], [0, 1, 0, 1], [0, -1, 0, 1], [0, 0, 1, 1], [0, 0, -1, 1]])
# kdtree / bvh
for n in (3, 5):
    for spacing in (1.0, 1e3, 1e-3):
        for q in ([0.2, 0.3, 0.1], [0, 0, 0], [100, 100, 100], [n / 2.0, n / 2.0, n / 2.0]):
            qq = [x * spacing for x in q]
            add("kd", n=n, spacing=spacing, q=qq, k=4, rad=1.5 * spacing)
for n in (1, 2, 4, 8):
    for ng in (1, 3, 5):
        add("kd", n=ng, spacing=1.0, q=[0.5, 0.5, 0.5], k=n, rad=0.0)
        add("kd", n=ng, spacing=1.0, q=[0.5, 0.5, 0.5], k=n, rad=-1.0)
for kind in ("grid", "cube", "uvsphere", "cone"):
    for sc in (1.0, 1e3, 1e-3):
        for ray in ([0, 0, -1], [1, 1, 0], [0, 0, 1]):
            add("bvh", kind=kind, scale=sc, orig=[0.1 * sc, 0.2 * sc, 5 * sc], ray=ray, near=[0.3 * sc, 0.3 * sc, 0.3 * sc], dist=1e6)
        add("bvh", kind=kind, scale=sc, orig=[0, 0, 5 * sc], ray=[0, 0, -1], near=[0, 0, 0], dist=2 * sc)
# color
for rgb in ([0, 0, 0], [1, 1, 1], [1, 0, 0], [0, 1, 0], [0, 0, 1], [0.5, 0.5, 0.5], [0.2, 0.4, 0.6], [0.9, 0.1, 0.5], [2.0, 1.0, 0.5], [-0.5, 0.5, 1.5], [1e-4, 1e-3, 1e-2], [1e3, 1e3, 1e3]):
    add("color", rgb=rgb)
for k in range(30): add("color", rgb=[round(abs(rnd()), 3) for _ in range(3)])
for h in (0, 0.1, 0.25, 0.5, 0.75, 1.0, 1.5, -0.25):
    for s, v in ((1, 1), (0.5, 0.5), (0, 1), (1, 0), (2, 1)): add("color_hsv", hsv=[h, s, v])
for ypos in range(0, 6):
    add("color_yiq", yiq=[0.5, (ypos - 2.5) * 0.2, (2.5 - ypos) * 0.1])
# matrix
def rot(ang, ax):
    return ang, ax
for i in range(40):
    add("matrix", loc=rv(3), eul=rv(3.14), scale=[round(abs(rnd()) * 2 + 0.1, 3) for _ in range(3)], order=["XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX"][i % 6])
for sc in ([1, 1, 1], [1e3, 1e3, 1e3], [1e-3, 1e-3, 1e-3], [-1, 1, 1], [0, 1, 1], [1e6, 1, 1e-6], [-1, -1, -1]):
    add("matrix", loc=[1, 2, 3], eul=[0.3, 0.4, 0.5], scale=sc, order="XYZ")
for e in ([math.pi / 2, 0, 0], [0, math.pi / 2, 0], [0, 0, math.pi / 2], [0, math.pi / 2, math.pi / 2], [math.pi, 0, 0], [1e3, 0, 0], [0, 0, 0]):
    add("matrix", loc=[0, 0, 0], eul=e, scale=[1, 1, 1], order="XYZ")
for i in range(36):
    add("euler", eul=rv(math.pi, 3), order=["XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX"][i % 6])
for o in ["XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX"]:
    for e in ([math.pi / 2, 0.3, 0.2], [0, math.pi / 2, 0], [0, -math.pi / 2, 0.5], [1e3, -1e3, 1e3], [0, 0, 0]):
        add("euler", eul=e, order=o)
for i in range(30):
    add("quat", a=rv(1, 4), b=rv(1, 4), t=[0, 0.25, 0.5, 0.75, 1.0, -0.5, 1.5][i % 7])
add("quat", a=[1, 0, 0, 0], b=[-1, 0, 0, 0], t=0.5); add("quat", a=[0, 0, 0, 0], b=[1, 0, 0, 0], t=0.5); add("quat", a=[1, 0, 0, 0], b=[1, 0, 0, 0], t=0.3)
add("quat", a=[1e3, 0, 0, 0], b=[0, 1e3, 0, 0], t=0.5)
for i in range(40):
    add("vec", a=rv(3), b=rv(3), n=[0, 0, 1] if i % 2 else rv(1), t=[0, 0.3, 0.5, 1.0, 2.0, -1.0][i % 6], eta=[0.5, 1.0, 1.5, 2.0][i % 4])
for a, b in (([0, 0, 0], [1, 0, 0]), ([1, 0, 0], [-1, 0, 0]), ([1, 0, 0], [1, 0, 0]), ([1e6, 0, 0], [0, 1e6, 0]), ([1e-9, 0, 0], [0, 1, 0]), ([1, 2, 3], [0, 0, 0])):
    add("vec", a=a, b=b, n=[0, 0, 1], t=0.5, eta=1.5)
# decimate / simplify
for sub in (4, 8, 16, 32):
    for ratio in (1.0, 0.9, 0.75, 0.5, 0.25, 0.1, 0.01, 0.0):
        add("decimate", mode="COLLAPSE", sub=sub, ratio=ratio, tri=False)
    for ratio in (0.5, 0.2): add("decimate", mode="COLLAPSE", sub=sub, ratio=ratio, tri=True)
    for it in (0, 1, 2): add("decimate", mode="UNSUBDIV", sub=sub, iterations=it)
    for ang in (0.0, 0.1, 0.5, 1.5707963): add("decimate", mode="DISSOLVE", sub=sub, angle=ang)
for kind in ("sphere", "cube", "torus"):
    for ratio in (0.7, 0.3, 0.05): add("decimate", mode="COLLAPSE", kind=kind, sub=0, ratio=ratio, tri=False)
    add("decimate", mode="DISSOLVE", kind=kind, sub=0, angle=0.3)
# curves
for ctype in ("BEZIER", "NURBS", "POLY"):
    for res in (1, 2, 4, 12, 64):
        for cyc in (False, True):
            add("curve", ctype=ctype, res=res, cyclic=cyc, bevel=0.0, extrude=0.0, bres=0, fill="FULL", npts=4)
    for bevel, ext, bres, fill in ((0.1, 0.0, 0, "FULL"), (0.1, 0.0, 3, "FULL"), (0.0, 0.2, 0, "FULL"), (0.05, 0.1, 2, "BOTH"), (0.1, 0.0, 2, "FRONT"), (0.1, 0.0, 2, "BACK"), (1e3, 0.0, 1, "FULL"), (1e-6, 0.0, 1, "FULL")):
        for cyc in (False, True):
            add("curve", ctype=ctype, res=6, cyclic=cyc, bevel=bevel, extrude=ext, bres=bres, fill=fill, npts=5)
    for npts in (2, 3, 6, 10): add("curve", ctype=ctype, res=8, cyclic=False, bevel=0.0, extrude=0.0, bres=0, fill="FULL", npts=npts)
for res in (1, 4, 16):
    for fill in ("NONE", "BOTH", "FRONT", "BACK"):
        add("curve2d", res=res, fill=fill, ext=0.3, dim="2D")
    add("curve2d", res=res, fill="BOTH", ext=0.0, dim="3D")
for oo in ("BEZIER", "NURBS"):
    for ou in (2, 3, 4, 5):
        add("curve", ctype=oo, res=6, cyclic=False, bevel=0.0, extrude=0.0, bres=0, fill="FULL", npts=6, order=ou)
for ctype in ("BEZIER", "NURBS"):
    for tw in ("MINIMUM", "Z_UP", "TANGENT"):
        add("curve", ctype=ctype, res=5, cyclic=False, bevel=0.1, extrude=0.0, bres=2, fill="FULL", npts=5, twist=tw)
if __name__ == "__main__":
    from d8common import write_cases
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_algos.jsonl")
    print(write_cases(out, cases))
