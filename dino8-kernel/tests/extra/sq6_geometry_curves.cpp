// Register rows of the kernel-geometry factory (curve part), squad 6 geometry. Every oracle is written in the comment above its test
// before the code under test is looked at: control-point averaging worked out by hand, the principal axis of a covariance matrix from
// its closed form, lengths of polylines and circle arcs, the cubic Bernstein form, and interpolation through given points.
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;

Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }
bool Near(const Point3d& a, const Point3d& b, double tol) { return a.DistanceTo(b) <= tol; }

double At(const NurbsCurve& k, double fraction) {
  const auto d = k.Domain();
  return d.min + fraction * (d.max - d.min);
}

}  // namespace

// CURVE-0113 Smooth (curve): "Average control point positions of a curve with a factor and axis constraints, optionally keeping ends
// fixed." Oracle by hand: five control points (0,0,0) (1,3,2) (2,0,0) (3,3,2) (4,0,0), factor 1/2. With the ends fixed the new inner points are
// (1-f) p_i + f (p_{i-1} + p_{i+1}) / 2 over the OLD points: i=1: mean of (0,0,0),(2,0,0) = (1,0,0), new (1,1.5,1); i=2: mean of
// (1,3,2),(3,3,2) = (2,3,2), new (2,1.5,1); i=3: mean of (2,0,0),(4,0,0) = (3,0,0), new (3,1.5,1) (a sequential update would give i=2 the new
// value of i=1 and a different answer). With only y enabled x and z stay. With the ends free and f = 1 the end points go to their single
// neighbour: p0 -> (1,3,2) and p4 -> (3,3,2).
D8_EXTRA_TEST(Sq6GeoSmoothCurveAveragesControlPointsByTheFactorOnTheChosenAxesAndKeepsTheEnds) {
  using dino8::kernel::SmoothCurveControlPoints;
  const std::vector<Point3d> cp = {P(0, 0, 0), P(1, 3, 2), P(2, 0, 0), P(3, 3, 2), P(4, 0, 0)};
  const NurbsCurve original = NurbsCurve::FromControlPoints(cp, 3);
  NurbsCurve c = original;
  d8test::Check(SmoothCurveControlPoints(c, 0.5) == Result::Ok, "smoothing with factor 1/2 changes the curve");
  const Point3d want[5] = {P(0, 0, 0), P(1, 1.5, 1), P(2, 1.5, 1), P(3, 1.5, 1), P(4, 0, 0)};
  double dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, c.ControlPointAt(i).DistanceTo(want[i]));
  d8test::Check(dev < 1e-12, Msg("control points equal the hand-averaged positions (simultaneous update, ends fixed)", dev).c_str());
  d8test::Check(c.Degree() == 3 && c.ControlPointCount() == 5 && c.Domain().min == original.Domain().min && c.Domain().max == original.Domain().max, "degree, count and domain are unchanged");

  NurbsCurve only_y = original;
  SmoothCurveControlPoints(only_y, 0.5, false, true, false);
  const Point3d want_y[5] = {P(0, 0, 0), P(1, 1.5, 2), P(2, 1.5, 0), P(3, 1.5, 2), P(4, 0, 0)};
  dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, only_y.ControlPointAt(i).DistanceTo(want_y[i]));
  d8test::Check(dev < 1e-12, Msg("with only y enabled, x and z keep their old values", dev).c_str());

  NurbsCurve free_ends = original;
  d8test::Check(SmoothCurveControlPoints(free_ends, 1.0, true, true, true, false) == Result::Ok, "smoothing with free ends and factor 1");
  d8test::Check(Near(free_ends.ControlPointAt(0), P(1, 3, 2), 1e-12) && Near(free_ends.ControlPointAt(4), P(3, 3, 2), 1e-12), "free end points move onto their single neighbour");
  d8test::Check(Near(free_ends.ControlPointAt(1), P(1, 0, 0), 1e-12) && Near(free_ends.ControlPointAt(2), P(2, 3, 2), 1e-12), "inner points move onto the mean of their old neighbours (factor 1)");

  // Negative controls: factor 0, no axis and a factor outside [0, 1] do not change or are refused.
  NurbsCurve none = original;
  d8test::Check(SmoothCurveControlPoints(none, 0.0) == Result::NoOpAlreadySatisfied && Near(none.ControlPointAt(1), cp[1], 0), "factor 0 moves nothing");
  d8test::Check(SmoothCurveControlPoints(none, 0.5, false, false, false) == Result::NoOpAlreadySatisfied && Near(none.ControlPointAt(2), cp[2], 0), "no enabled axis moves nothing");
  bool threw = false;
  try { SmoothCurveControlPoints(none, 1.5); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a factor above 1 is rejected");

  // H7 hardening. Factor 1/4: (1 - f) p + f mean with f = 1/4 over the OLD points, ends fixed: i=1: 3/4 (1,3,2) + 1/4 (1,0,0) = (1, 2.25, 1.5); i=2: 3/4 (2,0,0) + 1/4 (2,3,2) = (2, 0.75, 0.5);
  // i=3: 3/4 (3,3,2) + 1/4 (3,0,0) = (3, 2.25, 1.5) (a swap of f and 1 - f would give 1/4 p + 3/4 mean).
  NurbsCurve quarter = original;
  SmoothCurveControlPoints(quarter, 0.25);
  const Point3d want_q[5] = {P(0, 0, 0), P(1, 2.25, 1.5), P(2, 0.75, 0.5), P(3, 2.25, 1.5), P(4, 0, 0)};
  dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, quarter.ControlPointAt(i).DistanceTo(want_q[i]));
  d8test::Check(dev < 1e-12, Msg("H7: factor 1/4 keeps 3/4 of the old position", dev).c_str());
  // Only z enabled: z becomes (0, 1, 1, 1, 0) (factor 1/2 over (0, 2, 0, 2, 0)), x and y keep their old values.
  NurbsCurve only_z = original;
  SmoothCurveControlPoints(only_z, 0.5, false, false, true);
  const Point3d want_z[5] = {P(0, 0, 0), P(1, 3, 1), P(2, 0, 1), P(3, 3, 1), P(4, 0, 0)};
  dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, only_z.ControlPointAt(i).DistanceTo(want_z[i]));
  d8test::Check(dev < 1e-12, Msg("H7: with only z enabled, x and y keep their old values", dev).c_str());
  // Only x enabled on a curve whose x is not already evenly spread: x = (0, 4, 1, 5, 2), factor 1, ends fixed: x_i becomes the mean of its old neighbours: (0, 0.5, 4.5, 1.5, 2); y = (0,1,2,3,4) stays.
  NurbsCurve skew = NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 1, 0), P(1, 2, 0), P(5, 3, 0), P(2, 4, 0)}, 3);
  SmoothCurveControlPoints(skew, 1.0, true, false, false);
  const Point3d want_x[5] = {P(0, 0, 0), P(0.5, 1, 0), P(4.5, 2, 0), P(1.5, 3, 0), P(2, 4, 0)};
  dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, skew.ControlPointAt(i).DistanceTo(want_x[i]));
  d8test::Check(dev < 1e-12, Msg("H7: with only x enabled the x coordinates become the means of the old neighbours", dev).c_str());
  // Two control points: with the ends fixed nothing can move; free ends with factor 1 move each onto its only neighbour (they swap).
  NurbsCurve two = NurbsCurve::FromControlPoints({P(0, 0, 0), P(2, 0, 0)}, 1);
  d8test::Check(SmoothCurveControlPoints(two, 0.5) == Result::NoOpAlreadySatisfied && Near(two.ControlPointAt(0), P(0, 0, 0), 0.0) && Near(two.ControlPointAt(1), P(2, 0, 0), 0.0), "H7: two control points with fixed ends: nothing moves");
  d8test::Check(SmoothCurveControlPoints(two, 1.0, true, true, true, false) == Result::Ok && Near(two.ControlPointAt(0), P(2, 0, 0), 1e-12) && Near(two.ControlPointAt(1), P(0, 0, 0), 1e-12), "H7: two free control points with factor 1 swap");
  // A rational curve keeps its weights and moves its Euclidean control points by the same rule.
  NurbsCurve rat = original;
  rat.SetWeightKeepingPositionAt(1, 2.0);
  rat.SetWeightKeepingPositionAt(3, 0.5);
  d8test::Check(SmoothCurveControlPoints(rat, 0.5) == Result::Ok, "H7: a rational curve can be smoothed");
  dev = 0.0;
  for (int i = 0; i < 5; ++i) dev = std::max(dev, rat.ControlPointAt(i).DistanceTo(want[i]));
  d8test::Check(dev < 1e-12 && rat.IsRational() && std::fabs(rat.WeightAt(1) - 2.0) < 1e-15 && std::fabs(rat.WeightAt(2) - 1.0) < 1e-15 && std::fabs(rat.WeightAt(3) - 0.5) < 1e-15,
                Msg("H7: the Euclidean control points follow the hand-averaged rule and the weights 1, 2, 1, 0.5, 1 are kept", dev).c_str());
  bool nan_threw = false;
  try { SmoothCurveControlPoints(none, std::nan("")); } catch (const std::invalid_argument&) { nan_threw = true; }
  d8test::Check(nan_threw, "H7: a NaN factor is rejected");
}

