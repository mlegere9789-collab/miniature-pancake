// SQ18 r3 test repair: CurvesThroughSurfaceControlPoints (geom_ops.cpp), the degree argument at its low end. The curve through a row of control points has the
// requested degree limited to 1 .. (points - 1): a request of 0 or a negative one gives the degree-1 curve (the polyline through the points), as a request above the
// limit gives the highest degree the points allow.
//
// Oracle: a 4 x 2 control net at x = i, y = j, z = i^2 (j = 0, 1). The row along u at j has points (0,j,0) (1,j,1) (2,j,4) (3,j,9): a degree-1 interpolating curve is the polyline
// through them, so its control points are the data points themselves, its point at the parameter of the second data point is (1,j,1), and its control point count is 4.
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3GuideCurveDegreeIsLimitedFromBelowAndAbove) {
  using dino8::kernel::CurvesThroughSurfaceControlPoints;
  using dino8::kernel::NurbsSurface;
  using dino8::kernel::Point3d;
  std::vector<Point3d> grid;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 2; ++j) grid.push_back(Point3d(i, j, static_cast<double>(i * i)));
  const NurbsSurface s = NurbsSurface::FromControlGrid(grid, 4, 2, 3, 1);
  for (int asked : {0, -1, -7, 1}) {
    const auto rows = CurvesThroughSurfaceControlPoints(s, true, asked);
    bool ok = rows.size() == 2;
    for (size_t j = 0; j < rows.size() && ok; ++j) {
      ok = rows[j].Degree() == 1 && rows[j].ControlPointCount() == 4;
      for (int i = 0; i < 4 && ok; ++i) ok = rows[j].ControlPointAt(i).DistanceTo(Point3d(i, static_cast<double>(j), static_cast<double>(i * i))) < 1e-9;
    }
    d8test::Check(ok, ("a requested degree of " + std::to_string(asked) + " gives the degree-1 polyline through the four control points of each row").c_str());
  }
  const auto high = CurvesThroughSurfaceControlPoints(s, true, 9);
  d8test::Check(high.size() == 2 && high[0].Degree() == 3 && high[1].Degree() == 3, "a requested degree of 9 through four points is limited to 3");
  const auto cols = CurvesThroughSurfaceControlPoints(s, false, 0);
  bool colok = cols.size() == 4;
  for (size_t i = 0; i < cols.size() && colok; ++i) colok = cols[i].Degree() == 1 && cols[i].ControlPointCount() == 2;
  d8test::Check(colok, "along v (two points per column) the degree is 1 for any request, one segment per column");
}

// HandleCurve (geom_ops.cpp): the chain of cubic Bezier spans is a three-dimensional, non-rational, degree-3 NURBS with 3 (n - 1) + 1 control points. Its knots are the
// span index repeated three times at every anchor (order + control points - 2 = 3 n values of the OpenNURBS convention, where the two end knots each lack one repeat).
// Oracle: n = 3 anchors: 7 control points, 9 knots, the knots 0 0 0 1 1 1 2 2 2.
D8_EXTRA_TEST(Sq18R3HandleCurveIsAThreeDimensionalNonRationalBezierChain) {
  using dino8::kernel::BezierAnchor;
  using dino8::kernel::HandleCurve;
  using dino8::kernel::NurbsCurve;
  using dino8::kernel::Point3d;
  using dino8::kernel::Vector3d;
  std::vector<BezierAnchor> a(3);
  a[0] = {Point3d(0, 0, 0), Vector3d(0, 0, 0), Vector3d(1, 2, 0)};
  a[1] = {Point3d(4, 0, 0), Vector3d(-1.5, 1, 0), Vector3d(1.5, -1, 0)};
  a[2] = {Point3d(8, 2, 1), Vector3d(-1, 0.5, 0.25), Vector3d(0, 0, 0)};
  const NurbsCurve c = HandleCurve(a);
  const ON_NurbsCurve& r = c.raw();
  d8test::Check(r.Dimension() == 3 && !r.IsRational() && r.Order() == 4 && r.CVCount() == 7, "dimension 3, not rational, order 4, 7 control points");
  const double want[9] = {0, 0, 0, 1, 1, 1, 2, 2, 2};
  bool knots = r.KnotCount() == 9;
  for (int i = 0; i < 9 && knots; ++i) knots = r.Knot(i) == want[i];
  d8test::Check(knots, "the knot vector is 0 0 0 1 1 1 2 2 2");
  const double second[6] = {0, 0, 0, 1, 1, 1};
  const NurbsCurve one = HandleCurve({a[0], a[1]});
  bool knots2 = one.raw().KnotCount() == 6 && one.raw().CVCount() == 4;
  for (int i = 0; i < 6 && knots2; ++i) knots2 = one.raw().Knot(i) == second[i];
  d8test::Check(knots2, "two anchors: 4 control points and the knots 0 0 0 1 1 1");
}
