#pragma once

// Outscape surface reflectance: an energy-conserving microfacet BRDF (GGX distribution, height-correlated Smith visibility, Schlick Fresnel) with a Lambert
// diffuse lobe that is weighted so the two lobes together never reflect more energy than arrives. Header-only; uses the material parameter functions of
// outscape_shade.h (MaterialF0, MicrofacetAlpha, GgxD). Directions are unit vectors in the frame of the surface normal n = (0, 0, 1) unless stated.

#include <algorithm>
#include <cmath>

#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

struct BrdfParams {
  Rgb3 baseColour{0.8, 0.8, 0.8};
  double metallic = 0.0;
  double roughness = 0.5;  // perceptual; the microfacet width is its square
  double specular = 0.5;
};
struct BrdfLobes { Rgb3 diffuse, specular; };

// Largest value the Schlick Fresnel term F(v.h) = F0 + (1 - F0)(1 - v.h)^5 can take for a view with cosine nv to the normal, over every light direction in the
// hemisphere: v.h = sqrt((1 + v.l) / 2) is smallest when l is the grazing direction opposite to v (v.l = -sin theta_v), so v.h >= sqrt((1 - sin theta_v) / 2).
inline double FresnelUpperBound(double f0, double nv) {
  const double s = std::sqrt(std::max(0.0, 1.0 - nv * nv));
  const double vhMin = std::sqrt(std::max(0.0, (1.0 - s) * 0.5));
  return f0 + (1.0 - f0) * std::pow(1.0 - vhMin, 5.0);
}
// The diffuse and specular lobes of the BRDF (not multiplied by the cosine of the light direction) for view v and light l above the surface (n.v > 0, n.l > 0).
// Specular lobe: D(n.h) Vis F(v.h) with the GGX distribution, the height-correlated Smith visibility Vis = 0.5 / (n.l sqrt(n.v^2 (1 - a^2) + a^2) + n.v sqrt(n.l^2 (1 - a^2) + a^2))
// (which already contains the 1 / (4 n.l n.v) of the microfacet formula) and the Schlick Fresnel of the material's F0 (MaterialF0). Diffuse lobe: Lambert base/pi, scaled
// per channel by (1 - metallic) and by (1 - FresnelUpperBound), so for every view the diffuse albedo plus the largest specular share stay at or below one.
inline BrdfLobes EvaluateBrdf(const BrdfParams& p, const Vec3d& v, const Vec3d& l) {
  BrdfLobes out;
  if (!(v.z > 0.0) || !(l.z > 0.0)) return out;
  const double alpha = std::max(MicrofacetAlpha(p.roughness, 1.0), 0.002);
  const Rgb3 f0 = MaterialF0(p.baseColour, p.metallic, p.specular);
  Vec3d h{v.x + l.x, v.y + l.y, v.z + l.z};
  const double hl = std::sqrt(h.x * h.x + h.y * h.y + h.z * h.z);
  h = {h.x / hl, h.y / hl, h.z / hl};
  const double nh = h.z, vh = std::max(0.0, v.x * h.x + v.y * h.y + v.z * h.z), nv = v.z, nl = l.z;
  const double a2 = alpha * alpha;
  const double vis = 0.5 / (nl * std::sqrt(nv * nv * (1.0 - a2) + a2) + nv * std::sqrt(nl * nl * (1.0 - a2) + a2));
  const double d = GgxD(nh, alpha) * vis;
  const double w5 = std::pow(1.0 - vh, 5.0);
  const double f0c[3] = {f0.r, f0.g, f0.b}, base[3] = {p.baseColour.r, p.baseColour.g, p.baseColour.b};
  double sp[3], df[3];
  for (int c = 0; c < 3; ++c) {
    sp[c] = d * (f0c[c] + (1.0 - f0c[c]) * w5);
    df[c] = (1.0 - SafeClamp01(p.metallic)) * (1.0 - FresnelUpperBound(f0c[c], nv)) * base[c] / kShadePi;
  }
  out.specular = {sp[0], sp[1], sp[2]};
  out.diffuse = {df[0], df[1], df[2]};
  return out;
}

}  // namespace dino8::kernel::outscape
