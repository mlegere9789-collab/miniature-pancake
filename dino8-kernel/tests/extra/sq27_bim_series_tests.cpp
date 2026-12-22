// SQ27 bim: tests of include/dino8/kernel/sq27_bim_series.h for the Register rows D8-GH-LADYBUG-5008 (time resolution of series),
// D8-GH-CLIMATE-5416 (zone temperatures and hours above or below a limit) and D8-GH-EDDY3D-5537 (pedestrian wind ratios and amplification).
// Every expected number below was derived by hand from closed forms (arithmetic series, the exponential response of a first order system,
// the 45 degree sector rule) or from a separate reference loop written in this file; none is taken from the code under test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/sq27_bim_series.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool SameVec(const std::vector<double>& a, const std::vector<double>& b, double tol = 1e-12) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!Near(a[i], b[i], tol)) return false;
  return true;
}
std::vector<double> Ramp(size_t n) {
  std::vector<double> v(n);
  for (size_t i = 0; i < n; ++i) v[i] = static_cast<double>(i);
  return v;
}

// Cumulative days before each month of a common year, the table every wall calendar prints (31, 59, 90, ...). February has 29 days in a leap year.
const int kBefore[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
// first day (0-based) of month m (1-based; 13 gives the end of the year)
int MonthStartDay(int m, bool leap) { return kBefore[m - 1] + ((leap && m >= 3) ? 1 : 0); }
int MonthLenDays(int m, bool leap) { return MonthStartDay(m + 1, leap) - MonthStartDay(m, leap); }

// D8-GH-LADYBUG-5008: "Change the time resolution of data by aggregating (average, total, max, min) to daily, monthly or custom groups, upsample
// to timesteps, or compute rate of change."
// Clauses: (1) daily groups of 24 x timestep entries, 365 days (366 in a leap year); (2) monthly groups of 31, 28 (29), 31, 30, ... days; (3) the four
// operations; (4) custom groups of given sizes that must add up to the series length and be positive; (5) upsampling by a factor, held or linear, the
// last entry repeated; (6) rate of change per hour, forward difference times timestep, optional wrap of the last entry onto the first;
// (7) refusals: timestep outside 1..60, series of the wrong length (also 8784 entries with leap off), factor below one.
// Closed forms: for the ramp v[i] = i a group of n entries starting at a has total n a + n(n-1)/2, mean a + (n-1)/2, max a + n - 1, min a.
D8_EXTRA_TEST(Sq27BimSeriesAggregateUpsampleRate) {
  const std::vector<double> ramp = Ramp(8760);
  {
    const Aggregated tot = AggregateDaily(ramp, 1, false, AggOp::Total), avg = AggregateDaily(ramp, 1, false, AggOp::Average);
    const Aggregated mx = AggregateDaily(ramp, 1, false, AggOp::Max), mn = AggregateDaily(ramp, 1, false, AggOp::Min);
    bool shape = tot.ok && tot.values.size() == 365 && tot.counts.size() == 365 && avg.values.size() == 365 && mx.values.size() == 365 && mn.values.size() == 365;
    bool counts = shape;
    for (size_t d = 0; shape && d < 365; ++d) counts = counts && tot.counts[d] == 24;
    d8test::Check(shape && counts, "daily aggregation: 365 groups of 24 entries");
    bool ok = shape;
    const int days[5] = {0, 1, 59, 200, 364};
    for (int k = 0; shape && k < 5; ++k) {
      const int d = days[k];
      const double a = 24.0 * d;  // first entry of day d
      ok = ok && Near(tot.values[d], 24 * a + 276.0) && Near(avg.values[d], a + 11.5) && Near(mx.values[d], a + 23.0) && Near(mn.values[d], a);
    }
    d8test::Check(ok, "daily aggregation: total, mean, max and min of the ramp days follow n a + n(n-1)/2, a + (n-1)/2, a + n - 1, a");
  }
  {
    bool ok = true;
    for (int leapi = 0; leapi < 2; ++leapi) {
      const bool leap = leapi == 1;
      const std::vector<double> r = Ramp(leap ? 8784 : 8760);
      const Aggregated tot = AggregateMonthly(r, 1, leap, AggOp::Total), avg = AggregateMonthly(r, 1, leap, AggOp::Average);
      const Aggregated mx = AggregateMonthly(r, 1, leap, AggOp::Max), mn = AggregateMonthly(r, 1, leap, AggOp::Min);
      ok = ok && tot.ok && tot.values.size() == 12 && avg.values.size() == 12 && mx.values.size() == 12 && mn.values.size() == 12;
      for (int m = 1; ok && m <= 12; ++m) {
        const double a = 24.0 * MonthStartDay(m, leap), n = 24.0 * MonthLenDays(m, leap);
        ok = ok && tot.counts[m - 1] == static_cast<int>(n) && Near(tot.values[m - 1], n * a + n * (n - 1) / 2, 1e-6) && Near(avg.values[m - 1], a + (n - 1) / 2) &&
             Near(mx.values[m - 1], a + n - 1) && Near(mn.values[m - 1], a);
      }
    }
    d8test::Check(ok, "monthly aggregation: 12 groups of 31, 28 (29), 31, 30, ... days in a common and a leap year, all four operations on the ramp");
    const Aggregated feb = AggregateMonthly(Ramp(8760), 1, false, AggOp::Total);
    const Aggregated febl = AggregateMonthly(Ramp(8784), 1, true, AggOp::Total);
    d8test::Check(feb.ok && Near(feb.values[1], 725424.0) && feb.counts[1] == 672 && febl.ok && febl.counts[1] == 696 && febl.counts[2] == 744, "monthly aggregation: February total 672 x 744 + 672 x 671 / 2 = 725424; the leap year gives it 696 entries");
  }
  {
    // A pseudo-random series: the reference walks every entry once and sorts it into day and month by the calendar table.
    for (int ts = 1; ts <= 2; ++ts) {
      const size_t n = 8760u * static_cast<size_t>(ts);
      std::vector<double> v(n);
      for (size_t i = 0; i < n; ++i) v[i] = static_cast<double>((static_cast<long long>(i) * 7919) % 1009 - 500);
      std::vector<double> dsum(365, 0), dmax(365, -1e9), dmin(365, 1e9), msum(12, 0), mmax(12, -1e9), mmin(12, 1e9);
      std::vector<int> mcount(12, 0);
      for (size_t i = 0; i < n; ++i) {
        const int day = static_cast<int>(i / (24u * ts));
        int m = 0;
        while (day >= kBefore[m + 1]) ++m;
        dsum[day] += v[i];
        dmax[day] = std::max(dmax[day], v[i]);
        dmin[day] = std::min(dmin[day], v[i]);
        msum[m] += v[i];
        mmax[m] = std::max(mmax[m], v[i]);
        mmin[m] = std::min(mmin[m], v[i]);
        ++mcount[m];
      }
      std::vector<double> mavg(12), davg(365);
      for (int m = 0; m < 12; ++m) mavg[m] = msum[m] / mcount[m];
      for (int d = 0; d < 365; ++d) davg[d] = dsum[d] / (24.0 * ts);
      d8test::Check(SameVec(AggregateDaily(v, ts, false, AggOp::Total).values, dsum) && SameVec(AggregateDaily(v, ts, false, AggOp::Max).values, dmax) &&
                        SameVec(AggregateDaily(v, ts, false, AggOp::Min).values, dmin) && SameVec(AggregateDaily(v, ts, false, AggOp::Average).values, davg),
                    "daily aggregation of an irregular series equals the reference walk (timestep 1 and 2)");
      d8test::Check(SameVec(AggregateMonthly(v, ts, false, AggOp::Total).values, msum) && SameVec(AggregateMonthly(v, ts, false, AggOp::Max).values, mmax) &&
                        SameVec(AggregateMonthly(v, ts, false, AggOp::Min).values, mmin) && SameVec(AggregateMonthly(v, ts, false, AggOp::Average).values, mavg),
                    "monthly aggregation of an irregular series equals the reference walk (timestep 1 and 2)");
    }
  }
  {
    const std::vector<double> s = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    const std::vector<int> g = {3, 3, 4};
    const Aggregated t = AggregateGroups(s, g, AggOp::Total), a = AggregateGroups(s, g, AggOp::Average);
    const Aggregated mx = AggregateGroups(s, g, AggOp::Max), mn = AggregateGroups(s, g, AggOp::Min);
    d8test::Check(t.ok && SameVec(t.values, {6, 15, 34}) && SameVec(a.values, {2, 5, 8.5}) && SameVec(mx.values, {3, 6, 10}) && SameVec(mn.values, {1, 4, 7}) && t.counts == std::vector<int>({3, 3, 4}),
                  "custom groups of 3, 3 and 4 entries: totals 6, 15, 34, means 2, 5, 8.5, max 3, 6, 10, min 1, 4, 7");
    d8test::Check(!AggregateGroups(s, {3, 3, 3}, AggOp::Total).ok && !AggregateGroups(s, {5, 0, 5}, AggOp::Total).ok && !AggregateGroups(s, {}, AggOp::Total).ok &&
                      !AggregateGroups(s, {11, -1}, AggOp::Total).ok && !AggregateGroups(s, {3, 3, 5}, AggOp::Total).ok && AggregateGroups(s, {10}, AggOp::Total).ok,
                  "custom groups: sizes that do not add up to the length, a zero or negative size and no groups are refused; one group of all ten is fine");
    d8test::Check(AggregateGroups({4.0}, {1}, AggOp::Min).ok && Near(AggregateGroups({-4.0, -9.0}, {2}, AggOp::Max).values[0], -4.0) && Near(AggregateGroups({-4.0, -9.0}, {2}, AggOp::Min).values[0], -9.0),
                  "negative values: max -4 and min -9 of two negative entries");
  }
  {
    const std::vector<double> s = {0, 10, 4};
    d8test::Check(SameVec(Upsample(s, 2, UpsampleMode::Hold), {0, 0, 10, 10, 4, 4}) && SameVec(Upsample(s, 2, UpsampleMode::Linear), {0, 5, 10, 7, 4, 4}),
                  "upsampling by 2: hold repeats each entry, linear steps half way to the next, the last entry repeats");
    d8test::Check(SameVec(Upsample({0, 10}, 4, UpsampleMode::Linear), {0, 2.5, 5, 7.5, 10, 10, 10, 10}) && SameVec(Upsample({0, 10}, 4, UpsampleMode::Hold), {0, 0, 0, 0, 10, 10, 10, 10}),
                  "upsampling by 4");
    d8test::Check(SameVec(Upsample(s, 1, UpsampleMode::Linear), s) && SameVec(Upsample(s, 1, UpsampleMode::Hold), s) && Upsample(s, 0, UpsampleMode::Hold).empty() &&
                      Upsample(s, -2, UpsampleMode::Linear).empty() && Upsample({}, 2, UpsampleMode::Linear).empty(),
                  "upsampling by 1 keeps the series; a factor below 1 and an empty series give nothing");
    // an hourly series upsampled to 4 per hour then aggregated back to custom groups of 4 gives the hour totals x1 for hold
    const Aggregated back = AggregateGroups(Upsample({2, 3, 5}, 4, UpsampleMode::Hold), {4, 4, 4}, AggOp::Average);
    d8test::Check(back.ok && SameVec(back.values, {2, 3, 5}), "hold-upsampling then averaging by the factor returns the original entries");
  }
  {
    const std::vector<double> s = {1, 4, 9, 16};
    d8test::Check(SameVec(RateOfChange(s, 1, false), {3, 5, 7}) && SameVec(RateOfChange(s, 2, false), {6, 10, 14}) && SameVec(RateOfChange(s, 1, true), {3, 5, 7, -15}),
                  "rate of change of 1, 4, 9, 16: 3, 5, 7 per hour; doubled at two steps per hour; the wrapped last entry is 1 - 16 = -15");
    d8test::Check(RateOfChange({5}, 1, true).empty() && RateOfChange({}, 1, false).empty() && RateOfChange(s, 0, false).empty() && RateOfChange({1, 2}, 1, false).size() == 1 &&
                      RateOfChange({1, 2}, 1, true).size() == 2,
                  "rate of change: fewer than two entries or a timestep below one give nothing; two entries give one difference (two when periodic)");
  }
  {
    const std::vector<double> year(8760, 1.0), leapyear(8784, 1.0);
    d8test::Check(!AggregateDaily(std::vector<double>(8759, 1.0), 1, false, AggOp::Total).ok && !AggregateDaily(leapyear, 1, false, AggOp::Total).ok && AggregateDaily(leapyear, 1, true, AggOp::Total).ok &&
                      !AggregateMonthly(std::vector<double>(8761, 1.0), 1, false, AggOp::Total).ok && !AggregateMonthly(year, 1, true, AggOp::Total).ok,
                  "daily and monthly aggregation refuse a series that is not a whole year for the leap setting");
    d8test::Check(!AggregateDaily(year, 0, false, AggOp::Total).ok && !AggregateDaily(std::vector<double>(365u * 24 * 61, 1.0), 61, false, AggOp::Total).ok && AggregateDaily(std::vector<double>(365u * 24 * 60, 1.0), 60, false, AggOp::Total).ok &&
                      !AggregateMonthly(year, 0, false, AggOp::Total).ok && !AggregateMonthly(std::vector<double>(365u * 24 * 61, 1.0), 61, false, AggOp::Total).ok &&
                      AggregateMonthly(std::vector<double>(365u * 24 * 60, 1.0), 60, false, AggOp::Total).ok && AggregateDaily(year, 1, false, AggOp::Total).ok,
                  "daily and monthly aggregation accept a timestep of 1 to 60 and refuse 0 and 61");
  }
  d8test::Check(!AggregateGroups({1, 2, 3}, {}, AggOp::Total).error.empty() && !AggregateGroups({1, 2, 3}, {1, 1}, AggOp::Total).error.empty() && !AggregateGroups({1, 2, 3}, {3, 0}, AggOp::Total).error.empty() && !AggregateDaily(std::vector<double>(8759, 1.0), 1, false, AggOp::Total).error.empty() &&
                    !AggregateDaily(std::vector<double>(8760, 1.0), 0, false, AggOp::Total).error.empty() && !AggregateMonthly(std::vector<double>(8759, 1.0), 1, false, AggOp::Total).error.empty() && !AggregateMonthly(std::vector<double>(8760, 1.0), 61, false, AggOp::Total).error.empty() &&
                    AggregateGroups({1, 2, 3}, {3}, AggOp::Total).error.empty() && !AggregateGroups({1, 2, 3}, {1, 1}, AggOp::Total).ok && AggregateGroups({1, 2, 3}, {1, 1}, AggOp::Total).values.empty(),
                  "every refusal comes with a message, a successful aggregation has none, and a refused one has no values");
}

// D8-GH-CLIMATE-5416: "Report hourly zone air, mean radiant and operative temperatures and count hours a zone spends above or below a chosen
// temperature." (statement narrowed to a lumped one-node zone; the multi-zone BESTEST comparison is the split row.)
// Clauses: (1) the air temperature of a lumped free-floating zone C dT/dt = UA (To - T) + Q follows the exact exponential: with tau = C/UA and a constant
// input the temperature after n hours is Te + (T0 - Te) exp(-3600 n / tau), Te = To + Q/UA; (2) the response is per hour with changing inputs; (3) mean radiant
// temperature is the area weighted mean of the surface temperatures; (4) operative temperature (hc Ta + hr Tr)/(hc + hr) hourly; (5) counts strictly above,
// strictly below (and equal to) a limit, converted to hours by the timestep; (6) refusals.
// Hand values: C = 3.6e6 J/K, UA = 1000 W/K: tau = 3600 s, one step multiplies the difference by e^-1. T0 = 20, To = 0, Q = 2000: Te = 2, T(n) = 2 + 18 e^-n.
// C = 7.2e6: tau = 7200 s, factor e^-0.5. Areas 10, 20, 30 at 18, 21, 24 C: (180 + 420 + 720)/60 = 22. hc = 3, hr = 5, Ta = 20, Tr = 24: (60 + 120)/8 = 22.5.
D8_EXTRA_TEST(Sq27BimZoneFreeFloatHours) {
  ZoneModel z;
  z.capacity = 3.6e6;
  z.conductance = 1000.0;
  z.initial = 20.0;
  {
    const ZoneResult r = SimulateZone(z, std::vector<double>(6, 0.0), std::vector<double>(6, 2000.0));
    bool ok = r.ok && r.temperature.size() == 6;
    for (int n = 1; ok && n <= 6; ++n) ok = ok && Near(r.temperature[n - 1], 2.0 + 18.0 * std::exp(-static_cast<double>(n)), 1e-12);
    d8test::Check(ok, "zone: with 2000 W of gains and 0 C outside the zone relaxes as 2 + 18 e^-n (time constant one hour)");
    const ZoneResult cool = SimulateZone(z, std::vector<double>(3, 0.0), std::vector<double>(3, 0.0));
    d8test::Check(cool.ok && Near(cool.temperature[0], 20.0 * std::exp(-1.0), 1e-12) && Near(cool.temperature[2], 20.0 * std::exp(-3.0), 1e-12), "zone: no gains and 0 C outside give 20 e^-n");
  }
  {
    ZoneModel slow = z;
    slow.capacity = 7.2e6;
    slow.initial = -5.0;
    const ZoneResult r = SimulateZone(slow, std::vector<double>(4, 10.0), std::vector<double>(4, -500.0));  // Te = 10 - 0.5 = 9.5
    bool ok = r.ok;
    for (int n = 1; ok && n <= 4; ++n) ok = ok && Near(r.temperature[n - 1], 9.5 + (-5.0 - 9.5) * std::exp(-0.5 * n), 1e-12);
    d8test::Check(ok, "zone: a heavier zone (tau two hours) starting cold warms towards 9.5 C as 9.5 - 14.5 e^(-n/2)");
    // changing inputs: hour 0 target 2 (outdoor 0, gain 2000), hour 1 target 12 (outdoor 10, gain 2000)
    const ZoneResult step = SimulateZone(z, {0.0, 10.0}, {2000.0, 2000.0});
    const double t1 = 2.0 + 18.0 * std::exp(-1.0);
    d8test::Check(step.ok && Near(step.temperature[0], t1, 1e-12) && Near(step.temperature[1], 12.0 + (t1 - 12.0) * std::exp(-1.0), 1e-12), "zone: the target changes from hour to hour and each hour starts where the last ended");
    const ZoneResult flat = SimulateZone(z, std::vector<double>(60, 15.0), std::vector<double>(60, 0.0));
    d8test::Check(flat.ok && Near(flat.temperature[59], 15.0, 1e-9) && flat.temperature[59] < flat.temperature[0] && flat.temperature[0] > 15.0, "zone: a long run settles at the outdoor temperature from above");
  }
  {
    ZoneModel bad = z;
    bad.capacity = 0;
    ZoneModel bad2 = z;
    bad2.conductance = -1;
    d8test::Check(!SimulateZone(bad, {0.0}, {0.0}).ok && !SimulateZone(bad2, {0.0}, {0.0}).ok && !SimulateZone(z, {0.0, 1.0}, {0.0}).ok && !SimulateZone(z, {}, {}).ok && SimulateZone(z, {0.0}, {0.0}).ok,
                  "zone: zero capacity, negative conductance, different lengths and no hours are refused");
  }
  d8test::Check(Near(MeanRadiantFromSurfaces({10, 20, 30}, {18, 21, 24}), 22.0, 1e-12) && Near(MeanRadiantFromSurfaces({5}, {17.5}), 17.5, 1e-12) && Near(MeanRadiantFromSurfaces({0, 4}, {99, 10}), 10.0, 1e-12),
                "mean radiant temperature: area weighted mean of 18, 21, 24 C over 10, 20, 30 m2 is 22 C; a zero-area surface does not count");
  d8test::Check(std::isnan(MeanRadiantFromSurfaces({}, {})) && std::isnan(MeanRadiantFromSurfaces({1, 2}, {20})) && std::isnan(MeanRadiantFromSurfaces({1, -2}, {20, 21})) && std::isnan(MeanRadiantFromSurfaces({0, 0}, {20, 21})),
                "mean radiant temperature: no surfaces, mismatched sizes, a negative area or a zero total are refused");
  d8test::Check(Near(OperativeTemperature(20, 24, 3, 5), 22.5, 1e-12) && Near(OperativeTemperature(20, 24, 4, 4), 22.0, 1e-12) && Near(OperativeTemperature(30, 10, 1, 3), 15.0, 1e-12) &&
                    std::isnan(OperativeTemperature(20, 24, 0, 5)) && std::isnan(OperativeTemperature(20, 24, 3, -1)),
                "operative temperature: (3 x 20 + 5 x 24)/8 = 22.5, equal coefficients give the mean, a non-positive coefficient is refused");
  {
    const std::vector<double> op = OperativeSeries({20, 21, 22}, {24, 25, 19}, 3, 5);
    d8test::Check(SameVec(op, {22.5, 23.5, 20.125}, 1e-12) && OperativeSeries({20}, {24, 25}, 3, 5).empty() && OperativeSeries({}, {}, 3, 5).empty() && OperativeSeries({20}, {24}, 0, 5).empty() && OperativeSeries({20}, {24}, 3, 0).empty(),
                  "hourly operative series: (60 + 120)/8, (63 + 125)/8, (66 + 95)/8; different lengths, no entries or a zero coefficient give nothing");
  }
  {
    const std::vector<double> temp = {20, 25, 25, 30, 18, 26.5, 24.999};
    const HourCountResult r = CountHoursAgainst(temp, 25.0, 1);
    d8test::Check(r.ok && r.count.above == 2 && r.count.below == 3 && r.count.equal == 2 && Near(r.count.hours_above, 2.0) && Near(r.count.hours_below, 3.0),
                  "hours against 25 C: strictly above 30 and 26.5 (2), strictly below 20, 18 and 24.999 (3), exactly at the limit twice");
    const HourCountResult h = CountHoursAgainst(temp, 25.0, 2);
    d8test::Check(h.ok && h.count.above == 2 && Near(h.count.hours_above, 1.0) && Near(h.count.hours_below, 1.5), "hours against 25 C at two entries per hour: 2 entries are 1 hour, 3 entries 1.5 hours");
    d8test::Check(!CountHoursAgainst(temp, 25.0, 0).ok && CountHoursAgainst({}, 25.0, 1).ok && CountHoursAgainst({}, 25.0, 1).count.above == 0, "hour counts: a timestep below one is refused, an empty series counts zero");
  }
  {
    ZoneModel bad;
    ZoneModel zero_ua = z;
    zero_ua.conductance = 0.0;
    ZoneModel zero_c = z;
    zero_c.capacity = 0.0;
    d8test::Check(!SimulateZone(zero_ua, {0.0}, {0.0}).ok && !SimulateZone(zero_c, {0.0}, {0.0}).ok && !SimulateZone(zero_ua, {0.0}, {0.0}).error.empty(), "zone: a conductance of exactly 0 or a capacity of exactly 0 is refused");
    d8test::Check(!SimulateZone(bad, {0.0}, {0.0}).error.empty() && !SimulateZone(z, {0.0, 1.0}, {0.0}).error.empty() && !SimulateZone(z, {}, {}).error.empty() && SimulateZone(z, {0.0}, {0.0}).error.empty() && SimulateZone(bad, {0.0}, {0.0}).temperature.empty(), "zone refusals carry a message and no temperatures; a good run has no message");
  }
}

// D8-GH-EDDY3D-5537: "Compute pedestrian-height wind speed ratios and annual amplification factors from CFD or machine-learning results combined with a
// weather file."
// Clauses: (1) the speed ratio at a probe is probe speed / reference speed (a reference speed that is not positive is refused); (2) the compass has 8
// sectors of 45 degrees centred on N, NE, ..., NW, the boundary bearing 22.5 belonging to the clockwise sector, any bearing taken mod 360; (3) the hourly speed at
// a probe is the ratio of the hour's sector times the weather speed; (4) the annual amplification factor is the sum of the probe speeds over the sum of the
// weather speeds; (5) refusals: not 8 ratios, a negative ratio or speed, no hours, a zero weather total.
// Hand values: ratios 0.5 + 0.1 s for sector s; hours (4 m/s from 0), (6 from 90), (0 from 180), (3 from 22.5), (5 from 337.5): probe 2, 4.2, 0, 1.8, 2.5 =
// 10.5; weather 18; factor 10.5/18.
D8_EXTRA_TEST(Sq27BimPedestrianWindAmplification) {
  d8test::Check(Near(WindSpeedRatio(3.0, 4.0), 0.75, 1e-15) && Near(WindSpeedRatio(0.0, 4.0), 0.0, 1e-15) && std::isnan(WindSpeedRatio(3.0, 0.0)) && std::isnan(WindSpeedRatio(3.0, -1.0)),
                "wind ratio: 3 m/s at the probe over 4 m/s at the inlet is 0.75; a reference of zero or below is refused");
  d8test::Check(WindSector(0) == 0 && WindSector(22.4999) == 0 && WindSector(22.5) == 1 && WindSector(45) == 1 && WindSector(67.4999) == 1 && WindSector(67.5) == 2 && WindSector(90) == 2 &&
                    WindSector(180) == 4 && WindSector(202.4) == 4 && WindSector(202.5) == 5 && WindSector(270) == 6 && WindSector(315) == 7 && WindSector(337.4999) == 7 && WindSector(337.5) == 0 &&
                    WindSector(359.9) == 0,
                "wind sectors: N covers 337.5 to 22.5, NE 22.5 to 67.5 (boundary belongs to the clockwise sector), and so on round to NW");
  d8test::Check(WindSector(360) == 0 && WindSector(810) == 2 && WindSector(-400) == 7 && WindSector(-370) == 0 && WindSector(1000) == 6 && WindSector(-10) == 0 && WindSector(-22.5) == 0 && WindSector(-45) == 7 && WindSector(-90) == 6 && WindSector(720.0 + 135.0) == 3,
                "wind sectors: bearings are taken modulo 360, also negative ones (-45 is NW, 810 is E, 855 is SE, -400 is NW, 1000 is W)");
  std::vector<double> ratio(8);
  for (int s = 0; s < 8; ++s) ratio[s] = 0.5 + 0.1 * s;
  const ProbeWind r = ProbeWindSeries(ratio, {{4, 0}, {6, 90}, {0, 180}, {3, 22.5}, {5, 337.5}});
  d8test::Check(r.ok && SameVec(r.speed, {2.0, 4.2, 0.0, 1.8, 2.5}, 1e-12) && Near(r.amplification, 10.5 / 18.0, 1e-12), "probe series: hourly speeds 2, 4.2, 0, 1.8, 2.5 m/s and an annual amplification of 10.5/18");
  const ProbeWind uni = ProbeWindSeries(std::vector<double>(8, 1.0), {{3, 10}, {7, 200}});
  const ProbeWind dbl = ProbeWindSeries(std::vector<double>(8, 2.0), {{3, 10}, {7, 200}});
  d8test::Check(uni.ok && Near(uni.amplification, 1.0, 1e-15) && SameVec(uni.speed, {3, 7}) && dbl.ok && Near(dbl.amplification, 2.0, 1e-15), "probe series: ratios of 1 give no change, ratios of 2 double the winds (amplification 2)");
  const ProbeWind one = ProbeWindSeries({0, 0, 0, 0, 3, 0, 0, 0}, {{2, 180}, {2, 0}});
  d8test::Check(one.ok && SameVec(one.speed, {6, 0}) && Near(one.amplification, 1.5, 1e-12), "probe series: only the south sector amplifies: one of two equal hours gives 6 m/s, factor 1.5");
  d8test::Check(!ProbeWindSeries({1, 1, 1, 1, 1, 1, 1}, {{1, 0}}).ok && !ProbeWindSeries(std::vector<double>(9, 1.0), {{1, 0}}).ok && !ProbeWindSeries({1, 1, 1, 1, -0.1, 1, 1, 1}, {{1, 0}}).ok && !ProbeWindSeries(ratio, {}).ok &&
                    !ProbeWindSeries(ratio, {{-1, 0}, {3, 0}}).ok && !ProbeWindSeries(ratio, {{0, 0}, {0, 90}}).ok && ProbeWindSeries({0, 0, 0, 0, 0, 0, 0, 0}, {{1, 0}}).ok,
                "probe series: seven or nine ratios, a negative ratio, no hours, a negative speed and a zero weather total are refused; all-zero ratios are allowed");
  d8test::Check(!ProbeWindSeries({1, 1, 1}, {{1, 0}}).error.empty() && !ProbeWindSeries({1, 1, 1, 1, -1, 1, 1, 1}, {{1, 0}}).error.empty() && !ProbeWindSeries(ratio, {}).error.empty() && !ProbeWindSeries(ratio, {{-1, 0}}).error.empty() && !ProbeWindSeries(ratio, {{0, 0}, {0, 90}}).error.empty() &&
                    ProbeWindSeries(ratio, {{0, 0}, {0, 90}}).speed.empty() && ProbeWindSeries(ratio, {{1, 0}}).error.empty(),
                "probe series refusals carry a message and no speeds; a good series has no message");
}

}  // namespace
