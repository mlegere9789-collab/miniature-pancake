#include "dino8/kernel/sq15_bim_calc.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq15 {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kEps = 1e-9;

// A quotient within rounding noise of a whole number is that number (0.6 / 0.2 is 3, not 2.9999999999999996).
double Snap(double q) {
  const double r = std::round(q);
  return std::fabs(q - r) <= 1e-9 * std::max(1.0, std::fabs(q)) ? r : q;
}
}  // namespace

GridResult CurtainGridLines(double length, double height, const GridSpec& s) {
  GridResult r;
  if (!(length > 0) || !std::isfinite(length)) { r.error = "the length must be positive"; return r; }
  if (!(height >= 0) || !std::isfinite(height)) { r.error = "the height must not be negative"; return r; }
  if (!(s.angle_deg > -90.0 && s.angle_deg < 90.0)) { r.error = "the angle must lie strictly between -90 and 90 degrees"; return r; }
  std::vector<double> bases;
  switch (s.rule) {
    case GridRule::None: break;
    case GridRule::FixedNumber: {
      if (!(s.value >= 1.0) || s.value != std::floor(s.value) || s.value > 1e6) { r.error = "the number of panels must be a whole number of at least 1"; return r; }
      const int n = static_cast<int>(s.value);
      for (int k = 1; k < n; ++k) bases.push_back(length * k / n);
      break;
    }
    case GridRule::MaxSpacing: {
      if (!(s.value > 0) || length / s.value > 1e6) { r.error = "the spacing must be positive"; return r; }
      const int n = static_cast<int>(std::ceil(Snap(length / s.value)));
      for (int k = 1; k < n; ++k) bases.push_back(length * k / n);
      break;
    }
    case GridRule::FixedDistance: {
      if (!(s.value > 0) || length / s.value > 1e6) { r.error = "the distance must be positive"; return r; }
      const double ref = s.justify == GridJustify::Beginning ? s.offset : s.justify == GridJustify::End ? length - s.offset : length / 2.0 + s.offset;
      const double d = s.value;
      const long kmin = static_cast<long>(std::ceil(-ref / d)) - 1, kmax = static_cast<long>(std::floor((length - ref) / d)) + 1;
      for (long k = kmin; k <= kmax; ++k) {
        const double p = ref + static_cast<double>(k) * d;
        if (p > kEps && p < length - kEps) bases.push_back(p);
      }
      break;
    }
  }
  const double lean = height * std::tan(s.angle_deg * kPi / 180.0);
  double prev = 0;
  for (double p : bases) {
    r.lines.push_back(GridLine{p, p + lean});
    r.panels.push_back(p - prev);
    prev = p;
  }
  r.panels.push_back(length - prev);
  r.ok = true;
  return r;
}

BeamLayout BeamSystemLayout(double span, BeamRule rule, double value, double beam_width) {
  BeamLayout r;
  if (!(span > 0) || !std::isfinite(span)) { r.error = "the span must be positive"; return r; }
  switch (rule) {
    case BeamRule::FixedDistance: {
      if (!(value > 0) || span / value > 1e6) { r.error = "the distance must be positive"; return r; }
      for (int k = 1; k * value < span - kEps; ++k) r.centres.push_back(k * value);
      break;
    }
    case BeamRule::FixedNumber: {
      if (!(value >= 1.0) || value != std::floor(value) || value > 1e6) { r.error = "the number of beams must be a whole number of at least 1"; return r; }
      const int n = static_cast<int>(value);
      for (int i = 1; i <= n; ++i) r.centres.push_back(span * i / (n + 1));
      break;
    }
    case BeamRule::MaxSpacing: {
      if (!(value > 0) || span / value > 1e6) { r.error = "the spacing must be positive"; return r; }
      const int n = static_cast<int>(std::ceil(Snap(span / value))) - 1;
      for (int i = 1; i <= n; ++i) r.centres.push_back(span * i / (n + 1));
      break;
    }
    case BeamRule::ClearSpacing: {
      if (!(value >= 0) || !(beam_width > 0) || span / (value + beam_width) > 1e6) { r.error = "the clear spacing must not be negative and the beam width must be positive"; return r; }
      const double pitch = value + beam_width;
      for (int k = 0;; ++k) {
        const double c = value + beam_width / 2.0 + k * pitch;
        if (c + beam_width / 2.0 > span + kEps) break;
        r.centres.push_back(c);
      }
      break;
    }
  }
  if (r.centres.size() >= 2) r.pitch = r.centres.at(1) - r.centres.at(0);
  r.ok = true;
  return r;
}

namespace {
double PolyArea(const std::vector<MassPoint>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    const MassPoint& u = p.at(i);
    const MassPoint& v = p.at((i + 1) % p.size());
    a += u.x * v.y - v.x * u.y;
  }
  return std::fabs(a) / 2.0;
}
double PolyPerimeter(const std::vector<MassPoint>& p) {
  double s = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    const MassPoint& u = p.at(i);
    const MassPoint& v = p.at((i + 1) % p.size());
    s += std::hypot(v.x - u.x, v.y - u.y);
  }
  return s;
}
}  // namespace

