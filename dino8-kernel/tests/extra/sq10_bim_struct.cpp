// Tests of include/dino8/kernel/struct_calc.h (src/struct_calc.cpp): reinforcement mass, the two bar layouts with a fixed number and with a number and
// a spacing, and the cut length of framing (Register rows D8-REVIT-STRUCT-0095, D8-REVIT-CENSUS-0170, D8-REVIT-CENSUS-0172, D8-REVIT-CENSUS-0164).
// Oracles: the nominal masses per metre of ribbed reinforcing bar of the product standards (ISO 6935-2 / EN 10080 table: 6 mm 0.222, 8 mm 0.395, 10 mm
// 0.617, 12 mm 0.888, 14 mm 1.21, 16 mm 1.58, 20 mm 2.47, 25 mm 3.85, 32 mm 6.31, 40 mm 9.86 kg/m, density 7850 kg/m3, three significant figures);
// pi d^2 / 4 x density worked out outside the code (16 mm: 1.578336149 kg/m; aluminium 2700 kg/m3: 0.542867211 kg/m); counting and spacing arithmetic.
#include <cmath>
#include <vector>

#include "dino8/kernel/struct_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-REVIT-STRUCT-0095 (narrowed in the Register): the mass of a rebar is its total length times the mass per unit length of its type; the mass per
// unit length of a plain round bar is pi d^2 / 4 x density (steel 7850 kg/m3 unless the type gives another density); a set of bars is the count times
// the bar mass; a length or count below zero, or a type without diameter or density, gives mass 0.
// 24 bars of 5.85 m of the 16 mm type: 24 x 5.85 x 1.578336149 = 221.5984 kg (with the table value 1.58: 221.832, within 0.11 %).
D8_EXTRA_TEST(Sq10StructRebarMassIsLengthTimesTypeMass) {
  const double d[10] = {6, 8, 10, 12, 14, 16, 20, 25, 32, 40};
  const double table[10] = {0.222, 0.395, 0.617, 0.888, 1.21, 1.58, 2.47, 3.85, 6.31, 9.86};
  bool tab = true;
  for (int i = 0; i < 10; ++i) tab = tab && Near(RebarMassPerLength(d[i] / 1000.0), table[i], 0.0026 * table[i] + 0.0005);
  d8test::Check(tab, "rebar type: pi d^2 / 4 x 7850 for 6 .. 40 mm agrees with the product standard table within 0.26 %");
  d8test::Check(Near(RebarMassPerLength(0.016), 1.578336149163512, 1e-12) && Near(RebarMassPerLength(0.016, 2700.0), 0.5428672105403162, 1e-12), "rebar type: 16 mm steel 1.578336 kg/m, the same bar in aluminium 0.542867 kg/m");
  d8test::Check(Near(RebarMassPerLength(0.020) / RebarMassPerLength(0.010), 4.0, 1e-12) && Near(RebarMassPerLength(0.016, 15700.0), 2.0 * RebarMassPerLength(0.016), 1e-12), "rebar type: mass per metre grows with the square of the diameter and in proportion to the density");
  d8test::Check(Near(RebarMass(5.85, RebarMassPerLength(0.016)), 5.85 * 1.578336149163512, 1e-12) && Near(RebarMass(5.85, RebarMassPerLength(0.016)), 9.2332665, 1e-6), "rebar: one 16 mm bar of 5.85 m weighs 9.2333 kg");
  d8test::Check(Near(RebarMass(10.0, 0.888), 8.88, 1e-12) && Near(RebarMass(0.5, 2.0), 1.0, 1e-15), "rebar: mass = total length x mass per metre of the type, 10 m of 0.888 kg/m is 8.88 kg");
  d8test::Check(Near(RebarSetMass(24, 5.85, RebarMassPerLength(0.016)), 221.5983953, 1e-6) && Near(RebarSetMass(24, 5.85, 1.58), 221.832, 1e-9), "set: 24 bars of 5.85 m, 221.598 kg (221.832 kg with the table value)");
  d8test::Check(Near(RebarSetMass(3, 2.0, 0.5), 3.0, 1e-15) && RebarSetMass(0, 5.0, 1.0) == 0.0 && Near(RebarSetMass(1, 7.0, 1.0), 7.0, 1e-15), "set: 3 bars of 2 m at 0.5 kg/m weigh 3 kg, no bars weigh 0, one bar its own mass");
  d8test::Check(RebarMass(-1.0, 1.5) == 0.0 && RebarMass(2.0, -1.5) == 0.0 && RebarSetMass(-3, 5.0, 1.0) == 0.0 && RebarSetMass(3, -5.0, 1.0) == 0.0 && RebarSetMass(3, 5.0, -1.0) == 0.0, "rebar: a negative length, count or mass per metre gives 0");
  d8test::Check(RebarMassPerLength(0.0) == 0.0 && RebarMassPerLength(-0.01) == 0.0 && RebarMassPerLength(0.016, 0.0) == 0.0 && RebarMassPerLength(0.016, -7850.0) == 0.0, "rebar type: no diameter or no density gives 0, never a negative mass");
  d8test::Check(RebarMass(0.0, 1.5) == 0.0 && RebarMass(5.0, 0.0) == 0.0, "rebar: no length or no mass per metre gives 0");
}

