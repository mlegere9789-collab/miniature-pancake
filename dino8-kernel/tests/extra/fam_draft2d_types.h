// Data types of the draft2d family (generated tables in data/fam_draft2d_data.h; see tools/xo/family_harness/gen_draft2d.py).
#pragma once

#include <limits>
#include <vector>

namespace fam_draft2d {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// One table case. p = parameters, a, b, c, d = inputs, want = the result of the Python oracle (the runner of each row says how the result is
// flattened). group = the clause the case belongs to. refuse = the call must throw std::invalid_argument.
struct Case {
  const char* label;
  int group;
  double tol;
  std::vector<double> p, a, b, c, d, want;
  bool refuse;
};

}  // namespace fam_draft2d
