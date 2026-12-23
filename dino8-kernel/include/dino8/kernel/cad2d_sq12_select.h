#pragma once

// SQ12 drafting, object selection methods (header only, namespace dino8::kernel::cad2d::sq12): Window, Crossing, Box, Auto, Fence, WPolygon,
// CPolygon, Group, Last, single picks (also several at once and with Shift), the Add and Remove modes, Undo and Single, on lines, circles and
// points in the plane. A region is closed: an object that only touches its edge is touched by it, and a point on the edge is inside.
// Written from plane geometry and the stated behaviour of each method; no vendor code or text.

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq12 {

struct SelObject {
  enum Kind { Line, Circle, Point };
  Kind kind = Line;
  P2 a, b;         // a line from a to b; a circle has its centre in a; a point is a
  double r = 0;    // circle radius
};
namespace sdetail {
inline double Cr(P2 o, P2 a, P2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }
inline bool OnSeg(P2 p, P2 a, P2 b) {
  if (std::fabs(Cr(a, b, p)) > 1e-12 * (1 + std::hypot(b.x - a.x, b.y - a.y))) return false;
  return p.x >= std::min(a.x, b.x) - 1e-12 && p.x <= std::max(a.x, b.x) + 1e-12 && p.y >= std::min(a.y, b.y) - 1e-12 && p.y <= std::max(a.y, b.y) + 1e-12;
}
// Closed segments a-b and c-d share a point (touching and overlapping count).
inline bool SegsMeet(P2 a, P2 b, P2 c, P2 d) {
  const double d1 = Cr(a, b, c), d2 = Cr(a, b, d), d3 = Cr(c, d, a), d4 = Cr(c, d, b);
  if (((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) && ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0))) return true;
  return OnSeg(c, a, b) || OnSeg(d, a, b) || OnSeg(a, c, d) || OnSeg(b, c, d);
}
// The segments cross at a point that is inside both of them and not an end of either.
inline bool SegsCross(P2 a, P2 b, P2 c, P2 d) {
  const double d1 = Cr(a, b, c), d2 = Cr(a, b, d), d3 = Cr(c, d, a), d4 = Cr(c, d, b);
  return ((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) && ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0));
}
inline double DistSeg(P2 p, P2 a, P2 b) {
  const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  double t = l2 == 0 ? 0 : ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}
