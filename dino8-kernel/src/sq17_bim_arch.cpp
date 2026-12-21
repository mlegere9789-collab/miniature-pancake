#include "dino8/kernel/sq17_bim_arch.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

namespace {
constexpr double kPi = 3.14159265358979323846;
double Rad(double d) { return d * kPi / 180.0; }
}  // namespace

// ---- radial array ------------------------------------------------------------------------------------------------------
RadialArrayResult RadialArray(const std::vector<P2>& shape, P2 centre, double angle_deg, int count, ArrayAngleMode mode) {
  RadialArrayResult r;
  if (shape.empty()) { r.error = "there is nothing to array"; return r; }
  if (count < 2) { r.error = "an array needs at least 2 members, the original included"; return r; }
  if (!(std::fabs(angle_deg) > 0.0) || std::fabs(angle_deg) > 360.0) { r.error = "the angle must be non-zero and at most 360 degrees"; return r; }
  if (mode == ArrayAngleMode::Second) r.step_deg = angle_deg;
  else if (std::fabs(angle_deg) == 360.0) r.step_deg = angle_deg / count;
  else r.step_deg = angle_deg / (count - 1);
  for (int k = 0; k < count; ++k) {
    RadialMember m;
    m.rotation_deg = k * r.step_deg;
    const double c = std::cos(Rad(m.rotation_deg)), s = std::sin(Rad(m.rotation_deg));
    for (const P2& p : shape) {
      const double dx = p.x - centre.x, dy = p.y - centre.y;
      m.points.push_back({centre.x + c * dx - s * dy, centre.y + s * dx + c * dy});
    }
    r.members.push_back(m);
  }
  r.ok = true;
  return r;
}

// ---- sloped planes -----------------------------------------------------------------------------------------------------
double SlopePlane::Gradient() const { return std::hypot(a, b); }
double SlopePlane::AngleDeg() const { return std::atan(Gradient()) * 180.0 / kPi; }
double SlopePlane::AreaFactor() const { return std::sqrt(1.0 + a * a + b * b); }

SlopePlane SlopeFromArrowSlope(P2 tail, P2 head, double tail_height, double slope) {
  SlopePlane p;
  const double dx = head.x - tail.x, dy = head.y - tail.y, len = std::hypot(dx, dy);
  if (!(len > 0.0)) { p.error = "the slope arrow has no length"; return p; }
  const double ux = dx / len, uy = dy / len;
  p.a = slope * ux;
  p.b = slope * uy;
  p.c = tail_height - p.a * tail.x - p.b * tail.y;
  p.ok = true;
  return p;
}

SlopePlane SlopeFromArrow(P2 tail, P2 head, double tail_height, double head_height) {
  const double len = std::hypot(head.x - tail.x, head.y - tail.y);
  if (!(len > 0.0)) {
    SlopePlane p;
    p.error = "the slope arrow has no length";
    return p;
  }
  return SlopeFromArrowSlope(tail, head, tail_height, (head_height - tail_height) / len);
}

SlopePlane SlopeFromVertexHeights(const std::vector<P2>& pts, const std::vector<double>& h, double tolerance) {
  SlopePlane p;
  if (pts.size() < 3 || pts.size() != h.size()) { p.error = "at least three heights are needed, one per vertex"; return p; }
  // first non-collinear triple (0, 1, k)
  size_t k = 2;
  double det = 0;
  for (; k < pts.size(); ++k) {
    det = (pts[1].x - pts[0].x) * (pts[k].y - pts[0].y) - (pts[1].y - pts[0].y) * (pts[k].x - pts[0].x);
    if (std::fabs(det) > 1e-12) break;
  }
  if (k == pts.size()) { p.error = "the vertices are collinear in plan"; return p; }
  const double dz1 = h[1] - h[0], dz2 = h[k] - h[0];
  const double ex = pts[1].x - pts[0].x, ey = pts[1].y - pts[0].y, fx = pts[k].x - pts[0].x, fy = pts[k].y - pts[0].y;
  p.a = (dz1 * fy - dz2 * ey) / det;
  p.b = (ex * dz2 - fx * dz1) / det;
  p.c = h[0] - p.a * pts[0].x - p.b * pts[0].y;
  for (size_t i = 0; i < pts.size(); ++i)
    if (std::fabs(p.HeightAt(pts[i].x, pts[i].y) - h[i]) > tolerance) {
      p.ok = false;
      p.error = "the heights do not lie in one plane";
      return p;
    }
  p.ok = true;
  return p;
}

