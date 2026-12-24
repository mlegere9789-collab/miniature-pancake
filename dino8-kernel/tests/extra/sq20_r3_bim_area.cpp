// SQ20 r3 test repair (rows D8-REVIT-ARCH-0085 area plans per scheme and level, D8-REVIT-ARCH-0070 area tag).
//
// The existing tests draw only rectangles with a corner at the origin; the shoelace terms of the closing edge of such a rectangle are 0, so a polygon-area loop that skips the
// closing edge, starts at the second vertex or wraps to the wrong neighbour gives the same number. Oracle for the areas written here: elementary geometry (a right triangle is
// half of its legs' product, an L-shape is the sum of two rectangles) on outlines that are far from the origin, clockwise as well as counter-clockwise.
//   triangle (2,1) (6,1) (2,4): legs 4 and 3, area 6;     the same shifted by (100, 200): 6;     in the opposite order: 6
//   L-shape (1,1) (5,1) (5,3) (3,3) (3,5) (1,5): a 4 x 2 rectangle plus a 2 x 2 square: 12
//   triangle (3,2) (4,2) (3,3): half of 1 x 1 = 0.5
//   rectangle (3,2) (8,2) (8,6) (3,6): 5 x 4 = 20
// Area plans: the built-in Gross Building scheme is locked (cannot be renamed or removed), Rentable is not; the plans of a renamed scheme follow it with their areas, a removed
// scheme takes its plans with it, and a plan cannot be made for a missing scheme or an empty level name.
#include <string>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;
bool Close(double a, double b, double tol = 1e-12) { return a - b <= tol && b - a <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq20R3AreaPlansHoldAreasOfOffsetAndReversedOutlines) {
  const std::vector<Pt> tri = {{2, 1}, {6, 1}, {2, 4}};
  const std::vector<Pt> tri_far = {{102, 201}, {106, 201}, {102, 204}};
  const std::vector<Pt> tri_rev = {{2, 4}, {6, 1}, {2, 1}};
  const std::vector<Pt> el = {{1, 1}, {5, 1}, {5, 3}, {3, 3}, {3, 5}, {1, 5}};
  const std::vector<Pt> el_rev = {{1, 5}, {3, 5}, {3, 3}, {5, 3}, {5, 1}, {1, 1}};
  d8test::Check(Close(PolygonAreaAbs(tri), 6.0) && Close(PolygonAreaAbs(tri_far), 6.0) && Close(PolygonAreaAbs(tri_rev), 6.0), "polygon area: the 4 x 3 right triangle is 6 near the origin, far from it and reversed");
  d8test::Check(Close(PolygonAreaAbs(el), 12.0) && Close(PolygonAreaAbs(el_rev), 12.0), "polygon area: the L-shape is 12, in either direction");
  AreaModel m;
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && m.AddAreaPlan("Rentable", "L1"), "area plans: a plan for each built-in scheme on level L1");
  d8test::Check(m.AddArea("Gross Building", "L1", {"T", tri}) && m.AddArea("Gross Building", "L1", {"E", el}) && m.AddArea("Gross Building", "L1", {"F", tri_far}) && m.AddArea("Rentable", "L1", {"R", tri_rev}),
                "area plans: four areas are drawn (the outlines are accepted)");
  d8test::Check(m.AreaCount("Gross Building", "L1") == 3 && Close(m.LevelTotal("Gross Building", "L1"), 6.0 + 12.0 + 6.0) && Close(m.LevelTotal("Rentable", "L1"), 6.0), "area plans: the Gross L1 total is 6 + 12 + 6 = 24 and the Rentable L1 total 6");
  const auto sched = m.Schedule("Gross Building");
  d8test::Check(sched.size() == 2 && sched[0].first == "L1" && Close(sched[0].second, 24.0) && sched[1].first == "Total" && Close(sched[1].second, 24.0), "area plans: the Gross Building schedule is L1 24 and Total 24");
  d8test::Check(m.AddArea("Gross Building", "L1", {"Tiny", {{3, 2}, {4, 2}, {3, 3}}}) && Close(m.LevelTotal("Gross Building", "L1"), 24.5), "area plans: an outline of area 0.5 (a unit right triangle) is accepted and adds 0.5");
  d8test::Check(!m.AddArea("Gross Building", "L1", {"Line", {{0, 0}, {1, 1}, {2, 2}}}) && !m.AddArea("Gross Building", "L1", {"Two", {{0, 0}, {1, 1}}}) && m.AreaCount("Gross Building", "L1") == 4, "area plans: a degenerate outline and a two-point outline are refused");
}

