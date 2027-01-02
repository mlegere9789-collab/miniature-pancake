// SQ11 outscape: light tests for the Register rows D8-ENSCAPE-MATERIAL-0018 (Lambertian emitter lumens), D8-ENSCAPE-LIGHT-0015 (inverse square
// law), D8-ENSCAPE-LIGHT-0032 (lumens and exposure set the brightness), D8-ENSCAPE-LIGHT-0012 (Planckian locus), D8-ENSCAPE-LIGHT-0011 and
// D8-BLENDER-CENSUS-1011 (light colour = RGB times blackbody colour). Functions under test: LambertianEmitterLumens (outscape_calc.h) and
// LambertianLuminanceFromLumens, LambertianEmitterIntensity, LampPatchValue, PlanckianLocusXy, BlackbodyRgb, EffectiveLightColour
// (outscape_light.h). Oracles: hemisphere quadrature of Lambert's cosine law, flux conservation over spheres, hand-worked lamp numbers, and the
// numerical integral of Planck's law against the multi-lobe fit of the CIE 1931 colour matching functions (Wyman, Sloan, Shirley 2013), with the
// published chromaticity of CIE illuminant A as an anchor. The code under test uses the cubic-spline fit of Kim et al. 2002 instead.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_light.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }

// ---- reference blackbody: Planck's law integrated against the Wyman-Sloan-Shirley fit of the CIE 1931 observer ----
double Lobe(double l, double mu, double s1, double s2) {
  const double s = l < mu ? s1 : s2;
  const double t = (l - mu) / s;
  return std::exp(-0.5 * t * t);
}
double Xbar(double l) { return 1.056 * Lobe(l, 599.8, 37.9, 31.0) + 0.362 * Lobe(l, 442.0, 16.0, 26.7) - 0.065 * Lobe(l, 501.1, 20.4, 26.2); }
double Ybar(double l) { return 0.821 * Lobe(l, 568.8, 46.9, 40.5) + 0.286 * Lobe(l, 530.9, 16.3, 31.1); }
double Zbar(double l) { return 1.217 * Lobe(l, 437.0, 11.8, 36.0) + 0.681 * Lobe(l, 459.0, 26.0, 13.8); }
void RefXy(double kelvin, double* x, double* y) {
  const double c2 = 1.4388e-2;  // second radiation constant, m K
  double X = 0, Y = 0, Z = 0;
  for (int nm = 360; nm <= 830; ++nm) {
    const double m = nm * 1e-9;
    const double p = std::pow(m, -5.0) / (std::exp(c2 / (m * kelvin)) - 1.0);
    X += p * Xbar(nm);
    Y += p * Ybar(nm);
    Z += p * Zbar(nm);
  }
  *x = X / (X + Y + Z);
  *y = Y / (X + Y + Z);
}

// ---- reference colour space: Rec.709 primaries and D65 white as chromaticities, matrix by solving for the channel scales ----
struct M3 { double a[3][3]; };
double Det(const M3& m) {
  const auto& a = m.a;
  return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
         a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
}
M3 Inv(const M3& m) {
  const auto& a = m.a;
  const double d = Det(m);
  M3 r;
  r.a[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) / d;
  r.a[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) / d;
  r.a[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) / d;
  r.a[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) / d;
  r.a[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) / d;
  r.a[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) / d;
  r.a[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) / d;
  r.a[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) / d;
  r.a[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / d;
  return r;
}
M3 RgbToXyz() {
  const double px[3] = {0.64, 0.30, 0.15}, py[3] = {0.33, 0.60, 0.06};
  M3 cols;  // column j = XYZ of primary j at Y = 1
  for (int j = 0; j < 3; ++j) {
    cols.a[0][j] = px[j] / py[j];
    cols.a[1][j] = 1.0;
    cols.a[2][j] = (1.0 - px[j] - py[j]) / py[j];
  }
  const double wx = 0.3127, wy = 0.3290;
  const double w[3] = {wx / wy, 1.0, (1.0 - wx - wy) / wy};
  const M3 ci = Inv(cols);
  double s[3];
  for (int i = 0; i < 3; ++i) s[i] = ci.a[i][0] * w[0] + ci.a[i][1] * w[1] + ci.a[i][2] * w[2];
  M3 m;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) m.a[i][j] = cols.a[i][j] * s[j];
  return m;
}
// reference light colour of a blackbody: chromaticity from the Planck integral, to linear Rec.709, negatives to 0, largest channel 1
os::Rgb3 RefRgb(double kelvin) {
  double x, y;
  RefXy(kelvin, &x, &y);
  const M3 inv = Inv(RgbToXyz());
  const double xyz[3] = {x / y, 1.0, (1.0 - x - y) / y};
  double c[3];
  for (int i = 0; i < 3; ++i) c[i] = std::max(0.0, inv.a[i][0] * xyz[0] + inv.a[i][1] * xyz[1] + inv.a[i][2] * xyz[2]);
  const double mx = std::max(c[0], std::max(c[1], c[2]));
  return {c[0] / mx, c[1] / mx, c[2] / mx};
}

}  // namespace

