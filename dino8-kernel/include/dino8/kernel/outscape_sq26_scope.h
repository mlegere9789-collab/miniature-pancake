#pragma once

// Outscape part seven (wave 26): image analysis and colour tools. Image-editor scopes (vectorscope, RGB parade, sample line), the four image
// projection modes, the hue-lightness-saturation picker, the false-colour conversion of a luminance image, and the pixel reconstruction filters
// of the film. Header-only and free of the document model, like outscape_calc.h. Colours are Rgb3, display-referred unless said otherwise.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

constexpr double kScopePi = 3.14159265358979323846;

// ---- Vectorscope -----------------------------------------------------------------------------------------------------------
// The chroma coordinates of a display colour by ITU-R BT.709: Y = 0.2126 R + 0.7152 G + 0.0722 B, Cb = (B - Y) / 1.8556, Cr = (R - Y) / 1.5748, each channel first
// limited to 0..1. Both run from -0.5 to 0.5; a grey is at (0, 0).
struct Chroma { double cb = 0.0, cr = 0.0; };
inline Chroma ChromaBt709(const Rgb3& c) {
  const double r = std::min(std::max(c.r, 0.0), 1.0), g = std::min(std::max(c.g, 0.0), 1.0), b = std::min(std::max(c.b, 0.0), 1.0);
  const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
  return {(b - y) / 1.8556, (r - y) / 1.5748};
}
// The vectorscope histogram: an n x n grid of pixel counts, row 0 on top. A pixel lands in column floor((Cb + 0.5) n) and row floor((0.5 - Cr) n), each limited to 0..n - 1
// (so Cb = +0.5 and Cr = -0.5 fall into the last column and the last row, and rounding at the edge of the plane never leaves the grid). A pixel with a channel that is not a number is not counted. n below 1 gives an empty grid.
inline std::vector<std::uint32_t> VectorscopeBins(const std::vector<Rgb3>& pixels, int n) {
  if (n < 1) return {};
  std::vector<std::uint32_t> bins(static_cast<size_t>(n) * static_cast<size_t>(n), 0);
  for (const Rgb3& p : pixels) {
    if (std::isnan(p.r) || std::isnan(p.g) || std::isnan(p.b)) continue;
    const Chroma c = ChromaBt709(p);
    const int col = std::min(std::max(static_cast<int>(std::floor((c.cb + 0.5) * n)), 0), n - 1);
    const int row = std::min(std::max(static_cast<int>(std::floor((0.5 - c.cr) * n)), 0), n - 1);
    ++bins[static_cast<size_t>(row) * n + col];
  }
  return bins;
}

// ---- RGB parade ------------------------------------------------------------------------------------------------------------
// The parade of a width x height image (top-down rows): for each channel (0 red, 1 green, 2 blue) a width x levels grid, element [x * levels + k] counting the pixels of
// column x whose channel value falls into level k = floor(value levels), limited to 0..levels - 1 (so a value below 0 is level 0 and one above 1 the last level). A pixel with a channel that is not a number is not counted in
// any channel. A size that is not positive, or an image of another size, gives three empty grids.
struct Parade { std::vector<std::uint32_t> channel[3]; };
inline Parade RgbParade(const std::vector<Rgb3>& image, int width, int height, int levels) {
  Parade out;
  if (width < 1 || height < 1 || levels < 1 || image.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) return out;
  for (auto& c : out.channel) c.assign(static_cast<size_t>(width) * levels, 0);
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const Rgb3& p = image[static_cast<size_t>(y) * width + x];
      if (std::isnan(p.r) || std::isnan(p.g) || std::isnan(p.b)) continue;
      const double v[3] = {p.r, p.g, p.b};
      for (int c = 0; c < 3; ++c) {
        const int k = static_cast<int>(std::min(std::max(std::floor(v[c] * levels), 0.0), levels - 1.0));
        ++out.channel[c].at(static_cast<size_t>(x) * levels + k);
      }
    }
  return out;
}

