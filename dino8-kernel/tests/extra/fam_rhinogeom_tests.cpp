// Rhinogeom family: nine Register rows of the Rhino lane (curve drawing helpers and measured values), each checked against the tables of
// data/fam_rhinogeom_data.h, which tools/xo/family_harness/gen_rhinogeom.py computes in Python (exact Fractions, Bernstein and Cox-de Boor
// forms, breadth-first search). One registered test per row.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include <opennurbs.h>

#include "data/fam_rhinogeom_data.h"
#include "dino8/kernel/cad2d_sketch.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/rhinogeom_calc.h"
#include "fam_harness.h"
#include "fam_rhinogeom_types.h"
#include "test_registry.h"

namespace fam_rhinogeom {
namespace {

namespace rg = dino8::kernel::rhinogeom_calc;
using dino8::kernel::Mesh;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

Point3d Pt(const V3& v) { return Point3d(v.x, v.y, v.z); }
Vector3d Vec(const V3& v) { return Vector3d(v.x, v.y, v.z); }

double Scale(double want) { return std::max(1.0, std::fabs(want)); }

void CheckPoint(const char* row, const char* label, const std::string& what, const Point3d& got, const V3& want, double rel) {
  const double s = std::max({1.0, std::fabs(want.x), std::fabs(want.y), std::fabs(want.z)});
  famh::CheckNumber(row, label, what + " x", got.x, want.x, rel * s);
  famh::CheckNumber(row, label, what + " y", got.y, want.y, rel * s);
  famh::CheckNumber(row, label, what + " z", got.z, want.z, rel * s);
}

void CheckVec(const char* row, const char* label, const std::string& what, const Vector3d& got, const V3& want, double rel) {
  CheckPoint(row, label, what, Point3d(got.x, got.y, got.z), want, rel);
}

NurbsCurve MakeCurve(int degree, const std::vector<V3>& cps, const std::vector<double>& ws, const std::vector<double>& knots) {
  bool rational = false;
  for (double w : ws) rational = rational || w != 1.0;
  ON_NurbsCurve nurbs(3, rational, degree + 1, static_cast<int>(cps.size()));
  for (std::size_t i = 0; i < cps.size(); ++i) {
    if (rational) {
      nurbs.SetCV(static_cast<int>(i), ON_4dPoint(cps[i].x * ws[i], cps[i].y * ws[i], cps[i].z * ws[i], ws[i]));
    } else {
      nurbs.SetCV(static_cast<int>(i), ON_3dPoint(cps[i].x, cps[i].y, cps[i].z));
    }
  }
  for (std::size_t i = 0; i < knots.size(); ++i) nurbs.SetKnot(static_cast<int>(i), knots[i]);
  NurbsCurve out;
  out.raw() = nurbs;
  return out;
}

rg::Hyperbola ToHyperbola(const HypFrame& f) {
  rg::Hyperbola h;
  h.center = Pt(f.center);
  h.transverse = Vec(f.transverse);
  h.conjugate = Vec(f.conjugate);
  h.a = f.a;
  h.b = f.b;
  return h;
}

void CheckFrame(const char* row, const char* label, const rg::Hyperbola& h, const HypFrame& want) {
  CheckPoint(row, label, "centre", h.center, want.center, 1e-12);
  CheckVec(row, label, "transverse axis", h.transverse, want.transverse, 1e-12);
  CheckVec(row, label, "conjugate axis", h.conjugate, want.conjugate, 1e-12);
  famh::CheckNumber(row, label, "a", h.a, want.a, 1e-12 * Scale(want.a));
  famh::CheckNumber(row, label, "b", h.b, want.b, 1e-12 * Scale(want.b));
}

bool BuildHyperbola(const HypBuildCase& c, rg::Hyperbola& h) {
  if (c.kind == 0) return rg::HyperbolaFromFociAndPoint(Pt(c.in1), Pt(c.in2), Pt(c.in3), h);
  if (c.kind == 1) return rg::HyperbolaFromVerticesAndFocus(Pt(c.in1), Pt(c.in2), Pt(c.in3), Vec(c.hint), h);
  return rg::HyperbolaFromCoefficients(Pt(c.in1), Vec(c.in2), Vec(c.hint), c.coeff_a, c.coeff_b, h);
}

}  // namespace
}  // namespace fam_rhinogeom

