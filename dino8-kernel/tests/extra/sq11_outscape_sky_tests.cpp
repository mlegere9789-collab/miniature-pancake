// SQ11 outscape: sunlight tests for the Register rows D8-ENSCAPE-SKY-0013 (direct sun illuminance against air mass) and D8-ENSCAPE-CLOUDS-0009
// (sun dimming by cloud optical thickness). Functions under test: AirMassKastenYoung, SunNormalIlluminance and CloudSunTransmittance in
// dino8/kernel/outscape_sky.h. Oracles: the air mass by numerical integration of the density along the line to the sun through a spherical
// isothermal atmosphere (earth radius 6371 km, scale height 8.43 km, Chapman's integral), the plane-parallel limit 1 / sin(h), the Beer-Lambert
// law, and numbers worked by hand from E = E0 exp(-tau m).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#include "dino8/kernel/outscape_sky.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }

// Chapman integral: air mass = (1 / (rho0 H)) * integral of rho(r(s)) ds along the ray from the observer, rho = rho0 exp(-(r - R) / H),
// r(s)^2 = R^2 + s^2 + 2 R s sin(h). Midpoint rule, 5 m steps up to 300 km of path, 200 m steps to 2500 km.
double ChapmanAirMass(double elevationDeg) {
  const double R = 6371e3, H = 8430.0, sh = std::sin(elevationDeg * kPi / 180.0);
  double total = 0.0, s = 0.0;
  while (s < 2.5e6) {
    const double step = s < 3e5 ? 5.0 : 200.0;
    const double mid = s + 0.5 * step;
    const double r = std::sqrt(R * R + mid * mid + 2.0 * R * mid * sh);
    total += std::exp(-(r - R) / H) * step;
    s += step;
  }
  return total / H;
}

}  // namespace

