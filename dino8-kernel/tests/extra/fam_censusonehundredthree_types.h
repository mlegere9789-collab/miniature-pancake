// Case types of the census103 family (geometry edit commands). Namespace fam_censusonehundredthree only; the generated tables in
// data/fam_censusonehundredthree_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusonehundredthree {

// One scripted call of the geometry edit model: the command line (and its length, a line may hold a NUL byte), whether it is accepted, the message wanted
// (the refusal, or the model's answer to an accepted call), the index of the expected document text after it and before it, the text expected after one undo
// of it, the undo and redo depths after it and before it, and whether it is an undo step.
struct DocStep {
  const char* cmd;
  int len;
  bool ok;
  const char* msg;
  int dump;
  int prev;
  int uprev;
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

}  // namespace fam_censusonehundredthree
