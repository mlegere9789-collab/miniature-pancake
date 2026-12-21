#include "dino8/kernel/sq15_bim_calc.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq15 {

namespace {
constexpr double kPi = 3.14159265358979323846;

double ShapeArea(DuctShape s, double w, double h) {
  if (s == DuctShape::Rectangular) return w * h;
  if (s == DuctShape::Round) return kPi * w * w / 4.0;
  const double lg = std::max(w, h), sh = std::min(w, h);
  return (lg - sh) * sh + kPi * sh * sh / 4.0;
}
}  // namespace

DuctWrapResult WrapDuct(const DuctWrapInput& in) {
  DuctWrapResult r;
  const bool two = in.shape != DuctShape::Round;
  if (!(in.width > 0) || (two && !(in.height > 0))) { r.error = "the duct size must be positive"; return r; }
  if (!(in.thickness > 0)) { r.error = "the thickness must be positive"; return r; }
  if (!(in.material.conductivity > 0) || in.material.density < 0) { r.error = "the material needs a positive conductivity and a density"; return r; }
  if (in.length < 0) { r.error = "the length must not be negative"; return r; }
  const double w = in.width, h = two ? in.height : in.width, t = in.thickness;
  if (in.kind == WrapKind::Lining && !(2.0 * t < std::min(w, h))) { r.error = "the lining is thicker than the duct"; return r; }
  const double sign = in.kind == WrapKind::Insulation ? 1.0 : -1.0;
  const double nw = w + sign * 2.0 * t, nh = h + sign * 2.0 * t;  // size of the other face of the layer
  if (in.kind == WrapKind::Insulation) {
    r.outer_width = nw;
    r.outer_height = nh;
    r.free_width = w;
    r.free_height = h;
    r.free_area = ShapeArea(in.shape, w, h);
    r.layer_area = ShapeArea(in.shape, nw, nh) - r.free_area;
  } else {
    r.outer_width = w;
    r.outer_height = h;
    r.free_width = nw;
    r.free_height = nh;
    r.free_area = ShapeArea(in.shape, nw, nh);
    r.layer_area = ShapeArea(in.shape, w, h) - r.free_area;
  }
  r.volume = r.layer_area * in.length;
  r.mass = r.volume * in.material.density;
  r.flat_resistance = t / in.material.conductivity;
  if (in.shape == DuctShape::Round) {
    const double big = std::max(w, nw), small = std::min(w, nw);
    r.round_resistance_per_m = std::log(big / small) / (2.0 * kPi * in.material.conductivity);
  }
  r.ok = true;
  return r;
}

PipeWrapResult WrapPipe(double d, double t, const std::string& type, const std::vector<LayerMaterial>& types, double length, double delta_t) {
  PipeWrapResult r;
  if (!(d > 0) || !(t > 0)) { r.error = "the pipe diameter and the thickness must be positive"; return r; }
  if (length < 0 || !std::isfinite(delta_t)) { r.error = "the length must not be negative"; return r; }
  const LayerMaterial* m = nullptr;
  for (const LayerMaterial& c : types)
    if (c.name == type) { m = &c; break; }
  if (!m) { r.error = "unknown insulation type: " + type; return r; }
  if (!(m->conductivity > 0) || m->density < 0) { r.error = "the insulation type needs a positive conductivity"; return r; }
  r.outer_diameter = d + 2.0 * t;
  r.volume = kPi * t * (d + t) * length;
  r.mass = r.volume * m->density;
  r.surface_area = kPi * r.outer_diameter * length;
  r.resistance_per_m = std::log(r.outer_diameter / d) / (2.0 * kPi * m->conductivity);
  r.heat_loss_per_m = delta_t / r.resistance_per_m;
  r.heat_loss = r.heat_loss_per_m * length;
  r.ok = true;
  return r;
}

std::vector<DrainSlopeRule> DefaultDrainSlopeRules() { return {{0.0762, 0.02}, {0.2032, 0.01}, {1e9, 0.005}}; }

double MinimumDrainSlope(const std::vector<DrainSlopeRule>& rules, double diameter) {
  for (const DrainSlopeRule& r : rules)
    if (diameter < r.below_diameter) return r.min_slope;
  return -1.0;
}

DrainCheck CheckDrainRun(const std::vector<DrainSlopeRule>& rules, const DrainRun& run) {
  DrainCheck c;
  if (!(run.diameter > 0) || !(run.plan_length > 0)) return c;
  c.minimum = MinimumDrainSlope(rules, run.diameter);
  if (c.minimum < 0) return c;
  c.slope = (run.z_upstream - run.z_downstream) / run.plan_length;
  c.violates = c.slope < c.minimum - 1e-9;
  c.ok = true;
  return c;
}

