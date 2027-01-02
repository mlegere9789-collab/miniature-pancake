// SQ18 r3 test repair: BestFitLine (geom_ops.cpp) refusals. A point set with a non-finite coordinate (in x, in y or in z, each on its own), fewer than two points, a point set with no
// extent (all points equal) and one with no unique principal axis (a circle's worth of equal spread) give no line (false); collinear points give the line through them from the
// first to the last along the axis with zero deviation.
//
// Oracle: points (0,0,0), (1,2,3), (2,4,6) lie on the line through the origin with direction (1,2,3): the principal axis, ends (0,0,0) and (2,4,6) (the extreme projections), rms 0.
// A square's four corners spread equally in both in-plane directions, so there is no single best axis: refused.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "test_registry.h"

namespace {
// The fitted segment runs between two end points in either direction (the sign of an eigenvector is arbitrary).
bool Ends(const ON_Line& l, const ON_3dPoint& a, const ON_3dPoint& b) {
  return (l.from.DistanceTo(a) < 1e-9 && l.to.DistanceTo(b) < 1e-9) || (l.from.DistanceTo(b) < 1e-9 && l.to.DistanceTo(a) < 1e-9);
}
}  // namespace

D8_EXTRA_TEST(Sq18R3BestFitLineRefusesNonFiniteCoordinatesAndAmbiguousSets) {
  using dino8::kernel::BestFitLine;
  using dino8::kernel::Point3d;
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  ON_Line line;
  const std::vector<Point3d> good = {Point3d(0, 0, 0), Point3d(1, 2, 3), Point3d(2, 4, 6)};
  double rms = -1.0;
  d8test::Check(BestFitLine(good, line, &rms) && rms >= 0.0 && rms < 1e-12 && Ends(line, ON_3dPoint(0, 0, 0), ON_3dPoint(2, 4, 6)),
                "three collinear points: the line from (0,0,0) to (2,4,6) with zero deviation");
  for (int axis = 0; axis < 3; ++axis) {
    for (double bad : {nan, inf, -inf}) {
      std::vector<Point3d> pts = good;
      double* c = axis == 0 ? &pts[1].x : axis == 1 ? &pts[1].y : &pts[1].z;
      *c = bad;
      ON_Line unused;
      d8test::Check(!BestFitLine(pts, unused), (std::string("a ") + (std::isnan(bad) ? "NaN" : "infinite") + " coordinate in " + (axis == 0 ? "x" : axis == 1 ? "y" : "z") + " is refused").c_str());
    }
  }
  ON_Line unused;
  d8test::Check(!BestFitLine({}, unused) && !BestFitLine({Point3d(1, 2, 3)}, unused), "no point and one point give no line");
  d8test::Check(!BestFitLine({Point3d(1, 2, 3), Point3d(1, 2, 3), Point3d(1, 2, 3)}, unused), "three equal points have no extent: no line");
  d8test::Check(!BestFitLine({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)}, unused), "the corners of a square have no single principal axis: no line");
  ON_Line two;
  d8test::Check(BestFitLine({Point3d(1, 1, 1), Point3d(4, 5, 1)}, two) && Ends(two, ON_3dPoint(1, 1, 1), ON_3dPoint(4, 5, 1)),
                "two points: the line between them");
}
