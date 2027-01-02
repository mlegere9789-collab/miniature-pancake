// Data types of the meshops family (Blender-style data operations on small meshes); see tools/xo/family_harness/gen_meshops.py.
#pragma once

#include <utility>
#include <vector>

namespace fammo {

struct Pt3 {
  double x, y, z;
};
struct MeshIn {
  std::vector<Pt3> v;
  std::vector<std::vector<int>> f;
};
// centroid (d[0..2]) and vector area (d[3..5]) of a face with n corners
struct FaceT {
  double d[6];
  int n;
};
struct GeoExpect {
  int V, E, F;
  double area, volume;
  int closed, faces_checked;
  std::vector<Pt3> pts;
  std::vector<FaceT> faces;
};
// op: 0 individual faces, 1 region, 2 edges, 3 repeat, 4 screw, 5 fill, 6 planar (see Apply in fam_meshops_support.h)
struct GeoCase {
  const char* label;
  int op;
  MeshIn in;
  std::vector<int> sel;
  std::vector<std::pair<int, int>> edges;
  double d;
  double vec[3];
  int count, ip;
  std::vector<double> prm;
  int throws;
  double tol;
  GeoExpect exp;
};
struct ShadeCase {
  const char* label;
  MeshIn in;
  double angle;
  int keep;
  std::vector<std::pair<int, int>> existing;
  int throws;
  std::vector<std::pair<int, int>> sharp;
};
using WeightRow = std::vector<std::vector<std::pair<int, double>>>;
struct WeightCase {
  const char* label;
  WeightRow weights;
  std::vector<int> locked;
  int throws;
  WeightRow exp;
};

}  // namespace fammo