SlopePlane SlopeFromAxisPitch(P2 a, P2 b, double z0, double pitch_deg) {
  SlopePlane p;
  const double dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
  if (!(len > 0.0)) { p.error = "the axis has no length"; return p; }
  if (!(std::fabs(pitch_deg) < 90.0)) { p.error = "the pitch must be below 90 degrees"; return p; }
  const double nx = -dy / len, ny = dx / len, t = std::tan(Rad(pitch_deg));
  p.a = t * nx;
  p.b = t * ny;
  p.c = z0 - p.a * a.x - p.b * a.y;
  p.ok = true;
  return p;
}

SlopePlane SlopeFromEdgeAngle(P2 ea, P2 eb, double edge_height, double angle_deg, P2 inside) {
  const double dx = eb.x - ea.x, dy = eb.y - ea.y;
  const double side = dx * (inside.y - ea.y) - dy * (inside.x - ea.x);  // > 0: the interior is on the left of a -> b
  if (!(std::fabs(side) > 0.0)) {
    SlopePlane p;
    p.error = "the interior point lies on the edge line";
    return p;
  }
  return side > 0 ? SlopeFromAxisPitch(ea, eb, edge_height, angle_deg) : SlopeFromAxisPitch(eb, ea, edge_height, angle_deg);
}

double PolygonPlanArea(const std::vector<P2>& poly) {
  double s = 0;
  for (size_t i = 0; i < poly.size(); ++i) {
    const P2& a = poly[i];
    const P2& b = poly[(i + 1) % poly.size()];
    s += a.x * b.y - b.x * a.y;
  }
  return std::fabs(s) / 2.0;
}

double PolygonSurfaceArea(const std::vector<P2>& poly, const SlopePlane& plane) { return PolygonPlanArea(poly) * plane.AreaFactor(); }

// ---- exposed area ------------------------------------------------------------------------------------------------------
namespace {
bool Valid(const Rect& r) { return r.x1 > r.x0 && r.y1 > r.y0; }
}  // namespace

ExposedResult ExposedArea(const SurfaceFace& f) {
  ExposedResult r;
  if (!Valid(f.face)) return r;
  std::vector<Rect> cl;
  for (const Rect& c : f.covers) {
    if (!Valid(c)) return r;
    Rect q{std::max(c.x0, f.face.x0), std::max(c.y0, f.face.y0), std::min(c.x1, f.face.x1), std::min(c.y1, f.face.y1)};
    if (Valid(q)) cl.push_back(q);
  }
  std::vector<double> xs;
  for (const Rect& q : cl) {
    xs.push_back(q.x0);
    xs.push_back(q.x1);
  }
  std::sort(xs.begin(), xs.end());
  double covered = 0;
  for (size_t i = 0; i + 1 < xs.size(); ++i) {
    const double w = xs[i + 1] - xs[i];
    if (!(w > 0.0)) continue;
    std::vector<std::pair<double, double>> iv;
    for (const Rect& q : cl)
      if (q.x0 <= xs[i] && q.x1 >= xs[i + 1]) iv.push_back({q.y0, q.y1});
    std::sort(iv.begin(), iv.end());
    double len = 0, hi = 0;
    bool open = false;
    for (const auto& s : iv) {
      if (!open || s.first > hi) {
        len += s.second - s.first;
        hi = s.second;
        open = true;
      } else if (s.second > hi) {
        len += s.second - hi;
        hi = s.second;
      }
    }
    covered += w * len;
  }
  r.gross = (f.face.x1 - f.face.x0) * (f.face.y1 - f.face.y0);
  r.covered = covered;
  r.exposed = r.gross - covered;
  r.ok = true;
  return r;
}

