// SQ24 bim: adaptive thermal comfort and comfort summary (D8-GH-LADYBUG-5036, D8-GH-LADYBUG-5042), annual daylight metrics
// (D8-GH-HONEYBEE-5332), annual sunlight exposure (D8-GH-HONEYBEE-5331, D8-GH-CLIMATE-5402), glare autonomy (D8-GH-HONEYBEE-5382)
// and daily light integral (D8-GH-EDDY3D-5548): include/dino8/kernel/sq24_bim_climate.h, src/sq24_bim_climate.cpp.
// Expected values are hand arithmetic on short series (the sums are written next to each check) and the published ASHRAE 55-2017
// adaptive equation Tn = 0.31 t + 17.8 with its 80 % / 90 % bands.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq24_bim_climate.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
const double kNaN = std::nan("");

// D8-GH-LADYBUG-5036 (the chart display is a separate open row). Prevailing mean: 7 daily means 10..16 average 13; fewer than 7 is
// NaN; 35 values 1..35 use the last 30 (6..35) = 20.5. Neutral 0.31 t + 17.8: t 20 -> 24.0; 10 -> 20.9; 33.5 -> 28.185. 80 % band
// neutral +-3.5 (20.5 .. 27.5 at t = 20), 90 % band +-2.5 (21.5 .. 26.5); applicability 10 .. 33.5 inclusive; air speed raises the upper
// limit by 1.2 (from 0.6 m/s), 1.8 (0.9), 2.2 (1.2). Operative = mean of air and radiant temperature, the air temperature without MRT.
D8_EXTRA_TEST(Sq24AdaptiveComfortAshrae55) {
  d8test::Check(Near(PrevailingMeanOutdoor({10, 11, 12, 13, 14, 15, 16}), 13.0), "adaptive: the mean of 7 daily means 10..16 is 13");
  d8test::Check(std::isnan(PrevailingMeanOutdoor({10, 11, 12, 13, 14, 15})) && std::isnan(PrevailingMeanOutdoor({})), "adaptive: fewer than 7 days give no prevailing mean");
  std::vector<double> d35;
  for (int i = 1; i <= 35; ++i) d35.push_back(i);
  std::vector<double> d30(d35.begin() + 5, d35.end());
  d8test::Check(Near(PrevailingMeanOutdoor(d35), 20.5) && Near(PrevailingMeanOutdoor(d30), 20.5) && Near(PrevailingMeanOutdoor({1, 2, 3, 4, 5, 6, 7, 8}), 4.5), "adaptive: only the last 30 days count (6..35 average 20.5); 8 days average 4.5");
  d8test::Check(Near(AdaptiveNeutral(20.0), 24.0) && Near(AdaptiveNeutral(10.0), 20.9) && Near(AdaptiveNeutral(33.5), 28.185) && Near(AdaptiveNeutral(0.0), 17.8), "adaptive: neutral temperature 0.31 t + 17.8 (24.0, 20.9, 28.185, 17.8)");
  d8test::Check(AdaptiveApplies(10.0) && AdaptiveApplies(33.5) && AdaptiveApplies(20.0) && !AdaptiveApplies(9.99) && !AdaptiveApplies(33.51) && !AdaptiveApplies(kNaN), "adaptive: the model applies from 10.0 to 33.5 inclusive");
  d8test::Check(Near(AdaptiveHalfWidth(80), 3.5) && Near(AdaptiveHalfWidth(90), 2.5) && std::isnan(AdaptiveHalfWidth(85)) && std::isnan(AdaptiveHalfWidth(0)), "adaptive: half width 3.5 K at 80 %, 2.5 K at 90 %, nothing else");
  d8test::Check(AirSpeedUpperRaise(0.0) == 0.0 && AirSpeedUpperRaise(0.59) == 0.0 && AirSpeedUpperRaise(0.6) == 1.2 && AirSpeedUpperRaise(0.89) == 1.2 && AirSpeedUpperRaise(0.9) == 1.8 && AirSpeedUpperRaise(1.19) == 1.8 && AirSpeedUpperRaise(1.2) == 2.2 && AirSpeedUpperRaise(3.0) == 2.2, "adaptive: the upper limit rises 0 / 1.2 / 1.8 / 2.2 K from 0.6 / 0.9 / 1.2 m/s");
  // t = 20: neutral 24, 80 % band 20.5 .. 27.5
  AdaptiveComfortResult r = AdaptiveComfort(20.0, 27.5, kNaN, 0.0);
  d8test::Check(r.applicable && Near(r.neutral, 24.0) && Near(r.lower, 20.5) && Near(r.upper, 27.5) && Near(r.operative, 27.5) && r.comfortable && r.condition == 0 && Near(r.degrees_from_neutral, 3.5), "adaptive: 27.5 C at t = 20 is on the upper edge of the 80 % band, comfortable, 3.5 K above neutral");
  r = AdaptiveComfort(20.0, 27.51, kNaN, 0.0);
  d8test::Check(r.applicable && !r.comfortable && r.condition == 1, "adaptive: 27.51 C is too warm (+1)");
  r = AdaptiveComfort(20.0, 20.5, kNaN, 0.0);
  d8test::Check(r.comfortable && r.condition == 0 && Near(r.degrees_from_neutral, -3.5), "adaptive: 20.5 C is the lower edge, comfortable");
  r = AdaptiveComfort(20.0, 20.49, kNaN, 0.0);
  d8test::Check(!r.comfortable && r.condition == -1, "adaptive: 20.49 C is too cold (-1)");
  // 90 % band 21.5 .. 26.5
  r = AdaptiveComfort(20.0, 26.5, kNaN, 0.0, 90);
  d8test::Check(r.comfortable && Near(r.lower, 21.5) && Near(r.upper, 26.5), "adaptive: the 90 % band at t = 20 is 21.5 .. 26.5");
  r = AdaptiveComfort(20.0, 26.6, kNaN, 0.0, 90);
  d8test::Check(!r.comfortable && r.condition == 1 && AdaptiveComfort(20.0, 26.6, kNaN, 0.0, 80).comfortable, "adaptive: 26.6 C is comfortable at 80 % but too warm at 90 %");
  // operative temperature from MRT: air 25, MRT 30 -> 27.5; air 25, MRT 31 -> 28 (too warm)
  r = AdaptiveComfort(20.0, 25.0, 30.0, 0.0);
  d8test::Check(Near(r.operative, 27.5) && r.comfortable, "adaptive: air 25 and MRT 30 give operative 27.5 (comfortable)");
  r = AdaptiveComfort(20.0, 25.0, 31.0, 0.0);
  d8test::Check(Near(r.operative, 28.0) && !r.comfortable && r.condition == 1, "adaptive: air 25 and MRT 31 give operative 28 (too warm)");
  // air speed 0.9 raises the upper limit to 27.5 + 1.8 = 29.3; the lower limit does not move
  r = AdaptiveComfort(20.0, 29.3, kNaN, 0.9);
  d8test::Check(r.comfortable && Near(r.upper, 29.3) && Near(r.lower, 20.5), "adaptive: with 0.9 m/s the upper edge is 29.3 and the lower edge stays 20.5");
  r = AdaptiveComfort(20.0, 29.31, kNaN, 0.9);
  d8test::Check(!r.comfortable && r.condition == 1 && !AdaptiveComfort(20.0, 29.3, kNaN, 0.0).comfortable, "adaptive: 29.31 is too warm; 29.3 without air speed is too warm as well");
  d8test::Check(Near(AdaptiveComfort(20.0, 0, kNaN, 1.2).upper, 29.7) && Near(AdaptiveComfort(20.0, 0, kNaN, 0.6).upper, 28.7), "adaptive: 1.2 m/s gives upper 29.7, 0.6 m/s gives 28.7");
  // outside the applicable range of prevailing temperature
  r = AdaptiveComfort(9.0, 20.0, kNaN, 0.0);
  d8test::Check(!r.applicable && !r.comfortable && r.condition == 0, "adaptive: a prevailing temperature of 9 C is outside the model: not applicable, not comfortable");
  r = AdaptiveComfort(34.0, 30.0, kNaN, 0.0);
  d8test::Check(!r.applicable && !r.comfortable, "adaptive: 34 C prevailing is outside the model");
  r = AdaptiveComfort(20.0, 24.0, kNaN, 0.0, 85);
  d8test::Check(!r.applicable && !r.comfortable, "adaptive: an acceptability other than 80 or 90 is refused (not applicable)");
  r = AdaptiveComfort(10.0, 20.9, kNaN, 0.0);
  d8test::Check(r.applicable && Near(r.neutral, 20.9) && r.comfortable && Near(r.degrees_from_neutral, 0.0), "adaptive: at the lower end of the range (t = 10) neutral 20.9 is comfortable");
}