// MATERIAL-0018. Clauses: (1) 100 cd/m2 over 2 m2 gives 200 pi = 628.3185 lm; (2) the flux of an emitter of luminance L and area A equals the
// hemisphere integral A * int L cos(theta) dOmega worked by quadrature for several L and A (so the factor is pi, not 2 pi, 4 pi or 1); (3) the
// flux is linear in luminance and in area and zero for zero luminance; (4) the luminance recovered from the lumens is the inverse; refused with
// -1 for negative lumens and a non-positive area; (5) the intensity along the normal is L A, falls with the cosine, is 0 at 90 degrees and behind
// the surface, and integrates over the hemisphere to the lumens.
D8_EXTRA_TEST(Sq11OutscapeLambertianEmitterRadiatesPiLuminanceAreaLumens) {
  Chk(Rel(os::LambertianEmitterLumens(100.0, 2.0), 200.0 * kPi, 1e-12), "emitter: 100 cd/m2 over 2 m2 is 200 pi = 628.3185 lm");
  Chk(Near(os::LambertianEmitterLumens(100.0, 2.0), 628.3185307, 1e-6), "emitter: 628.3185 lm to seven digits");
  Chk(Near(os::LambertianEmitterLumens(1.0, 1.0), kPi, 1e-12), "emitter: 1 cd/m2 over 1 m2 is pi lm");
  // hemisphere quadrature (midpoint in theta and phi) of L cos(theta) sin(theta)
  const double Ls[] = {1.0, 100.0, 3500.0, 0.25};
  const double As[] = {1.0, 2.0, 0.04, 17.5};
  for (int k = 0; k < 4; ++k) {
    double sum = 0.0;
    const int nt = 4000, np = 4;
    for (int i = 0; i < nt; ++i) {
      const double th = (i + 0.5) * (kPi / 2.0) / nt;
      for (int j = 0; j < np; ++j) sum += Ls[k] * std::cos(th) * std::sin(th) * (kPi / 2.0 / nt) * (2.0 * kPi / np);
    }
    const double ref = sum * As[k];
    Chk(Rel(os::LambertianEmitterLumens(Ls[k], As[k]), ref, 1e-6), "emitter: lumens equal the hemisphere quadrature of L cos(theta) A, case " + std::to_string(k));
  }
  Chk(Rel(os::LambertianEmitterLumens(200.0, 2.0), 2.0 * os::LambertianEmitterLumens(100.0, 2.0), 1e-12), "emitter: doubling the luminance doubles the lumens");
  Chk(Rel(os::LambertianEmitterLumens(100.0, 4.0), 2.0 * os::LambertianEmitterLumens(100.0, 2.0), 1e-12), "emitter: doubling the area doubles the lumens");
  Chk(os::LambertianEmitterLumens(0.0, 5.0) == 0.0, "emitter: zero luminance gives zero lumens");
  Chk(!Near(os::LambertianEmitterLumens(100.0, 2.0), 400.0 * kPi, 1.0) && !Near(os::LambertianEmitterLumens(100.0, 2.0), 100.0 * 2.0, 1.0),
      "emitter: negative control, neither 2 pi L A (4 pi L A / 2 as for a sphere) nor L A");
  // inverse
  Chk(Near(os::LambertianLuminanceFromLumens(200.0 * kPi, 2.0), 100.0, 1e-9), "emitter: 628.3185 lm over 2 m2 is 100 cd/m2");
  Chk(Near(os::LambertianLuminanceFromLumens(os::LambertianEmitterLumens(37.5, 0.8), 0.8), 37.5, 1e-9), "emitter: lumens and luminance round trip");
  Chk(os::LambertianLuminanceFromLumens(-1.0, 2.0) == -1.0, "emitter: negative lumens refused with -1");
  Chk(os::LambertianLuminanceFromLumens(10.0, 0.0) == -1.0, "emitter: zero area refused with -1");
  Chk(os::LambertianLuminanceFromLumens(10.0, -2.0) == -1.0, "emitter: negative area refused with -1");
  Chk(os::LambertianLuminanceFromLumens(0.0, 2.0) == 0.0, "emitter: zero lumens over a valid area is luminance 0, not refused");
  // intensity: Lambert's cosine law
  Chk(Near(os::LambertianEmitterIntensity(100.0, 2.0, 1.0), 200.0, 1e-12), "emitter: intensity along the normal is L A = 200 cd");
  Chk(Near(os::LambertianEmitterIntensity(100.0, 2.0, 0.5), 100.0, 1e-12), "emitter: intensity at 60 degrees is half of it");
  Chk(Near(os::LambertianEmitterIntensity(100.0, 2.0, std::cos(kPi / 2.0)), 0.0, 1e-9), "emitter: nothing along the surface");
  Chk(os::LambertianEmitterIntensity(100.0, 2.0, -0.5) == 0.0, "emitter: nothing behind the surface");
  double flux = 0.0;
  const int nt = 2000;
  for (int i = 0; i < nt; ++i) {
    const double th = (i + 0.5) * (kPi / 2.0) / nt;
    flux += os::LambertianEmitterIntensity(100.0, 2.0, std::cos(th)) * 2.0 * kPi * std::sin(th) * (kPi / 2.0 / nt);
  }
  Chk(Rel(flux, os::LambertianEmitterLumens(100.0, 2.0), 1e-6), "emitter: the intensity pattern integrates over the hemisphere to the lumens");
}

