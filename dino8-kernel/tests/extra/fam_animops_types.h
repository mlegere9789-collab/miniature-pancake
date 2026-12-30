// Data types of the animation operations family (F-curve operations, pose-bone operations, bone names and channel lists in the kernel's own
// animation operations model); see tools/xo/family_harness/gen_animops.py.
#pragma once

#include <string>
#include <vector>

namespace fam_animops {

// group: 1 main case, 2 edge case, 4 refused input. kind selects the operation (see Execute in fam_animops_support.h).
// in, aux: flattened input (a curve, a list of curves, a key buffer, a bone list or a channel list); prm: the operation's numeric arguments.
// exp / expstrs: the expected flattened result (numbers) or expected names; tol: absolute tolerance on every number.
struct Case {
  const char* label;
  int group;
  int kind;
  std::vector<double> in, aux, prm;
  std::vector<std::string> strs;
  std::vector<double> exp;
  std::vector<std::string> expstrs;
  double tol;
};

}  // namespace fam_animops
