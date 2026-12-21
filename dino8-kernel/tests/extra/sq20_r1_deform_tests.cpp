// SQ20 repair squad r1: added assertions for D8-BLENDER-SPLIT-0269 (Bend with a typed angle): the curve deformation that carries a bend reports what it measured,
// and refuses a bend map that produces a point that is not finite. Oracles are closed forms written in the comments.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/deform.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

template <class F>
bool Throws20d(F f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}
}  // namespace

// A bar from (0,0,0) to (10,0,0) of degree 1 (two control points) bent by pi/2 towards +y: R = 10 / (pi/2) = 20/pi, an arc (R sin phi, R (1 - cos phi)) with phi = (pi/2) u at the
// fraction u of the bar. The deformation checks the result at the fractions 1/4, 1/2 and 3/4 of every span: with no refinement the chord from (0,0) to (R,R) is compared with the arc
// there, worst = max over u in {1/4, 1/2, 3/4} of |arc(u) - (uR, uR)| (the value is written out below, not read from the code). Each refinement round inserts the midpoint of every
// span of a degree 1 curve, so after r rounds there are 2^r spans and 2^r + 1 control points. A curve has no second direction: v_count is 0.
D8_EXTRA_TEST(Sq20R1BendReportsTheDeviationItMeasuredAndRefusesNonFiniteMaps) {
  const double kPi = 3.14159265358979323846;
  const double L = 10.0, theta = kPi / 2, R = 20.0 / kPi;
  const PointMap bend = MakeBendByAngle(Point3d(0, 0, 0), Point3d(L, 0, 0), Point3d(5, 1, 0), theta);
  const NurbsCurve bar = NurbsCurve::FromControlPoints(std::vector<Point3d>{Point3d(0, 0, 0), Point3d(L, 0, 0)}, 1);
  double worst0 = 0.0;
  for (int k = 1; k <= 3; ++k) {
    const double u = k / 4.0, phi = theta * u;
    worst0 = std::max(worst0, std::hypot(R * std::sin(phi) - u * R, R * (1.0 - std::cos(phi)) - u * R));
  }
  NurbsCurve out, untouched = bar;
  DeformReport rep;
  rep.achieved_deviation = -1.0;
  const Result r0 = DeformCurve(bar, bend, 1e-4, out, &rep, 0);
  d8test::Check(r0 == Result::Failed, "bend: with no refinement allowed the straight two point bar misses the 1e-4 tolerance");
  d8test::Check(std::fabs(rep.achieved_deviation - worst0) < 1e-9 && rep.refinements == 0 && rep.u_count == 2 && rep.v_count == 0, "bend: the failed run reports the deviation of the chord from the arc (worst of u = 1/4, 1/2, 3/4), 0 rounds, 2 control points, v_count 0");
  d8test::Check(worst0 > 1.0 && worst0 < 3.0, "bend: the written-out deviation of the chord is about 1.86 (a sanity bound of the reference)");

  for (int round = 0; round < 2; ++round) {
    const double tol = round == 0 ? 1e-4 : 0.1;
    NurbsCurve bent;
    DeformReport r;
    r.v_count = 7;
    r.refinements = -3;
    r.achieved_deviation = -1.0;
    const Result res = DeformCurve(bar, bend, tol, bent, &r);
    d8test::Check(res == Result::Ok && r.v_count == 0 && r.refinements >= 1, "bend: a bent bar is accepted after at least one refinement round, v_count 0");
    d8test::Check(r.u_count == (1 << r.refinements) + 1 && r.u_count == bent.ControlPointCount(), "bend: after r rounds the degree 1 bar has 2^r + 1 control points, as reported");
    d8test::Check(r.achieved_deviation > 0.0 && r.achieved_deviation <= tol, "bend: the reported deviation is positive (an arc is not a polyline) and within the tolerance asked for");
    static int rounds_fine = 0;
    if (round == 0) rounds_fine = r.refinements;
    else d8test::Check(r.refinements < rounds_fine, "bend: a coarser tolerance needs fewer refinement rounds");
  }
  d8test::Check(!Throws20d([&] { NurbsCurve o; DeformCurve(bar, [](Point3d) { return Point3d(0, 0, 0); }, 1e-4, o); }), "a map that stays finite is accepted");
  d8test::Check(Throws20d([&] { NurbsCurve o; DeformCurve(bar, [](Point3d) { return Point3d(std::nan(""), 0, 0); }, 1e-4, o); }), "a map that returns NaN in x is refused");
  d8test::Check(Throws20d([&] { NurbsCurve o; DeformCurve(bar, [](Point3d) { return Point3d(0, std::nan(""), std::nan("")); }, 1e-4, o); }), "a map that returns NaN in y and z is refused");
  d8test::Check(Throws20d([&] { NurbsCurve o; DeformCurve(bar, [](Point3d) { return Point3d(0, 0, INFINITY); }, 1e-4, o); }), "a map that returns an infinite z is refused");
  d8test::Check(Throws20d([&] { NurbsCurve o; DeformCurve(bar, [](Point3d p) { return p.x > 5.0 ? Point3d(0, -INFINITY, 0) : p; }, 1e-4, o); }), "a map that fails only at the far end of the bar is refused");
  (void)untouched;
}

