// Data types of the census-eight family (Blender census rows of the mesh-subd-sculpt and direct-modeling factories that the kernel
// already covers with a small mesh function); see tools/xo/family_harness/gen_census_eight.py.
#pragma once

#include <utility>
#include <vector>

#include "fam_meshops_types.h"

namespace fam_census_eight {

using fammo::MeshIn;
using fammo::Pt3;

// kind 0 cube (d1 size), 1 cylinder (i1 vertices, d1 radius, d2 depth, fill 0 nothing / 1 n-gon / 2 triangle fan), 2 ico sphere (i1 subdivisions, d1 radius),
// 3 UV sphere (i1 segments, i2 rings, d1 radius), 4 cone (i1 vertical, i2 radial, d1 radius, d2 height, fill 1 = base cap)
struct PrimCase {
  const char* label;
  int kind, i1, i2;
  double d1, d2, d3;
  int fill, throws;
  int V, E, F;
  double area, volume;
  int closed;
  Pt3 lo, hi;
  double sphere_radius;  // every vertex at this distance from the origin; 0 = not checked
};
struct SmoothCase {
  const char* label;
  MeshIn in;
  double factor;
  int repeat, x, y, z;
  std::vector<int> only;
  int throws;
  std::vector<Pt3> expected;
};
struct ShrinkCase {
  const char* label;
  MeshIn in;
  double distance;
  std::vector<double> weights;
  int even, throws;
  std::vector<Pt3> expected;
};
struct InflateCase {
  const char* label;
  MeshIn in;
  double strength;
  std::vector<Pt3> expected;
};
struct CavityCase {
  const char* label;
  MeshIn in;
  double gain;
  int throws;
  std::vector<double> expected;
};
// mode 0 mesh boundary, 1 face-set boundary
struct BoundaryCase {
  const char* label;
  MeshIn in;
  int mode;
  std::vector<int> sets;
  int steps, throws;
  std::vector<double> expected;
};
// mode 0 loose parts, 1 flat regions
struct FaceSetCase {
  const char* label;
  MeshIn in;
  int mode;
  double angle;
  int throws;
  std::vector<int> expected;
};
struct SharpCase {
  const char* label;
  MeshIn in;
  double angle;
  int throws;
  std::vector<std::pair<int, int>> expected;
};
// V, E, F = -1: the counts are not pinned for this case
struct BisectCase {
  const char* label;
  MeshIn in;
  Pt3 point, normal;
  int fill, clear_inner, clear_outer, throws;
  int V, E, F;
  double area, volume;
  int closed;
};

}  // namespace fam_census_eight
