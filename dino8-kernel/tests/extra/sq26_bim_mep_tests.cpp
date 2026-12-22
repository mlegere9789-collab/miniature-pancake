// SQ26 bim: oval duct sections (D8-REVIT-CENSUS-0304) and connector flow shares (D8-REVIT-CENSUS-0320);
// include/dino8/kernel/sq26_bim_mep.h, src/sq26_bim_mep.cpp. Oracles: the area and perimeter of a stadium shape (two half circles and two straight sides) and the
// published equal-friction equivalent diameter formulas, evaluated by hand (with a separate python line) before the checks.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_mep.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
bool Near(double a, double b, double rel = 1e-12) { return std::fabs(a - b) <= rel * std::fabs(b); }
}  // namespace

// D8-REVIT-CENSUS-0304: "duct sections: round, rectangular and flat oval, each with area, perimeter, hydraulic diameter, the equivalent circular diameter and the
// velocity of a flow".
// Flat oval 0.5 x 0.25: A = pi 0.25^2/4 + 0.25 x 0.25 = 0.04908738521 + 0.0625 = 0.11158738521234052; P = pi 0.25 + 2 x 0.25 = 1.2853981633974483; Dh = 4A/P =
// 0.3472461324120857; De = 1.55 A^0.625/P^0.25 = 0.369684904797044. Flat oval 0.6 x 0.3: A = 0.16068583470577036, P = 1.542477796076938, Dh = 0.4166953588945028,
// De = 0.44362188575645284; 0.9 m3/s gives 5.600991535115574 m/s. Round 0.3: A = 0.07068583470577035, P = 0.9424777960769379, Dh = De = 0.3. Rectangular 0.4 x 0.2:
// A = 0.08, P = 1.2, Dh = 0.2666667, De = 1.30 x 0.08^0.625/0.6^0.25 = 0.30467497318521936. A flat oval with equal sides is a circle: A = pi b^2/4.
D8_EXTRA_TEST(Sq26OvalDuctSections) {
  const DuctSection o = ComputeDuctSection(DuctShape::FlatOval, 0.5, 0.25);
  d8test::Check(o.ok && Near(o.area, 0.11158738521234052) && Near(o.perimeter, 1.2853981633974483) && Near(o.hydraulic_diameter, 0.3472461324120857) && Near(o.equivalent_diameter, 0.369684904797044), "oval 0.5 x 0.25: A 0.111587, P 1.285398, Dh 0.347246, De 0.369685");
  const DuctSection o2 = ComputeDuctSection(DuctShape::FlatOval, 0.6, 0.3);
  d8test::Check(o2.ok && Near(o2.area, 0.16068583470577036) && Near(o2.perimeter, 1.542477796076938) && Near(o2.hydraulic_diameter, 0.4166953588945028) && Near(o2.equivalent_diameter, 0.44362188575645284), "oval 0.6 x 0.3: A 0.160686, P 1.542478, Dh 0.416695, De 0.443622");
  d8test::Check(Near(DuctVelocity(0.9, o2), 5.600991535115574) && DuctVelocity(0.0, o2) == 0.0, "oval: 0.9 m3/s in 0.6 x 0.3 is 5.601 m/s, no flow is 0");
  const DuctSection r = ComputeDuctSection(DuctShape::Round, 0.3, 123.0);
  d8test::Check(r.ok && Near(r.area, 0.07068583470577035) && Near(r.perimeter, 0.9424777960769379) && Near(r.hydraulic_diameter, 0.3) && r.equivalent_diameter == 0.3, "round 0.3 (the second dimension is not read): A 0.070686, P 0.942478, Dh = De = 0.3");
  d8test::Check(ComputeDuctSection(DuctShape::Round, 0.3, -5.0).ok, "round: a negative second dimension does not matter");
  const DuctSection q = ComputeDuctSection(DuctShape::Rectangular, 0.4, 0.2);
  d8test::Check(q.ok && Near(q.area, 0.08) && Near(q.perimeter, 1.2) && Near(q.hydraulic_diameter, 4.0 * 0.08 / 1.2) && Near(q.equivalent_diameter, 0.30467497318521936), "rectangular 0.4 x 0.2: A 0.08, P 1.2, Dh 0.266667, De 0.304675");
  const DuctSection sq = ComputeDuctSection(DuctShape::Rectangular, 0.2, 0.4);
  d8test::Check(sq.ok && Near(sq.area, 0.08) && Near(sq.equivalent_diameter, q.equivalent_diameter), "rectangular: width and height are interchangeable");
  const DuctSection circle = ComputeDuctSection(DuctShape::FlatOval, 0.3, 0.3);
  d8test::Check(circle.ok && Near(circle.area, 0.07068583470577035) && Near(circle.perimeter, 0.9424777960769379) && Near(circle.equivalent_diameter, 0.3003285785359021), "oval with equal sides is a circle: A and P of a 0.3 round duct (De 0.30033, the formula's own 0.1 percent)");
  d8test::Check(o.equivalent_diameter < o.hydraulic_diameter * 1.1 && o.equivalent_diameter > o.hydraulic_diameter && q.equivalent_diameter > q.hydraulic_diameter, "the equivalent diameter exceeds the hydraulic diameter for oval and rectangular ducts");
  // refusals
  const DuctSection b1 = ComputeDuctSection(DuctShape::FlatOval, 0.25, 0.5);
  const DuctSection b2 = ComputeDuctSection(DuctShape::Round, 0.0);
  const DuctSection b3 = ComputeDuctSection(DuctShape::Round, -0.3);
  const DuctSection b4 = ComputeDuctSection(DuctShape::Rectangular, 0.4, 0.0);
  const DuctSection b5 = ComputeDuctSection(DuctShape::FlatOval, 0.4, -0.1);
  const DuctSection b6 = ComputeDuctSection(DuctShape::Rectangular, -0.4, 0.2);
  d8test::Check(!b1.ok && !b2.ok && !b3.ok && !b4.ok && !b5.ok && !b6.ok && b1.area == 0.0 && !b1.error.empty() && !b4.error.empty() && !b2.error.empty(), "sections refused: major smaller than minor, zero or negative dimensions");
  d8test::Check(b1.error == "the major dimension of a flat oval must not be smaller than its minor dimension" && b2.error == "the first dimension must be positive" && b3.error == b2.error && b4.error == "the second dimension must be positive" && b5.error == b4.error && b6.error == b2.error, "sections refused: the exact messages");
  d8test::Check(b1.error != b2.error && b2.error != b4.error && b1.error != b4.error, "sections: three different refusal messages");
  d8test::Check(DuctVelocity(1.0, b1) == -1.0 && DuctVelocity(-0.1, o) == -1.0 && Near(DuctVelocity(0.5, q), 6.25), "velocity: -1 for a bad section or a negative flow, 0.5 m3/s in 0.08 m2 is 6.25 m/s");
  d8test::Check(ComputeDuctSection(DuctShape::FlatOval, 0.3, 0.3).ok && !ComputeDuctSection(DuctShape::FlatOval, 0.2999999, 0.3).ok, "oval: equal sides are accepted, a major dimension just below the minor one is not");
}

