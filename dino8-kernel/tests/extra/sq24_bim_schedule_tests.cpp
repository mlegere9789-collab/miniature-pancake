// SQ24 bim: schedules (include/dino8/kernel/sq24_bim_schedule.h, src/sq24_bim_schedule.cpp):
//   D8-GH-HONEYBEE-5352 fixed-interval schedule over an analysis period with a type limit,
//   D8-GH-HONEYBEE-5397 24-hour weekday lists with holidays and design days, constant and seasonal schedules,
//   D8-GH-HONEYBEE-5344 dynamic aperture group state schedule (-1 excludes the hour).
// Weekdays were looked up outside the program: 1 January 2026 is a Thursday (0 = Monday: 3), 2 March 2026 a Monday, 14 February 2026 a
// Saturday, 25 December 2026 a Friday; in the leap year 2028 1 January is a Saturday (5), 29 February a Tuesday (1), 31 December a Sunday (6).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_schedule.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

TypeLimit OnOff() {
  TypeLimit t;
  t.name = "On-Off";
  t.has_lower = t.has_upper = true;
  t.lower = 0;
  t.upper = 1;
  t.discrete = true;
  t.unit = "";
  return t;
}
TypeLimit Fraction() {
  TypeLimit t;
  t.name = "Fractional";
  t.has_lower = t.has_upper = true;
  t.lower = 0;
  t.upper = 1;
  t.unit = "fraction";
  return t;
}

