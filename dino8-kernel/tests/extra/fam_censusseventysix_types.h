// Case types of the census76 family (view, model-info, preference and style options, camera views and histories, style sets).
// Namespace fam_censusseventysix only; the generated tables in data/fam_censusseventysix_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusseventysix {

// An option the table declares: its key, the kind letter (b switch, c word list, i whole number, r real, k colour, t text) and the canonical default.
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

// An options text offered to Load, the number of lines wanted back as not applied, and the value of the key afterwards.
struct LoadCase {
  const char* text;
  int bad;
  const char* value;
};

struct KeyCase {
  const char* key;
  char kind;
  const char* def;
  const char* alt_text;   // a text that is accepted and differs from the default
  const char* alt_value;  // its canonical spelling
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<const char*> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

// One Register row of the option kind: a group of options, the group name, a key of another group and a canonical alternative for it.
struct OptionRow {
  const char* row;
  const char* group;
  char kind;  // 'o' full option row, 'r' group reset row
  std::vector<KeyCase> keys;
  const char* other_key;
  const char* other_alt;
};

struct ViewVec {
  const char* name;
  double dir[3];
  double up[3];
  bool parallel;  // the projection the view forces when it is Iso (true), else false
};

struct ViewCase {
  const char* row;
  const char* view;
  std::vector<ViewVec> all;  // the oracle's seven views
};

struct HStep {
  char op;  // V visit, P previous, N next
  const char* name;
  bool par;
  bool ok;
  int count;
  int pos;
  const char* cur;  // name of the current view, empty when none
  bool curp;        // projection flag of the current view
};

struct HistoryCase {
  const char* row;
  std::vector<HStep> steps;
};

struct SStep {
  char op;  // O option, C create, U update, S select, M mix, A assign scene, P purge, Z option undo, Y option redo
  const char* a;
  const char* b;
  bool ok;
  int count;
  const char* names;
  const char* current;
  const char* scenes;
  const char* probe;
  int undo_depth;
};

struct StyleCase {
  const char* row;
  std::vector<SStep> steps;
};

}  // namespace fam_censusseventysix
