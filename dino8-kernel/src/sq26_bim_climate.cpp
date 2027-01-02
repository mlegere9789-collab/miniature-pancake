#include "dino8/kernel/sq26_bim_climate.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <locale>
#include <sstream>

#include "dino8/kernel/sq24_bim_climate.h"

namespace dino8::kernel {

// ---------------------------------------------------------------------------------------------------------------------------
// Adaptive comfort chart
AdaptiveChartData BuildAdaptiveChart(const std::vector<double>& prevailing, const std::vector<double>& operative, int acceptability_percent, double air_speed) {
  AdaptiveChartData d;
  if (prevailing.size() != operative.size()) {
    d.error = "the prevailing and operative lists differ in length";
    return d;
  }
  if (acceptability_percent != 80 && acceptability_percent != 90) {
    d.error = "the acceptability must be 80 or 90 percent";
    return d;
  }
  if (!(air_speed >= 0.0)) {
    d.error = "the air speed must not be negative";
    return d;
  }
  const double x0 = 10.0, x1 = 33.5;
  const double raise = AirSpeedUpperRaise(air_speed);
  auto outline = [&](int percent) {
    const double h = AdaptiveHalfWidth(percent);
    return std::vector<ChartPt>{{x0, AdaptiveNeutral(x0) - h}, {x1, AdaptiveNeutral(x1) - h}, {x1, AdaptiveNeutral(x1) + h + raise}, {x0, AdaptiveNeutral(x0) + h + raise}};
  };
  d.neutral_line = {{x0, AdaptiveNeutral(x0)}, {x1, AdaptiveNeutral(x1)}};
  d.band80 = outline(80);
  d.band90 = outline(90);
  const double half = AdaptiveHalfWidth(acceptability_percent);
  for (size_t i = 0; i < prevailing.size(); ++i) {
    AdaptiveChartPoint p;
    p.prevailing = prevailing[i];
    p.operative = operative[i];
    p.applicable = AdaptiveApplies(p.prevailing);
    if (!p.applicable) {
      ++d.not_applicable;
    } else {
      const double neutral = AdaptiveNeutral(p.prevailing);
      if (p.operative < neutral - half) {
        p.condition = -1;
        ++d.below;
      } else if (p.operative > neutral + half + raise) {
        p.condition = 1;
        ++d.above;
      } else {
        ++d.inside;
      }
    }
    d.points.push_back(p);
  }
  d.ok = true;
  return d;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Daylight control schedule
namespace {
bool SettingsValid(const DaylightControlSettings& s) {
  return s.setpoint_lux > 0.0 && s.min_power_fraction >= 0.0 && s.min_power_fraction <= 1.0 && s.min_light_fraction >= 0.0 && s.min_light_fraction < 1.0;
}
}  // namespace

double DimmedPowerFraction(double lux, const DaylightControlSettings& s) {
  if (!SettingsValid(s)) return -1.0;
  const double e = lux > 0.0 ? lux : 0.0;
  const double need = std::clamp((s.setpoint_lux - e) / s.setpoint_lux, 0.0, 1.0);
  if (need == 0.0 && s.switch_off) return 0.0;
  if (need <= s.min_light_fraction) return s.min_power_fraction;
  return s.min_power_fraction + (1.0 - s.min_power_fraction) * (need - s.min_light_fraction) / (1.0 - s.min_light_fraction);
}

LightingSchedule DaylightControlSchedule(const std::vector<std::vector<double>>& lux_by_sensor, const std::vector<double>& weights, const std::vector<int>& occupied, const DaylightControlSettings& s) {
  LightingSchedule r;
  if (lux_by_sensor.empty()) {
    r.error = "no sensors";
    return r;
  }
  const size_t n = lux_by_sensor[0].size();
  if (n == 0) {
    r.error = "empty illuminance series";
    return r;
  }
  for (const auto& series : lux_by_sensor) {
    if (series.size() != n) {
      r.error = "the sensor series differ in length";
      return r;
    }
  }
  if (!SettingsValid(s)) {
    r.error = "the settings are out of range";
    return r;
  }
  double wsum = static_cast<double>(lux_by_sensor.size());
  if (!weights.empty()) {
    if (weights.size() != lux_by_sensor.size()) {
      r.error = "one weight per sensor is needed";
      return r;
    }
    wsum = 0.0;
    for (double w : weights) {
      if (w < 0.0) {
        r.error = "a weight is negative";
        return r;
      }
      wsum += w;
    }
    if (!(wsum > 0.0)) {
      r.error = "the weights sum to zero";
      return r;
    }
  }
  if (!occupied.empty() && occupied.size() != n) {
    r.error = "the occupied list must have one flag per hour";
    return r;
  }
  r.fraction.assign(n, 0.0);
  for (size_t h = 0; h < n; ++h) {
    if (!occupied.empty() && occupied[h] == 0) continue;
    double acc = 0.0;
    for (size_t k = 0; k < lux_by_sensor.size(); ++k) {
      const double w = weights.empty() ? 1.0 : weights[k];
      acc += w * DimmedPowerFraction(lux_by_sensor[k][h], s);
    }
    r.fraction[h] = acc / wsum;
  }
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Weather files
namespace {
std::vector<std::string> SplitCommas(const std::string& line) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : line) {
    if (c == ',') {
      out.push_back(cur);
      cur.clear();
    } else if (c != '\r') {
      cur += c;
    }
  }
  out.push_back(cur);
  return out;
}
std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
bool ParseNumber(const std::string& field, double& v) {
  const std::string t = Trim(field);
  if (t.empty()) return false;
  std::istringstream in(t);
  in.imbue(std::locale::classic());
  in >> v;
  if (in.fail()) return false;
  in >> std::ws;
  return in.eof();
}
std::vector<std::string> Lines(const std::string& text) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}
WindSeries Fail(const std::string& msg, size_t line_no) {
  WindSeries r;
  r.error = "line " + std::to_string(line_no) + ": " + msg;
  return r;
}
bool DateOk(double year, double month, double day) {
  return year == std::floor(year) && month >= 1 && month <= 12 && month == std::floor(month) && day >= 1 && day <= 31 && day == std::floor(day);
}
}  // namespace

