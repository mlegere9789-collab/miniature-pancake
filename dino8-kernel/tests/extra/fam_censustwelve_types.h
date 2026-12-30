// Case type of the census12 family (Blender node and modifier closed forms). Namespace fam_censustwelve only; the generated tables in
// data/fam_censustwelve_data.h use it. One generic case: the meaning of the numbers in `in` and `want` is fixed per operation by the generator
// (gen_census12.py) and read back in fam_censustwelve_support.h.
#pragma once

#include <vector>

namespace fam_censustwelve {

struct Case {
  const char* label;
  const char* clause;
  bool refuse;               // the operation must refuse (return false)
  std::vector<double> in;    // inputs, laid out per operation
  std::vector<double> want;  // expected numbers, laid out per operation (empty when refused, or when an empty result is expected)
  int count;                 // expected number of items where an operation gives a list (-1: not pinned)
  double tol;                // absolute tolerance of every number of the case (0: equal exactly)
};

}  // namespace fam_censustwelve
