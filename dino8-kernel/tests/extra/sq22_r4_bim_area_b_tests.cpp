// SQ22 r4 second repair test for the area model of include/dino8/kernel/bim8_model.h (row D8-REVIT-ARCH-0085): editing the boundary of an area changes its value.
// Hand values: a level holds the rectangle (0,0) (4,0) (4,3) (0,3), 4 x 3 = 12, and the triangle (0,0) (1,0) (0,1), 1/2. Editing the triangle's boundary to the rectangle (10,10) (12,10)
// (12,13) (10,13), 2 x 3 = 6, makes the level total 12 + 6 = 18. An edit of an index that is not there, of fewer than 3 points, or of a degenerate (collinear) outline changes nothing.
#include <cmath>
#include <vector>

#include "dino8/kernel/bim8_model.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim8;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq22R4BimAreaEditBoundaryChangesTheValue) {
  AreaModel m;
  d8test::Check(m.AddAreaPlan("Gross Building", "L1") && m.AddArea("Gross Building", "L1", {"R", {{0, 0}, {4, 0}, {4, 3}, {0, 3}}}) && m.AddArea("Gross Building", "L1", {"T", {{0, 0}, {1, 0}, {0, 1}}}) &&
                    Near(m.LevelTotal("Gross Building", "L1"), 12.5),
                "the level holds 12 + 0.5");
  d8test::Check(m.EditBoundary("Gross Building", "L1", 1, {{10, 10}, {12, 10}, {12, 13}, {10, 13}}) && Near(m.LevelTotal("Gross Building", "L1"), 18.0) && m.AreaCount("Gross Building", "L1") == 2,
                "editing the triangle to a 2 x 3 rectangle makes the total 18");
  d8test::Check(!m.EditBoundary("Gross Building", "L1", 2, {{0, 0}, {1, 0}, {0, 1}}) && !m.EditBoundary("Gross Building", "L1", 0, {{0, 0}, {1, 0}}) &&
                    !m.EditBoundary("Gross Building", "L1", 0, {{0, 0}, {1, 1}, {2, 2}}) && !m.EditBoundary("Gross Building", "L2", 0, {{0, 0}, {1, 0}, {0, 1}}) && Near(m.LevelTotal("Gross Building", "L1"), 18.0),
                "an edit of a missing index, of two points, of a collinear outline or of a missing plan is refused and the total stays 18");
}
