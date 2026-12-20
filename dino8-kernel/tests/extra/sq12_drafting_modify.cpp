// SQ12 drafting: fillet and chamfer of two lines (D8-AUTOCAD-MODIFY-0082, -0083), the scale, stretch and flip actions of a dynamic block
// (D8-AUTOCAD-BLOCK-0117, -0118, -0121), TORIENT (D8-AUTOCAD-EXPRESS-0071), the viewport scale report (D8-AUTOCAD-EXPRESS-0074) and the
// rotated linear dimension (D8-AUTOCAD-DIM-0049); kernel header cad2d_sq12_modify.h. Expected values are worked out by hand in the comment
// above each test from plane geometry or from the definitions of the units; none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq12_modify.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;
using c2::P2;
using c2::V3;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(P2 p, double x, double y, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
bool NearV(V3 p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
double DistToLine(P2 p, P2 a, P2 b) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  return std::fabs((p.x - a.x) * dy - (p.y - a.y) * dx) / std::hypot(dx, dy);
}

// D8-AUTOCAD-MODIFY-0082 (narrowed): fillet of two lines with a radius. The lines are cut where they cross; each keeps the part on the side
// it was picked, ending at the tangent point of the arc (extended when it was too short, trimmed when too long). With the x axis and y axis:
//  r = 1, picks (5,0) and (0,5): the tangent points are (1,0) and (0,1), the centre (1,1); the arc runs from 180 to 270 degrees (the arc
//   turns 180 - 90 = 90 degrees) with its middle at 225 degrees, toward the corner.
//  the four corners of the crossing lines (r = 1): centres (+-1,+-1); arc starts 180 (+,+), 270 (-,+), 0 (-,-), 90 (+,-), always 90 degrees.
//  angle 135 between the picked parts, r = 2: tangent distance t = r / tan(67.5 deg) = 2 (sqrt2 - 1) = 0.82842712; the centre is at height r
//   over the x axis above the tangent point: (0.82842712, 2); its distance to the other line x + y = 0 is |0.82842712 + 2| / sqrt2 = 2 (tangent).
//  angle 45, r = 1: t = 1 / tan(22.5 deg) = 1 + sqrt2 = 2.41421356, centre (2.41421356, 1), the arc turns 135 degrees.
//  r = 0: a sharp corner, both lines end at the crossing point (also extending lines that did not reach it).
//  refused: radius < 0, parallel lines, a pick on the crossing point, a radius so large that no line is left (the kept part is 10 long: r = 10
//   refused, r = 9.99 accepted).
D8_EXTRA_TEST(Sq12DraftingFilletTwoLines) {
  const P2 o{0, 0}, xe{10, 0}, ye{0, 10};
  s12::CornerResult f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {5, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.corner, 0, 0) && NearP(f.a_end, 1, 0) && NearP(f.b_end, 0, 1) && NearP(f.centre, 1, 1) && Near(f.arc_start_deg, 180) && Near(f.arc_sweep_deg, 90) && Near(f.radius, 1) && NearP(f.a_far, 10, 0) && NearP(f.b_far, 0, 10),
                "r 1 at the corner of the axes with the picks on the positive sides: tangent points (1,0), (0,1), centre (1,1), arc 180 + 90 degrees");
  f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {-5, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.a_end, -1, 0) && NearP(f.b_end, 0, 1) && NearP(f.centre, -1, 1) && Near(f.arc_start_deg, 270) && Near(f.arc_sweep_deg, 90) && NearP(f.a_far, -10, 0), "picks (-5,0), (0,5): centre (-1,1), arc from 270 degrees");
  f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {-5, 0}, {0, -5});
  d8test::Check(f.ok && NearP(f.a_end, -1, 0) && NearP(f.b_end, 0, -1) && NearP(f.centre, -1, -1) && Near(f.arc_start_deg, 0) && Near(f.arc_sweep_deg, 90) && NearP(f.b_far, 0, -10), "picks (-5,0), (0,-5): centre (-1,-1), arc from 0 degrees");
  f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {5, 0}, {0, -5});
  d8test::Check(f.ok && NearP(f.a_end, 1, 0) && NearP(f.b_end, 0, -1) && NearP(f.centre, 1, -1) && Near(f.arc_start_deg, 90) && Near(f.arc_sweep_deg, 90), "picks (5,0), (0,-5): centre (1,-1), arc from 90 degrees");
  // picks off the lines choose the side by their position along the line; the order of the end points does not matter
  f = s12::FilletLines(xe, {-10, 0}, ye, {0, -10}, 1.0, {5, -3}, {2, 5});
  d8test::Check(f.ok && NearP(f.a_end, 1, 0) && NearP(f.b_end, 0, 1) && NearP(f.centre, 1, 1) && NearP(f.a_far, 10, 0), "picks next to the lines and lines given from the other end: the same corner");
  // extending and trimming
  f = s12::FilletLines({3, 0}, xe, {0, 3}, ye, 1.0, {5, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.a_end, 1, 0) && NearP(f.b_end, 0, 1) && NearP(f.a_far, 10, 0), "lines that stop short of the crossing are extended to the tangent points");
  f = s12::FilletLines({3, 0}, xe, {0, 3}, ye, 0.0, {5, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.a_end, 0, 0) && NearP(f.b_end, 0, 0) && NearP(f.centre, 0, 0) && Near(f.arc_sweep_deg, 0) && NearP(f.a_far, 10, 0), "radius 0: both lines are taken to the crossing point, no arc");
  // other angles
  const P2 d135{-10, 10};
  f = s12::FilletLines(o, xe, o, d135, 2.0, {5, 0}, {-5, 5});
  d8test::Check(f.ok && NearP(f.a_end, 0.82842712475, 0, 1e-8) && NearP(f.centre, 0.82842712475, 2.0, 1e-8) && Near(f.arc_sweep_deg, 45, 1e-9), "135 degrees between the parts, r 2: tangent point (0.8284,0), centre (0.8284,2), the arc turns 45 degrees");
  d8test::Check(f.ok && Near(DistToLine(f.centre, o, xe), 2.0, 1e-9) && Near(DistToLine(f.centre, o, d135), 2.0, 1e-9) && Near(DistToLine(f.b_end, o, d135), 0, 1e-9) && Near(std::hypot(f.b_end.x - f.centre.x, f.b_end.y - f.centre.y), 2.0, 1e-9),
                "the centre is 2 from both lines and the second tangent point is on its line and on the circle");
  const P2 d45{10, 10};
  f = s12::FilletLines(o, xe, o, d45, 1.0, {5, 0}, {5, 5});
  d8test::Check(f.ok && NearP(f.a_end, 2.41421356237, 0, 1e-8) && NearP(f.centre, 2.41421356237, 1.0, 1e-8) && Near(f.arc_sweep_deg, 135, 1e-9), "45 degrees between the parts, r 1: centre (2.4142,1), the arc turns 135 degrees");
  // away from the origin: the horizontal line y = -3 and the vertical line x = 7 cross at (7,-3); r 1 with the picks to the right and above: tangent
  // points (8,-3) and (7,-2), centre (8,-2); r 0 puts both ends at (7,-3).
  f = s12::FilletLines({-10, -3}, {20, -3}, {7, -10}, {7, 20}, 1.0, {15, -3}, {7, 5});
  d8test::Check(f.ok && NearP(f.corner, 7, -3) && NearP(f.a_end, 8, -3) && NearP(f.b_end, 7, -2) && NearP(f.centre, 8, -2) && NearP(f.a_far, 20, -3) && NearP(f.b_far, 7, 20) && Near(f.arc_start_deg, 180) && Near(f.arc_sweep_deg, 90), "lines crossing at (7,-3): corner, tangent points and centre are shifted with it");
  f = s12::FilletLines({-10, -3}, {20, -3}, {7, -10}, {7, 20}, 0.0, {15, -3}, {7, 5});
  d8test::Check(f.ok && NearP(f.corner, 7, -3) && NearP(f.a_end, 7, -3) && NearP(f.b_end, 7, -3) && NearP(f.centre, 7, -3), "radius 0 at (7,-3): both ends and the centre are at the crossing point");
  // oblique: y = x and y = 4 cross at (4,4); the picked parts point along (1,1)/sqrt2 and (1,0): 45 degrees; r 1: t = 2.41421356; the first tangent point is
  // (4,4) + t (0.70710678, 0.70710678) = (5.70710678, 5.70710678), the second (6.41421356, 4); the centre is 1 above the line y = 4 over the second tangent point.
  f = s12::FilletLines(o, {10, 10}, {0, 4}, {10, 4}, 1.0, {8, 8}, {8, 4});
  d8test::Check(f.ok && NearP(f.corner, 4, 4) && NearP(f.a_end, 5.70710678119, 5.70710678119, 1e-8) && NearP(f.b_end, 6.41421356237, 4, 1e-8) && NearP(f.centre, 6.41421356237, 5, 1e-8) && Near(DistToLine(f.centre, o, {10, 10}), 1.0, 1e-9) && Near(f.arc_sweep_deg, 135, 1e-9),
                "oblique lines crossing at (4,4): tangent points and centre; the centre is 1 from both lines");
  // the arc start angle of an exactly turned scene: the picks (-5,0), (0,-5) of the axes (arc from 0 degrees, centre (-1,-1)) turned by 0.5 degrees about the origin:
  // the lines run along 0.5 and 90.5 degrees, the arc starts at 0.5 degrees and the centre is R(0.5 deg) (-1,-1) = (-0.99999..., ...)
  {
    const double ph = 0.5 * c2::kPi / 180.0, cs = std::cos(ph), sn = std::sin(ph);
    auto rot = [&](double x, double y) { return P2{cs * x - sn * y, sn * x + cs * y}; };
    f = s12::FilletLines(rot(-10, 0), rot(10, 0), rot(0, -10), rot(0, 10), 1.0, rot(-5, 0), rot(0, -5));
    const P2 ec = rot(-1, -1), ea = rot(-1, 0), eb = rot(0, -1);
    d8test::Check(f.ok && NearP(f.centre, ec.x, ec.y) && NearP(f.a_end, ea.x, ea.y) && NearP(f.b_end, eb.x, eb.y) && Near(f.arc_start_deg, 0.5, 1e-9) && Near(f.arc_sweep_deg, 90, 1e-9), "the same corner turned by 0.5 degrees: the arc starts at 0.5 degrees");
  }
  // two slanted lines crossing at a right angle at (3,3): y = x and x + y = 6; the parts point along (1,1)/sqrt2 and (1,-1)/sqrt2; r 1: the tangent points are
  // 1 from the crossing, (3.70710678, 3.70710678) and (3.70710678, 2.29289322), the centre (4.41421356, 3) is 1 from both lines
  f = s12::FilletLines(o, {10, 10}, {0, 6}, {6, 0}, 1.0, {8, 8}, {4, 2});
  d8test::Check(f.ok && NearP(f.corner, 3, 3) && NearP(f.a_end, 3.70710678119, 3.70710678119, 1e-8) && NearP(f.b_end, 3.70710678119 + 0.0, 2.29289321881, 1e-8) && NearP(f.centre, 4.41421356237, 3, 1e-8) && Near(DistToLine(f.centre, o, {10, 10}), 1.0, 1e-9) && Near(DistToLine(f.centre, {0, 6}, {6, 0}), 1.0, 1e-9) && Near(f.arc_sweep_deg, 90, 1e-9),
                "two slanted lines crossing at (3,3): tangent points and centre");
  // unit-length lines: the corner (0,0), r 0.5 on (0,0)-(1,0) and (0,0)-(0,1): tangent points (0.5,0), (0,0.5), centre (0.5,0.5)
  f = s12::FilletLines(o, {1, 0}, o, {0, 1}, 0.5, {0.5, 0}, {0, 0.5});
  d8test::Check(f.ok && NearP(f.a_end, 0.5, 0) && NearP(f.b_end, 0, 0.5) && NearP(f.centre, 0.5, 0.5) && NearP(f.a_far, 1, 0), "unit-length lines, r 0.5: tangent points (0.5,0) and (0,0.5), centre (0.5,0.5)");
  d8test::Check(!s12::FilletLines(o, {1, 0}, o, {0, 1}, 1.0, {0.5, 0}, {0, 0.5}).ok && s12::FilletLines(o, {1, 0}, o, {0, 1}, 0.999, {0.5, 0}, {0, 0.5}).ok, "on unit lines r 1 leaves nothing, 0.999 fits");
  // refusals
  d8test::Check(!s12::FilletLines(o, xe, {0, 1}, {10, 1}, 1.0, {5, 0}, {5, 1}).ok, "parallel lines are refused");
  d8test::Check(!s12::FilletLines({1, 1}, {1, 1}, o, ye, 1.0, {1, 1}, {0, 5}).ok && !s12::FilletLines(o, xe, {1, 1}, {1, 1}, 1.0, {5, 0}, {1, 1}).ok, "a line of no length is refused");
  d8test::Check(!s12::FilletLines(o, xe, o, {10, 1e-9}, 1.0, {5, 0}, {5, 5e-10}).ok && !s12::FilletLines(o, xe, o, {10, 1e-9}, 1.0, {5, 0}, {-5, -5e-10}).ok, "lines that are parallel within 1e-9 radian are refused, with the picks on the same or on opposite sides");
  d8test::Check(!s12::FilletLines({-10, 0}, xe, {0, -10}, ye, -1.0, {5, 0}, {0, 5}).ok && !s12::FilletLines({-10, 0}, xe, {0, -10}, ye, std::nan(""), {5, 0}, {0, 5}).ok, "a negative or invalid radius is refused");
  d8test::Check(!s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {0, 0}, {0, 5}).ok && !s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {5, 0}, {0, 0}).ok, "a pick on the crossing point does not say which part to keep");
  d8test::Check(!s12::FilletLines(o, xe, o, ye, 10.0, {5, 0}, {0, 5}).ok && s12::FilletLines(o, xe, o, ye, 9.99, {5, 0}, {0, 5}).ok, "r 10 leaves no line (refused); r 9.99 is fine");
  d8test::Check(s12::FilletLines(o, xe, o, ye, 6.0, {5, 0}, {0, 5}).ok && !s12::FilletLines(o, {5, 0}, o, ye, 6.0, {2, 0}, {0, 5}).ok && !s12::FilletLines(o, {5, 0}, o, ye, 5.0, {2, 0}, {0, 5}).ok && s12::FilletLines(o, {5, 0}, o, ye, 4.99, {2, 0}, {0, 5}).ok,
                "a radius that does not fit on the shorter line (5 long) is refused, 4.99 fits; the longer line alone does not matter");
  d8test::Check(!s12::FilletLines(o, xe, o, {0, 5}, 6.0, {5, 0}, {0, 2}).ok && !s12::FilletLines(o, xe, o, {0, 5}, 5.0, {5, 0}, {0, 2}).ok && s12::FilletLines(o, xe, o, {0, 5}, 4.99, {5, 0}, {0, 2}).ok, "the same when the second line is the short one");
  // near-parallel lines that run through the crossing point on both sides (the x axis and a line turned by 1e-10 radian about the origin): the two
  // picked parts point the same way (angle 1e-10 between them) or the opposite way (pi - 1e-10): both are refused; the same lines with the second
  // pick turned to a proper angle are fine.
  {
    const P2 nl0{-10, -1e-9}, nl1{10, 1e-9};
    d8test::Check(!s12::FilletLines({-10, 0}, xe, nl0, nl1, 1.0, {5, 0}, {5, 5e-10}).ok && !s12::FilletLines({-10, 0}, xe, nl0, nl1, 1.0, {5, 0}, {-5, -5e-10}).ok && !s12::FilletLines({-10, 0}, xe, nl0, nl1, 1.0, {-5, 0}, {5, 5e-10}).ok,
                  "long lines 1e-10 radian apart: picked parts pointing the same way or the opposite way are refused");
    d8test::Check(s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {5, 0}, {0, 5}).ok, "control: the same call shape with a proper angle is accepted");
  }
  // a pick 5e-10 from the crossing point along its line is not 'on the crossing point': it still says which side (positive or negative) is kept
  f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {5e-10, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.a_end, 1, 0) && NearP(f.b_end, 0, 1) && NearP(f.centre, 1, 1) && NearP(f.a_far, 10, 0), "a pick 5e-10 on the positive side of the crossing keeps the positive part");
  f = s12::FilletLines({-10, 0}, xe, {0, -10}, ye, 1.0, {-5e-10, 0}, {0, 5});
  d8test::Check(f.ok && NearP(f.a_end, -1, 0) && NearP(f.centre, -1, 1) && NearP(f.a_far, -10, 0), "a pick 5e-10 on the negative side keeps the negative part");
  // the arc start of the corner with the picks on the negative sides, turned by -5e-7 degrees about the origin: the start is 0 - 5e-7 = 359.9999995 degrees
  // (not wrapped to 0: it is 5e-7 degrees below 360, far more than the 1e-9 degree tolerance)
  {
    const double ph = -5e-7 * c2::kPi / 180.0, cs = std::cos(ph), sn = std::sin(ph);
    auto rot = [&](double x, double y) { return P2{cs * x - sn * y, sn * x + cs * y}; };
    f = s12::FilletLines(rot(-10, 0), rot(10, 0), rot(0, -10), rot(0, 10), 1.0, rot(-5, 0), rot(0, -5));
    d8test::Check(f.ok && Near(f.arc_start_deg, 359.9999995, 1e-9) && Near(f.arc_sweep_deg, 90, 1e-9), "the arc start 5e-7 degrees below 360 is kept, not wrapped to 0");
  }
}

