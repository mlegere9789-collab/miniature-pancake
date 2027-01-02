// Data types of the constraints family (closed-form object constraints in the kernel's world-pose model); see
// tools/xo/family_harness/gen_constraints.py.
#pragma once

#include <vector>

namespace famcn {

// owner and target: 9 numbers each (location, XYZ Euler angles, scale). kind selects the constraint (see Run in fam_constraints_support.h).
// group: 1 influence 1, 2 partial influence, 3 disabled or influence 0, 4 refused input, 5 set-inverse cases.
// exp: location (3), rotation matrix row-major (9), scale (3) of the expected solved pose; 16 numbers of the expected matrix for kind 100.
struct Case {
  const char* label;
  int group;
  int kind;
  std::vector<double> owner, target;
  double influence;
  int enabled;
  std::vector<double> prm, poly, tmat, inv;
  int throws;
  double tol;
  std::vector<double> exp;
};

}  // namespace famcn
