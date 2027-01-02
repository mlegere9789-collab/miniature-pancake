#pragma once

#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq24_bim_climate.h"

namespace dino8::kernel {

// Schedules for building simulation: a type limit that validates and gives units, schedules from a fixed-interval list, from
// 24-hour day lists per weekday (with holidays and design days), constant and seasonal schedules, and the state schedule of a
// dynamic aperture group.

// Validation of the values of a schedule. A bound that is not set is not checked; bounds are inclusive; a discrete limit accepts
// whole numbers only.
struct TypeLimit {
  std::string name;
  bool has_lower = false, has_upper = false;
  double lower = 0, upper = 0;
  bool discrete = false;
  std::string unit;
};
bool ValueWithinLimit(const TypeLimit& limit, double value);  // false for NaN

// A list of values at a fixed timestep over an analysis period: one value per entry of the period (PeriodCount), in chronological order.
struct FixedIntervalSchedule {
  bool ok = false;
  std::string error;
  AnalysisPeriod period;
  std::vector<double> values;
  TypeLimit limit;
  double outside_value = 0;   // returned for times outside the period
};
// Refused: an invalid period, a value count different from the period's entry count, a value outside the limit (the error names its index).
FixedIntervalSchedule MakeFixedIntervalSchedule(const std::vector<double>& values, const AnalysisPeriod& period, const TypeLimit& limit, double outside_value = 0);
// The entry whose timestep contains the time (entry k of an hour covers minutes k * 60/timestep up to the next entry); outside_value when
// the date or the hour is not part of the period, NaN for a time that does not exist.
double FixedIntervalValueAt(const FixedIntervalSchedule& s, int month, int day, int hour, int minute);

// 24-hour lists for the weekdays, with optional holiday and design-day lists.
struct WeeklySchedule {
  bool ok = false;
  std::string error;
  std::vector<std::vector<double>> weekday;   // 7 lists of 24 values, Monday first
  std::vector<double> holiday;                // empty when none
  std::vector<double> summer_design, winter_design;  // empty when none
  std::vector<std::pair<int, int>> holiday_dates;    // (month, day)
  int jan1_weekday = 0;                       // 0 = Monday ... 6 = Sunday
  bool leap = false;
  TypeLimit limit;
};
// Refused: not 7 weekday lists of exactly 24 values, a holiday / design list not of 24 values, a value outside the limit, a holiday date that does
// not exist, holiday dates without a holiday list, a weekday outside 0..6.
WeeklySchedule MakeWeeklySchedule(const std::vector<std::vector<double>>& weekday, const std::vector<double>& holiday, const std::vector<double>& summer_design,
                                  const std::vector<double>& winter_design, const std::vector<std::pair<int, int>>& holiday_dates, int jan1_weekday,
                                  bool leap, const TypeLimit& limit);
enum class DayKind { Normal, SummerDesign, WinterDesign };
// Normal: the holiday list on a holiday date, else the list of the date's weekday; hour 0..23. Design kinds return their own list for any
// date. NaN for a nonexistent date, an hour outside 0..23, or a design day that was not given.
double WeeklyValueAt(const WeeklySchedule& s, int month, int day, int hour, DayKind kind = DayKind::Normal);
int WeekdayOf(const WeeklySchedule& s, int month, int day);  // 0 = Monday .. 6 = Sunday, -1 for a nonexistent date

// Constant value, validated by the limit.
struct ConstantSchedule {
  bool ok = false;   // the value is within the type limit
  double value = 0;
  TypeLimit limit;
};
ConstantSchedule MakeConstantSchedule(double value, const TypeLimit& limit);

// Seasonal: the weekly schedule that applies between two dates (inclusive; the range wraps the year end when its start is later than its
// end). The first rule that contains the date applies.
struct SeasonRule {
  int st_month = 1, st_day = 1, end_month = 12, end_day = 31;
  WeeklySchedule schedule;
};
bool SeasonalCoversYear(const std::vector<SeasonRule>& rules, bool leap);
double SeasonalValueAt(const std::vector<SeasonRule>& rules, int month, int day, int hour);  // NaN when no rule applies

// Dynamic aperture group: one state index per hour; -1 leaves the group out of that hour.
struct StateSchedule {
  bool ok = false;
  std::string error;
  std::vector<int> state;
  int state_count = 0;
};
// Refused: no states, an index below -1 or beyond state_count - 1.
StateSchedule MakeStateSchedule(const std::vector<int>& state_per_hour, int state_count);
struct StateResults {
  bool ok = false;
  std::vector<double> values;     // result of the scheduled state for every included hour
  std::vector<int> hours;         // the hour indices of those values
  int excluded = 0;               // hours with state -1
};
// results[state][hour]: the per-hour result of every state. Refused: a state count different from the schedule's, series that are not as long as the schedule.
StateResults ApplyStateSchedule(const std::vector<std::vector<double>>& results, const StateSchedule& s);

}  // namespace dino8::kernel
