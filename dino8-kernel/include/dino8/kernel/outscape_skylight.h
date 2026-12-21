#pragma once

// Outscape sun and sky light controls: the fall of the sky through twilight, the sun and sky brightness multipliers, the colour of
// sunlight along the air mass, and the cloud cover (the covered cells of the sky, the dimming of the sun and the overcast sky).
// Header-only and free of the document model, like outscape_calc.h. Angles in degrees where the name says so; illuminance in lux.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_sky.h"

namespace dino8::kernel::outscape {

// ---- Twilight ---------------------------------------------------------------------------------------------------------
// Astronomical twilight ends when the sun is 18 degrees below the horizon, where the sky is fully dark.
constexpr double kTwilightEndDepthDeg = 18.0;
// Decades of brightness lost per degree of sun depth below the horizon (so the sky is about 118 times dimmer 6 degrees down, the
// civil twilight depth, where street lights come on).
constexpr double kTwilightDecadesPerDegree = 0.345;
// The brightness of the sky relative to its brightness with the sun on the horizon, for a sun at `elevationDeg`: 1 for a sun at or above
// the horizon; below it the falling curve f(d) = (10^(-k d) - 10^(-k D)) / (1 - 10^(-k D)) of the depth d = -elevation, k the constant above and D = 18
// degrees, which equals 1 at d = 0, falls steadily, and is exactly 0 at 18 degrees and beyond. An unknown elevation counts as the horizon.
inline double TwilightSkyFactor(double elevationDeg) {
  if (!std::isfinite(elevationDeg) || elevationDeg >= 0.0) return 1.0;
  const double d = -elevationDeg;
  if (d >= kTwilightEndDepthDeg) return 0.0;
  const double floorValue = std::pow(10.0, -kTwilightDecadesPerDegree * kTwilightEndDepthDeg);
  return (std::pow(10.0, -kTwilightDecadesPerDegree * d) - floorValue) / (1.0 - floorValue);
}

// ---- Sun and sky brightness ----------------------------------------------------------------------------------------------
// Horizontal illuminance (lux) of the clear sky dome for a sun at `elevationDeg`: half of the sunlight the air removes from the beam
// is scattered down, E = 0.5 E0 sin(h') (1 - exp(-tau m)) (0.005 + 0.995 sin h') in the day (E0 and tau of outscape_sky.h, m the air mass, h' the
// elevation limited to 0..90) and the twilight factor of a sun below the horizon times the value at the horizon.
inline double SkyDiffuseHorizontalLux(double elevationDeg) {
  const double h = std::isfinite(elevationDeg) ? std::min(std::max(elevationDeg, 0.0), 90.0) : 0.0;
  const double s = std::sin(h * kDegToRad);
  const double day = 0.5 * kSolarIlluminanceConstantLux * (1.0 - std::exp(-kClearSkyOpticalDepth * AirMassKastenYoung(h))) * (0.005 + 0.995 * s);
  return day * TwilightSkyFactor(elevationDeg);
}
struct SunSkySettings {
  double sunBrightness = 1.0;  // multiplier of the direct sun
  double skyBrightness = 1.0;  // multiplier of the sky dome
};
struct SunSkyLight {
  double sunNormalLux = 0.0;  // direct sun on a surface facing it
  double skyHorizontalLux = 0.0;  // sky dome on a horizontal plane
  double sunElevationDeg = 0.0;  // where the sun is (never moved by the multipliers)
};
// The two light sources for a sun at `elevationDeg`. The sun brightness multiplies the direct sun illuminance (linearly, 0 switches the sun off)
// and leaves the sky alone; the sky brightness multiplies the sky dome and leaves the sun alone; neither moves the sun. A multiplier that is
// negative or unknown counts as 0.
inline SunSkyLight ComputeSunSkyLight(double elevationDeg, const SunSkySettings& s) {
  const double sunMul = std::isfinite(s.sunBrightness) ? std::max(s.sunBrightness, 0.0) : 0.0;
  const double skyMul = std::isfinite(s.skyBrightness) ? std::max(s.skyBrightness, 0.0) : 0.0;
  SunSkyLight r;
  r.sunNormalLux = sunMul * SunNormalIlluminance(elevationDeg);
  r.skyHorizontalLux = skyMul * SkyDiffuseHorizontalLux(elevationDeg);
  r.sunElevationDeg = elevationDeg;
  return r;
}

// ---- Colour of sunlight ----------------------------------------------------------------------------------------------------
// Rayleigh optical depth of the air at one air mass for a wavelength in micrometres (Hansen and Travis 1974 / Froehlich and Shaw 1980):
// tau = 0.008569 L^-4 (1 + 0.0113 L^-2 + 0.00013 L^-4), close to the inverse fourth power of the wavelength.
inline double RayleighOpticalDepth(double wavelengthMicrons) {
  const double l2 = wavelengthMicrons * wavelengthMicrons, l4 = l2 * l2;
  return 0.008569 / l4 * (1.0 + 0.0113 / l2 + 0.00013 / l4);
}
// The colour of direct sunlight at `elevationDeg` as scene-linear RGB scaled so the largest channel is 1: the light that passes the air mass m
// of the line to the sun keeps exp(-m tau(L)) per channel for the representative wavelengths 0.61 (red), 0.55 (green) and 0.465 (blue)
// micrometres. Near-neutral with the sun high (blue 0.88 of red at the zenith) and orange at the horizon, where the blue is almost gone. A sun at
// or below the horizon (infinite air mass) gives the colour at 0.1 degrees.
inline Rgb3 SunLightColour(double elevationDeg) {
  const double e = (std::isfinite(elevationDeg) && elevationDeg > 0.1) ? elevationDeg : 0.1;
  const double m = AirMassKastenYoung(e);
  const double r = std::exp(-m * RayleighOpticalDepth(0.61)), g = std::exp(-m * RayleighOpticalDepth(0.55)), b = std::exp(-m * RayleighOpticalDepth(0.465));
  const double mx = std::max(r, std::max(g, b));
  return {r / mx, g / mx, b / mx};
}

// ---- Cloud cover -------------------------------------------------------------------------------------------------------------
// The direct sun that gets through a cover of fraction c (0 clear, 1 overcast, limited to 0..1): 1 - c, so full overcast gives exactly 0.
inline double CloudCoverSunFactor(double cover) {
  const double c = std::isfinite(cover) ? std::min(std::max(cover, 0.0), 1.0) : 0.0;
  return 1.0 - c;
}
// Sky luminance at zenith angle zeta (radians) for zenith luminance Lz and cloud cover c: Lz [(1 - c) + c (1 + 2 cos zeta) / 3], a mix from an even
// clear sky to the CIE standard overcast sky (Moon and Spencer; ISO 15469), which it equals at full cover.
inline double CloudSkyLuminance(double zenithLuminance, double zenithAngle, double cover) {
  const double c = std::isfinite(cover) ? std::min(std::max(cover, 0.0), 1.0) : 0.0;
  return zenithLuminance * ((1.0 - c) + c * (1.0 + 2.0 * std::cos(zenithAngle)) / 3.0);
}
// The sky is a square grid of 2^m x 2^m cells (n = 2^m, N = 4^m, m limited to 1..12; cell indices wrap around the grid). Each cell gets a rank in 0 .. N - 1 from
// the seed, every rank used exactly once, and a cell is covered when its rank is below c N. The rank: x = j n + i, s = seed * 0x9E3779B97F4A7C15, then three rounds
// r = 0, 1, 2 of x = (x + (s >> (8 r + 3))) mod N, x = x * ((0x2545F491 xor ((s >> (11 + 7 r)) * 2)) or 1) mod N, x = x xor (x >> (m + 1)); each step is a bijection
// of 0 .. N - 1 (an odd factor, an addition, an xor-shift), so the ranks are a permutation. So the number of covered cells is exactly ceil(c N) whatever the seed, a larger
// cover only adds cells to the covered set, cover 0 covers none and cover 1 all, and another seed arranges the same number of cells differently.
inline uint32_t CloudCellRank(uint32_t seed, int i, int j, int log2Side) {
  const int m = std::min(std::max(log2Side, 1), 12);
  const int bits = 2 * m;
  const uint64_t mask = (uint64_t{1} << bits) - 1;
  const uint64_t n = uint64_t{1} << m;
  uint64_t x = (static_cast<uint64_t>(j) & (n - 1)) * n + (static_cast<uint64_t>(i) & (n - 1));
  const uint64_t s = static_cast<uint64_t>(seed) * 0x9E3779B97F4A7C15ULL;
  for (int round = 0; round < 3; ++round) {
    x = (x + (s >> (8 * round + 3))) & mask;
    const uint64_t mul = (0x2545F491ULL ^ ((s >> (11 + 7 * round)) * 2ULL)) | 1ULL;  // odd, so the product is a bijection modulo 2^bits
    x = (x * mul) & mask;
    x ^= x >> (bits / 2 + 1);
  }
  return static_cast<uint32_t>(x);
}
inline bool CloudCellCovered(uint32_t seed, int i, int j, int log2Side, double cover) {
  const double c = std::isfinite(cover) ? std::min(std::max(cover, 0.0), 1.0) : 0.0;
  const int m = std::min(std::max(log2Side, 1), 12);
  const double total = static_cast<double>(uint64_t{1} << (2 * m));
  return static_cast<double>(CloudCellRank(seed, i, j, log2Side)) < c * total;
}

}  // namespace dino8::kernel::outscape
