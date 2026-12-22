// SQ24 bim: D8-GH-LADYBUG-5006 (analysis periods, hour-of-year and date-time conversion, slicing a year of data to a period) and
// D8-GH-LADYBUG-5044 (unit conversion) -- include/dino8/kernel/sq24_bim_climate.h, src/sq24_bim_climate.cpp.
// Calendar oracle: a separate three-level loop over a month-length table written in this file (month, day, hour in calendar order), so
// the hour of year of every entry is its running count. Unit oracle: factors from exact definitions (ft 0.3048 m, in 0.0254 m, lb
// 0.45359237 kg, mph 0.44704 m/s, kt 1852/3600 m/s, Btu(IT) 1055.05585262 J, atm 101325 Pa, psi = lb x 9.80665 / in^2, US gal 3.785411784 L)
// worked out with exact rational arithmetic outside the program; the expected numbers below are those results.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_climate.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Rel(double a, double b, double rel = 1e-9) { return std::fabs(a - b) <= rel * std::fmax(std::fabs(b), 1e-300); }

struct Stamp { int month, day, hour; };
std::vector<Stamp> ReferenceYear(bool leap) {
  const int ml[12] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  std::vector<Stamp> v;
  for (int m = 1; m <= 12; ++m)
    for (int d = 1; d <= ml[m - 1]; ++d)
      for (int h = 0; h < 24; ++h) v.push_back({m, d, h});
  return v;
}

// Clauses (LADYBUG-5006): month lengths and day numbers incl. Feb 29; hour of year <-> date-time exact for all 8760 and 8784 hours;
// minutes as fractions; the end of the year and negative values are refused; a period counts days x hours x timestep entries; the
// first / last entries; a period that wraps the year end; the daily hour window; a single day with 6 steps per hour; slicing a year
// series; invalid periods (Feb 29 in a common year, start hour after end hour, timestep outside 1..60, hours outside 0..23).
D8_EXTRA_TEST(Sq24CalendarHourOfYearRoundTripAllHours) {
  for (int leap = 0; leap < 2; ++leap) {
    const std::vector<Stamp> ref = ReferenceYear(leap != 0);
    bool fwd = ref.size() == (leap ? 8784u : 8760u), back = true;
    for (size_t i = 0; i < ref.size() && fwd; ++i) {
      CalDateTime c;
      if (!HourToDateTime(static_cast<double>(i), leap != 0, c) || c.month != ref[i].month || c.day != ref[i].day || c.hour != ref[i].hour || c.minute != 0) fwd = false;
      double h = -1;
      if (!DateTimeToHour({ref[i].month, ref[i].day, ref[i].hour, 0}, leap != 0, h) || h != static_cast<double>(i)) back = false;
    }
    d8test::Check(fwd, leap ? "calendar: every one of the 8784 hours of a leap year converts to its date-time" : "calendar: every one of the 8760 hours converts to its date-time");
    d8test::Check(back, leap ? "calendar: every date-time of a leap year converts back to its hour (exact)" : "calendar: every date-time converts back to its hour (exact)");
  }
  double h = 0;
  d8test::Check(DateTimeToHour({3, 1, 0, 0}, false, h) && h == 1416.0 && DateTimeToHour({3, 1, 0, 0}, true, h) && h == 1440.0, "calendar: 1 March 00:00 is hour 1416 (common year) and 1440 (leap year)");
  d8test::Check(DateTimeToHour({7, 4, 12, 30}, false, h) && h == 4428.5 && DateTimeToHour({12, 31, 23, 59}, false, h) && std::fabs(h - (8759.0 + 59.0 / 60.0)) < 1e-12, "calendar: 4 July 12:30 is 4428.5, 31 December 23:59 is 8759.9833");
  CalDateTime c;
  d8test::Check(HourToDateTime(4428.5, false, c) && c.month == 7 && c.day == 4 && c.hour == 12 && c.minute == 30, "calendar: 4428.5 is 4 July 12:30");
  d8test::Check(HourToDateTime(8759.5, false, c) && c.month == 12 && c.day == 31 && c.hour == 23 && c.minute == 30 && HourToDateTime(8783.0, true, c) && c.month == 12 && c.day == 31 && c.hour == 23, "calendar: the last half hour and the last leap hour");
  d8test::Check(HourToDateTime(1440.0 - 1.0, true, c) && c.month == 2 && c.day == 29 && c.hour == 23, "calendar: hour 1439 of a leap year is 29 February 23:00");
  // refusals
  d8test::Check(!HourToDateTime(8760.0, false, c) && !HourToDateTime(8784.0, true, c) && HourToDateTime(8760.0, true, c) && !HourToDateTime(-0.5, false, c) && !HourToDateTime(std::nan(""), false, c), "calendar: the end of the year, negative and NaN hours are refused");
  d8test::Check(!DateTimeToHour({2, 29, 0, 0}, false, h) && DateTimeToHour({2, 29, 0, 0}, true, h) && h == 1416.0, "calendar: 29 February exists only in a leap year (hour 1416, the same as 1 March of a common year)");
  d8test::Check(!DateTimeToHour({13, 1, 0, 0}, false, h) && !DateTimeToHour({0, 1, 0, 0}, false, h) && !DateTimeToHour({4, 31, 0, 0}, false, h) && !DateTimeToHour({1, 0, 0, 0}, false, h) && !DateTimeToHour({1, 1, 24, 0}, false, h) && !DateTimeToHour({1, 1, -1, 0}, false, h) && !DateTimeToHour({1, 1, 0, 60}, false, h) && !DateTimeToHour({1, 1, 0, -1}, false, h), "calendar: nonexistent months, days, hours and minutes are refused");
  d8test::Check(DaysInMonth(2, false) == 28 && DaysInMonth(2, true) == 29 && DaysInMonth(4, true) == 30 && DaysInMonth(12, false) == 31 && DaysInMonth(0, false) == 0 && DaysInMonth(13, true) == 0 && DayOfYear(12, 31, false) == 365 && DayOfYear(12, 31, true) == 366 && DayOfYear(2, 29, false) == 0 && DayOfYear(3, 0, false) == 0 && DayOfYear(3, -1, false) == 0 && DayOfYear(3, 32, false) == 0 && DayOfYear(3, 31, false) == 90 && DayOfYear(0, 5, false) == 0 && DayOfYear(13, 5, false) == 0 && DayOfYear(-1, 5, false) == 0, "calendar: month lengths and day numbers (day 0 and 32 of March, months 0, 13 and -1 do not exist; 31 March is day 90)");
}

