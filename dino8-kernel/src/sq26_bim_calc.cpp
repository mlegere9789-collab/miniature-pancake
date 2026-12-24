#include "dino8/kernel/sq26_bim_calc.h"

#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace dino8::kernel {

// ---------------------------------------------------------------------------------------------------------------------------
// Space loads
SpaceLoads ComputeSpaceLoads(const SpaceLoadInput& in) {
  SpaceLoads r;
  for (const EnvelopeElement& e : in.elements) {
    if (!(e.area >= 0.0) || !(e.u_value >= 0.0) || !(e.solar_irradiance >= 0.0)) {
      r.error = "an element has a negative area, U value or irradiance";
      return r;
    }
    if (!(e.temp_factor >= 0.0 && e.temp_factor <= 1.0) || !(e.solar_aperture >= 0.0 && e.solar_aperture <= 1.0)) {
      r.error = "a temperature factor or g value is outside 0 to 1";
      return r;
    }
  }
  if (!(in.volume >= 0.0) || !(in.air_change_rate >= 0.0) || !(in.internal_gains >= 0.0) || !(in.rho_cp >= 0.0)) {
    r.error = "the volume, air change rate, internal gains and rho cp must not be negative";
    return r;
  }
  double ua = 0.0, solar = 0.0;
  for (const EnvelopeElement& e : in.elements) {
    ua += e.u_value * e.area * e.temp_factor;
    solar += e.area * e.solar_aperture * e.solar_irradiance;
  }
  const double hv = in.rho_cp * in.air_change_rate * in.volume / 3600.0;
  r.heat_loss_coefficient = ua + hv;
  const double dt_heat = in.heating_indoor - in.heating_outdoor;
  r.transmission_heating = ua * dt_heat;
  r.ventilation_heating = hv * dt_heat;
  r.heating_load = std::max(0.0, r.transmission_heating + r.ventilation_heating);
  const double dt_cool = in.cooling_outdoor - in.cooling_indoor;
  r.transmission_cooling = ua * dt_cool;
  r.ventilation_cooling = hv * dt_cool;
  r.solar_gain = solar;
  r.cooling_load = std::max(0.0, r.transmission_cooling + r.ventilation_cooling + solar + in.internal_gains);
  r.ok = true;
  return r;
}