// D8-GH-HONEYBEE-5352. Clauses: one value per period entry in chronological order; value at a date and time is the entry whose timestep contains it
// (15-minute entries: minute 0..14 the first, 15..29 the second, ...); times outside the period (other days, hours outside the window) return the outside
// value; a wrapping period; the type limit (inclusive bounds, discrete, NaN) validates every value and its unit is kept; refused: wrong count, invalid period.
// Full year, hourly, value (7 i) mod 13: 1 Mar 17:30 is hour 1433 -> (1433 x 7) mod 13 = 8; 31 Dec 23:00 is 8759 -> 5.
D8_EXTRA_TEST(Sq24ScheduleFixedIntervalValues) {
  AnalysisPeriod year;
  std::vector<double> v(8760);
  for (int i = 0; i < 8760; ++i) v[i] = (i * 7) % 13;
  TypeLimit lim;
  lim.has_lower = true;
  lim.lower = 0;
  lim.unit = "W/m2";
  const FixedIntervalSchedule s = MakeFixedIntervalSchedule(v, year, lim);
  d8test::Check(s.ok && s.limit.unit == "W/m2" && s.values.size() == 8760, "fixed schedule: a full hourly year is accepted and keeps the unit of its type limit");
  d8test::Check(Near(FixedIntervalValueAt(s, 3, 1, 17, 30), static_cast<double>((1433 * 7) % 13)) && Near(FixedIntervalValueAt(s, 12, 31, 23, 0), static_cast<double>((8759 * 7) % 13)) && Near(FixedIntervalValueAt(s, 1, 1, 0, 0), 0.0), "fixed schedule: 1 March 17:30 gives entry 1433, 31 December 23:00 entry 8759, 1 January 00:00 entry 0");
  d8test::Check(std::isnan(FixedIntervalValueAt(s, 2, 29, 0, 0)) && std::isnan(FixedIntervalValueAt(s, 1, 1, 24, 0)) && std::isnan(FixedIntervalValueAt(s, 1, 1, 0, 60)), "fixed schedule: a time that does not exist gives NaN");
  // 21 June, 09:00..17:59, 15-minute entries: 36 values 0, 0.5, ... 17.5; outside value -1
  AnalysisPeriod day;
  day.st_month = day.end_month = 6;
  day.st_day = day.end_day = 21;
  day.st_hour = 9;
  day.end_hour = 17;
  day.timestep = 4;
  std::vector<double> dv(36);
  for (int i = 0; i < 36; ++i) dv[i] = 0.5 * i;
  const FixedIntervalSchedule d = MakeFixedIntervalSchedule(dv, day, TypeLimit(), -1.0);
  d8test::Check(d.ok && Near(FixedIntervalValueAt(d, 6, 21, 9, 0), 0.0) && Near(FixedIntervalValueAt(d, 6, 21, 9, 14), 0.0) && Near(FixedIntervalValueAt(d, 6, 21, 9, 15), 0.5) && Near(FixedIntervalValueAt(d, 6, 21, 9, 59), 1.5), "fixed schedule: minutes 0..14 read the first 15-minute entry, 15 the second, 59 the fourth of the hour");
  d8test::Check(Near(FixedIntervalValueAt(d, 6, 21, 10, 0), 2.0) && Near(FixedIntervalValueAt(d, 6, 21, 13, 30), 0.5 * ((13 - 9) * 4 + 2)) && Near(FixedIntervalValueAt(d, 6, 21, 17, 45), 17.5), "fixed schedule: entries advance 4 per hour: 10:00 is 2.0, 13:30 is 9.0, 17:45 is 17.5");
  d8test::Check(Near(FixedIntervalValueAt(d, 6, 21, 8, 59), -1.0) && Near(FixedIntervalValueAt(d, 6, 21, 18, 0), -1.0) && Near(FixedIntervalValueAt(d, 6, 20, 12, 0), -1.0) && Near(FixedIntervalValueAt(d, 6, 22, 12, 0), -1.0) && Near(FixedIntervalValueAt(d, 12, 1, 12, 0), -1.0), "fixed schedule: other hours and other days return the outside value");
  // wrapping period 30 Dec .. 2 Jan, all hours: 96 values = index; 31 Dec 12:00 -> 36, 1 Jan 00:00 -> 48, 2 Jan 23:00 -> 95
  AnalysisPeriod wrap;
  wrap.st_month = 12; wrap.st_day = 30; wrap.end_month = 1; wrap.end_day = 2;
  std::vector<double> wv(96);
  for (int i = 0; i < 96; ++i) wv[i] = i;
  const FixedIntervalSchedule w = MakeFixedIntervalSchedule(wv, wrap, TypeLimit(), -5.0);
  d8test::Check(w.ok && Near(FixedIntervalValueAt(w, 12, 30, 0, 0), 0.0) && Near(FixedIntervalValueAt(w, 12, 31, 12, 0), 36.0) && Near(FixedIntervalValueAt(w, 1, 1, 0, 0), 48.0) && Near(FixedIntervalValueAt(w, 1, 2, 23, 0), 95.0), "fixed schedule: a period from 30 Dec to 2 Jan runs through the year end (36, 48, 95)");
  d8test::Check(Near(FixedIntervalValueAt(w, 1, 3, 0, 0), -5.0) && Near(FixedIntervalValueAt(w, 12, 29, 23, 0), -5.0) && Near(FixedIntervalValueAt(w, 7, 1, 0, 0), -5.0), "fixed schedule: the days around the wrapping period are outside it");
  // type limits
  const std::vector<double> onoff(8760, 1.0);
  d8test::Check(MakeFixedIntervalSchedule(onoff, year, OnOff()).ok, "fixed schedule: 1.0 passes the On-Off limit");
  std::vector<double> bad = onoff;
  bad[100] = 0.5;
  const FixedIntervalSchedule badd = MakeFixedIntervalSchedule(bad, year, OnOff());
  d8test::Check(!badd.ok && badd.error.find("100") != std::string::npos && MakeFixedIntervalSchedule(bad, year, Fraction()).ok, "fixed schedule: 0.5 violates a discrete limit (error names entry 100) but passes a continuous 0..1 limit");
  bad[100] = 1.0000001;
  d8test::Check(!MakeFixedIntervalSchedule(bad, year, Fraction()).ok, "fixed schedule: a value just above the upper bound is refused");
  bad[100] = -0.0000001;
  d8test::Check(!MakeFixedIntervalSchedule(bad, year, Fraction()).ok, "fixed schedule: a value just below the lower bound is refused");
  bad[100] = std::nan("");
  d8test::Check(!MakeFixedIntervalSchedule(bad, year, TypeLimit()).ok, "fixed schedule: NaN is refused even without bounds");
  bad[100] = 0.0;
  bad[200] = 1.0;
  d8test::Check(MakeFixedIntervalSchedule(bad, year, Fraction()).ok && ValueWithinLimit(Fraction(), 0.0) && ValueWithinLimit(Fraction(), 1.0), "fixed schedule: the bounds themselves are allowed");
  d8test::Check(!MakeFixedIntervalSchedule(std::vector<double>(8759, 1.0), year, TypeLimit()).ok && !MakeFixedIntervalSchedule(std::vector<double>(8761, 1.0), year, TypeLimit()).ok && !MakeFixedIntervalSchedule(std::vector<double>(8760, 1.0), day, TypeLimit()).ok, "fixed schedule: one value too few, one too many or the wrong period is refused");
  AnalysisPeriod bp = year;
  bp.timestep = 0;
  d8test::Check(!MakeFixedIntervalSchedule(onoff, bp, TypeLimit()).ok && !MakeFixedIntervalSchedule(onoff, bp, TypeLimit()).error.empty(), "fixed schedule: an invalid period is refused with a message");
  TypeLimit upper_only;
  upper_only.has_upper = true;
  upper_only.upper = 10;
  d8test::Check(ValueWithinLimit(upper_only, -1e9) && ValueWithinLimit(upper_only, 10.0) && !ValueWithinLimit(upper_only, 10.5) && !ValueWithinLimit(TypeLimit(), std::nan("")), "fixed schedule: a bound that is not set is not checked");
  const FixedIntervalSchedule empty;
  d8test::Check(std::isnan(FixedIntervalValueAt(empty, 1, 1, 0, 0)), "fixed schedule: a schedule that was refused gives NaN");
}

std::vector<double> Hours(double on, double off, int from, int to) {
  std::vector<double> l(24, off);
  for (int h = from; h <= to; ++h) l[h] = on;
  return l;
}