// LIGHT-0015 (point, sphere and spot lights). Clauses: E = I cos / d^2 with I = Phi / 4 pi (1000 lm at 2 m is 19.8944 lx); doubling the distance quarters the illuminance at
// every distance from 1 cm to 10 000 km (no cutoff radius: a cutoff would drop it to zero); the flux through a sphere of any radius equals the
// lamp's flux (energy conservation, 4 pi d^2 E = Phi); the cosine law; nothing from behind the receiver; a sphere light is exactly pi L r^2 / d^2 (equal to a point
// of its flux) from 0.5 m to 1000 km; a spot light is I / d^2 on its axis (1000 lm in 60 degrees: 1187.95 cd) and
// nothing outside its cone.
D8_EXTRA_TEST(Sq11OutscapePointLightFollowsInverseSquareLawWithoutCutoff) {
  const double phi = 1000.0;
  const double I = os::CandelaFromIsotropicLumens(phi);
  Chk(Near(I, 1000.0 / (4.0 * kPi), 1e-9), "light: 1000 lm isotropic is 79.577 cd");
  Chk(Near(os::IlluminanceFromPoint(I, 2.0, 1.0), 1000.0 / (16.0 * kPi), 1e-9), "light: 1000 lm at 2 m gives 19.8944 lx");
  Chk(Near(os::IlluminanceFromPoint(I, 2.0, 1.0), 19.89436789, 1e-6), "light: 19.8944 lx to eight digits");
  for (double d = 0.01; d < 2e7; d *= 10.0) {
    const double e1 = os::IlluminanceFromPoint(I, d, 1.0), e2 = os::IlluminanceFromPoint(I, 2.0 * d, 1.0);
    Chk(e1 > 0.0 && e2 > 0.0 && Rel(e1, 4.0 * e2, 1e-12), "light: doubling the distance quarters the illuminance at d = " + std::to_string(d));
    Chk(Rel(4.0 * kPi * d * d * e1, phi, 1e-12), "light: the flux through the sphere of radius " + std::to_string(d) + " m is the lamp's 1000 lm");
  }
  Chk(Rel(os::IlluminanceFromPoint(I, 150.0, 1.0), I / 22500.0, 1e-12), "light: still I / d^2 at 150 m, beyond 100 m");
  Chk(Rel(os::IlluminanceFromPoint(I, 1.0e6, 1.0), I * 1e-12, 1e-12), "light: still I / d^2 at 1000 km, no cutoff radius");
  Chk(Rel(os::IlluminanceFromPoint(I, 4.0, 0.5), 0.5 * os::IlluminanceFromPoint(I, 4.0, 1.0), 1e-12), "light: the cosine of incidence scales it");
  Chk(os::IlluminanceFromPoint(I, 4.0, -0.3) == 0.0, "light: a receiver facing away gets nothing");
  Chk(Rel(os::IlluminanceFromPoint(2.0 * I, 4.0, 1.0), 2.0 * os::IlluminanceFromPoint(I, 4.0, 1.0), 1e-12), "light: proportional to the intensity");
  Chk(!Near(os::IlluminanceFromPoint(I, 8.0, 1.0), os::IlluminanceFromPoint(I, 4.0, 1.0) / 2.0, 1e-3), "light: negative control, 1/d falloff would halve it");
  // a sphere light of luminance L and radius r is exactly pi L r^2 / d^2 beyond its surface, the same as a point of the same flux, with no cutoff
  const double Ls = 5000.0, rs = 0.3;
  for (double d : {0.5, 1.0, 10.0, 1.0e3, 1.0e6}) {
    const double es = os::SphereLightIlluminance(Ls, rs, d), ep = os::IlluminanceFromPoint(os::CandelaFromIsotropicLumens(os::SphereLightFlux(Ls, rs)), d, 1.0);
    Chk(Rel(es, kPi * Ls * rs * rs / (d * d), 1e-12) && Rel(es, ep, 1e-12), "light: the sphere light at " + std::to_string(d) + " m is pi L r^2 / d^2, equal to a point of the same flux");
    Chk(Rel(os::SphereLightIlluminance(Ls, rs, 2.0 * d), 0.25 * es, 1e-12), "light: doubling the distance of the sphere light quarters the illuminance at " + std::to_string(d) + " m");
  }
  // a spot light's axis: the lumens in a cone of 60 degrees give I = Phi / (2 pi (1 - cos 30 degrees)), then I / d^2 on the axis, and nothing outside the cone
  const double spotI = os::CandelaFromLumens(1000.0, kPi / 3.0);
  Chk(Rel(spotI, 1000.0 / (2.0 * kPi * (1.0 - std::cos(kPi / 6.0))), 1e-12), "light: 1000 lm in a 60 degree cone is 1187.95 cd");
  Chk(Near(spotI, 1187.95, 0.01), "light: 1187.95 cd to the hundredth");
  for (double d : {2.0, 20.0, 2.0e5}) {
    Chk(Rel(os::IlluminanceFromPoint(spotI * os::SpotConeFalloff(0.0, 0.3, 0.5), d, 1.0), spotI / (d * d), 1e-12), "light: the spot light on its axis is I / d^2 at " + std::to_string(d) + " m");
    Chk(Rel(os::IlluminanceFromPoint(spotI * os::SpotConeFalloff(0.0, 0.3, 0.5), 2.0 * d, 1.0), 0.25 * os::IlluminanceFromPoint(spotI, d, 1.0), 1e-12), "light: doubling the distance of the spot light quarters it at " + std::to_string(d) + " m");
  }
  Chk(os::IlluminanceFromPoint(spotI * os::SpotConeFalloff(0.6, 0.3, 0.5), 5.0, 1.0) == 0.0, "light: the spot light gives nothing outside its cone");
}

