# Rhino 8 oracle runner for the second corpus (cases_b.jsonl). OBSERVER-SIDE tooling; UNTESTED until the first smoke run.
#
# Run inside Rhino 8 (Script Editor, Python 3) through run_here_b.py. Public RhinoCommon calls only; records numbers and flags.
# Operations that already exist in the first corpus (make, boolean, extrude_polygon, arc, ...) are executed by run_rhino.py's own
# functions, loaded from that file with its trailing `main()` call removed, so the first corpus and its golden stay untouched.
#
#   env: D8_CASES (cases_b.jsonl)   D8_OUT (golden file)   D8_LIMIT (max cases)   D8_ONLY (comma list of id prefixes)
#        D8_PER_OP=1 (smoke: first case of every operation only)
#
# Error contract: a RhinoCommon refusal or an exception that is a property of the program (RuntimeError from "no result", an
# exception thrown by the API) is data and is recorded by type name. A wrong call in THIS file (AttributeError, TypeError, NameError,
# KeyError, ValueError, IndexError) is a runner defect, not behaviour: it is recorded as error "RunnerApiError" and compare_b.py
# rejects such records, so the Observer fixes the public API call (decision D6) and re-runs; it is never accepted as golden.
import json, math, os, time

import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc

_here = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.environ.get("D8_HERE", ".")
_src = open(os.path.join(_here, "run_rhino.py"), encoding="utf-8").read()
_marker = "\nmain()"
assert _src.rstrip().endswith(_marker.strip()), "run_rhino.py no longer ends with main(); update run_rhino_b.py"
_old = {}
exec(compile(_src.rstrip()[: -len("main()")], "run_rhino.py", "exec"), _old)  # defines make_prim, measure_brep, run_case, _round, TOL...

TOL = _old["TOL"]
make_prim, measure_brep, run_case_old = _old["make_prim"], _old["measure_brep"], _old["run_case"]
OLD_OPS = {"make", "boolean", "blend_edges", "offset_solid", "extrude_polygon", "revolve_rect", "loft_circles", "intersect_circles",
           "section_plane_sphere", "section_plane_box", "interp_curve", "arc"}
RUNNER_BUGS = (AttributeError, TypeError, NameError, KeyError, ValueError, IndexError)

P3 = rg.Point3d
V3 = rg.Vector3d


def enum(t, name):
    for n in (name, name.upper(), name + "_", name.lower()):
        if hasattr(t, n):
            return getattr(t, n)
    raise AttributeError("%s has no member %s" % (t, name))


def pt3(p):
    return [p.X, p.Y, p.Z]


def bbox_list(g):
    bb = g.GetBoundingBox(True)
    return [bb.Min.X, bb.Min.Y, bb.Min.Z, bb.Max.X, bb.Max.Y, bb.Max.Z]


def frac_param(dom, f):
    return dom.T0 + f * (dom.T1 - dom.T0)


# ------------------------------------------------------------------------------------------------ builders
def build_curve(sp):
    pts, deg = sp["pts"], sp["degree"]
    rational = "weights" in sp
    nc = rg.NurbsCurve(3, rational, deg + 1, len(pts))
    for i, p in enumerate(pts):
        if rational:
            nc.Points.SetPoint(i, P3(p[0], p[1], p[2]), sp["weights"][i])
        else:
            nc.Points.SetPoint(i, P3(p[0], p[1], p[2]))
    for i, k in enumerate(sp["knots"]):
        nc.Knots[i] = k
    if not nc.IsValid:
        raise RuntimeError("case curve is not valid")
    return nc


def build_surface(sp):
    s = rg.NurbsSurface.Create(3, False, sp["degu"] + 1, sp["degv"] + 1, sp["nu"], sp["nv"])
    for i in range(sp["nu"]):
        for j in range(sp["nv"]):
            p = sp["pts"][i * sp["nv"] + j]
            s.Points.SetPoint(i, j, P3(p[0], p[1], p[2]))
    for i, k in enumerate(sp["ku"]):
        s.KnotsU[i] = k
    for i, k in enumerate(sp["kv"]):
        s.KnotsV[i] = k
    if not s.IsValid:
        raise RuntimeError("case surface is not valid")
    return s


def pl_z(origin=(0, 0, 0)):
    return rg.Plane(P3(*origin), V3.ZAxis)


def maxdev_param(a, b, n=21):
    """Largest distance between two curves at the SAME parameter (parameter-preserving edits)."""
    d = a.Domain
    m = 0.0
    for i in range(n):
        t = d.T0 + (d.T1 - d.T0) * i / (n - 1.0)
        m = max(m, a.PointAt(t).DistanceTo(b.PointAt(t)))
    return m


