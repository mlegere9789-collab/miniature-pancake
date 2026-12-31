// Case types of the census95 family (typed animation, rigging, constraint, physics and particle settings). Namespace fam_censusninetyfive only; the generated tables in
// data/fam_censusninetyfive_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusninetyfive {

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

// A strip blend case: base value, strip value, the influence text typed into the setting, and the blended value wanted (exactly representable).
struct BlendCase {
  double base;
  double strip;
  const char* influence;
  double want;
};

// A repeated strip case: action length in frames, the repeat text typed into the setting, and the strip length wanted (exactly representable).
struct RepeatCase {
  double length;
  const char* repeat;
  double want;
};

// A stepped bake case: first and last frame, the step text typed into the setting, and the number of keys wanted.
struct BakeCase {
  int first;
  int last;
  const char* step;
  int keys;
};

// A direct call of the bake count with a whole number step: first and last frame, the step, and the number of keys wanted.
struct BakeDirect {
  int first;
  int last;
  int step;
  int keys;
};

struct RowCase {
  const char* row;
  const char* key;
  char kind;
  const char* def;
  const char* token;  // the word a choice row stands for ("" when none)
  std::vector<const char*> words;  // a choice row: the declared word list in order (empty for other kinds)
  std::vector<std::pair<const char*, const char*>> accept;  // text offered, canonical spelling wanted
  std::vector<std::string> refuse;  // texts offered that must be refused (a std::string so that an embedded NUL byte survives)
  std::vector<Step> script;
  std::vector<LoadCase> loads;
};

}  // namespace fam_censusninetyfive
