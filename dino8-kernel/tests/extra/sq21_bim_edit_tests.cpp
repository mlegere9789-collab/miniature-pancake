// SQ21 bim, editing rows (raise and lower, rotate, linear array) and the formula function roundup. Expected values are worked out by hand in
// the comment above each test or by a separate reference written in the test (integer arithmetic for roundup).
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_formula.h"
#include "dino8/kernel/sq21_bim_site.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::sq21;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool PtNear(const Pt2& p, double x, double y, double tol = 1e-12) { return Near(p.x, x, tol) && Near(p.y, y, tol); }

}  // namespace

// D8-ARCHICAD-EDIT-0004: raise or lower selected elements along Z by a typed amount, with an option to reassign each element's home story from
// its new elevation.
// Stories Ground 0, First 3.0, Second 6.2, Roof 9.2 (top, open upwards). Elements: a z 0.5 (Ground), b z 3.2 (First), c z 7.0 (Second), d z 1.0
// (Ground, not selected). Raise a, b, c by 3: a 3.5, b 6.2, c 10.0; d stays 1.0. Without the option the home stories stay. With it: a -> First
// (3.0 <= 3.5 < 6.2), b -> Second (6.2 is exactly the elevation of Second: that story), c -> Roof (10.0 >= 9.2); d keeps Ground (not moved).
// Selection a and c only: b stays. c lowered by 6.8 gives 0.2: Ground (the lowest story).
// Lower by 4: a -3.5 is below the lowest story: keeps Ground; b -0.8 as well: keeps First; c 3.0 -> First (exactly the elevation of First).
D8_EXTRA_TEST(Sq21RaiseLowerMovesOnlyTheSelectionAndReassignsTheHomeStory) {
  StoryStack st;
  st.Build({"Ground", "First", "Second", "Roof"}, 0.0, {3.0, 3.2, 3.0, 2.0});
  const std::vector<ElementZ> els = {{"a", 0.5, "Ground"}, {"b", 3.2, "First"}, {"c", 7.0, "Second"}, {"d", 1.0, "Ground"}};
  std::vector<ElementZ> r = RaiseLower(els, {"a", "b", "c"}, 3.0, false, st);
  d8test::Check(r.size() == 4 && Near(r[0].z, 3.5) && Near(r[1].z, 6.2) && Near(r[2].z, 10.0) && Near(r[3].z, 1.0), "raised by 3: 3.5, 6.2, 10.0; the unselected element stays at 1.0");
  d8test::Check(r[0].home_story == "Ground" && r[1].home_story == "First" && r[2].home_story == "Second" && r[3].home_story == "Ground", "option off: the home stories stay");
  r = RaiseLower(els, {"a", "b", "c"}, 3.0, true, st);
  d8test::Check(r[0].home_story == "First" && r[1].home_story == "Second" && r[2].home_story == "Roof" && r[3].home_story == "Ground", "option on: First, Second (exactly on its elevation), Roof; d keeps Ground");
  r = RaiseLower(els, {"a", "b", "c"}, -4.0, true, st);
  d8test::Check(Near(r[0].z, -3.5) && Near(r[1].z, -0.8) && Near(r[2].z, 3.0) && r[0].home_story == "Ground" && r[1].home_story == "First" && r[2].home_story == "First", "lowered by 4: below the lowest story keeps the home story (Ground, First), 3.0 is First");
  r = RaiseLower(els, {"d"}, 0.0, true, st);
  d8test::Check(Near(r[3].z, 1.0) && r[3].home_story == "Ground" && Near(r[0].z, 0.5) && r[1].home_story == "First", "moving d by 0 with the option: Ground; the others untouched");
  r = RaiseLower(els, {}, 5.0, true, st);
  d8test::Check(Near(r[0].z, 0.5) && Near(r[2].z, 7.0) && r[2].home_story == "Second", "an empty selection moves nothing");
  r = RaiseLower(els, {"zz"}, 5.0, true, st);
  d8test::Check(Near(r[0].z, 0.5) && Near(r[1].z, 3.2) && Near(r[2].z, 7.0) && Near(r[3].z, 1.0), "a selected id that is not an element moves nothing");
  r = RaiseLower(els, {"a", "c"}, 3.0, true, st);
  d8test::Check(Near(r[0].z, 3.5) && Near(r[1].z, 3.2) && Near(r[2].z, 10.0) && r[1].home_story == "First" && r[2].home_story == "Roof", "a selection with an unselected element in between (a, c): b stays at 3.2 and First, c is still moved");
  r = RaiseLower(els, {"c"}, -6.8, true, st);
  d8test::Check(Near(r[2].z, 0.2) && r[2].home_story == "Ground", "c lowered by 6.8 lands at 0.2 in the lowest story Ground");
  d8test::Check(HomeStoryIndex(st, -0.001) == -1 && HomeStoryIndex(st, 0.0) == 0 && HomeStoryIndex(st, 2.999) == 0 && HomeStoryIndex(st, 3.0) == 1 && HomeStoryIndex(st, 9.2) == 3 && HomeStoryIndex(st, 100.0) == 3, "home story by elevation: boundaries belong to the upper story, the top story is open upwards");
}

