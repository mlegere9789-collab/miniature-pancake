// Data types of the solid3d family (closed-form mass properties of 3D solid primitives and box booleans); see
// tools/xo/family_harness/gen_solid3d.py. Everything is in the namespace fam_solid3d.
#pragma once

#include <vector>

namespace fam_solid3d {

// kinds: the order is the one of gen_solid3d.py
// (the first eight numbers are reserved for the exact B-rep primitives of the generator, which this batch does not deliver)
enum Kind { kMeshBool = 8, kMeshSplit = 9, kMeshDecompose = 10, kMeshExtrude = 11 };
// groups of fields a case pins (and a clause checks)
enum Group { gV = 1, gA = 2, gC = 4, gI = 8, gB = 16, gCount = 32, gPieces = 64, gRefuse = 128, gQuad = 256, gTopo = 512 };

// volume, area, centroid, centroidal moments (ixy etc. are the products of inertia, positive for an integral of xy that is positive), the same moments about the
// world origin (o..) and the principal moments of the centroidal inertia tensor in ascending order (p0, p1, p2)
struct Mass {
  double v, a, cx, cy, cz, ixx, iyy, izz, ixy, iyz, ixz, oxx, oyy, ozz, oxy, oyz, oxz, p0, p1, p2;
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
  int nverts, nfaces;  // for a capped extrusion: expected vertex and face counts of the result (gTopo)
};

}  // namespace fam_solid3d