// D8-AUTOCAD-MODIFY-0083 (narrowed): chamfer of two lines by two distances or by a distance and an angle. Distances are measured from the
// crossing point along the kept parts; the first goes with the first line. The angle method gives the first distance d1 and the angle
// alpha that the chamfer line makes with the first line; the triangle crossing point - first end - second end has the angle theta (between
// the picked parts) at the crossing point, alpha at the first end and 180 - theta - alpha at the second end, so by the sine rule
// d2 = d1 sin(alpha) / sin(theta + alpha).
//  axes, d1 2, d2 3, picks (5,0),(0,5): ends (2,0) and (0,3), the chamfer line is sqrt(13) = 3.60555 long; d1 3, d2 2 swaps them.
//  theta 90, d1 1, alpha 45: d2 = sin45 / sin135 = 1; alpha 30: 0.5 / sin120 = 0.57735027 (= tan 30); alpha 60: tan 60 = 1.7320508.
//  By coordinates, theta 45 (second line y = x), d1 2, alpha 60: the chamfer line leaves (2,0) in direction (-cos60, sin60) = (-0.5, 0.866)
//   and meets y = x where 2 - 0.5 s = 0.866 s, s = 1.4641016: at (1.2679492, 1.2679492), which is 1.2679492 sqrt2 = 1.7931509 from the crossing point.
//  refused: a negative distance, d1 larger than the kept part, parallel lines, alpha 0 or 180, theta + alpha >= 180 (90 + 90, 90 + 100).
D8_EXTRA_TEST(Sq12DraftingChamferTwoLines) {
  const P2 o{0, 0}, xe{10, 0}, ye{0, 10};
  s12::CornerResult c = s12::ChamferLinesDistances({-10, 0}, xe, {0, -10}, ye, 2, 3, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 2, 0) && NearP(c.b_end, 0, 3) && Near(c.chamfer_len, std::sqrt(13.0)) && Near(c.chamfer_a, 2) && Near(c.chamfer_b, 3) && NearP(c.a_far, 10, 0) && NearP(c.b_far, 0, 10) && NearP(c.corner, 0, 0),
                "two distances 2 and 3: ends (2,0) and (0,3), chamfer line sqrt 13");
  c = s12::ChamferLinesDistances({-10, 0}, xe, {0, -10}, ye, 3, 2, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 3, 0) && NearP(c.b_end, 0, 2), "the first distance goes with the first line");
  c = s12::ChamferLinesDistances({-10, 0}, xe, {0, -10}, ye, 2, 3, {-5, 0}, {0, -5});
  d8test::Check(c.ok && NearP(c.a_end, -2, 0) && NearP(c.b_end, 0, -3) && NearP(c.a_far, -10, 0) && NearP(c.b_far, 0, -10), "picks on the negative sides: ends (-2,0) and (0,-3)");
  c = s12::ChamferLinesDistances({4, 0}, xe, {0, 4}, ye, 2, 3, {8, 0}, {0, 8});
  d8test::Check(c.ok && NearP(c.a_end, 2, 0) && NearP(c.b_end, 0, 3), "short lines are extended to the chamfer ends");
  c = s12::ChamferLinesDistances(o, xe, o, ye, 0, 0, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 0, 0) && NearP(c.b_end, 0, 0) && Near(c.chamfer_len, 0), "distances 0 give a sharp corner");
  c = s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 45, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 1, 0) && NearP(c.b_end, 0, 1) && Near(c.chamfer_b, 1) && Near(c.chamfer_len, std::sqrt(2.0)), "distance 1 and angle 45 on a right angle: second distance 1");
  c = s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 30, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.b_end, 0, 0.57735026919), "angle 30: second distance tan 30 = 0.57735");
  c = s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 60, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.b_end, 0, 1.73205080757), "angle 60: second distance tan 60 = 1.73205");
  c = s12::ChamferLinesDistanceAngle(o, xe, o, {10, 10}, 2, 60, {5, 0}, {5, 5});
  d8test::Check(c.ok && NearP(c.a_end, 2, 0) && NearP(c.b_end, 1.2679491924, 1.2679491924, 1e-8) && Near(c.chamfer_b, 1.7931509, 1e-6), "theta 45, distance 2, angle 60: second end (1.2679,1.2679), 1.7932 from the crossing point");
  // the chamfer line really leaves the first end at the given angle to the first line
  {
    const P2 a = c.a_end, b = c.b_end;
    const double ang = std::atan2(b.y - a.y, b.x - a.x);  // direction a -> b; direction a -> corner is 180 degrees
    d8test::Check(Near(std::fabs(ang) * 180.0 / c2::kPi, 120.0, 1e-6), "the chamfer line leaves the first end at 60 degrees to the line back to the crossing point");
  }
  // away from the origin: y = -3 and x = 7 cross at (7,-3); distances 2 and 3 with the picks to the right and above: ends (9,-3) and (7,0)
  c = s12::ChamferLinesDistances({-10, -3}, {20, -3}, {7, -10}, {7, 20}, 2, 3, {15, -3}, {7, 5});
  d8test::Check(c.ok && NearP(c.corner, 7, -3) && NearP(c.a_end, 9, -3) && NearP(c.b_end, 7, 0) && NearP(c.a_far, 20, -3) && NearP(c.b_far, 7, 20) && Near(c.chamfer_len, std::sqrt(13.0)), "lines crossing at (7,-3): corner and chamfer ends are shifted with it");
  // oblique: y = x and y = 4 cross at (4,4), the parts point along (1,1)/sqrt2 and (1,0): distances 2 and 3 give (4 + 1.41421356, 4 + 1.41421356) and (7,4)
  c = s12::ChamferLinesDistances(o, {10, 10}, {0, 4}, {10, 4}, 2, 3, {8, 8}, {8, 4});
  d8test::Check(c.ok && NearP(c.corner, 4, 4) && NearP(c.a_end, 5.41421356237, 5.41421356237, 1e-8) && NearP(c.b_end, 7, 4) && Near(c.chamfer_len, std::hypot(5.41421356237 - 7, 5.41421356237 - 4), 1e-8) && NearP(c.a_far, 10, 10) && NearP(c.b_far, 10, 4),
                "oblique lines crossing at (4,4): the chamfer ends lie 2 and 3 from the crossing along the parts");
  // two slanted lines: y = x and x + y = 6 cross at (3,3) at a right angle; the parts point along (1,1)/sqrt2 and (1,-1)/sqrt2 (the pick (4,2) is on the second);
  // distances 1 and 2 give (3 + 0.70710678, 3 + 0.70710678) and (3 + 1.41421356, 3 - 1.41421356)
  c = s12::ChamferLinesDistances(o, {10, 10}, {0, 6}, {6, 0}, 1, 2, {8, 8}, {4, 2});
  d8test::Check(c.ok && NearP(c.corner, 3, 3) && NearP(c.a_end, 3.70710678119, 3.70710678119, 1e-8) && NearP(c.b_end, 4.41421356237, 1.58578643763, 1e-8) && NearP(c.b_far, 6, 0), "two slanted lines crossing at (3,3)");
  c = s12::ChamferLinesDistanceAngle(o, {10, 10}, {0, 6}, {6, 0}, 1, 45, {8, 8}, {4, 2});
  d8test::Check(c.ok && NearP(c.b_end, 3.70710678119 + 0.0, 3 - 0.70710678119, 1e-8) && Near(c.chamfer_b, 1.0, 1e-9), "slanted right angle, distance 1 and angle 45: second distance 1, second end (3.7071,2.2929)");
  c = s12::ChamferLinesDistances(o, {1, 0}, o, {0, 1}, 0.5, 0.5, {0.5, 0}, {0, 0.5});
  d8test::Check(c.ok && NearP(c.a_end, 0.5, 0) && NearP(c.b_end, 0, 0.5) && NearP(c.a_far, 1, 0) && Near(c.chamfer_len, std::sqrt(0.5), 1e-12), "unit-length lines, distances 0.5");
  d8test::Check(!s12::ChamferLinesDistances({1, 1}, {1, 1}, o, ye, 1, 1, {1, 1}, {0, 5}).ok && !s12::ChamferLinesDistances(o, xe, {1, 1}, {1, 1}, 1, 1, {5, 0}, {1, 1}).ok, "a line of no length is refused");
  d8test::Check(!s12::ChamferLinesDistances(o, xe, o, {10, 1e-9}, 1, 1, {5, 0}, {5, 5e-10}).ok && !s12::ChamferLinesDistances(o, xe, o, {10, 1e-9}, 1, 1, {5, 0}, {-5, -5e-10}).ok, "lines parallel within 1e-9 radian are refused");
  d8test::Check(!s12::ChamferLinesDistances(o, xe, o, ye, 1, 1, {0, 0}, {0, 5}).ok && !s12::ChamferLinesDistances(o, xe, o, ye, 1, 1, {5, 0}, {0, 0}).ok, "a pick on the crossing point is refused");
  d8test::Check(!s12::ChamferLinesDistances(o, {5, 0}, o, ye, 6, 1, {2, 0}, {0, 5}).ok && !s12::ChamferLinesDistances(o, xe, o, {0, 5}, 1, 6, {5, 0}, {0, 2}).ok && !s12::ChamferLinesDistances(o, {5, 0}, o, ye, 5, 1, {2, 0}, {0, 5}).ok && s12::ChamferLinesDistances(o, {5, 0}, o, ye, 4.99, 1, {2, 0}, {0, 5}).ok,
                "a distance longer than the first or the second kept part is refused (also exactly as long)");
  // the Method setting: CHAMMODE 0 takes CHAMFERA and CHAMFERB, 1 takes CHAMFERC and the angle CHAMFERD
  {
    c2::sv::Store st(false);
    st.SetText("CHAMFERA", "2");
    st.SetText("CHAMFERB", "3");
    st.SetText("CHAMFERC", "1");
    st.SetText("CHAMFERD", "30");
    c = s12::ChamferLinesWithSettings(st, o, xe, o, ye, {5, 0}, {0, 5});
    d8test::Check(st.Num("CHAMMODE") == 0 && c.ok && NearP(c.a_end, 2, 0) && NearP(c.b_end, 0, 3), "Method distance (CHAMMODE 0): CHAMFERA 2 and CHAMFERB 3");
    st.SetText("CHAMMODE", "1");
    c = s12::ChamferLinesWithSettings(st, o, xe, o, ye, {5, 0}, {0, 5});
    d8test::Check(c.ok && NearP(c.a_end, 1, 0) && NearP(c.b_end, 0, 0.57735026919), "Method angle (CHAMMODE 1): CHAMFERC 1 and CHAMFERD 30 give the second end (0, 0.57735)");
    st.SetText("CHAMFERD", "95");
    d8test::Check(!s12::ChamferLinesWithSettings(st, o, xe, o, ye, {5, 0}, {0, 5}).ok, "an angle of 95 degrees on a right angle has no chamfer");
  }
  // refusals
  d8test::Check(!s12::ChamferLinesDistances(o, xe, o, ye, -1, 1, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistances(o, xe, o, ye, 1, -1, {5, 0}, {0, 5}).ok, "a negative distance is refused");
  d8test::Check(!s12::ChamferLinesDistances(o, xe, o, ye, 10, 1, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistances(o, xe, o, ye, 1, 10, {5, 0}, {0, 5}).ok && s12::ChamferLinesDistances(o, xe, o, ye, 9.99, 9.99, {5, 0}, {0, 5}).ok,
                "a distance as long as the kept part is refused, a little shorter is fine");
  d8test::Check(!s12::ChamferLinesDistances(o, xe, {0, 1}, {10, 1}, 1, 1, {5, 0}, {5, 1}).ok, "parallel lines are refused");
  d8test::Check(!s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 0, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 180, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 90, {5, 0}, {0, 5}).ok &&
                    !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 100, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 300, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 360, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, -30, {5, 0}, {0, 5}).ok && !s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 89, {5, 0}, {0, 5}).ok && s12::ChamferLinesDistanceAngle(o, xe, o, ye, 1, 80, {5, 0}, {0, 5}).ok,
                "angle 0, 180, 90, 100, 300, 360 and -30 on a right angle are refused (the chamfer line does not meet the second line or is not a chamfer); 89 gives d2 = tan 89 = 57.3, longer than the 10 long line; 80 gives 5.67 and is fine");
  // near-parallel long lines (1e-10 radian apart): the picked parts pointing the same way or the opposite way are refused
  {
    const P2 nl0{-10, -1e-9}, nl1{10, 1e-9};
    d8test::Check(!s12::ChamferLinesDistances({-10, 0}, xe, nl0, nl1, 1, 1, {5, 0}, {5, 5e-10}).ok && !s12::ChamferLinesDistances({-10, 0}, xe, nl0, nl1, 1, 1, {5, 0}, {-5, -5e-10}).ok && !s12::ChamferLinesDistances({-10, 0}, xe, nl0, nl1, 1, 1, {-5, 0}, {5, 5e-10}).ok,
                  "long lines 1e-10 radian apart: picked parts pointing the same way or the opposite way are refused");
  }
  // a pick 5e-10 from the crossing point along its line still says which side is kept
  c = s12::ChamferLinesDistances({-10, 0}, xe, {0, -10}, ye, 2, 3, {5e-10, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 2, 0) && NearP(c.b_end, 0, 3), "a pick 5e-10 on the positive side keeps the positive part");
  c = s12::ChamferLinesDistances({-10, 0}, xe, {0, -10}, ye, 2, 3, {-5e-10, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, -2, 0) && NearP(c.b_end, 0, 3), "a pick 5e-10 on the negative side keeps the negative part");
  // an angle that leaves the chamfer line almost parallel to the second line is still a chamfer: theta 90, alpha = 90 degrees - 5e-7 radian:
  // d2 = d1 sin(alpha) / sin(theta + alpha) = cos(5e-7) / sin(5e-7) = 1 / tan(5e-7), 2e6 to 1e-6 relative (the second line is 1e7 long)
  c = s12::ChamferLinesDistanceAngle(o, xe, o, {0, 1e7}, 1, 90.0 - 5e-7 * 180.0 / c2::kPi, {5, 0}, {0, 5});
  d8test::Check(c.ok && NearP(c.a_end, 1, 0) && Near(c.b_end.x, 0) && Near(c.b_end.y / 2e6, 1.0, 1e-8), "a nearly parallel chamfer line (angle 5e-7 radian short of the second line) is accepted: second distance 1 / tan(5e-7) = 2e6");
}

