#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: terrain surfaces. Plain numbers, z is the elevation.
struct SP {
  double x = 0, y = 0, z = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Reducing the points of a terrain by the percentage to keep.
// Number to keep: round half up of n x percent / 100, but never fewer than the points on the outline (the vertices of the convex hull of the plan
// positions, collinear points on a hull edge not counted), which are always kept so the extent of the surface does not change. The other points are
// ranked once, on the full set, by their deviation: |z - mean z of the (up to) 4 nearest other points in plan (distance in x and y; a tie goes to the
// lower index)|; the points of smallest deviation are dropped first, equal deviations dropping the lower index first. The kept indices are returned in
// ascending order. Refused (ok false): fewer than 3 points, a percentage that is not above 0 or is above 100 (NaN included).
struct ReducedSurface {
  bool ok = false;
  std::string error;
  std::vector<int> kept;      // indices into the input, ascending
  int target = 0;             // the number asked for before the outline raised it
  int outline = 0;            // number of outline (hull) points
};
ReducedSurface ReduceSurfacePoints(const std::vector<SP>& points, double keep_percent);
// Indices of the vertices of the convex hull of the plan positions (strict corners only), counter-clockwise from the lowest-x point.
std::vector<int> OutlinePoints(const std::vector<SP>& points);

// ---------------------------------------------------------------------------------------------------------------------------
// Contour lines of a triangulated surface at a constant elevation interval.
// The levels are base + k x interval for whole k; only levels that lie above the lowest vertex and below the highest by more than 1e-9 x interval are
// drawn. In each triangle a vertex counts as above the level when its z is at or above it; a triangle with vertices on both sides gets one segment, between
// the two points where the level crosses the edges from the odd vertex, found by linear interpolation of z along the edge (a segment of zero length, where the level only touches a vertex, is left out).
struct ContourSegment {
  SP a, b;
};
struct ContourLevel {
  double level = 0;
  std::vector<ContourSegment> segments;
  double length = 0;          // total length of the segments in 3D
};
struct ContourResult {
  bool ok = false;
  std::string error;
  std::vector<ContourLevel> levels;     // ascending
};
// Refused: an interval that is not positive, a triangle index outside the vertex list, more than 100000 levels.
ContourResult ContourLines(const std::vector<SP>& vertices, const std::vector<std::array<int, 3>>& triangles, double interval, double base);

}  // namespace dino8::kernel::sq27
