// SQ13 bim squad: building-services rows (pressure drop and critical path, accumulated flows, resizing to limits, zone ventilation, flow
// units, elbows and transitions, size-mismatch repair).  Expected values are closed forms derived in the comments (Hagen-Poiseuille,
// Colebrook-White solved by iteration in the test, continuity, ASHRAE 62.1 breathing-zone rate, exact unit definitions) or decimal literals
// computed outside the code under test.  Calculation code: src/sq13_bim.cpp.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
const double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::fabs(b); }

// Hagen-Poiseuille: laminar pressure drop of a round pipe, dp = 128 mu L Q / (pi D^4) (reference, independent of the friction-factor path).
double PoiseuilleDrop(double mu, double L, double Q, double D) { return 128.0 * mu * L * Q / (kPi * D * D * D * D); }

// Colebrook-White 1/sqrt(f) = -2 log10(eps/(3.7 D) + 2.51/(Re sqrt(f))) solved by fixed-point iteration (reference for the explicit formula).
double Colebrook(double re, double rr) {
  double f = 0.02;
  for (int i = 0; i < 300; ++i) {
    const double t = -2.0 * std::log10(rr / 3.7 + 2.51 / (re * std::sqrt(f)));
    f = 1.0 / (t * t);
  }
  return f;
}

