// Case types of the census165 family (typed model settings). Namespace fam_censusonehundredsixtyfive only; the generated tables in
// data/fam_censusonehundredsixtyfive_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusonehundredsixtyfive {

// A setting the table declares: its key, the kind letter (b switch, c word list, i whole number, r real, k colour, t text) and the canonical default.
struct Declared {
  const char* key;
  char kind;
  const char* def;
  const char* desc;  // the wanted one-line rule text of the setting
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

// One step of a reset script: op S set the text, O reset one setting, A reset all, U undo, R redo; who K the row's key, O the neighbouring key, N an undeclared key;
// whether it reports true, how many settings a reset of all changed, the values of the two keys afterwards, the two list depths and the changed listing afterwards.
struct ResetStep {
  char op;
  char who;
  const char* text;
  bool ok;
  int count;
  const char* value_key;
  const char* value_other;
  int undo_depth;
  int redo_depth;
  const char* changed;
};

// A settings text loaded, then a reset of the key, a reset of all and undo of both: lines not applied, the changed listing after the load, after the reset of the key,
// the count of the reset of all, the undo depths after the two resets and the changed listing after all undos.
struct ResetLoad {
  const char* text;
  int bad;
  const char* changed_loaded;
  const char* changed_after_one;
  int all_count;
  int depth_one;
  int depth_all;
  const char* changed_undone;
};

// A reset of all with three or more changed settings: the settings to change (key, text to offer, canonical value wanted), then the changed listing
// and the saved text of that state. The name is the first key of a run of three neighbouring settings, or "*" for the sweep over every setting.
struct ManyItem {
  const char* key;
  const char* text;
  const char* canon;
};
struct ManyCase {
  const char* name;
  std::vector<ManyItem> items;
  const char* changed;
  const char* saved;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  std::vector<const char*> words;  // the declared words of a choice row in order (empty for other kinds)
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<std::string> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
  const char* desc;         // the wanted rule text of the key
  const char* other_key;    // the neighbouring row's key, changed next to this one in the scripts
  const char* other_text;   // an accepted non-default text of the other key
  const char* other_canon;  // its canonical spelling
  std::vector<ResetStep> reset_script;
  std::vector<ResetLoad> reset_loads;
};

}  // namespace fam_censusonehundredsixtyfive
