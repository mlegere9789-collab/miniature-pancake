// SQ6 cad squad: 2D drafting geometry (kernel header cad2d_geom.h). Every expected value is derived by hand in the comment above its test (line-of-sight
// algebra, rotation matrices, the sagitta of a bulge arc, the image of a circle under a linear map, a brute-force sampling of clipped segments).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;
using c2::V3;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool Near3(V3 p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
double Rad(double deg) { return deg * c2::kPi / 180.0; }

// D8-AUTOCAD-SNAP-0008: "Snap to where two objects appear to cross in the current view even though they never actually meet in 3D, and also to where their extensions
// would appear to cross."
// A runs (0,0,0)-(10,0,0). B runs (4,-3,5)-(4,3,5), five units above A. Looking straight down (along -z) they cross at x = 4: the point of A is (4,0,0) (parameter 0.4), the
// point of B (4,0,5) (parameter 0.5), the gap 5. Looking along x or y one of them is a point and nothing crosses. B2 = (4,-3,5)-(4,-1,5) stops 1 short of y = 0: not found, but found
// when extensions count (parameter 1.5 on B2). A2 = (0,0,0)-(3,0,0) stops 1 short of x = 4 (extension parameter 4/3). B3 at height 0 really meets A (gap 0). Looking along
// (1,0,-1): the line of sight through (x,0,0) is (x + k/sqrt2, 0, -k/sqrt2); B needs z = 5 so k = -5 sqrt2 and x + (-5) = 4: A at x = 9 (parameter 0.9), B at (4,0,5). Perspective from the eye
// (0,0,10) with A' = (-5,0,0)-(5,0,0) and B' = (1,-3,5)-(1,3,5): the ray through B' (1,0,5) runs (1,0,-5) per step and meets z = 0 after 2 steps at (2,0,0) = parameter 0.7 on A',
// the gap is |(2,0,0) - (1,0,5)| = sqrt 26; straight down would have crossed at x = 1. A B' at height 15 (above the eye) has its sight line on the other side of the eye: no crossing.
D8_EXTRA_TEST(Sq6CadApparentIntersection) {
  const V3 a0{0, 0, 0}, a1{10, 0, 0}, b0{4, -3, 5}, b1{4, 3, 5}, down{0, 0, -1};
  c2::ApparentHit h = c2::ApparentIntersection(a0, a1, b0, b1, down, false);
  d8test::Check(h.found && Near3(h.on_a, 4, 0, 0) && Near3(h.on_b, 4, 0, 5) && Near(h.ta, 0.4) && Near(h.tb, 0.5) && Near(h.gap, 5.0), "apparent snap: skew segments cross at (4,0,0) / (4,0,5) seen from above, gap 5");
  d8test::Check(!c2::ApparentIntersection(a0, a1, b0, b1, V3{1, 0, 0}, false).found && !c2::ApparentIntersection(a0, a1, b0, b1, V3{0, 1, 0}, false).found && !c2::ApparentIntersection(a0, a1, b0, b1, V3{0, 0, 0}, false).found,
                "apparent snap: seen along an object, or with no view direction, nothing crosses");
  const V3 b2a{4, -3, 5}, b2b{4, -1, 5};
  d8test::Check(!c2::ApparentIntersection(a0, a1, b2a, b2b, down, false).found, "apparent snap: a segment that stops short of the other does not snap");
  h = c2::ApparentIntersection(a0, a1, b2a, b2b, down, true);
  d8test::Check(h.found && Near3(h.on_b, 4, 0, 5) && Near(h.tb, 1.5), "apparent snap (extended): the extension of the short segment would appear to cross at parameter 1.5");
  const V3 a2{3, 0, 0};
  d8test::Check(!c2::ApparentIntersection(a0, a2, b0, b1, down, false).found && c2::ApparentIntersection(a0, a2, b0, b1, down, true).found && Near(c2::ApparentIntersection(a0, a2, b0, b1, down, true).ta, 4.0 / 3.0),
                "apparent snap (extended): the extension of A also counts (parameter 4/3)");
  h = c2::ApparentIntersection(a0, a1, V3{4, -3, 0}, V3{4, 3, 0}, down, false);
  d8test::Check(h.found && Near(h.gap, 0.0) && Near3(h.on_a, 4, 0, 0), "apparent snap: segments that really meet have gap 0");
  h = c2::ApparentIntersection(a0, a1, b0, b1, V3{1, 0, -1}, false);
  d8test::Check(h.found && Near3(h.on_a, 9, 0, 0) && Near3(h.on_b, 4, 0, 5) && Near(h.ta, 0.9) && Near(h.tb, 0.5), "apparent snap: the crossing depends on the view (oblique view along (1,0,-1): x = 9 on A)");
  d8test::Check(!c2::ApparentIntersection(a0, a1, V3{0, 2, 0}, V3{10, 2, 0}, down, true).found, "apparent snap: parallel lines never appear to cross");
  const V3 eye{0, 0, 10};
  h = c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{1, -3, 5}, V3{1, 3, 5}, eye, false);
  d8test::Check(h.found && Near3(h.on_a, 2, 0, 0) && Near3(h.on_b, 1, 0, 5) && Near(h.ta, 0.7) && Near(h.tb, 0.5) && Near(h.gap, std::sqrt(26.0)), "apparent snap (perspective): the sight line from the eye crosses A at (2,0,0) and B at (1,0,5)");
  d8test::Check(!c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{1, -1.5, 5}, V3{1, -1, 5}, eye, false).found &&
                    c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{1, -1.5, 5}, V3{1, -1, 5}, eye, true).found &&
                    !c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{1, -3, 15}, V3{1, 3, 15}, eye, true).found,
                "apparent snap (perspective): extensions count only when asked, and a crossing on the far side of the eye is not seen");
  // H7 hardening. The view direction is only a direction: (0,0,-5) is the same view as (0,0,-1). A segment ending exactly on the other's line (B at x = 10 meets the end of A, parameter 1) is found, one 0.001 beyond it is not (found only with
  // extensions, parameter 1.0001). Two nearly parallel lines (B rises 0.001 over 10, so it meets y = 0 at x = -10000, parameter -1000 on A) are found only when extensions count; exactly parallel ones never.
  h = c2::ApparentIntersection(a0, a1, b0, b1, V3{0, 0, -5}, false);
  d8test::Check(h.found && Near3(h.on_a, 4, 0, 0) && Near(h.ta, 0.4) && Near(h.tb, 0.5) && Near(h.gap, 5.0), "apparent snap: the length of the view direction does not matter");
  h = c2::ApparentIntersection(a0, a1, V3{10, -3, 5}, V3{10, 3, 5}, down, false);
  d8test::Check(h.found && Near(h.ta, 1.0) && Near3(h.on_a, 10, 0, 0) && !c2::ApparentIntersection(a0, a1, V3{10.001, -3, 5}, V3{10.001, 3, 5}, down, false).found && Near(c2::ApparentIntersection(a0, a1, V3{10.001, -3, 5}, V3{10.001, 3, 5}, down, true).ta, 1.0001) &&
                    c2::ApparentIntersection(a0, a1, V3{-0.001, -3, 5}, V3{-0.001, 3, 5}, down, true).found && !c2::ApparentIntersection(a0, a1, V3{-0.001, -3, 5}, V3{-0.001, 3, 5}, down, false).found && c2::ApparentIntersection(a0, a1, V3{0, -3, 5}, V3{0, 3, 5}, down, false).found,
                "apparent snap: a crossing exactly at an end of a segment is found; 0.001 beyond the end is not, unless extensions count");
  // The end of a segment is accepted within 1e-9 in parameter: B at x = 10.000000005 (parameter 1.0000000005) is found, at x = 10.00000002 (1.000000002) it is not. A view direction (0,3,-4) of length 5 is the unit view (0,0.6,-0.8): the line of sight through
  // (x,0,0) is (x, 0.6k, -0.8k); B at z = 5 needs k = -6.25 and then y = -3.75: below B's end at y = -3 (parameter -0.125 on B, found only with extensions); A at x = 4 (parameter 0.4), the points (4,0,0) and (4,-3.75,5), the gap 6.25.
  d8test::Check(c2::ApparentIntersection(a0, a1, V3{10.000000005, -3, 5}, V3{10.000000005, 3, 5}, down, false).found && !c2::ApparentIntersection(a0, a1, V3{10.00000002, -3, 5}, V3{10.00000002, 3, 5}, down, false).found, "apparent snap: a crossing within 1e-9 (in parameter) of the end of a segment is on it, 2e-9 beyond is not");
  h = c2::ApparentIntersection(a0, a1, b0, b1, V3{0, 3, -4}, true);
  d8test::Check(h.found && Near3(h.on_a, 4, 0, 0) && Near3(h.on_b, 4, -3.75, 5) && Near(h.ta, 0.4) && Near(h.tb, -0.125) && Near(h.gap, 6.25) && !c2::ApparentIntersection(a0, a1, b0, b1, V3{0, 3, -4}, false).found, "apparent snap: a view along (0,3,-4) sees the crossing at y = -3.75 on the extension of B");
  const V3 nb0{0, 1, 5}, nb1{10, 1.001, 5};
  d8test::Check(!c2::ApparentIntersection(a0, a1, nb0, nb1, down, false).found && c2::ApparentIntersection(a0, a1, nb0, nb1, down, true).found && Near(c2::ApparentIntersection(a0, a1, nb0, nb1, down, true).ta, -1000.0, 1e-5) && Near(c2::ApparentIntersection(a0, a1, nb0, nb1, down, true).on_a.x, -10000.0, 1e-4),
                "apparent snap: nearly parallel lines meet far away: only with extensions, at parameter -1000 on A");
  // Perspective, more cases. Both lines above the eye (eye (0,0,10); A at z = 20 from (-5,0,20) to (5,0,20); B at z = 25 from (1,-3,25) to (1,3,25)): the ray through (1,0,25) is (1,0,15) per step and reaches z = 20 after 2/3 of a step at (2/3,0,20):
  // parameter (2/3 + 5)/10 = 0.56667 on A, the gap is |(2/3,0,20) - (1,0,25)| = sqrt(1/9 + 25). Lines in one plane through the eye (A at z = 0 and B at z = 5 both in the plane y = 0, which holds the eye) have no common sight line;
  // a line pointing at the eye (from (0,0,0) to (0,0,5), eye (0,0,10)) has no plane through the eye.
  h = c2::ApparentIntersectionPerspective(V3{-5, 0, 20}, V3{5, 0, 20}, V3{1, -3, 25}, V3{1, 3, 25}, eye, false);
  d8test::Check(h.found && Near3(h.on_a, 2.0 / 3, 0, 20) && Near3(h.on_b, 1, 0, 25) && Near(h.ta, (2.0 / 3 + 5) / 10) && Near(h.tb, 0.5) && Near(h.gap, std::sqrt(1.0 / 9 + 25)), "apparent snap (perspective): two lines above the eye cross on a ray going up");
  d8test::Check(!c2::ApparentIntersectionPerspective(V3{-5, 0, 0}, V3{5, 0, 0}, V3{-3, 0, 5}, V3{3, 0, 5}, eye, true).found && !c2::ApparentIntersectionPerspective(V3{0, 0, 0}, V3{0, 0, 5}, V3{1, -3, 5}, V3{1, 3, 5}, eye, true).found &&
                    !c2::ApparentIntersectionPerspective(V3{1, -3, 5}, V3{1, 3, 5}, V3{0, 0, 0}, V3{0, 0, 5}, eye, true).found,
                "apparent snap (perspective): lines in one plane through the eye and a line pointing at the eye have no apparent crossing");
  // Swapping the two objects swaps the points and parameters.
  const c2::ApparentHit sw = c2::ApparentIntersectionPerspective(V3{1, -3, 5}, V3{1, 3, 5}, V3{-5, 0, 0}, V3{5, 0, 0}, eye, false);
  d8test::Check(sw.found && Near3(sw.on_a, 1, 0, 5) && Near3(sw.on_b, 2, 0, 0) && Near(sw.ta, 0.5) && Near(sw.tb, 0.7), "apparent snap (perspective): the order of the two objects only swaps the results");
}

