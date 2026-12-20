// SQ10 ux squad: object snaps as queries (ux_snap.h): quadrant, midpoint, perpendicular, tangent and intersection.
//
// Oracles: every expected snap point is derived by hand in the comment next to the check from a literal construction: circles and lines with
// known centres, radii and ends, the tangent-point formula p = c + (r^2 / d) u +- r sqrt(1 - r^2 / d^2) v (checked in the test by the Thales
// property (p - c) . (p - b) = 0), the foot of a perpendicular from the projection t = ((b - a) . d) / (d . d), the circle-circle formula, and a
// half-length point found by sampling a cubic Bezier curve with de Casteljau in this file. Nothing is computed with the functions under test.
#include <cmath>
#include <optional>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/ux_snap.h"
#include "test_registry.h"

namespace {

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(Point3d p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

NurbsCurve Line(Point3d a, Point3d b) { return NurbsCurve::FromControlPoints({a, b}, 1); }
NurbsCurve Poly(const std::vector<Point3d>& p) { return NurbsCurve::FromControlPoints(p, 1); }

// A circle or arc as an exact rational NURBS: centre c, x axis x, y axis y, radius r, sweep `angle` from the x axis (2 pi for a circle).
NurbsCurve Arc(Point3d c, ON_3dVector x, ON_3dVector y, double r, double angle) {
  NurbsCurve out;
  const ON_Arc arc(ON_Plane(c, x, y), r, angle);
  arc.GetNurbForm(out.raw());
  return out;
}
// The same in the world xy plane with the start at `start` radians from +x.
NurbsCurve ArcXY(Point3d c, double r, double start, double sweep) {
  return Arc(c, ON_3dVector(std::cos(start), std::sin(start), 0), ON_3dVector(-std::sin(start), std::cos(start), 0), r, sweep);
}
NurbsCurve CircleXY(Point3d c, double r, double seam = 0.0) { return ArcXY(c, r, seam, 2 * std::acos(-1.0)); }

const double kPi = std::acos(-1.0);
const double kS2 = std::sqrt(2.0);

// An outline: the line (0,0,0)-(4,0,0) followed by the quarter arc about (4, 3, 0), radius 3, from (4, 0, 0) (-90 degrees) to (7, 3, 0) (0 degrees).
// Its segments are the line (index 0) and the arc (index 1).
NurbsCurve Outline() {
  NurbsCurve j = Line(Point3d(0, 0, 0), Point3d(4, 0, 0));
  j.Join(ArcXY(Point3d(4, 3, 0), 3.0, -std::acos(-1.0) / 2, std::acos(-1.0) / 2));
  return j;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// The quarter arc about the origin, radius 3, from (3, 0, 0) to (0, 3, 0), followed by the line from (0, 3, 0) to (-5, 3, 0): segments 0 (arc) and 1 (line).
NurbsCurve ArcThenLine() {
  NurbsCurve j = ArcXY(Point3d(0, 0, 0), 3.0, 0.0, std::acos(-1.0) / 2);
  j.Join(Line(Point3d(0, 3, 0), Point3d(-5, 3, 0)));
  return j;
}

// D8-RHINO-CENSUS-0395: the Quad object snap.
D8_EXTRA_TEST(Sq10UxSnapQuadrant) {
  const NurbsCurve circle = CircleXY(Point3d(0, 0, 0), 2.0);
  // Circle centre origin, radius 2, seam at +x: quadrant points (2,0,0) (0,2,0) (-2,0,0) (0,-2,0), details 0..3.
  auto h = SnapToQuadrants({circle}, Point3d(2.1, 0.1, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Quadrant && h->source == 0 && h->detail == 0 && NearP(h->point, 2, 0, 0) && Near(h->distance, std::sqrt(0.02)), "near (2, 0, 0) quadrant 0 of the circle is hit, sqrt(0.02) away");
  h = SnapToQuadrants({circle}, Point3d(0.1, 2.1, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, 2, 0), "near (0, 2, 0) quadrant 1 is hit");
  h = SnapToQuadrants({circle}, Point3d(-2.1, 0.0, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, -2, 0, 0), "near (-2, 0, 0) quadrant 2 is hit");
  h = SnapToQuadrants({circle}, Point3d(0.0, -1.9, 0), 0.5);
  d8test::Check(h && h->detail == 3 && NearP(h->point, 0, -2, 0), "near (0, -2, 0) quadrant 3 is hit");
  // Negative controls: the 45 degree point (1.414, 1.414) is 1.531 from (2, 0) and from (0, 2); the centre is 2 from all four; a point on the circle is not a quadrant.
  d8test::Check(!SnapToQuadrants({circle}, Point3d(kS2, kS2, 0), 0.5) && !SnapToQuadrants({circle}, Point3d(kS2, kS2, 0), 1.5), "the point of the circle at 45 degrees is not a quadrant point (1.531 from the nearest)");
  d8test::Check(SnapToQuadrants({circle}, Point3d(kS2, kS2, 0), 1.54) && SnapToQuadrants({circle}, Point3d(kS2, kS2, 0), 1.54)->detail <= 1, "but within 1.54 quadrant 0 or 1 (equally far) is reached");
  d8test::Check(!SnapToQuadrants({circle}, Point3d(0, 0, 0), 1.999), "from the centre, 1.999 reaches none of the four points that are 2 away");
  // Exact edges, on a circle of radius 5 about the origin (OpenNURBS gives centre and radius of this one exactly): from the centre all four are 5 away.
  const NurbsCurve five = CircleXY(Point3d(0, 0, 0), 5.0);
  h = SnapToQuadrants({five}, Point3d(0, 0, 0), 5.0);
  d8test::Check(h && h->detail == 0 && Near(h->distance, 5.0, 1e-12) && !SnapToQuadrants({five}, Point3d(0, 0, 0), 4.9999), "at radius 5 (the edge) all four quadrants of a circle of radius 5 tie from its centre and the lowest detail wins; 4.9999 reaches none");
  d8test::Check(!SnapToQuadrants({circle}, Point3d(2, 0, 0), -0.1) && !SnapToQuadrants({}, Point3d(2, 0, 0), 5.0), "a negative radius or no curves hit nothing");
  h = SnapToQuadrants({five}, Point3d(5, 0, 0), 0.0);
  d8test::Check(h && h->detail == 0 && Near(h->distance, 0.0, 1e-12), "radius 0 on the point hits");

  // A seam elsewhere changes nothing: the same circle with its start at 30 degrees has the same four points on the world axes.
  const NurbsCurve rotated = CircleXY(Point3d(0, 0, 0), 2.0, kPi / 6);
  h = SnapToQuadrants({rotated}, Point3d(2.05, 0.05, 0), 0.3);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 2, 0, 0, 1e-9), "a circle whose seam is at 30 degrees still has quadrant 0 at (2, 0, 0)");
  h = SnapToQuadrants({rotated}, Point3d(0.0, 2.05, 0), 0.3);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, 2, 0, 1e-9), "and quadrant 1 at (0, 2, 0)");
  d8test::Check(!SnapToQuadrants({rotated}, Point3d(2 * std::cos(kPi / 6), 1.0, 0), 0.3), "the seam point (1.732, 1, 0) is not a quadrant point");

  // A reference direction at 45 degrees moves the points: (1.414, 1.414), (-1.414, 1.414), (-1.414, -1.414), (1.414, -1.414) for radius 2.
  h = SnapToQuadrants({circle}, Point3d(-kS2, kS2, 0), 0.2, ON_3dVector(1, 1, 0));
  d8test::Check(h && h->detail == 1 && NearP(h->point, -kS2, kS2, 0), "with the reference direction (1, 1, 0) quadrant 1 is at (-1.414, 1.414, 0)");
  h = SnapToQuadrants({circle}, Point3d(kS2, -kS2, 0), 0.2, ON_3dVector(5, 5, 0));
  d8test::Check(h && h->detail == 3 && NearP(h->point, kS2, -kS2, 0), "the length of the reference direction does not matter (5, 5, 0): quadrant 3 at (1.414, -1.414, 0)");
  d8test::Check(!SnapToQuadrants({circle}, Point3d(2, 0, 0), 0.5, ON_3dVector(1, 1, 0)), "with that reference direction (2, 0, 0) is no longer a quadrant point");
  h = SnapToQuadrants({circle}, Point3d(0, 2, 0), 0.2, ON_3dVector(0, 1, 0));
  d8test::Check(h && h->detail == 0 && NearP(h->point, 0, 2, 0), "with the reference direction (0, 1, 0) quadrant 0 is at (0, 2, 0)");

