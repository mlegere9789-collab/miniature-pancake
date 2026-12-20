// SQ12 ux squad: view framing and switching, the custom unit and the list filters (ux_view.h).
//   D8-BLENDER-VIEW3D-0061 frame selected, D8-FORMA-CENSUS-0007 plan / perspective toggle, D8-RHINO-CENSUS-0035 custom unit,
//   D8-ENSCAPE-CENSUS-0016 material search box, D8-RHINO-VIEW-0146 searchable recent files.
//
// Oracles. Framing: a bounding sphere of radius r seen from distance d under a field of view f just fits when sin(f / 2) = r / d, so d = r / sin(f / 2);
// every case below is worked out by hand from the box, and the test also measures the half angle the sphere subtends from the new eye (asin(r / d)).
// Plan view: the half height seen on the plane through the target is d tan(f / 2). Custom unit: a furlong is 660 ft = 660 x 0.3048 m = 201.168 m and a
// chain is 66 ft = 20.1168 m by the definition of the international foot. Filters: the expected lists are written out by hand.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/ux_view.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::UnitSystem;
using dino8::kernel::Point3d;

const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
bool Same(const Box3& a, const Box3& b) {
  return a.min_x == b.min_x && a.min_y == b.min_y && a.min_z == b.min_z && a.max_x == b.max_x && a.max_y == b.max_y && a.max_z == b.max_z;
}

}  // namespace

