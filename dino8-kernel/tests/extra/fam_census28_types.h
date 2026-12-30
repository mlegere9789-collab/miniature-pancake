// Case types of the census28 family (AutoCAD 2D geometry rows). Namespace fam_census28 only; the generated tables in data/fam_census28_data.h use these types.
#pragma once

#include <limits>
#include <vector>

namespace fam_census28 {

// One numeric case: the clause group it pins, a label, the input numbers (layout per check function), the expected numbers from the Python oracle and the tolerance
// (relative or absolute, whichever is larger).
struct NumCase {
  const char* clause;
  const char* label;
  std::vector<double> a;
  std::vector<double> want;
  double tol;
};

// One drawing-units display case: the settings, a length or an angle in degrees, and the expected text.
struct UnitCase {
  const char* clause;
  const char* label;
  int lunits;
  int luprec;
  int aunits;
  int auprec;
  int angdir;
  int unitmode;
  double angbase_deg;
  int is_angle;
  double value;
  const char* text;
};

}  // namespace fam_census28