// D8-ARCHICAD-EDIT-0002: rotate selected elements about a clicked centre by a graphically defined or typed angle, with an optional rotated copy
// and a quick 90-degree step in either direction.
// Counter-clockwise for a positive angle. (1,0) about the origin by 90: (0,1) exactly. (2,3) about (1,1): relative (1,2); by +90 (-2,1) -> (-1,2); by
// -90 (2,-1) -> (3,0); by 180 (-1,-2) -> (0,-1). 30 degrees on (1,0): (cos 30, sin 30) = (0.8660254037844386, 0.5); 45 degrees: (sqrt(2)/2, sqrt(2)/2);
// 450 = 90, -270 = 90, 360 = 0. The graphic angle from the direction to (1,0) to the direction to (0,2): +90; to (-1,0): 180; to (0,-3): -90;
// from (1,1) to (1,-1): -90; to (2,2): 0. With the copy option the two points keep their places and the rotated ones are listed after them.
D8_EXTRA_TEST(Sq21RotateSelectionAboutACentreTypedOrGraphic) {
  const Pt2 o{0, 0}, c{1, 1};
  const Pt2 q = RotatePoint({1, 0}, o, 90.0);
  d8test::Check(q.x == 0.0 && q.y == 1.0, "(1,0) turned by 90 is exactly (0,1)");
  d8test::Check(PtNear(RotatePoint({2, 3}, c, 90.0), -1.0, 2.0) && PtNear(RotatePoint({2, 3}, c, -90.0), 3.0, 0.0) && PtNear(RotatePoint({2, 3}, c, 180.0), 0.0, -1.0), "(2,3) about (1,1): +90 (-1,2), -90 (3,0), 180 (0,-1)");
  d8test::Check(RotatePoint({2, 3}, c, 0.0).x == 2.0 && RotatePoint({2, 3}, c, 0.0).y == 3.0 && RotatePoint({2, 3}, c, 360.0).x == 2.0 && RotatePoint({2, 3}, c, 360.0).y == 3.0, "0 and 360 degrees change nothing");
  d8test::Check(PtNear(RotatePoint({1, 0}, o, 30.0), 0.8660254037844386, 0.5) && PtNear(RotatePoint({1, 0}, o, 45.0), 0.7071067811865476, 0.7071067811865476), "30 and 45 degrees: the closed forms");
  d8test::Check(PtNear(RotatePoint({1, 0}, o, 450.0), 0.0, 1.0) && PtNear(RotatePoint({1, 0}, o, -270.0), 0.0, 1.0) && PtNear(RotatePoint({1, 0}, o, -90.0), 0.0, -1.0) && PtNear(RotatePoint({1, 0}, o, 270.0), 0.0, -1.0), "450 and -270 are 90, -90 and 270 are the same turn to the right");
  d8test::Check(PtNear(RotatePoint({1, 0}, o, -30.0), 0.8660254037844386, -0.5) && PtNear(RotatePoint({1, 0}, o, 120.0), -0.5, 0.8660254037844386), "-30 turns clockwise, 120 gives (-1/2, sqrt(3)/2)");
  d8test::Check(PtNear(RotatePoint(c, c, 77.0), 1.0, 1.0, 0.0), "the centre does not move");
  const std::vector<Pt2> pts = {{2, 3}, {1, 2}};
  std::vector<Pt2> moved = RotateSelection(pts, c, 90.0, false);
  d8test::Check(moved.size() == 2 && PtNear(moved[0], -1.0, 2.0) && PtNear(moved[1], 0.0, 1.0), "without the copy option only the rotated points remain");
  std::vector<Pt2> copied = RotateSelection(pts, c, 90.0, true);
  d8test::Check(copied.size() == 4 && PtNear(copied[0], 2.0, 3.0, 0.0) && PtNear(copied[1], 1.0, 2.0, 0.0) && PtNear(copied[2], -1.0, 2.0) && PtNear(copied[3], 0.0, 1.0), "with the copy option the originals stay and the rotated points follow");
  d8test::Check(RotateSelection({}, c, 90.0, true).empty(), "nothing selected: nothing results");
  GraphicAngle g = AngleFromPoints(o, {1, 0}, {0, 2});
  d8test::Check(g.ok && Near(g.degrees, 90.0, 1e-9), "graphic angle (1,0) -> (0,2): +90");
  g = AngleFromPoints(o, {1, 0}, {-1, 0});
  d8test::Check(g.ok && g.degrees == 180.0, "graphic angle to the opposite direction: 180, not -180");
  g = AngleFromPoints(o, {1, 0}, {0, -3});
  d8test::Check(g.ok && Near(g.degrees, -90.0, 1e-9), "graphic angle to (0,-3): -90");
  g = AngleFromPoints(o, {1, 1}, {1, -1});
  d8test::Check(g.ok && Near(g.degrees, -90.0, 1e-9), "graphic angle (1,1) -> (1,-1): -90");
  g = AngleFromPoints(o, {1, 1}, {2, 2});
  d8test::Check(g.ok && g.degrees == 0.0, "same direction: 0");
  g = AngleFromPoints(o, {1, 0}, {1, 1});
  d8test::Check(g.ok && Near(g.degrees, 45.0, 1e-9), "graphic angle (1,0) -> (1,1): 45");
  d8test::Check(!AngleFromPoints(o, o, {1, 0}).ok && !AngleFromPoints(o, {1, 0}, o).ok, "a point on the centre has no direction");
  // turning the first picked point by the graphic angle lands it on the ray to the second picked point
  const Pt2 from{3, 1}, to{-2, 4};
  const GraphicAngle ga = AngleFromPoints(c, from, to);
  const Pt2 landed = RotatePoint(from, c, ga.degrees);
  const double cr = (landed.x - c.x) * (to.y - c.y) - (landed.y - c.y) * (to.x - c.x), dt = (landed.x - c.x) * (to.x - c.x) + (landed.y - c.y) * (to.y - c.y);
  d8test::Check(ga.ok && Near(cr, 0.0, 1e-9) && dt > 0, "rotating by the graphic angle puts the first point on the ray to the second");
  d8test::Check(QuickRotateStep(TurnSide::Left) == 90.0 && QuickRotateStep(TurnSide::Right) == -90.0, "quick step: 90 to the left, -90 to the right");
  Pt2 p{1, 0};
  for (int k = 0; k < 4; ++k) p = RotatePoint(p, o, QuickRotateStep(TurnSide::Left));
  d8test::Check(p.x == 1.0 && p.y == 0.0, "four quick steps to the left give the starting point exactly");
  Pt2 pr{1, 0};
  for (int k = 0; k < 3; ++k) pr = RotatePoint(pr, o, QuickRotateStep(TurnSide::Right));
  d8test::Check(pr.x == 0.0 && pr.y == 1.0, "three quick steps to the right give (0,1) exactly");
  const Pt2 m90 = RotatePoint({1, 0}, o, -90.0), m270 = RotatePoint({1, 0}, o, -270.0), m180 = RotatePoint({1, 0}, o, -180.0), m450 = RotatePoint({1, 0}, o, -450.0);
  d8test::Check(m90.x == 0.0 && m90.y == -1.0 && m270.x == 0.0 && m270.y == 1.0 && m180.x == -1.0 && m180.y == 0.0 && m450.x == 0.0 && m450.y == -1.0, "negative multiples of 90 degrees are exact too: -90, -270, -180, -450");
  g = AngleFromPoints(o, {-1, 0}, {1, 0});
  d8test::Check(g.ok && g.degrees == 180.0, "graphic angle from (-1,0) to (1,0): 180 exactly");
  g = AngleFromPoints(o, {0, 2}, {0, -1});
  d8test::Check(g.ok && g.degrees == 180.0, "graphic angle from (0,2) to (0,-1): 180 exactly");
}