// The verification of a deformed curve looks at the quarter points of every span of the mesh of knots: a map that only disturbs the bar near 3/4 of its length must be refused
// at round 0, so the bar is refined until the disturbance is followed. The tent map p -> p + (0, max(0, 1/2 (1 - |x - 7.5| / 0.625)), 0) is piecewise linear with kinks at x = 6.875, 7.5 and
// 8.125, all at multiples of 10/16 of the bar, so the refined degree 1 bar follows it exactly once it has 16 spans: the result at x = 7.5 (3/4 of the bar) must be (7.5, 0.5, 0).
// A rational curve is deformed through its Euclidean control points and keeps its weights: the quarter circle (5,0,2) to (0,5,2) of radius 5 about (0,0,2) (weights 1, sqrt2/2, 1)
// bent by pi/2 stays within 1e-2 of the bend of the original arc at the same 17 parameters, in z as well.
D8_EXTRA_TEST(Sq20R1DeformCurveFollowsADisturbanceAt3Over4AndKeepsRationalWeights) {
  const double kPi = 3.14159265358979323846;
  const NurbsCurve bar = NurbsCurve::FromControlPoints(std::vector<Point3d>{Point3d(0, 0, 0), Point3d(10, 0, 0)}, 1);
  const PointMap tent = [](Point3d p) { return Point3d(p.x, p.y + std::max(0.0, 0.5 * (1.0 - std::fabs(p.x - 7.5) / 0.625)), p.z); };
  NurbsCurve out;
  DeformReport rep;
  const Result r = DeformCurve(bar, tent, 1e-4, out, &rep);
  d8test::Check(r == Result::Ok && rep.refinements >= 1 && rep.achieved_deviation <= 1e-4, "tent: the bar is refined until the disturbance near 3/4 of its length is followed");
  const Interval dom = out.Domain();
  const Point3d mid = out.PointAt(dom.min + 0.75 * (dom.max - dom.min));
  d8test::Check(std::fabs(mid.x - 7.5) < 1e-9 && std::fabs(mid.y - 0.5) < 1e-4 && std::fabs(mid.z) < 1e-9, "tent: the result at 3/4 of the bar is (7.5, 0.5, 0)");

  ON_NurbsCurve nc(3, true, 3, 3);
  const double w = std::sqrt(2.0) / 2;
  nc.SetCV(0, ON_4dPoint(5, 0, 2, 1));
  nc.SetCV(1, ON_4dPoint(5 * w, 5 * w, 2 * w, w));
  nc.SetCV(2, ON_4dPoint(0, 5, 2, 1));
  nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
  NurbsCurve arc;
  arc.raw() = nc;
  const PointMap bend = MakeBendByAngle(Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(5, 1, 0), kPi / 2);
  NurbsCurve bent;
  DeformReport rr;
  const Result rq = DeformCurve(arc, bend, 1e-3, bent, &rr);
  d8test::Check(rq == Result::Ok && bent.raw().IsRational(), "arc: the deformed rational quarter circle is accepted and stays rational");
  double worst = 0.0;
  for (int i = 0; i <= 16; ++i) {
    const double u = i / 16.0;
    const Interval ad = arc.Domain(), bd = bent.Domain();
    const Point3d expect = bend(arc.PointAt(ad.min + u * (ad.max - ad.min)));
    worst = std::max(worst, expect.DistanceTo(bent.PointAt(bd.min + u * (bd.max - bd.min))));
  }
  d8test::Check(worst < 1e-2, "arc: the bent rational arc stays within 1e-2 of the bend of the original arc, z included");
}

// MakeBendByAngle: a spine of length exactly 1e-12 is refused as having no length, 2e-12 is accepted.
D8_EXTRA_TEST(Sq20R1BendSpineLengthLimit) {
  d8test::Check(Throws20d([] { MakeBendByAngle(Point3d(0, 0, 0), Point3d(1e-12, 0, 0), Point3d(0, 1, 0), 1.0); }), "bend: a spine of length 1e-12 is refused");
  d8test::Check(!Throws20d([] { MakeBendByAngle(Point3d(0, 0, 0), Point3d(2e-12, 0, 0), Point3d(0, 1, 0), 1.0); }), "bend: a spine of length 2e-12 is accepted");
}
