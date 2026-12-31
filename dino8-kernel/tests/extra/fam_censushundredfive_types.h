// Case types of the census105 family (layout and modelling edit commands). Namespace fam_censushundredfive only; the generated tables in
// data/fam_censushundredfive_data.h use these types.
#pragma once

#include <string>
#include <vector>

namespace fam_censushundredfive {

// One scripted call of the document model: the command line, whether it is accepted, the message wanted (the refusal, or the model's answer to an accepted call), the index
// of the expected board text after it and before it, the undo and redo depths after it and before it, and whether it is an undo step.
struct DocStep {
  std::string cmd;
  bool ok;
  const char* msg;
  int dump;
  int prev;
  int uprev;   // the text expected after one undo of this call: the text before it, with the mode and context lines of the text after it
  int undo;
  int redo;
  int prev_undo;
  int prev_redo;
  bool rec;
};
using DocCase = std::vector<DocStep>;
struct DocRow {
  const char* row;
  std::vector<DocCase> cases;
};

}  // namespace fam_censushundredfive
