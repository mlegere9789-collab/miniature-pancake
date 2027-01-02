// Case types of the census78 family (typed settings model and its closed-form effects).
// Namespace fam_censusseventyeight only; the generated tables in data/fam_censusseventyeight_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusseventyeight {

// One valid input and the canonical text the store must hold after accepting it.
struct Sample {
  const char* in;
  const char* canon;
};

// What the Python oracle says about one setting: its declared facts, accepted inputs (the first two canon values differ from each other and from
// the default) and refused inputs.
struct KeyCase {
  const char* key;
  int kind;
  double lo;
  double hi;
  bool lo_excl;
  bool hi_excl;
  const char* choices;
  const char* def;
  std::vector<Sample> valid;
  std::vector<const char*> invalid;
};

// One word of a Choice setting, a start word different from it, and spellings that must be refused.
struct ValueCase {
  const char* key;
  const char* value;
  const char* start;
  std::vector<const char*> near_miss;
};

// Two numbers in, one number out (contour spacing, swept angle, surface point count). The setting text is fed through the store before the call.
struct ScalarCase {
  const char* label;
  const char* setting_text;
  double other;
  double want;
};

// One visibility flag: its group, the word it is flipped to (the opposite of its default), the members of the group in table order, the visible
// list at the defaults and the visible list after the flip (Python oracle).
struct VisibleCase {
  const char* key;
  const char* group;
  const char* flipped;
  std::vector<const char*> members;
  std::vector<const char*> base;
  std::vector<const char*> after;
};

// A group and its visible list at the defaults.
struct GroupCase {
  const char* group;
  std::vector<const char*> defaults;
};

// The whole-number reader: text, whether it is read, and the number.
struct ParseCase {
  const char* text;
  bool ok;
  long value;
};

// Numbers in, numbers out (typed points, box picks, zoom, nudge, sublayer depth). The setting text is stored first; its stored value is handed to the
// function with the input numbers.
struct NumCase {
  const char* label;
  const char* setting_text;
  std::vector<double> in;
  std::vector<double> want;
};

// A layer name and a filter text against the stored mode word of the filter setting.
struct MatchCase {
  const char* label;
  const char* setting_text;
  const char* name;
  const char* pattern;
  bool want;
};

}  // namespace fam_censusseventyeight
