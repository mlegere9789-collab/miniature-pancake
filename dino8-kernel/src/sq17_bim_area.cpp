#include "dino8/kernel/sq17_bim_area.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

namespace {
constexpr double kEps = 1e-9;

double Cross(AreaPt a, AreaPt b, AreaPt c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
double SignedArea(const std::vector<AreaPt>& p) {
  double s = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    const AreaPt& a = p[i];
    const AreaPt& b = p[(i + 1) % p.size()];
    s += a.x * b.y - b.x * a.y;
  }
  return s / 2.0;
}
double DistToSegment(AreaPt p, AreaPt a, AreaPt b) {
  const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0.0;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}
double DistToBoundary(AreaPt p, const std::vector<AreaPt>& poly) {
  double d = 1e300;
  for (size_t i = 0; i < poly.size(); ++i) d = std::min(d, DistToSegment(p, poly[i], poly[(i + 1) % poly.size()]));
  return d;
}
// strictly inside a counter-clockwise convex polygon, further than kEps from every edge
bool StrictlyInside(AreaPt p, const std::vector<AreaPt>& poly) {
  for (size_t i = 0; i < poly.size(); ++i) {
    const AreaPt& a = poly[i];
    const AreaPt& b = poly[(i + 1) % poly.size()];
    if (Cross(a, b, p) <= kEps * std::hypot(b.x - a.x, b.y - a.y)) return false;
  }
  return true;
}
bool Convex(const std::vector<AreaPt>& p) {  // counter-clockwise, collinear vertices allowed
  for (size_t i = 0; i < p.size(); ++i)
    if (Cross(p[i], p[(i + 1) % p.size()], p[(i + 2) % p.size()]) < -kEps) return false;
  return true;
}
// Splits a convex polygon by the line through p and q into the part left of p -> q and the part right of it.
void Split(const std::vector<AreaPt>& poly, AreaPt p, AreaPt q, std::vector<AreaPt>& left, std::vector<AreaPt>& right) {
  const double len = std::hypot(q.x - p.x, q.y - p.y);
  const size_t n = poly.size();
  for (size_t i = 0; i < n; ++i) {
    const AreaPt a = poly[i], b = poly[(i + 1) % n];
    const double sa = Cross(p, q, a) / len, sb = Cross(p, q, b) / len;
    if (sa >= -kEps) left.push_back(a);
    if (sa <= kEps) right.push_back(a);
    if ((sa > kEps && sb < -kEps) || (sa < -kEps && sb > kEps)) {
      const double t = sa / (sa - sb);
      const AreaPt m{a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
      left.push_back(m);
      right.push_back(m);
    }
  }
}
AreaPartition Fail(const char* why) {
  AreaPartition e;
  e.error = why;
  return e;
}
}  // namespace

AreaPartition PartitionByBoundaryLines(const std::vector<AreaPt>& outer, const std::vector<std::pair<AreaPt, AreaPt>>& lines) {
  AreaPartition r;
  std::vector<AreaPt> poly = outer;
  if (poly.size() < 3) { r.error = "the outer boundary needs at least 3 vertices"; return r; }
  const double a0 = SignedArea(poly);
  if (!(std::fabs(a0) > kEps)) { r.error = "the outer boundary encloses no area"; return r; }
  if (a0 < 0) std::reverse(poly.begin(), poly.end());
  if (!Convex(poly)) { r.error = "the outer boundary must be convex"; return r; }
  r.faces.push_back(poly);
  r.total = std::fabs(a0);
  for (const auto& ln : lines) {
    const AreaPt p = ln.first, q = ln.second;
    if (!(std::hypot(q.x - p.x, q.y - p.y) > kEps)) { return Fail("a boundary line has no length"); }
    const AreaPt mid{(p.x + q.x) / 2.0, (p.y + q.y) / 2.0};
    size_t f = r.faces.size();
    for (size_t i = 0; i < r.faces.size(); ++i)
      if (StrictlyInside(mid, r.faces[i])) { f = i; break; }
    if (f == r.faces.size()) { return Fail("a boundary line does not run through the inside of an area"); }
    if (DistToBoundary(p, r.faces[f]) > kEps || DistToBoundary(q, r.faces[f]) > kEps) { return Fail("a boundary line does not end on the boundary of the area it divides"); }
    std::vector<AreaPt> left, right;
    Split(r.faces[f], p, q, left, right);
    if (left.size() < 3 || right.size() < 3) { return Fail("a boundary line does not divide the area"); }
    r.faces[f] = left;
    r.faces.push_back(right);
  }
  for (const auto& f : r.faces) r.areas.push_back(std::fabs(SignedArea(f)));
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq17
