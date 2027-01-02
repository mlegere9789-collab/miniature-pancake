// SQ8 outscape: test of include/dino8/kernel/outscape_brdf.h for the Register row D8-ENSCAPE-MATERIAL-0007: a material never reflects more energy than it receives, so the
// diffuse and specular parts together stay at or below one. Oracle: the directional albedo A(v) = integral over the hemisphere of f(v, l) cos(theta_l) dOmega, computed by a
// 1000 x 600 midpoint rule written in this test over the BRDF's own output (the integrator is independent of the BRDF code), checked per colour channel for 72 combinations of
// roughness 0.3 / 0.6 / 1, metallic 0 / 0.5 / 1, two base colours and four view angles (0, 40, 70, 85 degrees), plus closed-form pins of the pieces:
//  * normal view and light, white, non-metal, specular 0.5 (F0 = 0.04), perceptual roughness 0.5 (alpha 0.25): the specular lobe is F0 D Vis = F0 / (4 pi alpha^2) because n = h = v = l gives
//    D = 1 / (pi alpha^2) and Vis = 1/4: 0.04 / (4 pi 0.0625) = 0.0509296; the diffuse lobe is kd / pi with kd = 1 - F_ub, F_ub = 0.04 + 0.96 (1 - sqrt(1/2))^5 = 0.0420693 (the largest Fresnel
//    value any light direction can reach at normal view, v.h >= sqrt((1 - sin 0)/2)): 0.9579307 / pi = 0.3049188;
//  * the diffuse albedo for a white non-metal with specular 0 (F0 = 0) is kd = 1 - (1 - v.h_min)^5 with v.h_min = cos((theta_v + 90 deg) / 2): at normal view v.h_min = cos 45 deg and kd =
//    0.9978445; at 60 degrees v.h_min = cos 75 deg = 0.258819 and kd = 1 - 0.741181^5 = 0.7763230 (integrated numerically: within 2e-4);
//  * mirror direction at 45 degrees, roughness 0.5, white non-metal: n.h = 1, D = 5.092958, Vis = 0.4850713 (n.l = n.v = 0.7071068, a^2 = 0.0625 in 0.5/(2 n sqrt(n^2 (1 - a^2) + a^2))),
//    F = 0.04 + 0.96 (1 - 0.7071068)^5 = 0.0420693: specular 0.1039299; a light 20 degrees away from the mirror direction in the plane gives less.
// Negative control: the same lobes with a plain Lambert diffuse (no kd weight) exceed 1 (white, non-metal, specular 1, roughness 0.3: albedo above 1.0 at normal view), so the check can fail.
#include <cmath>

#include "dino8/kernel/outscape_brdf.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
const double kPiB = 3.14159265358979323846;

struct Albedo { Rgb3 diffuse, specular; };
Albedo Integrate(const BrdfParams& p, double thetaV, bool naiveDiffuse) {
  const Vec3d v{std::sin(thetaV), 0.0, std::cos(thetaV)};
  Albedo a;
  const int NT = 1000, NP = 600;
  for (int i = 0; i < NT; ++i) {
    const double tl = (i + 0.5) / NT * (kPiB / 2.0), cl = std::cos(tl), sl = std::sin(tl);
    for (int j = 0; j < NP; ++j) {
      const double ph = (j + 0.5) / NP * 2.0 * kPiB;
      const Vec3d l{sl * std::cos(ph), sl * std::sin(ph), cl};
      const BrdfLobes f = EvaluateBrdf(p, v, l);
      const double w = cl * sl * (kPiB / 2.0 / NT) * (2.0 * kPiB / NP);
      Rgb3 d = f.diffuse;
      if (naiveDiffuse) d = {(1.0 - p.metallic) * p.baseColour.r / kPiB, (1.0 - p.metallic) * p.baseColour.g / kPiB, (1.0 - p.metallic) * p.baseColour.b / kPiB};
      a.diffuse.r += d.r * w; a.diffuse.g += d.g * w; a.diffuse.b += d.b * w;
      a.specular.r += f.specular.r * w; a.specular.g += f.specular.g * w; a.specular.b += f.specular.b * w;
    }
  }
  return a;
}

