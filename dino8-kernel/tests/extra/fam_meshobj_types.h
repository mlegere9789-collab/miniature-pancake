// Data type of the meshobj family (stacks, material slots, hair curves, polygon-soup edits); see tools/xo/family_harness/gen_meshobj.py.
// One flat case type serves every operation; the meaning of the fields per op is documented in fam_meshobj_support.h (Run).
#pragma once

#include <vector>

namespace fam_meshobj {

struct Case {
  const char* label;
  int op;
  int grp;  // the clause group the case belongs to (0 for a case that must be refused)
  std::vector<int> a, b, c;
  std::vector<double> d, e;
  std::vector<std::vector<int>> faces;
  int n0, n1, n2;
  double x;
  std::vector<int> expi;
  std::vector<double> expd;
  double tol;
  int throws;
};

}  // namespace fam_meshobj
