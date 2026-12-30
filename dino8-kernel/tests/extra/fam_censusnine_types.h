// Case type of the census9 family (Rhino curve construction options). Namespace fam_censusnine only; the generated tables in data/fam_censusnine_data.h use it.
// One generic case: the meaning of the numbers in `in` and `want` is fixed per operation by the generator (gen_census9.py) and read back in fam_censusnine_support.h.
#pragma once

#include <vector>

namespace fam_censusnine {

struct Case {
  const char* label;
  const char* clause;
  bool refuse;             // the operation must refuse (false result, empty list or exception, per operation)
  std::vector<double> in;  // inputs, laid out per operation
  std::vector<double> want;  // expected numbers, laid out per operation (empty with refuse false: only acceptance, or only the count in `count`, is pinned)
  int count;               // expected number of items where an operation gives a list (-1: not pinned)
  double tol;              // absolute tolerance of every number of the case (0: equal exactly)
};

}  // namespace fam_censusnine
