// Data types of the geonodes family (generated tables in data/fam_geonodes_data.h; see tools/xo/family_harness/gen_geonodes.py).
#pragma once

#include <limits>
#include <vector>

namespace fam_geonodes {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// One table case. p = parameters, a, b, c, d = inputs, want = the result of the Python oracle (the runner of each row says how the result is
// flattened). group 1 = value cases (clause c1), group 2 = edge and refusal cases (clause c2). refuse = the call must throw std::invalid_argument.
struct Case {
  const char* label;
  int group;
  double tol;
  std::vector<double> p, a, b, c, d, want;
  bool refuse;
};

}  // namespace fam_geonodes
