#include "dino8/kernel/sq27_bim_site.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <utility>

namespace dino8::kernel::sq27 {

namespace {

double Cross2(const SP& o, const SP& a, const SP& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }

}  // namespace

std::vector<int> OutlinePoints(const std::vector<SP>& p) {
  std::vector<int> idx(p.size());
  std::iota(idx.begin(), idx.end(), 0);
  std::sort(idx.begin(), idx.end(), [&](int a, int b) {
    if (p[a].x != p[b].x) return p[a].x < p[b].x;
    if (p[a].y != p[b].y) return p[a].y < p[b].y;
    return a < b;
  });
  idx.erase(std::unique(idx.begin(), idx.end(), [&](int a, int b) { return p[a].x == p[b].x && p[a].y == p[b].y; }), idx.end());
  if (idx.size() < 3) return idx;
  std::vector<int> hull(2 * idx.size());
  size_t k = 0;
  for (size_t i = 0; i < idx.size(); ++i) {
    while (k >= 2 && Cross2(p[hull[k - 2]], p[hull[k - 1]], p[idx[i]]) <= 0) --k;
    hull[k++] = idx[i];
  }
  for (size_t i = idx.size() - 1, t = k + 1; i > 0; --i) {
    while (k >= t && Cross2(p[hull[k - 2]], p[hull[k - 1]], p[idx[i - 1]]) <= 0) --k;
    hull[k++] = idx[i - 1];
  }
  hull.resize(k - 1);
  return hull;
}

ReducedSurface ReduceSurfacePoints(const std::vector<SP>& points, double keep_percent) {
  ReducedSurface r;
  const int n = static_cast<int>(points.size());
  if (n < 3) {
    r.error = "a surface needs at least 3 points";
    return r;
  }
  if (!(keep_percent > 0.0) || !(keep_percent <= 100.0)) {
    r.error = "the percentage to keep must be above 0 and at most 100";
    return r;
  }
  const std::vector<int> hull = OutlinePoints(points);
  std::vector<char> pinned(static_cast<size_t>(n), 0);
  for (int h : hull) pinned[static_cast<size_t>(h)] = 1;
  r.outline = static_cast<int>(hull.size());
  r.target = static_cast<int>(std::floor(n * keep_percent / 100.0 + 0.5));
  const int keep = std::max(r.target, r.outline);
  // deviation of every free point from the mean of its 4 nearest neighbours
  std::vector<std::pair<double, int>> rank;
  for (int i = 0; i < n; ++i) {
    if (pinned[static_cast<size_t>(i)]) continue;
    std::vector<std::pair<double, int>> dist;
    for (int j = 0; j < n; ++j) {
      if (j == i) continue;
      const double dx = points[static_cast<size_t>(j)].x - points[static_cast<size_t>(i)].x;
      const double dy = points[static_cast<size_t>(j)].y - points[static_cast<size_t>(i)].y;
      dist.push_back({dx * dx + dy * dy, j});
    }
    std::sort(dist.begin(), dist.end());
    const size_t m = std::min<size_t>(4, dist.size());
    double sum = 0;
    for (size_t q = 0; q < m; ++q) sum += points[static_cast<size_t>(dist[q].second)].z;
    rank.push_back({std::fabs(points[static_cast<size_t>(i)].z - sum / static_cast<double>(m)), i});
  }
  std::sort(rank.begin(), rank.end());
  const int drop = n - keep;
  std::vector<char> gone(static_cast<size_t>(n), 0);
  for (int q = 0; q < drop; ++q) gone[static_cast<size_t>(rank[static_cast<size_t>(q)].second)] = 1;
  for (int i = 0; i < n; ++i)
    if (!gone[static_cast<size_t>(i)]) r.kept.push_back(i);
  r.ok = true;
  return r;
}

ContourResult ContourLines(const std::vector<SP>& v, const std::vector<std::array<int, 3>>& tris, double interval, double base) {
  ContourResult r;
  if (!(interval > 0.0)) {
    r.error = "the interval must be positive";
    return r;
  }
  const int nv = static_cast<int>(v.size());
  for (const auto& t : tris)
    for (int k = 0; k < 3; ++k)
      if (t[static_cast<size_t>(k)] < 0 || t[static_cast<size_t>(k)] >= nv) {
        r.error = "a triangle uses a vertex that does not exist";
        return r;
      }
  r.ok = true;
  if (tris.empty()) return r;
  double zmin = 1e300, zmax = -1e300;
  for (const auto& t : tris)
    for (int k = 0; k < 3; ++k) {
      zmin = std::min(zmin, v[static_cast<size_t>(t[static_cast<size_t>(k)])].z);
      zmax = std::max(zmax, v[static_cast<size_t>(t[static_cast<size_t>(k)])].z);
    }
  const double eps = 1e-9 * interval;
  const double k0 = std::floor((zmin - base) / interval) + 1.0;
  if ((zmax - zmin) / interval > 100000.0) {
    r.ok = false;
    r.error = "too many contour levels";
    return r;
  }
  for (double k = k0;; k += 1.0) {
    const double level = base + k * interval;
    if (!(level < zmax - eps)) break;
    if (!(level > zmin + eps)) continue;
    ContourLevel lv;
    lv.level = level;
    for (const auto& t : tris) {
      const SP* p[3] = {&v[static_cast<size_t>(t[0])], &v[static_cast<size_t>(t[1])], &v[static_cast<size_t>(t[2])]};
      const bool up[3] = {p[0]->z >= level, p[1]->z >= level, p[2]->z >= level};
      const int ups = (up[0] ? 1 : 0) + (up[1] ? 1 : 0) + (up[2] ? 1 : 0);
      if (ups == 0 || ups == 3) continue;
      const bool lone_state = ups == 1;                      // the odd vertex is the single one above, or the single one below
      int lone = 0;
      for (int i = 0; i < 3; ++i)
        if (up[i] == lone_state) lone = i;
      SP ends[2];
      int e = 0;
      for (int i = 0; i < 3; ++i) {
        if (i == lone) continue;
        const double f = (level - p[lone]->z) / (p[i]->z - p[lone]->z);
        ends[e++] = {p[lone]->x + f * (p[i]->x - p[lone]->x), p[lone]->y + f * (p[i]->y - p[lone]->y), level};
      }
      const double dx = ends[1].x - ends[0].x, dy = ends[1].y - ends[0].y;
      if (dx == 0.0 && dy == 0.0) continue;                  // the level only touches a vertex
      lv.segments.push_back({ends[0], ends[1]});
      lv.length += std::sqrt(dx * dx + dy * dy);
    }
    r.levels.push_back(lv);
  }
  return r;
}

}  // namespace dino8::kernel::sq27
