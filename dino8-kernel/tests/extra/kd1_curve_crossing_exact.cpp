// KD1 defect 2: where a curve is extended (or trimmed, or split) to meet a boundary curve, the crossing it lands on is IntersectCurves()'s hit. That hit was
// polished by a Newton iteration that STOPPED as soon as the residual |A(ta) - B(tb)| was below opt.tolerance, so with the app's tolerance it was only as
// good as the tolerance (measured below: 3e-6 off at tolerance 1e-5). The tolerance is the bound on what counts as a hit, not the accuracy of the hit.
//
// Oracles (closed forms):
//   * the circle x^2 + y^2 = 25 (radius 5, centre the origin) and the line y = 3 meet at (4, 3, 0) and (-4, 3, 0) (the 3-4-5 triangle);
//   * the circle of radius 5 centred at (1, -2, 0) and the line through (1, 1, 0) with direction (1, 1, 0) / sqrt 2 (not axis-parallel):
//     points (1 + s, 1 + s) with (s)^2 + (3 + s)^2 = 25  =>  2 s^2 + 6 s - 16 = 0  =>  s = (-3 +- sqrt(41)) / 2;
//   * two lines: (0,0,0)-(10,5,0) and (0,4,0)-(8,-1,0) meet where 0.5 x = 4 - 0.625 x, x = 4 / 1.125 = 32/9, y = 16/9.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <opennurbs.h>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/surface_intersect.h"
#include "test_registry.h"

namespace {
using dino8::kernel::CurveCurveHit;
using dino8::kernel::IntersectCurves;
using dino8::kernel::IntersectOptions;

double Nearest(const std::vector<CurveCurveHit>& hits, double x, double y) {
  double best = 1e300;
  for (const CurveCurveHit& h : hits) best = std::min(best, std::hypot(h.point.x - x, h.point.y - y) + std::fabs(h.point.z));
  return best;
}
std::string Msg(const char* what, double tol, double err) {
  char buf[300];
  std::snprintf(buf, sizeof buf, "%s at tolerance %.0e: crossing %.3e from the exact point", what, tol, err);
  return buf;
}
}  // namespace

D8_EXTRA_TEST(Kd1CurveCrossingsAreExactWhateverTheTolerance) {
  const ON_ArcCurve circle(ON_Circle(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, 1)), 5.0));
  const ON_LineCurve line(ON_3dPoint(-8, 3, 0), ON_3dPoint(9, 3, 0));
  for (const double tol : {1e-3, 1e-5, 1e-6}) {
    IntersectOptions opt;
    opt.tolerance = tol;
    const std::vector<CurveCurveHit> hits = IntersectCurves(circle, line, opt);
    d8test::Check(hits.size() == 2, "circle and line: two crossings");
    const double e1 = Nearest(hits, 4.0, 3.0), e2 = Nearest(hits, -4.0, 3.0);
    d8test::Check(e1 < 1e-9 && e2 < 1e-9, Msg("circle r = 5 and the line y = 3, to 1e-9", tol, std::max(e1, e2)).c_str());
  }
  const double s1 = (-3.0 + std::sqrt(41.0)) / 2.0, s2 = (-3.0 - std::sqrt(41.0)) / 2.0;
  const ON_ArcCurve circle2(ON_Circle(ON_Plane(ON_3dPoint(1, -2, 0), ON_3dVector(0, 0, 1)), 5.0));
  const double r2 = std::sqrt(2.0);
  const ON_LineCurve oblique(ON_3dPoint(1 - 9 / r2 * 1.0, 1 - 9 / r2 * 1.0, 0), ON_3dPoint(1 + 9 / r2, 1 + 9 / r2, 0));
  for (const double tol : {1e-3, 1e-5}) {
    IntersectOptions opt;
    opt.tolerance = tol;
    const std::vector<CurveCurveHit> hits = IntersectCurves(circle2, oblique, opt);
    d8test::Check(hits.size() == 2, "oblique line and circle: two crossings");
    const double e1 = Nearest(hits, 1 + s1, 1 + s1), e2 = Nearest(hits, 1 + s2, 1 + s2);
    d8test::Check(e1 < 1e-9 && e2 < 1e-9, Msg("circle centred (1, -2) and an oblique line, to 1e-9", tol, std::max(e1, e2)).c_str());
  }
  {
    const ON_LineCurve a(ON_3dPoint(0, 0, 0), ON_3dPoint(10, 5, 0)), b(ON_3dPoint(0, 4, 0), ON_3dPoint(8, -1, 0));
    IntersectOptions opt;
    opt.tolerance = 1e-5;
    const std::vector<CurveCurveHit> hits = IntersectCurves(a, b, opt);
    d8test::Check(hits.size() == 1 && Nearest(hits, 32.0 / 9.0, 16.0 / 9.0) < 1e-12, Msg("two lines, to 1e-12", 1e-5, Nearest(hits, 32.0 / 9.0, 16.0 / 9.0)).c_str());
  }
}

