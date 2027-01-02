// SQ13 bim squad: construction cost against a budget and energy carriers (emission, primary energy and price factors, electricity production mix).  Expected values
// are hand sums derived in the comments.  The factor values are authored for the test, they are not published national values.  Code: src/sq13_bim.cpp.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq13bim;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// D8-FORMA-ANALYSIS-0032 (cost from the area program and unit rates, compared with a budget): residential 4200 m2 x 1850 = 7,770,000, parking 1500 x 900 = 1,350,000 and
// landscape 800 x 150 = 120,000 give 9,240,000.  Against 10,000,000: remaining 760,000, utilisation 92.4 %, within.  A budget of exactly 9,240,000 passes (remaining 0,
// 100 %), 9,239,999 fails (remaining -1).  Proposals with totals 9.24, 7.5, 8.1 and 7.5 million rank 1, 3, 2, 0 (ties keep their order).  A negative area or rate, a zero
// or negative budget are refused; no lines cost 0.
D8_EXTRA_TEST(Sq13ConstructionCostAgainstBudget) {
  const std::vector<CostLine> prog = {{"residential", 4200, 1850}, {"parking", 1500, 900}, {"landscape", 800, 150}};
  CostEstimate e = EstimateCost(prog, 10000000.0);
  d8test::Check(e.ok && Near(e.total, 9240000.0, 1e-6) && e.lineCost.size() == 3 && Near(e.lineCost[0], 7770000.0) && Near(e.lineCost[1], 1350000.0) && Near(e.lineCost[2], 120000.0), "cost: the area program costs 7.77 + 1.35 + 0.12 = 9.24 million");
  d8test::Check(Near(e.remaining, 760000.0, 1e-6) && Near(e.utilisationPercent, 92.4, 1e-9) && e.withinBudget, "cost: against 10 million 760,000 remain, 92.4 % used, within the budget");
  e = EstimateCost(prog, 9240000.0);
  d8test::Check(e.ok && e.withinBudget && Near(e.remaining, 0.0, 1e-6) && Near(e.utilisationPercent, 100.0, 1e-9), "cost: a budget equal to the cost is met (100 %)");
  e = EstimateCost(prog, 9239999.0);
  d8test::Check(e.ok && !e.withinBudget && Near(e.remaining, -1.0, 1e-6) && e.utilisationPercent > 100.0, "cost: one unit over the budget is not within it");
  e = EstimateCost({}, 5.0);
  d8test::Check(e.ok && Near(e.total, 0.0) && e.withinBudget && Near(e.utilisationPercent, 0.0), "cost: no lines cost nothing");
  e = EstimateCost({{"a", 10, 5}, {"b", -1, 5}}, 1000.0);
  d8test::Check(!e.ok && e.error == "area and rate must not be negative" && e.lineCost.empty() && Near(e.total, 0.0), "cost: a negative area is refused with no partial result");
  d8test::Check(!EstimateCost({{"a", 10, -5}}, 1000.0).ok && !EstimateCost(prog, 0.0).ok && !EstimateCost(prog, -5.0).ok && EstimateCost(prog, 0.0).error == "the budget must be positive", "cost: a negative rate, a zero budget and a negative budget are refused");
  d8test::Check(EstimateCost({{"a", 0, 100}, {"b", 10, 0}}, 1.0).ok && Near(EstimateCost({{"a", 0, 100}, {"b", 10, 0}}, 1.0).total, 0.0), "cost: a zero area or a zero rate is allowed");
  d8test::Check(RankByCost({9.24e6, 7.5e6, 8.1e6, 7.5e6}) == std::vector<int>({1, 3, 2, 0}) && RankByCost({}).empty() && RankByCost({3.0}) == std::vector<int>({0}), "cost: proposals rank by total with ties in their original order");
}

