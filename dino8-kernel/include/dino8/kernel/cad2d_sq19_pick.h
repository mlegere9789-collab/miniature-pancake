#pragma once

// SQ19 drafting: tracking and picking (header only, namespace dino8::kernel::cad2d::sq19).
//  * Object snap tracking from an acquired point: with "track orthogonally only" (POLARMODE bit 2 clear, the start) the paths are the four horizontal and vertical directions; with the bit
//    set every multiple of the polar increment POLARANG is a path. The cursor is carried onto the nearest path that lies within the tolerance.
//  * The selection cycling list: the objects whose outline passes within the aperture of a pick, and whether the list (SELECTIONCYCLING 2) or only the badge (1 or 2) is shown for them.
// Written from plane geometry.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq19 {

// The directions (degrees, 0 up to 360, increasing) along which object snap tracking runs from an acquired point.
inline std::vector<double> ObjectTrackAngles(const sv::Store& s) {
  std::vector<double> a;
  if ((static_cast<int>(s.Num("POLARMODE")) & 2) == 0) return {0, 90, 180, 270};
  const double inc = s.Num("POLARANG");
  for (int k = 0; k * inc < 360.0 - 1e-9; ++k) a.push_back(k * inc);
  return a;
}

// The cursor carried onto the nearest tracking path from `from` when the direction of the cursor is within `tolerance_deg` of it; the point is at the cursor's distance from `from`. A cursor on
// `from` has no direction. `angle_deg` is the path taken.
inline bool ObjectTrack(const sv::Store& s, P2 from, P2 cursor, double tolerance_deg, P2& out, double& angle_deg) {
  const double dx = cursor.x - from.x, dy = cursor.y - from.y;
  const double dist = std::hypot(dx, dy);
  if (!(dist > 0)) return false;
  double a = std::atan2(dy, dx) * 180.0 / 3.14159265358979323846;
  if (a < 0) a += 360.0;
  double best = 1e9, pick = 0;
  for (double t : ObjectTrackAngles(s)) {
    double d = std::fabs(a - t);
    d = std::min(d, 360.0 - d);
    if (d < best) { best = d; pick = t; }
  }
  if (best > tolerance_deg) return false;
  angle_deg = pick;
  const double r = pick * 3.14159265358979323846 / 180.0;
  out = {from.x + dist * std::cos(r), from.y + dist * std::sin(r)};
  return true;
}

// A pickable outline: a segment a-b, or a circle with centre a and radius r (b unused).
struct PickObject {
  int id = 0;
  bool circle = false;
  P2 a, b;
  double r = 0;
};
inline double OutlineDistance(const PickObject& o, P2 p) {
  if (o.circle) return std::fabs(Dist(o.a, p) - o.r);
  const double dx = o.b.x - o.a.x, dy = o.b.y - o.a.y;
  const double l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - o.a.x) * dx + (p.y - o.a.y) * dy) / l2 : 0;
  t = std::max(0.0, std::min(1.0, t));
  return Dist(p, {o.a.x + t * dx, o.a.y + t * dy});
}
struct CyclingResult {
  std::vector<int> hits;  // the objects under the pick, in the order of the drawing's list
  bool badge = false;     // the badge that tells there are several is shown
  bool list = false;      // the list of them is shown
};
// The objects whose outline lies within `aperture` (inclusive) of the pick; with two or more of them, SELECTIONCYCLING 1 shows the badge and 2 the badge and the list.
inline CyclingResult SelectionCycling(const sv::Store& s, const std::vector<PickObject>& objs, P2 pick, double aperture) {
  CyclingResult r;
  for (const PickObject& o : objs)
    if (OutlineDistance(o, pick) <= aperture) r.hits.push_back(o.id);
  if (r.hits.size() >= 2) {
    r.badge = sv::CyclingBadgeShown(s);
    r.list = sv::CyclingListShown(s);
  }
  return r;
}

}  // namespace dino8::kernel::cad2d::sq19