// D8-AUTOCAD-LAYOUT-0017: "Switch the display to a top-down plan view of the current UCS, a named UCS, or the WCS."
// A plan view looks along the negative UCS Z axis with the UCS X to the right and the UCS Y up. With the UCS at (10,20,5) turned 30 degrees about Z, the point origin + 3x + 4y + 2z
// shows at screen (3,4) with depth 2. A UCS tilted 40 degrees about X (y = (0,cos40,sin40), z = (0,-sin40,cos40)) shows 5x + 6y at (5,6) and 2z at depth 2. The WCS plan shows the
// world point (3,4,2) at (3,4), depth 2, and the same point in the turned UCS elsewhere. An unknown name, a UCS whose axes are not unit length or not at right angles, and a
// left-handed one are refused and leave the result alone.
D8_EXTRA_TEST(Sq6CadPlanView) {
  c2::UcsTable t;
  const double c30 = std::cos(Rad(30)), s30 = std::sin(Rad(30)), c40 = std::cos(Rad(40)), s40 = std::sin(Rad(40));
  t.current.origin = {10, 20, 5};
  t.current.x = {c30, s30, 0};
  t.current.y = {-s30, c30, 0};
  t.current.z = {0, 0, 1};
  c2::Ucs tilt;
  tilt.x = {1, 0, 0};
  tilt.y = {0, c40, s40};
  tilt.z = {0, -s40, c40};
  t.named["Elev"] = tilt;
  const V3 p = t.current.origin + 3.0 * t.current.x + 4.0 * t.current.y + 2.0 * t.current.z;
  c2::ViewBasis v;
  d8test::Check(c2::PlanCommand(t, "", v) && Near3(c2::ToScreen(v, p), 3, 4, 2) && Near3(v.toward_viewer, 0, 0, 1) && Near3(v.right, c30, s30, 0) && Near3(v.up, -s30, c30, 0),
                "PLAN: the current UCS shows its X to the right and Y up: the point appears at (3,4) with depth 2");
  d8test::Check(c2::PlanCommand(t, "Current", v) && Near3(c2::ToScreen(v, p), 3, 4, 2), "PLAN: the option Current names the same view");
  const V3 q = 5.0 * tilt.x + 6.0 * tilt.y, r = 2.0 * tilt.z;
  d8test::Check(c2::PlanCommand(t, "elev", v) && Near3(c2::ToScreen(v, q), 5, 6, 0) && Near3(c2::ToScreen(v, r), 0, 0, 2) && Near3(v.toward_viewer, 0, -s40, c40), "PLAN: a named UCS (case does not matter) turns the view to its plane");
  const V3 w{3, 4, 2};
  d8test::Check(c2::PlanCommand(t, "World", v) && Near3(c2::ToScreen(v, w), 3, 4, 2) && c2::PlanCommand(t, "w", v) && Near3(v.target, 0, 0, 0), "PLAN: the WCS shows (3,4,2) at (3,4) with depth 2");
  c2::PlanCommand(t, "", v);
  const V3 other = c2::ToScreen(v, w);
  d8test::Check(!Near(other.x, 3, 1e-6) || !Near(other.y, 4, 1e-6), "PLAN: the same world point shows elsewhere in the turned UCS than in the WCS");
  c2::ViewBasis keep = v;
  c2::UcsTable bad = t;
  bad.current.x = {2, 0, 0};
  d8test::Check(!c2::PlanCommand(t, "nosuch", keep) && !c2::PlanCommand(bad, "", keep) && Near3(keep.right, c30, s30, 0), "PLAN: an unknown name and a UCS with a stretched axis are refused");
  bad = t;
  bad.current.y = {s30, -c30, 0};
  bad.current.x = {c30, s30, 0};  // z = x cross y points down, but z says up: left-handed
  d8test::Check(!c2::UcsValid(bad.current) && !c2::PlanCommand(bad, "", keep) && c2::UcsValid(c2::Ucs()), "PLAN: a left-handed frame is refused, the world frame is valid");
  // H7 hardening. The options C and CURRENT (any case) name the current UCS, W and WORLD the WCS; a bad current UCS does not stop the WCS or a named UCS from working; a named UCS that is itself invalid is refused. The frame test refuses a
  // stretched y or z axis (1.0001 long is already refused), axes not at right angles (x.y, x.z and y.z each non-zero) and accepts the tilted frame.
  c2::ViewBasis vv;
  d8test::Check(c2::PlanCommand(t, "C", vv) && Near3(vv.target, 10, 20, 5) && c2::PlanCommand(t, "c", vv) && c2::PlanCommand(t, "current", vv) && Near3(vv.right, c30, s30, 0) && c2::PlanCommand(t, "WORLD", vv) && Near3(vv.right, 1, 0, 0) && Near3(vv.up, 0, 1, 0) && Near3(vv.toward_viewer, 0, 0, 1) && c2::PlanCommand(t, "world", vv) && c2::PlanCommand(t, "W", vv) && Near3(vv.target, 0, 0, 0),
                "PLAN: C, CURRENT, W and WORLD in any case name the current UCS and the WCS");
  c2::UcsTable bad2 = t;
  bad2.current.x = {2, 0, 0};
  c2::Ucs broken = tilt;
  broken.z = {0, 0, 1};  // x.z = 0 and y.z = s40 not 0: not at right angles
  bad2.named["Broken"] = broken;
  d8test::Check(!c2::PlanCommand(bad2, "", vv) && !c2::PlanCommand(bad2, "Current", vv) && c2::PlanCommand(bad2, "World", vv) && c2::PlanCommand(bad2, "Elev", vv) && Near3(c2::ToScreen(vv, 5.0 * tilt.x + 6.0 * tilt.y), 5, 6, 0) && !c2::PlanCommand(bad2, "Broken", vv) && !c2::PlanCommand(bad2, "BROKEN", vv),
                "PLAN: a bad current UCS does not stop the WCS or a named UCS; an invalid named UCS is refused");
  c2::Ucs u1;
  u1.x = {1.0001, 0, 0};
  c2::Ucs u2;
  u2.y = {0, 2, 0};
  c2::Ucs u3;
  u3.z = {0, 0, 0.5};
  c2::Ucs u4;
  u4.y = {std::sqrt(0.5), std::sqrt(0.5), 0};  // x.y = 0.707
  c2::Ucs u5;
  u5.x = {std::sqrt(0.5), 0, std::sqrt(0.5)};  // x.z = 0.707
  c2::Ucs u6;
  u6.y = {0, std::sqrt(0.5), std::sqrt(0.5)};  // y.z = 0.707
  c2::Ucs u7;
  u7.x = {0, 1, 0}; u7.y = {1, 0, 0}; u7.z = {0, 0, 1};  // unit and at right angles but x cross y points down
  d8test::Check(!c2::UcsValid(u1) && !c2::UcsValid(u2) && !c2::UcsValid(u3) && !c2::UcsValid(u4) && !c2::UcsValid(u5) && !c2::UcsValid(u6) && !c2::UcsValid(u7) && c2::UcsValid(tilt) && c2::UcsValid(t.current), "PLAN: stretched, skewed and left-handed frames are refused, the turned and tilted frames are valid");
  // The plan view of a tilted UCS puts a point 3 along x, 4 along y and 2 along z of the UCS at (3,4) with depth 2 whatever its origin: UCS origin (1,-2,3) with the tilted axes.
  c2::UcsTable t3;
  t3.current = tilt;
  t3.current.origin = {1, -2, 3};
  const V3 pt = t3.current.origin + 3.0 * tilt.x + 4.0 * tilt.y + 2.0 * tilt.z;
  d8test::Check(c2::PlanCommand(t3, "", vv) && Near3(c2::ToScreen(vv, pt), 3, 4, 2) && Near3(c2::ToScreen(vv, t3.current.origin), 0, 0, 0) && Near3(vv.toward_viewer, 0, -s40, c40) && Near3(vv.up, 0, c40, s40),
                "PLAN: an offset tilted UCS shows its own (3,4) with depth 2 and its origin at (0,0,0)");
}