WindSeries ReadEpwWind(const std::string& text) {
  const std::vector<std::string> lines = Lines(text);
  if (lines.empty() || Trim(SplitCommas(lines[0])[0]) != "LOCATION") return Fail("the file does not start with a LOCATION line", 1);
  if (lines.size() < 8) return Fail("fewer than 8 header lines", lines.size());
  WindSeries r;
  const std::vector<std::string> loc = SplitCommas(lines[0]);
  if (loc.size() < 10) return Fail("the LOCATION line has fewer than 10 fields", 1);
  r.location.city = Trim(loc[1]);
  r.location.state = Trim(loc[2]);
  r.location.country = Trim(loc[3]);
  r.location.source = Trim(loc[4]);
  r.location.wmo = Trim(loc[5]);
  if (!ParseNumber(loc[6], r.location.latitude) || !ParseNumber(loc[7], r.location.longitude) || !ParseNumber(loc[8], r.location.time_zone) || !ParseNumber(loc[9], r.location.elevation)) return Fail("a number of the LOCATION line is not numeric", 1);
  for (size_t i = 8; i < lines.size(); ++i) {
    if (Trim(lines[i]).empty()) continue;
    const std::vector<std::string> f = SplitCommas(lines[i]);
    const size_t no = i + 1;
    if (f.size() < 22) return Fail("fewer than 22 fields", no);
    double year{}, month{}, day{}, hour{}, dir{}, spd{};
    if (!ParseNumber(f[0], year) || !ParseNumber(f[1], month) || !ParseNumber(f[2], day) || !ParseNumber(f[3], hour)) return Fail("the date or hour is not numeric", no);
    if (!DateOk(year, month, day)) return Fail("the date is out of range", no);
    if (hour < 1 || hour > 24 || hour != std::floor(hour)) return Fail("the hour must be 1 to 24", no);
    if (!ParseNumber(f[20], dir) || !ParseNumber(f[21], spd)) return Fail("the wind direction or speed is not numeric", no);
    if (dir == 999.0 || spd == 999.0) {
      ++r.missing;
      continue;
    }
    if (spd < 0.0 || spd > 99.0) return Fail("the wind speed is out of range", no);
    if (dir < 0.0 || dir > 360.0) return Fail("the wind direction is out of range", no);
    HourlyWind h;
    h.year = static_cast<int>(year);
    h.month = static_cast<int>(month);
    h.day = static_cast<int>(day);
    h.hour = static_cast<int>(hour) - 1;
    h.speed = spd;
    h.direction = dir == 360.0 ? 0.0 : dir;
    r.hours.push_back(h);
  }
  if (r.hours.empty() && r.missing == 0) return Fail("no data line", lines.size());
  r.ok = true;
  return r;
}

