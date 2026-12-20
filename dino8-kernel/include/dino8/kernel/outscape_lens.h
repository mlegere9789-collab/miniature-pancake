#pragma once

// Outscape lens and focus effects on a luminance plane (row-major, w x h): the aperture shape of out-of-focus highlights (a disc, or
// a polygon with the number of iris blades), bloom with its threshold, intensity and radius controls, the unsharp-mask sharpening
// control, and the focus distance of a picked point. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_calc.h"

namespace dino8::kernel::outscape {

// ---- Aperture shape ------------------------------------------------------------------------------------------------------
// Whether the point (x, y), measured in pixels from the centre of the blur, lies inside the aperture of circumradius `radius`:
// a disc when `blades` is below 3, otherwise the regular polygon with that many corners, the first corner at the angle
// `rotationRad` from the +x axis (a point is inside when its projection on every edge normal stays within the apothem
// radius * cos(pi / blades)). False for a radius that is not positive.
inline bool InsideAperture(double x, double y, double radius, int blades, double rotationRad) {
  if (!(radius > 0.0)) return false;
  if (blades < 3) return x * x + y * y <= radius * radius;
  const double apothem = radius * std::cos(kPi / blades);
  for (int k = 0; k < blades; ++k) {
    const double a = rotationRad + (k + 0.5) * 2.0 * kPi / blades;
    if (x * std::cos(a) + y * std::sin(a) > apothem) return false;
  }
  return true;
}

// The blur kernel of an out-of-focus point: a (2 n + 1) x (2 n + 1) grid of weights, n = ceil(radius) (the farthest pixel the aperture
// can touch), each the share of the pixel's area that lies inside the aperture (16 x 16 sub-samples per pixel), scaled to sum to 1. Pixels wholly inside the aperture
// all carry the same weight (uniform brightness); `*halfWidth` receives n. Empty for a radius that is not positive.
inline std::vector<double> BokehKernel(double radius, int blades, double rotationRad, int* halfWidth) {
  std::vector<double> k;
  if (!(radius > 0.0)) {
    if (halfWidth) *halfWidth = 0;
    return k;
  }
  const int n = static_cast<int>(std::ceil(radius));
  const int side = 2 * n + 1, sub = 16;
  k.resize(static_cast<size_t>(side) * side);
  double sum = 0.0;
  for (int j = -n; j <= n; ++j)
    for (int i = -n; i <= n; ++i) {
      int hit = 0;
      for (int b = 0; b < sub; ++b)
        for (int a = 0; a < sub; ++a)
          if (InsideAperture(i - 0.5 + (a + 0.5) / sub, j - 0.5 + (b + 0.5) / sub, radius, blades, rotationRad)) ++hit;
      const double w = hit;  // the share of the pixel is hit / 256; the common factor drops out when the kernel is scaled to sum to 1
      k[static_cast<size_t>(j + n) * side + (i + n)] = w;
      sum += w;
    }
  for (double& w : k) w /= sum;
  if (halfWidth) *halfWidth = n;
  return k;
}

// Blur of a plane by the aperture kernel with mirrored edges (every pixel's light spreads over the aperture: a point of light becomes the
// aperture shape itself, not its mirror image). For an aperture that looks the same mirrored in x and in y (the
// disc, or a polygon such as a hexagon or square with a corner on the x axis) the total light is kept exactly, also for light near the border.
inline std::vector<double> BokehBlur(const std::vector<double>& plane, int w, int h, double radius, int blades, double rotationRad) {
  int n;
  const std::vector<double> k = BokehKernel(radius, blades, rotationRad, &n);
  if (k.empty()) return plane;
  const int side = 2 * n + 1;
  std::vector<double> out(plane.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      double s = 0.0;
      for (int j = -n; j <= n; ++j)
        for (int i = -n; i <= n; ++i)
          s += k[static_cast<size_t>(j + n) * side + (i + n)] * plane[static_cast<size_t>(ReflectIndex(y - j, h)) * w + ReflectIndex(x - i, w)];
      out[static_cast<size_t>(y) * w + x] = s;
    }
  return out;
}

// ---- Bloom with its three controls ---------------------------------------------------------------------------------------
// Bloom on a plane with a threshold (scene luminance above which light glows), an intensity (how much of the glow is added back; 0
// or less removes the effect, leaving the plane untouched) and a radius in pixels (the glow reaches that far: a Gaussian with
// sigma = radius / 3 cut off at the radius; a radius of 0 adds the glow in place).
inline void BloomWithControls(std::vector<double>& plane, int w, int h, double threshold, double intensity, double radiusPixels) {
  if (!(intensity > 0.0)) return;
  if (!(radiusPixels > 0.0)) {
    for (double& v : plane) v += intensity * std::max(v - threshold, 0.0);
    return;
  }
  BloomAdd(plane, w, h, threshold, radiusPixels / 3.0, static_cast<int>(std::ceil(radiusPixels)), intensity);
}

// ---- Sharpening ----------------------------------------------------------------------------------------------------------
// Unsharp mask: out = in + amount * (in - blur(in)) with a separable Gaussian blur (mirrored edges). A flat region is returned
// unchanged, amount 0 returns the plane, and the total light is kept (the blur is doubly stochastic). A sigma that is not
// positive or an amount of 0 or less returns the plane unchanged.
inline std::vector<double> UnsharpMask(const std::vector<double>& plane, int w, int h, double amount, double sigma, int radius) {
  if (!(amount > 0.0) || !(sigma > 0.0) || radius < 1) return plane;
  const std::vector<double> k = GaussianKernel1D(sigma, radius);
  std::vector<double> tmp(plane.size()), blur(plane.size()), out(plane.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      double s = 0.0;
      for (int t = -radius; t <= radius; ++t) s += k[t + radius] * plane[static_cast<size_t>(y) * w + ReflectIndex(x + t, w)];
      tmp[static_cast<size_t>(y) * w + x] = s;
    }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      double s = 0.0;
      for (int t = -radius; t <= radius; ++t) s += k[t + radius] * tmp[static_cast<size_t>(ReflectIndex(y + t, h)) * w + x];
      blur[static_cast<size_t>(y) * w + x] = s;
    }
  for (size_t i = 0; i < plane.size(); ++i) out[i] = plane[i] + amount * (plane[i] - blur[i]);
  return out;
}

// ---- Focus ---------------------------------------------------------------------------------------------------------------
// The focus distance that a picked point gives: its camera-space depth, the distance along the viewing direction from the camera
// (not the straight-line distance). -1 when the point is not in front of the camera (depth zero or negative) or is unknown.
inline double FocusDistanceOfPoint(const CameraPose& cam, const Pt3& point) {
  const double depth = Dot(point - cam.position, cam.forward);
  return depth > 0.0 ? depth : -1.0;
}

}  // namespace dino8::kernel::outscape