def maxdev_closest(a, b, n=101):
    """Largest distance from points of a to the curve b (parameter-changing edits)."""
    d = a.Domain
    m = 0.0
    for i in range(n):
        p = a.PointAt(d.T0 + (d.T1 - d.T0) * i / (n - 1.0))
        res = b.ClosestPoint(p)
        t = res[1] if isinstance(res, tuple) else None
        m = max(m, p.DistanceTo(b.PointAt(t)))
    return m


def srf_maxdev_closest(a, b, n=11):
    m = 0.0
    da, db = a.Domain(0), a.Domain(1)
    for i in range(n):
        for j in range(n):
            p = a.PointAt(frac_param(da, i / (n - 1.0)), frac_param(db, j / (n - 1.0)))
            res = b.ClosestPoint(p)
            m = max(m, p.DistanceTo(b.PointAt(res[1], res[2])))
    return m


def srf_maxdev_param(a, b, n=11):
    m = 0.0
    da, db = a.Domain(0), a.Domain(1)
    for i in range(n):
        for j in range(n):
            u, v = frac_param(da, i / (n - 1.0)), frac_param(db, j / (n - 1.0))
            m = max(m, a.PointAt(u, v).DistanceTo(b.PointAt(u, v)))
    return m


def measure_pieces(breps, want):
    """Additive measures over several breps; flags are and-ed; bbox is the union."""
    breps = [b for b in (breps or []) if b is not None]
    if not breps:
        raise RuntimeError("no result")
    tot = {}
    for b in breps:
        for k, v in measure_brep(b, [m for m in want if m in ("area", "volume", "faces", "edges", "vertices", "euler")]).items():
            if v is not None:
                tot[k] = tot.get(k, 0) + v
    bb = rg.BoundingBox.Empty
    for b in breps:
        bb.Union(b.GetBoundingBox(True))
    res = {}
    if "bbox" in want:
        res["bbox"] = [bb.Min.X, bb.Min.Y, bb.Min.Z, bb.Max.X, bb.Max.Y, bb.Max.Z]
    if "valid" in want:
        res["valid"] = all(b.IsValid for b in breps)
    if "solid" in want:
        res["solid"] = all(b.IsSolid for b in breps)
    if "pieces" in want:
        res["pieces"] = len(breps)
    for k, v in tot.items():
        if k in want:
            res[k] = v
    return res


def curve_measures(c, want):
    o = {}
    if "length" in want:
        o["length"] = c.GetLength()
    if "bbox" in want:
        o["bbox"] = bbox_list(c)
    if "degree" in want:
        o["degree"] = c.Degree
    if "ctrlpts" in want:
        o["ctrlpts"] = c.Points.Count
    if "knotcount" in want:
        o["knotcount"] = c.Knots.Count
    if "rational" in want:
        o["rational"] = bool(c.IsRational)
    if "closed" in want:
        o["closed"] = bool(c.IsClosed)
    return o


def surf_measures(s, want):
    o = {}
    if "area" in want:
        o["area"] = rg.AreaMassProperties.Compute(s).Area
    if "bbox" in want:
        o["bbox"] = bbox_list(s)
    ns = s if isinstance(s, rg.NurbsSurface) else s.ToNurbsSurface()
    if "ctrlpts" in want:
        o["ctrlpts"] = ns.Points.CountU * ns.Points.CountV
    if "ctrlpts_u" in want:
        o["ctrlpts_u"] = ns.Points.CountU
    if "ctrlpts_v" in want:
        o["ctrlpts_v"] = ns.Points.CountV
    if "degreeu" in want:
        o["degreeu"] = ns.Degree(0)
    if "degreev" in want:
        o["degreev"] = ns.Degree(1)
    return o


def mesh_measures(m, want):
    o = {}
    if "area" in want:
        o["area"] = rg.AreaMassProperties.Compute(m).Area
    if "volume" in want:
        vp = rg.VolumeMassProperties.Compute(m) if m.IsClosed else None
        if vp is not None:
            o["volume"] = vp.Volume
    if "closed" in want:
        o["closed"] = bool(m.IsClosed)
    if "valid" in want:
        o["valid"] = bool(m.IsValid)
    if "mesh_vertices" in want:
        o["mesh_vertices"] = m.Vertices.Count
    if "mesh_faces" in want:
        o["mesh_faces"] = m.Faces.Count
    if "euler" in want:
        o["euler"] = m.TopologyVertices.Count - m.TopologyEdges.Count + m.Faces.Count
    return o