// D8-ARCHICAD-ANALYSIS-0025 (emission and primary-energy factors, production mix, prices): a mix of 50 % hydro (0.024 kg CO2e/kWh, primary 1.1), 30 % gas (0.490, 2.6) and
// 20 % solar (0.045, 1.2) gives the electricity factors 0.012 + 0.147 + 0.009 = 0.168 kg/kWh and 0.55 + 0.78 + 0.24 = 1.57.  Shares adding to 1 within 1e-9 are accepted (0.5000000005
// total excess passes, 1e-7 does not), shares adding to 0.9 or with a negative share are refused.  Electricity 12,000 kWh (0.168, 1.57, 0.30 per kWh) and gas 30,000 kWh
// (0.202, 1.1, 0.10): carbon 2016 + 6060 = 8076 kg, primary 18840 + 33000 = 51840 kWh, cost 3600 + 3000 = 6600; negative consumption or factors refuse the evaluation; none gives zeros.
D8_EXTRA_TEST(Sq13EnergyCarbonPrimaryAndCost) {
  const std::vector<MixShare> mix = {{0.5, 0.024, 1.1}, {0.3, 0.490, 2.6}, {0.2, 0.045, 1.2}};
  const MixResult m = ElectricityMix(mix);
  d8test::Check(m.ok && Near(m.co2PerKWh, 0.168, 1e-12) && Near(m.primaryFactor, 1.57, 1e-12), "energy mix: the electricity factors are 0.168 kg CO2e/kWh and 1.57");
  std::vector<MixShare> near = {{0.5, 0.024, 1.1}, {0.3, 0.490, 2.6}, {0.2000000005, 0.045, 1.2}};
  std::vector<MixShare> off = {{0.5, 0.024, 1.1}, {0.3, 0.490, 2.6}, {0.2000001, 0.045, 1.2}};
  std::vector<MixShare> low = {{0.5, 0.024, 1.1}, {0.3, 0.490, 2.6}, {0.1, 0.045, 1.2}};
  std::vector<MixShare> negative = {{1.2, 0.024, 1.1}, {-0.2, 0.490, 2.6}};
  d8test::Check(ElectricityMix(near).ok && !ElectricityMix(off).ok && !ElectricityMix(low).ok && !ElectricityMix(negative).ok && !ElectricityMix({}).ok, "energy mix: shares must add up to 1 (1e-9), none negative");
  d8test::Check(ElectricityMix({{1.0, 0.3, 2.0}}).ok && Near(ElectricityMix({{1.0, 0.3, 2.0}}).co2PerKWh, 0.3, 1e-12) && !ElectricityMix(off).ok && Near(ElectricityMix(off).co2PerKWh, 0.0), "energy mix: a single source is its own factor, a refused mix has no factors");
  const std::vector<EnergyUse> uses = {{{m.co2PerKWh, m.primaryFactor, 0.30}, 12000.0}, {{0.202, 1.1, 0.10}, 30000.0}};
  const EnergyTotals t = EvaluateEnergy(uses);
  d8test::Check(t.ok && Near(t.carbonKg, 8076.0, 1e-8) && Near(t.primaryKWh, 51840.0, 1e-8) && Near(t.cost, 6600.0, 1e-8), "energy results: 8076 kg CO2e, 51840 kWh primary energy and a cost of 6600");
  d8test::Check(!EvaluateEnergy({{{0.2, 1.0, 0.1}, -5.0}}).ok && !EvaluateEnergy({{{-0.2, 1.0, 0.1}, 5.0}}).ok && !EvaluateEnergy({{{0.2, -1.0, 0.1}, 5.0}}).ok && !EvaluateEnergy({{{0.2, 1.0, -0.1}, 5.0}}).ok, "energy results: a negative consumption or factor refuses the evaluation");
  d8test::Check(!EvaluateEnergy({{{0.2, 1.0, 0.1}, 5.0}, {{0.2, 1.0, 0.1}, -5.0}}).ok && Near(EvaluateEnergy({{{0.2, 1.0, 0.1}, 5.0}, {{0.2, 1.0, 0.1}, -5.0}}).carbonKg, 0.0), "energy results: the refusal has no partial totals");
  d8test::Check(ElectricityMix({{0.0, 0.9, 3.0}, {1.0, 0.1, 1.0}}).ok && Near(ElectricityMix({{0.0, 0.9, 3.0}, {1.0, 0.1, 1.0}}).co2PerKWh, 0.1, 1e-12), "energy mix: a source with a zero share is allowed and contributes nothing");
  d8test::Check(EvaluateEnergy({{{0.2, 1.0, 0.1}, 0.5}}).ok && Near(EvaluateEnergy({{{0.2, 1.0, 0.1}, 0.5}}).carbonKg, 0.1, 1e-12) && EvaluateEnergy({{{0.2, 1.0, 0.1}, 0.0}}).ok, "energy results: a consumption under 1 kWh or exactly 0 is accepted");
  const EnergyTotals none = EvaluateEnergy({});
  d8test::Check(none.ok && Near(none.carbonKg, 0.0) && Near(none.primaryKWh, 0.0) && Near(none.cost, 0.0), "energy results: no consumption gives zeros");
  d8test::Check(Near(EvaluateEnergy({{{0.0, 0.0, 0.0}, 100.0}}).cost, 0.0) && EvaluateEnergy({{{0.0, 0.0, 0.0}, 100.0}}).ok, "energy results: zero factors are allowed");
}

}  // namespace
