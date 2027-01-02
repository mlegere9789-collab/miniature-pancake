#pragma once

// SQ12 drafting, modify and annotate (header only, namespace dino8::kernel::cad2d::sq12):
//  * fillet and chamfer of two lines;
//  * the scale, stretch and flip actions of a dynamic block;
//  * TORIENT (text orientation);
//  * the report of a viewport scale as a ratio and as an architectural, engineering or plain scale;
//  * a linear dimension whose dimension line is rotated against the UCS.
// Written from plane geometry and from the stated behaviour of each feature; no vendor code or text.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq12 {

namespace mdetail {
inline P2 Sub(P2 a, P2 b) { return {a.x - b.x, a.y - b.y}; }
inline P2 Add(P2 a, P2 b) { return {a.x + b.x, a.y + b.y}; }
inline P2 Mul(double k, P2 a) { return {k * a.x, k * a.y}; }
inline double Dot2(P2 a, P2 b) { return a.x * b.x + a.y * b.y; }
inline double Cross2(P2 a, P2 b) { return a.x * b.y - a.y * b.x; }
inline double Norm(P2 a) { return std::hypot(a.x, a.y); }
// Intersection of the infinite lines a0-a1 and b0-b1.
inline bool Meet(P2 a0, P2 a1, P2 b0, P2 b1, P2& out) {
  const P2 da = Sub(a1, a0), db = Sub(b1, b0);
  const double den = Cross2(da, db);
  if (std::fabs(den) < 1e-12 * Norm(da) * Norm(db) || Norm(da) == 0 || Norm(db) == 0) return false;
  const double t = Cross2(Sub(b0, a0), db) / den;
  out = Add(a0, Mul(t, da));
  return true;
}
}  // namespace mdetail