// D8-GH-LADYBUG-5042. Conditions -1 cold, 0 neutral, +1 hot. 10 entries: 2 cold, 5 neutral, 3 hot -> 20 / 50 / 30 percent. With an occupancy
// mask that drops the 2 cold entries and one hot entry: 7 counted: 0 cold, 5 neutral, 2 hot -> 0, 5/7 and 2/7 of 100.
D8_EXTRA_TEST(Sq24ComfortSummaryPercents) {
  const std::vector<int> c = {-1, 0, 0, 1, 1, 0, 0, 1, -1, 0};
  const ComfortPercents p = SummariseComfort(c, {});
  d8test::Check(p.ok && p.counted == 10 && Near(p.cold, 20.0) && Near(p.neutral, 50.0) && Near(p.hot, 30.0), "comfort summary: 2 cold, 5 neutral, 3 hot of 10 entries: 20 / 50 / 30 percent");
  const std::vector<int> occ = {0, 1, 1, 1, 1, 1, 1, 0, 0, 1};
  const ComfortPercents q = SummariseComfort(c, occ);
  d8test::Check(q.ok && q.counted == 7 && Near(q.cold, 0.0) && Near(q.neutral, 100.0 * 5 / 7) && Near(q.hot, 100.0 * 2 / 7), "comfort summary: the schedule drops 3 entries: 7 counted, 0 cold, 5/7 neutral, 2/7 hot");
  d8test::Check(Near(p.cold + p.neutral + p.hot, 100.0) && Near(q.cold + q.neutral + q.hot, 100.0), "comfort summary: the three shares add up to 100");
  const ComfortPercents all_hot = SummariseComfort({1, 1, 1}, {});
  d8test::Check(all_hot.ok && Near(all_hot.hot, 100.0) && Near(all_hot.cold, 0.0) && Near(all_hot.neutral, 0.0), "comfort summary: all hot is 100 percent hot");
  d8test::Check(!SummariseComfort({}, {}).ok && !SummariseComfort({0, 0}, {0, 0}).ok, "comfort summary: no entries, or nothing occupied, is refused");
  d8test::Check(!SummariseComfort({0, 1, 0}, {1, 1}).ok && !SummariseComfort({0, 2, 0}, {}).ok && !SummariseComfort({0, -2, 0}, {}).ok, "comfort summary: a mask of another length, or a condition other than -1, 0, 1, is refused");
}