// D8-GH-HONEYBEE-5397. Office week: Monday..Friday 1 from hour 8 to hour 16, 0 otherwise; Saturday 0.5 from 9 to 12; Sunday 0. Holiday list 0.1 all day, summer design 0.9,
// winter design 0.3; holidays 25 Dec and 1 Jan. 2026: 1 Jan is a Thursday (3). Monday 2 March 10:00 -> 1; 07:00 -> 0; 08:00 -> 1; 16:00 -> 1; 17:00 -> 0. Saturday 14 Feb 10:00 -> 0.5, 13:00 -> 0.
// Sunday 5 July -> 0. Friday 25 December and Thursday 1 January are holidays: 0.1 at 10:00.
D8_EXTRA_TEST(Sq24ScheduleWeeklyHolidaysAndDesignDays) {
  std::vector<std::vector<double>> wk;
  for (int d = 0; d < 5; ++d) wk.push_back(Hours(1.0, 0.0, 8, 16));
  wk.push_back(Hours(0.5, 0.0, 9, 12));
  wk.push_back(std::vector<double>(24, 0.0));
  const WeeklySchedule s = MakeWeeklySchedule(wk, std::vector<double>(24, 0.1), std::vector<double>(24, 0.9), std::vector<double>(24, 0.3), {{12, 25}, {1, 1}}, 3, false, Fraction());
  d8test::Check(s.ok, "weekly schedule: the office week with holidays and design days is accepted");
  d8test::Check(WeekdayOf(s, 1, 1) == 3 && WeekdayOf(s, 3, 2) == 0 && WeekdayOf(s, 2, 14) == 5 && WeekdayOf(s, 12, 25) == 4 && WeekdayOf(s, 7, 4) == 5 && WeekdayOf(s, 7, 5) == 6 && WeekdayOf(s, 12, 31) == 3 && WeekdayOf(s, 2, 29) == -1 && WeekdayOf(s, 13, 1) == -1, "weekly schedule: the weekday of a date follows the weekday of 1 January (2026: 1 Jan Thursday, 2 Mar Monday, 14 Feb Saturday, 25 Dec Friday)");
  d8test::Check(Near(WeeklyValueAt(s, 3, 2, 10), 1.0) && Near(WeeklyValueAt(s, 3, 2, 7), 0.0) && Near(WeeklyValueAt(s, 3, 2, 8), 1.0) && Near(WeeklyValueAt(s, 3, 2, 16), 1.0) && Near(WeeklyValueAt(s, 3, 2, 17), 0.0), "weekly schedule: a Monday is 1 from 08:00 to 16:59 and 0 otherwise");
  d8test::Check(Near(WeeklyValueAt(s, 3, 6, 10), 1.0) && Near(WeeklyValueAt(s, 3, 7, 10), 0.5) && Near(WeeklyValueAt(s, 3, 7, 14), 0.0) && Near(WeeklyValueAt(s, 3, 8, 10), 0.0) && Near(WeeklyValueAt(s, 3, 9, 10), 1.0), "weekly schedule: Friday 6 March works, Saturday 7 March is 0.5 at 10:00 and 0 at 14:00, Sunday 8 March is 0, Monday 9 March works");
  d8test::Check(Near(WeeklyValueAt(s, 2, 14, 10), 0.5) && Near(WeeklyValueAt(s, 2, 14, 9), 0.5) && Near(WeeklyValueAt(s, 2, 14, 12), 0.5) && Near(WeeklyValueAt(s, 2, 14, 13), 0.0) && Near(WeeklyValueAt(s, 2, 14, 8), 0.0) && Near(WeeklyValueAt(s, 7, 5, 10), 0.0), "weekly schedule: Saturday 0.5 from 09:00 to 12:59, Sunday 0");
  d8test::Check(Near(WeeklyValueAt(s, 12, 25, 10), 0.1) && Near(WeeklyValueAt(s, 1, 1, 10), 0.1) && Near(WeeklyValueAt(s, 1, 1, 3), 0.1) && Near(WeeklyValueAt(s, 12, 24, 10), 1.0) && Near(WeeklyValueAt(s, 1, 2, 10), 1.0), "weekly schedule: holidays (Friday 25 Dec, Thursday 1 Jan) use the holiday list; the days next to them do not");
  d8test::Check(Near(WeeklyValueAt(s, 3, 2, 10, DayKind::SummerDesign), 0.9) && Near(WeeklyValueAt(s, 7, 5, 3, DayKind::SummerDesign), 0.9) && Near(WeeklyValueAt(s, 3, 2, 10, DayKind::WinterDesign), 0.3) && Near(WeeklyValueAt(s, 12, 25, 23, DayKind::WinterDesign), 0.3), "weekly schedule: the design-day queries return their own lists on any date");
  d8test::Check(std::isnan(WeeklyValueAt(s, 3, 2, 24)) && std::isnan(WeeklyValueAt(s, 3, 2, -1)) && std::isnan(WeeklyValueAt(s, 2, 30, 10)) && std::isnan(WeeklyValueAt(s, 2, 29, 10)), "weekly schedule: hour 24, hour -1 and nonexistent dates give NaN");
  const WeeklySchedule plain = MakeWeeklySchedule(wk, {}, {}, {}, {}, 3, false, Fraction());
  d8test::Check(plain.ok && Near(WeeklyValueAt(plain, 12, 25, 10), 1.0) && std::isnan(WeeklyValueAt(plain, 3, 2, 10, DayKind::SummerDesign)) && std::isnan(WeeklyValueAt(plain, 3, 2, 10, DayKind::WinterDesign)), "weekly schedule: without holidays 25 Dec is an ordinary Friday; a design day that was not given gives NaN");
  // leap year 2028: 1 Jan Saturday (5): Tuesday 29 Feb (1), 31 Dec Sunday (6)
  const WeeklySchedule lp = MakeWeeklySchedule(wk, {}, {}, {}, {}, 5, true, Fraction());
  d8test::Check(lp.ok && WeekdayOf(lp, 2, 29) == 1 && WeekdayOf(lp, 3, 1) == 2 && WeekdayOf(lp, 12, 31) == 6 && Near(WeeklyValueAt(lp, 2, 29, 10), 1.0) && Near(WeeklyValueAt(lp, 1, 1, 10), 0.5), "weekly schedule: in the leap year 2028 29 Feb is a Tuesday (working), 31 Dec a Sunday, 1 Jan a Saturday (0.5 at 10:00)");
  // refusals
  std::vector<std::vector<double>> six(wk.begin(), wk.begin() + 6);
  d8test::Check(!MakeWeeklySchedule(six, {}, {}, {}, {}, 0, false, Fraction()).ok && !MakeWeeklySchedule(six, {}, {}, {}, {}, 0, false, Fraction()).error.empty(), "weekly schedule: six weekday lists are refused");
  std::vector<std::vector<double>> short_day = wk;
  short_day[2].pop_back();
  std::vector<std::vector<double>> long_day = wk;
  long_day[2].push_back(0.0);
  d8test::Check(!MakeWeeklySchedule(short_day, {}, {}, {}, {}, 0, false, Fraction()).ok && !MakeWeeklySchedule(long_day, {}, {}, {}, {}, 0, false, Fraction()).ok, "weekly schedule: a weekday list of 23 or 25 values is refused");
  std::vector<std::vector<double>> hi = wk;
  hi[6][23] = 1.5;
  d8test::Check(!MakeWeeklySchedule(hi, {}, {}, {}, {}, 0, false, Fraction()).ok && MakeWeeklySchedule(hi, {}, {}, {}, {}, 0, false, TypeLimit()).ok, "weekly schedule: a value above the type limit is refused (the same lists pass without a limit)");
  std::vector<double> bad_hol(24, 0.1);
  bad_hol[5] = -0.1;
  d8test::Check(!MakeWeeklySchedule(wk, bad_hol, {}, {}, {}, 0, false, Fraction()).ok && !MakeWeeklySchedule(wk, std::vector<double>(23, 0.1), {}, {}, {}, 0, false, Fraction()).ok, "weekly schedule: a holiday list with a bad value or 23 values is refused");
  d8test::Check(!MakeWeeklySchedule(wk, {}, std::vector<double>(25, 0.9), {}, {}, 0, false, Fraction()).ok && !MakeWeeklySchedule(wk, {}, {}, std::vector<double>(24, 2.0), {}, 0, false, Fraction()).ok, "weekly schedule: a bad summer or winter design list is refused");
  d8test::Check(!MakeWeeklySchedule(wk, {}, {}, {}, {{12, 25}}, 0, false, Fraction()).ok && !MakeWeeklySchedule(wk, std::vector<double>(24, 0.1), {}, {}, {{2, 29}}, 0, false, Fraction()).ok && MakeWeeklySchedule(wk, std::vector<double>(24, 0.1), {}, {}, {{2, 29}}, 0, true, Fraction()).ok, "weekly schedule: holiday dates need a holiday list and must exist (29 Feb only in a leap year)");
  d8test::Check(!MakeWeeklySchedule(wk, {}, {}, {}, {}, 7, false, Fraction()).ok && !MakeWeeklySchedule(wk, {}, {}, {}, {}, -1, false, Fraction()).ok && MakeWeeklySchedule(wk, {}, {}, {}, {}, 6, false, Fraction()).ok && MakeWeeklySchedule(wk, {}, {}, {}, {}, 0, false, Fraction()).ok, "weekly schedule: the weekday of 1 January must be 0..6");
  const WeeklySchedule refused;
  d8test::Check(std::isnan(WeeklyValueAt(refused, 1, 1, 0)) && WeekdayOf(refused, 1, 1) == 0, "weekly schedule: a schedule that was refused gives NaN");
}