std::vector<int> DrainViolations(const std::vector<DrainSlopeRule>& rules, const std::vector<DrainRun>& runs) {
  std::vector<int> out;
  for (size_t i = 0; i < runs.size(); ++i) {
    const DrainCheck c = CheckDrainRun(rules, runs[i]);
    if (c.ok && c.violates) out.push_back(static_cast<int>(i));
  }
  return out;
}

SlopeList::SlopeList() : v_{0.0} {}
bool SlopeList::Add(double slope) {
  if (!std::isfinite(slope) || slope < 0) return false;
  for (double x : v_)
    if (std::fabs(x - slope) <= 1e-12) return false;
  v_.push_back(slope);
  std::sort(v_.begin(), v_.end());
  return true;
}
bool SlopeList::Remove(double slope) {
  if (std::fabs(slope) <= 1e-12) return false;
  for (size_t i = 0; i < v_.size(); ++i)
    if (std::fabs(v_[i] - slope) <= 1e-12) {
      v_.erase(v_.begin() + static_cast<long>(i));
      return true;
    }
  return false;
}
bool SlopeList::IsSteep(double slope, double limit) { return std::fabs(slope) > limit; }

FixtureFlow FlowFromFixtureUnits(const std::vector<std::pair<std::string, int>>& fixtures, const std::vector<FixtureUnitEntry>& unit_table, const std::vector<DemandPoint>& demand) {
  FixtureFlow r;
  for (const auto& f : fixtures) {
    if (f.second < 0) { r.error = "a fixture count is negative"; return r; }
    const FixtureUnitEntry* e = nullptr;
    for (const FixtureUnitEntry& u : unit_table)
      if (u.fixture == f.first) { e = &u; break; }
    if (!e) { r.error = "unknown fixture: " + f.first; return r; }
    r.total_units += f.second * e->units;
  }
  if (demand.empty()) { r.error = "the demand table is empty"; return r; }
  for (size_t i = 0; i < demand.size(); ++i)
    if (!(demand[i].units > 0) || demand[i].flow < 0 || (i > 0 && !(demand[i].units > demand[i - 1].units))) { r.error = "the demand table must ascend in units"; return r; }
  const double u = r.total_units;
  if (u <= 0) { r.ok = true; return r; }
  if (u <= demand[0].units) {
    r.flow = demand[0].flow * u / demand[0].units;
    r.ok = true;
    return r;
  }
  for (size_t i = 1; i < demand.size(); ++i) {
    if (u <= demand[i].units) {
      const double t = (u - demand[i - 1].units) / (demand[i].units - demand[i - 1].units);
      r.flow = demand[i - 1].flow + t * (demand[i].flow - demand[i - 1].flow);
      r.ok = true;
      return r;
    }
  }
  r.error = "the fixture units are beyond the demand table";
  return r;
}

int SelectPipeSizeForFlow(double flow, double vmax, const std::vector<double>& inside_diameters) {
  if (!(flow >= 0) || !(vmax > 0)) return -1;
  for (size_t i = 0; i < inside_diameters.size(); ++i) {
    const double d = inside_diameters[i];
    if (!(d > 0)) continue;
    if (4.0 * flow / (kPi * d * d) <= vmax) return static_cast<int>(i);
  }
  return -1;
}

BendGeometry RebarBend(const RebarBendTypes& type, BendKind kind, double angle_deg) {
  BendGeometry g;
  const double d = type.bar_diameter;
  const double bend = kind == BendKind::Standard ? type.standard : kind == BendKind::EndAnchorage ? type.end_anchorage : type.stirrup;
  if (!(d > 0) || !(bend > 0) || !(angle_deg > 0.0 && angle_deg < 180.0)) return g;
  const double a = angle_deg * kPi / 180.0;
  g.diameter = bend;
  g.centreline_radius = bend / 2.0 + d / 2.0;
  g.arc_length = a * g.centreline_radius;
  g.setback = (bend / 2.0 + d) * std::tan(a / 2.0);
  g.net_change = g.arc_length - 2.0 * g.setback;
  g.ok = true;
  return g;
}

RebarLength RebarBarLength(const RebarBendTypes& type, const std::vector<double>& segments, const std::vector<std::pair<BendKind, double>>& bends) {
  RebarLength r;
  if (segments.empty() || bends.size() + 1 != segments.size()) return r;
  std::vector<BendGeometry> g;
  for (const auto& b : bends) {
    g.push_back(RebarBend(type, b.first, b.second));
    if (!g.back().ok) return r;
  }
  double total = 0;
  for (size_t i = 0; i < segments.size(); ++i) {
    if (!(segments[i] > 0)) return r;
    const double before = i > 0 ? g[i - 1].setback : 0.0, after = i < g.size() ? g[i].setback : 0.0;
    if (segments[i] - before - after < -1e-12) return r;
    total += segments[i];
  }
  for (const BendGeometry& b : g) total += b.net_change;
  r.length = total;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq15