MassSchedule ScheduleMassByLevel(const std::vector<MassTier>& tiers, const std::vector<MassLevel>& levels) {
  MassSchedule out;
  if (levels.empty()) { out.error = "at least one level is needed"; return out; }
  for (size_t i = 1; i < levels.size(); ++i)
    if (!(levels[i].elevation > levels[i - 1].elevation)) { out.error = "levels must ascend strictly"; return out; }
  for (const MassTier& t : tiers)
    if (t.outline.size() < 3 || !(t.z1 > t.z0)) { out.error = "a tier needs three or more outline points and z1 above z0"; return out; }
  for (size_t i = 0; i < tiers.size(); ++i)
    for (size_t j = i + 1; j < tiers.size(); ++j)
      if (tiers.at(i).z0 < tiers.at(j).z1 - kEps && tiers.at(j).z0 < tiers.at(i).z1 - kEps) { out.error = "tiers overlap in elevation"; return out; }
  double top = levels.back().elevation;
  for (const MassTier& t : tiers) top = std::max(top, t.z1);
  for (size_t i = 0; i < levels.size(); ++i) {
    MassLevelRow row;
    row.name = levels[i].name;
    row.elevation = levels[i].elevation;
    const double lo = levels[i].elevation;
    const double hi = i + 1 < levels.size() ? levels[i + 1].elevation : top;
    for (const MassTier& t : tiers) {
      if (lo >= t.z0 - kEps && lo < t.z1 - kEps) {
        row.has_floor = true;
        row.floor_area += PolyArea(t.outline);
        row.perimeter += PolyPerimeter(t.outline);
      }
      const double h = std::min(hi, t.z1) - std::max(lo, t.z0);
      if (h > 0) row.volume += PolyArea(t.outline) * h;
    }
    out.gross_floor_area += row.floor_area;
    out.total_volume += row.volume;
    out.rows.push_back(row);
  }
  out.ok = true;
  return out;
}

WallStructure AnalyseWallLayers(const std::vector<WallLayer>& layers) {
  WallStructure r;
  int markers = 0;
  for (const WallLayer& l : layers) {
    if (l.core_boundary) { ++markers; continue; }
    if (!(l.thickness > 0)) { r.error = "every layer needs a positive thickness"; return r; }
  }
  if (markers != 0 && markers != 2) { r.error = "a wall has no or exactly two core boundaries"; return r; }
  double pos = 0;
  double first = -1, second = -1;
  int real_between = 0;
  int seen = 0;
  for (const WallLayer& l : layers) {
    r.layer_start.push_back(pos);
    if (l.core_boundary) {
      (seen == 0 ? first : second) = pos;
      ++seen;
      continue;
    }
    if (seen == 1) ++real_between;
    pos += l.thickness;
  }
  r.total = pos;
  if (markers == 2) {
    if (real_between == 0) { r.error = "the core must hold at least one layer"; return r; }
    r.has_core = true;
    r.core_face_exterior = first;
    r.core_face_interior = second;
  } else {
    r.has_core = !layers.empty();
    r.core_face_exterior = 0;
    r.core_face_interior = pos;
  }
  r.core_thickness = r.core_face_interior - r.core_face_exterior;
  r.core_centre = (r.core_face_exterior + r.core_face_interior) / 2.0;
  r.ok = true;
  return r;
}

std::vector<int> LayersByPriority(const std::vector<WallLayer>& layers) {
  std::vector<int> idx;
  for (size_t i = 0; i < layers.size(); ++i)
    if (!layers[i].core_boundary) idx.push_back(static_cast<int>(i));
  std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return layers[a].priority < layers[b].priority; });
  return idx;
}

SlantedWallResult SlantedWall(double length, double height, const std::vector<double>& t, double angle_deg) {
  SlantedWallResult r;
  if (!(length > 0) || !(height > 0)) { r.error = "length and height must be positive"; return r; }
  if (!(angle_deg >= 0.0 && angle_deg < 90.0)) { r.error = "the angle must be from 0 up to, not including, 90 degrees"; return r; }
  if (t.empty()) { r.error = "a wall needs at least one layer"; return r; }
  for (double x : t)
    if (!(x > 0)) { r.error = "every layer needs a positive thickness"; return r; }
  const double a = angle_deg * kPi / 180.0;
  r.top_offset = height * std::tan(a);
  r.slant_height = height / std::cos(a);
  r.face_area = length * r.slant_height;
  for (double x : t) {
    r.layer_volumes.push_back(r.face_area * x);
    r.layer_plan_widths.push_back(x / std::cos(a));
    r.volume += r.layer_volumes.back();
    r.plan_width += r.layer_plan_widths.back();
  }
  r.ok = true;
  return r;
}

double TaperedWallResult::ThicknessAt(double z, double height) const {
  const double u = z / height;
  return thickness_bottom + (thickness_top - thickness_bottom) * u;
}

TaperedWallResult TaperedWall(double length, double height, double fixed, double vb, double vt) {
  TaperedWallResult r;
  if (!(length > 0) || !(height > 0)) { r.error = "length and height must be positive"; return r; }
  if (fixed < 0 || vb < 0 || vt < 0 || !(fixed + vb > 0) || !(fixed + vt > 0)) { r.error = "thicknesses must not be negative and the wall must have thickness at both ends"; return r; }
  r.thickness_bottom = fixed + vb;
  r.thickness_top = fixed + vt;
  r.fixed_layers_volume = length * height * fixed;
  r.variable_layer_volume = length * height * (vb + vt) / 2.0;
  r.volume = r.fixed_layers_volume + r.variable_layer_volume;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq15