// Constant and seasonal schedules. Constant 0.7 under a 0..1 limit is accepted, 1.5 refused. Seasonal: summer rule 1 June .. 31 Aug (all 1.0), winter rule 1 Sep .. 31 May (all 0.25):
// 31 Aug is summer, 1 Sep winter, 31 May winter, 1 June summer; together they cover the year; with only the summer rule 15 Jan has no schedule (NaN) and the year is not covered.
// A rule from 1 Dec to 28 Feb wraps the year end; where rules overlap the first one applies.
D8_EXTRA_TEST(Sq24ScheduleConstantAndSeasonal) {
  d8test::Check(MakeConstantSchedule(0.7, Fraction()).ok && Near(MakeConstantSchedule(0.7, Fraction()).value, 0.7) && MakeConstantSchedule(1.0, Fraction()).ok && !MakeConstantSchedule(1.5, Fraction()).ok && !MakeConstantSchedule(-0.1, Fraction()).ok && !MakeConstantSchedule(0.5, OnOff()).ok && MakeConstantSchedule(0.0, OnOff()).ok, "constant schedule: validated by the type limit (0.7 passes, 1.5 and -0.1 fail, 0.5 fails a discrete limit)");
  const std::vector<std::vector<double>> sum(7, std::vector<double>(24, 1.0)), win(7, std::vector<double>(24, 0.25));
  SeasonRule summer;
  summer.st_month = 6; summer.st_day = 1; summer.end_month = 8; summer.end_day = 31;
  summer.schedule = MakeWeeklySchedule(sum, {}, {}, {}, {}, 3, false, Fraction());
  SeasonRule winter;
  winter.st_month = 9; winter.st_day = 1; winter.end_month = 5; winter.end_day = 31;
  winter.schedule = MakeWeeklySchedule(win, {}, {}, {}, {}, 3, false, Fraction());
  const std::vector<SeasonRule> both = {summer, winter};
  d8test::Check(Near(SeasonalValueAt(both, 7, 15, 12), 1.0) && Near(SeasonalValueAt(both, 8, 31, 0), 1.0) && Near(SeasonalValueAt(both, 6, 1, 23), 1.0) && Near(SeasonalValueAt(both, 9, 1, 0), 0.25) && Near(SeasonalValueAt(both, 5, 31, 12), 0.25) && Near(SeasonalValueAt(both, 12, 25, 12), 0.25) && Near(SeasonalValueAt(both, 1, 15, 12), 0.25), "seasonal schedule: 1 June to 31 August is summer (1.0), the wrapping 1 Sep to 31 May is winter (0.25), edges included");
  d8test::Check(SeasonalCoversYear(both, false) && !SeasonalCoversYear({summer}, false) && !SeasonalCoversYear({}, false), "seasonal schedule: the two rules cover the year, the summer rule alone does not, no rules do not");
  d8test::Check(std::isnan(SeasonalValueAt({summer}, 1, 15, 12)) && std::isnan(SeasonalValueAt({summer}, 5, 31, 12)) && std::isnan(SeasonalValueAt({summer}, 9, 1, 12)) && std::isnan(SeasonalValueAt({}, 7, 1, 12)), "seasonal schedule: a date outside every rule gives NaN");
  SeasonRule all_year;
  all_year.schedule = MakeWeeklySchedule(std::vector<std::vector<double>>(7, std::vector<double>(24, 0.4)), {}, {}, {}, {}, 3, false, Fraction());
  d8test::Check(Near(SeasonalValueAt({all_year, summer}, 7, 15, 12), 0.4) && Near(SeasonalValueAt({summer, all_year}, 7, 15, 12), 1.0) && Near(SeasonalValueAt({summer, all_year}, 3, 15, 12), 0.4), "seasonal schedule: where rules overlap the first listed one applies");
  SeasonRule refused;
  refused.st_month = 1; refused.st_day = 1; refused.end_month = 12; refused.end_day = 31;
  d8test::Check(std::isnan(SeasonalValueAt({refused}, 7, 15, 12)), "seasonal schedule: a rule whose weekly schedule was refused never applies");
  // the weekly schedule inside a season still follows the weekday: make a working-day / weekend difference
  std::vector<std::vector<double>> wk2(7, std::vector<double>(24, 1.0));
  wk2[5] = std::vector<double>(24, 0.0);
  wk2[6] = std::vector<double>(24, 0.0);
  SeasonRule dd;
  dd.schedule = MakeWeeklySchedule(wk2, {}, {}, {}, {}, 3, false, Fraction());
  d8test::Check(Near(SeasonalValueAt({dd}, 3, 2, 10), 1.0) && Near(SeasonalValueAt({dd}, 3, 7, 10), 0.0) && Near(SeasonalValueAt({dd}, 3, 8, 10), 0.0) && Near(SeasonalValueAt({dd}, 3, 9, 10), 1.0), "seasonal schedule: the weekday pattern of the season's schedule applies (Saturday 7 March and Sunday 8 March are 0)");
}