// CURVE-0077 LineThroughPt: "Fit a best-fit line through points, control points or point-cloud points." Oracle: (1) four points (0,0) (1,0)
// (2,1) (3,1): mean (1.5,0.5), Sxx = 5, Syy = 1, Sxy = 2, so tan 2 theta = 2 Sxy / (Sxx - Syy) = 1, theta = 22.5 degrees; the smaller
// eigenvalue is 3 - 2 sqrt 2, so the rms distance is sqrt((3 - 2 sqrt 2) / 4) = (sqrt 2 - 1) / 2. (2) The corners (+-2, +-1) of a rectangle in the
// tilted frame e1 = (1,2,2)/3, e2 = (2,1,-2)/3 around the centre (1,1,1): the line is the long axis, through the centre along e1, from -2 to
// +2, rms 1. (3) The same line comes from the control points of a curve and from the points of a point cloud. Negative controls: a single
// point, coincident points, and the corners of a square (no unique axis) have no line.
D8_EXTRA_TEST(Sq6GeoBestFitLineIsThePrincipalAxisThroughTheCentroidForPointsControlPointsAndClouds) {
  using dino8::kernel::BestFitLine;
  ON_Line line;
  double rms = -1;
  const std::vector<Point3d> pts = {P(0, 0, 0), P(1, 0, 0), P(2, 1, 0), P(3, 1, 0)};
  d8test::Check(BestFitLine(pts, line, &rms), "a line is found for the four points");
  const double theta = 22.5 * kPi / 180.0;
  const Vector3d dir = line.Direction();
  Vector3d unit = dir;
  unit.Unitize();
  d8test::Check(std::fabs(std::fabs(unit.x) - std::cos(theta)) < 1e-12 && std::fabs(std::fabs(unit.y) - std::sin(theta)) < 1e-12 && std::fabs(unit.z) < 1e-12, "the direction is 22.5 degrees from the x axis");
  d8test::Check(line.DistanceTo(P(1.5, 0.5, 0)) < 1e-12, "the line passes through the centroid (1.5, 0.5)");
  d8test::Check(std::fabs(rms - (std::sqrt(2.0) - 1.0) / 2.0) < 1e-12, Msg("rms distance is (sqrt 2 - 1) / 2", rms - (std::sqrt(2.0) - 1.0) / 2.0).c_str());

  const Vector3d e1(1.0 / 3, 2.0 / 3, 2.0 / 3), e2(2.0 / 3, 1.0 / 3, -2.0 / 3);
  const Point3d centre(1, 1, 1);
  const std::vector<Point3d> rect = {centre + 2 * e1 + e2, centre - 2 * e1 + e2, centre - 2 * e1 - e2, centre + 2 * e1 - e2};
  d8test::Check(BestFitLine(rect, line, &rms), "a line is found for the tilted rectangle corners");
  Vector3d u = line.Direction();
  u.Unitize();
  d8test::Check(std::fabs(std::fabs(u * e1) - 1.0) < 1e-12, "the line runs along the long axis e1");
  d8test::Check(line.DistanceTo(centre) < 1e-12 && std::fabs(line.Length() - 4.0) < 1e-12 && std::fabs(rms - 1.0) < 1e-12, "through the centre, 4 long, rms distance 1");
  // Control points and point cloud give the same line.
  ON_Line from_curve, from_cloud;
  NurbsCurve curve = NurbsCurve::FromControlPoints(rect, 3);
  d8test::Check(dino8::kernel::BestFitLineThroughControlPoints(curve, from_curve), "a line through the control points of a curve");
  dino8::kernel::PointCloud cloud;
  for (const Point3d& p : rect) cloud.AppendPoint(p);
  d8test::Check(dino8::kernel::BestFitLineThroughPointCloud(cloud, from_cloud), "a line through the points of a cloud");
  d8test::Check(std::fabs(from_curve.Length() - 4.0) < 1e-12 && from_curve.DistanceTo(centre) < 1e-12 && std::fabs(from_cloud.Length() - 4.0) < 1e-12 && from_cloud.DistanceTo(centre) < 1e-12, "both inputs give the same line as the points");
  // Negative controls.
  d8test::Check(!BestFitLine({P(1, 2, 3)}, line), "one point has no line");
  d8test::Check(!BestFitLine({P(1, 2, 3), P(1, 2, 3), P(1, 2, 3)}, line), "coincident points have no line");
  d8test::Check(!BestFitLine({P(1, 1, 0), P(-1, 1, 0), P(-1, -1, 0), P(1, -1, 0)}, line), "the corners of a square have no unique axis");
  // H7: 'no unique axis' is a relative gap of the two largest eigenvalues below 1e-12: a rectangle (+-1, +-(1 + 2e-13)) has the gap about 4e-13 of the larger and is refused, one (+-1, +-1.001) has a real axis.
  d8test::Check(!BestFitLine({P(1, 1 + 2e-13, 0), P(-1, 1 + 2e-13, 0), P(-1, -(1 + 2e-13), 0), P(1, -(1 + 2e-13), 0)}, line), "H7: a rectangle whose sides differ by 2e-13 relative is a round scatter: no axis");
  d8test::Check(BestFitLine({P(1, 1.001, 0), P(-1, 1.001, 0), P(-1, -1.001, 0), P(1, -1.001, 0)}, line) && std::fabs(std::fabs(line.Direction().y) / line.Direction().Length() - 1.0) < 1e-12, "H7: a rectangle whose sides differ by 0.1 percent has its long axis along y");
  // H7: non-finite input has no line: a NaN or infinite coordinate in any place is refused.
  d8test::Check(!BestFitLine({P(0, 0, 0), P(1, std::nan(""), 0), P(2, 1, 0)}, line) && !BestFitLine({P(0, 0, 0), P(1, 1, 0), P(2, 1, std::numeric_limits<double>::infinity())}, line) && !BestFitLine({P(std::nan(""), 0, 0), P(1, 1, 0)}, line), "H7: a NaN or infinite coordinate gives no line");
}

