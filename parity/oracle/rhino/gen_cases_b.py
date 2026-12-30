#!/usr/bin/env python3
"""Deterministic generator of the SECOND Rhino oracle corpus (cases_b.jsonl).

Same contract as gen_cases.py: every case is authored here from closed forms and parameter sweeps that we wrote; nothing comes from
Rhino samples, templates or help examples. A case is language-neutral: the Rhino runner (run_rhino_b.py) and the Dino 8 runner
(dino8-kernel/tests/extra/oracle_rhino.cpp, set "b") interpret the same record.

Record: {"id","op","args","measure","family"}. Families are NEW relative to cases.jsonl (ids carry a "B" prefix so the two corpora never
collide): NURBS curve and surface evaluation, knot insertion and removal, degree elevation, rebuild and fit tolerances, trimmed planar
faces and splits, surface offsets, lofts and sweeps with options, mesh from brep with fixed settings, mesh Booleans, SubD basics,
closest point and intersection sweeps, units conversion, and tolerance edge cases (tangent, near-tangent, degenerate, large and tiny scale).

NURBS specs are fully explicit (degree, control points, weights, knot vector in the open-curve convention: count = ctrl + degree - 1),
so no program has to guess a default knot layout.
"""
import argparse, itertools, json, math, sys

S2 = math.sqrt(2.0) / 2.0


def r9(x):
    return float("%.12g" % x)


# --------------------------------------------------------------------------- NURBS spec builders
def clamped_knots(n, deg):
    """Clamped uniform knot vector, open-curve convention (len = n + deg - 1)."""
    k = n - deg  # number of spans
    return [0.0] * deg + [float(i) for i in range(1, k)] + [float(k)] * deg


def check_knots(n, deg, kn):
    assert len(kn) == n + deg - 1, (n, deg, len(kn))


def curve(deg, pts, weights=None, knots=None):
    n = len(pts)
    kn = knots if knots is not None else clamped_knots(n, deg)
    check_knots(n, deg, kn)
    c = {"degree": deg, "pts": [[r9(v) for v in p] for p in pts], "knots": [r9(v) for v in kn]}
    if weights is not None:
        assert len(weights) == n
        c["weights"] = [r9(w) for w in weights]
    return c


def wave_pts(n, shape):
    if shape == "sine":
        return [[i * 1.0, 1.5 * math.sin(0.9 * i), 0.0] for i in range(n)]
    if shape == "helix":
        return [[2.0 * math.cos(0.8 * i), 2.0 * math.sin(0.8 * i), 0.35 * i] for i in range(n)]
    if shape == "zigzag":
        return [[i * 1.0, (-1.0) ** i * 0.8, 0.1 * i] for i in range(n)]
    raise ValueError(shape)


def quarter_arc(r):  # exact rational quadratic quarter circle
    return curve(2, [[r, 0, 0], [r, r, 0], [0, r, 0]], [1.0, S2, 1.0])


def shifted(c, dx, dy, dz):
    d = dict(c)
    d["pts"] = [[r9(p[0] + dx), r9(p[1] + dy), r9(p[2] + dz)] for p in c["pts"]]
    return d


def scaled(c, s):
    d = dict(c)
    d["pts"] = [[r9(v * s) for v in p] for p in c["pts"]]
    d["knots"] = [r9(k) for k in c["knots"]]
    return d


def grid_surface(du, dv, nu, nv, fn):
    """Height-field style NURBS surface: control net (i,j) = (x_i, y_j, fn(x_i,y_j)), clamped uniform knots."""
    pts = [[r9(i * 1.0), r9(j * 1.0), r9(fn(i, j))] for i in range(nu) for j in range(nv)]  # u-major
    return {"degu": du, "degv": dv, "nu": nu, "nv": nv, "pts": pts,
            "ku": [r9(k) for k in clamped_knots(nu, du)], "kv": [r9(k) for k in clamped_knots(nv, dv)]}


SURF_FN = {
    "flat": lambda i, j: 0.0,
    "tilt": lambda i, j: 0.3 * i + 0.1 * j,
    "wave": lambda i, j: 0.6 * math.sin(0.8 * i) * math.cos(0.7 * j),
    "saddle": lambda i, j: 0.15 * (i - 2.0) * (j - 2.0),
}

M_SOLID = ["area", "volume", "bbox", "valid", "solid", "faces", "edges", "vertices", "euler"]
M_SHELL = ["area", "bbox", "valid", "faces", "edges", "vertices"]
M_CRV = ["length", "bbox", "degree", "ctrlpts"]


def prim(kind, move=(0, 0, 0), **dims):
    d = {"prim": kind, "move": list(move)}
    d.update(dims)
    return d


