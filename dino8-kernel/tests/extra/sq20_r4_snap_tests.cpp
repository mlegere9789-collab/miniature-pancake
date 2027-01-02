// SQ20 r4 test repair, intersection snap (ux_snap.h). Every expected point is derived by hand in the comment next to the check from the equation of a line and of a circle; none is an output of the
// code under test.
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

bool NearP(Point3d p, double x, double y, double z, double tol = 1e-9) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }
NurbsCurve Line(Point3d a, Point3d b) { return NurbsCurve::FromControlPoints({a, b}, 1); }
// Centre c, radius r, start angle `start` and sweep `sweep` radians in the world xy plane (the plane x axis points at the start).
NurbsCurve ArcXY(Point3d c, double r, double start, double sweep) {
  NurbsCurve out;
  const ON_Arc arc(ON_Plane(c, ON_3dVector(std::cos(start), std::sin(start), 0), ON_3dVector(-std::sin(start), std::cos(start), 0)), r, sweep);
  arc.GetNurbForm(out.raw());
  return out;
}
const double kPi = std::acos(-1.0);

}  // namespace

// D8-RHINO-CENSUS-0392 (Int object snap), cases the earlier test leaves out. All by hand:
// (A) a line SHORTER than one unit meets a circle: circle r = 5 about the origin, the line (4.8,0,0)-(5.2,0,0) (length 0.4): x = 4.8 + 0.4 t = 5 gives t = 0.5, the point (5,0,0).
// (B) a line that pierces the plane of the circle exactly at its END: the line (5,0,-1)-(5,0,0) reaches z = 0 at t = 1, at (5,0,0), which is on the circle (|(5,0,0)| = 5): found. At its START: the line
//     (5,0,0)-(5,0,1) is at z = 0 for t = 0: the same point.
// (C) a very long line lying almost in the plane of the circle: (0,0,0)-(1000,0,1e-8) rises 1e-8 over 1000 units, which is flat to the 1e-9 per unit of length the snap tolerates; it crosses the circle
//     r = 5 about the origin where x = 5 (t = 0.005), at (5, 0, 5e-11), found as an in-plane crossing.
// (D) a circle that is not about the origin and covers only a part: the arc about (10,10) with radius 5 from 0 to 90 degrees and the line y = 13: (x - 10)^2 + 9 = 25 gives x = 14 (36.87 degrees,
//     on the arc) and x = 6 (143.13 degrees, off the arc): the line meets the arc at (14,13,0) only, not at (6,13,0).
// (E) two partial arcs: the arc about (10,10) radius 5 from 0 to 90 degrees and the arc about (16,10) radius 5 from 90 to 180 degrees: centres 6 apart, the circles meet where x = 13 (the midpoint of the
//     centres) and (y - 10)^2 = 25 - 9: (13,14) at 53.13 degrees about the first centre and 126.87 degrees about the second: on both arcs; the other point (13,6) is off both: only (13,14).
// (F) two small circles: radius 1 about (0,0) and about (1,0): x = 0.5 and y = +-sqrt(1 - 0.25) = +-0.8660254: two points (0.5,+-0.8660254,0), each reachable from a cursor next to it.
// (G) a line through the END of an arc: the quarter arc about the origin r = 5 from 0 to 90 degrees and the line x = 0 from (0,-10,0) to (0,10,0) meet the circle at (0,5) (90 degrees, the arc's end) and
//     (0,-5) (270 degrees, off): the end point (0,5,0) counts.
D8_EXTRA_TEST(Sq20R4SnapIntersectionShortLinesEndsOffsetCentresAndSmallCircles) {
  const NurbsCurve circle5 = ArcXY(Point3d(0, 0, 0), 5.0, 0.0, 2 * kPi);
  auto h = SnapToIntersections({circle5, Line(Point3d(4.8, 0, 0), Point3d(5.2, 0, 0))}, Point3d(5.05, 0.02, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "(A) a line 0.4 long meets the circle r 5 at (5, 0, 0)");
  h = SnapToIntersections({circle5, Line(Point3d(5, 0, -1), Point3d(5, 0, 0))}, Point3d(5, 0.05, 0.02), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "(B) a line piercing the plane at its end point meets the circle there");
  h = SnapToIntersections({circle5, Line(Point3d(5, 0, 0), Point3d(5, 0, 1))}, Point3d(5, 0.05, 0.02), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-9), "(B) a line piercing the plane at its start point meets the circle there");
  h = SnapToIntersections({circle5, Line(Point3d(0, 0, 0), Point3d(1000, 0, 1e-8))}, Point3d(5, 0.1, 0), 0.5);
  d8test::Check(h && NearP(h->point, 5, 0, 0, 1e-6), "(C) a very long, almost flat line crosses the circle at (5, 0, 0)");
  const NurbsCurve arc_a = ArcXY(Point3d(10, 10, 0), 5.0, 0.0, kPi / 2);
  const NurbsCurve y13 = Line(Point3d(0, 13, 0), Point3d(20, 13, 0));
  h = SnapToIntersections({arc_a, y13}, Point3d(14, 13.05, 0), 0.5);
  d8test::Check(h && NearP(h->point, 14, 13, 0, 1e-9), "(D) the line y = 13 meets the arc about (10, 10) at (14, 13, 0)");
  d8test::Check(!SnapToIntersections({arc_a, y13}, Point3d(6, 13, 0), 0.5), "(D) and not at (6, 13, 0), which is at 143 degrees, off the arc");
  const NurbsCurve arc_b = ArcXY(Point3d(16, 10, 0), 5.0, kPi / 2, kPi / 2);
  h = SnapToIntersections({arc_a, arc_b}, Point3d(13, 14.05, 0), 0.5);
  d8test::Check(h && NearP(h->point, 13, 14, 0, 1e-9), "(E) two partial arcs meet at (13, 14, 0)");
  d8test::Check(!SnapToIntersections({arc_a, arc_b}, Point3d(13, 6, 0), 0.5), "(E) the circles' other common point (13, 6, 0) is on neither arc");
  const NurbsCurve s1 = ArcXY(Point3d(0, 0, 0), 1.0, 0.0, 2 * kPi), s2 = ArcXY(Point3d(1, 0, 0), 1.0, 0.0, 2 * kPi);
  const double hh = std::sqrt(0.75);
  h = SnapToIntersections({s1, s2}, Point3d(0.5, hh + 0.02, 0), 0.1);
  d8test::Check(h && NearP(h->point, 0.5, hh, 0, 1e-9), "(F) two unit circles one apart meet at (0.5, +0.8660254, 0)");
  h = SnapToIntersections({s1, s2}, Point3d(0.5, -hh - 0.02, 0), 0.1);
  d8test::Check(h && NearP(h->point, 0.5, -hh, 0, 1e-9), "(F) and at (0.5, -0.8660254, 0)");
  h = SnapToIntersections({ArcXY(Point3d(0, 0, 0), 5.0, 0.0, kPi / 2), Line(Point3d(0, -10, 0), Point3d(0, 10, 0))}, Point3d(0, 5.05, 0), 0.5);
  d8test::Check(h && NearP(h->point, 0, 5, 0, 1e-9), "(G) a line through the end of a quarter arc meets it at the end point (0, 5, 0)");
}