// D8-ARCHICAD-MEP-0009: pressure drop along paths and the critical path.
// Laminar run (Re 634 < 2300): dp = 128 mu L Q/(pi D^4) = 128 x 1e-3 x 10 x 1e-5/(pi x 1.6e-7) = 25.4647908947 Pa (D 0.02 m, L 10 m, Q 1e-5).
// Turbulent run (D 0.05 m, v 2 m/s, rho 998, mu 1e-3: Re 99800, eps 4.6e-5): Swamee-Jain f = 0.022064924533 (decimal literal evaluated outside
// the code), within 1 % of the Colebrook-White root; dp = f L/D rho v^2/2 = 17616.6357 Pa for L = 20 m.  A loss coefficient K on a run of zero
// length adds K rho v^2/2 = 2.5 x 998 x 4/2 = 4990 Pa.  The negative flow gives the same drop.  Transitional Re 3150 lies half-way between 2300
// and 4000, so f is the mean of 64/2300 = 0.027826087 and the Swamee-Jain value at 4000 = 0.040551491 (pure water, smooth): 0.034188789.
// Network: 0->1 trunk, 1->2 and 1->3 branches, 3->4 twig, all laminar: the critical path is the start-to-leaf sum that is largest (leaf 4 here;
// leaf 2 after the branch to 2 is made longer and heavier), reported with its edges in order and the cumulative drop of every node.
D8_EXTRA_TEST(Sq13PressureDropAndCriticalPath) {
  const Fluid water{998.0, 1.0e-3};
  Run lam{10.0, 0.02, 0.0, 1e-5, 0.0};
  d8test::Check(Near(RunPressureDrop(water, lam), 25.464790894703256, 1e-9) && Near(RunPressureDrop(water, lam), PoiseuilleDrop(1e-3, 10, 1e-5, 0.02), 1e-9),
                "pressure drop: a laminar run follows Hagen-Poiseuille (25.4648 Pa)");
  Run neg = lam;
  neg.flow = -1e-5;
  d8test::Check(Near(RunPressureDrop(water, neg), RunPressureDrop(water, lam), 1e-12), "pressure drop: a reversed flow gives the same drop");
  Run dbl = lam;
  dbl.length = 20.0;
  d8test::Check(Near(RunPressureDrop(water, dbl), 2.0 * 25.464790894703256, 1e-9), "pressure drop: doubling the length doubles the laminar drop");
  const double v2 = 2.0, d5 = 0.05, q2 = kPi * d5 * d5 / 4.0 * v2;
  Run turb{20.0, d5, 4.6e-5, q2, 0.0};
  d8test::Check(Near(Velocity(turb), 2.0, 1e-12), "pressure drop: velocity 4Q/(pi D^2) = 2 m/s");
  const double dpT = RunPressureDrop(water, turb);
  d8test::Check(Rel(dpT, 17616.635747205706, 1e-9), "pressure drop: the turbulent run is 17616.636 Pa (Swamee-Jain)");
  const double dpCb = Colebrook(99800.0, 4.6e-5 / d5) * 20.0 / d5 * 998.0 * 4.0 / 2.0;
  d8test::Check(Rel(dpT, dpCb, 0.01) && !Rel(dpT, dpCb, 0.001), "pressure drop: within 1 % of the Colebrook-White solution (and not equal to it)");
  Run minor{0.0, d5, 4.6e-5, q2, 2.5};
  d8test::Check(Near(RunPressureDrop(water, minor), 4990.0, 1e-9), "pressure drop: a loss coefficient of 2.5 adds K rho v^2/2 = 4990 Pa");
  Run both = turb;
  both.kMinor = 2.5;
  d8test::Check(Near(RunPressureDrop(water, both), dpT + 4990.0, 1e-9), "pressure drop: friction and fitting losses add");
  const double reT = 3150.0, dT = 0.05, qT = reT * kPi * dT * 1e-3 / (4.0 * 998.0);
  Run trans{1.0, dT, 0.0, qT, 0.0};
  const double vT = 4.0 * qT / (kPi * dT * dT);
  d8test::Check(Near(RunPressureDrop(water, trans), 0.034188788843303494 * 1.0 / dT * 998.0 * vT * vT / 2.0, 1e-9), "pressure drop: Re 3150 uses the mean of the laminar and turbulent factors");
  d8test::Check(Near(FrictionFactor(1000.0, 0.01), 0.064, 1e-12) && Near(FrictionFactor(0.0, 0.01), 0.0) && Near(FrictionFactor(-5.0, 0.01), 0.0),
                "friction factor: 64/Re at Re 1000, zero for a non-positive Re");
  d8test::Check(Near(RunPressureDrop(water, Run{10.0, 0.0, 0.0, 1e-5, 0.0}), 0.0), "pressure drop: a zero diameter gives no drop instead of a division by zero");

  std::vector<NetEdge> e = {{0, 1, {10.0, 0.02, 0.0, 3e-5, 0.0}}, {1, 2, {5.0, 0.02, 0.0, 1e-5, 0.0}}, {1, 3, {8.0, 0.02, 0.0, 2e-5, 0.0}}, {3, 4, {6.0, 0.016, 0.0, 1e-5, 0.0}}};
  const double d0 = PoiseuilleDrop(1e-3, 10, 3e-5, 0.02), d1 = PoiseuilleDrop(1e-3, 5, 1e-5, 0.02), d2 = PoiseuilleDrop(1e-3, 8, 2e-5, 0.02), d3 = PoiseuilleDrop(1e-3, 6, 1e-5, 0.016);
  CriticalPathResult c = CriticalPath(water, e, 5, 0);
  d8test::Check(c.ok && c.leaf == 4 && c.edges == std::vector<int>({0, 2, 3}) && Near(c.totalDrop, d0 + d2 + d3, 1e-9), "critical path: the twig 0-1-3-4 is the most loaded path");
  d8test::Check(c.nodePressureDrop.size() == 5 && Near(c.nodePressureDrop[0], 0.0) && Near(c.nodePressureDrop[1], d0, 1e-9) && Near(c.nodePressureDrop[2], d0 + d1, 1e-9) &&
                    Near(c.nodePressureDrop[3], d0 + d2, 1e-9) && Near(c.nodePressureDrop[4], d0 + d2 + d3, 1e-9),
                "critical path: the cumulative drop of every node is reported");
  d8test::Check(d0 + d1 < d0 + d2 + d3, "critical path: the other leaf really has the smaller drop (control)");
  e[1].run.length = 30.0;
  e[1].run.flow = 3e-5;
  const double d1b = PoiseuilleDrop(1e-3, 30, 3e-5, 0.02);
  c = CriticalPath(water, e, 5, 0);
  d8test::Check(c.ok && c.leaf == 2 && c.edges == std::vector<int>({0, 1}) && Near(c.totalDrop, d0 + d1b, 1e-9) && d0 + d1b > d0 + d2 + d3, "critical path: a heavier branch becomes the critical path");
  c = CriticalPath(water, e, 5, 1);
  d8test::Check(!c.ok, "critical path: edge 0->1 is not reachable from start node 1");
  std::vector<NetEdge> loop = {{0, 1, lam}, {1, 2, lam}, {2, 1, lam}};
  d8test::Check(!CriticalPath(water, loop, 3, 0).ok, "critical path: a loop is refused");
  std::vector<NetEdge> bad = {{0, 7, lam}};
  d8test::Check(!CriticalPath(water, bad, 3, 0).ok && !CriticalPath(water, e, 5, 9).ok && !CriticalPath(water, e, 5, -1).ok, "critical path: bad node indexes are refused");
  d8test::Check(CriticalPath(water, loop, 3, 0).error == "loop in the network" && CriticalPath(water, bad, 3, 0).error == "edge node out of range" && CriticalPath(water, e, 5, 1).error == "an edge is not reachable from the start",
                "critical path: each refusal names its reason");
  std::vector<NetEdge> atEnd = {{3, 1, lam}};
  std::vector<NetEdge> neg1 = {{-1, 1, lam}};
  std::vector<NetEdge> toStart = {{1, 0, lam}};
  d8test::Check(!CriticalPath(water, atEnd, 3, 0).ok && CriticalPath(water, atEnd, 3, 0).error == "edge node out of range" && CriticalPath(water, neg1, 3, 0).error == "edge node out of range" &&
                    CriticalPath(water, {{0, 3, lam}}, 3, 0).error == "edge node out of range" && CriticalPath(water, {{0, -1, lam}}, 3, 0).error == "edge node out of range",
                "critical path: node indexes equal to the count or negative on either end of an edge are out of range");
  d8test::Check(CriticalPath(water, toStart, 2, 0).error == "an edge is not reachable from the start" && !CriticalPath(water, toStart, 2, 0).ok, "critical path: an edge into the start node from an unreachable node is refused");
  CriticalPathResult rev = CriticalPath(water, toStart, 2, 1);
  d8test::Check(rev.ok && rev.leaf == 0 && rev.edges == std::vector<int>({0}) && Near(rev.totalDrop, 25.464790894703256, 1e-9), "critical path: node 0 can be the leaf when the start is another node");
  d8test::Check(CriticalPath(water, e, 5, 9).error == "start node out of range" && CriticalPath(water, e, 5, -1).error == "start node out of range" && CriticalPath(water, e, 5, 5).error == "start node out of range" && CriticalPath(water, e, 0, 0).error == "start node out of range",
                "critical path: a start node outside the network is refused with its reason");
  std::vector<NetEdge> idle = {{0, 1, {10.0, 0.02, 0.0, 0.0, 0.0}}, {0, 2, {5.0, 0.02, 0.0, 0.0, 0.0}}};
  CriticalPathResult z = CriticalPath(water, idle, 3, 0);
  d8test::Check(z.ok && z.leaf == 1 && z.edges == std::vector<int>({0}) && Near(z.totalDrop, 0.0), "critical path: with no flow every drop is 0 and the first leaf is still reported");
  d8test::Check(CriticalPath(water, {}, 0, 0).nodePressureDrop.empty() && CriticalPath(water, {}, -3, 0).nodePressureDrop.empty(), "critical path: no nodes gives no node table");
  CriticalPathResult single = CriticalPath(water, {}, 1, 0);
  d8test::Check(single.ok && single.leaf == -1 && Near(single.totalDrop, 0.0), "critical path: no edges gives no leaf and no drop");
}

