// SQ14 drafting: XLINE, SOLID, DIMEDIT, MREDO and FINDINCLUDE (include/dino8/kernel/cad2d_sq14_draw.h). Every expected value is worked out on paper in the
// comment above its test (directions from the angle written in the case, lengths and areas from the plain arithmetic of the shape); none is read back
// from the code under test, and every test ends with refused inputs or with a case where the answer must differ.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_draw.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::CLine;
using c2::P2;
using c2::Ucs2;
using namespace dino8::kernel::cad2d::sq14;

constexpr double kDegRad = 3.14159265358979323846 / 180.0;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }
// The line l is the line through (px,py) at `deg` from the X axis (the sign of its direction is free).
bool IsLine(const XLine& l, double px, double py, double deg, double t = 1e-9) {
  const double dx = std::cos(deg * kDegRad), dy = std::sin(deg * kDegRad);
  return Near(l.p.x * dy - l.p.y * dx, px * dy - py * dx, t) && Near(std::fabs(l.d.x * dy - l.d.y * dx), 0, t) && Near(std::hypot(l.d.x, l.d.y), 1, t) &&
         Near(XLineDistance(l, {px, py}), 0, t);
}

// D8-AUTOCAD-DRAW-0013: "Create infinite construction lines through two points, horizontal, vertical, at an angle (optionally from a reference line), as an angle
// bisector, or offset from an object."
// Through (1,2) and (4,6): direction (3,4)/5 = (0.6,0.8); the point (7,10) is on it, so is (1 + 6e5, 2 + 8e5) (infinite: no end); (0,0) is |(-1)(0.8) - (-2)(0.6)| = 0.4 away.
// Horizontal and vertical through (3,4): along the UCS X axis and Y axis; in a UCS turned 30 degrees the directions are 30 and 120 degrees. At an angle 45 from the
// UCS X: 45 in the world, 45 + 30 = 75 in the turned UCS; -30 gives -30. From a reference line at 20 degrees by 30: 50 degrees (a reference reversed to 200 degrees gives 230,
// the same line as 50); not 30. Bisector at (0,0) of rays to (3,0) and (0,9): 45 degrees whatever the ray lengths (adding the unscaled vectors would give atan(9/3) = 71.6);
// at (10,10) between 10 and 70 degrees: 40; between 0 and 270 degrees: -45 (the smaller angle); between 0 and 180: 90 (square to the rays); two rays on the same side: that ray.
// Offset of (0,0)-(10,0) by 5 towards (3,-2): y = -5; towards (3,2): y = 5. Offset of (0,0)-(3,4) (direction (0.6,0.8)) by 5 towards (10,0), which lies on the right (normal
// (0.8,-0.6)): the line through (4,-3), 5 from the reference. Through a point: parallel through (10,0). Crossing: the horizontal through (0,5) and the vertical through (3,0) at (3,5).
D8_EXTRA_TEST(Sq14XlineOptions) {
  XLine l;
  d8test::Check(XLineThrough({1, 2}, {4, 6}, l) && NearP(l.d, 0.6, 0.8) && NearP(l.p, 1, 2) && XLineDistance(l, {7, 10}) < 1e-9 && XLineDistance(l, {1 + 6e5, 2 + 8e5}) < 1e-4 && Near(XLineDistance(l, {0, 0}), 0.4),
                "through two points: direction (0.6,0.8), the line has no end, (0,0) is 0.4 away");
  d8test::Check(XLineThrough({4, 6}, {1, 2}, l) && NearP(l.d, -0.6, -0.8) && XLineDistance(l, {7, 10}) < 1e-9, "the other order is the same line");
  d8test::Check(!XLineThrough({2, 2}, {2, 2}, l), "two coincident points give no line");
  const Ucs2 w, t30{{0, 0}, 30.0};
  d8test::Check(IsLine(XLineHorizontal({3, 4}, w), 3, 4, 0) && IsLine(XLineVertical({3, 4}, w), 3, 4, 90), "horizontal and vertical in the world UCS");
  d8test::Check(IsLine(XLineHorizontal({3, 4}, t30), 3, 4, 30) && IsLine(XLineVertical({3, 4}, t30), 3, 4, 120), "horizontal and vertical along the axes of a UCS turned 30 degrees");
  d8test::Check(!IsLine(XLineHorizontal({3, 4}, t30), 3, 4, 0), "negative control: not along the world X in a turned UCS");
  d8test::Check(IsLine(XLineAtAngle({0, 0}, 45, w), 0, 0, 45) && IsLine(XLineAtAngle({0, 0}, 45, t30), 0, 0, 75) && IsLine(XLineAtAngle({2, 1}, -30, w), 2, 1, -30), "at an angle from the UCS X axis");
  CLine ref{{0, 0}, {std::cos(20 * kDegRad), std::sin(20 * kDegRad)}};
  d8test::Check(XLineFromReference({5, 5}, ref, 30, l) && IsLine(l, 5, 5, 50) && !IsLine(l, 5, 5, 30), "from a reference line at 20 degrees by 30: 50 degrees, not 30");
  CLine rev{ref.b, ref.a};
  d8test::Check(XLineFromReference({5, 5}, rev, 30, l) && IsLine(l, 5, 5, 50), "a reversed reference gives the same line");
  d8test::Check(!XLineFromReference({5, 5}, {{1, 1}, {1, 1}}, 30, l), "a reference of zero length is refused");
  d8test::Check(XLineBisect({0, 0}, {3, 0}, {0, 9}, l) && IsLine(l, 0, 0, 45), "bisector of the angle between rays of lengths 3 and 9: 45 degrees");
  d8test::Check(XLineBisect({10, 10}, {10 + 5 * std::cos(10 * kDegRad), 10 + 5 * std::sin(10 * kDegRad)}, {10 + 2 * std::cos(70 * kDegRad), 10 + 2 * std::sin(70 * kDegRad)}, l) && IsLine(l, 10, 10, 40),
                "bisector between 10 and 70 degrees: 40");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {0, -4}, l) && IsLine(l, 0, 0, -45), "rays at 0 and 270 degrees: -45 (the smaller angle)");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {-2, 0}, l) && IsLine(l, 0, 0, 90), "a straight angle: the line square to the rays");
  d8test::Check(XLineBisect({0, 0}, {4, 0}, {9, 0}, l) && IsLine(l, 0, 0, 0), "two rays on the same side: that ray");
  d8test::Check(!XLineBisect({1, 1}, {1, 1}, {4, 0}, l) && !XLineBisect({1, 1}, {4, 0}, {1, 1}, l), "a ray of zero length is refused");
  const CLine hx{{0, 0}, {10, 0}};
  d8test::Check(XLineOffsetDistance(hx, 5, {3, -2}, l) && IsLine(l, 0, -5, 0) && XLineOffsetDistance(hx, 5, {3, 2}, l) && IsLine(l, 0, 5, 0), "offset of a horizontal line by 5 to either side: y = -5 and y = 5");
  d8test::Check(XLineOffsetDistance({{0, 0}, {3, 4}}, 5, {10, 0}, l) && IsLine(l, 4, -3, std::atan2(4.0, 3.0) / kDegRad) && Near(XLineDistance(l, {0, 0}), 5), "offset of a slanted line: through (4,-3), 5 from the reference");
  d8test::Check(XLineOffsetDistance({{0, 0}, {3, 4}}, 5, {-10, 0}, l) && IsLine(l, -4, 3, std::atan2(4.0, 3.0) / kDegRad), "towards the left side: through (-4,3)");
  d8test::Check(!XLineOffsetDistance(hx, 0, {3, 2}, l) && !XLineOffsetDistance(hx, -1, {3, 2}, l) && !XLineOffsetDistance(hx, 5, {3, 0}, l) && !XLineOffsetDistance({{1, 1}, {1, 1}}, 5, {3, 0}, l),
                "a distance of zero or less, a side point on the line, and a reference of zero length are refused");
  d8test::Check(XLineOffsetThrough({{0, 0}, {3, 4}}, {10, 0}, l) && IsLine(l, 10, 0, std::atan2(4.0, 3.0) / kDegRad) && !XLineOffsetThrough({{2, 2}, {2, 2}}, {10, 0}, l), "offset through a point: parallel through (10,0)");
  P2 x;
  d8test::Check(XLineIntersect(XLineHorizontal({0, 5}, w), XLineVertical({3, 0}, w), x) && NearP(x, 3, 5) && !XLineIntersect(XLineHorizontal({0, 5}, w), XLineHorizontal({0, 9}, w), x),
                "two lines cross at (3,5); parallel lines do not cross");
  d8test::Check(XLineIntersect(XLineAtAngle({0, 2}, 45, w), XLineAtAngle({10, 3}, 135, w), x) && NearP(x, 5.5, 7.5), "y = x + 2 and y = -x + 13 cross at (5.5,7.5)");
  d8test::Check(XLineIntersect(XLineAtAngle({-4, -3}, 20, w), XLineAtAngle({6, -1}, 110, w), x) && Near(XLineDistance(XLineAtAngle({-4, -3}, 20, w), x), 0) && Near(XLineDistance(XLineAtAngle({6, -1}, 110, w), x), 0),
                "lines at 20 and 110 degrees away from the origin cross on both");
  d8test::Check(!XLineIntersect(XLineAtAngle({0, 0}, 30, w), XLineAtAngle({5, 9}, 210, w), x), "lines at 30 and 210 degrees are parallel");
  // Away from the origin. Reference (7,-4)-(10,0) (direction (0.6,0.8), length 5): offset 5 towards (20,-8) (the right side, normal (0.8,-0.6)): the line through (7 + 4, -4 - 3) = (11,-7); towards (0,0) (left, normal
  // (-0.8,0.6)): through (3,-1). Through a point: the same direction through (-2,-9).
  const CLine far{{7, -4}, {10, 0}};
  d8test::Check(XLineOffsetDistance(far, 5, {20, -8}, l) && IsLine(l, 11, -7, std::atan2(4.0, 3.0) / kDegRad) && Near(XLineDistance(l, {7, -4}), 5) && Near(XLineDistance(l, {10, 0}), 5), "offset 5 to the right of a line away from the origin: through (11,-7)");
  d8test::Check(XLineOffsetDistance(far, 5, {0, 0}, l) && IsLine(l, 3, -1, std::atan2(4.0, 3.0) / kDegRad), "to the left: through (3,-1)");
  d8test::Check(XLineOffsetDistance({{-6, 5}, {-6, -5}}, 2, {0, 0}, l) && IsLine(l, -4, 0, 270) && XLineOffsetDistance({{-6, 5}, {-6, -5}}, 2, {-20, 0}, l) && IsLine(l, -8, 0, 270), "offset of a vertical line drawn downwards, both sides: x = -4 and x = -8");
  d8test::Check(XLineOffsetDistance(far, 5, {7, -3}, l) && IsLine(l, 3, -1, std::atan2(4.0, 3.0) / kDegRad) && XLineOffsetDistance(far, 5, {7, -5}, l) && IsLine(l, 11, -7, std::atan2(4.0, 3.0) / kDegRad),
                "the side is decided from the reference point: (7,-3) is to the left of the line through (7,-4), (7,-5) to the right");
  d8test::Check(XLineIntersect(XLineAtAngle({0, 1}, 0, w), XLineAtAngle({2, -3}, 60, w), x) && NearP(x, 2 + 4 / std::sqrt(3.0), 1), "a horizontal line y = 1 and the line at 60 degrees through (2,-3) cross at (2 + 4/sqrt3, 1)");
  d8test::Check(XLineOffsetThrough(far, {-2, -9}, l) && IsLine(l, -2, -9, std::atan2(4.0, 3.0) / kDegRad) && !IsLine(l, 0, 0, std::atan2(4.0, 3.0) / kDegRad), "offset through a point away from the origin");
  // Reference not at the origin for the angle option: reference (3,4)-(3,9) points up (90 degrees): 30 from it is 120 degrees.
  d8test::Check(XLineFromReference({1, 1}, {{3, 4}, {3, 9}}, 30, l) && IsLine(l, 1, 1, 120) && XLineFromReference({1, 1}, {{3, 9}, {3, 4}}, 30, l) && IsLine(l, 1, 1, 300), "a reference away from the origin: 90 + 30 = 120 degrees; reversed: 270 + 30 = 300");
  // Bisector with the vertex away from the origin and rays not on the axes: rays at 30 and 210 degrees are opposite: the line square to them, 120 degrees. Rays at 100 and 160: 130.
  d8test::Check(XLineBisect({5, 5}, {5 + 2 * std::cos(30 * kDegRad), 5 + 2 * std::sin(30 * kDegRad)}, {5 + 7 * std::cos(210 * kDegRad), 5 + 7 * std::sin(210 * kDegRad)}, l) && IsLine(l, 5, 5, 120), "opposite rays at 30 and 210 degrees: the line at 120");
  d8test::Check(XLineBisect({-3, 8}, {-3 + std::cos(100 * kDegRad), 8 + std::sin(100 * kDegRad)}, {-3 + 4 * std::cos(160 * kDegRad), 8 + 4 * std::sin(160 * kDegRad)}, l) && IsLine(l, -3, 8, 130), "rays at 100 and 160 degrees away from the origin: 130");
  d8test::Check(XLineBisect({0, 0}, {std::cos(1 * kDegRad), std::sin(1 * kDegRad)}, {std::cos(181 * kDegRad), std::sin(181 * kDegRad)}, l) && IsLine(l, 0, 0, 91, 1e-9), "rays at 1 and 181 degrees: the line at 91");
}

