#pragma once

// Outscape scene sound, water and texture filtering maths: distance attenuation and equal-power panning of a positional sound,
// the colour and apparent depth of water, and the texture level chosen from the pixel footprint. Header-only and free of the
// document model, like outscape_calc.h. Positions are in metres with +z up; angles in radians.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Positional sound ---------------------------------------------------------------------------------------------------
// Loudness (amplitude gain) of a source at `distance` for a reference distance `ref`: 1 up to and including the reference
// distance, ref / distance beyond it (inverse distance law, 6.02 dB less per doubling). Refused with -1 for a non-positive
// reference distance or a negative or unknown distance.
inline double DistanceGain(double distance, double referenceDistance) {
  if (!(referenceDistance > 0.0) || !(distance >= 0.0)) return -1.0;
  return distance <= referenceDistance ? 1.0 : referenceDistance / distance;
}
struct StereoGain { double left = 0.0, right = 0.0; };
// Equal-power pan law: pan -1 is hard left, 0 centre and +1 hard right (values beyond are limited); theta = (pan + 1) pi / 4,
// left = cos(theta), right = sin(theta), so left^2 + right^2 = 1 for every pan and the centre gives 1/sqrt(2) in each channel.
inline StereoGain EqualPowerPan(double pan) {
  const double p = std::min(std::max(pan, -1.0), 1.0);
  const double theta = (p + 1.0) * kPi / 4.0;
  return {std::cos(theta), std::sin(theta)};
}
// Stereo gains of a source at (sx, sy, sz) for a listener at (lx, ly, lz) facing the horizontal direction (fx, fy) (z is up,
// forward need not be unit): the pan is the component of the unit direction to the source along the listener's right-hand side
// right = (fy, -fx) / |f| (so a source straight to the left pans -1), the loudness is DistanceGain. A source at the listener
// or straight above or below pans to the centre; a zero forward direction pans to the centre as well.
inline StereoGain SourceStereoGains(double lx, double ly, double lz, double fx, double fy, double sx, double sy, double sz,
                                    double referenceDistance) {
  const double dx = sx - lx, dy = sy - ly, dz = sz - lz;
  const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
  const double fl = std::sqrt(fx * fx + fy * fy);
  double pan = 0.0;
  if (dist > 0.0 && fl > 0.0) pan = (dx * fy - dy * fx) / (dist * fl);
  const double g = DistanceGain(dist, referenceDistance);
  const StereoGain p = EqualPowerPan(pan);
  return {g * p.left, g * p.right};
}

// ---- Water ------------------------------------------------------------------------------------------------------------
// Fraction of light that survives `pathLength` metres of water whose absorption colour (the fraction that survives one metre,
// per channel) is `colourAtOneMetre`: Beer-Lambert, c^length per channel. A longer path darkens every channel and the weakly
// transmitted channels fastest, so the water takes its absorption colour with depth. Colour channels are limited to 0..1 and a
// negative path counts as zero.
inline Rgb3 WaterTransmittance(const Rgb3& colourAtOneMetre, double pathLength) {
  const double len = std::max(pathLength, 0.0);
  return {std::pow(SafeClamp01(colourAtOneMetre.r), len), std::pow(SafeClamp01(colourAtOneMetre.g), len),
          std::pow(SafeClamp01(colourAtOneMetre.b), len)};
}
// The colour of the water surface seen at the angle whose cosine to the surface normal is `cosView`: the Fresnel reflectance F of
// the air-to-water interface (exact s and p equations, FresnelUnpolarised) weights the reflected sky and surroundings, 1 - F the
// light from below: F * reflected + (1 - F) * below per channel. F is about 2 % straight down and tends to 1 at grazing angles.
inline Rgb3 WaterSurfaceMix(const Rgb3& reflected, const Rgb3& below, double cosView, double waterIndex) {
  const double f = FresnelUnpolarised(1.0, waterIndex, SafeClamp01(cosView));
  return {f * reflected.r + (1.0 - f) * below.r, f * reflected.g + (1.0 - f) * below.g, f * reflected.b + (1.0 - f) * below.b};
}
// Depth at which the bed of water of real depth `depth` appears when looked at straight down from the medium of index
// `viewerIndex` (1 for air): depth * viewerIndex / waterIndex (the paraxial limit of Snell's law). Refused with -1 for a negative
// depth or an index that is not positive.
inline double ApparentDepth(double depth, double waterIndex, double viewerIndex = 1.0) {
  if (!(depth >= 0.0) || !(waterIndex > 0.0) || !(viewerIndex > 0.0)) return -1.0;
  return depth * viewerIndex / waterIndex;
}

// ---- Texture filtering -------------------------------------------------------------------------------------------------
// Number of levels of the mip chain of a texture of `width` x `height` texels (down to 1 x 1): floor(log2(max)) + 1.
inline int MipLevelCount(int width, int height) {
  int n = std::max(std::max(width, height), 1);
  int levels = 1;
  while (n > 1) {
    n /= 2;
    ++levels;
  }
  return levels;
}
// Texture level for a pixel whose footprint in the texture is given by the derivatives of the (normalised) texture coordinates
// with respect to screen x and y (OpenGL 4.6 section 8.14.1): rho = max(|(du/dx, dv/dx)|, |(du/dy, dv/dy)|) in texels per pixel
// (u scaled by the width, v by the height), level = log2(rho), limited to 0 (magnification uses the base level) and to the last
// level of the chain. A zero footprint gives level 0.
inline double MipLevel(double dudx, double dvdx, double dudy, double dvdy, int width, int height) {
  const double w = width, h = height;
  const double rx = std::sqrt(dudx * w * dudx * w + dvdx * h * dvdx * h);
  const double ry = std::sqrt(dudy * w * dudy * w + dvdy * h * dvdy * h);
  const double rho = std::max(rx, ry);
  if (!(rho > 0.0)) return 0.0;
  return std::min(std::max(std::log2(rho), 0.0), static_cast<double>(MipLevelCount(width, height) - 1));
}

}  // namespace dino8::kernel::outscape