  // Arcs: only the quadrant points on the arc, its end points included. Quarter arc centre (10, 0, 0), radius 4, from 0 to 90 degrees.
  const NurbsCurve quarter = ArcXY(Point3d(10, 0, 0), 4.0, 0.0, kPi / 2);
  h = SnapToQuadrants({quarter}, Point3d(14.1, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 14, 0, 0), "a quarter arc from 0 to 90 degrees has quadrant 0 at its start (14, 0, 0)");
  h = SnapToQuadrants({quarter}, Point3d(10.1, 4.1, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 10, 4, 0), "and quadrant 1 at its end (10, 4, 0)");
  d8test::Check(!SnapToQuadrants({quarter}, Point3d(6, 0, 0), 0.5) && !SnapToQuadrants({quarter}, Point3d(10, -4, 0), 0.5), "but not the points (6, 0, 0) and (10, -4, 0) of the full circle that the arc does not reach");
  // Arc from 30 to 200 degrees (centre (10, 0, 0), radius 4): quadrants at 90 and 180 degrees, not at 0 or 270.
  const NurbsCurve wide = ArcXY(Point3d(10, 0, 0), 4.0, kPi / 6, 170.0 * kPi / 180.0);
  h = SnapToQuadrants({wide}, Point3d(10, 4.1, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 10, 4, 0, 1e-9), "an arc from 30 to 200 degrees has quadrant 1 at (10, 4, 0)");
  h = SnapToQuadrants({wide}, Point3d(5.9, 0.0, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, 6, 0, 0, 1e-9), "and quadrant 2 at (6, 0, 0)");
  d8test::Check(!SnapToQuadrants({wide}, Point3d(14, 0, 0), 0.5) && !SnapToQuadrants({wide}, Point3d(10, -4, 0), 0.5), "but not quadrant 0 at (14, 0, 0) (the arc starts at 30 degrees) nor quadrant 3 at (10, -4, 0)");
  // An arc across the 0 degree direction, from -45 to +45 degrees (x axis of its plane at -45): quadrant 0 only, at (14, 0, 0).
  const NurbsCurve across = ArcXY(Point3d(10, 0, 0), 4.0, -kPi / 4, kPi / 2);
  h = SnapToQuadrants({across}, Point3d(14, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 14, 0, 0, 1e-9), "an arc from -45 to 45 degrees has quadrant 0 at (14, 0, 0)");
  d8test::Check(!SnapToQuadrants({across}, Point3d(10, 4, 0), 1.0) && !SnapToQuadrants({across}, Point3d(10, -4, 0), 1.0), "and none of the others");
  // An arc between two quadrants (100 to 170 degrees) has none.
  // A small circle (radius 0.5 about (1, 1, 0)) has its four points: (1.5, 1) (1, 1.5) (0.5, 1) (1, 0.5).
  h = SnapToQuadrants({CircleXY(Point3d(1, 1, 0), 0.5)}, Point3d(1.0, 1.52, 0), 0.05);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 1.0, 1.5, 0, 1e-9), "a circle of radius 0.5 about (1, 1, 0) has quadrant 1 at (1, 1.5, 0)");
  // An arc that starts 1e-12 radians after the 0 degree direction still has the quadrant at 0 degrees, a rounding error before its start.
  h = SnapToQuadrants({ArcXY(Point3d(10, 0, 0), 4.0, 1e-12, 0.5)}, Point3d(14, 0.0, 0), 0.1);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 14, 0, 0, 1e-9), "an arc from 1e-12 radians to 0.5 radian still has quadrant 0 at (14, 0, 0)");
  d8test::Check(!SnapToQuadrants({ArcXY(Point3d(10, 0, 0), 4.0, 1e-3, 0.5)}, Point3d(14, 0.0, 0), 0.1), "but an arc that starts 1e-3 radians after it does not");
  // Rounding at the ends of an arc: a reference direction 1e-12 radians clockwise or counter-clockwise of x still finds the quadrant at the start and at the end.
  const NurbsCurve short_arc = ArcXY(Point3d(10, 0, 0), 4.0, 0.0, 0.5);   // from 0 to 0.5 radian: sweep below 1
  h = SnapToQuadrants({short_arc}, Point3d(14, 0.0, 0), 0.1, ON_3dVector(1, -1e-12, 0));
  d8test::Check(h && h->detail == 0 && NearP(h->point, 14, 0, 0, 1e-9), "a reference direction 1e-12 radians below x still finds the quadrant at the start of an arc from 0 to 0.5 radian");
  d8test::Check(!SnapToQuadrants({short_arc}, Point3d(14, 0.0, 0), 0.1, ON_3dVector(1, -1e-3, 0)), "but a reference direction 1e-3 radians below x puts that quadrant before the arc: none");
  h = SnapToQuadrants({quarter}, Point3d(10, 4.0, 0), 0.1, ON_3dVector(1, 1e-12, 0));
  d8test::Check(h && h->detail == 1 && NearP(h->point, 10, 4, 0, 1e-9), "and 1e-12 radians above x still finds the quadrant at its end");
  // The outline (line, then quarter arc about (4, 3) from -90 to 0 degrees): quadrants 0 at (7, 3, 0) (the arc's end) and 3 at (4, 0, 0) (its start).
  const NurbsCurve outline = Outline();
  h = SnapToQuadrants({outline}, Point3d(7.1, 3.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 7, 3, 0, 1e-9), "the arc inside an outline has quadrant 0 at (7, 3, 0)");
  h = SnapToQuadrants({outline}, Point3d(4.0, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 3 && NearP(h->point, 4, 0, 0, 1e-9), "and quadrant 3 at (4, 0, 0), where the line meets it");
  d8test::Check(!SnapToQuadrants({outline}, Point3d(0, 0, 0), 3.9) && !SnapToQuadrants({outline}, Point3d(4, 6, 0), 4.2), "but none at the line's far end or at the top (4, 6, 0) of the full circle");

  const NurbsCurve between = ArcXY(Point3d(10, 0, 0), 4.0, 100.0 * kPi / 180.0, 70.0 * kPi / 180.0);
  d8test::Check(!SnapToQuadrants({between}, Point3d(10, 4, 0), 50.0) && !SnapToQuadrants({between}, Point3d(6, 0, 0), 50.0), "an arc from 100 to 170 degrees has no quadrant point at any radius");
  // A three-quarter arc from 0 to 270 degrees has all four (270 is its end).
  const NurbsCurve three = ArcXY(Point3d(0, 0, 0), 2.0, 0.0, 1.5 * kPi);
  d8test::Check(SnapToQuadrants({three}, Point3d(0, -2, 0), 0.1) && SnapToQuadrants({three}, Point3d(0, -2, 0), 0.1)->detail == 3 && SnapToQuadrants({three}, Point3d(-2, 0, 0), 0.1)->detail == 2, "an arc from 0 to 270 degrees has quadrants 0, 1, 2 and 3, the last at its end");

  // A circle in the xz plane (x axis (1,0,0), y axis (0,0,1)), centre (0,0,0), radius 3: the reference x lies in the plane: points (3,0,0) (0,0,3) (-3,0,0) (0,0,-3).
  const NurbsCurve xz = Arc(Point3d(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 0, 1), 3.0, 2 * kPi);
  h = SnapToQuadrants({xz}, Point3d(0, 0.1, 3.1), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, 0, 3), "a circle in the xz plane has quadrant 1 at (0, 0, 3)");
  h = SnapToQuadrants({xz}, Point3d(-3.1, 0, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, -3, 0, 0), "and quadrant 2 at (-3, 0, 0)");
  // A circle in the yz plane is perpendicular to the reference x: its own x axis (here world y) is used: points (0,3,0) (0,0,3) (0,-3,0) (0,0,-3).
  const NurbsCurve yz = Arc(Point3d(0, 0, 0), ON_3dVector(0, 1, 0), ON_3dVector(0, 0, 1), 3.0, 2 * kPi);
  h = SnapToQuadrants({yz}, Point3d(0, 3.05, 0), 0.2);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 0, 3, 0), "a circle in the yz plane (perpendicular to the reference x) measures from its own x axis: quadrant 0 at (0, 3, 0)");
  h = SnapToQuadrants({yz}, Point3d(0, 0.0, 3.05), 0.2);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, 0, 3), "and quadrant 1 at (0, 0, 3)");
  // The same circle with its own x axis turned 30 degrees (0, cos 30, sin 30): the fallback is that axis, so quadrant 0 is at (0, 2.598, 1.5).
  const NurbsCurve yz30 = Arc(Point3d(0, 0, 0), ON_3dVector(0, std::cos(kPi / 6), std::sin(kPi / 6)), ON_3dVector(0, -std::sin(kPi / 6), std::cos(kPi / 6)), 3.0, 2 * kPi);
  h = SnapToQuadrants({yz30}, Point3d(0, 2.6, 1.5), 0.1);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 0, 3 * std::cos(kPi / 6), 1.5, 1e-9), "a circle in the yz plane whose own x axis is turned 30 degrees has quadrant 0 at (0, 2.598, 1.5)");
  // A circle in a plane tilted 45 degrees about x (x axis (1,0,0), y axis (0, s, s), s = sqrt(0.5)), radius 2: reference (1,0,0) is in the plane: points
  // (2,0,0) (0, 1.414, 1.414) (-2,0,0) (0,-1.414,-1.414). Reference (1,1,0): its projection into the plane is (1, 0.5, 0.5) / sqrt(1.5) (see below).
  const double s = std::sqrt(0.5);
  const NurbsCurve tilted = Arc(Point3d(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, s, s), 2.0, 2 * kPi);
  h = SnapToQuadrants({tilted}, Point3d(0, kS2, kS2), 0.1);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, kS2, kS2, 1e-9), "a circle in a plane tilted 45 degrees about x has quadrant 1 at (0, 1.414, 1.414)");
  // Normal of that plane: x cross y = (1,0,0) x (0,s,s) = (0, -s, s). (1,1,0) . n = -s; projection = (1,1,0) + s (0,-s,s) = (1, 0.5, 0.5); length sqrt(1.5).
  const double l = std::sqrt(1.5);
  h = SnapToQuadrants({tilted}, Point3d(2.0 / l, 1.0 / l, 1.0 / l), 0.1, ON_3dVector(1, 1, 0));
  d8test::Check(h && h->detail == 0 && NearP(h->point, 2.0 / l, 1.0 / l, 1.0 / l, 1e-9), "reference (1, 1, 0) is projected into the tilted plane: quadrant 0 at 2 (1, 0.5, 0.5) / sqrt(1.5)");

  // Lines and free-form curves have no quadrants; with several curves the nearest wins and a tie goes to the earlier curve.
  const NurbsCurve line = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  const NurbsCurve free_form = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, -4, 0), Point3d(9, 0, 0)}, 3);
  d8test::Check(!SnapToQuadrants({line, free_form}, Point3d(0, 0, 0), 100.0), "a line and a free-form curve have no quadrant points at any radius");
  const NurbsCurve second = CircleXY(Point3d(10, 0, 0), 2.0);
  h = SnapToQuadrants({line, circle, second}, Point3d(8.1, 0, 0), 3.0);
  d8test::Check(h && h->source == 2 && h->detail == 2 && NearP(h->point, 8, 0, 0) && Near(h->distance, 0.1), "among several curves the nearest quadrant wins: (8, 0, 0) of the third curve, not (2, 0, 0) of the second");
  h = SnapToQuadrants({circle, circle}, Point3d(2, 0, 0), 0.5);
  d8test::Check(h && h->source == 0 && h->detail == 0, "two identical circles tie on every quadrant point: the earlier curve wins");
  h = SnapToQuadrants({circle, circle, second}, Point3d(0, 0, 0), 2.1);
  d8test::Check(h && h->source == 0, "with a third curve out of reach the first of the identical circles still wins");
  d8test::Check(SnapToQuadrants({circle}, Point3d(0, 0, 0), 2.0001) && !SnapToQuadrants({circle}, Point3d(0, 0, 0), 1.9999), "a radius within 0.0001 of the distance decides the hit (the circle of radius 2 has float noise at 1e-16 only)");
  // A reversed (clockwise) circle: quadrant details count counter-clockwise about its own normal, so (0, 2, 0) is detail 3.
  NurbsCurve rev = circle;
  rev.Reverse();
  h = SnapToQuadrants({rev}, Point3d(0, 2.05, 0), 0.2);
  d8test::Check(h && h->detail == 3 && NearP(h->point, 0, 2, 0, 1e-9), "a circle traced clockwise has (0, 2, 0) as quadrant 3 (counter-clockwise about its own normal)");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Reference half-length point of a cubic Bezier: de Casteljau samples, accumulated chord lengths, linear interpolation at half the total.
Point3d RefHalfLength(const Point3d p[4]) {
  const int n = 200000;
  std::vector<Point3d> pts;
  pts.reserve(n + 1);
  for (int i = 0; i <= n; ++i) {
    const double t = static_cast<double>(i) / n;
    Point3d a[4] = {p[0], p[1], p[2], p[3]};
    for (int level = 3; level > 0; --level)
      for (int k = 0; k < level; ++k) a[k] = Point3d((1 - t) * a[k].x + t * a[k + 1].x, (1 - t) * a[k].y + t * a[k + 1].y, (1 - t) * a[k].z + t * a[k + 1].z);
    pts.push_back(a[0]);
  }
  double total = 0.0;
  for (int i = 0; i < n; ++i) total += pts[i].DistanceTo(pts[i + 1]);
  double acc = 0.0;
  for (int i = 0; i < n; ++i) {
    const double seg = pts[i].DistanceTo(pts[i + 1]);
    if (acc + seg >= total / 2) {
      const double f = (total / 2 - acc) / seg;
      return Point3d(pts[i].x + f * (pts[i + 1].x - pts[i].x), pts[i].y + f * (pts[i + 1].y - pts[i].y), pts[i].z + f * (pts[i + 1].z - pts[i].z));
    }
    acc += seg;
  }
  return pts.back();
}

