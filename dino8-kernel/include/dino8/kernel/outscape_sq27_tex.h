#pragma once

// Outscape wave 27, textures: the fractal (fBm) pattern, the turbulence pattern, the noise pattern and the waves (ripple) pattern, all built on the improved gradient noise
// of K. Perlin (outscape_sq26_noise.h). Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_sq26_noise.h"

namespace dino8::kernel::outscape {

constexpr int kFractalMaxOctaves = 16;

// ---- Fractal sum and turbulence ----------------------------------------------------------------------------------------------------
// The point is scaled, q = scale p. Octave k (k = 0 .. n - 1) reads the noise at lacunarity^k q and is weighted gain^k; n is the octave count limited to 1 .. 16, the gain is limited to
// 0 .. 1 and the lacunarity is at least 1. Both patterns are divided by the weight sum W = sum of gain^k, so the fractal value F = (sum gain^k noise(lacunarity^k q)) / W lies in -1 .. 1 and
// the turbulence T = (sum gain^k |noise(lacunarity^k q)|) / W lies in 0 .. 1. A gain of 0 leaves the first octave only. A value that is not a number (scale, gain, lacunarity) is replaced
// by the default (1, 0.5, 2).
struct FractalSettings {
  double scale = 1.0, lacunarity = 2.0, gain = 0.5;
  int octaves = 4;
};
inline double FractalFiniteOr(double v, double fallback) { return std::isfinite(v) ? v : fallback; }
inline double FractalSum(const FractalSettings& s, double x, double y, double z, bool absolute) {
  const int n = std::min(std::max(s.octaves, 1), kFractalMaxOctaves);
  const double gain = std::min(std::max(FractalFiniteOr(s.gain, 0.5), 0.0), 1.0);
  const double lac = std::max(FractalFiniteOr(s.lacunarity, 2.0), 1.0);
  const double sc = FractalFiniteOr(s.scale, 1.0);
  double sum = 0.0, weight = 0.0, f = sc;
  for (int k = 0; k < n; ++k) {
    const double amp = std::pow(gain, k);
    const double v = ImprovedNoise(x * f, y * f, z * f);
    sum += amp * (absolute ? std::fabs(v) : v);
    weight += amp;
    f *= lac;
  }
  return sum / weight;
}
inline double FractalValue(const FractalSettings& s, double x, double y, double z) { return FractalSum(s, x, y, z, false); }
inline double TurbulenceValue(const FractalSettings& s, double x, double y, double z) { return FractalSum(s, x, y, z, true); }
// The grey shown by the fractal pattern is 1/2 + F/2 (0 .. 1); the turbulence pattern shows T itself.
inline double FractalGrey(const FractalSettings& s, double x, double y, double z) { return 0.5 + 0.5 * FractalValue(s, x, y, z); }

// ---- Noise pattern ---------------------------------------------------------------------------------------------------------------------
// The grey of the noise pattern is 1/2 + contrast/2 noise(scale p + shift(seed)), limited to 0 .. 1; the seed moves the point by (17 seed, 31 seed, 5 seed) whole lattice cells (before the
// scaling is applied the shift is added to the scaled point), so the pattern with another seed is another cut of the same noise and a lattice point stays at 1/2.
struct NoiseSettings {
  double scale = 1.0, contrast = 1.0;
  int seed = 0;
};
inline double NoiseGrey(const NoiseSettings& s, double x, double y, double z) {
  const double sc = FractalFiniteOr(s.scale, 1.0);
  const double shift = static_cast<double>(s.seed);
  const double n = ImprovedNoise(x * sc + 17.0 * shift, y * sc + 31.0 * shift, z * sc + 5.0 * shift);
  const double g = 0.5 + 0.5 * FractalFiniteOr(s.contrast, 1.0) * n;
  return std::min(std::max(g, 0.0), 1.0);
}

// ---- Waves ------------------------------------------------------------------------------------------------------------------------------
// The ripple pattern: with q = scale p, the phase coordinate d is q.x for Bands and the distance |q| from the origin for Rings; the value is 1/2 + 1/2 sin(2 pi (frequency d + phase + distortion
// F)) where F is the fractal value (scale 1, lacunarity 2, gain 1/2, the given octave count) at q; a distortion of 0 leaves exact sine bands or rings (value 1/2 on the origin ring for phase 0).
enum class WaveShape { Bands, Rings };
struct WavesSettings {
  double scale = 1.0, frequency = 1.0, phase = 0.0, distortion = 0.0;
  int octaves = 2;
  WaveShape shape = WaveShape::Rings;
};
inline double WavesValue(const WavesSettings& s, double x, double y, double z) {
  const double sc = FractalFiniteOr(s.scale, 1.0);
  const double qx = x * sc, qy = y * sc, qz = z * sc;
  const double d = s.shape == WaveShape::Bands ? qx : std::sqrt(qx * qx + qy * qy + qz * qz);
  const int n = std::min(std::max(s.octaves, 1), kFractalMaxOctaves);
  double sum = 0.0, weight = 0.0;
  for (int k = 0; k < n; ++k) {
    const double amp = std::pow(0.5, k), f = std::pow(2.0, k);
    sum += amp * ImprovedNoise(qx * f, qy * f, qz * f);
    weight += amp;
  }
  const double warp = s.distortion * (sum / weight);
  return 0.5 + 0.5 * std::sin(2.0 * 3.14159265358979323846 * (s.frequency * d + s.phase + warp));
}

}  // namespace dino8::kernel::outscape