// D8-ARCHICAD-MEP-0027 (flow and velocity accumulation, loops): a system is read from a start element; every edge carries the sum of the demands of the
// nodes behind it (edges are undirected links; their stored direction does not matter).  Chain 0-1-2 with demands (0, 3 L/s, 2 L/s): from start 0 the
// edges carry 5 and 2 L/s; from start 2 they carry 3 L/s (edge 1-2, behind it nodes 1 and 0 hold 3 + 0) and 0 (edge 0-1); the total is every demand, 5 L/s, in both cases.  Star with a twig: start 0, edges
// 0-1, 1-2, 1-3, 3-4 with demands node2 1, node3 0, node4 2, node1 0.5 L/s: edge 3-4 = 2, edge 1-3 = 2, edge 1-2 = 1, edge 0-1 = 0.5 + 1 + 2 = 3.5 L/s; the
// total leaving the start is 3.5 L/s.  Velocity = 4Q/(pi D^2): 3.5 L/s in D = 0.05 is 1.78250 m/s.  A cycle 0-1-2-0 is flagged and refused.
D8_EXTRA_TEST(Sq13AccumulatedFlowsAndLoops) {
  const double L = 1e-3;
  std::vector<NetEdge> ch = {{0, 1, {1, 0.05, 0, 0, 0}}, {2, 1, {1, 0.05, 0, 0, 0}}};  // the second edge is stored 2->1
  AccumulatedFlows a = AccumulateFlows(ch, {0.0, 3 * L, 2 * L}, 0);
  d8test::Check(a.ok && Near(a.edgeFlow[0], 5 * L, 1e-15) && Near(a.edgeFlow[1], 2 * L, 1e-15) && Near(a.total, 5 * L, 1e-15), "accumulate: from start 0 the edges carry 5 and 2 L/s");
  AccumulatedFlows b = AccumulateFlows(ch, {0.0, 3 * L, 2 * L}, 2);
  d8test::Check(b.ok && Near(b.edgeFlow[1], 3 * L, 1e-15) && Near(b.edgeFlow[0], 0.0, 1e-15) && Near(b.total, 5 * L, 1e-15), "accumulate: from start 2 the edge next to it carries 3 L/s, the far edge 0, and the system total is still 5 L/s");
  std::vector<NetEdge> t = {{0, 1, {1, 0.05, 0, 0, 0}}, {1, 2, {1, 0.05, 0, 0, 0}}, {3, 1, {1, 0.05, 0, 0, 0}}, {3, 4, {1, 0.025, 0, 0, 0}}};
  AccumulatedFlows c = AccumulateFlows(t, {0.0, 0.5 * L, 1 * L, 0.0, 2 * L}, 0);
  d8test::Check(c.ok && Near(c.edgeFlow[0], 3.5 * L, 1e-15) && Near(c.edgeFlow[1], 1 * L, 1e-15) && Near(c.edgeFlow[2], 2 * L, 1e-15) && Near(c.edgeFlow[3], 2 * L, 1e-15) && Near(c.total, 3.5 * L, 1e-15),
                "accumulate: a branched system sums the demands behind every edge (3.5, 1, 2, 2 L/s)");
  d8test::Check(Near(c.edgeVelocity[0], 4.0 * 3.5e-3 / (kPi * 0.05 * 0.05), 1e-12) && Near(c.edgeVelocity[0], 1.7825353626292276, 1e-9) &&
                    Near(c.edgeVelocity[3], 4.0 * 2e-3 / (kPi * 0.025 * 0.025), 1e-12) && Near(c.edgeVelocity[3], 4.0743665431525205, 1e-9),
                "accumulate: velocity is 4Q/(pi D^2) per edge (1.7825 and 4.0744 m/s)");
  std::vector<NetEdge> cyc = {{0, 1, {1, 0.05, 0, 0, 0}}, {1, 2, {1, 0.05, 0, 0, 0}}, {2, 0, {1, 0.05, 0, 0, 0}}};
  AccumulatedFlows d = AccumulateFlows(cyc, {0.0, 1 * L, 1 * L}, 0);
  d8test::Check(d.edgeFlow.size() == 3 && Near(d.edgeFlow[0], 0.0) && Near(d.edgeFlow[1], 0.0) && Near(d.edgeFlow[2], 0.0) && Near(d.total, 0.0) && d.error == "loop in the network", "accumulate: a refused system reports no flows");
  d8test::Check(d.edgeVelocity.size() == 3 && Near(d.edgeVelocity[0], 0.0) && Near(d.edgeVelocity[1], 0.0) && Near(d.edgeVelocity[2], 0.0), "accumulate: a refused system reports no velocities");
  d8test::Check(!d.ok && d.loopEdges.size() == 1 && d.loopEdges[0] >= 0 && d.loopEdges[0] < 3, "accumulate: a cycle of three edges is flagged with one closing edge");
  std::vector<NetEdge> twoLoops = {{0, 1, {1, 0.05, 0, 0, 0}}, {0, 2, {1, 0.05, 0, 0, 0}}, {0, 4, {1, 0.05, 0, 0, 0}}, {1, 2, {1, 0.05, 0, 0, 0}}, {1, 4, {1, 0.05, 0, 0, 0}}};
  AccumulatedFlows tl = AccumulateFlows(twoLoops, {0.0, 1 * L, 1 * L, 0.0, 1 * L}, 0);
  d8test::Check(!tl.ok && tl.loopEdges.size() == 2 && tl.loopEdges[0] == 3 && tl.loopEdges[1] == 4, "accumulate: two closing links at the same element are both flagged (edges 3 and 4)");
  std::vector<NetEdge> dup = {{0, 1, {1, 0.05, 0, 0, 0}}, {1, 0, {1, 0.05, 0, 0, 0}}};
  d8test::Check(!AccumulateFlows(dup, {0.0, 1 * L}, 0).ok, "accumulate: two parallel edges between the same nodes are a loop");
  std::vector<NetEdge> iso = {{0, 1, {1, 0.05, 0, 0, 0}}, {2, 3, {1, 0.05, 0, 0, 0}}};
  d8test::Check(!AccumulateFlows(iso, {0.0, 1 * L, 0.0, 1 * L}, 0).ok && AccumulateFlows(iso, {0.0, 1 * L, 0.0, 1 * L}, 0).error == "an edge is not connected to the start", "accumulate: an edge that cannot be reached from the start is refused with its reason");
  d8test::Check(!AccumulateFlows(ch, {0.0, 1 * L, 1 * L}, 3).ok && !AccumulateFlows(ch, {0.0, 1 * L, 1 * L}, -1).ok && AccumulateFlows(ch, {0.0, 1 * L, 1 * L}, 3).error == "start node out of range" && AccumulateFlows(ch, {0.0, 1 * L, 1 * L}, -1).error == "start node out of range", "accumulate: a start outside the system is refused with its reason");
  std::vector<NetEdge> badIdx = {{0, 5, {1, 0.05, 0, 0, 0}}};
  std::vector<NetEdge> atN = {{2, 0, {1, 0.05, 0, 0, 0}}};
  d8test::Check(!AccumulateFlows(atN, {0.0, 1 * L}, 0).ok && !AccumulateFlows({{-1, 0, {1, 0.05, 0, 0, 0}}}, {0.0, 1 * L}, 0).ok && !AccumulateFlows({{0, -1, {1, 0.05, 0, 0, 0}}}, {0.0, 1 * L}, 0).ok,
                "accumulate: node indexes equal to the node count or negative are refused");
  d8test::Check(!AccumulateFlows(badIdx, {0.0, 1 * L}, 0).ok && AccumulateFlows(badIdx, {0.0, 1 * L}, 0).error == "edge node out of range" && AccumulateFlows(atN, {0.0, 1 * L}, 0).error == "edge node out of range", "accumulate: an edge naming a missing node is refused with its reason");
  std::vector<NetEdge> nod = {{0, 1, {1, 0.0, 0, 0, 0}}};
  AccumulatedFlows z = AccumulateFlows(nod, {0.0, 1 * L}, 0);
  d8test::Check(z.ok && Near(z.edgeFlow[0], 1 * L, 1e-15) && Near(z.edgeVelocity[0], 0.0), "accumulate: an edge without a diameter has flow but velocity 0");
}

