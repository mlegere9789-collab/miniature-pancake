#include "dino8/kernel/gh_censusonehundredtwentyseven.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dino8::kernel::gh_censusonehundredtwentyseven {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool Fin(double v) { return std::isfinite(v); }
bool In(double v, double lo, double hi) { return Fin(v) && v >= lo && v <= hi; }

struct UnitRow {
  int category;
  const char* name;
  double to_base;
};
const UnitRow kUnits[] = {
    {0, "mm", 0.001},         {0, "cm", 0.01},          {0, "m", 1.0},           {0, "km", 1000.0},       {0, "in", 0.0254},
    {0, "ft", 0.3048},        {0, "yd", 0.9144},        {0, "mi", 1609.344},     {1, "mm2", 1e-6},        {1, "cm2", 1e-4},
    {1, "m2", 1.0},           {1, "ha", 1e4},           {1, "in2", 0.00064516},  {1, "ft2", 0.09290304},   {1, "ac", 4046.8564224},
    {2, "N", 1.0},            {2, "kN", 1000.0},        {2, "kgf", 9.80665},     {2, "lbf", 4.4482216152605},
    {3, "Pa", 1.0},           {3, "kPa", 1000.0},       {3, "MPa", 1e6},         {3, "GPa", 1e9},         {3, "psi", 6894.757293168361},
    {3, "ksi", 6894757.293168361}, {3, "kgf/cm2", 98066.5},
};

const UnitRow* FindUnit(const std::string& name) {
  for (const UnitRow& u : kUnits)
    if (name == u.name) return &u;
  return nullptr;
}

// Magnus form constants for the saturation pressure over water.
constexpr double kMagnusA = 610.94;
constexpr double kMagnusB = 17.625;
constexpr double kMagnusC = 243.04;

double Saturation(double t) { return kMagnusA * std::exp(kMagnusB * t / (t + kMagnusC)); }

double Deg(double r) { return r * 180.0 / kPi; }
double Rad(double d) { return d * kPi / 180.0; }

double Wrap360(double v) {
  double r = std::fmod(v, 360.0);
  if (r < 0.0) r += 360.0;
  return r;
}

constexpr double kEllipsoidA = 6378137.0;
constexpr double kEllipsoidE2 = 0.00669437999014;

void LocalRadii(double lat_deg, double& meridian, double& prime, double& cos_lat) {
  const double s = std::sin(Rad(lat_deg));
  const double w = 1.0 - kEllipsoidE2 * s * s;
  meridian = kEllipsoidA * (1.0 - kEllipsoidE2) / (w * std::sqrt(w) );
  prime = kEllipsoidA / std::sqrt(w);
  cos_lat = std::cos(Rad(lat_deg));
}

}  // namespace

std::vector<std::string> UnitNames(int category) {
  std::vector<std::string> v;
  for (const UnitRow& u : kUnits)
    if (u.category == category) v.push_back(u.name);
  return v;
}

bool ConvertUnit(double value, const std::string& from, const std::string& to, double& out) {
  if (!Fin(value)) return false;
  const UnitRow* a = FindUnit(from);
  const UnitRow* b = FindUnit(to);
  if (a == nullptr || b == nullptr || a->category != b->category) return false;
  const double r = value * a->to_base / b->to_base;
  if (!Fin(r)) return false;
  out = r;
  return true;
}

bool HumidityFromRh(double dry_bulb_c, double rh_percent, double pressure_pa, Humidity& out) {
  if (!In(dry_bulb_c, -40.0, 60.0) || !In(rh_percent, 0.0, 100.0) || !In(pressure_pa, 0.0, 120000.0)) return false;
  const double pws = Saturation(dry_bulb_c);
  const double pv = rh_percent / 100.0 * pws;
  if (!(pressure_pa > pv)) return false;
  Humidity h;
  h.saturation_pa = pws;
  h.vapour_pa = pv;
  h.ratio = 0.621945 * pv / (pressure_pa - pv);
  h.enthalpy_kj = 1.006 * dry_bulb_c + h.ratio * (2501.0 + 1.86 * dry_bulb_c);
  out = h;
  return true;
}

bool DewPointFromRh(double dry_bulb_c, double rh_percent, double& dew_c) {
  if (!In(dry_bulb_c, -40.0, 60.0) || !Fin(rh_percent) || !(rh_percent > 0.0) || rh_percent > 100.0) return false;
  const double g = std::log(rh_percent / 100.0) + kMagnusB * dry_bulb_c / (dry_bulb_c + kMagnusC);
  dew_c = kMagnusC * g / (kMagnusB - g);
  return true;
}

