// Case types of the census73 family (typed preferences and shortcut table). Namespace fam_censusseventythree only; the generated tables in
// data/fam_censusseventythree_data.h use these types.
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace fam_censusseventythree {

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


// One step of a shortcut script: op B bind (chord, command), X unbind (chord), U undo, R redo; whether it reports true, the (up to two)
// fragments a refusal message must contain, then table size, undo and redo depths after the step, a chord text to look up (and the command wanted)
// and the complete saved text wanted after the step.
struct SStep {
  char op;
  const char* chord;
  const char* command;
  bool ok;
  const char* has1;
  const char* has2;
  int count;
  int undo_depth;
  int redo_depth;
  const char* probe;
  const char* probe_value;
  const char* saved;
};

struct SPair {
  const char* a;
  const char* b;
};

struct SLoad {
  const char* text;
  int bad;
  const char* saved;
};

struct ShortRow {
  const char* row;
  const char* chord;    // canonical default chord
  const char* command;  // its default command
  const char* other;    // another declared command
  const char* alt;      // a canonical chord that is free by default
  std::vector<SPair> lookups;  // chord text, command it finds ("" for none)
  std::vector<SPair> accept;   // chord text, canonical spelling
  std::vector<const char*> refuse;
  std::vector<const char*> chords_of;
  std::vector<SStep> conflict, rebind, undo;
  const char* state_saved;   // saved text after: unbind chord, bind alt to other, bind chord to other
  const char* state2_saved;  // saved text after: unbind chord, bind alt to command (twice, two spellings)
  std::vector<SLoad> loads;
};

struct FilterCase {
  const char* query;
  std::vector<SPair> expected;
};

struct AssignedCase {
  const char* command;
  std::vector<const char*> chords;
};

struct TableCases {
  std::vector<SStep> add;
  std::vector<SLoad> loads;
  int pre_undo;
  const char* drop_text;
  const char* drop_saved;
  int drop_undo;
  int drop_redo;
  std::vector<FilterCase> filters, filters_after;
  std::vector<AssignedCase> assigned, assigned_after;
};

}  // namespace fam_censusseventythree
