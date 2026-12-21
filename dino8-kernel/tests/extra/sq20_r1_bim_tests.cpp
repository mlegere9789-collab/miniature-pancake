// SQ20 repair squad r1: added assertions for rows put on QC hold by the mutation gate (BIM kernel rows). Expectations are worked out by hand in the comments.
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq17_bim_area.h"
#include "dino8/kernel/sq17_bim_marks.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
typedef std::pair<AreaPt, AreaPt> Ln;
bool Refused20(const AreaPartition& p) { return !p.ok && !p.error.empty() && p.faces.empty() && p.areas.empty(); }
}  // namespace

// D8-REVIT-ARCH-0069: (1) an area boundary line must run from boundary to boundary: an end that lies on the straight continuation of an outer edge but outside the
// outline is not on the boundary (rectangle 10 x 6: the point (14, 6) is 4 m from the nearest boundary point (10, 6), the point (12, 0) is 2 m from (10, 0)), although
// the midpoint of the line is inside; (2) a concave outer boundary is refused whichever vertex the list starts with, also a pentagon whose notch no single opposite
// vertex shows (0,0) (6,0) (6,6) (3,5) (0,6): the turn at (3,5) is to the right, cross((6,6)->(3,5), (0,6)-(6,6)) = (-3)(0) - (-1)(-6) = -6 < 0.
D8_EXTRA_TEST(Sq20R1AreaLinesEndsMustTouchTheBoundaryAndNotchesAreConcave) {
  const std::vector<AreaPt> rect = {{0, 0}, {10, 0}, {10, 6}, {0, 6}};
  d8test::Check(Refused20(PartitionByBoundaryLines(rect, {Ln{{2, 0}, {14, 6}}})), "area lines: a line ending 4 m beyond the corner on the extension of the top edge is refused");
  d8test::Check(Refused20(PartitionByBoundaryLines(rect, {Ln{{14, 6}, {2, 0}}})), "area lines: the same line drawn the other way is refused");
  d8test::Check(Refused20(PartitionByBoundaryLines(rect, {Ln{{0, 3}, {12, 0}}})), "area lines: a line ending 2 m beyond the corner on the extension of the bottom edge is refused");
  d8test::Check(Refused20(PartitionByBoundaryLines(rect, {Ln{{12, 0}, {0, 3}}})), "area lines: that line drawn the other way is refused");
  AreaPartition ok = PartitionByBoundaryLines(rect, {Ln{{2, 0}, {10, 6}}});
  d8test::Check(ok.ok && ok.faces.size() == 2, "area lines: the same line ending exactly on the corner (10, 6) is accepted");
  // trapezoid cut: the line (2,0)-(10,6) splits 60 into the triangle-trapezoid pieces 1/2 * 8 * 6 = 24 and 36
  d8test::Check(ok.ok && ((std::abs(ok.areas[0] - 24) < 1e-9 && std::abs(ok.areas[1] - 36) < 1e-9) || (std::abs(ok.areas[0] - 36) < 1e-9 && std::abs(ok.areas[1] - 24) < 1e-9)), "area lines: the line (2,0)-(10,6) cuts the rectangle into 24 and 36 m2");
  const std::vector<AreaPt> notch = {{0, 0}, {6, 0}, {6, 6}, {3, 5}, {0, 6}};
  bool all = true;
  for (size_t r = 0; r < notch.size(); ++r) {
    std::vector<AreaPt> rot;
    for (size_t i = 0; i < notch.size(); ++i) rot.push_back(notch[(i + r) % notch.size()]);
    all = all && Refused20(PartitionByBoundaryLines(rot, {}));
  }
  d8test::Check(all, "area lines: the pentagon with the notch at (3, 5) is refused whichever vertex the list starts with");
  std::vector<AreaPt> notch_cw(notch.rbegin(), notch.rend());
  d8test::Check(Refused20(PartitionByBoundaryLines(notch_cw, {})), "area lines: the notched pentagon listed clockwise is refused too");
  const std::vector<AreaPt> house = {{0, 0}, {6, 0}, {6, 4}, {3, 6}, {0, 4}};   // convex pentagon: every turn to the left
  d8test::Check(PartitionByBoundaryLines(house, {}).ok, "area lines: a convex pentagon (a house outline) is accepted");
}

