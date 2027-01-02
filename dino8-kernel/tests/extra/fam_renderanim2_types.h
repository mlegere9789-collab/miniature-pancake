// Data types of the render and animation settings family (timeline, marker, key-list and strip arithmetic of the kernel's own model);
// see tools/xo/family_harness/gen_renderanim2.py.
#pragma once

#include <vector>

namespace fam_renderanim2 {

// group: 1 main case, 2 edge case, 4 refused input. kind selects the operation (see Execute in fam_renderanim2_support.h).
// in, aux, prm: flattened inputs and numeric arguments; exp: the expected flattened result; tol: absolute tolerance on every number.
struct Case {
  const char* label;
  int group;
  int kind;
  std::vector<double> in, aux, prm;
  std::vector<double> exp;
  double tol;
};

}  // namespace fam_renderanim2
