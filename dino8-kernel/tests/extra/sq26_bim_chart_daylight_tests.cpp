// SQ26 bim: the adaptive comfort chart (D8-GH-SPLITB-1602) and the daylight control lighting schedule (D8-GH-HONEYBEE-5384);
// include/dino8/kernel/sq26_bim_climate.h, src/sq26_bim_climate.cpp.
// Oracles are hand worked below, before the checks; nothing is taken from the code's output.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_climate.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool P(const ChartPt& p, double x, double y, double tol = 1e-12) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
// ASHRAE 55-2017 neutral temperature, written again here so that boundary points sit exactly on a limit
double Neutral(double t) { return 0.31 * t + 17.8; }
}  // namespace

// D8-GH-SPLITB-1602: "the adaptive comfort chart (the acceptability bands and the operative temperature points drawn against the prevailing
// outdoor temperature)".
// Neutral line: Tn(10) = 3.1 + 17.8 = 20.9, Tn(33.5) = 10.385 + 17.8 = 28.185. 80 % outline: lower (10, 17.4), (33.5, 24.685), upper (33.5, 31.685),
// (10, 24.4). 90 % outline: lower (10, 18.4), (33.5, 25.685), upper (33.5, 30.685), (10, 23.4). With air speed 0.9 m/s (+1.8 K on the upper limit)
// the upper vertices of the 80 % outline become 33.485 and 26.2, of the 90 % outline 32.485 and 25.2; the lower vertices do not move.
// Points at prevailing 20 (Tn = 24.0): 24.0 inside both; Tn + 3.5 inside the 80 % band (limit inclusive) and above the 90 % band (limit 26.5);
// just above Tn + 3.5 above both; Tn - 3.5 inside 80, below 90; just below, below both. Prevailing 9.999 and 33.501 do not apply, 10.0 and 33.5 do.
D8_EXTRA_TEST(Sq26AdaptiveChartBandsAndPoints) {
  const AdaptiveChartData c = BuildAdaptiveChart({}, {}, 80, 0.0);
  d8test::Check(c.ok && c.points.empty() && c.below == 0 && c.inside == 0 && c.above == 0 && c.not_applicable == 0, "chart: an empty point list is a valid chart");
  d8test::Check(c.neutral_line.size() == 2 && P(c.neutral_line[0], 10.0, 20.9) && P(c.neutral_line[1], 33.5, 28.185), "chart: the neutral line runs from (10, 20.9) to (33.5, 28.185)");
  d8test::Check(c.band80.size() == 4 && P(c.band80[0], 10.0, 17.4) && P(c.band80[1], 33.5, 24.685) && P(c.band80[2], 33.5, 31.685) && P(c.band80[3], 10.0, 24.4), "chart: the 80 percent outline is the neutral line shifted by 3.5 K");
  d8test::Check(c.band90.size() == 4 && P(c.band90[0], 10.0, 18.4) && P(c.band90[1], 33.5, 25.685) && P(c.band90[2], 33.5, 30.685) && P(c.band90[3], 10.0, 23.4), "chart: the 90 percent outline is the neutral line shifted by 2.5 K");
  const AdaptiveChartData f = BuildAdaptiveChart({}, {}, 90, 0.9);
  d8test::Check(f.ok && P(f.band80[0], 10.0, 17.4) && P(f.band80[1], 33.5, 24.685) && P(f.band80[2], 33.5, 33.485) && P(f.band80[3], 10.0, 26.2), "chart: air speed 0.9 m/s lifts only the upper edge of the 80 percent outline by 1.8 K");
  d8test::Check(P(f.band90[0], 10.0, 18.4) && P(f.band90[1], 33.5, 25.685) && P(f.band90[2], 33.5, 32.485) && P(f.band90[3], 10.0, 25.2), "chart: and of the 90 percent outline");
  d8test::Check(Near(BuildAdaptiveChart({}, {}, 80, 0.59).band80[3].y, 24.4) && Near(BuildAdaptiveChart({}, {}, 80, 0.6).band80[3].y, 25.6) && Near(BuildAdaptiveChart({}, {}, 80, 1.2).band80[3].y, 26.6), "chart: the air-speed lift is 0 below 0.6 m/s, 1.2 K from 0.6 and 2.2 K from 1.2 m/s");

  const double t = 20.0, tn = Neutral(t);
  const std::vector<double> prev = {t, t, t, t, t, t, 9.999, 33.501, 10.0, 33.5};
  const std::vector<double> op = {tn, tn + 3.5, tn + 3.5 + 0.01, tn - 3.5, tn - 3.5 - 0.01, 40.0, 21.0, 28.0, Neutral(10.0) - 3.5 - 0.5, Neutral(33.5)};
  const AdaptiveChartData d80 = BuildAdaptiveChart(prev, op, 80, 0.0);
  const int want80[10] = {0, 0, 1, 0, -1, 1, 0, 0, -1, 0};
  bool cond80 = d80.ok && d80.points.size() == 10;
  for (int i = 0; cond80 && i < 10; ++i) cond80 = d80.points[i].condition == want80[i];
  d8test::Check(cond80, "chart 80 percent: limits are inclusive, beyond them above or below, out-of-range points carry condition 0");
  d8test::Check(d80.points.size() == 10 && d80.points[5].applicable && !d80.points[6].applicable && !d80.points[7].applicable && d80.points[8].applicable && d80.points[9].applicable, "chart: applicability is 10 to 33.5 inclusive");
  d8test::Check(d80.below == 2 && d80.inside == 4 && d80.above == 2 && d80.not_applicable == 2, "chart 80 percent: counts below 2, inside 4, above 2, not applicable 2");
  d8test::Check(d80.points[0].prevailing == 20.0 && d80.points[5].operative == 40.0, "chart: points keep their input values in input order");
  const AdaptiveChartData d90 = BuildAdaptiveChart(prev, op, 90, 0.0);
  const int want90[10] = {0, 1, 1, -1, -1, 1, 0, 0, -1, 0};
  bool cond90 = d90.ok && d90.points.size() == 10;
  for (int i = 0; cond90 && i < 10; ++i) cond90 = d90.points[i].condition == want90[i];
  d8test::Check(cond90 && d90.below == 3 && d90.inside == 2 && d90.above == 3 && d90.not_applicable == 2, "chart 90 percent: the narrower band moves Tn+3.5 above and Tn-3.5 below (3 / 2 / 3 / 2)");
  // air speed lifts the upper limit of the classification, not the lower
  const AdaptiveChartData fast = BuildAdaptiveChart({t, t, t}, {tn + 3.5 + 1.8, tn + 3.5 + 1.8 + 0.01, tn - 3.5 - 0.01}, 80, 0.9);
  d8test::Check(fast.ok && fast.points[0].condition == 0 && fast.points[1].condition == 1 && fast.points[2].condition == -1 && fast.inside == 1 && fast.above == 1 && fast.below == 1, "chart: with 0.9 m/s the upper limit is Tn + 3.5 + 1.8 and the lower limit stays Tn - 3.5");
  // refusals
  const AdaptiveChartData bad1 = BuildAdaptiveChart({20.0}, {21.0, 22.0}, 80, 0.0);
  const AdaptiveChartData bad2 = BuildAdaptiveChart({20.0}, {21.0}, 85, 0.0);
  const AdaptiveChartData bad3 = BuildAdaptiveChart({20.0}, {21.0}, 80, -0.1);
  d8test::Check(!bad1.ok && !bad1.error.empty() && bad1.points.empty() && !bad2.ok && !bad2.error.empty() && !bad3.ok && !bad3.error.empty(), "chart: lists of different length, an acceptability of 85 and a negative air speed are refused");
  d8test::Check(bad1.error != bad2.error && bad2.error != bad3.error, "chart: each refusal has its own message");
  d8test::Check(BuildAdaptiveChart({20.0}, {21.0}, 90, 0.0).ok && BuildAdaptiveChart({20.0}, {21.0}, 80, 0.0).ok, "chart: 80 and 90 percent are the two accepted acceptabilities");
}