// D8-RHINO-CENSUS-0390: the Mid object snap.
D8_EXTRA_TEST(Sq10UxSnapMidpoint) {
  const NurbsCurve line = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  auto h = SnapToMidpoints({line}, Point3d(5.2, 0.1, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Mid && h->source == 0 && h->detail == 0 && NearP(h->point, 5, 0, 0) && Near(h->distance, std::sqrt(0.05)), "the middle (5, 0, 0) of a line is hit near it");
  d8test::Check(!SnapToMidpoints({line}, Point3d(0, 0, 0), 4.9) && !SnapToMidpoints({line}, Point3d(10, 0, 0), 4.9) && !SnapToMidpoints({line}, Point3d(2.5, 0, 0), 2.4), "the ends and the quarter points of a line are not midpoints");
  h = SnapToMidpoints({line}, Point3d(0, 0, 0), 5.0);
  d8test::Check(h && Near(h->distance, 5.0) && NearP(h->point, 5, 0, 0), "a midpoint exactly at the radius is hit: the edge is included");
  d8test::Check(!SnapToMidpoints({line}, Point3d(5, 0, 0), -1.0) && !SnapToMidpoints({}, Point3d(5, 0, 0), 9.0), "a negative radius or no curves hit nothing");
  // A line in 3D: (1, 2, 3) to (5, -2, 9) has its middle at (3, 0, 6).
  h = SnapToMidpoints({Line(Point3d(1, 2, 3), Point3d(5, -2, 9))}, Point3d(3, 0, 6.3), 0.5);
  d8test::Check(h && NearP(h->point, 3, 0, 6) && Near(h->distance, 0.3), "the middle of a line in space, (1, 2, 3) to (5, -2, 9), is (3, 0, 6)");
  // A polyline (0,0,0) (4,0,0) (4,6,0) (10,6,0): one midpoint per edge: (2,0,0), (4,3,0), (7,6,0); the corners are not midpoints.
  const NurbsCurve poly = Poly({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 6, 0), Point3d(10, 6, 0)});
  h = SnapToMidpoints({poly}, Point3d(2.1, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 2, 0, 0), "the first edge of a polyline has its middle at (2, 0, 0) (detail 0)");
  h = SnapToMidpoints({poly}, Point3d(4.1, 3.0, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 4, 3, 0), "the second edge has its middle at (4, 3, 0) (detail 1)");
  h = SnapToMidpoints({poly}, Point3d(7.0, 5.9, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, 7, 6, 0), "the third edge has its middle at (7, 6, 0) (detail 2)");
  d8test::Check(!SnapToMidpoints({poly}, Point3d(4, 0, 0), 1.9) && !SnapToMidpoints({poly}, Point3d(4, 6, 0), 2.9), "the corners (4, 0, 0) and (4, 6, 0) are not midpoints");
  // Arcs: the point at half the sweep. Quarter arc centre origin radius 4 from 0 to 90 degrees: (4 cos 45, 4 sin 45). Half circle: (0, 4). Arc 0..270: 135 degrees.
  h = SnapToMidpoints({ArcXY(Point3d(0, 0, 0), 4.0, 0.0, kPi / 2)}, Point3d(2.8, 2.8, 0), 0.3);
  d8test::Check(h && NearP(h->point, 4 * std::cos(kPi / 4), 4 * std::sin(kPi / 4), 0, 1e-12), "the middle of a quarter arc is at 45 degrees: (2.828, 2.828, 0)");
  h = SnapToMidpoints({ArcXY(Point3d(0, 0, 0), 4.0, 0.0, kPi)}, Point3d(0, 4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 4, 0, 1e-12), "the middle of a half circle is its top (0, 4, 0)");
  h = SnapToMidpoints({ArcXY(Point3d(0, 0, 0), 4.0, 0.0, 1.5 * kPi)}, Point3d(-2.8, 2.8, 0), 0.3);
  d8test::Check(h && NearP(h->point, 4 * std::cos(0.75 * kPi), 4 * std::sin(0.75 * kPi), 0, 1e-12), "the middle of a three-quarter arc is at 135 degrees");
  h = SnapToMidpoints({ArcXY(Point3d(10, 10, 0), 2.0, kPi / 2, kPi / 2)}, Point3d(10 - kS2, 10 + kS2, 0), 0.3);
  d8test::Check(h && NearP(h->point, 10 + 2 * std::cos(0.75 * kPi), 10 + 2 * std::sin(0.75 * kPi), 0, 1e-12), "an arc from 90 to 180 degrees has its middle at 135 degrees about its own centre");
  // A small arc: radius 0.5 about (1, 1, 0), 0 to 90 degrees: middle at 45 degrees (1 + 0.5 cos 45, 1 + 0.5 sin 45) = (1.35355339, 1.35355339).
  h = SnapToMidpoints({ArcXY(Point3d(1, 1, 0), 0.5, 0.0, kPi / 2)}, Point3d(1.35, 1.35, 0), 0.1);
  d8test::Check(h && NearP(h->point, 1 + 0.5 * std::cos(kPi / 4), 1 + 0.5 * std::sin(kPi / 4), 0, 1e-12), "the middle of a quarter arc of radius 0.5 about (1, 1, 0) is at 45 degrees");
  // A circle: the point opposite its seam. Centre (1, 1, 0), radius 3, seam (4, 1, 0): (-2, 1, 0). Seam at 90 degrees (1, 4, 0): (1, -2, 0).
  h = SnapToMidpoints({CircleXY(Point3d(1, 1, 0), 3.0)}, Point3d(-2, 1.1, 0), 0.3);
  d8test::Check(h && NearP(h->point, -2, 1, 0, 1e-12), "the middle of a circle with its seam at (4, 1, 0) is the opposite point (-2, 1, 0)");
  d8test::Check(!SnapToMidpoints({CircleXY(Point3d(1, 1, 0), 3.0)}, Point3d(4, 1, 0), 2.9), "the seam itself is not a midpoint");
  h = SnapToMidpoints({CircleXY(Point3d(1, 1, 0), 3.0, kPi / 2)}, Point3d(1.1, -2, 0), 0.3);
  d8test::Check(h && NearP(h->point, 1, -2, 0, 1e-12), "a circle with its seam at (1, 4, 0) has its middle at (1, -2, 0)");
  // A free-form curve: halfway along its length. The parabola with control points (0,0) (5,10) (10,0) is symmetric about x = 5 so its half-length point is the top (5, 5).
  const NurbsCurve parabola = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(5, 10, 0), Point3d(10, 0, 0)}, 2);
  h = SnapToMidpoints({parabola}, Point3d(5, 5.2, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 5, 0, 1e-6), "a symmetric parabola has its middle at its top (5, 5, 0)");
  // An unsymmetric cubic Bezier (0,0) (2,6) (9,6) (10,0)... its half-length point from the sampled reference differs from the middle of the parameter.
  const Point3d bz[4] = {Point3d(0, 0, 0), Point3d(1, 9, 0), Point3d(9, 6, 0), Point3d(10, 0, 0)};
  const NurbsCurve cubic = NurbsCurve::FromControlPoints({bz[0], bz[1], bz[2], bz[3]}, 3);
  const Point3d want = RefHalfLength(bz);
  const Point3d tmid((bz[0].x + 3 * bz[1].x + 3 * bz[2].x + bz[3].x) / 8, (bz[0].y + 3 * bz[1].y + 3 * bz[2].y + bz[3].y) / 8, 0);
  d8test::Check(want.DistanceTo(tmid) > 0.05, "setup: the half-length point of the test cubic is more than 0.05 from the middle of its parameter");
  h = SnapToMidpoints({cubic}, Point3d(want.x + 0.05, want.y + 0.05, 0), 0.5);
  d8test::Check(h && NearP(h->point, want.x, want.y, 0, 2e-6), "a free-form curve has its middle at half its length (sampled reference, to 2e-6), not at the middle of the parameter");
  d8test::Check(!SnapToMidpoints({cubic}, Point3d(tmid.x, tmid.y, 0), 0.01), "the point at the middle of the parameter is not the snap point");
  // An outline (line, then a quarter arc about (4, 3) from -90 to 0 degrees): the line's middle (2, 0, 0) is segment 0; the arc's middle at -45 degrees,
  // (4 + 3 cos 45, 3 - 3 sin 45) = (6.1213, 0.8787, 0), is segment 1.
  h = SnapToMidpoints({Outline()}, Point3d(2.1, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 2, 0, 0, 1e-12), "the line of an outline has its middle (2, 0, 0) as segment 0");
  h = SnapToMidpoints({Outline()}, Point3d(6.0, 1.0, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 4 + 3 * std::cos(kPi / 4), 3 - 3 * std::sin(kPi / 4), 0, 1e-12), "and its arc has its middle at -45 degrees, (6.121, 0.879, 0), as segment 1");

  // The parabola y = x^2 for x from 0 to 2 is the quadratic Bezier (0,0) (1,0) (2,4): C(t) = (2 t, 4 t^2). Its length from the vertex to x is
  // s(x) = (x / 2) sqrt(1 + 4 x^2) + asinh(2 x) / 4 (the standard integral of sqrt(1 + 4 x^2)); the middle is the x with s(x) = s(2) / 2, found here by bisection.
  {
    auto s_of = [](double x) { return 0.5 * x * std::sqrt(1 + 4 * x * x) + 0.25 * std::asinh(2 * x); };
    double lo = 0.0, hi = 2.0;
    for (int i = 0; i < 200; ++i) {
      const double mid_x = 0.5 * (lo + hi);
      if (s_of(mid_x) < 0.5 * s_of(2.0)) lo = mid_x; else hi = mid_x;
    }
    const double xs = 0.5 * (lo + hi);
    d8test::Check(std::fabs(xs - 1.0) > 0.3, "setup: the half-length point of the parabola is far from the middle of its parameter (x = 1)");
    h = SnapToMidpoints({NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 4, 0)}, 2)}, Point3d(xs + 0.05, xs * xs + 0.05, 0), 0.5);
    d8test::Check(h && NearP(h->point, xs, xs * xs, 0, 1e-9), "an unsymmetric parabola has its middle at the point where the closed-form length from its vertex is half the total (to 1e-9)");
  }
  // An outline whose second segment is the free-form cubic (2,0) (3,9) (11,6) (12,0) after the line (0,0)-(2,0): segment 1 has its middle at half its length,
  // the cubic of the check above shifted by (2, 0, 0).
  {
    NurbsCurve fo = Line(Point3d(0, 0, 0), Point3d(2, 0, 0));
    fo.Join(NurbsCurve::FromControlPoints({Point3d(2, 0, 0), Point3d(3, 9, 0), Point3d(11, 6, 0), Point3d(12, 0, 0)}, 3));
    h = SnapToMidpoints({fo}, Point3d(want.x + 2.0 + 0.05, want.y + 0.05, 0), 0.5);
    d8test::Check(h && h->detail == 1 && NearP(h->point, want.x + 2.0, want.y, 0, 2e-6), "the cubic that follows a line in an outline is segment 1 and has its middle at half its length (to 2e-6), not at the middle of its parameter");
    h = SnapToMidpoints({fo}, Point3d(1.0, 0.1, 0), 0.5);
    d8test::Check(h && h->detail == 0 && NearP(h->point, 1, 0, 0), "and the line before it is segment 0 with its middle (1, 0, 0)");
  }
  // Several curves: nearest wins; tie goes to the earlier curve.
  const NurbsCurve l2 = Line(Point3d(0, 4, 0), Point3d(10, 4, 0));
  h = SnapToMidpoints({line, l2}, Point3d(5, 3, 0), 5.0);
  d8test::Check(h && h->source == 1 && NearP(h->point, 5, 4, 0) && Near(h->distance, 1.0), "of two lines the nearer middle wins");
  h = SnapToMidpoints({line, Line(Point3d(0, 0, 0), Point3d(10, 0, 0))}, Point3d(5, 1, 0), 2.0);
  d8test::Check(h && h->source == 0, "equal middles: the earlier curve wins");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0393: the Perp object snap (lines, arcs, circles).
