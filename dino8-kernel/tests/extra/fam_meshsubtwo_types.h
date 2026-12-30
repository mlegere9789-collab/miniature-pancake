// Data types of the meshsubtwo family (selection and edit operations on small triangle/quad meshes); see
// tools/xo/family_harness/gen_meshsubtwo.py. Everything is in the namespace fam_meshsubtwo.
#pragma once

#include <utility>
#include <vector>

#include "fam_meshops_types.h"

namespace fam_meshsubtwo {

using Pt = fammo::Pt3;
using MeshIn = fammo::MeshIn;
using FacePts = std::vector<Pt>;

// One output vertex of an unwelding: its position and the (sorted) faces whose corner uses it.
struct Group {
  Pt p;
  std::vector<int> faces;
};

// op numbers: see Run() in fam_meshsubtwo_support.h. Unused fields are zero / empty.
struct Case {
  const char* label;
  int op;
  MeshIn in;
  std::vector<int> a;                      // vertex or face ids
  std::vector<std::pair<int, int>> edges;  // edge list
  int p, q, r;                             // integer arguments (meaning per op)
  double d;                                // threshold / angle
  Pt vec;                                  // offset
  std::vector<std::vector<int>> exp;       // expected integer lists
  std::vector<FacePts> expf;               // expected faces as corner positions
  int ordered;                             // 1: faces must match in order and corner order, 0: as a set up to corner rotation
  std::vector<Group> expg;                 // expected unwelding groups
  std::vector<Pt> expv;                    // expected vertex positions of the result, in order
};

}  // namespace fam_meshsubtwo
