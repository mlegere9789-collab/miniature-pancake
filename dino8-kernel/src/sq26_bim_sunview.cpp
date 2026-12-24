#include "dino8/kernel/sq26_bim_sunview.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel {

SunView MakeSunView(double altitude_deg, double azimuth_deg) {
  SunView v;
  if (!(altitude_deg > 0.0 && altitude_deg <= 90.0)) {
    v.error = "the sun altitude must be above 0 and at most 90 degrees";
    return v;
  }
  if (!std::isfinite(azimuth_deg)) {
    v.error = "the sun azimuth must be finite";
    return v;
  }
  const double rad = 3.14159265358979323846 / 180.0;
  const double a = altitude_deg * rad, b = azimuth_deg * rad;
  v.sun = {std::sin(b) * std::cos(a), std::cos(b) * std::cos(a), std::sin(a)};
  v.up = {-std::sin(a) * std::sin(b), -std::sin(a) * std::cos(b), std::cos(a)};
  const std::array<double, 3> d = {-v.sun[0], -v.sun[1], -v.sun[2]};
  v.right = {d[1] * v.up[2] - d[2] * v.up[1], d[2] * v.up[0] - d[0] * v.up[2], d[0] * v.up[1] - d[1] * v.up[0]};
  v.ok = true;
  return v;
}

namespace {
double Dot(const std::array<double, 3>& a, const std::array<double, 3>& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
}  // namespace

ViewPoint ProjectToSunView(const SunView& view, const std::array<double, 3>& p) {
  ViewPoint r;
  r.u = Dot(p, view.right);
  r.v = Dot(p, view.up);
  r.depth = Dot(p, view.sun);
  return r;
}

bool FaceFacesSun(const SunView& view, const std::array<double, 3>& normal) { return Dot(normal, view.sun) > 0.0; }

double ProjectedFaceArea(const SunView& view, const std::array<double, 3>& normal, double area) { return area * std::max(0.0, Dot(normal, view.sun)); }

double SilhouetteArea(const SunView& view, const std::vector<std::array<double, 3>>& points) {
  std::vector<std::pair<double, double>> p;
  for (const auto& q : points) {
    const ViewPoint v = ProjectToSunView(view, q);
    p.emplace_back(v.u, v.v);
  }
  std::sort(p.begin(), p.end());
  p.erase(std::unique(p.begin(), p.end()), p.end());
  if (p.size() < 3) return 0.0;
  auto cross = [](const std::pair<double, double>& o, const std::pair<double, double>& a, const std::pair<double, double>& b) {
    return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
  };
  std::vector<std::pair<double, double>> h(2 * p.size());
  size_t k = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0) --k;
    h[k++] = p[i];
  }
  for (size_t i = p.size() - 1, t = k + 1; i > 0; --i) {
    while (k >= t && cross(h[k - 2], h[k - 1], p[i - 1]) <= 0) --k;
    h[k++] = p[i - 1];
  }
  h.resize(k - 1);
  double twice = 0.0;
  for (size_t i = 0; i < h.size(); ++i) {
    const auto& a = h[i];
    const auto& b = h[(i + 1) % h.size()];
    twice += a.first * b.second - b.first * a.second;
  }
  return std::fabs(twice) * 0.5;
}

}  // namespace dino8::kernel