// LIGHT-0032. Clauses: the display value of a lit diffuse patch is proportional to the lamp's lumens at a fixed manual exposure (doubling gives
// exactly twice, and so for tripling and halving, over several distances and angles); it equals the hand-worked number (1000 lm, 2 m, normal
// incidence, albedo 0.5, EV100 8: I = 79.5775 cd, E = 19.8944 lx, L = rho E / pi = 3.16629 cd/m2, value = L / (1.2 * 2^8) = 0.0103069); one
// stop of exposure halves it; it is proportional to the albedo, falls with the square of the distance and with the cosine of incidence; it is
// not clipped at 1.
D8_EXTRA_TEST(Sq11OutscapeDoublingLumensDoublesThePixelAtFixedExposure) {
  const double v = os::LampPatchValue(1000.0, 2.0, 1.0, 0.5, 8.0);
  Chk(Near(v, 0.0103069, 1e-6), "lamp: the hand-worked value 0.0103069 for 1000 lm, 2 m, albedo 0.5, EV100 8");
  const double dist[] = {0.5, 2.0, 7.3};
  const double cosv[] = {1.0, 0.6, 0.1};
  for (int i = 0; i < 3; ++i) {
    const double base = os::LampPatchValue(300.0, dist[i], cosv[i], 0.4, 6.5);
    Chk(base > 0.0, "lamp: a lit patch has a positive value, case " + std::to_string(i));
    Chk(Rel(os::LampPatchValue(600.0, dist[i], cosv[i], 0.4, 6.5), 2.0 * base, 1e-12), "lamp: doubling the lumens doubles the value, case " + std::to_string(i));
    Chk(Rel(os::LampPatchValue(900.0, dist[i], cosv[i], 0.4, 6.5), 3.0 * base, 1e-12), "lamp: tripling the lumens triples the value, case " + std::to_string(i));
    Chk(Rel(os::LampPatchValue(150.0, dist[i], cosv[i], 0.4, 6.5), 0.5 * base, 1e-12), "lamp: halving the lumens halves the value, case " + std::to_string(i));
  }
  Chk(Rel(os::LampPatchValue(1000.0, 2.0, 1.0, 0.5, 9.0), 0.5 * v, 1e-12), "lamp: one stop more EV100 halves the value");
  Chk(Rel(os::LampPatchValue(1000.0, 2.0, 1.0, 0.5, 7.0), 2.0 * v, 1e-12), "lamp: one stop less EV100 doubles the value");
  Chk(Rel(os::LampPatchValue(1000.0, 2.0, 1.0, 0.25, 8.0), 0.5 * v, 1e-12), "lamp: proportional to the albedo");
  Chk(Rel(os::LampPatchValue(1000.0, 4.0, 1.0, 0.5, 8.0), 0.25 * v, 1e-12), "lamp: falls with the square of the distance");
  Chk(Rel(os::LampPatchValue(1000.0, 2.0, 0.5, 0.5, 8.0), 0.5 * v, 1e-12), "lamp: falls with the cosine of incidence");
  Chk(os::LampPatchValue(0.0, 2.0, 1.0, 0.5, 8.0) == 0.0, "lamp: no lumens, black");
  Chk(os::LampPatchValue(1.0e6, 1.0, 1.0, 0.9, 4.0) > 1.0, "lamp: not clipped at display white, so doubling still doubles in a bright scene");
  Chk(!Rel(os::LampPatchValue(2000.0, 2.0, 1.0, 0.5, 8.0), 4.0 * v, 0.1), "lamp: negative control, doubling the lumens does not quadruple the value");
}