// D8-REVIT-CENSUS-0320: "connector flow shares: connector i takes the total flow times its factor over the sum of the factors".
// Total 0.9 m3/s, factors 1, 2, 3 (sum 6): 0.15, 0.30, 0.45. Factors 0.2, 0.3, 0.5 (sum 1) give 18 %, 27 %, 45 %... of 1.0: 0.2, 0.3, 0.5. A zero factor takes nothing:
// 1, 0, 1 of 0.4 gives 0.2, 0, 0.2. One connector takes everything. Zero total flow gives zero flows.
D8_EXTRA_TEST(Sq26ConnectorFlowShares) {
  const FlowSplit a = SplitFlowByFactors(0.9, {1.0, 2.0, 3.0});
  d8test::Check(a.ok && a.flows.size() == 3 && Near(a.flows[0], 0.15) && Near(a.flows[1], 0.30) && Near(a.flows[2], 0.45), "split: 0.9 m3/s over factors 1, 2, 3 is 0.15, 0.30, 0.45");
  const FlowSplit b = SplitFlowByFactors(1.0, {0.2, 0.3, 0.5});
  d8test::Check(b.ok && Near(b.flows[0], 0.2) && Near(b.flows[1], 0.3) && Near(b.flows[2], 0.5), "split: factors that sum to 1 are the shares themselves");
  const FlowSplit c = SplitFlowByFactors(0.4, {1.0, 0.0, 1.0});
  d8test::Check(c.ok && Near(c.flows[0], 0.2) && c.flows[1] == 0.0 && Near(c.flows[2], 0.2), "split: a zero factor takes nothing");
  const FlowSplit d = SplitFlowByFactors(0.7, {5.0});
  d8test::Check(d.ok && d.flows.size() == 1 && Near(d.flows[0], 0.7), "split: one connector takes the whole flow whatever its factor");
  const FlowSplit e = SplitFlowByFactors(0.0, {1.0, 3.0});
  d8test::Check(e.ok && e.flows[0] == 0.0 && e.flows[1] == 0.0, "split: no flow stays no flow");
  const FlowSplit f = SplitFlowByFactors(2.0, {3.0, 1.0});
  d8test::Check(f.ok && Near(f.flows[0] + f.flows[1], 2.0) && Near(f.flows[0], 1.5) && Near(f.flows[1], 0.5), "split: the shares add up to the total (1.5 + 0.5)");
  const FlowSplit r1 = SplitFlowByFactors(-1.0, {1.0});
  const FlowSplit r2 = SplitFlowByFactors(1.0, {});
  const FlowSplit r3 = SplitFlowByFactors(1.0, {1.0, -0.5});
  const FlowSplit r4 = SplitFlowByFactors(1.0, {0.0, 0.0});
  d8test::Check(r1.error == "the total flow must not be negative" && r2.error == "no connector" && r3.error == "a flow factor is negative" && r4.error == "the flow factors sum to zero", "split refused: the exact messages");
  d8test::Check(!r1.ok && !r2.ok && !r3.ok && !r4.ok && r1.flows.empty() && r3.flows.empty() && r1.error != r2.error && r2.error != r3.error && r3.error != r4.error && r2.error != r4.error && r1.error != r3.error && r1.error != r4.error && r2.error != r3.error, "split refused: negative total, no connector, a negative factor, factors summing to 0 (each with its own message)");
}
