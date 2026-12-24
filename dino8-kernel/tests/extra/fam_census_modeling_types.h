// Data types of the census-modeling family (Blender census rows of the mesh-subd-sculpt and direct-modeling factories whose feature the
// kernel already has as a small function); see tools/xo/family_harness/gen_census_modeling.py.
#pragma once

#include <utility>
#include <vector>

#include "fam_meshops_types.h"

namespace fam_census_modeling {

struct Vec {
  double x, y, z;
};
// zone 0: distance up to and including the radius (expected = the closed form), 1: beyond the radius (expected 0), 2: invalid input (refused)
// zone 0: distance up to and including the radius (expected = the closed form), 1: beyond the radius (expected 0), 2: invalid input; 3 to 6: the distance
// (3 infinite, 4 not a number) or the radius (5 infinite, 6 not a number) is made non-finite in the check
struct FalloffCase {
  const char* label;
  int kind;  // 0 constant, 1 linear, 2 smooth, 3 sharp, 4 root, 5 sphere
  double distance, radius, expected;
  int zone;
};
// throws 1: refused as given, 2: the radius is made infinite, 4: not a number, 3, 5, 6: the offset x, y, z is made not a number
struct PropCase {
  const char* label;
  fammo::MeshIn in;
  std::vector<int> selected;
  Vec offset;
  double radius;
  int falloff, connected, throws;
  std::vector<Vec> expected;
};
// op 0 clear location, 1 clear rotation, 2 clear scale; m and expected are 4 x 4 row-major
struct TrsCase {
  const char* label;
  double m[16];
  int op;
  double expected[16];
  int throws;
};
struct PointsCase {
  const char* label;
  std::vector<Vec> pts;
  Vec expected;
  int throws;
};
// throws 1: the spacing is refused as given, 2: it is made infinite, 3: not a number
struct SnapCase {
  const char* label;
  Vec p;
  double spacing;
  Vec expected;
  int throws;
};
struct MoveToCase {
  const char* label;
  std::vector<Vec> pts;
  Vec pivot, target;
  int keep;
  std::vector<Vec> expected;
};
// axes: 0 none, 1 X, 2 Y, 3 Z, 4 XY, 5 XZ, 6 YZ; rot is the 3 x 3 rotation (row-major) whose columns are the frame axes; numeric 1: a typed value
struct ConstrainCase {
  const char* label;
  Vec delta;
  int axes;
  double rot[9];
  double value;
  int numeric;
  Vec expected;
  int throws;
};
struct PushPullCase {
  const char* label;
  Vec p, center;
  double distance;
  Vec expected;
};
// throws 1: refused, 2: the factor is made infinite, 3: not a number
struct SlideCase {
  const char* label;
  std::vector<Vec> v, pos, neg;
  double factor;
  int clamp, throws;
  std::vector<Vec> expected;
};
struct TiltCase {
  const char* label;
  Vec tangent, normal;
  double angle;
  int throws;
  Vec expected;
};
// counts, total area, vertex positions in result order and the corner list of every face (3 or 4 corners)
struct MeshExp {
  int V, E, F;
  double area;
  std::vector<Vec> pts;
  std::vector<std::vector<int>> faces;
};
// thick_kind 0: 0, 1: -0.25, 2: not a number, 3: infinite
struct ExtractCase {
  const char* label;
  fammo::MeshIn in;
  std::vector<int> faces;
  int thick_kind, throws;
  MeshExp exp;
};
struct FaceSetCase {
  const char* label;
  std::vector<int> sets;
  int set_id;
  std::vector<int> faces;
};
struct LinkedCase {
  const char* label;
  fammo::MeshIn in;
  int seed;
  std::vector<int> expected;
  int throws;
};
// op 0: rip the faces, 1: rip the edges
struct SplitCase {
  const char* label;
  fammo::MeshIn in;
  int op;
  std::vector<int> faces;
  std::vector<std::pair<int, int>> edges;
  int throws;
  MeshExp exp;
};
struct MirrorCase {
  const char* label;
  fammo::MeshIn in;
  std::vector<int> selected;
  int axis;
  double threshold;
  int extend, throws;
  std::vector<int> expected;
};

}  // namespace fam_census_modeling