// D8-ARCHICAD-MEP-0008 (duct resize): circular series EN 1506 (0.1 0.125 0.16 0.2 0.25 0.315 0.4 0.5 0.63 0.8 m).  Q = 0.5 m3/s, v between 2 and 6 m/s:
// D >= sqrt(4 x 0.5/(pi x 6)) = 0.32574, the smallest series size is 0.4 (v = 3.9789 m/s); 0.315 would give 6.4167 (> 6).  A duct of 0.25 changes; one of
// 0.4 does not change.  Limits dMax = 0.35 leave no size (infeasible, diameter kept); dMin = 0.5 forces 0.5 (v 2.5465).  Q = 0.05 with vMin 5: 0.125 gives
// 4.0744 (< 5) and 0.1 gives 6.3662 (> 6), so no size fits.  Rectangular: Q 0.6, height 0.3, v in [1, 5]: width >= 0.6/(5 x 0.3) = 0.4 (exactly 5 m/s passes),
// series 0.2..0.6 step 0.1 gives 0.4; height 0.5 is clamped to the limit 0.4 and then the width 0.3 gives v = 5 exactly.  A whole route reports whether
// anything changed and how many elements found no size.
D8_EXTRA_TEST(Sq13DuctResizeToLimits) {
  const std::vector<double> en = {0.4, 0.1, 0.125, 0.16, 0.2, 0.25, 0.315, 0.5, 0.63, 0.8};  // unsorted on purpose
  SizeLimits lim{2.0, 6.0, 0.1, 0.8};
  Resized r = ResizeRound(0.5, 0.25, en, lim);
  d8test::Check(r.feasible && r.changed && Near(r.diameter, 0.4) && Near(r.velocity, 4.0 * 0.5 / (kPi * 0.16), 1e-12) && Near(r.velocity, 3.9788735772973833, 1e-9), "resize duct: 0.5 m3/s at 2-6 m/s needs 0.4 m (3.9789 m/s)");
  r = ResizeRound(0.5, 0.4, en, lim);
  d8test::Check(r.feasible && !r.changed && Near(r.diameter, 0.4), "resize duct: a duct that already fits is not changed");
  r = ResizeRound(-0.5, 0.25, en, lim);
  d8test::Check(r.feasible && Near(r.diameter, 0.4), "resize duct: the sign of the flow does not matter");
  SizeLimits capped = lim;
  capped.dMax = 0.35;
  r = ResizeRound(0.5, 0.25, en, capped);
  d8test::Check(!r.feasible && !r.changed && Near(r.diameter, 0.25), "resize duct: no size within the diameter limit keeps the duct and reports it");
  SizeLimits floor = lim;
  floor.dMin = 0.5;
  r = ResizeRound(0.5, 0.25, en, floor);
  d8test::Check(r.feasible && Near(r.diameter, 0.5) && Near(r.velocity, 2.5464790894703255, 1e-9), "resize duct: the minimum diameter 0.5 is respected (2.5465 m/s)");
  SizeLimits fast{5.0, 6.0, 0.05, 1.0};
  r = ResizeRound(0.05, 0.2, en, fast);
  d8test::Check(!r.feasible, "resize duct: no size gives 5 to 6 m/s for 0.05 m3/s");
  r = ResizeRound(0.0, 0.25, {0.0, -0.1, 0.1, 0.2}, SizeLimits{0.0, 6.0, 0.0, 1.0});
  d8test::Check(r.feasible && Near(r.diameter, 0.1) && Near(r.velocity, 0.0), "resize duct: no flow takes the smallest positive size, never a zero or negative one");
  r = ResizeRound(0.05, 0.2, en, SizeLimits{0.0, 6.0, 0.0, 1.0});
  d8test::Check(r.feasible && Near(r.diameter, 0.125) && Near(r.velocity, 4.074366543152521, 1e-9), "resize duct: without a minimum velocity 0.05 m3/s takes 0.125 m (4.0744 m/s)");
  const std::vector<double> w = {0.6, 0.2, 0.3, 0.4, 0.5};
  RectResized q = ResizeRect(0.6, 0.2, 0.3, w, 0.2, 0.6, 0.2, 0.4, 4.5, 5.0);
  d8test::Check(q.feasible && q.changed && Near(q.width, 0.4) && Near(q.height, 0.3) && Near(q.velocity, 5.0, 1e-12), "resize rectangular duct: 0.6 m3/s at height 0.3 needs width 0.4 (exactly 5 m/s)");
  q = ResizeRect(0.6, 0.2, 0.5, w, 0.2, 0.6, 0.2, 0.4, 1.0, 5.0);
  d8test::Check(q.feasible && Near(q.height, 0.4) && Near(q.width, 0.3) && Near(q.velocity, 5.0, 1e-12), "resize rectangular duct: a height above the limit is clamped to 0.4 and the width 0.3 follows");
  q = ResizeRect(0.6, 0.2, 0.1, w, 0.2, 0.6, 0.2, 0.4, 1.0, 5.0);
  d8test::Check(q.feasible && Near(q.height, 0.2) && Near(q.width, 0.6) && Near(q.velocity, 5.0, 1e-12), "resize rectangular duct: a height below the limit is raised to 0.2 and the width becomes 0.6");
  q = ResizeRect(0.6, 0.4, 0.3, w, 0.2, 0.6, 0.2, 0.4, 1.0, 5.0);
  d8test::Check(q.feasible && !q.changed, "resize rectangular duct: a fitting duct is unchanged");
  q = ResizeRect(0.6, 0.2, 0.3, w, 0.2, 0.35, 0.2, 0.4, 1.0, 5.0);
  d8test::Check(!q.feasible && !q.changed && Near(q.width, 0.2), "resize rectangular duct: a width limit that no size can meet leaves the duct");
  q = ResizeRect(0.6, 0.2, 0.3, w, 0.2, 0.6, 0.2, 0.4, 11.0, 20.0);
  d8test::Check(!q.feasible, "resize rectangular duct: a velocity range above what the narrowest width gives (10 m/s) is infeasible");
  // A flow that gives exactly the limit velocity in a series size keeps that size: Q = v pi D^2/4 with vMax = 5 chooses D itself, and with vMin = vMax = 5 too, whatever the rounding of Q.
  bool exactMax = true, exactBoth = true;
  for (double d : en) {
    const double q = 5.0 * kPi * d * d / 4.0;
    const Resized a = ResizeRound(q, 0.3, en, SizeLimits{0.0, 5.0, 0.0, 1.0});
    const Resized b = ResizeRound(q, 0.3, en, SizeLimits{5.0, 5.0, 0.0, 1.0});
    exactMax = exactMax && a.feasible && Near(a.diameter, d, 1e-12);
    exactBoth = exactBoth && b.feasible && Near(b.diameter, d, 1e-12);
  }
  d8test::Check(exactMax && exactBoth, "resize duct: a velocity exactly on the limit passes for every series size (equality included, also at the minimum)");
  // Rectangular: widths below the minimum are skipped (not the end of the search), a width equal to the minimum is allowed, a velocity exactly on both limits passes.
  q = ResizeRect(0.6, 0.2, 0.3, w, 0.3, 0.6, 0.2, 0.4, 1.0, 8.0);
  d8test::Check(q.feasible && Near(q.width, 0.3) && Near(q.velocity, 0.6 / (0.3 * 0.3), 1e-12), "resize rectangular duct: widths under the minimum 0.3 are skipped and 0.3 itself is taken (6.67 m/s)");
  q = ResizeRect(0.6, 0.2, 0.3, w, 0.4, 0.6, 0.2, 0.4, 1.0, 5.0);
  d8test::Check(q.feasible && Near(q.width, 0.4), "resize rectangular duct: a width equal to the minimum width is allowed");
  bool rectExact = true;
  for (double wd : w) {
    const double qq = 5.0 * wd * 0.3;
    const RectResized x = ResizeRect(qq, 0.2, 0.3, w, 0.2, 0.6, 0.2, 0.4, 5.0, 5.0);
    rectExact = rectExact && x.feasible && Near(x.width, wd, 1e-12);
  }
  d8test::Check(rectExact, "resize rectangular duct: a velocity exactly on the limits (5 m/s) passes for every width of the series");
  const RouteResize rr = ResizeRoute({0.5, 0.5, 0.05, 0.5}, {0.25, 0.4, 0.125, 0.4}, en, SizeLimits{2.0, 6.0, 0.1, 0.8});
  d8test::Check(rr.elements.size() == 4 && rr.anyChanged && rr.infeasible == 0 && rr.elements[0].changed && !rr.elements[1].changed && !rr.elements[2].changed && Near(rr.elements[2].diameter, 0.125),
                "resize route: one of four ducts changes, the report says so");
  const RouteResize fit = ResizeRoute({0.5, 0.05}, {0.4, 0.125}, en, SizeLimits{2.0, 6.0, 0.1, 0.8});
  d8test::Check(!fit.anyChanged && fit.infeasible == 0, "resize route: routes that already fit report no change");
  const RouteResize none = ResizeRoute({0.5, 0.05}, {0.4, 0.125}, en, SizeLimits{2.0, 6.0, 0.1, 0.35});
  d8test::Check(!none.anyChanged && none.infeasible == 1, "resize route: the infeasible element is counted, the other fits");
}