bool RhFromDewPoint(double dry_bulb_c, double dew_c, double& rh_percent) {
  if (!In(dry_bulb_c, -40.0, 60.0) || !In(dew_c, -80.0, dry_bulb_c)) return false;
  rh_percent = 100.0 * std::exp(kMagnusB * dew_c / (dew_c + kMagnusC) - kMagnusB * dry_bulb_c / (dry_bulb_c + kMagnusC));
  return true;
}

bool WindChillC(double air_c, double wind_kmh, double& chill_c) {
  if (!In(air_c, -50.0, 10.0) || !In(wind_kmh, 4.8, 200.0)) return false;
  const double p = std::pow(wind_kmh, 0.16);
  chill_c = 13.12 + 0.6215 * air_c - 11.37 * p + 0.3965 * air_c * p;
  return true;
}

bool HeatIndexC(double air_c, double rh_percent, double& index_c) {
  if (!In(air_c, -273.0, 60.0) || !In(rh_percent, 40.0, 100.0)) return false;
  const double t = air_c * 9.0 / 5.0 + 32.0;
  if (!(t >= 80.0)) return false;
  const double r = rh_percent;
  const double f = -42.379 + 2.04901523 * t + 10.14333127 * r - 0.22475541 * t * r - 6.83783e-3 * t * t - 5.481717e-2 * r * r + 1.22874e-3 * t * t * r +
                   8.5282e-4 * t * r * r - 1.99e-6 * t * t * r * r;
  index_c = (f - 32.0) * 5.0 / 9.0;
  return true;
}

bool SunDayFacts(double latitude_deg, int day_of_year, double depression_deg, SunDay& out) {
  if (!In(latitude_deg, -89.9, 89.9) || day_of_year < 1 || day_of_year > 365 || !In(depression_deg, 0.0, 18.0)) return false;
  SunDay d;
  d.declination_deg = 23.45 * std::sin(Rad(360.0 * (284.0 + day_of_year) / 365.0));
  const double phi = Rad(latitude_deg);
  const double del = Rad(d.declination_deg);
  const double c = (std::sin(Rad(-depression_deg)) - std::sin(phi) * std::sin(del)) / (std::cos(phi) * std::cos(del));
  d.noon_altitude_deg = 90.0 - std::fabs(latitude_deg - d.declination_deg);
  if (c >= 1.0) {
    d.state = 2;
    d.day_length_h = 0.0;
    d.sunrise_h = 12.0;
    d.sunset_h = 12.0;
  } else if (c <= -1.0) {
    d.state = 1;
    d.day_length_h = 24.0;
    d.sunrise_h = 0.0;
    d.sunset_h = 24.0;
  } else {
    const double h0 = Deg(std::acos(c)) / 15.0;
    d.state = 0;
    d.day_length_h = 2.0 * h0;
    d.sunrise_h = 12.0 - h0;
    d.sunset_h = 12.0 + h0;
  }
  out = d;
  return true;
}

bool MagneticToTrue(double magnetic_deg, double declination_deg, double& true_deg) {
  if (!(Fin(magnetic_deg) && magnetic_deg >= 0.0 && magnetic_deg < 360.0) || !In(declination_deg, -180.0, 180.0)) return false;
  true_deg = Wrap360(magnetic_deg + declination_deg);
  return true;
}

bool TrueToMagnetic(double true_deg, double declination_deg, double& magnetic_deg) {
  if (!(Fin(true_deg) && true_deg >= 0.0 && true_deg < 360.0) || !In(declination_deg, -180.0, 180.0)) return false;
  magnetic_deg = Wrap360(true_deg - declination_deg);
  return true;
}

bool LocalToLonLat(double x_m, double y_m, double anchor_lon_deg, double anchor_lat_deg, double& lon_deg, double& lat_deg) {
  if (!In(x_m, -100000.0, 100000.0) || !In(y_m, -100000.0, 100000.0) || !In(anchor_lon_deg, -180.0, 180.0) || !In(anchor_lat_deg, -80.0, 80.0)) return false;
  double m, n, c;
  LocalRadii(anchor_lat_deg, m, n, c);
  const double lat = anchor_lat_deg + Deg(y_m / m);
  const double lon = anchor_lon_deg + Deg(x_m / (n * c));
  if (!In(lat, -90.0, 90.0) || !In(lon, -180.0, 180.0)) return false;
  lon_deg = lon;
  lat_deg = lat;
  return true;
}