def box_mesh(d, nx=1, ny=1, nz=1):
    mv = d.get("move", [0, 0, 0])
    bb = rg.BoundingBox(mv[0], mv[1], mv[2], mv[0] + d["dx"], mv[1] + d["dy"], mv[2] + d["dz"])
    return rg.Mesh.CreateFromBox(bb, nx, ny, nz)


def section_curve(s):
    z = s["z"]
    if s["kind"] == "circle":
        return rg.Circle(pl_z((0, 0, z)), s["r"]).ToNurbsCurve()
    if s["kind"] == "square":
        h = s["s"] / 2.0
        return rg.PolylineCurve([P3(-h, -h, z), P3(h, -h, z), P3(h, h, z), P3(-h, h, z), P3(-h, -h, z)])
    raise ValueError("section kind " + s["kind"])


def rail_and_frame(r):
    """Rail curve and the profile plane at its start (perpendicular to the start tangent)."""
    k = r["kind"]
    if k == "line":
        return rg.LineCurve(P3(0, 0, 0), P3(0, 0, r["len"])), rg.Plane(P3(0, 0, 0), V3.XAxis, V3.YAxis)
    if k == "arc":
        arc = rg.Arc(rg.Circle(rg.Plane.WorldXY, r["R"]), math.radians(r["angle_deg"]))
        return rg.ArcCurve(arc), rg.Plane(P3(r["R"], 0, 0), V3.XAxis, V3.ZAxis)
    if k == "corner":
        th = math.radians(r["interior_deg"])
        c = P3(r["len"], 0, 0)
        p2 = P3(c.X - r["len"] * math.cos(th), r["len"] * math.sin(th), 0)
        return rg.PolylineCurve([P3(0, 0, 0), c, p2]), rg.Plane(P3(0, 0, 0), V3.YAxis, V3.ZAxis)
    raise ValueError("rail kind " + k)


def profile_curve(p, frame):
    if p["kind"] == "circle":
        return rg.Circle(frame, p["r"]).ToNurbsCurve()
    w, h = p["w"] / 2.0, p["h"] / 2.0
    pts = [frame.PointAt(-w, -h), frame.PointAt(w, -h), frame.PointAt(w, h), frame.PointAt(-w, h), frame.PointAt(-w, -h)]
    return rg.PolylineCurve(pts)