// D8-GH-HONEYBEE-5332. Sensor A over 10 occupied hours: 0, 50, 99.9, 100, 150, 299, 300, 2000, 2000.01, 5000 lux.
// DA (>= 300): 300, 2000, 2000.01, 5000 -> 4/10 = 40 %. Continuous DA: credits E/300 below 300, 1 from 300: (0 + 50 + 99.9 + 100 + 150 + 299)/300
// + 4 = 698.9/300 + 4 = 6.329667 -> 63.29667 %. UDI (100 .. 2000 inclusive): low (< 100) 0, 50, 99.9 -> 30 %; useful 100, 150, 299, 300,
// 2000 -> 50 %; high 2000.01, 5000 -> 20 %. With the mask dropping hours 5 and 6 (299 and 300): 8 occupied: DA 3/8 = 37.5 %; cDA
// (399.9/300 + 3)/8 = 4.333/8 -> 54.1625 %; UDI low 37.5, useful (100, 150, 2000) 37.5, high 25. Sensor B constant 300 lux: DA 100, cDA 100, useful
// 100. Sensor C dark: DA 0, cDA 0, low 100.
D8_EXTRA_TEST(Sq24DaylightMetricsDaCdaUdi) {
  const std::vector<double> a = {0, 50, 99.9, 100, 150, 299, 300, 2000, 2000.01, 5000};
  const std::vector<double> b(10, 300.0), c(10, 0.0);
  const std::vector<int> all(10, 1);
  const DaylightMetrics m = ComputeDaylightMetrics({a, b, c}, all, 300.0, 100.0, 2000.0);
  d8test::Check(m.ok && m.occupied_hours == 10 && m.da.size() == 3 && m.cda.size() == 3 && m.udi_low.size() == 3 && m.udi_useful.size() == 3 && m.udi_high.size() == 3, "daylight: three sensors give three values of every metric");
  if (m.da.size() == 3 && m.udi_high.size() == 3) {
    d8test::Check(Near(m.da[0], 40.0) && Near(m.da[1], 100.0) && Near(m.da[2], 0.0), "daylight: DA 40 / 100 / 0 percent (300 lux itself counts)");
    d8test::Check(Near(m.cda[0], 100.0 * (698.9 / 300.0 + 4.0) / 10.0) && Near(m.cda[1], 100.0) && Near(m.cda[2], 0.0), "daylight: continuous DA 63.29667 / 100 / 0 percent");
    d8test::Check(Near(m.udi_low[0], 30.0) && Near(m.udi_useful[0], 50.0) && Near(m.udi_high[0], 20.0), "daylight: UDI of sensor A 30 / 50 / 20 percent (100 and 2000 lux are useful, 99.9 low, 2000.01 high)");
    d8test::Check(Near(m.udi_useful[1], 100.0) && Near(m.udi_low[2], 100.0) && Near(m.udi_useful[2], 0.0) && Near(m.udi_high[1], 0.0), "daylight: constant 300 lux is all useful, darkness is all low");
    d8test::Check(Near(m.udi_low[0] + m.udi_useful[0] + m.udi_high[0], 100.0) && Near(m.udi_low[1] + m.udi_useful[1] + m.udi_high[1], 100.0), "daylight: the three UDI shares add up to 100");
  }
  std::vector<int> mask = all;
  mask[5] = 0;
  mask[6] = 0;
  const DaylightMetrics s = ComputeDaylightMetrics({a}, mask, 300.0, 100.0, 2000.0);
  d8test::Check(s.ok && s.occupied_hours == 8 && Near(s.da[0], 37.5) && Near(s.cda[0], 100.0 * (399.9 / 300.0 + 3.0) / 8.0) && Near(s.udi_low[0], 37.5) && Near(s.udi_useful[0], 37.5) && Near(s.udi_high[0], 25.0), "daylight: the occupancy schedule drops hours 5 and 6 (8 occupied): DA 37.5, cDA 54.1625, UDI 37.5 / 37.5 / 25");
  // a different DA level changes the answer: 150 lux -> hits 150, 299, 300, 2000, 2000.01, 5000 = 6/10; the UDI range 0 .. 100 makes 100 useful
  const DaylightMetrics t = ComputeDaylightMetrics({a}, all, 150.0, 0.0, 100.0);
  d8test::Check(t.ok && Near(t.da[0], 60.0) && Near(t.udi_low[0], 0.0) && Near(t.udi_useful[0], 40.0) && Near(t.udi_high[0], 60.0) && Near(t.cda[0], 100.0 * (0.0 + 50 / 150.0 + 99.9 / 150.0 + 100 / 150.0 + 6.0) / 10.0), "daylight: DA level 150 and UDI range 0..100 move the shares (60 / 0 / 40 / 60)");
  d8test::Check(!ComputeDaylightMetrics({a}, std::vector<int>(10, 0), 300.0, 100.0, 2000.0).ok && !ComputeDaylightMetrics({a}, {}, 300.0, 100.0, 2000.0).ok, "daylight: no occupied hour is refused");
  d8test::Check(!ComputeDaylightMetrics({a, std::vector<double>(9, 1.0)}, all, 300.0, 100.0, 2000.0).ok && !ComputeDaylightMetrics({a}, all, 0.0, 100.0, 2000.0).ok && !ComputeDaylightMetrics({a}, all, -5.0, 100.0, 2000.0).ok, "daylight: a short series and a non-positive DA level are refused");
  d8test::Check(!ComputeDaylightMetrics({a}, all, 300.0, 2000.0, 100.0).ok && ComputeDaylightMetrics({a}, all, 300.0, 500.0, 500.0).ok && !ComputeDaylightMetrics({a}, all, 300.0, 2000.0, 100.0).error.empty(), "daylight: a UDI minimum above the maximum is refused; equal limits are allowed");
  // spatial DA: areas 1, 2, 3, 4; DA 100, 50, 49.9, 0; at 50 % the first two pass -> 3 of 10
  d8test::Check(Near(SpatialDaylightAutonomy({100, 50, 49.9, 0}, {1, 2, 3, 4}, 50.0), 30.0) && Near(SpatialDaylightAutonomy({100, 50, 49.9, 0}, {1, 2, 3, 4}, 50.1), 10.0) && Near(SpatialDaylightAutonomy({100, 50, 49.9, 0}, {1, 2, 3, 4}, 0.0), 100.0), "spatial DA: area-weighted share of sensors at or above 50 percent: 30 (and 10 at 50.1, 100 at 0)");
  d8test::Check(SpatialDaylightAutonomy({}, {}, 50.0) == -1.0 && SpatialDaylightAutonomy({100}, {1, 2}, 50.0) == -1.0 && SpatialDaylightAutonomy({100}, {0}, 50.0) == -1.0, "spatial DA: empty, mismatched or zero-area input gives -1");
}

