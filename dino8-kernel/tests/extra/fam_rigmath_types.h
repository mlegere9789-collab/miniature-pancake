// Data types of the rig mathematics family (rotation conversion, bone frames, bone editing, pose chains and sliding, key blending, baking and
// strip placement of the kernel's own model); see tools/xo/family_harness/gen_rigmath.py.
#pragma once

#include <vector>

namespace fam_rigmath {

// group: 1 main case, 2 edge case, 4 refused input. kind selects the operation (see Execute in fam_rigmath_support.h).
// in, aux, prm: flattened inputs and numeric arguments; exp: the expected flattened result; tol: absolute tolerance on every number;
// name, name_exp: the text input and expected text of the naming operation.
struct Case {
  const char* label;
  int group;
  int kind;
  std::vector<double> in, aux, prm;
  std::vector<double> exp;
  double tol;
  const char* name;
  const char* name_exp;
};

}  // namespace fam_rigmath
