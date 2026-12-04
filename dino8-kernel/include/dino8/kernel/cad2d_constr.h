#pragma once

// Geometric constraints between 2D objects (header only, namespace dino8::kernel::cad2d): horizontal, vertical, perpendicular, parallel, tangent, coincident, concentric, collinear, symmetric, equal and fix.
// The object picked first is the reference and stays; the object picked second is repositioned; the end of a line that is picked (the fixed end) stays where it is. A fixed object never moves: when the second
// object is fixed the constraint moves the first one instead, and when both are fixed the constraint is only accepted if it already holds. Closed-form geometry throughout.

#include <cmath>
#include <functional>
#include <string>

#include "dino8/kernel/cad2d_geom.h"

namespace dino8::kernel::cad2d {

struct CLine {
  P2 a, b;
};
struct CCircle {  // a circle, or an arc on it
  P2 c;
  double r = 1;
};
template <class T>
struct Fixed {
  T v;
  bool fixed = false;
};
template <class T>
inline void Fix(Fixed<T>& o) { o.fixed = true; }

namespace constr_detail {
inline P2 Pt(P2 p, P2 d, double k) { return {p.x + k * d.x, p.y + k * d.y}; }
inline double Dot2(P2 a, P2 b) { return a.x * b.x + a.y * b.y; }
inline P2 Unit2(P2 v) { const double l = std::hypot(v.x, v.y); return {v.x / l, v.y / l}; }
inline P2 Normal(P2 u) { return {-u.y, u.x}; }  // to the left
inline double LineLen(const CLine& l) { return Dist(l.a, l.b); }
}  // namespace constr_detail

// Turns the free end of `l` about its fixed end (0: a stays, 1: b stays) until the line runs along `dir` (a unit vector or its opposite, whichever is nearer to where the line points now); the length is kept.
inline bool RunAlong(CLine& l, int fixed_end, P2 dir) {
  using namespace constr_detail;
  if (fixed_end != 0 && fixed_end != 1) return false;
  P2& fixed = fixed_end == 0 ? l.a : l.b;
  P2& moving = fixed_end == 0 ? l.b : l.a;
  const double len = LineLen(l);
  if (len < 1e-12) return false;
  const P2 cur{moving.x - fixed.x, moving.y - fixed.y};
  const double s = Dot2(cur, dir) >= 0 ? 1.0 : -1.0;
  moving = Pt(fixed, dir, s * len);
  return true;
}
inline P2 UcsX(const Ucs2& u) { return {std::cos(u.angle_deg * kPi / 180.0), std::sin(u.angle_deg * kPi / 180.0)}; }
inline P2 UcsY(const Ucs2& u) { const P2 x = UcsX(u); return {-x.y, x.x}; }
// Horizontal and vertical are measured along the axes of the active UCS.
inline bool Horizontal(CLine& l, const Ucs2& u, int fixed_end) { return RunAlong(l, fixed_end, UcsX(u)); }
inline bool Vertical(CLine& l, const Ucs2& u, int fixed_end) { return RunAlong(l, fixed_end, UcsY(u)); }
// Two points: the second moves along the UCS Y direction (horizontal) or the UCS X direction (vertical) onto the level of the first.
inline void HorizontalPoints(P2 first, P2& second, const Ucs2& u) {
  const P2 ux = UcsX(u), uy = UcsY(u);
  const double dy = constr_detail::Dot2({second.x - first.x, second.y - first.y}, uy);
  second = constr_detail::Pt(second, uy, -dy);
  (void)ux;
}
inline void VerticalPoints(P2 first, P2& second, const Ucs2& u) {
  const P2 ux = UcsX(u);
  const double dx = constr_detail::Dot2({second.x - first.x, second.y - first.y}, ux);
  second = constr_detail::Pt(second, ux, -dx);
}
inline bool Parallel(const CLine& ref, CLine& moving, int fixed_end) {
  if (constr_detail::LineLen(ref) < 1e-12) return false;
  return RunAlong(moving, fixed_end, constr_detail::Unit2({ref.b.x - ref.a.x, ref.b.y - ref.a.y}));
}
inline bool Perpendicular(const CLine& ref, CLine& moving, int fixed_end) {
  using namespace constr_detail;
  if (LineLen(ref) < 1e-12) return false;
  return RunAlong(moving, fixed_end, Normal(Unit2({ref.b.x - ref.a.x, ref.b.y - ref.a.y})));
}
// Collinear: the moving line turns about its midpoint to run along the reference line and is then moved across onto it; its length and its place along the line are kept.
inline bool Collinear(const CLine& ref, CLine& moving) {
  using namespace constr_detail;
  if (LineLen(ref) < 1e-12 || LineLen(moving) < 1e-12) return false;
  const P2 u = Unit2({ref.b.x - ref.a.x, ref.b.y - ref.a.y});
  const P2 mid{(moving.a.x + moving.b.x) / 2, (moving.a.y + moving.b.y) / 2};
  const double len = LineLen(moving);
  const double s = Dot2({moving.b.x - moving.a.x, moving.b.y - moving.a.y}, u) >= 0 ? 1.0 : -1.0;
  const double along = Dot2({mid.x - ref.a.x, mid.y - ref.a.y}, u);
  const P2 foot = Pt(ref.a, u, along);  // the midpoint's foot on the reference line
  moving.a = Pt(foot, u, -s * len / 2);
  moving.b = Pt(foot, u, s * len / 2);
  return true;
}
// Equal: a line takes the length of the reference (about its fixed end); a circle takes its radius.
inline bool EqualLength(const CLine& ref, CLine& moving, int fixed_end) {
  using namespace constr_detail;
  const double target = LineLen(ref);
  const double len = LineLen(moving);
  if (target < 1e-12 || len < 1e-12 || (fixed_end != 0 && fixed_end != 1)) return false;
  P2& fixed = fixed_end == 0 ? moving.a : moving.b;
  P2& mov = fixed_end == 0 ? moving.b : moving.a;
  mov = Pt(fixed, Unit2({mov.x - fixed.x, mov.y - fixed.y}), target);
  return true;
}
inline bool EqualRadius(const CCircle& ref, CCircle& moving) { if (!(ref.r > 0)) return false; moving.r = ref.r; return true; }
inline void Concentric(const CCircle& ref, CCircle& moving) { moving.c = ref.c; }
inline void CoincidentPoints(P2 ref, P2& moving) { moving = ref; }
// A point onto an object: the nearest point of the (infinite) line, or of the circle.
inline bool CoincidentOnLine(const CLine& l, P2& p) {
  using namespace constr_detail;
  if (LineLen(l) < 1e-12) return false;
  const P2 u = Unit2({l.b.x - l.a.x, l.b.y - l.a.y});
  p = Pt(l.a, u, Dot2({p.x - l.a.x, p.y - l.a.y}, u));
  return true;
}
inline bool CoincidentOnCircle(const CCircle& c, P2& p) {
  const double d = Dist(p, c.c);
  if (d < 1e-12 || !(c.r > 0)) return false;
  p = {c.c.x + (p.x - c.c.x) * c.r / d, c.c.y + (p.y - c.c.y) * c.r / d};
  return true;
}
// Tangent: a line is moved across until it touches the circle (staying on the side it is on); a second circle is moved along the line of centres until it touches externally or internally.
inline bool TangentLine(const CCircle& c, CLine& l) {
  using namespace constr_detail;
  if (LineLen(l) < 1e-12 || !(c.r > 0)) return false;
  const P2 n = Normal(Unit2({l.b.x - l.a.x, l.b.y - l.a.y}));
  const double s = Dot2({l.a.x - c.c.x, l.a.y - c.c.y}, n);
  const double want = (s >= 0 ? 1.0 : -1.0) * c.r;
  l.a = Pt(l.a, n, want - s);
  l.b = Pt(l.b, n, want - s);
  return true;
}
inline bool TangentCircle(const CCircle& ref, CCircle& moving, bool internal) {
  using namespace constr_detail;
  const double d = Dist(ref.c, moving.c);
  const double want = internal ? std::fabs(ref.r - moving.r) : ref.r + moving.r;
  if (d < 1e-12 || want < 1e-12 || !(ref.r > 0) || !(moving.r > 0)) return false;
  moving.c = Pt(ref.c, Unit2({moving.c.x - ref.c.x, moving.c.y - ref.c.y}), want);
  return true;
}
// Symmetric: the moving point (or circle centre) becomes the mirror image of the reference about the axis line.
inline bool MirrorPoint(const CLine& axis, P2 p, P2& image) {
  P2 foot = p;
  if (!CoincidentOnLine(axis, foot)) return false;
  image = {2 * foot.x - p.x, 2 * foot.y - p.y};
  return true;
}
inline bool SymmetricPoints(const CLine& axis, P2 ref, P2& moving) { return MirrorPoint(axis, ref, moving); }
inline bool SymmetricCircles(const CLine& axis, const CCircle& ref, CCircle& moving) {
  P2 image;
  if (!MirrorPoint(axis, ref.c, image)) return false;
  moving.c = image;
  moving.r = ref.r;
  return true;
}

// Applying a constraint to two objects with the rule for fixed objects: `op(reference, moving)` moves the second; if only the second is fixed the roles swap; if both are fixed the constraint is accepted
// only when `holds` says it already does.
template <class T>
inline bool ApplyWithFix(Fixed<T>& first, Fixed<T>& second, const std::function<bool(const T&, T&)>& op, const std::function<bool(const T&, const T&)>& holds) {
  if (first.fixed && second.fixed) return holds(first.v, second.v);
  if (second.fixed) return op(second.v, first.v);
  return op(first.v, second.v);
}

}  // namespace dino8::kernel::cad2d