// D8-AUTOCAD-DIM-0037: "Support slanting the extension lines of a linear dimension to an oblique angle measured from the UCS X axis, via the DIMEDIT Oblique option."
// A horizontal dimension of p0 = (0,0), p1 = (10,2) with its line through (0,5). Extension lines slanted by alpha reach the line y = 5 at x = 5/tan(alpha) from p0 and 10 + 3/tan(alpha) from
// p1. alpha = 60: 2.88675 and 11.73205 (drawn length 8.8453); 45: 5 and 13 (8); 135: -5 and 7 (12); 90 leaves them vertical: 0 and 10 (10). The measured value is the
// horizontal distance, 10, whatever the slant. Each extension line leaves its point at alpha from the X axis. alpha = 0 or 180 would run along the dimension line and is refused.
// A vertical dimension (direction 90) of (0,0)-(2,10) with its line at x = 5 and alpha = 45: feet (5,5) and (5,13), drawn 8, measured 10.
D8_EXTRA_TEST(Sq6CadDimeditOblique) {
  const c2::P2 p0{0, 0}, p1{10, 2}, lp{0, 5};
  c2::ObliqueDim o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 60);
  d8test::Check(o.ok && Near(o.foot0.x, 5 / std::tan(Rad(60))) && Near(o.foot0.y, 5) && Near(o.foot1.x, 10 + 3 / std::tan(Rad(60))) && Near(o.foot1.y, 5) && Near(o.drawn, 8.8453, 1e-4) && Near(o.measured, 10),
                "DIMEDIT Oblique 60: feet at x = 2.88675 and 11.73205, drawn 8.8453, measured 10");
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 45);
  d8test::Check(o.ok && Near(o.foot0.x, 5) && Near(o.foot1.x, 13) && Near(o.drawn, 8) && Near(o.measured, 10), "DIMEDIT Oblique 45: feet at 5 and 13, drawn 8");
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 135);
  d8test::Check(o.ok && Near(o.foot0.x, -5) && Near(o.foot1.x, 7) && Near(o.drawn, 12) && Near(o.measured, 10), "DIMEDIT Oblique 135: feet at -5 and 7, drawn 12");
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 90);
  d8test::Check(o.ok && Near(o.foot0.x, 0) && Near(o.foot1.x, 10) && Near(o.drawn, 10), "DIMEDIT Oblique 90: the extension lines stay perpendicular");
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 60);
  const double ang0 = std::atan2(o.foot0.y - p0.y, o.foot0.x - p0.x) * 180 / c2::kPi, ang1 = std::atan2(o.foot1.y - p1.y, o.foot1.x - p1.x) * 180 / c2::kPi;
  d8test::Check(Near(ang0, 60, 1e-9) && Near(ang1, 60, 1e-9), "DIMEDIT Oblique: both extension lines leave their points at 60 degrees from the X axis");
  d8test::Check(!c2::ObliqueLinearDimension(p0, p1, lp, 0, 0).ok && !c2::ObliqueLinearDimension(p0, p1, lp, 0, 180).ok && !c2::ObliqueLinearDimension(p0, p1, lp, 90, 90).ok,
                "DIMEDIT Oblique: extension lines parallel to the dimension line are refused");
  o = c2::ObliqueLinearDimension({0, 0}, {2, 10}, {5, 0}, 90, 45);
  d8test::Check(o.ok && Near(o.foot0.x, 5) && Near(o.foot0.y, 5) && Near(o.foot1.x, 5) && Near(o.foot1.y, 13) && Near(o.drawn, 8) && Near(o.measured, 10), "DIMEDIT Oblique 45 on a vertical dimension: feet (5,5) and (5,13), drawn 8, measured 10");
  // H7 hardening. Reversed order, p0 = (10,2) and p1 = (0,0): the feet follow their own points: foot0 from p0 at 45 degrees reaches y = 5 at x = 10 + 3 = 13, foot1 at x = 5; the measured value is still 10. An angle of 225 slants like 45 and 315 like
  // 135 (the same lines). A vertical dimension of (0,0)-(2,10) at x = 5 with oblique 120: the line from (0,0) at 120 degrees meets x = 5 at y = 5 tan120 = -8.66025, from (2,10) at y = 10 + 3 tan120 = 4.80385. A slant of 0.01 degree is
  // accepted (feet 5/tan(0.01 deg) = 28647.9 away, relative error 1e-9) while 0.0 is refused.
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 60);
  d8test::Check(Near(o.foot0.z, 0) && Near(o.foot1.z, 0), "DIMEDIT Oblique: the feet lie in the UCS plane (z = 0)");
  o = c2::ObliqueLinearDimension({10, 2}, {0, 0}, lp, 0, 45);
  d8test::Check(o.ok && Near(o.foot0.x, 13) && Near(o.foot0.y, 5) && Near(o.foot1.x, 5) && Near(o.foot1.y, 5) && Near(o.measured, 10) && Near(o.drawn, 8), "DIMEDIT Oblique: the feet follow their own points when the points are given right to left");
  const c2::ObliqueDim o45 = c2::ObliqueLinearDimension(p0, p1, lp, 0, 45), o225 = c2::ObliqueLinearDimension(p0, p1, lp, 0, 225), o135 = c2::ObliqueLinearDimension(p0, p1, lp, 0, 135), o315 = c2::ObliqueLinearDimension(p0, p1, lp, 0, 315);
  d8test::Check(o225.ok && Near(o225.foot0.x, o45.foot0.x) && Near(o225.foot1.x, o45.foot1.x) && o315.ok && Near(o315.foot0.x, o135.foot0.x) && Near(o315.foot1.x, o135.foot1.x) && Near(o315.drawn, 12), "DIMEDIT Oblique: 225 degrees slants like 45 and 315 like 135");
  o = c2::ObliqueLinearDimension({0, 0}, {2, 10}, {5, 0}, 90, 120);
  d8test::Check(o.ok && Near(o.foot0.x, 5) && Near(o.foot0.y, -8.660254037844386) && Near(o.foot1.x, 5) && Near(o.foot1.y, 4.803847577293368) && Near(o.measured, 10) && Near(o.drawn, 13.464101615137754),
                "DIMEDIT Oblique 120 on a vertical dimension: feet (5,-8.66025) and (5,4.80385), drawn 13.4641, measured 10");
  o = c2::ObliqueLinearDimension(p0, p1, lp, 0, 0.01);
  d8test::Check(o.ok && Near(o.foot0.x / (5 / std::tan(Rad(0.01))), 1.0, 1e-9) && Near(o.foot0.y, 5) && !c2::ObliqueLinearDimension(p0, p1, lp, 0, 0.0).ok,
                "DIMEDIT Oblique: a slant of 0.01 degree is accepted (a very long extension line), 0 is refused");
}

