// Data type of the objops family (selection, hide and pick arithmetic on flag lists); see tools/xo/family_harness/gen_objops.py.
// One flat case type serves every operation; the meaning of the fields per op is documented in fam_objops_support.h (Run).
#pragma once

#include <string>
#include <vector>

namespace famob {

struct Case {
  const char* label;
  int op;
  int grp;  // the clause group the case belongs to (0 for a case that must be refused)
  std::vector<int> a, b, c;
  std::vector<double> d, e, f, g;
  std::vector<std::string> s;
  std::vector<std::vector<int>> faces;
  unsigned long long seed;
  double x, y, z, w;
  std::vector<int> exp;
  int throws;
};

}  // namespace famob
