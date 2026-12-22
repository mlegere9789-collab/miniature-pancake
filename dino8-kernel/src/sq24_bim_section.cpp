#include "dino8/kernel/sq24_bim_section.h"

#include <cmath>

namespace dino8::kernel {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Moments of one loop about the origin of the loop's first vertex, by Green's theorem over the edges (signed: positive for a
// counter-clockwise loop).
struct LoopMoments {
  double a = 0;
  double sx = 0, sy = 0;           // integral of x dA, of y dA
  double ixx = 0, iyy = 0, ixy = 0; // integral of y^2, x^2, x y dA
};

LoopMoments Moments(const std::vector<SecPt>& v, double ox, double oy) {
  LoopMoments m;
  const size_t n = v.size();
  for (size_t i = 0; i < n; ++i) {
    const SecPt& p = v[i];
    const SecPt& q = v[(i + 1) % n];
    const double x0 = p.x - ox, y0 = p.y - oy, x1 = q.x - ox, y1 = q.y - oy;
    const double cr = x0 * y1 - x1 * y0;
    m.a += cr / 2.0;
    m.sx += cr * (x0 + x1) / 6.0;
    m.sy += cr * (y0 + y1) / 6.0;
    m.ixx += cr * (y0 * y0 + y0 * y1 + y1 * y1) / 12.0;
    m.iyy += cr * (x0 * x0 + x0 * x1 + x1 * x1) / 12.0;
    m.ixy += cr * (x0 * y1 + 2.0 * x0 * y0 + 2.0 * x1 * y1 + x1 * y0) / 24.0;
  }
  return m;
}

// Point in polygon by crossing number; true also on the boundary (within a relative 1e-12 of the loop size).
bool InsideOrOn(const std::vector<SecPt>& poly, double px, double py, double tol) {
  const size_t n = poly.size();
  bool inside = false;
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const double xi = poly[i].x, yi = poly[i].y, xj = poly[j].x, yj = poly[j].y;
    const double dx = xj - xi, dy = yj - yi;
    // distance from the probe to the edge: the closest point of the segment (a degenerate edge gives 0 / 0: the clamp turns that into t = 0, its single point)
    const double t = std::fmin(1.0, std::fmax(0.0, ((px - xi) * dx + (py - yi) * dy) / (dx * dx + dy * dy)));
    const double ex = xi + t * dx - px, ey = yi + t * dy - py;
    if (ex * ex + ey * ey <= tol * tol) return true;
    if ((yi > py) != (yj > py) && px < (xj - xi) * (py - yi) / (yj - yi) + xi) inside = !inside;
  }
  return inside;
}

}  // namespace

PolygonSectionProps ComputePolygonSection(const std::vector<SecPt>& outer, const std::vector<std::vector<SecPt>>& holes) {
  PolygonSectionProps r;
  if (outer.size() < 3) {
    r.error = "outer loop needs at least three vertices";
    return r;
  }
  const double ox = outer[0].x, oy = outer[0].y;
  double size = 0;
  for (const SecPt& p : outer) size = std::fmax(size, std::fmax(std::fabs(p.x - ox), std::fabs(p.y - oy)));
  const double tol = 1e-12 * size;

  LoopMoments tot = Moments(outer, ox, oy);
  if (tot.a == 0.0) {
    r.error = "outer loop has zero area";
    return r;
  }
  if (tot.a < 0) {  // a clockwise loop: flip every moment
    tot.a = -tot.a; tot.sx = -tot.sx; tot.sy = -tot.sy; tot.ixx = -tot.ixx; tot.iyy = -tot.iyy; tot.ixy = -tot.ixy;
  }
  for (const std::vector<SecPt>& h : holes) {
    if (h.size() < 3) {
      r.error = "a hole needs at least three vertices";
      return r;
    }
    for (const SecPt& p : h) {
      if (!InsideOrOn(outer, p.x, p.y, tol)) {
        r.error = "a hole vertex lies outside the outer loop";
        return r;
      }
    }
    LoopMoments m = Moments(h, ox, oy);
    if (m.a == 0.0) {
      r.error = "a hole has zero area";
      return r;
    }
    if (m.a < 0) {
      m.a = -m.a; m.sx = -m.sx; m.sy = -m.sy; m.ixx = -m.ixx; m.iyy = -m.iyy; m.ixy = -m.ixy;
    }
    tot.a -= m.a; tot.sx -= m.sx; tot.sy -= m.sy; tot.ixx -= m.ixx; tot.iyy -= m.iyy; tot.ixy -= m.ixy;
  }
  if (!(tot.a > 0)) {
    r.error = "the holes remove all the material";
    return r;
  }
  const double mx = tot.sx / tot.a, my = tot.sy / tot.a;  // centroid relative to the first vertex
  r.area = tot.a;
  r.cx = ox + mx;
  r.cy = oy + my;
  // parallel-axis shift to the centroid
  r.ix = tot.ixx - tot.a * my * my;
  r.iy = tot.iyy - tot.a * mx * mx;
  r.ixy = tot.ixy - tot.a * mx * my;
  const double mean = (r.ix + r.iy) / 2.0;
  const double rad = std::hypot((r.ix - r.iy) / 2.0, r.ixy);
  r.i_major = mean + rad;
  r.i_minor = mean - rad;
  // the moment about an axis at angle t from +x is Ix cos^2 t + Iy sin^2 t - 2 Ixy sin t cos t, largest at tan 2t = -2 Ixy / (Ix - Iy)
  if (rad <= 1e-12 * mean) {
    r.angle_deg = 0;
  } else {
    double t = 0.5 * std::atan2(-2.0 * r.ixy, r.ix - r.iy) * 180.0 / kPi;
    if (t <= -90.0) t += 180.0;
    r.angle_deg = t;
  }
  r.valid = true;
  return r;
}

}  // namespace dino8::kernel
