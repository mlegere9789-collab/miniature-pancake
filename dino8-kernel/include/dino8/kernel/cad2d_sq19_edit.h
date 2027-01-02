#pragma once

// SQ19 drafting: editing and measuring (header only, namespace dino8::kernel::cad2d::sq19).
//  * AlignObjects (ALIGN): the transform that matches one, two or three source points to destination points. One pair moves; two pairs also turn the source edge onto the
//    destination edge by the shortest rotation, and may scale (the factor is the ratio of the two edge lengths); three pairs also turn the source plane about that edge so the third
//    source point lies in the destination plane on the side of the third destination point (a tilt). Scaling is offered with two pairs only.
//  * AreaMeasure (AREA): the area, perimeter and centroid of a point sequence, a circle, and a region with interior islands (holes), and the running total of adding and subtracting.
// Written from rotation matrices (Rodrigues' formula), the shoelace formula and the area-weighted centroid of a polygon.

#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq19 {

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ALIGN.
struct Xform3 {
  double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  double s = 1;
  V3 from, to;  // p' = to + s R (p - from)
  V3 Apply(V3 p) const {
    const V3 d = p - from;
    return {to.x + s * (r[0][0] * d.x + r[0][1] * d.y + r[0][2] * d.z), to.y + s * (r[1][0] * d.x + r[1][1] * d.y + r[1][2] * d.z),
            to.z + s * (r[2][0] * d.x + r[2][1] * d.y + r[2][2] * d.z)};
  }
};

namespace detail {
struct Rot {
  double m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  V3 Apply(V3 p) const { return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z, m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z}; }
};
inline Rot Compose(const Rot& a, const Rot& b) {  // a after b
  Rot o;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) o.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
  return o;
}
// The rotation about the unit axis k by the angle with the given cosine and sine (Rodrigues).
inline Rot AxisAngle(V3 k, double c, double s) {
  Rot o;
  const double t = 1 - c;
  o.m[0][0] = c + k.x * k.x * t;       o.m[0][1] = k.x * k.y * t - k.z * s; o.m[0][2] = k.x * k.z * t + k.y * s;
  o.m[1][0] = k.y * k.x * t + k.z * s; o.m[1][1] = c + k.y * k.y * t;       o.m[1][2] = k.y * k.z * t - k.x * s;
  o.m[2][0] = k.z * k.x * t - k.y * s; o.m[2][1] = k.z * k.y * t + k.x * s; o.m[2][2] = c + k.z * k.z * t;
  return o;
}
inline V3 Unit(V3 a) { const double l = Len(a); return {a.x / l, a.y / l, a.z / l}; }
// The shortest rotation taking the unit vector u onto the unit vector v. Opposite vectors turn half a circle about an axis perpendicular to both.
inline Rot Shortest(V3 u, V3 v) {
  const double c = Dot(u, v);
  V3 k = Cross(u, v);
  const double sn = Len(k);
  if (sn > 1e-12) return AxisAngle({k.x / sn, k.y / sn, k.z / sn}, c, sn);
  if (c > 0) return Rot{};
  V3 p = std::fabs(u.x) < 0.9 ? V3{1, 0, 0} : V3{0, 1, 0};
  k = Unit(Cross(u, p));
  return AxisAngle(k, -1, 0);
}
}  // namespace detail