D8_EXTRA_TEST(Sq12UxViewFrameSelected) {
  // The cube (0,0,0)-(2,2,2): centre (1,1,1), half diagonal sqrt(12) / 2 = sqrt(3) = 1.7320508. At 60 degrees sin(30) = 0.5: distance 2 sqrt(3) = 3.4641016.
  PerspectiveView v;
  v.eye = Point3d(1, 1, 11);
  v.target = Point3d(1, 1, 1);
  v.fov_degrees = 60.0;
  const std::vector<Box3> cube = {{0, 0, 0, 2, 2, 2}};
  const std::vector<Box3> cube_before = cube;
  auto f = FrameBoxes(v, cube);
  d8test::Check(f.has_value(), "a cube can be framed");
  d8test::Check(f && NearP(f->target, 1, 1, 1) && NearP(f->eye, 1, 1, 1 + 3.4641016151377544, 1e-9) && f->fov_degrees == 60.0, "target = cube centre (1, 1, 1); the eye stays on the same side (above) at distance 2 sqrt(3) = 3.4641016; the angle of view is kept");
  d8test::Check(f && Near(std::asin(1.7320508075688772 / f->eye.DistanceTo(f->target)), 30.0 * kPi / 180.0, 1e-12), "from the new eye the bounding sphere subtends exactly half the angle of view (30 degrees)");
  d8test::Check(Same(cube[0], cube_before[0]) && v.eye.z == 11 && v.target.z == 1, "the boxes (model data) and the caller's view are not modified");

  // A narrower angle needs more distance: 20 degrees, sin(10 deg) = 0.17364818: d = 1.7320508 / 0.17364818 = 9.974483
  v.fov_degrees = 20.0;
  f = FrameBoxes(v, cube);
  d8test::Check(f && Near(f->eye.z - 1.0, 1.7320508075688772 / std::sin(10.0 * kPi / 180.0), 1e-9) && Near(f->eye.z - 1.0, 9.974483, 1e-5), "at 20 degrees the distance is 1.7320508 / sin 10 deg = 9.974483");
  // A wide angle: 90 degrees: sin 45 = 0.70710678: d = 1.7320508 / 0.70710678 = 2.4494897 = sqrt(6).
  v.fov_degrees = 90.0;
  f = FrameBoxes(v, cube);
  d8test::Check(f && Near(f->eye.z - 1.0, std::sqrt(6.0), 1e-9), "at 90 degrees the distance is sqrt(6)");

  // The viewing direction is kept, not the eye height: from the +x side, a box (10,10,10)-(12,14,10): centre (11,12,10), half diagonal sqrt(4+16+0)/2 = 2.236068.
  PerspectiveView w;
  w.eye = Point3d(0, 0, 0);
  w.target = Point3d(3, 0, 0);
  w.fov_degrees = 90.0;
  f = FrameBoxes(w, {{10, 10, 10, 12, 14, 10}});
  d8test::Check(f && NearP(f->target, 11, 12, 10) && NearP(f->eye, 11 - std::sqrt(5.0) / std::sin(kPi / 4), 12, 10, 1e-9), "looking along +x the eye goes back along -x from the box centre (11, 12, 10) by sqrt(5) / sin 45 = 3.1622777");
  // An oblique direction (1, 2, 2) has length 3: the eye is at centre - d (1, 2, 2) / 3.
  PerspectiveView o;
  o.eye = Point3d(0, 0, 0);
  o.target = Point3d(1, 2, 2);
  o.fov_degrees = 60.0;
  f = FrameBoxes(o, cube);
  const double d = 2.0 * std::sqrt(3.0);
  d8test::Check(f && NearP(f->eye, 1 - d / 3, 1 - 2 * d / 3, 1 - 2 * d / 3, 1e-9) && NearP(f->target, 1, 1, 1), "an oblique direction (1, 2, 2) is kept: the eye is at the centre minus d (1, 2, 2) / 3");

  // Several boxes: the union (0,0,0)-(4,1,1): centre (2, 0.5, 0.5), half diagonal sqrt(16+1+1)/2 = 2.1213203; at 90 degrees d = 3.
  PerspectiveView u;
  u.eye = Point3d(2, 0.5, 20);
  u.target = Point3d(2, 0.5, 0);
  u.fov_degrees = 90.0;
  f = FrameBoxes(u, {{0, 0, 0, 1, 1, 1}, {3, 0, 0, 4, 1, 1}});
  d8test::Check(f && NearP(f->target, 2, 0.5, 0.5) && Near(f->eye.z - 0.5, 3.0, 1e-9) && Near(f->eye.x, 2) && Near(f->eye.y, 0.5), "two boxes are framed together: the centre of their union and distance 3 at 90 degrees");
  // Boxes given in any order give the same union.
  const auto g = FrameBoxes(u, {{3, 0, 0, 4, 1, 1}, {0, 0, 0, 1, 1, 1}});
  d8test::Check(g && f && NearP(g->eye, f->eye.x, f->eye.y, f->eye.z) && NearP(g->target, f->target.x, f->target.y, f->target.z), "the order of the boxes does not matter");
  // A box inside another does not change the frame; negative coordinates work.
  const auto neg = FrameBoxes(u, {{-2, -2, -2, 0, 0, 0}});
  d8test::Check(neg && NearP(neg->target, -1, -1, -1) && Near(neg->eye.z + 1.0, std::sqrt(3.0) / std::sin(kPi / 4), 1e-9), "a box at negative coordinates is framed about its centre (-1, -1, -1)");
  const auto inside = FrameBoxes(u, {{0, 0, 0, 4, 1, 1}, {1, 0.2, 0.2, 2, 0.8, 0.8}});
  const auto outer = FrameBoxes(u, {{0, 0, 0, 4, 1, 1}});
  d8test::Check(inside && outer && NearP(inside->eye, outer->eye.x, outer->eye.y, outer->eye.z), "a box inside another changes nothing");

  // Each side of the union comes from the box that reaches furthest on that axis. B1 = (0,0,0)-(1,1,1); B2 = (-1,-2,-3)-(0.5,0.5,0.5) reaches further in all
  // three minima: union (-1,-2,-3)-(1,1,1), centre (0, -0.5, -1), half diagonal sqrt(4 + 9 + 16) / 2 = 2.6925824; B3 = (0,0,0)-(3,4,5) reaches further in all
  // three maxima: union (0,0,0)-(3,4,5), centre (1.5, 2, 2.5), half diagonal sqrt(9 + 16 + 25) / 2 = 3.5355339. At 90 degrees d = r / sin 45 = r sqrt(2).
  u.fov_degrees = 90.0;
  f = FrameBoxes(u, {{0, 0, 0, 1, 1, 1}, {-1, -2, -3, 0.5, 0.5, 0.5}});
  d8test::Check(f && NearP(f->target, 0, -0.5, -1) && Near(f->eye.DistanceTo(f->target), std::sqrt(29.0) / 2.0 * std::sqrt(2.0), 1e-9), "the lowest corner comes from the second box on all three axes: centre (0, -0.5, -1), distance sqrt(29) / 2 x sqrt 2 = 3.8078866");
  f = FrameBoxes(u, {{0, 0, 0, 1, 1, 1}, {0, 0, 0, 3, 4, 5}});
  d8test::Check(f && NearP(f->target, 1.5, 2, 2.5) && Near(f->eye.DistanceTo(f->target), std::sqrt(50.0) / 2.0 * std::sqrt(2.0), 1e-9), "the highest corner comes from the second box on all three axes: centre (1.5, 2, 2.5), distance sqrt(50) / 2 x sqrt 2 = 5");
  f = FrameBoxes(u, {{0, 0, 0, 3, 4, 5}, {0, 0, 0, 1, 1, 1}, {-1, -2, -3, 0.5, 0.5, 0.5}});
  d8test::Check(f && NearP(f->target, 1.0, 1.0, 1.0) && Near(f->eye.DistanceTo(f->target), std::sqrt(16.0 + 36.0 + 64.0) / 2.0 * std::sqrt(2.0), 1e-9), "three boxes together: union (-1,-2,-3)-(3,4,5), centre (1, 1, 1), distance sqrt(116) / 2 x sqrt 2");
  // Refusals: no boxes, an inverted box, a point, a bad angle of view, eye on the target.
  d8test::Check(!FrameBoxes(v, {}).has_value(), "no boxes: refused");
  d8test::Check(!FrameBoxes(v, {{2, 0, 0, 1, 1, 1}}).has_value() && !FrameBoxes(v, {{0, 2, 0, 1, 1, 1}}).has_value() && !FrameBoxes(v, {{0, 0, 2, 1, 1, 1}}).has_value(), "a box with a minimum above its maximum in x, y or z: refused");
  d8test::Check(!FrameBoxes(v, {{0, 0, 0, 1, 1, 1}, {5, 5, 5, 4, 6, 6}}).has_value(), "an inverted box among good ones: refused");
  d8test::Check(!FrameBoxes(v, {{1, 1, 1, 1, 1, 1}}).has_value(), "a single point has no size to frame: refused");
  PerspectiveView bad = v;
  bad.fov_degrees = 0.0;
  const bool a = FrameBoxes(bad, cube).has_value();
  bad.fov_degrees = 180.0;
  const bool b = FrameBoxes(bad, cube).has_value();
  bad.fov_degrees = -10.0;
  const bool c = FrameBoxes(bad, cube).has_value();
  bad.fov_degrees = std::nan("");
  const bool e = FrameBoxes(bad, cube).has_value();
  bad.fov_degrees = 179.9;
  const bool ok = FrameBoxes(bad, cube).has_value();
  d8test::Check(!a && !b && !c && !e && ok, "an angle of view of 0, 180, below 0 or not a number is refused; 179.9 is fine");
  bad = v;
  bad.eye = bad.target;
  d8test::Check(!FrameBoxes(bad, cube).has_value(), "an eye on the target has no direction: refused");
  // A flat box (zero height) is fine: (0,0,0)-(2,2,0): half diagonal sqrt(8)/2 = 1.4142136.
  v.fov_degrees = 90.0;
  f = FrameBoxes(v, {{0, 0, 0, 2, 2, 0}});
  d8test::Check(f && NearP(f->target, 1, 1, 0) && Near(f->eye.z, std::sqrt(2.0) / std::sin(kPi / 4), 1e-9), "a flat box is framed about its centre (1, 1, 0) at distance 2");
  // Small things work too: a view 0.5 from its target and a box (0,0,0)-(0.5,0,0): centre (0.25, 0, 0), half diagonal 0.25; at 90 degrees d = 0.25 / sin 45 = 0.35355339,
  // along the old direction (0, 0, -1) from the target, so the eye is (0.25, 0, 0.35355339).
  PerspectiveView sm;
  sm.eye = Point3d(0, 0, 0.75);
  sm.target = Point3d(0, 0, 0.25);
  sm.fov_degrees = 90.0;
  f = FrameBoxes(sm, {{0, 0, 0, 0.5, 0, 0}});
  d8test::Check(f && NearP(f->target, 0.25, 0, 0) && NearP(f->eye, 0.25, 0, 0.25 / std::sin(kPi / 4), 1e-12) && Near(f->eye.z, 0.3535533905932738, 1e-12), "a box of half diagonal 0.25 seen from 0.5 away is framed at distance 0.35355339 (sizes and distances below 1 are not special)");
}