// D8-AUTOCAD-BLOCK-0117 (narrowed): the scale action of a dynamic block with a linear or polar parameter (the offset of every point from the
// base point is multiplied by new/old along the parameter direction and kept across it) or an XY parameter (X offsets by new_x/old_x, Y
// offsets by new_y/old_y); Z is kept; values that are not positive are refused.
//  points (2,0,0), (2,1,5), (0,1,0), base (1,0,0), direction 0 degrees, 1 -> 3: x offsets +1, +1, -1 become 3, 3, -3: x = 4, 4, -2; y and z stay.
//  direction 90 degrees, base (0,0,0), factor 3: (2,1) -> (2,3).
//  polar 45 degrees, factor 2: (1,0) = along 0.7071 x (0.7071,0.7071) + across (0.5,-0.5); the along part doubles: (1,1) + (0.5,-0.5) = (1.5,0.5).
//  factor 1 changes nothing; factor 0.5 halves the along part.
//  XY: base (1,1), p = (3,5,2), old (2,4), new (4,2): x = 1 + 2 x 2 = 5, y = 1 + 4 x 0.5 = 3, z 2.
D8_EXTRA_TEST(Sq12DraftingBlockScaleAction) {
  std::vector<V3> p = {{2, 0, 0}, {2, 1, 5}, {0, 1, 0}};
  d8test::Check(s12::ScaleActionAlong(p, {1, 0, 0}, 0, 1, 3) && NearV(p[0], 4, 0, 0) && NearV(p[1], 4, 1, 5) && NearV(p[2], -2, 1, 0), "linear 0 degrees, 1 to 3 about (1,0): x offsets tripled, y and z kept");
  p = {{2, 1, 0}};
  d8test::Check(s12::ScaleActionAlong(p, {0, 0, 0}, 90, 2, 6) && NearV(p[0], 2, 3, 0), "linear 90 degrees, factor 3: (2,1) becomes (2,3)");
  p = {{1, 0, 0}};
  d8test::Check(s12::ScaleActionAlong(p, {0, 0, 0}, 45, 5, 10) && NearV(p[0], 1.5, 0.5, 0), "polar 45 degrees, factor 2: (1,0) becomes (1.5,0.5)");
  p = {{4, 2, 7}};
  d8test::Check(s12::ScaleActionAlong(p, {2, 0, 0}, 0, 4, 2) && NearV(p[0], 3, 2, 7), "factor 0.5 halves the x offset 2 to 1: (3,2,7)");
  p = {{4, 2, 7}};
  d8test::Check(s12::ScaleActionAlong(p, {2, 0, 0}, 0, 3, 3) && NearV(p[0], 4, 2, 7), "factor 1 changes nothing");
  p = {{3, 5, 2}};
  d8test::Check(s12::ScaleActionAlong(p, {1, 2, 9}, 90, 1, 2) && NearV(p[0], 3, 8, 2), "base (1,2,9), direction 90 degrees, factor 2: the y offset 3 becomes 6, (3,8,2), z unchanged");
  p = {{4, 2, 7}};
  d8test::Check(s12::ScaleActionAlong(p, {2, 0, 0}, 0, 2, 0.5) && NearV(p[0], 2.5, 2, 7) && s12::ScaleActionAlong(p, {2, 0, 0}, 0, 0.5, 2) && NearV(p[0], 4, 2, 7), "values below 1 are valid: 2 -> 0.5 (factor 0.25) and 0.5 -> 2 (factor 4)");
  p = {{3, 5, 2}};
  d8test::Check(s12::ScaleActionXY(p, {1, 3, 0}, 0.5, 0.25, 1, 0.5) && NearV(p[0], 5, 3 + 2 * 2, 2), "XY with values below 1 and base y 3: x = 1 + 2 x 2 = 5, y = 3 + 2 x 2 = 7");
  p = {{3, 5, 2}};
  d8test::Check(s12::ScaleActionXY(p, {1, 1, 0}, 2, 4, 4, 2) && NearV(p[0], 5, 3, 2), "XY: (3,5,2) about (1,1) with 2,4 -> 4,2 becomes (5,3,2)");
  p = {{3, 5, 2}};
  d8test::Check(s12::ScaleActionXY(p, {1, 1, 0}, 2, 4, 2, 4) && NearV(p[0], 3, 5, 2), "XY with no change keeps the point");
  p = {{3, 5, 2}};
  d8test::Check(!s12::ScaleActionAlong(p, {0, 0, 0}, 0, 0, 3) && !s12::ScaleActionAlong(p, {0, 0, 0}, 0, 1, 0) && !s12::ScaleActionAlong(p, {0, 0, 0}, 0, -1, 3) && !s12::ScaleActionAlong(p, {0, 0, 0}, 0, 1, -3) && NearV(p[0], 3, 5, 2), "an old or new value of 0 or below is refused and the point stays");
  d8test::Check(!s12::ScaleActionXY(p, {0, 0, 0}, 0, 1, 1, 1) && !s12::ScaleActionXY(p, {0, 0, 0}, 1, 0, 1, 1) && !s12::ScaleActionXY(p, {0, 0, 0}, 1, 1, 0, 1) && !s12::ScaleActionXY(p, {0, 0, 0}, 1, 1, 1, -1) && NearV(p[0], 3, 5, 2), "XY: any value of 0 or below is refused");
  std::vector<V3> none;
  d8test::Check(s12::ScaleActionAlong(none, {0, 0, 0}, 0, 1, 2) && none.empty(), "an empty selection set is fine");
}

