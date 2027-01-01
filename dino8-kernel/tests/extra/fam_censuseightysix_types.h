// Case types of the census86 family (plot, layout and viewport models). Namespace fam_censuseightysix only; the generated tables in
// data/fam_censuseightysix_data.h use these types.
#pragma once

#include <vector>

namespace fam_censuseightysix {

// One step of a scenario: the operation, up to five arguments and the wanted outcome.
//   want "OK"        the operation succeeds
//   want "OK=text"   it succeeds and gives exactly text
//   want "ERR=text"  it is refused and its message contains text
//   want "NO"        it reports false (nothing to undo or redo)
struct Step {
  const char* op;
  const char* a;
  const char* b;
  const char* c;
  const char* d;
  const char* want;
};

// A scenario of one clause of one Register row; every scenario starts from a new model of each kind.
struct Scenario {
  const char* row;
  const char* clause;
  const char* label;
  std::vector<Step> steps;
};

}  // namespace fam_censuseightysix
