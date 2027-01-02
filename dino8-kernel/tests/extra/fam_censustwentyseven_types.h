// Data types of the census27 family (selection and channel-state operations of the animation editors in the kernel's own model); see
// tools/xo/family_harness/gen_censustwentyseven.py.
#pragma once

#include <vector>

namespace fam_censustwentyseven {

struct KeyRec {
  double x, y;
  int sel;
};

// group: clause group c1 main, c2 edge and mode cases, c3 refused input. p: the operation's numeric arguments. expect: the expected selected flags per curve.
struct KCase {
  const char* label;
  const char* group;
  std::vector<std::vector<KeyRec>> curves;
  std::vector<double> p;
  std::vector<std::vector<int>> expect;
  bool refused;
};

struct ChanRec {
  int id, kind, group;
  const char* name;
  int sel, exp, vis, lock, mute;
};

struct CCase {
  const char* label;
  const char* group;
  std::vector<ChanRec> chans;
  std::vector<double> p;
  const char* s;
  std::vector<ChanRec> expect;
  bool refused;
};

}  // namespace fam_censustwentyseven
