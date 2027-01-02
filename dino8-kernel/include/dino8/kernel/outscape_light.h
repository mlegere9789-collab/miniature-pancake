#pragma once

// Outscape light colour and lamp brightness: the blackbody colour of a light given in kelvin, the light colour as RGB times
// temperature, the luminance and intensity of a Lambertian emitter, and the display value of a lit diffuse patch at a manual
// exposure. Header-only and free of the document model, like outscape_calc.h. Colours are scene-linear Rec.709 RGB.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Emitters -----------------------------------------------------------------------------------------------------------
// Inverse of LambertianEmitterLumens: the luminance (cd/m2) of a flat Lambertian emitter of area A (m2) that radiates `lumens`
// is Phi / (pi A). Refused with -1 for negative lumens or a non-positive area.
inline double LambertianLuminanceFromLumens(double lumens, double areaSquareMetres) {
  return (lumens < 0.0 || !(areaSquareMetres > 0.0)) ? -1.0 : lumens / (kPi * areaSquareMetres);
}
// Luminous intensity (cd) of the same emitter in a direction at angle theta to its normal: I = L A cos(theta) (Lambert's cosine
// law); nothing is emitted behind the surface.
inline double LambertianEmitterIntensity(double luminance, double areaSquareMetres, double cosAngleToNormal) {
  return luminance * areaSquareMetres * std::max(cosAngleToNormal, 0.0);
}

// ---- Lamp brightness at a manual exposure ------------------------------------------------------------------------------
// Display-referred linear value (1 = display white) of a Lambertian patch of albedo rho lit by an isotropic lamp of `lumens` at
// `distance` (m) and incidence cosine cosIncidence, seen by a camera at manual exposure `ev100`: I = Phi / 4 pi, E = I cos / d^2,
// L = rho E / pi, value = L / (1.2 2^EV100). The value is not clipped (clipping to display white happens after tone mapping), so
// it is exactly proportional to the lumens at a fixed exposure.
inline double LampPatchValue(double lumens, double distance, double cosIncidence, double albedo, double ev100) {
  const double e = IlluminanceFromPoint(CandelaFromIsotropicLumens(lumens), distance, cosIncidence);
  return albedo * e / kPi * ExposureScale(ev100);
}

// ---- Blackbody colour ------------------------------------------------------------------------------------------------
constexpr double kBlackbodyMinKelvin = 1667.0;   // the range of the cubic-spline fit below
constexpr double kBlackbodyMaxKelvin = 25000.0;
struct Chromaticity { double x = 0.0, y = 0.0; };

// CIE 1931 chromaticity of a Planckian radiator at `kelvin`, by the cubic-spline fit of Kim, Kim, Lee, Park, Lee (2002):
// x_c(T) is a rational cubic in 1/T on 1667..4000 K and on 4000..25000 K; y_c is a cubic in x_c on 1667..2222 K, 2222..4000 K
// and 4000..25000 K. Temperatures outside the fitted range use the nearest end of it.
inline Chromaticity PlanckianLocusXy(double kelvin) {
  const double t = std::min(std::max(kelvin, kBlackbodyMinKelvin), kBlackbodyMaxKelvin);
  const double t2 = t * t, t3 = t2 * t;
  double x;
  if (t <= 4000.0) x = -0.2661239e9 / t3 - 0.2343589e6 / t2 + 0.8776956e3 / t + 0.179910;
  else x = -3.0258469e9 / t3 + 2.1070379e6 / t2 + 0.2226347e3 / t + 0.240390;
  double y;
  if (t <= 2222.0) y = -1.1063814 * x * x * x - 1.34811020 * x * x + 2.18555832 * x - 0.20219683;
  else if (t <= 4000.0) y = -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867;
  else y = 3.0817580 * x * x * x - 5.87338670 * x * x + 3.75112997 * x - 0.37001483;
  return {x, y};
}

// The colour of a blackbody at `kelvin` as scene-linear Rec.709 RGB (IEC 61966-2-1 primaries and D65 white): the chromaticity
// above at luminance Y = 1, converted with the standard XYZ-to-sRGB matrix, negative (out of gamut) channels set to 0 and the
// result scaled so its largest channel is 1 (a hue, not a brightness). A temperature that is not a positive finite number gives
// white (1, 1, 1).
inline Rgb3 BlackbodyRgb(double kelvin) {
  if (!std::isfinite(kelvin) || kelvin <= 0.0) return {1.0, 1.0, 1.0};
  const Chromaticity c = PlanckianLocusXy(kelvin);
  const double X = c.x / c.y, Z = (1.0 - c.x - c.y) / c.y;  // Y = 1
  double r = 3.2404542 * X - 1.5371385 - 0.4985314 * Z;
  double g = -0.9692660 * X + 1.8760108 + 0.0415560 * Z;
  double b = 0.0556434 * X - 0.2040259 + 1.0572252 * Z;
  r = std::max(r, 0.0);
  g = std::max(g, 0.0);
  b = std::max(b, 0.0);
  const double m = std::max(r, std::max(g, b));
  return {r / m, g / m, b / m};
}

// A light's colour: an RGB colour and a colour temperature in kelvin that tints it when switched on.
struct LightColour {
  Rgb3 rgb{1.0, 1.0, 1.0};
  double kelvin = 6500.0;
  bool useTemperature = false;
};
// The colour the light emits: the RGB colour times the blackbody colour of its temperature, channel by channel; with the
// temperature switched off it is the RGB colour alone.
inline Rgb3 EffectiveLightColour(const LightColour& l) {
  if (!l.useTemperature) return l.rgb;
  const Rgb3 t = BlackbodyRgb(l.kelvin);
  return {l.rgb.r * t.r, l.rgb.g * t.g, l.rgb.b * t.b};
}

}  // namespace dino8::kernel::outscape
