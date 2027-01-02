// SQ17 bim: structural closed forms (rebar set custom spacing).
#include <cmath>
#include <vector>

#include "dino8/kernel/struct_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-REVIT-STRUCT-0062, the custom-spacing rule (the other five rules are pinned by extra::StructRebarLayoutRules):
// "Bars in a set follow a layout rule: ... custom formula spacing ...". A custom layout is a list of groups (number of gaps, gap size) laid out one after the
// other from the first bar; the bars stop after the last group and the whole pattern must fit within the array length.
// Groups {3 @ 0.1, 2 @ 0.2}: bar centres at 0, 0.1, 0.2, 0.3, 0.5, 0.7 (running sums): 6 bars, span 0.7, mean spacing 0.7/5 = 0.14. Reversed groups {2 @ 0.2, 3 @ 0.1}: 0, 0.2, 0.4,
// 0.5, 0.6, 0.7 (the order matters). {10 @ 0.15} equals number-with-spacing for 11 bars: span 1.5. One group of one gap {1 @ 0.25}: 2 bars. Fits: array length 0.7 exactly passes,
// 0.69 does not. Refused: no groups, a group of 0 gaps, a zero or negative gap, a negative array length.
D8_EXTRA_TEST(Sq17RebarCustomSpacingLayout) {
  BarLayoutInput in;
  in.rule = BarLayoutRule::CustomSpacing;
  in.array_length = 1.0;
  in.groups = {{3, 0.1}, {2, 0.2}};
  BarLayout l = ComputeBarLayout(in);
  const double expect[6] = {0.0, 0.1, 0.2, 0.3, 0.5, 0.7};
  bool pos = l.ok && l.positions.size() == 6;
  for (size_t i = 0; pos && i < 6; ++i) pos = Near(l.positions[i], expect[i], 1e-12);
  d8test::Check(pos && l.count == 6 && Near(l.span, 0.7, 1e-12) && Near(l.spacing, 0.14, 1e-12), "custom spacing: 3 gaps of 0.1 then 2 of 0.2 give 6 bars at 0, 0.1, 0.2, 0.3, 0.5, 0.7");
  in.groups = {{2, 0.2}, {3, 0.1}};
  l = ComputeBarLayout(in);
  const double expect2[6] = {0.0, 0.2, 0.4, 0.5, 0.6, 0.7};
  bool pos2 = l.ok && l.positions.size() == 6;
  for (size_t i = 0; pos2 && i < 6; ++i) pos2 = Near(l.positions[i], expect2[i], 1e-12);
  d8test::Check(pos2 && Near(l.span, 0.7, 1e-12), "custom spacing: the order of the groups matters (0.2 gaps first)");
  in.groups = {{10, 0.15}};
  in.array_length = 1.5;
  l = ComputeBarLayout(in);
  BarLayoutInput nw;
  nw.rule = BarLayoutRule::NumberWithSpacing;
  nw.number = 11;
  nw.spacing = 0.15;
  const BarLayout w = ComputeBarLayout(nw);
  d8test::Check(l.ok && l.count == 11 && w.count == l.count && Near(l.span, 1.5, 1e-12) && Near(w.span, l.span, 1e-12) && Near(l.spacing, 0.15, 1e-12), "custom spacing: one group of 10 gaps of 0.15 is the same layout as 11 bars at 0.15 (span 1.5)");
  in.groups = {{1, 0.25}};
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 2 && Near(l.span, 0.25) && l.positions.size() == 2 && l.positions[0] == 0.0 && Near(l.positions[1], 0.25), "custom spacing: one gap makes two bars");
  in.groups = {{3, 0.1}, {2, 0.2}};
  in.array_length = 0.7;
  d8test::Check(ComputeBarLayout(in).ok && ComputeBarLayout(in).count == 6, "custom spacing: a pattern that exactly fills the array length fits");
  in.array_length = 0.7 - 1e-7;
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a pattern 1e-7 longer than the array length is refused");
  in.array_length = 0.69;
  d8test::Check(!ComputeBarLayout(in).ok && ComputeBarLayout(in).count == 0, "custom spacing: a pattern longer than the array length is refused");
  in.array_length = 5.0;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 6 && Near(l.span, 0.7, 1e-12), "custom spacing: a shorter pattern in a longer array stops after the last group");
  in.array_length = 1.0;
  in.groups = {};
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: no groups is refused");
  in.groups = {{3, 0.1}, {0, 0.2}};
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a group of 0 gaps is refused");
  in.groups = {{3, 0.1}, {-1, 0.2}};
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a group of negative gaps is refused");
  in.groups = {{3, 0.0}};
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a zero gap is refused");
  in.groups = {{3, -0.1}};
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a negative gap is refused");
  in.groups = {{3, 0.1}};
  in.array_length = -1.0;
  d8test::Check(!ComputeBarLayout(in).ok, "custom spacing: a negative array length is refused");
  // the five other rules are still available and unaffected
  in = BarLayoutInput();
  in.rule = BarLayoutRule::FixedNumber;
  in.number = 7;
  in.array_length = 3.0;
  d8test::Check(ComputeBarLayout(in).count == 7 && ComputeBarLayout(in).positions.empty(), "custom spacing: other rules do not report custom positions");
}