// ---- Sample line -----------------------------------------------------------------------------------------------------------
// Values along a line drawn on an image (top-down rows, pixel (i, j) holds the value at the point (i + 1/2, j + 1/2)). The line runs from (x0, y0) to (x1, y1) in pixel
// units and is read at `count` equally spaced points, the first at the start and the last at the end (a count of 1 reads the start), by bilinear interpolation with the
// edge pixels repeated outside the image. `lengthPixels` is the distance from start to end. An image of the wrong size, a size that is not positive or a count below 1
// gives no samples.
struct LineSamples { std::vector<Rgb3> values; double lengthPixels = 0.0; };
inline LineSamples SampleImageLine(const std::vector<Rgb3>& image, int width, int height, double x0, double y0, double x1, double y1, int count) {
  LineSamples out;
  if (width < 1 || height < 1 || count < 1 || image.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) return out;
  out.lengthPixels = std::hypot(x1 - x0, y1 - y0);
  auto px = [&](int i, int j) -> const Rgb3& {
    return image[static_cast<size_t>(std::min(std::max(j, 0), height - 1)) * width + static_cast<size_t>(std::min(std::max(i, 0), width - 1))];
  };
  for (int s = 0; s < count; ++s) {
    const double t = count == 1 ? 0.0 : static_cast<double>(s) / (count - 1);
    const double fx = x0 + (x1 - x0) * t - 0.5, fy = y0 + (y1 - y0) * t - 0.5;
    const double ix = std::floor(fx), iy = std::floor(fy);
    const double ax = fx - ix, ay = fy - iy;
    const int i = static_cast<int>(ix), j = static_cast<int>(iy);
    const Rgb3 &a = px(i, j), &b = px(i + 1, j), &c = px(i, j + 1), &d = px(i + 1, j + 1);
    auto mix = [&](double va, double vb, double vc, double vd) { return (va * (1 - ax) + vb * ax) * (1 - ay) + (vc * (1 - ax) + vd * ax) * ay; };
    out.values.push_back({mix(a.r, b.r, c.r, d.r), mix(a.g, b.g, c.g, d.g), mix(a.b, b.b, c.b, d.b)});
  }
  return out;
}

// ---- Image projection --------------------------------------------------------------------------------------------------------
// How a point of an object (x, y, z) with a surface normal (nx, ny, nz) gets image coordinates (u, v): Flat uses (x, y). Box picks the face of the unit cube the normal points
// at (the axis of the largest absolute component, the first of x, y, z on a tie) and reads the two other coordinates so that the image is not mirrored when the face is seen
// from outside with z (or y for the top and bottom faces) up: +x (y, z), -x (-y, z), +y (-x, z), -y (x, z), +z (x, y), -z (x, -y) (a normal component of -0 counts as negative; the zero normal reads the +x face). Sphere uses the longitude and latitude of
// the direction from the origin: u = atan2(y, x) / 2 pi + 1/2, v = atan2(z, hypot(x, y)) / pi + 1/2. Tube wraps the image around the z axis: u as for the sphere, v = z + 1/2.
// The point at the origin (and any point on the z axis for Tube) gets u = 1/2, since atan2(0, 0) is 0.
enum class ProjectionMode { Flat, Box, Sphere, Tube };
struct Uv { double u = 0.0, v = 0.0; };
inline Uv ProjectImagePoint(ProjectionMode mode, double x, double y, double z, double nx, double ny, double nz) {
  switch (mode) {
    case ProjectionMode::Flat: return {x, y};
    case ProjectionMode::Box: {
      const double ax = std::fabs(nx), ay = std::fabs(ny), az = std::fabs(nz);
      if (ax >= ay && ax >= az) return std::signbit(nx) ? Uv{-y, z} : Uv{y, z};
      if (ay >= az) return std::signbit(ny) ? Uv{x, z} : Uv{-x, z};
      return std::signbit(nz) ? Uv{x, -y} : Uv{x, y};
    }
    case ProjectionMode::Sphere: return {std::atan2(y, x) / (2.0 * kScopePi) + 0.5, std::atan2(z, std::hypot(x, y)) / kScopePi + 0.5};
    case ProjectionMode::Tube: return {std::atan2(y, x) / (2.0 * kScopePi) + 0.5, z + 0.5};
  }
  return {0.0, 0.0};
}

