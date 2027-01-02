#pragma once

// Outscape water material: the refractive index, the default absorption colour and the ripple normal of the surface.
// Header-only; the reflectance, absorption and apparent depth of water are in outscape_world.h.

#include <cmath>

#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_view.h"

namespace dino8::kernel::outscape {

// Refractive index of fresh water for visible light (about 1.333); the material uses 1.33.
constexpr double kWaterRefractiveIndex = 1.33;

struct WaterMaterial {
  double refractiveIndex = kWaterRefractiveIndex;
  Rgb3 absorptionPerMetre{0.45, 0.80, 0.90};  // fraction of each channel that survives one metre (red goes first)
  double rippleAmplitude = 0.02;              // metres
  double rippleWavelength = 0.5;              // metres
};

// The rippled surface is the height field h(x) = A sin(2 pi x / lambda) (ripples running along y). Its upward unit normal is
// (-h'(x), 0, 1) / sqrt(1 + h'^2) with h'(x) = A k cos(k x), k = 2 pi / lambda. Amplitude 0 gives the flat surface (0, 0, 1);
// a non-positive wavelength is refused with the flat normal.
inline Dir3 RippleNormal(double amplitude, double wavelength, double x) {
  if (!(wavelength > 0.0)) return {0.0, 0.0, 1.0};
  constexpr double kTwoPi = 6.28318530717958647692;
  const double k = kTwoPi / wavelength;
  const double slope = amplitude * k * std::cos(k * x);
  const double inv = 1.0 / std::sqrt(1.0 + slope * slope);
  return {-slope * inv, 0.0, inv};
}

}  // namespace dino8::kernel::outscape
