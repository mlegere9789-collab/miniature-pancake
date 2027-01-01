// Case types of the census110 family (Grasshopper list, tree, number, calendar and colour components). Namespace fam_censusonehundredten only.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/gh_censusonehundredten.h"

namespace fam_censusonehundredten {

using Items = std::vector<std::string>;
using dino8::kernel::gh_censusonehundredten::Branch;
using dino8::kernel::gh_censusonehundredten::Item;
using dino8::kernel::gh_censusonehundredten::Tree;

// One case of a flat row: numbers are written with 17 significant digits and read back exactly; a refused case has no expectation except that the outputs stay untouched.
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
struct TreeCase {
  const char* label;
  const char* clause;
  Tree source;
  Tree guide;
  bool flag1;
  bool flag2;
  bool refuse;
  Tree want;
};

inline Item I(const char* s) { return Item(std::string(s)); }
inline Item I(const std::string& s) { return Item(s); }
inline Item N() { return Item(); }
inline Branch B(std::vector<int> path, std::vector<Item> items) { return Branch{std::move(path), std::move(items)}; }

}  // namespace fam_censusonehundredten
