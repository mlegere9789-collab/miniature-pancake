// SQ25 r2 test repair, bend by a typed angle and the curve deformation report (kernel deform.h). The expected values are worked out in the comments with closed forms and a brute-force
// recomputation written in this file from the public point map only (never from the code that fills the report).
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/deform.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

const double kPi = 3.14159265358979323846;
Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
bool NearP(const Point3d& a, const Point3d& b, double tol = 1e-12) { return a.DistanceTo(b) <= tol; }

// The deviation measured by the rule of the curve deformation: the bar (0,0,0)-(10,0,0) with 2^k equal pieces, the map applied to the piece ends gives the polyline of the result; the check
// points are the quarter, half and three-quarter points of every piece, where the true image bend(point) is compared with the point of the polyline at the same parameter.
double BarDeviation(const PointMap& map, int k) {
  const int n = 1 << k;
  double worst = 0;
  for (int i = 0; i < n; ++i) {
    const double s0 = static_cast<double>(i) / n, s1 = static_cast<double>(i + 1) / n;
    const Point3d a = map(P(10 * s0, 0, 0)), b = map(P(10 * s1, 0, 0));
    for (int j = 1; j <= 3; ++j) {
      const double f = j / 4.0, s = s0 + (s1 - s0) * f;
      const Point3d truth = map(P(10 * s, 0, 0)), lin = a + (b - a) * f;
      worst = std::max(worst, truth.DistanceTo(lin));
    }
  }
  return worst;
}

template <class F>
bool ThrowsInvalid(F f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}
}  // namespace

// D8-BLENDER-SPLIT-0269 (bend by a typed angle, the bent bar). By hand:
// (1) An angle of exactly 1 radian is a real bend, not the identity: spine (0,0,0)-(10,0,0) bent towards +y through 1 rad has radius R = 10 / 1 = 10 and its end lands on
//     (R sin 1, R (1 - cos 1), 0) = (8.414709848, 4.596976941, 0).
// (2) The bar (0,0,0)-(10,0,0), a straight piece of degree 1, bent through pi/2 towards +y (R = 20/pi) and refined by midpoint knots: after k rounds it has 2^k pieces and so 2^k + 1
//     control points. The result of round k is the polyline through the bent piece ends, whose deviation from the true image at the quarter points is recomputed in BarDeviation. The
//     rounds used are the first k whose deviation is at most the tolerance 1e-4; the report states that k, that deviation, the 2^k + 1 control points and 0 for the second direction.
// (3) With 2 rounds allowed and a tolerance of 1e-9 the deformation fails; the report then holds the smallest deviation seen (the last round, k = 2, the deviation falls with every
//     round: asserted from the recomputation), 2 rounds, 5 control points. With no round allowed the original two points are checked alone: failure with the deviation of k = 0, one
//     round-free control net of 2 points; with the identity map and a tolerance of 1e-6 the deformation succeeds with 0 rounds, deviation 0 and 2 control points.
// (4) A map that returns a point with a single non-finite coordinate is refused, whichever coordinate it is.
D8_EXTRA_TEST(Sq25R2BendByOneRadianAndTheCurveDeformationReport) {
  const double L = 10.0, theta = kPi / 2;
  const PointMap one = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), 1.0);
  d8test::Check(NearP(one(P(L, 0, 0)), P(10 * std::sin(1.0), 10 * (1 - std::cos(1.0)), 0)), "a bend of exactly 1 radian is a bend: the end lands on (10 sin 1, 10 (1 - cos 1), 0)");
  const PointMap bend = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), theta);
  const NurbsCurve bar = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(L, 0, 0)}, 1);
  int expect_k = 0;
  while (BarDeviation(bend, expect_k) > 1e-4) ++expect_k;
  d8test::Check(expect_k >= 3 && expect_k <= 8, "the bar needs a few refinement rounds to follow the arc to 1e-4 (recomputed)");
  NurbsCurve out;
  DeformReport rep;
  rep.v_count = 77;
  const Result r = DeformCurve(bar, bend, 1e-4, out, &rep);
  d8test::Check(r == Result::Ok && rep.refinements == expect_k, "the report states the number of refinement rounds used");
  d8test::Check(std::fabs(rep.achieved_deviation - BarDeviation(bend, expect_k)) <= 1e-9 && rep.achieved_deviation <= 1e-4, "the report states the deviation of the accepted round");
  d8test::Check(rep.u_count == (1 << expect_k) + 1 && out.ControlPointCount() == rep.u_count && rep.v_count == 0, "the report states 2^k + 1 control points and 0 in the second direction");
  DeformReport fail;
  fail.v_count = 77;
  const Result rf = DeformCurve(bar, bend, 1e-9, out, &fail, 2);
  const double w0 = BarDeviation(bend, 0), w1 = BarDeviation(bend, 1), w2 = BarDeviation(bend, 2);
  d8test::Check(rf == Result::Failed && w2 < w1 && w1 < w0, "a tolerance of 1e-9 fails within two rounds, the deviation falling with every round");
  d8test::Check(std::fabs(fail.achieved_deviation - w2) <= 1e-9 && fail.refinements == 2 && fail.u_count == 5 && fail.v_count == 0, "the failure report holds the smallest deviation seen, 2 rounds, 5 control points");
  DeformReport none;
  const Result r0 = DeformCurve(bar, bend, 1e-9, out, &none, 0);
  d8test::Check(r0 == Result::Failed && std::fabs(none.achieved_deviation - w0) <= 1e-9 && none.refinements == 0 && none.u_count == 2, "with no round allowed the original net is checked alone and fails with its own deviation");
  DeformReport idr;
  idr.achieved_deviation = 5;
  const PointMap identity = [](Point3d p) { return p; };
  d8test::Check(DeformCurve(bar, identity, 1e-6, out, &idr) == Result::Ok && idr.refinements == 0 && idr.achieved_deviation <= 1e-12 && idr.u_count == 2 && idr.v_count == 0, "the identity map needs no refinement: 0 rounds, deviation 0, 2 control points");
  const PointMap nan_x = [](Point3d p) { return P(std::numeric_limits<double>::quiet_NaN(), p.y, p.z); };
  const PointMap nan_y = [](Point3d p) { return P(p.x, std::numeric_limits<double>::quiet_NaN(), p.z); };
  const PointMap inf_z = [](Point3d p) { return P(p.x, p.y, std::numeric_limits<double>::infinity()); };
  d8test::Check(ThrowsInvalid([&] { DeformCurve(bar, nan_x, 1e-3, out, nullptr); }) && ThrowsInvalid([&] { DeformCurve(bar, nan_y, 1e-3, out, nullptr); }) && ThrowsInvalid([&] { DeformCurve(bar, inf_z, 1e-3, out, nullptr); }),
                "a map that returns a point with one non-finite coordinate is refused (x, y or z)");
}