// CURVE-0065 InsertLineIntoCrv: "Replace the curve segment between two picked points with a straight line." Oracle: (1) the polyline
// (0,0) (4,0) (4,3) (8,3) (8,0) has the segments 4, 3, 4, 3; replacing the part between its vertices 1 and 3 (the points (4,0) and (8,3)) by
// their chord of length sqrt(16 + 9) = 5 leaves 4 + 5 + 3 = 12, and the removed vertex (4,3) is 12/5 = 2.4 away from the new curve. (2) For the
// half circle of radius 5, picking the points at 45 and 90 degrees keeps the arcs 0..45 (5 pi / 4) and 90..180 (5 pi / 2) and adds the chord
// 2 * 5 * sin(22.5 degrees): 3.75 pi + 3.8268343. Negative controls: equal parameters, a parameter outside the domain and a closed curve
// are refused and leave the output alone.
D8_EXTRA_TEST(Sq6GeoInsertLineIntoCurveReplacesTheSegmentBetweenTwoPointsByTheirChord) {
  using dino8::kernel::InsertLineIntoCurve;
  const NurbsCurve poly = NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 0, 0), P(4, 3, 0), P(8, 3, 0), P(8, 0, 0)}, 1);
  const double t1 = poly.ClosestPointParameter(P(4, 0, 0)), t3 = poly.ClosestPointParameter(P(8, 3, 0));
  NurbsCurve out;
  d8test::Check(InsertLineIntoCurve(poly, t1, t3, out) == Result::Ok, "the segment between the two vertices is replaced");
  d8test::Check(std::fabs(out.LengthToTolerance(1e-9) - 12.0) < 1e-7, Msg("the length is 4 + 5 + 3", out.LengthToTolerance(1e-9) - 12.0).c_str());
  d8test::Check(Near(out.PointAt(out.Domain().min), P(0, 0, 0), 1e-9) && Near(out.PointAt(out.Domain().max), P(8, 0, 0), 1e-9), "the end points are kept");
  double nearest = 1e9;
  for (int i = 0; i <= 400; ++i) nearest = std::min(nearest, out.PointAt(At(out, i / 400.0)).DistanceTo(P(4, 3, 0)));
  d8test::Check(nearest > 2.3 && nearest < 2.5, Msg("the dropped vertex (4,3) is about 2.4 from the new curve", nearest).c_str());
  NurbsCurve swapped;
  d8test::Check(InsertLineIntoCurve(poly, t3, t1, swapped) == Result::Ok && std::fabs(swapped.LengthToTolerance(1e-9) - 12.0) < 1e-7, "the two parameters may be given in either order");

  ON_ArcCurve arc_curve(ON_Arc(ON_Circle(ON_Plane::World_xy, 5.0), ON_Interval(0.0, kPi)));
  NurbsCurve half;
  arc_curve.GetNurbForm(half.raw());
  const double ta = half.ClosestPointParameter(P(5 * std::cos(kPi / 4), 5 * std::sin(kPi / 4), 0)), tb = half.ClosestPointParameter(P(0, 5, 0));
  NurbsCurve cut;
  d8test::Check(InsertLineIntoCurve(half, ta, tb, cut) == Result::Ok, "the arc between 45 and 90 degrees is replaced");
  const double want = 3.75 * kPi + 10.0 * std::sin(kPi / 8);
  d8test::Check(std::fabs(cut.LengthToTolerance(1e-9) - want) < 1e-4, Msg("length is 3.75 pi + 10 sin(22.5 degrees)", cut.LengthToTolerance(1e-9) - want).c_str());
  d8test::Check(Near(cut.PointAt(cut.Domain().min), P(5, 0, 0), 1e-9) && Near(cut.PointAt(cut.Domain().max), P(-5, 0, 0), 1e-9), "the half circle still runs from (5,0) to (-5,0)");
  // Negative controls.
  NurbsCurve keep = out;
  d8test::Check(InsertLineIntoCurve(poly, t1, t1, keep) == Result::Failed && Near(keep.PointAt(keep.Domain().max), P(8, 0, 0), 1e-9) && std::fabs(keep.LengthToTolerance(1e-9) - 12.0) < 1e-7, "equal parameters are refused and leave the output alone");
  d8test::Check(InsertLineIntoCurve(poly, -1.0, t3, keep) == Result::Failed && InsertLineIntoCurve(poly, t1, 99.0, keep) == Result::Failed, "parameters outside the domain are refused");
  ON_ArcCurve circle_curve(ON_Circle(ON_Plane::World_xy, 5.0));
  NurbsCurve circle;
  circle_curve.GetNurbForm(circle.raw());
  d8test::Check(InsertLineIntoCurve(circle, 0.2, 0.6, keep) == Result::Failed, "a closed curve is refused");

  // H7 hardening. Parameters at the ends of the domain are allowed ('strictly inside the ends or at them'). The polyline (0,0) (4,0) (4,3) (8,3) (8,0): from the start to the vertex (8,3) the chord is
  // |(8,3)| = sqrt 73 and the tail (8,3) (8,0) is 3 long: sqrt 73 + 3 = 11.5440037; from the vertex (4,0) to the end the result is the two segments 4 + 4 = 8; from the start to the end it is the chord of length 8.
  NurbsCurve head, tail, whole;
  d8test::Check(InsertLineIntoCurve(poly, poly.Domain().min, t3, head) == Result::Ok && std::fabs(head.LengthToTolerance(1e-9) - (std::sqrt(73.0) + 3.0)) < 1e-7 && Near(head.PointAt(head.Domain().min), P(0, 0, 0), 1e-9) && Near(head.PointAt(head.Domain().max), P(8, 0, 0), 1e-9),
                "H7: a parameter at the start of the domain replaces the head: sqrt 73 + 3");
  d8test::Check(InsertLineIntoCurve(poly, t1, poly.Domain().max, tail) == Result::Ok && std::fabs(tail.LengthToTolerance(1e-9) - 8.0) < 1e-7 && Near(tail.PointAt(tail.Domain().min), P(0, 0, 0), 1e-9) && Near(tail.PointAt(tail.Domain().max), P(8, 0, 0), 1e-9),
                "H7: a parameter at the end of the domain replaces the tail: 4 + 4");
  d8test::Check(InsertLineIntoCurve(poly, poly.Domain().min, poly.Domain().max, whole) == Result::Ok && std::fabs(whole.LengthToTolerance(1e-9) - 8.0) < 1e-7 && whole.Degree() == 1, "H7: both ends: the chord (0,0) (8,0) of length 8");
  // No silent degree change: the polyline stays degree 1 and the arc result keeps the arc's degree 2 (rational quadratic).
  d8test::Check(out.Degree() == 1 && cut.Degree() == half.Degree(), "H7: the result keeps the degree of the input curve");
  // The replaced part really is the straight chord: the middle of the new segment on the half circle is the midpoint of C(45 degrees) and C(90 degrees).
  const Point3d c45 = P(5 * std::cos(kPi / 4), 5 * std::sin(kPi / 4), 0), c90 = P(0, 5, 0), chord_mid = P(0.5 * (c45.x + c90.x), 0.5 * (c45.y + c90.y), 0);
  const double chord_gap = cut.ClosestPoint(chord_mid).DistanceTo(chord_mid);
  d8test::Check(chord_gap < 1e-6, Msg("H7: the midpoint of the two picked points is on the new curve", chord_gap).c_str());
}

