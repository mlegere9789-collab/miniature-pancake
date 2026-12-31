#pragma once

// Procedural texture items of the Rhino render material editor (census rows) as closed-form functions with definitions written for Dino 8: add, exposure, white cell noise, granite
// speckles, fractal noise, turbulence, Perlin marble, waves, wave warper, wood rings, gradient, grid, mask, perturbing, projection change, resample and a plain bitmap. Header-only and free of
// the document model. Colours are Rgb3; texture coordinates (u, v) are unit-square coordinates. Every function states its edge cases in its comment.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_sq24_tex.h"
#include "dino8/kernel/outscape_sq26_noise.h"

namespace dino8::kernel::censusthirtynine {

using outscape::Rgb3;

constexpr double kTwoPi = 6.283185307179586476925286766559;

// ---- Add and exposure -----------------------------------------------------------------------------------------------------------
// The sum of two textures, channel by channel; with `clamp_to_one` every channel is limited to at most 1 (never raised: values below 1, including negative ones, stay as they are).
inline Rgb3 AddColours(const Rgb3& a, const Rgb3& b, bool clamp_to_one) {
  Rgb3 s{a.r + b.r, a.g + b.g, a.b + b.b};
  if (clamp_to_one) {
    s.r = std::min(s.r, 1.0);
    s.g = std::min(s.g, 1.0);
    s.b = std::min(s.b, 1.0);
  }
  return s;
}
// Exposure in stops: every channel is multiplied by 2 to the power of the stops (+1 doubles, -1 halves); stops that are not a number count as 0.
inline Rgb3 ExposeColour(const Rgb3& c, double stops) {
  const double f = std::isnan(stops) ? 1.0 : std::exp2(stops);
  return {c.r * f, c.g * f, c.b * f};
}

// ---- White cell noise -------------------------------------------------------------------------------------------------------------
// The 32-bit finaliser of the public MurmurHash3 (h ^= h >> 16; h *= 0x85ebca6b; h ^= h >> 13; h *= 0xc2b2ae35; h ^= h >> 16).
inline std::uint32_t HashMix32(std::uint32_t h) {
  h ^= h >> 16;
  h *= 0x85ebca6bU;
  h ^= h >> 13;
  h *= 0xc2b2ae35U;
  h ^= h >> 16;
  return h;
}
// A value in 0 .. 1 (never 1) for an integer cell: h = seed, then h = HashMix32(h ^ cell) for the x, y and z cell number in turn (each cell number taken modulo 2^32), value = h / 2^32.
inline double CellNoise(long long ix, long long iy, long long iz, std::uint32_t seed) {
  std::uint32_t h = seed;
  h = HashMix32(h ^ static_cast<std::uint32_t>(static_cast<std::uint64_t>(ix)));
  h = HashMix32(h ^ static_cast<std::uint32_t>(static_cast<std::uint64_t>(iy)));
  h = HashMix32(h ^ static_cast<std::uint32_t>(static_cast<std::uint64_t>(iz)));
  return static_cast<double>(h) / 4294967296.0;
}
// A whole-number double as a cell number: a value that is not finite counts as 0, one beyond +-2^62 saturates at +-2^62 (so the conversion to an integer is always defined).
inline long long ClampCell(double c) {
  if (!std::isfinite(c)) return 0LL;
  const double lim = 4611686018427387904.0;
  if (c >= lim) return 4611686018427387904LL;
  if (c <= -lim) return -4611686018427387904LL;
  return static_cast<long long>(c);
}
// The cell number floor(v scale), saturating at +-2^62; a value that is not finite counts as cell 0.
inline long long CellOf(double v, double scale) { return ClampCell(std::floor(v * scale)); }
// The noise texture: the cell noise of the cell floor(scale p) in each axis.
inline double NoiseTexture(double x, double y, double z, double scale, std::uint32_t seed) { return CellNoise(CellOf(x, scale), CellOf(y, scale), CellOf(z, scale), seed); }
// The granite texture: the speck colour where the cell noise of the cell floor(scale p) is below the density (so a density of 0 gives none and of 1 or more every cell), else the base colour.
inline Rgb3 GraniteColour(double x, double y, double z, double scale, double density, std::uint32_t seed, const Rgb3& base, const Rgb3& speck) {
  return NoiseTexture(x, y, z, scale, seed) < density ? speck : base;
}

// ---- Fractal noise, turbulence, Perlin marble -----------------------------------------------------------------------------------------
inline int ClampOctaves(int octaves) { return std::min(std::max(octaves, 1), 16); }
// Fractal Brownian motion: the sum over k = 0 .. n - 1 of gain^k times the improved noise at lacunarity^k p, with the octave count n limited to 1 .. 16.
inline double FbmValue(double x, double y, double z, int octaves, double lacunarity, double gain) {
  double sum = 0.0, freq = 1.0, amp = 1.0;
  for (int k = 0; k < ClampOctaves(octaves); ++k) {
    sum += amp * outscape::ImprovedNoise(x * freq, y * freq, z * freq);
    freq *= lacunarity;
    amp *= gain;
  }
  return sum;
}
// Turbulence: the sum over k = 0 .. n - 1 of the absolute improved noise at 2^k p divided by 2^k, n limited to 1 .. 16 (never negative).
inline double TurbulenceValue(double x, double y, double z, int octaves) {
  double sum = 0.0, freq = 1.0;
  for (int k = 0; k < ClampOctaves(octaves); ++k) {
    sum += std::fabs(outscape::ImprovedNoise(x * freq, y * freq, z * freq)) / freq;
    freq *= 2.0;
  }
  return sum;
}
// Perlin marble: 1/2 + 1/2 sin(2 pi (frequency x + strength F)) with F the fractal noise at p (lacunarity 2, gain 1/2, the octave count n); 0 .. 1.
inline double PerlinMarbleValue(double x, double y, double z, double frequency, double strength, int octaves) {
  return 0.5 + 0.5 * std::sin(kTwoPi * (frequency * x + strength * FbmValue(x, y, z, octaves, 2.0, 0.5)));
}

// ---- Waves, wave warper -----------------------------------------------------------------------------------------------------------
// Ripples around a centre: 1/2 + 1/2 sin(2 pi frequency d + phase) with d the distance of (u, v) from (cu, cv); 0 .. 1.
inline double WavesValue(double u, double v, double cu, double cv, double frequency, double phase) {
  return 0.5 + 0.5 * std::sin(kTwoPi * frequency * std::hypot(u - cu, v - cv) + phase);
}
struct Uv { double u = 0.0, v = 0.0; };
// The wave warper moves a point sideways by a sine of the other coordinate: u' = u + amplitude sin(2 pi frequency v + phase), v' = v + amplitude sin(2 pi frequency u + phase).
inline Uv WaveWarp(double u, double v, double amplitude, double frequency, double phase) {
  return {u + amplitude * std::sin(kTwoPi * frequency * v + phase), v + amplitude * std::sin(kTwoPi * frequency * u + phase)};
}

// ---- Wood ---------------------------------------------------------------------------------------------------------------------------
// Growth rings around the y axis: r = ring_scale hypot(x, z) + strength N(x, y, z) with N the improved noise, value = r - floor(r), 0 up to (not including) 1.
inline double WoodValue(double x, double y, double z, double ring_scale, double strength) {
  const double r = ring_scale * std::hypot(x, z) + strength * outscape::ImprovedNoise(x, y, z);
  return r - std::floor(r);
}

// ---- Gradient -----------------------------------------------------------------------------------------------------------------------
enum class GradientMode { AlongU, AlongV, Diagonal, Radial };
inline const char* GradientModeName(GradientMode m) {
  switch (m) {
    case GradientMode::AlongU: return "u";
    case GradientMode::AlongV: return "v";
    case GradientMode::Diagonal: return "diagonal";
    case GradientMode::Radial: return "radial";
  }
  return "";
}
// Reads a mode name ("u", "v", "diagonal", "radial", exactly); anything else is refused with a message that names the text and the accepted values.
inline bool ParseGradientMode(const std::string& text, GradientMode* mode, std::string* error) {
  for (GradientMode m : {GradientMode::AlongU, GradientMode::AlongV, GradientMode::Diagonal, GradientMode::Radial}) {
    if (text == GradientModeName(m)) {
      if (mode) *mode = m;
      return true;
    }
  }
  if (error) *error = "unknown gradient mode '" + text + "' (use u, v, diagonal or radial)";
  return false;
}
// The ramp position t in 0 .. 1: u, v, (u + v) / 2, or twice the distance from (1/2, 1/2); all limited to 0 .. 1.
inline double GradientPosition(GradientMode mode, double u, double v) {
  double t = 0.0;
  switch (mode) {
    case GradientMode::AlongU: t = u; break;
    case GradientMode::AlongV: t = v; break;
    case GradientMode::Diagonal: t = 0.5 * (u + v); break;
    case GradientMode::Radial: t = 2.0 * std::hypot(u - 0.5, v - 0.5); break;
  }
  return std::min(std::max(t, 0.0), 1.0);
}
// The colour of the ramp from `a` (position 0) to `b` (position 1), mixed linearly per channel.
inline Rgb3 GradientColour(GradientMode mode, double u, double v, const Rgb3& a, const Rgb3& b) { return outscape::BlendColours(a, b, GradientPosition(mode, u, v)); }

// ---- Grid ---------------------------------------------------------------------------------------------------------------------------
// A line grid with `cells_u` by `cells_v` cells over the unit square (a count below 1 counts as 1), lines centred on the cell borders with the width `line_width` as a fraction of a cell
// (limited to 0 .. 1): 1 on a line (a point exactly half a width from a border is on the line), 0 elsewhere. Repeats with period 1 in both directions, also for negative coordinates.
inline double GridValue(double u, double v, int cells_u, int cells_v, double line_width) {
  const double w = std::max(line_width, 0.0) * 0.5;
  const double fu = u * std::max(cells_u, 1), fv = v * std::max(cells_v, 1);
  const double du = fu - std::floor(fu), dv = fv - std::floor(fv);
  return (du <= w || du >= 1.0 - w || dv <= w || dv >= 1.0 - w) ? 1.0 : 0.0;
}

// ---- Mask -------------------------------------------------------------------------------------------------------------------------
// A texture limited by a mask value: the texture where mask >= threshold (with `invert`, where it is below), black elsewhere; a mask that is not a number is never at or above the threshold.
inline Rgb3 MaskColour(const Rgb3& texture, double mask, double threshold, bool invert) {
  const bool at_or_above = mask >= threshold;
  return (invert ? !at_or_above : at_or_above) ? texture : Rgb3{0.0, 0.0, 0.0};
}

// ---- Perturbing -------------------------------------------------------------------------------------------------------------------
// Moves a point by improved noise: u' = u + amplitude N(f u, f v, 0.37), v' = v + amplitude N(f u, f v, 0.81) with f the frequency.
inline Uv PerturbUv(double u, double v, double amplitude, double frequency) {
  return {u + amplitude * outscape::ImprovedNoise(frequency * u, frequency * v, 0.37), v + amplitude * outscape::ImprovedNoise(frequency * u, frequency * v, 0.81)};
}

// ---- Projection change ----------------------------------------------------------------------------------------------------------
enum class Projection { PlanarXy, PlanarXz, PlanarYz, Cylindrical, Spherical };
inline const char* ProjectionName(Projection p) {
  switch (p) {
    case Projection::PlanarXy: return "planar xy";
    case Projection::PlanarXz: return "planar xz";
    case Projection::PlanarYz: return "planar yz";
    case Projection::Cylindrical: return "cylindrical";
    case Projection::Spherical: return "spherical";
  }
  return "";
}
inline bool ParseProjection(const std::string& text, Projection* p, std::string* error) {
  for (Projection q : {Projection::PlanarXy, Projection::PlanarXz, Projection::PlanarYz, Projection::Cylindrical, Projection::Spherical}) {
    if (text == ProjectionName(q)) {
      if (p) *p = q;
      return true;
    }
  }
  if (error) *error = "unknown projection '" + text + "' (use planar xy, planar xz, planar yz, cylindrical or spherical)";
  return false;
}
// The texture coordinates of a point: planar projections take two coordinates (xy: (x, y); xz: (x, z); yz: (y, z)); cylindrical gives (atan2(y, x) / 2 pi + 1/2, z); spherical gives
// (atan2(y, x) / 2 pi + 1/2, 1/2 + asin(z / r) / pi) with r the distance from the origin, and (1/2, 1/2) at the origin.
inline Uv ProjectPoint(Projection p, double x, double y, double z) {
  const double pi = kTwoPi / 2.0;
  switch (p) {
    case Projection::PlanarXy: return {x, y};
    case Projection::PlanarXz: return {x, z};
    case Projection::PlanarYz: return {y, z};
    case Projection::Cylindrical: return {std::atan2(y, x) / kTwoPi + 0.5, z};
    case Projection::Spherical: {
      const double r = std::sqrt(x * x + y * y + z * z);
      if (r == 0.0) return {0.5, 0.5};
      return {std::atan2(y, x) / kTwoPi + 0.5, 0.5 + std::asin(z / r) / pi};
    }
  }
  return {};
}

// ---- Resample -----------------------------------------------------------------------------------------------------------------------
// u' = scale_u u + offset_u, v' = scale_v v + offset_v; with `wrap` each is reduced to 0 up to (not including) 1 by dropping its whole part (also below zero), otherwise limited to 0 .. 1.
inline Uv ResampleUv(double u, double v, double scale_u, double scale_v, double offset_u, double offset_v, bool wrap) {
  double a = scale_u * u + offset_u, b = scale_v * v + offset_v;
  if (wrap) {
    a -= std::floor(a);
    b -= std::floor(b);
  } else {
    a = std::min(std::max(a, 0.0), 1.0);
    b = std::min(std::max(b, 0.0), 1.0);
  }
  return {a, b};
}

// ---- Simple bitmap ----------------------------------------------------------------------------------------------------------------
// A bitmap of `width` by `height` texels, row 0 first, texel (i, j) at index j width + i; row 0 lies at v = 0 and column 0 at u = 0.
struct Bitmap {
  int width = 0, height = 0;
  std::vector<Rgb3> texels;
};
// Nearest-texel reading: column floor(u width), row floor(v height); with `wrap` the index is reduced modulo the size (negative included), otherwise limited to the first and last texel.
// An empty bitmap, or one whose texel count differs from width times height, reads black; a coordinate that is not finite reads index 0; the index before wrapping or limiting saturates at +-2^62.
inline Rgb3 SampleBitmap(const Bitmap& bm, double u, double v, bool wrap) {
  if (bm.width < 1 || bm.height < 1 || bm.texels.size() != static_cast<std::size_t>(bm.width) * static_cast<std::size_t>(bm.height)) return {0.0, 0.0, 0.0};
  auto pick = [wrap](double t, int n) {
    const double c = std::floor(t * n);
    long long i = ClampCell(c);
    if (wrap) {
      i %= n;
      if (i < 0) i += n;
    } else {
      i = std::min(std::max(i, 0LL), static_cast<long long>(n) - 1);
    }
    return static_cast<std::size_t>(i);
  };
  return bm.texels[pick(v, bm.height) * static_cast<std::size_t>(bm.width) + pick(u, bm.width)];
}

}  // namespace dino8::kernel::censusthirtynine