D8_EXTRA_TEST(Sq12UxViewPlanPerspectiveToggle) {
  ViewToggle t;
  t.perspective.eye = Point3d(10, 20, 50);
  t.perspective.target = Point3d(10, 20, 0);
  t.perspective.fov_degrees = 60.0;
  t.selection = {4, 9, 2};
  const double aspect = 2.0;
  // Visible area on the plane through the target: distance 50, half height 50 tan 30 = 28.8675135, half width = 2 x that = 57.735027.
  const PlanArea area = VisibleAreaOnTargetPlane(t.perspective, aspect);
  d8test::Check(Near(area.half_height, 28.867513459481287) && Near(area.half_width, 57.735026918962575) && area.centre_x == 10 && area.centre_y == 20, "the visible area of the 60 degree view at distance 50 with aspect 2: half height 28.8675, half width 57.7350, centred on the target");
  d8test::Check(!t.plan, "starts in the perspective view");
  TogglePlanPerspective(t, aspect);
  d8test::Check(t.plan && Near(t.plan_view.centre_x, 10) && Near(t.plan_view.centre_y, 20) && Near(t.plan_view.half_height, 28.867513459481287) && Near(t.plan_view.half_width, 57.735026918962575), "to plan: centred on the target, the same visible half sizes");
  d8test::Check(t.selection == std::vector<int>({4, 9, 2}), "the selection is carried over unchanged");
  TogglePlanPerspective(t, aspect);
  d8test::Check(!t.plan && NearP(t.perspective.target, 10, 20, 0) && NearP(t.perspective.eye, 10, 20, 50, 1e-9) && t.perspective.fov_degrees == 60.0, "back to perspective: eye above the target at distance 28.8675 / tan 30 = 50, as before");
  d8test::Check(t.selection == std::vector<int>({4, 9, 2}), "the selection is still the same");

  // The plan view can be panned and zoomed while shown; back in perspective the visible area follows it.
  TogglePlanPerspective(t, aspect);
  t.plan_view.centre_x = -5;
  t.plan_view.centre_y = 7;
  t.plan_view.half_height = 10.0;
  TogglePlanPerspective(t, aspect);
  d8test::Check(NearP(t.perspective.target, -5, 7, 0) && Near(t.perspective.eye.z, 10.0 / std::tan(30.0 * kPi / 180.0), 1e-9) && Near(t.perspective.eye.x, -5) && Near(t.perspective.eye.y, 7), "after panning to (-5, 7) and zooming to half height 10 the perspective eye is above (-5, 7) at 10 / tan 30 = 17.3205");
  d8test::Check(Near(VisibleAreaOnTargetPlane(t.perspective, aspect).half_height, 10.0, 1e-9) && Near(VisibleAreaOnTargetPlane(t.perspective, aspect).half_width, 20.0, 1e-9), "and its visible area has half height 10 and half width 20");

  // A tilted perspective view (eye off to the side): the visible area uses the distance to the target. eye (0,0,10), target (4,3,0): distance sqrt(125) = 11.18034; fov 90: tan 45 = 1.
  PerspectiveView tilt;
  tilt.eye = Point3d(0, 0, 10);
  tilt.target = Point3d(4, 3, 0);
  tilt.fov_degrees = 90.0;
  const PlanView p = ToPlan(tilt, 1.5);
  d8test::Check(Near(p.half_height, std::sqrt(125.0)) && Near(p.half_width, 1.5 * std::sqrt(125.0)) && Near(p.centre_x, 4) && Near(p.centre_y, 3), "a tilted view at distance sqrt(125) and 90 degrees: half height sqrt(125), half width 1.5 times that, centre (4, 3)");
  const PerspectiveView back = ToPerspective(p, 0.0, 90.0);
  d8test::Check(NearP(back.target, 4, 3, 0) && NearP(back.eye, 4, 3, std::sqrt(125.0)) && back.fov_degrees == 90.0, "the perspective for that plan view is above (4, 3, 0) at height sqrt(125) (tan 45 = 1)");
  // The target height is kept through the toggle.
  ViewToggle h;
  h.perspective.eye = Point3d(0, 0, 13);
  h.perspective.target = Point3d(0, 0, 3);
  h.perspective.fov_degrees = 90.0;
  TogglePlanPerspective(h, 1.0);
  TogglePlanPerspective(h, 1.0);
  d8test::Check(NearP(h.perspective.target, 0, 0, 3) && NearP(h.perspective.eye, 0, 0, 13, 1e-9), "a target at height 3 stays at height 3 and the eye at 13 after two toggles");
  d8test::Check(h.selection.empty(), "an empty selection stays empty");

  // The measured clause: 10 scenes toggled back and forth 5 times: the centre point drifts by under 1 m and the selection stays after every toggle.
  double worst_drift = 0.0, worst_area = 0.0;
  bool selection_kept = true, plan_ok = true;
  for (int sc = 0; sc < 10; ++sc) {
    ViewToggle v;
    const double cx = 100.0 * sc - 300.0, cy = 37.0 * sc + 5.0, cz = 2.0 * sc, dist = 20.0 + 15.0 * sc, fov = 30.0 + 7.0 * sc, asp = 1.0 + 0.2 * sc;
    v.perspective.target = Point3d(cx, cy, cz);
    v.perspective.eye = Point3d(cx + 0.3 * dist, cy - 0.4 * dist, cz + std::sqrt(1.0 - 0.25) * dist);   // distance exactly dist: sqrt(0.09 + 0.16 + 0.75) = 1
    v.perspective.fov_degrees = fov;
    v.selection = {sc, sc + 1, 7 * sc + 3};
    const std::vector<int> sel = v.selection;
    const double half_h = dist * std::tan(fov / 2.0 * kPi / 180.0);   // the visible half height written out here
    for (int round = 0; round < 5; ++round) {
      TogglePlanPerspective(v, asp);
      plan_ok = plan_ok && v.plan && Near(v.plan_view.half_height, half_h, 1e-9) && Near(v.plan_view.half_width, asp * half_h, 1e-9);
      selection_kept = selection_kept && v.selection == sel;
      worst_drift = std::fmax(worst_drift, std::hypot(v.plan_view.centre_x - cx, v.plan_view.centre_y - cy));
      TogglePlanPerspective(v, asp);
      selection_kept = selection_kept && v.selection == sel && !v.plan;
      worst_drift = std::fmax(worst_drift, std::hypot(v.perspective.target.x - cx, v.perspective.target.y - cy));
      worst_area = std::fmax(worst_area, std::fabs(VisibleAreaOnTargetPlane(v.perspective, asp).half_height - half_h));
    }
  }
  d8test::Check(plan_ok, "in all 10 scenes the plan view shows the half height d tan(fov / 2) and half width aspect times that, at every toggle");
  d8test::Check(selection_kept, "the selection is the same after each of the 100 toggles");
  d8test::Check(worst_drift < 1.0 && worst_drift < 1e-6, "the centre point drifts by less than 1 m (in fact under a millionth) over 5 round trips in each scene");
  d8test::Check(worst_area < 1e-6, "and the visible area after a round trip equals the one before");
}

