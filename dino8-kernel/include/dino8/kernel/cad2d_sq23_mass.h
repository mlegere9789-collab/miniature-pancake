#pragma once

// SQ23 drafting: the mass properties of a planar region (header only, namespace dino8::kernel::cad2d::sq23). Written from Green's theorem.
// A region is an outer closed polyline and any number of closed islands (holes); a polyline is a list of vertices, each with a bulge to the next vertex (0 a straight side,
// tan(sweep / 4) an arc, positive counter-clockwise), the last one closing back to the first. A circle is two vertices at opposite ends of a diameter, both with bulge 1.
// For every closed loop (the direction of travel does not matter; the area counts positive) the boundary integrals
//    A = 1/2 \oint (x dy - y dx),  \int x dA = 1/2 \oint x^2 dy,  \int y dA = -1/2 \oint y^2 dx,
//    \int x^2 dA = 1/3 \oint x^3 dy,  \int y^2 dA = -1/3 \oint y^3 dx,  \int x y dA = 1/2 \oint x^2 y dy
// are summed over the sides with a Gauss-Legendre rule of 24 points per side (exact, up to rounding, for the polynomial integrands of a straight side and for the trigonometric
// polynomials of an arc), and the islands are subtracted from the outer loop. The results:
//    area, perimeter (every loop, islands included), the centroid, the moments of inertia about the X and Y axes through the origin (Ix = \int y^2 dA, Iy = \int x^2 dA), the product
//    of inertia Ixy = \int x y dA, the radii of gyration about those axes (sqrt(I / area)), and the same moments about the axes through the centroid (parallel axis theorem),
//    their radii, the polar moment and the principal moments (the two roots of the centroidal inertia tensor, the larger first).

#include <cmath>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq23 {

struct MassVertex {
  P2 p;
  double bulge = 0;  // to the next vertex
};
using MassLoop = std::vector<MassVertex>;

struct MassProps {
  bool ok = false;
  double area = 0, perimeter = 0;
  P2 centroid;
  double ix = 0, iy = 0, ixy = 0;      // about the axes through the origin
  double rx = 0, ry = 0;               // radii of gyration about those axes
  double ixc = 0, iyc = 0, ixyc = 0;   // about the axes through the centroid
  double rxc = 0, ryc = 0;             // radii of gyration about the centroidal axes
  double polar = 0;                    // ixc + iyc
  double i1 = 0, i2 = 0;               // principal moments about the centroid, i1 >= i2
};