// D8-AUTOCAD-BLOCK-0118 (narrowed): the stretch action. The displacement comes from the parameter: a point parameter moved from p_old to p_new
// gives p_new - p_old in any direction (Z too); a linear or polar parameter changed from old to new gives (new - old) along its direction;
// an XY parameter gives the X and Y change only. Every point of the selected objects inside the stretch frame (the frame edge included) moves
// by it, so an object wholly inside moves and one crossing the frame stretches; objects not in the selection set stay.
//  frame x 3..8, y -1..7. O1 (0,0)-(4,0): only (4,0) is inside; O2 (5,5) is inside but not selected (it sits between
//  the selected ones); O3 (5,5)-(6,6) is inside.
//  point parameter (3,3,0) -> (4,5,1): d = (1,2,1): O1 = (0,0,0), (5,2,1); O2 stays; O3 = (6,7,1), (7,8,1).
//  linear 30 degrees 5 -> 7: d = 2 (cos30, sin30) = (1.7320508, 1, 0).  XY (1,1,9) -> (4,0,12): d = (3,-1,0).
//  edges: (3,y) and (8,y) and (x,-1) and (x,7) move; (2.999,y) and (8.001,y) stay.
D8_EXTRA_TEST(Sq12DraftingBlockStretchAction) {
  const s12::StretchFrame fr{3, -1, 8, 7};
  auto make = []() {
    std::vector<s12::StretchObject> v(3);
    v[0].pts = {{0, 0, 0}, {4, 0, 0}};
    v[1].pts = {{5, 5, 0}};
    v[1].selected = false;
    v[2].pts = {{5, 5, 0}, {6, 6, 0}};
    return v;
  };
  std::vector<s12::StretchObject> o = make();
  const V3 dp = s12::StretchDisplacementPoint({3, 3, 0}, {4, 5, 1});
  d8test::Check(NearV(dp, 1, 2, 1), "a point parameter gives the vector between its positions, Z included");
  s12::StretchAction(o, fr, dp);
  d8test::Check(NearV(o[0].pts[0], 0, 0, 0) && NearV(o[0].pts[1], 5, 2, 1) && NearV(o[2].pts[0], 6, 7, 1) && NearV(o[2].pts[1], 7, 8, 1) && NearV(o[1].pts[0], 5, 5, 0),
                "the crossing object stretches (one end moves), the object inside moves, the unselected one stays");
  const V3 da = s12::StretchDisplacementAlong(30, 5, 7);
  d8test::Check(NearV(da, 1.73205080757, 1.0, 0, 1e-9) && NearV(s12::StretchDisplacementAlong(0, 5, 3), -2, 0, 0) && NearV(s12::StretchDisplacementAlong(90, 4, 4), 0, 0, 0), "linear or polar: (new - old) along the direction; shrinking goes backwards");
  d8test::Check(NearV(s12::StretchDisplacementXY({1, 1, 9}, {4, 0, 12}), 3, -1, 0), "XY: X and Y change only");
  o = make();
  s12::StretchAction(o, fr, da);
  d8test::Check(NearV(o[0].pts[1], 5.73205080757, 1.0, 0, 1e-9) && NearV(o[0].pts[0], 0, 0, 0), "a displacement along 30 degrees moves the point inside");
  std::vector<s12::StretchObject> e(1);
  e[0].pts = {{3, 0, 0}, {8, 0, 0}, {5, -1, 0}, {5, 7, 0}, {2.999, 0, 0}, {8.001, 0, 0}, {5, -1.001, 0}, {5, 7.001, 0}};
  s12::StretchAction(e, fr, {10, 10, 0});
  d8test::Check(NearV(e[0].pts[0], 13, 10, 0) && NearV(e[0].pts[1], 18, 10, 0) && NearV(e[0].pts[2], 15, 9, 0) && NearV(e[0].pts[3], 15, 17, 0), "points on the four frame edges move");
  d8test::Check(NearV(e[0].pts[4], 2.999, 0, 0) && NearV(e[0].pts[5], 8.001, 0, 0) && NearV(e[0].pts[6], 5, -1.001, 0) && NearV(e[0].pts[7], 5, 7.001, 0), "points just outside the frame stay");
  // a frame given with its corners the other way round is the same frame
  o = make();
  s12::StretchAction(o, {8, 7, 3, -1}, {0, 1, 0});
  d8test::Check(NearV(o[0].pts[1], 4, 1, 0) && NearV(o[2].pts[1], 6, 7, 0) && NearV(o[0].pts[0], 0, 0, 0), "the frame corners may be given in either order");
}