// D8-GH-HONEYBEE-5344. States per hour 0 1 -1 2 1 -1 0 2 with three states; result series state 0: 10..17, state 1: 20..27, state 2: 30..37. The scheduled result takes
// hour h from the series of its state: 10, 21, (excluded), 33, 24, (excluded), 16, 37; hours 0 1 3 4 6 7; two excluded.
D8_EXTRA_TEST(Sq24ScheduleApertureGroupStates) {
  const StateSchedule s = MakeStateSchedule({0, 1, -1, 2, 1, -1, 0, 2}, 3);
  d8test::Check(s.ok && s.state_count == 3 && s.state.size() == 8, "state schedule: states 0..2 with -1 are accepted");
  std::vector<std::vector<double>> res(3, std::vector<double>(8));
  for (int st = 0; st < 3; ++st)
    for (int h = 0; h < 8; ++h) res[st][h] = 10.0 * (st + 1) + h;
  const StateResults r = ApplyStateSchedule(res, s);
  const double expect[6] = {10, 21, 33, 24, 16, 37};
  const int hours[6] = {0, 1, 3, 4, 6, 7};
  bool same = r.ok && r.values.size() == 6 && r.hours.size() == 6 && r.excluded == 2;
  for (int i = 0; same && i < 6; ++i) same = Near(r.values[i], expect[i]) && r.hours[i] == hours[i];
  d8test::Check(same, "state schedule: each hour takes its state's result, hours with -1 are left out (6 values, 2 excluded)");
  const StateResults none = ApplyStateSchedule(res, MakeStateSchedule({-1, -1, -1, -1, -1, -1, -1, -1}, 3));
  d8test::Check(none.ok && none.values.empty() && none.excluded == 8, "state schedule: all hours excluded gives an empty result with 8 excluded");
  const StateResults one = ApplyStateSchedule(res, MakeStateSchedule({2, 2, 2, 2, 2, 2, 2, 2}, 3));
  d8test::Check(one.ok && one.excluded == 0 && one.values.size() == 8 && Near(one.values[0], 30.0) && Near(one.values[7], 37.0), "state schedule: a constant state 2 returns the state-2 series");
  // refusals
  d8test::Check(!MakeStateSchedule({0, 3}, 3).ok && !MakeStateSchedule({0, -2}, 3).ok && !MakeStateSchedule({}, 3).ok && !MakeStateSchedule({0}, 0).ok && MakeStateSchedule({0, 2, -1}, 3).ok, "state schedule: an index of 3 with three states, -2, no hours or no states are refused");
  d8test::Check(!MakeStateSchedule({0, 3}, 3).error.empty() && MakeStateSchedule({0, 3}, 3).error.find("hour 1") != std::string::npos, "state schedule: the error names the hour");
  std::vector<std::vector<double>> two(res.begin(), res.begin() + 2);
  std::vector<std::vector<double>> shortrun = res;
  shortrun[1].pop_back();
  d8test::Check(!ApplyStateSchedule(two, s).ok && !ApplyStateSchedule(shortrun, s).ok && !ApplyStateSchedule(res, StateSchedule()).ok, "state schedule: a result set with the wrong number of states or a short series is refused");
  // the state-scheduled result feeds a daylight metric: hourly lux 10, 21, 33, 24, 16, 37 -> all below 30 except 33, 37: DA(30 lux) = 2/6
  const DaylightMetrics dm = ComputeDaylightMetrics({r.values}, std::vector<int>(r.values.size(), 1), 30.0, 0.0, 1000.0);
  d8test::Check(dm.ok && Near(dm.da[0], 100.0 * 2.0 / 6.0, 1e-9), "state schedule: the scheduled series feeds a daylight metric (2 of 6 hours reach 30 lux)");
}