SpaceLoads SumSpaceLoads(const std::vector<SpaceLoadInput>& spaces) {
  SpaceLoads sum;
  for (size_t i = 0; i < spaces.size(); ++i) {
    const SpaceLoads s = ComputeSpaceLoads(spaces[i]);
    if (!s.ok) {
      SpaceLoads bad;
      bad.error = "space " + std::to_string(i) + ": " + s.error;
      return bad;
    }
    sum.heat_loss_coefficient += s.heat_loss_coefficient;
    sum.transmission_heating += s.transmission_heating;
    sum.ventilation_heating += s.ventilation_heating;
    sum.heating_load += s.heating_load;
    sum.transmission_cooling += s.transmission_cooling;
    sum.ventilation_cooling += s.ventilation_cooling;
    sum.solar_gain += s.solar_gain;
    sum.cooling_load += s.cooling_load;
  }
  sum.ok = true;
  return sum;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Rotate elements
RotateResult RotateElements(const std::vector<RotElement>& selection, double cx, double cy, double angle_deg, bool copy, int first_copy_id) {
  RotateResult r;
  if (!std::isfinite(angle_deg) || !std::isfinite(cx) || !std::isfinite(cy)) {
    r.error = "the angle and the centre must be finite";
    return r;
  }
  if (copy) {
    for (size_t i = 0; i < selection.size(); ++i) {
      const int copy_id = first_copy_id + static_cast<int>(i);
      const bool taken = std::any_of(selection.begin(), selection.end(), [copy_id](const RotElement& e) { return e.id == copy_id; });
      if (taken) {
        r.error = "a copy id equals the id of a selected element";
        return r;
      }
    }
  }
  const double a = angle_deg * 3.14159265358979323846 / 180.0;
  const double c = std::cos(a), s = std::sin(a);
  std::vector<RotElement> rotated;
  for (const RotElement& e : selection) {
    RotElement n = e;
    for (FrV3& p : n.points) {
      const double dx = p.x - cx, dy = p.y - cy;
      p.x = cx + c * dx - s * dy;
      p.y = cy + s * dx + c * dy;
    }
    n.heading_deg = std::fmod(e.heading_deg + angle_deg, 360.0);
    if (n.heading_deg < 0.0) n.heading_deg += 360.0;
    rotated.push_back(n);
  }
  if (copy) {
    r.elements = selection;
    for (size_t i = 0; i < rotated.size(); ++i) {
      rotated[i].id = first_copy_id + static_cast<int>(i);
      r.elements.push_back(rotated[i]);
    }
  } else {
    r.elements = rotated;
  }
  r.rotated = static_cast<int>(rotated.size());
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Curve cutting
namespace {
double SegmentDeviation(const std::function<FrV3(double)>& f, double t0, double t1) {
  const FrV3 a = f(t0), b = f(t1);
  const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
  const double len2 = ux * ux + uy * uy + uz * uz;
  double worst = 0.0;
  for (int i = 1; i < 16; ++i) {
    const FrV3 p = f(t0 + (t1 - t0) * i / 16.0);
    const double wx = p.x - a.x, wy = p.y - a.y, wz = p.z - a.z;
    double u = len2 > 0.0 ? (wx * ux + wy * uy + wz * uz) / len2 : 0.0;
    u = std::clamp(u, 0.0, 1.0);
    const double dx = wx - u * ux, dy = wy - u * uy, dz = wz - u * uz;
    worst = std::max(worst, std::sqrt(dx * dx + dy * dy + dz * dz));
  }
  return worst;
}
bool Finite(const FrV3& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
}  // namespace

CurveCut CutCurve(const std::function<FrV3(double)>& curve, double max_deviation, int max_segments) {
  CurveCut r;
  if (!(max_deviation > 0.0)) {
    r.error = "the deviation tolerance must be positive";
    return r;
  }
  if (max_segments < 1) {
    r.error = "the segment cap must be at least 1";
    return r;
  }
  for (int n = 1; n <= max_segments; ++n) {
    bool fits = true;
    for (int k = 0; k < n && fits; ++k) {
      const double t0 = static_cast<double>(k) / n, t1 = static_cast<double>(k + 1) / n;
      if (!Finite(curve(t0)) || !Finite(curve(t1))) {
        r.error = "the curve has a non-finite point";
        return r;
      }
      fits = SegmentDeviation(curve, t0, t1) <= max_deviation;
    }
    if (fits) {
      r.segments = n;
      for (int k = 0; k <= n; ++k) r.points.push_back(curve(static_cast<double>(k) / n));
      r.ok = true;
      return r;
    }
  }
  r.error = "the curve needs more segments than the cap";
  return r;
}

FrameModel SplineToBeams(const std::function<FrV3(double)>& curve, double max_deviation, const BeamCurve& proto, double merge_tol, int first_id, int max_segments) {
  const CurveCut cut = CutCurve(curve, max_deviation, max_segments);
  if (!cut.ok) {
    FrameModel m;
    m.error = cut.error;
    return m;
  }
  BeamCurve c = proto;
  c.points = cut.points;
  return LinesToBeams({c}, merge_tol, first_id);
}

// ---------------------------------------------------------------------------------------------------------------------------
// OSM massing
bool ParseOsmLength(const std::string& text, double& metres) {
  size_t b = 0, e = text.size();
  while (b < e && text[b] == ' ') ++b;
  while (e > b && text[e - 1] == ' ') --e;
  std::string t = text.substr(b, e - b);
  double factor = 1.0;
  if (t.size() >= 2 && t.substr(t.size() - 2) == "ft") {
    factor = 0.3048;
    t.erase(t.size() - 2);
  } else if (!t.empty() && t.back() == '\'') {
    factor = 0.3048;
    t.pop_back();
  } else if (!t.empty() && t.back() == 'm') {
    t.pop_back();
  }
  while (!t.empty() && t.back() == ' ') t.pop_back();
  if (t.empty()) return false;
  std::istringstream in(t);
  in.imbue(std::locale::classic());
  double v{};
  in >> v;
  const bool read = !in.fail();  // std::ws on a stream that already hit the end sets the fail bit, so look first
  in >> std::ws;
  if (!read || !in.eof() || !(v >= 0.0)) return false;
  metres = v * factor;
  return true;
}

namespace {
bool ParsePlain(const std::string& text, double& v) {
  std::istringstream in(text);
  in.imbue(std::locale::classic());
  in >> v;
  const bool read = !in.fail();
  in >> std::ws;
  return read && in.eof() && std::isfinite(v);
}
// area of a ring after dropping a repeated closing corner; -1 for fewer than three distinct corners
double RingArea(const std::vector<std::pair<double, double>>& ring) {
  std::vector<std::pair<double, double>> p = ring;
  if (p.size() >= 4 && p.front() == p.back()) p.pop_back();
  std::vector<std::pair<double, double>> sorted = p;
  std::sort(sorted.begin(), sorted.end());
  if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) return -1.0;
  if (p.size() < 3) return -1.0;
  double twice = 0.0;
  for (size_t i = 0; i < p.size(); ++i) {
    const auto& a = p[i];
    const auto& b = p[(i + 1) % p.size()];
    twice += a.first * b.second - b.first * a.second;
  }
  return std::fabs(twice) * 0.5;
}
}  // namespace

OsmBuilding BuildOsmMassing(const std::vector<std::pair<double, double>>& outer, const std::vector<std::vector<std::pair<double, double>>>& courtyards, const OsmTags& tags, const OsmDefaults& defaults) {
  OsmBuilding b;
  if (!(defaults.level_height > 0.0) || !(defaults.default_height > 0.0)) {
    b.error = "the level height and the default height must be positive";
    return b;
  }
  double area = RingArea(outer);
  if (!(area > 0.0)) {
    b.error = "the outer ring needs three distinct corners and a non-zero area";
    return b;
  }
  for (const auto& hole : courtyards) {
    const double h = RingArea(hole);
    if (!(h > 0.0)) {
      b.error = "a courtyard needs three distinct corners and a non-zero area";
      return b;
    }
    if (!(h < area)) {
      b.error = "a courtyard is not smaller than the outer ring";
      return b;
    }
  }
  for (const auto& hole : courtyards) area -= RingArea(hole);
  if (!(area > 0.0)) {
    b.error = "the courtyards take up the whole footprint";
    return b;
  }
  double top = 0.0, base = 0.0, v = 0.0;
  if (ParseOsmLength(tags.height, v) && v > 0.0) {
    top = v;
    b.height_source = 1;
    base = ParseOsmLength(tags.min_height, v) ? v : 0.0;
  } else {
    double levels = 0.0;
    if (ParsePlain(tags.levels, levels) && levels > 0.0) {
      top = levels * defaults.level_height;
      b.height_source = 2;
      double minl = 0.0;
      base = ParsePlain(tags.min_level, minl) && minl >= 0.0 ? minl * defaults.level_height : 0.0;
    } else {
      top = defaults.default_height;
      b.height_source = 3;
      base = 0.0;
    }
  }
  if (!(top > base)) {
    b.error = "the base is at or above the top";
    b.height_source = 0;
    return b;
  }
  b.footprint_area = area;
  b.base = base;
  b.height = top - base;
  b.volume = area * b.height;
  b.ok = true;
  return b;
}

}  // namespace dino8::kernel
