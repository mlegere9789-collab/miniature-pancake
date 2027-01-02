#pragma once

#include <array>
#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: the parallel-projection view along a sun vector. Axes: x east, y north, z up. The sun direction s (the unit vector from the scene to the sun) of an
// altitude a above the horizon and an azimuth b clockwise from north is s = (sin b cos a, cos b cos a, sin a). The view looks along d = -s; the screen up axis is
// the world up axis made perpendicular to d: up = (-sin a sin b, -sin a cos b, cos a); right = d x up (seen from the sun, facing south the right hand is west).
struct SunView {
  bool ok = false;
  std::string error;
  std::array<double, 3> sun{}, right{}, up{};
};
// Refused: an altitude outside (0, 90] degrees (no sun above the horizon), a non-finite azimuth. The azimuth may be any angle.
SunView MakeSunView(double altitude_deg, double azimuth_deg);

struct ViewPoint {
  double u = 0, v = 0;    // screen coordinates: u = p . right, v = p . up
  double depth = 0;       // p . sun: larger is nearer to the sun
};
ViewPoint ProjectToSunView(const SunView& view, const std::array<double, 3>& p);

// A face with the unit outward normal n faces the sun when n . s > 0 (strict: a face edge-on to the sun is not lit).
bool FaceFacesSun(const SunView& view, const std::array<double, 3>& normal);
// The projected area a face of `area` and unit normal n covers in the view: area x max(0, n . s).
double ProjectedFaceArea(const SunView& view, const std::array<double, 3>& normal, double area);
// The area the convex hull of the projected points covers in the view (for a convex solid: its silhouette, equal to its sunlit projected area). 0 for fewer than 3
// points or points on a line.
double SilhouetteArea(const SunView& view, const std::vector<std::array<double, 3>>& points);

}  // namespace dino8::kernel