// D8-REVIT-CENSUS-0170 (narrowed): a rebar set with a fixed number of bars puts that many bars at equal centre spacing from the first to the last bar
// centre: spacing = array length / (number - 1), span = array length; one bar has no spacing; a number below 1 or a negative array length is refused.
// 7 bars over 3.0 m: 0.5 m; 2 bars over 1.2 m: 1.2 m; 3 bars over 0: all on one point; for 2 .. 50 bars the last centre is at the array length.
D8_EXTRA_TEST(Sq10StructRebarFixedNumberLayout) {
  auto fixed = [](int n, double len) {
    BarLayoutInput in;
    in.rule = BarLayoutRule::FixedNumber;
    in.number = n;
    in.array_length = len;
    return ComputeBarLayout(in);
  };
  const BarLayout a = fixed(7, 3.0);
  d8test::Check(a.ok && a.count == 7 && Near(a.spacing, 0.5, 1e-12) && Near(a.span, 3.0, 1e-12), "fixed number: 7 bars over 3.0 m are 0.5 m apart");
  const BarLayout b = fixed(2, 1.2);
  d8test::Check(b.ok && b.count == 2 && Near(b.spacing, 1.2, 1e-12) && Near(b.span, 1.2, 1e-12), "fixed number: 2 bars sit at the two ends, 1.2 m apart");
  const BarLayout c = fixed(1, 5.0);
  d8test::Check(c.ok && c.count == 1 && c.spacing == 0.0 && c.span == 0.0, "fixed number: one bar has no spacing and no span");
  const BarLayout z = fixed(3, 0.0);
  d8test::Check(z.ok && z.count == 3 && z.spacing == 0.0 && z.span == 0.0, "fixed number: zero array length puts the bars on one point");
  bool span = true;
  for (int n = 2; n <= 50; ++n) {
    const BarLayout l = fixed(n, 2.7);
    span = span && l.ok && l.count == n && Near(l.spacing * (n - 1), 2.7, 1e-12) && Near(l.span, 2.7, 1e-12);
  }
  d8test::Check(span, "fixed number: for 2 .. 50 bars the last centre is exactly at the array length");
  d8test::Check(!fixed(0, 3.0).ok && !fixed(-2, 3.0).ok && !fixed(5, -0.1).ok, "fixed number refused: zero or negative number, negative array length");
  const BarLayout r = fixed(0, 3.0);
  d8test::Check(r.count == 0 && r.spacing == 0.0 && r.span == 0.0, "fixed number: a refused layout has no bars");
  BarLayoutInput other;
  other.rule = BarLayoutRule::FixedNumber;
  other.number = 4;
  other.array_length = 3.0;
  other.spacing = 0.9;
  other.min_clear = 0.05;
  other.bar_diameter = 0.02;
  const BarLayout o = ComputeBarLayout(other);
  d8test::Check(o.ok && o.count == 4 && Near(o.spacing, 1.0, 1e-12), "fixed number: a spacing limit or clear-spacing value in the input does not change a fixed-number layout");
  BarLayoutInput single;
  single.rule = BarLayoutRule::Single;
  single.number = 9;
  d8test::Check(ComputeBarLayout(single).ok && ComputeBarLayout(single).count == 1, "single rule: always one bar, whatever number is typed");
  BarLayoutInput maxsp = other;
  maxsp.rule = BarLayoutRule::MaximumSpacing;
  const BarLayout ms = ComputeBarLayout(maxsp);
  d8test::Check(ms.ok && ms.count == 5 && Near(ms.spacing, 0.75, 1e-12) && Near(ms.span, 3.0, 1e-12), "negative control: the maximum-spacing rule on the same input gives 5 bars at 0.75 m (3.0 / 0.9 = 3.33 -> 4 gaps of 0.75), not the typed 4 at 1.0");
  maxsp.array_length = -1.0;
  d8test::Check(!ComputeBarLayout(maxsp).ok, "negative control: the maximum-spacing rule refuses a negative array length too");
}