namespace mass_detail {
struct Rule {
  std::vector<double> t, w;  // nodes in [0,1] and weights (sum 1)
};
inline const Rule& GaussLegendre24() {
  static const Rule r = [] {
    Rule q;
    const int n = 24;
    q.t.resize(n);
    q.w.resize(n);
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < n; ++i) {
      double x = std::cos(pi * (i + 0.75) / (n + 0.5));
      double dp = 1;
      for (int it = 0; it < 100; ++it) {
        double p0 = 1, p1 = x;
        for (int k = 2; k <= n; ++k) {
          const double p2 = ((2 * k - 1) * x * p1 - (k - 1) * p0) / k;
          p0 = p1;
          p1 = p2;
        }
        dp = n * (x * p1 - p0) / (x * x - 1);
        const double dx = p1 / dp;
        x -= dx;
        if (std::fabs(dx) < 1e-16) break;
      }
      double p0 = 1, p1 = x;
      for (int k = 2; k <= n; ++k) {
        const double p2 = ((2 * k - 1) * x * p1 - (k - 1) * p0) / k;
        p0 = p1;
        p1 = p2;
      }
      dp = n * (x * p1 - p0) / (x * x - 1);
      q.t[i] = 0.5 * (x + 1);
      q.w[i] = 1.0 / ((1 - x * x) * dp * dp);  // 2 / ((1 - x^2) P'^2) halved for [0,1]
    }
    return q;
  }();
  return r;
}
struct Sums {
  double a = 0, mx = 0, my = 0, xx = 0, yy = 0, xy = 0, per = 0;
};
// The integrals over one loop, oriented so that the area is positive; false for fewer than two vertices, a bulge that is not finite, or a loop of no area.
inline bool LoopSums(const MassLoop& loop, Sums& out) {
  const size_t n = loop.size();
  if (n < 2) return false;
  const Rule& g = GaussLegendre24();
  Sums s;
  for (size_t i = 0; i < n; ++i) {
    const MassVertex& v = loop[i];
    const P2 q = loop[(i + 1) % n].p;
    if (!std::isfinite(v.bulge) || !std::isfinite(v.p.x) || !std::isfinite(v.p.y)) return false;
    const double chord = Dist(v.p, q);
    if (chord == 0) continue;
    // A side as x(u), y(u), dx/du, dy/du on u in [0,1].
    double cx = 0, cy = 0, r = 0, a0 = 0, sweep = 0;
    const bool arc = v.bulge != 0;
    if (arc) {
      sweep = 4.0 * std::atan(v.bulge);
      r = chord / (2.0 * std::sin(std::fabs(sweep) / 2.0));
      const double d = (chord / 2.0) * (1.0 - v.bulge * v.bulge) / (2.0 * v.bulge);
      cx = (v.p.x + q.x) / 2 + d * (-(q.y - v.p.y) / chord);
      cy = (v.p.y + q.y) / 2 + d * ((q.x - v.p.x) / chord);
      a0 = std::atan2(v.p.y - cy, v.p.x - cx);
      s.per += r * std::fabs(sweep);
    } else {
      s.per += chord;
    }
    for (size_t k = 0; k < g.t.size(); ++k) {
      const double u = g.t[k], w = g.w[k];
      double x, y, dx, dy;
      if (arc) {
        const double th = a0 + sweep * u;
        x = cx + r * std::cos(th);
        y = cy + r * std::sin(th);
        dx = -r * std::sin(th) * sweep;
        dy = r * std::cos(th) * sweep;
      } else {
        x = v.p.x + u * (q.x - v.p.x);
        y = v.p.y + u * (q.y - v.p.y);
        dx = q.x - v.p.x;
        dy = q.y - v.p.y;
      }
      s.a += w * 0.5 * (x * dy - y * dx);
      s.mx += w * 0.5 * x * x * dy;
      s.my += w * -0.5 * y * y * dx;
      s.yy += w * (-1.0 / 3.0) * y * y * y * dx;
      s.xx += w * (1.0 / 3.0) * x * x * x * dy;
      s.xy += w * 0.5 * x * x * y * dy;
    }
  }
  if (!(std::fabs(s.a) > 1e-12 * s.per * s.per) || !std::isfinite(s.a)) return false;  // no area (a flat loop: rounding leaves a speck)
  if (s.a < 0) { s.a = -s.a; s.mx = -s.mx; s.my = -s.my; s.xx = -s.xx; s.yy = -s.yy; s.xy = -s.xy; }
  out = s;
  return true;
}
}  // namespace mass_detail

// `ix` is the integral of y^2 (the moment about the X axis), `iy` the integral of x^2.
inline MassProps RegionMassProperties(const MassLoop& outer, const std::vector<MassLoop>& islands = {}) {
  MassProps m;
  mass_detail::Sums o;
  if (!mass_detail::LoopSums(outer, o)) return m;
  double a = o.a, mx = o.mx, my = o.my, ixx = o.yy, iyy = o.xx, ixy = o.xy, per = o.per;
  for (const MassLoop& h : islands) {
    mass_detail::Sums s;
    if (!mass_detail::LoopSums(h, s)) return m;
    a -= s.a;
    mx -= s.mx;
    my -= s.my;
    ixx -= s.yy;
    iyy -= s.xx;
    ixy -= s.xy;
    per += s.per;
  }
  if (!(a > 0)) return m;
  m.area = a;
  m.perimeter = per;
  m.centroid = {mx / a, my / a};
  m.ix = ixx;
  m.iy = iyy;
  m.ixy = ixy;
  m.rx = std::sqrt(ixx / a);
  m.ry = std::sqrt(iyy / a);
  m.ixc = ixx - a * m.centroid.y * m.centroid.y;
  m.iyc = iyy - a * m.centroid.x * m.centroid.x;
  m.ixyc = ixy - a * m.centroid.x * m.centroid.y;
  m.rxc = std::sqrt(m.ixc / a);
  m.ryc = std::sqrt(m.iyc / a);
  m.polar = m.ixc + m.iyc;
  const double mid = 0.5 * (m.ixc + m.iyc), rad = std::sqrt(0.25 * (m.ixc - m.iyc) * (m.ixc - m.iyc) + m.ixyc * m.ixyc);
  m.i1 = mid + rad;
  m.i2 = mid - rad;
  m.ok = true;
  return m;
}

}  // namespace dino8::kernel::cad2d::sq23