bool LonLatToLocal(double lon_deg, double lat_deg, double anchor_lon_deg, double anchor_lat_deg, double& x_m, double& y_m) {
  if (!In(lon_deg, -180.0, 180.0) || !In(lat_deg, -90.0, 90.0) || !In(anchor_lon_deg, -180.0, 180.0) || !In(anchor_lat_deg, -80.0, 80.0)) return false;
  double m, n, c;
  LocalRadii(anchor_lat_deg, m, n, c);
  const double x = Rad(lon_deg - anchor_lon_deg) * n * c;
  const double y = Rad(lat_deg - anchor_lat_deg) * m;
  if (!In(x, -100000.0, 100000.0) || !In(y, -100000.0, 100000.0)) return false;
  x_m = x;
  y_m = y;
  return true;
}

bool OccupantLoadOf(double people_per_m2, double floor_area_m2, double watts_per_person, double latent_fraction, double radiant_fraction, double schedule_fraction, OccupantLoad& out) {
  if (!In(people_per_m2, 0.0, 20.0) || !In(floor_area_m2, 0.0, 1e6) || !In(watts_per_person, 0.0, 1000.0) || !In(latent_fraction, 0.0, 1.0) || !In(radiant_fraction, 0.0, 1.0) ||
      !In(schedule_fraction, 0.0, 1.0))
    return false;
  OccupantLoad o;
  o.people = people_per_m2 * floor_area_m2 * schedule_fraction;
  o.total_w = o.people * watts_per_person;
  o.latent_w = o.total_w * latent_fraction;
  o.sensible_w = o.total_w - o.latent_w;
  o.radiant_w = o.sensible_w * radiant_fraction;
  o.convective_w = o.sensible_w - o.radiant_w;
  out = o;
  return true;
}

std::vector<std::string> OutdoorAirModes() { return {"sum", "max"}; }

bool OutdoorAirFlow(double per_person_m3s, double per_area_m3s_m2, double per_zone_m3s, double air_changes_per_hour, double people, double floor_area_m2, double volume_m3,
                    double schedule_fraction, const std::string& mode, double& flow_m3s) {
  if (!In(per_person_m3s, 0.0, 1.0) || !In(per_area_m3s_m2, 0.0, 1.0) || !In(per_zone_m3s, 0.0, 1000.0) || !In(air_changes_per_hour, 0.0, 100.0) || !In(people, 0.0, 1e6) ||
      !In(floor_area_m2, 0.0, 1e6) || !In(volume_m3, 0.0, 1e7) || !In(schedule_fraction, 0.0, 1.0))
    return false;
  if (mode != "sum" && mode != "max") return false;
  const double a = per_person_m3s * people;
  const double b = per_area_m3s_m2 * floor_area_m2;
  const double c = per_zone_m3s;
  const double d = air_changes_per_hour * volume_m3 / 3600.0;
  const double combined = mode == "sum" ? a + b + c + d : std::max(std::max(a, b), std::max(c, d));
  flow_m3s = combined * schedule_fraction;
  return true;
}

bool MassLayer(double thickness_m, double conductivity, double density, double specific_heat, double& resistance, double& capacity) {
  if (!In(thickness_m, 0.0, 10.0) || !(thickness_m > 0.0) || !In(conductivity, 0.0, 500.0) || !(conductivity > 0.0) || !In(density, 0.0, 30000.0) || !(density > 0.0) ||
      !In(specific_heat, 0.0, 10000.0) || !(specific_heat > 0.0))
    return false;
  resistance = thickness_m / conductivity;
  capacity = density * specific_heat * thickness_m;
  return true;
}

bool LayerStack(const std::vector<double>& resistances, const std::vector<double>& capacities, double r_inside, double r_outside, double& r_total, double& u_value, double& capacity) {
  if (resistances.empty() || resistances.size() != capacities.size() || !In(r_inside, 0.0, 10.0) || !In(r_outside, 0.0, 10.0)) return false;
  double r = r_inside;
  double c = 0.0;
  for (size_t i = 0; i < resistances.size(); ++i) {
    if (!In(resistances[i], 0.0, 1000.0) || !(resistances[i] > 0.0) || !In(capacities[i], 0.0, 1e9)) return false;
    r += resistances[i];
    c += capacities[i];
  }
  r += r_outside;
  r_total = r;
  u_value = 1.0 / r;
  capacity = c;
  return true;
}