# ------------------------------------------------------------------------------------------------ operations
def run_case_b(c, tol):
    op, a, want = c["op"], c["args"], c["measure"]
    if op in OLD_OPS:
        return run_case_old(c, tol)

    # ---- curves
    if op == "crv_eval":
        nc = build_curve(a["curve"])
        d = nc.Domain
        pts, d1 = [], []
        for f in a["fracs"]:
            t = frac_param(d, f)
            ders = nc.DerivativeAt(t, 1)
            pts.append(pt3(nc.PointAt(t)))
            d1.append([ders[1].X, ders[1].Y, ders[1].Z])
        o = {}
        if "points" in want:
            o["points"] = pts
        if "d1" in want:
            o["d1"] = d1
        if "domain" in want:
            o["domain"] = [d.T0, d.T1]
        return o
    if op == "crv_props":
        return curve_measures(build_curve(a["curve"]), want)
    if op == "knot_insert":
        nc = build_curve(a["curve"])
        n2 = nc.Duplicate()
        t = frac_param(nc.Domain, a["frac"])
        if not n2.Knots.InsertKnot(t, a["mult"]):
            raise RuntimeError("InsertKnot returned false")
        o = curve_measures(n2, want)
        if "maxdev" in want:
            o["maxdev"] = maxdev_param(nc, n2)
        return o
    if op == "knot_remove":
        nc = build_curve(a["curve"])
        for ins in a["pre_insert"]:
            if not nc.Knots.InsertKnot(frac_param(nc.Domain, ins["frac"]), ins["mult"]):
                raise RuntimeError("pre-insert failed")
        n2 = nc.Duplicate()
        ok = bool(n2.Knots.RemoveMultipleKnots(a["min_mult"], a["max_mult"], a["tol"]))
        o = curve_measures(n2, want)
        o["ok"] = ok
        if "maxdev" in want:
            o["maxdev"] = maxdev_param(nc, n2) if abs(n2.Domain.T1 - nc.Domain.T1) < 1e-9 else maxdev_closest(nc, n2)
        return o
    if op == "degree_elevate":
        nc = build_curve(a["curve"])
        n2 = nc.Duplicate()
        ok = bool(n2.IncreaseDegree(a["target"]))
        o = curve_measures(n2, want)
        o["ok"] = ok
        if "maxdev" in want:
            o["maxdev"] = maxdev_param(nc, n2)
        return o
    if op == "crv_rebuild":
        nc = build_curve(a["curve"])
        r = nc.Rebuild(a["count"], a["degree"], True)
        if r is None:
            return {"ok": False}
        o = curve_measures(r, want)
        o["ok"] = True
        if "maxdev" in want:
            o["maxdev"] = maxdev_closest(nc, r)
        return o
    if op == "crv_fit":
        nc = build_curve(a["curve"])
        r = nc.Fit(a["degree"], a["fit_tol"], a["angle_tol"])
        if r is None:
            return {"ok": False}
        rn = r.ToNurbsCurve()
        o = curve_measures(rn, want)
        o["ok"] = True
        if "maxdev" in want:
            o["maxdev"] = maxdev_closest(nc, rn)
        return o

    # ---- surfaces
    if op in ("srf_eval", "srf_props"):
        s = build_surface(a["surface"])
        o = surf_measures(s, want)
        if op == "srf_eval":
            du, dv = s.Domain(0), s.Domain(1)
            pts, nrm = [], []
            for fu, fv in a["uv"]:
                u, v = frac_param(du, fu), frac_param(dv, fv)
                pts.append(pt3(s.PointAt(u, v)))
                n = s.NormalAt(u, v)
                nrm.append([n.X, n.Y, n.Z])
            if "points" in want:
                o["points"] = pts
            if "normals" in want:
                o["normals"] = nrm
            if "domain" in want:
                o["domain"] = [du.T0, du.T1, dv.T0, dv.T1]
        return o
    if op == "srf_cyl_patch":
        rev = rg.RevSurface.Create(rg.LineCurve(P3(a["r"], 0, 0), P3(a["r"], 0, a["h"])), rg.Line(P3(0, 0, 0), P3(0, 0, 1)), 0.0, math.radians(a["angle_deg"]))
        s = rev.ToNurbsSurface()
        o = surf_measures(s, want)
        du, dv = s.Domain(0), s.Domain(1)
        pts, nrm = [], []
        for fu, fv in a["uv"]:
            u, v = frac_param(du, fu), frac_param(dv, fv)
            pts.append(pt3(s.PointAt(u, v)))
            n = s.NormalAt(u, v)
            nrm.append([n.X, n.Y, n.Z])
        if "points" in want:
            o["points"] = pts
        if "normals" in want:
            o["normals"] = nrm
        return o
    if op == "srf_knot_insert":
        s = build_surface(a["surface"])
        s2 = s.Duplicate()
        kl = s2.KnotsU if a["dir"] == "u" else s2.KnotsV
        dom = s.Domain(0 if a["dir"] == "u" else 1)
        if not kl.InsertKnot(frac_param(dom, a["frac"]), a["mult"]):
            raise RuntimeError("InsertKnot returned false")
        o = surf_measures(s2, want)
        if "maxdev" in want:
            o["maxdev"] = srf_maxdev_param(s, s2)
        return o
    if op == "srf_degree_elevate":
        s = build_surface(a["surface"])
        s2 = s.Duplicate()
        ok = bool(s2.IncreaseDegreeU(a["target"]) if a["dir"] == "u" else s2.IncreaseDegreeV(a["target"]))
        o = surf_measures(s2, want)
        o["ok"] = ok
        if "maxdev" in want:
            o["maxdev"] = srf_maxdev_param(s, s2)
        return o
    if op == "srf_rebuild":
        s = build_surface(a["surface"])
        r = s.Rebuild(a["degree"], a["degree"], a["count_u"], a["count_v"])
        if r is None:
            return {"ok": False}
        o = surf_measures(r, want)
        o["ok"] = True
        if "maxdev" in want:
            o["maxdev"] = srf_maxdev_closest(s, r)
        return o
    if op == "srf_offset":
        k = a["kind"]
        if k == "plane":
            s = rg.PlaneSurface(rg.Plane.WorldXY, rg.Interval(0, a["w"]), rg.Interval(0, a["h"]))
        elif k == "cyl":
            s = rg.RevSurface.Create(rg.LineCurve(P3(a["r"], 0, 0), P3(a["r"], 0, a["h"])), rg.Line(P3(0, 0, 0), P3(0, 0, 1)), 0.0, math.radians(a["angle_deg"]))
        elif k == "sphere_cap":
            ph = math.radians(a["angle_deg"])
            arc = rg.Arc(P3(0, 0, a["r"]), P3(a["r"] * math.sin(ph / 2), 0, a["r"] * math.cos(ph / 2)), P3(a["r"] * math.sin(ph), 0, a["r"] * math.cos(ph)))
            s = rg.RevSurface.Create(rg.ArcCurve(arc), rg.Line(P3(0, 0, 0), P3(0, 0, 1)), 0.0, 2 * math.pi)
        elif k == "net":
            s = build_surface(a["surface"])
        else:
            raise ValueError("offset kind " + k)
        r = s.Offset(a["dist"], tol)
        if r is None:
            return {"ok": False}
        o = surf_measures(r, want)
        o["ok"] = True
        return o

    # ---- trims and splits
    if op == "planar_holes":
        curves = []
        ou = a["outer"]
        if ou["kind"] == "circle":
            curves.append(rg.Circle(rg.Plane.WorldXY, ou["r"]).ToNurbsCurve())
        else:
            w, h = ou["w"] / 2.0, ou["h"] / 2.0
            curves.append(rg.PolylineCurve([P3(-w, -h, 0), P3(w, -h, 0), P3(w, h, 0), P3(-w, h, 0), P3(-w, -h, 0)]))
        for hl in a["holes"]:
            curves.append(rg.Circle(pl_z((hl["cx"], hl["cy"], 0)), hl["r"]).ToNurbsCurve())
        return measure_pieces(rg.Brep.CreatePlanarBreps(curves, tol), want)
    if op == "split_plane":
        b = make_prim(a["shape"])
        z = a["z"]
        cut = rg.Brep.CreateFromCornerPoints(P3(-100, -100, z), P3(100, -100, z), P3(100, 100, z), P3(-100, 100, z), tol)
        res = b.Split(cut, tol)
        res = list(res) if res is not None else []
        if not res:
            return {"pieces": 0, "area": 0.0, "faces": 0}
        return measure_pieces(res, want)

    # ---- lofts, sweeps, pipes
    if op == "loft_options":
        curves = [section_curve(s) for s in a["sections"]]
        res = rg.Brep.CreateFromLoft(curves, P3.Unset, P3.Unset, enum(rg.LoftType, a["loft_type"]), a["closed"])
        res = list(res) if res is not None else []
        if not res:
            raise RuntimeError("loft returned no result")
        if a["cap"]:
            res = [(r.CapPlanarHoles(tol) or r) for r in res]
        o = measure_pieces(res, want)
        o["ok"] = True
        return o
    if op == "pipe":
        rail, _ = rail_and_frame(a["rail"])
        res = rg.Brep.CreatePipe(rail, a["radius"], False, enum(rg.PipeCapMode, a["cap"]), False, tol, 0.0174532925199)
        o = measure_pieces(res, want)
        o["ok"] = True
        return o
    if op == "sweep1":
        rail, frame = rail_and_frame(a["rail"])
        prof = profile_curve(a["profile"], frame)
        sw = rg.SweepOneRail()
        sw.ClosedSweep = a["closed"]
        sw.SweepTolerance = tol
        res = sw.PerformSweep(rail, prof)
        res = list(res) if res is not None else []
        if not res:
            raise RuntimeError("sweep returned no result")
        if a["cap"]:
            res = [(r.CapPlanarHoles(tol) or r) for r in res]
        o = measure_pieces(res, want)
        o["ok"] = True
        return o

    # ---- meshes
    if op == "mesh_brep":
        b = make_prim(a["shape"])
        mp = rg.MeshingParameters()
        m = a["mp"]
        mp.MaximumEdgeLength = m["max_edge"]
        mp.GridAspectRatio = m["aspect"]
        mp.GridMinCount = m["min_edges"]
        mp.SimplePlanes = m["simple_planes"]
        mp.RefineGrid = m["refine"]
        parts = rg.Mesh.CreateFromBrep(b, mp)
        if not parts:
            raise RuntimeError("meshing returned no result")
        joined = rg.Mesh()
        for p in parts:
            joined.Append(p)
        return mesh_measures(joined, want)
    if op == "mesh_box":
        return mesh_measures(box_mesh(a, a["nx"], a["ny"], a["nz"]), want)
    if op == "mesh_sphere":
        return mesh_measures(rg.Mesh.CreateFromSphere(rg.Sphere(P3.Origin, a["r"]), a["xcount"], a["ycount"]), want)
    if op == "mesh_cylinder":
        cyl = rg.Cylinder(rg.Circle(rg.Plane.WorldXY, a["r"]), a["h"])
        return mesh_measures(rg.Mesh.CreateFromCylinder(cyl, a["vertical"], a["around"], a["cap"], a["cap"], False), want)
    if op == "mesh_boolean":
        A, B = box_mesh(a["a"]), box_mesh(a["b"])
        if a["op"] == "union":
            res = rg.Mesh.CreateBooleanUnion([A, B])
        elif a["op"] == "difference":
            res = rg.Mesh.CreateBooleanDifference([A], [B])
        else:
            res = rg.Mesh.CreateBooleanIntersection([A], [B])
        res = list(res) if res is not None else []
        o = {"pieces": len(res)}
        vol = area = faces = 0
        closed = True
        for m in res:
            vp = rg.VolumeMassProperties.Compute(m) if m.IsClosed else None
            vol += vp.Volume if vp is not None else 0.0
            area += rg.AreaMassProperties.Compute(m).Area
            faces += m.Faces.Count
            closed = closed and m.IsClosed
        o.update({"volume": vol, "area": area, "mesh_faces": faces, "closed": closed if res else False})
        return {k: v for k, v in o.items() if k in want}
    if op in ("subd_box", "subd_subdivide", "subd_quadsphere"):
        if op == "subd_quadsphere":
            m = rg.Mesh.CreateQuadSphere(rg.Sphere(P3.Origin, a["r"]), a["level"])
        else:
            m = box_mesh(a, a.get("nx", 1), a.get("ny", 1), a.get("nz", 1))
        sd = rg.SubD.CreateFromMesh(m)
        if sd is None:
            raise RuntimeError("SubD creation returned no result")
        if op == "subd_subdivide":
            sd.Subdivide(a["level"])
        o = {"subd_faces": sd.Faces.Count, "subd_edges": sd.Edges.Count, "subd_vertices": sd.Vertices.Count, "valid": bool(sd.IsValid)}
        if "area" in want or "volume" in want:
            br = sd.ToBrep()
            if br is not None:
                o.update(measure_brep(br, [w for w in want if w in ("area", "volume")]))
        return {k: v for k, v in o.items() if k in want}

    # ---- closest point
    if op == "closest_circle":
        c = rg.Circle(rg.Plane.WorldXY, a["r"]).ToNurbsCurve()
        q = P3(*a["q"])
        res = c.ClosestPoint(q)
        p = c.PointAt(res[1])
        return {k: v for k, v in {"dist": q.DistanceTo(p), "point": pt3(p)}.items() if k in want}
    if op == "closest_line":
        ln = rg.Line(P3(*a["p0"]), P3(*a["p1"]))
        q = P3(*a["q"])
        t = min(1.0, max(0.0, ln.ClosestParameter(q)))
        p = ln.PointAt(t)
        return {k: v for k, v in {"dist": q.DistanceTo(p), "point": pt3(p), "t": t}.items() if k in want}
    if op == "closest_nurbs":
        nc = build_curve(a["curve"])
        q = P3(*a["q"])
        res = nc.ClosestPoint(q)
        p = nc.PointAt(res[1])
        d = nc.Domain
        return {k: v for k, v in {"dist": q.DistanceTo(p), "point": pt3(p), "tfrac": (res[1] - d.T0) / (d.T1 - d.T0)}.items() if k in want}
    if op in ("closest_sphere", "closest_box"):
        b = rg.Sphere(P3.Origin, a["r"]).ToBrep() if op == "closest_sphere" else rg.Brep.CreateFromBox(rg.BoundingBox(0, 0, 0, a["dx"], a["dy"], a["dz"]))
        q = P3(*a["q"])
        p = b.ClosestPoint(q)
        return {k: v for k, v in {"dist": q.DistanceTo(p), "point": pt3(p)}.items() if k in want}
    if op == "closest_surface":
        s = build_surface(a["surface"])
        q = P3(*a["q"])
        res = s.ClosestPoint(q)
        if not res[0]:
            raise RuntimeError("closest point failed")
        p = s.PointAt(res[1], res[2])
        return {k: v for k, v in {"dist": q.DistanceTo(p), "point": pt3(p)}.items() if k in want}

    # ---- intersections
    if op == "intersect_line_circle":
        r, h = a["r"], a["h"]
        L = 5.0 * r
        ln = rg.LineCurve(P3(-L, h, 0), P3(L, h, 0))
        ci = rg.Circle(rg.Plane.WorldXY, r).ToNurbsCurve()
        ev = rg.Intersect.Intersection.CurveCurve(ln, ci, tol, tol)
        pts = [] if ev is None else [pt3(e.PointA) for e in ev]
        return {"count": len(pts), "points": pts}
    if op == "intersect_line_sphere":
        r, h = a["r"], a["h"]
        tl = math.radians(a.get("tilt_deg", 0.0))
        dvec = V3(math.cos(tl), 0, math.sin(tl))
        nvec = V3(-math.sin(tl), 0, math.cos(tl))
        p0 = P3(h * nvec.X, 0, h * nvec.Z)
        ln = rg.Line(p0, dvec * 10.0)
        res = rg.Intersect.Intersection.LineSphere(ln, rg.Sphere(P3.Origin, r))
        kind = int(res[0])
        pts = []
        if kind >= 1:
            pts.append(pt3(res[1]))
        if kind >= 2:
            pts.append(pt3(res[2]))
        return {"count": len(pts), "points": pts}
    if op == "intersect_plane_plane":
        ang = math.radians(a["angle_deg"])
        n = V3(0, -math.sin(ang), math.cos(ang))
        pb = rg.Plane(P3(n.X * a["offset"], n.Y * a["offset"], n.Z * a["offset"]), n)
        res = rg.Intersect.Intersection.PlanePlane(rg.Plane.WorldXY, pb)
        ok = bool(res[0])
        o = {"ok": ok}
        if ok:
            d = res[1].Direction
            d.Unitize()
            if d.X < 0:
                d.Reverse()
            o["dir"] = [d.X, d.Y, d.Z]
        else:
            o["dir"] = [0.0, 0.0, 0.0]
        return {k: v for k, v in o.items() if k in want}
    if op == "intersect_curve_plane":
        nc = build_curve(a["curve"])
        ev = rg.Intersect.Intersection.CurvePlane(nc, pl_z((0, 0, a["z"])), tol)
        pts = [] if ev is None else [pt3(e.PointA) for e in ev]
        return {"count": len(pts), "points": pts}
    if op in ("intersect_line_box", "intersect_line_brep_sphere"):
        if op == "intersect_line_box":
            b = rg.Brep.CreateFromBox(rg.BoundingBox(0, 0, 0, a["dx"], a["dy"], a["dz"]))
            ln = rg.LineCurve(P3(a["px"], a["py"], -5), P3(a["px"], a["py"], 9))
        else:
            b = rg.Sphere(P3.Origin, a["r"]).ToBrep()
            ln = rg.LineCurve(P3(-5, a["h"], 0), P3(5, a["h"], 0))
        res = rg.Intersect.Intersection.CurveBrep(ln, b, tol)
        crvs, pts = (res[1], res[2]) if isinstance(res, tuple) and len(res) >= 3 else ([], [])
        pts = [pt3(p) for p in (pts or [])]
        return {k: v for k, v in {"count": len(pts), "points": pts, "overlaps": len(crvs or [])}.items() if k in want}
    if op == "intersect_cyl_cyl":
        A = rg.Cylinder(rg.Circle(pl_z((0, 0, -3)), a["r1"]), 6.0).ToBrep(False, False)
        B = rg.Cylinder(rg.Circle(rg.Plane(P3(-3, a["offset"], 0), V3.XAxis), a["r2"]), 6.0).ToBrep(False, False)
        res = rg.Intersect.Intersection.BrepBrep(A, B, tol)
        crvs = list(res[1]) if isinstance(res, tuple) and res[1] is not None else []
        return {"count": len(crvs), "length": sum(cv.GetLength() for cv in crvs)}
    if op == "intersect_plane_cyl":
        A = rg.Cylinder(rg.Circle(rg.Plane.WorldXY, a["r"]), 2.0).ToBrep(False, False)
        tl = math.radians(a["tilt_deg"])
        pl = rg.Plane(P3(0, 0, a["z"]), V3(math.sin(tl), 0, math.cos(tl)))
        res = rg.Intersect.Intersection.BrepPlane(A, pl, tol)
        crvs = list(res[1]) if isinstance(res, tuple) and res[1] is not None else []
        return {"count": len(crvs), "length": sum(cv.GetLength() for cv in crvs)}
    if op == "mesh_ray":
        m = box_mesh({"dx": a["dx"], "dy": a["dy"], "dz": a["dz"]})
        t = rg.Intersect.Intersection.MeshRay(m, rg.Ray3d(P3(a["ox"], a["oy"], a["oz"]), V3(0, 0, -1)))
        return {k: v for k, v in {"hit": t >= 0, "t": t if t >= 0 else 0.0}.items() if k in want}

    # ---- units
    if op == "unit_scale":
        return {"value": Rhino.RhinoMath.UnitScale(enum(Rhino.UnitSystem, a["from"]), enum(Rhino.UnitSystem, a["to"]))}
    if op == "unit_box_volume":
        s = Rhino.RhinoMath.UnitScale(enum(Rhino.UnitSystem, a["from"]), enum(Rhino.UnitSystem, a["to"]))
        b = rg.Brep.CreateFromBox(rg.BoundingBox(0, 0, 0, a["dx"], a["dy"], a["dz"]))
        b.Transform(rg.Transform.Scale(P3.Origin, s))
        return measure_brep(b, want)

    # ---- degenerate inputs (the kind is part of the case; flags and numbers only)
    if op == "degenerate":
        k = a["kind"]
        if k == "circle":
            c = rg.Circle(rg.Plane.WorldXY, a["r"])
            nc = c.ToNurbsCurve()
            return {"valid": bool(c.IsValid), "ok": nc is not None, "length": c.Circumference}
        if k == "line":
            ln = rg.Line(P3(0, 0, 0), P3(a["len"], 0, 0))
            return {"valid": bool(ln.IsValid), "ok": bool(rg.LineCurve(ln).IsValid), "length": ln.Length}
        if k == "polyline_seg":
            pl = rg.PolylineCurve([P3(0, 0, 0), P3(1, 0, 0), P3(1 + a["seg"], 0, 0), P3(2, 1, 0)])
            return {"valid": bool(pl.IsValid), "ok": True, "length": pl.GetLength(), "ctrlpts": pl.PointCount}
        if k in ("interp_dup", "interp_collinear"):
            pts = [P3(0, 0, 0), P3(1, 1, 0), P3(1, 1, 0), P3(2, 0, 0), P3(3, 1, 0)] if k == "interp_dup" else [P3(i, 0, 0) for i in range(5)]
            cv = rg.Curve.CreateInterpolatedCurve(pts, a["degree"])
            if cv is None:
                return {"valid": False, "ok": False, "length": 0.0, "ctrlpts": 0}
            return {"valid": bool(cv.IsValid), "ok": True, "length": cv.GetLength(), "ctrlpts": cv.ToNurbsCurve().Points.Count}
        raise ValueError("degenerate kind " + k)
    raise ValueError("unknown op " + op)