D8_EXTRA_TEST(Sq8OutscapeMaterialNeverReflectsMoreThanItReceives) {
  const Vec3d n{0, 0, 1};
  BrdfParams p;
  p.baseColour = {1.0, 1.0, 1.0};
  p.metallic = 0.0;
  p.roughness = 0.5;
  p.specular = 0.5;
  const BrdfLobes top = EvaluateBrdf(p, n, n);
  d8test::Check(Near(top.specular.r, 0.050929581789406514, 1e-9) && Near(top.specular.g, top.specular.r, 1e-15) && Near(top.diffuse.r, 0.30491882064373693, 1e-9), "brdf: at normal view and light the specular lobe is F0/(4 pi alpha^2) = 0.0509296 and the diffuse lobe kd/pi = 0.304919");
  const double s45 = std::sqrt(0.5);
  const BrdfLobes mirror = EvaluateBrdf(p, {s45, 0, s45}, {-s45, 0, s45});
  const double off = 20.0 * kPiB / 180.0;
  const BrdfLobes aside = EvaluateBrdf(p, {s45, 0, s45}, {-std::sin(kPiB / 4.0 - off), 0, std::cos(kPiB / 4.0 - off)});
  d8test::Check(Near(mirror.specular.r, 0.1039299344211021, 1e-9) && aside.specular.r < mirror.specular.r * 0.5, "brdf: the specular lobe peaks in the mirror direction (0.10393 at 45 degrees) and falls away from it");
  d8test::Check(EvaluateBrdf(p, {0, 0, -1}, n).diffuse.r == 0.0 && EvaluateBrdf(p, n, {1, 0, 0}).specular.r == 0.0, "brdf: no reflection for a view or light below the surface");
  BrdfParams w0 = p;
  w0.specular = 0.0;
  const Albedo a0 = Integrate(w0, 0.0, false), a60 = Integrate(w0, 60.0 * kPiB / 180.0, false);
  d8test::Check(Near(a0.diffuse.r, 0.9978445071621121, 2e-4) && Near(a60.diffuse.r, 0.7763230374097767, 2e-4), "brdf: the diffuse albedo of white is 1 - F_ub (0.99784 at normal view, 0.77632 at 60 degrees)");
  bool allBelowOne = true;
  double worst = 0.0;
  const Rgb3 bases[2] = {{1.0, 1.0, 1.0}, {0.9, 0.6, 0.2}};
  for (double r : {0.3, 0.6, 1.0})
    for (double m : {0.0, 0.5, 1.0})
      for (const Rgb3& b : bases)
        for (double deg : {0.0, 40.0, 70.0, 85.0}) {
          BrdfParams q;
          q.baseColour = b;
          q.metallic = m;
          q.roughness = r;
          q.specular = 1.0;
          const Albedo a = Integrate(q, deg * kPiB / 180.0, false);
          const double tr = a.diffuse.r + a.specular.r, tg = a.diffuse.g + a.specular.g, tb = a.diffuse.b + a.specular.b;
          worst = std::fmax(worst, std::fmax(tr, std::fmax(tg, tb)));
          if (!(tr <= 1.0 && tg <= 1.0 && tb <= 1.0) || !(tr > 0.0) || a.diffuse.r > 1.0 || a.specular.r > 1.0) allBelowOne = false;
        }
  d8test::Check(allBelowOne && worst > 0.9, "brdf: diffuse plus specular albedo stays at or below 1 in every channel for 72 material and view combinations (and the largest is above 0.9, so the check is not vacuous)");
  BrdfParams metal = p;
  metal.metallic = 1.0;
  metal.baseColour = {0.9, 0.6, 0.2};
  const Albedo am = Integrate(metal, 0.5, false);
  d8test::Check(am.diffuse.r == 0.0 && am.diffuse.g == 0.0 && am.diffuse.b == 0.0 && am.specular.r > am.specular.g && am.specular.g > am.specular.b, "brdf: a metal has no diffuse part and tints its specular reflection with the base colour");
  BrdfParams bad = p;
  bad.specular = 1.0;
  bad.roughness = 0.3;
  const Albedo an = Integrate(bad, 0.0, true);
  d8test::Check(an.diffuse.r + an.specular.r > 1.0, "brdf negative control: a plain Lambert diffuse with the same specular lobe reflects more than it receives (albedo above 1)");
}

}  // namespace