// D8-AUTOCAD-BLOCK-0121 (narrowed): the flip action. The flip parameter has two states, 0 (as drawn) and 1 (mirrored). Changing the state
// mirrors the points across the reflection line (Z kept); staying in a state changes nothing; the line must have a length.
//  y axis: (2,3,1) -> (-2,3,1); diagonal y = x: (1,0) -> (0,1), (2,3) -> (3,2); horizontal y = 5: (1,1) -> (1,9);
//  line through the origin along (3,4): (5,0): foot 0.6 x (3,4) = (1.8,2.4), mirror 2 (1.8,2.4) - (5,0) = (-1.4,4.8) (distance 5 from the origin kept);
//  a point on the line stays; mirroring twice (0 -> 1 -> 0) restores the points.
D8_EXTRA_TEST(Sq12DraftingBlockFlipAction) {
  std::vector<V3> p = {{2, 3, 1}};
  d8test::Check(s12::FlipAction(p, {0, 0}, {0, 10}, 0, 1) && NearV(p[0], -2, 3, 1), "about the y axis: (2,3,1) becomes (-2,3,1)");
  d8test::Check(s12::FlipAction(p, {0, 0}, {0, 10}, 1, 0) && NearV(p[0], 2, 3, 1), "going back from state 1 to 0 mirrors again");
  d8test::Check(s12::FlipAction(p, {0, 0}, {0, 10}, 0, 0) && NearV(p[0], 2, 3, 1) && s12::FlipAction(p, {0, 0}, {0, 10}, 1, 1) && NearV(p[0], 2, 3, 1), "no change of state, no change of the points");
  p = {{1, 0, 0}, {2, 3, 0}};
  d8test::Check(s12::FlipAction(p, {0, 0}, {4, 4}, 0, 1) && NearV(p[0], 0, 1, 0) && NearV(p[1], 3, 2, 0), "about y = x: (1,0) -> (0,1), (2,3) -> (3,2)");
  p = {{1, 1, 0}};
  d8test::Check(s12::FlipAction(p, {-3, 5}, {7, 5}, 0, 1) && NearV(p[0], 1, 9, 0), "about y = 5: (1,1) -> (1,9)");
  p = {{5, 0, 0}, {1.5, 2.0, 3.0}};
  d8test::Check(s12::FlipAction(p, {0, 0}, {3, 4}, 0, 1) && NearV(p[0], -1.4, 4.8, 0) && NearV(p[1], 1.5, 2.0, 3.0), "about the line along (3,4): (5,0) -> (-1.4,4.8), (1.5,2,3) on the line stays");
  p = {{1.5, 2.0, 3.0}};
  d8test::Check(s12::FlipAction(p, {0, 0}, {3, 4}, 0, 1) && NearV(p[0], 1.5, 2.0, 3.0), "(1.5,2) is on the line along (3,4) and stays");
  p = {{5, 0, 0}, {-2, 7, 4}};
  const std::vector<V3> orig = p;
  d8test::Check(s12::FlipAction(p, {1, 1}, {4, 5}, 0, 1) && !NearV(p[0], 5, 0, 0) && s12::FlipAction(p, {1, 1}, {4, 5}, 1, 0) && NearV(p[0], orig[0].x, orig[0].y, orig[0].z) && NearV(p[1], -2, 7, 4), "flipping there and back restores the points");
  p = {{2, 3, 1}};
  d8test::Check(!s12::FlipAction(p, {1, 1}, {1, 1}, 0, 1) && !s12::FlipAction(p, {0, 0}, {0, 1}, 0, 2) && !s12::FlipAction(p, {0, 0}, {0, 1}, -1, 1) && !s12::FlipAction(p, {0, 0}, {0, 1}, 2, 0) && NearV(p[0], 2, 3, 1), "a line without length and states other than 0 and 1 are refused");
}