// D8-GH-HONEYBEE-5331 and D8-GH-CLIMATE-5402 (shading assumed fully open is a separate open row). Threshold 1000 lux, more than 2 occupied
// hours, 8 hours with occupied = 1 1 1 1 1 1 0 0. Sensor 0 (area 10): 1000, 1500, 999.99, 2000, 0, 0, 0, 0 -> 3 hours >= 1000 -> 3 > 2 exposed. Sensor 1 (area 20): exactly 2 hours
// -> not exposed. Sensor 2 (area 30): 1000 x 6 occupied but hours 6, 7 unoccupied also 5000 -> 6 hours exposed. Sensor 3 (area 40): hours 6, 7 only (unoccupied) -> 0 hours.
// ASE = (10 + 30) / 100 = 40 percent. More than 3 hours: only sensor 2 -> 30 percent. Sensor 1's 5000 lux hours are unoccupied and do not count.
D8_EXTRA_TEST(Sq24SunlightExposureAse) {
  const std::vector<int> occ = {1, 1, 1, 1, 1, 1, 0, 0};
  const std::vector<std::vector<double>> lux = {
      {1000, 1500, 999.99, 2000, 0, 0, 0, 0},
      {1000, 1000.5, 999, 0, 0, 0, 5000, 5000},
      {1000, 1000, 1000, 1000, 1000, 1000, 5000, 5000},
      {0, 0, 0, 0, 0, 0, 5000, 5000}};
  const std::vector<double> area = {10, 20, 30, 40};
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 2), 40.0), "ASE: sensors with more than 2 occupied hours at >= 1000 lux cover (10 + 30) / 100 = 40 percent");
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 3), 30.0) && Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 5), 30.0) && Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 6), 0.0), "ASE: 'more than' is strict: 3 hours leaves sensor 2 only (30), and 6 hours leaves none (0)");
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 1), 60.0) && Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 0), 60.0), "ASE: with 1 or 0 hours sensors 0, 1 and 2 count (60 percent)");
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 2000.0, 0), 10.0) && Near(AnnualSunlightExposure(lux, occ, area, 2000.01, 0), 0.0), "ASE: at 2000 lux only sensor 0 (area 10) has an hour at or above; at 2000.01 none");
  d8test::Check(Near(AnnualSunlightExposure(lux, std::vector<int>(8, 1), area, 1000.0, 2), 60.0) && Near(AnnualSunlightExposure(lux, std::vector<int>(8, 1), area, 1000.0, 1), 100.0), "ASE: when every hour is occupied the 5000 lux hours count too: sensor 1 has 4 hours and sensor 3 has 2, so 60 percent at 'more than 2' and 100 at 'more than 1'");
  d8test::Check(AnnualSunlightExposure({}, occ, {}, 1000.0, 2) == -1.0 && AnnualSunlightExposure(lux, occ, {1, 2}, 1000.0, 2) == -1.0 && AnnualSunlightExposure(lux, {1, 1}, area, 1000.0, 2) == -1.0 && AnnualSunlightExposure({lux[0]}, occ, {0.0}, 1000.0, 2) == -1.0, "ASE: no sensors, mismatched areas or schedule, or a zero total area give -1");
}


