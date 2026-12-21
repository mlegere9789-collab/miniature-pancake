#pragma once

// SQ16 drafting: behaviour of system variables (header only, namespace dino8::kernel::cad2d::sq16).
//  * HPOBJWARNING: how many boundary objects a hatch may be built from before the user is warned;
//  * ARRAYTYPE: the kind of array the quick array command makes;
//  * GFANG: the direction of a linear gradient fill;
//  * SSMPOLLTIME: how often the sheet-set status is refreshed.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/cad2d_sq14_vars.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq16 {

// A hatch built from `boundary_objects` objects warns the user when that number is larger than HPOBJWARNING (equal to it does not warn).
inline bool HatchBoundaryWarns(const sv::Store& s, long long boundary_objects) { return static_cast<double>(boundary_objects) > s.Num("HPOBJWARNING"); }

// The quick array makes the kind ARRAYTYPE names: 0 rectangular, 1 path, 2 polar.
inline bool DefaultArrayKind(const sv::Store& s, sq14::ArrayObject::Kind& out) {
  switch (static_cast<int>(s.Num("ARRAYTYPE"))) {
    case 0: out = sq14::ArrayObject::Rect; return true;
    case 1: out = sq14::ArrayObject::Path; return true;
    case 2: out = sq14::ArrayObject::Polar; return true;
    default: return false;
  }
}

// A linear gradient over the box lo..hi runs in the direction GFANG (degrees counter-clockwise from the X axis). Its parameter is 0 at the edge or corner of the box
// that lies furthest back along that direction and 1 at the one furthest forward, and changes in proportion to the distance along the direction between them.
inline double GradientParameter(const sv::Store& s, P2 p, P2 lo, P2 hi) {
  const double a = s.Num("GFANG") * 3.14159265358979323846 / 180.0;
  const double dx = std::cos(a), dy = std::sin(a);
  const double span = (hi.x - lo.x) * std::fabs(dx) + (hi.y - lo.y) * std::fabs(dy);  // length of the box along the direction
  if (!(span > 0)) return 0.5;
  const double along = (p.x - 0.5 * (lo.x + hi.x)) * dx + (p.y - 0.5 * (lo.y + hi.y)) * dy;
  return std::min(1.0, std::max(0.0, 0.5 + along / span));
}

// The sheet-set status is due for a refresh when SSMPOLLTIME seconds or more have passed since the last one.
inline bool SheetSetPollDue(const sv::Store& s, double seconds_since_last) { return seconds_since_last >= s.Num("SSMPOLLTIME"); }

}  // namespace dino8::kernel::cad2d::sq16
