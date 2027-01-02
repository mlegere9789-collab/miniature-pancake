// SQ13 outscape: the water material (dino8/kernel/outscape_water.h with outscape_world.h).
//
// Row D8-ENSCAPE-WATER-0001 (narrowed statement): the water material has refractive index 1.33, so it reflects 2.0059 percent
// of light at normal incidence and light from below is totally reflected beyond 48.7535 degrees; its absorption colour is the
// fraction per channel that survives one metre, so the colour after d metres is c^d (red goes first by default); its rippled
// surface is the sine height field A sin(2 pi x / lambda) whose unit normal is (-h', 0, 1) / sqrt(1 + h'^2) with h' =
// A k cos(k x): flat for amplitude 0 or a non-positive wavelength, vertical on crests and in troughs (where the slope is
// zero), tilted toward -x where the surface rises and toward +x where it falls, periodic in lambda.
//
// Oracles: Fresnel reflectance re-derived from Snell's law and the s and p amplitude coefficients; ((n-1)/(n+1))^2 =
// (0.33/2.33)^2 = 0.0200593122 and asin(1/1.33) = 48.7534666 degrees (python); powers of the default absorption colour by
// hand; the ripple slope by a central finite difference of the height field in the test (an independent route to h').
#include <cmath>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_water.h"
#include "dino8/kernel/outscape_world.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const char* what) { d8test::Check(ok, what); }

}  // namespace

D8_EXTRA_TEST(Sq13OutscapeWaterHasIndex133ReflectsAndRefractsAccordingly) {
  const os::WaterMaterial w;
  Chk(os::kWaterRefractiveIndex == 1.33 && w.refractiveIndex == 1.33, "the water index is 1.33 by default");
  const os::Rgb3 one{1, 1, 1}, zero{0, 0, 0};
  const os::Rgb3 down = os::WaterSurfaceMix(one, zero, 1.0, w.refractiveIndex);
  Chk(Near(down.r, 0.020059312199524768, 1e-12) && Near(down.g, down.r) && Near(down.b, down.r), "straight down the surface reflects (0.33 / 2.33)^2 = 2.0059 percent");
  // Independent Fresnel: Snell's law then the s and p amplitude coefficients, at 30, 60 and 85 degrees.
  for (double deg : {30.0, 60.0, 85.0}) {
    const double ti = deg * kPi / 180.0, n = 1.33;
    const double tt = std::asin(std::sin(ti) / n);
    const double rs = (std::cos(ti) - n * std::cos(tt)) / (std::cos(ti) + n * std::cos(tt));
    const double rp = (n * std::cos(ti) - std::cos(tt)) / (n * std::cos(ti) + std::cos(tt));
    const os::Rgb3 m = os::WaterSurfaceMix(one, zero, std::cos(ti), w.refractiveIndex);
    Chk(Near(m.r, 0.5 * (rs * rs + rp * rp), 1e-12), "surface reflectance at 30, 60 and 85 degrees follows Snell and the amplitude coefficients");
  }
  const os::Rgb3 graze = os::WaterSurfaceMix(one, zero, 0.0, w.refractiveIndex);
  Chk(Near(graze.r, 1.0, 1e-12), "at grazing view the surface reflects everything");
  Chk(Near(os::CriticalAngle(w.refractiveIndex, 1.0), 48.753466631327235 * kPi / 180.0, 1e-12), "light from below is totally reflected beyond 48.7535 degrees");
  Chk(Near(os::ApparentDepth(2.0, w.refractiveIndex), 2.0 / 1.33, 1e-12) && Near(os::ApparentDepth(1.33, w.refractiveIndex), 1.0, 1e-12), "a 2 m bed looks 1.5038 m deep from the air");
  Chk(os::WaterSurfaceMix(one, zero, 1.0, 1.5).r > down.r, "a denser medium reflects more at normal incidence (negative control)");
  // Every channel is mixed by its own value: reflected (0.9, 0.6, 0.3), below (0.1, 0.2, 0.4), F = 0.0200593122 at normal incidence.
  const double F = (0.33 / 2.33) * (0.33 / 2.33);
  const os::Rgb3 mix = os::WaterSurfaceMix({0.9, 0.6, 0.3}, {0.1, 0.2, 0.4}, 1.0, w.refractiveIndex);
  Chk(Near(mix.r, F * 0.9 + (1.0 - F) * 0.1, 1e-12) && Near(mix.g, F * 0.6 + (1.0 - F) * 0.2, 1e-12) && Near(mix.b, F * 0.3 + (1.0 - F) * 0.4, 1e-12),
      "the surface colour is F x reflected + (1 - F) x below in each channel");
  // Apparent depth: depth x viewer index / water index, also for a viewer in glass; refused (-1) for a negative depth or a non-positive index.
  Chk(Near(os::ApparentDepth(2.0, 1.33, 1.5), 2.0 * 1.5 / 1.33, 1e-12) && Near(os::ApparentDepth(1.0, 0.5), 2.0, 1e-12), "a viewer in glass (1.5) sees a 2 m bed at 2.2556 m; an index below 1 is accepted");
  Chk(os::ApparentDepth(-1.0, 1.33) == -1.0 && os::ApparentDepth(1.0, 0.0) == -1.0 && os::ApparentDepth(1.0, 1.33, 0.0) == -1.0 && Near(os::ApparentDepth(0.0, 1.33), 0.0), "a negative depth or a non-positive index is refused with -1; zero depth stays 0");
}

