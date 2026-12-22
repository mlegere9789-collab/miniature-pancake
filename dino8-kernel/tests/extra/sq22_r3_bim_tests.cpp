// SQ22 r3 test repair for structural rows on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-REVIT-STRUCT-0077 Staggered splices. The earlier test used sets of two to four bars only. A set of ONE bar is a valid splice set: there is no neighbour to stagger against, so
// the lap sits at the setting (or at its own position), whichever the pattern; the stagger length is still lap x multiplier (a property of the splice type, not of the number of bars).
// Worked by hand: bar 6.0 m, lap 0.5, multiplier 0.4 -> stagger 0.5 x 0.4 = 0.2; one bar at base 1.0 -> position 1.0 (bar index 0 is shifted by 0 x stagger).
// Three bars progressive: 1.0, 1.2, 1.4 (k x 0.2); alternating: 1.0, 1.2, 1.0 (k mod 2 = 0, 1, 0).
// Five bars alternating, which tells k mod 2 from k mod 3 and from "k is odd": 1.0, 1.2, 1.0, 1.2, 1.0.
#include <cmath>
#include <map>
#include <vector>

#include "dino8/kernel/sq21_bim_struct.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq21;
bool Same(const std::vector<double>& a, const std::vector<double>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::fabs(a[i] - b[i]) > 1e-12) return false;
  return true;
}
}  // namespace

D8_EXTRA_TEST(Sq22R3SpliceSetOfOneBarAndLongerAlternation) {
  SpliceSetInput in;
  in.bars = 1; in.bar_length = 6.0; in.lap_length = 0.5; in.stagger_multiplier = 0.4; in.base_position = 1.0;
  for (StaggerPattern pat : {StaggerPattern::Alternating, StaggerPattern::Progressive}) {
    in.pattern = pat;
    const SplicePlacement p = PlaceSplices(in);
    d8test::Check(p.ok && Same(p.position, {1.0}) && std::fabs(p.stagger - 0.2) < 1e-12, "one bar: the lap sits at the setting, the stagger is still lap x multiplier (0.2)");
  }
  in.position_override[0] = 3.0;
  {
    const SplicePlacement p = PlaceSplices(in);
    d8test::Check(p.ok && Same(p.position, {3.0}), "one bar with its own position 3.0");
  }
  in.position_override.clear();

  in.bars = 3;
  in.pattern = StaggerPattern::Progressive;
  d8test::Check(Same(PlaceSplices(in).position, {1.0, 1.2, 1.4}), "three bars progressive: 1.0 1.2 1.4");
  in.pattern = StaggerPattern::Alternating;
  d8test::Check(Same(PlaceSplices(in).position, {1.0, 1.2, 1.0}), "three bars alternating: 1.0 1.2 1.0");
  in.bars = 5;
  d8test::Check(Same(PlaceSplices(in).position, {1.0, 1.2, 1.0, 1.2, 1.0}), "five bars alternating: 1.0 1.2 1.0 1.2 1.0");
  in.pattern = StaggerPattern::Progressive;
  d8test::Check(Same(PlaceSplices(in).position, {1.0, 1.2, 1.4, 1.6, 1.8}), "five bars progressive: 1.0 1.2 1.4 1.6 1.8");

  // the failure leaves no half-filled answer
  SpliceSetInput bad = in;
  bad.bar_length = 1.55;  // the first lap 1.0 + 0.5 = 1.5 fits, the second 1.2 + 0.5 = 1.7 does not
  const SplicePlacement q = PlaceSplices(bad);
  d8test::Check(!q.ok && q.position.empty() && q.stagger == 0.0, "a refused set has no positions and no stagger");
}
