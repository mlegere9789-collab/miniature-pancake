// SQ27 bim: tests of include/dino8/kernel/sq27_bim_site.h for the Register rows D8-REVIT-MASS-0030 (reduce the points of a terrain by a percentage to keep) and
// D8-REVIT-CENSUS-0513 (contour lines at a defined interval). Expected values were derived by hand: the deviation ranking of a small integer grid (checked with a separate
// script before the test was written), the contour of a square pyramid (a square of side 2 a (1 - h/H) at height h), a tilted plane (the line x = 2 z), and a separate
// reference implementation of the reduction written in this file (gift-wrapping hull, repeated linear scans) for an irregular point set.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dino8/kernel/sq27_bim_site.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq27;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

// 5 x 5 grid, z = ix + 2 iy, the centre point raised by 20. index = ix + 5 iy.
std::vector<SP> SpikeGrid() {
  std::vector<SP> p;
  for (int iy = 0; iy < 5; ++iy)
    for (int ix = 0; ix < 5; ++ix) p.push_back({static_cast<double>(ix), static_cast<double>(iy), static_cast<double>(ix + 2 * iy) + ((ix == 2 && iy == 2) ? 20.0 : 0.0)});
  return p;
}

// Reference: hull by gift wrapping (strict corners), then ranking by repeated linear scans.
std::vector<int> RefKept(const std::vector<SP>& p, double percent) {
  const int n = static_cast<int>(p.size());
  std::vector<char> pinned(p.size(), 0);
  int start = 0;
  for (int i = 1; i < n; ++i)
    if (p[i].x < p[start].x || (p[i].x == p[start].x && p[i].y < p[start].y)) start = i;
  int cur = start;
  do {
    pinned[cur] = 1;
    int next = (cur + 1) % n;
    for (int j = 0; j < n; ++j) {
      if (j == cur) continue;
      const double cr = (p[next].x - p[cur].x) * (p[j].y - p[cur].y) - (p[next].y - p[cur].y) * (p[j].x - p[cur].x);
      const double dj = (p[j].x - p[cur].x) * (p[j].x - p[cur].x) + (p[j].y - p[cur].y) * (p[j].y - p[cur].y);
      const double dn = (p[next].x - p[cur].x) * (p[next].x - p[cur].x) + (p[next].y - p[cur].y) * (p[next].y - p[cur].y);
      if (cr < 0 || (cr == 0 && dj > dn)) next = j;
    }
    cur = next;
  } while (cur != start);
  // a collinear point on a hull edge is not a corner: gift wrapping takes the farthest, so only corners were pinned
  int hull = 0;
  for (char c : pinned) hull += c;
  std::vector<double> dev(p.size(), -1.0);
  for (int i = 0; i < n; ++i) {
    if (pinned[i]) continue;
    std::vector<char> used(p.size(), 0);
    double sum = 0;
    for (int q = 0; q < 4; ++q) {
      int best = -1;
      double bd = 0;
      for (int j = 0; j < n; ++j) {
        if (j == i || used[j]) continue;
        const double d = (p[j].x - p[i].x) * (p[j].x - p[i].x) + (p[j].y - p[i].y) * (p[j].y - p[i].y);
        if (best < 0 || d < bd) {
          best = j;
          bd = d;
        }
      }
      used[best] = 1;
      sum += p[best].z;
    }
    dev[i] = std::fabs(p[i].z - sum / 4.0);
  }
  const int keep = std::max(static_cast<int>(std::floor(n * percent / 100.0 + 0.5)), hull);
  std::vector<char> gone(p.size(), 0);
  for (int drop = 0; drop < n - keep; ++drop) {
    int best = -1;
    for (int i = 0; i < n; ++i) {
      if (pinned[i] || gone[i]) continue;
      if (best < 0 || dev[i] < dev[best]) best = i;
    }
    gone[best] = 1;
  }
  std::vector<int> out;
  for (int i = 0; i < n; ++i)
    if (!gone[i]) out.push_back(i);
  return out;
}

