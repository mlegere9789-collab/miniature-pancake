#include "dino8/kernel/sq17_bim_site.h"

#include <cmath>

namespace dino8::kernel::sq17 {

namespace {
// Integral over a triangle of area `area` of the positive part of the linear function with vertex values a, b, c.
double PositivePart(double a, double b, double c, double area) {
  const double v[3] = {a, b, c};
  int pos = 0;
  for (double x : v)
    if (x > 0.0) ++pos;
  if (pos == 0) return 0.0;
  if (pos == 3) return area * (a + b + c) / 3.0;
  if (pos == 1) {
    double p = 0, n1 = 0, n2 = 0;
    for (int i = 0; i < 3; ++i)
      if (v[i] > 0.0) {
        p = v[i];
        n1 = v[(i + 1) % 3];
        n2 = v[(i + 2) % 3];
      }
    const double t1 = p / (p - n1), t2 = p / (p - n2);
    return area * t1 * t2 * p / 3.0;
  }
  // two positive vertices: the whole integral minus the negative part (the negated function has a single positive vertex)
  return area * (a + b + c) / 3.0 + PositivePart(-a, -b, -c, area);
}
}  // namespace

TinCutFill CutAndFillTin(const TinSurface& e, const TinSurface& p) {
  TinCutFill r;
  if (e.verts.size() != p.verts.size() || e.tris != p.tris) { r.error = "the two surfaces must share one triangulation"; return r; }
  if (e.tris.empty()) { r.error = "there is no triangle"; return r; }
  const int n = static_cast<int>(e.verts.size());
  for (size_t i = 0; i < e.verts.size(); ++i)
    if (e.verts[i].x != p.verts[i].x || e.verts[i].y != p.verts[i].y) { r.error = "the plan positions of the two surfaces differ"; return r; }
  for (const auto& t : e.tris)
    for (int k : t)
      if (k < 0 || k >= n) { r.error = "a triangle refers to a vertex that does not exist"; return r; }
  for (const auto& t : e.tris) {
    const SurfPoint& a = e.verts[t[0]];
    const SurfPoint& b = e.verts[t[1]];
    const SurfPoint& c = e.verts[t[2]];
    const double area = std::fabs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) / 2.0;
    const double d0 = p.verts[t[0]].z - a.z, d1 = p.verts[t[1]].z - b.z, d2 = p.verts[t[2]].z - c.z;
    r.fill += PositivePart(d0, d1, d2, area);
    r.cut += PositivePart(-d0, -d1, -d2, area);
  }
  r.net = r.fill - r.cut;
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq17