// Further clauses. Multi-day windows: 21..23 June, hours 9..11, 2 steps per hour: 3 x 3 x 2 = 18 values, value = index; 22 June 10:30 is day 1, hour 1, step 1: 1 x 6 + 1 x 2 + 1 = 9; 23 June 11:00 is 16;
// 21 June 09:30 is 1. Messages of refusals. The limit and its unit are kept. A discrete limit refuses 3.0000000001. A seasonal list that leaves only 31 March uncovered or only 31 December does
// not cover the year; a rule with a date that does not exist never applies.
D8_EXTRA_TEST(Sq24ScheduleWindowsMessagesAndCoverage) {
  AnalysisPeriod w;
  w.st_month = w.end_month = 6;
  w.st_day = 21;
  w.end_day = 23;
  w.st_hour = 9;
  w.end_hour = 11;
  w.timestep = 2;
  std::vector<double> v(18);
  for (int i = 0; i < 18; ++i) v[i] = i;
  const FixedIntervalSchedule s = MakeFixedIntervalSchedule(v, w, TypeLimit(), -1.0);
  d8test::Check(s.ok && Near(FixedIntervalValueAt(s, 6, 22, 10, 30), 9.0) && Near(FixedIntervalValueAt(s, 6, 23, 11, 0), 16.0) && Near(FixedIntervalValueAt(s, 6, 21, 9, 30), 1.0) && Near(FixedIntervalValueAt(s, 6, 21, 9, 0), 0.0) && Near(FixedIntervalValueAt(s, 6, 23, 11, 59), 17.0) && Near(FixedIntervalValueAt(s, 6, 22, 9, 0), 6.0), "fixed schedule: three days, hours 9..11, 2 steps: 22 June 10:30 is entry 9, 23 June 11:00 entry 16, 23 June 11:59 entry 17, 22 June 09:00 entry 6");
  d8test::Check(Near(FixedIntervalValueAt(s, 6, 22, 12, 0), -1.0) && Near(FixedIntervalValueAt(s, 6, 22, 8, 30), -1.0) && Near(FixedIntervalValueAt(s, 6, 24, 10, 0), -1.0), "fixed schedule: the hours before and after the window and the day after the period are outside");
  const FixedIntervalSchedule bad = MakeFixedIntervalSchedule(std::vector<double>(17, 0.0), w, TypeLimit());
  d8test::Check(!bad.ok && bad.error.find("18") != std::string::npos && bad.error.find("17") != std::string::npos, "fixed schedule: the count refusal names the expected 18 and the given 17 values");
  TypeLimit t;
  t.name = "Power";
  t.has_lower = true;
  t.lower = 0;
  t.unit = "W";
  const FixedIntervalSchedule u = MakeFixedIntervalSchedule(v, w, t);
  d8test::Check(u.ok && u.limit.name == "Power" && u.limit.unit == "W" && u.limit.has_lower && Near(u.outside_value, 0.0) && u.period.timestep == 2 && u.values.size() == 18, "fixed schedule: limit, outside value and period are kept");
  const ConstantSchedule c = MakeConstantSchedule(0.7, Fraction());
  d8test::Check(c.limit.unit == "fraction" && c.limit.name == "Fractional" && c.ok, "constant schedule: the limit is kept");
  TypeLimit discrete;
  discrete.has_lower = discrete.has_upper = true;
  discrete.lower = 0;
  discrete.upper = 10;
  discrete.discrete = true;
  d8test::Check(ValueWithinLimit(discrete, 3.0) && ValueWithinLimit(discrete, 3.0 + 1e-14) && !ValueWithinLimit(discrete, 3.0000000001) && !ValueWithinLimit(discrete, 3.5) && ValueWithinLimit(discrete, 10.0) && !ValueWithinLimit(discrete, 11.0), "type limit: a discrete limit accepts whole numbers (to 1e-12) within its bounds");
  std::vector<std::vector<double>> wk(7, std::vector<double>(24, 0.5));
  const WeeklySchedule ws = MakeWeeklySchedule(wk, {}, {}, {}, {}, 2, false, Fraction());
  d8test::Check(ws.ok && ws.limit.unit == "fraction" && ws.jan1_weekday == 2 && !ws.leap, "weekly schedule: the limit and the weekday of 1 January are kept");
  std::vector<std::vector<double>> hi = wk;
  hi[3][4] = 2.0;
  d8test::Check(MakeWeeklySchedule(wk, std::vector<double>(23, 0.1), {}, {}, {}, 0, false, Fraction()).error.find("24") != std::string::npos && MakeWeeklySchedule(hi, {}, {}, {}, {}, 0, false, Fraction()).error.find("limit") != std::string::npos && MakeWeeklySchedule(wk, {}, {}, {}, {}, 9, false, Fraction()).error.find("1 January") != std::string::npos && MakeWeeklySchedule(wk, {}, {}, {}, {{2, 30}}, 0, false, Fraction()).error.find("holiday") != std::string::npos, "weekly schedule: the refusals say what is wrong (24 values, the type limit, the weekday of 1 January, the holiday)");
  // coverage
  const WeeklySchedule any = MakeWeeklySchedule(wk, {}, {}, {}, {}, 0, false, Fraction());
  SeasonRule first, second;
  first.schedule = second.schedule = any;
  first.st_month = 1; first.st_day = 1; first.end_month = 3; first.end_day = 30;
  second.st_month = 4; second.st_day = 1; second.end_month = 12; second.end_day = 31;
  d8test::Check(!SeasonalCoversYear({first, second}, false), "seasonal schedule: 1 Jan - 30 Mar and 1 Apr - 31 Dec leave 31 March uncovered");
  first.end_month = 3; first.end_day = 31;
  second.end_month = 12; second.end_day = 30;
  d8test::Check(!SeasonalCoversYear({first, second}, false), "seasonal schedule: ending on 30 December leaves 31 December uncovered");
  second.end_day = 31;
  d8test::Check(SeasonalCoversYear({first, second}, false), "seasonal schedule: 1 Jan - 31 Mar and 1 Apr - 31 Dec cover the year");
  SeasonRule weird = first;
  weird.st_month = 2; weird.st_day = 30;
  d8test::Check(!SeasonalCoversYear({weird, second}, false) && std::isnan(SeasonalValueAt({weird}, 2, 10, 5)) && std::isnan(SeasonalValueAt({weird}, 3, 10, 5)), "seasonal schedule: a rule that starts on a date that does not exist never applies");
  SeasonRule weird_end = first;
  weird_end.end_month = 2; weird_end.end_day = 30;
  d8test::Check(std::isnan(SeasonalValueAt({weird_end}, 1, 10, 5)) && !SeasonalCoversYear({weird_end, second}, false), "seasonal schedule: a rule that ends on a date that does not exist never applies");
  d8test::Check(MakeStateSchedule({0, 0, -1}, 1).ok && MakeStateSchedule({0}, 1).ok && !MakeStateSchedule({1}, 1).ok && ApplyStateSchedule({{5.0, 6.0, 7.0}}, MakeStateSchedule({0, 0, -1}, 1)).values.size() == 2, "state schedule: a single state is allowed (index 0), index 1 is not");
}

