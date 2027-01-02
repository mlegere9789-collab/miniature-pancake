#pragma once

// Outscape water surface in motion: the travelling wave height field with settable height and scale, the ripple strength control on the
// surface normal, and the colour of a bed seen through shallow water. Header-only and free of the document model, like outscape_calc.h.
// Lengths in metres, times in seconds.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_view.h"
#include "dino8/kernel/outscape_world.h"

namespace dino8::kernel::outscape {

constexpr double kWaveGravity = 9.80665;  // standard gravity, m/s^2
constexpr double kWaveTwoPi = 6.28318530717958647692;

struct WaveSettings {
  double heightMetres = 0.2;       // crest to trough
  double wavelengthMetres = 2.0;   // the scale of the waves
  double directionDeg = 0.0;       // the way the waves travel: 0 along +x, 90 along +y
};

// A wave setting that makes waves: a finite height above 0 and a finite wavelength above 0. Anything else is the flat sea.
inline bool WaveIsValid(const WaveSettings& w) {
  return std::isfinite(w.heightMetres) && w.heightMetres > 0.0 && std::isfinite(w.wavelengthMetres) && w.wavelengthMetres > 0.0;
}
// Angular frequency of a deep-water gravity wave (the dispersion relation w^2 = g k, k = 2 pi / wavelength). A wavelength that is not
// positive and finite has no wave: 0.
inline double WaveAngularFrequency(double wavelengthMetres) {
  if (!std::isfinite(wavelengthMetres) || !(wavelengthMetres > 0.0)) return 0.0;
  return std::sqrt(kWaveGravity * kWaveTwoPi / wavelengthMetres);
}
// Height of the water above its rest level at the point (x, y) and time t: A sin(k (x cos d + y sin d) - w t) with the amplitude A = height / 2.
// A pure function of position and time (nothing carried from one call to the next), so any frame of a clip can be rendered alone or in any order and
// equals the same frame of a full run. A height of 0 or less, or a wavelength that is not positive, gives the flat surface 0.
inline double WaveHeightAt(const WaveSettings& w, double x, double y, double timeSeconds) {
  if (!WaveIsValid(w)) return 0.0;
  const double d = w.directionDeg * (kWaveTwoPi / 360.0);
  const double k = kWaveTwoPi / w.wavelengthMetres;
  return 0.5 * w.heightMetres * std::sin(k * (x * std::cos(d) + y * std::sin(d)) - WaveAngularFrequency(w.wavelengthMetres) * timeSeconds);
}
// Time of frame number `frame` of a clip at `fps` frames per second: frame / fps (0 for a rate that is not positive).
inline double ClipFrameTimeSeconds(int frame, double fps) { return fps > 0.0 && std::isfinite(fps) ? frame / fps : 0.0; }

// Upward unit normal of the waved surface scaled by the ripple strength q (limited to 0..4): the slope of the height field along its travel
// direction is multiplied by q, n = (-q h' cos d, -q h' sin d, 1) / sqrt(1 + (q h')^2) with h' = A k cos(k s - w t). So q scales how far the normal tilts
// (the tangent of the tilt angle is q times the wave slope), q = 0 gives exactly the flat surface (0, 0, 1) whatever the waves are, and q = 1 is the
// true normal of the height field.
inline Dir3 WaterNormalWithRipple(const WaveSettings& w, double x, double y, double timeSeconds, double rippleStrength) {
  const double q = std::isfinite(rippleStrength) ? std::min(std::max(rippleStrength, 0.0), 4.0) : 0.0;
  if (q == 0.0 || !WaveIsValid(w)) return {0.0, 0.0, 1.0};
  const double d = w.directionDeg * (kWaveTwoPi / 360.0);
  const double k = kWaveTwoPi / w.wavelengthMetres;
  const double phase = k * (x * std::cos(d) + y * std::sin(d)) - WaveAngularFrequency(w.wavelengthMetres) * timeSeconds;
  const double slope = q * 0.5 * w.heightMetres * k * std::cos(phase);
  const double inv = 1.0 / std::sqrt(1.0 + slope * slope);
  return {-slope * std::cos(d) * inv, -slope * std::sin(d) * inv, inv};
}

// The colour of the bed of water of depth `depth` seen from above: the bed colour times the light that survives the way down and back up, twice the depth,
// per channel the absorption colour (the fraction that survives one metre) to the power 2 depth. A bed under no water is its own colour, a deeper bed is
// darker in every channel and takes the tint of the water (the channels that absorb most fall fastest). A negative depth counts as 0.
inline Rgb3 WaterBedColour(const Rgb3& bed, const Rgb3& absorptionAtOneMetre, double depth) {
  const Rgb3 t = WaterTransmittance(absorptionAtOneMetre, 2.0 * std::max(depth, 0.0));
  return {bed.r * t.r, bed.g * t.g, bed.b * t.b};
}

}  // namespace dino8::kernel::outscape
