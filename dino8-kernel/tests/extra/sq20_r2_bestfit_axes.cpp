// SQ20 repair squad r2: extra assertions for D8-RHINO-CURVE-0077 (best-fit line through points). Oracle (derived before reading the implementation):
// take an orthonormal frame (d, e, f) and the centre m, and the six points m +- a d, m +- b e, m +- c f. The sum of d_i d_j over them is
// 2 a^2 d d^T + 2 b^2 e e^T + 2 c^2 f f^T, so for a > b > c the covariance has the eigenvector d with the largest eigenvalue: the best-fit line passes through
// the centroid m (the points are symmetric about it), runs along +-d, and its two ends are the extreme projections m -+ a d (length 2 a). The squared distances
// of the points from that line are 0, b^2 (twice) and c^2 (twice), so rms = sqrt((2 b^2 + 2 c^2) / 6). Frames chosen so that the Jacobi pivot ratio
// (aqq - app) / (2 apq) is exactly 0 (d = (1,1,0)/sqrt2 and (1,-1,0)/sqrt2: equal xx and yy), positive and negative, and the long axis is each of the three
// coordinate axes in turn (so the sort of the eigenvalues puts a different column first).
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "test_registry.h"

namespace {
using dino8::kernel::BestFitLine;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

struct Frame { Vector3d d, e, f; const char* name; };

bool CheckFrame(const Frame& fr, const Point3d& m, double a, double b, double c) {
  std::vector<Point3d> pts;
  for (double s : {1.0, -1.0}) {
    pts.push_back(m + s * a * fr.d);
    pts.push_back(m + s * b * fr.e);
    pts.push_back(m + s * c * fr.f);
  }
  ON_Line line;
  double rms = -1.0;
  if (!BestFitLine(pts, line, &rms)) return false;
  const Point3d e0 = m - a * fr.d, e1 = m + a * fr.d;
  const bool forward = line.from.DistanceTo(e0) < 1e-9 && line.to.DistanceTo(e1) < 1e-9;
  const bool backward = line.from.DistanceTo(e1) < 1e-9 && line.to.DistanceTo(e0) < 1e-9;
  const double wantRms = std::sqrt((2.0 * b * b + 2.0 * c * c) / 6.0);
  return (forward || backward) && std::fabs(rms - wantRms) < 1e-9;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2BestFitLineFollowsTheLongAxisOfEveryFrameIncludingEqualDiagonalCovariance) {
  const double r2 = std::sqrt(2.0);
  const Point3d m(2.0, -1.0, 5.0);
  const Frame frames[] = {
      {Vector3d(1 / r2, 1 / r2, 0), Vector3d(1 / r2, -1 / r2, 0), Vector3d(0, 0, 1), "diagonal +x+y (equal xx and yy, positive xy)"},
      {Vector3d(1 / r2, -1 / r2, 0), Vector3d(1 / r2, 1 / r2, 0), Vector3d(0, 0, 1), "diagonal +x-y (equal xx and yy, negative xy)"},
      {Vector3d(2.0 / 3, 1.0 / 3, 2.0 / 3), Vector3d(2.0 / 3, -2.0 / 3, -1.0 / 3), Vector3d(1.0 / 3, 2.0 / 3, -2.0 / 3), "tilted frame (2,1,2)/3"},
      {Vector3d(2.0 / 3, -2.0 / 3, -1.0 / 3), Vector3d(1.0 / 3, 2.0 / 3, -2.0 / 3), Vector3d(2.0 / 3, 1.0 / 3, 2.0 / 3), "tilted frame (2,-2,-1)/3"},
      {Vector3d(0, 0, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0), "z axis longest"},
      {Vector3d(0, 1, 0), Vector3d(0, 0, 1), Vector3d(1, 0, 0), "y axis longest"},
      {Vector3d(1, 0, 0), Vector3d(0, 1, 0), Vector3d(0, 0, 1), "x axis longest"},
      {Vector3d(0, 1 / r2, 1 / r2), Vector3d(0, 1 / r2, -1 / r2), Vector3d(1, 0, 0), "diagonal +y+z (equal yy and zz)"},
      {Vector3d(1 / r2, 0, -1 / r2), Vector3d(1 / r2, 0, 1 / r2), Vector3d(0, 1, 0), "diagonal +x-z (equal xx and zz)"},
  };
  for (const Frame& fr : frames) {
    const std::string what = std::string("best-fit line along the long axis of the frame ") + fr.name;
    d8test::Check(CheckFrame(fr, m, 3.0, 1.0, 0.5), what.c_str());
  }
}

// A point with a NaN or infinite coordinate makes the whole fit refuse (false), whichever coordinate carries it and wherever in the list the point is.
D8_EXTRA_TEST(Sq20R2BestFitLineRefusesANonFiniteCoordinateInAnyAxis) {
  const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
  const std::vector<Point3d> good = {Point3d(0, 0, 0), Point3d(1, 0.2, 0.1), Point3d(2, -0.1, 0.0), Point3d(3, 0.1, 0.2)};
  ON_Line line;
  d8test::Check(BestFitLine(good, line), "the finite points have a best-fit line");
  for (double bad : {nan, inf, -inf}) {
    for (int axis = 0; axis < 3; ++axis) {
      for (size_t at : {size_t(0), size_t(2)}) {
        std::vector<Point3d> pts = good;
        if (axis == 0) pts[at].x = bad; else if (axis == 1) pts[at].y = bad; else pts[at].z = bad;
        ON_Line l2;
        d8test::Check(!BestFitLine(pts, l2), "a point with a non-finite coordinate in x, y or z makes the fit refuse");
      }
    }
  }
}