// Last corners. The first value of a list is checked (index 0 refused); a leap-year period 30 Dec .. 2 Jan runs through the year end with 366 days (Dec 31 12:00 is entry 36, 1 Jan 00:00 entry 48);
// the state schedule's refusal messages name the problem and the allowed range; a refused state result is empty; a refused constant keeps its value for inspection.
D8_EXTRA_TEST(Sq24ScheduleLastCorners) {
  AnalysisPeriod year;
  std::vector<double> v(8760, 1.0);
  v[0] = 5.0;
  const FixedIntervalSchedule first = MakeFixedIntervalSchedule(v, year, Fraction());
  d8test::Check(!first.ok && first.error.find("value 0") != std::string::npos, "fixed schedule: a bad first value is refused and named as value 0");
  v[0] = 1.0;
  v[8759] = -1.0;
  const FixedIntervalSchedule lastv = MakeFixedIntervalSchedule(v, year, Fraction());
  d8test::Check(!lastv.ok && lastv.error.find("value 8759") != std::string::npos, "fixed schedule: a bad last value is refused and named as value 8759");
  AnalysisPeriod wrap;
  wrap.leap = true;
  wrap.st_month = 12; wrap.st_day = 30; wrap.end_month = 1; wrap.end_day = 2;
  std::vector<double> idx(96);
  for (int i = 0; i < 96; ++i) idx[i] = i;
  const FixedIntervalSchedule w = MakeFixedIntervalSchedule(idx, wrap, TypeLimit(), -5.0);
  d8test::Check(w.ok && Near(FixedIntervalValueAt(w, 12, 30, 0, 0), 0.0) && Near(FixedIntervalValueAt(w, 12, 31, 12, 0), 36.0) && Near(FixedIntervalValueAt(w, 1, 1, 0, 0), 48.0) && Near(FixedIntervalValueAt(w, 1, 2, 23, 0), 95.0) && Near(FixedIntervalValueAt(w, 2, 29, 0, 0), -5.0) && Near(FixedIntervalValueAt(w, 12, 29, 23, 0), -5.0), "fixed schedule: in a leap year 30 Dec .. 2 Jan gives 36 for 31 Dec 12:00, 48 for 1 Jan 00:00, 95 for 2 Jan 23:00; 29 Feb and 29 Dec are outside");
  const StateSchedule none = MakeStateSchedule({}, 3);
  const StateSchedule zero_states = MakeStateSchedule({0}, 0);
  const StateSchedule high = MakeStateSchedule({0, 1, 3}, 3);
  d8test::Check(!none.ok && none.error.find("no hours") != std::string::npos && !zero_states.ok && zero_states.error.find("no states") != std::string::npos && !high.ok && high.error.find("hour 2") != std::string::npos && high.error.find("-1 .. 2") != std::string::npos, "state schedule: the messages say no hours or no states, and name hour 2 and the range -1 .. 2");
  d8test::Check(none.state.empty() && high.state.empty() && high.state_count == 0, "state schedule: a refused schedule keeps nothing");
  const std::vector<std::vector<double>> res = {{1, 2}, {3, 4}};
  const StateSchedule good = MakeStateSchedule({0, 1}, 2);
  const StateResults refused = ApplyStateSchedule(res, MakeStateSchedule({0, 1, 0}, 2));
  const StateResults refused2 = ApplyStateSchedule({{1, 2}}, good);
  d8test::Check(!refused.ok && refused.values.empty() && refused.hours.empty() && refused.excluded == 0 && !refused2.ok && refused2.values.empty(), "state schedule: series of the wrong length or a wrong state count give an empty refused result");
  const StateResults fine = ApplyStateSchedule(res, good);
  d8test::Check(fine.ok && fine.values.size() == 2 && Near(fine.values[0], 1.0) && Near(fine.values[1], 4.0) && fine.hours.size() == 2 && fine.hours[1] == 1, "state schedule: states 0 and 1 pick 1 and 4");
  const ConstantSchedule cs = MakeConstantSchedule(1.5, Fraction());
  d8test::Check(!cs.ok && Near(cs.value, 1.5) && cs.limit.name == "Fractional" && MakeConstantSchedule(0.5, Fraction()).ok, "constant schedule: a refused constant reports not ok and keeps its value and limit for inspection");
}
}  // namespace
