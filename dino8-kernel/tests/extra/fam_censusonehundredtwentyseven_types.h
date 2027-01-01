// Case types of the census127 family (Grasshopper unit, climate, daylight, energy-model, geometry and data components). Namespace fam_censusonehundredtwentyseven only.
#pragma once

#include <string>
#include <vector>

namespace fam_censusonehundredtwentyseven {

using Items = std::vector<std::string>;

// One case: numbers are written with 17 significant digits and read back exactly; a refused case has no expectation except that the outputs stay untouched.
// tol: 0 exact, above 0 absolute, below 0 relative (|got - want| <= -tol |want|).
struct Case {
  const char* label;
  const char* clause;
  Items in;
  Items in2;
  Items in3;
  bool refuse;
  Items want;
  Items want2;
  double tol;
};

}  // namespace fam_censusonehundredtwentyseven
