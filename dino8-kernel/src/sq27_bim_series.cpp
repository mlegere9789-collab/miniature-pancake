#include "dino8/kernel/sq27_bim_series.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace dino8::kernel::sq27 {

namespace {

int MonthDays(int month, bool leap) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return (month == 2 && leap) ? 29 : kDays[month - 1];
}

double Fold(const std::vector<double>& s, size_t first, size_t count, AggOp op) {
  double acc = s[first];
  for (size_t i = 1; i < count; ++i) {
    const double v = s[first + i];
    switch (op) {
      case AggOp::Average:
      case AggOp::Total: acc += v; break;
      case AggOp::Max: acc = std::max(acc, v); break;
      case AggOp::Min: acc = std::min(acc, v); break;
    }
  }
  if (op == AggOp::Average) acc /= static_cast<double>(count);
  return acc;
}

Aggregated Failed(const std::string& why) {
  Aggregated r;
  r.error = why;
  return r;
}

}  // namespace

Aggregated AggregateGroups(const std::vector<double>& series, const std::vector<int>& group_sizes, AggOp op) {
  if (group_sizes.empty()) return Failed("no groups");
  size_t total = 0;
  for (int g : group_sizes) {
    if (g < 1) return Failed("a group needs at least one entry");
    total += static_cast<size_t>(g);
  }
  if (total != series.size()) return Failed("group sizes do not add up to the series length");
  Aggregated r;
  size_t at = 0;
  for (int g : group_sizes) {
    r.values.push_back(Fold(series, at, static_cast<size_t>(g), op));
    r.counts.push_back(g);
    at += static_cast<size_t>(g);
  }
  r.ok = true;
  return r;
}

Aggregated AggregateDaily(const std::vector<double>& series, int timestep, bool leap, AggOp op) {
  if (timestep < 1 || timestep > 60) return Failed("timestep outside 1..60");
  const size_t days = leap ? 366 : 365;
  const size_t per_day = 24u * static_cast<size_t>(timestep);
  if (series.size() != days * per_day) return Failed("series length is not a whole year");
  return AggregateGroups(series, std::vector<int>(days, static_cast<int>(per_day)), op);
}

Aggregated AggregateMonthly(const std::vector<double>& series, int timestep, bool leap, AggOp op) {
  if (timestep < 1 || timestep > 60) return Failed("timestep outside 1..60");
  const size_t days = leap ? 366 : 365;
  if (series.size() != days * 24u * static_cast<size_t>(timestep)) return Failed("series length is not a whole year");
  std::vector<int> sizes;
  for (int m = 1; m <= 12; ++m) sizes.push_back(MonthDays(m, leap) * 24 * timestep);
  return AggregateGroups(series, sizes, op);
}

std::vector<double> Upsample(const std::vector<double>& series, int factor, UpsampleMode mode) {
  std::vector<double> out;
  if (factor < 1 || series.empty()) return out;
  out.reserve(series.size() * static_cast<size_t>(factor));
  for (size_t i = 0; i < series.size(); ++i) {
    const double next = i + 1 < series.size() ? series[i + 1] : series[i];
    for (int k = 0; k < factor; ++k) {
      if (mode == UpsampleMode::Hold) out.push_back(series[i]);
      else out.push_back(series[i] + (next - series[i]) * static_cast<double>(k) / static_cast<double>(factor));
    }
  }
  return out;
}

std::vector<double> RateOfChange(const std::vector<double>& series, int timestep, bool periodic) {
  std::vector<double> out;
  if (series.size() < 2 || timestep < 1) return out;
  for (size_t i = 0; i + 1 < series.size(); ++i) out.push_back((series[i + 1] - series[i]) * timestep);
  if (periodic) out.push_back((series.front() - series.back()) * timestep);
  return out;
}