// D8-AUTOCAD-MODIFY-0014: "Create polar arrays (associative or independent) about a center point or a two-point axis, with item count, angle between, fill angle, rows, levels and
// an option to rotate items."
// The original at (10,0,0), centre at the origin. 4 items over 360: 90 apart: (10,0), (0,10), (-10,0), (0,-10). 5 items over 180: 45 apart: (10,0), (7.0711,7.0711), (0,10), (-7.0711,7.0711),
// (-10,0). 3 items with 30 between: 0, 30, 60. Fill -180 with 3 items: (10,0), (0,-10), (-10,0). 2 rows 5 apart: the second row has radius 15; 2 levels 3 apart add z = 3: 4 x 2 x 2 = 16 items.
// Items rotate with the array (0, 90, 180, 270 degrees) unless rotation is switched off (0). About the Y axis through the origin, 90 degrees turns (10,0,0) to (0,0,-10) (right-hand rule:
// x -> -z), then (-10,0,0), (0,0,10). Centre (5,5), original (15,5): (15,5), (5,15), (-5,5), (5,-5). A vertical axis through (1,1): 2 items over 180 turn (4,1,0) to (-2,1,0).
// Associative: count 4 -> 6 re-evaluates (60 degrees: second item at (5, 8.66025)), moving the original to (20,0,0) moves every item (fourth item at (-20,0,0)); an independent array keeps
// its items and refuses edits. Refused: count 0, zero rows, a zero angle, coincident axis points, rows for an original on the axis.
D8_EXTRA_TEST(Sq6CadArrayPolar) {
  c2::PolarSpec sp;
  sp.count = 4;
  const V3 base{10, 0, 0};
  auto items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 4 && Near3(items[0].pos, 10, 0, 0) && Near3(items[1].pos, 0, 10, 0) && Near3(items[2].pos, -10, 0, 0) && Near3(items[3].pos, 0, -10, 0) && Near(items[1].rot_deg, 90) && Near(items[3].rot_deg, 270),
                "ARRAYPOLAR: 4 items over 360 degrees sit 90 degrees apart and rotate with the array");
  sp.count = 5;
  sp.fill_deg = 180;
  items = c2::PolarArray(base, sp);
  const double h = 10 * std::sqrt(0.5);
  d8test::Check(items.size() == 5 && Near3(items[1].pos, h, h, 0) && Near3(items[2].pos, 0, 10, 0) && Near3(items[3].pos, -h, h, 0) && Near3(items[4].pos, -10, 0, 0), "ARRAYPOLAR: 5 items over 180 degrees are 45 degrees apart");
  sp.count = 3;
  sp.has_between = true;
  sp.between_deg = 30;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 3 && Near3(items[1].pos, 10 * std::cos(Rad(30)), 5, 0) && Near3(items[2].pos, 5, 10 * std::sin(Rad(60)), 0), "ARRAYPOLAR: 3 items with 30 degrees between them");
  sp = c2::PolarSpec();
  sp.count = 3;
  sp.fill_deg = -180;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 3 && Near3(items[1].pos, 0, -10, 0) && Near3(items[2].pos, -10, 0, 0), "ARRAYPOLAR: a negative fill angle goes clockwise");
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.rows = 2;
  sp.row_distance = 5;
  sp.levels = 2;
  sp.level_distance = 3;
  items = c2::PolarArray(base, sp);
  bool row2 = false, lev2 = false;
  for (const auto& it : items) {
    if (it.row == 1 && it.k == 1 && it.level == 0) row2 = Near3(it.pos, 0, 15, 0);
    if (it.row == 0 && it.k == 0 && it.level == 1) lev2 = Near3(it.pos, 10, 0, 3);
  }
  d8test::Check(items.size() == 16 && row2 && lev2, "ARRAYPOLAR: 2 rows 5 apart (radius 15) and 2 levels 3 apart give 16 items");
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.rotate_items = false;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 4 && Near(items[1].rot_deg, 0) && Near(items[3].rot_deg, 0) && Near3(items[1].pos, 0, 10, 0), "ARRAYPOLAR: with item rotation off the items keep their orientation");
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.use_axis = true;
  sp.axis_a = {0, 0, 0};
  sp.axis_b = {0, 1, 0};
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 4 && Near3(items[1].pos, 0, 0, -10) && Near3(items[2].pos, -10, 0, 0) && Near3(items[3].pos, 0, 0, 10), "ARRAYPOLAR: about the Y axis (two-point axis) 90 degrees turns (10,0,0) to (0,0,-10)");
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.centre = {5, 5, 0};
  items = c2::PolarArray({15, 5, 0}, sp);
  d8test::Check(items.size() == 4 && Near3(items[1].pos, 5, 15, 0) && Near3(items[2].pos, -5, 5, 0) && Near3(items[3].pos, 5, -5, 0), "ARRAYPOLAR: about a centre point (5,5)");
  sp = c2::PolarSpec();
  sp.count = 2;
  sp.fill_deg = 180;
  sp.use_axis = true;
  sp.axis_a = {1, 1, 0};
  sp.axis_b = {1, 1, 5};
  items = c2::PolarArray({4, 1, 0}, sp);
  d8test::Check(items.size() == 2 && Near3(items[1].pos, -2, 1, 0), "ARRAYPOLAR: a vertical axis through (1,1) turns (4,1,0) to (-2,1,0)");
  // Associative or independent.
  sp = c2::PolarSpec();
  sp.count = 4;
  c2::PolarArrayObject assoc(base, sp, true), indep(base, sp, false);
  d8test::Check(assoc.items().size() == 4 && assoc.SetCount(6) && assoc.items().size() == 6 && Near3(assoc.items()[1].pos, 5, 10 * std::sin(Rad(60)), 0), "ARRAYPOLAR: an associative array re-evaluates when the count changes (6 items, 60 degrees apart)");
  d8test::Check(assoc.MoveBase({20, 0, 0}) && Near3(assoc.items()[3].pos, -20, 0, 0) && !assoc.SetCount(0) && assoc.items().size() == 6, "ARRAYPOLAR: moving the original moves every item; an invalid count is refused and changes nothing");
  d8test::Check(!indep.associative() && !indep.SetCount(6) && !indep.MoveBase({20, 0, 0}) && !indep.SetFill(180) && !indep.SetRows(2, 5) && indep.items().size() == 4 && Near3(indep.items()[2].pos, -10, 0, 0), "ARRAYPOLAR: an independent array refuses edits and keeps its items");
  assoc.Detach();
  d8test::Check(!assoc.SetCount(3) && assoc.items().size() == 6 && !assoc.SetFill(90) && !assoc.SetRows(2, 1) && !assoc.MoveBase({1, 2, 3}), "ARRAYPOLAR: a detached array no longer follows its definition");
  // A refused edit does not change the definition: after SetCount(0) fails the array still has its 4 items and a later SetFill(180) re-spreads those 4 (60 degrees apart).
  {
    c2::PolarSpec rs;
    rs.count = 4;
    c2::PolarArrayObject ra(base, rs, true);
    d8test::Check(!ra.SetCount(0) && ra.items().size() == 4 && ra.SetFill(180) && ra.items().size() == 4 && Near3(ra.items()[1].pos, 10 * std::cos(Rad(60)), 10 * std::sin(Rad(60)), 0) && Near3(ra.items()[3].pos, -10, 0, 0), "ARRAYPOLAR: a refused edit leaves the definition as it was");
  }
  // Refusals.
  std::string err;
  c2::PolarSpec bad;
  bad.count = 0;
  const bool a = c2::PolarArray(base, bad, &err).empty();
  bad = c2::PolarSpec();
  bad.rows = 0;
  const bool b = c2::PolarArray(base, bad).empty();
  bad = c2::PolarSpec();
  bad.fill_deg = 0;
  const bool c = c2::PolarArray(base, bad).empty();
  bad = c2::PolarSpec();
  bad.use_axis = true;
  const bool d = c2::PolarArray(base, bad).empty();
  bad = c2::PolarSpec();
  bad.rows = 2;
  bad.row_distance = 1;
  const bool e = c2::PolarArray({0, 0, 0}, bad).empty();
  d8test::Check(a && b && c && d && e && !err.empty(), "ARRAYPOLAR: count 0, zero rows, a zero angle, a degenerate axis and rows for an original on the axis are refused");
  // H7 hardening. A full circle drawn clockwise: 4 items over -360 are 90 degrees apart clockwise, so the second is (0,-10) and the last (0,10) (not back on the original). 3 items with -30 between: 0, -30, -60 degrees. A single item is the
  // original itself; an original on the axis with a single row is allowed (every item stays on the axis); zero levels, a zero angle between items and a negative count are refused.
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.fill_deg = -360;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 4 && Near3(items[1].pos, 0, -10, 0) && Near3(items[2].pos, -10, 0, 0) && Near3(items[3].pos, 0, 10, 0) && Near(items[3].rot_deg, -270), "ARRAYPOLAR: a full circle clockwise (-360) puts the items 90 degrees apart clockwise");
  sp = c2::PolarSpec();
  sp.count = 3;
  sp.has_between = true;
  sp.between_deg = -30;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 3 && Near3(items[1].pos, 10 * std::cos(Rad(30)), -5, 0) && Near3(items[2].pos, 5, -10 * std::sin(Rad(60)), 0) && Near(items[2].rot_deg, -60), "ARRAYPOLAR: a negative angle between goes clockwise");
  sp = c2::PolarSpec();
  sp.count = 1;
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 1 && Near3(items[0].pos, 10, 0, 0) && Near(items[0].rot_deg, 0), "ARRAYPOLAR: a single item is the original");
  sp = c2::PolarSpec();
  sp.count = 3;
  items = c2::PolarArray({0, 0, 0}, sp);
  d8test::Check(items.size() == 3 && Near3(items[1].pos, 0, 0, 0) && Near3(items[2].pos, 0, 0, 0), "ARRAYPOLAR: an original on the axis with a single row is allowed");
  c2::PolarSpec bad2;
  bad2.levels = 0;
  c2::PolarSpec between0;
  between0.has_between = true;
  between0.between_deg = 0;
  c2::PolarSpec neg;
  neg.count = -2;
  std::string e_lv, e_rw, e_bt, e_ng;
  c2::PolarSpec rows0;
  rows0.rows = 0;
  d8test::Check(c2::PolarArray(base, bad2, &e_lv).empty() && !e_lv.empty() && c2::PolarArray(base, rows0, &e_rw).empty() && !e_rw.empty() && c2::PolarArray(base, between0, &e_bt).empty() && !e_bt.empty() && c2::PolarArray(base, neg, &e_ng).empty() && !e_ng.empty(),
                "ARRAYPOLAR: zero levels, zero rows, a zero angle between items and a negative count are refused with a reason");
  // A tilted two-point axis from (0,0,0) to (0,3,4), unit (0,0.6,0.8); the original (10,0,0) is square to it. 3 items over 180 (90 apart), rows 5 apart, levels 3 apart. By Rodrigues' formula with the right-hand rule item k = 1 of the first row
  // is (au x v) = (0,0.6,0.8) x (10,0,0) = (0,8,-6); the second row starts 5 further out along x: (15,0,0), its item 1 is (0,12,-9). A second level moves every item 3 along the axis first: (10,0,0) -> (10,1.8,2.4), and item 1 of it is
  // (0,8,-6) + 3 (0,0.6,0.8) rotated... = (0,9.8,-3.6) (the axial part (0,1.8,2.4) is kept, the radial part (10,0,0) turns to (0,8,-6)).
  sp = c2::PolarSpec();
  sp.count = 3;
  sp.fill_deg = 180;
  sp.rows = 2;
  sp.row_distance = 5;
  sp.levels = 2;
  sp.level_distance = 3;
  sp.use_axis = true;
  sp.axis_a = {0, 0, 0};
  sp.axis_b = {0, 3, 4};
  items = c2::PolarArray(base, sp);
  auto pick = [&](int level, int row, int k) {
    for (const auto& it : items) if (it.level == level && it.row == row && it.k == k) return it.pos;
    return V3{1e9, 1e9, 1e9};
  };
  d8test::Check(items.size() == 12 && Near3(pick(0, 0, 1), 0, 8, -6) && Near3(pick(0, 0, 2), -10, 0, 0) && Near3(pick(0, 1, 0), 15, 0, 0) && Near3(pick(0, 1, 1), 0, 12, -9) && Near3(pick(1, 0, 0), 10, 1.8, 2.4) && Near3(pick(1, 0, 1), 0, 9.8, -3.6) && Near3(pick(1, 0, 2), -10, 1.8, 2.4) && Near3(pick(1, 1, 1), 0, 13.8, -6.6),
                "ARRAYPOLAR: rows and levels about a tilted axis (right-hand rule, levels along the axis, rows outward)");
  // The axis direction decides the sense: from (0,1,0) to (0,0,0) the turn is clockwise seen along +y, so (10,0,0) goes to (0,0,10) first.
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.use_axis = true;
  sp.axis_a = {0, 1, 0};
  sp.axis_b = {0, 0, 0};
  items = c2::PolarArray(base, sp);
  d8test::Check(items.size() == 4 && Near3(items[1].pos, 0, 0, 10) && Near3(items[3].pos, 0, 0, -10), "ARRAYPOLAR: reversing the two axis points reverses the sense of the turn");
  // About a centre the height of the original is kept: (15,5,7) about the vertical axis through (5,5) goes to (5,15,7).
  sp = c2::PolarSpec();
  sp.count = 4;
  sp.centre = {5, 5, 0};
  items = c2::PolarArray({15, 5, 7}, sp);
  d8test::Check(items.size() == 4 && Near3(items[1].pos, 5, 15, 7) && Near3(items[2].pos, -5, 5, 7), "ARRAYPOLAR: items about a centre keep the height of the original");
  // Associative edits: SetFill on an array made with an angle between: 3 items 30 apart refilled over 180 are 90 apart ((10,0), (0,10), (-10,0)); SetRows(2, 5) makes a second row (radius 15) and SetRows(0, 5) / SetFill(0) are refused
  // and change nothing; a count that does not fit is refused.
  {
    c2::PolarSpec bs;
    bs.count = 3;
    bs.has_between = true;
    bs.between_deg = 30;
    c2::PolarArrayObject ao(base, bs, true);
    d8test::Check(ao.items().size() == 3 && Near3(ao.items()[1].pos, 10 * std::cos(Rad(30)), 5, 0) && ao.SetFill(180) && ao.items().size() == 3 && Near3(ao.items()[1].pos, 0, 10, 0) && Near3(ao.items()[2].pos, -10, 0, 0), "ARRAYPOLAR: an associative array refilled over 180 degrees spreads its 3 items 90 degrees apart");
    d8test::Check(ao.SetRows(2, 5) && ao.items().size() == 6 && Near3(ao.items()[4].pos, 0, 15, 0) && !ao.SetRows(0, 5) && ao.items().size() == 6 && !ao.SetFill(0) && Near3(ao.items()[1].pos, 0, 10, 0) && ao.items().size() == 6, "ARRAYPOLAR: an associative array gets a second row of radius 15; invalid rows or fill are refused and change nothing");
  }
}

