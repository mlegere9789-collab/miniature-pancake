#include "dino8/kernel/sq24_bim_climate.h"

#include <cmath>
#include <limits>

namespace dino8::kernel {

// ---------------------------------------------------------------------------------------------------------------------------
// Calendar and analysis periods
int DaysInMonth(int month, bool leap) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  if (month == 2 && leap) return 29;
  return kDays[month - 1];
}

int DayOfYear(int month, int day, bool leap) {
  if (month < 1 || month > 12) return 0;
  if (day < 1 || day > DaysInMonth(month, leap)) return 0;
  int n = day;
  for (int m = 1; m < month; ++m) n += DaysInMonth(m, leap);
  return n;
}

bool DateTimeToHour(const CalDateTime& dt, bool leap, double& hoy) {
  const int doy = DayOfYear(dt.month, dt.day, leap);
  if (doy == 0) return false;
  if (dt.hour < 0 || dt.hour > 23) return false;
  if (dt.minute < 0 || dt.minute > 59) return false;
  hoy = (doy - 1) * 24.0 + dt.hour + dt.minute / 60.0;
  return true;
}

bool HourToDateTime(double hoy, bool leap, CalDateTime& out) {
  if (!(hoy >= 0.0)) return false;
  const long long total_min = std::llround(hoy * 60.0);
  const long long year_min = (leap ? 366LL : 365LL) * 24 * 60;
  if (total_min >= year_min) return false;
  long long day_index = total_min / (24 * 60);
  const long long in_day = total_min % (24 * 60);
  int month = 1;
  while (day_index >= DaysInMonth(month, leap)) {
    day_index -= DaysInMonth(month, leap);
    ++month;
  }
  out.month = month;
  out.day = static_cast<int>(day_index) + 1;
  out.hour = static_cast<int>(in_day / 60);
  out.minute = static_cast<int>(in_day % 60);
  return true;
}

bool ValidatePeriod(const AnalysisPeriod& p, std::string* error) {
  auto fail = [&](const char* msg) {
    if (error) *error = msg;
    return false;
  };
  if (DayOfYear(p.st_month, p.st_day, p.leap) == 0) return fail("the start date does not exist");
  if (DayOfYear(p.end_month, p.end_day, p.leap) == 0) return fail("the end date does not exist");
  if (p.st_hour < 0 || p.st_hour > 23 || p.end_hour < 0 || p.end_hour > 23) return fail("hours must be 0..23");
  if (p.st_hour > p.end_hour) return fail("the start hour is after the end hour");
  if (p.timestep < 1 || p.timestep > 60) return fail("the timestep must be 1..60 per hour");
  return true;
}

namespace {
int PeriodDays(const AnalysisPeriod& p) {
  const int year_days = p.leap ? 366 : 365;
  const int ds = DayOfYear(p.st_month, p.st_day, p.leap);
  const int de = DayOfYear(p.end_month, p.end_day, p.leap);
  if (ds <= de) return de - ds + 1;
  return (year_days - ds + 1) + de;
}
}  // namespace

int PeriodCount(const AnalysisPeriod& p) {
  if (!ValidatePeriod(p)) return 0;
  return PeriodDays(p) * (p.end_hour - p.st_hour + 1) * p.timestep;
}

std::vector<double> PeriodHours(const AnalysisPeriod& p) {
  std::vector<double> out;
  if (!ValidatePeriod(p)) return out;
  const int year_days = p.leap ? 366 : 365;
  const int ds = DayOfYear(p.st_month, p.st_day, p.leap);
  const int n = PeriodDays(p);
  out.reserve(static_cast<size_t>(PeriodCount(p)));
  for (int i = 0; i < n; ++i) {
    const int day = (ds - 1 + i) % year_days + 1;
    for (int h = p.st_hour; h <= p.end_hour; ++h) {
      for (int k = 0; k < p.timestep; ++k) out.push_back((day - 1) * 24.0 + h + static_cast<double>(k) / p.timestep);
    }
  }
  return out;
}