// CURVE-0057 HandleCurve: "Draw chained Bezier curves with editable tangent handles." Oracle: three anchors with handles give two cubic
// Bezier spans over [0,1] and [1,2]; span k has the control points anchor_k, anchor_k + out_k, anchor_{k+1} + in_{k+1}, anchor_{k+1}, and its value at
// k + s is the Bernstein form (1-s)^3 P0 + 3 s (1-s)^2 P1 + 3 s^2 (1-s) P2 + s^3 P3 written out here. At an anchor with in = -out the one-sided
// derivatives agree (3 * out), with a bent handle they do not. Editing the out handle of the middle anchor moves span 1 only.
D8_EXTRA_TEST(Sq6GeoHandleCurveIsTheChainOfCubicBezierSpansOfTheAnchorsAndHandles) {
  using dino8::kernel::BezierAnchor;
  using dino8::kernel::HandleCurve;
  std::vector<BezierAnchor> a(3);
  a[0] = {P(0, 0, 0), Vector3d(0, 0, 0), Vector3d(1, 2, 0)};
  a[1] = {P(4, 0, 0), Vector3d(-1.5, 1, 0), Vector3d(1.5, -1, 0)};
  a[2] = {P(8, 2, 1), Vector3d(-1, 0.5, 0.25), Vector3d(0, 0, 0)};
  const NurbsCurve c = HandleCurve(a);
  d8test::Check(c.Degree() == 3 && c.ControlPointCount() == 7 && c.Domain().min == 0.0 && c.Domain().max == 2.0, "degree 3, 3 (n - 1) + 1 = 7 control points, domain [0, 2]");
  const auto bez = [](const Point3d p[4], double s) {
    const double b0 = (1 - s) * (1 - s) * (1 - s), b1 = 3 * s * (1 - s) * (1 - s), b2 = 3 * s * s * (1 - s), b3 = s * s * s;
    return Point3d(b0 * p[0].x + b1 * p[1].x + b2 * p[2].x + b3 * p[3].x, b0 * p[0].y + b1 * p[1].y + b2 * p[2].y + b3 * p[3].y, b0 * p[0].z + b1 * p[1].z + b2 * p[2].z + b3 * p[3].z);
  };
  const Point3d span0[4] = {a[0].point, a[0].point + a[0].out_handle, a[1].point + a[1].in_handle, a[1].point};
  const Point3d span1[4] = {a[1].point, a[1].point + a[1].out_handle, a[2].point + a[2].in_handle, a[2].point};
  double dev = 0.0;
  for (int i = 0; i <= 20; ++i) {
    const double s = i / 20.0;
    dev = std::max(dev, c.PointAt(s).DistanceTo(bez(span0, s)));
    dev = std::max(dev, c.PointAt(1.0 + s).DistanceTo(bez(span1, s)));
  }
  d8test::Check(dev < 1e-12, Msg("both spans equal their Bernstein forms", dev).c_str());
  Point3d p;
  Vector3d left, right;
  c.raw().Ev1Der(1.0, p, left, -1);
  c.raw().Ev1Der(1.0, p, right, +1);
  d8test::Check((left - Vector3d(4.5, -3, 0)).Length() < 1e-12 && (right - Vector3d(4.5, -3, 0)).Length() < 1e-12, "at the middle anchor both one-sided derivatives are 3 * out = (4.5, -3, 0)");
  // Negative control: a bent in-handle gives a corner; the same anchor with in = -out is smooth.
  std::vector<BezierAnchor> bent = a;
  bent[1].in_handle = Vector3d(-1.5, -1, 0);
  const NurbsCurve corner = HandleCurve(bent);
  Vector3d cl, cr;
  corner.raw().Ev1Der(1.0, p, cl, -1);
  corner.raw().Ev1Der(1.0, p, cr, +1);
  Vector3d ul = cl, ur = cr;
  ul.Unitize();
  ur.Unitize();
  d8test::Check((cr - Vector3d(4.5, -3, 0)).Length() < 1e-12 && ul * ur < 0.99, "a bent handle keeps the right derivative and makes a corner on the left");
  // Editing: changing the out handle of anchor 1 changes span 1 and leaves span 0.
  std::vector<BezierAnchor> edited = a;
  edited[1].out_handle = Vector3d(0.5, 3, 0);
  const NurbsCurve e = HandleCurve(edited);
  double span0_change = 0.0, span1_change = 0.0;
  for (int i = 0; i <= 20; ++i) {
    const double s = i / 20.0;
    span0_change = std::max(span0_change, e.PointAt(s).DistanceTo(c.PointAt(s)));
    span1_change = std::max(span1_change, e.PointAt(1.0 + s).DistanceTo(c.PointAt(1.0 + s)));
  }
  d8test::Check(span0_change < 1e-12 && span1_change > 0.1, Msg("editing a handle moves only the span it belongs to", span1_change).c_str());
  bool threw = false;
  try { HandleCurve({a[0]}); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "one anchor is not a curve");
  d8test::Check(!c.IsRational() && c.raw().IsValid(), "H7: the handle curve is a plain polynomial cubic (no weights are introduced)");
  // H7: the handles that belong to no span are ignored: the in handle of the first anchor and the out handle of the last one change nothing.
  std::vector<BezierAnchor> ends_noise = a;
  ends_noise[0].in_handle = Vector3d(7, -3, 2);
  ends_noise[2].out_handle = Vector3d(-5, 4, 9);
  const NurbsCurve noisy = HandleCurve(ends_noise);
  double noise = 0.0;
  for (int i = 0; i <= 40; ++i) noise = std::max(noise, noisy.PointAt(2.0 * i / 40.0).DistanceTo(c.PointAt(2.0 * i / 40.0)));
  d8test::Check(noise < 1e-12 && noisy.ControlPointCount() == 7, Msg("H7: the first in handle and the last out handle belong to no span and are ignored", noise).c_str());
  // The curve starts at the first anchor and ends at the last, and passes through the middle anchor at the parameter 1.
  d8test::Check(c.PointAt(0.0).DistanceTo(a[0].point) < 1e-12 && c.PointAt(2.0).DistanceTo(a[2].point) < 1e-12 && c.PointAt(1.0).DistanceTo(a[1].point) < 1e-12, "H7: the curve runs through the anchors at the parameters 0, 1 and 2");
  // Two anchors are one span (4 control points, domain [0, 1]).
  const NurbsCurve one_span = HandleCurve({a[0], a[1]});
  d8test::Check(one_span.ControlPointCount() == 4 && one_span.Domain().min == 0.0 && one_span.Domain().max == 1.0 && one_span.PointAt(0.0).DistanceTo(a[0].point) < 1e-12 && one_span.PointAt(1.0).DistanceTo(a[1].point) < 1e-12, "H7: two anchors make one cubic span over [0, 1]");
}

