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
  d8test::Check(!indep.associative() && !indep.SetCount(6) && !indep.MoveBase({20, 0, 0}) && indep.items().size() == 4 && Near3(indep.items()[2].pos, -10, 0, 0), "ARRAYPOLAR: an independent array refuses edits and keeps its items");
  assoc.Detach();
  d8test::Check(!assoc.SetCount(3) && assoc.items().size() == 6, "ARRAYPOLAR: a detached array no longer follows its definition");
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
  a = {0, 0};
  b = {10, 0};
  c2::ApplyHorizontalLine(a, b, u0, 0);
  d8test::Check(Near(b.x, 10) && Near(b.y, 0), "GCHORIZONTAL: a line already level with the UCS stays as it is");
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
}

}  // namespace