// Annual case of D8-GH-HONEYBEE-5331 with its own numbers: 8760 hours, occupied 08:00-17:59 every day (3650 occupied hours), at least 1000 lux for more than 250 occupied hours.
// Sensor A (area 1): the first 251 occupied hours at 1000 lux -> exposed. B (area 2): 250 hours at 1000 -> not exposed (not more than 250). C (area 4): 251 hours at 1000 lux but one of them in
// an unoccupied hour -> 250 occupied -> not exposed. D (area 8): all hours at 999.9 -> no hour counts. E (area 16): 300 occupied hours at 5000 -> exposed. F (area 32): 3650 occupied hours at 1000
// plus nothing else, but 5000 lux at night only -> exposed by the occupied ones. G (area 64): only night hours at 5000 -> not exposed. Exposed area 1 + 16 + 32 = 49 of 127: 38.5827 percent.
D8_EXTRA_TEST(Sq24SunlightExposureAnnualDefaults) {
  std::vector<int> occ(8760);
  for (int h = 0; h < 8760; ++h) occ[h] = (h % 24 >= 8 && h % 24 < 18) ? 1 : 0;
  auto series = [&](double base, int n_occupied, double value, int extra_unoccupied, double unocc_value) {
    std::vector<double> v(8760, base);
    int placed = 0;
    for (int h = 0; h < 8760 && placed < n_occupied; ++h) {
      if (occ[h]) {
        v[h] = value;
        ++placed;
      }
    }
    int u = 0;
    for (int h = 0; h < 8760 && u < extra_unoccupied; ++h) {
      if (!occ[h]) {
        v[h] = unocc_value;
        ++u;
      }
    }
    return v;
  };
  const std::vector<std::vector<double>> lux = {series(0, 251, 1000, 0, 0), series(0, 250, 1000, 0, 0), series(0, 250, 1000, 1, 1000), series(999.9, 0, 0, 0, 0), series(0, 300, 5000, 0, 0), series(0, 3650, 1000, 5110, 5000), series(0, 0, 0, 5110, 5000)};
  const std::vector<double> area = {1, 2, 4, 8, 16, 32, 64};
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 250), 100.0 * 49.0 / 127.0), "ASE: at 1000 lux for more than 250 occupied hours the exposed area is (1 + 16 + 32) / 127 = 38.5827 percent");
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 249), 100.0 * 55.0 / 127.0) && Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 299), 100.0 * 48.0 / 127.0) && Near(AnnualSunlightExposure(lux, occ, area, 1000.0, 300), 100.0 * 32.0 / 127.0), "ASE: 249 hours adds B and C (55 of 127), 299 hours drops A and C and B (48), 300 hours drops E as well (32)");
  d8test::Check(Near(AnnualSunlightExposure(lux, occ, area, 1000.1, 250), 100.0 * 16.0 / 127.0) && Near(AnnualSunlightExposure(lux, occ, area, 5000.0, 250), 100.0 * 16.0 / 127.0) && Near(AnnualSunlightExposure(lux, occ, area, 5000.1, 250), 0.0), "ASE: 1000.1 lux leaves only sensor E (16 of 127), 5000 lux too (the night hours do not count), 5000.1 lux none");
}


