// Data types of the ghgeom family (generated tables in data/fam_ghgeom_data.h; see tools/xo/family_harness/gen_ghgeom.py).
// Plain data only: no flow-engine type appears here, so the table compiles anywhere; the runner is in fam_ghgeom_support.h.
#pragma once

#include <limits>
#include <vector>

namespace fam_ghgeom {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// One datum. Kind letter k: n number, i integer, p point, v vector (x, y, z), l plane (v = origin xyz, X axis xyz, Y axis xyz),
// t text (s), c polyline curve of degree 1 (v = vertex coordinates in groups of three), q curve of degree 2 (v = three control points).
struct GhItem {
  char k;
  double x, y, z;
  std::vector<double> v;
  const char* s = "";  // text of a t datum
};
// The items on input or output port number `port`, in order.
struct GhPort {
  int port;
  std::vector<GhItem> items;
};
// One table case: the component `node` is fed the items `in` (an input port not listed holds its palette default; a listed port with no
// items is wired to nothing); it must give exactly the items `out` on every output port (an output port with no items is listed empty),
// or, when `refuse` is set, must flag an error and give no output at all.
struct GhCase {
  const char* label;
  int group;
  const char* node;
  double tol;
  bool refuse;
  std::vector<GhPort> in;
  std::vector<GhPort> out;
  int nin;   // the number of input ports the component must have
  int nout;  // the number of output ports the component must have
};

}  // namespace fam_ghgeom