// True when `pairs` source points and as many destination points give a transform. `scale` asks for the scaling of ALIGN; it is only offered with two pairs, so any other count with
// `scale` is refused. Refused too: no pair, more than three, differing counts, two source or two destination points that coincide (no edge), and three source or destination points on one line.
inline bool AlignObjects(const std::vector<V3>& src, const std::vector<V3>& dst, bool scale, Xform3& out, std::string* why = nullptr) {
  auto fail = [&](const char* m) { if (why) *why = m; return false; };
  const size_t n = src.size();
  if (n < 1 || n > 3 || dst.size() != n) return fail("one to three pairs of points are needed");
  if (scale && n != 2) return fail("scaling is offered with two pairs only");
  Xform3 x;
  x.from = src[0];
  x.to = dst[0];
  if (n == 1) { out = x; return true; }
  const V3 es = src[1] - src[0], ed = dst[1] - dst[0];
  const double ls = Len(es), ld = Len(ed);
  if (!(ls > 1e-12) || !(ld > 1e-12)) return fail("the two points of a pair of edges coincide");
  const V3 u = detail::Unit(es), v = detail::Unit(ed);
  detail::Rot R = detail::Shortest(u, v);
  if (n == 3) {
    const V3 w = R.Apply(src[2] - src[0]);
    const V3 a = w - Dot(w, v) * v;
    const V3 e2 = dst[2] - dst[0];
    const V3 b = e2 - Dot(e2, v) * v;
    const double la = Len(a), lb = Len(b);
    if (!(la > 1e-9 * ls) || !(lb > 1e-9 * ld)) return fail("three points on one line give no plane");
    const double c = Dot(a, b) / (la * lb);
    const double sn = Dot(Cross(a, b), v) / (la * lb);
    R = detail::Compose(detail::AxisAngle(v, c, sn), R);
  }
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) x.r[i][j] = R.m[i][j];
  x.s = scale ? ld / ls : 1;
  out = x;
  return true;
}
// Whether the scaling question is part of ALIGN for this many pairs of points.
inline bool AlignOffersScaling(size_t pairs) {
  return pairs == 2;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// AREA.
struct AreaFigure {
  double area = 0, perimeter = 0;
  P2 centroid;
};
// The area (the shoelace sum, always positive), perimeter (the sides including the closing side) and centroid of the polygon through the points (3 or more; false otherwise or when it
// has no area).
inline bool PolygonMeasure(const std::vector<P2>& p, AreaFigure& out) {
  const size_t n = p.size();
  if (n < 3) return false;
  double a2 = 0, cx = 0, cy = 0, per = 0;
  for (size_t i = 0; i < n; ++i) {
    const P2 &q = p[i], &r = p[(i + 1) % n];
    const double cr = q.x * r.y - r.x * q.y;
    a2 += cr;
    cx += (q.x + r.x) * cr;
    cy += (q.y + r.y) * cr;
    per += Dist(q, r);
  }
  if (std::fabs(a2) < 1e-14) return false;
  out.area = std::fabs(a2) / 2;
  out.perimeter = per;
  out.centroid = {cx / (3 * a2), cy / (3 * a2)};
  return true;
}
inline AreaFigure CircleMeasure(P2 c, double r) {
  AreaFigure f;
  f.area = 3.14159265358979323846 * r * r;
  f.perimeter = 2 * 3.14159265358979323846 * r;
  f.centroid = c;
  return f;
}
// A region bounded by an outer loop with interior islands: the area is the outer area less the islands, the perimeter counts every boundary (outer and islands), and the centroid is the
// area-weighted one (the islands count as negative area). False when a loop is not a polygon or an island is bigger than the outer loop.
inline bool RegionMeasure(const std::vector<P2>& outer, const std::vector<std::vector<P2>>& islands, AreaFigure& out) {
  AreaFigure o;
  if (!PolygonMeasure(outer, o)) return false;
  double a = o.area, per = o.perimeter, mx = o.area * o.centroid.x, my = o.area * o.centroid.y;
  for (const std::vector<P2>& isl : islands) {
    AreaFigure f;
    if (!PolygonMeasure(isl, f)) return false;
    a -= f.area;
    per += f.perimeter;
    mx -= f.area * f.centroid.x;
    my -= f.area * f.centroid.y;
  }
  if (!(a > 0)) return false;
  out.area = a;
  out.perimeter = per;
  out.centroid = {mx / a, my / a};
  return true;
}
// The running total of the AREA command: each figure is added or subtracted in turn; the total can go negative.
class AreaTotal {
 public:
  void Add(double area) {
    total_ += area;
  }
  void Subtract(double area) {
    total_ -= area;
  }
  double Total() const {
    return total_;
  }
 private:
  double total_ = 0;
};

}  // namespace dino8::kernel::cad2d::sq19