// Small total areas and the messages of the daylight refusals (areas below 1 are real: square metres of a test cell).
D8_EXTRA_TEST(Sq24DaylightSmallAreasAndMessages) {
  const std::vector<int> occ = {1, 1, 1};
  d8test::Check(Near(AnnualSunlightExposure({{1500, 1500, 1500}, {0, 0, 0}}, occ, {0.25, 0.25}, 1000.0, 2), 50.0) && Near(SpatialDaylightAutonomy({100, 0}, {0.25, 0.75}, 50.0), 25.0) && Near(SpatialGlareAutonomy({{0.1}, {0.9}}, {0.1, 0.3}, 0), 25.0), "areas below 1: ASE 50 percent of 0.5 m2, spatial DA 25 percent, spatial glare 25 percent");
  const std::vector<double> a = {1, 2, 3};
  const DaylightMetrics none = ComputeDaylightMetrics({a}, {0, 0, 0}, 300.0, 100.0, 2000.0);
  const DaylightMetrics shortseries = ComputeDaylightMetrics({a, {1, 2}}, occ, 300.0, 100.0, 2000.0);
  const DaylightMetrics bad_da = ComputeDaylightMetrics({a}, occ, 0.0, 100.0, 2000.0);
  const DaylightMetrics bad_udi = ComputeDaylightMetrics({a}, occ, 300.0, 2000.0, 100.0);
  d8test::Check(!none.ok && none.error.find("occupied") != std::string::npos && !shortseries.ok && shortseries.error.find("length") != std::string::npos && !bad_da.ok && bad_da.error.find("threshold") != std::string::npos && !bad_udi.ok && bad_udi.error.find("UDI") != std::string::npos, "daylight: each refusal carries its own message (occupied hour, length, DA threshold, UDI order)");
  d8test::Check(none.da.empty() && shortseries.da.empty() && none.occupied_hours == 0, "daylight: a refused run returns no values");
  const DaylightMetrics ok = ComputeDaylightMetrics({a}, occ, 300.0, 100.0, 2000.0);
  d8test::Check(ok.ok && ok.error.empty() && ok.da.size() == 1 && Near(ok.da[0], 0.0) && Near(ok.udi_low[0], 100.0), "daylight: a valid run has no message");
}

