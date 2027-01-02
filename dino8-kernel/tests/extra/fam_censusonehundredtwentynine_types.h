// Case types of the census129 family (nineteen Grasshopper census rows). Namespace fam_censusonehundredtwentynine only.
#pragma once

#include <string>
#include <vector>

namespace fam_censusonehundredtwentynine {

// One numeric case: the input numbers, the expected message (empty when the call must work) and the expected result numbers.
// tol >= 0 is an absolute tolerance (0 = exact); tol < 0 is a relative one, |got - want| <= |tol| * |want|.
struct Case {
  const char* label;
  const char* clause;
  std::vector<double> in;
  const char* err;
  std::vector<double> want;
  double tol;
};

struct TextCase {
  const char* label;
  const char* clause;
  std::string word;
  const char* err;
  int want;
};

enum class AreaMode { kNone, kPolygon, kQuad, kTriangle, kDiamond, kStaggered };

}  // namespace fam_censusonehundredtwentynine
