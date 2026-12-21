// Tests of the layout rules and mass-floor schedule of include/dino8/kernel/sq15_bim_calc.h for the Register rows D8-REVIT-ARCH-0091 (curtain grid
// layout), D8-REVIT-CENSUS-0152 (beam system layout rule), D8-REVIT-MASS-0004 and D8-REVIT-MASS-0005 (mass floors and their schedule). Expected values are
// worked out by hand from the definitions in the comment above each test (equal divisions, multiples of a distance, shoelace area, prism volume).
#include <cmath>
#include <vector>

#include "dino8/kernel/sq15_bim_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Bases(const GridResult& r, const std::vector<double>& want, double tol = 1e-12) {
  if (!r.ok || r.lines.size() != want.size()) return false;
  for (size_t i = 0; i < want.size(); ++i)
    if (!Near(r.lines[i].base, want[i], tol)) return false;
  return true;
}
bool Panels(const GridResult& r, const std::vector<double>& want, double tol = 1e-12) {
  if (r.panels.size() != want.size()) return false;
  for (size_t i = 0; i < want.size(); ++i)
    if (!Near(r.panels[i], want[i], tol)) return false;
  return true;
}
bool Centres(const BeamLayout& r, const std::vector<double>& want, double tol = 1e-12) {
  if (!r.ok || r.centres.size() != want.size()) return false;
  for (size_t i = 0; i < want.size(); ++i)
    if (!Near(r.centres[i], want[i], tol)) return false;
  return true;
}
GridSpec G(GridRule rule, double value, GridJustify j = GridJustify::Beginning, double offset = 0, double angle = 0) {
  GridSpec s;
  s.rule = rule;
  s.value = value;
  s.justify = j;
  s.offset = offset;
  s.angle_deg = angle;
  return s;
}