// SKY-0013. Clauses: the air mass follows the Chapman integral of a spherical atmosphere (within 0.4 % for sun heights from 20 degrees up, 1.2 %
// at 10, 3 % at 5, 12 % at the horizon where the real atmosphere's refraction matters) and the plane-parallel 1 / sin(h) above 45 degrees within
// 0.3 %, and is 1 at the zenith; it grows steadily as the sun lowers; a sun below the horizon has infinite air mass; the sun illuminance on a
// surface facing it is E0 exp(-tau m) with E0 = 133 800 lx, hand-worked 100.13 klx at 90 degrees, 95.74 klx at 60, 75.04 klx at 30, 26.48 klx at
// 10, 6.74 klx at 5 and 2.2 lx at 0 degrees (within 0.2 %); it is about one hundred kilolux (95 to 105 klx) in clear high sun (60 to 90 degrees);
// it falls with every lowering of the sun (1 degree steps) and is zero below the horizon; ln(E0 / E) / tau recovers the Chapman air mass
// within the tolerances above (the law is exponential in the air mass); a hazier atmosphere (larger optical depth) gives less light at every
// height and zero optical depth gives the constant E0; a sun above 90 degrees is treated as at the zenith.
D8_EXTRA_TEST(Sq11OutscapeSunIlluminanceFallsWithAirMassToAboutOneHundredKilolux) {
  const double heights[] = {90, 75, 60, 45, 30, 20, 10, 5, 2, 0};
  for (double h : heights) {
    const double c = ChapmanAirMass(h), m = os::AirMassKastenYoung(h);
    double tol = 0.004;
    if (h < 20) tol = 0.012;
    if (h < 10) tol = 0.03;
    if (h < 3) tol = 0.07;
    if (h < 1) tol = 0.12;
    Chk(Rel(m, c, tol), "air mass at " + std::to_string(h) + " degrees matches the Chapman integral of a spherical atmosphere");
    if (h >= 45.0) Chk(Rel(m, 1.0 / std::sin(h * kPi / 180.0), 0.003), "air mass at " + std::to_string(h) + " degrees is the plane-parallel 1 / sin(h)");
  }
  Chk(Near(os::AirMassKastenYoung(90.0), 1.0, 5e-4), "air mass at the zenith is 1");
  Chk(Near(os::AirMassKastenYoung(0.0), 38.0, 0.5), "air mass at the horizon is about 38");
  double prev = 0.0;
  for (double h = 90.0; h >= 0.0; h -= 1.0) {
    const double m = os::AirMassKastenYoung(h);
    Chk(m > prev, "air mass keeps growing as the sun lowers, at " + std::to_string(h) + " degrees");
    prev = m;
  }
  Chk(std::isinf(os::AirMassKastenYoung(-0.5)) && os::AirMassKastenYoung(-0.5) > 0.0, "air mass of a sun below the horizon is +infinity");
  Chk(std::isinf(os::AirMassKastenYoung(std::nan(""))), "air mass of an unknown elevation is +infinity");
  Chk(Near(os::AirMassKastenYoung(120.0), os::AirMassKastenYoung(90.0), 1e-12), "a sun beyond the zenith counts as at the zenith");
  // hand-worked illuminances E0 exp(-0.29 m)
  struct Case { double h, lux; };
  const Case cases[] = {{90, 100126.0}, {60, 95745.0}, {30, 75038.0}, {10, 26480.0}, {5, 6737.0}};
  for (const Case& k : cases) Chk(Rel(os::SunNormalIlluminance(k.h), k.lux, 0.002), "sun illuminance at " + std::to_string(k.h) + " degrees is " + std::to_string(k.lux) + " lx");
  Chk(Near(os::SunNormalIlluminance(0.0), 2.24, 0.1), "sun illuminance at the horizon is about 2.2 lx");
  for (double h : {60.0, 70.0, 80.0, 90.0}) {
    const double e = os::SunNormalIlluminance(h);
    Chk(e >= 95000.0 && e <= 105000.0, "clear high sun at " + std::to_string(h) + " degrees gives about one hundred kilolux");
  }
  Chk(os::SunNormalIlluminance(10.0) < 30000.0, "negative control: a low sun at 10 degrees is far from one hundred kilolux");
  double prevE = 1e12;
  for (double h = 90.0; h >= 0.0; h -= 1.0) {
    const double e = os::SunNormalIlluminance(h);
    Chk(e < prevE && e > 0.0, "illuminance falls as the sun lowers, at " + std::to_string(h) + " degrees");
    prevE = e;
  }
  Chk(os::SunNormalIlluminance(-0.1) == 0.0 && os::SunNormalIlluminance(-45.0) == 0.0, "no direct sun below the horizon");
  Chk(os::SunNormalIlluminance(std::nan("")) == 0.0, "no direct sun for an unknown elevation");
  for (double h : {60.0, 30.0, 20.0, 10.0}) {
    const double law = std::log(os::kSolarIlluminanceConstantLux / os::SunNormalIlluminance(h)) / os::kClearSkyOpticalDepth;
    double tol = h >= 20.0 ? 0.004 : 0.012;
    Chk(Rel(law, ChapmanAirMass(h), tol), "ln(E0 / E) / tau at " + std::to_string(h) + " degrees is the air mass: the law is exponential in air mass");
  }
  for (double h : {90.0, 45.0, 10.0}) {
    Chk(os::SunNormalIlluminance(h, 0.5) < os::SunNormalIlluminance(h, 0.29), "a hazier atmosphere gives less sun at " + std::to_string(h) + " degrees");
    Chk(Near(os::SunNormalIlluminance(h, 0.0), 133800.0, 1e-6), "no extinction gives the solar illuminance constant at " + std::to_string(h) + " degrees");
  }
  Chk(Near(os::kSolarIlluminanceConstantLux, 133800.0, 1e-9) && Near(os::kClearSkyOpticalDepth, 0.29, 1e-12), "the constants are 133 800 lx and 0.29");
}