// D8-ARCHICAD-MEP-0026 (pipe resize): water, DN series 15 20 25 32 40 50 65 80 100 mm taken as the diameters, heating velocity range 0.3-1.5 m/s,
// diameters 15-100 mm.  3 L/s: D >= sqrt(4 x 0.003/(pi x 1.5)) = 0.05046 so 0.065 (v = 0.9040 m/s; 0.05 would give 1.5279 > 1.5).  0.5 L/s: D >= 0.020601 so
// 0.025 (v 1.0186); 0.02 gives 1.5915 (> 1.5).  0.01 L/s: even 0.015 gives 0.0566 m/s (< 0.3), so there is no size and the pipe is kept.
D8_EXTRA_TEST(Sq13PipeResizeToRanges) {
  const std::vector<double> dn = {0.015, 0.02, 0.025, 0.032, 0.04, 0.05, 0.065, 0.08, 0.1};
  const SizeLimits lim{0.3, 1.5, 0.015, 0.1};
  Resized r = ResizeRound(3e-3, 0.05, dn, lim);
  d8test::Check(r.feasible && r.changed && Near(r.diameter, 0.065) && Near(r.velocity, 0.9040, 1e-4), "resize pipe: 3 L/s at 0.3-1.5 m/s needs 65 mm (0.904 m/s)");
  r = ResizeRound(5e-4, 0.02, dn, lim);
  d8test::Check(r.feasible && r.changed && Near(r.diameter, 0.025) && Near(r.velocity, 1.0186, 1e-4), "resize pipe: 0.5 L/s needs 25 mm (1.0186 m/s)");
  r = ResizeRound(1e-5, 0.02, dn, lim);
  d8test::Check(!r.feasible && !r.changed && Near(r.diameter, 0.02), "resize pipe: 0.01 L/s is too slow even in 15 mm, the pipe is kept");
  const RouteResize rr = ResizeRoute({3e-3, 5e-4, 1e-5}, {0.065, 0.025, 0.02}, dn, lim);
  // An unsorted series gives the same answer, a coarse series takes its 0.1 m size at 0.64 m/s, and a velocity exactly on the maximum or the minimum passes.
  const std::vector<double> mixed = {0.1, 0.05, 0.065, 0.015, 0.08, 0.025, 0.032, 0.02, 0.04};
  d8test::Check(ResizeRound(3e-3, 0.05, mixed, lim).feasible && Near(ResizeRound(3e-3, 0.05, mixed, lim).diameter, 0.065) && Near(ResizeRound(5e-4, 0.05, mixed, lim).diameter, 0.025), "resize pipe: the order of the series does not matter");
  d8test::Check(Near(ResizeRound(5e-3, 0.3, {0.5, 0.1}, SizeLimits{0.5, 1.5, 0.0, 1.0}).diameter, 0.1) && ResizeRound(5e-3, 0.3, {0.5, 0.1}, SizeLimits{0.5, 1.5, 0.0, 1.0}).feasible && !ResizeRound(5e-3, 0.3, {0.5}, SizeLimits{0.5, 1.5, 0.0, 1.0}).feasible,
                "resize pipe: 5 L/s in 0.1 m runs at 0.637 m/s, inside 0.5-1.5; the 0.5 m size alone is too slow");
  bool pipeExact = true;
  for (double d : dn) {
    const double qq = 1.5 * kPi * d * d / 4.0;
    pipeExact = pipeExact && Near(ResizeRound(qq, 0.3, dn, SizeLimits{0.0, 1.5, 0.0, 1.0}).diameter, d, 1e-12) && Near(ResizeRound(qq, 0.3, dn, SizeLimits{1.5, 1.5, 0.0, 1.0}).diameter, d, 1e-12);
  }
  d8test::Check(pipeExact, "resize pipe: a velocity exactly on the limit (1.5 m/s) passes for every nominal size");
  // Sizes below the diameter minimum are skipped, the search goes on with the larger ones: minimum 30 mm turns the 25 mm answer for 0.5 L/s into 32 mm (0.62 m/s).
  const Resized atLeast30 = ResizeRound(5e-4, 0.02, dn, SizeLimits{0.3, 1.5, 0.03, 0.1});
  d8test::Check(atLeast30.feasible && Near(atLeast30.diameter, 0.032) && Near(atLeast30.velocity, 4.0 * 5e-4 / (kPi * 0.032 * 0.032), 1e-12) && Near(atLeast30.velocity, 0.6217, 1e-4), "resize pipe: with a 30 mm minimum 0.5 L/s takes 32 mm (0.62 m/s)");
  d8test::Check(!rr.anyChanged && rr.infeasible == 1 && rr.elements[0].feasible && rr.elements[1].feasible && !rr.elements[2].feasible, "resize pipe route: two pipes fit already, one finds no size, nothing changed");
  const RouteResize ch = ResizeRoute({3e-3, 5e-4}, {0.05, 0.025}, dn, lim);
  d8test::Check(ch.anyChanged && ch.elements[0].changed && !ch.elements[1].changed && ch.infeasible == 0, "resize pipe route: the first pipe changes, the second does not");
  d8test::Check(Near(ResizeRound(3e-3, 0.05, dn, SizeLimits{0.3, 1.5, 0.0, 0.06}).velocity, 0.0) && !ResizeRound(3e-3, 0.05, dn, SizeLimits{0.3, 1.5, 0.0, 0.06}).feasible, "resize pipe: a diameter cap of 60 mm leaves no size for 3 L/s");
}