// D8-REVIT-ARCH-0091: "Drive curtain grid layout from type settings: none, fixed distance, fixed number or maximum spacing, with beginning, centre or end
// justification, an offset and an angle."
// Wall length 12 (height 3): none -> no interior line, one panel of 12. Fixed number 4 -> four panels of 3, lines at 3, 6, 9 (the row's own sketch); number 1 ->
// no line; 0, 2.5 and a million+ are refused. Maximum spacing 5 -> ceil(12/5) = 3 equal panels of 4 (lines 4, 8); 4 -> exactly 3 panels (a panel may equal
// the limit); 3.99 -> ceil(3.0075) = 4 panels (3, 6, 9); 12 -> one panel. Fixed distance 3 on 12 -> 3, 6, 9 (the line at 12 is the edge, left out), panels 3,3,3,3.
// Length 10, distance 3: beginning 3,6,9 (panels 3,3,3,1); end 1,4,7 (panels 1,3,3,3); centre (reference 5) 2,5,8 (panels 2,3,3,2). Length 11, distance 4:
// beginning 4,8; end (reference 11) 3,7; centre (reference 5.5) 1.5,5.5,9.5; offset 1: beginning 1,5,9; end (reference 10) 2,6,10; centre (reference 6.5) 2.5,6.5,10.5;
// offset 5 beginning = the same pattern as offset 1 (1,5,9), a negative offset -3 as well (reference -3: 1,5,9). The angle leans the top: height 3 at 45 degrees ->
// top = base + 3; at -30 degrees top = base - 3 tan 30 = base - 1.7320508; 0 -> top = base; 90, -90 and 100 degrees are refused. Justification and offset
// do not change a fixed-number or maximum-spacing grid.
D8_EXTRA_TEST(Sq15CurtainGridFollowsTheTypeSettings) {
  const GridResult none = CurtainGridLines(12, 3, G(GridRule::None, 5));
  d8test::Check(none.ok && none.lines.empty() && Panels(none, {12.0}), "curtain grid: none leaves one panel");
  const GridResult n4 = CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4));
  d8test::Check(Bases(n4, {3, 6, 9}) && Panels(n4, {3, 3, 3, 3}), "curtain grid: fixed number 4 on 12 m gives four panels of 3 m");
  d8test::Check(CurtainGridLines(12, 3, G(GridRule::FixedNumber, 1)).lines.empty() && !CurtainGridLines(12, 3, G(GridRule::FixedNumber, 0)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedNumber, 2.5)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedNumber, 2e6)).ok, "curtain grid: fixed number 1 has no line, 0, 2.5 and 2 million are refused");
  const GridResult m5 = CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 5));
  d8test::Check(Bases(m5, {4, 8}) && Panels(m5, {4, 4, 4}), "curtain grid: maximum spacing 5 gives three panels of 4");
  d8test::Check(Bases(CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 4)), {4, 8}) && Bases(CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 3.99)), {3, 6, 9}) && CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 12)).lines.empty() && CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 50)).lines.empty() && !CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 0)).ok && !CurtainGridLines(12, 3, G(GridRule::MaxSpacing, -2)).ok, "curtain grid: a panel may equal the maximum, one step over it adds a panel");
  const GridResult d12 = CurtainGridLines(12, 3, G(GridRule::FixedDistance, 3));
  d8test::Check(Bases(d12, {3, 6, 9}) && Panels(d12, {3, 3, 3, 3}), "curtain grid: fixed distance 3 on 12 m leaves out the edge");
  const GridResult b10 = CurtainGridLines(10, 3, G(GridRule::FixedDistance, 3, GridJustify::Beginning));
  const GridResult e10 = CurtainGridLines(10, 3, G(GridRule::FixedDistance, 3, GridJustify::End));
  const GridResult c10 = CurtainGridLines(10, 3, G(GridRule::FixedDistance, 3, GridJustify::Center));
  d8test::Check(Bases(b10, {3, 6, 9}) && Panels(b10, {3, 3, 3, 1}) && Bases(e10, {1, 4, 7}) && Panels(e10, {1, 3, 3, 3}) && Bases(c10, {2, 5, 8}) && Panels(c10, {2, 3, 3, 2}), "curtain grid: beginning, end and centre justification of a 10 m wall");
  const auto F = [](GridJustify j, double off) { return CurtainGridLines(11, 3, G(GridRule::FixedDistance, 4, j, off)); };
  d8test::Check(Bases(F(GridJustify::Beginning, 0), {4, 8}) && Bases(F(GridJustify::End, 0), {3, 7}) && Bases(F(GridJustify::Center, 0), {1.5, 5.5, 9.5}), "curtain grid: justification without offset on an 11 m wall");
  d8test::Check(Bases(F(GridJustify::Beginning, 1), {1, 5, 9}) && Bases(F(GridJustify::End, 1), {2, 6, 10}) && Bases(F(GridJustify::Center, 1), {2.5, 6.5, 10.5}), "curtain grid: offset 1 moves each pattern from its own reference");
  d8test::Check(Bases(F(GridJustify::Beginning, 5), {1, 5, 9}) && Bases(F(GridJustify::Beginning, -3), {1, 5, 9}) && Bases(F(GridJustify::Beginning, 4), {4, 8}), "curtain grid: the pattern repeats beyond the wall in both directions");
  const GridResult a45 = CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, 45));
  const GridResult a30 = CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, -30));
  d8test::Check(a45.ok && Near(a45.lines[0].top, 6.0, 1e-12) && Near(a45.lines[2].top, 12.0, 1e-12) && Near(a30.lines[1].top, 6.0 - 1.7320508075688772, 1e-12) && Near(n4.lines[1].top, n4.lines[1].base), "curtain grid: the angle leans the top by height x tan(angle)");
  d8test::Check(!CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, 90)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, -90)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, 100)).ok && CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::Beginning, 0, 89.9)).ok, "curtain grid: angles at or beyond 90 degrees are refused");
  d8test::Check(Bases(CurtainGridLines(12, 3, G(GridRule::FixedNumber, 4, GridJustify::End, 2.5)), {3, 6, 9}) && Bases(CurtainGridLines(12, 3, G(GridRule::MaxSpacing, 5, GridJustify::Center, 1)), {4, 8}), "curtain grid: justification and offset do not touch number and spacing grids");
  d8test::Check(!CurtainGridLines(0, 3, G(GridRule::FixedDistance, 3)).ok && !CurtainGridLines(-5, 3, G(GridRule::FixedDistance, 3)).ok && !CurtainGridLines(12, -1, G(GridRule::FixedDistance, 3)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedDistance, 0)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedDistance, -3)).ok && !CurtainGridLines(12, 3, G(GridRule::FixedDistance, 1e-9)).ok, "curtain grid: a non-positive length or distance, a negative height are refused");
  d8test::Check(CurtainGridLines(12, 0, G(GridRule::FixedNumber, 2, GridJustify::Beginning, 0, 45)).lines[0].top == 6.0, "curtain grid: a zero height is allowed and does not lean");
  const GridResult small = CurtainGridLines(2.0, 3, G(GridRule::FixedDistance, 0.5));
  const GridResult sc = CurtainGridLines(0.5, 3, G(GridRule::FixedNumber, 2));
  d8test::Check(Bases(small, {0.5, 1.0, 1.5}) && Panels(small, {0.5, 0.5, 0.5, 0.5}) && Bases(CurtainGridLines(2.0, 3, G(GridRule::FixedDistance, 0.5, GridJustify::Center, 0.25)), {0.25, 0.75, 1.25, 1.75}) && sc.ok && Bases(sc, {0.25}) && CurtainGridLines(1.0, 3, G(GridRule::FixedNumber, 2)).ok, "curtain grid: distances and lengths below 1 work");
  d8test::Check(Bases(CurtainGridLines(12.000000006, 3, G(GridRule::MaxSpacing, 4)), {4.000000002, 8.000000004}, 1e-12) && Bases(CurtainGridLines(12.0001, 3, G(GridRule::MaxSpacing, 4)), {3.000025, 6.00005, 9.000075}, 1e-12), "curtain grid: a quotient within 1e-9 of a whole number is that number, one beyond it adds a panel");
}

