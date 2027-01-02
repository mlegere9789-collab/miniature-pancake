// SQ18 r3 test repair: a point cloud answers neighbour queries from a spatial index that it builds on first use; the index must be dropped whenever a point is appended or a
// point is moved, or a query after the change would answer from the old points. (A cloud made from point objects is appended one point at a time.)
//
// Oracle: points on the x axis at 0, 10 and 20 and a query point at (1, 0, 0): the distances are 1, 9 and 19, so the nearest is point 0 at distance 1. Appending a point at
// 1.2 makes it the nearest after the existing point 0 (distance 0.2 < 1: it is the nearest outright); moving that point to x = 50 makes point 0 the nearest again.
#include <cmath>
#include <vector>

#include "dino8/kernel/point_cloud.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3PointCloudIndexIsRebuiltAfterAnAppendAndAMove) {
  using dino8::kernel::Point3d;
  using dino8::kernel::PointCloud;
  PointCloud cloud;
  for (double x : {0.0, 10.0, 20.0}) cloud.AppendPoint(Point3d(x, 0, 0));
  const Point3d q(1, 0, 0);
  auto nearest = cloud.KNearest(q, 1);
  d8test::Check(nearest.size() == 1 && nearest[0].index == 0 && std::fabs(nearest[0].distance - 1.0) < 1e-12, "three points on the x axis: the nearest to (1,0,0) is point 0 at distance 1");
  cloud.AppendPoint(Point3d(1.2, 0, 0));
  nearest = cloud.KNearest(q, 1);
  d8test::Check(cloud.PointCount() == 4 && nearest.size() == 1 && nearest[0].index == 3 && std::fabs(nearest[0].distance - 0.2) < 1e-12, "after appending a point at 1.2 the nearest is that new point (index 3, distance 0.2)");
  const auto within = cloud.PointsWithinRadius(q, 5.0);
  d8test::Check(within.size() == 2 && within[0].index == 3 && within[1].index == 0, "within radius 5 of (1,0,0): the new point first (0.2), then point 0 (1)");
  cloud.SetPointAt(3, Point3d(50, 0, 0));
  nearest = cloud.KNearest(q, 1);
  d8test::Check(nearest.size() == 1 && nearest[0].index == 0 && std::fabs(nearest[0].distance - 1.0) < 1e-12, "after moving that point to x = 50 the nearest is point 0 again");
  const auto moved = cloud.PointsWithinRadius(Point3d(50, 0, 0), 0.5);
  d8test::Check(moved.size() == 1 && moved[0].index == 3 && moved[0].distance < 1e-12, "a query at x = 50 finds the moved point (index 3, distance 0)");
  PointCloud copy = cloud;
  copy.AppendPoint(Point3d(1.05, 0, 0));
  d8test::Check(copy.KNearest(q, 1)[0].index == 4 && cloud.KNearest(q, 1)[0].index == 0, "a copy that gets another point answers with it, the original is not affected");
}
