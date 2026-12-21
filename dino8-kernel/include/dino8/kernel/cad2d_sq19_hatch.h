#pragma once

// SQ19 drafting: filling a boundary with a hatch pattern read from PAT text (header only, namespace dino8::kernel::cad2d::sq19).
// A pattern is a set of line families "angle, x-origin, y-origin, delta-x, delta-y [, dash, -space, ...]" (see cad2d_sq12_lin.h). The lines of one family are parallel to the angle; line k passes
// through the origin shifted k times by (delta-x, delta-y) turned by the angle (so k times delta-x along the line and k times delta-y across it); lines run on without end in both senses and are
// cut to the inside of the boundary by the even-odd rule. With no dash numbers a line is solid; otherwise the dash pattern (a positive number a dash, a negative one a space, 0 a dot) starts at the
// origin point of each line and repeats in both senses. `scale` multiplies every length of the pattern (origin, shift, spacing and dashes). A line that lies along an edge of the boundary is not drawn.
// Written from plane geometry.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/cad2d_sq12_lin.h"

namespace dino8::kernel::cad2d::sq19 {

struct HatchSeg {
  P2 a, b;  // a dot has a == b
};

// Whether the point lies on the boundary (within 1e-9 of an edge).
inline bool OnBoundary(const std::vector<P2>& b, P2 p) {
  for (size_t i = 0; i < b.size(); ++i) {
    const P2 &a = b[i], &c = b[(i + 1) % b.size()];
    const double ex = c.x - a.x, ey = c.y - a.y, l2 = ex * ex + ey * ey;
    double t = l2 > 0 ? ((p.x - a.x) * ex + (p.y - a.y) * ey) / l2 : 0;
    t = std::max(0.0, std::min(1.0, t));
    if (Dist(p, {a.x + t * ex, a.y + t * ey}) < 1e-9) return true;
  }
  return false;
}

inline std::vector<HatchSeg> HatchFamilySegments(const sq12::PatLine& l, const std::vector<P2>& boundary, double scale) {
  std::vector<HatchSeg> out;
  const size_t n = boundary.size();
  if (n < 3 || !(scale > 0)) return out;
  const double ang = l.angle_deg * 3.14159265358979323846 / 180.0;
  const double ux = std::cos(ang), uy = std::sin(ang), nx = -uy, ny = ux;
  const double dx = l.dx * scale, dy = l.dy * scale;
  const P2 o{l.x0 * scale, l.y0 * scale};
  // The perpendicular coordinate of the boundary relative to the origin, and the lines that can touch it.
  double hmin = 1e300, hmax = -1e300;
  for (const P2& p : boundary) {
    const double h = (p.x - o.x) * nx + (p.y - o.y) * ny;
    hmin = std::min(hmin, h);
    hmax = std::max(hmax, h);
  }
  if (!(std::fabs(dy) > 0)) return out;
  double klo = hmin / dy, khi = hmax / dy;
  if (klo > khi) std::swap(klo, khi);
  double plen = 0;
  for (double d : l.dashes) plen += std::fabs(d) * scale;
  const bool dashed = !l.dashes.empty() && plen > 0;
  for (long long k = static_cast<long long>(std::ceil(klo)); k <= static_cast<long long>(std::floor(khi)); ++k) {
    const P2 ok{o.x + k * (ux * dx + nx * dy), o.y + k * (uy * dx + ny * dy)};
    // Crossings of the infinite line with the edges (half-open, so a vertex on the line counts once), as distances along the line from its origin point.
    std::vector<double> ts;
    for (size_t i = 0; i < n; ++i) {
      const P2 &p = boundary[i], &q = boundary[(i + 1) % n];
      const double hp = (p.x - ok.x) * nx + (p.y - ok.y) * ny, hq = (q.x - ok.x) * nx + (q.y - ok.y) * ny;
      if ((hp <= 0 && hq > 0) || (hq <= 0 && hp > 0)) {
        const double f = hp / (hp - hq);
        const double x = p.x + f * (q.x - p.x), y = p.y + f * (q.y - p.y);
        ts.push_back((x - ok.x) * ux + (y - ok.y) * uy);
      }
    }
    std::sort(ts.begin(), ts.end());
    for (size_t i = 0; i + 1 < ts.size(); i += 2) {
      const double t0 = ts[i], t1 = ts[i + 1];
      if (OnBoundary(boundary, {ok.x + 0.5 * (t0 + t1) * ux, ok.y + 0.5 * (t0 + t1) * uy})) continue;  // a line along an edge
      auto emit = [&](double s, double e) { out.push_back({{ok.x + s * ux, ok.y + s * uy}, {ok.x + e * ux, ok.y + e * uy}}); };
      if (!dashed) {
        if (t1 - t0 > 1e-12) emit(t0, t1);
        continue;
      }
      for (long long period = static_cast<long long>(std::floor(t0 / plen)); period <= static_cast<long long>(std::floor(t1 / plen)); ++period) {
        double pos = period * plen;
        for (double d : l.dashes) {
          const double len = std::fabs(d) * scale;
          if (d == 0) {
            if (pos >= t0 && pos <= t1) emit(pos, pos);
          } else if (d > 0) {
            const double s = std::max(pos, t0), e = std::min(pos + len, t1);
            if (e - s > 1e-12) emit(s, e);
          }
          pos += len;
        }
      }
    }
  }
  return out;
}

// Every family of the pattern.
inline std::vector<HatchSeg> HatchSegments(const sq12::HatchPattern& pat, const std::vector<P2>& boundary, double scale = 1) {
  std::vector<HatchSeg> all;
  for (const sq12::PatLine& l : pat.lines) {
    const std::vector<HatchSeg> s = HatchFamilySegments(l, boundary, scale);
    all.insert(all.end(), s.begin(), s.end());
  }
  return all;
}
// The total length of segments.
inline double HatchLength(const std::vector<HatchSeg>& s) {
  double t = 0;
  for (const HatchSeg& g : s) t += Dist(g.a, g.b);
  return t;
}

}  // namespace dino8::kernel::cad2d::sq19