// D8-GH-HONEYBEE-5384: "Create electric lighting schedules per sensor grid from annual daylight results using an illuminance setpoint, minimum
// power and light fractions, and optional switch-off, so energy simulations include dimming."
// Rule (continuous dimming of the EnergyPlus daylighting control): required light fraction f = clamp((S - E)/S, 0, 1); f <= minimum light fraction m gives the
// minimum power fraction p; above m the power is p + (1 - p)(f - m)/(1 - m); switch-off turns the lights off only when f = 0.
// S = 300 lux, p = 0.1, m = 0.2: E = 0 gives f = 1, power 1. E = 150: f = 0.5, 0.1 + 0.9 x 0.3/0.8 = 0.4375. E = 100: f = 2/3, 0.1 + 0.9 x 0.46667/0.8 =
// 0.625. E = 30: f = 0.9, 0.1 + 0.9 x 0.7/0.8 = 0.8875. E = 240 (f = 0.2), 270 (f = 0.1), 300, 500: 0.1; with switch-off 300 and 500 give 0 but 299.9
// still gives 0.1. A negative illuminance counts as 0 (power 1). Settings p = 0, m = 0, S = 300, E = 150: 0.5. p = 0.5, m = 0.5, S = 100: E = 25 (f = 0.75)
// gives 0.5 + 0.5 x 0.25/0.5 = 0.75, E = 50 gives 0.5.
D8_EXTRA_TEST(Sq26DaylightControlDimmingRule) {
  DaylightControlSettings s;  // 300 lux, 0.1, 0.2, no switch-off
  d8test::Check(Near(DimmedPowerFraction(0.0, s), 1.0) && Near(DimmedPowerFraction(150.0, s), 0.4375) && Near(DimmedPowerFraction(100.0, s), 0.625) && Near(DimmedPowerFraction(30.0, s), 0.8875), "dimming: 0 lux full power, 150 lux 0.4375, 100 lux 0.625, 30 lux 0.8875");
  d8test::Check(Near(DimmedPowerFraction(240.0, s), 0.1) && Near(DimmedPowerFraction(270.0, s), 0.1) && Near(DimmedPowerFraction(300.0, s), 0.1) && Near(DimmedPowerFraction(500.0, s), 0.1), "dimming: at or beyond the light-fraction floor the minimum power 0.1 stays on");
  d8test::Check(Near(DimmedPowerFraction(239.0, s), 0.1 + 0.9 * (61.0 / 300.0 - 0.2) / 0.8) && DimmedPowerFraction(239.0, s) > 0.1, "dimming: just below 240 lux the power starts to rise (continuous at the floor)");
  d8test::Check(Near(DimmedPowerFraction(-50.0, s), 1.0), "dimming: a negative illuminance counts as 0");
  // 0.5 lux: f = (300 - 0.5)/300 = 0.998333, power 0.1 + 0.9 x (0.998333 - 0.2)/0.8 = 0.998125 (not the full power 1 of 0 lux)
  d8test::Check(Near(DimmedPowerFraction(0.5, s), 0.998125) && DimmedPowerFraction(0.5, s) < 1.0, "dimming: half a lux already dims by 0.001875");
  DaylightControlSettings off = s;
  off.switch_off = true;
  d8test::Check(DimmedPowerFraction(300.0, off) == 0.0 && DimmedPowerFraction(500.0, off) == 0.0 && Near(DimmedPowerFraction(299.9, off), 0.1) && Near(DimmedPowerFraction(150.0, off), 0.4375), "dimming: switch-off turns the lights off only when daylight reaches the setpoint");
  DaylightControlSettings lin;
  lin.min_power_fraction = 0.0;
  lin.min_light_fraction = 0.0;
  d8test::Check(Near(DimmedPowerFraction(150.0, lin), 0.5) && Near(DimmedPowerFraction(300.0, lin), 0.0) && Near(DimmedPowerFraction(75.0, lin), 0.75), "dimming: p = 0 and m = 0 is plain linear dimming");
  DaylightControlSettings mid;
  mid.setpoint_lux = 100.0;
  mid.min_power_fraction = 0.5;
  mid.min_light_fraction = 0.5;
  d8test::Check(Near(DimmedPowerFraction(25.0, mid), 0.75) && Near(DimmedPowerFraction(50.0, mid), 0.5) && Near(DimmedPowerFraction(0.0, mid), 1.0), "dimming: setpoint 100, p = m = 0.5 gives 0.75 at 25 lux, 0.5 at 50 lux");
  DaylightControlSettings full;
  full.min_power_fraction = 1.0;
  d8test::Check(Near(DimmedPowerFraction(0.0, full), 1.0) && Near(DimmedPowerFraction(1000.0, full), 1.0), "dimming: a minimum power of 1 never dims");
  DaylightControlSettings b1 = s, b2 = s, b3 = s, b4 = s, b5 = s;
  b1.setpoint_lux = 0.0;
  b2.min_power_fraction = 1.1;
  b3.min_power_fraction = -0.1;
  b4.min_light_fraction = 1.0;
  b5.min_light_fraction = -0.1;
  d8test::Check(DimmedPowerFraction(100.0, b1) == -1.0 && DimmedPowerFraction(100.0, b2) == -1.0 && DimmedPowerFraction(100.0, b3) == -1.0 && DimmedPowerFraction(100.0, b4) == -1.0 && DimmedPowerFraction(100.0, b5) == -1.0, "dimming: setpoint 0, power fraction 1.1 or -0.1 and light fraction 1.0 or -0.1 are refused");
  DaylightControlSettings edge = s;
  edge.min_power_fraction = 0.0;
  edge.min_light_fraction = 0.999;
  d8test::Check(DimmedPowerFraction(100.0, edge) >= 0.0 && DimmedPowerFraction(100.0, edge) < 1.0, "dimming: a light fraction just below 1 and a power fraction of 0 are accepted");
}