HourCountResult CountHoursAgainst(const std::vector<double>& temperature, double limit, int timestep) {
  HourCountResult r;
  if (timestep < 1) return r;
  for (double t : temperature) {
    if (t > limit) ++r.count.above;
    else if (t < limit) ++r.count.below;
    else ++r.count.equal;
  }
  r.count.hours_above = static_cast<double>(r.count.above) / timestep;
  r.count.hours_below = static_cast<double>(r.count.below) / timestep;
  r.ok = true;
  return r;
}

double OperativeTemperature(double air, double mean_radiant, double hc, double hr) {
  if (!(hc > 0) || !(hr > 0)) return std::numeric_limits<double>::quiet_NaN();
  return (hc * air + hr * mean_radiant) / (hc + hr);
}

std::vector<double> OperativeSeries(const std::vector<double>& air, const std::vector<double>& mean_radiant, double hc, double hr) {
  std::vector<double> out;
  if (air.empty() || air.size() != mean_radiant.size() || !(hc > 0) || !(hr > 0)) return out;
  for (size_t i = 0; i < air.size(); ++i) out.push_back(OperativeTemperature(air[i], mean_radiant[i], hc, hr));
  return out;
}

double MeanRadiantFromSurfaces(const std::vector<double>& area, const std::vector<double>& surface_temperature) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (area.empty() || area.size() != surface_temperature.size()) return nan;
  double sum_a = 0, sum_at = 0;
  for (size_t i = 0; i < area.size(); ++i) {
    if (area[i] < 0) return nan;
    sum_a += area[i];
    sum_at += area[i] * surface_temperature[i];
  }
  if (!(sum_a > 0)) return nan;
  return sum_at / sum_a;
}

ZoneResult SimulateZone(const ZoneModel& zone, const std::vector<double>& outdoor, const std::vector<double>& gains) {
  ZoneResult r;
  if (!(zone.capacity > 0) || !(zone.conductance > 0)) {
    r.error = "capacity and conductance must be positive";
    return r;
  }
  if (outdoor.empty() || outdoor.size() != gains.size()) {
    r.error = "outdoor and gains need the same, non-zero length";
    return r;
  }
  const double decay = std::exp(-zone.conductance * 3600.0 / zone.capacity);
  double t = zone.initial;
  for (size_t h = 0; h < outdoor.size(); ++h) {
    const double target = outdoor[h] + gains[h] / zone.conductance;
    t = target + (t - target) * decay;
    r.temperature.push_back(t);
  }
  r.ok = true;
  return r;
}

int WindSector(double bearing_degrees) {
  double d = std::fmod(bearing_degrees, 360.0);
  if (d < 0) d += 360.0;
  return static_cast<int>(std::floor((d + 22.5) / 45.0)) % 8;
}

double WindSpeedRatio(double probe_speed, double reference_speed) {
  if (!(reference_speed > 0)) return std::numeric_limits<double>::quiet_NaN();
  return probe_speed / reference_speed;
}

ProbeWind ProbeWindSeries(const std::vector<double>& ratio_by_sector, const std::vector<WindHour>& hours) {
  ProbeWind r;
  if (ratio_by_sector.size() != 8) {
    r.error = "eight sector ratios are needed";
    return r;
  }
  for (double q : ratio_by_sector)
    if (q < 0) {
      r.error = "a speed ratio is negative";
      return r;
    }
  if (hours.empty()) {
    r.error = "no hours";
    return r;
  }
  double sum_weather = 0, sum_probe = 0;
  for (const WindHour& h : hours) {
    if (h.speed < 0) {
      r.error = "a wind speed is negative";
      return r;
    }
    const double v = ratio_by_sector[static_cast<size_t>(WindSector(h.direction))] * h.speed;
    r.speed.push_back(v);
    sum_weather += h.speed;
    sum_probe += v;
  }
  if (!(sum_weather > 0)) {
    r.error = "the total weather speed is zero";
    r.speed.clear();
    return r;
  }
  r.amplification = sum_probe / sum_weather;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq27