def cases():
    out = []
    ctr = {}

    def add(fam_code, op, args, measure, family):
        ctr[fam_code] = ctr.get(fam_code, 0) + 1
        out.append({"id": f"B-{fam_code}-{ctr[fam_code]:04d}", "op": op, "args": args, "measure": measure, "family": family})

    FR5 = [0.0, 0.2, 0.5, 0.77, 1.0]

    # ===== 1. curve evaluation: degree 1..5 x control counts x shapes ==============================================
    for deg in range(1, 6):
        for extra in (1, 3, 6):
            n = deg + extra
            for shape in ("sine", "helix", "zigzag"):
                add("CVEV", "crv_eval", {"curve": curve(deg, wave_pts(n, shape)), "fracs": FR5}, ["points", "d1", "domain"], "curve_eval")
    # rational quarter circles: closed forms r*(cos,sin)
    for r in (0.5, 1.0, 3.0, 25.0):
        add("CVEV", "crv_eval", {"curve": quarter_arc(r), "fracs": FR5}, ["points", "d1", "domain"], "curve_eval")
        add("CVEV", "crv_props", {"curve": quarter_arc(r)}, ["length", "bbox", "degree", "ctrlpts", "rational", "closed"], "curve_eval")
    # weight sweep on one quadratic: weight of the middle point
    for w in (0.1, 0.5, 1.0, 2.0, 10.0):
        c = curve(2, [[0, 0, 0], [1, 2, 0], [3, 0, 0]], [1.0, w, 1.0])
        add("CVEV", "crv_eval", {"curve": c, "fracs": FR5}, ["points", "d1", "domain"], "curve_eval")
        add("CVEV", "crv_props", {"curve": c}, ["length", "bbox", "rational"], "curve_eval")
    # multiple interior knots (C0 / C1 corners inside one degree-3 curve)
    for mult in (1, 2, 3):
        kn = [0.0] * 3 + [1.0] * mult + [2.0] * 3
        n = len(kn) - 3 + 1
        c = curve(3, wave_pts(n, "sine"), None, kn)
        add("CVEV", "crv_eval", {"curve": c, "fracs": FR5}, ["points", "d1", "domain"], "curve_eval")
        add("CVEV", "crv_props", {"curve": c}, ["length", "bbox", "ctrlpts"], "curve_eval")
    # length / bbox of the same families
    for deg in range(1, 6):
        for shape in ("sine", "helix"):
            add("CVEV", "crv_props", {"curve": curve(deg, wave_pts(deg + 4, shape))}, M_CRV + ["closed"], "curve_eval")
    # large offset (far from the origin) and tiny / huge scale
    base = curve(3, wave_pts(7, "sine"))
    for off in (0.0, 1e3, 1e6, 1e8):
        add("CVEV", "crv_props", {"curve": shifted(base, off, -off, off / 2)}, ["length", "bbox", "ctrlpts"], "curve_eval")
        add("CVEV", "crv_eval", {"curve": shifted(base, off, -off, off / 2), "fracs": FR5}, ["points", "domain"], "curve_eval")
    for s in (1e-4, 1e-2, 1e2, 1e4):
        add("CVEV", "crv_props", {"curve": scaled(base, s)}, ["length", "bbox", "ctrlpts"], "curve_eval")

    # ===== 2. knot insertion ==========================================================================================
    KFR = [0.0, 0.05, 0.25, 1 / 3, 0.5, 0.6, 0.95, 1.0]
    for deg in (2, 3, 4):
        c = curve(deg, wave_pts(deg + 4, "sine"))
        for f in KFR:
            for m in (1, 2):
                add("KNIN", "knot_insert", {"curve": c, "frac": r9(f), "mult": m}, ["ctrlpts", "knotcount", "length", "bbox", "maxdev"], "knot_edit")
    # rational input and mid-multiplicity input
    for f in (0.3, 0.5, 0.9):
        add("KNIN", "knot_insert", {"curve": quarter_arc(2.0), "frac": f, "mult": 1}, ["ctrlpts", "knotcount", "length", "bbox", "maxdev"], "knot_edit")
    # inserting at an existing interior knot (parameter equal to a knot): fraction of an interior knot of the uniform deg-3 n=8 curve
    c8 = curve(3, wave_pts(8, "sine"))
    for kfrac in (1 / 5, 2 / 5, 3 / 5, 4 / 5):
        for m in (1, 2, 3):
            add("KNIN", "knot_insert", {"curve": c8, "frac": r9(kfrac), "mult": m}, ["ctrlpts", "knotcount", "length", "maxdev"], "knot_edit")
    # ===== 3. knot removal (exact after an insertion, and tolerance sweep on an original knot) =========================
    for deg in (2, 3, 4):
        c = curve(deg, wave_pts(deg + 5, "sine"))
        for f in (0.25, 0.5, 0.7):
            add("KNRM", "knot_remove", {"curve": c, "pre_insert": [{"frac": f, "mult": 1}], "tol": 1e-9, "min_mult": 1, "max_mult": 1},
                ["ok", "ctrlpts", "knotcount", "maxdev"], "knot_edit")
    for tol in (1e-9, 1e-6, 1e-3, 1e-1, 1.0, 10.0):
        for shape in ("sine", "zigzag"):
            c = curve(3, wave_pts(9, shape))
            add("KNRM", "knot_remove", {"curve": c, "pre_insert": [], "tol": tol, "min_mult": 1, "max_mult": 3},
                ["ok", "ctrlpts", "knotcount", "maxdev"], "knot_edit")
    # a curve that is a straight line carried by many knots: all interior knots are removable at any tolerance
    line = curve(3, [[i, 0.5 * i, 0.0] for i in range(9)])
    for tol in (1e-9, 1e-3):
        add("KNRM", "knot_remove", {"curve": line, "pre_insert": [], "tol": tol, "min_mult": 1, "max_mult": 3},
            ["ok", "ctrlpts", "knotcount", "maxdev"], "knot_edit")

    # ===== 4. degree elevation =========================================================================================
    for deg in (1, 2, 3, 4):
        for extra in (1, 4):
            for target in range(deg - 1, 7):
                if target < 1:
                    continue
                c = curve(deg, wave_pts(deg + extra, "helix"))
                add("DGEL", "degree_elevate", {"curve": c, "target": target}, ["ok", "degree", "ctrlpts", "length", "bbox", "maxdev"], "degree_edit")
    for target in (2, 3, 5):
        add("DGEL", "degree_elevate", {"curve": quarter_arc(1.5), "target": target}, ["ok", "degree", "ctrlpts", "length", "maxdev"], "degree_edit")

    # ===== 5. rebuild and fit (deviation is a measured number, compared with a one-sided class) ========================
    src = curve(3, wave_pts(10, "sine"))
    for cnt in (4, 6, 10, 16, 30):
        for deg in (2, 3, 5):
            if cnt <= deg:
                continue
            add("RBLD", "crv_rebuild", {"curve": src, "count": cnt, "degree": deg}, ["ok", "degree", "ctrlpts", "length", "bbox", "maxdev"], "rebuild_fit")
    for sh in ("helix", "zigzag"):
        for cnt in (5, 9, 20):
            add("RBLD", "crv_rebuild", {"curve": curve(3, wave_pts(12, sh)), "count": cnt, "degree": 3}, ["ok", "degree", "ctrlpts", "length", "maxdev"], "rebuild_fit")
    dense = curve(1, [[0.25 * i, math.sin(0.25 * i), 0.0] for i in range(41)])  # polyline of 41 points (degree 1)
    for tol in (1e-4, 1e-3, 1e-2, 1e-1, 0.5):
        for deg in (2, 3, 5):
            add("FITC", "crv_fit", {"curve": dense, "degree": deg, "fit_tol": tol, "angle_tol": 0.0872664626}, ["ok", "degree", "ctrlpts", "length", "maxdev"], "rebuild_fit")
    # ===== 6. surface evaluation ========================================================================================
    UV = [[0.0, 0.0], [0.5, 0.5], [1.0, 1.0], [0.25, 0.75], [0.9, 0.1]]
    for name, fn in SURF_FN.items():
        for du, dv in ((1, 1), (2, 2), (3, 3), (2, 3)):
            nu, nv = du + 3, dv + 3
            srf = grid_surface(du, dv, nu, nv, fn)
            add("SREV", "srf_eval", {"surface": srf, "uv": UV}, ["points", "normals", "domain"], "surface_eval")
            add("SREV", "srf_props", {"surface": srf}, ["area", "bbox", "ctrlpts", "degreeu", "degreev"], "surface_eval")
    for r in (1.0, 4.0):  # rational cylinder quarter patch via revolve of a line, closed form
        add("SREV", "srf_cyl_patch", {"r": r, "h": 3.0, "angle_deg": 90.0, "uv": UV}, ["points", "normals", "area", "bbox"], "surface_eval")
        add("SREV", "srf_cyl_patch", {"r": r, "h": 3.0, "angle_deg": 270.0, "uv": UV}, ["points", "normals", "area", "bbox"], "surface_eval")
    # ===== 7. surface knot insertion, degree elevation, rebuild ========================================================
    for name in ("wave", "saddle"):
        srf = grid_surface(3, 3, 6, 6, SURF_FN[name])
        for direction in ("u", "v"):
            for f in (0.15, 0.5, 0.85):
                add("SRKN", "srf_knot_insert", {"surface": srf, "dir": direction, "frac": f, "mult": 1}, ["ctrlpts_u", "ctrlpts_v", "area", "maxdev"], "surface_edit")
            for target in (3, 4, 5):
                add("SRKN", "srf_degree_elevate", {"surface": srf, "dir": direction, "target": target}, ["ok", "degreeu", "degreev", "ctrlpts_u", "ctrlpts_v", "area", "maxdev"], "surface_edit")
    for name in ("wave", "tilt"):
        srf = grid_surface(3, 3, 7, 7, SURF_FN[name])
        for pu, pv, d in ((4, 4, 3), (6, 6, 3), (10, 10, 3), (5, 8, 2), (8, 5, 2)):
            add("SRKN", "srf_rebuild", {"surface": srf, "count_u": pu, "count_v": pv, "degree": d}, ["ok", "ctrlpts_u", "ctrlpts_v", "area", "maxdev"], "surface_edit")
    # ===== 8. trimmed planar faces and splits ==========================================================================
    for R in (3.0, 10.0):
        for ratio in (0.1, 0.5, 0.9, 0.999, 1.0, 1.001):
            add("TRIM", "planar_holes", {"outer": {"kind": "circle", "r": R}, "holes": [{"kind": "circle", "r": R * ratio, "cx": 0.0, "cy": 0.0}]}, M_SHELL, "trim")
    for nh in (1, 2, 3, 4):
        holes = [{"kind": "circle", "r": 0.6, "cx": 2.0 * (i - (nh - 1) / 2.0), "cy": 0.0} for i in range(nh)]
        add("TRIM", "planar_holes", {"outer": {"kind": "rect", "w": 10.0, "h": 4.0}, "holes": holes}, M_SHELL, "trim")
    for shift in (0.0, 1.0, 2.0, 2.4, 2.5, 2.6, 3.0, 6.0):  # hole inside, tangent (2.5), straddling, outside the rectangle half-width 3
        add("TRIM", "planar_holes", {"outer": {"kind": "rect", "w": 6.0, "h": 6.0}, "holes": [{"kind": "circle", "r": 0.5, "cx": shift, "cy": 0.0}]}, M_SHELL, "trim")
    for gap in (0.5, 1.0, 1.0 + 1e-9, 1.2, 1.5, 2.0):  # two holes radius 1, centre distance 2*(1)+gap-1... tangent at gap=1.0
        add("TRIM", "planar_holes", {"outer": {"kind": "rect", "w": 12.0, "h": 6.0},
                                     "holes": [{"kind": "circle", "r": 1.0, "cx": -1.0 - gap / 2.0, "cy": 0.0}, {"kind": "circle", "r": 1.0, "cx": 1.0 + gap / 2.0, "cy": 0.0}]}, M_SHELL, "trim")
    # plane z = base + f*H cutting a box (z 0..2), cylinder (z 0..5) and sphere (centre origin, z -3..3); f=0 and f=1 are coplanar or tangent
    for shape, base, H in ((prim("box", dx=4, dy=3, dz=2), 0.0, 2.0), (prim("cylinder", r=2, h=5), 0.0, 5.0), (prim("sphere", r=3), -3.0, 6.0)):
        for f in (-0.1, 0.0, 0.001, 0.25, 0.5, 0.75, 0.999, 1.0, 1.1):
            add("SPLT", "split_plane", {"shape": shape, "z": r9(base + f * H)}, ["pieces", "area", "faces"], "trim")
    # ===== 9. surface offsets ==========================================================================================
    dists = [-5.0, -1.0, -0.25, -1e-3, 1e-3, 0.25, 1.0, 5.0]
    for d in dists:
        add("SOFF", "srf_offset", {"kind": "plane", "w": 4.0, "h": 3.0, "dist": d}, ["ok", "area", "bbox"], "surface_offset")
        for r in (2.0, 3.0):
            add("SOFF", "srf_offset", {"kind": "cyl", "r": r, "h": 2.0, "angle_deg": 120.0, "dist": d}, ["ok", "area", "bbox"], "surface_offset")
        add("SOFF", "srf_offset", {"kind": "sphere_cap", "r": 2.0, "angle_deg": 60.0, "dist": d}, ["ok", "area", "bbox"], "surface_offset")
    for d in (-0.5, -0.1, 0.1, 0.5):
        for name in ("wave", "saddle"):
            add("SOFF", "srf_offset", {"kind": "net", "surface": grid_surface(3, 3, 6, 6, SURF_FN[name]), "dist": d}, ["ok", "area", "bbox", "ctrlpts_u"], "surface_offset")
    # ===== 10. lofts with options ======================================================================================
    LT = ["Normal", "Loose", "Tight", "Straight", "Uniform", "Developable"]
    radii_sets = [(2.0, 2.0, 2.0), (1.0, 2.0, 1.0), (3.0, 2.0, 1.0), (1.0, 1.0, 3.0), (2.0, 0.5, 2.0)]
    for lt in LT:
        for rs in radii_sets:
            add("LOFT", "loft_options", {"sections": [{"kind": "circle", "r": r, "z": z} for r, z in zip(rs, (0.0, 2.0, 5.0))], "loft_type": lt, "closed": False, "cap": False},
                ["ok", "area", "valid", "faces", "bbox"], "loft_sweep")
    for lt in LT[:5]:
        add("LOFT", "loft_options", {"sections": [{"kind": "circle", "r": 2.0, "z": 0.0}, {"kind": "square", "s": 3.0, "z": 3.0}], "loft_type": lt, "closed": False, "cap": True},
            ["ok", "area", "valid", "faces", "bbox"], "loft_sweep")
    for lt in LT[:5]:
        add("LOFT", "loft_options", {"sections": [{"kind": "circle", "r": 2.0, "z": z} for z in (0.0, 1.5, 3.0, 4.5)], "loft_type": lt, "closed": True, "cap": False},
            ["ok", "area", "valid", "faces", "bbox"], "loft_sweep")
    # ===== 11. sweeps and pipes ========================================================================================
    for L in (2.0, 7.5):
        for r in (0.1, 0.5, 1.0):
            for capk in ("None", "Flat", "Round"):
                add("PIPE", "pipe", {"rail": {"kind": "line", "len": L}, "radius": r, "cap": capk}, ["ok", "area", "valid", "faces", "bbox"], "loft_sweep")
    for ang in (45.0, 90.0, 180.0, 300.0):
        for r in (0.25, 0.75):
            add("PIPE", "pipe", {"rail": {"kind": "arc", "R": 4.0, "angle_deg": ang}, "radius": r, "cap": "Flat"}, ["ok", "area", "valid", "faces", "bbox"], "loft_sweep")
    for r in (0.25, 0.5, 1.5, 3.9, 4.0, 4.1):  # pipe radius against arc radius 4: self-overlap at the centreline radius
        add("PIPE", "pipe", {"rail": {"kind": "arc", "R": 4.0, "angle_deg": 270.0}, "radius": r, "cap": "None"}, ["ok", "area", "valid", "faces"], "loft_sweep")
    for ang in (170.0, 120.0, 90.0, 60.0):  # polyline rail with a corner of this interior angle
        add("PIPE", "pipe", {"rail": {"kind": "corner", "len": 4.0, "interior_deg": ang}, "radius": 0.5, "cap": "Flat"}, ["ok", "area", "valid", "faces"], "loft_sweep")
    for prof in ({"kind": "circle", "r": 0.5}, {"kind": "rect", "w": 1.0, "h": 0.5}):
        for rail in ({"kind": "line", "len": 5.0}, {"kind": "arc", "R": 4.0, "angle_deg": 90.0}, {"kind": "corner", "len": 4.0, "interior_deg": 120.0}):
            for closed in (False, True):
                add("SWP1", "sweep1", {"rail": rail, "profile": prof, "closed": closed, "cap": True}, ["ok", "area", "volume", "valid", "faces"], "loft_sweep")
    # ===== 12. mesh from brep with fixed settings =====================================================================
    mp_sets = [
        {"max_edge": 0.0, "aspect": 6.0, "min_edges": 0, "simple_planes": False, "refine": True},
        {"max_edge": 1.0, "aspect": 0.0, "min_edges": 0, "simple_planes": False, "refine": True},
        {"max_edge": 0.5, "aspect": 0.0, "min_edges": 8, "simple_planes": False, "refine": True},
        {"max_edge": 2.0, "aspect": 0.0, "min_edges": 0, "simple_planes": True, "refine": False},
        {"max_edge": 0.25, "aspect": 0.0, "min_edges": 0, "simple_planes": True, "refine": True},
    ]
    for shape in (prim("box", dx=4, dy=3, dz=2), prim("sphere", r=2), prim("cylinder", r=1.5, h=4), prim("cone", r=2, h=3), prim("torus", R=4, r=1)):
        for mp in mp_sets:
            add("MSHB", "mesh_brep", {"shape": shape, "mp": mp}, ["area", "volume", "closed", "valid", "mesh_vertices", "mesh_faces"], "mesh_from_brep")
    # ===== 13. mesh primitives (counts exact by construction) and mesh Booleans ======================================
    for nx, ny, nz in itertools.product((1, 2, 3), (1, 2), (1, 4)):
        add("MSHP", "mesh_box", {"dx": 2.0, "dy": 3.0, "dz": 4.0, "nx": nx, "ny": ny, "nz": nz}, ["area", "volume", "closed", "valid", "mesh_vertices", "mesh_faces", "euler"], "mesh_prim")
    for xc, yc in ((4, 2), (8, 4), (16, 8), (32, 16)):
        add("MSHP", "mesh_sphere", {"r": 2.0, "xcount": xc, "ycount": yc}, ["area", "volume", "closed", "valid", "mesh_vertices", "mesh_faces"], "mesh_prim")
    for around, vert in ((6, 1), (12, 1), (12, 4), (32, 2)):
        add("MSHP", "mesh_cylinder", {"r": 1.5, "h": 4.0, "around": around, "vertical": vert, "cap": True}, ["area", "volume", "closed", "valid", "mesh_vertices", "mesh_faces"], "mesh_prim")
    bb = {"dx": 4.0, "dy": 4.0, "dz": 4.0}
    for bop in ("union", "difference", "intersection"):
        for off in (0.0, 1.0, 2.0, 3.0, 3.99, 4.0, 4.01, 5.0):
            add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": dict(bb, move=[off, off / 2.0, 0.0])},
                ["pieces", "volume", "area", "closed", "mesh_faces"], "mesh_boolean")
        add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": dict(bb, move=[0, 0, 0])}, ["pieces", "volume", "area", "closed"], "mesh_boolean")
        add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": {"dx": 1.0, "dy": 1.0, "dz": 1.0, "move": [1.5, 1.5, 1.5]}}, ["pieces", "volume", "area", "closed"], "mesh_boolean")
        add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": {"dx": 1.0, "dy": 1.0, "dz": 6.0, "move": [1.5, 1.5, -1.0]}}, ["pieces", "volume", "area", "closed"], "mesh_boolean")
        add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": dict(bb, move=[4.0, 4.0, 4.0])}, ["pieces", "volume", "area", "closed"], "mesh_boolean")  # corner contact
        add("MSHX", "mesh_boolean", {"op": bop, "a": dict(bb, move=[0, 0, 0]), "b": dict(bb, move=[4.0, 4.0, 0.0])}, ["pieces", "volume", "area", "closed"], "mesh_boolean")  # edge contact
    # ===== 14. SubD basics ============================================================================================
    for nx, ny, nz in ((1, 1, 1), (2, 2, 2), (3, 2, 1), (4, 4, 4), (1, 1, 5)):
        add("SUBD", "subd_box", {"dx": 2.0, "dy": 2.0, "dz": 2.0, "nx": nx, "ny": ny, "nz": nz}, ["subd_faces", "subd_edges", "subd_vertices", "area", "volume", "valid"], "subd")
    for s in (0.5, 1.0, 4.0, 40.0):
        add("SUBD", "subd_box", {"dx": s, "dy": s, "dz": s, "nx": 1, "ny": 1, "nz": 1}, ["subd_faces", "subd_edges", "subd_vertices", "area", "volume", "valid"], "subd")
    for dx, dy, dz in ((1.0, 2.0, 4.0), (4.0, 1.0, 1.0), (1.0, 1.0, 0.1)):
        add("SUBD", "subd_box", {"dx": dx, "dy": dy, "dz": dz, "nx": 2, "ny": 2, "nz": 2}, ["subd_faces", "subd_edges", "subd_vertices", "area", "volume", "valid"], "subd")
    for level in (1, 2, 3):
        add("SUBD", "subd_subdivide", {"dx": 2.0, "dy": 2.0, "dz": 2.0, "level": level}, ["subd_faces", "subd_edges", "subd_vertices", "area", "volume"], "subd")
    for cnt in (1, 2, 3):
        add("SUBD", "subd_quadsphere", {"r": 2.0, "level": cnt}, ["subd_faces", "subd_edges", "subd_vertices", "area", "volume"], "subd")
    # ===== 15. closest point =========================================================================================
    for r in (2.0,):
        for d in (0.0, 0.5, 1.9, 2.0, 2.1, 5.0, 100.0):
            amb = ["dist"] if d == 0.0 else ["dist", "point"]  # on the axis every circle point is nearest: only the distance is defined
            add("CLPT", "closest_circle", {"r": r, "q": [d, 0.0, 0.0]}, amb, "closest_point")
            add("CLPT", "closest_circle", {"r": r, "q": [d * 0.6, d * 0.8, 1.5]}, amb, "closest_point")
        add("CLPT", "closest_circle", {"r": r, "q": [0.0, 0.0, 0.0]}, ["dist"], "closest_point")  # centre: every point on the circle is nearest
    for q in ([0.0, 0.0, 0.0], [1.0, 2.0, 3.0], [-4.0, 1.0, 0.0], [10.0, -10.0, 5.0], [0.0, 5.0, 1e-9]):
        add("CLPT", "closest_line", {"p0": [-3, 0, 0], "p1": [5, 2, 1], "q": q}, ["dist", "point", "t"], "closest_point")
    for deg in (2, 3, 5):
        c = curve(deg, wave_pts(deg + 4, "sine"))
        for q in ([2.0, 3.0, 0.5], [0.0, -2.0, 0.0], [4.0, 0.0, 0.0], [-3.0, 1.0, 1.0]):
            add("CLPT", "closest_nurbs", {"curve": c, "q": q}, ["dist", "point", "tfrac"], "closest_point")
    for r in (1.0, 5.0):
        for dist in (0.0, 0.001, 0.5, 1.0, 4.9, 5.0, 8.0):
            amb = ["dist"] if dist == 0.0 else ["dist", "point"]  # at the centre every sphere point is nearest
            add("CLPT", "closest_sphere", {"r": r, "q": [0.0, 0.0, dist]}, amb, "closest_point")
            add("CLPT", "closest_sphere", {"r": r, "q": [dist * 0.6, 0.0, dist * 0.8]}, amb, "closest_point")
    for q in ([0.2, 0.2, 5.0], [2.0, 1.0, -3.0], [-1.0, -1.0, 1.0], [4.5, 1.0, 0.5], [2.0, 1.5, 0.5]):
        add("CLPT", "closest_box", {"dx": 4.0, "dy": 3.0, "dz": 2.0, "q": q}, ["dist", "point"], "closest_point")
    for deg in (2, 3):
        srf = grid_surface(deg, deg, deg + 3, deg + 3, SURF_FN["wave"])
        for q in ([2.0, 2.0, 3.0], [0.0, 0.0, -1.0], [3.5, 1.2, 0.2]):
            add("CLPT", "closest_surface", {"surface": srf, "q": q}, ["dist", "point"], "closest_point")
    # ===== 16. intersection sweeps ====================================================================================
    for h in (0.0, 1.0, 1.9, 1.99, 1.999, 1.9999999, 1.999999999, 2.0, 2.000000001, 2.001, 2.1, 5.0):
        add("INTL", "intersect_line_circle", {"r": 2.0, "h": h}, ["count", "points"], "intersect_sweep")
        add("INTL", "intersect_line_sphere", {"r": 2.0, "h": h}, ["count", "points"], "intersect_sweep")
    for h in (-1.0, 0.0, 1.0, 1.999, 2.0, 2.001, 3.0):
        add("INTL", "intersect_line_sphere", {"r": 2.0, "h": h, "tilt_deg": 30.0}, ["count", "points"], "intersect_sweep")
    for ang in (0.0, 1e-9, 1e-6, 1e-3, 1.0, 30.0, 90.0, 120.0):
        add("INTP", "intersect_plane_plane", {"angle_deg": ang, "offset": 0.0}, ["ok", "dir"], "intersect_sweep")
        add("INTP", "intersect_plane_plane", {"angle_deg": ang, "offset": 0.5}, ["ok", "dir"], "intersect_sweep")
    for z0 in (-1.0, 0.0, 0.5, 1.0, 1.5, 2.0, 2.5):
        add("INCP", "intersect_curve_plane", {"curve": curve(3, [[0, 0, 0.0], [1, 1, 1.0], [2, -1, 2.0], [3, 0, 1.0], [4, 1, 0.0]]), "z": z0}, ["count", "points"], "intersect_sweep")
    boxd = {"dx": 4.0, "dy": 4.0, "dz": 4.0}
    for (px, py) in ((2.0, 2.0), (0.0, 0.0), (4.0, 2.0), (4.0, 4.0), (2.0, 4.0), (4.0001, 2.0), (3.9999, 2.0), (-1.0, 2.0)):
        add("INCB", "intersect_line_box", dict(boxd, px=px, py=py), ["count", "points", "overlaps"], "intersect_sweep")
    for h in (0.0, 1.0, 1.99, 2.0, 2.01):
        add("INCB", "intersect_line_brep_sphere", {"r": 2.0, "h": h}, ["count", "points", "overlaps"], "intersect_sweep")
    for r2 in (0.5, 0.9, 1.0, 1.1, 1.5):
        for off in (0.0, 0.25, 0.5, 0.9):
            add("INSS", "intersect_cyl_cyl", {"r1": 1.0, "r2": r2, "offset": off}, ["count", "length"], "intersect_sweep")
    for z in (-1.0, 0.0, 0.5, 1.0, 1.5, 2.0):
        add("INSS", "intersect_plane_cyl", {"r": 1.0, "tilt_deg": 0.0, "z": z}, ["count", "length"], "intersect_sweep")
        add("INSS", "intersect_plane_cyl", {"r": 1.0, "tilt_deg": 45.0, "z": z}, ["count", "length"], "intersect_sweep")
    for (ox, oy) in ((2.0, 2.0), (0.0, 0.0), (4.0, 2.0), (4.0, 4.0), (2.0, 4.0), (5.0, 2.0), (3.999, 2.0)):
        add("INMR", "mesh_ray", {"dx": 4.0, "dy": 4.0, "dz": 4.0, "ox": ox, "oy": oy, "oz": 10.0}, ["hit", "t"], "intersect_sweep")
    # ===== 17. units conversion =======================================================================================
    UNITS = ["Microns", "Millimeters", "Centimeters", "Decimeters", "Meters", "Kilometers", "Mils", "Inches", "Feet", "Yards", "Miles", "NauticalMiles"]
    for a_, b_ in itertools.permutations(UNITS, 2):
        add("UNIT", "unit_scale", {"from": a_, "to": b_}, ["value"], "units")
    for a_ in UNITS:
        add("UNIT", "unit_scale", {"from": a_, "to": a_}, ["value"], "units")
    for a_, b_ in (("Feet", "Meters"), ("Inches", "Millimeters"), ("Meters", "Feet"), ("Miles", "Kilometers"), ("Millimeters", "Inches")):
        add("UNIT", "unit_box_volume", {"from": a_, "to": b_, "dx": 1.0, "dy": 2.0, "dz": 3.0}, ["volume", "area", "bbox"], "units")
    # ===== 18. tolerance edge cases (reuse first-corpus ops where the contract already exists) ========================
    for sc in (1e-3, 1e-2, 1.0, 1e2, 1e4, 1e6):
        for variant, off in (("tangent", 3.5), ("inside", 3.49), ("outside", 3.51)):
            for bop in ("union", "difference"):
                a_ = prim("box", dx=4 * sc, dy=4 * sc, dz=4 * sc, move=(-2 * sc, -2 * sc, -2 * sc))
                b_ = prim("sphere", r=1.5 * sc, move=(off * sc, 0, 0))
                add("TLBO", "boolean", {"op": bop, "a": a_, "b": b_}, M_SOLID, "tolerance_edge")
    for sc in (1e-4, 1e-3, 3e-3, 1e-2, 1.0, 1e3, 1e7):
        add("TLMK", "make", {"shape": prim("sphere", r=sc)}, M_SOLID, "tolerance_edge")
        add("TLMK", "make", {"shape": prim("box", dx=sc, dy=sc, dz=sc)}, M_SOLID, "tolerance_edge")
        add("TLMK", "make", {"shape": prim("cylinder", r=sc, h=sc)}, M_SOLID, "tolerance_edge")
    for dz in (0.0, 1e-9, 1e-6, 5e-4, 1e-3, 2e-3):
        add("TLMK", "make", {"shape": prim("box", dx=2, dy=2, dz=dz)}, M_SOLID, "tolerance_edge")
        add("TLEX", "extrude_polygon", {"sides": 4, "radius": 1.0, "height": dz, "cap": True}, M_SOLID, "tolerance_edge")
    for ang in (1e-6, 1e-3, 1.0, 359.0, 359.999, 360.0):
        add("TLAR", "arc", {"r": 1e3, "angle_deg": ang}, ["length", "bbox"], "tolerance_edge")
    for r in (0.0, 1e-12, 1e-9, 1e-6, 1e-3):
        add("DEGN", "degenerate", {"kind": "circle", "r": r}, ["valid", "ok", "length"], "tolerance_edge")
    for ln in (0.0, 1e-12, 1e-9, 1e-6, 1e-3):
        add("DEGN", "degenerate", {"kind": "line", "len": ln}, ["valid", "ok", "length"], "tolerance_edge")
    for seg in (0.0, 1e-9, 1e-6, 1e-3, 1.0):
        add("DEGN", "degenerate", {"kind": "polyline_seg", "seg": seg}, ["valid", "ok", "length", "ctrlpts"], "tolerance_edge")
    for deg in (1, 2, 3):
        add("DEGN", "degenerate", {"kind": "interp_dup", "degree": deg}, ["valid", "ok", "length", "ctrlpts"], "tolerance_edge")
        add("DEGN", "degenerate", {"kind": "interp_collinear", "degree": deg}, ["valid", "ok", "length", "ctrlpts"], "tolerance_edge")
    for sc in (1e-3, 1.0, 1e3, 1e6):
        add("TLIN", "intersect_line_circle", {"r": 2.0 * sc, "h": 2.0 * sc * (1 - 1e-9)}, ["count", "points"], "tolerance_edge")
        add("TLIN", "intersect_line_circle", {"r": 2.0 * sc, "h": 2.0 * sc * (1 - 1e-4)}, ["count", "points"], "tolerance_edge")
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="cases_b.jsonl")
    a = ap.parse_args()
    cs = cases()
    ids = [c["id"] for c in cs]
    assert len(ids) == len(set(ids)), "duplicate case ids"
    assert len(cs) >= 600, f"only {len(cs)} cases"
    with open(a.out, "w", encoding="utf-8") as f:
        for c in cs:
            f.write(json.dumps(c, sort_keys=True, separators=(",", ":")) + "\n")
    fam = {}
    for c in cs:
        fam[c["family"]] = fam.get(c["family"], 0) + 1
    print(f"wrote {len(cs)} cases to {a.out}: {fam}")


if __name__ == "__main__":
    sys.exit(main())
