#pragma once

// Outscape scatter: a seeded, repeatable placement of blades of grass, plants and other assets over a rectangle, with the count
// following density times area. The random numbers are SplitMix64 (Steele, Lea and Flood 2014; Vigna's reference constants), which
// is defined bit for bit, so the same seed gives the same places on every machine and in every run. Header-only and free of the
// document model, like outscape_calc.h. Lengths in metres.

#include <cmath>
#include <cstdint>
#include <vector>

namespace dino8::kernel::outscape {

struct Pt2 { double x = 0.0, y = 0.0; };

// The next 64-bit output of SplitMix64: state += 0x9E3779B97F4A7C15, then the two xor-shift-multiply rounds of the finaliser.
inline uint64_t SplitMix64Next(uint64_t* state) {
  *state += 0x9E3779B97F4A7C15ull;
  uint64_t z = *state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}
// A number in [0, 1) from the top 53 bits of a 64-bit output.
inline double UnitFromBits(uint64_t bits) { return static_cast<double>(bits >> 11) * (1.0 / 9007199254740992.0); }

// How many items a density in items per square metre gives over an area in square metres: the product rounded to the nearest
// whole number (halves up). -1 for a negative, non-finite or overflowing density or area.
inline long ScatterCount(double densityPerSquareMetre, double areaSquareMetres) {
  if (!std::isfinite(densityPerSquareMetre) || !std::isfinite(areaSquareMetres) || densityPerSquareMetre < 0.0 || areaSquareMetres < 0.0) return -1;
  const double n = densityPerSquareMetre * areaSquareMetres;
  if (!(n < 1.0e9)) return -1;
  return static_cast<long>(std::floor(n + 0.5));
}

// The positions of the items scattered uniformly over the rectangle [x0, x1] x [y0, y1] (a rectangle given with its corners the
// other way round is read as its normalised form): ScatterCount(density, area) points, point i taking x from the (2i)-th and y
// from the (2i+1)-th SplitMix64 output of the seed. Raising the density therefore keeps every point already placed. Empty for a
// refused count.
inline std::vector<Pt2> ScatterInRect(double x0, double y0, double x1, double y1, double densityPerSquareMetre, uint64_t seed) {
  const double lx = x0 < x1 ? x0 : x1, hx = x0 < x1 ? x1 : x0, ly = y0 < y1 ? y0 : y1, hy = y0 < y1 ? y1 : y0;
  const long n = ScatterCount(densityPerSquareMetre, (hx - lx) * (hy - ly));
  std::vector<Pt2> out;
  if (n <= 0) return out;
  out.reserve(static_cast<size_t>(n));
  uint64_t s = seed;
  for (long i = 0; i < n; ++i) {
    const double u = UnitFromBits(SplitMix64Next(&s));
    const double v = UnitFromBits(SplitMix64Next(&s));
    out.push_back({lx + u * (hx - lx), ly + v * (hy - ly)});
  }
  return out;
}

}  // namespace dino8::kernel::outscape
