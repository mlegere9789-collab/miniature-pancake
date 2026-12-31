// Data types of the node-editor state family (generated tables in data/fam_nodeeditorstate_data.h; see tools/xo/family_harness/gen_nodeeditor_census20.py).
#pragma once

#include <vector>

namespace fam_nodeeditorstate {

// One table case: a script of operator calls (each is an opcode followed by its arguments; see fam_nodeeditorstate_support.h) and the numbers the
// independent oracle produced for it (return value of each operator, a full document dump per snapshot opcode). group 1 = effect cases (clause
// c1), group 2 = undo cases (c2), group 3 = refusal and no-change cases (c3). refuse = the script must end in std::invalid_argument.
struct Case {
  const char* label;
  int group;
  bool refuse;
  std::vector<double> ops;
  std::vector<double> want;
};

}  // namespace fam_nodeeditorstate