// D8-AUTOCAD-CONSTR-0006: "Provide a perpendicular constraint that holds selected lines at 90 degrees to each other, even when they do not intersect."
// First line a (0,0)-(10,0), second line b (3,2)-(3,8) (already square; the lines do not meet, b lies above a). Stretch the end of a from (10,0) to (10,10): a runs at 45 degrees, so b turns about its middle (3,5)
// (length 6) to the direction (-0.70711, 0.70711) (the side it already pointed to: dot product with its old direction (0,1) is +0.707): ends (3 + 3 x 0.70711, 5 - 3 x 0.70711) = (5.12132,2.87868) and (0.87868,7.12132).
// Then a's start moves to (-4,3): a runs along (14,7)/15.65248 = (0.89443,0.44721), its left normal is (-0.44721,0.89443); b keeps the side it points to: ends (3 + 1.34164, 5 - 2.68328) = (4.34164,2.31672) and
// (1.65836,7.68328). Another pair: a (0,0)-(8,6) and b (10,-2)-(10,-6) (b parallel to the Y axis, pointing down): the normal of a is (-0.6,0.8), against b's direction (0,-1) the dot is -0.8, so the side is (0.6,-0.8):
// b turns about its middle (10,-4) to the ends (10 - 1.2, -4 + 1.6) = (8.8,-2.4) and (11.2,-5.6) (length 4). Stretching b's end to (11.2,-9.6) makes b run from (8.8,-2.4) to (11.2,-9.6), direction (0.31623,-0.94868):
// a turns about its middle (4,3) (length 10) to the ends (4 - 5 x 0.94868, 3 - 5 x 0.31623) and (4 + 5 x 0.94868, 3 + 5 x 0.31623). Every stretch leaves the angle 90 degrees to 1e-9; stretches that would leave a line
// without length, bad line or end numbers, and lines of no length at the start are refused and change nothing.
D8_EXTRA_TEST(Sq14PerpendicularConstraintStays) {
  PerpendicularPair pc;
  d8test::Check(!pc.applied() && !pc.Stretch(0, 1, {1, 1}), "before the constraint is applied nothing can be stretched");
  d8test::Check(!pc.Apply({{0, 0}, {0, 0}}, {{3, 2}, {3, 8}}) && !pc.Apply({{0, 0}, {10, 0}}, {{3, 2}, {3, 2}}) && !pc.applied(), "a line of no length cannot take the constraint");
  d8test::Check(pc.Apply({{0, 0}, {10, 0}}, {{3, 2}, {3, 8}}) && pc.applied() && Near(pc.AngleDeg(), 90, 1e-9) && NearP(pc.line(1).a, 3, 2) && NearP(pc.line(1).b, 3, 8), "already square: the second line stays put");
  d8test::Check(pc.Stretch(0, 1, {10, 10}) && NearP(pc.line(0).b, 10, 10) && NearP(pc.line(1).a, 5.12132034, 2.87867966, 1e-6) && NearP(pc.line(1).b, 0.87867966, 7.12132034, 1e-6) && Near(pc.AngleDeg(), 90, 1e-9),
                "a stretched to (10,10): b turns about its middle (3,5) to the ends (5.12132,2.87868) and (0.87868,7.12132)");
  d8test::Check(Near(std::hypot(pc.line(1).b.x - pc.line(1).a.x, pc.line(1).b.y - pc.line(1).a.y), 6, 1e-9) && NearP(P2{(pc.line(1).a.x + pc.line(1).b.x) / 2, (pc.line(1).a.y + pc.line(1).b.y) / 2}, 3, 5, 1e-9), "b keeps its length 6 and its middle (3,5)");
  d8test::Check(pc.Stretch(0, 0, {-4, 3}) && NearP(pc.line(1).a, 4.34164079, 2.31671843, 1e-6) && NearP(pc.line(1).b, 1.65835921, 7.68328157, 1e-6) && Near(pc.AngleDeg(), 90, 1e-9), "a's start moved to (-4,3): b turns to the ends (4.34164,2.31672) and (1.65836,7.68328)");
  const CLine before0 = pc.line(0), before1 = pc.line(1);
  d8test::Check(!pc.Stretch(0, 0, {10, 10}) && !pc.Stretch(2, 0, {1, 1}) && !pc.Stretch(0, 2, {1, 1}) && NearP(pc.line(0).a, before0.a.x, before0.a.y) && NearP(pc.line(1).b, before1.b.x, before1.b.y),
                "a stretch that leaves a line without length, or with a bad line or end number, is refused and changes nothing");
  PerpendicularPair q;
  d8test::Check(q.Apply({{0, 0}, {8, 6}}, {{10, -2}, {10, -6}}) && NearP(q.line(1).a, 8.8, -2.4, 1e-9) && NearP(q.line(1).b, 11.2, -5.6, 1e-9) && Near(q.AngleDeg(), 90, 1e-9), "b parallel to the Y axis made square to a at 36.87 degrees: ends (8.8,-2.4) and (11.2,-5.6)");
  d8test::Check(q.Stretch(1, 1, {11.2, -9.6}) && NearP(q.line(0).a, 4 - 5 * 0.94868330, 3 - 5 * 0.31622777, 1e-6) && NearP(q.line(0).b, 4 + 5 * 0.94868330, 3 + 5 * 0.31622777, 1e-6) && Near(q.AngleDeg(), 90, 1e-9),
                "b's end stretched to (11.2,-9.6): a turns about its middle (4,3) to square to b");
  // Short lines are lines too (length 0.5 and 0.2), and the side is decided by the old direction itself: a (0,0)-(10,0), b (0,-5)-(1,-3) points up and to the right (dot product 2 with the normal (0,1)): b turns about
  // its middle (0.5,-4), length sqrt5 = 2.23607, to the ends (0.5,-5.11803) and (0.5,-2.88197) in that order.
  PerpendicularPair sh;
  d8test::Check(sh.Apply({{0, 0}, {0.5, 0}}, {{0.1, 0.2}, {0.3, 0.2}}) && Near(sh.AngleDeg(), 90, 1e-9) && NearP(sh.line(1).a, 0.2, 0.1, 1e-9) && NearP(sh.line(1).b, 0.2, 0.3, 1e-9), "lines of length 0.5 and 0.2 take the constraint: b turns to (0.2,0.1)-(0.2,0.3)");
  PerpendicularPair sd;
  d8test::Check(sd.Apply({{0, 0}, {10, 0}}, {{0, -5}, {1, -3}}) && NearP(sd.line(1).a, 0.5, -4 - std::sqrt(5.0) / 2, 1e-9) && NearP(sd.line(1).b, 0.5, -4 + std::sqrt(5.0) / 2, 1e-9), "b keeps the side it points to: (0.5,-5.11803) then (0.5,-2.88197)");
  // Many stretches keep the angle.
  bool ok = true;
  const double moves[7][2] = {{1, 7}, {-3, 2}, {12, -5}, {0.5, 9}, {-8, -8}, {6, 6.5}, {2, -1}};
  PerpendicularPair r;
  r.Apply({{0, 0}, {10, 0}}, {{20, 5}, {20, 9}});
  for (int k = 0; k < 7; ++k) {
    ok = ok && r.Stretch(k % 2, (k / 2) % 2, {moves[k][0], moves[k][1]}) && Near(r.AngleDeg(), 90, 1e-9);
  }
  d8test::Check(ok, "seven stretches of either line keep the lines at 90 degrees to 1e-9");
}