// D8-REVIT-ARCH-0069: a boundary line whose ends are mirror images through the origin (x1 = -x2 and y1 = y2, a horizontal line across a square centred on the origin)
// divides the area exactly like any other line: square (-5,-5) (5,-5) (5,5) (-5,5), area 100; the line (-5,2)-(5,2) leaves 10 x 3 = 30 above it and 10 x 7 = 70 below it
// (the pieces are the counter-clockwise polygons left and right of the line); the line (-5,0)-(5,0) gives 50 and 50; a second line (0,-5)-(0,2) then splits the lower part
// 5 x 7 = 35 and 35 (T-junction).
D8_EXTRA_TEST(Sq20R1AreaLinesMirroredThroughTheOriginDivideTheSquare) {
  const std::vector<AreaPt> sq = {{-5, -5}, {5, -5}, {5, 5}, {-5, 5}};
  AreaPartition a = PartitionByBoundaryLines(sq, {Ln{{-5, 2}, {5, 2}}});
  d8test::Check(a.ok && a.areas.size() == 2 && std::abs(a.areas[0] - 30) < 1e-9 && std::abs(a.areas[1] - 70) < 1e-9 && std::abs(a.total - 100) < 1e-9, "area lines: the line (-5,2)-(5,2) leaves 30 above and 70 below");
  AreaPartition b = PartitionByBoundaryLines(sq, {Ln{{-5, 0}, {5, 0}}});
  d8test::Check(b.ok && b.areas.size() == 2 && std::abs(b.areas[0] - 50) < 1e-9 && std::abs(b.areas[1] - 50) < 1e-9, "area lines: the line (-5,0)-(5,0) halves the square");
  AreaPartition c = PartitionByBoundaryLines(sq, {Ln{{-5, 2}, {5, 2}}, Ln{{0, -5}, {0, 2}}});
  d8test::Check(c.ok && c.areas.size() == 3 && std::abs(c.areas[0] - 30) < 1e-9 && std::abs(c.areas[1] + c.areas[2] - 70) < 1e-9 && std::abs(c.areas[1] - 35) < 1e-9 && std::abs(c.areas[2] - 35) < 1e-9, "area lines: a second line (0,-5)-(0,2) halves the lower 70 into 35 and 35");
}

// D8-REVIT-STRUCT-0072: a bar that is identical (diameter within 1e-9 m, cut length within 1e-6 m) to two kinds of the list takes the mark of the earlier kind, the
// one that appeared first: kinds 3.0 m and 3.0000015 m differ by more than 1e-6 m so they are two kinds; a bar of 3.00000075 m is within 1e-6 m of both and is
// numbered like the first (M1, M2, M1), as the kinds are numbered in order of first appearance.
D8_EXTRA_TEST(Sq20R1BarMarkTakesTheFirstMatchingKind) {
  std::map<std::string, NumberScheme> sch = {{"A", {"M", 1}}};
  MarkResult r = NumberBars({{"A", 0.016, 3.0, "s"}, {"A", 0.016, 3.0000015, "s"}, {"A", 0.016, 3.00000075, "s"}}, sch);
  d8test::Check(r.ok && r.marks == std::vector<std::string>({"M1", "M2", "M1"}) && r.distinct == 2 && r.numbers == std::vector<int>({1, 2, 1}), "bar marks: a bar within tolerance of two kinds takes the first one's mark (M1 M2 M1), two kinds");
  r = NumberBars({{"A", 0.016, 3.0000015, "s"}, {"A", 0.016, 3.0, "s"}, {"A", 0.016, 3.00000075, "s"}, {"A", 0.016, 3.0, "s"}}, sch);
  d8test::Check(r.ok && r.marks == std::vector<std::string>({"M1", "M2", "M1", "M2"}) && r.distinct == 2, "bar marks: with the kinds in the other order the 3.0000015 m kind is first (M1 M2 M1 M2)");
}
