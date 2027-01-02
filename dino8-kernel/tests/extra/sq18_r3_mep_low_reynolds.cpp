// SQ18 r3 test repair: the laminar friction factor at Reynolds numbers of one and below. The row gives f = 64/Re up to Re 2300; at a trickle (Re 1 and under) the
// formula still holds, and only a non-positive Re (which would divide by zero) gives 0. Oracle: Hagen-Poiseuille written in the test, dp = 128 mu L Q / (pi D^4), which is
// the same law as f = 64/Re in the Darcy-Weisbach form at any laminar Reynolds number.
#include <cmath>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
const double kPi = 3.14159265358979323846;
bool Rel(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::fabs(b); }
}  // namespace

D8_EXTRA_TEST(Sq18R3MepFrictionFactorHoldsDownToSmallReynoldsNumbers) {
  d8test::Check(Rel(FrictionFactor(0.5, 0.01), 128.0, 1e-12), "friction factor at Re 0.5: 64 / 0.5 = 128");
  d8test::Check(Rel(FrictionFactor(1.0, 0.01), 64.0, 1e-12), "friction factor at Re 1: 64");
  d8test::Check(Rel(FrictionFactor(1e-3, 0.0), 64000.0, 1e-12), "friction factor at Re 0.001: 64000");
  d8test::Check(Rel(FrictionFactor(2300.0, 0.01), 64.0 / 2300.0, 1e-12), "friction factor at Re 2300 (the end of the laminar range): 64/2300");
  d8test::Check(FrictionFactor(0.0, 0.01) == 0.0 && FrictionFactor(-0.5, 0.01) == 0.0, "friction factor at Re 0 and below: 0 (no division by zero)");
  // A trickle in a 20 mm pipe: Q = 1e-9 m3/s, L = 10 m, water (998 kg/m3, 1e-3 Pa s): v = 4Q/(pi D^2) = 3.18e-6 m/s, Re = rho v D / mu = 0.0636 (well under 1).
  const Fluid water{998.0, 1.0e-3};
  const Run trickle{10.0, 0.02, 0.0, 1e-9, 0.0};
  const double hp = 128.0 * 1.0e-3 * 10.0 * 1e-9 / (kPi * 0.02 * 0.02 * 0.02 * 0.02);
  d8test::Check(hp > 2.5e-3 && hp < 2.6e-3, "fixture: the Hagen-Poiseuille drop of the trickle is about 2.55e-3 Pa");
  d8test::Check(Rel(RunPressureDrop(water, trickle), hp, 1e-9), "pressure drop of a trickle at Re 0.06 follows Hagen-Poiseuille");
  // A network of a single node (no run at all): the walk starts and ends at node 0, which has the drop 0; there is no leaf and no critical edge. Node 1 of a one-node network does not exist.
  const CriticalPathResult one = CriticalPath(water, {}, 1, 0);
  d8test::Check(one.ok && one.nodePressureDrop.size() == 1 && one.nodePressureDrop[0] == 0.0 && one.edges.empty() && one.totalDrop == 0.0, "a one-node network: ok, one node with drop 0, no critical edge");
  const CriticalPathResult bad = CriticalPath(water, {}, 1, 1);
  d8test::Check(!bad.ok && !bad.error.empty() && bad.nodePressureDrop.size() == 1, "start node 1 of a one-node network is refused with a reason (the drop list still has one entry)");
  const CriticalPathResult two = CriticalPath(water, {NetEdge{0, 1, Run{10.0, 0.02, 0.0, 1e-5, 0.0}}}, 2, 0);
  d8test::Check(two.ok && two.nodePressureDrop.size() == 2 && two.leaf == 1 && two.edges.size() == 1 && two.edges[0] == 0 && std::fabs(two.nodePressureDrop[1] - 128.0 * 1.0e-3 * 10.0 * 1e-5 / (kPi * 0.02 * 0.02 * 0.02 * 0.02)) < 1e-9,
                "two nodes and one laminar run: the leaf is node 1, the drop is Hagen-Poiseuille 25.4648 Pa");
}
