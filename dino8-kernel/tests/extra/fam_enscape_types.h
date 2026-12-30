// Data types of the enscape family (generated tables in data/fam_enscape_data.h; see tools/xo/family_harness/gen_enscape.py).
#pragma once

#include <limits>
#include <string>
#include <vector>

namespace fam_enscape {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// One table case. p = parameters, a, b, c, d = inputs, want = the result of the Python oracle (the runner of each row says how the result is flattened), s = a text
// input. group 1, 2, ... = the clause the case belongs to (clause c1, c2, ...). tol = the absolute tolerance of every number of the result (0 = bit for bit).
struct Case {
  const char* label;
  int group;
  double tol;
  std::vector<double> p, a, b, c, d, want;
  std::string s;
};

}  // namespace fam_enscape