// D8-AUTOCAD-EXPRESS-0073: "TSCALE ... scale text, mtext, attributes and attribute definitions by factor or to a final height, relative to existing or chosen justification point."
// A left-bottom text at (10,5), height 2, box width 6. Scaling by 2 about its own point: still at (10,5), height 4, width 12. About the middle centre of the box (13,6): the new
// insertion point is (13,6) + 2 ((10,5) - (13,6)) = (7,4); the new box (7,4)-(19,8) has the same centre (13,6). Turned 90 degrees the box centre is at ins + R90 (3,1) = (10-1, 5+3) = (9,8), and the
// new insertion point (9,8) + 2 ((10,5) - (9,8)) = (11,2). A centre-justified text at (0,0), width 4, height 2 scaled by 0.5 about its top-left corner (-2,1) moves to (-1,0.5) and keeps that corner.
// Scaling about the bottom-right corner of the left-bottom text: corner (16,5) stays, the new insertion point is (4,5). To a final height 5 from 2 is the factor 2.5. The same holds for all four kinds.
// A factor that is not positive or not finite, a final height of 0, and a text of zero height scaled to a height are refused and change nothing.
D8_EXTRA_TEST(Sq6CadTscale) {
  c2::TextEntity t;
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  d8test::Check(c2::ScaleText(t, 2.0) && Near(t.ins.x, 10) && Near(t.ins.y, 5) && Near(t.height, 4) && Near(t.width, 12), "TSCALE: factor 2 about the existing point keeps the insertion point");
  t = c2::TextEntity();
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  c2::TextAnchor mc;
  mc.existing = false;
  mc.h = 1;
  mc.v = 1;
  d8test::Check(c2::ScaleText(t, 2.0, mc) && Near(t.ins.x, 7) && Near(t.ins.y, 4) && Near(t.height, 4) && Near(t.width, 12) && Near(t.ins.x + t.width / 2, 13) && Near(t.ins.y + t.height / 2, 6), "TSCALE: factor 2 about the middle centre: insertion point (7,4), box centre stays (13,6)");
  t = c2::TextEntity();
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  t.rot_deg = 90;
  d8test::Check(c2::ScaleText(t, 2.0, mc) && Near(t.ins.x, 11) && Near(t.ins.y, 2), "TSCALE: a text turned 90 degrees scales about its box centre: insertion point (11,2)");
  c2::TextEntity cj;
  cj.ins = {0, 0};
  cj.width = 4;
  cj.height = 2;
  cj.just_h = 1;
  cj.just_v = 1;
  c2::TextAnchor tl;
  tl.existing = false;
  tl.h = 0;
  tl.v = 2;
  d8test::Check(c2::ScaleText(cj, 0.5, tl) && Near(cj.ins.x, -1) && Near(cj.ins.y, 0.5) && Near(cj.width, 2) && Near(cj.height, 1) && Near(cj.ins.x - cj.width / 2, -2) && Near(cj.ins.y + cj.height / 2, 1),
                "TSCALE: a centre-justified text scaled by 0.5 about its top-left corner keeps the corner (-2,1)");
  t = c2::TextEntity();
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  c2::TextAnchor br;
  br.existing = false;
  br.h = 2;
  br.v = 0;
  d8test::Check(c2::ScaleText(t, 2.0, br) && Near(t.ins.x, 4) && Near(t.ins.y, 5) && Near(t.ins.x + t.width, 16), "TSCALE: about the bottom-right corner (16,5), the new insertion point is (4,5)");
  t = c2::TextEntity();
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  d8test::Check(c2::ScaleTextToHeight(t, 5.0) && Near(t.height, 5) && Near(t.width, 15) && Near(t.ins.x, 10), "TSCALE: to a final height 5 from 2 is the factor 2.5");
  bool kinds = true;
  for (c2::TextKind k : {c2::TextKind::Text, c2::TextKind::MText, c2::TextKind::Attribute, c2::TextKind::AttributeDefinition}) {
    c2::TextEntity e;
    e.kind = k;
    e.ins = {1, 1};
    e.height = 0.2;
    e.width = 3;
    kinds = kinds && c2::ScaleText(e, 10.0) && Near(e.height, 2.0) && Near(e.width, 30);
  }
  d8test::Check(kinds, "TSCALE: text, mtext, attributes and attribute definitions scale alike");
  t = c2::TextEntity();
  t.ins = {10, 5};
  t.height = 2;
  t.width = 6;
  const bool r1 = !c2::ScaleText(t, 0) && !c2::ScaleText(t, -1) && !c2::ScaleText(t, std::nan("")) && !c2::ScaleTextToHeight(t, 0);
  c2::TextEntity zero;
  zero.height = 0;
  d8test::Check(r1 && !c2::ScaleTextToHeight(zero, 5) && Near(t.height, 2) && Near(t.width, 6) && Near(t.ins.x, 10), "TSCALE: a zero or negative factor, a zero final height and a zero-height text are refused and change nothing");
  // H7 hardening. A right-top justified text (insertion point at the top-right of its box) of width 6 and height 2 at (10,5) scaled by 2 about the bottom-left corner of its box: that corner is (10,5) - (6,2) = (4,3); the new insertion point is
  // (4,3) + 2 ((10,5) - (4,3)) = (16,7). A bottom-left text turned 30 degrees scaled by 2 about the bottom-right corner (ins + 6 (cos30, sin30) = (15.19615, 8)): the new insertion point is ins - 6 (cos30, sin30) = (4.80385, 2). Scaling keeps
  // the rotation, the justification and the kind. A final height of 5 about the box centre of a turned text; a negative final height and infinity are refused.
  {
    c2::TextEntity rt;
    rt.ins = {10, 5};
    rt.height = 2;
    rt.width = 6;
    rt.just_h = 2;
    rt.just_v = 2;
    c2::TextAnchor bl;
    bl.existing = false;
    bl.h = 0;
    bl.v = 0;
    d8test::Check(c2::ScaleText(rt, 2.0, bl) && Near(rt.ins.x, 16) && Near(rt.ins.y, 7) && Near(rt.height, 4) && Near(rt.width, 12) && rt.just_h == 2 && rt.just_v == 2, "TSCALE: a right-top justified text scaled about its bottom-left corner (4,3): insertion point (16,7)");
    // Left-top and right-bottom justification about the bottom-left corner (10,3) and (4,5): the insertion point (10,5) is 2 above the corner, so the new one is (10,7); for right-bottom the corner is 6 left of it: (4,5) + 2 (6,0) = (16,5).
    c2::TextEntity lt, rb;
    lt.ins = rb.ins = {10, 5};
    lt.height = rb.height = 2;
    lt.width = rb.width = 6;
    lt.just_h = 0; lt.just_v = 2;
    rb.just_h = 2; rb.just_v = 0;
    d8test::Check(c2::ScaleText(lt, 2.0, bl) && Near(lt.ins.x, 10) && Near(lt.ins.y, 7) && c2::ScaleText(rb, 2.0, bl) && Near(rb.ins.x, 16) && Near(rb.ins.y, 5), "TSCALE: left-top and right-bottom justified texts keep their bottom-left corner when scaled about it");
    c2::TextEntity rot;
    rot.kind = c2::TextKind::Attribute;
    rot.ins = {10, 5};
    rot.height = 2;
    rot.width = 6;
    rot.rot_deg = 30;
    c2::TextAnchor bright;
    bright.existing = false;
    bright.h = 2;
    bright.v = 0;
    d8test::Check(c2::ScaleText(rot, 2.0, bright) && Near(rot.ins.x, 10 - 6 * std::cos(Rad(30))) && Near(rot.ins.y, 5 - 6 * std::sin(Rad(30))) && Near(rot.rot_deg, 30) && rot.kind == c2::TextKind::Attribute && Near(rot.height, 4),
                  "TSCALE: a text turned 30 degrees scaled about its bottom-right corner keeps the corner; rotation and kind are kept");
    c2::TextEntity fh = rot;
    fh.ins = {10, 5};
    fh.height = 2;
    fh.width = 6;
    c2::TextAnchor mid;
    mid.existing = false;
    mid.h = 1;
    mid.v = 1;
    // centre of the box: ins + R30 (3,1) = (10 + 3 c - s, 5 + 3 s + c) with c = cos30, s = 0.5.
    const double cx = 10 + 3 * std::cos(Rad(30)) - 0.5, cy = 5 + 3 * 0.5 + std::cos(Rad(30));
    d8test::Check(c2::ScaleTextToHeight(fh, 5.0, mid) && Near(fh.height, 5) && Near(fh.width, 15) && Near(fh.ins.x, cx + 2.5 * (10 - cx)) && Near(fh.ins.y, cy + 2.5 * (5 - cy)), "TSCALE: to a final height about the box centre of a turned text");
    const c2::TextEntity keep = fh;
    d8test::Check(!c2::ScaleTextToHeight(fh, -3.0) && !c2::ScaleText(fh, INFINITY) && !c2::ScaleText(fh, -INFINITY) && Near(fh.height, keep.height) && Near(fh.ins.x, keep.ins.x), "TSCALE: a negative final height and an infinite factor are refused and change nothing");
    // A factor of 1 changes nothing; a small factor 0.001 is accepted.
    c2::TextEntity one = keep;
    d8test::Check(c2::ScaleText(one, 1.0, mid) && Near(one.ins.x, keep.ins.x) && Near(one.height, keep.height) && c2::ScaleText(one, 0.001) && Near(one.height, keep.height * 0.001), "TSCALE: a factor of 1 changes nothing, a factor of 0.001 is accepted");
  }
}

// D8-AUTOCAD-CONSTR-0007: "Provide a horizontal constraint that forces a line, or two constraint points, to run level with the X direction of the active UCS."
// UCS turned 30 degrees. The world-horizontal line (0,0)-(10,0) is at -30 degrees to the UCS X. With its first end fixed it swings about it to length 10 along the UCS X: the other end becomes
// (10 cos30, 10 sin30) = (8.66025, 5). With the second end fixed, the line (2,3)-(7,9) (UCS angle 0) keeps b and a becomes (7 - sqrt(61), 9) = (-0.81025, 9): the free end stays on its side.
// Two points (1,1) and (5,7) with the UCS at 0: the second moves to (5,1). In the turned UCS the second moves along the UCS Y direction until the line is parallel to the UCS X: the cross
// product of the new direction and the UCS X vanishes while the UCS-X coordinate of the second point is kept. Dragging an end of a constrained line follows the target only along the UCS X
// direction: end 1 dragged to (12,5) lands at (12,0), end 0 dragged to (-3,7) at (-3,0); an unconstrained line follows the target. Refused: a zero-length line and an end other than 0 or 1.
D8_EXTRA_TEST(Sq6CadHorizontalConstraint) {
  c2::Ucs2 u30;
  u30.angle_deg = 30;
  c2::P2 a{0, 0}, b{10, 0};
  d8test::Check(c2::ApplyHorizontalLine(a, b, u30, 0) && Near(a.x, 0) && Near(a.y, 0) && Near(b.x, 10 * std::cos(Rad(30))) && Near(b.y, 5) && Near(std::hypot(b.x - a.x, b.y - a.y), 10), "GCHORIZONTAL: the line turns about its fixed end to the UCS X direction, length kept");
  a = {2, 3};
  b = {7, 9};
  c2::Ucs2 u0;
  d8test::Check(c2::ApplyHorizontalLine(a, b, u0, 1) && Near(b.x, 7) && Near(b.y, 9) && Near(a.x, 7 - std::sqrt(61.0)) && Near(a.y, 9), "GCHORIZONTAL: with the second end fixed the first end moves to (7 - sqrt 61, 9)");
  c2::P2 f{1, 1}, s{5, 7};
  d8test::Check(c2::ApplyHorizontalPoints(f, s, u0) && Near(s.x, 5) && Near(s.y, 1) && Near(f.y, 1), "GCHORIZONTAL: the second of two points moves to the height of the first");
  f = {1, 1};
  s = {5, 7};
  const c2::P2 s_local_before = c2::ToLocal(u30, s);
  c2::ApplyHorizontalPoints(f, s, u30);
  const double dx = s.x - f.x, dy = s.y - f.y;
  d8test::Check(Near(dx * std::sin(Rad(30)) - dy * std::cos(Rad(30)), 0, 1e-12) && Near(c2::ToLocal(u30, s).x, s_local_before.x, 1e-12) && !Near(s.y, f.y, 1e-3), "GCHORIZONTAL: in a turned UCS the two points end up level with the UCS X, not with the world X");
  c2::HorizontalLine hl;
  hl.a = {0, 0};
  hl.b = {10, 0};
  d8test::Check(hl.Drag(1, {12, 5}) && Near(hl.b.x, 12) && Near(hl.b.y, 0) && hl.Drag(0, {-3, 7}) && Near(hl.a.x, -3) && Near(hl.a.y, 0), "GCHORIZONTAL: dragging an end of a constrained line follows the target along X only");
  c2::HorizontalLine free_line = hl;
  free_line.constrained = false;
  d8test::Check(free_line.Drag(1, {12, 5}) && Near(free_line.b.y, 5), "GCHORIZONTAL: without the constraint the end follows the target freely");
  a = {1, 1};
  b = {1, 1};
  d8test::Check(!c2::ApplyHorizontalLine(a, b, u0, 0) && !c2::ApplyHorizontalLine(a, b, u0, 2) && !hl.Drag(5, {0, 0}), "GCHORIZONTAL: a zero-length line and an end other than 0 or 1 are refused");
  {
    c2::P2 ra{0, 0}, rb{3, 4};
    d8test::Check(!c2::ApplyHorizontalLine(ra, rb, u0, 2) && !c2::ApplyHorizontalLine(ra, rb, u0, -1) && Near(ra.x, 0) && Near(ra.y, 0) && Near(rb.x, 3) && Near(rb.y, 4), "GCHORIZONTAL: a fixed end other than 0 or 1 is refused and the line is not touched");
  }
  a = {0, 0};
  b = {10, 0};
  c2::ApplyHorizontalLine(a, b, u0, 0);
  d8test::Check(Near(b.x, 10) && Near(b.y, 0), "GCHORIZONTAL: a line already level with the UCS stays as it is");
  // H7 hardening. The UCS has its own origin: a UCS at (3,-2) turned 30 degrees; the line (1,1)-(4,-3) is 5 long and its second end lies on the +X side of the first, so with the first end fixed the second becomes
  // (1 + 5 cos30, 1 + 5 sin30) = (5.33013, 3.5) wherever the UCS origin is. A line whose second end lies to the left of the first, (5,5)-(2,9) of length 5, with the first end fixed keeps its free end on that side: (0,5).
  // With the second end fixed in the turned UCS, (2,3)-(7,9) of length sqrt61 gives a = (7 - sqrt61 cos30, 9 - sqrt61 sin30). Two points in the turned UCS, (1,1) and (5,7): the UCS-X coordinate of the second (7.83013) is kept and
  // it takes the UCS-Y coordinate of the first (0.36603), which is the world point (6.59808, 4.23205). Dragging in the turned UCS: the line (0,0)-(8.66025,5) has its second end dragged to (12,5), UCS coordinates (12.89230, -1.66987),
  // so it lands at UCS (12.89230, 0) = world (11.16506, 6.44615); dragging the first end to (-4,0), UCS coordinates (-3.4641, 2), lands at UCS (-3.4641, 0) = world (-3, -1.73205).
  {
    c2::Ucs2 off;
    off.origin = {3, -2};
    off.angle_deg = 30;
    c2::P2 p{1, 1}, q{4, -3};
    d8test::Check(c2::ApplyHorizontalLine(p, q, off, 0) && Near(p.x, 1) && Near(p.y, 1) && Near(q.x, 1 + 5 * std::cos(Rad(30))) && Near(q.y, 1 + 5 * std::sin(Rad(30))), "GCHORIZONTAL: a UCS with its own origin gives the same swing of the line");
    p = {5, 5};
    q = {2, 9};
    d8test::Check(c2::ApplyHorizontalLine(p, q, u0, 0) && Near(p.x, 5) && Near(p.y, 5) && Near(q.x, 0) && Near(q.y, 5), "GCHORIZONTAL: the free end stays on its side when it lies to the left of the fixed end");
    p = {2, 3};
    q = {7, 9};
    d8test::Check(c2::ApplyHorizontalLine(p, q, u30, 1) && Near(q.x, 7) && Near(q.y, 9) && Near(p.x, 7 - std::sqrt(61.0) * std::cos(Rad(30))) && Near(p.y, 9 - std::sqrt(61.0) * std::sin(Rad(30))), "GCHORIZONTAL: with the second end fixed in the turned UCS the first end swings to (7 - sqrt61 cos30, 9 - sqrt61 sin30)");
    c2::P2 f1{1, 1}, s1{5, 7};
    c2::ApplyHorizontalPoints(f1, s1, u30);
    d8test::Check(Near(f1.x, 1) && Near(f1.y, 1) && Near(s1.x, 6.598076211353316) && Near(s1.y, 4.232050807568877), "GCHORIZONTAL: two points in the turned UCS: the second moves to (6.59808, 4.23205)");
    c2::Ucs2 offp = off;
    c2::P2 f2{1, 1}, s2{5, 7};
    c2::ApplyHorizontalPoints(f2, s2, offp);
    d8test::Check(Near(c2::ToLocal(offp, s2).y, c2::ToLocal(offp, f2).y, 1e-12) && Near(c2::ToLocal(offp, s2).x, c2::ToLocal(offp, c2::P2{5, 7}).x, 1e-12), "GCHORIZONTAL: two points in a UCS with its own origin end up level in that UCS");
    c2::HorizontalLine tl;
    tl.ucs = u30;
    tl.a = {0, 0};
    tl.b = {10 * std::cos(Rad(30)), 5};
    d8test::Check(tl.Drag(1, {12, 5}) && Near(tl.b.x, 11.165063509461097) && Near(tl.b.y, 6.446152422706631) && Near(tl.a.x, 0) && Near(tl.a.y, 0), "GCHORIZONTAL: dragging the second end in the turned UCS keeps the line level with the UCS X");
    tl.a = {0, 0};
    tl.b = {10 * std::cos(Rad(30)), 5};
    d8test::Check(tl.Drag(0, {-4, 0}) && Near(tl.a.x, -3.0) && Near(tl.a.y, -1.7320508075688772) && Near(tl.b.x, 10 * std::cos(Rad(30))) && Near(tl.b.y, 5), "GCHORIZONTAL: dragging the first end in the turned UCS lands at (-3,-1.73205)");
  }
}