// ---- Hue, lightness, saturation ----------------------------------------------------------------------------------------------------
// The HLS colour model as the picker shows it: hue in degrees (any value, taken modulo 360), lightness and saturation 0..1 (limited). With C = (1 - |2 l - 1|) s, the colour is
// the hexcone point of chroma C and hue sector h / 60 plus the offset m = l - C / 2 on every channel.
struct Hls { double h = 0.0, l = 0.0, s = 0.0; };
inline Rgb3 HlsToRgb(const Hls& in) {
  const double l = std::min(std::max(in.l, 0.0), 1.0), s = std::min(std::max(in.s, 0.0), 1.0);
  const double h = in.h - 360.0 * std::floor(in.h / 360.0);  // 0 up to 360 (360 itself only by rounding of a tiny negative hue)
  const double c = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
  const double hp = h / 60.0;
  const double x = c * (1.0 - std::fabs(std::fmod(hp, 2.0) - 1.0));
  double r = 0.0, g = 0.0, b = 0.0;
  switch (static_cast<int>(std::floor(hp)) % 6) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
  }
  const double m = l - c / 2.0;
  return {r + m, g + m, b + m};
}
// The inverse: hue 0..360 (0 for a grey), lightness (max + min) / 2, saturation (max - min) / (1 - |2 l - 1|) (0 for black, white and every grey).
inline Hls RgbToHls(const Rgb3& c) {
  const double hi = std::max(c.r, std::max(c.g, c.b)), lo = std::min(c.r, std::min(c.g, c.b));
  const double d = hi - lo, l = (hi + lo) / 2.0;
  if (!(d > 0.0)) return {0.0, l, 0.0};
  double h;
  if (hi == c.r) h = (c.g - c.b) / d;
  else if (hi == c.g) h = (c.b - c.r) / d + 2.0;
  else h = (c.r - c.g) / d + 4.0;
  h *= 60.0;
  if (h < 0.0) h += 360.0;
  return {h, l, d / (1.0 - std::fabs(2.0 * l - 1.0))};
}

// ---- False colour -------------------------------------------------------------------------------------------------------------------
// A luminance image shown in false colour: the legend runs from `minValue` to `maxValue` and is cut into `segments` equal parts (equal on the linear axis, or on the log10 axis
// when `logScale` is set, which needs 0 < minValue < maxValue); a value belongs to segment k = floor((value - min) / (max - min) segments), a value below the range to the
// first segment and a value above it (or exactly at the maximum) to the last. A settings set that does not make sense (no segments, max not above min, a log scale with a
// minimum that is not above 0) and a value that is not a number give -1; with the log scale a value that is not above 0 belongs to the first segment.
struct FalseColourSettings {
  double minValue = 0.0, maxValue = 1.0;
  int segments = 10;
  bool logScale = false;
  enum class Palette { Spectrum, Grey } palette = Palette::Spectrum;
};
inline bool FalseColourValid(const FalseColourSettings& s) {
  if (s.segments < 1 || !std::isfinite(s.minValue) || !std::isfinite(s.maxValue) || !(s.maxValue > s.minValue)) return false;
  return !s.logScale || s.minValue > 0.0;
}
inline int FalseColourSegment(double value, const FalseColourSettings& s) {
  if (!FalseColourValid(s) || std::isnan(value)) return -1;
  double t;
  if (s.logScale) {
    if (!(value > 0.0)) return 0;
    t = (std::log10(value) - std::log10(s.minValue)) / (std::log10(s.maxValue) - std::log10(s.minValue));
  } else {
    t = (value - s.minValue) / (s.maxValue - s.minValue);
  }
  if (t <= 0.0) return 0;
  const double k = std::floor(t * s.segments);
  return k < s.segments ? static_cast<int>(k) : s.segments - 1;
}
// The legend: the segments + 1 boundary values, min + i (max - min) / segments on the linear axis and min (max / min)^(i / segments) on the log axis. Empty for settings that do not make sense.
inline std::vector<double> FalseColourLegend(const FalseColourSettings& s) {
  std::vector<double> e;
  if (!FalseColourValid(s)) return e;
  for (int i = 0; i <= s.segments; ++i) {
    const double f = static_cast<double>(i) / s.segments;
    e.push_back(s.logScale ? s.minValue * std::pow(s.maxValue / s.minValue, f) : s.minValue + (s.maxValue - s.minValue) * f);
  }
  return e;
}
// The colour of segment k: the spectrum palette runs from blue (k = 0) through cyan, green and yellow to red (the last segment), hue 240 (1 - k / (segments - 1)) at full
// saturation and lightness 1/2; a single segment is blue. The grey palette runs from black to white, k / (segments - 1) on every channel (a single segment is black).
// A segment outside 0..segments - 1 is limited to it.
inline Rgb3 FalseColourOfSegment(int k, const FalseColourSettings& s) {
  const int n = std::max(s.segments, 1);
  const double f = n == 1 ? 0.0 : static_cast<double>(std::min(std::max(k, 0), n - 1)) / (n - 1);
  if (s.palette == FalseColourSettings::Palette::Grey) return {f, f, f};
  return HlsToRgb({240.0 * (1.0 - f), 0.5, 1.0});
}
// The false-colour picture of a width x height luminance image (top-down rows): each pixel gets the colour of its segment, a value that is not a number is black. When
// `contours` is set a pixel is painted white when its segment differs from the segment of the pixel to its right or of the pixel below it (those that exist), which draws one
// line along every boundary between two segments. An image of the wrong size or settings that do not make sense give an empty picture.
inline std::vector<Rgb3> FalseColourImage(const std::vector<double>& luminance, int width, int height, const FalseColourSettings& s, bool contours) {
  std::vector<Rgb3> out;
  if (width < 1 || height < 1 || luminance.size() != static_cast<size_t>(width) * static_cast<size_t>(height) || !FalseColourValid(s)) return out;
  std::vector<int> seg(luminance.size());
  for (size_t i = 0; i < luminance.size(); ++i) seg[i] = FalseColourSegment(luminance[i], s);
  out.resize(luminance.size());
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const size_t i = static_cast<size_t>(y) * width + x;
      bool edge = false;
      if (contours) {
        if (x + 1 < width && seg[i + 1] != seg[i]) edge = true;
        if (y + 1 < height && seg[i + width] != seg[i]) edge = true;
      }
      if (edge) out[i] = {1.0, 1.0, 1.0};
      else if (seg[i] < 0) out[i] = {0.0, 0.0, 0.0};
      else out[i] = FalseColourOfSegment(seg[i], s);
    }
  return out;
}