// D8-REVIT-MODIFY-0013 (linear array, count and spacing): the members follow the original at the displacement given to the second member or
// to the last member, with an option to constrain the direction.
// Origin (1,2), displacement (3,0), 4 members. Second: 1 2 3 4 times 3 -> x = 1, 4, 7, 10. Last: the last member is 3 away, so spacing 1:
// x = 1, 2, 3, 4. Displacement (6,2), 3 members, Last: (1,2), (4,3), (7,4); Second: (1,2), (7,4), (13,6). Constrain on (6,2) keeps the larger
// component (6,0): Second, 3 members: (1,2), (7,2), (13,2); constrain on (1,-4): (0,-4) -> (1,2), (1,-2), (1,-6); a tie (3,3) keeps the
// horizontal one. Fewer than 2 members: no array.
D8_EXTRA_TEST(Sq21LinearArrayCountSpacingMoveToConstrain) {
  LinearArrayInput a;
  a.origin = {1, 2}; a.displacement = {3, 0}; a.count = 4; a.move_to = ArrayMoveTo::Second;
  std::vector<Pt2> r = LinearArray(a);
  d8test::Check(r.size() == 4 && PtNear(r[0], 1, 2) && PtNear(r[1], 4, 2) && PtNear(r[2], 7, 2) && PtNear(r[3], 10, 2), "Second, 4 members, 3 apart: x = 1 4 7 10");
  a.move_to = ArrayMoveTo::Last;
  r = LinearArray(a);
  d8test::Check(r.size() == 4 && PtNear(r[0], 1, 2) && PtNear(r[1], 2, 2) && PtNear(r[2], 3, 2) && PtNear(r[3], 4, 2), "Last: the last member is 3 away, so the members are 1 apart: x = 1 2 3 4");
  a.displacement = {6, 2}; a.count = 3;
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[0], 1, 2) && PtNear(r[1], 4, 3) && PtNear(r[2], 7, 4), "Last, 3 members, displacement (6,2): (1,2) (4,3) (7,4)");
  a.move_to = ArrayMoveTo::Second;
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[1], 7, 4) && PtNear(r[2], 13, 6), "Second, displacement (6,2): (1,2) (7,4) (13,6)");
  a.constrain = true;
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[0], 1, 2) && PtNear(r[1], 7, 2) && PtNear(r[2], 13, 2), "constrain keeps the larger component (6,0): (1,2) (7,2) (13,2)");
  a.displacement = {1, -4};
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[1], 1, -2) && PtNear(r[2], 1, -6), "constrain on (1,-4) keeps (0,-4): (1,2) (1,-2) (1,-6)");
  a.displacement = {3, 3};
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[1], 4, 2) && PtNear(r[2], 7, 2), "a tie keeps the horizontal component");
  a.displacement = {-3, 3};
  r = LinearArray(a);
  d8test::Check(r.size() == 3 && PtNear(r[1], -2, 2) && PtNear(r[2], -5, 2), "a tie with a negative x keeps (-3,0)");
  a.constrain = false; a.count = 2; a.move_to = ArrayMoveTo::Last; a.displacement = {5, 5};
  r = LinearArray(a);
  d8test::Check(r.size() == 2 && PtNear(r[1], 6, 7), "two members, Last: the second is the last, displaced by (5,5)");
  a.count = 1;
  d8test::Check(LinearArray(a).empty(), "one member: no array");
  a.count = 0;
  d8test::Check(LinearArray(a).empty(), "no member: no array");
  a.count = -3;
  d8test::Check(LinearArray(a).empty(), "a negative count: no array");
  // equal spacing and the last member for every count under the Last option
  bool ok = true;
  for (int n = 2; n <= 12; ++n) {
    LinearArrayInput b;
    b.origin = {0, 0}; b.displacement = {11, -7}; b.count = n; b.move_to = ArrayMoveTo::Last;
    const std::vector<Pt2> m = LinearArray(b);
    ok = ok && static_cast<int>(m.size()) == n && PtNear(m.back(), 11, -7, 1e-12);
    for (int i = 0; i < n; ++i) ok = ok && PtNear(m[static_cast<size_t>(i)], 11.0 * i / (n - 1), -7.0 * i / (n - 1), 1e-12);
  }
  d8test::Check(ok, "Last, 2 to 12 members: the last member is always at the displacement, the others equally spaced");
}

