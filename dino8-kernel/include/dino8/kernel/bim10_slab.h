// Slab outlines with straight and curved edges, rectangles and rotated rectangles, and the slab quantities from thickness and reference plane.
// Header-only, standard library only; lengths in one consistent unit. An outline is a closed polygon of vertices; the edge from vertex i to vertex
// i + 1 (the last one closes to the first) is straight when its bulge is 0 and a circular arc otherwise: bulge = tan(theta / 4) with theta the
// included angle of the arc, positive for an arc turning counter-clockwise from the start to the end of the edge (the DXF convention). A bulge
// of 1 is a half circle, tan(pi / 8) = 0.41421 a quarter circle.
#pragma once

#include <cmath>
#include <vector>

namespace dino8 {
namespace kernel {
namespace bim10 {

struct SlabVertex {
  double x = 0, y = 0;
  double bulge = 0;  // of the edge to the next vertex
};

struct OutlineQuantities {
  bool ok = false;
  double area = 0;       // enclosed area, positive for either winding
  double perimeter = 0;  // chords of straight edges, arc lengths of curved ones
};

inline OutlineQuantities OutlineArea(const std::vector<SlabVertex>& v) {
  OutlineQuantities q;
  const size_t n = v.size();
  if (n < 3) return q;
  double signedArea = 0, perimeter = 0;
  for (size_t i = 0; i < n; ++i) {
    const SlabVertex& a = v[i];
    const SlabVertex& b = v[(i + 1) % n];
    if (std::isnan(a.bulge) || std::isnan(a.x) || std::isnan(a.y)) return q;
    const double cx = b.x - a.x, cy = b.y - a.y, chord = std::hypot(cx, cy);
    signedArea += 0.5 * (a.x * b.y - b.x * a.y);
    if (a.bulge == 0.0) {
      perimeter += chord;
      continue;
    }
    if (!(chord > 0.0)) return q;  // an arc needs a chord
    const double theta = 4.0 * std::atan(a.bulge);  // signed included angle
    const double r = chord / (2.0 * std::sin(std::fabs(theta) / 2.0));
    signedArea += 0.5 * r * r * (theta - std::sin(theta));  // circular segment between chord and arc, signed like the arc
    perimeter += r * std::fabs(theta);
  }
  q.ok = true;
  q.area = std::fabs(signedArea);
  q.perimeter = perimeter;
  return q;
}

// Axis-aligned rectangle from two opposite corners (counter-clockwise, starting at the lower left), and a rotated rectangle from its centre,
// width along its own x axis, height along its own y axis and the angle of that x axis (degrees, counter-clockwise).
inline std::vector<SlabVertex> RectangleOutline(double x0, double y0, double x1, double y1) {
  const double lx = std::fmin(x0, x1), hx = std::fmax(x0, x1), ly = std::fmin(y0, y1), hy = std::fmax(y0, y1);
  return {{lx, ly, 0}, {hx, ly, 0}, {hx, hy, 0}, {lx, hy, 0}};
}
inline std::vector<SlabVertex> RotatedRectangleOutline(double cx, double cy, double width, double height, double angleDeg) {
  const double a = angleDeg * 3.14159265358979323846 / 180.0, c = std::cos(a), s = std::sin(a);
  const double hw = 0.5 * width, hh = 0.5 * height;
  const double lx[4] = {-hw, hw, hw, -hw}, ly[4] = {-hh, -hh, hh, hh};
  std::vector<SlabVertex> out;
  for (int i = 0; i < 4; ++i) out.push_back({cx + lx[i] * c - ly[i] * s, cy + lx[i] * s + ly[i] * c, 0});
  return out;
}

// The slab: thickness > 0 and the elevation of its reference plane, which is the top face, the bottom face or the middle.
enum class SlabReference { Top, Bottom, Middle };
struct SlabQuantities {
  bool ok = false;
  double area = 0, perimeter = 0, volume = 0;
  double topZ = 0, bottomZ = 0;
};
inline SlabQuantities SlabFromOutline(const std::vector<SlabVertex>& outline, double thickness, SlabReference ref, double refZ) {
  SlabQuantities s;
  const OutlineQuantities o = OutlineArea(outline);
  if (!o.ok || !(thickness > 0.0) || std::isnan(refZ)) return s;
  s.ok = true;
  s.area = o.area;
  s.perimeter = o.perimeter;
  s.volume = o.area * thickness;
  switch (ref) {
    case SlabReference::Top: s.topZ = refZ; s.bottomZ = refZ - thickness; break;
    case SlabReference::Bottom: s.bottomZ = refZ; s.topZ = refZ + thickness; break;
    case SlabReference::Middle: s.topZ = refZ + 0.5 * thickness; s.bottomZ = refZ - 0.5 * thickness; break;
  }
  return s;
}

}  // namespace bim10
}  // namespace kernel
}  // namespace dino8
