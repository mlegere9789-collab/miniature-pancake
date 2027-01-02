#pragma once

// Outscape filmic tone curve and render-pass encodings. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// Parameters of the filmic curve (Uchimura 2017, "HDR theory and practice"). Defaults: white 1, contrast 1, linear section from
// 0.22 for a length of 0.4 (of the way to white), toe tightness 1.33, pedestal 0.
struct FilmicCurve {
  double white = 1.0;         // P: the value highlights roll off toward
  double contrast = 1.0;      // a: slope of the middle section
  double linearStart = 0.22;  // m: scene value where the straight middle section starts (0 < m < P)
  double linearLength = 0.4;  // l: length of the middle section as a fraction of the way from m to P (0 <= l < 1)
  double toe = 1.33;          // c: toe tightness; below 1 the shadows are lifted, 1 leaves them straight, above 1 they are crushed
  double pedestal = 0.0;      // b: output at zero input (lifted black)
};
// Tone mapping of a scene-linear value x >= 0 (negative counts as 0) with three pieces blended by the weights below:
//   toe      T(x) = m (x / m)^c + b                     weight w0 = 1 - smoothstep(0, m, x)
//   middle   L(x) = m + a (x - m)                       weight w1 = 1 - w0 - w2
//   shoulder S(x) = P - (P - S1) exp(-C2 (x - S0) / P)  weight w2 = 1 for x >= S0
// with l0 = (P - m) l / a, S0 = m + l0, S1 = m + a l0, C2 = a P / (P - S1). Between m and S0 the curve is exactly the straight
// line L (slope a); S continues L at S0 with the same value and slope and tends to P for large x, so highlights roll off toward
// the white point; below m the toe bends toward b at x = 0. Parameters outside the stated ranges return NaN.
inline double FilmicToneMap(double x, const FilmicCurve& p) {
  if (!(p.white > 0.0) || !(p.contrast > 0.0) || !(p.linearStart > 0.0) || !(p.linearStart < p.white) || !(p.linearLength >= 0.0) ||
      !(p.linearLength < 1.0) || !(p.toe > 0.0))
    return std::numeric_limits<double>::quiet_NaN();
  const double v = std::max(x, 0.0);
  const double P = p.white, a = p.contrast, m = p.linearStart;
  const double l0 = (P - m) * p.linearLength / a;
  const double s0 = m + l0, s1 = m + a * l0;
  const double c2 = a * P / (P - s1);
  const double u = std::min(v / m, 1.0);
  const double w0 = 1.0 - u * u * (3.0 - 2.0 * u);
  const double w2 = v >= s0 ? 1.0 : 0.0;
  const double w1 = 1.0 - w0 - w2;
  const double toeV = m * std::pow(v / m, p.toe) + p.pedestal;
  const double midV = m + a * (v - m);
  const double shoulderV = P - (P - s1) * std::exp(-c2 * (v - s0) / P);
  return toeV * w0 + midV * w1 + shoulderV * w2;
}

// ---- Greyscale and display devices ---------------------------------------------------------------------------------------
// The greyscale option applied to a display-referred (sRGB-encoded, 0..1) colour: decode each channel to linear light, take the
// Rec.709 luminance Y = 0.2126 R + 0.7152 G + 0.0722 B (the Y row of the Rec.709 / D65 RGB to XYZ matrix), encode Y again and use it for
// all three channels. A grey keeps its value, white stays white and black stays black, and the luminance of the result equals that
// of the input.
inline Rgb3 GreyscaleDisplay(const Rgb3& encoded) {
  const rendermath::Rgb lin = rendermath::SrgbToLinear(rendermath::Rgb{encoded.r, encoded.g, encoded.b});
  const double g = rendermath::LinearToSrgb(rendermath::RgbToBw(lin));
  return {g, g, g};
}