// What the tolerance still decides: curves that miss each other by more than it have no hit, and a near-miss within it still is one.
D8_EXTRA_TEST(Kd1CurveCrossingToleranceStillDecidesWhatCountsAsAHit) {
  const ON_LineCurve a(ON_3dPoint(0, 0, 0), ON_3dPoint(10, 0, 0));
  const ON_LineCurve apart(ON_3dPoint(5, 1e-3, -1), ON_3dPoint(5, 1e-3, 1));  // passes 1e-3 above the line, never touching it
  IntersectOptions tight;
  tight.tolerance = 1e-5;
  d8test::Check(IntersectCurves(a, apart, tight).empty(), "two lines 1e-3 apart do not meet at tolerance 1e-5");
  IntersectOptions loose;
  loose.tolerance = 1e-2;
  d8test::Check(IntersectCurves(a, apart, loose).size() == 1, "two lines 1e-3 apart meet at tolerance 1e-2");
}

// The Extend path end to end: a cubic Bezier P(t) with control points (0,0,0), (1,2,0), (3,2,0), (4,0,0) (planar) is extended past its end (t = 1) up to the
// boundary line x = 4.4 (a line through the curve's own polynomial continuation). The oracle is the polynomial itself, evaluated in
// the test in Bernstein form and bisected for x(t*) = 6; the extended curve must end on that point to 1e-9 although the crossing was found at tolerance 1e-5.
D8_EXTRA_TEST(Kd1ExtendToABoundaryLandsOnTheExactCrossing) {
  using dino8::kernel::NurbsCurve;
  using dino8::kernel::Point3d;
  using dino8::kernel::Result;
  const std::vector<Point3d> P = {Point3d(0, 0, 0), Point3d(1, 2, 0), Point3d(3, 2, 0), Point3d(4, 0, 0)};
  auto bez = [&](double t) {
    const double s = 1 - t, b0 = s * s * s, b1 = 3 * s * s * t, b2 = 3 * s * t * t, b3 = t * t * t;
    return Point3d(b0 * P[0].x + b1 * P[1].x + b2 * P[2].x + b3 * P[3].x, b0 * P[0].y + b1 * P[1].y + b2 * P[2].y + b3 * P[3].y,
                   b0 * P[0].z + b1 * P[1].z + b2 * P[2].z + b3 * P[3].z);
  };
  // x(t) = 3 t (1-t)^2 + 9 (1-t) t^2 + 4 t^3 rises past t = 1 (x(1) = 4, x(1.2) = 4.464, peak about 4.6 near t = 1.35, then falls): bisect x(t) = 4.4 on [1, 1.3]
  double lo = 1.0, hi = 1.3;
  for (int i = 0; i < 100; ++i) {
    const double mid = 0.5 * (lo + hi);
    (bez(mid).x < 4.4 ? lo : hi) = mid;
  }
  const double tstar = 0.5 * (lo + hi);
  const Point3d want = bez(tstar);
  NurbsCurve curve = NurbsCurve::FromControlPoints(P, 3);
  NurbsCurve long_curve = curve;
  d8test::Check(long_curve.Extend(0.0, 2.0) == Result::Ok, "setup: the curve extended generously (to t = 2)");
  const ON_NurbsCurve& lc = long_curve.raw();
  const ON_LineCurve boundary(ON_3dPoint(4.4, -500, 0), ON_3dPoint(4.4, 500, 0));
  IntersectOptions opt;
  opt.tolerance = 1e-5;
  const std::vector<CurveCurveHit> hits = IntersectCurves(lc, boundary, opt);
  d8test::Check(!hits.empty(), "setup: the extended curve meets the boundary line x = 4.4");
  if (hits.empty()) return;
  NurbsCurve landed = curve;
  d8test::Check(landed.Extend(0.0, hits[0].ta) == Result::Ok, "Extend() to the crossing's parameter succeeds");
  const dino8::kernel::Point3d end = landed.PointAt(landed.Domain().max);
  const double err = std::sqrt((end.x - want.x) * (end.x - want.x) + (end.y - want.y) * (end.y - want.y) + (end.z - want.z) * (end.z - want.z));
  char msg[200];
  std::snprintf(msg, sizeof msg, "the extended curve ends %.3e from the exact boundary crossing (limit 1e-9)", err);
  d8test::Check(err < 1e-9, msg);
}