// D8-REVIT-CENSUS-0152: "Beam System: Layout Rule, i.e. spacing rule of beams (fixed distance, fixed number, maximum spacing, clear spacing)."
// Span 12. Fixed distance 3 -> centres 3, 6, 9 (12 is the boundary, no beam), pitch 3; 5 -> 5, 10. Fixed number 3 -> steps of 12/4 = 3 -> 3, 6, 9; 1 -> 6; 5 -> 2, 4, 6, 8, 10.
// Maximum spacing 3 -> n+1 = 4 divisions -> 3, 6, 9; 2.9 -> 5 divisions (12/4 = 3 > 2.9) -> 2.4, 4.8, 7.2, 9.6 (pitch 2.4); 12 and 20 -> no beam. Clear spacing g = 0.5,
// width w = 0.3 -> pitch 0.8, first centre 0.65, centres 0.65 + 0.8 k while the face (centre + 0.15) stays within 12 -> k = 0..14, 15 beams, last centre 11.85. Span 4, g = 1,
// w = 0.5 -> centres 1.25, 2.75 (a third would end at 4.5), faces 1 apart: (2.75 - 0.25) - (1.25 + 0.25). g = 0, w = 1, span 3 -> centres 0.5, 1.5, 2.5 (touching). g = 1, w = 1: span 4 -> 1.5, 3.5 (the last face lies on the boundary, allowed), span 3.9 -> only 1.5 (the second face would reach 4.0).
// Refused: span <= 0; fixed number 0 or 2.5; distance 0 or -1; clear spacing with a negative gap or a zero width.
D8_EXTRA_TEST(Sq15BeamSystemLayoutRules) {
  const BeamLayout d3 = BeamSystemLayout(12, BeamRule::FixedDistance, 3, 0.3);
  d8test::Check(Centres(d3, {3, 6, 9}) && Near(d3.pitch, 3.0) && Centres(BeamSystemLayout(12, BeamRule::FixedDistance, 5, 0.3), {5, 10}) && Centres(BeamSystemLayout(12, BeamRule::FixedDistance, 20, 0.3), {}), "beam system: fixed distance leaves out the boundary");
  d8test::Check(Centres(BeamSystemLayout(12, BeamRule::FixedNumber, 3, 0.3), {3, 6, 9}) && Centres(BeamSystemLayout(12, BeamRule::FixedNumber, 1, 0.3), {6}) && Centres(BeamSystemLayout(12, BeamRule::FixedNumber, 5, 0.3), {2, 4, 6, 8, 10}) && Near(BeamSystemLayout(12, BeamRule::FixedNumber, 5, 0.3).pitch, 2.0), "beam system: fixed number n gives n beams at span/(n+1) steps");
  const BeamLayout m29 = BeamSystemLayout(12, BeamRule::MaxSpacing, 2.9, 0.3);
  d8test::Check(Centres(BeamSystemLayout(12, BeamRule::MaxSpacing, 3, 0.3), {3, 6, 9}) && Centres(m29, {2.4, 4.8, 7.2, 9.6}) && Near(m29.pitch, 2.4) && Centres(BeamSystemLayout(12, BeamRule::MaxSpacing, 12, 0.3), {}) && Centres(BeamSystemLayout(12, BeamRule::MaxSpacing, 20, 0.3), {}) && Centres(BeamSystemLayout(12, BeamRule::MaxSpacing, 11.9, 0.3), {6}), "beam system: maximum spacing takes the fewest beams that respect it");
  const BeamLayout c = BeamSystemLayout(12, BeamRule::ClearSpacing, 0.5, 0.3);
  d8test::Check(c.ok && c.centres.size() == 15 && Near(c.centres.front(), 0.65) && Near(c.centres.back(), 11.85, 1e-9) && Near(c.pitch, 0.8), "beam system: clear spacing 0.5 of 0.3 m beams fills a 12 m span with 15 beams");
  const BeamLayout c2 = BeamSystemLayout(4, BeamRule::ClearSpacing, 1.0, 0.5);
  d8test::Check(Centres(c2, {1.25, 2.75}) && Near((c2.centres[1] - 0.25) - (c2.centres[0] + 0.25), 1.0) && Centres(BeamSystemLayout(3, BeamRule::ClearSpacing, 0.0, 1.0), {0.5, 1.5, 2.5}) && Centres(BeamSystemLayout(0.5, BeamRule::ClearSpacing, 1.0, 0.5), {}) && Centres(BeamSystemLayout(3.9, BeamRule::ClearSpacing, 1.0, 1.0), {1.5}) && Centres(BeamSystemLayout(4.0, BeamRule::ClearSpacing, 1.0, 1.0), {1.5, 3.5}), "beam system: clear spacing leaves the gap between faces, a beam never leaves the span");
  d8test::Check(!BeamSystemLayout(0, BeamRule::FixedDistance, 3, 0.3).ok && !BeamSystemLayout(-4, BeamRule::FixedNumber, 3, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedNumber, 0, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedNumber, 2.5, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedDistance, 0, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedDistance, -1, 0.3).ok && !BeamSystemLayout(12, BeamRule::MaxSpacing, 0, 0.3).ok, "beam system: a non-positive span, distance or spacing and a bad number are refused");
  d8test::Check(!BeamSystemLayout(12, BeamRule::ClearSpacing, -0.1, 0.3).ok && !BeamSystemLayout(12, BeamRule::ClearSpacing, 0.5, 0.0).ok && BeamSystemLayout(12, BeamRule::ClearSpacing, 0.0, 0.3).ok, "beam system: a negative clear gap and a zero width are refused, a zero gap is allowed");
  d8test::Check(Centres(BeamSystemLayout(12, BeamRule::FixedDistance, 3, 0.3), {3, 6, 9}) && Centres(BeamSystemLayout(12, BeamRule::FixedDistance, 3, 7.0), {3, 6, 9}), "beam system: the beam width matters only to the clear-spacing rule");
  d8test::Check(BeamSystemLayout(12, BeamRule::FixedNumber, 1, 0.3).pitch == 0.0 && BeamSystemLayout(12, BeamRule::MaxSpacing, 20, 0.3).pitch == 0.0 && BeamSystemLayout(12, BeamRule::FixedDistance, 7, 0.3).pitch == 0.0 && Near(BeamSystemLayout(12, BeamRule::FixedNumber, 2, 0.3).pitch, 4.0), "beam system: the pitch is 0 for fewer than two beams");
  d8test::Check(Centres(BeamSystemLayout(12.000000006, BeamRule::MaxSpacing, 3, 0.3), {3.0000000015, 6.000000003, 9.0000000045}, 1e-12) && Centres(BeamSystemLayout(12.0001, BeamRule::MaxSpacing, 3, 0.3), {2.400020, 4.800040, 7.200060, 9.600080}, 1e-9), "beam system: a quotient within 1e-9 of a whole number is that number, one beyond it adds a beam");
  d8test::Check(!BeamSystemLayout(12, BeamRule::MaxSpacing, -1, 0.3).ok && !BeamSystemLayout(12, BeamRule::MaxSpacing, 1e-9, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedDistance, 1e-9, 0.3).ok && !BeamSystemLayout(12, BeamRule::ClearSpacing, 0.0, 1e-9).ok && BeamSystemLayout(12, BeamRule::MaxSpacing, 1.5, 0.3).centres.size() == 7 && !BeamSystemLayout(12, BeamRule::MaxSpacing, 8e-6, 0.3).ok && !BeamSystemLayout(12, BeamRule::FixedDistance, 8e-6, 0.3).ok && !BeamSystemLayout(12, BeamRule::ClearSpacing, 0.0, 8e-6).ok, "beam system: spacings that would need more than a million beams are refused");
}

