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