inline double MaxDistSeg(P2 p, P2 a, P2 b) { return std::max(std::hypot(p.x - a.x, p.y - a.y), std::hypot(p.x - b.x, p.y - b.y)); }
// Closed polygon: the edge counts as inside.
inline bool InPoly(P2 p, const std::vector<P2>& poly) {
  const size_t n = poly.size();
  bool in = false;
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    if (OnSeg(p, poly[j], poly[i])) return true;
    if ((poly[i].y > p.y) != (poly[j].y > p.y)) {
      const double x = poly[j].x + (p.y - poly[j].y) * (poly[i].x - poly[j].x) / (poly[i].y - poly[j].y);
      if (p.x < x) in = !in;
    }
  }
  return in;
}
// An open or closed chain of segments touches the object.
inline bool ChainTouches(const SelObject& o, const std::vector<P2>& pts, bool closed) {
  const size_t n = pts.size();
  const size_t segs = closed ? n : (n > 0 ? n - 1 : 0);
  if (n == 1) {
    if (o.kind == SelObject::Point) return o.a.x == pts[0].x && o.a.y == pts[0].y;
    return false;
  }
  for (size_t i = 0; i < segs; ++i) {
    const P2 p = pts[i], q = pts[(i + 1) % n];
    if (o.kind == SelObject::Point) { if (OnSeg(o.a, p, q)) return true; }
    else if (o.kind == SelObject::Line) { if (SegsMeet(o.a, o.b, p, q)) return true; }
    else if (DistSeg(o.a, p, q) <= o.r + 1e-12 && o.r <= MaxDistSeg(o.a, p, q) + 1e-12) return true;
  }
  return false;
}
// The closed segment a-b lies in the closed polygon: both ends are in it and so is the middle of every piece the boundary cuts the segment into (the cuts are the points where the segment meets
// an edge, a corner included, and the ends of an edge lying along it), so a segment that leaves through a notch and comes back is not inside even when it only touches corners.
inline bool SegmentInside(P2 a, P2 b, const std::vector<P2>& poly) {
  if (!InPoly(a, poly) || !InPoly(b, poly)) return false;
  const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  if (l2 == 0) return true;
  const double len = std::sqrt(l2);
  std::vector<double> ts = {0.0, 1.0};
  const size_t n = poly.size();
  for (size_t i = 0; i < n; ++i) {
    const P2 c = poly[i], d = poly[(i + 1) % n];
    const double ex = d.x - c.x, ey = d.y - c.y, elen = std::hypot(ex, ey);
    const double den = dx * ey - dy * ex;
    if (std::fabs(den) > 1e-12 * len * elen) {
      const double t = ((c.x - a.x) * ey - (c.y - a.y) * ex) / den;
      const double u = ((c.x - a.x) * dy - (c.y - a.y) * dx) / den;
      if (t > 0 && t < 1 && u >= -1e-12 && u <= 1 + 1e-12) ts.push_back(t);
    } else if (std::fabs(Cr(a, b, c)) <= 1e-12 * (1 + len)) {
      for (const P2 q : {c, d}) {
        const double t = ((q.x - a.x) * dx + (q.y - a.y) * dy) / l2;
        if (t > 0 && t < 1) ts.push_back(t);
      }
    }
  }
  std::sort(ts.begin(), ts.end());
  for (size_t i = 0; i + 1 < ts.size(); ++i) {
    if (ts[i + 1] - ts[i] <= 1e-12) continue;
    const double m = 0.5 * (ts[i] + ts[i + 1]);
    if (!InPoly({a.x + m * dx, a.y + m * dy}, poly)) return false;
  }
  return true;
}
inline bool Inside(const SelObject& o, const std::vector<P2>& poly) {
  const size_t n = poly.size();
  if (o.kind == SelObject::Point) return InPoly(o.a, poly);
  if (o.kind == SelObject::Line) return SegmentInside(o.a, o.b, poly);
  if (!InPoly(o.a, poly)) return false;
  for (size_t i = 0; i < n; ++i)
    if (DistSeg(o.a, poly[i], poly[(i + 1) % n]) < o.r - 1e-12) return false;
  return true;
}
inline bool Touches(const SelObject& o, const std::vector<P2>& poly) { return Inside(o, poly) || ChainTouches(o, poly, true); }
inline std::vector<P2> Rect(P2 p, P2 q) {
  const double lx = std::min(p.x, q.x), hx = std::max(p.x, q.x), ly = std::min(p.y, q.y), hy = std::max(p.y, q.y);
  return {{lx, ly}, {hx, ly}, {hx, hy}, {lx, hy}};
}
inline double PickDistance(const SelObject& o, P2 p) {
  if (o.kind == SelObject::Point) return std::hypot(p.x - o.a.x, p.y - o.a.y);
  if (o.kind == SelObject::Line) return DistSeg(p, o.a, o.b);
  return std::fabs(std::hypot(p.x - o.a.x, p.y - o.a.y) - o.r);
}
}  // namespace sdetail

class SelectionSession {
 public:
  // Objects get the numbers 1, 2, 3 ... in the order they are added; the newest has the highest number.
  int Add(const SelObject& o) {
    objs_.push_back(o);
    return static_cast<int>(objs_.size());
  }
  void DefineGroup(const std::string& name, const std::vector<int>& ids) { groups_[name] = ids; }
  void SetRemoveMode(bool on) { remove_ = on; }
  void SetSingle(bool on) { single_ = on; }
  bool Done() const { return done_; }
  std::vector<int> Selected() const { return std::vector<int>(sel_.begin(), sel_.end()); }