WindSeries ReadWindCsv(const std::string& text) {
  const std::vector<std::string> lines = Lines(text);
  if (lines.empty()) return Fail("empty file", 1);
  const std::vector<std::string> head = SplitCommas(lines[0]);
  auto col = [&](const char* name) {
    for (size_t i = 0; i < head.size(); ++i) {
      if (Lower(Trim(head[i])) == name) return static_cast<int>(i);
    }
    return -1;
  };
  const int cy = col("year"), cm = col("month"), cd = col("day"), ch = col("hour");
  const int cs = col("speed"), cdir = col("direction"), cu = col("u"), cv = col("v");
  if (cy < 0 || cm < 0 || cd < 0 || ch < 0) return Fail("the header lacks year, month, day or hour", 1);
  const bool polar = cs >= 0 && cdir >= 0;
  const bool components = cu >= 0 && cv >= 0;
  if (!polar && !components) return Fail("the header needs speed and direction, or u and v", 1);
  size_t width = 0;
  for (int c : {cy, cm, cd, ch, polar ? cs : cu, polar ? cdir : cv}) width = std::max(width, static_cast<size_t>(c) + 1);
  WindSeries r;
  for (size_t i = 1; i < lines.size(); ++i) {
    if (Trim(lines[i]).empty()) continue;
    const std::vector<std::string> f = SplitCommas(lines[i]);
    const size_t no = i + 1;
    if (f.size() < width) return Fail("too few fields", no);
    double year{}, month{}, day{}, hour{}, a{}, b{};
    if (!ParseNumber(f[cy], year) || !ParseNumber(f[cm], month) || !ParseNumber(f[cd], day) || !ParseNumber(f[ch], hour)) return Fail("the date or hour is not numeric", no);
    if (!DateOk(year, month, day)) return Fail("the date is out of range", no);
    if (hour < 0 || hour > 23 || hour != std::floor(hour)) return Fail("the hour must be 0 to 23", no);
    const std::string& fa = f[polar ? cs : cu];
    const std::string& fb = f[polar ? cdir : cv];
    const std::string ta = Lower(Trim(fa)), tb = Lower(Trim(fb));
    if (ta.empty() || tb.empty() || ta == "nan" || tb == "nan") {
      ++r.missing;
      continue;
    }
    if (!ParseNumber(fa, a) || !ParseNumber(fb, b)) return Fail("the wind value is not numeric", no);
    HourlyWind h;
    h.year = static_cast<int>(year);
    h.month = static_cast<int>(month);
    h.day = static_cast<int>(day);
    h.hour = static_cast<int>(hour);
    if (polar) {
      if (a < 0.0) return Fail("the wind speed is negative", no);
      h.speed = a;
      h.direction = std::fmod(std::fmod(b, 360.0) + 360.0, 360.0);
    } else {
      h.speed = std::sqrt(a * a + b * b);
      if (h.speed > 0.0) {
        const double deg = std::atan2(-a, -b) * 180.0 / 3.14159265358979323846;
        h.direction = deg < 0.0 ? deg + 360.0 : deg;
      }
    }
    r.hours.push_back(h);
  }
  r.ok = true;
  return r;
}

std::vector<WindSample> ToWindSamples(const std::vector<HourlyWind>& hours) {
  std::vector<WindSample> out;
  out.reserve(hours.size());
  for (const HourlyWind& h : hours) {
    WindSample s;
    s.speed = h.speed;
    s.direction = h.direction;
    s.month = h.month;
    out.push_back(s);
  }
  return out;
}

}  // namespace dino8::kernel