D8_EXTRA_TEST(Sq10UxSnapPerpendicular) {
  const NurbsCurve line = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  // Base (4, 3, 0): the foot on the line y = 0 is (4, 0, 0).
  auto h = SnapPerpendicular({line}, Point3d(4, 3, 0), Point3d(4.1, 0.2, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Perpendicular && h->source == 0 && h->detail == 0 && NearP(h->point, 4, 0, 0) && Near(h->distance, std::sqrt(0.05)), "from base (4, 3, 0) the foot on the line y = 0 is (4, 0, 0)");
  d8test::Check(!SnapPerpendicular({line}, Point3d(4, 3, 0), Point3d(4, 3, 0), 2.9), "a cursor 3 away from the foot (at the base point) does not reach it at radius 2.9");
  d8test::Check(SnapPerpendicular({line}, Point3d(4, 3, 0), Point3d(4, 3, 0), 3.0) && Near(SnapPerpendicular({line}, Point3d(4, 3, 0), Point3d(4, 3, 0), 3.0)->distance, 3.0), "but reaches it at radius 3.0 (edge included)");
  // The foot must lie on the segment: base (12, 3, 0) has its foot at (12, 0, 0), beyond the end.
  d8test::Check(!SnapPerpendicular({line}, Point3d(12, 3, 0), Point3d(12, 0, 0), 5.0) && !SnapPerpendicular({line}, Point3d(12, 3, 0), Point3d(10, 0, 0), 5.0), "a foot beyond the end of the segment is no snap, even with the cursor at the end");
  d8test::Check(!SnapPerpendicular({line}, Point3d(-0.001, 3, 0), Point3d(0, 0, 0), 5.0), "a foot 0.001 before the start is no snap");
  h = SnapPerpendicular({line}, Point3d(10, 5, 0), Point3d(10.1, 0, 0), 0.5);
  d8test::Check(h && NearP(h->point, 10, 0, 0), "a foot exactly at the end (10, 0, 0) counts");
  h = SnapPerpendicular({line}, Point3d(0, -5, 0), Point3d(0, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 0, 0), "a foot exactly at the start counts");
  h = SnapPerpendicular({line}, Point3d(3, 0, 0), Point3d(3, 0.2, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3, 0, 0) && Near(h->distance, 0.2), "a base point on the line is its own foot");
  // A slanted line in space: (1, 2, 3) to (5, -2, 9), direction d = (4, -4, 6). w = (1, 1, 0) has d . w = 0, so base (3, 0, 6) + 2 w = (5, 2, 6) has its foot at (3, 0, 6).
  h = SnapPerpendicular({Line(Point3d(1, 2, 3), Point3d(5, -2, 9))}, Point3d(5, 2, 6), Point3d(3, 0.1, 6), 0.5);
  d8test::Check(h && NearP(h->point, 3, 0, 6, 1e-9), "from (5, 2, 6) the foot on the slanted line (1, 2, 3) to (5, -2, 9) is (3, 0, 6)");
  // Circle centre origin, radius 5, base (6, 8, 0) (10 from the centre): the feet are on the line through the centre and the base: (3, 4, 0) and (-3, -4, 0).
  const NurbsCurve circle = CircleXY(Point3d(0, 0, 0), 5.0);
  h = SnapPerpendicular({circle}, Point3d(6, 8, 0), Point3d(3.1, 4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9) && h->source == 0, "from (6, 8, 0) the near foot on the circle is (3, 4, 0)");
  h = SnapPerpendicular({circle}, Point3d(6, 8, 0), Point3d(-3.1, -4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, -3, -4, 0, 1e-9), "and the far foot is (-3, -4, 0)");
  d8test::Check(!SnapPerpendicular({circle}, Point3d(6, 8, 0), Point3d(5, 0, 0), 1.0) && !SnapPerpendicular({circle}, Point3d(6, 8, 0), Point3d(0, 0, 0), 4.9), "other points of the circle, and the centre, are no feet");
  h = SnapPerpendicular({circle}, Point3d(3, 4, 0), Point3d(3, 4, 0), 0.1);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9) && h->distance < 1e-9, "a base point on the circle is its own foot");
  d8test::Check(!SnapPerpendicular({circle}, Point3d(0, 0, 0), Point3d(5, 0, 0), 20.0), "from the centre every point is equally 'perpendicular': no foot");
  h = SnapPerpendicular({circle}, Point3d(6, 8, 5), Point3d(3, 4, 0), 0.1);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "a base point above the plane of the circle is projected into it: (6, 8, 5) gives the feet (3, 4, 0) and (-3, -4, 0)");
  d8test::Check(!SnapPerpendicular({circle}, Point3d(0, 0, 7), Point3d(5, 0, 0), 20.0), "a base point straight above the centre has no foot");
  // Arc: quarter arc 0..90 degrees, radius 5: base (6, 8, 0): near foot (3, 4, 0) (53 degrees) is on it; far foot (-3, -4) is not.
  const NurbsCurve quarter = ArcXY(Point3d(0, 0, 0), 5.0, 0.0, kPi / 2);
  h = SnapPerpendicular({quarter}, Point3d(6, 8, 0), Point3d(3, 4, 0), 0.1);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "on a quarter arc the foot (3, 4, 0) from (6, 8, 0) is found");
  d8test::Check(!SnapPerpendicular({quarter}, Point3d(6, 8, 0), Point3d(-3, -4, 0), 1.0), "the foot (-3, -4, 0) is not on the arc");
  h = SnapPerpendicular({quarter}, Point3d(-6, -8, 0), Point3d(3.1, 4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "from the opposite side, (-6, -8, 0), the far foot (3, 4, 0) is the one on the arc");
  d8test::Check(!SnapPerpendicular({quarter}, Point3d(-6, 8, 0), Point3d(-3, 4, 0), 1.0) && !SnapPerpendicular({quarter}, Point3d(-6, 8, 0), Point3d(3, -4, 0), 1.0), "from (-6, 8, 0) both feet (-3, 4, 0) and (3, -4, 0) lie off the arc");
  h = SnapPerpendicular({quarter}, Point3d(10, 0, 0), Point3d(5.1, 0, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "a foot at the arc's start (5, 0, 0) counts");
  h = SnapPerpendicular({quarter}, Point3d(0, -9, 0), Point3d(0, 5.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 5, 0, 1e-9), "a foot at the arc's end (0, 5, 0) counts (reached from below through the far foot)");
  // A small circle (radius 0.5 about (1, 1, 0)) from (3, 1, 0): feet (1.5, 1, 0) and (0.5, 1, 0).
  h = SnapPerpendicular({CircleXY(Point3d(1, 1, 0), 0.5)}, Point3d(3, 1, 0), Point3d(1.52, 1.0, 0), 0.1);
  d8test::Check(h && NearP(h->point, 1.5, 1.0, 0, 1e-9), "from (3, 1, 0) a circle of radius 0.5 about (1, 1, 0) has its near foot at (1.5, 1, 0)");
  // Below the arc: the quarter arc 0..90 degrees and the base (6, -8, 0): the feet (3, -4, 0) (at -53 degrees) and (-3, 4, 0) (at 127 degrees) are both off the arc.
  d8test::Check(!SnapPerpendicular({quarter}, Point3d(6, -8, 0), Point3d(3, -4, 0), 1.0) && !SnapPerpendicular({quarter}, Point3d(6, -8, 0), Point3d(-3, 4, 0), 1.0), "from (6, -8, 0) neither foot, (3, -4, 0) at -53 degrees nor (-3, 4, 0), is on the quarter arc");
  // A foot a rounding error before the start of an arc counts: the arc from 1e-12 radians to 0.5 radian about the origin, radius 5, base (10, 0, 0): foot (5, 0, 0).
  h = SnapPerpendicular({ArcXY(Point3d(0, 0, 0), 5.0, 1e-12, 0.5)}, Point3d(10, 0, 0), Point3d(5, 0, 0), 0.1);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "the foot (5, 0, 0) 1e-12 radians before the start of an arc counts");
  // The centre case does not end the search of the segments after it: the arc about the origin then the line y = 3 from (0, 3, 0) to (-5, 3, 0); base (0, 0, 0) has no foot on the
  // arc (it is the centre) but the foot (0, 3, 0) on the line, segment 1.
  h = SnapPerpendicular({ArcThenLine()}, Point3d(0, 0, 0), Point3d(0, 3.1, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 0, 3, 0, 1e-9), "from the centre of an arc the next segment, a line, still gives its foot (0, 3, 0)");
  // A free-form curve gives no foot.
  const NurbsCurve free_form = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, -4, 0), Point3d(9, 0, 0)}, 3);
  d8test::Check(!SnapPerpendicular({free_form}, Point3d(4, 0, 0), Point3d(4, 0, 0), 50.0), "a free-form curve has no perpendicular snap");
  // An outline (line (0,0,0)-(4,0,0), then the quarter arc about (4, 3) from (4, 0) to (7, 3)): from (10, 3, 0) the line's foot (10, 0, 0) is off the line;
  // the arc's feet are (7, 3, 0) (on the arc, its end) and (1, 3, 0) (off it): one foot, on segment 1.
  h = SnapPerpendicular({Outline()}, Point3d(10, 3, 0), Point3d(7.1, 3.0, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 7, 3, 0, 1e-9), "from (10, 3, 0) the foot on the arc of an outline is (7, 3, 0), segment 1");
  d8test::Check(!SnapPerpendicular({Outline()}, Point3d(10, 3, 0), Point3d(10, 0, 0), 2.0) && !SnapPerpendicular({Outline()}, Point3d(10, 3, 0), Point3d(1, 3, 0), 2.0), "and neither the line's foot (10, 0, 0) nor the circle's far foot (1, 3, 0) counts");
  // Several curves: the foot nearest the cursor wins; tie to the earlier curve; negative radius none.
  const NurbsCurve l2 = Line(Point3d(0, 2, 0), Point3d(10, 2, 0));
  h = SnapPerpendicular({line, l2}, Point3d(4, 1, 0), Point3d(4, 1.6, 0), 2.0);
  d8test::Check(h && h->source == 1 && NearP(h->point, 4, 2, 0) && Near(h->distance, 0.4), "of two lines with feet (4, 0, 0) 1.6 and (4, 2, 0) 0.4 from the cursor, both in reach, the nearer foot wins");
  h = SnapPerpendicular({l2, line}, Point3d(4, 1, 0), Point3d(4, 1.6, 0), 2.0);
  d8test::Check(h && h->source == 0 && Near(h->distance, 0.4), "whichever curve comes first");
  h = SnapPerpendicular({line, Line(Point3d(0, 0, 0), Point3d(10, 0, 0))}, Point3d(4, 1, 0), Point3d(4, 0.5, 0), 1.0);
  d8test::Check(h && h->source == 0, "equal feet: the earlier curve wins");
  d8test::Check(!SnapPerpendicular({line}, Point3d(4, 3, 0), Point3d(4, 0, 0), -1.0) && !SnapPerpendicular({}, Point3d(4, 3, 0), Point3d(4, 0, 0), 5.0), "a negative radius or no curves hit nothing");
}

