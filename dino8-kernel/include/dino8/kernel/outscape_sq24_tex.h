#pragma once

// Outscape part six (wave 24): procedural textures (checker, blend of two textures by a factor, product of two textures), a gradient colour range read with a slider
// value, and the hue of a colour in degrees. Header-only and free of the document model, like outscape_calc.h. Colours are Rgb3 (scene-linear or display values: the
// functions do not care), texture coordinates (u, v) tile with the period 1.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Checker ----------------------------------------------------------------------------------------------------------------
// The checker pattern of two colours: the unit square is cut into `repeatU` by `repeatV` equal cells and the pattern continues as one checkerboard over the whole plane (also
// for negative coordinates; with an even cell count in a direction it repeats with the period 1 there, with an odd count it swaps its colours from one unit to the next), a cell [i / repeatU, (i + 1) / repeatU) x [j / repeatV, (j + 1) / repeatV) has colour `a` when i + j is even and colour `b` when it is
// odd, so neighbours across an edge always differ and diagonal neighbours match. A cell count below 1 counts as 1.
inline Rgb3 CheckerColour(double u, double v, int repeatU, int repeatV, const Rgb3& a, const Rgb3& b) {
  const long long i = static_cast<long long>(std::floor(u * std::max(repeatU, 1))), j = static_cast<long long>(std::floor(v * std::max(repeatV, 1)));
  return (((i ^ j) & 1LL) == 0) ? a : b;
}

// ---- Blend and multiply -----------------------------------------------------------------------------------------------------
// The two textures mixed by a factor: (1 - f) a + f b per channel, with the factor limited to 0..1 (a factor that is not a number counts as 0, the first texture; infinity counts as the limit).
inline Rgb3 BlendColours(const Rgb3& a, const Rgb3& b, double factor) {
  const double f = std::isnan(factor) ? 0.0 : std::min(std::max(factor, 0.0), 1.0);
  return {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f};
}
// The product of two textures, channel by channel.
inline Rgb3 MultiplyColours(const Rgb3& a, const Rgb3& b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }

// ---- Colour range -----------------------------------------------------------------------------------------------------------
struct RangeStop { double position = 0.0; Rgb3 colour; };
// A gradient colour range read with a slider value t: the colours of the stops (positions 0..1, in increasing order) are interpolated linearly per channel between the two
// stops around t; below the first stop the first colour is returned and above the last stop the last one; a range without stops gives black, and t that is not a number
// reads the first stop (infinity reads the end it points to). Two stops at the same position make a hard edge: the slider at that position gives the first of the two colours, just above it the second.
inline Rgb3 ColourRangeAt(const std::vector<RangeStop>& stops, double t) {
  if (stops.empty()) return {0.0, 0.0, 0.0};
  if (std::isnan(t) || t <= stops.front().position) return stops.front().colour;
  if (t >= stops.back().position) return stops.back().colour;
  size_t k = 0;
  while (stops[k + 1].position < t) ++k;  // the segment k .. k + 1 with stops[k].position < t <= stops[k + 1].position (so its span is positive)
  const RangeStop& lo = stops[k];
  const RangeStop& hi = stops[k + 1];
  const double f = (t - lo.position) / (hi.position - lo.position);
  return {lo.colour.r + (hi.colour.r - lo.colour.r) * f, lo.colour.g + (hi.colour.g - lo.colour.g) * f, lo.colour.b + (hi.colour.b - lo.colour.b) * f};
}

// ---- Hue --------------------------------------------------------------------------------------------------------------------
// The hue of a colour in degrees, 0 up to (not including) 360, by the hexcone definition of the HSV model (A. R. Smith, 1978): red 0, yellow 60, green 120, cyan 180,
// blue 240, magenta 300; a grey (all channels equal) has the hue 0.
inline double ColourHueDegrees(const Rgb3& c) {
  const double hi = std::max(c.r, std::max(c.g, c.b)), lo = std::min(c.r, std::min(c.g, c.b));
  const double d = hi - lo;
  if (!(d > 0.0)) return 0.0;
  double h;
  if (hi == c.r) h = (c.g - c.b) / d;
  else if (hi == c.g) h = (c.b - c.r) / d + 2.0;
  else h = (c.r - c.g) / d + 4.0;
  h *= 60.0;
  if (h < 0.0) h += 360.0;
  return h;
}

}  // namespace dino8::kernel::outscape
