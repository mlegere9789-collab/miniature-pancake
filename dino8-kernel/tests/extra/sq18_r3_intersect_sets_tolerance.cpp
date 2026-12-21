// SQ18 r3 test repair: IntersectTwoSets takes the intersection tolerance of the caller. Two lines that pass each other at a distance of 0.01 (one along x at z = 0, one along y at
// z = 0.01, crossing in plan at (5, 0)) intersect within a tolerance of 0.05, not within 1e-3 or the default 1e-6; a tolerance that is not positive is refused.
//
// Oracle: the gap between the two lines is the difference of their heights, 0.01 exactly (the closest points are (5, 0, 0) and (5, 0, 0.01)).
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3IntersectTwoSetsUsesTheTolerancePassedIn) {
  using dino8::kernel::IntersectTwoSets;
  using dino8::kernel::NurbsCurve;
  using dino8::kernel::Point3d;
  const std::vector<NurbsCurve> a = {NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(10, 0, 0)}, 1)};
  const std::vector<NurbsCurve> b = {NurbsCurve::FromControlPoints({Point3d(5, -5, 0.01), Point3d(5, 5, 0.01)}, 1)};
  const auto loose = IntersectTwoSets(a, b, 0.05);
  d8test::Check(loose.size() == 1 && loose[0].a_index == 0 && loose[0].b_index == 0 && std::fabs(loose[0].point.x - 5.0) < 1e-3 && std::fabs(loose[0].point.y) < 1e-3, "lines 0.01 apart intersect within tolerance 0.05: one hit at (5, 0)");
  d8test::Check(IntersectTwoSets(a, b, 1e-3).empty() && IntersectTwoSets(a, b).empty(), "the same lines do not intersect within tolerance 0.001 or the default 1e-6");
  bool refused = true;
  for (double tol : {0.0, -0.1, std::nan("")}) {
    bool threw = false;
    try {
      IntersectTwoSets(a, b, tol);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    refused = refused && threw;
  }
  d8test::Check(refused, "a tolerance of 0, a negative one and NaN are refused");
}