// ---- Film reconstruction filter ------------------------------------------------------------------------------------------------------
// The pixel reconstruction filter of the film: the weight of a sample at distance x (in pixels) from the pixel centre, for a filter of radius r (in pixels), zero beyond |x| > r.
// Box: 1. Gaussian: exp(-x^2 / (2 sigma^2)) with sigma = r / 3 (so the curve is cut where it has fallen to exp(-4.5)). BlackmanHarris: the four-term window of F. J. Harris (1978),
// 0.35875 + 0.48829 cos(pi x / r) + 0.14128 cos(2 pi x / r) + 0.01168 cos(3 pi x / r). A radius that is not above 0 gives weight 1 at x = 0 and 0 elsewhere.
enum class FilmFilter { Box, Gaussian, BlackmanHarris };
inline double FilmFilterWeight(FilmFilter type, double x, double radius) {
  if (!(radius > 0.0)) return x == 0.0 ? 1.0 : 0.0;
  const double ax = std::fabs(x);
  if (!(ax <= radius)) return 0.0;
  switch (type) {
    case FilmFilter::Box: return 1.0;
    case FilmFilter::Gaussian: { const double sigma = radius / 3.0; return std::exp(-ax * ax / (2.0 * sigma * sigma)); }
    case FilmFilter::BlackmanHarris: {
      const double a = kScopePi * ax / radius;
      return 0.35875 + 0.48829 * std::cos(a) + 0.14128 * std::cos(2.0 * a) + 0.01168 * std::cos(3.0 * a);
    }
  }
  return 0.0;
}
// The filtered image of a width x height single-channel image (top-down rows): each pixel becomes the weighted mean of the pixels within `radius` of it (offsets of whole
// pixels dx, dy with the separable weight w(dx) w(dy)); at the image edge the missing pixels are left out and the weights of the others renormalised, so a constant image stays
// constant everywhere. An image of the wrong size gives an empty result.
inline std::vector<double> FilmFilterImage(const std::vector<double>& image, int width, int height, FilmFilter type, double radius) {
  if (width < 1 || height < 1 || image.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) return {};
  const int reach = radius > 0.0 ? static_cast<int>(std::floor(radius)) : 0;
  std::vector<double> out(image.size());
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      double sum = 0.0, wsum = 0.0;
      for (int dy = -reach; dy <= reach; ++dy) {
        const int yy = y + dy;
        if (yy < 0 || yy >= height) continue;
        const double wy = FilmFilterWeight(type, dy, radius);
        for (int dx = -reach; dx <= reach; ++dx) {
          const int xx = x + dx;
          if (xx < 0 || xx >= width) continue;
          const double w = wy * FilmFilterWeight(type, dx, radius);
          sum += w * image[static_cast<size_t>(yy) * width + xx];
          wsum += w;
        }
      }
      out[static_cast<size_t>(y) * width + x] = wsum > 0.0 ? sum / wsum : image[static_cast<size_t>(y) * width + x];
    }
  return out;
}

}  // namespace dino8::kernel::outscape
