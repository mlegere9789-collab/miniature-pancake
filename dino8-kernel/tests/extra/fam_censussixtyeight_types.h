// Case types of the census68 family (typed model settings). Namespace fam_censussixtyeight only; the generated tables in
// data/fam_censussixtyeight_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censussixtyeight {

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

// Sensor width and focal length (as numbers and as the text a person types) and the field of view in degrees wanted from them (computed by the oracle).
struct FovCase {
  double sensor;
  double focal;
  const char* sensor_text;
  const char* focal_text;
  double degrees;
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

}  // namespace fam_censussixtyeight
