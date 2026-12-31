// Case types of the census56 family (typed settings model and its closed-form effects).
// Namespace fam_censusfiftysix only; the generated tables in data/fam_censusfiftysix_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusfiftysix {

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

// Two numbers in, one number out (reflectance, microfacet width, refraction angle). The setting text is fed through the store before the call.
struct ScalarCase {
  const char* label;
  const char* setting_text;
  double other;
  double want;
};

// An opacity text from the store, a surface value, a background value and the composited value.
struct OverCase {
  const char* label;
  const char* setting_text;
  double surface;
  double background;
  double want;
};

// The whole-number reader: text, whether it is read, and the number.
struct ParseCase {
  const char* text;
  bool ok;
  long value;
};

}  // namespace fam_censusfiftysix