D8_EXTRA_TEST(Sq24CalendarAnalysisPeriods) {
  AnalysisPeriod full;
  d8test::Check(PeriodCount(full) == 8760 && PeriodHours(full).size() == 8760, "period: the default period is the whole year, 8760 entries");
  const std::vector<double> fh = PeriodHours(full);
  bool seq = fh.size() == 8760;
  for (size_t i = 0; seq && i < fh.size(); ++i) seq = fh[i] == static_cast<double>(i);
  d8test::Check(seq, "period: the whole year lists hours 0 .. 8759 in order");
  AnalysisPeriod leap = full;
  leap.leap = true;
  AnalysisPeriod fine = full;
  fine.timestep = 6;
  d8test::Check(PeriodCount(leap) == 8784 && PeriodCount(fine) == 8760 * 6 && PeriodHours(fine).size() == 52560, "period: leap year 8784 entries, six steps per hour 52560 entries");
  // winter wrap: 1 December .. 28 February, common year: 31 + 31 + 28 = 90 days = 2160 hours; first entry is 1 Dec 00:00 = 334 x 24 = 8016, hour 744 is 1 Jan = 0, last is 28 Feb 23:00 = 58 x 24 + 23 = 1415
  AnalysisPeriod w;
  w.st_month = 12; w.st_day = 1; w.end_month = 2; w.end_day = 28;
  const std::vector<double> wh = PeriodHours(w);
  d8test::Check(PeriodCount(w) == 2160 && wh.size() == 2160 && wh[0] == 8016.0 && wh[743] == 8759.0 && wh[744] == 0.0 && wh[2159] == 1415.0, "period: 1 Dec - 28 Feb wraps the year end: 2160 hours, 8016 .. 8759 then 0 .. 1415");
  AnalysisPeriod wl = w;
  wl.leap = true;
  wl.end_day = 29;
  const std::vector<double> wlh = PeriodHours(wl);
  d8test::Check(PeriodCount(wl) == 91 * 24 && wlh.size() == 2184 && wlh[0] == 8040.0 && wlh[2183] == 1439.0, "period: the same wrap in a leap year ending 29 Feb: 91 days, first hour 8040, last 1439");
  // single day: 21 June (day 172, first hour 171 x 24 = 4104) with 6 steps per hour: 144 entries, step 1/6 of an hour, last 4127 + 5/6; with hours 9..17 only 54 entries starting at 4104 + 9
  AnalysisPeriod d;
  d.st_month = d.end_month = 6; d.st_day = d.end_day = 21; d.timestep = 6;
  const std::vector<double> dh = PeriodHours(d);
  d8test::Check(PeriodCount(d) == 144 && dh.size() == 144 && dh[0] == 4104.0 && std::fabs(dh[1] - (4104.0 + 1.0 / 6.0)) < 1e-12 && std::fabs(dh[143] - (4127.0 + 5.0 / 6.0)) < 1e-12, "period: a single day at 6 steps per hour has 144 entries from 4104 in steps of 1/6 hour");
  d.st_hour = 9; d.end_hour = 17;
  const std::vector<double> dw = PeriodHours(d);
  d8test::Check(PeriodCount(d) == 54 && dw.size() == 54 && dw[0] == 4113.0 && std::fabs(dw[53] - (4121.0 + 5.0 / 6.0)) < 1e-12, "period: hours 9 to 17 inclusive at 6 steps: 54 entries from 4113 to 4121.83");
  AnalysisPeriod june;
  june.st_month = june.end_month = 6; june.st_day = 1; june.end_day = 30; june.st_hour = 9; june.end_hour = 17;
  d8test::Check(PeriodCount(june) == 270 && PeriodHours(june).size() == 270 && PeriodHours(june)[0] == 3624.0 + 9.0, "period: June, hours 9..17: 30 x 9 = 270 entries, first 3633 (1 June is day 152)");
  // start equal to end day but later hour window is valid; a start day after the end day within a year wraps (negative control for 'no wrap')
  AnalysisPeriod one = june;
  one.end_day = 1;
  d8test::Check(PeriodCount(one) == 9, "period: start day equal to end day is one day");
  AnalysisPeriod wrap1 = june;
  wrap1.st_day = 30; wrap1.end_day = 1;
  d8test::Check(PeriodCount(wrap1) == 365 * 9 - 28 * 9 && PeriodCount(wrap1) == 337 * 9, "period: 30 June to 1 June wraps around nearly the whole year (337 days)");
  // slicing: the value of every year entry is its index; the slice of the period returns those indices
  std::vector<double> year(8760 * 6);
  for (size_t i = 0; i < year.size(); ++i) year[i] = static_cast<double>(i);
  const std::vector<double> sl = SliceToPeriod(year, d);
  d8test::Check(sl.size() == 54 && sl[0] == 4113.0 * 6 && sl[1] == 4113.0 * 6 + 1 && sl[53] == 4122.0 * 6 - 1, "slice: the series is cut to the period entries (indices 24678 .. 24731)");
  d8test::Check(SliceToPeriod(std::vector<double>(8760, 1.0), d).empty() && SliceToPeriod(year, leap).empty(), "slice: a series of the wrong length gives nothing");
  std::vector<double> yw(8760);
  for (size_t i = 0; i < yw.size(); ++i) yw[i] = static_cast<double>(i);
  const std::vector<double> sw = SliceToPeriod(yw, w);
  d8test::Check(sw.size() == 2160 && sw[0] == 8016.0 && sw[744] == 0.0 && sw[2159] == 1415.0, "slice: a wrapping period takes the end of the year first");
  // invalid periods
  std::string err;
  AnalysisPeriod bad = full;
  bad.st_month = 2; bad.st_day = 29;
  d8test::Check(!ValidatePeriod(bad, &err) && !err.empty() && PeriodCount(bad) == 0 && PeriodHours(bad).empty(), "period: 29 February as start date of a common year is refused");
  bad = full; bad.end_month = 2; bad.end_day = 30; bad.leap = true;
  d8test::Check(!ValidatePeriod(bad) && PeriodCount(bad) == 0, "period: 30 February is refused even in a leap year");
  bad = full; bad.st_hour = 12; bad.end_hour = 11;
  d8test::Check(!ValidatePeriod(bad) && PeriodCount(bad) == 0, "period: start hour after end hour is refused");
  bad = full; bad.timestep = 0;
  AnalysisPeriod bad61 = full; bad61.timestep = 61;
  AnalysisPeriod bad60 = full; bad60.timestep = 60;
  d8test::Check(!ValidatePeriod(bad) && !ValidatePeriod(bad61) && ValidatePeriod(bad60) && PeriodCount(bad60) == 8760 * 60, "period: timestep 0 and 61 are refused, 60 is allowed");
  bad = full; bad.end_hour = 24;
  AnalysisPeriod badneg = full; badneg.st_hour = -1;
  AnalysisPeriod same = full; same.st_hour = same.end_hour = 23;
  d8test::Check(!ValidatePeriod(bad) && !ValidatePeriod(badneg) && ValidatePeriod(same) && PeriodCount(same) == 365, "period: hours outside 0..23 are refused; one hour a day over the year is 365 entries");
  AnalysisPeriod badm = full; badm.st_month = 13;
  AnalysisPeriod bade = full; bade.end_month = 0;
  d8test::Check(!ValidatePeriod(badm) && !ValidatePeriod(bade), "period: month 13 and month 0 are refused");
  d8test::Check(ValidatePeriod(full) && ValidatePeriod(w), "period: the default and the winter wrap are valid");
}

