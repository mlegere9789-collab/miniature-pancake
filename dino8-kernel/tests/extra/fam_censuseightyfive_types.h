// Case types of the census85 family (typed asset, material, camera, view and output option settings). Namespace fam_censuseightyfive only; the generated tables in
// data/fam_censuseightyfive_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censuseightyfive {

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

// One entry of the small asset library the search helper is run over.
struct LibraryItem {
  const char* name;
  const char* category;
};

// One case of a closed-form helper of a row: the helper's name, its arguments as text, and the expected result tokens. A token that starts
// with "n:" is a number compared to 1e-9 relative (1e-12 absolute); every other token is compared as exact text.
struct FuncCase {
  const char* row;
  const char* fn;
  std::vector<const char*> in;
  std::vector<const char*> out;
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
};

}  // namespace fam_censuseightyfive