// D8-ARCHICAD-MEP-0028 (zone ventilation check): breathing-zone outdoor air Vbz = Rp Pz + Ra Az (ASHRAE 62.1: office Rp = 2.5 L/s per person, Ra = 0.3 L/s per
// m2), zone outdoor airflow Voz = Vbz/Ez.  100 m2 with 10 people: 25 + 30 = 55 L/s; Ez = 0.8 gives 68.75 L/s.  Supply 40 + 30 = 70 passes, 40 + 28.75 passes
// exactly, 40 + 28.7 fails.  Required exhaust 20 L/s: 10 + 10 passes, 10 + 9.99 fails.  A zone without people or area needs nothing.  Ez 0 is invalid and fails.
// The failing zones are listed by index.
D8_EXTRA_TEST(Sq13ZoneVentilationCheck) {
  ZoneVentilation z;
  z.area = 100;
  z.people = 10;
  z.ratePerPerson = 2.5;
  z.ratePerArea = 0.3;
  d8test::Check(Near(RequiredOutdoorAir(z), 55.0, 1e-12), "zone ventilation: 10 people and 100 m2 need 55 L/s");
  z.effectiveness = 0.8;
  d8test::Check(Near(RequiredOutdoorAir(z), 68.75, 1e-12), "zone ventilation: Ez 0.8 raises it to 68.75 L/s");
  z.supply = {40, 30};
  z.extractRequired = 20;
  z.extract = {10, 10};
  ZoneCheck c = CheckZone(z);
  d8test::Check(c.supplyOk && c.extractOk && Near(c.supplied, 70.0) && Near(c.required, 68.75) && Near(c.extracted, 20.0), "zone ventilation: 70 L/s supplied and 20 L/s extracted pass");
  z.supply = {40, 28.75};
  d8test::Check(CheckZone(z).supplyOk, "zone ventilation: a supply exactly equal to the requirement passes");
  z.supply = {40, 28.7};
  c = CheckZone(z);
  d8test::Check(!c.supplyOk && c.extractOk, "zone ventilation: 68.7 L/s supply fails, the extract is still fine");
  z.supply = {40, 30};
  z.extract = {10, 9.99};
  c = CheckZone(z);
  d8test::Check(c.supplyOk && !c.extractOk, "zone ventilation: 19.99 L/s extract fails the 20 L/s requirement");
  ZoneVentilation empty;
  empty.ratePerPerson = 2.5;
  empty.ratePerArea = 0.3;
  ZoneVentilation light;
  light.area = 10;
  light.people = 2;
  light.ratePerPerson = 0.5;
  light.ratePerArea = 0.25;
  d8test::Check(Near(RequiredOutdoorAir(light), 3.5, 1e-12), "zone ventilation: rates under 1 L/s are valid (0.5 x 2 + 0.25 x 10 = 3.5 L/s)");
  d8test::Check(Near(RequiredOutdoorAir(empty), 0.0) && CheckZone(empty).supplyOk && CheckZone(empty).extractOk, "zone ventilation: an empty zone needs nothing");
  ZoneVentilation bad = z;
  bad.effectiveness = 0.0;
  d8test::Check(Near(RequiredOutdoorAir(bad), -1.0, 0.0) && !CheckZone(bad).supplyOk, "zone ventilation: Ez 0 is invalid and fails");
  bad = z;
  bad.people = -1;
  d8test::Check(!CheckZone(bad).supplyOk, "zone ventilation: negative people fail");
  ZoneVentilation okZone = z;
  okZone.extract = {10, 10};
  ZoneVentilation shortSupply = z;
  shortSupply.supply = {10};
  shortSupply.extract = {10, 10};
  ZoneVentilation barelyShort = z;
  barelyShort.extract = {10, 9.9999999};
  ZoneVentilation barelyShortSupply = z;
  barelyShortSupply.supply = {40, 28.7499999};
  d8test::Check(!CheckZone(barelyShort).extractOk && !CheckZone(barelyShortSupply).supplyOk, "zone ventilation: a shortfall of 1e-7 L/s already fails");
  ZoneVentilation zeroFails = shortSupply;
  d8test::Check(FailingZones({zeroFails, okZone}) == std::vector<int>({0}), "zone ventilation: the first zone is listed when it fails");
  d8test::Check(FailingZones({okZone, shortSupply}) == std::vector<int>({1}) && FailingZones({okZone, okZone, z}) == std::vector<int>({2}), "zone ventilation: a failing last zone is listed");
  d8test::Check(FailingZones({okZone, shortSupply, z, empty}) == std::vector<int>({1, 2}), "zone ventilation: zones 1 (short supply) and 2 (short extract) are listed");
  d8test::Check(FailingZones({okZone, empty}).empty(), "zone ventilation: no failing zone gives an empty list");
}