struct UnitCase { double v; const char* from; const char* to; double expect; };

D8_EXTRA_TEST(Sq24UnitsConvertExactFactors) {
  // every unit of the table converted to the base unit of its kind (3.7 of each, 7 for bases already in the list)
  const UnitCase to_base[] = {
    {3.7, "mm", "m", 0.0037}, {3.7, "cm", "m", 0.037}, {3.7, "km", "m", 3700.0}, {3.7, "in", "m", 0.09398}, {3.7, "ft", "m", 1.12776},
    {3.7, "yd", "m", 3.38328}, {3.7, "mi", "m", 5954.5728}, {3.7, "cm2", "m2", 0.00037}, {3.7, "ft2", "m2", 0.343741248}, {3.7, "in2", "m2", 0.002387092},
    {3.7, "L", "m3", 0.0037}, {3.7, "ft3", "m3", 0.1047723323904}, {3.7, "gal", "m3", 0.0140060236008}, {3.7, "g", "kg", 0.0037}, {3.7, "lb", "kg", 1.678291769},
    {3.7, "min", "s", 222.0}, {3.7, "h", "s", 13320.0}, {3.7, "km/h", "m/s", 1.0277777777777777}, {3.7, "mph", "m/s", 1.654048},
    {3.7, "ft/s", "m/s", 1.12776}, {3.7, "kt", "m/s", 1.9034444444444445}, {3.7, "dF", "dC", 2.0555555555555554}, {3.7, "kJ", "J", 3700.0},
    {3.7, "MJ", "J", 3700000.0}, {3.7, "Wh", "J", 13320.0}, {3.7, "kWh", "J", 13320000.0}, {3.7, "MWh", "J", 13320000000.0},
    {3.7, "Btu", "J", 3903.706654694}, {3.7, "kBtu", "J", 3903706.654694}, {3.7, "kW", "W", 3700.0}, {3.7, "Btu/h", "W", 1.0843629596372222},
    {3.7, "kW/m2", "W/m2", 3700.0}, {3.7, "Btu/h-ft2", "W/m2", 11.67198575673328}, {3.7, "kWh/m2", "Wh/m2", 3700.0},
    {3.7, "kBtu/ft2", "Wh/m2", 11671.98575673328}, {3.7, "Btu/ft2", "Wh/m2", 11.67198575673328}, {3.7, "fc", "lux", 39.826468541825975},
    {3.7, "kPa", "Pa", 3700.0}, {3.7, "bar", "Pa", 370000.0}, {3.7, "atm", "Pa", 374902.5}, {3.7, "psi", "Pa", 25510.601984722936},
    {3.7, "Btu/h-ft2-F", "W/m2-K", 21.009574362119906},
  };
  int bad = 0;
  std::string first_bad;
  for (const UnitCase& c : to_base) {
    double o = 0;
    if (!ConvertUnit(c.v, c.from, c.to, o) || !Rel(o, c.expect)) {
      ++bad;
      if (first_bad.empty()) first_bad = std::string(c.from) + "->" + c.to;
    }
  }
  d8test::Check(bad == 0, ("units: all 42 unit factors match the exact definitions; first mismatch: " + first_bad).c_str());
  // the reverse direction of the same table divides instead of multiplying
  int bad_rev = 0;
  for (const UnitCase& c : to_base) {
    double o = 0;
    if (!ConvertUnit(c.expect, c.to, c.from, o) || !Rel(o, c.v)) ++bad_rev;
  }
  d8test::Check(bad_rev == 0, "units: each conversion reverses exactly (base unit back to the unit)");
  const UnitCase pairs[] = {
    {100.0, "kWh/m2", "kBtu/ft2", 31.699833062815053}, {1000.0, "W/m2", "Btu/h-ft2", 316.99833062815054}, {500.0, "lux", "fc", 46.45152},
    {30.0, "m/s", "mph", 67.10808876163208}, {1.0, "psi", "kPa", 6.894757293168361}, {2.5, "W/m2-K", "Btu/h-ft2-F", 0.4402754592057646},
    {10.0, "L", "gal", 2.6417205235814842}, {1.0, "atm", "psi", 14.695948775513449}, {60.0, "mph", "km/h", 96.56064}, {100.0, "kt", "km/h", 185.2},
  };
  int bad_pairs = 0;
  for (const UnitCase& c : pairs) {
    double o = 0;
    if (!ConvertUnit(c.v, c.from, c.to, o) || !Rel(o, c.expect)) ++bad_pairs;
  }
  d8test::Check(bad_pairs == 0, "units: SI <-> IP pairs (kWh/m2 -> kBtu/ft2, W/m2 -> Btu/h-ft2, lux -> fc, m/s -> mph, psi -> kPa, ...) match the exact factors");
  double o = 0;
  d8test::Check(ConvertUnit(5.0, "m", "m", o) && o == 5.0 && ConvertUnit(0.0, "kg", "lb", o) && o == 0.0, "units: the identity and zero convert exactly");
}