// D8-REVIT-CENSUS-0172 (narrowed): a layout with a number of bars and a spacing has exactly that number of bars at exactly that centre spacing; the
// span is (number - 1) x spacing and the array length is not used; a number below 1 or a spacing that is 0 or negative is refused.
// 10 bars at 0.15: span 1.35; 3 bars at 0.25: 0.5; one bar: span 0.
D8_EXTRA_TEST(Sq10StructRebarNumberWithSpacingLayout) {
  auto nws = [](int n, double s, double len) {
    BarLayoutInput in;
    in.rule = BarLayoutRule::NumberWithSpacing;
    in.number = n;
    in.spacing = s;
    in.array_length = len;
    return ComputeBarLayout(in);
  };
  const BarLayout a = nws(10, 0.15, 0.0);
  d8test::Check(a.ok && a.count == 10 && Near(a.spacing, 0.15, 1e-15) && Near(a.span, 1.35, 1e-12), "number with spacing: 10 bars at 0.15 m span 1.35 m");
  const BarLayout b = nws(3, 0.25, 99.0);
  d8test::Check(b.ok && b.count == 3 && Near(b.spacing, 0.25, 1e-15) && Near(b.span, 0.5, 1e-12), "number with spacing: 3 bars at 0.25 m span 0.5 m whatever array length is typed");
  const BarLayout c = nws(1, 0.2, 5.0);
  d8test::Check(c.ok && c.count == 1 && Near(c.spacing, 0.2, 1e-15) && c.span == 0.0, "number with spacing: one bar spans 0");
  const BarLayout d = nws(2, 0.3, 0.0);
  d8test::Check(d.ok && d.count == 2 && Near(d.span, 0.3, 1e-15), "number with spacing: two bars span exactly the spacing");
  bool lin = true;
  for (int n = 1; n <= 40; ++n) lin = lin && Near(nws(n, 0.125, 0.0).span, (n - 1) * 0.125, 1e-12) && nws(n, 0.125, 0.0).count == n;
  d8test::Check(lin, "number with spacing: for 1 .. 40 bars the span is (n - 1) x 0.125");
  d8test::Check(!nws(0, 0.15, 1.0).ok && !nws(-3, 0.15, 1.0).ok && !nws(5, 0.0, 1.0).ok && !nws(5, -0.1, 1.0).ok, "number with spacing refused: zero or negative number, zero or negative spacing");
  const BarLayout r = nws(5, 0.0, 1.0);
  d8test::Check(r.count == 0 && r.span == 0.0, "number with spacing: a refused layout has no bars");
  d8test::Check(nws(10, 0.15, 0.0).count != nws(10, 0.15, 0.0).spacing, "negative control: the count 10 and the spacing 0.15 are separate results");
}