D8_EXTRA_TEST(Sq20R3AreaSchemesLockRenameAndRemoveWithTheirPlans) {
  AreaModel m;
  d8test::Check(m.SchemeCount() == 2 && m.HasScheme("Gross Building") && m.HasScheme("Rentable") && m.Locked("Gross Building") && !m.Locked("Rentable"), "schemes: Gross Building (locked) and Rentable (free) exist at the start");
  d8test::Check(!m.AddAreaPlan("Ghost", "L1") && !m.AddAreaPlan("Rentable", "") && !m.AddAreaPlan("Ghost", "") && m.PlanCount() == 0, "area plans: a missing scheme and an empty level name are each refused");
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && m.AddAreaPlan("Rentable", "L1") && m.AddAreaPlan("Rentable", "L2"), "area plans: three plans");
  d8test::Check(m.AddArea("Rentable", "L1", {"R1", {{10, 10}, {14, 10}, {14, 13}, {10, 13}}}), "area plans: a 4 x 3 area in Rentable L1");
  d8test::Check(!m.RenameScheme("Gross Building", "Gross") && !m.RemoveScheme("Gross Building") && m.HasScheme("Gross Building") && m.PlanCount() == 3, "schemes: the locked Gross Building scheme cannot be renamed or removed");
  d8test::Check(m.RenameScheme("Rentable", "Net") && !m.HasScheme("Rentable") && m.HasScheme("Net") && !m.Locked("Net"), "schemes: Rentable is renamed to Net");
  d8test::Check(m.HasPlan("Net", "L1") && m.HasPlan("Net", "L2") && !m.HasPlan("Rentable", "L1") && m.PlanCount() == 3 && Close(m.LevelTotal("Net", "L1"), 12.0) && m.AreaCount("Net", "L1") == 1, "schemes: its two plans follow the rename with their area (12)");
  d8test::Check(!m.RenameScheme("Net", "Gross Building") && !m.RenameScheme("Net", "") && !m.RenameScheme("Ghost", "Other"), "schemes: a rename onto an existing name, to an empty name, or of a missing scheme is refused");
  d8test::Check(m.AddScheme("Extra") && !m.AddScheme("Extra") && !m.AddScheme("") && m.SchemeCount() == 3 && !m.Locked("Extra"), "schemes: a new scheme is added once, an empty name is refused");
  d8test::Check(m.AddAreaPlan("Extra", "L9") && m.PlanCount() == 4 && m.RemoveScheme("Extra") && m.PlanCount() == 3 && !m.HasPlan("Extra", "L9") && !m.HasScheme("Extra"), "schemes: removing a scheme takes its plans with it");
  d8test::Check(m.RemoveScheme("Net") && m.PlanCount() == 1 && m.HasPlan("Gross Building", "L1") && !m.RemoveScheme("Net"), "schemes: Net is removed with its two plans, once");
}

D8_EXTRA_TEST(Sq20R3AreaTagReadsOffsetOutlinesAndSmallAreas) {
  AreaModel m;
  d8test::Check(!m.AddAreaPlan("Ghost", "L1") && !m.AddAreaPlan("Gross Building", "") && m.AddAreaPlan("Gross Building", "L1") && !m.AddAreaPlan("Gross Building", "L1"), "area tag: plans are made for a real scheme and a named level, once");
  d8test::Check(m.AddArea("Gross Building", "L1", {"Hall", {{3, 2}, {8, 2}, {8, 6}, {3, 6}}}) && m.AddArea("Gross Building", "L1", {"Wedge", {{102, 201}, {106, 201}, {102, 204}}}), "area tag: two areas away from the origin");
  UnitSettings u;
  Format f;
  f.unit = "m2";
  f.decimals = 2;
  u.Set(Quantity::Area, f);
  d8test::Check(m.Tag("Gross Building", "L1", 0, u) == "Hall\n20.00 m2", "area tag: the 5 x 4 hall reads 20.00 m2");
  d8test::Check(m.Tag("Gross Building", "L1", 1, u) == "Wedge\n6.00 m2", "area tag: the 4 x 3 right triangle at (102,201) reads 6.00 m2");
  d8test::Check(m.EditBoundary("Gross Building", "L1", 1, {{3, 2}, {4, 2}, {3, 3}}) && m.Tag("Gross Building", "L1", 1, u) == "Wedge\n0.50 m2", "area tag: an outline of area 0.5 is accepted by the edit and the tag reads 0.50 m2");
  d8test::Check(m.EditBoundary("Gross Building", "L1", 0, {{5, 5}, {5, 9}, {10, 9}, {10, 5}}) && m.Tag("Gross Building", "L1", 0, u) == "Hall\n20.00 m2", "area tag: the same hall wound the other way reads 20.00 m2");
  d8test::Check(!m.EditBoundary("Gross Building", "L1", 0, {{5, 5}, {5, 9}}) && m.Tag("Gross Building", "L1", 0, u) == "Hall\n20.00 m2", "area tag: a two-point outline is refused and the tag stays");
}
