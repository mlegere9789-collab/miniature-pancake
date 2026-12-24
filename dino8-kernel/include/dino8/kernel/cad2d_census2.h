#pragma once

// Census2 drafting: closed-form geometry for the circle, polyline-edit, grip and point-entry census rows (header only, namespace dino8::kernel::cad2d::census2).
// Written from plane geometry; no vendor code or text.
//  * ArcThroughThreePoints: the arc that starts at a, passes through m and ends at b (centre, radius, angles, sweep, length, bulge).
//  * CircleCentresTwoObjectsRadius: the centres of the circles of a given radius that touch two lines and/or circles.
//  * CircleCentresThreeLines: the centres and radii of the circles that touch three lines.
//  * Polyline edits on a wide polyline (cad2d_sq23_draw.h WidePline): taper, break between vertices, move a vertex, straighten, set a segment tangent.
//  * Grips: convert a segment to an arc or a line, change a circle or arc radius, move its centre.
//  * Point entry: from a reference point with an offset, midpoint between two points.

#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sq23_draw.h"

namespace dino8::kernel::cad2d::census2 {

namespace detail {
constexpr double kTol = 1e-9;  // contact, parallel and coincidence tolerance of the clauses below
inline double Distance(P2 a, P2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
inline double Degrees(double radians) { return radians * 180.0 / kPi; }
inline double Norm360(double d) {  // 0 up to (not including) 360
  d = std::fmod(d, 360.0);
  return d < 0 ? d + 360.0 : d;
}
}  // namespace detail

// ===========================================================================================================================
// Arc through three points.
struct ThreePointArc {
  bool ok = false;
  P2 centre;
  double radius = 0;
  double start_deg = 0;  // direction of the first point seen from the centre, 0 up to 360
  double end_deg = 0;    // direction of the last point seen from the centre, 0 up to 360
  bool ccw = true;       // the arc runs counter-clockwise from the first to the last point
  double sweep_deg = 0;  // angle swept from the first to the last point, over 0 and under 360
  double length = 0;
  double bulge = 0;      // tan(sweep / 4), negative when the arc runs clockwise
};
// Three points on one circle define it. Points on one straight line (also a repeated point) have no arc: ok stays false.
inline ThreePointArc ArcThroughThreePoints(P2 a, P2 m, P2 b) {
  ThreePointArc r;
  const P2 u{m.x - a.x, m.y - a.y}, v{b.x - a.x, b.y - a.y};
  const double cross = u.x * v.y - u.y * v.x;
  if (!std::isfinite(cross) || cross == 0) return r;
  const double d = 2 * cross, uu = u.x * u.x + u.y * u.y, vv = v.x * v.x + v.y * v.y;
  const double cx = (v.y * uu - u.y * vv) / d, cy = (u.x * vv - v.x * uu) / d;
  r.centre = {a.x + cx, a.y + cy};
  r.radius = std::hypot(cx, cy);
  r.start_deg = detail::Norm360(detail::Degrees(std::atan2(a.y - r.centre.y, a.x - r.centre.x)));
  r.end_deg = detail::Norm360(detail::Degrees(std::atan2(b.y - r.centre.y, b.x - r.centre.x)));
  r.ccw = cross > 0;
  r.sweep_deg = r.ccw ? detail::Norm360(r.end_deg - r.start_deg) : detail::Norm360(r.start_deg - r.end_deg);
  r.length = r.radius * r.sweep_deg * kPi / 180.0;
  const double t = std::tan(r.sweep_deg * kPi / 720.0);
  r.bulge = r.ccw ? t : -t;
  r.ok = true;
  return r;
}

// ===========================================================================================================================
// Circles that touch two objects with a given radius, and circles that touch three lines.
struct TangentSource {
  bool is_circle = false;
  P2 a, b;             // a line (unbounded) through a and b
  double radius = 0;   // a circle: centre a and this radius
};
namespace detail {
struct Locus {          // the set of centres: a line n.p = d (unit n) or a circle about c
  bool circle = false;
  P2 c;
  double r = 0;
  double nx = 0, ny = 0, d = 0;
};
inline void AddUnique(std::vector<P2>& out, P2 p) {
  for (const P2& q : out)
    if (std::hypot(q.x - p.x, q.y - p.y) <= kTol) return;
  out.push_back(p);
}
inline void LineLine(const Locus& l1, const Locus& l2, std::vector<P2>& out) {
  const double det = l1.nx * l2.ny - l1.ny * l2.nx;
  if (std::fabs(det) < kTol) return;
  AddUnique(out, {(l1.d * l2.ny - l1.ny * l2.d) / det, (l1.nx * l2.d - l1.d * l2.nx) / det});
}
inline void LineCircle(const Locus& l, const Locus& c, std::vector<P2>& out) {
  const double s = l.nx * c.c.x + l.ny * c.c.y - l.d;
  const double h2 = c.r * c.r - s * s, tol = kTol * std::max(1.0, c.r * c.r);
  if (h2 < -tol) return;
  const P2 foot{c.c.x - s * l.nx, c.c.y - s * l.ny};
  if (h2 <= tol) { AddUnique(out, foot); return; }
  const double h = std::sqrt(h2);
  AddUnique(out, {foot.x - h * l.ny, foot.y + h * l.nx});
  AddUnique(out, {foot.x + h * l.ny, foot.y - h * l.nx});
}
inline void CircleCircle(const Locus& c1, const Locus& c2, std::vector<P2>& out) {
  const double dx = c2.c.x - c1.c.x, dy = c2.c.y - c1.c.y, d = std::hypot(dx, dy);
  if (d < kTol) return;
  const double a = (c1.r * c1.r - c2.r * c2.r + d * d) / (2 * d);
  const double h2 = c1.r * c1.r - a * a, tol = kTol * std::max(1.0, c1.r * c1.r);
  if (h2 < -tol) return;
  const P2 base{c1.c.x + a * dx / d, c1.c.y + a * dy / d};
  if (h2 <= tol) { AddUnique(out, base); return; }
  const double h = std::sqrt(h2);
  AddUnique(out, {base.x - h * dy / d, base.y + h * dx / d});
  AddUnique(out, {base.x + h * dy / d, base.y - h * dx / d});
}
inline void Meet(const Locus& p, const Locus& q, std::vector<P2>& out) {
  if (!p.circle && !q.circle) LineLine(p, q, out);
  else if (!p.circle) LineCircle(p, q, out);
  else if (!q.circle) LineCircle(q, p, out);
  else CircleCircle(p, q, out);
}
// The centres of circles of radius r touching the object: lines r to either side of a line, circles about a circle at R + r and |R - r|.
inline bool Loci(const TangentSource& o, double r, std::vector<Locus>& out) {
  if (!o.is_circle) {
    const double len = std::hypot(o.b.x - o.a.x, o.b.y - o.a.y);
    if (!(len > 0)) return false;
    Locus l;
    l.nx = -(o.b.y - o.a.y) / len;
    l.ny = (o.b.x - o.a.x) / len;
    const double d0 = l.nx * o.a.x + l.ny * o.a.y;
    l.d = d0 + r;
    out.push_back(l);
    l.d = d0 - r;
    out.push_back(l);
    return true;
  }
  if (!(o.radius > 0)) return false;
  Locus c;
  c.circle = true;
  c.c = o.a;
  c.r = o.radius + r;
  out.push_back(c);
  c.r = std::fabs(o.radius - r);
  if (c.r > kTol) out.push_back(c);
  return true;
}
}  // namespace detail

// All distinct centres of circles of the radius that touch both objects (a line is taken as unbounded, a circle touches from outside or inside). No result for a radius that is not a
// positive number, a line without length, a circle without radius, two parallel lines or two concentric circles (no isolated centre).
inline std::vector<P2> CircleCentresTwoObjectsRadius(const TangentSource& o1, const TangentSource& o2, double radius) {
  std::vector<P2> out;
  if (!std::isfinite(radius) || !(radius > 0)) return out;
  std::vector<detail::Locus> l1, l2;
  if (!detail::Loci(o1, radius, l1) || !detail::Loci(o2, radius, l2)) return out;
  for (const detail::Locus& p : l1)
    for (const detail::Locus& q : l2) detail::Meet(p, q, out);
  return out;
}

struct TangentCircle {
  P2 centre;
  double radius = 0;
};
// The circles that touch three unbounded lines (each given by two points): with signs s_i the centre and radius solve s_i (n_i.p - d_i) = r, a 3 x 3 system. Three lines in general
// position give four circles, two parallel lines with a crossing line two, three parallel or concurrent lines none.
inline std::vector<TangentCircle> CirclesTangentToThreeLines(const TangentSource lines[3]) {
  std::vector<TangentCircle> out;
  double n[3][2], d[3];
  for (int i = 0; i < 3; ++i) {
    const double dx = lines[i].b.x - lines[i].a.x, dy = lines[i].b.y - lines[i].a.y, len = std::hypot(dx, dy);
    if (!(len > 0)) return out;
    n[i][0] = -dy / len;
    n[i][1] = dx / len;
    d[i] = n[i][0] * lines[i].a.x + n[i][1] * lines[i].a.y;
  }
  for (int mask = 0; mask < 8; ++mask) {
    double m[3][3], rhs[3];
    for (int i = 0; i < 3; ++i) {
      const double s = (mask >> i & 1) ? -1.0 : 1.0;
      m[i][0] = s * n[i][0];
      m[i][1] = s * n[i][1];
      m[i][2] = -1.0;
      rhs[i] = s * d[i];
    }
    auto det3 = [](double a[3][3]) {
      return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    };
    const double det = det3(m);
    if (std::fabs(det) < detail::kTol) continue;
    double sol[3];
    for (int k = 0; k < 3; ++k) {
      double t[3][3];
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) t[i][j] = j == k ? rhs[i] : m[i][j];
      sol[k] = det3(t) / det;
    }
    if (!(sol[2] > detail::kTol)) continue;
    TangentCircle c;
    c.centre = {sol[0], sol[1]};
    c.radius = sol[2];
    out.push_back(c);
  }
  return out;
}

// ===========================================================================================================================
// Polyline edits on a polyline with widths. A segment i runs from vertex i to vertex i+1 (the last vertex to the first on a closed polyline).
using sq23::WidePline;
using sq23::WideVertex;

inline size_t WideSegmentCount(const WidePline& pl) { return pl.v.size() < 2 ? 0 : (pl.closed ? pl.v.size() : pl.v.size() - 1); }
// The length of a segment along its arc (the chord when the bulge is 0): chord x sweep / (2 sin(sweep / 2)).
inline double WideSegmentLength(const WidePline& pl, size_t i) {
  const P2 a = pl.v[i].p, b = pl.v[(i + 1) % pl.v.size()].p;
  const double chord = detail::Distance(a, b), bulge = pl.v[i].bulge;
  if (bulge == 0) return chord;
  const double sweep = 4.0 * std::atan(std::fabs(bulge));
  return chord * sweep / (2.0 * std::sin(sweep / 2.0));
}
// Taper: the width grows in a straight line along the length of the polyline from `start_width` at the first vertex to `end_width` at the end (the first vertex again for a closed
// one); each segment gets the widths at its two ends. Refused (unchanged) for fewer than two vertices, no length, or a width that is negative or not finite.
inline bool TaperWidths(WidePline& pl, double start_width, double end_width) {
  if (!std::isfinite(start_width) || !std::isfinite(end_width) || start_width < 0 || end_width < 0) return false;
  const size_t segs = WideSegmentCount(pl);
  if (segs == 0) return false;
  double total = 0;
  for (size_t i = 0; i < segs; ++i) total += WideSegmentLength(pl, i);
  if (!(total > 0)) return false;
  double run = 0;
  for (size_t i = 0; i < segs; ++i) {
    const double len = WideSegmentLength(pl, i);
    pl.v[i].w0 = start_width + (end_width - start_width) * run / total;
    run += len;
    pl.v[i].w1 = start_width + (end_width - start_width) * run / total;
  }
  return true;
}

struct BreakResult {
  bool ok = false;
  std::vector<WidePline> parts;
};
// Break between vertex i and vertex j (i < j): the segments and vertices between them go. An open polyline leaves the part from its start to vertex i and the part from vertex j to its
// end, each only when it keeps two vertices or more. A closed polyline opens into one polyline that runs from vertex j round to vertex i. The end of a part has bulge and widths 0.
// Refused when i >= j, j is past the last vertex or there are fewer than two vertices.
inline BreakResult BreakBetweenVertices(const WidePline& pl, size_t i, size_t j) {
  BreakResult r;
  const size_t n = pl.v.size();
  if (n < 2 || i >= j || j >= n) return r;
  auto close_off = [](WidePline& p) {
    p.v.back().bulge = 0;
    p.v.back().w0 = 0;
    p.v.back().w1 = 0;
  };
  if (pl.closed) {
    WidePline p;
    for (size_t k = j; k < n; ++k) p.v.push_back(pl.v[k]);
    for (size_t k = 0; k <= i; ++k) p.v.push_back(pl.v[k]);
    close_off(p);
    r.parts.push_back(p);
  } else {
    if (i >= 1) {
      WidePline p;
      for (size_t k = 0; k <= i; ++k) p.v.push_back(pl.v[k]);
      close_off(p);
      r.parts.push_back(p);
    }
    if (j + 1 < n) {
      WidePline p;
      for (size_t k = j; k < n; ++k) p.v.push_back(pl.v[k]);
      r.parts.push_back(p);
    }
  }
  r.ok = true;
  return r;
}

// Move vertex i to a new place; every bulge and width stays as it was (an arc segment keeps its sweep and follows its new chord). Refused for a missing vertex or a point that is not finite.
inline bool MoveVertex(WidePline& pl, size_t i, P2 to) {
  if (i >= pl.v.size() || !std::isfinite(to.x) || !std::isfinite(to.y)) return false;
  pl.v[i].p = to;
  return true;
}

// Straighten between vertex i and vertex j (i < j): the vertices between go and segment i becomes one straight segment from vertex i to vertex j, starting with the width that segment i
// had and ending with the width the segment before vertex j had. Refused when i >= j or j is past the last vertex.
inline bool StraightenBetween(WidePline& pl, size_t i, size_t j) {
  if (i >= j || j >= pl.v.size()) return false;
  const double end_width = pl.v[j - 1].w1;
  pl.v.erase(pl.v.begin() + static_cast<std::ptrdiff_t>(i) + 1, pl.v.begin() + static_cast<std::ptrdiff_t>(j));
  pl.v[i].bulge = 0;
  pl.v[i].w1 = end_width;
  return true;
}

// Tangent: the bulge of segment i that makes the segment leave vertex i in the given direction (degrees, counter-clockwise from the X axis): tan(half the angle from that direction to the
// chord). A direction along the chord gives 0; one pointing straight back (the arc would be a whole circle) or a segment without length is refused.
inline bool SetSegmentTangent(WidePline& pl, size_t i, double tangent_deg) {
  if (i >= WideSegmentCount(pl) || !std::isfinite(tangent_deg)) return false;
  const P2 a = pl.v[i].p, b = pl.v[(i + 1) % pl.v.size()].p;
  if (!(detail::Distance(a, b) > 0)) return false;
  double delta = std::fmod(detail::Degrees(std::atan2(b.y - a.y, b.x - a.x)) - tangent_deg, 360.0);
  if (delta > 180.0) delta -= 360.0;
  if (delta <= -180.0) delta += 360.0;
  if (!(std::fabs(delta) < 180.0 - 1e-9)) return false;
  pl.v[i].bulge = std::tan(delta * kPi / 360.0);
  return true;
}

// ===========================================================================================================================
// Grips.
// A polyline segment dragged to a point becomes the arc through its two ends and that point. Refused for a missing segment or a point in line with the ends.
inline bool ConvertSegmentToArc(Pline& pl, size_t i, P2 through) {
  const size_t n = pl.v.size();
  if (n < 2 || i >= (pl.closed ? n : n - 1)) return false;
  const ThreePointArc arc = ArcThroughThreePoints(pl.v[i].p, through, pl.v[(i + 1) % n].p);
  if (!arc.ok) return false;
  pl.v[i].bulge = arc.bulge;
  return true;
}
// A polyline segment becomes straight (bulge 0); nothing else changes. Refused for a missing segment.
inline bool ConvertSegmentToLine(Pline& pl, size_t i) {
  const size_t n = pl.v.size();
  if (n < 2 || i >= (pl.closed ? n : n - 1)) return false;
  pl.v[i].bulge = 0;
  return true;
}
// The radius grip of a circle or arc dragged to a point: the new radius is the distance from the centre; centre and arc angles stay. Refused for other objects and a point on the
// centre or not finite.
inline bool SetRadiusFromGrip(Ent& e, P2 grip) {
  if (e.kind != EntKind::Circle && e.kind != EntKind::Arc) return false;
  const double r = detail::Distance(e.c, grip);
  if (!std::isfinite(r) || !(r > 0)) return false;
  e.r = r;
  return true;
}
// The centre grip of a circle or arc dragged to a point: the centre moves there; radius and arc angles stay.
inline bool MoveCentreFromGrip(Ent& e, P2 to) {
  if ((e.kind != EntKind::Circle && e.kind != EntKind::Arc) || !std::isfinite(to.x) || !std::isfinite(to.y)) return false;
  e.c = to;
  return true;
}

// ===========================================================================================================================
// Point entry.
// From: the point at an offset from a reference point.
inline P2 FromPoint(P2 reference, P2 offset) { return {reference.x + offset.x, reference.y + offset.y}; }
// Mid between two points: halfway between them.
inline P2 MidBetween(P2 p, P2 q) { return {(p.x + q.x) / 2.0, (p.y + q.y) / 2.0}; }

}  // namespace dino8::kernel::cad2d::census2
