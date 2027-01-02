// Data types of the grasshopperflow family (generated tables in data/fam_grasshopperflow_data.h; see tools/xo/family_harness/gen_grasshopperflow.py).
// Plain data only: no flow-engine type appears here, so the table compiles anywhere; the runner is in fam_grasshopperflow_support.h.
#pragma once

#include <limits>
#include <vector>

namespace fam_grasshopperflow {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// One datum: kind letter n (number), i (integer), b (boolean), t (text), p (point), v (vector); x, y, z carry the numbers (x only for n, i, b); s the text.
struct GhItem {
  char k;
  double x, y, z;
  const char* s;
};
// The items of one branch of a data tree, with the branch path as integers.
struct GhBranch {
  std::vector<int> path;
  std::vector<GhItem> items;
};
// A data tree on input or output port number `port`.
struct GhPort {
  int port;
  std::vector<GhBranch> data;
};
// One table case: the component `node` is fed the trees `in`; it must give exactly the trees `out` on every output port (an output port with
// no items is listed with no branches), or, when `refuse` is set, must flag an error and give no output at all.
struct GhCase {
  const char* label;
  int group;
  const char* node;
  double tol;
  bool refuse;
  std::vector<GhPort> in;
  std::vector<GhPort> out;
  int nin;     // the number of input ports the component must have
  bool help;   // the component must carry help text
};

}  // namespace fam_grasshopperflow
