#pragma once

// Area boundary lines: an outer boundary (a convex polygon) divided by straight boundary lines into areas. Each line must run from boundary to boundary of
// one area (the outer boundary or earlier lines) and so splits it in two. Metres. Standard library only.
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::sq17 {

struct AreaPt {
  double x = 0, y = 0;
};
struct AreaPartition {
  bool ok = false;
  std::string error;
  std::vector<std::vector<AreaPt>> faces;   // counter-clockwise
  std::vector<double> areas;                // of the faces, same order
  double total = 0;                         // area of the outer boundary
};
// The areas are produced line by line: the area that contains the middle of the line is split by it. Refused when the outer boundary has fewer than 3 vertices, no area
// or is not convex (collinear vertices are allowed), when a line has no length, when the middle of a line is not inside any area (it lies on the outer boundary or
// on an earlier line, or outside), or when the end points of a line are not both on the boundary of that area (a line that dangles or crosses an earlier line).
// Boundary distances use 1e-9 m. The areas add up to the area of the outer boundary.
AreaPartition PartitionByBoundaryLines(const std::vector<AreaPt>& outer, const std::vector<std::pair<AreaPt, AreaPt>>& lines);

}  // namespace dino8::kernel::sq17