D8_EXTRA_TEST(Sq24UnitsTemperatureAndRefusals) {
  // temperature scales: 0 C = 32 F = 273.15 K, 100 C = 212 F, -40 F = -40 C, -459.67 F = 0 K, 72 F = 22.2222 C, 300 K = 26.85 C
  double o = 0;
  d8test::Check(ConvertUnit(0.0, "C", "F", o) && Rel(o, 32.0) && ConvertUnit(100.0, "C", "F", o) && Rel(o, 212.0) && ConvertUnit(-40.0, "F", "C", o) && Rel(o, -40.0), "units: 0 C = 32 F, 100 C = 212 F, -40 F = -40 C");
  d8test::Check(ConvertUnit(0.0, "C", "K", o) && Rel(o, 273.15) && ConvertUnit(0.0, "K", "C", o) && Rel(o, -273.15) && ConvertUnit(300.0, "K", "C", o) && Rel(o, 26.85), "units: 0 C = 273.15 K, 300 K = 26.85 C");
  d8test::Check(ConvertUnit(-459.67, "F", "K", o) && std::fabs(o) < 1e-9 && ConvertUnit(72.0, "F", "C", o) && Rel(o, 22.22222222222222) && ConvertUnit(32.0, "F", "K", o) && Rel(o, 273.15) && ConvertUnit(300.0, "K", "F", o) && Rel(o, 80.33), "units: -459.67 F = 0 K, 72 F = 22.2222 C, 32 F = 273.15 K, 300 K = 80.33 F");
  // temperature differences scale without an offset: 9 dF = 5 dC, 10 dC = 18 dF
  d8test::Check(ConvertUnit(9.0, "dF", "dC", o) && Rel(o, 5.0) && ConvertUnit(10.0, "dC", "dF", o) && Rel(o, 18.0) && ConvertUnit(0.0, "dC", "dF", o) && o == 0.0, "units: temperature differences have no offset (9 dF = 5 dC, 0 stays 0)");
  // refusals
  std::string err;
  o = 123.0;
  d8test::Check(!ConvertUnit(1.0, "kWh", "m", o, &err) && !err.empty() && o == 123.0, "units: kWh to m is refused (kinds differ) and the output stays untouched");
  d8test::Check(!ConvertUnit(1.0, "C", "dC", o) && !ConvertUnit(1.0, "ft", "ft2", o) && !ConvertUnit(1.0, "W", "Btu", o) && !ConvertUnit(1.0, "m/s", "m", o), "units: a temperature to a difference, length to area, power to energy and speed to length are refused");
  err.clear();
  d8test::Check(!ConvertUnit(1.0, "furlong", "m", o, &err) && !err.empty() && !ConvertUnit(1.0, "m", "", o) && !ConvertUnit(1.0, "M", "m", o), "units: an unknown, empty or wrongly cased unit is refused");
  // collections
  std::vector<double> out = {42.0};
  d8test::Check(ConvertCollection({0.0, 100.0, -40.0}, "C", "F", out) && out.size() == 3 && Rel(out[0], 32.0) && Rel(out[1], 212.0) && Rel(out[2], -40.0), "units: a collection converts every value");
  d8test::Check(ConvertCollection({}, "C", "F", out) && out.empty(), "units: an empty collection converts to an empty one");
  out = {42.0};
  d8test::Check(!ConvertCollection({1.0, 2.0}, "C", "m", out) && out.size() == 1 && out[0] == 42.0, "units: an incompatible collection conversion leaves the output untouched");
  // the customary SI <-> IP pairs
  const char* pr[][2] = {{"C", "F"}, {"dC", "dF"}, {"m", "ft"}, {"mm", "in"}, {"m2", "ft2"}, {"m3", "ft3"}, {"L", "gal"}, {"kg", "lb"}, {"m/s", "mph"}, {"W", "Btu/h"}, {"kWh", "kBtu"}, {"W/m2", "Btu/h-ft2"}, {"kWh/m2", "kBtu/ft2"}, {"lux", "fc"}, {"Pa", "psi"}, {"W/m2-K", "Btu/h-ft2-F"}};
  bool ok = true;
  for (const auto& p : pr) ok = ok && ImperialUnitOf(p[0]) == p[1] && SiUnitOf(p[1]) == p[0];
  d8test::Check(ok, "units: the customary SI <-> imperial pairs map both ways");
  d8test::Check(ImperialUnitOf("km/h") == "mph" && ImperialUnitOf("furlong").empty() && ImperialUnitOf("ft").empty() && SiUnitOf("m").empty() && SiUnitOf("").empty(), "units: km/h also maps to mph; unknown units and wrong-side units have no counterpart");
}

