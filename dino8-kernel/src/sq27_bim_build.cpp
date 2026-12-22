#include "dino8/kernel/sq27_bim_build.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <set>

namespace dino8::kernel::sq27 {

namespace {
constexpr double kPi = 3.14159265358979323846;
const double kNaN = std::numeric_limits<double>::quiet_NaN();
}  // namespace

AreaRebarResult PlaceAreaReinforcement(const AreaRebarSpec& s) {
  AreaRebarResult r;
  if (!(s.width > 0) || !(s.height > 0) || !(s.thickness > 0) || !(s.cover >= 0) || !(s.density > 0)) {
    r.error = "size, thickness, cover or density is not usable";
    return r;
  }
  if (s.major_direction_degrees != 0 && s.major_direction_degrees != 90) {
    r.error = "the major direction must be 0 or 90 degrees";
    return r;
  }
  if (s.layers.empty()) {
    r.error = "no layers";
    return r;
  }
  if (s.width - 2.0 * s.cover < 0 || s.height - 2.0 * s.cover < 0) {
    r.error = "the cover leaves no room";
    return r;
  }
  double next_center[2] = {s.cover, s.cover};     // [0] near face, [1] far face: where the next centre would sit without its own half diameter
  double prev_half[2] = {0, 0};
  double extent[2] = {0, 0};
  for (const RebarLayerSpec& l : s.layers) {
    if (!(l.diameter > 0) || !(l.spacing > 0)) {
      r.error = "diameter and spacing must be positive";
      r.layers.clear();
      r.total_mass = 0;
      return r;
    }
    const int f = l.near_face ? 0 : 1;
    const double half = l.diameter / 2.0;
    const double depth = next_center[f] + half;
    next_center[f] = depth + half;
    prev_half[f] = half;
    extent[f] = depth + half;
    // across the bars the region has `span`, along them `along`
    const bool major_along_x = s.major_direction_degrees == 0;
    const bool along_x = l.major ? major_along_x : !major_along_x;
    const double span = along_x ? s.height : s.width;
    const double along = along_x ? s.width : s.height;
    RebarLayerResult lr;
    lr.along_x = along_x;
    lr.count = static_cast<int>(std::floor((span - 2.0 * s.cover) / l.spacing + 1e-9)) + 1;
    lr.bar_length = along - 2.0 * s.cover;
    lr.total_length = lr.count * lr.bar_length;
    lr.mass = lr.total_length * kPi * l.diameter * l.diameter / 4.0 * s.density;
    lr.depth = depth;
    lr.z_from_near = l.near_face ? depth : s.thickness - depth;
    r.total_mass += lr.mass;
    r.layers.push_back(lr);
  }
  (void)prev_half;
  if (extent[0] + extent[1] > s.thickness) {
    r.error = "the layers of the two faces overlap";
    r.layers.clear();
    r.total_mass = 0;
    return r;
  }
  r.ok = true;
  return r;
}

double LayerThicknessAt(const RoofLayerSpec& layer, double s) {
  if (!(s >= 0.0)) return kNaN;
  const double t = layer.thickness + layer.taper * s;
  return t < 0.0 ? kNaN : t;
}

double RoofThicknessAt(const RoofTypeSpec& type, double s) {
  double sum = 0;
  for (const RoofLayerSpec& l : type.layers) sum += LayerThicknessAt(l, s);
  return sum;
}

double LayerVolume(const RoofLayerSpec& layer, double width, double run) {
  if (!(width >= 0.0) || !(run > 0.0)) return kNaN;
  if (std::isnan(LayerThicknessAt(layer, run)) || layer.thickness < 0.0) return kNaN;
  return width * (layer.thickness * run + layer.taper * run * run / 2.0);
}

std::vector<std::string> FillsAtDetail(const RoofTypeSpec& type, DetailLevel level) {
  std::vector<std::string> out;
  if (level == DetailLevel::Coarse) {
    out.push_back(type.coarse_fill);
    return out;
  }
  for (const RoofLayerSpec& l : type.layers) out.push_back(l.fill);
  return out;
}

EdgeSection RoofEdgeSection(double pitch_degrees, double thickness, double overhang, EdgeCut cut, double custom_degrees) {
  EdgeSection r;
  if (!(pitch_degrees >= 0.0) || !(pitch_degrees < 90.0) || !(thickness > 0.0) || !(overhang >= 0.0)) {
    r.error = "pitch, thickness or overhang is out of range";
    return r;
  }
  const double a = pitch_degrees * kPi / 180.0;
  const double ca = std::cos(a), sa = std::sin(a);
  r.tx = overhang;
  r.tz = -overhang * sa / ca;
  // the underside: points (x, z) with z = -x tan(a) - t / cos(a)
  const double drop = thickness / ca;
  double face_deg = 0;
  switch (cut) {
    case EdgeCut::Vertical: face_deg = 90.0; break;
    case EdgeCut::Perpendicular: face_deg = 90.0 - pitch_degrees; break;   // the plane normal (sin a, cos a) makes 90 - a with the horizontal
    case EdgeCut::Horizontal: face_deg = 0.0; break;
    case EdgeCut::Custom:
      if (!(custom_degrees >= 0.0) || !(custom_degrees < 180.0)) {
        r.error = "the custom angle is outside 0 .. 180 degrees";
        return r;
      }
      face_deg = custom_degrees;
      break;
  }
  // The end face is the line through T with direction (cos f, sin f). It meets the underside z = -x tan(a) - drop at parameter u:
  // tz + u sin f = -(tx + u cos f) tan(a) - drop  ->  u (sin f + cos f tan a) = -drop - tz - tx tan a = -drop.
  const double f = face_deg * kPi / 180.0;
  const double denom = std::sin(f) + std::cos(f) * sa / ca;     // = sin(f + a) / cos(a), zero when the face is parallel to the roof plane
  if (std::fabs(std::sin(f + a)) < 1e-8) {
    r.error = "the end face is parallel to the roof plane";
    return r;
  }
  const double u = -drop / denom;
  r.bx = r.tx + u * std::cos(f);
  r.bz = r.tz + u * std::sin(f);
  r.face_length = std::fabs(u);
  r.face_angle_degrees = face_deg;
  r.ok = true;
  return r;
}

std::vector<EdgeSetting> ResolveEdgeSettings(const std::vector<int>& plane_of_edge, double roof_overhang, const EdgeChoice& roof_cut, const std::vector<PlaneOverhang>& plane_overhangs,
                                             const std::vector<EdgeOverride>& edge_overrides) {
  std::vector<EdgeSetting> out;
  if (roof_overhang < 0.0) return out;
  std::set<int> planes;
  for (int p : plane_of_edge) {
    if (p < 0) return out;
    planes.insert(p);
  }
  std::map<int, double> by_plane;
  for (const PlaneOverhang& po : plane_overhangs) {
    if (po.overhang < 0.0 || !planes.count(po.plane) || by_plane.count(po.plane)) return out;
    by_plane[po.plane] = po.overhang;
  }
  std::map<int, EdgeChoice> by_edge;
  for (const EdgeOverride& eo : edge_overrides) {
    if (eo.edge < 0 || eo.edge >= static_cast<int>(plane_of_edge.size()) || by_edge.count(eo.edge)) return out;
    by_edge[eo.edge] = eo.choice;
  }
  for (size_t e = 0; e < plane_of_edge.size(); ++e) {
    EdgeSetting s;
    const auto po = by_plane.find(plane_of_edge[e]);
    s.overhang = po != by_plane.end() ? po->second : roof_overhang;
    const auto eo = by_edge.find(static_cast<int>(e));
    const EdgeChoice& c = eo != by_edge.end() ? eo->second : roof_cut;
    s.cut = c.cut;
    s.custom_degrees = c.custom_degrees;
    out.push_back(s);
  }
  return out;
}

}  // namespace dino8::kernel::sq27