// D8-REVIT-CENSUS-0164 (narrowed): the cut length of a framing member is its modelled length plus the start and end extensions minus the start and
// end cutbacks, never below 0; the volume is the section area times the cut length (0 for no or negative section area).
// Length 6, extensions 0.01 and 0.02, cutbacks 0.04 and 0.08: 6 + 0.03 - 0.12 = 5.91; with section 0.0097 m2 the volume is 0.057327. A short stub
// (0.3 with cutbacks 0.2 + 0.2) would be -0.1 and is 0.
D8_EXTRA_TEST(Sq10StructFramingCutLength) {
  FramingMember m;
  m.length = 6.0;
  m.start_extension = 0.01; m.end_extension = 0.02; m.start_cutback = 0.04; m.end_cutback = 0.08;
  m.section_area = 0.0097;
  const FramingQuantities q = ComputeFraming(m);
  d8test::Check(Near(q.cut_length, 5.91, 1e-12) && Near(q.volume, 0.057327, 1e-12), "framing: 6 + 0.01 + 0.02 - 0.04 - 0.08 = 5.91 m, volume 0.057327 m3");
  FramingMember e = m;
  e.start_cutback = e.end_cutback = 0;
  d8test::Check(Near(ComputeFraming(e).cut_length, 6.03, 1e-12), "framing: extensions only lengthen the member: 6.03 m");
  e = m;
  e.start_extension = e.end_extension = 0;
  d8test::Check(Near(ComputeFraming(e).cut_length, 5.88, 1e-12), "framing: cutbacks only shorten the member: 5.88 m");
  e = m;
  e.start_extension = 0.5; e.end_extension = 0; e.start_cutback = 0; e.end_cutback = 0;
  const double only_start = ComputeFraming(e).cut_length;
  e.start_extension = 0; e.end_extension = 0.5;
  d8test::Check(Near(only_start, 6.5, 1e-12) && Near(ComputeFraming(e).cut_length, 6.5, 1e-12), "framing: a start or an end extension of 0.5 each add 0.5");
  e = m;
  e.start_extension = e.end_extension = 0; e.start_cutback = 0.25; e.end_cutback = 0;
  const double cb_start = ComputeFraming(e).cut_length;
  e.start_cutback = 0; e.end_cutback = 0.25;
  d8test::Check(Near(cb_start, 5.75, 1e-12) && Near(ComputeFraming(e).cut_length, 5.75, 1e-12), "framing: a start or an end cutback of 0.25 each subtract 0.25");
  FramingMember s;
  s.length = 0.3; s.start_cutback = 0.2; s.end_cutback = 0.2; s.section_area = 0.01;
  d8test::Check(ComputeFraming(s).cut_length == 0.0 && ComputeFraming(s).volume == 0.0, "framing: cutbacks beyond the length leave 0, never a negative length or volume");
  FramingMember n = m;
  n.section_area = -0.5;
  d8test::Check(Near(ComputeFraming(n).cut_length, 5.91, 1e-12) && ComputeFraming(n).volume == 0.0, "framing: a negative section area gives volume 0, the cut length stays");
  FramingMember z = m;
  z.section_area = 0.0;
  d8test::Check(ComputeFraming(z).volume == 0.0 && Near(ComputeFraming(z).cut_length, 5.91, 1e-12), "framing: no section, no volume");
  FramingMember x;
  d8test::Check(ComputeFraming(x).cut_length == 0.0 && ComputeFraming(x).volume == 0.0, "framing: an empty member has nothing");
  FramingMember exact = m;
  exact.start_extension = 0; exact.end_extension = 0; exact.start_cutback = 3.0; exact.end_cutback = 3.0;
  d8test::Check(ComputeFraming(exact).cut_length == 0.0, "framing: cutbacks exactly equal to the length leave 0");
}
}  // namespace