// Messages of the period refusals and the first-wins rule of the pair table.
D8_EXTRA_TEST(Sq24CalendarPeriodMessages) {
  std::string err;
  AnalysisPeriod a;
  a.st_month = 2; a.st_day = 29;
  d8test::Check(!ValidatePeriod(a, &err) && err.find("start date") != std::string::npos, "period: a start date that does not exist is named as such");
  AnalysisPeriod b;
  b.end_month = 4; b.end_day = 31;
  err.clear();
  d8test::Check(!ValidatePeriod(b, &err) && err.find("end date") != std::string::npos, "period: an end date that does not exist is named as such");
  AnalysisPeriod c;
  c.end_hour = 24;
  err.clear();
  d8test::Check(!ValidatePeriod(c, &err) && err.find("0..23") != std::string::npos, "period: an hour outside 0..23 is named as such");
  AnalysisPeriod d;
  d.st_hour = 5; d.end_hour = 4;
  err.clear();
  d8test::Check(!ValidatePeriod(d, &err) && err.find("after the end hour") != std::string::npos, "period: a start hour after the end hour is named as such");
  AnalysisPeriod e;
  e.timestep = 61;
  err.clear();
  d8test::Check(!ValidatePeriod(e, &err) && err.find("timestep") != std::string::npos && ValidatePeriod(e) == false, "period: a timestep outside 1..60 is named as such");
  AnalysisPeriod ok;
  err = "unchanged";
  d8test::Check(ValidatePeriod(ok, &err) && err == "unchanged" && ValidatePeriod(ok), "period: a valid period leaves the message alone");
  // days before each month in a common year: 0 31 59 90 120 151 181 212 243 273 304 334; leap years add one from March
  const int before[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  bool days = true;
  for (int m = 1; m <= 12; ++m) {
    days = days && DayOfYear(m, 1, false) == before[m - 1] + 1 && DayOfYear(m, DaysInMonth(m, false), false) == before[m - 1] + DaysInMonth(m, false) && DayOfYear(m, 1, true) == before[m - 1] + 1 + (m > 2 ? 1 : 0);
  }
  d8test::Check(days, "calendar: the first and last day of every month have the day numbers of the cumulative month table (common and leap years)");
  d8test::Check(SiUnitOf("mph") == "m/s" && ImperialUnitOf("m/s") == "mph" && ImperialUnitOf("km/h") == "mph" && SiUnitOf("psi") == "Pa" && SiUnitOf("Btu/h-ft2-F") == "W/m2-K", "units: the first pair that names an imperial unit decides its SI unit (mph -> m/s, not km/h)");
}
}  // namespace
