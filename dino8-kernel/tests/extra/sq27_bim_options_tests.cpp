// SQ27 bim: tests of include/dino8/kernel/sq27_bim_options.h for the Register rows D8-FORMA-LAYOUT-0002 (state goals and rank options by them) and D8-FORMA-SITE-0007 (compare
// proposals side by side). Every expected score, difference and percentage below was worked out by hand from the rules written next to the test.
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq27_bim_options.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

DesignOption Opt(const std::string& name, double eff, double gfa, double daylight, double noise, std::vector<double> units) {
  DesignOption o;
  o.name = name;
  o.metrics = {{"efficiency", eff}, {"gfa", gfa}, {"daylight", daylight}, {"noise", noise}};
  o.unit_counts = std::move(units);
  return o;
}

// D8-FORMA-LAYOUT-0002: "Let the user state goals (unit mix, areas, daylight, efficiency) and rank options by them."
// Clauses: (1) satisfaction of an at-least goal is min(1, value/target), of an at-most goal min(1, target/value), of a near goal max(0, 1 - |value - target|/tolerance), of a unit-mix goal
// 1 - half the sum of |share - target share|; (2) the score is the weighted mean of the satisfactions; (3) options are ranked by decreasing score, equal scores keeping the input order;
// (4) a negative value counts as 0 for at-least, no units give 0 for the mix; (5) refusals.
// Hand values: goals efficiency >= 0.8 (weight 2), gfa near 10000 +- 5000, daylight >= 0.5, noise <= 55, mix 25/50/25 (weight 2); weights add up to 7.
// A (0.85, 12000, 0.4, 60, units 10/20/10): satisfactions 1, 0.6, 0.8, 55/60, 1 -> (2 + 0.6 + 0.8 + 0.916667 + 2)/7 = 0.902381.
// B (0.72, 9500, 0.6, 50, units 20/20/0): 0.9, 0.9, 1, 1, 0.75 -> (1.8 + 0.9 + 1 + 1 + 1.5)/7 = 0.885714.   C (0.8, 10000, 0.3, 55, units 5/10/5): 1, 1, 0.6, 1, 1 -> 6.6/7 = 0.942857.
D8_EXTRA_TEST(Sq27BimRankOptionsByGoals) {
  const std::vector<MetricGoal> goals = {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 2.0}, {"gfa", GoalKind::Near, 10000.0, 5000.0, 1.0}, {"daylight", GoalKind::AtLeast, 0.5, 0.0, 1.0}, {"noise", GoalKind::AtMost, 55.0, 0.0, 1.0}};
  const std::vector<MixGoal> mix = {{{0.25, 0.5, 0.25}, 2.0}};
  const std::vector<DesignOption> opts = {Opt("A", 0.85, 12000, 0.4, 60, {10, 20, 10}), Opt("B", 0.72, 9500, 0.6, 50, {20, 20, 0}), Opt("C", 0.8, 10000, 0.3, 55, {5, 10, 5})};
  const RankResult r = RankOptions(opts, goals, mix);
  d8test::Check(r.ok && r.ranked.size() == 3 && r.ranked[0].index == 2 && r.ranked[1].index == 0 && r.ranked[2].index == 1, "ranking: C (0.9429) before A (0.9024) before B (0.8857)");
  d8test::Check(r.ok && Near(r.ranked[0].score, 6.6 / 7.0) && Near(r.ranked[1].score, (2 + 0.6 + 0.8 + 55.0 / 60.0 + 2) / 7.0) && Near(r.ranked[2].score, 6.2 / 7.0), "scores 6.6/7, 6.3167/7 and 6.2/7");
  d8test::Check(r.ok && r.ranked[1].satisfaction.size() == 5 && Near(r.ranked[1].satisfaction[0], 1.0) && Near(r.ranked[1].satisfaction[1], 0.6) && Near(r.ranked[1].satisfaction[2], 0.8) && Near(r.ranked[1].satisfaction[3], 55.0 / 60.0) && Near(r.ranked[1].satisfaction[4], 1.0) &&
                    Near(r.ranked[2].satisfaction[0], 0.9) && Near(r.ranked[2].satisfaction[1], 0.9) && Near(r.ranked[2].satisfaction[2], 1.0) && Near(r.ranked[2].satisfaction[3], 1.0) && Near(r.ranked[2].satisfaction[4], 0.75),
                "satisfactions of A: 1, 0.6, 0.8, 0.9167, 1; of B: 0.9, 0.9, 1, 1 and a mix of 0.75 (shares 0.5/0.5/0 against 0.25/0.5/0.25)");
  std::vector<DesignOption> tie = opts;
  tie.push_back(tie[2]);
  tie[3].name = "D";
  const RankResult t = RankOptions(tie, goals, mix);
  d8test::Check(t.ok && t.ranked.size() == 4 && t.ranked[0].index == 2 && t.ranked[1].index == 3 && t.ranked[2].index == 0 && t.ranked[3].index == 1, "equal scores keep the input order: C (2) before its copy D (3)");
  std::vector<DesignOption> ord = {tie[3], tie[2]};
  ord[0].name = "first";
  const RankResult t2 = RankOptions(ord, goals, mix);
  d8test::Check(t2.ok && t2.ranked[0].index == 0 && t2.ranked[1].index == 1 && RankOptions({}, goals, mix).ok && RankOptions({}, goals, mix).ranked.empty(), "two equal options stay in input order whatever their names; no options rank to an empty list");
  // single goals
  const std::vector<DesignOption> two = {Opt("a", -5, 7000, 0, 110, {0, 0, 0}), Opt("b", 0.4, 16000, 1.0, 55, {1, 0, 0})};
  const RankResult g1 = RankOptions(two, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 1.0}}, {});
  d8test::Check(g1.ok && Near(g1.ranked[0].score, 0.5) && g1.ranked[0].index == 1 && Near(g1.ranked[1].score, 0.0) && g1.ranked[1].index == 0, "at least 0.8: 0.4 gives 0.5; a negative value gives 0");
  const RankResult g2 = RankOptions(two, {{"noise", GoalKind::AtMost, 55.0, 0.0, 1.0}}, {});
  d8test::Check(g2.ok && Near(g2.ranked[0].score, 1.0) && g2.ranked[0].index == 1 && Near(g2.ranked[1].score, 0.5), "at most 55: exactly 55 gives 1, 110 gives 0.5");
  const RankResult g3 = RankOptions(two, {{"gfa", GoalKind::Near, 10000.0, 5000.0, 1.0}}, {});
  d8test::Check(g3.ok && g3.ranked[0].index == 0 && Near(g3.ranked[0].score, 0.4) && Near(g3.ranked[1].score, 0.0), "near 10000 +- 5000: 7000 gives 0.4, 16000 lies beyond the band and gives 0");
  const RankResult g4 = RankOptions(two, {}, {{{0.5, 0.5, 0.0}, 1.0}});
  d8test::Check(g4.ok && g4.ranked[0].index == 1 && Near(g4.ranked[0].score, 0.5) && Near(g4.ranked[1].score, 0.0), "mix goal 50/50/0: all units of type 1 give 1 - (0.5 + 0.5 + 0)/2 = 0.5; no units give 0");
  const RankResult g5 = RankOptions(two, {{"gfa", GoalKind::Near, 10000.0, 5000.0, 3.0}, {"daylight", GoalKind::AtLeast, 0.5, 0.0, 0.0}}, {});
  d8test::Check(g5.ok && Near(g5.ranked[0].score, 0.4 * 3.0 / 3.0) && g5.ranked[0].index == 0, "a goal of weight 0 does not count: only the weight-3 goal decides (7000 gives 0.4 of the mean)");
  // close scores are still ordered: 1.25e-6 apart
  const RankResult close = RankOptions({Opt("lo", 0.799999, 1, 1, 1, {1}), Opt("hi", 0.8, 1, 1, 1, {1})}, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 1.0}}, {});
  d8test::Check(close.ok && close.ranked[0].index == 1 && close.ranked[1].index == 0 && Near(close.ranked[0].score - close.ranked[1].score, 1.25e-6, 1e-9), "scores 1.25e-6 apart are still ranked (0.8 before 0.799999)");
  // refusals
  const std::vector<MetricGoal> one = {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 1.0}};
  d8test::Check(!RankOptions(opts, {}, {}).ok && !RankOptions(opts, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, -1.0}}, {}).ok && !RankOptions(opts, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 0.0}}, {}).ok && !RankOptions(opts, {{"efficiency", GoalKind::AtLeast, 0.0, 0.0, 1.0}}, {}).ok &&
                    !RankOptions(opts, {{"efficiency", GoalKind::AtMost, -1.0, 0.0, 1.0}}, {}).ok && !RankOptions(opts, {{"gfa", GoalKind::Near, 1.0, 0.0, 1.0}}, {}).ok && !RankOptions(opts, {{"nothing", GoalKind::AtLeast, 1.0, 0.0, 1.0}}, {}).ok && RankOptions(opts, one, {}).ok,
                "refused: no goals, a negative weight, weights adding up to 0, a target of 0 or less, a near goal without tolerance, a metric the options lack");
  std::vector<DesignOption> inf = opts;
  inf[1].metrics["efficiency"] = INFINITY;
  d8test::Check(!RankOptions(inf, one, {}).ok && !RankOptions(opts, one, {{{0.5, 0.5}, 1.0}}).ok && !RankOptions(opts, {}, {{{0.5, 0.6, -0.1}, 1.0}}).ok && !RankOptions(opts, {}, {{{0.5, 0.25, 0.2}, 1.0}}).ok && !RankOptions(opts, {}, {{{0.25, 0.5, 0.25}, -0.5}}).ok && !RankOptions(opts, {}, {{{0.25, 0.5, 0.25 + 1e-5}, 1.0}}).ok && !RankOptions({Opt("inf", 1, 1, 1, 1, {1, INFINITY, 1})}, {}, {{{0.25, 0.5, 0.25}, 1.0}}).ok && RankOptions(opts, {}, {{{0.25, 0.5, 0.25}, 1.0}}).ok &&
                    !RankOptions({Opt("neg", 1, 1, 1, 1, {1, -1, 1})}, {}, {{{0.25, 0.5, 0.25}, 1.0}}).ok && !RankOptions({Opt("nan", 1, 1, 1, 1, {1, std::nan(""), 1})}, {}, {{{0.25, 0.5, 0.25}, 1.0}}).ok && RankOptions(opts, {}, {{{0.25, 0.5, 0.25 + 1e-12}, 1.0}}).ok,
                "refused: a non-finite metric, unit counts of the wrong number, a negative share, shares adding up to 0.95 or to 1.00001, a mix weight of -0.5, an infinite unit count, a negative or NaN unit count; shares within 1e-9 of 1 are fine");
  d8test::Check(!RankOptions(opts, {}, {}).error.empty() && !RankOptions(opts, {{"nothing", GoalKind::AtLeast, 1.0, 0.0, 1.0}}, {}).error.empty() && !RankOptions(opts, one, {{{0.5, 0.5}, 1.0}}).error.empty() && !RankOptions(opts, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, 0.0}}, {}).error.empty() && !RankOptions(opts, {}, {{{0.5, 0.6, -0.1}, 1.0}}).error.empty() && !RankOptions(opts, {}, {{{0.5, 0.25, 0.2}, 1.0}}).error.empty() &&
                    !RankOptions(opts, {{"efficiency", GoalKind::AtLeast, 0.8, 0.0, -1.0}}, {}).error.empty() && !RankOptions(opts, {{"gfa", GoalKind::Near, 1.0, 0.0, 1.0}}, {}).error.empty() && !RankOptions(opts, {}, {{{0.25, 0.5, 0.25}, -0.5}}).error.empty() && RankOptions(opts, one, {}).error.empty() && RankOptions(opts, {}, {}).ranked.empty(),
                "ranking refusals carry a message and no ranking");
}