// D8-AUTOCAD-EXPRESS-0071 (narrowed): TORIENT turns text, multiline text, attributes and attribute definitions about the middle of their box.
// Readable mode: text reads from the bottom or from the right, so a rotation above 90 and up to 270 degrees is turned by 180 degrees; 0, 90, 271, 359 stay.
// Absolute mode sets the rotation. By hand, box 4 x 1, insertion at the lower left:
//  ins (10,5), rot 180: the middle is (10,5) + R180 (2,0.5) = (8,4.5); rot 0 after: ins = (8,4.5) - (2,0.5) = (6,4).
//  ins (0,0), rot 270: the middle is R270 (2,0.5) = (0.5,-2); rot 90 after: ins = (0.5,-2) - R90 (2,0.5) = (0.5,-2) - (-0.5,2) = (1,-4).
//  rot 91 -> 271, 100 -> 280, 200 -> 20, 180 -> 0, 270 -> 90; 0, 90, 271, 359, -45 (315) stay.
//  absolute 30 on ins (10,5) rot 180: the middle (8,4.5), ins = (8,4.5) - R30 (2,0.5) = (8,4.5) - (1.4820508,1.4330127) = (6.5179492,3.0669873).
//  top-right justification: ins (10,5) rot 180, middle = ins + R180 (-2,-0.5) = (12,5.5); after rot 0 the insertion is (12,5.5) - (-2,-0.5) = (14,6).
D8_EXTRA_TEST(Sq12DraftingTextOrientation) {
  auto make = [](c2::TextKind k, double x, double y, double rot, int jh = 0, int jv = 0) {
    c2::TextEntity t;
    t.kind = k;
    t.ins = {x, y};
    t.width = 4;
    t.height = 1;
    t.rot_deg = rot;
    t.just_h = jh;
    t.just_v = jv;
    return t;
  };
  // the middle of the box, from the corner average of the four box corners
  auto middle = [](const c2::TextEntity& t) {
    const double r = t.rot_deg * c2::kPi / 180.0, c = std::cos(r), s = std::sin(r);
    const double ox = -t.just_h / 2.0 * t.width, oy = -t.just_v / 2.0 * t.height;
    double sx = 0, sy = 0;
    const double cx[4] = {0, t.width, t.width, 0}, cy[4] = {0, 0, t.height, t.height};
    for (int i = 0; i < 4; ++i) {
      sx += t.ins.x + c * (ox + cx[i]) - s * (oy + cy[i]);
      sy += t.ins.y + s * (ox + cx[i]) + c * (oy + cy[i]);
    }
    return P2{sx / 4, sy / 4};
  };
  std::vector<c2::TextEntity> v = {make(c2::TextKind::Text, 10, 5, 180)};
  s12::TorientReadable(v);
  d8test::Check(Near(v[0].rot_deg, 0) && NearP(v[0].ins, 6, 4), "rotation 180 becomes 0 and the insertion moves to (6,4)");
  v = {make(c2::TextKind::Text, 0, 0, 270)};
  s12::TorientReadable(v);
  d8test::Check(Near(v[0].rot_deg, 90) && NearP(v[0].ins, 1, -4), "rotation 270 becomes 90, insertion (1,-4)");
  for (c2::TextKind k : {c2::TextKind::Text, c2::TextKind::MText, c2::TextKind::Attribute, c2::TextKind::AttributeDefinition}) {
    v = {make(k, 10, 5, 180)};
    s12::TorientReadable(v);
    d8test::Check(Near(v[0].rot_deg, 0) && NearP(v[0].ins, 6, 4) && v[0].kind == k, "text, multiline text, attribute and attribute definition are all turned");
  }
  struct R { double in, out; };
  const R table[] = {{91, 271}, {100, 280}, {200, 20}, {180, 0}, {270, 90}, {0, 0}, {90, 90}, {271, 271}, {359, 359}, {-45, 315}, {450, 90}, {-100, 80}, {135, 315}, {225, 45}};
  for (const R& r : table) {
    std::vector<c2::TextEntity> one = {make(c2::TextKind::Text, 3, 4, r.in, 1, 1)};
    const P2 m0 = middle(one[0]);
    s12::TorientReadable(one);
    d8test::Check(Near(one[0].rot_deg, r.out, 1e-9) && NearP(middle(one[0]), m0.x, m0.y, 1e-9), (std::string("readable: ") + std::to_string(r.in) + " becomes " + std::to_string(r.out) + " about the same middle").c_str());
  }
  // the rotation rule on its own (degrees reduced to 0..360 first): above 90 up to and including 270 is turned by 180, the result is again in 0..360
  for (const R& r : {R{91, 271}, R{100, 280}, R{200, 20}, R{180, 0}, R{270, 90}, R{0, 0}, R{90, 90}, R{271, 271}, R{359, 359}, R{-45, 315}, R{450, 90}, R{-100, 80}, R{540, 0}, R{630, 90}, R{0.5, 0.5}, R{-0.5, 359.5}, R{720, 0}, R{360, 0}, R{90.5, 270.5}, R{269.5, 89.5}, R{270.5, 270.5}})
    d8test::Check(Near(s12::ReadableRotation(r.in), r.out, 1e-9), (std::string("the readable rotation of ") + std::to_string(r.in) + " is " + std::to_string(r.out)).c_str());
  // the text that is already readable keeps its insertion point exactly
  v = {make(c2::TextKind::Text, 7, 8, 0), make(c2::TextKind::Text, 7, 8, 90)};
  s12::TorientReadable(v);
  d8test::Check(NearP(v[0].ins, 7, 8, 1e-12) && NearP(v[1].ins, 7, 8, 1e-12), "readable text is not moved");
  v = {make(c2::TextKind::Text, 10, 5, 180)};
  s12::TorientAbsolute(v, 30);
  d8test::Check(Near(v[0].rot_deg, 30) && NearP(v[0].ins, 6.5179492, 3.0669873, 1e-6), "absolute 30: rotation 30, insertion (6.5179,3.0670)");
  d8test::Check(NearP(middle(v[0]), 8, 4.5, 1e-9), "the middle stays at (8,4.5)");
  v = {make(c2::TextKind::Text, 1, 1, 10), make(c2::TextKind::MText, 2, 2, 20)};
  s12::TorientAbsolute(v, -90);
  d8test::Check(Near(v[0].rot_deg, 270) && Near(v[1].rot_deg, 270), "absolute -90 is 270 for every item");
  v = {make(c2::TextKind::Text, 1, 1, 10)};
  s12::TorientAbsolute(v, 725);
  d8test::Check(Near(v[0].rot_deg, 5), "absolute 725 is 5");
  for (const R& r : {R{450, 90}, R{360, 0}, R{-0.5, 359.5}, R{1080.5, 0.5}, R{-450, 270}, R{0, 0}}) {
    v = {make(c2::TextKind::Text, 1, 1, 10)};
    s12::TorientAbsolute(v, r.in);
    d8test::Check(Near(v[0].rot_deg, r.out, 1e-9), (std::string("absolute ") + std::to_string(r.in) + " is " + std::to_string(r.out)).c_str());
  }
  v = {make(c2::TextKind::Text, 10, 5, 180, 2, 2)};
  s12::TorientReadable(v);
  d8test::Check(Near(v[0].rot_deg, 0) && NearP(v[0].ins, 14, 6), "top-right justification: insertion (14,6)");
  v = {make(c2::TextKind::Text, 10, 5, 180, 1, 1)};
  s12::TorientReadable(v);
  d8test::Check(Near(v[0].rot_deg, 0) && NearP(v[0].ins, 10, 5), "middle-centre justification: the insertion point is the middle and stays");
  std::vector<c2::TextEntity> none;
  s12::TorientReadable(none);
  d8test::Check(none.empty(), "no text, nothing to do");
  v = {make(c2::TextKind::Text, 0, 0, 0), make(c2::TextKind::Text, 0, 0, 180), make(c2::TextKind::Text, 0, 0, 90)};
  s12::TorientReadable(v);
  d8test::Check(Near(v[0].rot_deg, 0) && Near(v[1].rot_deg, 0) && Near(v[2].rot_deg, 90), "several texts are treated one by one");
}

