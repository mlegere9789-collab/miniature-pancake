// Case types of the census90 family (typed render quality settings). Namespace fam_censusninety only; the generated tables in
// data/fam_censusninety_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusninety {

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

// A time limit case: seconds elapsed, the limit text typed into the setting, and whether rendering must stop.
struct TimeCase {
  double elapsed;
  const char* limit;
  bool stops;
};

// A film padding case: width, height, the overscan percent text typed into the setting, and the padded size wanted.
struct PadCase {
  int width;
  int height;
  const char* percent;
  int padded_width;
  int padded_height;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  const char* token;  // the word a choice row stands for ("" when none)
  std::vector<const char*> words;  // a choice row: the declared word list in order (empty for other kinds)
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<const char*> refuse;
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

}  // namespace fam_censusninety