// D8-AUTOCAD-MODIFY-0088 and D8-AUTOCAD-WEB-0015: explode polylines and block references into simple elements; colour, linetype and lineweight can change.
// A polyline (0,0) bulge tan(22.5 deg) -> (2,0) -> (2,2), closing with bulge -1 back to (0,0). The first bulge is a 90 degree counter-clockwise arc: chord 2, R = 2/(2 sin45) = sqrt2,
// the centre sits (c/2)(1 - b^2)/(2b) = 1 to the left of the chord midpoint (1,0): (1,1); start angle 225, end 315; its middle point (1,-0.41421) is the sagitta (c/2) b = 0.41421 below the
// chord. The straight segment is a line. The closing bulge -1 is a clockwise semicircle on the chord (2,2)-(0,0): centre (1,1), R = sqrt2, counter-clockwise from 225 to 45 degrees, passing (2,0).
// Open: 2 elements, closed: 3. Block: content line (0,0)-(1,0) by block, a line (0,0)-(0,1) with its own colour 3, a circle r 1 at (2,0), an arc r 1 from 0 to 90, inserted at (10,5) scaled 2,
// turned 90 degrees: L = R90 x 2 sends (x,y) to (-2y, 2x) + (10,5): the lines become (10,5)-(10,7) and (10,5)-(8,5), the circle centre (10,9) radius 2, the arc 90 to 180. The by-block line takes
// the insert's colour 1, linetype DASHED, weight 70 and layer DOORS; the other line keeps colour 3, CONTINUOUS, weight 50, layer WALLS. Non-uniform scale (2,1) turns a unit circle into an
// ellipse with semi-axes 2 and 1 along X (along Y when the insert is turned 90 degrees). Mirroring (-1,1) reflects an arc 0..90 centred (1,0) to centre (-1,0) from 90 to 180; (1,-1) gives 270..360; (-1,-1) gives 180..270.
D8_EXTRA_TEST(Sq6CadExplodePolylineAndBlock) {
  c2::Pline pl;
  pl.v = {{{0, 0}, std::tan(Rad(22.5))}, {{2, 0}, 0}, {{2, 2}, -1.0}};
  pl.props.color = 5;
  pl.props.layer = "PLAN";
  auto parts = c2::ExplodePolyline(pl);
  d8test::Check(parts.size() == 2 && parts[0].kind == c2::EntKind::Arc && parts[1].kind == c2::EntKind::Line, "explode: an open polyline of three vertices gives an arc and a line");
  const c2::Ent& arc = parts[0];
  const double mid_deg = (arc.a0 + 45.0);  // mid angle of 225..315
  const c2::P2 mid{arc.c.x + arc.r * std::cos(Rad(mid_deg)), arc.c.y + arc.r * std::sin(Rad(mid_deg))};
  d8test::Check(Near(arc.c.x, 1) && Near(arc.c.y, 1) && Near(arc.r, std::sqrt(2.0)) && Near(arc.a0, 225) && Near(arc.a1, 315) && Near(mid.x, 1) && Near(mid.y, -0.41421356237, 1e-9),
                "explode: a bulge of tan(22.5 deg) is a 90 degree arc, centre (1,1), radius sqrt 2, 225 to 315 degrees, sagitta 0.41421");
  d8test::Check(Near(parts[1].a.x, 2) && Near(parts[1].a.y, 0) && Near(parts[1].b.x, 2) && Near(parts[1].b.y, 2) && parts[0].props.color == 5 && parts[1].props.layer == "PLAN", "explode: the straight segment is a line and every element keeps the polyline's properties");
  pl.closed = true;
  parts = c2::ExplodePolyline(pl);
  d8test::Check(parts.size() == 3 && parts[2].kind == c2::EntKind::Arc && Near(parts[2].c.x, 1) && Near(parts[2].c.y, 1) && Near(parts[2].r, std::sqrt(2.0)) && Near(parts[2].a0, 225) && Near(parts[2].a1, 45),
                "explode: a closed polyline adds the closing segment; the bulge -1 gives the counter-clockwise semicircle 225 to 45 degrees");
  auto at = [](const c2::Ent& e, double deg) { return c2::P2{e.c.x + e.r * std::cos(Rad(deg)), e.c.y + e.r * std::sin(Rad(deg))}; };
  const c2::P2 s0 = at(parts[0], parts[0].a0), end0 = at(parts[0], parts[0].a1), s2 = at(parts[2], parts[2].a0), end2 = at(parts[2], parts[2].a1);
  const bool ends = Near(s0.x, 0) && Near(s0.y, 0) && Near(end0.x, 2) && Near(end0.y, 0) && Near(s2.x, 0) && Near(s2.y, 0) && Near(end2.x, 2) && Near(end2.y, 2);
  // A tiny bulge is still an arc: bulge 5e-4 on a chord of 2 is a huge arc of radius chord (1 + b^2) / (4 b) = 2 (1 + 2.5e-7) / 0.002 = 1000.00025 (sin(2 atan b) = 2b / (1 + b^2)).
  c2::Pline tiny;
  tiny.v = {{{0, 0}, 5e-4}, {{2, 0}, 0}};
  const auto tp = c2::ExplodePolyline(tiny);
  d8test::Check(tp.size() == 1 && tp[0].kind == c2::EntKind::Arc && Near(tp[0].r, 1000.00025, 1e-6), "explode: a bulge of 0.0005 is an arc of radius 1000.00025, not a line");
  c2::Pline one;
  one.v = {{{0, 0}, 0}};
  c2::Pline dup;
  dup.v = {{{0, 0}, 0}, {{0, 0}, 0}, {{3, 0}, 0}};
  d8test::Check(ends && c2::ExplodePolyline(one).empty() && c2::ExplodePolyline(dup).size() == 1, "explode: arc ends are the vertices; a single vertex gives nothing and a repeated vertex is skipped");

  c2::BlockRef br;
  br.insert = {10, 5};
  br.sx = br.sy = 2;
  br.rot_deg = 90;
  br.props.color = 1;
  br.props.linetype = "DASHED";
  br.props.lineweight = 70;
  br.props.layer = "DOORS";
  c2::Ent l1;
  l1.a = {0, 0};
  l1.b = {1, 0};
  l1.props.color = c2::kColorByBlock;
  l1.props.linetype = "BYBLOCK";
  l1.props.lineweight = c2::kLwByBlock;
  l1.props.layer = "0";
  c2::Ent l2;
  l2.a = {0, 0};
  l2.b = {0, 1};
  l2.props.color = 3;
  l2.props.linetype = "CONTINUOUS";
  l2.props.lineweight = 50;
  l2.props.layer = "WALLS";
  c2::Ent ci;
  ci.kind = c2::EntKind::Circle;
  ci.c = {2, 0};
  ci.r = 1;
  c2::Ent ar;
  ar.kind = c2::EntKind::Arc;
  ar.c = {0, 0};
  ar.r = 1;
  ar.a0 = 0;
  ar.a1 = 90;
  br.content = {l1, l2, ci, ar};
  auto ex = c2::ExplodeBlock(br);
  d8test::Check(ex.size() == 4 && Near(ex[0].a.x, 10) && Near(ex[0].a.y, 5) && Near(ex[0].b.x, 10) && Near(ex[0].b.y, 7) && Near(ex[1].b.x, 8) && Near(ex[1].b.y, 5) && Near(ex[2].c.x, 10) && Near(ex[2].c.y, 9) && Near(ex[2].r, 2) &&
                    Near(ex[3].a0, 90) && Near(ex[3].a1, 180) && Near(ex[3].r, 2),
                "explode block: lines, circle and arc land where L = R90 x 2 sends them");
  d8test::Check(ex[0].props.color == 1 && ex[0].props.linetype == "DASHED" && ex[0].props.lineweight == 70 && ex[0].props.layer == "DOORS", "explode block: by-block colour, linetype and lineweight and layer 0 take the insert's values");
  d8test::Check(ex[1].props.color == 3 && ex[1].props.linetype == "CONTINUOUS" && ex[1].props.lineweight == 50 && ex[1].props.layer == "WALLS" && ex[2].props.color == c2::kColorByLayer && ex[2].props.layer == "DOORS",
                "explode block: explicit properties are kept, by-layer stays by-layer");
  // Non-uniform scale: circle -> ellipse.
  c2::BlockRef nu;
  nu.sx = 2;
  nu.sy = 1;
  c2::Ent unit;
  unit.kind = c2::EntKind::Circle;
  unit.r = 1;
  nu.content = {unit};
  auto en = c2::ExplodeBlock(nu);
  c2::EllipseAxes ax = c2::EllipseSemiAxes(en[0]);
  d8test::Check(en.size() == 1 && en[0].kind == c2::EntKind::Ellipse && Near(ax.major, 2) && Near(ax.minor, 1) && Near(ax.major_dir_deg, 0, 1e-9), "explode block: a unit circle scaled (2,1) becomes an ellipse with semi-axes 2 and 1 along X");
  nu.rot_deg = 90;
  en = c2::ExplodeBlock(nu);
  ax = c2::EllipseSemiAxes(en[0]);
  d8test::Check(Near(ax.major, 2) && Near(ax.minor, 1) && Near(ax.major_dir_deg, 90, 1e-9), "explode block: turned 90 degrees the major axis runs along Y");
  c2::Ent quarter;
  quarter.kind = c2::EntKind::Arc;
  quarter.r = 1;
  quarter.a0 = 0;
  quarter.a1 = 90;
  nu.rot_deg = 0;
  nu.content = {quarter};
  en = c2::ExplodeBlock(nu);
  const double ts = en[0].t0, te = en[0].t1;
  const c2::P2 es{en[0].c.x + std::cos(ts) * en[0].ex.x + std::sin(ts) * en[0].ey.x, en[0].c.y + std::cos(ts) * en[0].ex.y + std::sin(ts) * en[0].ey.y};
  const c2::P2 ee{en[0].c.x + std::cos(te) * en[0].ex.x + std::sin(te) * en[0].ey.x, en[0].c.y + std::cos(te) * en[0].ex.y + std::sin(te) * en[0].ey.y};
  d8test::Check(en[0].kind == c2::EntKind::Ellipse && Near(es.x, 2) && Near(es.y, 0) && Near(ee.x, 0, 1e-12) && Near(ee.y, 1), "explode block: a quarter arc scaled (2,1) is the elliptical arc from (2,0) to (0,1)");
  // Mirrors.
  c2::Ent q;
  q.kind = c2::EntKind::Arc;
  q.c = {1, 0};
  q.r = 1;
  q.a0 = 0;
  q.a1 = 90;
  c2::BlockRef m;
  m.content = {q};
  m.sx = -1;
  m.sy = 1;
  auto e1 = c2::ExplodeBlock(m);
  m.sx = 1;
  m.sy = -1;
  auto e2 = c2::ExplodeBlock(m);
  m.sx = -1;
  m.sy = -1;
  auto e3 = c2::ExplodeBlock(m);
  d8test::Check(Near(e1[0].c.x, -1) && Near(e1[0].a0, 90) && Near(e1[0].a1, 180) && Near(e2[0].c.x, 1) && Near(e2[0].a0, 270) && Near(e2[0].a1, 0) && Near(e3[0].c.x, -1) && Near(e3[0].a0, 180) && Near(e3[0].a1, 270),
                "explode block: mirrored inserts reflect the arc angles (90..180, 270..360, 180..270)");
  // H7 hardening.
  // (1) A bulge of 2 is a 253.74 degree arc (4 atan 2) on the chord (0,0)-(2,0): the centre is below the chord at (1,-0.75) (the 3-4-5 triangle gives the radius 1.25 = distance to both ends), the lowest point (1,-2) is the sagitta
  // (chord/2) b = 2 below the chord, the arc runs counter-clockwise from 143.1301 to 36.8699 degrees. Bulge -2 mirrors it: centre (1,0.75), from 323.1301 to 216.8699 degrees. A polyline with its own colour 5, linetype HIDDEN, weight 35
  // and layer PLAN gives all four on both the arc and the line.
  {
    c2::Pline big;
    big.v = {{{0, 0}, 2.0}, {{2, 0}, 0}};
    big.props.color = 5; big.props.linetype = "HIDDEN"; big.props.lineweight = 35; big.props.layer = "PLAN";
    big.v.push_back({{2, 3}, 0});
    const auto bp = c2::ExplodePolyline(big);
    d8test::Check(bp.size() == 2 && bp[0].kind == c2::EntKind::Arc && Near(bp[0].c.x, 1) && Near(bp[0].c.y, -0.75) && Near(bp[0].r, 1.25) && Near(bp[0].a0, 143.13010235415598) && Near(bp[0].a1, 36.86989764584402) && Near(bp[0].c.y - bp[0].r, -2.0),
                  "explode: a bulge of 2 is a 253.74 degree arc with centre (1,-0.75), radius 1.25 and lowest point (1,-2)");
    d8test::Check(bp[0].props.color == 5 && bp[0].props.linetype == "HIDDEN" && bp[0].props.lineweight == 35 && bp[0].props.layer == "PLAN" && bp[1].props.color == 5 && bp[1].props.linetype == "HIDDEN" && bp[1].props.lineweight == 35 && bp[1].props.layer == "PLAN",
                  "explode: the arc and the line both take the polyline's colour, linetype, lineweight and layer");
    c2::Pline cw;
    cw.v = {{{0, 0}, -2.0}, {{2, 0}, 0}};
    const auto cp = c2::ExplodePolyline(cw);
    d8test::Check(cp.size() == 1 && Near(cp[0].c.x, 1) && Near(cp[0].c.y, 0.75) && Near(cp[0].r, 1.25) && Near(cp[0].a0, 323.13010235415598) && Near(cp[0].a1, 216.86989764584402), "explode: a bulge of -2 is the clockwise arc with centre (1,0.75), from 323.1301 to 216.8699 degrees");
  }
  // (2) Every mirror and turn of an arc with its centre off both axes: the arc (centre (1,2), radius 1, from 30 to 100 degrees) is inserted at (10,5) with scales (+-1.5,+-1.5) and turns 0, 30, 90 and 200. The image of a point is
  // insert + R(rot) (sx x, sy y); the new centre and radius are the images of the centre and |sx| r; the new arc starts at the image of the old start (of the old end when the scales have opposite signs, since a mirror reverses the sense)
  // and runs counter-clockwise over the same 70 degrees to the image of the other end. The circle gets the image centre and radius |sx| r.
  {
    bool all = true;
    int cases = 0;
    for (double sgx : {1.0, -1.0})
      for (double sgy : {1.0, -1.0})
        for (double rot : {0.0, 30.0, 90.0, 200.0}) {
          const double k = 1.5, sx = sgx * k, sy = sgy * k;
          auto img = [&](c2::P2 p) {
            const double x = sx * p.x, y = sy * p.y, c = std::cos(Rad(rot)), sn = std::sin(Rad(rot));
            return c2::P2{10 + c * x - sn * y, 5 + sn * x + c * y};
          };
          c2::Ent arc2;
          arc2.kind = c2::EntKind::Arc;
          arc2.c = {1, 2};
          arc2.r = 1;
          arc2.a0 = 30;
          arc2.a1 = 100;
          c2::Ent circ;
          circ.kind = c2::EntKind::Circle;
          circ.c = {1, 2};
          circ.r = 1;
          c2::BlockRef b2;
          b2.insert = {10, 5};
          b2.sx = sx;
          b2.sy = sy;
          b2.rot_deg = rot;
          b2.content = {arc2, circ};
          const auto r2 = c2::ExplodeBlock(b2);
          const c2::P2 oldstart{1 + std::cos(Rad(30)), 2 + std::sin(Rad(30))}, oldend{1 + std::cos(Rad(100)), 2 + std::sin(Rad(100))};
          const c2::P2 want_start = img(sgx * sgy < 0 ? oldend : oldstart), want_end = img(sgx * sgy < 0 ? oldstart : oldend), ctr = img({1, 2});
          const c2::Ent& a = r2[0];
          const c2::P2 gs{a.c.x + a.r * std::cos(Rad(a.a0)), a.c.y + a.r * std::sin(Rad(a.a0))}, ge{a.c.x + a.r * std::cos(Rad(a.a1)), a.c.y + a.r * std::sin(Rad(a.a1))};
          const double sweep = std::fmod(a.a1 - a.a0 + 720.0, 360.0);
          ++cases;
          all = all && r2.size() == 2 && a.kind == c2::EntKind::Arc && Near(a.c.x, ctr.x) && Near(a.c.y, ctr.y) && Near(a.r, 1.5) && Near(gs.x, want_start.x) && Near(gs.y, want_start.y) && Near(ge.x, want_end.x) && Near(ge.y, want_end.y) && Near(sweep, 70.0, 1e-7) &&
                Near(r2[1].c.x, ctr.x) && Near(r2[1].c.y, ctr.y) && Near(r2[1].r, 1.5) && r2[1].kind == c2::EntKind::Circle;
        }
    d8test::Check(all && cases == 16, "explode block: arcs and circles under all four sign combinations and four turns land on the image points with radius 1.5 and the same 70 degree sweep");
  }
  // (3) Non-uniform scale (2,1) turned 90 degrees at (3,4): L sends (x,y) to (-y, 2x): a circle of radius 2 at (1,1) becomes the ellipse centred (2,6) (= L(1,1) + (3,4) = (-1,2) + (3,4)) with ex = L(2,0) = (0,4), ey = L(0,2) = (-2,0) and the full
  // range 0 to 2 pi. An arc from 270 to 45 degrees (it crosses 0) keeps its parameter range and goes round: t0 = 3 pi / 2, t1 = 2 pi + pi / 4 (sweep 135 degrees), its start point is c + cos t0 ex + sin t0 ey. An ellipse in the block
  // (centre (1,0), ex = (3,0), ey = (0,2), half range 0 to pi) under (2,2) turned 90 at (10,5): L = [[0,-2],[2,0]] gives centre (10,7), ex = (0,6), ey = (-4,0) and the same range.
  {
    c2::BlockRef nb;
    nb.insert = {3, 4};
    nb.sx = 2;
    nb.sy = 1;
    nb.rot_deg = 90;
    c2::Ent cc;
    cc.kind = c2::EntKind::Circle;
    cc.c = {1, 1};
    cc.r = 2;
    nb.content = {cc};
    auto en2 = c2::ExplodeBlock(nb);
    d8test::Check(en2.size() == 1 && en2[0].kind == c2::EntKind::Ellipse && Near(en2[0].c.x, 2) && Near(en2[0].c.y, 6) && Near(en2[0].ex.x, 0) && Near(en2[0].ex.y, 4) && Near(en2[0].ey.x, -2) && Near(en2[0].ey.y, 0) && Near(en2[0].t0, 0) && Near(en2[0].t1, 2 * c2::kPi),
                  "explode block: a circle of radius 2 under (2,1) turned 90 degrees is the full ellipse centred (2,6) with ex = (0,4), ey = (-2,0)");
    c2::BlockRef nr;
    nr.sx = 2;
    nr.sy = 1;
    c2::Ent wrap;
    wrap.kind = c2::EntKind::Arc;
    wrap.r = 1;
    wrap.a0 = 270;
    wrap.a1 = 45;
    nr.content = {wrap};
    en2 = c2::ExplodeBlock(nr);
    const c2::P2 ws{en2[0].c.x + std::cos(en2[0].t0) * en2[0].ex.x + std::sin(en2[0].t0) * en2[0].ey.x, en2[0].c.y + std::cos(en2[0].t0) * en2[0].ex.y + std::sin(en2[0].t0) * en2[0].ey.y};
    d8test::Check(en2.size() == 1 && Near(en2[0].t0, 1.5 * c2::kPi) && Near(en2[0].t1, 2 * c2::kPi + c2::kPi / 4) && Near(ws.x, 0, 1e-12) && Near(ws.y, -1), "explode block: an elliptical arc from 270 to 45 degrees crosses 0: parameters 3 pi/2 to 2 pi + pi/4, start (0,-1)");
    c2::BlockRef ne;
    ne.insert = {10, 5};
    ne.sx = ne.sy = 2;
    ne.rot_deg = 90;
    c2::Ent el;
    el.kind = c2::EntKind::Ellipse;
    el.c = {1, 0};
    el.ex = {3, 0};
    el.ey = {0, 2};
    el.t0 = 0;
    el.t1 = c2::kPi;
    ne.content = {el};
    en2 = c2::ExplodeBlock(ne);
    d8test::Check(en2.size() == 1 && en2[0].kind == c2::EntKind::Ellipse && Near(en2[0].c.x, 10) && Near(en2[0].c.y, 7) && Near(en2[0].ex.x, 0) && Near(en2[0].ex.y, 6) && Near(en2[0].ey.x, -4) && Near(en2[0].ey.y, 0) && Near(en2[0].t0, 0) && Near(en2[0].t1, c2::kPi),
                  "explode block: an ellipse in a block is moved, scaled and turned with its parameter range kept");
  }
}