D8_EXTRA_TEST(Sq13OutscapeWaterAbsorptionColourDarkensByTheExponentialLaw) {
  const os::WaterMaterial w;
  const os::Rgb3 t1 = os::WaterTransmittance(w.absorptionPerMetre, 1.0);
  Chk(Near(t1.r, 0.45) && Near(t1.g, 0.80) && Near(t1.b, 0.90), "after one metre the default absorption colour (0.45, 0.80, 0.90) is what survives");
  const os::Rgb3 t2 = os::WaterTransmittance(w.absorptionPerMetre, 2.0);
  Chk(Near(t2.r, 0.2025) && Near(t2.g, 0.64) && Near(t2.b, 0.81), "after two metres the colour is squared: (0.2025, 0.64, 0.81)");
  const os::Rgb3 t0 = os::WaterTransmittance(w.absorptionPerMetre, 0.0);
  Chk(Near(t0.r, 1.0) && Near(t0.g, 1.0) && Near(t0.b, 1.0), "no path, no absorption");
  const os::Rgb3 half = os::WaterTransmittance({0.25, 1.0, 0.0}, 0.5);
  Chk(Near(half.r, 0.5) && Near(half.g, 1.0) && Near(half.b, 0.0), "half a metre takes the square root; a clear channel stays 1 and an opaque one 0");
  const os::Rgb3 deep = os::WaterTransmittance(w.absorptionPerMetre, 10.0);
  Chk(deep.r < deep.g && deep.g < deep.b && deep.r < 0.001, "with depth the red goes first");
}

D8_EXTRA_TEST(Sq13OutscapeWaterRippleNormalIsTheNormalOfASineHeightField) {
  const double A = 0.02, lam = 0.5, k = 2.0 * kPi / lam;
  // python: slope at x = 0 is A k = 0.2513274; normal (-0.24374708, 0, 0.96983883); at x = lam / 8 slope 0.17772 -> (-0.1749737, 0, 0.9845731).
  const os::Dir3 n0 = os::RippleNormal(A, lam, 0.0);
  Chk(Near(n0.x, -0.24374708385970856, 1e-12) && Near(n0.y, 0.0) && Near(n0.z, 0.9698388315126839, 1e-12), "at x = 0 the surface rises: normal (-0.24375, 0, 0.96984)");
  const os::Dir3 n8 = os::RippleNormal(A, lam, lam / 8.0);
  Chk(Near(n8.x, -0.1749737217665294, 1e-12) && Near(n8.z, 0.984573103782126, 1e-12), "at x = lambda / 8: normal (-0.17497, 0, 0.98457)");
  const os::Dir3 nc = os::RippleNormal(A, lam, lam / 4.0), nh = os::RippleNormal(A, lam, lam / 2.0), nt = os::RippleNormal(A, lam, 3.0 * lam / 4.0);
  Chk(Near(nc.x, 0.0, 1e-12) && Near(nc.z, 1.0, 1e-12) && Near(nt.x, 0.0, 1e-12) && Near(nt.z, 1.0, 1e-12), "on a crest and in a trough the normal is vertical");
  Chk(Near(nh.x, 0.24374708385970856, 1e-12) && Near(nh.z, 0.9698388315126839, 1e-12), "where the surface falls the normal leans toward +x");
  Chk(Near(os::RippleNormal(A, lam, 0.1234).x, os::RippleNormal(A, lam, 0.1234 + lam).x, 1e-12) && Near(os::RippleNormal(A, lam, 0.1234).z, os::RippleNormal(A, lam, 0.1234 + lam).z, 1e-12), "the pattern repeats every wavelength");
  const os::Dir3 flat = os::RippleNormal(0.0, lam, 0.1);
  Chk(flat.x == 0.0 && flat.y == 0.0 && Near(flat.z, 1.0), "zero amplitude is a flat surface");
  const os::Dir3 bad = os::RippleNormal(A, 0.0, 0.1), neg = os::RippleNormal(A, -1.0, 0.1);
  Chk(bad.x == 0.0 && bad.y == 0.0 && bad.z == 1.0 && neg.x == 0.0 && neg.y == 0.0 && neg.z == 1.0, "a non-positive wavelength gives the flat normal");
  // Independent slope: central finite difference of h(x) = A sin(k x).
  bool ok = true;
  for (double x : {0.013, 0.07, 0.19, 0.33, 0.41}) {
    const double e = 1e-6;
    const double slope = (A * std::sin(k * (x + e)) - A * std::sin(k * (x - e))) / (2.0 * e);
    const os::Dir3 n = os::RippleNormal(A, lam, x);
    const double len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (!(Near(len, 1.0, 1e-12) && Near(n.x / n.z, -slope, 1e-7) && n.z > 0.0)) ok = false;
  }
  Chk(ok, "the normal is a unit vector and n.x / n.z = -h'(x) from a finite difference at five positions");
  // A larger amplitude tilts further (negative control for the amplitude).
  Chk(std::fabs(os::RippleNormal(0.04, lam, 0.0).x) > std::fabs(os::RippleNormal(0.02, lam, 0.0).x), "a larger amplitude tilts the normal further");
  // A shorter wavelength tilts further too (slope A k).
  Chk(std::fabs(os::RippleNormal(A, 0.25, 0.0).x) > std::fabs(os::RippleNormal(A, 0.5, 0.0).x), "a shorter wavelength tilts the normal further");
}