// D8-AUTOCAD-DRAW-0025: "Create 2D solid-filled triangles and quadrilaterals from three or four points entered in zigzag order (third point opposite the second), filled
// only when FILLMODE is on and the view is orthogonal, with successive points extending the solid."
// Rectangle typed in zigzag order (0,0), (4,0), (0,3), (4,3): outline (0,0), (4,0), (4,3), (0,3), area 4 x 3 = 12. Typed round the perimeter (0,0), (4,0), (4,3), (0,3) it is a
// bow tie. Triangle (0,0), (4,0), (0,3): area 6. Trapezoid (0,0), (6,0), (1,2), (5,2): outline (0,0), (6,0), (5,2), (1,2), area (6 + 4)/2 x 2 = 10.
// Strip (0,0), (2,0), (0,1), (2,1), (0,3), (2,3): the first solid is the rectangle 2 x 1 (area 2); the second starts with the third and fourth points (0,1), (2,1):
// outline (0,1), (2,1), (2,3), (0,3), area 4. With five points the last solid is the triangle (0,1), (2,1), (0,3) of area 1/2 x 2 x 2 = 2.
// Filled: FILLMODE on and the view direction parallel to the plane's normal (either sign, any length): (0,0,-1) and (0,0,1) and (0,0,5) against the normal (0,0,1), and
// (2,0,2) against the normal (1,0,1) -> filled; view (1,0,-1) or (0,1,-1), a zero view direction, or FILLMODE off -> not filled.
D8_EXTRA_TEST(Sq14SolidZigzagAndFill) {
  auto pts = [](std::initializer_list<P2> l) { return std::vector<P2>(l); };
  std::vector<Solid2D> s = SolidStrip(pts({{0, 0}, {4, 0}, {0, 3}, {4, 3}}), true);
  d8test::Check(s.size() == 1 && s[0].outline.size() == 4 && NearP(s[0].outline[0], 0, 0) && NearP(s[0].outline[1], 4, 0) && NearP(s[0].outline[2], 4, 3) && NearP(s[0].outline[3], 0, 3) && !s[0].bowtie && Near(s[0].area, 12) &&
                    s[0].filled,
                "zigzag rectangle: outline (0,0),(4,0),(4,3),(0,3), area 12, no bow tie");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {4, 3}, {0, 3}}), true);
  d8test::Check(s.size() == 1 && s[0].bowtie && Near(s[0].area, 0), "the same corners typed round the perimeter make a bow tie");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {0, 3}}), false);
  d8test::Check(s.size() == 1 && s[0].outline.size() == 3 && Near(s[0].area, 6) && !s[0].bowtie && !s[0].filled, "triangle: area 6, not filled when the flag is off");
  s = SolidStrip(pts({{10, 20}, {14, 20}, {10, 23}, {14, 23}}), true);
  d8test::Check(s.size() == 1 && Near(s[0].area, 12) && !s[0].bowtie && NearP(s[0].outline[2], 14, 23) && NearP(s[0].outline[3], 10, 23), "the same rectangle away from the origin: area 12");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {4, 3}, {1, 3}}), true);
  d8test::Check(s.size() == 1 && s[0].bowtie && Near(s[0].area, 0), "points (0,0), (4,0), (4,3), (1,3): the outline (0,0),(4,0),(1,3),(4,3) crosses itself, and its signed area (1.5) is not the area of the shape: area 0");
  s = SolidStrip(pts({{0, 0}, {4, 3}, {0, 3}, {4, 0}}), true);
  d8test::Check(s.size() == 1 && s[0].bowtie && Near(s[0].area, 0), "points typed (0,0), (4,3), (0,3), (4,0): the outline (0,0),(4,3),(4,0),(0,3) crosses itself (the diagonals)");
  s = SolidStrip(pts({{0, 0}, {4, 0}, {2, 5}, {2, 0}}), true);
  d8test::Check(s.size() == 1 && !s[0].bowtie && Near(s[0].area, 5), "an outline whose corner only touches the opposite edge is no bow tie (area 5)");
  s = SolidStrip(pts({{0, 0}, {6, 0}, {1, 2}, {5, 2}}), true);
  d8test::Check(s.size() == 1 && NearP(s[0].outline[2], 5, 2) && NearP(s[0].outline[3], 1, 2) && Near(s[0].area, 10), "trapezoid: the fourth point is diagonally opposite the first, area 10");
  s = SolidStrip(pts({{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 3}, {2, 3}}), true);
  d8test::Check(s.size() == 2 && Near(s[0].area, 2) && Near(s[1].area, 4) && NearP(s[1].outline[0], 0, 1) && NearP(s[1].outline[1], 2, 1) && NearP(s[1].outline[2], 2, 3) && NearP(s[1].outline[3], 0, 3),
                "a strip of six points: two rectangles, the second begins with the third and fourth points");
  s = SolidStrip(pts({{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 3}}), true);
  d8test::Check(s.size() == 2 && s[1].outline.size() == 3 && NearP(s[1].outline[0], 0, 1) && NearP(s[1].outline[1], 2, 1) && NearP(s[1].outline[2], 0, 3) && Near(s[1].area, 2), "five points: the strip ends in a triangle");
  d8test::Check(SolidStrip(pts({{0, 0}, {4, 0}}), true).empty() && SolidStrip({}, true).empty(), "fewer than three points make no solid");
  const double down[3] = {0, 0, -1}, up[3] = {0, 0, 1}, lng[3] = {0, 0, 5}, oblique1[3] = {1, 0, -1}, oblique2[3] = {0, 1, -1}, zero[3] = {0, 0, 0}, nz[3] = {0, 0, 1};
  d8test::Check(SolidIsFilled(true, down, nz) && SolidIsFilled(true, up, nz) && SolidIsFilled(true, lng, nz), "FILLMODE on, looking straight along the normal: filled, either sign and any length");
  const double v2[3] = {2, 0, 2}, n2[3] = {1, 0, 1};
  d8test::Check(SolidIsFilled(true, v2, n2), "a tilted plane seen along its normal: filled");
  d8test::Check(!SolidIsFilled(true, oblique1, nz) && !SolidIsFilled(true, oblique2, nz) && !SolidIsFilled(true, zero, nz) && !SolidIsFilled(true, down, zero), "an oblique view, a zero view direction, a zero normal: not filled");
  const double vy[3] = {0, 5, 0}, ny[3] = {0, 1, 0}, vx[3] = {1, 0, 0}, vxy[3] = {1, 1, 0}, nxy[3] = {2, 2, 0}, va[3] = {2, 3, 5}, na[3] = {4, 6, 10}, nb[3] = {4, 6, 11};
  d8test::Check(SolidIsFilled(true, vy, ny) && SolidIsFilled(true, vxy, nxy) && SolidIsFilled(true, va, na), "view along the Y axis, along (1,1,0), along (2,3,5) of a plane with the same normal: filled");
  d8test::Check(!SolidIsFilled(true, vx, ny) && !SolidIsFilled(true, vx, nz) && !SolidIsFilled(true, vy, nz) && !SolidIsFilled(true, va, nb) && !SolidIsFilled(true, vxy, ny), "views not along the normal: not filled");
  d8test::Check(!SolidIsFilled(false, down, nz) && !SolidIsFilled(false, v2, n2), "FILLMODE off: never filled");
  const double v3[3] = {1e-6, 0, 1};
  d8test::Check(!SolidIsFilled(true, v3, nz), "a view tilted by a millionth is not straight along the normal");
}