// Display devices (output colour spaces) for scene-linear Rec.709 values after tone mapping.
enum class DisplayDevice { Srgb, Rec709, Gamma22, Gamma24, Linear, DisplayP3 };
// The transfer function of the device for one linear channel limited to 0..1: sRGB and Display P3 use IEC 61966-2-1 (12.92 L below
// 0.0031308, else 1.055 L^(1/2.4) - 0.055); Rec709 the ITU-R BT.709 camera function (4.5 L below 0.018, else 1.099 L^0.45 - 0.099);
// Gamma22 and Gamma24 the pure powers L^(1/2.2) and L^(1/2.4); Linear leaves the value as it is.
inline double DisplayEncodeChannel(DisplayDevice d, double linear) {
  const double v = std::min(std::max(linear, 0.0), 1.0);
  switch (d) {
    case DisplayDevice::Srgb:
    case DisplayDevice::DisplayP3: return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
    case DisplayDevice::Rec709: return v < 0.018 ? 4.5 * v : 1.099 * std::pow(v, 0.45) - 0.099;
    case DisplayDevice::Gamma22: return std::pow(v, 1.0 / 2.2);
    case DisplayDevice::Gamma24: return std::pow(v, 1.0 / 2.4);
    case DisplayDevice::Linear: return v;
  }
  return v;
}
// The colour sent to a display of the chosen device for a scene-linear Rec.709 colour: for Display P3 the colour is first converted to
// the linear P3 primaries (D65 white), then every channel is limited to 0..1 and encoded with the device's transfer function.
inline Rgb3 DisplayEncode(DisplayDevice d, const Rgb3& linearRec709) {
  Rgb3 c = linearRec709;
  if (d == DisplayDevice::DisplayP3) {
    c = {0.8224621 * linearRec709.r + 0.1775380 * linearRec709.g, 0.0331941 * linearRec709.r + 0.9668058 * linearRec709.g,
         0.0170827 * linearRec709.r + 0.0723974 * linearRec709.g + 0.9105199 * linearRec709.b};
  }
  return {DisplayEncodeChannel(d, c.r), DisplayEncodeChannel(d, c.g), DisplayEncodeChannel(d, c.b)};
}

// ---- Normal image -----------------------------------------------------------------------------------------------------
enum class NormalSpace { World, Camera };
// A world-space normal expressed in the camera frame: x along the camera's right, y along its up and z toward the viewer (minus
// the viewing direction), so a surface that faces the camera has the camera-space normal (0, 0, 1).
inline Pt3 NormalToCameraSpace(const CameraPose& cam, const Pt3& worldNormal) {
  return {Dot(worldNormal, cam.right), Dot(worldNormal, cam.up), -Dot(worldNormal, cam.forward)};
}
// 8-bit code of one normal component: (n + 1) / 2 of the range, rounded to nearest (-1 gives 0, 0 gives 128, +1 gives 255).
inline int NormalComponentCode(double n) {
  const double c = std::min(std::max(n, -1.0), 1.0);
  return static_cast<int>(std::floor((c + 1.0) * 0.5 * 255.0 + 0.5));
}
struct NormalCode { int r = 128, g = 128, b = 255; };
// The normal-image pixel for a surface with world-space normal `worldNormal` seen by `cam`: the unit normal (in world space or in
// the camera frame) with each component coded by NormalComponentCode into red, green and blue. A zero or unknown normal (no
// surface, such as the sky) codes as the flat colour (128, 128, 255) of a surface facing the viewer.
inline NormalCode NormalImagePixel(const CameraPose& cam, const Pt3& worldNormal, NormalSpace space) {
  const double len = Norm(worldNormal);
  if (!(len > 0.0) || !std::isfinite(len)) return {128, 128, 255};
  const Pt3 n = worldNormal * (1.0 / len);
  const Pt3 q = space == NormalSpace::World ? n : NormalToCameraSpace(cam, n);
  return {NormalComponentCode(q.x), NormalComponentCode(q.y), NormalComponentCode(q.z)};
}

}  // namespace dino8::kernel::outscape