// CURVE-0146 StretchCrv: "select curve control points with a crossing window and move them to stretch the curve." Oracle: a degree 3
// curve with six control points on the x axis at x = 0..5; the window [1.5, 3.5] x [-1, 1] x [-1, 1] holds exactly the control points at x = 2
// and x = 3, which move by (0, 0, 2); the others and the knots stay, a control point exactly on the window boundary counts as inside, and by
// the local support of a B-spline the curve ends do not move while the curve between rises (z > 0) by less than the full offset.
D8_EXTRA_TEST(Sq6GeoStretchCurveMovesOnlyTheControlPointsInsideTheWindowByTheOffset) {
  using dino8::kernel::StretchCurve;
  std::vector<Point3d> cp;
  for (int i = 0; i < 6; ++i) cp.push_back(P(i, 0, 0));
  const NurbsCurve original = NurbsCurve::FromControlPoints(cp, 3);
  NurbsCurve c = original;
  int moved = -1;
  d8test::Check(StretchCurve(c, P(1.5, -1, -1), P(3.5, 1, 1), Vector3d(0, 0, 2), &moved) == Result::Ok && moved == 2, "two control points are inside the window");
  bool exact = true;
  for (int i = 0; i < 6; ++i) exact = exact && Near(c.ControlPointAt(i), (i == 2 || i == 3) ? P(i, 0, 2) : cp[static_cast<size_t>(i)], 0.0);
  d8test::Check(exact, "the two inside points moved by exactly (0,0,2), the other four did not move");
  d8test::Check(c.Degree() == original.Degree() && c.KnotCount() == original.KnotCount() && c.Domain().min == original.Domain().min, "degree, knots and domain are unchanged");
  const double mid = c.PointAt(At(c, 0.5)).z;
  d8test::Check(Near(c.PointAt(c.Domain().min), P(0, 0, 0), 1e-12) && Near(c.PointAt(c.Domain().max), P(5, 0, 0), 1e-12) && mid > 0.5 && mid < 2.0, Msg("the ends stay and the middle rises by less than the offset", mid).c_str());
  NurbsCurve edge = original;
  d8test::Check(StretchCurve(edge, P(2, -1, -1), P(3, 1, 1), Vector3d(1, 0, 0), &moved) == Result::Ok && moved == 2, "points exactly on the window boundary are inside");
  // Negative controls: an empty window leaves the curve alone; an inverted window is rejected.
  NurbsCurve untouched = original;
  d8test::Check(StretchCurve(untouched, P(10, 10, 10), P(11, 11, 11), Vector3d(0, 0, 5), &moved) == Result::NoOpAlreadySatisfied && moved == 0 && Near(untouched.ControlPointAt(2), cp[2], 0.0), "a window with no control point changes nothing");
  bool threw = false;
  try { StretchCurve(untouched, P(3, 0, 0), P(1, 0, 0), Vector3d(0, 0, 1)); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a window with lo > hi is rejected");

  // H7 hardening. The y and the z bounds of the window count: control points (i, 0, 0) except point 2 = (2, 3, 0) (outside in y) and point 3 = (3, 0, 3) (outside in z). The window
  // [0.5, 4.5] x [-1, 1] x [-1, 1] holds the points 1 and 4 only; the offset (0.25, -0.5, 2) moves each by all three components exactly.
  std::vector<Point3d> bent;
  for (int i = 0; i < 6; ++i) bent.push_back(P(i, i == 2 ? 3.0 : 0.0, i == 3 ? 3.0 : 0.0));
  NurbsCurve bc = NurbsCurve::FromControlPoints(bent, 3);
  d8test::Check(StretchCurve(bc, P(0.5, -1, -1), P(4.5, 1, 1), Vector3d(0.25, -0.5, 2), &moved) == Result::Ok && moved == 2, "H7: only the two points inside in x, y and z move");
  bool exact_bent = Near(bc.ControlPointAt(1), P(1.25, -0.5, 2), 0.0) && Near(bc.ControlPointAt(4), P(4.25, -0.5, 2), 0.0) && Near(bc.ControlPointAt(0), bent[0], 0.0) && Near(bc.ControlPointAt(2), bent[2], 0.0) && Near(bc.ControlPointAt(3), bent[3], 0.0) && Near(bc.ControlPointAt(5), bent[5], 0.0);
  d8test::Check(exact_bent, "H7: moved points are shifted by the full offset (0.25, -0.5, 2) and the points outside in y or z stay exactly");
  // A flat window (lo.x == hi.x) is legal and holds the control points on that plane; one hit moves.
  NurbsCurve slab = original;
  d8test::Check(StretchCurve(slab, P(2, -1, -1), P(2, 1, 1), Vector3d(0, 0, 1), &moved) == Result::Ok && moved == 1 && Near(slab.ControlPointAt(2), P(2, 0, 1), 0.0), "H7: a window of zero width in x is legal");
  // A rational curve keeps its weights: the Euclidean control point moves by the offset.
  NurbsCurve rat_c = original;
  rat_c.SetWeightKeepingPositionAt(2, 2.0);
  d8test::Check(StretchCurve(rat_c, P(1.5, -1, -1), P(2.5, 1, 1), Vector3d(0, 0, 1), &moved) == Result::Ok && moved == 1 && Near(rat_c.ControlPointAt(2), P(2, 0, 1), 1e-12) && std::fabs(rat_c.WeightAt(2) - 2.0) < 1e-15 && Near(rat_c.ControlPointAt(3), cp[3], 0.0),
                "H7: a rational control point moves by the offset and keeps its weight");
  // The window may be given in any position relative to the points: a window below all of them holds none.
  NurbsCurve below = original;
  d8test::Check(StretchCurve(below, P(-9, -9, -9), P(-8, -8, -8), Vector3d(1, 1, 1), &moved) == Result::NoOpAlreadySatisfied && moved == 0, "H7: a window below every control point moves none");
}

// CURVE-0027 CurveThroughSrfControlPt: "Fit curves through the rows or columns of surface control points to recover guide curves." Oracle: a
// bicubic-by-quadratic surface with a 4 x 3 control net (u index i = 0..3, v index j = 0..2) at x = i, y = j, z = (i - 1.5)(j - 1) (a
// saddle net). The rows along u are 3 curves through 4 points, the columns along v are 4 curves through 3 points, and every curve passes
// through each of its control points (distance 0). Negative control: the surface itself does NOT pass through its interior control points
// (they lie off it by more than 0.01), so the recovered curves are different from the surface's isocurves.
D8_EXTRA_TEST(Sq6GeoCurvesThroughSurfaceControlPointsInterpolateEachRowAndColumn) {
  using dino8::kernel::CurvesThroughSurfaceControlPoints;
  using dino8::kernel::NurbsSurface;
  std::vector<Point3d> grid;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 3; ++j) grid.push_back(P(i, j, (i - 1.5) * (j - 1.0) + 0.5 * (i == 1 && j == 1 ? 1 : 0) + (i == 2 && j == 1 ? 0.4 : 0)));
  const NurbsSurface s = NurbsSurface::FromControlGrid(grid, 4, 3, 3, 2);
  const auto rows = CurvesThroughSurfaceControlPoints(s, true);
  const auto cols = CurvesThroughSurfaceControlPoints(s, false);
  d8test::Check(rows.size() == 3 && cols.size() == 4, "three rows along u and four columns along v");
  double worst = 0.0;
  for (size_t j = 0; j < rows.size(); ++j)
    for (int i = 0; i < 4; ++i) worst = std::max(worst, rows[j].ClosestPoint(s.ControlPointAt(i, static_cast<int>(j))).DistanceTo(s.ControlPointAt(i, static_cast<int>(j))));
  for (size_t i = 0; i < cols.size(); ++i)
    for (int j = 0; j < 3; ++j) worst = std::max(worst, cols[i].ClosestPoint(s.ControlPointAt(static_cast<int>(i), j)).DistanceTo(s.ControlPointAt(static_cast<int>(i), j)));
  d8test::Check(worst < 1e-9, Msg("every curve passes through each control point of its row or column", worst).c_str());
  d8test::Check(rows[0].Degree() == 3 && cols[0].Degree() == 2, "degree 3 through four points, degree 2 through three");
  d8test::Check(rows[0].ControlPointCount() == 4 && cols[0].ControlPointCount() == 3, "one control point per data point");
  const auto uv = s.ClosestPointParameter(s.ControlPointAt(1, 1));
  d8test::Check(s.PointAt(uv.x, uv.y).DistanceTo(s.ControlPointAt(1, 1)) > 0.01, "the surface does not pass through its interior control point (the curves are not isocurves)");
  NurbsSurface thin = NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 1, 0), P(1, 0, 0), P(1, 1, 0)}, 2, 2, 1, 1);
  d8test::Check(CurvesThroughSurfaceControlPoints(thin, true).size() == 2, "a 2 x 2 net gives two straight rows");

  // H7 hardening. Each curve visits its control points IN NET ORDER: it starts at the first, ends at the last, and the closest-point parameters of the control points increase along it.
  bool ordered = true;
  for (size_t j = 0; j < rows.size(); ++j) {
    ordered = ordered && rows[j].PointAt(rows[j].Domain().min).DistanceTo(s.ControlPointAt(0, static_cast<int>(j))) < 1e-9 && rows[j].PointAt(rows[j].Domain().max).DistanceTo(s.ControlPointAt(3, static_cast<int>(j))) < 1e-9;
    for (int i = 0; i + 1 < 4; ++i) ordered = ordered && rows[j].ClosestPointParameter(s.ControlPointAt(i, static_cast<int>(j))) < rows[j].ClosestPointParameter(s.ControlPointAt(i + 1, static_cast<int>(j)));
  }
  for (size_t i = 0; i < cols.size(); ++i) {
    ordered = ordered && cols[i].PointAt(cols[i].Domain().min).DistanceTo(s.ControlPointAt(static_cast<int>(i), 0)) < 1e-9 && cols[i].PointAt(cols[i].Domain().max).DistanceTo(s.ControlPointAt(static_cast<int>(i), 2)) < 1e-9;
    for (int j = 0; j + 1 < 3; ++j) ordered = ordered && cols[i].ClosestPointParameter(s.ControlPointAt(static_cast<int>(i), j)) < cols[i].ClosestPointParameter(s.ControlPointAt(static_cast<int>(i), j + 1));
  }
  d8test::Check(ordered, "H7: every row and column runs from its first control point to its last in net order");
  // The degree argument: degree 2 gives quadratics with one control point per data point, degree 1 the polyline through the row.
  const auto quad = CurvesThroughSurfaceControlPoints(s, true, 2), poly = CurvesThroughSurfaceControlPoints(s, true, 1);
  bool degrees = quad.size() == 3 && poly.size() == 3;
  for (size_t j = 0; j < quad.size() && degrees; ++j)
    degrees = quad[j].Degree() == 2 && quad[j].ControlPointCount() == 4 && poly[j].Degree() == 1 && poly[j].ControlPointCount() == 4;
  d8test::Check(degrees, "H7: the degree argument sets the degree of every curve (2 and 1), one control point per data point");
  // The data of a column of 3 points with degree 3 asked: the degree is reduced to 2 (points - 1), as for a short row.
  d8test::Check(CurvesThroughSurfaceControlPoints(s, false, 3)[0].Degree() == 2, "H7: degree 3 over three points is reduced to 2");
}