// D8-AUTOCAD-DIM-0017: "Edit existing dimensions with Home, New (replace text), Rotate (text angle) and Oblique (extension line angle) options."
// Dimension of (1,1) to (5,2) measured along 0 degrees (horizontal), dimension line at y = 4: measurement |5 - 1| = 4 (projection on the line, not the 4.12 distance),
// text "4.00" with two decimals. Extension lines are square to the dimension line: feet (1,4) and (5,4), length 4.
//  New "<> TYP" -> "4.00 TYP"; New "ABC" -> "ABC"; an empty string is refused. Rotate 90 -> text angle 90; -90 -> 270; 450 -> 90; before any rotation the angle is that of the
//  dimension line (0, or 30 for a dimension measured along 30). Home -> the angle is the dimension line's again, any move is dropped, the new text stays.
//  Oblique 45: the extension line from (1,1) goes along (1,1)/sqrt2 to y = 4: (4,4); from (5,2): (7,4); length 3; the text still reads 4.00. Oblique 135: (1,1) -> (-2,4), (5,2) -> (3,4),
//  length 5. Oblique 0, 180 and 360 would run along the dimension line: refused, nothing changes. A dimension measured along 90 refuses Oblique 90 and 270; with a second selected
//  dimension that would accept it, the whole call is refused. Only selected dimensions change.
D8_EXTRA_TEST(Sq14DimeditOptions) {
  LinearDim d;
  d.p0 = {1, 1};
  d.p1 = {5, 2};
  d.line_pt = {0, 4};
  d.dir_deg = 0;
  LinearDim other = d;
  std::vector<LinearDim*> sel{&d};
  DimFeet f = DimExtensionFeet(d);
  d8test::Check(DimText(d, 2) == "4.00" && NearP(f.foot0, 1, 4) && NearP(f.foot1, 5, 4) && Near(f.length, 4) && Near(DimTextAngle(d), 0), "before editing: text 4.00, feet (1,4) and (5,4), text along the dimension line");
  d8test::Check(DimNewText(sel, "<> TYP") && DimText(d, 2) == "4.00 TYP" && DimText(other, 2) == "4.00", "New: '<> TYP' reads 4.00 TYP; the unselected dimension is unchanged");
  d8test::Check(DimNewText(sel, "ABC") && DimText(d, 2) == "ABC" && d.has_text, "New: a replacement without <> replaces the measurement");
  {
    LinearDim e1 = other, e2 = other;
    std::vector<LinearDim*> two{&e1, &e2};
    d8test::Check(DimNewText(two, "X<>Y") && DimText(e1, 2) == "X4.00Y" && DimText(e2, 2) == "X4.00Y" && DimText(other, 2) == "4.00", "New on two selected dimensions changes both");
  }
  d8test::Check(!DimNewText(sel, "") && DimText(d, 2) == "ABC", "New: an empty string is refused");
  DimRotateText(sel, 90);
  d8test::Check(Near(DimTextAngle(d), 90) && d.text_rotated && Near(DimTextAngle(other), 0), "Rotate 90: the text angle is 90, the other dimension keeps 0");
  DimRotateText(sel, -90);
  d8test::Check(Near(DimTextAngle(d), 270), "Rotate -90 is stored as 270");
  DimRotateText(sel, 450);
  d8test::Check(Near(DimTextAngle(d), 90), "Rotate 450 is stored as 90");
  d.text_moved = true;
  DimHome(sel);
  d8test::Check(Near(DimTextAngle(d), 0) && !d.text_rotated && !d.text_moved && DimText(d, 2) == "ABC", "Home: the text angle is the dimension line's again, the move is dropped, the replacement text stays");
  d.dir_deg = 30;
  d8test::Check(Near(DimTextAngle(d), 30), "a dimension measured along 30 degrees has its text at 30 by default");
  d.dir_deg = 0;
  d.has_text = false;
  std::vector<LinearDim*> both{&d, &other};
  d8test::Check(DimOblique(sel, 45) && d.oblique, "Oblique 45 is accepted");
  f = DimExtensionFeet(d);
  d8test::Check(NearP(f.foot0, 4, 4) && NearP(f.foot1, 7, 4) && Near(f.length, 3) && DimText(d, 2) == "4.00", "Oblique 45: feet (4,4) and (7,4), length 3, the measurement still 4.00");
  f = DimExtensionFeet(other);
  d8test::Check(NearP(f.foot0, 1, 4) && NearP(f.foot1, 5, 4) && !other.oblique, "the dimension that was not selected keeps square extension lines");
  d8test::Check(DimOblique(sel, 135) && NearP(DimExtensionFeet(d).foot0, -2, 4) && NearP(DimExtensionFeet(d).foot1, 3, 4) && Near(DimExtensionFeet(d).length, 5), "Oblique 135: feet (-2,4) and (3,4), length 5");
  d8test::Check(!DimOblique(sel, 0) && !DimOblique(sel, 180) && !DimOblique(sel, 360) && Near(d.oblique_deg, 135), "Oblique 0, 180 and 360 run along the dimension line: refused, the angle stays 135");
  LinearDim vert = other;
  vert.dir_deg = 90;
  vert.p1 = {1, 7};
  std::vector<LinearDim*> pair{&other, &vert};
  d8test::Check(!DimOblique(pair, 90) && !other.oblique && !vert.oblique, "Oblique 90 is refused for a dimension measured along 90, and then no selected dimension changes");
  d8test::Check(DimOblique(pair, 45) && other.oblique && vert.oblique && Near(other.oblique_deg, 45) && Near(vert.oblique_deg, 45), "Oblique 45 on both is accepted and applies to both");
  d8test::Check(DimOblique(both, 60) && Near(d.oblique_deg, 60) && Near(other.oblique_deg, 60), "an angle is stored from 0 up to 360 for every selected dimension");
  DimOblique(both, -45);
  d8test::Check(Near(d.oblique_deg, 315), "Oblique -45 is stored as 315");

  // A dimension measured along 30 degrees (u = (cos30, sin30) = (0.8660254, 0.5), the normal n = (-0.5, 0.8660254)): (1,1) to (5,4), dimension line through (0,10). The measurement is the
  // projection of (4,3) on u: 4 x 0.8660254 + 3 x 0.5 = 4.9641016 ("4.964"). Square extension lines end on the dimension line at its foot of each origin: (p - line_pt) . u gives the place along the line:
  // for (1,1): (1,-9).u = -3.6340 -> (0,10) + that x u = (-3.14727, 8.18300); for (5,4): (5,-6).u = 1.33013 -> (1.15192, 10.66506); the length between the feet is the measurement. Oblique 75: each
  // extension line runs from its origin at 75 degrees to the dimension line; the feet lie on the dimension line, each origin-to-foot segment runs at 75, and the distance between the feet is
  // (p1 - p0).u - (e.u / e.n) (p1 - p0).n = 4.9641016 - 1 x 0.5980762 = 4.3660254 (e = (cos75, sin75) and e.u = e.n = 0.7071068), while the measurement stays 4.964.
  // Oblique 30, 210 and 390 run along this dimension line: refused; 150 does not.
  LinearDim g;
  g.p0 = {1, 1};
  g.p1 = {5, 4};
  g.line_pt = {0, 10};
  g.dir_deg = 30;
  std::vector<LinearDim*> gs{&g};
  d8test::Check(DimText(g, 3) == "4.964" && DimText(g, 6) == "4.964102", "dimension along 30 degrees: the measurement is the projection, 4.964");
  DimFeet gf = DimExtensionFeet(g);
  d8test::Check(NearP(gf.foot0, -3.14711, 8.18301, 1e-4) && NearP(gf.foot1, 1.15192, 10.66506, 1e-4) && Near(gf.length, 4.9641016, 1e-6), "square extension lines of the 30-degree dimension: feet (-3.14711,8.18301) and (1.15192,10.66506)");
  d8test::Check(DimOblique(gs, 75), "Oblique 75 on the 30-degree dimension");
  gf = DimExtensionFeet(g);
  const double c30 = std::cos(30 * kDegRad), s30 = std::sin(30 * kDegRad), c75 = std::cos(75 * kDegRad), s75 = std::sin(75 * kDegRad);
  const P2 on = gf.foot0, o1 = gf.foot1;
  d8test::Check(Near((on.x - g.line_pt.x) * s30 - (on.y - g.line_pt.y) * c30, 0, 1e-9) && Near((o1.x - g.line_pt.x) * s30 - (o1.y - g.line_pt.y) * c30, 0, 1e-9), "both feet lie on the dimension line");
  d8test::Check(Near((on.x - g.p0.x) * s75 - (on.y - g.p0.y) * c75, 0, 1e-9) && Near((o1.x - g.p1.x) * s75 - (o1.y - g.p1.y) * c75, 0, 1e-9), "each extension line runs at 75 degrees from its origin");
  d8test::Check(Near(gf.length, 4.9641016 - 0.5980762, 1e-6) && DimText(g, 3) == "4.964", "the feet are 4.36603 apart; the measurement is unchanged");
  d8test::Check(!DimOblique(gs, 30) && !DimOblique(gs, 210) && !DimOblique(gs, 390) && Near(g.oblique_deg, 75) && DimOblique(gs, 150) && Near(g.oblique_deg, 150), "Oblique 30, 210, 390 are refused for a dimension along 30; 150 is not");
}