// D8-GH-HONEYBEE-5382. DGP of one sensor over 4 occupied hours 0.2, 0.4, 0.41, 0.5: glare occurs above the threshold, so 0.4 is still without glare: 2/4 = 50 percent;
// threshold 0.45: 3/4 = 75; threshold 0.1: 0. With the schedule 1 1 0 1 the third hour drops: 0.2, 0.4, 0.5 -> 2/3. Spatial at hour 1: sensors with 0.3, 0.4, 0.5
// and areas 2, 3, 5: the first two are without glare: 5/10 = 50 percent; at hour 0 (0.1, 0.45, 0.2): areas 2 + 5 -> 7/10 = 70.
D8_EXTRA_TEST(Sq24GlareAutonomy) {
  const std::vector<double> s = {0.2, 0.4, 0.41, 0.5};
  const std::vector<int> all(4, 1);
  const std::vector<double> ga = GlareAutonomy({s}, all);
  d8test::Check(ga.size() == 1 && Near(ga[0], 50.0), "glare autonomy: the default threshold 0.4 keeps 0.2 and 0.4: 50 percent");
  d8test::Check(Near(GlareAutonomy({s}, all, 0.45)[0], 75.0) && Near(GlareAutonomy({s}, all, 0.1)[0], 0.0) && Near(GlareAutonomy({s}, all, 0.5)[0], 100.0), "glare autonomy: threshold 0.45 gives 75, 0.1 gives 0, 0.5 gives 100");
  const std::vector<double> gm = GlareAutonomy({s, {0.1, 0.1, 0.1, 0.1}}, {1, 1, 0, 1});
  d8test::Check(gm.size() == 2 && Near(gm[0], 100.0 * 2.0 / 3.0) && Near(gm[1], 100.0), "glare autonomy: the schedule drops the third hour: sensor 1 has 2 of 3 hours without glare, sensor 2 all");
  d8test::Check(GlareAutonomy({s}, {0, 0, 0, 0}).empty() && GlareAutonomy({s}, {1, 1}).empty() && GlareAutonomy({}, all).empty(), "glare autonomy: no occupied hour or a series of another length gives nothing");
  const std::vector<std::vector<double>> g = {{0.1, 0.3}, {0.45, 0.4}, {0.2, 0.5}};
  d8test::Check(Near(SpatialGlareAutonomy(g, {2, 3, 5}, 1), 50.0) && Near(SpatialGlareAutonomy(g, {2, 3, 5}, 0), 70.0), "spatial glare autonomy: 50 percent of the area at hour 1, 70 at hour 0");
  d8test::Check(Near(SpatialGlareAutonomy(g, {2, 3, 5}, 1, 0.5), 100.0) && Near(SpatialGlareAutonomy(g, {2, 3, 5}, 1, 0.29), 0.0), "spatial glare autonomy: a threshold of 0.5 admits everything, 0.29 nothing");
  d8test::Check(SpatialGlareAutonomy(g, {2, 3, 5}, 2) == -1.0 && SpatialGlareAutonomy(g, {2, 3, 5}, -1) == -1.0 && SpatialGlareAutonomy(g, {2, 3}, 0) == -1.0 && SpatialGlareAutonomy({}, {}, 0) == -1.0 && SpatialGlareAutonomy(g, {0, 0, 0}, 0) == -1.0, "spatial glare autonomy: an hour index out of range, mismatched areas, no sensors or zero area give -1");
}