// CURVE-0150 Sketch (smooth_polyline): "sketch freehand but get a polyline instead of a smooth curve when the Smooth option is off."
// Oracle: six samples; without smoothing the curve is the degree-1 polyline whose control points ARE the samples, so its length is the sum
// of the five chords (computed here); with smoothing it is a cubic that passes through every sample but is not the polyline (its control
// points differ and it leaves the chords between samples by more than 0.01).
D8_EXTRA_TEST(Sq6GeoSketchGivesAPolylineWhenSmoothIsOffAndAThroughPointCubicWhenOn) {
  using dino8::kernel::SketchToCurve;
  const std::vector<Point3d> s = {P(0, 0, 0), P(1, 0.2, 0), P(2, -0.3, 0), P(3, 0.1, 0), P(4, 0, 0), P(5, 0.4, 0)};
  const NurbsCurve poly = SketchToCurve(s, false);
  double chords = 0.0;
  for (size_t i = 0; i + 1 < s.size(); ++i) chords += s[i].DistanceTo(s[i + 1]);
  d8test::Check(poly.Degree() == 1 && poly.ControlPointCount() == 6, "smooth off: degree 1 with one control point per sample");
  bool same = true;
  for (int i = 0; i < 6; ++i) same = same && Near(poly.ControlPointAt(i), s[static_cast<size_t>(i)], 0.0);
  d8test::Check(same && std::fabs(poly.LengthToTolerance(1e-9) - chords) < 1e-7, Msg("the control points are the samples and the length is the sum of chords", poly.LengthToTolerance(1e-9) - chords).c_str());
  const NurbsCurve smooth = SketchToCurve(s, true);
  d8test::Check(smooth.Degree() == 3, "smooth on: a cubic");
  double through = 0.0;
  for (const Point3d& q : s) through = std::max(through, smooth.ClosestPoint(q).DistanceTo(q));
  d8test::Check(through < 1e-9, Msg("the cubic passes through every sample", through).c_str());
  double off = 0.0;
  for (int i = 0; i <= 200; ++i) off = std::max(off, poly.ClosestPoint(smooth.PointAt(At(smooth, i / 200.0))).DistanceTo(smooth.PointAt(At(smooth, i / 200.0))));
  d8test::Check(off > 0.01, Msg("the smooth curve leaves the polyline between samples", off).c_str());
  bool threw = false, threw2 = false;
  try { SketchToCurve({P(0, 0, 0)}, false); } catch (const std::invalid_argument&) { threw = true; }
  try { SketchToCurve({P(0, 0, 0), P(0, 0, 0), P(1, 0, 0)}, true); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw && threw2, "one sample and repeated samples are rejected");

  // H7 hardening. Repeated consecutive samples are rejected without smoothing too, at the start and at the end of the list; a repeat that is not consecutive is allowed.
  int rejected = 0;
  try { SketchToCurve({P(0, 0, 0), P(0, 0, 0), P(1, 0, 0)}, false); } catch (const std::invalid_argument&) { ++rejected; }
  try { SketchToCurve({P(0, 0, 0), P(1, 0, 0), P(1, 0, 0)}, false); } catch (const std::invalid_argument&) { ++rejected; }
  try { SketchToCurve({P(0, 0, 0), P(1, 0, 0), P(1, 0, 0)}, true); } catch (const std::invalid_argument&) { ++rejected; }
  try { SketchToCurve({P(2, 2, 2), P(2, 2, 2)}, false); } catch (const std::invalid_argument&) { ++rejected; }
  d8test::Check(rejected == 4, "H7: consecutive equal samples are rejected in both modes, first pair, last pair and a two-sample stroke");
  const NurbsCurve back = SketchToCurve({P(0, 0, 0), P(1, 0, 0), P(0, 0, 0)}, false);
  d8test::Check(back.Degree() == 1 && back.ControlPointCount() == 3 && Near(back.ControlPointAt(2), P(0, 0, 0), 0.0) && std::fabs(back.LengthToTolerance(1e-9) - 2.0) < 1e-9, "H7: a stroke that returns to an earlier sample is a polyline of length 2");
  // Three samples with smoothing: a quadratic through the samples, 3 control points (degree = samples - 1 up to 3).
  const NurbsCurve three = SketchToCurve({P(0, 0, 0), P(1, 1, 0), P(2, 0, 0)}, true);
  d8test::Check(three.Degree() == 2 && three.ControlPointCount() == 3 && three.ClosestPoint(P(1, 1, 0)).DistanceTo(P(1, 1, 0)) < 1e-9 && three.PointAt(three.Domain().min).DistanceTo(P(0, 0, 0)) < 1e-12 && three.PointAt(three.Domain().max).DistanceTo(P(2, 0, 0)) < 1e-12,
                "H7: three smooth samples give a quadratic through them");
  // Two samples are one straight segment in either mode.
  const NurbsCurve seg = SketchToCurve({P(0, 0, 0), P(3, 4, 0)}, true);
  d8test::Check(seg.Degree() == 1 && seg.ControlPointCount() == 2 && std::fabs(seg.LengthToTolerance(1e-9) - 5.0) < 1e-9, "H7: two samples are one segment of length 5 in the smooth mode too");
  // The smooth curve's first and last points are the first and last samples (it starts and ends where the stroke does).
  d8test::Check(smooth.PointAt(smooth.Domain().min).DistanceTo(s.front()) < 1e-12 && smooth.PointAt(smooth.Domain().max).DistanceTo(s.back()) < 1e-12 && smooth.ControlPointCount() == 6, "H7: the smooth curve starts and ends at the stroke's ends with one control point per sample");
}

