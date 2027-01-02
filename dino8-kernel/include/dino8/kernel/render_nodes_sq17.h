#pragma once

// Shader node maths, part three (extends render_math.h): the Clamp, Combine / Separate XYZ, Combine / Separate Color, Vector Rotate, Displacement, Normal,
// Mix Shader, Add Shader, Diffuse BSDF, Emission and Transparent BSDF nodes. Pure functions on scene-linear colours and vectors; every function states
// the formula it implements.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/render_math.h"

namespace dino8::kernel::rendermath {

constexpr double kNodePi = 3.14159265358979323846;

// ---- Clamp -------------------------------------------------------------------------------------------------------------
// MinMax: min(max(v, lo), hi) (with lo above hi the result is hi). Range: the same with the two limits put in order first.
enum class ClampMode { MinMax, Range };
inline double ClampNode(ClampMode mode, double v, double lo, double hi) {
  if (mode == ClampMode::Range && lo > hi) std::swap(lo, hi);
  return std::min(std::max(v, lo), hi);
}

// ---- Combine / Separate XYZ ----------------------------------------------------------------------------------------------
inline Vec3 CombineXyz(double x, double y, double z) { return {x, y, z}; }
inline void SeparateXyz(const Vec3& v, double* x, double* y, double* z) {
  *x = v.x;
  *y = v.y;
  *z = v.z;
}

// ---- Combine / Separate Color --------------------------------------------------------------------------------------------
// Three colour models: RGB (the identity), HSV (hue as a fraction of a turn, saturation, value = the largest channel) and HSL (hue, saturation,
// lightness = (largest + smallest channel) / 2, saturation = chroma / (1 - |2 L - 1|), 0 for a grey).
enum class ColorModel { Rgb, Hsv, Hsl };
inline Rgb RgbToHsl(const Rgb& c) {
  const double mx = std::max({c.r, c.g, c.b}), mn = std::min({c.r, c.g, c.b}), d = mx - mn;
  const double l = (mx + mn) / 2.0;
  double h = 0.0, s = 0.0;
  if (d != 0.0) {
    s = d / (1.0 - std::fabs(2.0 * l - 1.0));
    if (mx == c.r) h = (c.g - c.b) / d;
    else if (mx == c.g) h = 2.0 + (c.b - c.r) / d;
    else h = 4.0 + (c.r - c.g) / d;
    h /= 6.0;
    if (h < 0.0) h += 1.0;
  }
  return {h, s, l};
}
inline Rgb HslToRgb(const Rgb& hsl) {
  const double h = hsl.r - std::floor(hsl.r), s = hsl.g, l = hsl.b;
  const double chroma = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
  const double h6 = h * 6.0;
  const double x = chroma * (1.0 - std::fabs(std::fmod(h6, 2.0) - 1.0));
  double r = 0.0, g = 0.0, b = 0.0;
  switch (static_cast<int>(std::floor(h6)) % 6) {
    case 0: r = chroma; g = x; break;
    case 1: r = x; g = chroma; break;
    case 2: g = chroma; b = x; break;
    case 3: g = x; b = chroma; break;
    case 4: r = x; b = chroma; break;
    default: r = chroma; b = x; break;
  }
  const double m = l - chroma / 2.0;
  return {r + m, g + m, b + m};
}
// The three components of a colour in the chosen model.
inline Rgb SeparateColor(ColorModel model, const Rgb& c) {
  if (model == ColorModel::Hsv) return RgbToHsv(c);
  if (model == ColorModel::Hsl) return RgbToHsl(c);
  return c;
}
// The colour made of three components of the chosen model (hue wraps around: 1.25 is 0.25, -0.25 is 0.75).
inline Rgb CombineColor(ColorModel model, double a, double b, double c) {
  if (model == ColorModel::Hsv) return HsvToRgb({a, b, c});
  if (model == ColorModel::Hsl) return HslToRgb({a, b, c});
  return {a, b, c};
}

// ---- Vector Rotate -------------------------------------------------------------------------------------------------------
// Rotates a vector about `center`: center + R (v - center). AxisAngle turns by `angle` radians (right-handed) about the given axis (normalised first;
// a zero axis leaves the vector alone); AxisX, AxisY and AxisZ turn about that coordinate axis; EulerXyz applies the three angles of `euler` (X first,
// then Y, then Z). `invert` turns the opposite way (AxisAngle and the three axes: the negated angle; EulerXyz: the inverse rotation).
enum class RotateType { AxisAngle, AxisX, AxisY, AxisZ, EulerXyz };
inline Vec3 VectorRotate(RotateType type, const Vec3& v, const Vec3& center, const Vec3& axis, double angle, const Vec3& euler, bool invert) {
  const Vec3 p = v - center;
  Vec3 r = p;
  if (type == RotateType::EulerXyz) {
    r = invert ? RotateEulerXyzInverse(p, euler) : RotateEulerXyz(p, euler);
  } else {
    Vec3 a = axis;
    if (type == RotateType::AxisX) a = {1.0, 0.0, 0.0};
    else if (type == RotateType::AxisY) a = {0.0, 1.0, 0.0};
    else if (type == RotateType::AxisZ) a = {0.0, 0.0, 1.0};
    a = Normalize(a);
    if (Length(a) == 0.0) return v;
    const double t = invert ? -angle : angle;
    // Rodrigues: p cos t + (a x p) sin t + a (a . p) (1 - cos t)
    r = p * std::cos(t) + Cross(a, p) * std::sin(t) + a * (Dot(a, p) * (1.0 - std::cos(t)));
  }
  return r + center;
}

// ---- Displacement --------------------------------------------------------------------------------------------------------
// The displacement vector of a height: (height - midlevel) * scale along the unit surface normal (a zero normal gives the zero vector).
inline Vec3 DisplacementNode(double height, double midlevel, double scale, const Vec3& normal) { return Normalize(normal) * ((height - midlevel) * scale); }

// ---- Normal node -----------------------------------------------------------------------------------------------------------
// Outputs its stored direction normalised (the zero vector stays zero) and the dot product of that direction with the input normal.
struct NormalNodeResult {
  Vec3 normal;
  double dot = 0.0;
};
inline NormalNodeResult NormalNode(const Vec3& stored, const Vec3& inputNormal) {
  NormalNodeResult r;
  r.normal = Normalize(stored);
  r.dot = Dot(r.normal, inputNormal);
  return r;
}

// ---- Shader combination ----------------------------------------------------------------------------------------------------
// Mix Shader: (1 - f) a + f b per channel with the factor f clamped to 0..1. Add Shader: the sum.
inline Rgb MixShader(double fac, const Rgb& a, const Rgb& b) {
  const double f = std::min(std::max(fac, 0.0), 1.0);
  return {a.r * (1.0 - f) + b.r * f, a.g * (1.0 - f) + b.g * f, a.b * (1.0 - f) + b.b * f};
}
inline Rgb AddShader(const Rgb& a, const Rgb& b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }

// ---- Light-surface shaders ------------------------------------------------------------------------------------------------
// Diffuse BSDF (roughness 0, Lambert): the radiance leaving a surface of colour C that receives the irradiance E (the light's strength times the cosine
// of the incidence) is C E / pi; a negative colour channel counts as 0 and a negative irradiance as none.
inline Rgb DiffuseBsdfRadiance(const Rgb& colour, double irradiance) {
  const double e = std::max(irradiance, 0.0) / kNodePi;
  return {std::max(colour.r, 0.0) * e, std::max(colour.g, 0.0) * e, std::max(colour.b, 0.0) * e};
}
// Emission: colour times strength as the emitted radiance; a negative strength counts as 0.
inline Rgb EmissionNode(const Rgb& colour, double strength) {
  const double s = std::max(strength, 0.0);
  return {colour.r * s, colour.g * s, colour.b * s};
}
// Transparent BSDF: what is behind the surface, filtered by the colour (channel by channel, a negative channel counts as 0).
inline Rgb TransparentBsdf(const Rgb& colour, const Rgb& behind) {
  return {std::max(colour.r, 0.0) * behind.r, std::max(colour.g, 0.0) * behind.g, std::max(colour.b, 0.0) * behind.b};
}

}  // namespace dino8::kernel::rendermath