// D8-ARCHICAD-SPLIT-5606 (flow rate entry and unit conversion): 1 L/s = 3.6 m3/h exactly; 1 m3/h = 0.2777778 L/s; 1 L/min = 1/60 L/s; 1 cfm = 0.3048^3/60 m3/s =
// 0.4719474432 L/s (the foot is exactly 0.3048 m); 1 US gpm = 0.003785411784/60 m3/s = 0.0630901964 L/s (the US gallon is exactly 3.785411784 L).
// Entry parses a number and a unit symbol (case-insensitive, optional space) and refuses unknown units, missing units, negative values and trailing text;
// display shows the value in the chosen unit with the stated number of decimals.
D8_EXTRA_TEST(Sq13FlowRateUnits) {
  d8test::Check(Near(FromCubicMetresPerSecond(ToCubicMetresPerSecond(1.0, FlowUnit::LitresPerSecond), FlowUnit::CubicMetresPerHour), 3.6, 1e-12), "flow units: 1 L/s is 3.6 m3/h");
  d8test::Check(Near(ToCubicMetresPerSecond(1.0, FlowUnit::CubicMetresPerHour) * 1000.0, 0.2777777777777778, 1e-15), "flow units: 1 m3/h is 0.27778 L/s");
  d8test::Check(Near(ToCubicMetresPerSecond(60.0, FlowUnit::LitresPerMinute), 1e-3, 1e-15), "flow units: 60 L/min is 1 L/s");
  d8test::Check(Near(ToCubicMetresPerSecond(1.0, FlowUnit::CubicFeetPerMinute) * 1000.0, 0.4719474432, 1e-12), "flow units: 1 cfm is 0.4719474432 L/s");
  d8test::Check(Near(ToCubicMetresPerSecond(1.0, FlowUnit::UsGallonsPerMinute) * 1000.0, 0.0630901964, 1e-10), "flow units: 1 gpm is 0.0630901964 L/s");
  d8test::Check(Near(ToCubicMetresPerSecond(2.5, FlowUnit::CubicMetresPerSecond), 2.5), "flow units: m3/s is the base unit");
  double si = -1;
  d8test::Check(ParseFlow("12.5 L/s", si) && Near(si, 0.0125, 1e-15), "flow entry: '12.5 L/s' is 0.0125 m3/s");
  d8test::Check(ParseFlow("45 m3/h", si) && Near(si, 0.0125, 1e-15), "flow entry: '45 m3/h' is the same flow");
  d8test::Check(ParseFlow("300cfm", si) && Near(si, 300.0 * 0.3048 * 0.3048 * 0.3048 / 60.0, 1e-12) && Near(si * 1000.0, 141.58423296, 1e-8), "flow entry: '300cfm' without a space is 141.584 L/s");
  d8test::Check(ParseFlow("  7 GPM ", si) && Near(si * 1000.0, 7.0 * 0.0630901964, 1e-9), "flow entry: case and surrounding blanks are ignored");
  d8test::Check(ParseFlow("90 l/min", si) && Near(si, 1.5e-3, 1e-15) && ParseFlow("0.5 m3/s", si) && Near(si, 0.5, 1e-15), "flow entry: L/min and m3/s");
  d8test::Check(ParseFlow("0 L/s", si) && Near(si, 0.0), "flow entry: zero is a flow");
  d8test::Check(!ParseFlow("12.5", si) && !ParseFlow("12.5 kg/s", si) && !ParseFlow("abc L/s", si) && !ParseFlow("", si) && !ParseFlow("-3 L/s", si) && !ParseFlow("5 L/s extra", si) && !ParseFlow("nan L/s", si),
                "flow entry: no unit, wrong unit, no number, negative values and trailing text are refused");
  d8test::Check(FormatFlow(0.0125, FlowUnit::LitresPerSecond, 1) == "12.5 L/s" && FormatFlow(0.0125, FlowUnit::CubicMetresPerHour, 2) == "45.00 m3/h", "flow display: 0.0125 m3/s is 12.5 L/s and 45.00 m3/h");
  d8test::Check(FormatFlow(0.0125, FlowUnit::CubicFeetPerMinute, 3) == "26.486 cfm" && FormatFlow(1.5e-3, FlowUnit::LitresPerMinute, 0) == "90 L/min" && FormatFlow(0.5, FlowUnit::CubicMetresPerSecond, 1) == "0.5 m3/s" &&
                    FormatFlow(1e-3, FlowUnit::UsGallonsPerMinute, 2) == "15.85 gpm",
                "flow display: cfm, L/min, m3/s and gpm with their symbols");
  d8test::Check(FormatFlow(0.0125, FlowUnit::LitresPerSecond, 12) == "12.500000000000 L/s" && FormatFlow(0.0125, FlowUnit::LitresPerSecond, 40) == "12.500000000000 L/s" && FormatFlow(0.0127, FlowUnit::LitresPerSecond, -3) == "13 L/s", "flow display: 12 decimals at most, none for a negative count");
  double back = 0;
  d8test::Check(ParseFlow(FormatFlow(0.0377, FlowUnit::LitresPerSecond, 6), back) && Near(back, 0.0377, 1e-9), "flow entry: a displayed value is read back");
}

