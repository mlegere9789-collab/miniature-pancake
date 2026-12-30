// Data types of the solid3d family (closed-form mass properties of 3D solid primitives and box booleans); see
// tools/xo/family_harness/gen_solid3d.py. Everything is in the namespace fam_solid3d.
#pragma once

#include <vector>

namespace fam_solid3d {

// kinds: the order is the one of gen_solid3d.py
enum Kind { kBox, kSphere, kSphereWelded, kCylinder, kCone, kExtrude, kTaper, kRevolve, kMeshBool, kMeshSplit, kMeshDecompose };
// groups of fields a case pins (and a clause checks)
enum Group { gV = 1, gA = 2, gC = 4, gI = 8, gB = 16, gCount = 32, gPieces = 64 };

// volume, area, centroid and centroidal moments (ixy etc. are the covariance-signed products)
struct Mass {
  double v, a, cx, cy, cz, ixx, iyy, izz, ixy, iyz, ixz;
};

// absolute tolerances for volume, area, centroid, inertia and bounding box
struct Tol {
  double tv, ta, tc, ti, tb;
};

// p, q, r: parameter lists (meaning per kind, see fam_solid3d_support.h); op, op2: boolean operations (0 union, 1 intersection, 2 difference, -1 none);
// want: expected mass (the +normal side for a split); pieces: the other side for a split, the separated bodies (volume and centroid) for a decomposition;
// empty0, empty1: for a split, whether the first or second side is expected to be empty
struct Case {
  const char* label;
  int kind;
  std::vector<double> p, q, r;
  int op, op2;
  Mass want;
  std::vector<double> bb;
  int groups;
  Tol tol;
  std::vector<Mass> pieces;
  int empty0, empty1;
};

}  // namespace fam_solid3d
