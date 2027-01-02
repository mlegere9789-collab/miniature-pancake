// SQ22 r4 repair tests for the area model of include/dino8/kernel/bim8_model.h (rows D8-REVIT-ARCH-0085 area plans, D8-REVIT-ARCH-0070 area tags).
// Expected values are plane geometry by hand (shoelace formula, rectangle sides) in the comment above each test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-REVIT-ARCH-0085. Areas whose outlines do not touch the origin (every edge then contributes to the shoelace sum): the rectangle (2,3) (6,3) (6,8) (2,8) is 4 x 5 = 20; the
// triangle (1,1) (5,2) (3,6): 1/2 |1 (2 - 6) + 5 (6 - 1) + 3 (1 - 2)| = 1/2 |-4 + 25 - 3| = 9; the same triangle written clockwise is also 9; the L-shape (10,10) (14,10) (14,12)
// (12,12) (12,14) (10,14) is a 4 x 2 strip (8) plus a 2 x 2 block (4) = 12. Plans: creating one gives true once and false the second time; no plan for an unknown scheme or for an
// empty level; the second plan of another scheme on the same level is separate. A plan accepts an area of 0.5 (the triangle (0,0) (1,0) (0,1)) and an edit to an area of 0.5; a
// degenerate outline of area 0 is refused. The built-in Gross Building scheme is locked (cannot be renamed or removed) and Rentable is not (it can be renamed to Net and removed).
D8_EXTRA_TEST(Sq22R4BimAreaPlansOffOriginOutlinesSmallAreasAndSchemeLocks) {
  AreaModel m;
  d8test::Check(m.HasScheme("Gross Building") && m.HasScheme("Rentable") && m.SchemeCount() == 2 && m.Locked("Gross Building") && !m.Locked("Rentable"), "area schemes: Gross Building is locked, Rentable is not");
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Nope", "L1") && !m.AddAreaPlan("Rentable", "") && m.AddAreaPlan("Rentable", "L1") && m.PlanCount() == 2,
                "area plans: created once; an unknown scheme and an empty level are refused; the same level in the other scheme is its own plan");
  d8test::Check(m.AddArea("Gross Building", "L1", {"R", {{2, 3}, {6, 3}, {6, 8}, {2, 8}}}) && Near(m.LevelTotal("Gross Building", "L1"), 20.0), "an off-origin rectangle 4 x 5 is 20");
  d8test::Check(m.AddArea("Gross Building", "L1", {"T", {{1, 1}, {5, 2}, {3, 6}}}) && Near(m.LevelTotal("Gross Building", "L1"), 29.0), "an off-origin triangle is 9 (total 29)");
  d8test::Check(m.AddArea("Gross Building", "L1", {"Tcw", {{1, 1}, {3, 6}, {5, 2}}}) && Near(m.LevelTotal("Gross Building", "L1"), 38.0), "the same triangle clockwise is 9 again (total 38)");
  d8test::Check(m.AddArea("Rentable", "L1", {"L", {{10, 10}, {14, 10}, {14, 12}, {12, 12}, {12, 14}, {10, 14}}}) && Near(m.LevelTotal("Rentable", "L1"), 12.0) && Near(m.LevelTotal("Gross Building", "L1"), 38.0),
                "an off-origin L-shape is 12 and does not enter the other scheme's plan");
  d8test::Check(m.AddArea("Rentable", "L1", {"Small", {{0, 0}, {1, 0}, {0, 1}}}) && Near(m.LevelTotal("Rentable", "L1"), 12.5) && m.AreaCount("Rentable", "L1") == 2, "an area of 0.5 is accepted");
  d8test::Check(m.EditBoundary("Rentable", "L1", 1, {{5, 5}, {6, 5}, {5, 6}}) && Near(m.LevelTotal("Rentable", "L1"), 12.5) && !m.EditBoundary("Rentable", "L1", 1, {{5, 5}, {6, 6}, {7, 7}}) && Near(m.LevelTotal("Rentable", "L1"), 12.5),
                "an edit to another area of 0.5 is accepted, an edit to a degenerate outline is refused");
  d8test::Check(!m.RenameScheme("Gross Building", "Gross2") && !m.RemoveScheme("Gross Building") && m.HasScheme("Gross Building") && m.HasPlan("Gross Building", "L1"), "the built-in scheme cannot be renamed or removed");
  d8test::Check(m.RenameScheme("Rentable", "Net") && m.HasPlan("Net", "L1") && !m.HasPlan("Rentable", "L1") && Near(m.LevelTotal("Net", "L1"), 12.5) && m.RemoveScheme("Net") && !m.HasPlan("Net", "L1") && m.SchemeCount() == 1,
                "an unlocked scheme can be renamed (its plans follow) and removed (its plans go)");
}

// D8-REVIT-ARCH-0070. Tag text of off-origin areas: the rectangle (2,3) (6,3) (6,8) (2,8) named "Room" reads "Room" + newline + "20.00 m2"; the triangle (1,1) (5,2) (3,6) named "Tri" reads 9.00 m2;
// in ft2 the 20 is 20 / 0.09290304 = 215.278 (215.28 at 2 places; 0.09290304 m2 per ft2 is exact: 0.3048 squared). A small area of 0.5 (the triangle (0,0) (1,0) (0,1)) tags as 0.50 m2 and
// an edit to it is accepted; area plans: created once, the second creation and an unknown scheme are refused; an index past the end and an unknown plan give an empty tag.
D8_EXTRA_TEST(Sq22R4BimAreaTagOffOriginOutlinesAndSmallAreas) {
  AreaModel m;
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Nope", "L1") && !m.AddAreaPlan("Gross Building", ""), "area tag: plans are created once");
  d8test::Check(m.AddArea("Gross Building", "L1", {"Room", {{2, 3}, {6, 3}, {6, 8}, {2, 8}}}) && m.AddArea("Gross Building", "L1", {"Tri", {{1, 1}, {5, 2}, {3, 6}}}), "area tag: two off-origin areas are drawn");
  UnitSettings u;
  Format f;
  f.unit = "m2";
  f.decimals = 2;
  u.Set(Quantity::Area, f);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Room\n20.00 m2" && m.Tag("Gross Building", "L1", 1, u) == "Tri\n9.00 m2", "area tag: off-origin tags read 20.00 m2 and 9.00 m2");
  Format ft;
  ft.unit = "ft2";
  ft.decimals = 2;
  u.Set(Quantity::Area, ft);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Room\n215.28 ft2", "area tag: 20 m2 in square feet is 215.28");
  u.Set(Quantity::Area, f);
  d8test::Check(m.EditBoundary("Gross Building", "L1", 1, {{0, 0}, {1, 0}, {0, 1}}) && m.Tag("Gross Building", "L1", 1, u) == "Tri\n0.50 m2", "area tag: an edit to an area of 0.5 is accepted and the tag reads 0.50 m2");
  d8test::Check(m.Tag("Gross Building", "L1", 2, u).empty() && m.Tag("Nope", "L1", 0, u).empty() && m.Tag("Gross Building", "L9", 0, u).empty(), "area tag: past the end, an unknown scheme and an unknown level give no tag");
}
