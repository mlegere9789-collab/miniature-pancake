#pragma once

// Outscape output sizing and motion along a path: the render size for a resolution scale with the resampling that returns it to the
// output size, and the position of a moving asset that travels a path at constant speed. Header-only and free of the document model,
// like outscape_calc.h. Planes are row-major, w x h, one value per pixel.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_anim.h"

namespace dino8::kernel::outscape {

// ---- Resolution scale --------------------------------------------------------------------------------------------------
struct ScalePlan {
  int renderWidth = 0, renderHeight = 0;  // the size the frame is rendered at (0 for a refused request)
  double samplesPerOutputPixel = 0.0;     // rendered pixels that each output pixel is made of (= scale squared up to rounding of the size)
  bool downsample = false;                // scale above 1: render larger, then average down
  bool upsample = false;                  // scale below 1: render smaller, then resample up
};
// The plan for an output of outW x outH pixels at a resolution scale `scale`: the render size is the output size times the scale,
// rounded to whole pixels (at least 1 x 1); a scale above 1 renders more pixels, so more samples go into each output pixel, and
// averages down; a scale below 1 renders fewer pixels and resamples up; a scale of 1 renders at the output size. A scale that is not
// positive and finite, or an output size below 1 x 1, is refused with an all-zero plan.
inline ScalePlan PlanResolutionScale(int outW, int outH, double scale) {
  ScalePlan p;
  if (outW < 1 || outH < 1 || !std::isfinite(scale) || !(scale > 0.0)) return p;
  p.renderWidth = std::max(1, static_cast<int>(std::floor(outW * scale + 0.5)));
  p.renderHeight = std::max(1, static_cast<int>(std::floor(outH * scale + 0.5)));
  p.samplesPerOutputPixel = static_cast<double>(p.renderWidth) * p.renderHeight / (static_cast<double>(outW) * outH);
  p.downsample = scale > 1.0;
  p.upsample = scale < 1.0;
  return p;
}
// Average of a plane down to dw x dh (dw <= sw, dh <= sh) by area: output pixel i covers the source interval
// [i sw / dw, (i + 1) sw / dw) and takes the overlap-weighted mean of the source pixels it touches, separably. The mean of the plane
// is kept, a constant plane stays constant and an integer factor gives plain box means.
inline std::vector<double> AreaDownsample(const std::vector<double>& src, int sw, int sh, int dw, int dh) {
  std::vector<double> tmp(static_cast<size_t>(dw) * sh, 0.0), out(static_cast<size_t>(dw) * dh, 0.0);
  const double rx = static_cast<double>(sw) / dw, ry = static_cast<double>(sh) / dh;
  for (int y = 0; y < sh; ++y)
    for (int i = 0; i < dw; ++i) {
      const double lo = i * rx, hi = (i + 1) * rx;
      double s = 0.0;
      for (int x = static_cast<int>(std::floor(lo)); x < sw && x < hi; ++x) {
        const double w = std::min<double>(x + 1, hi) - std::max<double>(x, lo);
        if (w > 0.0) s += w * src[static_cast<size_t>(y) * sw + x];
      }
      tmp[static_cast<size_t>(y) * dw + i] = s / rx;
    }
  for (int j = 0; j < dh; ++j)
    for (int i = 0; i < dw; ++i) {
      const double lo = j * ry, hi = (j + 1) * ry;
      double s = 0.0;
      for (int y = static_cast<int>(std::floor(lo)); y < sh && y < hi; ++y) {
        const double w = std::min<double>(y + 1, hi) - std::max<double>(y, lo);
        if (w > 0.0) s += w * tmp[static_cast<size_t>(y) * dw + i];
      }
      out[static_cast<size_t>(j) * dw + i] = s / ry;
    }
  return out;
}
// Bilinear resampling of a plane up to dw x dh with pixel centres at half-integers: output pixel j reads the source at
// u = (j + 0.5) sw / dw - 0.5, limited to the plane, and interpolates linearly between its two neighbours (so a linear ramp is reproduced
// exactly away from the border).
inline std::vector<double> BilinearUpsample(const std::vector<double>& src, int sw, int sh, int dw, int dh) {
  std::vector<double> out(static_cast<size_t>(dw) * dh, 0.0);
  for (int j = 0; j < dh; ++j) {
    const double v = std::min(std::max((j + 0.5) * sh / dh - 0.5, 0.0), static_cast<double>(sh - 1));
    const int y0 = static_cast<int>(std::floor(v)), y1 = std::min(y0 + 1, sh - 1);
    const double fy = v - y0;
    for (int i = 0; i < dw; ++i) {
      const double u = std::min(std::max((i + 0.5) * sw / dw - 0.5, 0.0), static_cast<double>(sw - 1));
      const int x0 = static_cast<int>(std::floor(u)), x1 = std::min(x0 + 1, sw - 1);
      const double fx = u - x0;
      const double a = src[static_cast<size_t>(y0) * sw + x0] * (1.0 - fx) + src[static_cast<size_t>(y0) * sw + x1] * fx;
      const double b = src[static_cast<size_t>(y1) * sw + x0] * (1.0 - fx) + src[static_cast<size_t>(y1) * sw + x1] * fx;
      out[static_cast<size_t>(j) * dw + i] = a * (1.0 - fy) + b * fy;
    }
  }
  return out;
}

// ---- Motion along a path -----------------------------------------------------------------------------------------------
// Length of the polyline through the points (0 for fewer than two points).
inline double PolylineLength(const std::vector<Pt3>& path) {
  double s = 0.0;
  for (size_t i = 1; i < path.size(); ++i) s += Norm(path[i] - path[i - 1]);
  return s;
}
// The point at arc length `distance` from the start of the polyline (limited to its two ends); segments of zero length are skipped.
// The origin for an empty path, the single point for a path of one point.
inline Pt3 PointAlongPath(const std::vector<Pt3>& path, double distance) {
  if (path.empty()) return {};
  if (!(distance > 0.0)) return path.front();
  double left = distance;
  for (size_t i = 1; i < path.size(); ++i) {
    const double len = Norm(path[i] - path[i - 1]);
    if (len > 0.0 && left <= len) return path[i - 1] + (path[i] - path[i - 1]) * (left / len);
    left -= len;
  }
  return path.back();
}
// Position of an asset that starts at the beginning of the path at time 0 and moves at constant `speed` (path units per second): the
// point at arc length speed * t. With `loop` it starts again at the beginning after the end (arc length modulo the path length);
// without it the asset stops at the end. A time before 0, a speed that is not positive or an unknown number gives the start.
inline Pt3 AssetPositionOnPath(const std::vector<Pt3>& path, double speed, double timeSeconds, bool loop) {
  const double s = speed * timeSeconds;
  if (!(s > 0.0) || !std::isfinite(s)) return PointAlongPath(path, 0.0);
  const double total = PolylineLength(path);
  if (loop && total > 0.0) return PointAlongPath(path, std::fmod(s, total));
  return PointAlongPath(path, s);
}

}  // namespace dino8::kernel::outscape