D8_EXTRA_TEST(Sq12UxCustomUnitScale) {
  const auto furlong = CustomUnit::Make("  Furlong ", " fur ", 201.168);
  d8test::Check(furlong.has_value() && furlong->Name() == "Furlong" && furlong->Abbreviation() == "fur" && furlong->MetresPerUnit() == 201.168, "a unit with a name, an abbreviation and a size in metres; blanks around the names are removed");
  d8test::Check(furlong && Near(furlong->ToMetres(2.0), 402.336, 1e-9) && Near(furlong->FromMetres(402.336), 2.0, 1e-12) && furlong->ToMetres(0) == 0.0 && Near(furlong->ToMetres(-1), -201.168, 1e-12), "2 furlongs are 402.336 m and back; 0 stays 0; negative lengths convert");
  // A furlong is 660 ft, 7920 in, 220 yd; a chain is 66 ft: 10 chains make a furlong.
  d8test::Check(furlong && Near(furlong->ToUnit(1.0, UnitSystem::Feet), 660.0, 1e-9) && Near(furlong->ToUnit(1.0, UnitSystem::Inches), 7920.0, 1e-8) && Near(furlong->ToUnit(1.0, UnitSystem::Yards), 220.0, 1e-9) && Near(furlong->ToUnit(1.0, UnitSystem::Kilometers), 0.201168, 1e-12), "1 furlong is 660 ft, 7920 in, 220 yd, 0.201168 km");
  d8test::Check(furlong && Near(furlong->FromUnit(660.0, UnitSystem::Feet), 1.0, 1e-12) && Near(furlong->FromUnit(1000.0, UnitSystem::Meters), 1000.0 / 201.168, 1e-12) && Near(furlong->FromUnit(5280.0, UnitSystem::Feet), 8.0, 1e-9), "660 ft are 1 furlong; 5280 ft (a mile) are 8 furlongs");
  d8test::Check(furlong && furlong->ToUnit(5.0, UnitSystem::None) == 0.0 && furlong->FromUnit(5.0, UnitSystem::None) == 0.0, "a unit that has no length (None) gives 0");
  const auto chain = CustomUnit::Make("Chain", "ch", 66.0 * 0.3048);
  d8test::Check(chain && furlong && Near(furlong->MetresPerUnit() / chain->MetresPerUnit(), 10.0, 1e-12) && Near(chain->ToUnit(10.0, UnitSystem::Meters), 201.168, 1e-9), "10 chains are one furlong");
  // A scale that is not a power of ten, and tiny and huge scales.
  const auto odd = CustomUnit::Make("Grid", "g", 2.5);
  d8test::Check(odd && odd->ToMetres(4.0) == 10.0 && odd->FromMetres(10.0) == 4.0 && Near(odd->ToUnit(1.0, UnitSystem::Centimeters), 250.0, 1e-9), "a grid unit of 2.5 m: 4 of them are 10 m, 1 is 250 cm");
  const auto tiny = CustomUnit::Make("Fm", "fm", 1e-15);
  const auto huge = CustomUnit::Make("Pc3", "p3", 3.0857e19);
  d8test::Check(tiny && huge && Near(tiny->ToMetres(1e15), 1.0, 1e-9) && Near(huge->ToMetres(1.0), 3.0857e19, 1e6), "very small and very large scales are accepted");
  // Refusals.
  d8test::Check(!CustomUnit::Make("", "x", 1.0) && !CustomUnit::Make("   ", "x", 1.0) && !CustomUnit::Make("X", "", 1.0) && !CustomUnit::Make("X", " \t", 1.0), "a blank name or abbreviation is refused");
  d8test::Check(!CustomUnit::Make("X", "x", 0.0) && !CustomUnit::Make("X", "x", -2.0) && !CustomUnit::Make("X", "x", std::nan("")) && !CustomUnit::Make("X", "x", HUGE_VAL) && !CustomUnit::Make("X", "x", -HUGE_VAL), "a size of 0, below 0, nan or infinite is refused");
  d8test::Check(!CustomUnit::Make("A|B", "x", 1.0) && !CustomUnit::Make("X", "a|b", 1.0), "a vertical bar in a name is refused (it separates the saved fields)");
  // Text of a value.
  d8test::Check(furlong && furlong->Format(12.5, 2) == "12.50 fur" && furlong->Format(12.4, 0) == "12 fur" && furlong->Format(12.6, 0) == "13 fur" && furlong->Format(-0.125, 3) == "-0.125 fur", "values are written fixed point with the abbreviation");
  d8test::Check(furlong && furlong->Format(1.6, -3) == "2 fur" && furlong->Format(0.1, 13) == "0.100000000000 fur" && furlong->Format(0.1, 12) == "0.100000000000 fur", "a decimal count below 0 is 0 and above 12 is 12");
  // Saved text.
  d8test::Check(furlong && furlong->ToText() == "custom_unit=Furlong|fur|201.168\n", "saved as custom_unit=<name>|<abbreviation>|<metres>");
  const auto back = CustomUnit::FromText("custom_unit=Furlong|fur|201.168\n");
  d8test::Check(back && back->Name() == "Furlong" && back->Abbreviation() == "fur" && back->MetresPerUnit() == 201.168, "it reads back exactly");
  const auto spaced = CustomUnit::FromText("  custom_unit= Chain | ch |20.1168  ");
  d8test::Check(spaced && spaced->Name() == "Chain" && spaced->Abbreviation() == "ch" && spaced->MetresPerUnit() == 20.1168, "blanks around the fields and the line are ignored");
  d8test::Check(odd && CustomUnit::FromText(odd->ToText())->MetresPerUnit() == 2.5 && CustomUnit::FromText(tiny->ToText())->MetresPerUnit() == 1e-15, "sizes of any magnitude read back exactly");
  bool refused = true;
  for (const char* bad : {"", "custom_unit=", "custom_unit=A|a", "custom_unit=A|a|", "custom_unit=A|a|x", "custom_unit=A|a|1x", "custom_unit=A|a|0", "custom_unit=A|a|-3", "custom_unit=|a|1", "custom_unit=A||1",
                          "unit=A|a|1", "custom_unit=A|a|1|2", "custom_unit=A|a|1\ncustom_unit=B|b|2", "custom_unit=A|a|nan", "custom_unit=A|a\n|1", "custom_unit=A\n|a|1", "custom_unit=A|a|1\n2"}) {
    refused = refused && !CustomUnit::FromText(bad).has_value();
  }
  d8test::Check(refused, "text with a missing, empty, non-numeric, zero or negative size, an empty name, a wrong key, an extra field or two lines is refused");
}