// D8-ARCHICAD-MEP-0020 (elbow and transition geometry): the centre-line radius of an elbow is the bend factor times the diameter (D 0.2, factor 1.5 -> 0.3 m); a
// 90 degree turn has arc length R pi/2 = 0.4712389 m and tangent length R tan 45 = 0.3 m; 60 degrees gives tangent R tan 30 = 0.1732051.  A transition between
// diameters d1 and d2 with the included angle alpha has the length |d2 - d1| / (2 tan(alpha/2)): 0.2 -> 0.3 at 30 degrees is 0.05/tan 15 = 0.1866025 m, at 60 degrees
// 0.0866025 m, and swapping the ends changes nothing; equal diameters need none.  Angles outside (0, 180) degrees are refused.
D8_EXTRA_TEST(Sq13ElbowAndTransitionGeometry) {
  d8test::Check(Near(ElbowCentreRadius(0.2, 1.5), 0.3, 1e-15) && Near(ElbowCentreRadius(0.2, 1.0), 0.2, 1e-15), "elbow: radius = bend factor x diameter");
  d8test::Check(Near(ElbowArcLength(0.2, 1.5, 90.0), 0.47123889803846897, 1e-12) && Near(ElbowArcLength(0.2, 1.5, 45.0), 0.23561944901923448, 1e-12), "elbow: arc length R x turn angle");
  d8test::Check(Near(ElbowTangentLength(0.2, 1.5, 90.0), 0.3, 1e-12) && Near(ElbowTangentLength(0.2, 1.5, 60.0), 0.17320508075688773, 1e-12), "elbow: tangent length R tan(turn/2)");
  d8test::Check(ElbowTangentLength(0.2, 1.5, 0.0) == -1.0 && ElbowTangentLength(0.2, 1.5, 180.0) == -1.0 && ElbowTangentLength(0.2, 1.5, -10.0) == -1.0 && ElbowTangentLength(0.2, 1.5, 179.0) > 30.0, "elbow: a turn of 0, 180 or less than 0 degrees has no tangent");
  d8test::Check(Near(TransitionLength(0.2, 0.3, 30.0), 0.18660254037844388, 1e-12) && Near(TransitionLength(0.2, 0.3, 60.0), 0.08660254037844387, 1e-12), "transition: 0.2 -> 0.3 is 0.18660 m at 30 degrees, 0.08660 m at 60");
  d8test::Check(Near(TransitionLength(0.3, 0.2, 30.0), TransitionLength(0.2, 0.3, 30.0), 1e-15) && Near(TransitionLength(0.25, 0.25, 30.0), 0.0, 1e-15), "transition: symmetric in the diameters, none for equal ones");
  d8test::Check(TransitionLength(0.2, 0.3, 0.0) == -1.0 && TransitionLength(0.2, 0.3, 180.0) == -1.0 && TransitionLength(0.2, 0.3, -5.0) == -1.0 && TransitionLength(0.2, 0.3, 179.0) > 0.0 && TransitionLength(0.2, 0.3, 179.0) < 0.01, "transition: an included angle outside (0, 180) is refused");
  d8test::Check(Near(TransitionLength(0.2, 0.3, 0.5), 11.459083180471996, 1e-9), "transition: a gentle 0.5 degree transition is 11.4591 m long");
  d8test::Check(Near(TransitionLength(0.1, 0.5, 90.0), 0.2, 1e-12), "transition: at a 90 degree included angle the length is half the diameter difference");
}

// D8-ARCHICAD-MEP-0029 (size mismatches): a connection whose two port diameters differ by more than the tolerance (strictly) is a mismatch; the repair is a
// transition of the length |dA - dB| / (2 tan(alpha/2)).  Connections: 0.2/0.2 (fine), 0.2/0.25 at alpha 40 degrees (mismatch, 0.05/(2 tan 20) = 0.0686869 m),
// 0.3/0.25 (mismatch, same length), 0.2/0.2005 (within tolerance 0.001: fine), 0.2/0.2011 (1.1 mm: mismatch).
D8_EXTRA_TEST(Sq13SizeMismatchRepair) {
  const std::vector<PortConn> cs = {{0, 1, 0.2, 0.2}, {1, 2, 0.2, 0.25}, {2, 3, 0.3, 0.25}, {3, 4, 0.2, 0.2005}, {4, 5, 0.2, 0.2011}};
  const std::vector<Mismatch> m = FindMismatches(cs, 0.001, 40.0);
  d8test::Check(m.size() == 3 && m[0].conn == 1 && m[1].conn == 2 && m[2].conn == 4, "size mismatch: connections 1, 2 and 4 are mismatched");
  d8test::Check(Near(m[0].length, 0.05 / (2.0 * std::tan(20.0 * kPi / 180.0)), 1e-12) && Near(m[0].length, 0.06868693548636556, 1e-12) && Near(m[1].length, m[0].length, 1e-15),
                "size mismatch: the repair transition is 0.06869 m for a 0.05 m difference at 40 degrees");
  d8test::Check(Near(m[2].length, 0.0011 / (2.0 * std::tan(20.0 * kPi / 180.0)), 1e-12), "size mismatch: a 1.1 mm difference gets its own proportionally shorter transition");
  const std::vector<PortConn> first = {{0, 1, 0.2, 0.3}, {1, 2, 0.3, 0.3}};
  d8test::Check(FindMismatches(first, 0.001, 40.0).size() == 1 && FindMismatches(first, 0.001, 40.0)[0].conn == 0, "size mismatch: the first connection is checked too");
  const std::vector<Mismatch> tight = FindMismatches(cs, 0.0, 40.0);
  d8test::Check(tight.size() == 4 && tight[0].conn == 1 && tight[1].conn == 2 && tight[2].conn == 3 && tight[3].conn == 4, "size mismatch: with tolerance 0 the 0.5 mm difference also counts");
  d8test::Check(FindMismatches(cs, 0.1, 40.0).empty() && FindMismatches({}, 0.001, 40.0).empty(), "size mismatch: a wide tolerance and an empty list find nothing");
  d8test::Check(Near(FindMismatches(cs, 0.001, 0.5)[0].length, 0.05 / (2.0 * std::tan(0.25 * kPi / 180.0)), 1e-9) && FindMismatches(cs, 0.001, 0.5)[0].length > 5.0, "size mismatch: a 0.5 degree repair transition is about 5.7 m long");
  d8test::Check(FindMismatches(cs, 0.001, 180.0)[0].length == -1.0 && FindMismatches(cs, 0.001, 179.0)[0].length > 0.0, "size mismatch: an included angle of exactly 180 degrees marks the repair length invalid");
  d8test::Check(FindMismatches(cs, 0.001, 0.0)[0].length == -1.0, "size mismatch: an unusable transition angle marks the repair length invalid");
}

}  // namespace