// D8-AUTOCAD-EXPRESS-0074 (narrowed): the viewport scale report. Scale z = paper length for one unit of model length. The ratio is paper:model with
// the smaller side 1. Architectural units: 12 z paper inches stand for one foot, written as a fraction of an inch when it is a multiple of 1/64.
// Engineering units: one paper inch stands for 1 / (12 z) feet. Other units: the ratio again.
//  z = 1/48: ratio 1:48; 12/48 = 1/4 inch: 1/4" = 1'-0"; engineering 1/(12/48) = 4 feet: 1" = 4'.
//  1/96 -> 1/8"; 1/24 -> 1/2"; 1/16 -> 3/4"; 1/12 -> 1"; 1/8 -> 1 1/2"; 1/4 -> 3"; 1/192 -> 1/16"; 1/384 -> 1/32"; 1/768 -> 1/64"; 1 -> 12"; 2 -> 24".
//  4.0005/768: 12 z = 4.0005/64 inch, 0.0005/64 inch away from the multiple 4/64 = 1/16: not a multiple of 1/64, so the ratio 768/4.0005 = 191.976003 (6 decimals) stands.
//  1/50: 12/50 = 0.24 inch = 15.36/64: not a multiple of 1/64, so the ratio 1:50 stands. Engineering 1/240 -> 1" = 20'; 1/120 -> 10'; 1/30 -> 2.5'; 1/12 -> 1'.
//  plain: 1/50 -> 1:50; 0.5 -> 1:2; 2 -> 2:1; 1 -> 1:1; 0.08 -> 1:12.5; 2.5 -> 2.5:1.
D8_EXTRA_TEST(Sq12DraftingViewportScaleText) {
  using SU = s12::ScaleUnits;
  struct A { double z; const char* ratio; const char* arch; };
  const A arch[] = {{1.0 / 48, "1:48", "1/4\" = 1'-0\""}, {1.0 / 96, "1:96", "1/8\" = 1'-0\""}, {1.0 / 24, "1:24", "1/2\" = 1'-0\""}, {1.0 / 16, "1:16", "3/4\" = 1'-0\""},
                    {1.0 / 12, "1:12", "1\" = 1'-0\""}, {1.0 / 8, "1:8", "1 1/2\" = 1'-0\""}, {1.0 / 4, "1:4", "3\" = 1'-0\""}, {1.0 / 192, "1:192", "1/16\" = 1'-0\""},
                    {1.0 / 384, "1:384", "1/32\" = 1'-0\""}, {1.0 / 768, "1:768", "1/64\" = 1'-0\""}, {1.0, "1:1", "12\" = 1'-0\""}, {2.0, "2:1", "24\" = 1'-0\""},
                    {1.0 / 50, "1:50", "1:50"}, {1.0 / 3, "1:3", "4\" = 1'-0\""},
                    {4.0005 / 768, "1:191.976003", "1:191.976003"}};
  for (const A& a : arch) {
    const s12::ScaleReport r = s12::ViewportScaleText(a.z, SU::Architectural);
    d8test::Check(r.ok && r.ratio == a.ratio && r.text == a.arch, (std::string("architectural ") + a.ratio + " -> " + a.arch).c_str());
  }
  struct B { double z; const char* eng; };
  const B eng[] = {{1.0 / 48, "1\" = 4'"}, {1.0 / 240, "1\" = 20'"}, {1.0 / 120, "1\" = 10'"}, {1.0 / 30, "1\" = 2.5'"}, {1.0 / 12, "1\" = 1'"}, {1.0 / 600, "1\" = 50'"}, {1.0 / 360, "1\" = 30'"}, {1.0 / 24, "1\" = 2'"}, {1.0 / 7, "1\" = 0.583333'"}};
  for (const B& b : eng) {
    const s12::ScaleReport r = s12::ViewportScaleText(b.z, SU::Engineering);
    d8test::Check(r.ok && r.text == b.eng && r.ratio.find(':') != std::string::npos, (std::string("engineering -> ") + b.eng).c_str());
  }
  struct C { double z; const char* t; };
  const C plain[] = {{1.0 / 50, "1:50"}, {0.5, "1:2"}, {2.0, "2:1"}, {1.0, "1:1"}, {0.08, "1:12.5"}, {2.5, "2.5:1"}, {0.4, "1:2.5"}, {1.0 / 100, "1:100"}};
  for (const C& c : plain) {
    const s12::ScaleReport r = s12::ViewportScaleText(c.z, SU::Plain);
    d8test::Check(r.ok && r.ratio == c.t && r.text == c.t, (std::string("plain -> ") + c.t).c_str());
  }
  d8test::Check(!s12::ViewportScaleText(0, SU::Plain).ok && !s12::ViewportScaleText(-0.5, SU::Architectural).ok && !s12::ViewportScaleText(std::nan(""), SU::Engineering).ok && !s12::ViewportScaleText(INFINITY, SU::Plain).ok, "a scale of 0, a negative, NaN or infinite scale is refused");
  d8test::Check(s12::ScaleUnitsFromLunits(4) == SU::Architectural && s12::ScaleUnitsFromLunits(3) == SU::Engineering && s12::ScaleUnitsFromLunits(1) == SU::Plain && s12::ScaleUnitsFromLunits(2) == SU::Plain && s12::ScaleUnitsFromLunits(5) == SU::Plain, "the unit format decides: 4 architectural, 3 engineering, others plain");
  // which viewport is reported
  const std::vector<double> vps = {1.0 / 48, 1.0 / 96, 1.0 / 24};
  s12::ScaleReport r = s12::ReportViewportScale(vps, false, 1, 2, SU::Plain);
  d8test::Check(r.ok && r.ratio == "1:96", "in the active viewport the active viewport (index 1) is reported, not the chosen one");
  r = s12::ReportViewportScale(vps, true, 1, 2, SU::Plain);
  d8test::Check(r.ok && r.ratio == "1:24", "in paper space the chosen viewport (index 2) is reported");
  r = s12::ReportViewportScale(vps, true, 0, 0, SU::Architectural);
  d8test::Check(r.ok && r.text == "1/4\" = 1'-0\"" && r.ratio == "1:48", "viewport 0 in architectural units");
  d8test::Check(!s12::ReportViewportScale(vps, true, 0, 3, SU::Plain).error.empty() && !s12::ViewportScaleText(0, SU::Plain).error.empty() && s12::ViewportScaleText(0.5, SU::Plain).error.empty(), "a refusal says why; a report has no error text");
  d8test::Check(!s12::ReportViewportScale(vps, true, 0, 3, SU::Plain).ok && !s12::ReportViewportScale(vps, true, 0, -1, SU::Plain).ok && !s12::ReportViewportScale(vps, false, 3, 0, SU::Plain).ok && !s12::ReportViewportScale(vps, false, -1, 0, SU::Plain).ok && !s12::ReportViewportScale({}, false, 0, 0, SU::Plain).ok,
                "a viewport index outside the list gives no report (also when the other index is valid)");
}

