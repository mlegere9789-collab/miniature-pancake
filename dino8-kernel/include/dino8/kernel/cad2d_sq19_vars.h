#pragma once

// SQ19 drafting: behaviour of system variables (header only, namespace dino8::kernel::cad2d::sq19).
//  * TSTACKSIZE: the height of stacked fractions as a percent of the height of the text they belong to;
//  * POLARDIST: the distance steps of polar snap (a tracked point lies at a whole multiple of the distance from its base);
//  * GRIPCOLOR and GRIPHOT: the colour index of a grip, unselected and selected;
//  * PEDITACCEPT: whether PEDIT first asks before it turns a line, arc or other object into a polyline.
// Written from plain arithmetic.

#include <cmath>

#include "dino8/kernel/cad2d_sq16_input.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq19 {

// The height of the numerator and denominator of a stacked fraction in text of height `text_height`: TSTACKSIZE percent of it.
inline double StackedFractionHeight(const sv::Store& s, double text_height) {
  const double percent = s.Num("TSTACKSIZE");
  return text_height * percent / 100.0;
}

// Polar snap about `base`: the cursor is tracked as PolarTrack does (the increment POLARANG, `tolerance_deg` of play); when the snap is polar and POLARDIST is above
// zero the tracked distance from the base is then rounded to the nearest multiple of POLARDIST (a half goes up). With POLARDIST 0, or with the snap not polar, the
// tracked point keeps the distance of the cursor.
inline bool PolarSnapPoint(const sv::Store& s, bool polar_snap_on, P2 base, P2 cursor, double tolerance_deg, P2& out, double& angle_deg) {
  P2 tracked;
  if (!sq16::PolarTrack(s, base, cursor, tolerance_deg, tracked, angle_deg)) return false;
  const double step = s.Num("POLARDIST");
  double d = std::hypot(tracked.x - base.x, tracked.y - base.y);
  if (polar_snap_on && step > 0) d = std::floor(d / step + 0.5) * step;
  const double r = angle_deg * 3.14159265358979323846 / 180.0;
  out = {base.x + d * std::cos(r), base.y + d * std::sin(r)};
  return true;
}

// The colour index a grip is drawn in: GRIPHOT when it is selected, GRIPCOLOR when it is not.
inline int GripColorIndex(const sv::Store& s, bool selected) {
  if (selected) return static_cast<int>(s.Num("GRIPHOT"));
  return static_cast<int>(s.Num("GRIPCOLOR"));
}

// Whether PEDIT asks "convert to polyline?" for the picked object: only for an object that is not already a polyline, and only while PEDITACCEPT is 0.
// With PEDITACCEPT 1 such an object is converted at once, without the question (`converts_silently`).
struct PeditStart {
  bool ask = false;
  bool converts_silently = false;
};
inline PeditStart PeditConvertPrompt(const sv::Store& s, bool is_polyline) {
  PeditStart r;
  if (!is_polyline) {
    r.ask = s.Num("PEDITACCEPT") == 0;
    r.converts_silently = !r.ask;
  }
  return r;
}

}  // namespace dino8::kernel::cad2d::sq19
