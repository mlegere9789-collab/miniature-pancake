// Case types of the census104 family (command aliases of the 2D drafting kernel). Namespace fam_censushundredfour only; the generated tables in
// data/fam_censushundredfour_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censushundredfour {

struct Pair {
  const char* alias;
  const char* command;
};

// An alias/command pair offered to the alias table's own Set and whether it is accepted.
struct SetCase {
  const char* alias;
  const char* command;
  bool ok;
};

// A PGP text offered to the alias table's own Load: lines it cannot apply, the size of the table afterwards and its (alias, command) pairs in sorted order.
struct TableLoad {
  const char* text;
  int bad;
  int size;
  std::vector<std::pair<const char*, const char*>> pairs;
};

// One step of an undo script: S rebind to the text, X remove, U undo, R redo; the result, what the alias resolves to afterwards, whether it is an alias,
// the two list depths and the change of the number of aliases against the start.
struct Step {
  char op;
  const char* text;
  bool ok;
  const char* resolved;
  bool has;
  int undo_depth;
  int redo_depth;
  int delta;
};

// A PGP text offered to the editor's Load: the lines wanted back as not applied, what the row's alias resolves to afterwards, whether it is an alias,
// and the number of aliases in the table.
struct LoadCase {
  const char* text;
  int bad;
  const char* resolved;
  bool has;
  int count;
};

struct RowCase {
  const char* row;
  const char* alias;
  const char* command;
  bool further;                      // the alias is in the further list (not in the core list)
  std::vector<const char*> variants;  // the alias in three letter-case spellings
  std::vector<const char*> nonalias;
  std::vector<std::pair<const char*, const char*>> accept;  // command text offered, canonical spelling wanted
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

}  // namespace fam_censushundredfour
