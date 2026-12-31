// Case types of the census59 family (typed model settings). Namespace fam_censusfiftynine only; the generated tables in
// data/fam_censusfiftynine_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusfiftynine {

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

// A group of the store and its keys, comma separated, in declaration order.
struct GroupCase {
  const char* name;
  const char* keys;
};

// One step of a store script. Ops: S set key a to text b; U undo; R redo; g reset group a; a reset all; s save preset a; l load preset a;
// n rename preset a to b; d delete preset a. Wanted: the result, text the message must contain, the sorted preset names joined by |, the
// watched values joined by |, the number of settings off their default and the two list depths.
struct StoreStep {
  char op;
  const char* a;
  const char* b;
  bool ok;
  const char* msg_has;
  const char* names;
  const char* watch;
  int nondefault;
  int undo_depth;
  int redo_depth;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  const char* token;  // the word a choice row stands for ("" when none)
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<const char*> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

}  // namespace fam_censusfiftynine
