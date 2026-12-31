// Case type of the census15 family (rigging solvers). Namespace fam_rigcensusfifteen only; the generated tables in data/fam_rigcensusfifteen_data.h use it.
// A case carries a flat list of inputs and of expected values; the layout of both is fixed per table and documented in the support header.
#pragma once

#include <vector>

namespace fam_rigcensusfifteen {

struct Case {
  const char* label;
  const char* clause;
  std::vector<double> in;
  std::vector<double> want;
  bool refuse;
  double tol;
};

}  // namespace fam_rigcensusfifteen
