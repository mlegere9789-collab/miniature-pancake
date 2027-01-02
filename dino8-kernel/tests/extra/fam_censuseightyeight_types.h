// Case types of the census88 family (command prompt model: result words and getters).
// Namespace fam_censuseightyeight only; the generated tables in data/fam_censuseightyeight_data.h use these types.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace fam_censuseightyeight {

struct NumDecl {
  bool whole;
  double lo;
  double hi;
  bool lo_excl;
  bool has_def;
  double def;
};

struct TextDecl {
  std::size_t max_len;
  bool has_def;
  const char* def;
};

// A getter case: which spec (or word list), the typed entry and the expected result code, canonical text, message and chosen index.
struct GetCase {
  int spec;
  const char* in;
  int result;
  const char* text;
  const char* message;
  int index;
};

struct PointCase {
  double last[3];
  const char* in;
  int result;
  const char* text;
  const char* message;
};

struct ClassCase {
  const char* in;
  int entry;  // 0 empty, 1 cancel, 2 value
  const char* value;
};

struct ResultCase {
  const char* in;
  bool ok;
  int code;
};

// A number reader case: the text, whether it is read and the value read.
struct ReadCase {
  const char* in;
  bool ok;
  double value;
};

}  // namespace fam_censuseightyeight
