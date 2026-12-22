#include "dino8/kernel/sq24_bim_schedule.h"

#include <cmath>
#include <limits>

namespace dino8::kernel {

bool ValueWithinLimit(const TypeLimit& limit, double value) {
  if (std::isnan(value)) return false;
  if (limit.has_lower && value < limit.lower) return false;
  if (limit.has_upper && value > limit.upper) return false;
  if (limit.discrete && std::fabs(value - std::round(value)) > 1e-12) return false;
  return true;
}

FixedIntervalSchedule MakeFixedIntervalSchedule(const std::vector<double>& values, const AnalysisPeriod& period, const TypeLimit& limit, double outside_value) {
  FixedIntervalSchedule s;
  std::string err;
  if (!ValidatePeriod(period, &err)) {
    s.error = "invalid period: " + err;
    return s;
  }
  const size_t expect = static_cast<size_t>(PeriodCount(period));
  if (values.size() != expect) {
    s.error = "expected " + std::to_string(expect) + " values for the period, got " + std::to_string(values.size());
    return s;
  }
  for (size_t i = 0; i < values.size(); ++i) {
    if (!ValueWithinLimit(limit, values[i])) {
      s.error = "value " + std::to_string(i) + " violates the type limit";
      return s;
    }
  }
  s.period = period;
  s.values = values;
  s.limit = limit;
  s.outside_value = outside_value;
  s.ok = true;
  return s;
}

double FixedIntervalValueAt(const FixedIntervalSchedule& s, int month, int day, int hour, int minute) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!s.ok) return nan;
  double hoy = 0;
  if (!DateTimeToHour({month, day, hour, minute}, s.period.leap, hoy)) return nan;
  const int doy = DayOfYear(month, day, s.period.leap);
  const int year_days = s.period.leap ? 366 : 365;
  const int ds = DayOfYear(s.period.st_month, s.period.st_day, s.period.leap);
  const int de = DayOfYear(s.period.end_month, s.period.end_day, s.period.leap);
  // position of the day inside the period (wrapping periods count from the start date through the year end)
  int day_pos = -1;
  if (ds <= de) {
    if (doy >= ds && doy <= de) day_pos = doy - ds;
  } else if (doy >= ds) {
    day_pos = doy - ds;
  } else if (doy <= de) {
    day_pos = (year_days - ds + 1) + (doy - 1);
  }
  if (day_pos < 0) return s.outside_value;
  if (hour < s.period.st_hour || hour > s.period.end_hour) return s.outside_value;
  const int step = minute * s.period.timestep / 60;
  const size_t index = (static_cast<size_t>(day_pos) * (s.period.end_hour - s.period.st_hour + 1) + (hour - s.period.st_hour)) * s.period.timestep + step;
  return s.values[index];
}

WeeklySchedule MakeWeeklySchedule(const std::vector<std::vector<double>>& weekday, const std::vector<double>& holiday, const std::vector<double>& summer_design,
                                  const std::vector<double>& winter_design, const std::vector<std::pair<int, int>>& holiday_dates, int jan1_weekday,
                                  bool leap, const TypeLimit& limit) {
  WeeklySchedule s;
  auto check_list = [&](const std::vector<double>& l, const char* what) {
    if (l.size() != 24) {
      s.error = std::string(what) + " needs exactly 24 values";
      return false;
    }
    for (double v : l) {
      if (!ValueWithinLimit(limit, v)) {
        s.error = std::string(what) + " has a value outside the type limit";
        return false;
      }
    }
    return true;
  };
  if (jan1_weekday < 0 || jan1_weekday > 6) {
    s.error = "the weekday of 1 January must be 0..6";
    return s;
  }
  if (weekday.size() != 7) {
    s.error = "seven weekday lists are needed";
    return s;
  }
  for (const std::vector<double>& d : weekday) {
    if (!check_list(d, "a weekday list")) return s;
  }
  if (!holiday.empty() && !check_list(holiday, "the holiday list")) return s;
  if (!summer_design.empty() && !check_list(summer_design, "the summer design list")) return s;
  if (!winter_design.empty() && !check_list(winter_design, "the winter design list")) return s;
  for (const std::pair<int, int>& h : holiday_dates) {
    if (DayOfYear(h.first, h.second, leap) == 0) {
      s.error = "a holiday date does not exist";
      return s;
    }
  }
  if (!holiday_dates.empty() && holiday.empty()) {
    s.error = "holiday dates need a holiday list";
    return s;
  }
  s.weekday = weekday;
  s.holiday = holiday;
  s.summer_design = summer_design;
  s.winter_design = winter_design;
  s.holiday_dates = holiday_dates;
  s.jan1_weekday = jan1_weekday;
  s.leap = leap;
  s.limit = limit;
  s.ok = true;
  return s;
}

