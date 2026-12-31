// Case types of the census71 family (typed model settings). Namespace fam_censusseventyone only; the generated tables in
// data/fam_censusseventyone_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusseventyone {

// A setting the table declares: its key, the kind letter (b switch, c word list, i whole number, r real, k colour, t text) and the canonical default.
struct Declared {
  const char* key;
  char kind;
  const char* def;
};

// One step of an undo script: S set the text (ok false: a refused text), K set a key that is not declared, L set the row's key with a letter more, U undo, R redo; whether it reports true, the value afterwards and the two list depths afterwards.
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
  std::string text;  // may hold NUL bytes
  int bad;
  const char* value;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  const char* token;  // the word a choice row stands for ("" when none)
  std::vector<std::pair<std::string, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<std::string> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

}  // namespace fam_censusseventyone
