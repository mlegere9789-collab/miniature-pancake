// SPLITGEO batch, solids and curve splitting: residual clauses checked against the independent python oracle
// (tools/xo/family_harness/gen_splitgeo.py -> data/sq28_splitgeo_data.h): closed-form volumes and areas of the basic solids, and
// closed-form lengths (quadrature written out in python) of the pieces of curves split at two parameters.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "data/sq28_splitgeo_data.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;

Point3d P3(const sq28geo::V3& v) { return Point3d(v.v[0], v.v[1], v.v[2]); }
Vector3d V3d(const sq28geo::V3& v) { return Vector3d(v.v[0], v.v[1], v.v[2]); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }
double Rel(double a, double b) { return std::fabs(a - b) / std::fabs(b); }

Brep Make(const sq28geo::SolidCase& c) {
  const Point3d o = P3(c.origin);
  const Vector3d ax = V3d(c.axis);
  const double a = c.size.v[0], b = c.size.v[1], h = c.size.v[2];
  switch (c.kind) {
    case 0: return Brep::Sphere(o, a);
    case 1: return Brep::SphereWelded(o, a);
    case 2: return Brep::Torus(o, ax, a, b);
    case 3: return Brep::TorusWelded(o, ax, a, b);
    case 4: return Brep::CylinderWelded(o, ax, a, b);
    case 5: return Brep::ConeWelded(o, ax, a, b, h);
    case 6: return Brep::Box(o.x, o.y, o.z, o.x + a, o.y + b, o.z + h);
    default: return Brep::BoxWelded(o.x, o.y, o.z, o.x + a, o.y + b, o.z + h);
  }
}

}  // namespace

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0031 c1 the volume of a sphere, a torus, a cylinder, a cone frustum and a box (welded and plain constructors, any centre and axis) equals the closed form to 1e-9 relative
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0031 c2 the surface area of the cap-free solids (sphere, torus) and of boxes equals the closed form to 1e-9 relative
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0031 c3 the volume is positive and does not depend on where the solid sits or how its axis points (same solid at the origin and moved)
D8_EXTRA_TEST(Sq28SplitGeoVolumeAndAreaOfTheBasicSolidsMatchTheClosedForms) {
  for (const auto& c : sq28geo::kSolidCases) {
    const std::string tag = std::string(c.name) + ": ";
    const Brep b = Make(c);
    const double v = b.Volume();
    d8test::Check(v > 0.0, (tag + "volume is positive").c_str());
    d8test::Check(Rel(v, c.volume) < 1e-9, Msg(tag + "volume equals the closed form (relative error)", Rel(v, c.volume)).c_str());
    if (c.area > 0.0) d8test::Check(Rel(b.Area(), c.area) < 1e-9, Msg(tag + "area equals the closed form (relative error)", Rel(b.Area(), c.area)).c_str());
  }
  // c3: the same torus and cone frustum at the origin on z and moved/tilted give the same volume as each other
  const Brep t0 = Brep::TorusWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 3.0, 0.5);
  const Brep t1 = Brep::TorusWelded(Point3d(7, -4, 2), Vector3d(1, 2, 2), 3.0, 0.5);
  d8test::Check(Rel(t0.Volume(), t1.Volume()) < 1e-9, "a torus keeps its volume when moved and tilted");
  const Brep k0 = Brep::ConeWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 3.0, 1.0, 4.0);
  const Brep k1 = Brep::ConeWelded(Point3d(5, 5, 5), Vector3d(-3, 1, 0.5), 3.0, 1.0, 4.0);
  d8test::Check(Rel(k0.Volume(), k1.Volume()) < 1e-9, "a cone frustum keeps its volume when moved and tilted");
}

namespace {

NurbsCurve CurveFor(const sq28geo::SplitCase& c) {
  if (c.kind == 1) {
    std::vector<Point3d> pts;
    for (const auto& p : c.ctrl) pts.push_back(P3(p));
    return NurbsCurve::FromControlPoints(pts, 1);
  }
  const int n = static_cast<int>(c.ctrl.size());
  bool rational = false;
  for (const double w : c.w) rational = rational || w != 1.0;
  ON_NurbsCurve nc;
  nc.Create(3, rational, n, n);  // a single Bezier span: order = control count
  for (int i = 0; i < n - 1; ++i) {
    nc.SetKnot(i, 0.0);
    nc.SetKnot(n - 1 + i, 1.0);
  }
  for (int i = 0; i < n; ++i) {
    const double w = c.w[static_cast<size_t>(i)];
    nc.SetCV(i, ON_4dPoint(w * c.ctrl[static_cast<size_t>(i)].v[0], w * c.ctrl[static_cast<size_t>(i)].v[1], w * c.ctrl[static_cast<size_t>(i)].v[2], w));
  }
  NurbsCurve k;
  k.raw() = nc;
  return k;
}

}  // namespace

// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0003 c1 splitting a line, a Bezier curve of degree 3 or 4, a rational conic and a polyline at two parameters gives three pieces that keep the parent's parameter ranges
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0003 c2 the pieces have the closed-form lengths (oracle quadrature) and the two outer pieces together are the whole minus the middle
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0003 c3 every piece point is the parent's point at the same relative position, and the pieces share their cut points exactly
// pinned (row not claimed, gate below policy): D8-RHINO-SPLIT-0003 c4 a split at either end of the domain or outside it is refused
D8_EXTRA_TEST(Sq28SplitGeoSplittingCurvesAtTwoParametersGivesThePiecesOfTheClosedFormLengths) {
  for (const auto& c : sq28geo::kSplitCases) {
    const std::string tag = std::string(c.name) + ": ";
    const NurbsCurve whole = CurveFor(c);
    const auto d = whole.Domain();
    const double a = d.min + c.fa * (d.max - d.min), b = d.min + c.fb * (d.max - d.min);
    NurbsCurve head, rest, mid, tail;
    const bool ok = whole.Split(a, head, rest) == Result::Ok && rest.Split(b, mid, tail) == Result::Ok;
    d8test::Check(ok, (tag + "two splits succeed").c_str());
    if (!ok) continue;
    const NurbsCurve* pieces[3] = {&head, &mid, &tail};
    const double lo[3] = {d.min, a, b}, hi[3] = {a, b, d.max};
    double wd = 0.0, wl = 0.0, wp = 0.0;
    for (int k = 0; k < 3; ++k) {
      const auto pd = pieces[k]->Domain();
      wd = std::max({wd, std::fabs(pd.min - lo[k]), std::fabs(pd.max - hi[k])});
      wl = std::max(wl, std::fabs(pieces[k]->LengthToTolerance(1e-10) - c.lengths[static_cast<size_t>(k)]));
      for (size_t q = 0; q < c.q.size(); ++q) wp = std::max(wp, pieces[k]->PointAt(pd.min + c.q[q] * (pd.max - pd.min)).DistanceTo(P3(c.piece_points[static_cast<size_t>(k) * c.q.size() + q])));
    }
    d8test::Check(wd < 1e-12, Msg(tag + "pieces keep the parent's parameter ranges", wd).c_str());
    d8test::Check(wl < 1e-8, Msg(tag + "piece lengths equal the oracle's", wl).c_str());
    const double whole_len = c.lengths[0] + c.lengths[1] + c.lengths[2];
    d8test::Check(std::fabs(head.LengthToTolerance(1e-10) + tail.LengthToTolerance(1e-10) - (whole_len - c.lengths[1])) < 1e-8, (tag + "outer pieces are the whole minus the middle").c_str());
    d8test::Check(wp < 1e-9, Msg(tag + "piece points are the parent's points", wp).c_str());
    d8test::Check(head.PointAt(head.Domain().max).DistanceTo(mid.PointAt(mid.Domain().min)) < 1e-12 &&
                      mid.PointAt(mid.Domain().max).DistanceTo(tail.PointAt(tail.Domain().min)) < 1e-12,
                  (tag + "pieces share their cut points exactly").c_str());
    NurbsCurve x, y;
    d8test::Check(whole.Split(d.min, x, y) == Result::Failed, (tag + "a split at the start is refused").c_str());
    d8test::Check(whole.Split(d.max, x, y) == Result::Failed, (tag + "a split at the end is refused").c_str());
    d8test::Check(whole.Split(d.max + 0.5, x, y) == Result::Failed, (tag + "a split beyond the end is refused").c_str());
    d8test::Check(whole.Split(d.min - 0.5, x, y) == Result::Failed, (tag + "a split before the start is refused").c_str());
  }
}
