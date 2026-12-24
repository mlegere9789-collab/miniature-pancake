#pragma once

// Object-snap overrides typed at a point prompt, and the centre of a closed shape (header only, namespace dino8::kernel::cad2d::sq14).
//  * ParseOsnapKeywords: a comma-separated list of keywords such as "MID,CEN" (any case, each written in full or cut to at least its first
//    three letters) gives the snap bits of cad2d_sysvars.h and the Quick modifier; NONE alone clears every mode.
//  * OverrideSnap: the point a typed override gives for a pick, from segments, arcs, ellipses and closed polygons, by closed forms:
//    END the ends of segments and arcs, MID the middles of segments, CEN the centres of arcs, ellipses and closed polygons (the centre of
//    area for a polygon), QUA the four quadrant points of arcs and ellipses, PER the foot of the perpendicular from a base point.
//    INT (SQ23) the crossings of two objects under the pick (segments, arcs, circles and polyline sides). END of a polyline is every vertex.
//    Objects whose outline passes within the aperture of the pick are searched; the nearest candidate wins, with Quick the first one found.
// Written from the geometry of each point (no look-up of any other program).

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq14 {

// ===========================================================================================================================
// Keywords.
struct OsnapKeywords {
  int mask = 0;        // sv::SnapBit values
  bool quick = false;  // the Quick modifier
  bool none = false;   // NONE: no mode at all
};

inline bool ParseOsnapKeywords(const std::string& text, OsnapKeywords& out) {
  struct Kw { const char* name; int bit; };
  static const Kw kws[] = {{"ENDPOINT", sv::kSnapEndpoint},        {"MIDPOINT", sv::kSnapMidpoint},       {"CENTER", sv::kSnapCenter},
                           {"NODE", sv::kSnapNode},                {"QUADRANT", sv::kSnapQuadrant},       {"INTERSECTION", sv::kSnapIntersection},
                           {"INSERTION", sv::kSnapInsertion},      {"PERPENDICULAR", sv::kSnapPerpendicular}, {"TANGENT", sv::kSnapTangent},
                           {"NEAREST", sv::kSnapNearest},          {"APPARENT", sv::kSnapApparentIntersection}, {"EXTENSION", sv::kSnapExtension},
                           {"PARALLEL", sv::kSnapParallel},        {"QUICK", 0},                          {"NONE", -1}};
  std::vector<std::string> items;
  size_t pos = 0;
  while (true) {
    const size_t comma = text.find(',', pos);
    items.push_back(sv::Up(sv::Trim(text.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos))));
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  OsnapKeywords r;
  for (const std::string& w : items) {
    if (w.size() < 3) return false;
    bool found = false;
    for (const Kw& k : kws) {
      const std::string full = k.name;
      if (w.size() > full.size() || full.compare(0, w.size(), w) != 0) continue;
      found = true;
      if (k.bit == -1) r.none = true;
      else if (k.bit == 0) r.quick = true;
      else r.mask |= k.bit;
      break;
    }
    if (!found) return false;
  }
  if (r.none && (r.mask != 0 || r.quick || items.size() != 1)) return false;
  out = r;
  return true;
}

// ===========================================================================================================================
// Closed shapes.
struct SnapSeg { P2 a, b; };
struct SnapArc {  // a circle (sweep 360) or the arc that runs counter-clockwise from a0 over `sweep` degrees
  P2 c;
  double r = 1, a0_deg = 0, sweep_deg = 360;
};
struct SnapEllipse {
  P2 c;
  double rx = 1, ry = 1, rot_deg = 0;  // semi-axes and the direction of the first axis
};
struct SnapPoly {
  std::vector<P2> v;
  bool closed = true;
};
struct SnapSeg3 { double ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0; };  // a segment in space, seen from above (along the Z axis)
struct SnapScene {
  std::vector<SnapSeg> segs;
  std::vector<SnapArc> arcs;
  std::vector<SnapEllipse> ellipses;
  std::vector<SnapPoly> polys;
  std::vector<P2> nodes;         // point objects (NOD)
  std::vector<SnapSeg3> segs3;   // segments in space, for the apparent intersection (APP)
};

// The centre of area of a closed polygon (any winding), computed about its first vertex so that far-away coordinates keep their digits.
// False for an open polygon or a polygon of zero area (fewer than three vertices, or all on one line).
inline bool PolygonCentre(const SnapPoly& poly, P2& out) {
  const size_t n = poly.v.size();
  if (!poly.closed) return false;
  double a2 = 0, cx = 0, cy = 0;
  const P2 o = poly.v[0];
  for (size_t i = 0; i < n; ++i) {
    const P2 p{poly.v[i].x - o.x, poly.v[i].y - o.y}, q{poly.v[(i + 1) % n].x - o.x, poly.v[(i + 1) % n].y - o.y};
    const double cr = p.x * q.y - q.x * p.y;
    a2 += cr;
    cx += (p.x + q.x) * cr;
    cy += (p.y + q.y) * cr;
  }
  if (std::fabs(a2) < 1e-300) return false;
  out = {o.x + cx / (3.0 * a2), o.y + cy / (3.0 * a2)};
  return true;
}

namespace detail {
constexpr double kDeg = 3.14159265358979323846 / 180.0;
constexpr double kFullTurn = 360.0;  // degrees in a full circle
// The kinds of snappable object, in the order OverrideSnap visits them.
constexpr int kKindSegment = 0, kKindArc = 1, kKindEllipse = 2, kKindPolygon = 3, kKindNode = 4;
inline bool OnArc(const SnapArc& a, double ang_deg) {
  if (a.sweep_deg >= kFullTurn) return true;
  double d = std::fmod(ang_deg - a.a0_deg, kFullTurn);
  if (d < -1e-9) d += kFullTurn;  // an angle a rounding error before the start still counts as the start
  return d <= a.sweep_deg + 1e-9;
}
inline P2 OnCircle(const SnapArc& a, double ang_deg) { return {a.c.x + a.r * std::cos(ang_deg * kDeg), a.c.y + a.r * std::sin(ang_deg * kDeg)}; }
}  // namespace detail

// The points one object gives for a snap bit (`base` is the point the perpendicular is dropped from).
inline void ObjectPoints(const SnapScene& sc, int kind, size_t index, int bit, P2 base, std::vector<P2>& out) {
  using namespace detail;
  if (kind == kKindSegment) {
    const SnapSeg& s = sc.segs[index];
    if (bit == sv::kSnapEndpoint) { out.push_back(s.a); out.push_back(s.b); }
    else if (bit == sv::kSnapMidpoint) out.push_back({(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2});
    else if (bit == sv::kSnapPerpendicular) {
      const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, l2 = dx * dx + dy * dy;
      if (l2 <= 0) return;
      const double t = ((base.x - s.a.x) * dx + (base.y - s.a.y) * dy) / l2;
      if (t >= 0 && t <= 1) out.push_back({s.a.x + t * dx, s.a.y + t * dy});
    }
  } else if (kind == kKindArc) {
    const SnapArc& a = sc.arcs[index];
    if (bit == sv::kSnapEndpoint && a.sweep_deg < 360.0) { out.push_back(OnCircle(a, a.a0_deg)); out.push_back(OnCircle(a, a.a0_deg + a.sweep_deg)); }
    else if (bit == sv::kSnapCenter) out.push_back(a.c);
    else if (bit == sv::kSnapQuadrant) {
      for (int k = 0; k < 4; ++k)
        if (OnArc(a, 90.0 * k)) out.push_back(OnCircle(a, 90.0 * k));
    } else if (bit == sv::kSnapPerpendicular) {
      const double d = std::hypot(base.x - a.c.x, base.y - a.c.y);
      if (d <= 0) return;
      const double ang = std::atan2(base.y - a.c.y, base.x - a.c.x) / kDeg;
      for (int side = 0; side < 2; ++side) {
        const double q = ang + 180.0 * side;
        if (OnArc(a, q)) out.push_back(OnCircle(a, q));
      }
    }
  } else if (kind == kKindEllipse) {
    const SnapEllipse& e = sc.ellipses[index];
    if (bit == sv::kSnapCenter) out.push_back(e.c);
    else if (bit == sv::kSnapQuadrant) {
      const double ca = std::cos(e.rot_deg * kDeg), sa = std::sin(e.rot_deg * kDeg);
      out.push_back({e.c.x + e.rx * ca, e.c.y + e.rx * sa});
      out.push_back({e.c.x - e.ry * sa, e.c.y + e.ry * ca});
      out.push_back({e.c.x - e.rx * ca, e.c.y - e.rx * sa});
      out.push_back({e.c.x + e.ry * sa, e.c.y - e.ry * ca});
    }
  } else if (kind == kKindPolygon && bit == sv::kSnapCenter) {
    P2 c;
    if (PolygonCentre(sc.polys[index], c)) out.push_back(c);
  } else if (kind == kKindPolygon && bit == sv::kSnapEndpoint) {
    for (const P2& v : sc.polys[index].v) out.push_back(v);  // every vertex of a polyline ends a segment (SQ23)
  } else if (kind == kKindNode && bit == sv::kSnapNode) {
    out.push_back(sc.nodes[index]);
  }
}

// How far a pick is from an object's outline.
inline double SegDistance(P2 p, P2 a, P2 b) {
  const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(a.x + t * dx - p.x, a.y + t * dy - p.y);
}
inline double ObjectDistance(const SnapScene& sc, int kind, size_t index, P2 p) {
  using namespace detail;
  if (kind == kKindSegment) return SegDistance(p, sc.segs[index].a, sc.segs[index].b);
  if (kind == kKindArc) {
    const SnapArc& a = sc.arcs[index];
    const double ang = std::atan2(p.y - a.c.y, p.x - a.c.x) / kDeg;
    if (OnArc(a, ang)) return std::fabs(std::hypot(p.x - a.c.x, p.y - a.c.y) - a.r);
    const P2 e0 = OnCircle(a, a.a0_deg), e1 = OnCircle(a, a.a0_deg + a.sweep_deg);
    return std::min(std::hypot(p.x - e0.x, p.y - e0.y), std::hypot(p.x - e1.x, p.y - e1.y));
  }
  if (kind == kKindEllipse) {  // the outline sampled every tenth of a degree of the eccentric angle
    const SnapEllipse& e = sc.ellipses[index];
    const double ca = std::cos(e.rot_deg * kDeg), sa = std::sin(e.rot_deg * kDeg);
    double best = 1e300;
    for (int k = 0; k < 3600; ++k) {
      const double t = 0.1 * k * kDeg;
      const double lx = e.rx * std::cos(t), ly = e.ry * std::sin(t);
      best = std::min(best, std::hypot(e.c.x + lx * ca - ly * sa - p.x, e.c.y + lx * sa + ly * ca - p.y));
    }
    return best;
  }
  if (kind == kKindNode) return std::hypot(p.x - sc.nodes[index].x, p.y - sc.nodes[index].y);
  const SnapPoly& poly = sc.polys[index];
  double best = 1e300;
  for (size_t i = 0; i < poly.v.size(); ++i) best = std::min(best, SegDistance(p, poly.v[i], poly.v[(i + 1) % poly.v.size()]));
  return best;
}

// The crossings of the objects under the pick (SQ23). Objects are the segments, the arcs and circles, and every side of every polyline (a side counts as an object of its
// own; two sides of the same polyline never give a crossing, so a vertex is not an intersection). An object is under the pick when its outline is within `aperture` of it.
// Two objects give their common points: segments cross once (ends included) unless they are parallel; a segment and an arc or circle cross where the line meets the circle
// inside the segment and inside the arc's sweep; two arcs where their circles meet (two points, one when the circles touch) inside both sweeps.
inline void IntersectionPoints(const SnapScene& sc, P2 pick, double aperture, std::vector<P2>& out) {
  using namespace detail;
  struct Obj { bool arc; SnapSeg s; SnapArc a; int group; };
  std::vector<Obj> objs;
  int group = 0;
  for (const SnapSeg& s : sc.segs) { Obj o{false, s, SnapArc(), group++}; objs.push_back(o); }
  for (const SnapArc& a : sc.arcs) { Obj o{true, SnapSeg(), a, group++}; objs.push_back(o); }
  for (const SnapPoly& p : sc.polys) {
    const size_t n = p.v.size();
    const size_t sides = p.closed ? n : (n ? n - 1 : 0);
    for (size_t i = 0; i < sides; ++i) { Obj o{false, SnapSeg{p.v[i], p.v[(i + 1) % n]}, SnapArc(), group}; objs.push_back(o); }
    ++group;
  }
  auto under = [&](const Obj& o) {
    if (!o.arc) return SegDistance(pick, o.s.a, o.s.b) <= aperture;
    const double ang = std::atan2(pick.y - o.a.c.y, pick.x - o.a.c.x) / kDeg;
    if (OnArc(o.a, ang)) return std::fabs(std::hypot(pick.x - o.a.c.x, pick.y - o.a.c.y) - o.a.r) <= aperture;
    const P2 e0 = OnCircle(o.a, o.a.a0_deg), e1 = OnCircle(o.a, o.a.a0_deg + o.a.sweep_deg);
    return std::min(std::hypot(pick.x - e0.x, pick.y - e0.y), std::hypot(pick.x - e1.x, pick.y - e1.y)) <= aperture;
  };
  auto angle_of = [&](const SnapArc& a, P2 p) { return std::atan2(p.y - a.c.y, p.x - a.c.x) / kDeg; };
  for (size_t i = 0; i < objs.size(); ++i)
    for (size_t j = i + 1; j < objs.size(); ++j) {
      const Obj &u = objs[i], &v = objs[j];
      if (u.group == v.group || !under(u) || !under(v)) continue;
      if (!u.arc && !v.arc) {
        const double rx = u.s.b.x - u.s.a.x, ry = u.s.b.y - u.s.a.y, sx = v.s.b.x - v.s.a.x, sy = v.s.b.y - v.s.a.y;
        const double den = rx * sy - ry * sx;
        if (den == 0) continue;
        const double t = ((v.s.a.x - u.s.a.x) * sy - (v.s.a.y - u.s.a.y) * sx) / den, w = ((v.s.a.x - u.s.a.x) * ry - (v.s.a.y - u.s.a.y) * rx) / den;
        if (t < 0 || t > 1 || w < 0 || w > 1) continue;
        out.push_back({u.s.a.x + t * rx, u.s.a.y + t * ry});
      } else if (u.arc != v.arc) {
        const Obj& sg = u.arc ? v : u;
        const Obj& ar = u.arc ? u : v;
        const double dx = sg.s.b.x - sg.s.a.x, dy = sg.s.b.y - sg.s.a.y, fx = sg.s.a.x - ar.a.c.x, fy = sg.s.a.y - ar.a.c.y;
        const double A = dx * dx + dy * dy, B = 2 * (fx * dx + fy * dy), C = fx * fx + fy * fy - ar.a.r * ar.a.r;
        if (A <= 0) continue;
        const double disc = B * B - 4 * A * C;
        if (disc < 0) continue;
        const double sq = std::sqrt(disc);
        const double ts[2] = {(-B - sq) / (2 * A), (-B + sq) / (2 * A)};
        for (int q = 0; q < 2; ++q) {
          if (q == 1 && disc == 0) break;
          if (ts[q] < 0 || ts[q] > 1) continue;
          const P2 p{sg.s.a.x + ts[q] * dx, sg.s.a.y + ts[q] * dy};
          if (OnArc(ar.a, angle_of(ar.a, p))) out.push_back(p);
        }
      } else {
        const double dx = v.a.c.x - u.a.c.x, dy = v.a.c.y - u.a.c.y, d = std::hypot(dx, dy);
        if (d == 0 || d > u.a.r + v.a.r || d < std::fabs(u.a.r - v.a.r)) continue;
        const double a = (u.a.r * u.a.r - v.a.r * v.a.r + d * d) / (2 * d);
        const double h2 = u.a.r * u.a.r - a * a;
        const double h = h2 > 0 ? std::sqrt(h2) : 0;
        const P2 m{u.a.c.x + a * dx / d, u.a.c.y + a * dy / d};
        const P2 pts[2] = {{m.x - h * dy / d, m.y + h * dx / d}, {m.x + h * dy / d, m.y - h * dx / d}};
        for (int q = 0; q < 2; ++q) {
          if (q == 1 && h == 0) break;
          if (OnArc(u.a, angle_of(u.a, pts[q])) && OnArc(v.a, angle_of(v.a, pts[q]))) out.push_back(pts[q]);
        }
      }
    }
}

// The point a typed override list gives for a pick. An object is under the pick when its outline is within `aperture` of the pick (the edge included).
// The points of the modes of the list for every such object (objects in the order segments, arcs, ellipses, polygons; modes in the order of the
// snap bits) are the candidates: the nearest to the pick wins (the first of equals), with Quick the first one found.
inline bool OverrideSnap(const std::string& keywords, const SnapScene& sc, P2 pick, P2 base, double aperture, P2& out) {
  OsnapKeywords k;
  if (!ParseOsnapKeywords(keywords, k) || k.none) return false;
  const size_t counts[5] = {sc.segs.size(), sc.arcs.size(), sc.ellipses.size(), sc.polys.size(), sc.nodes.size()};
  bool have = false;
  double best = 1e300;
  for (int kind = 0; kind < 5; ++kind)
    for (size_t i = 0; i < counts[kind]; ++i) {
      if (ObjectDistance(sc, kind, i, pick) > aperture) continue;
      std::vector<P2> cand;
      for (int bit = 1; bit <= sv::kSnapParallel; bit <<= 1)
        if (k.mask & bit) ObjectPoints(sc, kind, i, bit, base, cand);
      for (const P2& c : cand) {
        if (k.quick) { out = c; return true; }
        const double d = std::hypot(c.x - pick.x, c.y - pick.y);
        if (d < best) { have = true; best = d; out = c; }
      }
    }
  if (k.mask & sv::kSnapIntersection) {
    // The intersection (SQ23): two different objects, both under the pick, that cross (segments, arcs, circles and the sides of polylines); every crossing is a candidate.
    std::vector<P2> cand;
    IntersectionPoints(sc, pick, aperture, cand);
    for (const P2& c : cand) {
      if (k.quick) { out = c; return true; }
      const double d = std::hypot(c.x - pick.x, c.y - pick.y);
      if (d < best) { have = true; best = d; out = c; }
    }
  }
  if (k.mask & sv::kSnapApparentIntersection) {
    // The apparent intersection: two segments in space, both under the pick, whose views from above cross (ends included) in one point; the point is the crossing in the view.
    for (size_t i = 0; i < sc.segs3.size(); ++i)
      for (size_t j = i + 1; j < sc.segs3.size(); ++j) {
        const SnapSeg3 &a = sc.segs3[i], &b = sc.segs3[j];
        if (SegDistance(pick, {a.ax, a.ay}, {a.bx, a.by}) > aperture || SegDistance(pick, {b.ax, b.ay}, {b.bx, b.by}) > aperture) continue;
        const double rx = a.bx - a.ax, ry = a.by - a.ay, sx = b.bx - b.ax, sy = b.by - b.ay;
        const double den = rx * sy - ry * sx;
        if (den == 0) continue;
        const double t = ((b.ax - a.ax) * sy - (b.ay - a.ay) * sx) / den, u = ((b.ax - a.ax) * ry - (b.ay - a.ay) * rx) / den;
        if (t < 0 || t > 1 || u < 0 || u > 1) continue;
        const P2 c{a.ax + t * rx, a.ay + t * ry};
        if (k.quick) { out = c; return true; }
        const double d = std::hypot(c.x - pick.x, c.y - pick.y);
        if (d < best) { have = true; best = d; out = c; }
      }
  }
  return have;
}

// The snap modes in force for one pick: the running modes of OSMODE, unless a typed override list is given, which replaces them for that pick alone; the typed word NONE gives no mode at
// all. -1 when the typed list is not valid.
inline int PickSnapMask(const sv::Store& s, const std::string& typed) {
  if (sv::Trim(typed).empty()) return sv::RunningSnapMask(s);
  OsnapKeywords k;
  if (!ParseOsnapKeywords(typed, k)) return -1;
  return k.none ? 0 : k.mask;
}

}  // namespace dino8::kernel::cad2d::sq14
