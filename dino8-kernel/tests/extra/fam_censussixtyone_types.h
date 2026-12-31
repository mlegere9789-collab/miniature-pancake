// Case types of the census61 family (element document). Namespace fam_censussixtyone only; the generated tables in
// data/fam_censussixtyone_data.h use these types.
#pragma once

#include <vector>

namespace fam_censussixtyone {

// One script line and the whole document state expected after it (text computed by the Python model).
struct Step {
  const char* line;
  const char* want;
};

struct Case {
  const char* row;
  const char* clause;
  std::vector<Step> steps;
};

}  // namespace fam_censussixtyone