// H7: InsertLineIntoCurve refuses a parameter gap that is not larger than 1e-12 of the whole domain length, whatever the domain is: on the domain [500, 1500] (length 1000) the limit is 1e-9, so a gap of
// 1.5e-9 is accepted and a gap of 5e-10 is refused. A parameter that is not a number is refused.
D8_EXTRA_TEST(Sq6GeoInsertLineIntoCurveGapLimitScalesWithTheDomainLength) {
  using dino8::kernel::InsertLineIntoCurve;
  NurbsCurve poly = NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 0, 0), P(4, 3, 0), P(8, 3, 0)}, 1);
  d8test::Check(poly.SetDomain(500.0, 1500.0) == Result::Ok, "the polyline gets the domain [500, 1500]");
  NurbsCurve out;
  d8test::Check(InsertLineIntoCurve(poly, 700.0, 700.0 + 1.5e-9, out) == Result::Ok, "H7: a gap of 1.5e-9 on a domain of length 1000 is above the limit 1e-9 and is accepted");
  d8test::Check(InsertLineIntoCurve(poly, 700.0, 700.0 + 5e-10, out) == Result::Failed, "H7: a gap of 5e-10 on a domain of length 1000 is below the limit 1e-9 and is refused");
  d8test::Check(InsertLineIntoCurve(poly, std::nan(""), 900.0, out) == Result::Failed && InsertLineIntoCurve(poly, 700.0, std::nan(""), out) == Result::Failed, "H7: a parameter that is not a number is refused");
}

