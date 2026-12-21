#pragma once

// Outscape visual styles: the white and clay modes that replace every material while the lighting stays, the strength that blends the style with the
// realistic image, and the depth view. Header-only and free of the document model, like outscape_calc.h. Colours are scene-linear Rec.709 RGB.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

enum class VisualStyle { Realistic, White, Clay };
// The albedo of the single matte white of the white mode (matte white paint reflects about 80 percent of the light).
constexpr double kWhiteStyleAlbedo = 0.8;
struct StyleSettings {
  VisualStyle style = VisualStyle::Realistic;
  Rgb3 clayColour{0.60, 0.55, 0.50};
  double strength = 1.0;  // 0 is the realistic image, 1 the full style
};
// The albedo the style gives a surface of material albedo `material`: realistic keeps it, white replaces it with the one matte white (every material alike),
// clay with the single base colour of the settings.
inline Rgb3 StyleAlbedo(const StyleSettings& s, const Rgb3& material) {
  switch (s.style) {
    case VisualStyle::White: return {kWhiteStyleAlbedo, kWhiteStyleAlbedo, kWhiteStyleAlbedo};
    case VisualStyle::Clay: return s.clayColour;
    case VisualStyle::Realistic: break;
  }
  return material;
}
// Outgoing radiance of a diffuse (Lambertian) surface of albedo a lit by the irradiance E (lux or W/m2 alike): a E / pi.
inline Rgb3 LambertRadiance(const Rgb3& albedo, double irradiance) {
  constexpr double kInvPi = 0.31830988618379067154;
  return {albedo.r * irradiance * kInvPi, albedo.g * irradiance * kInvPi, albedo.b * irradiance * kInvPi};
}
// A pixel of the styled image: the realistic radiance of the surface and the radiance with the style's albedo under the same light, mixed by the
// strength (limited to 0..1): (1 - s) realistic + s styled. Strength 0 is the realistic pixel exactly, 1 the full style; the lighting is the same in both.
inline Rgb3 StyledPixel(const StyleSettings& st, const Rgb3& material, double irradiance) {
  const Rgb3 real = LambertRadiance(material, irradiance), styled = LambertRadiance(StyleAlbedo(st, material), irradiance);
  const double s = std::isfinite(st.strength) ? std::min(std::max(st.strength, 0.0), 1.0) : 0.0;
  return {real.r + (styled.r - real.r) * s, real.g + (styled.g - real.g) * s, real.b + (styled.b - real.b) * s};
}

// The depth view: a distance from the camera maps linearly from 0 at the near distance to 1 at the far distance (limited to 0..1); with `nearIsDark`
// the near end is black and the far end white, otherwise the reverse. A far distance that is not above the near one, or an unknown distance, gives 0.
inline double DepthViewGrey(double distance, double nearDistance, double farDistance, bool nearIsDark) {
  if (!std::isfinite(distance) || !std::isfinite(nearDistance) || !std::isfinite(farDistance) || !(farDistance > nearDistance)) return 0.0;
  const double t = std::min(std::max((distance - nearDistance) / (farDistance - nearDistance), 0.0), 1.0);
  return nearIsDark ? t : 1.0 - t;
}

}  // namespace dino8::kernel::outscape
