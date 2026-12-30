// Operations of the second Rhino oracle corpus (parity/oracle/rhino/cases_b.jsonl) for the Dino 8 case runner.
// NOT a translation unit: it is included once, inside the anonymous namespace of oracle_rhino.cpp, after the helpers it uses
// (J, Rec, Num, Esc, Wants, P3, Refusal, MeasureBrep, MeasureCurve, CircleCurve, PointsJson, kDocTol).
//
// Contract (CLEANROOM.md rule 3): nothing is tuned to a golden value. Each operation calls the kernel routine a user of the app reaches.
// An operation for which the kernel has no matching route yet is NOT faked: it throws Refusal("UnsupportedOperation") and the record is
// ok=false, so the comparer lists the case as a divergence against any golden record that succeeded. That is the honest status.
// No Register row is claimed by this file; a row is credited only after golden exists and a named CI test passes.
//
// Routed here: crv_eval, crv_props, knot_insert, degree_elevate, srf_eval, srf_props, unit_scale, unit_box_volume, intersect_line_circle.
// Everything else in cases_b.jsonl (knot_remove, rebuild, fit, trims, offsets, lofts, sweeps, pipes, meshes, SubD, closest point,
// the other intersections, degenerate inputs) answers UnsupportedOperation until a kernel route is wired and reviewed.

ON_NurbsCurve BuildCurveB(const J& sp) {
  const int deg = static_cast<int>(sp.at("degree").num());
  const std::vector<J>& pts = sp.at("pts").a;
  const bool rat = sp.has("weights");
  ON_NurbsCurve n(3, rat, deg + 1, static_cast<int>(pts.size()));
  for (size_t i = 0; i < pts.size(); ++i) {
    const double w = rat ? sp.at("weights").a.at(i).num() : 1.0;
    double* cv = n.CV(static_cast<int>(i));
    cv[0] = pts[i].a.at(0).num() * w;
    cv[1] = pts[i].a.at(1).num() * w;
    cv[2] = pts[i].a.at(2).num() * w;
    if (rat) cv[3] = w;
  }
  const std::vector<J>& kn = sp.at("knots").a;
  for (size_t i = 0; i < kn.size(); ++i) n.SetKnot(static_cast<int>(i), kn[i].num());
  if (!n.IsValid()) throw std::runtime_error("case curve is not valid");
  return n;
}

ON_NurbsSurface BuildSurfaceB(const J& sp) {
  const int du = static_cast<int>(sp.at("degu").num()), dv = static_cast<int>(sp.at("degv").num());
  const int nu = static_cast<int>(sp.at("nu").num()), nv = static_cast<int>(sp.at("nv").num());
  ON_NurbsSurface s(3, false, du + 1, dv + 1, nu, nv);
  for (int i = 0; i < nu; ++i)
    for (int j = 0; j < nv; ++j) {
      const J& p = sp.at("pts").a.at(static_cast<size_t>(i * nv + j));
      s.SetCV(i, j, ON_3dPoint(p.a.at(0).num(), p.a.at(1).num(), p.a.at(2).num()));
    }
  const std::vector<J>& ku = sp.at("ku").a;
  const std::vector<J>& kv = sp.at("kv").a;
  for (size_t i = 0; i < ku.size(); ++i) s.SetKnot(0, static_cast<int>(i), ku[i].num());
  for (size_t i = 0; i < kv.size(); ++i) s.SetKnot(1, static_cast<int>(i), kv[i].num());
  if (!s.IsValid()) throw std::runtime_error("case surface is not valid");
  return s;
}

std::string VecsJson(const std::vector<std::array<double, 3>>& v) {
  std::string s = "[";
  for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + std::string("[") + Num(v[i][0]) + "," + Num(v[i][1]) + "," + Num(v[i][2]) + "]";
  return s + "]";
}

// Largest distance between two curves at the same parameter (parameter-preserving edits).
double MaxDevParam(const ON_NurbsCurve& a, const ON_NurbsCurve& b, int n = 21) {
  const ON_Interval d = a.Domain();
  double m = 0;
  for (int i = 0; i < n; ++i) {
    const double t = d.ParameterAt(static_cast<double>(i) / (n - 1));
    m = std::max(m, a.PointAt(t).DistanceTo(b.PointAt(t)));
  }
  return m;
}