  // Objects wholly inside the rectangle / touching the rectangle.
  bool Window(P2 p, P2 q) { return Apply(Where(true, sdetail::Rect(p, q))); }
  bool Crossing(P2 p, P2 q) { return Apply(Where(false, sdetail::Rect(p, q))); }
  // Box: the second corner to the right of the first is a Window, otherwise a Crossing.
  bool Box(P2 p, P2 q) { return q.x > p.x ? Window(p, q) : Crossing(p, q); }
  // Auto: a point on an object (within `aperture`) selects that object, otherwise it is the first corner of a Box ending at `q`.
  bool Auto(P2 p, double aperture, P2 q) {
    const int id = PickId(p, aperture);
    return id > 0 ? Apply({id}) : Box(p, q);
  }
  // Fence: the objects crossed by or touching the open polyline.
  bool Fence(const std::vector<P2>& pts) {
    std::vector<int> hit;
    for (size_t i = 0; i < objs_.size(); ++i)
      if (sdetail::ChainTouches(objs_[i], pts, false)) hit.push_back(static_cast<int>(i) + 1);
    return Apply(hit);
  }
  bool WPolygon(const std::vector<P2>& poly) { return poly.size() < 3 ? false : Apply(Where(true, poly)); }
  bool CPolygon(const std::vector<P2>& poly) { return poly.size() < 3 ? false : Apply(Where(false, poly)); }
  bool Group(const std::string& name) {
    const auto it = groups_.find(name);
    if (it == groups_.end()) return false;
    std::vector<int> hit;
    for (int id : it->second)
      if (id >= 1 && id <= static_cast<int>(objs_.size())) hit.push_back(id);
    return Apply(hit);
  }
  // The newest object.
  bool Last() { return objs_.empty() ? false : Apply({static_cast<int>(objs_.size())}); }
  // A pick: the nearest object within the aperture (the newest of equally near ones). With `shift` an object that is selected is taken out
  // and one that is not is put in, whatever the mode.
  bool Pick(P2 p, double aperture, bool shift = false) {
    const int id = PickId(p, aperture);
    if (id == 0) return false;
    if (shift) return ApplyChange({id}, !sel_.count(id));
    return Apply({id});
  }
  // Several picks in one operation (Multiple).
  bool PickMultiple(const std::vector<P2>& pts, double aperture) {
    std::vector<int> hit;
    for (P2 p : pts) {
      const int id = PickId(p, aperture);
      if (id > 0 && std::find(hit.begin(), hit.end(), id) == hit.end()) hit.push_back(id);
    }
    return Apply(hit);
  }
  // Undo: back to the set before the last operation that changed it.
  bool Undo() {
    if (history_.empty()) return false;
    sel_ = history_.back();
    history_.pop_back();
    done_ = false;
    return true;
  }

 private:
  std::vector<int> Where(bool wholly, const std::vector<P2>& poly) const {
    std::vector<int> hit;
    for (size_t i = 0; i < objs_.size(); ++i)
      if (wholly ? sdetail::Inside(objs_[i], poly) : sdetail::Touches(objs_[i], poly)) hit.push_back(static_cast<int>(i) + 1);
    return hit;
  }
  int PickId(P2 p, double aperture) const {
    int best = 0;
    double bd = 0;
    for (size_t i = 0; i < objs_.size(); ++i) {
      const double d = sdetail::PickDistance(objs_[i], p);
      if (d <= aperture && (best == 0 || d <= bd)) { best = static_cast<int>(i) + 1; bd = d; }
    }
    return best;
  }
  bool Apply(const std::vector<int>& hit) { return ApplyChange(hit, !remove_); }
  bool ApplyChange(const std::vector<int>& hit, bool add) {
    if (done_ || hit.empty()) return false;
    const std::set<int> before = sel_;
    for (int id : hit) {
      if (add) sel_.insert(id);
      else sel_.erase(id);
    }
    if (sel_ == before) return false;
    history_.push_back(before);
    if (single_) done_ = true;
    return true;
  }
  std::vector<SelObject> objs_;
  std::map<std::string, std::vector<int>> groups_;
  std::set<int> sel_;
  std::vector<std::set<int>> history_;
  bool remove_ = false, single_ = false, done_ = false;
};

}  // namespace dino8::kernel::cad2d::sq12
