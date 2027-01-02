// Data types of the colornodes family (generated tables in data/fam_colornodes_data.h; see tools/xo/family_harness/gen_colornodes.py).
#pragma once

#include <vector>

namespace famcl {

// One table case. p = parameters, a and b = inputs, want = the result of the Python oracle (an image is [w, h, pixels...]).
// group 1 = value cases (clause c1), group 2 = edge and refusal cases (clause c2). refuse = the call must throw std::invalid_argument.
struct Case {
  const char* label;
  int group;
  double tol;
  std::vector<double> p, a, b, want;
  bool refuse;
};

}  // namespace famcl