using namespace fam_rhinogeom;

D8_EXTRA_TEST(FamRhinogeomCurve0105) {
  const char* row = "D8-RHINO-CURVE-0105";
  namespace sk = dino8::kernel::cad2d::sketch_detail;
  using dino8::kernel::cad2d::P2;
  for (int pass = 0; pass < 2; ++pass) {
    for (const DpCase& c : DpCases()) {
      const bool tie = c.kept != c.kept_last;
      if (tie != (pass == 1)) continue;
      std::vector<P2> pts;
      for (const P2d& p : c.pts) pts.push_back(P2{p.x, p.y});
      const std::vector<size_t> got = sk::Simplify(pts, c.tol);
      std::vector<int> g(got.begin(), got.end());
      // clause: D8-RHINO-CURVE-0105 c1
      // clause: D8-RHINO-CURVE-0105 c2
      std::string label = std::string(row) + " [" + c.label + "] kept vertex indices";
      d8test::Check(g == c.kept, label.c_str());
      if (tie) {
        std::string guard = std::string(row) + " [" + c.label + "] the tie case distinguishes the earlier from the later of equal worst distances";
        d8test::Check(g != c.kept_last, guard.c_str());
      }
    }
  }
}

D8_EXTRA_TEST(FamRhinogeomCurve0060) {
  const char* row = "D8-RHINO-CURVE-0060";
  for (const HypBuildCase& c : HypBuildCases()) {
    rg::Hyperbola h;
    const bool ok = BuildHyperbola(c, h);
    // clause: D8-RHINO-CURVE-0060 c1
    // clause: D8-RHINO-CURVE-0060 c2
    // clause: D8-RHINO-CURVE-0060 c3
    famh::CheckNumber(row, c.label, c.ok ? "built" : "refused", ok ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    if (c.ok && ok) CheckFrame(row, c.label, h, c.expect);
  }
  for (const HypArcCase& c : HypArcCases()) {
    NurbsCurve arc;
    const bool ok = rg::HyperbolaArc(ToHyperbola(c.frame), c.branch, c.r, arc);
    // clause: D8-RHINO-CURVE-0060 c4
    famh::CheckNumber(row, c.label, c.ok ? "arc built" : "arc refused", ok ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    if (!c.ok || !ok) continue;
    famh::CheckNumber(row, c.label, "degree", arc.Degree(), 2, 0.0);
    famh::CheckNumber(row, c.label, "dimension of the space", arc.raw().Dimension(), 3, 0.0);
    famh::CheckNumber(row, c.label, "rational", arc.raw().IsRational() ? 1.0 : 0.0, 1.0, 0.0);
    famh::CheckNumber(row, c.label, "control point count", arc.ControlPointCount(), 3, 0.0);
    famh::CheckNumber(row, c.label, "domain start", arc.Domain().min, 0.0, 0.0);
    famh::CheckNumber(row, c.label, "domain end", arc.Domain().max, 1.0, 0.0);
    for (int i = 0; i < 3; ++i) {
      const std::string n = "control point " + std::to_string(i);
      CheckPoint(row, c.label, n, arc.ControlPointAt(i), c.cps[static_cast<std::size_t>(i)], 1e-12);
      famh::CheckNumber(row, c.label, "weight " + std::to_string(i), arc.WeightAt(i), c.ws[static_cast<std::size_t>(i)],
                        1e-12 * Scale(c.ws[static_cast<std::size_t>(i)]));
    }
    for (const Sample& s : c.samples) {
      const Point3d p = arc.PointAt(s.t);
      CheckPoint(row, c.label, "point at t = " + std::to_string(s.t), p, s.p, 1e-12);
      // clause: D8-RHINO-CURVE-0060 c5
      const double diff = std::fabs(p.DistanceTo(Pt(c.f1)) - p.DistanceTo(Pt(c.f2)));
      famh::CheckNumber(row, c.label, "difference of the focal distances at t = " + std::to_string(s.t), diff, 2.0 * c.frame.a,
                        1e-12 * Scale(c.frame.a));
    }
  }
}

D8_EXTRA_TEST(FamRhinogeomCurve0011) {
  const char* row = "D8-RHINO-CURVE-0011";
  for (const MeetCase& c : MeetCases()) {
    rg::MeetResult r;
    r.point = r.a0 = r.a1 = r.b0 = r.b1 = Point3d(9, 9, 9);  // a refusal must leave this untouched
    const bool met = rg::MeetLines(Pt(c.a0), Pt(c.a1), Pt(c.b0), Pt(c.b1), c.tol, r);
    // clause: D8-RHINO-CURVE-0011 c1
    // clause: D8-RHINO-CURVE-0011 c2
    famh::CheckNumber(row, c.label, c.ok ? "meets" : "does not meet", met ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    if (!c.ok || !met) {
      famh::CheckNumber(row, c.label, "result untouched on refusal", r.point.x + r.a0.x + r.a1.x + r.b0.x + r.b1.x, 45.0, 0.0);
      famh::CheckNumber(row, c.label, "moved ends untouched on refusal", r.moved_a + r.moved_b, -2.0, 0.0);
      continue;
    }
    CheckPoint(row, c.label, "common point", r.point, c.point, 1e-12);
    CheckPoint(row, c.label, "first line start", r.a0, c.na0, 1e-12);
    CheckPoint(row, c.label, "first line end", r.a1, c.na1, 1e-12);
    CheckPoint(row, c.label, "second line start", r.b0, c.nb0, 1e-12);
    CheckPoint(row, c.label, "second line end", r.b1, c.nb1, 1e-12);
    famh::CheckNumber(row, c.label, "end of the first line that moved", r.moved_a, c.moved_a, 0.0);
    famh::CheckNumber(row, c.label, "end of the second line that moved", r.moved_b, c.moved_b, 0.0);
  }
}

D8_EXTRA_TEST(FamRhinogeomCurve0133) {
  const char* row = "D8-RHINO-CURVE-0133";
  for (const GrevilleCase& c : GrevilleCases()) {
    const NurbsCurve curve = MakeCurve(c.degree, c.cps, c.ws, c.knots);
    // clause: D8-RHINO-CURVE-0133 c1
    const std::vector<Point3d> cps = rg::ControlPointsAsPoints(curve);
    // the accessors the points are read through refuse an index outside the curve
    for (int bad : {-1, curve.ControlPointCount()}) {
      bool threw = false;
      try {
        (void)curve.ControlPointAt(bad);
      } catch (const std::out_of_range&) {
        threw = true;
      }
      famh::CheckNumber(row, c.label, "control point index " + std::to_string(bad) + " refused", threw ? 1.0 : 0.0, 1.0, 0.0);
    }
    for (int bad : {-1, curve.KnotCount()}) {
      bool threw = false;
      try {
        (void)curve.KnotAt(bad);
      } catch (const std::out_of_range&) {
        threw = true;
      }
      famh::CheckNumber(row, c.label, "knot index " + std::to_string(bad) + " refused", threw ? 1.0 : 0.0, 1.0, 0.0);
    }
    famh::CheckNumber(row, c.label, "number of control points as points", static_cast<double>(cps.size()), static_cast<double>(c.cps.size()), 0.0);
    for (std::size_t i = 0; i < cps.size() && i < c.cps.size(); ++i) CheckPoint(row, c.label, "control point " + std::to_string(i), cps[i], c.cps[i], 1e-12);
    std::vector<Point3d> edit{Point3d(9, 9, 9)};  // a leftover from an earlier call must never survive
    const bool ok = rg::GrevilleEditPoints(curve, edit);
    // clause: D8-RHINO-CURVE-0133 c2
    // clause: D8-RHINO-CURVE-0133 c3
    famh::CheckNumber(row, c.label, c.ok ? "edit points made" : "edit points refused", ok ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    if (!c.ok || !ok) {
      famh::CheckNumber(row, c.label, "no edit points on refusal", static_cast<double>(edit.size()), 0.0, 0.0);
      continue;
    }
    famh::CheckNumber(row, c.label, "number of edit points", static_cast<double>(edit.size()), static_cast<double>(c.pts.size()), 0.0);
    for (std::size_t i = 0; i < edit.size() && i < c.pts.size(); ++i) CheckPoint(row, c.label, "edit point " + std::to_string(i), edit[i], c.pts[i], 1e-12);
  }
}

D8_EXTRA_TEST(FamRhinogeomCurve0133Empty) {
  std::vector<Point3d> edit{Point3d(9, 9, 9)};
  d8test::Check(!rg::GrevilleEditPoints(NurbsCurve(), edit), "D8-RHINO-CURVE-0133 an empty curve has no edit points");
  d8test::Check(edit.empty(), "D8-RHINO-CURVE-0133 an empty curve leaves the output list empty");
  d8test::Check(rg::ControlPointsAsPoints(NurbsCurve()).empty(), "D8-RHINO-CURVE-0133 an empty curve has no control points");
}

D8_EXTRA_TEST(FamRhinogeomSurf0035) {
  const char* row = "D8-RHINO-SURF-0035";
  for (const ProjectCase& c : ProjectCases()) {
    const NurbsCurve src = MakeCurve(c.degree, c.cps, c.ws, c.knots);
    NurbsCurve out;
    const bool ok = rg::ProjectCurveToPlane(src, Pt(c.origin), Vec(c.normal), out);
    // clause: D8-RHINO-SURF-0035 c1
    famh::CheckNumber(row, c.label, "projected", ok ? 1.0 : 0.0, 1.0, 0.0);
    if (!ok) continue;
    famh::CheckNumber(row, c.label, "degree kept", out.Degree(), c.degree, 0.0);
    famh::CheckNumber(row, c.label, "knot count kept", out.KnotCount(), static_cast<double>(c.knots.size()), 0.0);
    for (std::size_t i = 0; i < c.knots.size(); ++i) famh::CheckNumber(row, c.label, "knot " + std::to_string(i), out.KnotAt(static_cast<int>(i)), c.knots[i], 0.0);
    for (std::size_t i = 0; i < c.cps.size(); ++i) {
      CheckPoint(row, c.label, "projected control point " + std::to_string(i), out.ControlPointAt(static_cast<int>(i)), c.projected[i], 1e-12);
      famh::CheckNumber(row, c.label, "weight " + std::to_string(i), out.WeightAt(static_cast<int>(i)), c.ws[i], 1e-12 * Scale(c.ws[i]));
    }
    // clause: D8-RHINO-SURF-0035 c2
    for (const Sample& s : c.samples) {
      const Point3d p = out.PointAt(s.t);
      CheckPoint(row, c.label, "projected curve point at t = " + std::to_string(s.t), p, s.p, 1e-12);
      const Vector3d n = Vec(c.normal);
      const double dist = ((p - Pt(c.origin)) * n) / n.Length();
      famh::CheckNumber(row, c.label, "distance of that point from the plane", dist, 0.0, 1e-12 * Scale(std::fabs(s.p.x) + std::fabs(s.p.y) + std::fabs(s.p.z)));
    }
  }
  // clause: D8-RHINO-SURF-0035 c3
  const NurbsCurve line = MakeCurve(1, {{0, 0, 0}, {1, 1, 1}}, {1, 1}, {0, 1});
  NurbsCurve out;
  d8test::Check(!rg::ProjectCurveToPlane(line, Point3d(0, 0, 0), Vector3d(0, 0, 0), out), "D8-RHINO-SURF-0035 a zero normal is refused");
}

D8_EXTRA_TEST(FamRhinogeomCurve0125) {
  const char* row = "D8-RHINO-CURVE-0125";
  for (int pass = 0; pass < 2; ++pass) {
    for (const ChainCase& c : ChainCases()) {
      const bool boundary = std::string(c.label).find("the tolerance") != std::string::npos;
      if (boundary != (pass == 1)) continue;
      std::vector<rg::EndPair> ends;
      for (const ChainSeg& s : c.segs) ends.push_back(rg::EndPair{Pt(s.a), Pt(s.b)});
      const std::vector<std::vector<int>> got = rg::ChainCurves(ends, c.tol);
      // clause: D8-RHINO-CURVE-0125 c1
      // clause: D8-RHINO-CURVE-0125 c2
      const std::string label = std::string(row) + " [" + c.label + "] chains (members in index order, chains by smallest member)";
      d8test::Check(got == c.chains, label.c_str());
    }
  }
}

D8_EXTRA_TEST(FamRhinogeomAnnot0008) {
  const char* row = "D8-RHINO-ANNOT-0008";
  for (const LengthCase& c : LengthCases()) {
    // degree 1: knots 0, 1, 2, ...; degree 2 and 3 cases in the table are single Bezier spans (degree + 1 control points)
    std::vector<double> knots;
    const int n = static_cast<int>(c.cps.size());
    if (c.degree == 1) {
      for (int i = 0; i < n; ++i) knots.push_back(i);
    } else {
      for (int i = 0; i < c.degree; ++i) knots.push_back(0.0);
      for (int i = 0; i < c.degree; ++i) knots.push_back(1.0);
    }
    const NurbsCurve curve = MakeCurve(c.degree, c.cps, c.ws, knots);
    double got = -1.0;
    const bool ok = rg::PolylineCurveLength(curve, got);
    // clause: D8-RHINO-ANNOT-0008 c1
    // clause: D8-RHINO-ANNOT-0008 c2
    famh::CheckNumber(row, c.label, c.ok ? "value given" : "value refused", ok ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    famh::CheckNumber(row, c.label, "length", got, c.ok ? c.value : 0.0, 1e-12 * Scale(c.value));
  }
}

D8_EXTRA_TEST(FamRhinogeomAnnot0006) {
  const char* row = "D8-RHINO-ANNOT-0006";
  for (const PolygonCase& c : PolygonCases()) {
    std::vector<Point3d> pts;
    for (const V3& v : c.pts) pts.push_back(Pt(v));
    rg::PolygonProperties p;
    const bool ok = rg::PlanarPolygonProperties(pts, c.tol, p);
    // clause: D8-RHINO-ANNOT-0006 c1
    // clause: D8-RHINO-ANNOT-0006 c2
    famh::CheckNumber(row, c.label, c.ok ? "measured" : "refused", ok ? 1.0 : 0.0, c.ok ? 1.0 : 0.0, 0.0);
    if (!c.ok || !ok) continue;
    famh::CheckNumber(row, c.label, "area", p.area, c.area, 1e-12 * Scale(c.area));
    CheckPoint(row, c.label, "centroid", p.centroid, c.centroid, 1e-12);
  }
}

D8_EXTRA_TEST(FamRhinogeomAnnot0014) {
  const char* row = "D8-RHINO-ANNOT-0014";
  for (const MeshVolumeCase& c : MeshVolumeCases()) {
    ON_Mesh om;
    for (std::size_t i = 0; i < c.verts.size(); ++i) om.SetVertex(static_cast<int>(i), ON_3dPoint(c.verts[i].x, c.verts[i].y, c.verts[i].z));
    for (std::size_t f = 0; f < c.faces.size(); ++f) {
      const std::vector<int>& q = c.faces[f];
      if (q.size() == 3) {
        om.SetTriangle(static_cast<int>(f), q[0], q[1], q[2]);
      } else {
        om.SetQuad(static_cast<int>(f), q[0], q[1], q[2], q[3]);
      }
    }
    Mesh m;
    m.raw() = om;
    // clause: D8-RHINO-ANNOT-0014 c1
    // clause: D8-RHINO-ANNOT-0014 c2
    famh::CheckNumber(row, c.label, "volume", m.Volume(), c.volume, 1e-12 * Scale(c.volume));
  }
}