// D8-FORMA-SITE-0007: "Compare proposals side by side on area metrics and analysis results in tables and charts."
// Clauses: (1) per metric the value of each proposal, the difference to the baseline proposal and its percentage change (NaN against a baseline of 0); (2) the best proposal (largest when
// higher is better, else smallest; the lowest index on a tie); (3) bar lengths for a chart: value over the largest absolute value, 0 when all are 0; (4) refusals.
// Hand values: area 1000, 1200, 900 (baseline 0): differences 0, 200, -100, percent 0, 20, -10, best 1, bars 0.8333, 1, 0.75; cost 50, 55, 45 (lower is better): +5, -5, best 2, bars 50/55, 1, 45/55;
// efficiency 0.8, 0.78, 0.85: -0.02, +0.05, percent -2.5, 6.25. Baseline 1: area differences -200, 0, -300, percent -16.667, 0, -25.
D8_EXTRA_TEST(Sq27BimCompareProposals) {
  auto prop = [](const std::string& n, double area, double cost, double eff) {
    DesignOption o;
    o.name = n;
    o.metrics = {{"area", area}, {"cost", cost}, {"eff", eff}};
    return o;
  };
  const std::vector<DesignOption> p = {prop("P0", 1000, 50, 0.8), prop("P1", 1200, 55, 0.78), prop("P2", 900, 45, 0.85)};
  const std::vector<MetricColumn> cols = {{"area", true}, {"cost", false}, {"eff", true}};
  const Comparison c = CompareProposals(p, cols, 0);
  d8test::Check(c.ok && c.rows.size() == 3 && c.rows[0].metric == "area" && c.rows[1].metric == "cost" && c.rows[2].metric == "eff" && c.rows[0].value.size() == 3 && Near(c.rows[0].value[1], 1200) && Near(c.rows[0].difference[1], 200) && Near(c.rows[0].difference[2], -100) && Near(c.rows[0].difference[0], 0) &&
                    Near(c.rows[0].percent[1], 20.0) && Near(c.rows[0].percent[2], -10.0) && Near(c.rows[0].percent[0], 0.0) && c.rows[0].best == 1 && Near(c.rows[0].bar[0], 1000.0 / 1200.0) && Near(c.rows[0].bar[1], 1.0) && Near(c.rows[0].bar[2], 0.75),
                "area: values 1000, 1200, 900, differences 0, 200, -100, percentages 0, 20, -10, best the second proposal, bars 0.8333, 1, 0.75");
  d8test::Check(c.ok && Near(c.rows[1].difference[1], 5) && Near(c.rows[1].difference[2], -5) && Near(c.rows[1].percent[1], 10.0) && Near(c.rows[1].percent[2], -10.0) && c.rows[1].best == 2 && Near(c.rows[1].bar[0], 50.0 / 55.0) && Near(c.rows[1].bar[2], 45.0 / 55.0) && Near(c.rows[1].bar[1], 1.0),
                "cost (lower is better): +5, -5, +10 and -10 percent, the cheapest (third) is best, bars 0.9091, 1, 0.8182");
  d8test::Check(c.ok && Near(c.rows[2].difference[1], -0.02) && Near(c.rows[2].difference[2], 0.05) && Near(c.rows[2].percent[1], -2.5) && Near(c.rows[2].percent[2], 6.25) && c.rows[2].best == 2 && Near(c.rows[2].bar[0], 0.8 / 0.85) && Near(c.rows[2].bar[1], 0.78 / 0.85), "efficiency: -0.02 and +0.05, -2.5 and +6.25 percent, third best");
  const Comparison c1 = CompareProposals(p, cols, 1);
  d8test::Check(c1.ok && Near(c1.rows[0].difference[0], -200) && Near(c1.rows[0].difference[1], 0) && Near(c1.rows[0].difference[2], -300) && Near(c1.rows[0].percent[0], -200.0 / 1200.0 * 100.0) && Near(c1.rows[0].percent[2], -25.0) && c1.rows[0].best == 1, "baseline the second proposal: differences -200, 0, -300 and percentages -16.667, 0, -25; the best stays the second");
  std::vector<DesignOption> z = {prop("a", 0, 1, 1), prop("b", 4, 1, 1), prop("c", 8, 1, 1)};
  const Comparison cz = CompareProposals(z, {{"area", true}}, 0);
  d8test::Check(cz.ok && std::isnan(cz.rows[0].percent[0]) && std::isnan(cz.rows[0].percent[1]) && std::isnan(cz.rows[0].percent[2]) && Near(cz.rows[0].difference[2], 8.0) && cz.rows[0].best == 2, "a baseline value of 0 gives NaN percentages, the differences are still 0, 4, 8");
  std::vector<DesignOption> ties = {prop("a", 5, 7, 1), prop("b", 5, 7, 1), prop("c", 3, 9, 1)};
  const Comparison ct = CompareProposals(ties, {{"area", true}, {"cost", false}}, 0);
  d8test::Check(ct.ok && ct.rows[0].best == 0 && ct.rows[1].best == 0, "ties go to the lowest index: values 5, 5, 3 higher is better and 7, 7, 9 lower is better both give the first");
  std::vector<DesignOption> neg = {prop("a", -4, 0, 0), prop("b", 2, 0, 0)};
  const Comparison cn = CompareProposals(neg, {{"area", true}, {"cost", true}}, 0);
  d8test::Check(cn.ok && Near(cn.rows[0].bar[0], -1.0) && Near(cn.rows[0].bar[1], 0.5) && cn.rows[0].best == 1 && Near(cn.rows[1].bar[0], 0.0) && Near(cn.rows[1].bar[1], 0.0) && cn.rows[1].best == 0, "bars use the largest absolute value (-4 gives -1, 2 gives 0.5); all zero gives bars of 0");
  d8test::Check(!CompareProposals({}, cols, 0).ok && !CompareProposals(p, {}, 0).ok && !CompareProposals(p, cols, -1).ok && !CompareProposals(p, cols, 3).ok && CompareProposals(p, cols, 2).ok && !CompareProposals(p, {{"nothing", true}}, 0).ok, "refused: no proposals, no columns, a baseline of -1 or 3 for three proposals (2 is fine), an unknown metric");
  std::vector<DesignOption> bad = p;
  bad[2].metrics["area"] = std::nan("");
  std::vector<DesignOption> bad2 = p;
  bad2[1].metrics["cost"] = INFINITY;
  std::vector<DesignOption> bad3 = p;
  bad3[2].metrics.erase("eff");
  d8test::Check(!CompareProposals(bad, cols, 0).ok && !CompareProposals(bad2, cols, 0).ok && !CompareProposals(bad3, cols, 0).ok && CompareProposals(bad3, {{"area", true}}, 0).ok, "refused: a NaN or infinite value and a proposal without the metric (a column that all proposals have still works)");
  d8test::Check(!CompareProposals({}, cols, 0).error.empty() && !CompareProposals(p, {}, 0).error.empty() && !CompareProposals(p, cols, 5).error.empty() && !CompareProposals(p, {{"nothing", true}}, 0).error.empty() && !CompareProposals(bad, cols, 0).error.empty() && CompareProposals(p, cols, 0).error.empty() && CompareProposals(p, cols, 5).rows.empty(), "comparison refusals carry a message and no rows");
}

}  // namespace
