// Case type of the census33 family (Revit structural, building-services and analysis rows).
#pragma once

#include <string>
#include <vector>

namespace fam_revit_splitb {

// One table case: the function name, its numbers, whether it must be refused, and the expected numbers.
// tol < 0 means relative (|got - want| <= -tol * |want| + 1e-14), tol >= 0 means absolute.
struct CalcCase {
  const char* row;
  const char* clause;
  const char* label;
  const char* fn;
  std::vector<double> in;
  bool refuse;
  std::vector<double> want;
  double tol;
};

}  // namespace fam_revit_splitb