void MeasureCurveB(const ON_NurbsCurve& raw, const std::vector<std::string>& want, Rec& rec) {
  NurbsCurve c;
  c.raw() = raw;
  MeasureCurve(c, want, rec);  // length, bbox, degree, ctrlpts
  if (Wants(want, "knotcount")) rec.out["knotcount"] = std::to_string(raw.KnotCount());
  if (Wants(want, "rational")) rec.out["rational"] = raw.IsRational() ? "true" : "false";
  if (Wants(want, "closed")) rec.out["closed"] = raw.IsClosed() ? "true" : "false";
}

struct UnitEntry {
  const char* name;
  k::UnitSystem u;
};
const UnitEntry kUnitNames[] = {
    {"Microns", k::UnitSystem::Microns},         {"Millimeters", k::UnitSystem::Millimeters}, {"Centimeters", k::UnitSystem::Centimeters},
    {"Decimeters", k::UnitSystem::Decimeters},   {"Meters", k::UnitSystem::Meters},           {"Kilometers", k::UnitSystem::Kilometers},
    {"Mils", k::UnitSystem::Mils},               {"Inches", k::UnitSystem::Inches},           {"Feet", k::UnitSystem::Feet},
    {"Yards", k::UnitSystem::Yards},             {"Miles", k::UnitSystem::Miles},             {"NauticalMiles", k::UnitSystem::NauticalMiles}};

k::UnitSystem UnitByName(const std::string& n) {
  for (const auto& e : kUnitNames) if (n == e.name) return e.u;
  throw std::runtime_error("unknown unit " + n);
}