// D8-AUTOCAD-CMDLINE-0058: "The program must reverse the effects of several preceding undo operations at once, supporting a count, All and Last."
// Draw L1, L2, L3, undo three times (undone: L3, L2, L1, in that order). MREDO All brings back L1, L2, L3 in drawing order. MREDO 2 brings back L1, L2 and leaves L3 undone;
// then Last brings back L3 only. Last after the three are undone brings back one: L1. A count of 0, a negative count, a count above the number undone, 2.5 and words are refused: nothing
// changes and the result is 0. Any case, and A / L for the keywords. A new action after an undo discards what was undone (MREDO then does nothing). Undo(n) with n above
// the number done takes back all there are.
D8_EXTRA_TEST(Sq14MredoCountAllLast) {
  auto fresh = []() {
    UndoLog u;
    u.Do("L1");
    u.Do("L2");
    u.Do("L3");
    u.Undo(1);
    u.Undo(1);
    u.Undo(1);
    return u;
  };
  UndoLog u = fresh();
  d8test::Check(u.DoneCount() == 0 && u.UndoneCount() == 3, "three undo operations leave nothing done");
  d8test::Check(u.MRedo("All") == 3 && u.done() == std::vector<std::string>({"L1", "L2", "L3"}) && u.UndoneCount() == 0, "MREDO All brings back L1, L2, L3 in drawing order");
  u = fresh();
  d8test::Check(u.MRedo("2") == 2 && u.done() == std::vector<std::string>({"L1", "L2"}) && u.UndoneCount() == 1, "MREDO 2 brings back L1 and L2");
  d8test::Check(u.MRedo("Last") == 1 && u.done() == std::vector<std::string>({"L1", "L2", "L3"}) && u.UndoneCount() == 0, "then Last brings back L3");
  u = fresh();
  d8test::Check(u.MRedo("last") == 1 && u.done() == std::vector<std::string>({"L1"}) && u.UndoneCount() == 2, "Last after three undos brings back one operation, L1");
  d8test::Check(u.MRedo("l") == 1 && u.done() == std::vector<std::string>({"L1", "L2"}), "L is Last");
  u = fresh();
  d8test::Check(u.MRedo("a") == 3 && u.MRedo("all") == 0 && u.MRedo("last") == 0 && u.MRedo("1") == 0, "A is All; with nothing undone MREDO does nothing");
  u = fresh();
  for (const char* bad : {"0", "-1", "4", "2.5", "x", "", "alle", "lastly"}) {
    d8test::Check(u.MRedo(bad) == 0 && u.DoneCount() == 0 && u.UndoneCount() == 3, (std::string("MREDO '") + bad + "' is refused and changes nothing").c_str());
  }
  d8test::Check(u.MRedo(" 3 ") == 3 && u.DoneCount() == 3, "a count with spaces round it is read");
  u = fresh();
  u.MRedo("1");
  u.Do("L4");
  d8test::Check(u.UndoneCount() == 0 && u.MRedo("All") == 0 && u.done() == std::vector<std::string>({"L1", "L4"}), "a new operation after an undo discards what was undone");
  UndoLog v;
  v.Do("A");
  v.Do("B");
  d8test::Check(v.Undo(5) == 2 && v.DoneCount() == 0 && v.UndoneCount() == 2 && v.Undo(1) == 0, "Undo with a count above the number done takes back every one");
}

