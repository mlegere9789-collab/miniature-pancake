#pragma once

// Outscape image viewing maths: how an image plane is sampled at a continuous position (the three interpolation filters)
// and which channel of a pixel the image viewer shows. Header-only and free of the document model, like outscape_calc.h.
//
// Sampling convention: a plane of w x h texels is addressed in pixel units, texel (i, j) covering [i, i + 1) x [j, j + 1)
// with its centre at (i + 0.5, j + 0.5); positions outside the plane read the nearest edge texel (edge extension).

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

enum class ImageFilter { Closest, Linear, Cubic };

namespace imageview_detail {
inline double PlaneTexel(const std::vector<double>& p, int w, int h, int i, int j) {
  i = std::min(std::max(i, 0), w - 1);
  j = std::min(std::max(j, 0), h - 1);
  return p[static_cast<size_t>(j) * w + i];
}
// Cubic convolution kernel (Keys 1981) with the parameter -1/2, which is the Catmull-Rom spline: it passes through the
// texel values and reproduces polynomials up to degree two exactly.
inline double CubicWeight(double x) {
  x = std::fabs(x);
  if (x <= 1.0) return 1.5 * x * x * x - 2.5 * x * x + 1.0;
  if (x < 2.0) return -0.5 * x * x * x + 2.5 * x * x - 4.0 * x + 2.0;
  return 0.0;
}
}  // namespace imageview_detail

// Value of the plane at (u, v). Closest takes the texel that contains the position (a position exactly on a texel edge
// takes the texel to its right / below); Linear interpolates bilinearly between the four texel centres around it; Cubic
// interpolates the 4 x 4 texel centres around it with the cubic kernel (it can overshoot beside a sharp edge).
inline double SamplePlane(const std::vector<double>& plane, int w, int h, double u, double v, ImageFilter filter) {
  using namespace imageview_detail;
  if (w <= 0 || h <= 0) return 0.0;
  if (filter == ImageFilter::Closest) {
    return PlaneTexel(plane, w, h, static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)));
  }
  const double x = u - 0.5, y = v - 0.5;
  const int i = static_cast<int>(std::floor(x)), j = static_cast<int>(std::floor(y));
  const double fx = x - i, fy = y - j;
  if (filter == ImageFilter::Linear) {
    const double a = PlaneTexel(plane, w, h, i, j) * (1.0 - fx) + PlaneTexel(plane, w, h, i + 1, j) * fx;
    const double b = PlaneTexel(plane, w, h, i, j + 1) * (1.0 - fx) + PlaneTexel(plane, w, h, i + 1, j + 1) * fx;
    return a * (1.0 - fy) + b * fy;
  }
  double s = 0.0;
  for (int dj = -1; dj <= 2; ++dj) {
    const double wy = CubicWeight(fy - dj);
    for (int di = -1; di <= 2; ++di) s += PlaneTexel(plane, w, h, i + di, j + dj) * wy * CubicWeight(fx - di);
  }
  return s;
}

// ---- Displayed channel -----------------------------------------------------------------------------------------------
// ColorAndAlpha shows the colour over a background colour weighted by the alpha (straight alpha: rgb * a + bg * (1 - a));
// Color shows the colour with the alpha ignored; Alpha, Red, Green and Blue show that one channel as a grey.
enum class DisplayChannel { ColorAndAlpha, Color, Alpha, Red, Green, Blue };
struct Rgba {
  double r = 0.0, g = 0.0, b = 0.0, a = 1.0;
};
inline Rgb3 DisplayedPixel(const Rgba& p, DisplayChannel channel, const Rgb3& background = {0.0, 0.0, 0.0}) {
  switch (channel) {
    case DisplayChannel::ColorAndAlpha:
      return {p.r * p.a + background.r * (1.0 - p.a), p.g * p.a + background.g * (1.0 - p.a), p.b * p.a + background.b * (1.0 - p.a)};
    case DisplayChannel::Color: return {p.r, p.g, p.b};
    case DisplayChannel::Alpha: return {p.a, p.a, p.a};
    case DisplayChannel::Red: return {p.r, p.r, p.r};
    case DisplayChannel::Green: return {p.g, p.g, p.g};
    case DisplayChannel::Blue: return {p.b, p.b, p.b};
  }
  return {};
}

}  // namespace dino8::kernel::outscape
