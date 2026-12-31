// Case types of the census69 family (collaboration and project-session models). Namespace fam_censussixtynine only; the generated
// tables in data/fam_censussixtynine_data.h use these types.
#pragma once

#include <vector>

namespace fam_censussixtynine {

// One command of a script (fields separated by |), whether it succeeds, and the exact text wanted back (the result, or the refusal message).
struct Step {
  const char* cmd;
  bool ok;
  const char* want;
};

struct Scenario {
  const char* id;
  std::vector<Step> steps;
};

}  // namespace fam_censussixtynine