// Returns true when the operation belongs to corpus B (and has been handled); false for an operation of corpus A.
bool RunCaseB(const std::string& op, const J& args, const std::vector<std::string>& want, Rec& rec) {
  if (op == "crv_eval" || op == "crv_props") {
    const ON_NurbsCurve n = BuildCurveB(args.at("curve"));
    if (op == "crv_props") {
      MeasureCurveB(n, want, rec);
      return true;
    }
    const ON_Interval d = n.Domain();
    std::vector<std::array<double, 3>> pts, d1;
    for (const J& f : args.at("fracs").a) {
      double v[6] = {0, 0, 0, 0, 0, 0};
      if (!n.Evaluate(d.ParameterAt(f.num()), 1, 3, v)) throw std::runtime_error("curve evaluation failed");
      pts.push_back({v[0], v[1], v[2]});
      d1.push_back({v[3], v[4], v[5]});
    }
    if (Wants(want, "points")) rec.out["points"] = VecsJson(pts);
    if (Wants(want, "d1")) rec.out["d1"] = VecsJson(d1);
    if (Wants(want, "domain")) rec.out["domain"] = "[" + Num(d.Min()) + "," + Num(d.Max()) + "]";
    rec.extra["route"] = Esc("ON_NurbsCurve::Evaluate");
    return true;
  }
  if (op == "knot_insert" || op == "degree_elevate") {
    NurbsCurve src;
    src.raw() = BuildCurveB(args.at("curve"));
    NurbsCurve edited = src;
    bool ok = true;
    if (op == "knot_insert") {
      const double t = src.raw().Domain().ParameterAt(args.at("frac").num());
      const k::Result r = edited.InsertKnotAt(t, static_cast<int>(args.at("mult").num()));
      if (r == k::Result::Failed) throw Refusal("InsertKnotFailed", "InsertKnotAt returned Failed");
      rec.extra["route"] = Esc("NurbsCurve::InsertKnotAt");
    } else {
      ok = edited.ElevateDegree(static_cast<int>(args.at("target").num())) != k::Result::Failed;
      rec.extra["route"] = Esc("NurbsCurve::ElevateDegree");
    }
    MeasureCurveB(edited.raw(), want, rec);
    if (Wants(want, "ok")) rec.out["ok"] = ok ? "true" : "false";
    if (Wants(want, "maxdev")) rec.out["maxdev"] = Num(MaxDevParam(src.raw(), edited.raw()));
    return true;
  }
  if (op == "srf_eval" || op == "srf_props") {
    const ON_NurbsSurface s = BuildSurfaceB(args.at("surface"));
    if (op == "srf_props") {
      NurbsSurface ks;
      ks.raw() = s;
      if (Wants(want, "area")) rec.out["area"] = Num(ks.ApproximateArea());  // the kernel's tessellation area (50 x 50 cells), not an exact integral
      if (Wants(want, "bbox")) {
        ON_BoundingBox bb;
        s.GetTightBoundingBox(bb);
        rec.out["bbox"] = "[" + Num(bb.m_min.x) + "," + Num(bb.m_min.y) + "," + Num(bb.m_min.z) + "," + Num(bb.m_max.x) + "," + Num(bb.m_max.y) + "," + Num(bb.m_max.z) + "]";
      }
      if (Wants(want, "ctrlpts")) rec.out["ctrlpts"] = std::to_string(s.CVCount(0) * s.CVCount(1));
      if (Wants(want, "degreeu")) rec.out["degreeu"] = std::to_string(s.Degree(0));
      if (Wants(want, "degreev")) rec.out["degreev"] = std::to_string(s.Degree(1));
      rec.extra["route"] = Esc("NurbsSurface::ApproximateArea");
      return true;
    }
    const ON_Interval du = s.Domain(0), dv = s.Domain(1);
    std::vector<std::array<double, 3>> pts, nrm;
    for (const J& uv : args.at("uv").a) {
      const double u = du.ParameterAt(uv.a.at(0).num()), v = dv.ParameterAt(uv.a.at(1).num());
      const ON_3dPoint p = s.PointAt(u, v);
      ON_3dVector n = s.NormalAt(u, v);
      n.Unitize();
      pts.push_back({p.x, p.y, p.z});
      nrm.push_back({n.x, n.y, n.z});
    }
    if (Wants(want, "points")) rec.out["points"] = VecsJson(pts);
    if (Wants(want, "normals")) rec.out["normals"] = VecsJson(nrm);
    if (Wants(want, "domain")) rec.out["domain"] = "[" + Num(du.Min()) + "," + Num(du.Max()) + "," + Num(dv.Min()) + "," + Num(dv.Max()) + "]";
    rec.extra["route"] = Esc("ON_NurbsSurface::PointAt/NormalAt");
    return true;
  }
  if (op == "unit_scale") {
    rec.out["value"] = Num(k::UnitScaleFactor(UnitByName(args.at("from").str()), UnitByName(args.at("to").str())));
    return true;
  }
  if (op == "unit_box_volume") {
    const double s = k::UnitScaleFactor(UnitByName(args.at("from").str()), UnitByName(args.at("to").str()));
    const Brep b = Brep::BoxWelded(0, 0, 0, args.at("dx").num() * s, args.at("dy").num() * s, args.at("dz").num() * s);
    MeasureBrep(b, want, rec);
    rec.extra["route"] = Esc("BoxWelded(scaled dims)");
    return true;
  }
  if (op == "intersect_line_circle") {
    const double r = args.at("r").num(), h = args.at("h").num(), L = 5.0 * r;
    const NurbsCurve line = NurbsCurve::FromControlPoints({Point3d(-L, h, 0), Point3d(L, h, 0)}, 1);
    const NurbsCurve circle = CircleCurve(Point3d(0, 0, 0), r);
    k::IntersectOptions opt;
    opt.tolerance = kDocTol;
    std::vector<Point3d> pts;
    for (const auto& hit : k::IntersectCurves(line.raw(), circle.raw(), opt)) pts.push_back(hit.point);
    if (Wants(want, "count")) rec.out["count"] = std::to_string(pts.size());
    if (Wants(want, "points")) rec.out["points"] = PointsJson(pts);
    rec.extra["route"] = Esc("IntersectCurves");
    return true;
  }
  static const char* const kB[] = {"knot_remove", "crv_rebuild", "crv_fit", "srf_cyl_patch", "srf_knot_insert", "srf_degree_elevate", "srf_rebuild",
                                   "srf_offset", "planar_holes", "split_plane", "loft_options", "pipe", "sweep1", "mesh_brep", "mesh_box", "mesh_sphere",
                                   "mesh_cylinder", "mesh_boolean", "subd_box", "subd_subdivide", "subd_quadsphere", "closest_circle", "closest_line",
                                   "closest_nurbs", "closest_sphere", "closest_box", "closest_surface", "intersect_line_sphere", "intersect_plane_plane",
                                   "intersect_curve_plane", "intersect_line_box", "intersect_line_brep_sphere", "intersect_cyl_cyl", "intersect_plane_cyl",
                                   "mesh_ray", "degenerate"};
  for (const char* name : kB)
    if (op == name) throw Refusal("UnsupportedOperation", "no kernel route wired yet for " + op);
  return false;
}