bool WindowCentred(double wall_w, double wall_h, double ratio, Window& out) {
  if (!In(wall_w, 0.0, 1e4) || !(wall_w > 0.0) || !In(wall_h, 0.0, 1e4) || !(wall_h > 0.0) || !In(ratio, 0.0, 0.95) || !(ratio > 0.0)) return false;
  const double s = std::sqrt(ratio);
  Window w;
  w.width = wall_w * s;
  w.height = wall_h * s;
  w.x0 = (wall_w - w.width) / 2.0;
  w.y0 = (wall_h - w.height) / 2.0;
  out = w;
  return true;
}

bool WindowBand(double wall_w, double wall_h, double ratio, double sill, double window_h, Window& out) {
  if (!In(wall_w, 0.0, 1e4) || !(wall_w > 0.0) || !In(wall_h, 0.0, 1e4) || !(wall_h > 0.0) || !In(ratio, 0.0, 0.95) || !(ratio > 0.0) || !In(sill, 0.0, 1e4) ||
      !In(window_h, 0.0, 1e4) || !(window_h > 0.0))
    return false;
  if (sill + window_h > wall_h) return false;
  const double ww = ratio * wall_w * wall_h / window_h;
  if (ww > wall_w) return false;
  Window w;
  w.width = ww;
  w.height = window_h;
  w.x0 = (wall_w - ww) / 2.0;
  w.y0 = sill;
  out = w;
  return true;
}

namespace {

double Cross(double ax, double ay, double bx, double by, double cx, double cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }
int Sign(double v) { return v > 0.0 ? 1 : (v < 0.0 ? -1 : 0); }
bool OnSegment(double ax, double ay, double bx, double by, double px, double py) {
  return px >= std::min(ax, bx) && px <= std::max(ax, bx) && py >= std::min(ay, by) && py <= std::max(ay, by);
}
// true when the closed segments ab and cd share at least one point
bool SegmentsTouch(double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy) {
  const int o1 = Sign(Cross(ax, ay, bx, by, cx, cy));
  const int o2 = Sign(Cross(ax, ay, bx, by, dx, dy));
  const int o3 = Sign(Cross(cx, cy, dx, dy, ax, ay));
  const int o4 = Sign(Cross(cx, cy, dx, dy, bx, by));
  if (o1 != o2 && o3 != o4) return true;
  if (o1 == 0 && OnSegment(ax, ay, bx, by, cx, cy)) return true;
  if (o2 == 0 && OnSegment(ax, ay, bx, by, dx, dy)) return true;
  if (o3 == 0 && OnSegment(cx, cy, dx, dy, ax, ay)) return true;
  if (o4 == 0 && OnSegment(cx, cy, dx, dy, bx, by)) return true;
  return false;
}

}  // namespace

bool SpaceOf(const std::vector<std::pair<double, double>>& p, double height, SpaceFacts& out) {
  const size_t n = p.size();
  if (n < 3 || !In(height, 0.0, 1e4) || !(height > 0.0)) return false;
  for (const auto& c : p)
    if (!In(c.first, -1e6, 1e6) || !In(c.second, -1e6, 1e6)) return false;
  for (size_t i = 0; i < n; ++i) {
    const auto& a = p[i];
    const auto& b = p[(i + 1) % n];
    if (a.first == b.first && a.second == b.second) return false;
  }
  for (size_t i = 0; i < n; ++i) {
    const auto& a = p[i];
    const auto& b = p[(i + 1) % n];
    const auto& c = p[(i + 2) % n];
    // two edges that meet at b must not fold back onto each other
    if (Cross(a.first, a.second, b.first, b.second, c.first, c.second) == 0.0 && (b.first - a.first) * (c.first - b.first) + (b.second - a.second) * (c.second - b.second) < 0.0) return false;
    for (size_t j = i + 2; j < n; ++j) {
      if (i == 0 && j == n - 1) continue;
      const auto& e = p[j];
      const auto& f = p[(j + 1) % n];
      if (SegmentsTouch(a.first, a.second, b.first, b.second, e.first, e.second, f.first, f.second)) return false;
    }
  }
  double twice = 0.0;
  double per = 0.0;
  for (size_t i = 0; i < n; ++i) {
    const auto& a = p[i];
    const auto& b = p[(i + 1) % n];
    twice += a.first * b.second - b.first * a.second;
    per += std::hypot(b.first - a.first, b.second - a.second);
  }
  const double area = std::fabs(twice) / 2.0;
  if (!(area > 0.0)) return false;
  out.area = area;
  out.perimeter = per;
  out.volume = area * height;
  return true;
}