// D8-REVIT-CENSUS-1259: the formula function roundup rounds a number up (away from zero) to a whole number or to a number of decimals.
// roundup(1.2) = 2, roundup(1) = 1, roundup(0.0001) = 1, roundup(0) = 0, roundup(-1.2) = -2 (away from zero); roundup(3.14159, 2) = 3.15, roundup(3.14159,
// 0) = 4, roundup(1234.5, -2) = 1300, roundup(1.231, 1) = 1.3. A length stays a length: roundup(1.2m) = 2 m, an area likewise. The name is not case
// sensitive and the argument can be a variable or an expression: roundup(w / 0.3) with w = 1 gives 4. Reference: for x = k / 100 (k from -1000 to
// 1000) the whole-number result is the integer ceiling of |k| / 100 with the sign of k, and the one-decimal result is the ceiling of |k| / 10 over 10.
D8_EXTRA_TEST(Sq21FormulaRoundUpGoesAwayFromZero) {
  using namespace dino8::kernel::sq15;
  auto N = [](const std::string& f, const std::map<std::string, Value>& v = {}) {
    const EvalResult r = Evaluate(f, v);
    return r.ok && r.value.kind == Value::Kind::Number ? r.value.num : std::numeric_limits<double>::quiet_NaN();
  };
  d8test::Check(N("roundup(1.2)") == 2.0 && N("roundup(1)") == 1.0 && N("roundup(0.0001)") == 1.0 && N("roundup(0)") == 0.0 && N("roundup(2.0000001)") == 3.0, "roundup(1.2) = 2, roundup(1) = 1, roundup(0.0001) = 1, roundup(0) = 0, roundup(2.0000001) = 3");
  d8test::Check(N("roundup(-1.2)") == -2.0 && N("roundup(-1)") == -1.0 && N("roundup(-0.0001)") == -1.0, "negative numbers go away from zero: -2, -1, -1");
  d8test::Check(Near(N("roundup(3.14159, 2)"), 3.15) && N("roundup(3.14159, 0)") == 4.0 && N("roundup(1234.5, -2)") == 1300.0 && Near(N("roundup(1.231, 1)"), 1.3) && Near(N("roundup(-3.14159, 2)"), -3.15), "with decimals: 3.15, 4, 1300, 1.3, -3.15");
  d8test::Check(Near(N("roundup(3.15, 2)"), 3.15) && Near(N("roundup(0.3, 1)"), 0.3), "a value already on the decimal stays: 3.15, 0.3");
  const EvalResult len = Evaluate("roundup(1.2m)", {});
  d8test::Check(len.ok && len.value.dim == Dim::Length && Near(len.value.num, 2.0), "roundup(1.2m) is the length 2 m");
  const EvalResult area = Evaluate("roundup(2.5m2)", {});
  d8test::Check(area.ok && area.value.dim == Dim::Area && Near(area.value.num, 3.0), "roundup(2.5m2) is the area 3 m2");
  d8test::Check(N("ROUNDUP(1.2)") == 2.0 && N("RoundUp(1.2)") == 2.0, "the name is not case sensitive");
  d8test::Check(N("roundup(w / 0.3)", {{"w", Value::Num(1.0)}}) == 4.0 && N("roundup(0.9 / 0.3)") == 3.0 && N("roundup(2 * 1.6)") == 4.0, "variables and expressions: 1 / 0.3 -> 4, 0.9 / 0.3 = 3 stays 3, 3.2 -> 4");
  d8test::Check(std::isnan(N("roundup()")) && std::isnan(N("roundup(1, 2, 3)")) && std::isnan(N("roundup(1.2, 1.5)")), "no argument, three arguments, a fractional decimal count: errors");
  d8test::Check(!Evaluate("roundup()", {}).ok && !Evaluate("roundup(1.2, 20)", {}).ok && !Evaluate("roundup(1.2, 1.5)", {}).ok, "errors are reported as not ok");
  int bad = 0;
  for (int k = -1000; k <= 1000; ++k) {
    char buf[32];
    const int a = k < 0 ? -k : k;
    std::snprintf(buf, sizeof buf, "roundup(%s%d.%02d)", k < 0 ? "-" : "", a / 100, a % 100);
    const int whole = (a + 99) / 100;
    if (N(buf) != (k < 0 ? -whole : whole)) ++bad;
    std::snprintf(buf, sizeof buf, "roundup(%s%d.%02d, 1)", k < 0 ? "-" : "", a / 100, a % 100);
    const int tenths = (a + 9) / 10;
    if (!Near(N(buf), (k < 0 ? -tenths : tenths) / 10.0, 1e-12)) ++bad;
  }
  d8test::Check(bad == 0, "2001 values k / 100: roundup equals the integer ceiling away from zero, with 0 and 1 decimals");
}