// CLOUDS-0009. Clauses: the fraction of the sun that passes a cloud of vertical optical thickness tau is exp(-tau / sin(h)) (hand-worked
// exp(-1) = 0.367879 for tau 1 at the zenith); doubling the thickness squares the transmittance, and so does halving the sin of the elevation
// (the line to the sun crosses the layer along 1 / sin(h) of its thickness: at 30 degrees the path is twice as long); transmittances multiply
// for stacked layers; no cloud passes everything; a sun at or below the horizon passes nothing; a thicker cloud always passes less; a negative
// or unknown thickness counts as no cloud; numerical Beer-Lambert (a thin-slice product) agrees.
D8_EXTRA_TEST(Sq11OutscapeCloudsDimTheSunByTheExponentialLaw) {
  Chk(Near(os::CloudSunTransmittance(1.0, 90.0), std::exp(-1.0), 1e-12), "cloud: optical thickness 1 at the zenith passes exp(-1)");
  Chk(Near(os::CloudSunTransmittance(1.0, 90.0), 0.367879441, 1e-8), "cloud: 0.367879 to eight digits");
  Chk(Near(os::CloudSunTransmittance(1.0, 30.0), std::exp(-2.0), 1e-12), "cloud: at 30 degrees the line through the layer is twice as long, exp(-2)");
  Chk(Near(os::CloudSunTransmittance(3.0, 45.0), std::exp(-3.0 * std::sqrt(2.0)), 1e-12), "cloud: at 45 degrees the path is sqrt(2) longer");
  for (double h : {90.0, 60.0, 30.0, 10.0}) {
    for (double tau : {0.2, 1.0, 2.5}) {
      const double t1 = os::CloudSunTransmittance(tau, h), t2 = os::CloudSunTransmittance(2.0 * tau, h);
      Chk(Rel(t2, t1 * t1, 1e-12), "cloud: doubling the thickness squares the transmittance at " + std::to_string(h) + " degrees, tau " + std::to_string(tau));
      Chk(Rel(os::CloudSunTransmittance(tau + 0.7, h), t1 * os::CloudSunTransmittance(0.7, h), 1e-12), "cloud: stacked layers multiply");
      // numerical Beer-Lambert: N thin slices each passing 1 - (tau along the line) / N
      const int N = 20000;
      double prod = 1.0;
      for (int i = 0; i < N; ++i) prod *= 1.0 - (tau / std::sin(h * kPi / 180.0)) / N;
      Chk(Rel(prod, t1, 0.01), "cloud: a product of thin slices tends to the exponential, tau " + std::to_string(tau) + " at " + std::to_string(h));
    }
  }
  Chk(os::CloudSunTransmittance(0.0, 40.0) == 1.0, "cloud: no cloud passes everything");
  Chk(os::CloudSunTransmittance(-1.0, 40.0) == 1.0, "cloud: a negative thickness counts as no cloud");
  Chk(os::CloudSunTransmittance(std::nan(""), 40.0) == 1.0, "cloud: an unknown thickness counts as no cloud");
  Chk(Near(os::CloudSunTransmittance(0.001, 0.5), std::exp(-0.001 / std::sin(0.5 * kPi / 180.0)), 1e-12) && os::CloudSunTransmittance(0.001, 0.5) > 0.89, "cloud: a sun 0.5 degrees above the horizon still shines through thin cloud, exp(-0.1146)");
  Chk(os::CloudSunTransmittance(1e-6, 0.01) > 0.99 && os::CloudSunTransmittance(1e-6, 0.01) < 1.0, "cloud: and 0.01 degrees above the horizon through very thin cloud");
  Chk(os::CloudSunTransmittance(1.0, 0.0) == 0.0, "cloud: a sun on the horizon passes nothing");
  Chk(os::CloudSunTransmittance(1.0, -10.0) == 0.0, "cloud: a sun below the horizon passes nothing");
  Chk(os::CloudSunTransmittance(0.0, 0.0) == 0.0, "cloud: a sun exactly on the horizon passes nothing even without cloud");
  Chk(os::CloudSunTransmittance(0.0, -10.0) == 0.0, "cloud: nor does the sun below the horizon without cloud");
  double prev = 2.0;
  for (double tau = 0.0; tau <= 6.0; tau += 0.5) {
    const double t = os::CloudSunTransmittance(tau, 50.0);
    Chk(t < prev, "cloud: a thicker cloud passes less, tau " + std::to_string(tau));
    prev = t;
  }
  Chk(Near(os::CloudSunTransmittance(2.0, 120.0), os::CloudSunTransmittance(2.0, 90.0), 1e-12), "cloud: a sun beyond the zenith counts as at the zenith");
  Chk(!Near(os::CloudSunTransmittance(1.0, 90.0), 1.0 / (1.0 + 1.0), 1e-3), "cloud: negative control, 1 / (1 + tau) is not the law");
}