// H7: BestFitLine on points whose spread is along the diagonal (1,0,1): (-2,0,-2), (2,0,2), (0,0.1,0), (0,-0.1,0). The covariance sums are xx = zz = xz = 8, yy = 0.02 and no other term, so the principal
// axis is exactly (1,0,1)/sqrt 2 (eigenvalue 16), the centroid is the origin and the distances to the line are 0, 0, 0.1, 0.1: rms = sqrt(0.02 / 4) = 0.0707107.
D8_EXTRA_TEST(Sq6GeoBestFitLineFindsADiagonalAxisWhoseOffDiagonalTermsDominate) {
  using dino8::kernel::BestFitLine;
  ON_Line line;
  double rms = -1;
  d8test::Check(BestFitLine({P(-2, 0, -2), P(2, 0, 2), P(0, 0.1, 0), P(0, -0.1, 0)}, line, &rms), "H7: a line is found for the diagonal spread");
  Vector3d unit = line.Direction();
  unit.Unitize();
  const double s = std::sqrt(0.5);
  d8test::Check(std::fabs(std::fabs(unit.x) - s) < 1e-9 && std::fabs(unit.y) < 1e-9 && std::fabs(std::fabs(unit.z) - s) < 1e-9 && unit.x * unit.z > 0.0, "H7: the direction is (1,0,1)/sqrt 2");
  d8test::Check(line.DistanceTo(P(0, 0, 0)) < 1e-9 && std::fabs(rms - std::sqrt(0.005)) < 1e-9, Msg("H7: through the centroid with rms sqrt(0.005)", rms - std::sqrt(0.005)).c_str());
}