// LIGHT-0012. Clauses: the chromaticity at 1667 K ... 25000 K follows the Planckian locus computed from Planck's law and the CIE observer fit,
// within 0.003 from 2000 K to 2500 K (the observer fit used by this reference is itself 0.0034 off at 1667 K, so the comparison starts at 2000 K) and within 0.002 above, and the published locus table
// (2000, 2500, 3000, 4000, 5000, 6000, 7000, 8000, 10000 K) is met within 0.001; the published chromaticity of
// illuminant A (2856 K: 0.44757, 0.40745) is met within 0.0015; 6500 K is (0.3135, 0.3237) within 5e-4 and near the white of daylight D65
// (0.3127, 0.3290), within 0.006 and as an RGB colour with every channel at least 0.93; the returned RGB colour has the chromaticity of the
// locus point (converted back with a matrix derived from the Rec.709 primaries) wherever no channel clips; the colour is a hue, largest channel 1,
// all channels in 0..1; warm below, blue above; temperatures outside 1667..25000 K use the nearest end; the two spline pieces of x meet at 4000 K.
D8_EXTRA_TEST(Sq11OutscapeBlackbodyColourFollowsThePlanckianLocus) {
  const double temps[] = {2000, 2200, 2500, 2856, 3000, 3500, 4000, 4500, 5000, 5500, 6500, 8000, 10000, 15000, 20000, 25000};
  double worst = 0.0;
  for (double T : temps) {
    double rx, ry;
    RefXy(T, &rx, &ry);
    const os::Chromaticity c = os::PlanckianLocusXy(T);
    const double err = std::max(std::fabs(c.x - rx), std::fabs(c.y - ry));
    worst = std::max(worst, err);
    Chk(err <= (T < 2500.0 ? 0.003 : 0.002), "blackbody: chromaticity at " + std::to_string(T) + " K is on the Planckian locus");
  }
  std::printf("blackbody: worst chromaticity distance to the Planck integral %.5f\n", worst);
  // the published Planckian locus table (CIE 1931 chromaticity, c2 = 1.4388e-2 m K) within 0.001 from 2000 K to 10000 K
  struct Pub { double k, x, y; };
  const Pub table[] = {{2000, 0.5267, 0.4133}, {2500, 0.4770, 0.4137}, {3000, 0.4369, 0.4041}, {4000, 0.3805, 0.3768}, {5000, 0.3451, 0.3516},
                       {6000, 0.3221, 0.3318}, {7000, 0.3064, 0.3166}, {8000, 0.2952, 0.3048}, {10000, 0.2807, 0.2884}};
  for (const Pub& p : table) {
    const os::Chromaticity c = os::PlanckianLocusXy(p.k);
    const double tol = p.k >= 4000.0 ? 2.5e-4 : 1e-3;  // the fit follows the table within 1.2e-4 from 4000 K up
    Chk(Near(c.x, p.x, tol) && Near(c.y, p.y, tol), "blackbody: " + std::to_string(p.k) + " K meets the published locus table");
  }
  const os::Chromaticity a = os::PlanckianLocusXy(2856.0);
  Chk(Near(a.x, 0.44757, 0.0015) && Near(a.y, 0.40745, 0.0015), "blackbody: 2856 K meets the published chromaticity of illuminant A");
  const os::Chromaticity d = os::PlanckianLocusXy(6500.0);
  Chk(Near(d.x, 0.3135, 5e-4) && Near(d.y, 0.3237, 5e-4), "blackbody: 6500 K is (0.3135, 0.3237)");
  Chk(std::hypot(d.x - 0.3127, d.y - 0.3290) < 0.006, "blackbody: 6500 K is within 0.006 of the D65 white of daylight");
  const os::Rgb3 w = os::BlackbodyRgb(6500.0);
  Chk(w.r >= 0.93 && w.g >= 0.93 && w.b >= 0.93, "blackbody: 6500 K renders as a near white");
  // negative control: 3000 K is far from the white point
  const os::Chromaticity w3 = os::PlanckianLocusXy(3000.0);
  Chk(std::hypot(w3.x - 0.3127, w3.y - 0.3290) > 0.1, "blackbody: negative control, 3000 K is far from D65");
  for (double bad : {0.0, -5.0, std::nan(""), HUGE_VAL}) {
    const os::Rgb3 c = os::BlackbodyRgb(bad);
    Chk(c.r == 1.0 && c.g == 1.0 && c.b == 1.0, "blackbody: a temperature that is not a positive finite number gives white");
  }
  // RGB colour carries the chromaticity of the locus point
  const M3 toXyz = RgbToXyz();
  for (double T : {2500.0, 3000.0, 4000.0, 5000.0, 6500.0, 9000.0, 12000.0, 20000.0}) {
    const os::Rgb3 c = os::BlackbodyRgb(T);
    const double X = toXyz.a[0][0] * c.r + toXyz.a[0][1] * c.g + toXyz.a[0][2] * c.b;
    const double Y = toXyz.a[1][0] * c.r + toXyz.a[1][1] * c.g + toXyz.a[1][2] * c.b;
    const double Z = toXyz.a[2][0] * c.r + toXyz.a[2][1] * c.g + toXyz.a[2][2] * c.b;
    const os::Chromaticity lc = os::PlanckianLocusXy(T);
    Chk(Near(X / (X + Y + Z), lc.x, 2e-3) && Near(Y / (X + Y + Z), lc.y, 2e-3), "blackbody: the RGB colour at " + std::to_string(T) + " K has the chromaticity of the locus point");
    const double mx = std::max(c.r, std::max(c.g, c.b));
    Chk(Near(mx, 1.0, 1e-12) && c.r >= 0.0 && c.g >= 0.0 && c.b >= 0.0, "blackbody: the colour at " + std::to_string(T) + " K is a hue with largest channel 1");
  }
  // the warmest blackbodies lie outside the Rec.709 gamut (negative blue): the channel is cut at 0 and nothing leaves 0..1
  const os::Rgb3 lowest = os::BlackbodyRgb(1667.0);
  Chk(lowest.r == 1.0 && lowest.b == 0.0 && lowest.g > 0.1 && lowest.g < 0.3, "blackbody: 1667 K is red 1, a little green and no blue (blue cut at 0)");
  for (double T = 1667.0; T <= 1900.0; T += 33.0) {
    const os::Rgb3 c = os::BlackbodyRgb(T);
    Chk(c.r >= 0.0 && c.g >= 0.0 && c.b >= 0.0 && c.r <= 1.0 && c.g <= 1.0 && c.b <= 1.0, "blackbody: all channels within 0..1 at " + std::to_string(T) + " K");
  }
  const os::Rgb3 warm = os::BlackbodyRgb(2000.0), cool = os::BlackbodyRgb(12000.0);
  Chk(warm.r == 1.0 && warm.r > warm.g && warm.g > warm.b, "blackbody: 2000 K is red over green over blue");
  Chk(cool.b == 1.0 && cool.b > cool.g && cool.g > cool.r, "blackbody: 12000 K is blue over green over red");
  double prevRatio = 1e9;
  for (double T = 2000.0; T <= 20000.0; T += 500.0) {
    const os::Rgb3 c = os::BlackbodyRgb(T);
    Chk(c.r / c.b < prevRatio, "blackbody: red to blue ratio falls as the temperature rises, at " + std::to_string(T) + " K");
    prevRatio = c.r / c.b;
  }
  Chk(os::kBlackbodyMinKelvin == 1667.0 && os::kBlackbodyMaxKelvin == 25000.0, "blackbody: the fit covers the published range 1667 K to 25000 K");
  Chk(os::PlanckianLocusXy(500.0).x == os::PlanckianLocusXy(1667.0).x && os::PlanckianLocusXy(0.0).y == os::PlanckianLocusXy(1667.0).y,
      "blackbody: below 1667 K the lowest fitted temperature is used");
  Chk(os::PlanckianLocusXy(90000.0).x == os::PlanckianLocusXy(25000.0).x && os::PlanckianLocusXy(90000.0).y == os::PlanckianLocusXy(25000.0).y,
      "blackbody: above 25000 K the highest fitted temperature is used");
  Chk(Near(os::PlanckianLocusXy(3999.999).x, os::PlanckianLocusXy(4000.001).x, 2e-4) && Near(os::PlanckianLocusXy(3999.999).y, os::PlanckianLocusXy(4000.001).y, 2e-4),
      "blackbody: the two spline pieces meet at 4000 K");
  Chk(Near(os::PlanckianLocusXy(2221.999).y, os::PlanckianLocusXy(2222.001).y, 2e-4), "blackbody: the y pieces meet at 2222 K");
}