std::vector<double> SliceToPeriod(const std::vector<double>& year_values, const AnalysisPeriod& p) {
  std::vector<double> out;
  if (!ValidatePeriod(p)) return out;
  const size_t expect = static_cast<size_t>(p.leap ? 366 : 365) * 24 * p.timestep;
  if (year_values.size() != expect) return out;
  for (double hoy : PeriodHours(p)) out.push_back(year_values[static_cast<size_t>(std::llround(hoy * p.timestep))]);
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Units
namespace {
enum Dim { kLength, kArea, kVolume, kMass, kTime, kSpeed, kTemp, kTempDiff, kEnergy, kPower, kIrradiance, kEnergyArea, kIlluminance, kPressure, kUValue };
struct UnitDef {
  const char* name;
  Dim dim;
  double factor;  // base = value * factor + offset
  double offset;
};
constexpr double kFt = 0.3048;
constexpr double kFt2 = 0.3048 * 0.3048;
constexpr double kBtu = 1055.05585262;
const UnitDef kUnits[] = {
    {"m", kLength, 1.0, 0}, {"mm", kLength, 0.001, 0}, {"cm", kLength, 0.01, 0}, {"km", kLength, 1000.0, 0},
    {"in", kLength, 0.0254, 0}, {"ft", kLength, kFt, 0}, {"yd", kLength, 0.9144, 0}, {"mi", kLength, 1609.344, 0},
    {"m2", kArea, 1.0, 0}, {"cm2", kArea, 1e-4, 0}, {"ft2", kArea, kFt2, 0}, {"in2", kArea, 0.0254 * 0.0254, 0},
    {"m3", kVolume, 1.0, 0}, {"L", kVolume, 0.001, 0}, {"ft3", kVolume, kFt2 * kFt, 0}, {"gal", kVolume, 0.003785411784, 0},
    {"kg", kMass, 1.0, 0}, {"g", kMass, 0.001, 0}, {"lb", kMass, 0.45359237, 0},
    {"s", kTime, 1.0, 0}, {"min", kTime, 60.0, 0}, {"h", kTime, 3600.0, 0},
    {"m/s", kSpeed, 1.0, 0}, {"km/h", kSpeed, 1.0 / 3.6, 0}, {"mph", kSpeed, 0.44704, 0}, {"ft/s", kSpeed, kFt, 0}, {"kt", kSpeed, 1852.0 / 3600.0, 0},
    {"K", kTemp, 1.0, 0}, {"C", kTemp, 1.0, 273.15}, {"F", kTemp, 5.0 / 9.0, 459.67 * 5.0 / 9.0},
    {"dC", kTempDiff, 1.0, 0}, {"dF", kTempDiff, 5.0 / 9.0, 0},
    {"J", kEnergy, 1.0, 0}, {"kJ", kEnergy, 1e3, 0}, {"MJ", kEnergy, 1e6, 0}, {"Wh", kEnergy, 3600.0, 0}, {"kWh", kEnergy, 3.6e6, 0},
    {"MWh", kEnergy, 3.6e9, 0}, {"Btu", kEnergy, kBtu, 0}, {"kBtu", kEnergy, 1e3 * kBtu, 0},
    {"W", kPower, 1.0, 0}, {"kW", kPower, 1e3, 0}, {"Btu/h", kPower, kBtu / 3600.0, 0},
    {"W/m2", kIrradiance, 1.0, 0}, {"kW/m2", kIrradiance, 1e3, 0}, {"Btu/h-ft2", kIrradiance, kBtu / 3600.0 / kFt2, 0},
    {"kWh/m2", kEnergyArea, 3.6e6, 0}, {"Wh/m2", kEnergyArea, 3600.0, 0}, {"kBtu/ft2", kEnergyArea, 1e3 * kBtu / kFt2, 0}, {"Btu/ft2", kEnergyArea, kBtu / kFt2, 0},
    {"lux", kIlluminance, 1.0, 0}, {"fc", kIlluminance, 1.0 / kFt2, 0},
    {"Pa", kPressure, 1.0, 0}, {"kPa", kPressure, 1e3, 0}, {"bar", kPressure, 1e5, 0}, {"atm", kPressure, 101325.0, 0}, {"psi", kPressure, 0.45359237 * 9.80665 / (0.0254 * 0.0254), 0},
    {"W/m2-K", kUValue, 1.0, 0}, {"Btu/h-ft2-F", kUValue, kBtu / 3600.0 / kFt2 / (5.0 / 9.0), 0},
};
const UnitDef* Find(const std::string& name) {
  for (const UnitDef& u : kUnits) {
    if (name == u.name) return &u;
  }
  return nullptr;
}
struct Pair {
  const char* si;
  const char* ip;
};
const Pair kPairs[] = {
    {"C", "F"}, {"dC", "dF"}, {"m", "ft"}, {"mm", "in"}, {"m2", "ft2"}, {"m3", "ft3"}, {"L", "gal"}, {"kg", "lb"}, {"m/s", "mph"}, {"km/h", "mph"},
    {"W", "Btu/h"}, {"kWh", "kBtu"}, {"W/m2", "Btu/h-ft2"}, {"kWh/m2", "kBtu/ft2"}, {"lux", "fc"}, {"Pa", "psi"}, {"W/m2-K", "Btu/h-ft2-F"},
};
}  // namespace

bool ConvertUnit(double value, const std::string& from, const std::string& to, double& out, std::string* error) {
  const UnitDef* a = Find(from);
  const UnitDef* b = Find(to);
  if (!a || !b) {
    if (error) *error = "unknown unit";
    return false;
  }
  if (a->dim != b->dim) {
    if (error) *error = "units of different kinds";
    return false;
  }
  const double base = value * a->factor + a->offset;
  out = (base - b->offset) / b->factor;
  return true;
}

std::string ImperialUnitOf(const std::string& si_unit) {
  for (const Pair& p : kPairs) {
    if (si_unit == p.si) return p.ip;
  }
  return std::string();
}

std::string SiUnitOf(const std::string& ip_unit) {
  // the first pair that names the imperial unit wins (mph -> m/s)
  for (const Pair& p : kPairs) {
    if (ip_unit == p.ip) return p.si;
  }
  return std::string();
}

bool ConvertCollection(const std::vector<double>& values, const std::string& from, const std::string& to, std::vector<double>& out, std::string* error) {
  std::vector<double> r;
  r.reserve(values.size());
  for (double v : values) {
    double o = 0;
    if (!ConvertUnit(v, from, to, o, error)) return false;
    r.push_back(o);
  }
  out = r;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Adaptive comfort
double PrevailingMeanOutdoor(const std::vector<double>& daily_means) {
  const size_t n = daily_means.size();
  if (n < 7) return std::numeric_limits<double>::quiet_NaN();
  const size_t use = n < 30 ? n : 30;
  double sum = 0;
  for (size_t i = n - use; i < n; ++i) sum += daily_means[i];
  return sum / static_cast<double>(use);
}

bool AdaptiveApplies(double t_prevailing) { return t_prevailing >= 10.0 && t_prevailing <= 33.5; }

double AdaptiveNeutral(double t_prevailing) { return 0.31 * t_prevailing + 17.8; }

double AdaptiveHalfWidth(int acceptability_percent) {
  if (acceptability_percent == 80) return 3.5;
  if (acceptability_percent == 90) return 2.5;
  return std::numeric_limits<double>::quiet_NaN();
}

double AirSpeedUpperRaise(double air_speed) {
  if (air_speed >= 1.2) return 2.2;
  if (air_speed >= 0.9) return 1.8;
  if (air_speed >= 0.6) return 1.2;
  return 0.0;
}

AdaptiveComfortResult AdaptiveComfort(double t_prevailing, double t_air, double t_mrt, double air_speed, int acceptability_percent) {
  AdaptiveComfortResult r;
  r.applicable = AdaptiveApplies(t_prevailing);
  const double hw = AdaptiveHalfWidth(acceptability_percent);
  r.neutral = AdaptiveNeutral(t_prevailing);
  r.operative = std::isnan(t_mrt) ? t_air : (t_air + t_mrt) / 2.0;
  r.lower = r.neutral - hw;
  r.upper = r.neutral + hw + AirSpeedUpperRaise(air_speed);
  r.degrees_from_neutral = r.operative - r.neutral;
  if (!r.applicable || std::isnan(hw)) {
    r.applicable = false;
    return r;
  }
  r.comfortable = r.operative >= r.lower && r.operative <= r.upper;
  if (r.operative < r.lower) r.condition = -1;
  if (r.operative > r.upper) r.condition = 1;
  return r;
}

ComfortPercents SummariseComfort(const std::vector<int>& condition, const std::vector<int>& occupied) {
  ComfortPercents r;
  if (!occupied.empty() && occupied.size() != condition.size()) return r;
  int cold = 0, neutral = 0, hot = 0, counted = 0;
  for (size_t i = 0; i < condition.size(); ++i) {
    if (condition[i] < -1 || condition[i] > 1) return r;
    if (!occupied.empty() && occupied[i] == 0) continue;
    ++counted;
    if (condition[i] < 0) ++cold;
    else if (condition[i] > 0) ++hot;
    else ++neutral;
  }
  if (counted == 0) return r;
  r.cold = 100.0 * cold / counted;
  r.neutral = 100.0 * neutral / counted;
  r.hot = 100.0 * hot / counted;
  r.counted = counted;
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Daylight, sunlight, glare
DaylightMetrics ComputeDaylightMetrics(const std::vector<std::vector<double>>& lux, const std::vector<int>& occupied, double da_lux, double udi_min, double udi_max) {
  DaylightMetrics m;
  if (!(da_lux > 0)) {
    m.error = "the DA threshold must be positive";
    return m;
  }
  if (udi_min > udi_max) {
    m.error = "UDI minimum above maximum";
    return m;
  }
  int occ = 0;
  for (int o : occupied) {
    if (o != 0) ++occ;
  }
  if (occ == 0) {
    m.error = "no occupied hour";
    return m;
  }
  for (const std::vector<double>& s : lux) {
    if (s.size() != occupied.size()) {
      m.error = "a sensor series differs in length from the schedule";
      return m;
    }
  }
  m.occupied_hours = occ;
  for (const std::vector<double>& s : lux) {
    int hit = 0, low = 0, useful = 0, high = 0;
    double credit = 0;
    for (size_t h = 0; h < s.size(); ++h) {
      if (occupied[h] == 0) continue;
      const double e = s[h];
      if (e >= da_lux) {
        ++hit;
        credit += 1.0;
      } else {
        credit += e / da_lux;
      }
      if (e < udi_min) ++low;
      else if (e <= udi_max) ++useful;
      else ++high;
    }
    m.da.push_back(100.0 * hit / occ);
    m.cda.push_back(100.0 * credit / occ);
    m.udi_low.push_back(100.0 * low / occ);
    m.udi_useful.push_back(100.0 * useful / occ);
    m.udi_high.push_back(100.0 * high / occ);
  }
  m.ok = true;
  return m;
}

double SpatialDaylightAutonomy(const std::vector<double>& da, const std::vector<double>& area, double time_fraction_percent) {
  if (da.size() != area.size() || da.empty()) return -1.0;
  double total = 0, passing = 0;
  for (size_t i = 0; i < da.size(); ++i) {
    total += area[i];
    if (da[i] >= time_fraction_percent) passing += area[i];
  }
  if (!(total > 0)) return -1.0;
  return 100.0 * passing / total;
}

double AnnualSunlightExposure(const std::vector<std::vector<double>>& direct_lux, const std::vector<int>& occupied, const std::vector<double>& area, double lux, int hours) {
  if (direct_lux.empty() || direct_lux.size() != area.size()) return -1.0;
  double total = 0, exposed = 0;
  for (size_t s = 0; s < direct_lux.size(); ++s) {
    if (direct_lux[s].size() != occupied.size()) return -1.0;
    int n = 0;
    for (size_t h = 0; h < occupied.size(); ++h) {
      if (occupied[h] != 0 && direct_lux[s][h] >= lux) ++n;
    }
    total += area[s];
    if (n > hours) exposed += area[s];
  }
  if (!(total > 0)) return -1.0;
  return 100.0 * exposed / total;
}

std::vector<double> GlareAutonomy(const std::vector<std::vector<double>>& dgp, const std::vector<int>& occupied, double threshold) {
  std::vector<double> out;
  int occ = 0;
  for (int o : occupied) {
    if (o != 0) ++occ;
  }
  if (occ == 0) return out;
  for (const std::vector<double>& s : dgp) {
    if (s.size() != occupied.size()) return std::vector<double>();
    int ok = 0;
    for (size_t h = 0; h < s.size(); ++h) {
      if (occupied[h] != 0 && s[h] <= threshold) ++ok;
    }
    out.push_back(100.0 * ok / occ);
  }
  return out;
}

double SpatialGlareAutonomy(const std::vector<std::vector<double>>& dgp, const std::vector<double>& area, int hour_index, double threshold) {
  if (dgp.empty() || dgp.size() != area.size() || hour_index < 0) return -1.0;
  double total = 0, ok = 0;
  for (size_t s = 0; s < dgp.size(); ++s) {
    if (hour_index >= static_cast<int>(dgp[s].size())) return -1.0;
    total += area[s];
    if (dgp[s][static_cast<size_t>(hour_index)] <= threshold) ok += area[s];
  }
  if (!(total > 0)) return -1.0;
  return 100.0 * ok / total;
}

double DailyLightIntegral(const std::vector<double>& direct, const std::vector<double>& diffuse, const std::vector<double>& reflected, double seconds_per_entry) {
  if (direct.empty() || direct.size() != diffuse.size() || direct.size() != reflected.size()) return -1.0;
  double sum = 0;
  for (size_t i = 0; i < direct.size(); ++i) sum += direct[i] + diffuse[i] + reflected[i];
  return sum * seconds_per_entry / 1e6;
}

}  // namespace dino8::kernel
