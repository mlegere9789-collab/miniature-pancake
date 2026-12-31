// Case types of the census62 family (scene operators with document-state effect). Namespace fam_censussixtytwo only; the generated tables in
// data/fam_censussixtytwo_data.h use these types.
#pragma once

#include <vector>

namespace fam_censussixtytwo {

struct DeclaredCreate {
  const char* op;
  const char* kind;
  const char* base;
};

struct DeclaredMod {
  const char* id;
  const char* label;
  const char* kinds;  // comma separated
};

}  // namespace fam_censussixtytwo