// D8-GH-EDDY3D-5548. Twelve hours with direct 500, diffuse 100 and reflected 50 umol/m2/s: 12 x 650 x 3600 s = 28 080 000 umol = 28.08 mol/m2/day; at 1800 s per entry 14.04;
// unequal series give -1.
D8_EXTRA_TEST(Sq24DailyLightIntegral) {
  const std::vector<double> d(12, 500.0), f(12, 100.0), r(12, 50.0);
  d8test::Check(Near(DailyLightIntegral(d, f, r), 28.08) && Near(DailyLightIntegral(d, f, r, 1800.0), 14.04), "DLI: 12 hours of 650 umol/m2/s add up to 28.08 mol/m2/day (14.04 at 1800 s per entry)");
  // each part counts: direct only, diffuse only, reflected only
  const std::vector<double> z(12, 0.0);
  d8test::Check(Near(DailyLightIntegral(d, z, z), 21.6) && Near(DailyLightIntegral(z, f, z), 4.32) && Near(DailyLightIntegral(z, z, r), 2.16), "DLI: direct 21.6, diffuse 4.32 and reflected 2.16 mol/m2/day count separately");
  d8test::Check(Near(DailyLightIntegral({0, 1000, 0}, {0, 0, 0}, {0, 0, 0}), 3.6) && Near(DailyLightIntegral({10}, {20}, {30}, 1000.0), 0.06), "DLI: one hour of 1000 umol/m2/s is 3.6; (10 + 20 + 30) x 1000 s = 0.06");
  d8test::Check(DailyLightIntegral({}, {}, {}) == -1.0 && DailyLightIntegral(d, f, std::vector<double>(11, 0.0)) == -1.0 && DailyLightIntegral(d, std::vector<double>(13, 0.0), r) == -1.0, "DLI: empty or unequal series give -1");
}
}  // namespace