bool DaylightFactors(const std::vector<double>& sensor_lux, double sky_lux, double target_percent, std::vector<double>& factors, DaylightStats& stats) {
  if (sensor_lux.empty() || !In(sky_lux, 0.0, 1e6) || !(sky_lux > 0.0) || !In(target_percent, 0.0, 100.0)) return false;
  std::vector<double> f;
  double sum = 0.0;
  double lo = 0.0;
  int met = 0;
  for (size_t i = 0; i < sensor_lux.size(); ++i) {
    if (!In(sensor_lux[i], 0.0, 1e6)) return false;
    const double v = 100.0 * sensor_lux[i] / sky_lux;
    f.push_back(v);
    sum += v;
    if (i == 0 || v < lo) lo = v;
    if (v >= target_percent) ++met;
  }
  const double avg = sum / static_cast<double>(f.size());
  if (!(avg > 0.0)) return false;
  factors = f;
  stats.average_df = avg;
  stats.minimum_df = lo;
  stats.uniformity = lo / avg;
  stats.fraction_meeting = static_cast<double>(met) / static_cast<double>(f.size());
  return true;
}

bool SpatialDaylightAutonomy(const std::vector<std::vector<double>>& lux_by_sensor, const std::vector<double>& sensor_area, double lux, double min_hour_share, double& sda) {
  if (lux_by_sensor.empty() || lux_by_sensor.size() != sensor_area.size() || !In(lux, 0.0, 1e6) || !In(min_hour_share, 0.0, 1.0)) return false;
  const size_t hours = lux_by_sensor[0].size();
  if (hours == 0) return false;
  double total = 0.0;
  double passing = 0.0;
  for (size_t i = 0; i < lux_by_sensor.size(); ++i) {
    if (lux_by_sensor[i].size() != hours || !In(sensor_area[i], 0.0, 1e6) || !(sensor_area[i] > 0.0)) return false;
    size_t count = 0;
    for (double e : lux_by_sensor[i]) {
      if (!In(e, 0.0, 1e6)) return false;
      if (e >= lux) ++count;
    }
    total += sensor_area[i];
    if (static_cast<double>(count) >= min_hour_share * static_cast<double>(hours)) passing += sensor_area[i];
  }
  sda = passing / total;
  return true;
}

std::vector<std::string> ObjectiveWords() { return {"minimise", "maximise", "target"}; }

bool ObjectiveToMinimise(const std::string& word, double value, double target, double& out) {
  if (!Fin(value) || !Fin(target)) return false;
  if (word == "minimise") {
    out = value;
  } else if (word == "maximise") {
    out = -value;
  } else if (word == "target") {
    out = std::fabs(value - target);
  } else {
    return false;
  }
  return true;
}

std::vector<std::string> AggregateWords() { return {"average", "total", "maximum", "minimum"}; }

bool AggregateGroups(const std::vector<double>& values, const std::vector<int>& group_sizes, const std::string& op, std::vector<double>& out) {
  if (op != "average" && op != "total" && op != "maximum" && op != "minimum") return false;
  if (group_sizes.empty()) return false;
  long long sum_sizes = 0;
  for (int g : group_sizes) {
    if (g <= 0) return false;
    sum_sizes += g;
  }
  if (sum_sizes != static_cast<long long>(values.size())) return false;
  for (double v : values)
    if (!Fin(v)) return false;
  std::vector<double> r;
  size_t at = 0;
  for (int g : group_sizes) {
    double total = 0.0;
    double hi = values[at];
    double lo = values[at];
    for (int k = 0; k < g; ++k) {
      const double v = values[at + static_cast<size_t>(k)];
      total += v;
      hi = std::max(hi, v);
      lo = std::min(lo, v);
    }
    at += static_cast<size_t>(g);
    if (op == "average") {
      r.push_back(total / g);
    } else if (op == "total") {
      r.push_back(total);
    } else if (op == "maximum") {
      r.push_back(hi);
    } else {
      r.push_back(lo);
    }
  }
  out = r;
  return true;
}

}  // namespace dino8::kernel::gh_censusonehundredtwentyseven