// ===========================================================================================================================
// Fillet and chamfer of two lines. The lines are cut where they cross; each line keeps the part on the side of the point where it was
// picked, and that part ends at the tangent point of the fillet arc (or at an end of the chamfer line), so a line that was too short is
// extended and a line that was too long is trimmed. The picks decide which of the four corners of the two lines is used.
struct CornerResult {
  bool ok = false;
  std::string error;
  P2 corner;                  // where the two lines cross
  P2 a_end, b_end;            // the new end of each line at the corner (a tangent point or an end of the chamfer line)
  P2 a_far, b_far;            // the end of each line that is kept unchanged
  P2 centre;                  // fillet: the arc centre
  double radius = 0;          // fillet radius
  double arc_start_deg = 0;   // fillet: the arc runs counter-clockwise from this angle ...
  double arc_sweep_deg = 0;   // ... through this many degrees (0 for a sharp corner)
  double chamfer_a = 0, chamfer_b = 0, chamfer_len = 0;  // chamfer: the distances along the lines and the length of the chamfer line
};
namespace mdetail {
// Common part: the crossing point, the directions from the crossing towards the picked parts, the kept far ends and the angle between.
struct Corner {
  bool ok = false;
  std::string error;
  P2 x, ua, ub, far_a, far_b;
  double theta = 0;  // the angle between ua and ub, 0 < theta < pi
  double rem_a = 0, rem_b = 0;  // the lengths of the kept parts from the crossing point
};
inline Corner FindCorner(P2 a0, P2 a1, P2 b0, P2 b1, P2 pick_a, P2 pick_b) {
  Corner c;
  if (!Meet(a0, a1, b0, b1, c.x)) { c.error = "the lines are parallel"; return c; }
  auto side = [&](P2 e0, P2 e1, P2 pick, P2& u, P2& far_end, double& rem) {
    P2 d = Sub(e1, e0);
    d = Mul(1.0 / Norm(d), d);
    const double s = Dot2(Sub(pick, c.x), d);
    if (std::fabs(s) < 1e-12) return false;
    u = s > 0 ? d : Mul(-1.0, d);
    const double r0 = Dot2(Sub(e0, c.x), u), r1 = Dot2(Sub(e1, c.x), u);
    far_end = r0 > r1 ? e0 : e1;
    rem = std::max(r0, r1);
    return true;
  };
  if (!side(a0, a1, pick_a, c.ua, c.far_a, c.rem_a) || !side(b0, b1, pick_b, c.ub, c.far_b, c.rem_b)) { c.error = "a pick is on the crossing point"; return c; }
  c.theta = std::atan2(std::fabs(Cross2(c.ua, c.ub)), Dot2(c.ua, c.ub));
  if (c.theta < 1e-9 || c.theta > kPi - 1e-9) { c.error = "the picked parts point the same way or the opposite way"; return c; }
  c.ok = true;
  return c;
}
}  // namespace mdetail
inline CornerResult FilletLines(P2 a0, P2 a1, P2 b0, P2 b1, double radius, P2 pick_a, P2 pick_b) {
  CornerResult r;
  if (!(radius >= 0) || !std::isfinite(radius)) { r.error = "the radius must not be negative"; return r; }
  const mdetail::Corner c = mdetail::FindCorner(a0, a1, b0, b1, pick_a, pick_b);
  if (!c.ok) { r.error = c.error; return r; }
  r.corner = c.x;
  r.a_far = c.far_a;
  r.b_far = c.far_b;
  r.radius = radius;
  const double t = radius == 0 ? 0.0 : radius / std::tan(c.theta / 2);
  if (c.rem_a - t < 1e-9 || c.rem_b - t < 1e-9) { r.error = "the radius is too large for the lines"; return r; }
  r.a_end = mdetail::Add(c.x, mdetail::Mul(t, c.ua));
  r.b_end = mdetail::Add(c.x, mdetail::Mul(t, c.ub));
  if (radius > 0) {
    const P2 bis = mdetail::Add(c.ua, c.ub);
    r.centre = mdetail::Add(c.x, mdetail::Mul(radius / std::sin(c.theta / 2) / mdetail::Norm(bis), bis));
    const P2 ra = mdetail::Sub(r.a_end, r.centre), rb = mdetail::Sub(r.b_end, r.centre);
    const bool ccw = mdetail::Cross2(ra, rb) > 0;
    const P2 s = ccw ? ra : rb;
    r.arc_start_deg = std::atan2(s.y, s.x) * 180.0 / kPi;
    if (r.arc_start_deg < 0) r.arc_start_deg += 360.0;
    if (r.arc_start_deg >= 360.0 - 1e-9) r.arc_start_deg = 0;
    r.arc_sweep_deg = 180.0 - c.theta * 180.0 / kPi;
  } else {
    r.centre = c.x;
  }
  r.ok = true;
  return r;
}
// Chamfer by two distances: `d1` along the first line and `d2` along the second, both measured from where the lines cross.
inline CornerResult ChamferLinesDistances(P2 a0, P2 a1, P2 b0, P2 b1, double d1, double d2, P2 pick_a, P2 pick_b) {
  CornerResult r;
  if (!(d1 >= 0) || !(d2 >= 0) || !std::isfinite(d1) || !std::isfinite(d2)) { r.error = "a distance must not be negative"; return r; }
  const mdetail::Corner c = mdetail::FindCorner(a0, a1, b0, b1, pick_a, pick_b);
  if (!c.ok) { r.error = c.error; return r; }
  if (c.rem_a - d1 < 1e-9 || c.rem_b - d2 < 1e-9) { r.error = "a distance is too large for the lines"; return r; }
  r.corner = c.x;
  r.a_far = c.far_a;
  r.b_far = c.far_b;
  r.a_end = mdetail::Add(c.x, mdetail::Mul(d1, c.ua));
  r.b_end = mdetail::Add(c.x, mdetail::Mul(d2, c.ub));
  r.chamfer_a = d1;
  r.chamfer_b = d2;
  r.chamfer_len = mdetail::Norm(mdetail::Sub(r.a_end, r.b_end));
  r.ok = true;
  return r;
}
// Chamfer by a distance along the first line and the angle that the chamfer line makes with the first line (0 < angle < 180 degrees).
// The distance along the second line follows from the triangle corner - first end - second end: d2 = d1 sin(angle) / sin(theta + angle),
// theta being the angle between the two picked parts.
inline CornerResult ChamferLinesDistanceAngle(P2 a0, P2 a1, P2 b0, P2 b1, double d1, double angle_deg, P2 pick_a, P2 pick_b) {
  CornerResult r;
  if (!(angle_deg > 0) || !(angle_deg < 180)) { r.error = "the angle must be between 0 and 180 degrees"; return r; }
  const mdetail::Corner c = mdetail::FindCorner(a0, a1, b0, b1, pick_a, pick_b);
  if (!c.ok) { r.error = c.error; return r; }
  const double al = angle_deg * kPi / 180.0;
  const double sn = std::sin(c.theta + al);
  if (sn < 1e-9) { r.error = "the chamfer line does not meet the second line"; return r; }
  return ChamferLinesDistances(a0, a1, b0, b1, d1, d1 * std::sin(al) / sn, pick_a, pick_b);
}

// The chamfer command with the current settings: CHAMMODE 0 uses the two distances CHAMFERA and CHAMFERB, CHAMMODE 1 the length CHAMFERC along
// the first line and the angle CHAMFERD (degrees from the first line).
inline CornerResult ChamferLinesWithSettings(const sv::Store& s, P2 a0, P2 a1, P2 b0, P2 b1, P2 pick_a, P2 pick_b) {
  if (s.Num("CHAMMODE") == 0) return ChamferLinesDistances(a0, a1, b0, b1, s.Num("CHAMFERA"), s.Num("CHAMFERB"), pick_a, pick_b);
  return ChamferLinesDistanceAngle(a0, a1, b0, b1, s.Num("CHAMFERC"), s.Num("CHAMFERD"), pick_a, pick_b);
}

// ===========================================================================================================================
// Dynamic block actions. The points are those of the objects in the action's selection set.
// Scale action, linear or polar parameter: the part of every point's offset from the base point that lies along the parameter direction
// (angle `dir_deg`) is multiplied by new_value / old_value; the part across the direction is kept. Refused for a value that is not positive.
inline bool ScaleActionAlong(std::vector<V3>& pts, V3 base, double dir_deg, double old_value, double new_value) {
  if (!(old_value > 0) || !(new_value > 0)) return false;
  const double a = dir_deg * kPi / 180.0, ux = std::cos(a), uy = std::sin(a), f = new_value / old_value;
  for (V3& p : pts) {
    const double ox = p.x - base.x, oy = p.y - base.y;
    const double along = ox * ux + oy * uy;
    const double dx = (f - 1.0) * along * ux, dy = (f - 1.0) * along * uy;
    p.x += dx;
    p.y += dy;
  }
  return true;
}
// Scale action, XY parameter: X offsets from the base point are multiplied by new_x / old_x and Y offsets by new_y / old_y; Z is kept.
inline bool ScaleActionXY(std::vector<V3>& pts, V3 base, double old_x, double old_y, double new_x, double new_y) {
  if (!(old_x > 0) || !(old_y > 0) || !(new_x > 0) || !(new_y > 0)) return false;
  for (V3& p : pts) {
    p.x = base.x + (p.x - base.x) * new_x / old_x;
    p.y = base.y + (p.y - base.y) * new_y / old_y;
  }
  return true;
}
// Stretch action. The displacement comes from the parameter: a point parameter moved from p_old to p_new gives the vector between them;
// a linear or polar parameter whose value changed from old_value to new_value gives (new - old) along its direction; an XY parameter gives
// the X and Y change only. Every point of the selected objects inside the stretch frame (corners included) moves by the displacement and
// the other points stay, so an object wholly inside the frame moves and one crossing it stretches.
struct StretchFrame {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
inline V3 StretchDisplacementPoint(V3 p_old, V3 p_new) { return p_new - p_old; }
inline V3 StretchDisplacementAlong(double dir_deg, double old_value, double new_value) {
  const double a = dir_deg * kPi / 180.0;
  return {(new_value - old_value) * std::cos(a), (new_value - old_value) * std::sin(a), 0};
}
inline V3 StretchDisplacementXY(V3 p_old, V3 p_new) { return {p_new.x - p_old.x, p_new.y - p_old.y, 0}; }
struct StretchObject {
  std::vector<V3> pts;
  bool selected = true;
};
inline void StretchAction(std::vector<StretchObject>& objs, const StretchFrame& f, V3 d) {
  const double lx = std::min(f.x0, f.x1), hx = std::max(f.x0, f.x1), ly = std::min(f.y0, f.y1), hy = std::max(f.y0, f.y1);
  for (StretchObject& o : objs) {
    if (!o.selected) continue;
    for (V3& p : o.pts)
      if (p.x >= lx && p.x <= hx && p.y >= ly && p.y <= hy) p = p + d;
  }
}
// Flip action: a flip parameter has two states, 0 (as drawn) and 1 (mirrored). Going from one state to the other mirrors the points of
// the selection set across the reflection line through a and b (in the XY plane, Z kept); staying in a state changes nothing. Refused
// when the line has no length.
inline bool FlipAction(std::vector<V3>& pts, P2 a, P2 b, int old_state, int new_state) {
  if ((old_state != 0 && old_state != 1) || (new_state != 0 && new_state != 1)) return false;
  const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
  if (len2 == 0) return false;
  if (old_state == new_state) return true;
  for (V3& p : pts) {
    const double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2;
    const double fx = a.x + t * dx, fy = a.y + t * dy;
    p.x = 2 * fx - p.x;
    p.y = 2 * fy - p.y;
  }
  return true;
}

// ===========================================================================================================================
// TORIENT. Text is turned about the middle of its box, so the middle stays where it is. "Readable" mode turns text that would read upside
// down by 180 degrees: drawn text reads from the bottom or from the right, so a rotation above 90 up to and including 270 degrees is
// turned by 180 degrees and any other rotation is kept. "Absolute" mode sets the rotation to the given angle.
inline P2 TextMiddle(const TextEntity& t) {
  const double r = t.rot_deg * kPi / 180.0, c = std::cos(r), s = std::sin(r);
  const double ox = (0.5 - t.just_h / 2.0) * t.width, oy = (0.5 - t.just_v / 2.0) * t.height;
  return {t.ins.x + c * ox - s * oy, t.ins.y + s * ox + c * oy};
}
inline void TorientTo(TextEntity& t, double new_deg) {
  const P2 mid = TextMiddle(t);
  double a = std::fmod(new_deg, 360.0);
  if (a < 0) a += 360.0;
  const double r = a * kPi / 180.0, c = std::cos(r), s = std::sin(r);
  const double ox = (0.5 - t.just_h / 2.0) * t.width, oy = (0.5 - t.just_v / 2.0) * t.height;
  t.ins = {mid.x - (c * ox - s * oy), mid.y - (s * ox + c * oy)};
  t.rot_deg = a;
}
inline double ReadableRotation(double deg) {
  double a = std::fmod(deg, 360.0);
  if (a < 0) a += 360.0;
  return (a > 90.0 && a <= 270.0) ? std::fmod(a + 180.0, 360.0) : a;
}
inline void TorientReadable(std::vector<TextEntity>& items) {
  for (TextEntity& t : items) TorientTo(t, ReadableRotation(t.rot_deg));
}
inline void TorientAbsolute(std::vector<TextEntity>& items, double deg) {
  for (TextEntity& t : items) TorientTo(t, deg);
}

// ===========================================================================================================================
// Viewport scale report. The scale of a viewport is the paper length that stands for one unit of model length (1/48 for a drawing at
// 1/4 inch to the foot). The ratio is written paper:model with the smaller side 1 ("1:48", "2:1"). Units decide the second text:
// architectural (lunits 4): paper inches for one foot of model as a fraction of an inch with denominator up to 64, "1/4\" = 1'-0\"";
// engineering (lunits 3): one paper inch stands for N feet, "1\" = 20'"; any other unit format: the ratio again. An architectural
// scale that is not a multiple of 1/64 inch per foot is given as the ratio.
enum class ScaleUnits { Plain, Architectural, Engineering };
inline ScaleUnits ScaleUnitsFromLunits(int lunits) { return lunits == 4 ? ScaleUnits::Architectural : lunits == 3 ? ScaleUnits::Engineering : ScaleUnits::Plain; }
struct ScaleReport {
  bool ok = false;
  std::string error, ratio, text;
};
namespace mdetail {
inline std::string Trim6(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.6f", v);
  std::string s = b;
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}
}  // namespace mdetail
inline ScaleReport ViewportScaleText(double z, ScaleUnits u) {
  ScaleReport r;
  if (!(z > 0) || !std::isfinite(z)) { r.error = "the scale must be positive"; return r; }
  r.ratio = z <= 1.0 ? "1:" + mdetail::Trim6(1.0 / z) : mdetail::Trim6(z) + ":1";
  r.text = r.ratio;
  if (u == ScaleUnits::Architectural) {
    const double sixty4 = 12.0 * z * 64.0;
    const long long k = std::llround(sixty4);
    if (std::fabs(sixty4 - static_cast<double>(k)) < 1e-6 && k > 0) {
      long long num = k, den = 64;
      while (num % 2 == 0 && den > 1) { num /= 2; den /= 2; }
      const long long whole = num / den, rest = num % den;
      std::string p;
      if (whole > 0) p = std::to_string(whole);
      if (rest > 0) p += std::string(p.empty() ? "" : " ") + std::to_string(rest) + "/" + std::to_string(den);
      r.text = p + "\" = 1'-0\"";
    }
  } else if (u == ScaleUnits::Engineering) {
    r.text = "1\" = " + mdetail::Trim6(1.0 / (12.0 * z)) + "'";
  }
  r.ok = true;
  return r;
}
// The scale of the viewport the report is about. In paper space the user chooses a layout viewport (an index into the list); in a layout
// viewport that is active the report is about that viewport. A missing or out-of-range index gives no report.
inline ScaleReport ReportViewportScale(const std::vector<double>& vp_scales, bool paper_space, int active, int chosen, ScaleUnits u) {
  const int idx = paper_space ? chosen : active;
  if (idx < 0 || static_cast<size_t>(idx) >= vp_scales.size()) {
    ScaleReport r;
    r.error = "no viewport";
    return r;
  }
  return ViewportScaleText(vp_scales[static_cast<size_t>(idx)], u);
}

// ===========================================================================================================================
// Rotated linear dimension. The dimension line runs at `angle` from the UCS X axis (default 0). The two extension line origins come from
// two points or from the end points of a picked line. It measures the distance between the origins projected on the dimension direction;
// the dimension line passes through the placement point and each extension line runs from its origin to the dimension line at a right
// angle to it. The text is the measurement with `decimals` places unless replaced; "<>" in a replacement stands for the measurement.
// Undo takes back the last Angle or Text option.
struct RotatedDimResult {
  bool ok = false;
  std::string error;
  double measured = 0, direction_deg = 0;  // direction of the dimension line in the drawing
  P2 foot0, foot1;                         // where the extension lines meet the dimension line
  std::string text;
};
class RotatedDimension {
 public:
  RotatedDimension(const Ucs2& ucs, P2 o0, P2 o1) : ucs_(ucs), o0_(o0), o1_(o1) {}
  static RotatedDimension FromLine(const Ucs2& ucs, P2 line_start, P2 line_end) { return RotatedDimension(ucs, line_start, line_end); }
  void SetAngle(double deg) {
    undo_.push_back({angle_, text_, has_text_});
    angle_ = deg;
  }
  void SetText(const std::string& t) {
    undo_.push_back({angle_, text_, has_text_});
    text_ = t;
    has_text_ = true;
  }
  bool Undo() {
    if (undo_.empty()) return false;
    angle_ = undo_.back().angle;
    text_ = undo_.back().text;
    has_text_ = undo_.back().has_text;
    undo_.pop_back();
    return true;
  }
  RotatedDimResult Place(P2 at, int decimals = 4) const {
    RotatedDimResult r;
    if (mdetail::Norm(mdetail::Sub(o0_, o1_)) == 0) { r.error = "the extension line origins coincide"; return r; }
    const double dir = ucs_.angle_deg + angle_, a = dir * kPi / 180.0;
    const P2 u{std::cos(a), std::sin(a)}, n{-std::sin(a), std::cos(a)};
    r.direction_deg = dir;
    r.measured = std::fabs(mdetail::Dot2(mdetail::Sub(o1_, o0_), u));
    auto foot = [&](P2 o) { return mdetail::Add(o, mdetail::Mul(mdetail::Dot2(mdetail::Sub(at, o), n), n)); };
    r.foot0 = foot(o0_);
    r.foot1 = foot(o1_);
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", decimals, r.measured);
    const std::string m = b;
    if (!has_text_) {
      r.text = m;
    } else {
      std::string t;
      for (size_t i = 0; i < text_.size();) {
        if (text_.compare(i, 2, "<>") == 0) { t += m; i += 2; }
        else t += text_[i++];
      }
      r.text = t;
    }
    r.ok = true;
    return r;
  }

 private:
  struct Saved {
    double angle;
    std::string text;
    bool has_text;
  };
  Ucs2 ucs_;
  P2 o0_, o1_;
  double angle_ = 0;
  std::string text_;
  bool has_text_ = false;
  std::vector<Saved> undo_;
};

}  // namespace dino8::kernel::cad2d::sq12