int WeekdayOf(const WeeklySchedule& s, int month, int day) {
  const int doy = DayOfYear(month, day, s.leap);
  if (doy == 0) return -1;
  return (s.jan1_weekday + doy - 1) % 7;
}

double WeeklyValueAt(const WeeklySchedule& s, int month, int day, int hour, DayKind kind) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!s.ok || hour < 0 || hour > 23) return nan;
  const int wd = WeekdayOf(s, month, day);
  if (wd < 0) return nan;
  if (kind == DayKind::SummerDesign) return s.summer_design.empty() ? nan : s.summer_design[static_cast<size_t>(hour)];
  if (kind == DayKind::WinterDesign) return s.winter_design.empty() ? nan : s.winter_design[static_cast<size_t>(hour)];
  for (const std::pair<int, int>& h : s.holiday_dates) {
    if (h.first == month && h.second == day) return s.holiday[static_cast<size_t>(hour)];
  }
  return s.weekday[static_cast<size_t>(wd)][static_cast<size_t>(hour)];
}

ConstantSchedule MakeConstantSchedule(double value, const TypeLimit& limit) {
  ConstantSchedule c;
  if (!ValueWithinLimit(limit, value)) return c;
  c.value = value;
  c.limit = limit;
  c.ok = true;
  return c;
}

namespace {
bool RuleContains(const SeasonRule& r, int month, int day, bool leap) {
  const int doy = DayOfYear(month, day, leap);
  const int a = DayOfYear(r.st_month, r.st_day, leap);
  const int b = DayOfYear(r.end_month, r.end_day, leap);
  if (doy == 0 || a == 0 || b == 0) return false;
  if (a <= b) return doy >= a && doy <= b;
  return doy >= a || doy <= b;
}
}  // namespace

bool SeasonalCoversYear(const std::vector<SeasonRule>& rules, bool leap) {
  for (int m = 1; m <= 12; ++m) {
    for (int d = 1; d <= DaysInMonth(m, leap); ++d) {
      bool covered = false;
      for (const SeasonRule& r : rules) {
        if (RuleContains(r, m, d, leap)) {
          covered = true;
          break;
        }
      }
      if (!covered) return false;
    }
  }
  return true;
}

double SeasonalValueAt(const std::vector<SeasonRule>& rules, int month, int day, int hour) {
  for (const SeasonRule& r : rules) {
    if (r.schedule.ok && RuleContains(r, month, day, r.schedule.leap)) return WeeklyValueAt(r.schedule, month, day, hour);
  }
  return std::numeric_limits<double>::quiet_NaN();
}

StateSchedule MakeStateSchedule(const std::vector<int>& state_per_hour, int state_count) {
  StateSchedule s;
  if (state_per_hour.empty() || state_count < 1) {
    s.error = "no hours or no states";
    return s;
  }
  for (size_t i = 0; i < state_per_hour.size(); ++i) {
    if (state_per_hour[i] < -1 || state_per_hour[i] >= state_count) {
      s.error = "hour " + std::to_string(i) + " has a state outside -1 .. " + std::to_string(state_count - 1);
      return s;
    }
  }
  s.state = state_per_hour;
  s.state_count = state_count;
  s.ok = true;
  return s;
}

StateResults ApplyStateSchedule(const std::vector<std::vector<double>>& results, const StateSchedule& s) {
  StateResults r;
  if (!s.ok || static_cast<int>(results.size()) != s.state_count) return r;
  for (const std::vector<double>& series : results) {
    if (series.size() != s.state.size()) return r;
  }
  for (size_t h = 0; h < s.state.size(); ++h) {
    if (s.state[h] < 0) {
      ++r.excluded;
      continue;
    }
    r.values.push_back(results[static_cast<size_t>(s.state[h])][h]);
    r.hours.push_back(static_cast<int>(h));
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel
