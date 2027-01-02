#pragma once

// 2D drafting commands of the SQ14 drafting squad (header only, namespace dino8::kernel::cad2d::sq14), written from the plain geometry of each command:
//  * XLINE: infinite construction lines through two points, horizontal, vertical, at an angle (also measured from a reference line), as an angle bisector
//    and offset from a line (by a distance to one side, or through a point);
//  * SOLID: the filled triangle or quadrilateral of points entered in zigzag order, a strip of them, and when it is drawn filled;
//  * DIMEDIT: Home, New, Rotate and Oblique on existing linear dimensions;
//  * MREDO: reverse several undone operations at once (a count, All, Last);
//  * FINDINCLUDE: the bit-coded state of what a text search includes and the prompts that set it.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_constr.h"
#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq14 {

namespace dr {
constexpr double kDeg = 3.14159265358979323846 / 180.0;
inline double Wrap360(double a) {
  a = std::fmod(a, 360.0);
  return a < 0 ? a + 360.0 : a;
}
}  // namespace dr

// ===========================================================================================================================
// XLINE.
struct XLine {
  P2 p;  // a point on the line
  P2 d;  // its unit direction (the line has no end, so the sign carries no meaning)
};
// The distance of a point from the (infinite) line.
inline double XLineDistance(const XLine& l, P2 q) { return std::fabs((q.x - l.p.x) * l.d.y - (q.y - l.p.y) * l.d.x); }
// The point where two lines cross; false when they are parallel.
inline bool XLineIntersect(const XLine& a, const XLine& b, P2& out) {
  const double den = a.d.x * b.d.y - a.d.y * b.d.x;
  if (std::fabs(den) < 1e-12) return false;
  const double t = ((b.p.x - a.p.x) * b.d.y - (b.p.y - a.p.y) * b.d.x) / den;
  out = {a.p.x + t * a.d.x, a.p.y + t * a.d.y};
  return true;
}
// Through two points; refused when they coincide.
inline bool XLineThrough(P2 a, P2 b, XLine& out) {
  const double l = std::hypot(b.x - a.x, b.y - a.y);
  if (!(l > 0)) return false;
  out = {a, {(b.x - a.x) / l, (b.y - a.y) / l}};
  return true;
}
// Horizontal and vertical are along the UCS X and Y axes; at an angle is measured counter-clockwise from the UCS X axis.
inline XLine XLineAtAngle(P2 p, double deg, const Ucs2& u) {
  const double a = (u.angle_deg + deg) * dr::kDeg;
  return {p, {std::cos(a), std::sin(a)}};
}
inline XLine XLineHorizontal(P2 p, const Ucs2& u) { return XLineAtAngle(p, 0, u); }
inline XLine XLineVertical(P2 p, const Ucs2& u) { return XLineAtAngle(p, 90, u); }
// At an angle counter-clockwise from a reference line; refused for a reference of zero length.
inline bool XLineFromReference(P2 p, const CLine& ref, double deg, XLine& out) {
  const double l = std::hypot(ref.b.x - ref.a.x, ref.b.y - ref.a.y);
  if (!(l > 0)) return false;
  const double a = std::atan2(ref.b.y - ref.a.y, ref.b.x - ref.a.x) + deg * dr::kDeg;
  out = {p, {std::cos(a), std::sin(a)}};
  return true;
}
// Bisector of the angle at `vertex` between the rays to `start` and `end`: the line through the vertex that halves the angle (the one smaller than 180
// degrees; for a straight angle the line square to both rays). Refused for a ray of zero length.
inline bool XLineBisect(P2 vertex, P2 start, P2 end, XLine& out) {
  const double l1 = std::hypot(start.x - vertex.x, start.y - vertex.y), l2 = std::hypot(end.x - vertex.x, end.y - vertex.y);
  if (!(l1 > 0) || !(l2 > 0)) return false;
  const P2 u1{(start.x - vertex.x) / l1, (start.y - vertex.y) / l1}, u2{(end.x - vertex.x) / l2, (end.y - vertex.y) / l2};
  P2 s{u1.x + u2.x, u1.y + u2.y};
  double sl = std::hypot(s.x, s.y);
  if (sl < 1e-12) {  // the rays are opposite: the bisector is square to them
    s = {-u1.y, u1.x};
    sl = 1;
  }
  out = {vertex, {s.x / sl, s.y / sl}};
  return true;
}
// Offset from a line by a distance (more than zero) towards the side on which `side` lies; refused when `side` is on the line.
inline bool XLineOffsetDistance(const CLine& ref, double dist, P2 side, XLine& out) {
  const double l = std::hypot(ref.b.x - ref.a.x, ref.b.y - ref.a.y);
  if (!(l > 0) || !(dist > 0)) return false;
  const P2 u{(ref.b.x - ref.a.x) / l, (ref.b.y - ref.a.y) / l}, n{-u.y, u.x};
  const double s = (side.x - ref.a.x) * n.x + (side.y - ref.a.y) * n.y;
  if (std::fabs(s) < 1e-12) return false;
  const double k = s > 0 ? dist : -dist;
  out = {{ref.a.x + k * n.x, ref.a.y + k * n.y}, u};
  return true;
}
// Offset through a point: parallel to the line, passing through the point.
inline bool XLineOffsetThrough(const CLine& ref, P2 through, XLine& out) {
  const double l = std::hypot(ref.b.x - ref.a.x, ref.b.y - ref.a.y);
  if (!(l > 0)) return false;
  out = {through, {(ref.b.x - ref.a.x) / l, (ref.b.y - ref.a.y) / l}};
  return true;
}

// ===========================================================================================================================
// A perpendicular constraint between two lines that stays when either line is stretched. The lines need not meet. The line that is edited keeps the shape it was given; the other turns about its
// own midpoint (its length and midpoint are kept) until it is square to the first, on the side it already points to.
class PerpendicularPair {
 public:
  // The second line is turned square to the first when the constraint is applied. False (nothing applied) when either line has no length.
  bool Apply(const CLine& first, const CLine& second) {
    if (Len(first) <= 0 || Len(second) <= 0) return false;
    lines_[0] = first;
    lines_[1] = second;
    Resolve(1);
    applied_ = true;
    return true;
  }
  bool applied() const { return applied_; }
  const CLine& line(int i) const { return lines_[i]; }
  // Moves one end (0 start, 1 end) of line `which` to `to`; the other line follows. Refused (nothing changes) when the edit would leave the line without length or the constraint is not applied.
  bool Stretch(int which, int end, P2 to) {
    if (!applied_ || (which != 0 && which != 1) || (end != 0 && end != 1)) return false;
    CLine moved = lines_[which];
    (end == 0 ? moved.a : moved.b) = to;
    if (Len(moved) <= 0) return false;
    lines_[which] = moved;
    Resolve(1 - which);
    return true;
  }
  // The angle between the two lines in degrees, from 0 to 90.
  double AngleDeg() const {
    const double ax = lines_[0].b.x - lines_[0].a.x, ay = lines_[0].b.y - lines_[0].a.y, bx = lines_[1].b.x - lines_[1].a.x, by = lines_[1].b.y - lines_[1].a.y;
    const double c = std::fabs(ax * bx + ay * by) / (std::hypot(ax, ay) * std::hypot(bx, by));
    return std::acos(std::min(1.0, c)) / dr::kDeg;
  }

 private:
  static double Len(const CLine& l) { return std::hypot(l.b.x - l.a.x, l.b.y - l.a.y); }
  void Resolve(int i) {
    const CLine& ref = lines_[1 - i];
    CLine& t = lines_[i];
    const double rl = Len(ref), len = Len(t);
    const P2 n{-(ref.b.y - ref.a.y) / rl, (ref.b.x - ref.a.x) / rl};
    const double s = ((t.b.x - t.a.x) * n.x + (t.b.y - t.a.y) * n.y) >= 0 ? 1.0 : -1.0;
    const P2 mid{(t.a.x + t.b.x) / 2, (t.a.y + t.b.y) / 2};
    t.a = {mid.x - s * n.x * len / 2, mid.y - s * n.y * len / 2};
    t.b = {mid.x + s * n.x * len / 2, mid.y + s * n.y * len / 2};
  }
  CLine lines_[2];
  bool applied_ = false;
};

// ===========================================================================================================================
// SOLID.
struct Solid2D {
  std::vector<P2> outline;  // the corners in drawing order round the shape
  double area = 0;          // the area inside the outline; zero for a bow tie
  bool bowtie = false;      // two opposite edges of the outline cross
  bool filled = false;
};
// Filled when FILLMODE is on and the view looks straight down the normal of the solid's plane (cross product of the two directions is zero).
inline bool SolidIsFilled(bool fillmode, const double view_dir[3], const double normal[3]) {
  if (!fillmode) return false;
  const double cx = view_dir[1] * normal[2] - view_dir[2] * normal[1], cy = view_dir[2] * normal[0] - view_dir[0] * normal[2],
               cz = view_dir[0] * normal[1] - view_dir[1] * normal[0];
  const double vl = std::sqrt(view_dir[0] * view_dir[0] + view_dir[1] * view_dir[1] + view_dir[2] * view_dir[2]);
  const double nl = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
  if (!(vl > 0) || !(nl > 0)) return false;
  return std::sqrt(cx * cx + cy * cy + cz * cz) <= 1e-9 * vl * nl;
}
// The solids of the points typed in order p1, p2, p3, p4, p5, ... A solid has three or four points; with four the third is opposite the second, so the
// outline runs p1, p2, p4, p3. The next solid of the strip starts with the third and fourth points of the one before; an odd last point ends it as a
// triangle. Fewer than three points give none. Points typed round the perimeter instead of in zigzag order make a bow tie (flagged, area zero).
inline std::vector<Solid2D> SolidStrip(const std::vector<P2>& pts, bool filled) {
  std::vector<Solid2D> out;
  auto cross = [](P2 a, P2 b, P2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
  auto crosses = [&](P2 a, P2 b, P2 c, P2 d) {  // the segments a-b and c-d properly cross
    return cross(a, b, c) * cross(a, b, d) < 0 && cross(c, d, a) * cross(c, d, b) < 0;
  };
  size_t i = 0;
  while (i + 2 < pts.size()) {
    Solid2D s;
    if (i + 3 < pts.size()) s.outline = {pts[i], pts[i + 1], pts[i + 3], pts[i + 2]};
    else s.outline = {pts[i], pts[i + 1], pts[i + 2]};
    const size_t n = s.outline.size();
    if (n == 4) s.bowtie = crosses(s.outline[0], s.outline[1], s.outline[2], s.outline[3]) || crosses(s.outline[1], s.outline[2], s.outline[3], s.outline[0]);
    double a2 = 0;
    for (size_t k = 0; k < n; ++k) {
      const P2 p = s.outline[k], q = s.outline[(k + 1) % n];
      a2 += p.x * q.y - q.x * p.y;
    }
    s.area = s.bowtie ? 0.0 : std::fabs(a2) / 2.0;
    s.filled = filled;
    out.push_back(s);
    i += 2;
  }
  return out;
}

// ===========================================================================================================================
// DIMEDIT on a linear dimension. The dimension measures p0 to p1 along dir_deg; its line passes through line_pt.
struct LinearDim {
  P2 p0, p1, line_pt;
  double dir_deg = 0;
  std::string text;          // "" = the measurement
  bool has_text = false;
  bool text_rotated = false;
  double text_angle_deg = 0;  // from the UCS X axis, only when text_rotated
  bool text_moved = false;    // the text was dragged off its default place
  P2 text_pos;
  bool oblique = false;
  double oblique_deg = 0;     // extension line direction from the UCS X axis, only when oblique
};
// The angle the text runs at: the rotated angle, else along the dimension line.
inline double DimTextAngle(const LinearDim& d) { return d.text_rotated ? d.text_angle_deg : dr::Wrap360(d.dir_deg); }
// What the dimension reads: the measurement with `decimals` places, or the replacement text in which "<>" stands for the measurement.
inline std::string DimText(const LinearDim& d, int decimals) {
  const double a = d.dir_deg * dr::kDeg;
  const double m = std::fabs((d.p1.x - d.p0.x) * std::cos(a) + (d.p1.y - d.p0.y) * std::sin(a));
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", decimals, m);
  if (!d.has_text) return b;
  std::string out;
  for (size_t i = 0; i < d.text.size();) {
    if (d.text.compare(i, 2, "<>") == 0) { out += b; i += 2; }
    else out += d.text[i++];
  }
  return out;
}
// Home: the text goes back to its default place and orientation (the rotation and any move are dropped; the replacement text and the slant stay).
inline void DimHome(std::vector<LinearDim*>& sel) {
  for (LinearDim* d : sel) { d->text_rotated = false; d->text_angle_deg = 0; d->text_moved = false; }
}
// New: replaces the text on every selected dimension; refused for an empty string.
inline bool DimNewText(std::vector<LinearDim*>& sel, const std::string& text) {
  if (text.empty()) return false;
  for (LinearDim* d : sel) { d->text = text; d->has_text = true; }
  return true;
}
// Rotate: turns the text to an angle from the UCS X axis (stored from 0 up to 360).
inline void DimRotateText(std::vector<LinearDim*>& sel, double deg) {
  for (LinearDim* d : sel) { d->text_rotated = true; d->text_angle_deg = dr::Wrap360(deg); }
}
// Oblique: slants the extension lines to an angle from the UCS X axis. Refused (nothing changes on any dimension) when the angle would put the extension
// lines along the dimension line of one of them.
inline bool DimOblique(std::vector<LinearDim*>& sel, double deg) {
  for (const LinearDim* d : sel) {
    const double rel = dr::Wrap360(deg - d->dir_deg);
    if (std::fabs(std::sin(rel * dr::kDeg)) < 1e-12) return false;
  }
  for (LinearDim* d : sel) { d->oblique = true; d->oblique_deg = dr::Wrap360(deg); }
  return true;
}
// Where the extension lines meet the dimension line, and the length of the dimension line between them.
struct DimFeet {
  P2 foot0, foot1;
  double length = 0;
};
inline DimFeet DimExtensionFeet(const LinearDim& d) {
  const double ud = d.dir_deg * dr::kDeg;
  const P2 u{std::cos(ud), std::sin(ud)};
  const double eg = d.oblique ? d.oblique_deg * dr::kDeg : ud + 3.14159265358979323846 / 2;
  const P2 e{std::cos(eg), std::sin(eg)};
  const double cr = e.x * u.y - e.y * u.x;
  auto foot = [&](P2 p) {
    const double t = ((d.line_pt.x - p.x) * u.y - (d.line_pt.y - p.y) * u.x) / cr;
    return P2{p.x + t * e.x, p.y + t * e.y};
  };
  DimFeet f;
  f.foot0 = foot(d.p0);
  f.foot1 = foot(d.p1);
  f.length = std::hypot(f.foot1.x - f.foot0.x, f.foot1.y - f.foot0.y);
  return f;
}

// ===========================================================================================================================
// MREDO.
class UndoLog {
 public:
  void Do(const std::string& what) { done_.push_back(what); undone_.clear(); }
  size_t DoneCount() const { return done_.size(); }
  size_t UndoneCount() const { return undone_.size(); }
  const std::vector<std::string>& done() const { return done_; }
  // Takes back the last `n` operations (all there are when fewer); returns how many were taken back.
  size_t Undo(size_t n) {
    size_t k = 0;
    while (k < n && !done_.empty()) { undone_.push_back(done_.back()); done_.pop_back(); ++k; }
    return k;
  }
  // MREDO with a count, "All" or "Last" (any case, cut to the first letter): the operations undone most recently come back first. A count must be a whole
  // number from 1 up to the number of undone operations; All brings back every one; Last only the operation undone last. Returns how many came back; zero
  // (nothing changed) for anything else.
  size_t MRedo(const std::string& option) {
    const std::string o = sv::Up(sv::Trim(option));
    size_t n = 0;
    if (o == "A" || o == "AL" || o == "ALL") n = undone_.size();
    else if (o == "L" || o == "LA" || o == "LAS" || o == "LAST") n = undone_.empty() ? 0 : 1;
    else {
      long long c = 0;
      if (!sv::ParseInt(o, c) || c < 1 || static_cast<size_t>(c) > undone_.size()) return 0;
      n = static_cast<size_t>(c);
    }
    for (size_t i = 0; i < n; ++i) { done_.push_back(undone_.back()); undone_.pop_back(); }
    return n;
  }

 private:
  std::vector<std::string> done_, undone_;
};

// ===========================================================================================================================
// FINDINCLUDE.
enum FindBit { kFindBlocks = 1, kFindAttributes = 2, kFindXrefs = 4, kFindText = 8, kFindTableText = 16, kFindDimLeaderText = 32, kFindHidden = 64 };
class FindInclude {
 public:
  int Value() const { return value_; }
  // Setting the whole number: 0 to 127.
  bool Set(int v) {
    if (v < 0 || v > 127) return false;
    value_ = v;
    return true;
  }
  bool Includes(FindBit b) const { return (value_ & b) != 0; }
  // The seven toggle prompts in the order blocks, attributes, xrefs, text, table text, dimension and leader text, hidden items. Each answer is "Y" (on),
  // "N" (off) or "" (keep), any case, "Yes"/"No" too. Any other answer, or a wrong number of answers, refuses the whole entry and nothing changes.
  bool Prompts(const std::vector<std::string>& answers) {
    static const FindBit order[7] = {kFindBlocks, kFindAttributes, kFindXrefs, kFindText, kFindTableText, kFindDimLeaderText, kFindHidden};
    if (answers.size() != 7) return false;
    int v = value_;
    for (int i = 0; i < 7; ++i) {
      const std::string a = sv::Up(sv::Trim(answers[static_cast<size_t>(i)]));
      if (a == "Y" || a == "YES") v |= order[i];
      else if (a == "N" || a == "NO") v &= ~static_cast<int>(order[i]);
      else if (!a.empty()) return false;
    }
    value_ = v;
    return true;
  }

 private:
  int value_ = 0;
};

}  // namespace dino8::kernel::cad2d::sq14
