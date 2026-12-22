#include "dino8/kernel/sq27_bim_options.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace dino8::kernel::sq27 {

namespace {

RankResult Failure(const std::string& why) {
  RankResult r;
  r.error = why;
  return r;
}

}  // namespace

RankResult RankOptions(const std::vector<DesignOption>& options, const std::vector<MetricGoal>& goals, const std::vector<MixGoal>& mix) {
  if (goals.empty() && mix.empty()) return Failure("no goals");
  double weight_sum = 0;
  for (const MetricGoal& g : goals) {
    if (g.weight < 0.0) return Failure("a weight is negative");
    if (g.kind == GoalKind::Near ? !(g.tolerance > 0.0) : !(g.target > 0.0)) return Failure("a goal has an unusable target or tolerance");
    weight_sum += g.weight;
  }
  for (const MixGoal& m : mix) {
    if (m.weight < 0.0) return Failure("a weight is negative");
    double sum = 0;
    for (double s : m.target_share) {
      if (s < 0.0) return Failure("a target share is negative");
      sum += s;
    }
    if (std::fabs(sum - 1.0) > 1e-9) return Failure("the target shares do not add up to 1");
    weight_sum += m.weight;
  }
  if (!(weight_sum > 0.0)) return Failure("the weights add up to 0");
  std::vector<RankedOption> all;
  for (size_t oi = 0; oi < options.size(); ++oi) {
    const DesignOption& o = options[oi];
    RankedOption ro;
    ro.index = static_cast<int>(oi);
    double total = 0;
    for (const MetricGoal& g : goals) {
      const auto it = o.metrics.find(g.metric);
      if (it == o.metrics.end() || !std::isfinite(it->second)) return Failure("an option lacks a metric or has a non-finite one: " + g.metric);
      const double v = it->second;
      double s = 0;
      switch (g.kind) {
        case GoalKind::AtLeast: s = v >= g.target ? 1.0 : std::max(0.0, v) / g.target; break;
        case GoalKind::AtMost: s = v <= g.target ? 1.0 : g.target / v; break;
        case GoalKind::Near: s = std::max(0.0, 1.0 - std::fabs(v - g.target) / g.tolerance); break;
      }
      ro.satisfaction.push_back(s);
      total += g.weight * s;
    }
    for (const MixGoal& m : mix) {
      if (o.unit_counts.size() != m.target_share.size()) return Failure("the unit counts do not match the unit types of the mix goal");
      double count_sum = 0;
      for (double c : o.unit_counts) {
        if (!(c >= 0.0) || !std::isfinite(c)) return Failure("a unit count is negative or not finite");
        count_sum += c;
      }
      double distance = 0;
      for (size_t i = 0; i < m.target_share.size(); ++i) {
        const double share = count_sum > 0.0 ? o.unit_counts[i] / count_sum : 0.0;
        distance += std::fabs(share - m.target_share[i]);
      }
      const double s = count_sum > 0.0 ? 1.0 - distance / 2.0 : 0.0;
      ro.satisfaction.push_back(s);
      total += m.weight * s;
    }
    ro.score = total / weight_sum;
    all.push_back(ro);
  }
  // stable insertion by decreasing score; equal scores keep the input order
  RankResult r;
  for (const RankedOption& ro : all) {
    size_t pos = r.ranked.size();
    while (pos > 0 && ro.score > r.ranked[pos - 1].score + 1e-12) --pos;
    r.ranked.insert(r.ranked.begin() + static_cast<std::ptrdiff_t>(pos), ro);
  }
  r.ok = true;
  return r;
}

Comparison CompareProposals(const std::vector<DesignOption>& proposals, const std::vector<MetricColumn>& columns, int baseline) {
  Comparison c;
  if (proposals.empty() || columns.empty()) {
    c.error = "nothing to compare";
    return c;
  }
  if (baseline < 0 || baseline >= static_cast<int>(proposals.size())) {
    c.error = "the baseline is not one of the proposals";
    return c;
  }
  for (const MetricColumn& col : columns) {
    ComparedMetric row;
    row.metric = col.metric;
    for (const DesignOption& p : proposals) {
      const auto it = p.metrics.find(col.metric);
      if (it == p.metrics.end() || !std::isfinite(it->second)) {
        c.error = "a proposal lacks the metric or has a non-finite value: " + col.metric;
        return c;
      }
      row.value.push_back(it->second);
    }
    const double base = row.value[static_cast<size_t>(baseline)];
    double biggest = 0;
    for (size_t i = 0; i < row.value.size(); ++i) {
      row.difference.push_back(row.value[i] - base);
      row.percent.push_back(base != 0.0 ? 100.0 * (row.value[i] - base) / base : std::numeric_limits<double>::quiet_NaN());
      biggest = std::max(biggest, std::fabs(row.value[i]));
      const bool better = col.higher_is_better ? row.value[i] > row.value[static_cast<size_t>(row.best)] : row.value[i] < row.value[static_cast<size_t>(row.best)];
      if (better) row.best = static_cast<int>(i);
    }
    for (double v : row.value) row.bar.push_back(biggest > 0.0 ? v / biggest : 0.0);
    c.rows.push_back(row);
  }
  c.ok = true;
  return c;
}

}  // namespace dino8::kernel::sq27