// D8-ARCHICAD-CENSUS-0612: perpendicular snap onto an edge (a line, or one edge of a polyline).
D8_EXTRA_TEST(Sq10UxSnapPerpendicularEdge) {
  // Polyline (0,0,0) (4,0,0) (4,6,0) (10,6,0) with edges y = 0 (x 0..4), x = 4 (y 0..6), y = 6 (x 4..10). Base (6, 3, 0): foot on edge 0 is (6, 0): off the edge (6 > 4);
  // on edge 1 it is (4, 3, 0); on edge 2 it is (6, 6, 0).
  const NurbsCurve poly = Poly({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 6, 0), Point3d(10, 6, 0)});
  auto h = SnapPerpendicular({poly}, Point3d(6, 3, 0), Point3d(4.1, 3.0, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Perpendicular && h->detail == 1 && NearP(h->point, 4, 3, 0), "from (6, 3, 0) the foot on the second edge is (4, 3, 0) (detail 1)");
  h = SnapPerpendicular({poly}, Point3d(6, 3, 0), Point3d(6.0, 5.8, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, 6, 6, 0), "and the foot on the third edge is (6, 6, 0) (detail 2)");
  d8test::Check(!SnapPerpendicular({poly}, Point3d(6, 3, 0), Point3d(6, 0, 0), 1.0), "the foot (6, 0, 0) of the first edge's line lies beyond the edge's end (4, 0, 0): no snap");
  // Both feet in reach: the one nearer the cursor.
  h = SnapPerpendicular({poly}, Point3d(6, 3, 0), Point3d(5, 4.5, 0), 4.0);
  d8test::Check(h && h->detail == 1 && Near(h->distance, std::sqrt(1.0 + 2.25)), "with both feet in reach the one nearer the cursor wins: (4, 3, 0) is 1.803 from (5, 4.5, 0), (6, 6, 0) is 1.803... tie broken by the lower edge");
  // Base inside the polyline's corner: base (2, 2, 0): feet (2, 0, 0) on edge 0 (x in 0..4 ok), (4, 2, 0) on edge 1, (2, 6, 0) off edge 2 (2 < 4).
  h = SnapPerpendicular({poly}, Point3d(2, 2, 0), Point3d(2.1, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 2, 0, 0), "from (2, 2, 0) the foot on edge 0 is (2, 0, 0)");
  d8test::Check(!SnapPerpendicular({poly}, Point3d(2, 2, 0), Point3d(2, 6, 0), 1.0), "from (2, 2, 0) the foot (2, 6, 0) of edge 2's line is off that edge (2 < 4)");
  // A diagonal edge: (0,0,0) to (6,8,0): direction (3,4)/5. Base (10, 0, 0): t = ((10,0) . (6,8)) / 100 = 0.6, foot (3.6, 4.8, 0).
  h = SnapPerpendicular({Line(Point3d(0, 0, 0), Point3d(6, 8, 0))}, Point3d(10, 0, 0), Point3d(3.5, 4.9, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3.6, 4.8, 0, 1e-9) && Near(h->distance, std::sqrt(0.02), 1e-9), "from (10, 0, 0) the foot on the diagonal edge (0,0,0)-(6,8,0) is (3.6, 4.8, 0)");
  // The foot is reached only within the radius of the cursor.
  d8test::Check(!SnapPerpendicular({Line(Point3d(0, 0, 0), Point3d(6, 8, 0))}, Point3d(10, 0, 0), Point3d(3.6, 5.8, 0), 0.99) && SnapPerpendicular({Line(Point3d(0, 0, 0), Point3d(6, 8, 0))}, Point3d(10, 0, 0), Point3d(3.6, 5.8, 0), 1.0), "the cursor 1.0 from the foot reaches it at radius 1.0 and not at 0.99");
  // A vertical edge in space: (2, 3, 0) to (2, 3, 10); base (5, 7, 4): foot (2, 3, 4).
  h = SnapPerpendicular({Line(Point3d(2, 3, 0), Point3d(2, 3, 10))}, Point3d(5, 7, 4), Point3d(2, 3, 4.2), 0.5);
  d8test::Check(h && NearP(h->point, 2, 3, 4), "from (5, 7, 4) the foot on the vertical edge is (2, 3, 4)");
  d8test::Check(!SnapPerpendicular({Line(Point3d(2, 3, 0), Point3d(2, 3, 10))}, Point3d(5, 7, 11), Point3d(2, 3, 10), 3.0), "a base above the top of the edge has its foot beyond it: no snap");
  // A short edge, (0,0,0) to (0.5,0,0): the foot of (0.25, 2, 0) is (0.25, 0, 0).
  h = SnapPerpendicular({Line(Point3d(0, 0, 0), Point3d(0.5, 0, 0))}, Point3d(0.25, 2, 0), Point3d(0.25, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0.25, 0, 0, 1e-9), "an edge of length 0.5 has its foot (0.25, 0, 0) from (0.25, 2, 0)");
  // A zero-length edge has no direction: no foot.
  d8test::Check(!SnapPerpendicular({Line(Point3d(1, 1, 1), Point3d(1, 1, 1))}, Point3d(5, 5, 5), Point3d(1, 1, 1), 10.0), "an edge of zero length gives no foot");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Both tangent points from a base point to a circle of centre c, radius r (distance d > r in the plane): p = c + (r^2 / d) u +- r sqrt(1 - (r / d)^2) v, u the unit direction
// from c to the base and v the unit direction perpendicular to u in the plane. Each is checked against the Thales property (p - c) . (p - base) = 0.
bool ThalesOk(Point3d p, Point3d c, Point3d base) { return std::fabs((p.x - c.x) * (p.x - base.x) + (p.y - c.y) * (p.y - base.y) + (p.z - c.z) * (p.z - base.z)) < 1e-9; }

// D8-RHINO-CENSUS-0394: the Tan object snap (circles and arcs).
D8_EXTRA_TEST(Sq10UxSnapTangent) {
  const NurbsCurve circle = CircleXY(Point3d(0, 0, 0), 5.0);
  // Base (10, 0, 0): d = 10, r^2 / d = 2.5, r sqrt(1 - 0.25) = 4.330127: the points (2.5, +-4.330127, 0).
  const double h3 = 5.0 * std::sqrt(0.75);
  auto h = SnapTangent({circle}, Point3d(10, 0, 0), Point3d(2.6, 4.4, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Tangent && h->source == 0 && h->detail == 0 && NearP(h->point, 2.5, h3, 0, 1e-9) && ThalesOk(h->point, Point3d(0, 0, 0), Point3d(10, 0, 0)), "from (10, 0, 0) the upper tangent point of the circle of radius 5 is (2.5, 4.330, 0)");
  h = SnapTangent({circle}, Point3d(10, 0, 0), Point3d(2.6, -4.4, 0), 0.5);
  d8test::Check(h && NearP(h->point, 2.5, -h3, 0, 1e-9), "and the lower one is (2.5, -4.330, 0)");
  d8test::Check(!SnapTangent({circle}, Point3d(10, 0, 0), Point3d(5, 0, 0), 1.0) && !SnapTangent({circle}, Point3d(10, 0, 0), Point3d(0, 5, 0), 1.0), "the points (5, 0, 0) and (0, 5, 0) of the circle are not tangent points from (10, 0, 0)");
  // Base (6, 0, 0): r^2 / d = 25 / 6 = 4.1667, r sqrt(1 - 25/36) = 5 sqrt(11/36) = 2.76385.
  h = SnapTangent({circle}, Point3d(6, 0, 0), Point3d(4.2, 2.8, 0), 0.5);
  d8test::Check(h && NearP(h->point, 25.0 / 6.0, 5.0 * std::sqrt(11.0 / 36.0), 0, 1e-9) && ThalesOk(h->point, Point3d(0, 0, 0), Point3d(6, 0, 0)), "from (6, 0, 0) the tangent point is (4.1667, 2.7639, 0)");
  // On the circle: the base point itself. Inside: none.
  h = SnapTangent({circle}, Point3d(5, 0, 0), Point3d(5.1, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "a base point on the circle is its own tangent point");
  d8test::Check(!SnapTangent({circle}, Point3d(3, 0, 0), Point3d(3, 0, 0), 50.0) && !SnapTangent({circle}, Point3d(0, 0, 0), Point3d(5, 0, 0), 50.0) && !SnapTangent({circle}, Point3d(4.99, 0, 0), Point3d(5, 0, 0), 50.0), "from inside the circle ((3, 0, 0), the centre, (4.99, 0, 0)) there is no tangent point");
  // Above the plane: projected into it.
  h = SnapTangent({circle}, Point3d(10, 0, 7), Point3d(2.5, 4.3, 0), 0.5);
  d8test::Check(h && NearP(h->point, 2.5, h3, 0, 1e-9), "a base point above the plane of the circle is projected into it: (10, 0, 7) gives the same points");
  // Base on the y axis: (0, 10, 0): points at 90 +- 60 degrees: (4.330, 2.5) and (-4.330, 2.5).
  h = SnapTangent({circle}, Point3d(0, 10, 0), Point3d(-4.3, 2.6, 0), 0.5);
  d8test::Check(h && NearP(h->point, -h3, 2.5, 0, 1e-9), "from (0, 10, 0) one tangent point is (-4.330, 2.5, 0)");
  h = SnapTangent({circle}, Point3d(0, 10, 0), Point3d(4.3, 2.6, 0), 0.5);
  d8test::Check(h && NearP(h->point, h3, 2.5, 0, 1e-9), "and the other is (4.330, 2.5, 0)");
  // Arc: quarter arc 0..90 degrees: base (10, 0, 0): the points at +-60 degrees: only +60 (2.5, 4.330) is on the arc.
  const NurbsCurve quarter = ArcXY(Point3d(0, 0, 0), 5.0, 0.0, kPi / 2);
  h = SnapTangent({quarter}, Point3d(10, 0, 0), Point3d(2.5, 4.3, 0), 0.5);
  d8test::Check(h && NearP(h->point, 2.5, h3, 0, 1e-9), "on a quarter arc the tangent point (2.5, 4.330, 0) from (10, 0, 0) is found");
  d8test::Check(!SnapTangent({quarter}, Point3d(10, 0, 0), Point3d(2.5, -4.33, 0), 1.0), "the lower point (2.5, -4.330, 0) is not on the arc");
  // Base (0, 10, 0): points at 30 and 150 degrees: (4.330, 2.5) on the arc, (-4.330, 2.5) not.
  h = SnapTangent({quarter}, Point3d(0, 10, 0), Point3d(4.3, 2.6, 0), 0.5);
  d8test::Check(h && NearP(h->point, h3, 2.5, 0, 1e-9) && !SnapTangent({quarter}, Point3d(0, 10, 0), Point3d(-4.3, 2.6, 0), 1.0), "from (0, 10, 0) the point at 30 degrees is on the arc and the one at 150 degrees is not");
  // A tangent point at the end of the arc: base (8, 5, 0): the line from it touches the circle at (0, 5, 0) (the arc's end; (p - c) . (p - b) = (0,5) . (-8, 0) = 0).
  h = SnapTangent({quarter}, Point3d(8, 5, 0), Point3d(0.1, 5, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 5, 0, 1e-9) && ThalesOk(h->point, Point3d(0, 0, 0), Point3d(8, 5, 0)), "a tangent point at the arc's end (0, 5, 0) counts");
  // An outline (line, then the quarter arc about (4, 3) radius 3 from -90 to 0 degrees): from (10, 3, 0) the tangent points are at +-60 degrees about (4, 3):
  // (5.5, 3 + 2.598) (off the arc) and (5.5, 3 - 2.598, 0) = (5.5, 0.402, 0) (at -60 degrees, on the arc), segment 1.
  h = SnapTangent({Outline()}, Point3d(10, 3, 0), Point3d(5.5, 0.4, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 5.5, 3 - 3 * std::sqrt(0.75), 0, 1e-9) && !SnapTangent({Outline()}, Point3d(10, 3, 0), Point3d(5.5, 5.6, 0), 1.0), "the arc of an outline has one tangent point from (10, 3, 0), at (5.5, 0.402, 0) (segment 1); the upper one is off the arc");
  // A small circle (radius 0.5 about (1, 1, 0)) from (3, 1, 0): d = 2, along = 0.125, half width 0.5 sqrt(15/16) = 0.484123: (1.125, 1 +- 0.484123).
  h = SnapTangent({CircleXY(Point3d(1, 1, 0), 0.5)}, Point3d(3, 1, 0), Point3d(1.13, 1.49, 0), 0.1);
  d8test::Check(h && NearP(h->point, 1.125, 1.0 + 0.5 * std::sqrt(15.0 / 16.0), 0, 1e-9), "from (3, 1, 0) a circle of radius 0.5 about (1, 1, 0) has its tangent point (1.125, 1.484, 0)");
  // A base point inside the circle by less than 1e-9 times the larger of 1 and the radius counts as on it: radius 5, base 5e-10 inside; radius 0.5, base 7.5e-10 inside.
  h = SnapTangent({CircleXY(Point3d(0, 0, 0), 5.0)}, Point3d(5 - 5e-10, 0, 0), Point3d(5, 0, 0), 0.1);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-8), "a base point 5e-10 inside a circle of radius 5 is on it for this snap");
  h = SnapTangent({CircleXY(Point3d(1, 1, 0), 0.5)}, Point3d(1.5 - 7.5e-10, 1, 0), Point3d(1.5, 1, 0), 0.1);
  d8test::Check(h && NearP(h->point, 1.5, 1.0, 0, 1e-8), "and a base point 7.5e-10 inside a circle of radius 0.5");
  d8test::Check(!SnapTangent({CircleXY(Point3d(0, 0, 0), 5.0)}, Point3d(5 - 1e-6, 0, 0), Point3d(5, 0, 0), 0.1), "but one 1e-6 inside is inside");
  // A tangent point a rounding error before the start of an arc counts: the arc from 1e-12 radians to 0.5 radian, radius 5; base (5, 4, 0): the line x = 5 touches at (5, 0, 0).
  h = SnapTangent({ArcXY(Point3d(0, 0, 0), 5.0, 1e-12, 0.5)}, Point3d(5, 4, 0), Point3d(5, 0, 0), 0.1);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "the tangent point (5, 0, 0) at the very start of an arc counts");
  // Two arcs in one curve: the quarter arc about the origin (radius 3, from (3,0,0) to (0,3,0)) then the quarter arc about (0, 6, 0) (radius 3, from (0,3,0) at -90 degrees
  // to (3,6,0)). The base (0, 1, 0) is inside the first circle (1 < 3), so it has no tangent point there, and 5 from the centre of the second: along = 9/5, half width
  // 3 sqrt(1 - 9/25) = 2.4; the tangent point at -36.87 degrees about (0, 6) is (2.4, 6 - 1.8) = (2.4, 4.2, 0) (right angle: (2.4, -1.8) . (2.4, 3.2) = 0), on the second arc.
  {
    NurbsCurve two = ArcXY(Point3d(0, 0, 0), 3.0, 0.0, kPi / 2);
    two.Join(ArcXY(Point3d(0, 6, 0), 3.0, -kPi / 2, kPi / 2));
    h = SnapTangent({two}, Point3d(0, 1, 0), Point3d(2.4, 4.2, 0), 0.1);
    d8test::Check(h && h->detail == 1 && NearP(h->point, 2.4, 4.2, 0, 1e-9) && ThalesOk(h->point, Point3d(0, 6, 0), Point3d(0, 1, 0)), "a base inside the first arc's circle does not stop the search: the second arc of the curve gives (2.4, 4.2, 0), segment 1");
  }
  // Lines, polylines and free-form curves give none.
  const NurbsCurve line = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  const NurbsCurve poly = Poly({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 6, 0)});
  const NurbsCurve free_form = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, -4, 0), Point3d(9, 0, 0)}, 3);
  d8test::Check(!SnapTangent({line, poly, free_form}, Point3d(5, 5, 0), Point3d(5, 0, 0), 100.0), "a line, a polyline and a free-form curve have no tangent snap");
  // Several curves, order, edge, negative radius.
  const NurbsCurve small = CircleXY(Point3d(20, 0, 0), 1.0);
  h = SnapTangent({circle, small}, Point3d(10, 0, 0), Point3d(19.9, 0.3, 0), 30.0);
  d8test::Check(h && h->source == 1 && h->detail == 0 && Near(h->distance, 0.695, 1e-3), "of two circles with tangent points both in reach the one nearer the cursor wins (the second circle's, 0.695 away)");
  h = SnapTangent({small, circle}, Point3d(10, 0, 0), Point3d(19.9, 0.3, 0), 30.0);
  d8test::Check(h && h->source == 0, "whichever circle comes first");
  // Equal distances: the two tangent points (2.5, +-4.330) from (2.5, 0, 0): the one counter-clockwise from the direction of the base point (the upper one) comes first and wins.
  h = SnapTangent({circle}, Point3d(10, 0, 0), Point3d(2.5, 0, 0), 5.0);
  d8test::Check(h && NearP(h->point, 2.5, h3, 0, 1e-9), "two tangent points equally far from the cursor: the one counter-clockwise from the base direction wins");
  // Base (10, 0, 0) to the small circle at (20, 0, 0) r 1: d = 10, r^2 / d = 0.1, r sqrt(1 - 0.01) = 0.99499: points (19.9, +-0.995, 0)... measured from the small centre toward the base: x = 20 - 0.1.
  h = SnapTangent({small}, Point3d(10, 0, 0), Point3d(19.9, 0.995, 0), 0.01);
  d8test::Check(h && NearP(h->point, 19.9, std::sqrt(0.99), 0, 1e-9), "from (10, 0, 0) the tangent point of the small circle at (20, 0, 0) is (19.9, 0.995, 0)");
  h = SnapTangent({circle}, Point3d(10, 0, 0), Point3d(2.5, h3 + 1.0, 0), 1.0);
  d8test::Check(h && Near(h->distance, 1.0, 1e-9), "a tangent point exactly at the radius from the cursor is hit");
  d8test::Check(!SnapTangent({circle}, Point3d(10, 0, 0), Point3d(2.5, h3, 0), -1.0) && !SnapTangent({}, Point3d(10, 0, 0), Point3d(2.5, h3, 0), 5.0), "a negative radius or no curves hit nothing");
}