// LIGHT-0011 and D8-BLENDER-CENSUS-1011. Clauses: a light has an RGB colour and a colour temperature; with the temperature switched on its colour
// is the RGB colour times the blackbody colour of the temperature, channel by channel (compared with the independent Planck-integral colour
// within 0.03 at 1667 K to 2500 K and 0.012 above); white RGB gives the blackbody colour itself, black stays black, a coloured light is tinted
// (a green light at 3000 K keeps zero red and blue); with the temperature off the RGB colour is unchanged whatever the kelvin value; the default
// light is white, 6500 K, temperature off; 3000 K is warmer than 6500 K, and the warmth ordering holds for a coloured light; a temperature that is
// not a positive number leaves the RGB colour unchanged.
D8_EXTRA_TEST(Sq11OutscapeLightColourIsRgbTimesTheTemperatureColour) {
  os::LightColour def;
  Chk(def.rgb.r == 1.0 && def.rgb.g == 1.0 && def.rgb.b == 1.0 && def.kelvin == 6500.0 && !def.useTemperature, "light colour: default is white at 6500 K with the temperature off");
  const os::Rgb3 untouched = os::EffectiveLightColour(def);
  Chk(untouched.r == 1.0 && untouched.g == 1.0 && untouched.b == 1.0, "light colour: a default light emits white");
  for (double T : {1667.0, 2000.0, 2700.0, 3000.0, 4000.0, 5000.0, 6500.0, 9000.0, 15000.0, 25000.0}) {
    os::LightColour l;
    l.rgb = {0.9, 0.6, 0.3};
    l.kelvin = T;
    l.useTemperature = true;
    const os::Rgb3 e = os::EffectiveLightColour(l);
    const os::Rgb3 ref = RefRgb(T);
    const double tol = T < 2500.0 ? 0.03 : 0.012;
    Chk(Near(e.r, 0.9 * ref.r, tol) && Near(e.g, 0.6 * ref.g, tol) && Near(e.b, 0.3 * ref.b, tol), "light colour: RGB times the blackbody colour at " + std::to_string(T) + " K");
    const os::Rgb3 t = os::BlackbodyRgb(T);
    Chk(Near(e.r, 0.9 * t.r, 1e-12) && Near(e.g, 0.6 * t.g, 1e-12) && Near(e.b, 0.3 * t.b, 1e-12), "light colour: the product is channel by channel at " + std::to_string(T) + " K");
    os::LightColour off = l;
    off.useTemperature = false;
    const os::Rgb3 o = os::EffectiveLightColour(off);
    Chk(o.r == 0.9 && o.g == 0.6 && o.b == 0.3, "light colour: with the temperature off the RGB colour is unchanged at " + std::to_string(T) + " K");
  }
  os::LightColour white;
  white.kelvin = 3000.0;
  white.useTemperature = true;
  const os::Rgb3 w = os::EffectiveLightColour(white);
  const os::Rgb3 ref3000 = RefRgb(3000.0);
  Chk(Near(w.r, ref3000.r, 0.012) && Near(w.g, ref3000.g, 0.012) && Near(w.b, ref3000.b, 0.012), "light colour: a white light at 3000 K is the Planck-integral blackbody colour within the fit");
  Chk(w.r == 1.0 && w.r > w.g && w.g > w.b, "light colour: 3000 K is warm, red strongest and blue weakest");
  os::LightColour day = white;
  day.kelvin = 6500.0;
  const os::Rgb3 d = os::EffectiveLightColour(day);
  Chk(w.r / w.b > d.r / d.b + 0.5, "light colour: 3000 K is warmer than 6500 K");
  os::LightColour green = white;
  green.rgb = {0.0, 1.0, 0.0};
  const os::Rgb3 g = os::EffectiveLightColour(green);
  Chk(g.r == 0.0 && g.b == 0.0 && g.g > 0.0, "light colour: a green light at 3000 K keeps zero red and blue");
  os::LightColour black = white;
  black.rgb = {0.0, 0.0, 0.0};
  const os::Rgb3 k = os::EffectiveLightColour(black);
  Chk(k.r == 0.0 && k.g == 0.0 && k.b == 0.0, "light colour: a black light stays black");
  for (double bad : {0.0, -300.0, std::nan("")}) {
    os::LightColour l;
    l.rgb = {0.5, 0.4, 0.2};
    l.kelvin = bad;
    l.useTemperature = true;
    const os::Rgb3 e = os::EffectiveLightColour(l);
    Chk(e.r == 0.5 && e.g == 0.4 && e.b == 0.2, "light colour: a temperature that is not a positive number leaves the RGB colour unchanged");
  }
  os::LightColour lo = white, lo2 = white;
  lo.kelvin = 500.0;
  lo2.kelvin = 1667.0;
  const os::Rgb3 a = os::EffectiveLightColour(lo), b = os::EffectiveLightColour(lo2);
  Chk(a.r == b.r && a.g == b.g && a.b == b.b, "light colour: below the fitted range the lowest temperature is used");
}