def _clean(o):
    if isinstance(o, float):
        return float("%.12g" % o) if math.isfinite(o) else None
    if isinstance(o, (list, tuple)):
        return [_clean(x) for x in o]
    if isinstance(o, dict):
        return {k: _clean(v) for k, v in o.items()}
    return o


def main():
    cases_path = os.environ["D8_CASES"]
    out_path = os.environ["D8_OUT"]
    limit = int(os.environ.get("D8_LIMIT", "0") or 0)
    only = [s for s in os.environ.get("D8_ONLY", "").split(",") if s]
    per_op = os.environ.get("D8_PER_OP", "") == "1"  # smoke by operation: only the first case of each operation (about 50 cases)
    seen_ops = set()
    tol = _old["_doc_tol"]()
    build = str(Rhino.RhinoApp.Version) if hasattr(Rhino.RhinoApp, "Version") else "unknown"
    n = 0
    with open(cases_path, encoding="utf-8") as fin, open(out_path, "w", encoding="utf-8") as fout:
        for line in fin:
            if not line.strip():
                continue
            c = json.loads(line)
            if only and not any(c["id"].startswith(p) for p in only):
                continue
            if limit and n >= limit:
                break
            if per_op:
                if c["op"] in seen_ops:
                    continue
                seen_ops.add(c["op"])
            n += 1
            t0 = time.time()
            rec = {"id": c["id"], "build": build, "tolerance": tol}
            try:
                rec["out"] = _clean(run_case_b(c, tol))
                rec["ok"] = True
            except RUNNER_BUGS as e:
                rec["ok"] = False
                rec["out"] = {}
                if isinstance(e, AttributeError) and str(e).startswith("'NoneType'"):
                    rec["error"] = "NullResult"  # the API returned null and the measurement had nothing to read: a refusal, which is data
                else:  # a defect of this file, not Rhino behaviour: compare_b.py rejects it; the console shows what to fix
                    rec["error"] = "RunnerApiError"
                    print("RUNNER DEFECT %s: %s: %s" % (c["id"], type(e).__name__, str(e)[:150]))
            except Exception as e:  # Rhino's refusal/exception type IS data
                rec["ok"] = False
                rec["error"] = type(e).__name__
                rec["out"] = {}
            rec["ms"] = int((time.time() - t0) * 1000)
            fout.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
    print("wrote %d golden records to %s (build %s, tolerance %g)" % (n, out_path, build, tol))


main()