std::vector<MaterialArea> ExposedByMaterial(const std::vector<SurfaceFace>& faces, bool* okOut) {
  std::vector<MaterialArea> out;
  if (okOut) *okOut = true;
  for (const SurfaceFace& f : faces) {
    const ExposedResult e = ExposedArea(f);
    if (!e.ok) {
      if (okOut) *okOut = false;
      return {};
    }
    auto it = std::find_if(out.begin(), out.end(), [&](const MaterialArea& m) { return m.material == f.material; });
    if (it == out.end()) {
      out.push_back({f.material, 0, 0});
      it = out.end() - 1;
    }
    it->gross += e.gross;
    it->exposed += e.exposed;
  }
  return out;
}

// ---- thermal transmittance -------------------------------------------------------------------------------------------
ThermalOutput ThermalFromSkins(const ThermalSpec& spec) {
  ThermalOutput o;
  if (spec.override_u && !(*spec.override_u > 0.0)) { o.error = "the manual U-value must be positive"; return o; }
  if (spec.skins.empty() && !spec.override_u) { o.error = "a structure needs at least one skin"; return o; }
  for (const ThermalSkin& s : spec.skins) {
    if (!(s.thickness > 0.0) || !(s.conductivity > 0.0) || s.density < 0.0 || s.heat_capacity < 0.0) { o.error = "each skin needs a positive thickness and conductivity"; return o; }
    o.r_layers += s.thickness / s.conductivity;
    o.areal_heat_capacity += s.density * s.heat_capacity * s.thickness;
    o.mass_per_area += s.density * s.thickness;
  }
  o.r_se = 0.04;
  o.r_si = spec.flow == HeatFlow::Horizontal ? 0.13 : (spec.flow == HeatFlow::Upward ? 0.10 : 0.17);
  if (spec.override_u) {
    o.u_value = *spec.override_u;
    o.r_total = 1.0 / o.u_value;
    o.overridden = true;
  } else {
    o.r_total = o.r_si + o.r_layers + o.r_se;
    o.u_value = 1.0 / o.r_total;
  }
  o.headline = spec.report_r ? o.r_total : o.u_value;
  o.ok = true;
  return o;
}

// ---- space volume ------------------------------------------------------------------------------------------------------
SpaceVolume ComputeSpaceVolume(const SpaceExtent& s) {
  SpaceVolume v;
  if (!(s.area >= 0.0)) return v;
  v.height = (s.upper_level + s.upper_offset) - (s.base_level + s.base_offset);
  if (!(v.height > 0.0)) return v;
  v.volume = s.area * v.height;
  v.ok = true;
  return v;
}

// ---- building height ---------------------------------------------------------------------------------------------------
BuildingHeight BuildingFromFloors(int floors, double floor_height) {
  BuildingHeight b;
  if (floors < 1 || !(floor_height > 0.0)) {
    b.floors = 0;
    b.floor_height = 0;
    b.height = 0;
    return b;
  }
  b.floors = floors;
  b.floor_height = floor_height;
  b.height = floors * floor_height;
  return b;
}

BuildingHeight BuildingFromHeight(double height, double floor_height) {
  BuildingHeight b;
  if (!(height > 0.0) || !(floor_height > 0.0)) {
    b.floors = 0;
    b.floor_height = 0;
    b.height = 0;
    return b;
  }
  b.floors = std::max(1, static_cast<int>(std::floor(height / floor_height + 0.5)));
  b.floor_height = height / b.floors;
  b.height = height;
  return b;
}

}  // namespace dino8::kernel::sq17