// D8-REVIT-MASS-0030: "Reduce the number of points in a toposolid by choosing the percentage of points to keep, trading contour accuracy for performance."
// Clauses: (1) the number kept is n x percent / 100 rounded half up; (2) the outline (convex hull corners) is always kept, so a small percentage keeps the hull
// and nothing else; (3) the other points drop in order of increasing deviation from the mean height of their four nearest neighbours, equal deviations dropping
// the lower index first; the point that departs most from its surroundings is the last to go; (4) the kept indices are ascending; 100 percent keeps all;
// (5) refused: fewer than 3 points and a percentage not in (0, 100].
// Hand values (grid z = ix + 2 iy, centre +20; python check of the full order): drop order 5, 6, 8, 10, 15, 16, 18 (deviation 0, by index), 1, 2, 3 (0.75), 9, 14, 19 (1),
// 21, 22, 23 (1.25), 7, 11, 13, 17 (5, the neighbours of the spike), 12 (20, the spike). Hull corners 0, 4, 20, 24.
D8_EXTRA_TEST(Sq27BimReduceTerrainPoints) {
  const std::vector<SP> g = SpikeGrid();
  const ReducedSurface all = ReduceSurfacePoints(g, 100.0);
  std::vector<int> every(25);
  for (int i = 0; i < 25; ++i) every[i] = i;
  d8test::Check(all.ok && all.kept == every && all.target == 25 && all.outline == 4, "100 percent keeps all 25 points; the outline has 4 corners");
  const ReducedSurface a = ReduceSurfacePoints(g, 84.0);
  d8test::Check(a.ok && a.target == 21 && a.kept == std::vector<int>({0, 1, 2, 3, 4, 7, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24}),
                "84 percent of 25 = 21: the four points of zero deviation with the lowest index (5, 6, 8, 10) are dropped");
  const ReducedSurface b = ReduceSurfacePoints(g, 52.0);
  d8test::Check(b.ok && b.target == 13 && b.kept == std::vector<int>({0, 4, 7, 11, 12, 13, 17, 19, 20, 21, 22, 23, 24}), "52 percent = 13 points: the corners, the spike (12) and its neighbours (7, 11, 13, 17) and the 1.0 and 1.25 deviations stay");
  const ReducedSurface c = ReduceSurfacePoints(g, 20.0);
  d8test::Check(c.ok && c.target == 5 && c.kept == std::vector<int>({0, 4, 12, 20, 24}), "20 percent = 5 points: the 4 corners and the spike");
  const ReducedSurface d = ReduceSurfacePoints(g, 10.0);
  d8test::Check(d.ok && d.target == 3 && d.outline == 4 && d.kept == std::vector<int>({0, 4, 20, 24}), "10 percent asks for 3 points but the outline of 4 corners is always kept");
  d8test::Check(ReduceSurfacePoints(g, 82.0).kept.size() == 21 && ReduceSurfacePoints(g, 81.9).kept.size() == 20 && ReduceSurfacePoints(g, 98.0).kept.size() == 25 && ReduceSurfacePoints(g, 97.9).kept.size() == 24 && ReduceSurfacePoints(g, 2.0).kept.size() == 4,
                "rounding half up: 82 percent gives 21 (20.5), 81.9 gives 20, 98 gives 25, 97.9 gives 24; 2 percent leaves the 4 corners");
  d8test::Check(!ReduceSurfacePoints(g, 0.0).ok && !ReduceSurfacePoints(g, -5.0).ok && !ReduceSurfacePoints(g, 100.0001).ok && !ReduceSurfacePoints(g, std::nan("")).ok && ReduceSurfacePoints(g, 0.0001).ok && !ReduceSurfacePoints({{0, 0, 0}, {1, 0, 0}}, 50.0).ok &&
                    ReduceSurfacePoints({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, 50.0).ok && ReduceSurfacePoints({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, 50.0).kept.size() == 3,
                "refused: a percentage of 0, below 0, above 100 or NaN, and fewer than 3 points; three points are all outline points and are kept");
  // an irregular set: pseudo random points with heights from a smooth function plus bumps; the reference implementation must keep the same set
  std::vector<SP> irr;
  unsigned long long seed = 12345;
  auto rnd = [&seed]() {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>((seed >> 33) & 0xFFFFF) / 1048576.0;
  };
  for (int i = 0; i < 60; ++i) {
    const double x = rnd() * 100.0, y = rnd() * 60.0;
    irr.push_back({x, y, 0.05 * x + 0.1 * y + ((i % 7 == 0) ? 3.0 * rnd() : 0.0)});
  }
  bool same = true;
  const double pcts[6] = {95.0, 70.0, 50.0, 33.3, 15.0, 5.0};
  for (double pc : pcts) same = same && ReduceSurfacePoints(irr, pc).kept == RefKept(irr, pc);
  d8test::Check(same, "irregular 60-point set: the kept points equal the reference reduction at 95, 70, 50, 33.3, 15 and 5 percent");
  d8test::Check(ReduceSurfacePoints(irr, 70.0).kept.size() == 42 && ReduceSurfacePoints(irr, 50.0).kept.size() == 30, "70 percent of 60 is 42 points, 50 percent is 30");
  const std::vector<int> h = OutlinePoints({{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}, {2, 2, 0}, {2, 0, 0}, {0, 0, 5}});
  d8test::Check(h == std::vector<int>({0, 1, 2, 3}), "outline: the 4 corners counter-clockwise from the lowest x then y; a point on an edge, the centre and a duplicate of a corner are not outline points");
  d8test::Check(OutlinePoints({{0, 0, 0}, {1, 1, 0}}).size() == 2 && OutlinePoints({}).empty() && OutlinePoints({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}}).size() == 2, "outline: two points are both outline points; three collinear points have the two ends");
  d8test::Check(!ReduceSurfacePoints(g, 0.0).error.empty() && !ReduceSurfacePoints({{0, 0, 0}}, 50.0).error.empty() && ReduceSurfacePoints(g, 50.0).error.empty() && ReduceSurfacePoints(g, 0.0).kept.empty(), "reduction refusals carry a message and keep nothing");
}

// D8-REVIT-CENSUS-0513: "Dino 8 provides Contour Lines, i.e. topographic lines at defined intervals." (statement narrowed to the contour lines of a triangulated surface)
// Clauses: (1) the levels are base + k x interval for whole k, only those strictly between the lowest and the highest vertex; (2) every segment lies at its level (z equal to
// the level at both ends) and its ends are interpolated linearly along the triangle edges; (3) a vertex at the level counts as above it and no double or zero-length segment
// arises; (4) refused: an interval that is not positive, a vertex index outside the list; a flat surface and an empty mesh give no levels.
// Hand values: pyramid with base (+-10, +-10, 0) and apex (0, 0, 8): at height h the contour is a square of half-side 10 (1 - h/8), perimeter 80 (1 - h/8): interval 2 gives
// 60, 40, 20 at 2, 4, 6; base 1 interval 3 gives 70, 40, 10 at 1, 4, 7; base -1 interval 3 gives 60, 30 at 2, 5. Plane z = x/2 on 10 x 4: the line x = 2 z, length 4 at 1, 2, 3, 4.
D8_EXTRA_TEST(Sq27BimContourLinesAtIntervals) {
  const std::vector<SP> pv = {{-10, -10, 0}, {10, -10, 0}, {10, 10, 0}, {-10, 10, 0}, {0, 0, 8}};
  const std::vector<std::array<int, 3>> pt = {{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}};
  const ContourResult a = ContourLines(pv, pt, 2.0, 0.0);
  bool ok = a.ok && a.levels.size() == 3;
  const double want[3] = {60, 40, 20};
  for (size_t i = 0; ok && i < 3; ++i) {
    const double h = 2.0 * (static_cast<double>(i) + 1.0);
    ok = ok && Near(a.levels[i].level, h) && Near(a.levels[i].length, want[i], 1e-9) && a.levels[i].segments.size() == 4;
    const double half = 10.0 * (1.0 - h / 8.0);
    for (const ContourSegment& s : a.levels[i].segments) {
      ok = ok && Near(s.a.z, h, 1e-12) && Near(s.b.z, h, 1e-12) && Near(std::max(std::fabs(s.a.x), std::fabs(s.a.y)), half, 1e-9) && Near(std::max(std::fabs(s.b.x), std::fabs(s.b.y)), half, 1e-9);
    }
  }
  d8test::Check(ok, "pyramid, interval 2: contours at 2, 4, 6 are squares of half-side 7.5, 5, 2.5 (length 60, 40, 20, 4 segments each); the levels 0 and 8 at the base and apex are not drawn");
  const ContourResult b = ContourLines(pv, pt, 3.0, 1.0);
  d8test::Check(b.ok && b.levels.size() == 3 && Near(b.levels[0].level, 1) && Near(b.levels[1].level, 4) && Near(b.levels[2].level, 7) && Near(b.levels[0].length, 70) && Near(b.levels[1].length, 40) && Near(b.levels[2].length, 10),
                "pyramid, base 1 and interval 3: levels 1, 4, 7 with lengths 70, 40, 10");
  const ContourResult c = ContourLines(pv, pt, 3.0, -1.0);
  d8test::Check(c.ok && c.levels.size() == 2 && Near(c.levels[0].level, 2) && Near(c.levels[1].level, 5) && Near(c.levels[0].length, 60) && Near(c.levels[1].length, 30), "pyramid, base -1 and interval 3: levels 2 and 5 (-1 and 8 are outside or on the edge of the range) with lengths 60 and 30");
  const ContourResult e = ContourLines(pv, pt, 0.5, 0.0);
  d8test::Check(e.ok && e.levels.size() == 15 && Near(e.levels[0].level, 0.5) && Near(e.levels[14].level, 7.5) && Near(e.levels[14].length, 80.0 * (1 - 7.5 / 8)) && Near(e.levels[7].length, 80.0 * (1 - 4.0 / 8)), "interval 0.5: 15 levels from 0.5 to 7.5");
  const ContourResult sh = ContourLines(pv, pt, 20.0, 0.0);
  d8test::Check(sh.ok && sh.levels.empty() && ContourLines(pv, pt, 8.0, 0.0).levels.empty() && ContourLines(pv, pt, 7.9, 0.0).levels.size() == 1, "an interval larger than the relief draws nothing; at exactly the relief (8) the apex level is not drawn, just under it one level is");
  // tilted plane z = x / 2 over [0,10] x [0,4], two triangles: the line x = 2 z (length 4) crosses both
  const std::vector<SP> tv = {{0, 0, 0}, {10, 0, 5}, {10, 4, 5}, {0, 4, 0}};
  const ContourResult t = ContourLines(tv, {{0, 1, 2}, {0, 2, 3}}, 1.0, 0.0);
  bool tok = t.ok && t.levels.size() == 4;
  for (size_t i = 0; tok && i < 4; ++i) {
    const double z = static_cast<double>(i) + 1.0;
    tok = tok && Near(t.levels[i].level, z) && Near(t.levels[i].length, 4.0, 1e-9) && t.levels[i].segments.size() == 2;
    for (const ContourSegment& s : t.levels[i].segments) tok = tok && Near(s.a.x, 2 * z, 1e-9) && Near(s.b.x, 2 * z, 1e-9) && Near(s.a.z, z, 1e-12);
  }
  d8test::Check(tok, "plane z = x/2: contours at 1, 2, 3, 4 lie on x = 2, 4, 6, 8, each of length 4, split in two segments by the diagonal");
  const ContourResult t2 = ContourLines(tv, {{0, 1, 2}, {0, 2, 3}}, 2.5, 0.0);
  d8test::Check(t2.ok && t2.levels.size() == 1 && Near(t2.levels[0].level, 2.5) && Near(t2.levels[0].length, 4.0, 1e-9), "interval 2.5 on the same plane: only 2.5 lies below the top 5 (5 itself is the highest level)");
  // levels through vertices: strip of two cells, z = 2 x, vertices at x = 0, 1, 2
  const std::vector<SP> sv = {{0, 0, 0}, {1, 0, 2}, {2, 0, 4}, {0, 3, 0}, {1, 3, 2}, {2, 3, 4}};
  const ContourResult s = ContourLines(sv, {{0, 1, 4}, {0, 4, 3}, {1, 2, 5}, {1, 5, 4}}, 2.0, 0.0);
  d8test::Check(s.ok && s.levels.size() == 1 && Near(s.levels[0].level, 2.0) && s.levels[0].segments.size() == 1 && Near(s.levels[0].length, 3.0, 1e-12) && Near(s.levels[0].segments[0].a.x, 1.0) && Near(s.levels[0].segments[0].b.x, 1.0),
                "a level through a row of vertices (z = 2, x = 1) gives one segment of length 3, not a duplicate or a zero-length one");
  // a terrace: slope z 0 -> 2 over x in [0,1], flat at 2 over [1,2], slope 2 -> 4 over [2,3]; width 3 in y. The level 2 lies on the plateau: with "at the level counts as
  // above" the plateau and the upper slope are above and the contour is the lower edge of the plateau, the line x = 1 (length 3).
  const std::vector<SP> te = {{0, 0, 0}, {1, 0, 2}, {2, 0, 2}, {3, 0, 4}, {0, 3, 0}, {1, 3, 2}, {2, 3, 2}, {3, 3, 4}};
  const ContourResult tr = ContourLines(te, {{0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}}, 2.0, 0.0);
  bool terrace = tr.ok && tr.levels.size() == 1 && Near(tr.levels[0].level, 2.0) && Near(tr.levels[0].length, 3.0, 1e-12) && !tr.levels[0].segments.empty();
  for (size_t i = 0; terrace && i < tr.levels[0].segments.size(); ++i) terrace = terrace && Near(tr.levels[0].segments[i].a.x, 1.0, 1e-12) && Near(tr.levels[0].segments[i].b.x, 1.0, 1e-12);
  d8test::Check(terrace, "a level along a flat terrace: the contour is the lower edge of the plateau (x = 1, length 3), not its upper edge");
  // diagonal lines: plane z = x + y over the square [0,4]^2, contours x + y = 2, 4, 6 of length 2 sqrt 2, 4 sqrt 2, 2 sqrt 2 (measured along the line, not as |dx| + |dy|)
  const std::vector<SP> dv = {{0, 0, 0}, {4, 0, 4}, {4, 4, 8}, {0, 4, 4}};
  const ContourResult dg = ContourLines(dv, {{0, 1, 2}, {0, 2, 3}}, 2.0, 0.0);
  d8test::Check(dg.ok && dg.levels.size() == 3 && Near(dg.levels[0].length, 2.0 * std::sqrt(2.0), 1e-12) && Near(dg.levels[1].length, 4.0 * std::sqrt(2.0), 1e-12) && Near(dg.levels[2].length, 2.0 * std::sqrt(2.0), 1e-12),
                "plane z = x + y: the 45 degree contours at 2, 4, 6 have the lengths 2 sqrt 2, 4 sqrt 2, 2 sqrt 2");
  d8test::Check(ContourLines(tv, {}, 1.0, 0.0).ok && ContourLines(tv, {}, 1.0, 0.0).levels.empty() && ContourLines({{0, 0, 1}, {1, 0, 1}, {0, 1, 1}}, {{0, 1, 2}}, 0.5, 0.0).levels.empty(), "no triangles or a flat surface give no levels");
  d8test::Check(!ContourLines(pv, pt, 0.0, 0.0).ok && !ContourLines(pv, pt, -1.0, 0.0).ok && !ContourLines(pv, pt, std::nan(""), 0.0).ok && !ContourLines(pv, {{0, 1, 5}}, 1.0, 0.0).ok && !ContourLines(pv, {{-1, 1, 2}}, 1.0, 0.0).ok && !ContourLines(pv, pt, 1e-6, 0.0).ok,
                "refused: a zero, negative or NaN interval, a vertex index outside the list in either direction, and a million levels");
  // a small shift: heights that are not exactly on the grid: pyramid raised by 0.3: levels move with the base
  std::vector<SP> up = pv;
  for (SP& q : up) q.z += 0.3;
  const ContourResult u = ContourLines(up, pt, 2.0, 0.0);
  d8test::Check(u.ok && u.levels.size() == 4 && Near(u.levels[0].level, 2.0) && Near(u.levels[0].length, 80.0 * (1 - 1.7 / 8), 1e-9) && Near(u.levels[3].level, 8.0) && Near(u.levels[3].length, 80.0 * (1 - 7.7 / 8), 1e-9),
                "pyramid raised by 0.3: levels 2, 4, 6, 8 (8 is now below the apex 8.3) at heights 1.7, 3.7, 5.7, 7.7 above the base");
  d8test::Check(!ContourLines(pv, pt, 0.0, 0.0).error.empty() && !ContourLines(pv, {{0, 1, 9}}, 1.0, 0.0).error.empty() && !ContourLines(pv, pt, 1e-6, 0.0).error.empty() && ContourLines(pv, pt, 2.0, 0.0).error.empty() && ContourLines(pv, pt, 0.0, 0.0).levels.empty(), "contour refusals carry a message and no levels");
}

}  // namespace