// D8-AUTOCAD-WEB-0021: "In the AutoCAD web app, FINDINCLUDE must read or set the bit-coded FIND include-objects state (blocks=1, attributes=2, xrefs=4, text=8, table text=16,
// dimension/leader text=32, hidden items=64) through toggle prompts, with 0 meaning everything off."
// Seven prompts in the order of the bits; Y on, N off, empty keeps. From 0 with only the k-th answered Y the value is 2^k: 1, 2, 4, 8, 16, 32, 64. Blocks and text only -> 1 + 8 = 9
// and table text is not included. All Y -> 127; from 127 with every N -> 0 and nothing is included. Setting the number: 0..127 accepted, -1 and 128 refused. From 9 the answers
// N, Y, "", "", "", "", "" give 2 + 8 = 10 (blocks off, attributes on, text kept); a bad answer ("maybe") or six answers refuse the entry as a whole and the value stays.
D8_EXTRA_TEST(Sq14FindIncludeBits) {
  const FindBit bits[7] = {kFindBlocks, kFindAttributes, kFindXrefs, kFindText, kFindTableText, kFindDimLeaderText, kFindHidden};
  const int want[7] = {1, 2, 4, 8, 16, 32, 64};
  for (int k = 0; k < 7; ++k) {
    FindInclude f;
    std::vector<std::string> a(7, "N");
    a[static_cast<size_t>(k)] = "Y";
    d8test::Check(f.Prompts(a) && f.Value() == want[k] && f.Includes(bits[k]), ("only prompt " + std::to_string(k + 1) + " answered Y gives " + std::to_string(want[k])).c_str());
    for (int j = 0; j < 7; ++j) d8test::Check(f.Includes(bits[j]) == (j == k), ("prompt " + std::to_string(k + 1) + ": bit " + std::to_string(j + 1) + " is included only for its own").c_str());
  }
  FindInclude f;
  d8test::Check(f.Prompts({"y", "n", "n", "yes", "N", "No", "n"}) && f.Value() == 9 && f.Includes(kFindBlocks) && f.Includes(kFindText) && !f.Includes(kFindTableText) && !f.Includes(kFindHidden),
                "blocks and text only -> 9; table text is not included; any case and Yes/No are read");
  d8test::Check(f.Prompts({"N", "Y", "", "", "", "", ""}) && f.Value() == 10, "N, Y and empty answers: 9 becomes 10, text kept");
  d8test::Check(!f.Prompts({"N", "N", "N", "N", "N", "N", "maybe"}) && f.Value() == 10, "a bad answer refuses the whole entry");
  d8test::Check(!f.Prompts({"N", "N", "N", "N", "N", "N"}) && !f.Prompts({"N", "N", "N", "N", "N", "N", "N", "N"}) && f.Value() == 10, "six or eight answers are refused");
  d8test::Check(f.Prompts({"Y", "Y", "Y", "Y", "Y", "Y", "Y"}) && f.Value() == 127, "all on -> 127");
  d8test::Check(f.Prompts({"N", "N", "N", "N", "N", "N", "N"}) && f.Value() == 0 && !f.Includes(kFindBlocks) && !f.Includes(kFindAttributes) && !f.Includes(kFindXrefs) && !f.Includes(kFindText) &&
                    !f.Includes(kFindTableText) && !f.Includes(kFindDimLeaderText) && !f.Includes(kFindHidden),
                "all off -> 0 and nothing is included");
  d8test::Check(f.Set(127) && f.Value() == 127 && f.Set(0) && f.Value() == 0 && f.Set(5) && f.Includes(kFindBlocks) && f.Includes(kFindXrefs) && !f.Includes(kFindAttributes) && !f.Includes(kFindText),
                "the number 0 to 127 is read as bits: 5 is blocks and xrefs");
  d8test::Check(!f.Set(-1) && !f.Set(128) && f.Value() == 5, "-1 and 128 are refused");
}

}  // namespace
