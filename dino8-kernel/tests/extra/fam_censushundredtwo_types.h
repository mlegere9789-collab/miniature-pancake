// Case types of the census102 family (closed-form editing operations). Namespace fam_censushundredtwo only; the generated tables in
// data/fam_censushundredtwo_data.h use these types.
#pragma once

#include <vector>

namespace fam_censushundredtwo {

// One offered input: the numbers given, whether the operation accepts them, the result wanted, and (when meaningful) a second input made from
// the result with the result wanted for it (in2 empty when there is none).
struct Case {
  std::vector<double> in;
  bool ok;
  std::vector<double> out;
  std::vector<double> in2;
  std::vector<double> out2;
  bool exact;  // every number is a small dyadic rational: the result must equal the oracle bit for bit
};

struct RowCase {
  const char* row;
  const char* op;
  std::vector<Case> cases;
};

}  // namespace fam_censushundredtwo