// D8-REVIT-STRUCT-0062, boundaries of the other five rules (their interior cases are in extra::StructRebarLayoutRules): a count of 1 is valid where it makes sense, a
// count of 0 is not, a zero array length is one bar, and a short array fits one bar without dividing by zero.
// Fixed number 1 over 3.0: 1 bar, spacing 0, span 0; fixed number 2 over 3.0: spacing 3.0 (one gap); number with spacing 1 at 0.15: 1 bar, span 0, number 0 refused;
// maximum spacing 0.2 over a zero length: ceil(0) + 1 = 1 bar, spacing 0; minimum clear spacing 0.05 for d 0.016 over 0.05 (shorter than the pitch 0.066): 1 bar, spacing 0.
D8_EXTRA_TEST(Sq17RebarLayoutBoundaryCases) {
  BarLayoutInput in;
  in.rule = BarLayoutRule::FixedNumber;
  in.number = 1;
  in.array_length = 3.0;
  BarLayout l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 1 && l.spacing == 0.0 && l.span == 0.0, "rebar layout: a fixed number of 1 is one bar with no spacing");
  in.number = 2;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 2 && Near(l.spacing, 3.0) && Near(l.span, 3.0), "rebar layout: a fixed number of 2 over 3.0 has one gap of 3.0");
  in.array_length = -1.0;
  d8test::Check(!ComputeBarLayout(in).ok, "rebar layout: a negative array length is refused");
  in.rule = BarLayoutRule::NumberWithSpacing;
  in.number = 1;
  in.spacing = 0.15;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 1 && l.span == 0.0 && Near(l.spacing, 0.15), "rebar layout: one bar at a spacing of 0.15 has span 0");
  in.number = 0;
  d8test::Check(!ComputeBarLayout(in).ok, "rebar layout: number with spacing needs at least one bar");
  in.number = 3;
  in.spacing = 0.0;
  d8test::Check(!ComputeBarLayout(in).ok, "rebar layout: number with spacing needs a positive spacing");
  in.rule = BarLayoutRule::MaximumSpacing;
  in.spacing = 0.2;
  in.array_length = 0.0;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 1 && l.spacing == 0.0 && l.span == 0.0, "rebar layout: a maximum spacing over a zero length is one bar");
  in.rule = BarLayoutRule::MinimumClearSpacing;
  in.bar_diameter = 0.016;
  in.min_clear = 0.05;
  in.array_length = 0.05;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 1 && l.spacing == 0.0 && l.span == 0.0, "rebar layout: an array shorter than the bar pitch holds one bar");
  in.array_length = 0.066;
  l = ComputeBarLayout(in);
  d8test::Check(l.ok && l.count == 2 && Near(l.spacing, 0.066, 1e-12), "rebar layout: an array exactly one pitch long holds two bars");
  in.bar_diameter = 0.0;
  in.min_clear = 0.0;
  d8test::Check(!ComputeBarLayout(in).ok, "rebar layout: a zero pitch is refused");
}