D8_EXTRA_TEST(Sq12UxMaterialSearchFiltersAsYouType) {
  const std::vector<std::string> all = {"Oak Planks", "Brick Red", "oak veneer", "Steel Brushed", "Glass Clear", "Red Oak Floor", "Concrete"};
  TypeAheadFilter f(all);
  auto eq = [](const std::vector<std::string>& a, const std::vector<std::string>& b) { return a == b; };
  d8test::Check(eq(f.Visible(), all) && f.Text().empty(), "before typing the whole list shows in its order");
  f.Type('o');
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor", "Concrete"}) && f.Text() == "o", "'o': the four names with an o in any letter case, in list order");
  f.Type('A');
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor"}) && f.Text() == "oA", "'oA' (typed capital): three names contain oa in any case");
  f.Type('k');
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor"}), "'oAk': the same three");
  f.Type(' ');
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor"}) && f.Text() == "oAk ", "'oAk ' with a trailing blank: the blank around the text is not part of the search");
  f.Backspace();
  f.Type('x');
  d8test::Check(f.Visible().empty(), "'oAkx': nothing matches");
  f.Backspace();
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor"}) && f.Text() == "oAk", "deleting a character widens the list again");
  f.Backspace();
  f.Backspace();
  d8test::Check(eq(f.Visible(), {"Oak Planks", "oak veneer", "Red Oak Floor", "Concrete"}) && f.Text() == "o", "back to 'o': four names");
  f.Backspace();
  d8test::Check(eq(f.Visible(), all) && f.Text().empty(), "an empty text shows everything again");
  f.Backspace();
  d8test::Check(eq(f.Visible(), all), "a backspace on empty text changes nothing");
  f.Type(' ');
  d8test::Check(eq(f.Visible(), all) && f.Text() == " ", "a single blank matches everything");
  f.Clear();
  f.Type('r');
  f.Type('e');
  f.Type('d');
  d8test::Check(eq(f.Visible(), {"Brick Red", "Red Oak Floor"}), "'red' finds Brick Red and Red Oak Floor");
  f.Clear();
  d8test::Check(eq(f.Visible(), all) && f.Text().empty(), "clear shows everything");
  for (char c : std::string("steel")) f.Type(c);
  d8test::Check(eq(f.Visible(), {"Steel Brushed"}), "'steel' finds one name");
  f.Clear();
  for (char c : std::string("zz")) f.Type(c);
  d8test::Check(f.Visible().empty(), "'zz' finds none");

  // The same results as the plain filter for every prefix of several words typed one key at a time.
  bool same = true;
  for (const std::string word : {"brushed", "OAK FLOOR", "e", "clear", "cr"}) {
    TypeAheadFilter g(all);
    std::string typed;
    for (char c : word) {
      g.Type(c);
      typed.push_back(c);
      same = same && g.Visible() == FilterNames(all, typed);
    }
  }
  d8test::Check(same, "typing a word one key at a time gives FilterNames of the text typed so far after every key");
  // Duplicates and non-ASCII letters.
  const std::vector<std::string> odd = {"Zinc", "zinc", "Zinc", "\xC3\x84rmel", "Weiss"};
  d8test::Check(FilterNames(odd, "ZINC") == std::vector<std::string>({"Zinc", "zinc", "Zinc"}), "repeated names all stay, in order");
  d8test::Check(FilterNames(odd, "\xC3\x84") == std::vector<std::string>({"\xC3\x84rmel"}) && FilterNames(odd, "\xC3\xA4").empty(), "letter case is folded for ASCII letters only: the capital a-umlaut matches itself, the small one does not");
  d8test::Check(FilterNames(odd, "  s  ") == std::vector<std::string>({"Weiss"}) && FilterNames({}, "x").empty() && FilterNames(odd, "").size() == 5, "blanks around a query are removed; an empty list stays empty; an empty query keeps all");
  d8test::Check(FilterNames({"a b", "ab"}, "a b") == std::vector<std::string>({"a b"}), "a blank inside the query is part of it");
}