// D8-AUTOCAD-DIM-0049 (narrowed): a linear dimension whose dimension line is rotated by an angle from the UCS X axis, from two extension line
// origins or a picked line, with the Text and Angle options and Undo. It measures the origins' distance projected on the dimension direction
// u = (cos a, sin a), a = UCS angle + angle; the dimension line passes through the placement point; each extension line runs from its origin
// to the dimension line along the normal n = (-sin a, cos a).
//  origins (0,0), (4,3), placement (2,5): angle 0: 4 (feet (0,5), (4,5)); angle 90: 3, direction 90 (feet (2,0), (2,3)).
//  angle 30: 4 cos30 + 3 sin30 = 3.4641016 + 1.5 = 4.9641016; feet satisfy: (foot - origin) . u = 0, (foot - placement) x u = 0, |foot1 - foot0| = measured.
//  UCS turned 90 degrees with angle 0 = the same as angle 90 in the plain UCS; UCS 30 with angle 60 -> direction 90.
//  text: "4.0000" (4 decimals), "4.00" for 2, "4" for 0; the override "Approx <>" gives "Approx 4.0000"; "X" gives "X"; "<><>" two measurements.
//  Undo takes back the last of Angle or Text: after angle 30 and text "A", undo -> text 4.9641, undo -> angle 0 (measured 4), undo -> nothing.
D8_EXTRA_TEST(Sq12DraftingRotatedLinearDimension) {
  const c2::Ucs2 world;
  const P2 o0{0, 0}, o1{4, 3}, at{2, 5};
  s12::RotatedDimension d(world, o0, o1);
  s12::RotatedDimResult r = d.Place(at);
  d8test::Check(r.ok && Near(r.measured, 4) && Near(r.direction_deg, 0) && NearP(r.foot0, 0, 5) && NearP(r.foot1, 4, 5) && r.text == "4.0000", "angle 0: measures 4, feet (0,5) and (4,5), text 4.0000");
  d.SetAngle(90);
  r = d.Place(at);
  d8test::Check(r.ok && Near(r.measured, 3) && Near(r.direction_deg, 90) && NearP(r.foot0, 2, 0) && NearP(r.foot1, 2, 3) && r.text == "3.0000", "angle 90: measures 3, feet (2,0) and (2,3)");
  d.SetAngle(30);
  r = d.Place(at);
  const double a = 30 * c2::kPi / 180.0, ux = std::cos(a), uy = std::sin(a);
  d8test::Check(r.ok && Near(r.measured, 4.9641016151, 1e-9) && Near(r.direction_deg, 30), "angle 30: measures 4.9641");
  d8test::Check(Near((r.foot0.x - o0.x) * ux + (r.foot0.y - o0.y) * uy, 0, 1e-9) && Near((r.foot1.x - o1.x) * ux + (r.foot1.y - o1.y) * uy, 0, 1e-9), "each extension line is at a right angle to the dimension line");
  d8test::Check(Near((r.foot0.x - at.x) * uy - (r.foot0.y - at.y) * ux, 0, 1e-9) && Near((r.foot1.x - at.x) * uy - (r.foot1.y - at.y) * ux, 0, 1e-9) && Near(std::hypot(r.foot1.x - r.foot0.x, r.foot1.y - r.foot0.y), r.measured, 1e-9),
                "both feet are on the dimension line through the placement point and are measured apart");
  // the UCS angle adds to the angle
  c2::Ucs2 turned;
  turned.angle_deg = 90;
  turned.origin = {100, -50};
  s12::RotatedDimension t(turned, o0, o1);
  r = t.Place(at);
  d8test::Check(r.ok && Near(r.measured, 3) && Near(r.direction_deg, 90) && NearP(r.foot0, 2, 0) && NearP(r.foot1, 2, 3), "UCS turned 90 degrees, angle 0: the same as angle 90 (the UCS origin does not matter)");
  c2::Ucs2 u30;
  u30.angle_deg = 30;
  s12::RotatedDimension t2(u30, o0, o1);
  t2.SetAngle(60);
  r = t2.Place(at);
  d8test::Check(r.ok && Near(r.direction_deg, 90) && Near(r.measured, 3), "UCS 30 plus angle 60: direction 90");
  // text option
  s12::RotatedDimension x(world, o0, o1);
  d8test::Check(x.Place(at).text == "4.0000" && x.Place(at, 2).text == "4.00" && x.Place(at, 0).text == "4", "decimals 4, 2 and 0");
  x.SetText("Approx <>");
  d8test::Check(x.Place(at).text == "Approx 4.0000", "an override with <> shows the measurement in place");
  x.SetText("X");
  d8test::Check(x.Place(at).text == "X", "an override without <> replaces the text");
  x.SetText("<><>");
  d8test::Check(x.Place(at).text == "4.00004.0000", "every <> is replaced");
  x.SetText("");
  d8test::Check(x.Place(at).text.empty(), "an empty override gives no text");
  // undo
  s12::RotatedDimension u(world, o0, o1);
  d8test::Check(!u.Undo(), "nothing to undo at first");
  u.SetAngle(30);
  u.SetText("A");
  d8test::Check(u.Place(at).text == "A" && Near(u.Place(at).measured, 4.9641016151, 1e-9), "angle 30 and text A");
  d8test::Check(u.Undo() && u.Place(at).text == "4.9641" && Near(u.Place(at).measured, 4.9641016151, 1e-9), "undo takes back the text only");
  d8test::Check(u.Undo() && Near(u.Place(at).measured, 4) && !u.Undo(), "undo takes back the angle; then nothing is left");
  s12::RotatedDimension u2(world, o0, o1);
  u2.SetText("A");
  u2.SetText("B");
  d8test::Check(u2.Place(at).text == "B" && u2.Undo() && u2.Place(at).text == "A" && u2.Undo() && u2.Place(at).text == "4.0000" && !u2.Undo(), "undo of a second text brings back the first text, then the measurement");
  // a picked line gives the origins
  const s12::RotatedDimension l = s12::RotatedDimension::FromLine(world, {0, 0}, {4, 3});
  r = l.Place(at);
  d8test::Check(r.ok && Near(r.measured, 4) && NearP(r.foot1, 4, 5), "a picked line from (0,0) to (4,3) gives the same origins");
  d8test::Check(!s12::RotatedDimension(world, {1, 1}, {1, 1}).Place(at).ok, "two origins at the same point are refused");
  // a negative direction of measurement gives a positive length
  s12::RotatedDimension rev(world, o1, o0);
  d8test::Check(Near(rev.Place(at).measured, 4), "origins given the other way round: the length is still positive");
}

}  // namespace