// D8-REVIT-VIEW-0029: "Crop a view to a region that limits visible content and can hide the boundary." (A rectangular region; the statement is narrowed to that.)
// Region [-2,2] x [-1,1]. (-5,0)-(5,0) is cut to (-2,0)-(2,0); (0,-3)-(0,3) to (0,-1)-(0,1); the diagonal (-3,-3)-(3,3) to (-1,-1)-(1,1); a segment inside is unchanged; (3,2)-(5,2) is outside and
// disappears; (2,1)-(4,3) touches the corner in one point and disappears. With the boundary visible four edges are drawn, hidden none, and the content is cropped either way. As an independent
// check 40 pseudo-random segments are sampled at 400 points each: a sample lies on the cropped result exactly when it lies inside the region.
D8_EXTRA_TEST(Sq6CadCropRegion) {
  c2::CropRegion r;
  r.xmin = -2; r.ymin = -1; r.xmax = 2; r.ymax = 1;
  std::vector<c2::Seg> in = {{{-5, 0}, {5, 0}}, {{0, -3}, {0, 3}}, {{-3, -3}, {3, 3}}, {{-1, 0}, {1, 0}}, {{3, 2}, {5, 2}}, {{2, 1}, {4, 3}}};
  c2::CroppedView v = c2::CropView(in, r);
  d8test::Check(v.content.size() == 4 && Near(v.content[0].a.x, -2) && Near(v.content[0].b.x, 2) && Near(v.content[1].a.y, -1) && Near(v.content[1].b.y, 1) && Near(v.content[2].a.x, -1) && Near(v.content[2].a.y, -1) &&
                    Near(v.content[2].b.x, 1) && Near(v.content[2].b.y, 1) && Near(v.content[3].a.x, -1) && Near(v.content[3].b.x, 1),
                "crop: segments are cut at the region edges, inside segments stay, outside and corner-touching segments vanish");
  d8test::Check(v.boundary.size() == 4, "crop: the boundary is drawn as four edges");
  r.boundary_visible = false;
  c2::CroppedView hidden = c2::CropView(in, r);
  d8test::Check(hidden.boundary.empty() && hidden.content.size() == 4 && Near(hidden.content[0].a.x, -2), "crop: with the boundary hidden no edge is drawn but the content is still cropped");
  unsigned s = 12345;
  auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (static_cast<double>(s >> 8) / 16777216.0) * 8.0 - 4.0; };
  bool agree = true;
  std::vector<c2::Seg> many;
  for (int i = 0; i < 40; ++i) many.push_back({{rnd(), rnd()}, {rnd(), rnd()}});
  const c2::CroppedView mv = c2::CropView(many, r);
  for (const c2::Seg& sg : many) {
    for (int k = 0; k <= 400 && agree; ++k) {
      const double t = k / 400.0;
      const c2::P2 p{sg.a.x + t * (sg.b.x - sg.a.x), sg.a.y + t * (sg.b.y - sg.a.y)};
      const bool inside = p.x >= r.xmin - 1e-12 && p.x <= r.xmax + 1e-12 && p.y >= r.ymin - 1e-12 && p.y <= r.ymax + 1e-12;
      bool on = false;
      for (const c2::Seg& c : mv.content) {
        const double dx = c.b.x - c.a.x, dy = c.b.y - c.a.y, l2 = dx * dx + dy * dy;
        double u = l2 > 0 ? ((p.x - c.a.x) * dx + (p.y - c.a.y) * dy) / l2 : 0;
        u = std::max(0.0, std::min(1.0, u));
        if (std::hypot(c.a.x + u * dx - p.x, c.a.y + u * dy - p.y) < 1e-7) { on = true; break; }
      }
      // Samples within 1e-7 of the boundary may fall either way; skip those.
      const bool near_edge = std::fabs(std::fabs(p.x) - 2) < 1e-6 || std::fabs(std::fabs(p.y) - 1) < 1e-6;
      if (!near_edge && inside != on) agree = false;
    }
  }
  d8test::Check(agree && !mv.content.empty(), "crop: sampled points lie on the cropped result exactly when they lie inside the region (40 random segments)");
  // H7 hardening. An asymmetric region [1,5] x [2,3]: the diagonal (0,0)-(6,6) is cut to (2,2)-(3,3); (0,2.5)-(6,2.5) to (1,2.5)-(5,2.5); (3,0)-(3,10) to (3,2)-(3,3). The cut keeps the direction of the segment: (6,6)-(0,0) gives
  // (3,3)-(2,2). Back in [-2,2] x [-1,1]: a segment parallel to an edge and outside, (-1,2)-(1,2) or (3,-1)-(3,1), disappears; one lying on an edge, (-1,1)-(1,1) or (-2,-1)-(-2,1), stays; (1,0)-(5,4) starts inside and leaves through
  // the corner (2,1): it is cut to (1,0)-(2,1). The four boundary edges run (xmin,ymin)-(xmax,ymin)-(xmax,ymax)-(xmin,ymax) and back.
  {
    c2::CropRegion q;
    q.xmin = 1; q.ymin = 2; q.xmax = 5; q.ymax = 3;
    const c2::CroppedView cv = c2::CropView({{{0, 0}, {6, 6}}, {{0, 2.5}, {6, 2.5}}, {{3, 0}, {3, 10}}, {{6, 6}, {0, 0}}}, q);
    d8test::Check(cv.content.size() == 4 && Near(cv.content[0].a.x, 2) && Near(cv.content[0].a.y, 2) && Near(cv.content[0].b.x, 3) && Near(cv.content[0].b.y, 3) && Near(cv.content[1].a.x, 1) && Near(cv.content[1].a.y, 2.5) && Near(cv.content[1].b.x, 5) && Near(cv.content[1].b.y, 2.5) &&
                      Near(cv.content[2].a.x, 3) && Near(cv.content[2].a.y, 2) && Near(cv.content[2].b.x, 3) && Near(cv.content[2].b.y, 3) && Near(cv.content[3].a.x, 3) && Near(cv.content[3].a.y, 3) && Near(cv.content[3].b.x, 2) && Near(cv.content[3].b.y, 2) &&
                      cv.boundary.size() == 4 && Near(cv.boundary[0].a.x, 1) && Near(cv.boundary[0].a.y, 2) && Near(cv.boundary[0].b.x, 5) && Near(cv.boundary[0].b.y, 2) && Near(cv.boundary[1].b.x, 5) && Near(cv.boundary[1].b.y, 3) && Near(cv.boundary[2].b.x, 1) && Near(cv.boundary[2].b.y, 3) && Near(cv.boundary[3].b.x, 1) && Near(cv.boundary[3].b.y, 2),
                  "crop: an asymmetric region cuts diagonal, horizontal and vertical segments at the right edges, keeps their direction, and draws its boundary edges in order");
    c2::CropRegion sym;
    sym.xmin = -2; sym.ymin = -1; sym.xmax = 2; sym.ymax = 1;
    const c2::CroppedView sv = c2::CropView({{{-1, 2}, {1, 2}}, {{3, -1}, {3, 1}}, {{-1, 1}, {1, 1}}, {{-2, -1}, {-2, 1}}, {{1, 0}, {5, 4}}, {{5, 0}, {-5, 0}}, {{-1, -2}, {1, -2}}, {{-3, 0}, {-3, 0.5}}}, sym);
    d8test::Check(sv.content.size() == 4 && Near(sv.content[0].a.x, -1) && Near(sv.content[0].a.y, 1) && Near(sv.content[0].b.x, 1) && Near(sv.content[0].b.y, 1) && Near(sv.content[1].a.x, -2) && Near(sv.content[1].a.y, -1) && Near(sv.content[1].b.y, 1) && Near(sv.content[2].a.x, 1) && Near(sv.content[2].a.y, 0) && Near(sv.content[2].b.x, 2) && Near(sv.content[2].b.y, 1) &&
                      Near(sv.content[3].a.x, 2) && Near(sv.content[3].a.y, 0) && Near(sv.content[3].b.x, -2) && Near(sv.content[3].b.y, 0),
                  "crop: segments parallel to an edge and outside vanish, ones on an edge stay, one leaving through a corner is cut there, a right-to-left segment keeps its direction");
  }
}

}  // namespace
