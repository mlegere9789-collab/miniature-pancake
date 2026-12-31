// Case types of the census79 family (typed drafting, dimension and system-variable settings). Namespace fam_censusseventynine only; the generated tables in
// data/fam_censusseventynine_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusseventynine {

// A setting the table declares: its key, the kind letter (b switch, c word list, i whole number, r real, k colour, t text) and the canonical default.
struct Declared {
  const char* key;
  char kind;
  const char* def;
};

// One step of an undo script: S set the text, U undo, R redo; whether it reports true, the value afterwards and the two list depths afterwards.
struct Step {
  char op;
  const char* text;
  bool ok;
  const char* value;
  int undo_depth;
  int redo_depth;
};

// A settings text offered to Load, the number of lines wanted back as not applied, and the value of the row's key afterwards.
struct LoadCase {
  const char* text;
  int bad;
  const char* value;
};

// One case of a closed-form effect: a label, the text the row's setting is given first, the numbers fed to the function and the numbers wanted.
struct NumCase {
  const char* label;
  const char* text;
  std::vector<double> in;
  std::vector<double> want;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<const char*> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
  std::vector<const char*> words;  // word-list settings: the declared words, in order (empty for the other kinds)
};

}  // namespace fam_censusseventynine
