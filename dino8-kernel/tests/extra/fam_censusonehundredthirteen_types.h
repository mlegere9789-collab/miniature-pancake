// Case types of the census113 family (typed modifier, constraint and stack parameter settings). Namespace fam_censusonehundredthirteen only; the generated tables in
// data/fam_censusonehundredthirteen_data.h use these types.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fam_censusonehundredthirteen {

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

// A blend case: base value, target value, the influence text typed into the setting, and the blended value wanted (exactly representable).
struct BlendCase {
  double base;
  double target;
  const char* influence;
  double want;
};

// A stepped frame case: the frame, the step text typed into the setting, and the frame held wanted (exactly representable).
struct StepCase {
  double frame;
  const char* step;
  double want;
};

// A coefficient count case: the order text typed into the setting, and the number of coefficients wanted.
struct CoefCase {
  const char* order;
  int count;
};

// A direct call of the stepped frame with a step the setting can never hold (not above 0): the frame, the step, and the frame wanted back.
struct StepDirect {
  double frame;
  double step;
  double want;
};

// A direct call of the coefficient count with an order the setting can never hold (below 1): the order and the count wanted.
struct CoefDirect {
  int order;
  int count;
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

}  // namespace fam_censusonehundredthirteen