D8_EXTRA_TEST(Sq12UxRecentFilesSearch) {
  const std::vector<std::string> recent = {"/home/u/proj/Tower.3dm", "C:\\Work\\Bridge.dwg", "/mnt/share/Tower_v2.ifc", "/home/u/proj/notes/tower.txt"};
  auto eq = [](const std::vector<std::string>& a, std::initializer_list<int> idx) {
    std::vector<std::string> want;
    const std::vector<std::string> src = {"/home/u/proj/Tower.3dm", "C:\\Work\\Bridge.dwg", "/mnt/share/Tower_v2.ifc", "/home/u/proj/notes/tower.txt"};
    for (int i : idx) want.push_back(src[static_cast<size_t>(i)]);
    return a == want;
  };
  d8test::Check(eq(SearchRecentFiles(recent, "tower"), {0, 2, 3}), "'tower' finds the three files with Tower in the name, newest first, in any letter case");
  d8test::Check(eq(SearchRecentFiles(recent, "BRIDGE"), {1}), "'BRIDGE' finds the drawing");
  d8test::Check(eq(SearchRecentFiles(recent, "work"), {1}), "a folder name finds the file in it (C:\\Work)");
  d8test::Check(eq(SearchRecentFiles(recent, "proj/notes"), {3}) && eq(SearchRecentFiles(recent, "c:\\w"), {1}), "a part of the path with its separators finds the file");
  d8test::Check(eq(SearchRecentFiles(recent, ".ifc"), {2}) && eq(SearchRecentFiles(recent, "Tower."), {0, 3}), "an extension narrows the list to one file, and a name with a dot (Tower.) finds the two files named Tower with an extension in any letter case");
  d8test::Check(eq(SearchRecentFiles(recent, "proj"), {0, 3}), "'proj' finds the two files in that folder");
  d8test::Check(eq(SearchRecentFiles(recent, ""), {0, 1, 2, 3}) && eq(SearchRecentFiles(recent, "   "), {0, 1, 2, 3}), "an empty or blank search keeps all four in order");
  d8test::Check(SearchRecentFiles(recent, "zzz").empty() && SearchRecentFiles({}, "tower").empty(), "no match, and an empty list, give an empty list");
  d8test::Check(eq(SearchRecentFiles(recent, " tower_v2 "), {2}), "blanks around the search are ignored");
}
