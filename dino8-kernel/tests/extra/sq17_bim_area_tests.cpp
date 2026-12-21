// D8-REVIT-ARCH-0069 (narrowed): "Draw area boundary lines that bound areas in an area plan, separate from walls." The areas of a convex outer boundary divided by
// straight boundary lines are found, and they add up to the area enclosed by the outer boundary (the acceptance sketch of the row). Expected areas are worked out by hand.
// Clauses: (1) no line: one area equal to the boundary; (2) a line from boundary to boundary splits one area in two; (3) later lines split the area they run through, also
// when they end on an earlier line (T junction); (4) the areas always add up to the total; (5) the winding of the outer boundary does not matter; (6) a line that dangles,
// crosses an earlier line, runs along the boundary or an earlier line, has no length or lies outside, and a concave or empty outer boundary, are refused.
// Rectangle 10 x 6 = 60: line x = 4 gives 24 and 36; then the line (0,2)-(4,2) splits the 24 into 8 (4 x 2) and 16 (4 x 4); then (4,2)-(10,2), ending on the first line, splits the 36 into 12
// (6 x 2) and 24 (6 x 4): {8, 16, 12, 24} = 60. Square 4 x 4 with its diagonal: 8 and 8. Triangle (0,0)(6,0)(0,6) = 18 with the line (0,3)-(3,3) from a leg to the hypotenuse:
// the corner triangle (0,3)(3,3)(0,6) has area 3 x 3 / 2 = 4.5, the rest 13.5.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq17_bim_area.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
std::vector<double> Sorted(const AreaPartition& p) {
  std::vector<double> a = p.areas;
  std::sort(a.begin(), a.end());
  return a;
}
bool Same(std::vector<double> got, std::vector<double> want) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i)
    if (!Near(got[i], want[i])) return false;
  return true;
}
double Sum(const AreaPartition& p) {
  double s = 0;
  for (double a : p.areas) s += a;
  return s;
}
typedef std::pair<AreaPt, AreaPt> L;
bool Refused(const AreaPartition& p) { return !p.ok && !p.error.empty() && p.faces.empty() && p.areas.empty(); }
}  // namespace