// Schedule of a grid: three sensors, four hours, settings of the dimming test.
// s0: 0 150 300 500 -> 1 0.4375 0.1 0.1; s1: 100 240 270 30 -> 0.625 0.1 0.1 0.8875; s2: 300 0 150 300 -> 0.1 1 0.4375 0.1.
// Equal weights: (1 + 0.625 + 0.1)/3 = 0.575, (0.4375 + 0.1 + 1)/3 = 0.5125, (0.1 + 0.1 + 0.4375)/3 = 0.2125, (0.1 + 0.8875 + 0.1)/3 = 0.3625.
// Weights 1, 0, 3 (sum 4): (1 + 0.3)/4 = 0.325, (0.4375 + 3)/4 = 0.859375, (0.1 + 1.3125)/4 = 0.353125, (0.1 + 0.3)/4 = 0.1.
// Switch-off: s0 hours 2 and 3 and s2 hours 0 and 3 are 0 instead of 0.1: (1 + 0.625 + 0)/3 = 0.541667, hour 1 unchanged 0.5125, (0 + 0.1 + 0.4375)/3 = 0.179167,
// (0 + 0.8875 + 0)/3 = 0.295833 (s0 is 500 lux and s2 300 lux). Occupied 1 0 1 1: hour 1 is 0 whatever the daylight.
D8_EXTRA_TEST(Sq26DaylightControlScheduleOfAGrid) {
  const std::vector<std::vector<double>> lux = {{0, 150, 300, 500}, {100, 240, 270, 30}, {300, 0, 150, 300}};
  DaylightControlSettings s;
  const LightingSchedule eq = DaylightControlSchedule(lux, {}, {}, s);
  d8test::Check(eq.ok && eq.fraction.size() == 4 && Near(eq.fraction[0], 0.575) && Near(eq.fraction[1], 0.5125) && Near(eq.fraction[2], 0.2125) && Near(eq.fraction[3], 0.3625), "schedule: the hourly fraction of a grid is the mean of its sensors: 0.575 0.5125 0.2125 0.3625");
  const LightingSchedule w = DaylightControlSchedule(lux, {1.0, 0.0, 3.0}, {}, s);
  d8test::Check(w.ok && Near(w.fraction[0], 0.325) && Near(w.fraction[1], 0.859375) && Near(w.fraction[2], 0.353125) && Near(w.fraction[3], 0.1), "schedule: with weights 1, 0, 3 the mean is weighted: 0.325 0.859375 0.353125 0.1");
  DaylightControlSettings off = s;
  off.switch_off = true;
  const LightingSchedule so = DaylightControlSchedule(lux, {}, {}, off);
  d8test::Check(so.ok && Near(so.fraction[0], 0.625 / 3.0 + 1.0 / 3.0) && Near(so.fraction[1], 0.5125) && Near(so.fraction[2], 0.5375 / 3.0) && Near(so.fraction[3], 0.8875 / 3.0), "schedule: switch-off zeroes the sensors that reach the setpoint (0.541667 0.5125 0.179167 0.295833)");
  const LightingSchedule oc = DaylightControlSchedule(lux, {}, {1, 0, 1, 1}, s);
  d8test::Check(oc.ok && Near(oc.fraction[0], 0.575) && oc.fraction[1] == 0.0 && Near(oc.fraction[2], 0.2125) && Near(oc.fraction[3], 0.3625), "schedule: an unoccupied hour has fraction 0");
  const LightingSchedule one = DaylightControlSchedule({{150.0}}, {}, {}, s);
  d8test::Check(one.ok && one.fraction.size() == 1 && Near(one.fraction[0], 0.4375), "schedule: one sensor, one hour");
  const LightingSchedule zero_w = DaylightControlSchedule(lux, {0.0, 2.0, 0.0}, {}, s);
  d8test::Check(zero_w.ok && Near(zero_w.fraction[0], 0.625) && Near(zero_w.fraction[3], 0.8875), "schedule: a single sensor with weight is that sensor alone");
  // refusals, each with a message of its own
  const LightingSchedule r1 = DaylightControlSchedule({}, {}, {}, s);
  const LightingSchedule r2 = DaylightControlSchedule({{}}, {}, {}, s);
  const LightingSchedule r3 = DaylightControlSchedule({{1, 2}, {1}}, {}, {}, s);
  const LightingSchedule r4 = DaylightControlSchedule(lux, {1.0, 2.0}, {}, s);
  const LightingSchedule r5 = DaylightControlSchedule(lux, {1.0, -1.0, 1.0}, {}, s);
  const LightingSchedule r6 = DaylightControlSchedule(lux, {0.0, 0.0, 0.0}, {}, s);
  const LightingSchedule r7 = DaylightControlSchedule(lux, {}, {1, 1}, s);
  DaylightControlSettings bad = s;
  bad.setpoint_lux = -1.0;
  const LightingSchedule r8 = DaylightControlSchedule(lux, {}, {}, bad);
  d8test::Check(!r1.ok && !r2.ok && !r3.ok && !r4.ok && !r5.ok && !r6.ok && !r7.ok && !r8.ok && r1.fraction.empty() && r8.fraction.empty(), "schedule: no sensors, empty series, unequal series, wrong weight count, negative or zero-sum weights, wrong occupied size and bad settings are refused");
  d8test::Check(r1.error == "no sensors" && r2.error == "empty illuminance series" && r3.error == "the sensor series differ in length" && r4.error == "one weight per sensor is needed" && r5.error == "a weight is negative" && r6.error == "the weights sum to zero" && r7.error == "the occupied list must have one flag per hour" && r8.error == "the settings are out of range", "schedule: the exact refusal messages");
  const std::string* msgs[8] = {&r1.error, &r2.error, &r3.error, &r4.error, &r5.error, &r6.error, &r7.error, &r8.error};
  bool distinct = true;
  for (int i = 0; i < 8; ++i) {
    distinct = distinct && !msgs[i]->empty();
    for (int j = i + 1; j < 8; ++j) distinct = distinct && *msgs[i] != *msgs[j];
  }
  d8test::Check(distinct, "schedule: the eight refusals carry eight different messages");
}
