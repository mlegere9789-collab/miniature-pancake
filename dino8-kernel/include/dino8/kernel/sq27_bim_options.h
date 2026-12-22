#pragma once

#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::sq27 {

// SQ27 bim: ranking and comparing design options on numbers (area metrics, analysis results). Plain numbers.

// ---------------------------------------------------------------------------------------------------------------------------
// Goals and ranking. An option carries named metrics and the counts of its dwelling units per unit type. Every goal gives each option a satisfaction in [0, 1]:
//   AtLeast: 1 when value >= target, else value / target (target above 0; a negative value counts as 0).
//   AtMost:  1 when value <= target, else target / value (target above 0).
//   Near:    max(0, 1 - |value - target| / tolerance) (tolerance above 0).
//   Mix:     the unit counts are turned into shares (count / total; all 0 when there are no units) and compared with the target shares:
//            1 - (sum of |share - target share|) / 2, the total variation distance, so 1 for the same mix and 0 for mixes with nothing in common.
// The score of an option is the weighted mean of its satisfactions (weights not negative, their sum above 0). Options are ranked by decreasing score; equal scores keep the
// order of the input (the lower index first). Scores that differ by less than 1e-12 count as equal.
enum class GoalKind { AtLeast, AtMost, Near };
struct MetricGoal {
  std::string metric;
  GoalKind kind = GoalKind::AtLeast;
  double target = 0;
  double tolerance = 0;      // Near only
  double weight = 1.0;
};
struct MixGoal {
  std::vector<double> target_share;   // one per unit type; not negative, adding up to 1 within 1e-9
  double weight = 1.0;
};
struct DesignOption {
  std::string name;
  std::map<std::string, double> metrics;
  std::vector<double> unit_counts;    // per unit type, not negative
};
struct RankedOption {
  int index = 0;                      // index into the input list
  double score = 0;
  std::vector<double> satisfaction;   // one per metric goal in order, then the mix goal when there is one
};
struct RankResult {
  bool ok = false;
  std::string error;
  std::vector<RankedOption> ranked;   // best first
};
// Refused (ok false): no goals at all, a negative weight, weights adding up to 0, a metric goal whose target is not above 0 (AtLeast, AtMost) or whose tolerance is not above 0 (Near),
// an option missing a metric a goal names, a non-finite metric, a mix goal whose shares are negative or do not add up to 1, an option whose unit counts do not match the shares in
// number or are negative.
RankResult RankOptions(const std::vector<DesignOption>& options, const std::vector<MetricGoal>& goals, const std::vector<MixGoal>& mix);

// ---------------------------------------------------------------------------------------------------------------------------
// Side-by-side comparison of proposals. For every metric: the value of each proposal, the difference to the baseline proposal, the percentage change against the baseline (NaN
// when the baseline value is 0), the index of the best proposal (the largest value when higher is better, else the smallest; the lowest index on a tie) and bar lengths for a
// chart: value divided by the largest absolute value of that metric over the proposals (0 when that is 0).
struct MetricColumn {
  std::string metric;
  bool higher_is_better = true;
};
struct ComparedMetric {
  std::string metric;
  std::vector<double> value;
  std::vector<double> difference;     // value - baseline value
  std::vector<double> percent;        // 100 x difference / baseline value
  int best = 0;
  std::vector<double> bar;
};
struct Comparison {
  bool ok = false;
  std::string error;
  std::vector<ComparedMetric> rows;   // one per column, in order
};
// Refused: no proposals or no columns, a baseline index outside the proposals, a proposal missing a metric, a non-finite value.
Comparison CompareProposals(const std::vector<DesignOption>& proposals, const std::vector<MetricColumn>& columns, int baseline);

}  // namespace dino8::kernel::sq27