D8_EXTRA_TEST(Sq17AreaBoundaryLinesPartitionTheOuterBoundary) {
  const std::vector<AreaPt> rect = {{0, 0}, {10, 0}, {10, 6}, {0, 6}};
  AreaPartition p = PartitionByBoundaryLines(rect, {});
  d8test::Check(p.ok && p.faces.size() == 1 && Near(p.areas[0], 60.0) && Near(p.total, 60.0), "area lines: without a line the area is the whole 60 m2 boundary");
  p = PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}});
  d8test::Check(p.ok && Same(Sorted(p), {24, 36}) && Near(Sum(p), 60.0) && p.faces.size() == 2, "area lines: a line at x = 4 gives 24 m2 and 36 m2");
  p = PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{0, 2}, {4, 2}}});
  d8test::Check(p.ok && Same(Sorted(p), {8, 16, 36}) && Near(Sum(p), 60.0), "area lines: a second line at y = 2 inside the left area gives 8, 16 and 36 m2");
  p = PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{0, 2}, {4, 2}}, L{{4, 2}, {10, 2}}});
  d8test::Check(p.ok && Same(Sorted(p), {8, 12, 16, 24}) && Near(Sum(p), 60.0) && p.faces.size() == 4, "area lines: a third line ending on the first one splits the right area into 12 and 24 m2");
  p = PartitionByBoundaryLines(rect, {L{{4, 2}, {10, 2}}, L{{4, 0}, {4, 6}}});
  const std::vector<AreaPt> sq = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
  p = PartitionByBoundaryLines(sq, {L{{0, 0}, {4, 4}}});
  d8test::Check(p.ok && Same(Sorted(p), {8, 8}), "area lines: the diagonal of a 4 x 4 square gives two 8 m2 triangles");
  const std::vector<AreaPt> tri = {{0, 0}, {6, 0}, {0, 6}};
  p = PartitionByBoundaryLines(tri, {L{{0, 3}, {3, 3}}});
  d8test::Check(p.ok && Same(Sorted(p), {4.5, 13.5}) && Near(p.total, 18.0), "area lines: a line across a corner of the triangle (0,0)(6,0)(0,6) cuts 4.5 m2 from 18 m2");
  const std::vector<AreaPt> cw = {{0, 0}, {0, 6}, {10, 6}, {10, 0}};
  p = PartitionByBoundaryLines(cw, {L{{4, 0}, {4, 6}}, L{{0, 2}, {4, 2}}});
  d8test::Check(p.ok && Same(Sorted(p), {8, 16, 36}) && Near(p.total, 60.0), "area lines: a clockwise outer boundary gives the same areas");
  p = PartitionByBoundaryLines(rect, {L{{4, 6}, {4, 0}}, L{{4, 2}, {0, 2}}});
  d8test::Check(p.ok && Same(Sorted(p), {8, 16, 36}), "area lines: the direction of a line does not matter");
  const std::vector<AreaPt> offset = {{100, 200}, {110, 200}, {110, 206}, {100, 206}};
  p = PartitionByBoundaryLines(offset, {L{{104, 200}, {104, 206}}});
  d8test::Check(p.ok && Same(Sorted(p), {24, 36}) && Near(p.total, 60.0), "area lines: a boundary away from the origin gives the same areas");
  const std::vector<AreaPt> withMid = {{0, 0}, {5, 0}, {10, 0}, {10, 6}, {0, 6}};
  p = PartitionByBoundaryLines(withMid, {L{{4, 0}, {4, 6}}});
  d8test::Check(p.ok && Same(Sorted(p), {24, 36}), "area lines: a collinear vertex on the outer boundary is allowed");
  // refusals
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{2, 2}, {4, 2}}})) && !PartitionByBoundaryLines(rect, {L{{2, 2}, {4, 2}}}).error.empty(), "area lines: a line inside the area that touches no boundary dangles and is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 3}}})), "area lines: a line from the boundary that stops in the middle of the area is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{0, 0}, {10, 0}}})) && Refused(PartitionByBoundaryLines(rect, {L{{0, 0}, {0, 6}}})), "area lines: a line along the outer boundary is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{4, 0}, {4, 6}}})) && Refused(PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{4, 1}, {4, 5}}})), "area lines: a line along an earlier line is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{0, 2}, {4, 2}}, L{{2, 0}, {2, 6}}})), "area lines: a line that crosses an earlier line is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{3, 3}, {3, 3}}})) && Refused(PartitionByBoundaryLines(rect, {L{{0, 0}, {0, 0}}})), "area lines: a line without length is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{12, 0}, {12, 6}}})) && Refused(PartitionByBoundaryLines(rect, {L{{11, 1}, {20, 1}}})), "area lines: a line outside the boundary is refused");
  d8test::Check(Refused(PartitionByBoundaryLines(rect, {L{{0, 0}, {11, 6.6}}})), "area lines: a line that leaves the outer boundary is refused");
  const std::vector<AreaPt> ell = {{0, 0}, {6, 0}, {6, 3}, {3, 3}, {3, 6}, {0, 6}};
  d8test::Check(Refused(PartitionByBoundaryLines(ell, {})) && !PartitionByBoundaryLines(ell, {}).error.empty(), "area lines: a concave outer boundary is refused");
  d8test::Check(Refused(PartitionByBoundaryLines({{0, 0}, {1, 1}}, {})) && Refused(PartitionByBoundaryLines({{0, 0}, {1, 1}, {2, 2}}, {})), "area lines: fewer than 3 vertices, or vertices on one line, are refused");
  bool allRotations = true;
  for (size_t r = 0; r < ell.size(); ++r) {
    std::vector<AreaPt> rot;
    for (size_t i = 0; i < ell.size(); ++i) rot.push_back(ell[(i + r) % ell.size()]);
    allRotations = allRotations && Refused(PartitionByBoundaryLines(rot, {}));
  }
  d8test::Check(allRotations, "area lines: the concave L-shaped boundary is refused whichever vertex the list starts with");
  d8test::Check(PartitionByBoundaryLines({{0, 0}, {1, 1}}, {}).error.find("3 vertices") != std::string::npos && PartitionByBoundaryLines({{0, 0}, {1, 1}, {2, 2}}, {}).error.find("no area") != std::string::npos && PartitionByBoundaryLines(rect, {L{{3, 3}, {3, 3}}}).error.find("length") != std::string::npos, "area lines: the refusal says what is wrong (too few vertices, no area, no length)");
  d8test::Check(PartitionByBoundaryLines(rect, {L{{0, 0}, {10, 0}}}).error.find("inside") != std::string::npos && PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 3}}}).error.find("end on the boundary") != std::string::npos, "area lines: a line along the outer boundary is not inside any area, a line that stops short does not end on the boundary");
  p = PartitionByBoundaryLines(rect, {L{{4, 0}, {4, 6}}, L{{4, 2}, {8, 2}}});
  d8test::Check(!p.ok, "area lines: a line that ends inside the area it divides (8,2) is refused");
  p = PartitionByBoundaryLines(rect, {L{{0, 3}, {10, 3}}, L{{5, 0}, {5, 3}}, L{{5, 3}, {5, 6}}, L{{2, 3}, {2, 6}}});
  d8test::Check(p.ok && p.faces.size() == 5 && Near(Sum(p), 60.0) && Same(Sorted(p), {6, 9, 15, 15, 15}) , "area lines: a cross of lines at y = 3 and x = 5 plus x = 2 gives 6, 9, 15, 15, 15 m2");
}
