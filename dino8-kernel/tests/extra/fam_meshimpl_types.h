// Data types of the meshimpl family (shading and normals data, edge-ring cuts, face splitting, loop relaxing, per-corner values);
// see tools/xo/family_harness/gen_meshimpl.py. The geometry cases reuse fammo::GeoCase.
#pragma once

#include <vector>

#include "fam_meshops_types.h"

namespace fammi {

using fammo::MeshIn;
using fammo::Pt3;
using CornerPts = std::vector<std::vector<Pt3>>;

// op: 0 ShadeFlatFaces, 1 ShadeFlatAllFaces, 2 ShadedCornerNormals, 3 SplitNormals, 4 AverageNormals, 5 MergeNormals,
// 6 SmoothNormalVectors, 7 ShadeFlatFaces alone (refusals only). weight: 0 area, 1 angle, 2 equal.
struct NormCase {
  const char* label;
  int op;
  MeshIn in;
  std::vector<int> sel;
  std::vector<int> flags;
  int weight;
  CornerPts cur;
  std::vector<Pt3> vn;
  double factor;
  int repeat;
  int throws;
  double tol;
  std::vector<int> flags_exp;
  CornerPts corners_exp;
  std::vector<Pt3> verts_exp;
};

// op: 0 ReverseCornerValues, 1 RotateCornerValues (steps)
struct ValueCase {
  const char* label;
  int op;
  MeshIn in;
  std::vector<std::vector<std::vector<double>>> values;
  std::vector<int> sel;
  int steps;
  int throws;
  std::vector<std::vector<std::vector<double>>> exp;
};

}  // namespace fammi