// Fixtures of the two mass-floor rows. Tier A: rectangle 20 x 10 (area 200, perimeter 60) from z 0 to 9. Tier B: an L of the 10 x 10 square without its upper right 5 x 5
// corner, (0,0) (10,0) (10,5) (5,5) (5,10) (0,10): area 100 - 25 = 75, perimeter 40 (the L has the perimeter of its bounding square), from z 9 to 21.
std::vector<MassTier> TwoTiers() {
  MassTier a, b;
  a.outline = {{0, 0}, {20, 0}, {20, 10}, {0, 10}};
  a.z0 = 0;
  a.z1 = 9;
  b.outline = {{0, 0}, {10, 0}, {10, 5}, {5, 5}, {5, 10}, {0, 10}};
  b.z0 = 9;
  b.z1 = 21;
  return {a, b};
}

// D8-REVIT-MASS-0004: "Create mass floors at each level through a mass to compute gross floor area and schedules."
// Levels 0, 3, 6, 9, 12, 18, 21, 24 against the two tiers: a mass floor exists at a level when a tier covers its elevation (bottom inclusive, top exclusive): levels 0, 3, 6 cut tier A
// (200 each), 9, 12, 18 cut tier B (75 each; 9 is the bottom of B and the top of A, A excludes its top), 21 (the top of B) and 24 have no floor. Gross floor area = 3 x 200 + 3 x 75 = 825.
// A level below the mass (-3) has no floor either. A gap between tiers (A to z 6, a second tier from 12): the level at 9 has no floor although the mass is above and below.
D8_EXTRA_TEST(Sq15MassFloorsAtEachLevelGrossArea) {
  const std::vector<MassLevel> lv = {{"L0", 0}, {"L1", 3}, {"L2", 6}, {"L3", 9}, {"L4", 12}, {"L5", 18}, {"L6", 21}, {"L7", 24}};
  const MassSchedule s = ScheduleMassByLevel(TwoTiers(), lv);
  d8test::Check(s.ok && s.rows.size() == 8 && s.rows[0].has_floor && s.rows[1].has_floor && s.rows[2].has_floor && s.rows[3].has_floor && s.rows[4].has_floor && s.rows[5].has_floor && !s.rows[6].has_floor && !s.rows[7].has_floor, "mass floors: a floor at every level a tier covers, none at the top level or above");
  d8test::Check(Near(s.rows[0].floor_area, 200) && Near(s.rows[2].floor_area, 200) && Near(s.rows[3].floor_area, 75) && Near(s.rows[5].floor_area, 75) && s.rows[6].floor_area == 0.0 && s.rows[7].floor_area == 0.0 && Near(s.gross_floor_area, 825), "mass floors: floor areas 200 and 75, gross floor area 825");
  d8test::Check(s.rows[0].name == "L0" && s.rows[5].name == "L5" && Near(s.rows[4].elevation, 12), "mass floors: rows keep the level names and elevations");
  d8test::Check(Near(s.rows[0].perimeter, 60) && Near(s.rows[3].perimeter, 40) && s.rows[6].perimeter == 0.0 && Near(s.rows[0].volume, 600) && Near(s.rows[4].volume, 450) && Near(s.total_volume, 2700), "mass floors: the perimeter of each floor and the volume of each band come with it (60 and 40, 600 and 450, total 2700)");
  MassTier off;
  off.outline = {{5, 5}, {25, 5}, {25, 15}, {5, 15}};
  off.z0 = 0;
  off.z1 = 9;
  MassTier over2 = off;
  over2.z0 = 8;
  over2.z1 = 12;
  const MassSchedule mv = ScheduleMassByLevel({off}, {{"a", 0}});
  d8test::Check(mv.ok && Near(mv.rows[0].floor_area, 200) && Near(mv.rows[0].perimeter, 60) && Near(mv.rows[0].volume, 1800) && !ScheduleMassByLevel({off, over2}, {{"a", 0}}).ok && ScheduleMassByLevel({over2, off}, {{"a", 0}}).error == "tiers overlap in elevation", "mass floors: an outline away from the origin has the same area, tiers that overlap in elevation are refused");
  const MassSchedule two = ScheduleMassByLevel(TwoTiers(), {{"a", 0}, {"b", 6}});
  d8test::Check(two.ok && two.rows[0].has_floor && two.rows[1].has_floor && Near(two.rows[0].floor_area, 200) && Near(two.rows[1].floor_area, 200) && Near(two.rows[0].volume, 1200) && Near(two.rows[1].volume, 1500) && Near(two.gross_floor_area, 400), "mass floors: two levels, the first band ends at the second level, the last at the top of the mass");
  MassTier tri;
  tri.outline = {{0, 0}, {4, 0}, {0, 3}};
  tri.z0 = 0;
  tri.z1 = 5;
  const MassSchedule ts = ScheduleMassByLevel({tri}, {{"g", 0}, {"u", 5}});
  d8test::Check(ts.ok && ts.rows[0].has_floor && Near(ts.rows[0].floor_area, 6.0) && !ts.rows[1].has_floor && Near(ts.gross_floor_area, 6.0), "mass floors: a triangular tier (3-4-5 right triangle) gives a floor of area 6");
  std::vector<MassLevel> low = {{"B", -3}, {"G", 0}};
  const MassSchedule lo = ScheduleMassByLevel(TwoTiers(), low);
  d8test::Check(lo.ok && !lo.rows[0].has_floor && lo.rows[0].floor_area == 0.0 && lo.rows[1].has_floor && Near(lo.gross_floor_area, 200), "mass floors: a level below the mass has no floor, a level at the bottom has one");
  MassTier a, c;
  a.outline = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
  a.z0 = 0;
  a.z1 = 6;
  c = a;
  c.z0 = 12;
  c.z1 = 15;
  const MassSchedule g = ScheduleMassByLevel({a, c}, {{"a", 0}, {"b", 9}, {"c", 12}});
  d8test::Check(g.ok && g.rows[0].has_floor && !g.rows[1].has_floor && g.rows[2].has_floor && Near(g.gross_floor_area, 32), "mass floors: a level in a gap between tiers has no floor");
  const MassSchedule none = ScheduleMassByLevel({}, {{"a", 0}});
  d8test::Check(none.ok && !none.rows[0].has_floor && none.gross_floor_area == 0.0, "mass floors: no tiers, no floors");
  d8test::Check(!ScheduleMassByLevel(TwoTiers(), {}).ok && !ScheduleMassByLevel(TwoTiers(), {{"a", 3}, {"b", 3}}).ok && !ScheduleMassByLevel(TwoTiers(), {{"a", 3}, {"b", 1}}).ok && ScheduleMassByLevel(TwoTiers(), {{"a", 1}, {"b", 3}}).ok && ScheduleMassByLevel(TwoTiers(), {}).error == "at least one level is needed" && ScheduleMassByLevel(TwoTiers(), {{"a", 3}, {"b", 3}}).error == "levels must ascend strictly", "mass floors: no levels, equal and descending levels are refused");
}

