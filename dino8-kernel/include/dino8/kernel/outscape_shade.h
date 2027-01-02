#pragma once

// Outscape shading and lighting maths: light sources (disc, sphere, spot cone, strength units, soft-shadow width), glass
// (tint with thickness, lateral displacement, energy balance of a slab and of two panes), fog compositing and the physically
// based material parameters (reflectance at normal incidence, microfacet width, tangent-space normal maps, the GGX highlight).
// Header-only and free of the document model, like outscape_calc.h. Colours are scene-linear RGB; angles are radians; lengths
// share one unit within a function.

#include <algorithm>
#include <cmath>
#include <limits>

namespace dino8::kernel::outscape {

struct Rgb3 { double r = 0.0, g = 0.0, b = 0.0; };
inline double SafeClamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

// ---- Light sources ----------------------------------------------------------------------------------------------------
constexpr double kShadePi = 3.14159265358979323846;

// Illuminance on a receiver facing a uniform disc of luminance L and radius r, on the disc's axis at distance d (lux when L is
// cd/m2 and r, d share a unit): E = pi L r^2 / (r^2 + d^2) (the disc subtends sin^2(alpha) = r^2/(r^2+d^2) of the projected
// hemisphere). Refused with -1 for a negative luminance, a non-positive radius or a negative distance.
inline double DiscLightIlluminance(double luminance, double radius, double distance) {
  if (luminance < 0.0 || !(radius > 0.0) || distance < 0.0) return -1.0;
  return kShadePi * luminance * radius * radius / (radius * radius + distance * distance);
}
// A sphere light of uniform luminance L and radius r: luminous intensity I = L pi r^2 (projected area), total flux 4 pi I, and
// at a distance d > r (measured to the centre) the illuminance on a surface facing it is I / d^2 EXACTLY: pi L r^2 / d^2 (the
// sphere subtends sin^2(alpha) = r^2/d^2 of the projected hemisphere), the same as a point of the same flux. Refused with -1
// for d <= r (the receiver would touch or lie inside the sphere), a negative luminance or a non-positive radius.
inline double SphereLightIntensity(double luminance, double radius) { return kShadePi * luminance * radius * radius; }
inline double SphereLightFlux(double luminance, double radius) { return 4.0 * kShadePi * SphereLightIntensity(luminance, radius); }
inline double SphereLightIlluminance(double luminance, double radius, double distance) {
  if (luminance < 0.0 || !(radius > 0.0) || !(distance > radius)) return -1.0;
  return SphereLightIntensity(luminance, radius) / (distance * distance);
}

// Spot cone falloff for an angle theta from the axis: 1 up to the inner angle, 0 beyond the outer angle, and in between the
// smoothstep t^2 (3 - 2t) of t = (outer - theta) / (outer - inner), which has zero slope at both ends (no visible ring at the
// inner edge). An inner angle at or above the outer one makes a hard cone: 1 up to and including the outer angle, 0 beyond.
inline double SpotConeFalloff(double theta, double innerAngle, double outerAngle) {
  if (theta > outerAngle) return 0.0;
  if (theta <= innerAngle) return 1.0;
  const double t = (outerAngle - theta) / (outerAngle - innerAngle);
  return t * t * (3.0 - 2.0 * t);
}

// Strength units: lumens and watts (with a luminous efficacy in lm/W) become the luminous intensity in candela. A bare lumen
// value is spread over the full sphere (I = Phi / 4 pi); with a cone of full opening angle `coneAngle` (radians, > 0 and
// <= 2 pi) the same flux is spread over its solid angle 2 pi (1 - cos(coneAngle / 2)). Candela pass through. Refused with -1
// for a negative strength or a non-positive efficacy / cone angle where one is needed.
inline double LumensFromWatts(double watts, double efficacyLmPerW) { return (watts < 0.0 || !(efficacyLmPerW > 0.0)) ? -1.0 : watts * efficacyLmPerW; }
inline double CandelaFromLumens(double lumens, double coneAngle = 0.0) {
  if (lumens < 0.0) return -1.0;
  if (coneAngle <= 0.0) return lumens / (4.0 * kShadePi);
  if (coneAngle > 2.0 * kShadePi) return -1.0;
  return lumens / (2.0 * kShadePi * (1.0 - std::cos(coneAngle / 2.0)));
}
enum class StrengthUnit { Lumens, Candela, Watts };
// Luminous intensity in candela of a light entered in any of the three units: Candela as given, Lumens spread over the sphere
// (or the cone), Watts times the luminous efficacy first. -1 for anything refused.
inline double IntensityCandela(StrengthUnit unit, double value, double efficacyLmPerW = 0.0, double coneAngle = 0.0) {
  if (value < 0.0) return -1.0;
  switch (unit) {
    case StrengthUnit::Candela: return value;
    case StrengthUnit::Lumens: return CandelaFromLumens(value, coneAngle);
    case StrengthUnit::Watts: {
      const double lm = LumensFromWatts(value, efficacyLmPerW);
      return lm < 0.0 ? -1.0 : CandelaFromLumens(lm, coneAngle);
    }
  }
  return -1.0;
}
// A dimming control from 0 to 100 percent scales the intensity linearly; values outside the range are clamped to it.
inline double DimmedIntensity(double intensity, double percent) { return intensity * std::min(100.0, std::max(0.0, percent)) / 100.0; }

// Width of the penumbra on a receiver at distance d behind the edge of an occluder, lit by a source of angular size alpha
// (full angle, radians, seen from the occluder): w = 2 d tan(alpha / 2). Zero for a point source (alpha 0). Refused with -1
// for a negative distance or an angular size outside [0, pi).
inline double PenumbraWidth(double distanceBehindOccluder, double angularSize) {
  if (distanceBehindOccluder < 0.0 || angularSize < 0.0 || !(angularSize < kShadePi)) return -1.0;
  return 2.0 * distanceBehindOccluder * std::tan(angularSize / 2.0);
}
// The sun: published mean angular diameter about 0.533 degrees (solar radius 6.957e8 m over the mean distance 1.496e11 m).
constexpr double kSunAngularDiameterDeg = 0.533;

// ---- Glass -------------------------------------------------------------------------------------------------------------
// The colour a glass sheet transmits scales with thickness as the colour measured at a reference thickness raised to the ratio
// of the thicknesses, per channel (Beer-Lambert): T(t) = T_ref^(t / t_ref). Refused with a negative-one colour for a negative
// thickness or a non-positive reference thickness.
inline Rgb3 GlassTintAtThickness(const Rgb3& tintAtReference, double referenceThickness, double thickness) {
  if (!(referenceThickness > 0.0) || thickness < 0.0) return {-1.0, -1.0, -1.0};
  const double k = thickness / referenceThickness;
  auto f = [&](double c) { return c <= 0.0 ? (k > 0.0 ? 0.0 : 1.0) : std::pow(c, k); };
  return {f(tintAtReference.r), f(tintAtReference.g), f(tintAtReference.b)};
}
// Unpolarised Fresnel reflectance of an interface from index n1 into n2 for the incidence cosine cosI (exact Fresnel equations,
// mean of the s and p reflectances). 1 past the critical angle.
inline double FresnelUnpolarised(double n1, double n2, double cosI) {
  const double sinI2 = std::max(0.0, 1.0 - cosI * cosI);
  const double sinT2 = (n1 / n2) * (n1 / n2) * sinI2;
  if (sinT2 >= 1.0) return 1.0;
  const double cosT = std::sqrt(1.0 - sinT2);
  const double rs = (n1 * cosI - n2 * cosT) / (n1 * cosI + n2 * cosT);
  const double rp = (n2 * cosI - n1 * cosT) / (n2 * cosI + n1 * cosT);
  return 0.5 * (rs * rs + rp * rp);
}
// Lateral displacement of a line seen through a solid slab of the given thickness at an incidence angle i from the normal:
// d = t sin(i - r) / cos r with sin r = sin i / n. A thin sheet (`solid` false) does not bend the view: 0. NaN when the
// refracted ray does not exist (n < 1 beyond the critical angle) and for a negative thickness or non-positive index.
inline double GlassLateralShift(double thickness, double incidenceAngle, double ior, bool solid) {
  if (thickness < 0.0 || !(ior > 0.0)) return std::numeric_limits<double>::quiet_NaN();
  if (!solid) return 0.0;
  const double sinR = std::sin(incidenceAngle) / ior;
  if (std::fabs(sinR) > 1.0) return std::numeric_limits<double>::quiet_NaN();
  const double r = std::asin(sinR);
  return thickness * std::sin(incidenceAngle - r) / std::cos(r);
}
// Energy balance of a parallel glass slab with the interface reflectance R (each of the two interfaces) and an internal
// single-pass transmittance tau (1 for clear glass, <1 for an absorbing slab), summed over every inter-reflection:
//   T = (1-R)^2 tau / (1 - R^2 tau^2), Rtot = R + R (1-R)^2 tau^2 / (1 - R^2 tau^2), and the absorbed share summed over every
//   pass A = (1-R)(1-tau) / (1 - R tau) (found separately, not as the remainder, so that R + T + A = 1 is a real check).
struct SlabBalance { double reflected = 0.0, transmitted = 0.0, absorbed = 0.0; };
inline SlabBalance GlassSlabBalance(double interfaceReflectance, double singlePassTransmittance) {
  const double R = interfaceReflectance, tau = singlePassTransmittance;
  const double den = 1.0 - R * R * tau * tau;
  SlabBalance s;
  s.transmitted = (1.0 - R) * (1.0 - R) * tau / den;
  s.reflected = R + R * (1.0 - R) * (1.0 - R) * tau * tau / den;
  s.absorbed = (1.0 - R) * (1.0 - tau) / (1.0 - R * tau);
  return s;
}
// Combined reflectance of two parallel clear interfaces with reflectances r1 (seen first) and r2, counting all the light that
// bounces between them: R = r1 + (1 - r1)^2 r2 / (1 - r1 r2). The transmittance is (1 - r1)(1 - r2) / (1 - r1 r2).
inline double TwoInterfaceReflectance(double r1, double r2) { return r1 + (1.0 - r1) * (1.0 - r1) * r2 / (1.0 - r1 * r2); }
inline double TwoInterfaceTransmittance(double r1, double r2) { return (1.0 - r1) * (1.0 - r2) / (1.0 - r1 * r2); }
// A lossless stack of `count` identical parallel interfaces of reflectance r (a double-glazed unit has four glass-air interfaces):
// built by adding one interface at a time, R' = R + T^2 r / (1 - R r), T' = T (1 - r) / (1 - R r). count 0 is no interface
// (R 0, T 1); a negative count is refused with R = T = -1.
struct ReflectTransmit { double reflected = 0.0, transmitted = 1.0; };
inline ReflectTransmit GlassStackReflectance(double r, int count) {
  if (count < 0) return {-1.0, -1.0};
  ReflectTransmit rt;
  for (int i = 0; i < count; ++i) {
    const double den = 1.0 - rt.reflected * r;
    const double nr = rt.reflected + rt.transmitted * rt.transmitted * r / den;
    const double nt = rt.transmitted * (1.0 - r) / den;
    rt.reflected = nr;
    rt.transmitted = nt;
  }
  return rt;
}

// ---- Fog -----------------------------------------------------------------------------------------------------------------
// Opacity of homogeneous fog of extinction sigma over a path d: 1 - exp(-sigma d) (0 for sigma <= 0 whatever the distance).
inline double FogOpacity(double sigma, double distance) { return sigma <= 0.0 ? 0.0 : 1.0 - std::exp(-sigma * std::max(distance, 0.0)); }
// The colour seen through fog: the surface colour weighted by the transmittance plus the fog colour weighted by the opacity.
inline Rgb3 ApplyFog(const Rgb3& surface, const Rgb3& fogColour, double sigma, double distance) {
  const double o = FogOpacity(sigma, distance), t = 1.0 - o;
  return {surface.r * t + fogColour.r * o, surface.g * t + fogColour.g * o, surface.b * t + fogColour.b * o};
}
struct FogLayer { double sigma = 0.0, length = 0.0; Rgb3 colour; };
// Two fog layers along one ray, `nearLayer` towards the camera and `farLayer` behind it: the surface colour passes the far
// layer first and the result passes the near layer, so transmittances multiply and the colours blend in order along the ray.
inline Rgb3 ApplyTwoFogLayers(const Rgb3& surface, const FogLayer& nearLayer, const FogLayer& farLayer) {
  const Rgb3 beyond = ApplyFog(surface, farLayer.colour, farLayer.sigma, farLayer.length);
  return ApplyFog(beyond, nearLayer.colour, nearLayer.sigma, nearLayer.length);
}


// ---- Material parameters -------------------------------------------------------------------------------------------------
enum class TextureKind { Colour, Data };
struct Texel { double r = 0.0, g = 0.0, b = 0.0, a = 1.0; };
// An 8-bit texel as the shader sees it: a colour texture is decoded from sRGB to linear (IEC 61966-2-1: c <= 0.04045 -> c / 12.92,
// else ((c + 0.055) / 1.055)^2.4) in its colour channels; a data texture (roughness, metallic, normals, height) is read as it is, code / 255.
// The alpha channel is coverage, never colour-decoded.
inline double TexelChannelToShading(int code, TextureKind kind) {
  const double c = std::min(255, std::max(0, code)) / 255.0;
  if (kind == TextureKind::Data) return c;
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
inline Texel DecodeTexel(int r, int g, int b, int a, TextureKind kind) {
  return {TexelChannelToShading(r, kind), TexelChannelToShading(g, kind), TexelChannelToShading(b, kind), std::min(255, std::max(0, a)) / 255.0};
}
// A tint colour multiplies the texture per channel (white leaves it unchanged; alpha is untouched).
inline Texel TintTexel(const Texel& t, const Rgb3& tint) { return {t.r * tint.r, t.g * tint.g, t.b * tint.b, t.a}; }
// Roughness: the roughness value multiplies the roughness map, the product (clamped to 0..1) is the perceptual roughness and its square is
// the microfacet width alpha.
inline double MicrofacetAlpha(double roughnessValue, double roughnessMap) {
  const double p = SafeClamp01(roughnessValue * roughnessMap);
  return p * p;
}
// Reflectance at normal incidence: a non-metal reflects 0.08 * specular (0.04, "about four percent", at the default specular of 0.5), a metal
// its base colour; the metallic amount (0..1) blends linearly between the two.
inline Rgb3 MaterialF0(const Rgb3& baseColour, double metallic, double specular) {
  const double m = SafeClamp01(metallic), d = 0.08 * SafeClamp01(specular);
  return {d * (1.0 - m) + baseColour.r * m, d * (1.0 - m) + baseColour.g * m, d * (1.0 - m) + baseColour.b * m};
}
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };
// Tangent-space normal from a normal-map texel (data channels in 0..1): n = 2 c - 1, the tilt (x, y) is scaled by `strength` (0 removes the
// perturbation, 1 is the map as authored, 2 doubles the tangent of the tilt), then the vector is normalised. A flat texel (0.5, 0.5, 1) gives (0, 0, 1).
inline Vec3d TangentSpaceNormal(const Rgb3& texel, double strength) {
  Vec3d n{(2.0 * texel.r - 1.0) * strength, (2.0 * texel.g - 1.0) * strength, 2.0 * texel.b - 1.0};
  const double len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  if (!(len > 0.0)) return {0.0, 0.0, 1.0};
  return {n.x / len, n.y / len, n.z / len};
}
// The shading normal in world space from the tangent, bitangent and surface normal vectors: x T + y B + z N.
inline Vec3d TangentToWorld(const Vec3d& t, const Vec3d& b, const Vec3d& n, const Vec3d& ts) {
  return {ts.x * t.x + ts.y * b.x + ts.z * n.x, ts.x * t.y + ts.y * b.y + ts.z * n.y, ts.x * t.z + ts.y * b.z + ts.z * n.z};
}
// Texture coordinate along one axis for a texture whose tile is `tileSize` model units wide: u = position / tileSize (a 0.5 m tile repeats twice per
// metre whatever the view). NaN for a non-positive tile size. WrapRepeat maps a coordinate into [0, 1) (negative coordinates wrap too).
inline double TextureCoordinate(double position, double tileSize) { return tileSize > 0.0 ? position / tileSize : std::numeric_limits<double>::quiet_NaN(); }
inline double WrapRepeat(double u) { return u - std::floor(u); }
// Alpha cut-out: pixels whose alpha is below the threshold are discarded; a pixel at the threshold is kept.
inline bool AlphaCutoutKeeps(double alpha, double threshold) { return !(alpha < threshold); }
// GGX (Trowbridge-Reitz) normal distribution: D = a^2 / (pi (cos^2 theta (a^2 - 1) + 1)^2) for the half-vector angle with cosine cosThetaH.
inline double GgxD(double cosThetaH, double alpha) {
  const double a2 = alpha * alpha, d = cosThetaH * cosThetaH * (a2 - 1.0) + 1.0;
  return a2 / (kShadePi * d * d);
}
// Angular half width of the highlight: the half-vector angle at which D falls to half of its peak value (the peak is 1/(pi a^2)).
// D = a^2 / (pi d^2) with d = cos^2 theta (a^2 - 1) + 1 is half the peak when d^2 = 2 a^4, i.e. cos^2 theta = (1 - sqrt2 a^2) / (1 - a^2), and so
// sin^2 theta = (sqrt2 - 1) a^2 / (1 - a^2) (written this way it stays exact for a very small a). 0 for alpha <= 0 (a perfect mirror), pi/2 when D
// never falls to half inside the hemisphere (alpha^4 >= 1/2).
inline double GgxHighlightHalfWidth(double alpha) {
  if (!(alpha > 0.0)) return 0.0;
  const double target = 0.5 * GgxD(1.0, alpha);
  if (GgxD(0.0, alpha) >= target) return kShadePi / 2.0;
  return std::asin(alpha * std::sqrt((std::sqrt(2.0) - 1.0) / (1.0 - alpha * alpha)));
}

// A glass material: clear by default (white tint, perfectly smooth surface) with a settable tint (the colour a single pass through the pane keeps), refractive index (1.5 by default)
// and perceptual roughness (0 = smooth). GlassNormalise limits the settings to what the model can use (index at least 1, roughness within 0..1, tint not negative).
struct GlassMaterial {
  Rgb3 tint{1.0, 1.0, 1.0};
  double ior = 1.5;
  double roughness = 0.0;
};
inline GlassMaterial GlassNormalise(const GlassMaterial& g) {
  GlassMaterial o = g;
  o.ior = std::max(1.0, g.ior);
  o.roughness = SafeClamp01(g.roughness);
  o.tint = {std::max(0.0, g.tint.r), std::max(0.0, g.tint.g), std::max(0.0, g.tint.b)};
  return o;
}
// Light transmitted through a pane at normal incidence, per channel: each of the two surfaces reflects ((n - 1)/(n + 1))^2 and a pass through the body keeps the tint, summed over every
// inter-reflection (GlassSlabBalance).
inline Rgb3 GlassNormalTransmittance(const GlassMaterial& material) {
  const GlassMaterial g = GlassNormalise(material);
  const double r = FresnelUnpolarised(1.0, g.ior, 1.0);
  return {GlassSlabBalance(r, g.tint.r).transmitted, GlassSlabBalance(r, g.tint.g).transmitted, GlassSlabBalance(r, g.tint.b).transmitted};
}
// The microfacet width of the glass surface: the square of its perceptual roughness (0 for the smooth default).
inline double GlassSurfaceAlpha(const GlassMaterial& material) { return MicrofacetAlpha(GlassNormalise(material).roughness, 1.0); }

}  // namespace dino8::kernel::outscape
