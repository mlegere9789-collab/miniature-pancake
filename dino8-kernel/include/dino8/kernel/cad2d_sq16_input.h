#pragma once

// SQ16 drafting: typed and tracked points (header only, namespace dino8::kernel::cad2d::sq16).
//  * ParsePolarEntry: a point typed as "distance<angle", absolute from the origin or, with a leading "@", relative to the last point;
//  * PolarTrack: the cursor snapped to the nearest polar tracking direction (a multiple of POLARANG) when it is close enough to one;
//  * OverrideSnapWithOptions: object snaps with OSOPTIONS (hatches are ignored when bit 1 is set) and OSNAPNODELEGACY (the node snap finds multiline text when it is 1).

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_geom.h"
#include "dino8/kernel/cad2d_sq14_snap.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq16 {

// A polar point "distance<angle" (blanks round the parts allowed): the point at that distance from the origin, or from `last` when the text starts with "@", in the direction of the angle. The
// angle is typed as any angle of the prompt (the units, base direction and sense of the drawing's DrawingUnits apply); a negative distance goes the opposite way; a distance of zero is the base
// point. False, and `out` left alone, for anything else: no "<", no distance or angle, more than one "<", a distance that is not a number, an angle that is not an angle, or a distance that is not finite.
inline bool ParsePolarEntry(const std::string& text, P2 last, const DrawingUnits& units, P2& out) {
  std::string t = sv::Trim(text);
  bool relative = false;
  if (!t.empty() && t[0] == '@') {
    relative = true;
    t = sv::Trim(t.substr(1));
  }
  const size_t lt = t.find('<');
  if (lt == std::string::npos || t.find('<', lt + 1) != std::string::npos) return false;
  double dist = 0, ang = 0;
  if (!sv::ParseReal(t.substr(0, lt), dist)) return false;
  if (!sq11::ParseAngleInput(sv::Trim(t.substr(lt + 1)), units, ang)) return false;
  const P2 o = relative ? last : P2{0, 0};
  out = {o.x + dist * std::cos(ang), o.y + dist * std::sin(ang)};
  return true;
}

// Polar tracking about `base`: when the direction of the cursor is within `tolerance_deg` of a multiple of the increment POLARANG (counter-clockwise from the X axis, the ends of the circle
// joined), the tracked point is on that direction at the distance of the cursor from the base and `angle_deg` is that multiple (0 to under 360). A cursor on the base has no direction.
inline bool PolarTrack(const sv::Store& s, P2 base, P2 cursor, double tolerance_deg, P2& snapped, double& angle_deg) {
  const double inc = s.Num("POLARANG");
  const double dx = cursor.x - base.x, dy = cursor.y - base.y;
  const double dist = std::hypot(dx, dy);
  if (!(dist > 0) || !(inc > 0)) return false;
  double a = std::atan2(dy, dx) * 180.0 / 3.14159265358979323846;
  if (a < 0) a += 360.0;
  const double k = std::floor(a / inc + 0.5);
  const double target = k * inc;
  if (std::fabs(a - target) > tolerance_deg) return false;
  angle_deg = std::fmod(target, 360.0);
  const double r = angle_deg * 3.14159265358979323846 / 180.0;
  snapped = {base.x + dist * std::cos(r), base.y + dist * std::sin(r)};
  return true;
}

// Objects the object snaps know besides those of the SnapScene: the boundary segments of hatches and the insertion points of multiline text.
struct SnapExtras {
  std::vector<sq14::SnapSeg> hatch_segs;
  std::vector<P2> mtext_points;
};
// The typed override list for a pick, with the options of the variables: hatch boundaries take part unless OSOPTIONS has bit 1; multiline text insertion points are nodes only when OSNAPNODELEGACY is 1.
inline bool OverrideSnapWithOptions(const sv::Store& s, const std::string& keywords, const sq14::SnapScene& scene, const SnapExtras& extras, P2 pick, P2 base, double aperture, P2& out) {
  sq14::SnapScene sc = scene;
  if ((static_cast<int>(s.Num("OSOPTIONS")) & 1) == 0)
    for (const sq14::SnapSeg& h : extras.hatch_segs) sc.segs.push_back(h);
  if (s.Num("OSNAPNODELEGACY") != 0)
    for (const P2& m : extras.mtext_points) sc.nodes.push_back(m);
  return sq14::OverrideSnap(keywords, sc, pick, base, aperture, out);
}

}  // namespace dino8::kernel::cad2d::sq16
