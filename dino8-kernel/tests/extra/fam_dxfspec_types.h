// Data types of the dxfspec family (generated tables in data/fam_dxfspec_data.h; see tools/xo/family_harness/gen_dxfspec.py).
#pragma once

#include <string>
#include <vector>

namespace fam_dxfspec {

// One table case. in = the call (its first element names the operation), want = the result of the Python model flattened to texts, group 1 = value cases
// (clause c1), group 2 = refusal cases (clause c2). refuse = the call must throw std::invalid_argument. tol > 0: texts that read as numbers are compared
// within tol * max(1, |want|); every other text must be equal.
struct Case {
  const char* label;
  int group;
  double tol;
  std::vector<std::string> in, want;
  bool refuse;
};

}  // namespace fam_dxfspec