// D8-REVIT-MASS-0005: "Schedule mass floor area, perimeter and volume per level for programme tracking."
// Same two tiers and levels. Perimeters 60 (levels 0, 3, 6), 40 (levels 9, 12, 18), 0 above. Band volumes (from a level to the next one; the last level to the top of the mass): L0, L1, L2 =
// 200 x 3 = 600; L3 [9, 12) = 75 x 3 = 225; L4 [12, 18) = 75 x 6 = 450; L5 [18, 21) = 225; L6 [21, 24) = 0 and L7 = 0. Total 1800 + 900 = 2700 = 200 x 9 + 75 x 12.
// A band that straddles two tiers is split at the tier boundary: levels 0 and 6 over A (z 0..9) and B: L0 [0, 6) = 1200, L1 [6, 21) = 200 x 3 + 75 x 12 = 1500 = last band to the top 21.
// A level above the mass has band 0. Levels below the mass: a level at -3 with next level 0 has band 0, the band of a level at 0 is unchanged. Refused: no levels, equal or descending
// levels, a tier with two points or z1 <= z0, overlapping tiers (A to z 9 and a second from z 8), while tiers that touch (z 9 and 9) are fine.
D8_EXTRA_TEST(Sq15MassScheduleAreaPerimeterVolumePerLevel) {
  const std::vector<MassLevel> lv = {{"L0", 0}, {"L1", 3}, {"L2", 6}, {"L3", 9}, {"L4", 12}, {"L5", 18}, {"L6", 21}, {"L7", 24}};
  const MassSchedule s = ScheduleMassByLevel(TwoTiers(), lv);
  d8test::Check(s.ok && Near(s.rows[0].perimeter, 60) && Near(s.rows[2].perimeter, 60) && Near(s.rows[3].perimeter, 40) && Near(s.rows[5].perimeter, 40) && s.rows[6].perimeter == 0.0 && s.rows[7].perimeter == 0.0, "mass schedule: perimeters 60 and 40 (the L has the perimeter of its square)");
  d8test::Check(Near(s.rows[0].volume, 600) && Near(s.rows[1].volume, 600) && Near(s.rows[2].volume, 600) && Near(s.rows[3].volume, 225) && Near(s.rows[4].volume, 450) && Near(s.rows[5].volume, 225) && s.rows[6].volume == 0.0 && s.rows[7].volume == 0.0, "mass schedule: band volumes per level");
  d8test::Check(Near(s.total_volume, 2700) && Near(s.total_volume, 200.0 * 9 + 75.0 * 12) && Near(s.gross_floor_area, 825), "mass schedule: the bands add up to the volume of the mass, the floors to the gross area");
  d8test::Check(s.rows[0].name == "L0" && s.rows[3].name == "L3" && s.rows[7].name == "L7" && Near(s.rows[0].elevation, 0) && Near(s.rows[5].elevation, 18) && Near(s.rows[7].elevation, 24) && s.rows[2].has_floor && s.rows[3].has_floor && !s.rows[6].has_floor, "mass schedule: every row carries its level name, elevation and whether a floor exists");
  MassTier tri;
  tri.outline = {{0, 0}, {4, 0}, {0, 3}};
  tri.z0 = 0;
  tri.z1 = 5;
  const MassSchedule ts = ScheduleMassByLevel({tri}, {{"g", 0}, {"u", 5}});
  d8test::Check(ts.ok && Near(ts.rows[0].floor_area, 6.0) && Near(ts.rows[0].perimeter, 12.0) && Near(ts.rows[0].volume, 30.0) && !ts.rows[1].has_floor && Near(ts.total_volume, 30.0), "mass schedule: a triangular tier (3-4-5 right triangle) has area 6, perimeter 12, volume 30");
  const MassSchedule st = ScheduleMassByLevel(TwoTiers(), {{"a", 0}, {"b", 6}});
  d8test::Check(st.ok && Near(st.rows[0].volume, 1200) && Near(st.rows[1].volume, 1500) && Near(st.rows[1].floor_area, 200) && Near(st.total_volume, 2700), "mass schedule: a band that crosses a tier boundary is split there, the last level runs to the top of the mass");
  const MassSchedule lo = ScheduleMassByLevel(TwoTiers(), {{"b", -3}, {"g", 0}});
  d8test::Check(lo.ok && lo.rows[0].volume == 0.0 && Near(lo.rows[1].volume, 1800 + 900) && Near(lo.total_volume, 2700), "mass schedule: a level below the mass has an empty band");
  d8test::Check(!ScheduleMassByLevel(TwoTiers(), {}).ok && !ScheduleMassByLevel(TwoTiers(), {{"a", 3}, {"b", 3}}).ok && !ScheduleMassByLevel(TwoTiers(), {{"a", 3}, {"b", 1}}).ok, "mass schedule: no levels, equal or descending levels are refused");
  MassTier thin = TwoTiers()[0];
  thin.outline.pop_back();
  thin.outline.pop_back();
  MassTier flat = TwoTiers()[0];
  flat.z1 = flat.z0;
  MassTier over = TwoTiers()[0];
  over.z0 = 8;
  over.z1 = 12;
  d8test::Check(ScheduleMassByLevel({thin}, {{"a", 0}}).error == "a tier needs three or more outline points and z1 above z0" && ScheduleMassByLevel({flat}, {{"a", 0}}).error == "a tier needs three or more outline points and z1 above z0" && ScheduleMassByLevel({TwoTiers()[0], over}, {{"a", 0}}).error == "tiers overlap in elevation", "mass schedule: a refusal says why");
  d8test::Check(!ScheduleMassByLevel({thin}, {{"a", 0}}).ok && !ScheduleMassByLevel({flat}, {{"a", 0}}).ok && !ScheduleMassByLevel({TwoTiers()[0], over}, {{"a", 0}}).ok && ScheduleMassByLevel(TwoTiers(), {{"a", 0}}).ok, "mass schedule: a two-point tier, a flat tier and tiers overlapping in elevation are refused, touching tiers are fine");
  MassTier cw = TwoTiers()[0];
  cw.outline = {{0, 10}, {20, 10}, {20, 0}, {0, 0}};
  const MassSchedule rev = ScheduleMassByLevel({cw}, {{"a", 0}});
  d8test::Check(rev.ok && Near(rev.rows[0].floor_area, 200) && Near(rev.rows[0].perimeter, 60) && Near(rev.rows[0].volume, 1800), "mass schedule: the winding direction of the outline does not matter");
}

}  // namespace
