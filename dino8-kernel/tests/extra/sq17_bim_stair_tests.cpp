// SQ17 bim: stair type limits (maximum riser height, minimum run width). Expected values are worked out by hand in the comments.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq17_bim_stair.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-REVIT-CENSUS-0079 (narrowed): "stair type limit on the riser height". The type's maximum riser height decides the number of risers of a stair with a given total rise:
// the fewest equal risers none of which is higher than the maximum (a riser exactly at the maximum is allowed).
// Max 0.19: total rise 3.0 -> 3.0/0.19 = 15.79 -> 16 risers of 0.1875; 3.04 -> 16.0 exactly -> 16 risers of 0.19; 3.05 -> 16.05 -> 17 risers of 0.179412 (3.05/17); 0.19 -> 1 riser
// of 0.19; 0.1 -> 1 riser of 0.1 (0.526 rounds up to 1); max 0.15 and rise 2.7: 18 exactly -> 18 risers of 0.15; rise 2.71 -> 19 risers of 0.142632 (2.71/19); max 0.2, rise 4.0 -> 20
// risers of 0.2 (the quotient 20.000000000000004 is within 1e-9 of 20). Every layout has riser height at most the maximum and one fewer riser would exceed it.
// Refused: total rise 0 or negative, maximum 0 or negative.
D8_EXTRA_TEST(Sq17StairMaximumRiserHeight) {
  StairType t;
  t.max_riser_height = 0.19;
  RiserLayout r = LayoutRisers(t, 3.0);
  d8test::Check(r.ok && r.risers == 16 && Near(r.riser_height, 0.1875), "stair risers: a rise of 3.0 with at most 0.19 per riser needs 16 risers of 0.1875");
  r = LayoutRisers(t, 3.04);
  d8test::Check(r.ok && r.risers == 16 && Near(r.riser_height, 0.19, 1e-12), "stair risers: a rise of 3.04 is exactly 16 risers of 0.19 (a riser at the maximum is allowed)");
  r = LayoutRisers(t, 3.05);
  d8test::Check(r.ok && r.risers == 17 && Near(r.riser_height, 3.05 / 17.0, 1e-12), "stair risers: a rise of 3.05 needs 17 risers of 0.179412");
  r = LayoutRisers(t, 0.19);
  d8test::Check(r.ok && r.risers == 1 && Near(r.riser_height, 0.19), "stair risers: a rise equal to the maximum is one riser");
  r = LayoutRisers(t, 0.1);
  d8test::Check(r.ok && r.risers == 1 && Near(r.riser_height, 0.1), "stair risers: a rise below the maximum is one riser");
  r = LayoutRisers(t, 0.2);
  d8test::Check(r.ok && r.risers == 2 && Near(r.riser_height, 0.1), "stair risers: a rise of 0.2 just above the maximum needs 2 risers of 0.1");
  r = LayoutRisers(t, 3.04 + 1e-12);
  d8test::Check(r.ok && r.risers == 16, "stair risers: a rise 1e-12 above 16 x 0.19 still counts as 16 risers (rounding noise)");
  r = LayoutRisers(t, 3.04 + 1e-7);
  d8test::Check(r.ok && r.risers == 17, "stair risers: a rise 1e-7 above 16 x 0.19 needs a 17th riser");
  t.max_riser_height = 0.15;
  r = LayoutRisers(t, 2.7);
  d8test::Check(r.ok && r.risers == 18 && Near(r.riser_height, 0.15, 1e-12), "stair risers: 2.7 with at most 0.15 is 18 risers (the quotient is a whole number up to rounding)");
  r = LayoutRisers(t, 2.71);
  d8test::Check(r.ok && r.risers == 19 && Near(r.riser_height, 2.71 / 19.0, 1e-12), "stair risers: 2.71 with at most 0.15 needs 19 risers");
  t.max_riser_height = 0.2;
  r = LayoutRisers(t, 4.0);
  d8test::Check(r.ok && r.risers == 20 && Near(r.riser_height, 0.2, 1e-12), "stair risers: 4.0 with at most 0.2 is 20 risers of 0.2");
  bool tight = true;
  for (int i = 1; i <= 60; ++i) {
    const double rise = 0.137 * i, mx = 0.18;
    const RiserLayout q = LayoutRisers(StairType{mx, 1.0}, rise);
    int n = 1;
    while (rise / n > mx + 1e-9) ++n;  // trial loop: the fewest risers that are low enough
    tight = tight && q.ok && q.risers == n && q.riser_height <= mx + 1e-9;
  }
  d8test::Check(tight, "stair risers: 60 total rises from 0.137 to 8.22 agree with a trial loop for the fewest low-enough risers");
  d8test::Check(!LayoutRisers(t, 0.0).ok && !LayoutRisers(t, -3.0).ok && !LayoutRisers(t, 0.0).error.empty() && !LayoutRisers(StairType{0.0, 1.0}, 3.0).ok && !LayoutRisers(StairType{-0.19, 1.0}, 3.0).ok && LayoutRisers(t, 3.0).error.empty(), "stair risers: a total rise or a maximum riser height of zero or below is refused");
}

// D8-REVIT-CENSUS-0081 (narrowed): "stair type limit on width of stair runs". Every run must be at least the minimum run width; a run exactly as wide passes.
// Minimum 1.1: widths {1.2, 1.0, 1.1, 1.0999, 0.0, -1.0, 2.0} -> the runs with indices 1, 3, 4, 5 are narrower (1.1 itself and 1.2, 2.0 pass). No runs: none. Minimum 0.9: {1.0} passes, {0.89} fails.
D8_EXTRA_TEST(Sq17StairMinimumRunWidth) {
  StairType t;
  t.min_run_width = 1.1;
  d8test::Check(RunsBelowMinimumWidth(t, {1.2, 1.0, 1.1, 1.0999, 0.0, -1.0, 2.0}) == std::vector<int>({1, 3, 4, 5}), "stair run width: runs of 1.0, 1.0999, 0 and -1 are below a minimum of 1.1, a run of exactly 1.1 is not");
  d8test::Check(RunsBelowMinimumWidth(t, {}).empty() && RunsBelowMinimumWidth(t, {1.1}).empty() && RunsBelowMinimumWidth(t, {1.5, 1.6}).empty(), "stair run width: no runs, a run at the minimum and wide runs give no violation");
  d8test::Check(RunsBelowMinimumWidth(t, {1.0, 1.0}) == std::vector<int>({0, 1}) && RunsBelowMinimumWidth(t, {1.0989}) == std::vector<int>({0}), "stair run width: every narrow run is listed, in order");
  d8test::Check(RunsBelowMinimumWidth(t, {1.1 - 1e-12}).empty() && RunsBelowMinimumWidth(t, {1.1 - 1e-7}) == std::vector<int>({0}), "stair run width: 1e-12 under the minimum is rounding noise, 1e-7 under it is too narrow");
  t.min_run_width = 0.9;
  d8test::Check(RunsBelowMinimumWidth(t, {1.0}).empty() && RunsBelowMinimumWidth(t, {0.89}) == std::vector<int>({0}) && RunsBelowMinimumWidth(t, {0.9}).empty(), "stair run width: the limit is the type's own value (0.9)");
}
