// Case types of the census43 family (typed settings model and its closed-form effects).
// Namespace fam_censusfortythree only; the generated tables in data/fam_censusfortythree_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusfortythree {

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

// distance.display and distance.precision are set to the two texts, then the length in inches is formatted.
struct DistCase {
  const char* label;
  double inches;
  const char* mode;
  const char* precision;
  const char* want;
};

// Two numbers in, one number out (tolerance, exposure, gamma, taper). The setting text is fed through the store before the call.
struct ScalarCase {
  const char* label;
  const char* setting_text;
  double other;
  double want;
};

struct GridCase {
  const char* label;
  const char* divisions;
  long cells;
  long count;
  std::vector<long> major;
  std::vector<long> minor;
};

struct AngleCase {
  const char* label;
  const char* setting_text;
  double x;
  double y;
};

struct ListCase {
  const char* label;
  const char* setting_text;
  const char* canon;
  double want;
};

struct PixelCase {
  const char* label;
  const char* setting_text;
  long pixels;
};

// The whole-number reader: text, whether it is read, and the number.
struct ParseCase {
  const char* text;
  bool ok;
  long value;
};

struct PointCase {
  const char* label;
  const char* location;
  const char* target;
  double want;
};

}  // namespace fam_censusfortythree