// D8-ARCHICAD-CENSUS-0613: tangent snap onto a curve (a circle or arc away from the origin, with the line from the base touching it).
D8_EXTRA_TEST(Sq10UxSnapTangentPoint) {
  // Circle centre (2, 3, 0), radius 1; base (2, 7, 0): d = 4, along = r^2 / d = 0.25 (toward the base: y = 3.25), half-width r sqrt(1 - 1/16) = 0.968246: (2 +- 0.968246, 3.25, 0).
  const NurbsCurve c = CircleXY(Point3d(2, 3, 0), 1.0);
  const double w = std::sqrt(15.0) / 4.0;
  auto h = SnapTangent({c}, Point3d(2, 7, 0), Point3d(2 + w, 3.3, 0), 0.2);
  d8test::Check(h && NearP(h->point, 2 + w, 3.25, 0, 1e-9) && ThalesOk(h->point, Point3d(2, 3, 0), Point3d(2, 7, 0)), "from (2, 7, 0) a tangent point of the circle at (2, 3, 0), radius 1, is (2.968, 3.25, 0)");
  h = SnapTangent({c}, Point3d(2, 7, 0), Point3d(2 - w, 3.3, 0), 0.2);
  d8test::Check(h && NearP(h->point, 2 - w, 3.25, 0, 1e-9) && ThalesOk(h->point, Point3d(2, 3, 0), Point3d(2, 7, 0)), "the other is (1.032, 3.25, 0)");
  d8test::Check(!SnapTangent({c}, Point3d(2, 7, 0), Point3d(2, 4, 0), 0.5), "the top of the circle (2, 4, 0) is not a tangent point from (2, 7, 0)");
  // Base below-left (-2, -1, 0): d = sqrt(32) = 5.657; u = (-4, -4) / 5.657 = (-0.7071, -0.7071), c + along u, along = 1 / 5.657 = 0.17678 -> (2 - 0.125, 3 - 0.125) = (1.875, 2.875);
  // half-width = sqrt(1 - 1/32) = 0.984251 along v = (0.7071, -0.7071) rotated: v = (-uy, ux) = (0.7071, -0.7071): points (1.875 +- 0.69597, 2.875 -+ 0.69597).
  const double dd = std::sqrt(32.0), along = 1.0 / dd, hw = std::sqrt(1.0 - 1.0 / 32.0), s = std::sqrt(0.5);
  const double px = 2 - along * s, py = 3 - along * s;
  h = SnapTangent({c}, Point3d(-2, -1, 0), Point3d(px + hw * s, py - hw * s, 0), 0.05);
  d8test::Check(h && NearP(h->point, px + hw * s, py - hw * s, 0, 1e-9) && ThalesOk(h->point, Point3d(2, 3, 0), Point3d(-2, -1, 0)), "from (-2, -1, 0) in a diagonal direction the tangent point (2.571, 2.179, 0) is found");
  h = SnapTangent({c}, Point3d(-2, -1, 0), Point3d(px - hw * s, py + hw * s, 0), 0.05);
  d8test::Check(h && NearP(h->point, px - hw * s, py + hw * s, 0, 1e-9) && ThalesOk(h->point, Point3d(2, 3, 0), Point3d(-2, -1, 0)), "and the other, (1.179, 3.571, 0)");
  // Every tangent point found really is on the circle: distance from the centre = 1.
  d8test::Check(Near(h->point.DistanceTo(Point3d(2, 3, 0)), 1.0, 1e-9), "the tangent point lies on the circle (1 from its centre)");
  // A half circle (arc 0..180 degrees, centre (2,3,0), radius 1) from base (2, -1, 0) (below): d = 4, points at -90 +- 75.52 degrees: -14.48 and -165.5 degrees: both below the diameter: none on the upper half.
  const NurbsCurve upper = ArcXY(Point3d(2, 3, 0), 1.0, 0.0, kPi);
  d8test::Check(!SnapTangent({upper}, Point3d(2, -1, 0), Point3d(2, 2.9, 0), 3.0), "an upper half circle has no tangent point from a base point below it on its axis");
  // From above the same arc has both: (2, 7, 0): (2 +- 0.968, 3.25).
  d8test::Check(SnapTangent({upper}, Point3d(2, 7, 0), Point3d(2 + w, 3.25, 0), 0.01) && SnapTangent({upper}, Point3d(2, 7, 0), Point3d(2 - w, 3.25, 0), 0.01), "from above, both tangent points (2.968, 3.25) and (1.032, 3.25) of the upper half circle are found");
  // A base on the circle at 45 degrees: itself. A base inside by 1e-3: none; outside by 1e-3: two points very close to it.
  d8test::Check(SnapTangent({c}, Point3d(2 + s, 3 + s, 0), Point3d(2 + s, 3 + s, 0), 0.01) && !SnapTangent({c}, Point3d(2 + 0.999 * s, 3 + 0.999 * s, 0), Point3d(2 + s, 3 + s, 0), 1.0), "a base point on the circle is itself the tangent point; one 0.001 inside has none");
  const double outside = 1.001;
  h = SnapTangent({c}, Point3d(2 + outside, 3, 0), Point3d(3, 3.04, 0), 0.1);
  d8test::Check(h && h->point.DistanceTo(Point3d(2, 3, 0)) < 1.0 + 1e-9 && h->point.DistanceTo(Point3d(2, 3, 0)) > 1.0 - 1e-9 && ThalesOk(h->point, Point3d(2, 3, 0), Point3d(3.001, 3, 0)), "a base point 0.001 outside the circle has tangent points on the circle close to it");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-RHINO-CENSUS-0392: the Int object snap.
D8_EXTRA_TEST(Sq10UxSnapIntersection) {
  // Two diagonals of the square 0..10 cross at (5, 5, 0).
  const NurbsCurve d1 = Line(Point3d(0, 0, 0), Point3d(10, 10, 0));
  const NurbsCurve d2 = Line(Point3d(0, 10, 0), Point3d(10, 0, 0));
  auto h = SnapToIntersections({d1, d2}, Point3d(5.2, 4.9, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Intersection && h->source == 0 && h->detail == 1 && NearP(h->point, 5, 5, 0) && Near(h->distance, std::sqrt(0.05)), "the diagonals of a square cross at (5, 5, 0) (curves 0 and 1)");
  d8test::Check(!SnapToIntersections({d1, d2}, Point3d(0, 0, 0), 7.0) && SnapToIntersections({d1, d2}, Point3d(0, 0, 0), 7.08), "a cursor at a corner is 7.071 from the crossing: out at 7.0, in at 7.08");
  d8test::Check(!SnapToIntersections({d1}, Point3d(5, 5, 0), 10.0) && !SnapToIntersections({}, Point3d(5, 5, 0), 10.0), "one curve alone, or none, has no intersection snap");
  d8test::Check(!SnapToIntersections({d1, d2}, Point3d(5, 5, 0), -1.0), "a negative radius hits nothing");
  // Touching: a T junction at an end point.
  h = SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, 0, 0), Point3d(5, 8, 0))}, Point3d(5, 0.2, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0), "a line ending on another line touches it: (5, 0, 0)");
  // Near misses: the lines' extensions meet at (11, 0, 0) but the segment ends at 10; a gap of 0.001 between a segment end and the other line.
  d8test::Check(!SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(11, -1, 0), Point3d(11, 1, 0))}, Point3d(10.5, 0, 0), 5.0), "segments whose extensions meet beyond their ends do not intersect");
  d8test::Check(!SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, 0.001, 0), Point3d(5, 3, 0))}, Point3d(5, 0, 0), 5.0), "a gap of 0.001 between a segment end and the other line is no intersection");
  // Skew lines in space: (0,0,0)-(10,0,0) and (5,-3,1)-(5,3,1) pass 1 apart.
  d8test::Check(!SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, -3, 1), Point3d(5, 3, 1))}, Point3d(5, 0, 0), 5.0), "skew lines passing 1 apart do not intersect");
  h = SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 10)), Line(Point3d(0, 4, 5), Point3d(10, -4, 5))}, Point3d(5, 0, 5.1), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 5, 1e-9), "two lines in space meeting at (5, 0, 5) intersect there");
  // Parallel lines and overlapping collinear lines: none.
  d8test::Check(!SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(0, 1, 0), Point3d(10, 1, 0))}, Point3d(5, 0.5, 0), 5.0) && !SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, 0, 0), Point3d(15, 0, 0))}, Point3d(7, 0, 0), 5.0),
                "parallel lines, and overlapping collinear ones, give no intersection");
  // A polyline's edges: polyline (0,0,0) (4,0,0) (4,6,0) with the line (2,-1,0)-(2,1,0): crossing at (2, 0, 0) on the first edge.
  const NurbsCurve poly = Poly({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 6, 0)});
  h = SnapToIntersections({poly, Line(Point3d(2, -1, 0), Point3d(2, 1, 0))}, Point3d(2, 0.1, 0), 0.5);
  d8test::Check(h && h->source == 0 && h->detail == 1 && NearP(h->point, 2, 0, 0), "a line crossing the first edge of a polyline meets it at (2, 0, 0)");
  h = SnapToIntersections({poly, Line(Point3d(3, 1, 0), Point3d(5, -1, 0))}, Point3d(4.1, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 4, 0, 0, 1e-9), "a line through the corner (4, 0, 0) of the polyline meets it there");
  d8test::Check(!SnapToIntersections({poly, Line(Point3d(5, 0, 0), Point3d(8, 3, 0))}, Point3d(4, 0, 0), 5.0), "a line that stays clear of the polyline gives nothing");
  // A curve does not intersect itself: a polyline whose edges cross at (5, 5, 0).
  d8test::Check(!SnapToIntersections({Poly({Point3d(0, 0, 0), Point3d(10, 10, 0), Point3d(10, 0, 0), Point3d(0, 10, 0)})}, Point3d(5, 5, 0), 5.0), "the edges of one polyline are not intersected with each other");
  // Line and circle: circle centre origin, radius 5. y = 3 meets it at (+-4, 3, 0).
  const NurbsCurve circle = CircleXY(Point3d(0, 0, 0), 5.0);
  const NurbsCurve y3 = Line(Point3d(-10, 3, 0), Point3d(10, 3, 0));
  h = SnapToIntersections({circle, y3}, Point3d(4.1, 3.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 4, 3, 0, 1e-9) && h->source == 0 && h->detail == 1, "the line y = 3 meets the circle at (4, 3, 0)");
  h = SnapToIntersections({y3, circle}, Point3d(-4.1, 3.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, -4, 3, 0, 1e-9) && h->source == 0 && h->detail == 1, "and at (-4, 3, 0), whichever curve comes first");
  d8test::Check(!SnapToIntersections({circle, y3}, Point3d(0, 3, 0), 3.9) && !SnapToIntersections({circle, y3}, Point3d(0, 5, 0), 1.9), "the middle of the chord (0, 3, 0) and the top of the circle are not intersections");
  // Tangent line y = 5 touches at (0, 5, 0); y = 6 misses.
  h = SnapToIntersections({circle, Line(Point3d(-10, 5, 0), Point3d(10, 5, 0))}, Point3d(0.1, 5, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 5, 0, 1e-6), "a line tangent to the circle touches it at (0, 5, 0)");
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(-10, 6, 0), Point3d(10, 6, 0))}, Point3d(0, 5, 0), 5.0), "a line outside the circle gives none");
  // A segment from the centre to outside meets the circle once, at (5, 0, 0); a segment inside gives none.
  h = SnapToIntersections({circle, Line(Point3d(0, 0, 0), Point3d(10, 0, 0))}, Point3d(-5, 0, 0), 20.0);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9) && Near(h->distance, 10.0, 1e-9), "a segment from the centre to (10, 0, 0) meets the circle only at (5, 0, 0), not at (-5, 0, 0)");
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(-3, 0, 0), Point3d(3, 0, 0))}, Point3d(0, 0, 0), 50.0), "a segment inside the circle gives none");
  // The line y = -3 meets the full circle at (+-4, -3) at -37 and -143 degrees: neither is on the quarter arc 0..90 degrees.
  d8test::Check(!SnapToIntersections({ArcXY(Point3d(0, 0, 0), 5.0, 0.0, kPi / 2), Line(Point3d(-10, -3, 0), Point3d(10, -3, 0))}, Point3d(4, -3, 0), 20.0), "a line below the x axis meets the quarter arc 0..90 degrees nowhere (both circle points are below it)");
  // A circle off the origin: centre (2, 3, 1) radius 5: the line y = 6 at height 1 meets it at (2 +- 4, 6, 1).
  const NurbsCurve off = Arc(Point3d(2, 3, 1), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 5.0, 2 * kPi);
  h = SnapToIntersections({off, Line(Point3d(-10, 6, 1), Point3d(10, 6, 1))}, Point3d(6, 6, 1), 0.1);
  d8test::Check(h && NearP(h->point, 6, 6, 1, 1e-9) && SnapToIntersections({off, Line(Point3d(-10, 6, 1), Point3d(10, 6, 1))}, Point3d(-2, 6, 1), 0.1), "the line y = 6 at height 1 meets the circle about (2, 3, 1) at (6, 6, 1) and (-2, 6, 1)");
  d8test::Check(!SnapToIntersections({off, Line(Point3d(-10, 6, 0), Point3d(10, 6, 0))}, Point3d(6, 6, 0), 10.0), "the same line one unit lower, parallel to the plane of the circle, does not meet it");
  // A vertical line through the circle about (2, 3, 1) at its point (5, 7, 1): from (5, 7, -2) to (5, 7, 2) meets it there; one that starts on the circle meets it at its start.
  h = SnapToIntersections({off, Line(Point3d(5, 7, -2), Point3d(5, 7, 2))}, Point3d(5, 7, 1.1), 0.5);
  d8test::Check(h && NearP(h->point, 5, 7, 1, 1e-9), "a vertical line through the point (5, 7, 1) of the circle about (2, 3, 1) meets it there");
  h = SnapToIntersections({off, Line(Point3d(5, 7, 1), Point3d(5, 7, 4))}, Point3d(5, 7, 1.1), 0.5);
  d8test::Check(h && NearP(h->point, 5, 7, 1, 1e-9), "a vertical line that starts on the circle meets it at its start");
  // A line grazing a circle by 1e-12 (y = 5 + 1e-12 against radius 5) still touches it, at (0, 5, 0); one 1e-3 beyond does not.
  h = SnapToIntersections({circle, Line(Point3d(-10, 5 + 1e-12, 0), Point3d(10, 5 + 1e-12, 0))}, Point3d(0.01, 5, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 5, 0, 1e-6), "a line 1e-12 beyond the tangent position still touches the circle at (0, 5, 0)");
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(-10, 5.001, 0), Point3d(10, 5.001, 0))}, Point3d(0, 5, 0), 5.0), "a line 0.001 beyond it does not");
  // A small circle: radius 0.5 about (1, 1, 0) and the line y = 1.25 meet at x = 1 +- sqrt(0.25 - 0.0625) = 1 +- 0.433013.
  h = SnapToIntersections({CircleXY(Point3d(1, 1, 0), 0.5), Line(Point3d(-1, 1.25, 0), Point3d(3, 1.25, 0))}, Point3d(1.43, 1.25, 0), 0.1);
  d8test::Check(h && NearP(h->point, 1 + std::sqrt(0.1875), 1.25, 0, 1e-9), "a line meets a circle of radius 0.5 about (1, 1, 0) at (1.433, 1.25, 0)");
  // Gaps between segment ends and the other line: 1e-9 closes (within 1e-7), 1e-5 does not.
  d8test::Check(SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, 1e-9, 0), Point3d(5, 3, 0))}, Point3d(5, 0, 0), 5.0) && !SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, 1e-5, 0), Point3d(5, 3, 0))}, Point3d(5, 0, 0), 5.0), "a gap of 1e-9 between a segment end and the other line closes (within 1e-7), a gap of 1e-5 does not");
  // Skew lines whose closest approach is 1e-9 (inside the 1e-7 closeness) or 1e-5 (outside it): (0,0,0)-(10,0,0) and the line x = 5 raised by that amount.
  d8test::Check(SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, -3, 1e-9), Point3d(5, 3, 1e-9))}, Point3d(5, 0, 0), 0.1) &&
                    !SnapToIntersections({Line(Point3d(0, 0, 0), Point3d(10, 0, 0)), Line(Point3d(5, -3, 1e-5), Point3d(5, 3, 1e-5))}, Point3d(5, 0, 0), 0.1),
                "two lines passing 1e-9 apart meet, passing 1e-5 apart they do not");
  // An arc about an off-origin centre: the quarter arc about (2, 3, 1), radius 5, from (7, 3, 1) to (2, 8, 1), and vertical lines through (5, 7, 1) (at 53 degrees: on the arc) and
  // (-1, 7, 1) (at 127 degrees: off it).
  {
    const NurbsCurve qoff = Arc(Point3d(2, 3, 1), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 5.0, kPi / 2);
    d8test::Check(SnapToIntersections({qoff, Line(Point3d(5, 7, -2), Point3d(5, 7, 2))}, Point3d(5, 7, 1), 0.1) && !SnapToIntersections({qoff, Line(Point3d(-1, 7, -2), Point3d(-1, 7, 2))}, Point3d(-1, 7, 1), 5.0),
                  "a vertical line through the quarter arc about (2, 3, 1) meets it at (5, 7, 1) (53 degrees) but not at (-1, 7, 1) (127 degrees)");
  }
  // A segment from (-10, 0, 0) to the centre meets the circle of radius 5 about the origin only at (-5, 0, 0): the first root of the quadratic is off the segment, the second is on it.
  h = SnapToIntersections({circle, Line(Point3d(-10, 0, 0), Point3d(0, 0, 0))}, Point3d(-5, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, -5, 0, 0, 1e-9), "a segment from (-10, 0, 0) to the centre meets the circle at (-5, 0, 0)");
  // A chord only 6.3e-6 long: the line y = 5 - 1e-12 meets the circle of radius 5 at x = +-sqrt(10e-12) = +-3.16228e-6 (two points, not one touching point).
  h = SnapToIntersections({circle, Line(Point3d(-10, 5 - 1e-12, 0), Point3d(10, 5 - 1e-12, 0))}, Point3d(3.1622776e-6, 5, 0), 1e-8);
  const auto h_neg = SnapToIntersections({circle, Line(Point3d(-10, 5 - 1e-12, 0), Point3d(10, 5 - 1e-12, 0))}, Point3d(-3.1622776e-6, 5, 0), 1e-8);
  d8test::Check(h && NearP(h->point, std::sqrt(10e-12), 5 - 1e-12, 0, 1e-9) && h_neg && NearP(h_neg->point, -std::sqrt(10e-12), 5 - 1e-12, 0, 1e-9), "a line 1e-12 inside the tangent position meets the circle at two points 6.3e-6 apart: x = +3.16e-6 and x = -3.16e-6 are both found");
  // Circles in planes tilted 1e-5 radians against each other do not meet (the second circle is about (6, 0, 0), in the plane with x axis (1,0,0), y axis (0, cos 1e-5, sin 1e-5)):
  // its points near y = +-4 are 4e-5 above and below the first circle's plane. Circles in parallel planes 1e-5 apart do not meet either.
  d8test::Check(!SnapToIntersections({circle, Arc(Point3d(6, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, std::cos(1e-5), std::sin(1e-5)), 5.0, 2 * kPi)}, Point3d(3, 4, 0), 5.0), "circles in planes tilted 1e-5 radians against each other do not meet");
  d8test::Check(!SnapToIntersections({circle, CircleXY(Point3d(6, 0, 1e-5), 5.0)}, Point3d(3, 4, 0), 5.0) && SnapToIntersections({circle, CircleXY(Point3d(6, 0, 1e-9), 5.0)}, Point3d(3, 4, 0), 5.0), "circles in parallel planes 1e-5 apart do not meet; 1e-9 apart they do");
  // Circles touching with a rounding error: centres 10 + 1e-12 apart, radius 5 each: one point near (5, 0, 0).
  h = SnapToIntersections({circle, CircleXY(Point3d(10 + 1e-12, 0, 0), 5.0)}, Point3d(5, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-6), "circles whose centres are 10 + 1e-12 apart with radius 5 touch near (5, 0, 0)");
  // A vertical line through the plane of the circle at a point of the circle (3, 4): (3, 4, -2) to (3, 4, 2): meets at (3, 4, 0); through (3, 3): none.
  h = SnapToIntersections({circle, Line(Point3d(3, 4, -2), Point3d(3, 4, 2))}, Point3d(3, 4, 0.1), 0.5);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "a line piercing the plane of the circle on the circle meets it at (3, 4, 0)");
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(3, 3, -2), Point3d(3, 3, 2))}, Point3d(3, 3, 0), 10.0) && !SnapToIntersections({circle, Line(Point3d(3, 4, 1), Point3d(3, 4, 3))}, Point3d(3, 4, 0), 10.0), "a line piercing the plane off the circle, or not reaching the plane, gives none");
  // A line parallel to the plane of the circle but above it: none.
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(-10, 3, 1), Point3d(10, 3, 1))}, Point3d(4, 3, 0), 10.0), "a line parallel to the plane of the circle but 1 above it gives none");
  // Line and arc: quarter arc 0..90, radius 5: y = 3 meets the full circle at (4, 3) (37 degrees, on the arc) and (-4, 3) (off the arc).
  const NurbsCurve quarter = ArcXY(Point3d(0, 0, 0), 5.0, 0.0, kPi / 2);
  h = SnapToIntersections({quarter, y3}, Point3d(-4, 3, 0), 20.0);
  d8test::Check(h && NearP(h->point, 4, 3, 0, 1e-9) && Near(h->distance, 8.0, 1e-9), "the line y = 3 meets the quarter arc only at (4, 3, 0)");
  // Circle and circle: centres (0,0) and (6,0), radius 5: (3, +-4, 0).
  const NurbsCurve c2 = CircleXY(Point3d(6, 0, 0), 5.0);
  h = SnapToIntersections({circle, c2}, Point3d(3, 4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "circles of radius 5 centred at (0, 0) and (6, 0) meet at (3, 4, 0)");
  h = SnapToIntersections({circle, c2}, Point3d(3, -4.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 3, -4, 0, 1e-9), "and at (3, -4, 0)");
  // Tangent circles: (0,0) and (10,0) radius 5 touch at (5, 0, 0). Apart or nested or concentric or identical: none.
  h = SnapToIntersections({circle, CircleXY(Point3d(10, 0, 0), 5.0)}, Point3d(5, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-6), "circles touching from outside meet at (5, 0, 0)");
  d8test::Check(!SnapToIntersections({circle, CircleXY(Point3d(11, 0, 0), 5.0)}, Point3d(5.5, 0, 0), 10.0), "circles 1 apart do not meet");
  d8test::Check(!SnapToIntersections({circle, CircleXY(Point3d(1, 0, 0), 2.0)}, Point3d(0, 0, 0), 10.0), "a circle inside another (centre distance 1 < 5 - 2) does not meet it");
  d8test::Check(!SnapToIntersections({circle, CircleXY(Point3d(0, 0, 0), 2.0)}, Point3d(0, 0, 0), 10.0) && !SnapToIntersections({circle, CircleXY(Point3d(0, 0, 0), 5.0)}, Point3d(0, 0, 0), 10.0), "concentric circles, and the same circle twice, give none");
  // Arc and circle: the quarter arc and the circle at (6, 0): (3, 4) is on the arc (53 degrees), (3, -4) is not.
  h = SnapToIntersections({quarter, c2}, Point3d(3, -4, 0), 20.0);
  d8test::Check(h && NearP(h->point, 3, 4, 0, 1e-9), "the quarter arc and the circle meet only at (3, 4, 0)");
  // Circles in different planes cross in space at (+-5, 0, 0) but are not coplanar: none. The xz circle of the same size.
  const NurbsCurve xz = Arc(Point3d(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 0, 1), 5.0, 2 * kPi);
  d8test::Check(!SnapToIntersections({circle, xz}, Point3d(5, 0, 0), 10.0), "circles in different planes give none (only circles in one plane are intersected)");
  // A circle in the xz plane centred (6, 0, 0): the circles do not meet (y = 0 and z = 0 force (+-5, 0, 0) on the first and x = 1 or 11 on the second).
  d8test::Check(!SnapToIntersections({circle, Arc(Point3d(6, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 0, 1), 5.0, 2 * kPi)}, Point3d(3, 4, 0), 20.0), "circles in perpendicular planes that do not meet give none (the circle formula of one plane is not applied to the other)");
  // The same circle raised 1 above: parallel planes: none.
  d8test::Check(!SnapToIntersections({circle, CircleXY(Point3d(6, 0, 1), 5.0)}, Point3d(3, 4, 0), 10.0), "circles in parallel planes 1 apart give none");
  // Three curves: the nearest of all the intersections wins; the earlier pair wins a tie.
  h = SnapToIntersections({d1, d2, y3}, Point3d(5, 4, 0), 3.0);
  d8test::Check(h && NearP(h->point, 5, 5, 0) && Near(h->distance, 1.0, 1e-9), "with three lines the nearest crossing (5, 5, 0), not (3, 3, 0) or (7, 3, 0), wins");
  h = SnapToIntersections({d1, d2, y3}, Point3d(3, 3.1, 0), 1.0);
  d8test::Check(h && NearP(h->point, 3, 3, 0) && h->source == 0 && h->detail == 2, "near (3, 3, 0) the crossing of the first diagonal with y = 3 is found (curves 0 and 2)");
  // A T junction with the touching line first: (5,0,0)-(5,8,0) starts on the line (0,0,0)-(10,0,0).
  h = SnapToIntersections({Line(Point3d(5, 0, 0), Point3d(5, 8, 0)), Line(Point3d(0, 0, 0), Point3d(10, 0, 0))}, Point3d(5, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9) && h->source == 0 && h->detail == 1, "a line that starts on another line meets it at its start, whichever line comes first");
  // A line through the very start of an arc that starts 1e-12 radians after the 0 degree direction: (5, 0, 0) is a rounding error before the arc's start and counts.
  h = SnapToIntersections({ArcXY(Point3d(0, 0, 0), 5.0, 1e-12, 0.5), Line(Point3d(4, -1, 0), Point3d(6, 1, 0))}, Point3d(5, 0, 0), 0.1);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "a slanted line through (5, 0, 0) meets an arc that starts 1e-12 radians after the 0 degree direction there");
  // Small circles touching with a gap of 8e-10 (radius 0.2 about the origin, radius 0.3 about (0.5 + 8e-10, 0)): one point near (0.2, 0, 0); a gap of 1e-6 gives none.
  h = SnapToIntersections({CircleXY(Point3d(0, 0, 0), 0.2), CircleXY(Point3d(0.5 + 8e-10, 0, 0), 0.3)}, Point3d(0.2, 0.01, 0), 0.1);
  d8test::Check(h && NearP(h->point, 0.2, 0, 0, 1e-8) && !SnapToIntersections({CircleXY(Point3d(0, 0, 0), 0.2), CircleXY(Point3d(0.5 + 1e-6, 0, 0), 0.3)}, Point3d(0.2, 0, 0), 0.1), "small circles with a gap of 8e-10 touch at (0.2, 0, 0); with a gap of 1e-6 they do not");
  // A line 1e-6 beyond the tangent position of a circle of radius 5 does not touch it.
  d8test::Check(!SnapToIntersections({circle, Line(Point3d(-10, 5 + 1e-6, 0), Point3d(10, 5 + 1e-6, 0))}, Point3d(0, 5, 0), 5.0), "a line 1e-6 beyond the tangent position does not touch the circle");
}

}  // namespace
